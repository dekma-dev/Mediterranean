#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <ostream>
#include <string_view>
#include "engine/GpuObservation.h"
#include "engine/SceneTrace.h"

namespace diagnostics {
// Fixed storage, no frame-time allocation/I/O. Histogram quantiles have 0.25 ms
// resolution; exact maxima and the 24 worst active frame intervals are retained.
class SessionPerformance {
public:
  struct Distribution {
    std::array<std::uint64_t,513> bins{};
    std::uint64_t count=0,over33=0,over50=0;
    double total=0,maximum=0;
    void Add(double ms){
      if(!std::isfinite(ms) || ms<0)return;
      ++count;total+=ms;maximum=std::max(maximum,ms);over33+=ms>33.334;over50+=ms>50;
      ++bins[ms>=128?512:unsigned(ms*4)];
    }
    double Quantile(double fraction)const{
      if(!count)return 0;
      const auto target=std::max<std::uint64_t>(1,std::uint64_t(std::ceil(count*fraction)));
      std::uint64_t sum=0;for(unsigned i=0;i<bins.size();++i)if((sum+=bins[i])>=target)return i==512?maximum:(i+1)*.25;
      return maximum;
    }
    void Write(std::ostream& out)const{
      out<<count<<" / "<<(count?total/count:0)<<" / "<<Quantile(.5)<<" / "<<Quantile(.95)<<" / "<<Quantile(.99)<<" / "<<maximum
         <<"; intervals >33.334 / >50 ms: "<<over33<<" / "<<over50;
    }
  };
  // update, audio, begin-frame (GPU queue wait), render preparation, present.
  using Phases=std::array<double,5>;
  // GPU capacity wait before input, input snapshot to prepared scene, input
  // snapshot to Present return, deadline lateness at input. Not display latency.
  using Presentation=std::array<double,4>;
  struct Oldest {std::uint64_t sample=0;bool menu=false;Presentation times{};};
  struct Place {
    std::array<char,64> name{};
    float x=0,z=0;
    unsigned searches=0,draws=0;
    SceneCost scene{};
  };
  struct Worst {std::uint64_t frame=0;bool menu=false;double interval=0;Phases phases{};Place place;};
  struct Blocked {
    std::uint64_t frame=0,submission=0;
    double interval=0,wait=0;
    bool menu=false,awaiting=false;
    GpuObservation gpu{};
  };
  const Blocked& LongestWait()const{return blocked_.front();}
  // The next frame's start closes the preceding frame's wall interval. Pair
  // that interval with the preceding work, not the work about to execute.
  void Begin(double interval,double wait=0,std::uint64_t submission=0){
    if(!pending_)return;
    const auto previous=frames_;
    Record(interval,pendingPhases_,pendingMenu_,pendingPlace_);
    pending_=false;
    if(frames_==previous || !submission || !std::isfinite(wait) || wait<=blocked_.back().wait)return;
    Blocked row{frames_,submission,interval,wait,pendingMenu_,true};
    const auto& prior=recent_[submission%recent_.size()];
    if(prior.frame==submission){row.gpu=prior;row.awaiting=false;}
    for(auto& entry:blocked_)if(row.wait>entry.wait)std::swap(row,entry);
  }
  void Finish(const Phases& phases,bool menu){pendingPhases_=phases;pendingMenu_=menu;pendingPlace_={};pending_=true;}
  void FinishWorld(const Phases& phases,std::string_view area,float x,float z,unsigned searches,unsigned draws,const SceneCost& scene={}){
    Finish(phases,false);
    if(!std::isfinite(x) || !std::isfinite(z) || area.empty() || area.size()>=pendingPlace_.name.size())return;
    std::copy(area.begin(),area.end(),pendingPlace_.name.begin());
    pendingPlace_.x=x;pendingPlace_.z=z;pendingPlace_.searches=searches;pendingPlace_.draws=draws;pendingPlace_.scene=scene;
  }
  // GPU queries complete later, possibly several at once and out of order.
  // A lost frame or a recreated device must never bill the new camera area.
  void TagWorldGpu(std::uint64_t frame) {
    if(frame && pending_ && !pendingMenu_ && pendingPlace_.name[0])
      gpuOwners_[frame%gpuOwners_.size()]={frame,pendingPlace_.name};
  }
  void RecordGpu(const GpuObservation& sample) {
    if(!sample.frame)return;
    recent_[sample.frame%recent_.size()]=sample;
    for(auto& entry:blocked_)if(entry.awaiting && entry.submission==sample.frame){
      entry.gpu=sample;entry.awaiting=false;
    }
    if(!sample.detailed)return;
    auto& owner=gpuOwners_[sample.frame%gpuOwners_.size()];
    if(owner.frame!=sample.frame)return;
    owner.frame=0;
    for(auto& area:areas_)if(area.count && area.name==owner.name) {
      ++area.gpuFrames;
      area.gpuTotal+=sample.milliseconds;
      area.gpuPeak=std::max(area.gpuPeak,sample.milliseconds);
      for(unsigned i=0;i<sample.passes.size();++i)area.passes[i]+=sample.passes[i];
      return;
    }
  }
  void Interrupt(){
    pending_=false;gpuOwners_={};recent_={};
    for(auto& entry:blocked_)entry.awaiting=false;
  }
  void Record(double interval,const Phases& phases,bool menu){ Record(interval,phases,menu,Place{}); }
private:
  void Record(double interval,const Phases& phases,bool menu,const Place& place){
    if(!std::isfinite(interval) || interval<0 || std::any_of(phases.begin(),phases.end(),[](double x){return !std::isfinite(x)||x<0;}))return;
    ++frames_;auto& group=groups_[menu?1:0];group[0].Add(interval);
    double work=0;for(unsigned i=0;i<phases.size();++i){group[i+1].Add(phases[i]);work+=phases[i];}group[6].Add(work);
    if(place.name[0])for(auto& area:areas_) {
      if(area.count && area.name!=place.name)continue;
      area.name=place.name;++area.count;area.sum+=interval;area.peak=std::max(area.peak,interval);
      area.over50+=interval>50;area.over100+=interval>100;area.searches+=place.searches;
      break;
    }
    Worst sample{frames_,menu,interval,phases,place};
    for(auto& entry:worst_)if(sample.interval>entry.interval)std::swap(sample,entry);
  }
public:
  std::uint64_t Frames()const{return frames_;}
  const Distribution& Intervals(bool menu)const{return groups_[menu?1:0][0];}
  void RecordPresentation(const Presentation& times,bool menu){
    if(std::any_of(times.begin(),times.end(),[](double x){return !std::isfinite(x)||x<0;}) || times[1]>times[2])return;
    ++presentations_;for(unsigned i=0;i<times.size();++i)presentation_[menu?1:0][i].Add(times[i]);
    Oldest sample{presentations_,menu,times};
    for(auto& entry:oldest_)if(!entry.sample || sample.times[2]>entry.times[2])std::swap(sample,entry);
  }
  const Distribution& InputAge(bool menu)const{return presentation_[menu?1:0][2];}
  void Write(std::ostream& out)const{
    out<<std::fixed<<std::setprecision(3)
       <<"Active-session wall-time phases, ms; idle/focus gaps excluded. Menu and world are separate.\n"
       <<"Columns: samples / mean / p50 / p95 / p99 / maximum. Quantile upper edges have 0.25 ms resolution.\n"
       <<"Phase times include waits; they are not process CPU utilization or end-to-end display latency.\n";
    constexpr const char* labels[]={"Frame interval","Simulation/presentation update","Audio update","Begin frame / GPU completion wait","Scene preparation","Submission / Present","Total tick work"};
    for(unsigned group=0;group<2;++group){out<<(group?"\nCharacter selection\n":"\nWorld\n");
      for(unsigned phase=0;phase<7;++phase){out<<labels[phase]<<": ";groups_[group][phase].Write(out);out<<'\n';}}
    out<<"\nWorst active intervals: frame / menu / interval / update / audio / begin / render / present\n";
    for(const auto& frame:worst_)if(frame.frame){out<<frame.frame<<" / "<<frame.menu<<" / "<<frame.interval;for(double x:frame.phases)out<<" / "<<x;out<<'\n';}
    out<<"\nWorld areas: name / frames / mean ms / peak ms / over 50 ms / over 100 ms / guidance searches\n";
    for(const auto& a:areas_)if(a.count)
      out<<a.name.data()<<" / "<<a.count<<" / "<<a.sum/a.count<<" / "<<a.peak<<" / "<<a.over50<<" / "<<a.over100<<" / "<<a.searches<<'\n';
    out<<"GPU world passes (ms): area / samples / mean / peak / setup / far shadow / near shadow / opaque / sky / effects + HUD\n";
    for(const auto& a:areas_)if(a.gpuFrames) {
      out<<a.name.data()<<" / "<<a.gpuFrames<<" / "<<a.gpuTotal/a.gpuFrames<<" / "<<a.gpuPeak;
      for(double cost:a.passes)out<<" / "<<cost/a.gpuFrames;
      out<<'\n';
    }
    out<<"GPU capacity stalls: interval frame / menu / wall ms / wait ms / blocking submission / GPU ms / setup / far / near / opaque / sky / overlay\n";
    for(const auto& entry:blocked_)if(entry.frame){
      out<<entry.frame<<" / "<<entry.menu<<" / "<<entry.interval<<" / "<<entry.wait<<" / "<<entry.submission<<" / ";
      if(entry.gpu.frame)out<<entry.gpu.milliseconds;else out<<"unavailable";
      if(entry.gpu.detailed)for(double cost:entry.gpu.passes)out<<" / "<<cost;
      out<<'\n';
    }
    out<<"Worst world locations: frame / area / x / z / guidance searches / draws\n";
    for(const auto& f:worst_)if(f.frame && f.place.name[0])
      out<<f.frame<<" / "<<f.place.name.data()<<" / "<<f.place.x<<" / "<<f.place.z<<" / "<<f.place.searches<<" / "<<f.place.draws<<'\n';
    out<<"Scene preparation for worst frames: frame / publish + camera / scenery / encounters / actors + effects / HUD + inline flush / thread ms / process page faults / process read bytes\n";
    for(const auto& f:worst_)if(f.frame && f.place.name[0]) {
      const auto& scene=f.place.scene;
      out<<f.frame;
      for(double x:scene.ms)out<<" / "<<x;
      out<<" / "<<scene.threadMs<<" / "<<scene.faults<<" / "<<scene.readBytes<<'\n';
    }
    out<<"\nPresentation CPU age, ms. Input means the engine snapshot, not OS event arrival.\n"
       <<"GPU completion events do not measure display/scanout; Present return is not photon latency.\n";
    constexpr const char* ages[]={"GPU capacity before input","Input snapshot to prepared scene","Input snapshot to Present return","Admission deadline lateness"};
    for(unsigned group=0;group<2;++group){out<<(group?"Character selection\n":"World\n");
      for(unsigned i=0;i<4;++i){out<<ages[i]<<": ";presentation_[group][i].Write(out);out<<'\n';}}
    out<<"Oldest completed CPU presentations: sample / menu / pre-input GPU wait / prepared age / Present age / deadline lateness\n";
    for(const auto& entry:oldest_)if(entry.sample){out<<entry.sample<<" / "<<entry.menu;for(double x:entry.times)out<<" / "<<x;out<<'\n';}
  }
private:
  struct Area {
    std::array<char,64> name{};
    std::uint64_t count=0,over50=0,over100=0,searches=0;
    double sum=0,peak=0,gpuTotal=0,gpuPeak=0;
    std::uint64_t gpuFrames=0;
    std::array<double,gpuBoundaries+1> passes{};
  };
  struct Owner {std::uint64_t frame=0;std::array<char,64> name{};};
  std::array<Owner,16> gpuOwners_{};
  std::array<Blocked,12> blocked_{};
  std::array<GpuObservation,4> recent_{};
  std::array<Area,48> areas_{};
  Place pendingPlace_{};
  std::array<std::array<Distribution,7>,2> groups_{};
  std::array<Worst,24> worst_{};
  std::array<std::array<Distribution,4>,2> presentation_{};
  std::array<Oldest,16> oldest_{};
  std::uint64_t presentations_=0;
  std::uint64_t frames_=0;
  Phases pendingPhases_{};
  bool pending_=false,pendingMenu_=false;
};
}
