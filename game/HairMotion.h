#pragma once
#include "game/Motion.h"

namespace animation {
// Offsets in head-local metres. Mid-length follows the skull first, then
// feeds a slower tip. The renderer only consumes snapshots of these values.
struct HairPose {
  float side=0,back=0,lift=0,tipSide=0,tipBack=0,tipLift=0;
};
class HairMotion {
  HairPose pose_{},velocity_{};
  float previousYaw_=0;
  bool tracking_=false;
public:
  void Reset() {*this={};}
  const HairPose& Pose() const {return pose_;}
  void Update(float dt,float yaw,float speed=0,float acceleration=0,float vertical=0,
              float landing=0,float bank=0,float hit=0) {
    if(!std::isfinite(dt) || dt<=0)return;
    if(dt>.1f || !std::isfinite(yaw)) {Reset();return;}
    const auto signedUnit=[](float value){return std::isfinite(value)?std::clamp(value,-1.f,1.f):0.f;};
    const float turn=tracking_?signedUnit(std::remainder(yaw-previousYaw_,motion::tau)/(dt*5.f)):0;
    previousYaw_=yaw;tracking_=true;
    const float flow=std::max(0.f,signedUnit(speed/7.f)),rise=signedUnit(vertical/6.f);
    const float side=.045f*turn-.022f*signedUnit(bank)+.018f*signedUnit(hit);
    const float back=.052f*flow+.024f*signedUnit(acceleration/45.f)+.014f*std::abs(turn);
    const float lift=.018f*flow+.021f*std::max(0.f,-rise)-.012f*signedUnit(landing);
    // Bound integration error for the coupled springs on a long frame.
    const int steps=std::clamp(int(std::ceil(dt*120.f)),1,12);
    const float h=dt/steps;
    for(int i=0;i<steps;++i) {
      const auto bend=[&](float& mid,float& rate,float& tip,float& tipRate,float target){
        const float start=mid;
        motion::Spring(mid,rate,target,29.f,h);
        motion::Spring(tip,tipRate,(start+mid)*.5f,17.f,h);
      };
      bend(pose_.side,velocity_.side,pose_.tipSide,velocity_.tipSide,side);
      bend(pose_.back,velocity_.back,pose_.tipBack,velocity_.tipBack,back);
      bend(pose_.lift,velocity_.lift,pose_.tipLift,velocity_.tipLift,lift);
    }
  }
};
}
