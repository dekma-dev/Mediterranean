#include "engine/FramePacing.h"
#include "engine/FrameClock.h"
#include "engine/WorldTiming.h"
#include "engine/SessionPerformance.h"
#include "platform/FrameWait.h"
#include "platform/MessagePump.h"
#include <iostream>
#include <stdexcept>
#include <thread>
#include <limits>
#include <sstream>

namespace {
void Check(bool v,const char* why){if(!v)throw std::runtime_error(why);}
void Policy(){
  diagnostics::WorldTiming travel;
  travel.Admit(5000,1000);
  for(int i=0;i<50;++i){
    travel.Submitted(69,82,{1,2,3,4,5});travel.Admit(20,1);
  }
  Check(travel.Fps()==50 && travel.Peak()==20 && !travel.Hitches(),"Invalid FPS window or initial load hitch");
  travel.Submitted(-68,74,{6,7,8,9,10});travel.Admit(140,99);travel.Admit(300,25);
  const auto hitch=travel.LastHitch();
  Check(travel.Hitches()==1 && hitch.interval==140 && hitch.capacity==99 && hitch.x==-68 && hitch.z==74 &&
    hitch.draw==17 && hitch.update==6 && hitch.present==10 && hitch.audio==7,"Lost previous frame phases or double counted a hitch");
  travel.Submitted(2,3,{},907);travel.Admit(85,1);
  travel.Resolve({906,14});Check(!travel.HitchGpu().frame,"An adjacent query was assigned to the hitch");
  travel.Resolve({907,76});travel.Resolve({905,3});
  Check(travel.HitchGpu().milliseconds==76,"Out-of-order GPU query erased the correct hitch");
  travel.Submitted(-10,14,{},914);travel.Admit(110,0);travel.Resolve({907,76});
  Check(!travel.HitchGpu().frame,"Stale result attributed to new hitch");
  travel.Submitted(0,0,{});travel.Interrupt();travel.Admit(3000,0);
  travel.Resolve({914,12});Check(!travel.HitchGpu().frame,"Hitch crossed a focus change");
  Check(!travel.Hitches() && !travel.Fps(),"Travel metrics kept a suspended window");
  travel.Submitted(4,6,{},42);travel.Admit(78,54,41);
  travel.Resolve({42,8});
  Check(!travel.HitchGpu().frame && travel.LastHitch().frame==42,"Adjacent GPU query replaced blocked submission");
  travel.Resolve({41,65});
  Check(travel.HitchGpu().milliseconds==65 && travel.LastHitch().capacityFrame==41,"Missed blocking submission");
  travel.Resolve({43,27});travel.Submitted(4,6,{},44);travel.Admit(68,31,43);
  Check(travel.HitchGpu().milliseconds==27,"Lost early completion");
  diagnostics::SessionPerformance stalls;
  stalls.Finish({},false);stalls.Begin(78,54,41);stalls.RecordGpu({42,8});
  Check(!stalls.LongestWait().gpu.frame,"Session charged the adjacent frame");
  stalls.RecordGpu({41,65});
  Check(stalls.LongestWait().gpu.milliseconds==65 && stalls.LongestWait().frame==1,"Session lost blocking frame");
  stalls.Finish({},true);stalls.Begin(120,90,45);stalls.Interrupt();stalls.RecordGpu({45,101});
  Check(!stalls.LongestWait().gpu.frame && stalls.LongestWait().menu,"Reused query id after interrupt");
  diagnostics::SessionPerformance metrics;
  for(unsigned i=0;i<100;++i)metrics.Record(i==99?123.5:16.667,{1,2,3,4,5},false);
  metrics.Record(33.334,{1,2,3,4,5},true);metrics.Record(-1,{1,2,3,4,5},false);
  Check(metrics.Frames()==101 && metrics.Intervals(false).over50==1 && metrics.Intervals(true).count==1 && metrics.Intervals(false).Quantile(.95)==16.75,"Session distributions lost a stall or mixed menu/world samples");
  diagnostics::SessionPerformance paired;
  paired.Begin(2000);paired.Finish({90,1,2,3,4},false);paired.Begin(101);
  paired.Finish({1,2,3,4,5},true);paired.Interrupt();paired.Begin(5000);
  Check(paired.Frames()==1 && paired.Intervals(false).maximum==101 && paired.Intervals(true).count==0,"Profiling misattributed a stall or retained a focus gap");
  paired.RecordPresentation({120,3,7,125},false);paired.RecordPresentation({0,2,4,0},true);
  paired.RecordPresentation({0,8,2,0},false);paired.RecordPresentation({-1,2,4,0},false);
  paired.RecordPresentation({0,2,std::numeric_limits<double>::quiet_NaN(),0},false);
  Check(paired.InputAge(false).count==1 && paired.InputAge(false).maximum==7 && paired.InputAge(true).maximum==4,
    "Pre-input GPU wait polluted CPU frame age or invalid sample was accepted");
  std::string area="NORTHERN PIER";
  diagnostics::SceneCost cost{{.1,.2,.3,.4,3.},2.,18,114};
  paired.FinishWorld({1,2,3,4,5},area,53,100,2,187,cost);
  area.clear();paired.Begin(128);
  paired.FinishWorld({1,2,3,4,5},"NORTHERN PIER",54,101,0,184);paired.Begin(12);
  paired.FinishWorld({1,2,3,4,5},"DISCARDED",0,0,0,1);paired.Interrupt();paired.Begin(4000);
  paired.Finish({1,2,3,4,5},true);paired.Begin(180);
  std::ostringstream report;paired.Write(report);
  Check(report.str().find("NORTHERN PIER / 2 / 70.000 / 128.000 / 1 / 1 / 2")!=std::string::npos &&
    report.str().find("2 / NORTHERN PIER / 53.000 / 100.000 / 2 / 187")!=std::string::npos &&
    report.str().find("DISCARDED")==std::string::npos,"Lost stall location, retained a focus gap or leaked menu time into a district");
  Check(report.str().find("2 / 0.100 / 0.200 / 0.300 / 0.400 / 3.000 / 2.000 / 18 / 114")!=std::string::npos,
    "Wrong slow-frame scene breakdown");
  Check(report.str().find("GPU capacity before input: 1 / 120.000")!=std::string::npos &&
    report.str().find("Present return is not photon latency")!=std::string::npos,"CPU-age report missing separate waits/measurement limits");
  execution::FrameClock raw(1000);raw.Sample(0,true);const auto stalled=raw.Sample(150,true);
  Check(stalled.seconds==.05 && stalled.wallSeconds==.15,"Frame clamp concealed actual stall duration from diagnostics");
  for(unsigned hz:{30u,60u}){
    execution::FramePacing pacer(1000000);execution::FrameClock clock(1000000);
    clock.Sample(0,true);unsigned frames=0;
    for(std::int64_t t=0;t<2000000;t+=100){
      if(pacer.Remaining(t,hz)>0)continue;
      clock.Sample(t,true);pacer.Admit(t);++frames;
    }
    Check(frames==hz*2,"Messages bypassed the FPS ceiling or phase drifted");
    Check(std::abs(clock.Stats().gameSeconds-(2.0-1.0/hz))<.0002,"Pacing lost elapsed simulation time");
    Check(pacer.Remaining(9000000,hz)==0,"Long stall retained old deadline");pacer.Admit(9000000);
    Check(pacer.Remaining(9000001,hz)>.9/hz,"Long stall produced a catch-up render burst");
    pacer.Reset();Check(pacer.Remaining(20000000,hz)==0,"Focus resume retained waiting debt");
    pacer.Admit(20000000);Check(pacer.Remaining(20000001,hz==30?60:30)==0,"Changing screen rate retained old deadline");
    Check(pacer.Remaining(1,hz)==0,"Backward clock retained a future deadline");
  }
  execution::FramePacing late(1000);late.Remaining(100,50);late.Admit(100);
  Check(late.Lateness(115)==0 && std::abs(late.Lateness(145)-.025)<1e-9,"Deadline lateness includes an early frame or loses a stall");
  late.Reset();Check(late.Lateness(200)==0,"Reset kept stale deadline diagnostics");
}
void Native(){
  LARGE_INTEGER frequency{},start{},now{};QueryPerformanceFrequency(&frequency);
  platform::FrameWait wait;
  MSG message{};PeekMessageW(&message,nullptr,0,0,PM_NOREMOVE);
  const DWORD owner=GetCurrentThreadId();
  std::thread wake([owner]{Sleep(15);PostThreadMessageW(owner,WM_APP+9,0,0);});
  QueryPerformanceCounter(&start);const auto result=wait.Wait(.5);QueryPerformanceCounter(&now);wake.join();
  Check(result!=WAIT_FAILED && double(now.QuadPart-start.QuadPart)/frequency.QuadPart<.4,"Frame timer blocked window messages");
  Check(PeekMessageW(&message,nullptr,WM_APP+9,WM_APP+9,PM_REMOVE)!=FALSE,"Frame wait consumed input");
  for(unsigned hz:{60u,30u}){
    execution::FramePacing pacer(frequency.QuadPart);QueryPerformanceCounter(&start);
    unsigned frames=0,waits=0;double elapsed=0;
    while(true){
      platform::PumpMessages();QueryPerformanceCounter(&now);elapsed=double(now.QuadPart-start.QuadPart)/frequency.QuadPart;
      if(elapsed>=1.2)break;
      const double remaining=pacer.Remaining(now.QuadPart,hz);
      if(remaining>0){Check(wait.Wait(remaining)!=WAIT_FAILED,"Native timer wait");++waits;continue;}
      pacer.Admit(now.QuadPart);++frames;
    }
    Check(frames<=unsigned(std::ceil(elapsed*hz))+1 && frames>=hz/2 && waits>=frames/2,"Native pacing unbounded or did not sleep");
    std::cout<<"Native limit "<<hz<<" Hz: "<<frames<<" frames / "<<elapsed<<" seconds / "<<waits<<" waits\n";
  }
}
}
int main()try{Policy();Native();std::cout<<"PASS: bounded cadence, input wake, no catch-up burst and preserved wall-time admission\n";}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
