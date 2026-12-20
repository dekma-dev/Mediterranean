#pragma once
#include "engine/WolfAnimation.h"
#include "game/Simulation.h"
#include "game/AuthoredActorMotion.h"
#include "game/QuadrupedContacts.h"
#include "game/BeastPerformance.h"

namespace presentation {
// Presentation only: observes successful navigation, never moves the collider.
struct BeastLocomotion {
 float phase=0,travel=0,speed=0,jaw=0,jawVelocity=0;
 float pitchVelocity=0,rollVelocity=0,liftVelocity=0;
 double clock=0;
 float idleBlend=0,idleVelocity=0;
 float lunge=0,interruptedLift=0,interruptedReach=0;
 BeastPerformance performance;
 QuadrupedContacts feet;
 authored::Gesture gesture{};
 void Reset(unsigned id=0) { *this={};clock=double(id%31)*.137; }

 template<class Height> static authored::Gesture Support(rpg::Vec2 p,float facing,bool wolf,Height height) {
   const float length=wolf?.55f:.46f,width=wolf?.20f:.27f,c=std::cos(facing),s=std::sin(facing);
   const auto at=[&](float x,float z){return height(rpg::Vec2{p.x+c*x+s*z,p.z-s*x+c*z});};
   const float fl=at(-width,length),fr=at(width,length),bl=at(-width,-length),br=at(width,-length);
   authored::Gesture result;
   result.supportPitch=std::clamp(-std::atan2((fl+fr-bl-br)*.5f,2*length),-.38f,.38f);
   result.supportRoll=std::clamp(std::atan2((fr+br-fl-bl)*.5f,2*width),-.30f,.30f);
   result.supportLift=std::clamp((fl+fr+bl+br)*.25f-height(p),-.18f,.18f);
   return result;
 }
 static bool Elite(const rpg::Enemy& e){return e.elite;}
 template<class Enemy> static bool Elite(const Enemy& e){return e.Elite();}
 template<class Enemy> void Place(const Enemy& enemy) {
   performance.Load(gesture.beast,enemy.kind==rpg::EnemyKind::Wolf,Elite(enemy),
     enemy.health>0?enemy.windup:0.f,enemy.WindupDuration());
   const auto ground=Support(enemy.position,enemy.facing,enemy.kind==rpg::EnemyKind::Wolf,rpg::WorldMap::Height);
   gesture.supportPitch=ground.supportPitch;gesture.supportRoll=ground.supportRoll;gesture.supportLift=ground.supportLift;
 }
 DirectX::XMFLOAT3 Mouth(rpg::Vec2 position,float yaw,bool wolf,float time,float attack) const {
   const auto asset=wolf?authored::Asset::Wolf:authored::Asset::Boar;
   const auto rig=authored::Pose(asset,time,phase,attack,travel,gesture);
   const auto p=wolf?authored::quadruped::Point(rig,6,{0,.79f,.956f}):
                       authored::quadruped::Point(rig,1,{0,.78f,1.105f});
   const float c=std::cos(yaw),s=std::sin(yaw);
   return {position.x+c*p.x+s*p.z,rpg::WorldMap::Height(position)+p.y,position.z-s*p.x+c*p.z};
 }
 template<class Enemy> void Update(float dt,const Enemy& enemy,const motion::MovementSample& movement,
             const animation::Sample& animation,float releaseAge,bool active,bool detailed=true,
             rpg::BeastOutcome outcome=rpg::BeastOutcome::None,bool struck=false,const rpg::Vec2* defender=nullptr,float obstruction=-1) {
   feet.count=0;
   if(!std::isfinite(dt)||dt<=0||enemy.health<=0)return;
   dt=std::min(dt,.05f);clock+=dt;
   const bool wolf=enemy.kind==rpg::EnemyKind::Wolf;
   if(gesture.beast.role!=BeastPerformance::Select(wolf,Elite(enemy)))Place(enemy);
   const float distance=std::isfinite(enemy.movementDistance)?std::clamp(enemy.movementDistance,0.f,.85f):0;
   const float targetSpeed=distance/dt;
   // Small integration steps keep the phase matched to the changing clip blend
   // at different frame rates. A stationary collider never advances the stride.
   for(float elapsed=0;elapsed<dt;) {
     const float h=std::min(1.f/240,dt-elapsed);
     const float middle=motion::Ease(speed,targetSpeed,14.f,h*.5f);
     const bool back=movement.forward<-.1f;
     const float reverse=motion::Ease(performance.reverse,back?1.f:0.f,16.f,h*.5f);
     const float stride=BeastPerformance::Stride(gesture.beast.role,BeastPerformance::Bound(middle,wolf),reverse);
     const float step=targetSpeed*h/stride;
     // Retreat has a forward-running clock and its own reversed footwork.
     // Keep the signed phase for the legacy presentation interface.
     phase=std::remainder(phase+step*motion::tau*(back?-1.f:1.f),motion::tau);
     performance.cycle=std::fmod(performance.cycle+step,1.f);
     performance.reverse=motion::Ease(performance.reverse,back?1.f:0.f,16.f,h);
     speed=motion::Ease(speed,targetSpeed,14.f,h);elapsed+=h;
   }
   travel=wolf?authored::wolf::TravelAtSpeed(speed):std::clamp(speed/3.2f,0.f,1.f);
   // Commit the wolf to the warning direction before take-off. A sidestep
   // cannot steer the jump. A boar already covers most of the gap in simulation.
   if(defender && enemy.windup>0 && (!performance.preparing || enemy.windup>(wolf?.235f:.4f))) {
     const auto p=enemy.position;
     const float gap=(defender->x-p.x)*std::sin(enemy.facing)+(defender->z-p.z)*std::cos(enemy.facing);
     const float pitch=gesture.supportPitch;
     const float extension=(Elite(enemy)?1.265f:1.17f)*std::cos(pitch)+(Elite(enemy)?.86f:.67f)*std::sin(pitch);
     lunge=wolf?std::clamp((gap-extension-.22f)/std::cos(pitch),0.f,.97f):
       std::clamp(gap-1.22f,0.f,.19f);
   }
   if(performance.preparing) {
     interruptedLift=gesture.beast.lift;interruptedReach=gesture.beast.reach;
   }
   performance.Update(gesture.beast,dt,enemy.stunned>0?0.f:enemy.windup,enemy.WindupDuration(),
     releaseAge,speed,active,struck,outcome,distance>0,obstruction);
   auto& body=gesture.beast;
   const float advance=wolf?.235f:.19f;
   const float retreat=wolf?.39f:.46f;
   const bool blocked=performance.outcome==rpg::BeastOutcome::Absorbed;
   const float catchTime=blocked?.015f:.06f;
   const auto smooth=BeastPerformance::Smooth;
   if(performance.cancelled) {
     const float fade=1-smooth(performance.recovery/.19f);
     body.lift=interruptedLift*fade;body.reach=interruptedReach*fade;
   } else {
     const float takeoff=performance.preparing?smooth(1-enemy.windup/advance):1;
     const float landing=performance.preparing?0:smooth((performance.recovery-catchTime)/retreat);
     const float air=4*takeoff*(1-takeoff)+4*landing*(1-landing)*.48f;
     const float brace=performance.wallAge<1.1f?smooth(performance.wallAge/.09f):0.f;
     body.reach=lunge*takeoff*(1-landing)*(1-brace);
     body.lift=wolf?std::min(lunge*2,1.f)*(.15f*air+.04f*takeoff*(1-landing)):0.f;
   }
   const float opening=active && wolf && enemy.stunned<=0?(enemy.windup>0?combat::Smooth(1-enemy.windup/enemy.WindupDuration()):
     1-combat::Smooth(releaseAge/.09f)):0;
   motion::Spring(jaw,jawVelocity,opening,opening>jaw?32.f:48.f,dt);
   const auto ground=Support(enemy.position,enemy.facing,wolf,rpg::WorldMap::Height);
   motion::Spring(gesture.supportPitch,pitchVelocity,ground.supportPitch,18.f,dt);
   motion::Spring(gesture.supportRoll,rollVelocity,ground.supportRoll,18.f,dt);
   motion::Spring(gesture.supportLift,liftVelocity,ground.supportLift,18.f,dt);
   gesture.pitch=std::clamp(-::animation::ForwardRecoil(animation)*.13f+animation.lean*.06f,-.20f,.20f);
   gesture.yaw=animation.hitSide*.065f;
   gesture.roll=std::clamp(animation.bank*.08f-animation.hitSide*.10f,-.16f,.16f);
   gesture.hip=-animation.hit*.022f;
   gesture.jaw=std::clamp(jaw,0.f,1.f);
   // Deterministic, per-actor idle beats yield immediately to accepted combat.
   const bool quiet=enemy.state==rpg::EnemyState::Idle && enemy.windup<=0 && speed<.12f && enemy.stunned<=0;
   motion::Spring(idleBlend,idleVelocity,quiet?1.f:0.f,12.f,dt);
   // All frequencies are multiples of .05 rad/s, so wrapping this common
   // period cannot snap the head, ears or tail after a long idle.
   const float t=float(std::fmod(clock,double(motion::tau)*20)),sniff=std::pow(std::max(0.f,std::sin(t*.65f)),4.f)*idleBlend;
   gesture.headPitch=(wolf?.10f:.16f)*sniff;
   gesture.headYaw=std::sin(t*.7f)*(wolf?.16f:.08f)*idleBlend;
   gesture.ears=std::pow(std::max(0.f,std::sin(t*2.1f)),12.f)*.13f*idleBlend;
   gesture.tail=std::sin(t*1.7f)*.12f*idleBlend;
   const float load=active && enemy.windup>0?combat::Smooth(1-enemy.windup/enemy.WindupDuration()):0;
   // The archive already contains a crouch, skull rotation and lunge.
   // Let a boar dig its forelegs into the ground as the rush decelerates.
   if(!wolf && performance.recovery<.32f && !performance.cancelled)
     gesture.pitch+=.085f*std::sin(performance.recovery/.32f*motion::tau*.5f);
   if(!detailed) {feet.Reset();gesture.paws={};return;}
   gesture.paws={};
   const auto asset=wolf?authored::Asset::Wolf:authored::Asset::Boar;
   const float strike=active?(enemy.windup>0?load:1-combat::Smooth(releaseAge/.4f)):0;
   const auto base=authored::Pose(asset,float(clock),phase,strike,travel,gesture);
   feet.Update(dt,asset,enemy.id,enemy.position,enemy.facing,phase,travel,speed,base,gesture,rpg::WorldMap::Height);
 }
};
}
