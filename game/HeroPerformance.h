#pragma once
#include "game/Animation.h"

namespace animation {
// The atlas is in armature space. It never writes actor transforms, hit
// windows or world anchors. Non-hero actors retain the generic clip graph.
struct HeroPerformance {
  hero::Pose pose{};
  std::array<DirectX::XMFLOAT3,2> step{},tuck{};
  float weight=0,action=0,arms=0,flight=0,cover=0,counter=0;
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
      const float phase=s.authoredPhase+clip.Marker(0);
      auto step=clip.At(phase);
      // The load trails the shoulder. Take a second sample of the same
      // wrapped stride, independent of display rate or previous render pass.
      // Drive the shoulder/hip counter-rotation from the foot lock clock.
      using namespace DirectX;
      const float runWeight=Unit(s.runBlend);
      const float pace=(.27f+.73f*runWeight)*(i==0?1.f:i==1?-.60f:.30f);
      const float cycle=motion::tau*s.authoredPhase;
      // The forward sprint's boot reaches ahead before the planted marker.
      // Bring the opposite elbow through at the catch, while leaving the
      // landing, pelvis and vertical chest channels on their own phase.
      const float advance=i==0?.266f*runWeight:0.f;
      const float armPhase=phase+advance;
      const float armCycle=cycle+motion::tau*advance;
      if(advance>0) {
        const auto arms=clip.At(armPhase);
        for(unsigned side=0;side<2;++side) {
          step.side[side].reach=arms.side[side].reach;
          step.side[side].elbow=arms.side[side].elbow;
        }
        step.weapon=arms.weapon;
        step.guard=arms.guard;
        step.chest.y=arms.chest.y;
      }
      const float swing=std::sin(armCycle-2.02f)*pace;
      const float loadStep=std::cos(2*(cycle-.46f))*std::abs(pace);
      step.chest.y+=.064f*swing;
      step.pelvis.y-=.031f*swing;
      step.chest.z-=.012f*std::cos(cycle-.39f)*std::abs(pace);
      step.chest.x+=.018f*loadStep;
      const auto trail=clip.At(armPhase-(.047f+.030f*runWeight));
      // Filter the loaded arm on the cyclic take, centred between shoulder
      // and wrist times. The same sample is used at 30 and 144 Hz.
      const auto middle=clip.At(armPhase-(.0235f+.015f*runWeight));
      // Spread the catch over the time the shoulder brakes the forearm.
      // Only the looping upper-body take can sample across the stride seam.
      const float brake=runWeight*(i==0?.64f:.25f);
      const auto eased=hero::Blend(clip.At(armPhase-.115f),clip.At(armPhase+.038f),.5f);
      for(unsigned side=0;side<2;++side) {
        auto& arm=step.side[side];
        const auto& past=trail.side[side];
        const float load=side?.49f:.34f;
        const auto delayed=XMVectorLerp(XMLoadFloat3(&arm.reach),XMLoadFloat3(&past.reach),load);
        const auto guided=XMVectorLerp(delayed,XMLoadFloat3(&middle.side[side].reach),.44f*runWeight);
        XMStoreFloat3(&arm.reach,XMVectorLerp(guided,XMLoadFloat3(&eased.side[side].reach),brake));
        // The elbow leads, the wrist follows a lower arc through passing.
        const float follow=std::sin(armCycle-2.28f)*pace*(side?-1.f:1.f);
        const float extension=side?.033f:.049f;
        arm.reach.z+=extension*follow;
        arm.reach.y+=extension*(.38f*follow-.24f*loadStep);
        const auto pole=XMVectorLerp(XMLoadFloat3(&arm.elbow),XMLoadFloat3(&past.elbow),.20f);
        XMStoreFloat3(&arm.elbow,XMVector3Normalize(XMVectorLerp(pole,XMLoadFloat3(&eased.side[side].elbow),.57f*brake)));
      }
      auto blade=XMQuaternionSlerp(XMLoadFloat4(&step.weapon),XMLoadFloat4(&trail.weapon),.65f);
      if(s.heroStyle==0) {
        // A running arm reverses ahead of the blade. Spread the load
        // across a longer arc at the point than at the hand. Sample the
        // wrapped take so pauses and multiple render passes agree.
        const float strideLoad=(i==0?1.f:.21f)*runWeight;
        if(strideLoad>0) {
          const auto trailing=clip.At(armPhase-.146f);
          const auto late=XMQuaternionSlerp(XMLoadFloat4(&trail.weapon),XMLoadFloat4(&trailing.weapon),.55f);
          blade=XMQuaternionSlerp(blade,late,.54f*strideLoad);
          auto& swordArm=step.side[1];
          const auto middleReach=XMLoadFloat3(&swordArm.reach);
          const auto follow=XMLoadFloat3(&trail.side[1].reach);
          XMStoreFloat3(&swordArm.reach,XMVectorLerp(middleReach,follow,.26f*strideLoad));
        }
        // A heavy sword travels closer to the hip as the elbow draws back.
        // The blade pitches later than the wrist, without breaking the grip.
        const float carry=(i==0?1.f:i==1?.28f:.18f)*runWeight*(1-.74f*Unit(s.authoredReady));
        const float back=.5f+.5f*std::cos(armCycle-4.19f);
        step.side[1].reach.z-=.126f*back*carry;
        step.side[1].reach.y-=.041f*back*carry;
        step.side[1].reach.x+=.026f*back*carry;
        // Clear the leading knee to the outside, not by dropping the
        // point in line with the forearm. The elbow can pump under a
        // quiet guard without the blade nodding on every footfall.
        const float relaxed=1-Unit(s.authoredReady);
        // A loaded wrist resists straightening into a thrust when the
        // forearm swings forwards. The elbow reverses first, then the
        // point crests. Rotate the grip here, before combat and jump
        // blending, so both hands and the hilt see the same motion.
        // Keep a running sword inside the shoulder's lane. The elbow can
        // drive back beside the belt while the weight of the tip keeps
        // the guard trailing. Its crest follows the forward wrist peak.
        const float wristLoad=i==0?runWeight*(.261f+.063f*std::cos(cycle+.33f)):0.f;
        // At a jog the old partial walk blend let the blade lie
        // along the forearm, as if making a thrust. Keep the edge
        // elevated through the back swing. The point reverses after
        // the elbow and the wrist rolls around the existing socket.
        const float jog=i==0?4*runWeight*(1-runWeight):0.f;
        const float lift=relaxed*(.115f+.31f*runWeight+wristLoad+
          jog*(.195f+.056f*std::cos(cycle-3.95f)));
        const float settle=carry*.042f*std::cos(armCycle-4.79f);
        // The tip has more rotational inertia than the fist. Blend two
        // headings on either side of the delayed guard to take the second
        // footfall out of the blade without flattening the wrist arc.
        if(i==0 && carry>0) {
          const auto before=clip.At(armPhase-.205f);
          const auto after=clip.At(armPhase+.059f);
          const auto arc=XMQuaternionSlerp(XMLoadFloat4(&before.weapon),XMLoadFloat4(&after.weapon),.5f);
          blade=XMQuaternionSlerp(blade,arc,.57f*carry);
        }
        const float outside=relaxed*(.177f+.146f*runWeight)+.044f*back*carry
          -(i==0?relaxed*runWeight*(.197f+.052f*std::cos(cycle+.31f)):0.f);
        blade=XMQuaternionMultiply(blade,XMQuaternionRotationRollPitchYaw(settle-lift,outside,0));
        // Carry a long blade by the hip. Let the elbow travel first,
        // the hand clears the belt and the point trails through passing.
        // The complete prop rotates with the grip before any IK is solved.
        const float passing=std::sin(armCycle-.72f);
        step.side[1].reach.x-=carry*(.031f+.015f*back);
        step.side[1].reach.z-=carry*(.049f+.061f*(1-back));
        step.side[1].reach.y+=carry*(.017f-.032f*passing);
        // Keep a yielding elbow on the returning side. The wrist follows
        // an arc near the thigh while the point still carries forward.
        const float pump=std::cos(armCycle-1.15f);
        const float pull=std::sin(armCycle-1.15f);
        step.side[1].reach.z+=carry*(.018f*pump-.041f);
        step.side[1].reach.y+=carry*(.024f*pump-.019f*pull+.009f*pump*pump);
        // Take the peak out of the hand lift. At the high return the
        // original hilt was almost level with the shoulder, folding the
        // elbow until the forearm ran along the blade.
        auto& height=step.side[1].reach.y;
        const float high=height+.390f;
        height-=.41f*carry*(high+std::hypot(high,.072f));
        step.side[1].reach.x+=carry*(-.006f+.003f*pump);
        const auto tucked=XMVector3Normalize(XMVectorSet(.48f+.18f*back,-.66f,-.88f,0));
        XMStoreFloat3(&step.side[1].elbow,XMVector3Normalize(XMVectorLerp(
          XMLoadFloat3(&step.side[1].elbow),tucked,.31f*carry)));
      }
      XMStoreFloat4(&step.weapon,XMQuaternionNormalize(blade));
      XMStoreFloat4(&step.guard,XMQuaternionSlerp(XMLoadFloat4(&step.guard),XMLoadFloat4(&trail.guard),.55f));
      return step;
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
    // A second jump can start with the arms still carrying the landing.
    // On take-off the state retains that contact clock in landingSeconds.
    // Keep the new tuck on its own ballistic clock below.
    const bool departing=recovery<0 && s.armDepartureBlend>0 &&
      s.landingSeconds>=0 && s.landingSeconds<.42f;
    // Subtract the demonstration rig's ascent. Gravity already moved the actor.
    const float heave=std::max(0.f,airborne.shift.y);
    airborne.shift.y-=heave;
    for(unsigned i=0;i<2;++i) {
      result.tuck[i]=airborne.side[i].foot;
      result.tuck[i].y-=heave;
    }
    if(departing) {
      auto carried=jump.At(touch+Unit(s.landingSeconds/.42f)*(1-touch));
      carried.shift.y=std::min(0.f,carried.shift.y);
      airborne=hero::Blend(airborne,carried,Unit(s.armDepartureBlend));
    }
    pose=hero::Blend(pose,airborne,upperFlight);
  }

  // A raised guard comes from the same hero rig as the returning cut.
  // Blending to a second rig's upside-down carry crossed the quaternion
  // half-turn and flipped the sword near the end of a quiet recovery.
  const auto stride=pose;
  const float ready=Unit(s.authoredReady)*(1-Unit(s.authoredStrikeWeight));
  if(ready>0) {
    const auto& guard=take(A::Ward);
    const auto attention=pose.expression;
    pose=hero::Blend(pose,guard.At(guard.Marker(1)),.55f*ready*(1-upperFlight)*(1-.55f*Unit(moving)));
    // A held shield borrows the stance, never a frozen mid-blink.
    pose.expression=attention;
  }
  // Do not interpolate between the ordinary backhand and the paired
  // return. Their weapon bases turn in opposite directions at entry.
  const bool returning=s.heroStyle==0 && s.clash.counter>=0;
  // Rejoin the shared recovery under the fully weighted contact pose,
  // before the weapon controller continues its follow-through past the hit.
  const float stroke=Unit(s.authoredStrikeWeight)*(returning?
    SmoothStep((s.clash.counter-combat::Contact(false))/.06f):1.f);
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
  if(s.heroStyle==0 && (s.clash.guard>0 || s.clash.blockAge<.52f || s.clash.counter>=0)) {
    using C=hero::Cue;
    const auto& pair=hero::Pair();
    const auto between=[&](C from,C to,float t) {
      return pair.Frame(from)+(pair.Frame(to)-pair.Frame(from))*Unit(t);
    };
    const float g=Unit(s.clash.guard);
    const float rebound=1-SmoothStep((s.clash.blockAge-.16f)/.36f);
    result.cover=std::max(g,rebound)*(1-stroke)*(1-air)*
      (returning?1-SmoothStep(s.clash.counter/.12f):1.f);
    if(result.cover>0) {
      // Stop immediately before contact while waiting. Only an absorbed
      // frontal hit may play the stored block and the recoil past it.
      const float raised=between(C::Raise,C::Block,.78f);
      const float frame=rebound>0?between(C::Block,C::Rebound,s.clash.blockAge/.18f)+
        SmoothStep((s.clash.blockAge-.18f)/.34f)*6:raised;
      advance(pair.Intercept(frame),result.cover);
    }
    if(s.clash.counter>=0) {
      const float age=s.clash.counter;
      const float hit=combat::Contact(false),length=combat::Duration(false);
      const float t=Unit(age/hit);
      // Let the shoulder turn during shield recoil. The final keys cover
      // most of the blade arc, so spend more time there while retaining
      // positive angular velocity across the counter's hit marker.
      const float unwind=t+.71f*t*t*(1-t);
      const float frame=age<hit?between(C::Rebound,C::Counter,.40f+.60f*unwind):
        between(C::Counter,C::Recover,(age-hit)/(length-hit));
      result.counter=SmoothStep(age/.105f)*(1-SmoothStep((age-hit-.055f)/(length-hit-.055f)))*(1-air);
      advance(pair.Intercept(frame),result.counter);
    }
  }
  // Keep the planted half of a lateral or retreating gait in charge of
  // the pelvis. A loaded bow or raised staff can hold its aim without
  // suppressing the weight transfer and bounce of the next footfall.
  const float travel=Unit(moving)*(1-air);
  if(travel>0 && result.action>0) {
    using namespace DirectX;
    const auto mix=[&](XMFLOAT3& value,const XMFLOAT3& gait,float w) {
      XMStoreFloat3(&value,XMVectorLerp(XMLoadFloat3(&value),XMLoadFloat3(&gait),travel*result.action*w));
    };
    mix(pose.shift,stride.shift,.86f);
    mix(pose.pelvis,stride.pelvis,.90f);
    mix(pose.drape[0],stride.drape[0],.18f);
    mix(pose.drape[1],stride.drape[1],.37f);
    mix(pose.drape[2],stride.drape[2],.54f);
  }
  const float available=(1-Unit(std::max(s.dash,s.dashBrake)))*
    (1-Unit(std::max(s.cast,s.action.open))*(1-stroke)*(1-result.cover)*(1-result.counter));
  const float priority=available*Unit(s.authoredBlend);
  result.weight=priority*(.72f+.21f*result.action-.16f*Unit(moving)*(1-result.action)-.10f*ready);
  // Preserve the cross-body paths of backhands, sweeps and return cuts.
  // On spawn there is no previous prop pose to blend out. Start on the
  // equipped rig's own idle and accelerate into its gait. Fading through the
  // generic hand basis crossed a quaternion half-turn ~90 ms into the run.
  const float grip=s.authoredEquipment==playerclips::Equipment::None?priority:available;
  result.arms=grip*(1-.88f*Unit(s.heroTechnique)*stroke*(1-result.counter));
  return result;
}
}
