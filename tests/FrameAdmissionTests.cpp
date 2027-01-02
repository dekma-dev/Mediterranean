#include "engine/Engine.h"
#include "engine/Renderer.h"
#include "engine/SurfaceOrder.h"
#include "game/Game.h"
#include "game/MapArtwork.h"
#include <algorithm>
#include <memory>
#include "platform/Win32Window.h"
#include "platform/MessagePump.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <array>
#include <iterator>
#include <string_view>
#include <vector>

// Controlled native completion-event delays, not driver hangs. Production
// events normally come from EnqueueSetEvent. No desktop input/settings change.
struct FrameAdmissionTestAccess {
  static void Paging(Renderer& r,bool enabled){r.indexPaging_=enabled;r.overlapTextures_=enabled;}
  static std::size_t Savings(const Renderer& r){
    std::size_t count=0;
    for(auto& page:r.indexPages_)count+=page.count;
    return 2*count-r.indexBoundaryBytes_;
  }
  static void CheckUploads(const Renderer& r,bool compact){
    const auto& stats=r.TextureLoadingStats();
    if(stats.delivered!=resources::TextureManifest().size() || stats.prepared!=stats.delivered ||
       stats.peakBytes>resources::TexturePreparation::defaultBudget || stats.peakPackets>2 ||
       stats.liveBytes || stats.livePackets || (!compact && r.overlappedTextures_))
      throw std::runtime_error("Texture reservation or delivery changed");
  }
  static void DrawChronicles(Engine& e){e.DrawChronicles();}
  static int Play(Engine& e,const Engine::Playback& playback){return e.RunLoop(playback);}
  static double Wait(const Engine& e){return e.pendingCapacityMilliseconds_;}
  static void StartEntry(Engine& e){e.StartWorldEntry();}
  static void Advance(Engine& e){e.AdvanceWorldEntry();}
  static bool Entering(const Engine& e){return e.entry_.pending;}
  static unsigned Wakes(const Engine& e){return e.entry_.wakes;}
  static unsigned Resizes(const Engine& e){return e.entry_.resizes;}
  static bool Reset(const Engine& e){return e.resetFrameClock_;}
  static HANDLE HoldLatest(Engine& e){
    // Retire the real events before substituting a synthetic last submission.
    auto& q=e.renderer_->gpuQueue_;
    const auto event=Hold(e);
    q.cursor_=1;
    return event;
  }
  static HANDLE Hold(Engine& e){
    auto& q=e.renderer_->gpuQueue_;q.Reset();
    if(!q.Initialize(e.renderer_->device_.Get()))throw std::runtime_error("Queue initialization");
    q.pending_[q.cursor_]=true;ResetEvent(q.events_[q.cursor_]);return q.events_[q.cursor_];
  }
  static bool Prepare(Engine& e){return e.PrepareFrame();}
  static Renderer& Render(Engine& e){return *e.renderer_;}
  static Game& Session(Engine& e){return *e.game_;}
  static Win32Window& Window(Engine& e){return *e.window_;}
  static Input& Controls(Engine& e){return e.input_;}
  static void Tick(Engine& e,double dt){e.inputSampleTime_=std::chrono::steady_clock::now();e.Tick(dt);e.inputSampleTime_={};e.pendingCapacityMilliseconds_=0;}
  static const diagnostics::SessionPerformance& Profile(Engine& e){return *e.profile_;}
};
namespace {
using Access=FrameAdmissionTestAccess;using Clock=std::chrono::steady_clock;
void Check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void IndexCases(){
  using namespace geometry;
  std::vector<IndexPage> pages;
  IndexUpload uploader(pages);
  IndexRange range;
  Check(uploader.Append({0,1,2},3,true,range) && range.narrow,"Small mesh");
  std::vector<std::uint32_t> source;
  for(unsigned base:{100u,100000u,220000u})
    for(unsigned i=0;i<10000;++i)source.insert(source.end(),{base+65534,base,base+1});
  Check(uploader.Append(source,300000,true,range) && range.pageCount==3 && range.start==3,"Window boundaries");
  for(unsigned start:{0u,29997u,30000u,60003u}){
    unsigned visited=0;
    const unsigned length=unsigned(source.size())-start-3;
    const auto calls=SubmitPages(pages,range,start,length,3,[&](unsigned first,unsigned n,unsigned base,unsigned instance){
      Check(n && n%3==0 && instance==visited/length,"Split triangle or instance");
      for(unsigned i=0;i<n;++i,++visited)
        Check(base+uploader.indices16.at(first+i)==source.at(start+visited%length),"Incorrect index in clipped page");
    });
    Check(visited==length*3 && calls==3*(3-start/30000),"Missing page");
  }
  const auto before=uploader.indices16.size();
  source.back()=300000;
  Check(!uploader.Append(source,300000,true,range) && uploader.indices16.size()==before && pages.size()==3,"Invalid index rollback");
  source.back()=220001;
  source[30002]=165535;
  Check(uploader.Append(source,300000,true,range) && !range.narrow && !range.pageCount &&
        pages.size()==3 && uploader.wide==source,"Wide triangle fallback");
  Check(!uploader.Append({1,2},3,true,range),"Partial triangle accepted");
  // Interleave the two halves like original corners and edge midpoints.
  // A seam vertex is needed twice, and the control also has unused guides.
  std::vector<std::uint32_t> forged;
  for(unsigned i=0;i<69999;++i)forged.push_back(i%2?35000+i/2:i/2);
  forged.insert(forged.end(),{0,69999,1});
  std::vector<std::uint32_t> cage={0,70000,1234};
  const auto original=cage;
  SurfaceOrder order;
  Check(order.Build(forged,70001,cage) && order.sourceVertex.size()==70003,"Surface boundary copies");
  for(unsigned i=0;i<original.size();++i)Check(order.sourceVertex.at(cage[i])==original[i],"Control vertex changed");
  Check(uploader.Append(order.indices,order.sourceVertex.size(),true,range) && range.pageCount==2,"Dense partition");
  unsigned cursor=0;
  SubmitPages(pages,range,0,range.count,1,[&](unsigned first,unsigned n,unsigned base,unsigned){
    for(unsigned i=0;i<n;++i)Check(order.sourceVertex.at(base+uploader.indices16.at(first+i))==forged.at(cursor++),"Surface changed");
  });
  Check(cursor==forged.size(),"Missing dense triangle");
  auto invalid=original;invalid.back()=70001;
  Check(!order.Build(forged,70001,invalid) && invalid.back()==70001,"Invalid control index");
}

// Use identical camera and animation state. Never include the readback or
// the first static-shadow upload in the timed samples.
void MeshComparison(bool series,bool reverse){
  using Pixels=std::vector<std::uint8_t>;
  constexpr rpg::Vec2 points[]={{0,-10},{-68,74},{53,100},{73,-91},{-111,111},{-91.374f,89.944f},{0,-10}};
  struct Reference {Pixels pixels; unsigned triangles=0;};
  std::array<Reference,std::size(points)> views;
  std::array<Reference,unsigned(atlas::Frontier::Count)> actors;
  std::size_t originalBytes=0;
  // Exclude the first pair from warm-cache statistics. Alternate the
  // remaining trials in both orders to avoid favouring the second path.
  constexpr bool order[]={false,true,true,false,false,true,true,false};
  for(unsigned i=0;i<(series?std::size(order):2);++i){
    const bool compact=reverse?!order[i]:order[i];
    Win32Window w;Check(w.Create(GetModuleHandleW(nullptr),1920,1080,L"Index views",false),"Hidden graphics window");
    auto renderer=std::make_unique<Renderer>();
    auto& r=*renderer;
    Access::Paging(r,compact);
    const auto begin=Clock::now();
    Check(r.Initialize(w.GetHandle(),1920,1080),"Graphics setup");
    const auto elapsed=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
    Access::CheckUploads(r,compact);
    std::cout<<"Paged="<<compact<<" init_ms="<<elapsed
             <<" mesh_bytes="<<r.MeshBytes()<<"\n"<<r.AdapterDiagnostics()<<std::endl;
    if(!i)originalBytes=r.MeshBytes()+Access::Savings(r);
    Check((!compact || Access::Savings(r)>0) && originalBytes==r.MeshBytes()+Access::Savings(r),"Index memory accounting");
    if(series)continue;
    auto game=std::make_unique<Game>();game->Initialize();
    Check(PrepareWorldArtwork(r,game->State().Map()),"World artwork");
    game->PreloadWorld(r);
    const auto snapshot=game->State().Save();
    r.MeasureGpuPasses(true);
    for(unsigned v=0;v<views.size();++v){
      auto data=snapshot;auto& ref=views[v];
      const auto start=data.find('\n',data.find("PROFILE "))+1;
      data.replace(start,data.find(' ',data.find(' ',start)+1)-start,std::to_string(points[v].x)+" "+std::to_string(points[v].z));
      Check(game->RestoreSnapshot(data),"Camera location");
      game->ExecuteFrame({},.016f);
      game->SetCameraOrbit(v==5?-.68f:.85f,v==5?.30f:.42f,v==6?4.f:10.f);
      if(v==6)game->OpenPanel(ui::Panel::Character);
      Pixels pixels;
      Check(r.BeginFrame(),"Readback begin");game->Render(r);
      const unsigned triangles=r.Triangles();
      Check(r.CapturePixels(pixels) && !pixels.empty() && r.EndFrame(false),"World readback");
      if(!i)ref={std::move(pixels),triangles};
      else Check(triangles==ref.triangles && pixels==ref.pixels,"Mesh image or triangle count changed");
      std::vector<double> gpu,cpu;
      const auto warm=r.GpuFrame()+12;
      for(int n=0;n<72;++n){
        platform::PumpMessages(4096,1);
        Check(r.BeginFrame(),"Sample begin");
        for(std::size_t i=0;i<r.GpuReadyCount();++i)
          if(r.GpuReady()[i].frame>warm)gpu.push_back(r.GpuReady()[i].milliseconds);
        const auto t=Clock::now();
        game->Render(r);
        if(n>=12)cpu.push_back(std::chrono::duration<double,std::milli>(Clock::now()-t).count());
        Check(r.EndFrame(false),"Sample end");
      }
      Check(r.ValidateDebugMessages(),"Invalid D3D command");
      std::sort(cpu.begin(),cpu.end());std::sort(gpu.begin(),gpu.end());
      std::cout<<"view="<<v<<" triangles="<<triangles<<" draws="<<r.LastDrawCalls()
               <<" cpu_ms="<<cpu[cpu.size()/2]<<" gpu_ms="<<(gpu.empty()?-1:gpu[gpu.size()/2])<<" samples="<<gpu.size()<<std::endl;
    }
    Check(r.Resize(960,540),"Actor comparison resize");
    unsigned totalDraws=0;
    for(unsigned a=0;a<actors.size();++a){
      const auto model=atlas::Frontier(a);
      auto& ref=actors[a];
      const auto pose=[&]{
        r.SetCamera({1.1f,1.45f,-3.1f},{0,1,0});
        for(float x:{-.58f,.58f})
          Check(r.DrawAnimatedAsset(atlas::Base(model),{x,0,0},DirectX::XM_PI,.63f+x,.8f,.72f,1,0,{1,1,1,1},{},model)
                 !=visual::maxBodies,"Missing actor");
      };
      Check(r.BeginFrame(),"Actor begin");pose();
      Pixels pixels;
      Check(r.CapturePixels(pixels) && r.EndFrame(false) && r.ValidateDebugMessages(),"Close-up actor");
      const auto triangles=r.Triangles();
      Check(triangles>10000,"No visible actor geometry");
      totalDraws+=r.LastDrawCalls();
      if(!i)ref={std::move(pixels),triangles};
      else Check(ref.pixels==pixels && ref.triangles==triangles,"Animated close-up or shadow changed");
      const auto warm=r.GpuFrame()+8;
      std::vector<double> gpu,submit;
      for(int sample=0;sample<40;++sample){
        platform::PumpMessages(4096,1);
        Check(r.BeginFrame(),"Actor sample");
        for(std::size_t j=0;j<r.GpuReadyCount();++j)
          if(r.GpuReady()[j].frame>warm)gpu.push_back(r.GpuReady()[j].milliseconds);
        const auto start=Clock::now();pose();
        Check(r.EndFrame(false),"Actor submit");
        if(sample>=8)submit.push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());
      }
      std::sort(gpu.begin(),gpu.end());std::sort(submit.begin(),submit.end());
      std::cout<<"actor="<<a<<" draws="<<r.LastDrawCalls()<<" submit_present_ms="<<submit[submit.size()/2]
               <<" gpu_ms="<<(gpu.empty()?-1:gpu[gpu.size()/2])<<" samples="<<gpu.size()<<std::endl;
    }
    std::cout<<"actor_pairs="<<actors.size()<<" draws="<<totalDraws<<std::endl;
  }
  std::cout<<(series?"PASS: bounded texture uploads":"PASS: index memory saving and exact images")<<std::endl;
}
struct Fence {
  HANDLE handle;
  explicit Fence(Engine& e,bool latest=false):handle(latest?Access::HoldLatest(e):Access::Hold(e)){}
  void Release(){if(handle)SetEvent(handle);handle=nullptr;}
  void Complete(){handle=nullptr;}
  ~Fence(){Release();} // Only signal our synthetic outstanding work on failure.
};
struct Worker {
  std::thread thread;
  ~Worker(){if(thread.joinable())thread.join();}
};
void Drain(){platform::PumpMessages(4096,1);}
void Ready(Engine& e){
  const auto deadline=Clock::now()+std::chrono::seconds(5);
  while(!Access::Prepare(e)){Drain();Check(Clock::now()<deadline,"Capacity admission stalled");}
}
void EmptyInput(Engine& e){Input::Frame f;f.focused=true;f.nativeKeys=true;f.width=Access::Render(e).Width();f.height=Access::Render(e).Height();Access::Controls(e).Update(f);}

// Run in a fresh process per trial. Keep file IO, screenshots and logging
// outside timed gameplay. Also exercise the actual roster and Enter command.
void EntryTrial(Engine& e,bool roster,bool preload){
  auto& game=Access::Session(e);auto& renderer=Access::Render(e);
  const auto initial=game.State().Save();
  if(roster){
    const auto directory=std::filesystem::current_path()/("entry-"+std::to_string(GetTickCount64()));
    Check(std::filesystem::create_directory(directory),"Create isolated entry roster");
    const auto file=directory/"patrol.save";
    std::ofstream save(file,std::ios::binary);save<<initial;save.close();Check(bool(save),"Write entry roster");
    Check(renderer.BeginFrame(),"Begin chronicles");
    if(preload)Access::DrawChronicles(e);
    else ui::RenderLoading(renderer,ui::LoadingStage::Chronicles);
    Check(renderer.EndFrame(false),"Submit chronicles");
    game.ChooseCharacter(file);
    Check(renderer.BeginFrame(),"Begin sound screen");
    ui::RenderLoading(renderer,ui::LoadingStage::Sound);
    Check(renderer.EndFrame(false),"Submit sound screen");
  }
  e.ProfileSession(L"world-entry.txt");
  struct Sample {double interval=0,wait=0;std::uint64_t frame=0;unsigned draws=0;};
  std::array<Sample,90> samples{};
  std::array<GpuObservation,128> gpu{};
  auto previous=Clock::now();unsigned menus=0;size_t index=0;
  const int code=Access::Play(e,[&](Game& g,Input::Frame& frame,double){
    const auto now=Clock::now();
    frame.focused=true;frame.width=renderer.Width();frame.height=renderer.Height();
    for(size_t i=0;i<renderer.GpuReadyCount();++i){
      const auto& ready=renderer.GpuReady()[i];
      if(ready.frame<gpu.size())gpu[ready.frame]=ready;
    }
    if(g.ChoosingCharacter()){
      Check(++menus<30,"Enter did not leave roster");
      if(menus==15){frame.down[VK_RETURN]=true;previous=now;}
      return true;
    }
    if(index==samples.size())return false;
    if(index==0)Check(!Access::Entering(e) && renderer.WorldEntryImage()==Renderer::EntryImage::None,"Input admitted with an incomplete world");
    samples[index++]={std::chrono::duration<double,std::milli>(now-previous).count(),Access::Wait(e),renderer.GpuFrame(),renderer.LastDrawCalls()};
    previous=now;
    return true;
  });
  Check(code==0 && index==samples.size() && (!roster || menus>=15),"Incomplete world-entry trial");
  Check(renderer.ValidateDebugMessages(),"World-entry graphics diagnostics");
  std::ofstream trace("world-entry.csv");
  trace<<"input,interval_ms,wait_ms,previous_gpu_frame,draws,gpu_ms,setup,far,near,opaque,sky,overlay\n";
  double maximum=0,total=0,wait=0;
  for(size_t i=0;i<index;++i){
    const auto& s=samples[i];
    if(i){maximum=std::max(maximum,s.interval);wait=std::max(wait,s.wait);}
    total+=s.interval;
    trace<<i<<','<<s.interval<<','<<s.wait<<','<<s.frame<<','<<s.draws;
    if(s.frame<gpu.size() && gpu[s.frame].frame){
      const auto& observation=gpu[s.frame];trace<<','<<observation.milliseconds;
      if(observation.detailed)for(auto pass:observation.passes)trace<<','<<pass;
    }
    trace<<'\n';
  }
  trace.close();Check(bool(trace),"Write entry trace");
  std::cout<<"Entry ms="<<samples.front().interval<<" first interval="<<samples[1].interval
    <<" max interactive interval="<<maximum<<" max wait="<<wait<<" total to input 90="<<total<<"\n";
}
// Hidden game windows intentionally ignore foreground keyboard messages. Use
// an owned message-only accumulator with the same KeyTransitions type, without
// stealing focus from the user's desktop or weakening that production guard.
struct KeyWindow {
  HWND hwnd=nullptr;
  static LRESULT CALLBACK Proc(HWND hwnd,UINT message,WPARAM w,LPARAM l){
    if(message==WM_NCCREATE)SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams));
    if(message==WM_APP+42){auto* keys=reinterpret_cast<KeyTransitions*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));keys->Add(VK_SPACE,w!=0,false);return 0;}
    return DefWindowProcW(hwnd,message,w,l);
  }
  explicit KeyWindow(KeyTransitions& keys){
    WNDCLASSW type{};type.lpfnWndProc=Proc;type.hInstance=GetModuleHandleW(nullptr);type.lpszClassName=L"FrameAdmissionKeys";
    Check(RegisterClassW(&type)!=0,"Register queued-key fixture");
    hwnd=CreateWindowW(type.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,type.hInstance,&keys);Check(hwnd!=nullptr,"Queued-key fixture");
  }
  ~KeyWindow(){DestroyWindow(hwnd);UnregisterClassW(L"FrameAdmissionKeys",GetModuleHandleW(nullptr));}
};
std::string Capture(Engine& e,const char* name){
  auto& r=Access::Render(e);Check(r.BeginFrame(),"Begin retained admission image");Access::Session(e).Render(r);
  const auto path=std::filesystem::current_path()/"frame-admission-review"/name;std::filesystem::create_directories(path.parent_path());
  Check(r.Capture(path.wstring()) && r.EndFrame(false),"Capture retained admission image");
  std::ifstream in(path,std::ios::binary);Check(bool(in),"Read native capture");return {std::istreambuf_iterator<char>(in),{}};
}
void LoadingCoverage(Engine& e){
  auto& r=Access::Render(e);
  const auto saved=Access::Session(e).State().Save();
  const auto draw=[&](bool stage){
    Check(r.BeginFrame(),"Begin loading coverage");
    if(stage)Access::DrawChronicles(e);
    else ui::RenderLoading(r,ui::LoadingStage::Chronicles);
    std::vector<std::uint8_t> pixels;
    Check(r.CapturePixels(pixels) && r.EndFrame(false),"Read opaque loading image");
    return pixels;
  };
  const auto plain=draw(false);
  Check(!plain.empty() && plain==draw(true),"World leaked through loading art");
  Check(r.ShadowCacheStats().rebuilds==1,"Loading did not populate static shadows");
  Check(Access::Session(e).State().Save()==saved,"Chronicles changed game state");
}
void TimingAndImages(Engine& e){
  EmptyInput(e);Ready(e);Access::Tick(e,0); // Warm scene/shaders before comparison.
  Check(Access::Render(e).ShadowCacheStats().hits==1,"First view rebuilt unchanged static shadows");
  const auto saved=Access::Session(e).State().Save();const auto image=Capture(e,"before.png");
  std::ofstream csv("frame-admission-review/controlled-delay.csv");csv<<"early_admission,repeat,pre_input_wait_ms,input_to_present_ms\n";
  double before=0,after=0;
  for(int repeat=0;repeat<2;++repeat){const std::array<bool,2> order{repeat!=0,repeat==0};for(bool early:order){
    Drain();Fence fence(e);
    Worker completion{std::thread([event=fence.handle]{Sleep(80);SetEvent(event);})};
    const auto start=Clock::now();if(early)Ready(e);const auto sampled=Clock::now();
    Access::Tick(e,0);const auto finished=Clock::now();
    fence.Complete();
    const double wait=std::chrono::duration<double,std::milli>(sampled-start).count();
    const double age=std::chrono::duration<double,std::milli>(finished-sampled).count();
    csv<<early<<','<<repeat<<','<<wait<<','<<age<<'\n';
    (early?after:before)+=age;
    Check(Access::Session(e).State().Save()==saved,"Admission changed simulation/save state");
  }}
  // Avoid host-scheduler-sensitive latency thresholds. Event accounting and
  // wake-order assertions below establish correctness; the timings are evidence.
  std::cout<<"Controlled 80 ms event delay: mean input-to-Present legacy="<<before/2<<" ms; pre-input admission="<<after/2<<" ms\n";
  Ready(e);Check(image==Capture(e,"after.png"),"Admission changed retained world/HUD pixels");
  const auto& profile=Access::Profile(e);Check(profile.InputAge(false).count==5 && profile.InputAge(false).maximum>0,"Actual Tick CPU-age recording missing");
  std::ofstream report("frame-admission-review/presentation-profile.txt");report<<e.ExecutionDiagnostics();profile.Write(report);
}
void WorldEntryLifecycle(Engine& e){
  auto& r=Access::Render(e);auto& w=Access::Window(e);auto& game=Access::Session(e);
  const auto expected=Capture(e,"entry-reference.png");
  const auto frame=r.GpuFrame();const auto saved=game.State().Save();
  const auto deadline=Clock::now()+std::chrono::seconds(10);
  const auto advance=[&]{
    Drain();Check(Clock::now()<deadline,"World entry stalled");Access::Advance(e);
    Check(game.State().Save()==saved,"World entry advanced simulation or changed save");
  };
  Access::StartEntry(e);
  while(r.WorldEntryImage()==Renderer::EntryImage::None)advance();
  Check(r.WorldEntryImage()==Renderer::EntryImage::Submitted && r.GpuFrame()==frame+1,"Entry needs one selected world frame");
  {
    Fence fence(e,true);
    Check(PostMessageW(w.GetHandle(),WM_ENTERSIZEMOVE,0,0)!=FALSE,"Post modal during latest image");
    Access::Advance(e);
    Check(Access::Wakes(e)==1 && Access::Entering(e) && r.WorldEntryImage()==Renderer::EntryImage::Submitted,
          "Free producer slot was mistaken for a completed image");
    Drain();Check(w.ConsumeClockInterruption(),"Entry swallowed modal message");
    PostMessageW(w.GetHandle(),WM_EXITSIZEMOVE,0,0);
    fence.Release();
  }
  while(Access::Entering(e))advance();
  Check(Access::Reset(e) && r.GpuFrame()==frame+1 && r.WorldEntryImage()==Renderer::EntryImage::None,
    "Entry replayed a frame or missed clock resynchronization");
  Check(Capture(e,"entry-after.png")==expected,"Entry changed retained HUD/world pixels");
  // A resize between the fence and the pump must retire the old image.
  Access::StartEntry(e);
  while(r.WorldEntryImage()!=Renderer::EntryImage::Ready)advance();
  const auto submitted=r.GpuFrame();
  RECT bounds{};Check(GetWindowRect(w.GetHandle(),&bounds)!=FALSE,"Hidden bounds");
  const int width=bounds.right-bounds.left,height=bounds.bottom-bounds.top;
  const auto resize=[&](int extra){
    Check(SetWindowPos(w.GetHandle(),nullptr,0,0,width+extra,height+extra,SWP_NOZORDER|SWP_NOMOVE|SWP_NOACTIVATE)!=FALSE,"Resize hidden entry window");
    Drain();
  };
  resize(80);advance();
  Check(Access::Resizes(e)==1 && r.WorldEntryImage()==Renderer::EntryImage::None && Access::Entering(e),"Resized image was presented stale");
  while(Access::Entering(e))advance();
  Check(r.GpuFrame()==submitted+1 && r.ValidateDebugMessages(),"Resize failed to rebuild exactly one world image");
  resize(0);Ready(e);
}
void InputDuringWait(Engine& e){
  Drain();EmptyInput(e);auto& game=Access::Session(e);KeyTransitions queued;KeyWindow events(queued);Drain();
  const auto saved=game.State().Save();const auto frames=Access::Render(e).GpuFrame();
  Fence fence(e);const auto hwnd=events.hwnd;
  Worker message{std::thread([hwnd]{Sleep(20);PostMessageW(hwnd,WM_APP+42,1,0);PostMessageW(hwnd,WM_APP+42,0,0);})};
  Check(!Access::Prepare(e),"Pending completion was treated as available");
  Check(game.State().Save()==saved && Access::Render(e).GpuFrame()==frames && !Access::Controls(e).Pressed(VK_SPACE),"Waiting consumed input or advanced gameplay/rendering");
  message.thread.join();Drain();
  // The key pair is retained in the accumulator until capacity is acquired.
  fence.Release();Ready(e);
  Input::Frame input;input.focused=true;input.nativeKeys=true;input.width=Access::Render(e).Width();input.height=Access::Render(e).Height();
  input.keys=queued.Consume();Access::Controls(e).Update(input);
  Check(Access::Controls(e).Pressed(VK_SPACE) && Access::Controls(e).Released(VK_SPACE),"Between-wait tap was lost");
  Access::Tick(e,.016);Check(game.State().Height()>0,"Fresh input did not reach actual jump mechanics");
  input.keys=queued.Consume();Access::Controls(e).Update(input);Check(!Access::Controls(e).Pressed(VK_SPACE),"Accepted tap was replayed");
  Check(e.ExecutionDiagnostics().find("Pre-input GPU capacity waits / message wakes / seconds: 0 /")==std::string::npos,"Admission wait accounting missing");
}
void CancellationAndProtocol(Engine& e){
  auto& r=Access::Render(e);auto& w=Access::Window(e);auto& game=Access::Session(e);Drain();
  for(UINT message:{WM_KILLFOCUS,WM_ENTERSIZEMOVE,WM_EXITSIZEMOVE}){
    w.ConsumeClockInterruption();w.ConsumeInputCancellation();
    const auto saved=game.State().Save();const auto frame=r.GpuFrame();
    Fence fence(e);PostMessageW(w.GetHandle(),message,0,0);
    Check(!Access::Prepare(e),"Lifecycle message did not interrupt GPU wait");Drain();
    Check(w.ConsumeClockInterruption() && w.ConsumeInputCancellation(),"Wait consumed focus/modal cancellation");
    Check(game.State().Save()==saved && r.GpuFrame()==frame,"Interrupted wait admitted outgoing gameplay");
    game.CancelUiGesture();fence.Release();Ready(e);
  }
  const auto saved=game.State().Save();const auto frame=r.GpuFrame();
  {
    Fence fence(e);PostMessageW(w.GetHandle(),WM_CLOSE,0,0);
    Check(!Access::Prepare(e),"Close did not interrupt capacity wait");Drain();
    Check(!IsWindow(w.GetHandle()) && game.State().Save()==saved && r.GpuFrame()==frame,"Close admitted an extra update/frame");
  }
  Drain();
  Renderer invalid;Check(invalid.PollFrameCapacity()==Renderer::FrameCapacity::Failed,"Uninitialized admission accepted");
  Win32Window hidden;Check(hidden.Create(GetModuleHandleW(nullptr),640,360,L"Admission protocol",false),"Protocol window");
  Renderer nested;Check(nested.Initialize(hidden.GetHandle(),640,360) && nested.PollFrameCapacity()==Renderer::FrameCapacity::Ready,"Idle admission");
  Check(!nested.FrameActive() && nested.BeginFrame(),"Admission started a GPU frame");
  Check(nested.PollFrameCapacity()==Renderer::FrameCapacity::Failed && !nested.EndFrame(false),"Admission allowed a nested active frame");
}
}
int main(int argc,char** argv)try{
  const std::string_view mode=argc==2?argv[1]:"";
  IndexCases();
  if(mode=="--mesh-pages" || mode=="--mesh-pages-reverse" || mode=="--upload-series"){
    MeshComparison(mode=="--upload-series",mode=="--mesh-pages-reverse");return 0;
  }
  if(mode=="--world-entry" || mode=="--cold-entry" || mode=="--direct-entry"){
    Engine engine;Check(engine.Initialize(GetModuleHandleW(nullptr),1920,1080,false,false),"Hidden entry engine");
    EntryTrial(engine,mode!="--direct-entry",mode=="--world-entry");return 0;
  }
  Check(argc==1,"Expected --world-entry, --cold-entry, --direct-entry, --mesh-pages, --mesh-pages-reverse or --upload-series");
  Engine engine;Check(engine.Initialize(GetModuleHandleW(nullptr),960,540,false,false),"Hidden admission engine");
  engine.ProfileSession(L"frame-admission-review/unused-session.txt");
  LoadingCoverage(engine);TimingAndImages(engine);WorldEntryLifecycle(engine);InputDuringWait(engine);CancellationAndProtocol(engine);
  std::cout<<"PASS: pre-input GPU admission, message/close/focus/modal wake, retained key tap, exact world pixels, CPU-age accounting and idle protocol\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
