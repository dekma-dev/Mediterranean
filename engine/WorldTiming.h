#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include "engine/GpuObservation.h"

namespace diagnostics {
// A presentation interval includes the previous frame's work, VSync and
// the wait for capacity before the next input sample. Do not charge that
// interval to the next frame, or use the simulation's clamped delta here.
class WorldTiming {
public:
  struct Sample {
    double interval=0,update=0,audio=0,draw=0,present=0,capacity=0;
    float x=0,z=0;
    std::uint64_t frame=0;
  };
  void Interrupt() { *this={}; }
  void Submitted(float x,float z,const std::array<double,5>& phases,std::uint64_t frame=0) {
    pending_={0,phases[0],phases[1],phases[2]+phases[3],phases[4],0,x,z,frame};
    hasPending_=true;
  }
  void Admit(double wallMs,double waitMs) {
    if(!hasPending_)return;
    hasPending_=false;
    if(!std::isfinite(wallMs) || wallMs<=0)return;
    pending_.interval=wallMs;
    pending_.capacity=waitMs;
    if(wallMs>=50) {lastHitch_=pending_;hitchGpu_={};++hitches_;}
    peak_=std::max(peak_,wallMs);
    sum_+=wallMs;++frames_;
    if(sum_>=1000) {
      fps_=1000.*frames_/sum_;
      visiblePeak_=peak_;
      peak_=sum_=0;frames_=0;
    }
  }
  // Resolve the LAST reported hitch only. A query can arrive several
  // presents late and a new hitch may have superseded it by then.
  void Resolve(const GpuObservation& observation) {
    if(observation.frame && observation.frame==lastHitch_.frame)hitchGpu_=observation;
  }
  const GpuObservation& HitchGpu() const {return hitchGpu_;}
  double Fps() const {return fps_;}
  double Peak() const {return visiblePeak_;}
  unsigned Hitches() const {return hitches_;}
  const Sample& LastHitch() const {return lastHitch_;}
private:
  bool hasPending_=false;
  Sample pending_{},lastHitch_{};
  GpuObservation hitchGpu_{};
  double fps_=0,visiblePeak_=0,peak_=0,sum_=0;
  unsigned frames_=0,hitches_=0;
};
}
