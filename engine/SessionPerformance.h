#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <ostream>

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
  struct Worst {std::uint64_t frame=0;bool menu=false;double interval=0;Phases phases{};};
  // The next frame's start closes the preceding frame's wall interval. Pair
  // that interval with the preceding work, not the work about to execute.
  void Begin(double interval){if(pending_)Record(interval,pendingPhases_,pendingMenu_);pending_=false;}
  void Finish(const Phases& phases,bool menu){pendingPhases_=phases;pendingMenu_=menu;pending_=true;}
  void Interrupt(){pending_=false;}
  void Record(double interval,const Phases& phases,bool menu){
    if(!std::isfinite(interval) || interval<0 || std::any_of(phases.begin(),phases.end(),[](double x){return !std::isfinite(x)||x<0;}))return;
    ++frames_;auto& group=groups_[menu?1:0];group[0].Add(interval);
    double work=0;for(unsigned i=0;i<phases.size();++i){group[i+1].Add(phases[i]);work+=phases[i];}group[6].Add(work);
    Worst sample{frames_,menu,interval,phases};
    for(auto& entry:worst_)if(sample.interval>entry.interval)std::swap(sample,entry);
  }
  std::uint64_t Frames()const{return frames_;}
  const Distribution& Intervals(bool menu)const{return groups_[menu?1:0][0];}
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
  }
private:
  std::array<std::array<Distribution,7>,2> groups_{};
  std::array<Worst,24> worst_{};
  std::uint64_t frames_=0;
  Phases pendingPhases_{};
  bool pending_=false,pendingMenu_=false;
};
}
