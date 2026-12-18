#pragma once
#include "game/Animation.h"

namespace animation {
// The atlas is in armature space. It never writes actor transforms, hit
// windows or world anchors. Non-hero actors retain the generic clip graph.
struct HeroPerformance {
  hero::Pose pose{};
  std::array<DirectX::XMFLOAT3,2> step{},tuck{};
  float weight=0,action=0,arms=0,flight=0;
};

inline HeroPerformance Perform(const Sample& s,float ballisticPhase) {
  using A=hero::Action;
  HeroPerformance result;
  if(!s.authoredGait || s.heroStyle<0 || s.heroStyle>=4)return result;
  const auto take=[&](A action)->const hero::Clip& {return hero::Get(s.heroStyle,action);};
  auto& pose=result.pose;
  const auto& idle=take(A::Idle);
  // The breathing clock wraps every two turns. Fit two complete idle
  // cycles to that period so long rests never jump over the loop seam.
  pose=idle.At(s.authoredClock*1.8f/motion::tau);
  constexpr A walk[]={A::Walk,A::Back,A::WalkLeft,A::WalkRight};
  constexpr A run[]={A::Run,A::RushBack,A::Left,A::Right};
  float moving=0;
  for(float w:s.gaitWeights)moving+=Unit(w);
  float sum=std::max(0.f,1-moving);
  for(unsigned i=0;i<4;++i) {
    const float w=Unit(s.gaitWeights[i]);
    if(w<=0)continue;
    const auto planted=[&](A gait) {
      const auto& clip=take(gait);
      return clip.At(s.authoredPhase+clip.Marker(0));
    };
    sum+=w;
    pose=hero::Blend(pose,hero::Blend(planted(walk[i]),planted(run[i]),Unit(s.runBlend)),w/sum);
  }

  const float air=Unit(s.air);
  const float recovery=s.armLandingSeconds;
  result.flight=air*(1-Unit(s.extendedFall))*(1-Unit(s.departure));
  // Hands remain airborne after the feet have extended for touchdown.
  // The arm clock also distinguishes a second jump from its previous landing.
  const float upperFlight=s.flightArms>=0?Unit(s.flightArms)*(1-Unit(s.extendedFall)):result.flight;
  if(result.flight>0 || upperFlight>0) {
    const auto& jump=take(A::Jump);
    const float lift=jump.Marker(0),apex=jump.Marker(1),touch=jump.Marker(2);
    const float t=recovery>=0?touch+Unit(recovery/.42f)*(1-touch):
      ballisticPhase<.5f?lift+2*ballisticPhase*(apex-lift):apex+(2*ballisticPhase-1)*(touch-apex);
    auto airborne=jump.At(t);
    // Subtract the demonstration rig's ascent. Gravity already moved the actor.
    const float heave=std::max(0.f,airborne.shift.y);
    airborne.shift.y-=heave;
    for(unsigned i=0;i<2;++i) {
      result.tuck[i]=airborne.side[i].foot;
      result.tuck[i].y-=heave;
    }
    pose=hero::Blend(pose,airborne,upperFlight);
  }

  // A raised guard comes from the same hero rig as the returning cut.
  // Blending to a second rig's upside-down carry crossed the quaternion
  // half-turn and flipped the sword near the end of a quiet recovery.
  const float ready=Unit(s.authoredReady)*(1-Unit(s.authoredStrikeWeight));
  if(ready>0) {
    const auto& guard=take(A::Ward);
    pose=hero::Blend(pose,guard.At(guard.Marker(1)),.55f*ready*(1-upperFlight)*(1-.55f*Unit(moving)));
  }
  const float stroke=Unit(s.authoredStrikeWeight);
  const auto& neutral=idle.keys.front();
  const auto advance=[&](const hero::Pose& next,float w) {
    pose=hero::Blend(pose,next,w);
    result.action+=(1-result.action)*w;
    for(unsigned i=0;i<2;++i) {
      using namespace DirectX;
      const auto delta=XMVectorSubtract(XMLoadFloat3(&next.side[i].foot),XMLoadFloat3(&neutral.side[i].foot));
      XMStoreFloat3(&result.step[i],XMVectorLerp(XMLoadFloat3(&result.step[i]),delta,w));
    }
  };
  if(stroke>0 && DirectX::XMVectorGetX(DirectX::XMVector4LengthSq(DirectX::XMLoadFloat4(&s.heroStroke.weapon)))>.99f)advance(s.heroStroke,stroke);
  if(s.reaction>=A::EvadeLeft && s.reaction<A::Count && s.reactionAge>=0) {
    const auto& response=take(s.reaction);
    const float t=s.reactionAge/response.Seconds();
    if(t<1) {
      const float envelope=SmoothStep(t/response.Marker(0))*(1-SmoothStep((t-response.Marker(2))/(1-response.Marker(2))));
      advance(response.At(t),envelope*(1-.85f*stroke)*(1-air));
    }
  }
  const float priority=Unit(s.authoredBlend)*(1-Unit(std::max(s.dash,s.dashBrake)))*
    (1-Unit(std::max(s.cast,s.action.open))*(1-stroke));
  result.weight=priority*(.72f+.21f*result.action-.16f*Unit(moving)*(1-result.action)-.10f*ready);
  // Preserve the cross-body paths of backhands, sweeps and return cuts.
  result.arms=priority*(1-.88f*Unit(s.heroTechnique)*stroke);
  return result;
}
}
