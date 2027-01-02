#pragma once
#include <windows.h>
#include <processsnapshot.h>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <ostream>
#include <vector>

namespace diagnostics {
inline double CpuSeconds(bool mainThread){
  FILETIME created{},exited{},kernel{},user{};
  const auto ok=mainThread?GetThreadTimes(GetCurrentThread(),&created,&exited,&kernel,&user):
                           GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user);
  if(!ok)return -1.0;
  const auto ticks=[](FILETIME t){return double((std::uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime);};
  return (ticks(kernel)+ticks(user))*1e-7;
}

// Session reports use bounded storage. A worker spike can come from the
// driver, audio or another thread. The audio counters overlap the CPU totals.
class SessionWorkers {
public:
  // Use the same completed interval ID as SessionPerformance. A GPU wait
  // before sampling the next input is included in the preceding interval.
  struct Frame {std::uint64_t id=0;double intervalMs=0,capacityMs=0;};
private:
  struct Window {
    double mainMs=0,otherMs=0;
    std::uint64_t first=0,frame=0,quantum=0;
    unsigned sources=0;
    bool menu=false;
    Frame slowest{};
  };
  Window peakWorkers_{},peakMixer_{},peakFrame_{};
  Frame slowest_{};
  double start_=-1,process_=-1,main_=-1;
  std::uint64_t windows_=0,first_=0,glitches_=0;
  unsigned lastGlitches_=0;
  bool menu_=false,hasAudio_=false;
public:
  void Interrupt(){start_=-1;}
  template<class ReadMixer>
  void Observe(double seconds,bool menu,bool hasAudio,Frame frame,const ReadMixer& readMixer){
    const bool reset=start_<0 || menu!=menu_ || seconds<start_ || hasAudio_!=hasAudio;
    if(!reset && frame.id>=first_ && frame.intervalMs>slowest_.intervalMs)slowest_=frame;
    if(!reset && seconds-start_<1)return;
    const auto process=CpuSeconds(false),main=CpuSeconds(true);
    const auto audio=readMixer();
    if(!reset && slowest_.id && main_>=0 && process_>=0 && main>=main_ && process>=process_){
      const double scale=1000/(seconds-start_);
      Window w;
      w.mainMs=(main-main_)*scale;
      w.otherMs=std::max(0.,(process-process_)*scale-w.mainMs);
      w.first=first_;w.frame=frame.id;w.menu=menu;w.slowest=slowest_;
      w.sources=audio.ActiveSourceVoiceCount;w.quantum=audio.MaximumCyclesPerQuantum;
      if(!windows_ || w.otherMs>peakWorkers_.otherMs)peakWorkers_=w;
      if(!windows_ || w.slowest.intervalMs>peakFrame_.slowest.intervalMs)peakFrame_=w;
      if(hasAudio && (!peakMixer_.frame || w.quantum>peakMixer_.quantum))peakMixer_=w;
      if(hasAudio && audio.GlitchesSinceEngineStarted>=lastGlitches_)
        glitches_+=audio.GlitchesSinceEngineStarted-lastGlitches_;
      ++windows_;
    }
    first_=frame.id+1;slowest_={};
    start_=seconds;main_=main;process_=process;lastGlitches_=audio.GlitchesSinceEngineStarted;
    menu_=menu;hasAudio_=hasAudio;
  }
  void Write(std::ostream& out)const{
    out<<"Foreground CPU windows (at least 1 s): "<<windows_<<'\n';
    if(!windows_)return;
    const auto row=[&](const char* label,const Window& w){
      out<<label<<" end frame / menu / main and other CPU ms per s / peak XAudio2 quantum cycles / final sources: "
         <<w.frame<<" / "<<w.menu<<" / "<<w.mainMs<<" / "<<w.otherMs<<" / "<<w.quantum<<" / "<<w.sources<<'\n';
      out<<"  First frame / slowest frame / interval ms / GPU capacity wait ms: "
         <<w.first<<" / "<<w.slowest.id<<" / "<<w.slowest.intervalMs<<" / "<<w.slowest.capacityMs<<'\n';
    };
    row("Highest worker load",peakWorkers_);
    row("Longest frame in complete windows",peakFrame_);
    if(peakMixer_.frame){
      row("Highest audio quantum",peakMixer_);
      out<<"XAudio2 glitches across measured windows: "<<glitches_<<'\n';
    }else out<<"XAudio2 unavailable in measured windows\n";
  }
};

// Only used by the explicit workload suite. No target process, stacks,
// thread suspension or sampling thread. Keep module resolution and report
// formatting outside the timed loop.
class ThreadCosts {
  struct Sample {
    DWORD id;
    std::uint64_t created,kernel,user;
    void* entry;
  };
  struct Window {
    unsigned end;
    std::vector<Sample> threads;
    DWORD status=ERROR_SUCCESS;
  };
  struct Snapshot {
    HPSS handle{};
    HPSSWALK marker{};
    ~Snapshot() {
      if(marker)PssWalkMarkerFree(marker);
      if(handle)PssFreeSnapshot(GetCurrentProcess(),handle);
    }
  };
  std::vector<Window> history_;
  static std::uint64_t Ticks(FILETIME time) {
    return (std::uint64_t(time.dwHighDateTime)<<32)|time.dwLowDateTime;
  }
  static std::string Module(void* entry) {
    HMODULE module{};
    if(!entry || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
        static_cast<LPCWSTR>(entry),&module))return "unknown";
    wchar_t path[1024]{};
    const auto length=GetModuleFileNameW(module,path,1024);
    FreeLibrary(module);
    if(!length || length>=1024)return "unknown";
    return std::filesystem::path(path).filename().u8string();
  }
public:
  void Capture(unsigned end) {
    history_.push_back({end,{}});
    auto& window=history_.back();
    Snapshot snapshot;
    window.status=PssCaptureSnapshot(GetCurrentProcess(),PSS_CAPTURE_THREADS,0,&snapshot.handle);
    if(window.status!=ERROR_SUCCESS)return;
    window.status=PssWalkMarkerCreate(nullptr,&snapshot.marker);
    if(window.status!=ERROR_SUCCESS)return;
    const auto main=GetCurrentThreadId();
    for(;;) {
      PSS_THREAD_ENTRY t{};
      window.status=PssWalkSnapshot(snapshot.handle,PSS_WALK_THREADS,snapshot.marker,&t,sizeof(t));
      if(window.status==ERROR_NO_MORE_ITEMS){window.status=ERROR_SUCCESS;return;}
      if(window.status!=ERROR_SUCCESS)return;
      if(t.ThreadId!=main)window.threads.push_back({t.ThreadId,Ticks(t.CreateTime),
        Ticks(t.KernelTime),Ticks(t.UserTime),t.Win32StartAddress});
    }
  }
  void Write(std::ostream& out)const {
    if(history_.size()<2)return;
    for(const auto& window:history_)if(window.status!=ERROR_SUCCESS) {
      out<<"\nWorker samples unavailable, Win32 error "<<window.status;
      return;
    }
    out<<"\nWorker samples (end frame, thread ID, entry module, kernel ms, user ms)";
    std::uint64_t peak=0;
    unsigned peakFrame=0,peakThreads=0;
    for(std::size_t i=1;i<history_.size();++i) {
      const auto& previous=history_[i-1].threads;
      const auto& current=history_[i];
      unsigned active=0;
      std::uint64_t total=0;
      for(const auto& sample:current.threads) {
        // An OS thread ID can be reused during the same workload.
        const auto it=std::find_if(previous.begin(),previous.end(),[&](const Sample& old) {
          return sample.id==old.id && sample.created==old.created;
        });
        const auto oldKernel=it==previous.end()?0:it->kernel;
        const auto oldUser=it==previous.end()?0:it->user;
        if(sample.kernel<oldKernel || sample.user<oldUser)continue;
        const auto k=sample.kernel-oldKernel,u=sample.user-oldUser;
        if(!k && !u)continue;
        ++active;total+=k+u;
        out<<"\nWorker "<<current.end<<" "<<sample.id<<" "<<Module(sample.entry)<<" "<<k*.0001<<" "<<u*.0001;
      }
      if(total>peak){peak=total;peakFrame=current.end;peakThreads=active;}
    }
    // Short-lived workers can exit between snapshots. Process minus main
    // remains the inclusive cost even when a thread is absent from the log.
    out<<"\nPeak sampled worker CPU ms / window frames / end frame / active workers: "
       <<peak*.0001<<" / "<<history_[1].end-history_[0].end<<" / "<<peakFrame<<" / "<<peakThreads;
  }
};
}
