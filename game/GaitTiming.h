#pragma once
#include <algorithm>
#include <cmath>
#include <array>

namespace animation {
// A lateral run turns the foot tracks towards travel while the chest can
// continue aiming. Separating feet in the chest's X axis prevents the trailing
// foot passing the leading foot and causes both knee collision and deep crouch.
inline float TravelHeading(const std::array<float,4>& weights,float run) {
  const float lateral=weights[3]-weights[2];
  const float longitudinal=weights[0]+weights[1];
  const float amount=std::clamp(longitudinal+std::abs(lateral),0.f,1.f);
  return std::clamp(std::atan2(lateral,longitudinal),-1.18f,1.18f)*
    (.55f+.45f*std::clamp(run,0.f,1.f))*amount;
}
struct GaitTiming { float stride,stance,period,swing,reach,run; };
inline GaitTiming TravelGait(float speed) {
  speed=std::isfinite(speed)?std::max(0.f,speed):0;
  const float t=std::clamp((speed-1.8f)/3.4f,0.f,1.f);
  const float blend=t*t*(3-2*t);
  // Full left/right cycle, in metres. At 1.4 m/s: ~116 steps/min;
  // at 7 m/s: ~200. Fast running gains flight time instead of accelerating
  // the same short, crouched walk cycle to more than four contacts a second.
  const float stride=1.45f+2.75f*blend;
  const float stance=.62f-.42f*blend;
  const float period=stride/std::max(.7f,speed);
  return {stride,stance,period,std::clamp(period*(1-stance),.19f,.56f),stride*stance*.5f,blend};
}
}
