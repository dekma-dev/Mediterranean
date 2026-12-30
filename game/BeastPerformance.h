#pragma once
#include "engine/BeastClips.h"
#include "game/Simulation.h"
#include "game/Motion.h"

namespace presentation {
// Only successful navigation drives the cycle. A wind-up owns the upper
// body until an explicit release or cancellation, never the collider.
struct BeastPerformance {
 using Outcome=rpg::BeastOutcome;
 using Role=bestiary::Role;
 using A=bestiary::Action;
 float cycle=0,reverse=0,recovery=2,reactionAge=2,wallAge=2;
 float stopAge=1,stopFrom=0;
 bool preparing=false,cancelled=false;
 Outcome outcome=Outcome::None;
 bestiary::Layer stored{};
 A strike=A::Snap,reaction=A::Stagger;
 static float Smooth(float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);}
 static float Mix(float a,float b,float w){return a+(b-a)*w;}
 static float Bound(float speed,bool wolf) {
   return Smooth((speed-(wolf?1.2f:1.6f))/(wolf?1.75f:2.35f));
 }
 static Role Select(bool wolf,bool elite) {
   return wolf?(elite?Role::Leader:Role::Wolf):(elite?Role::Matriarch:Role::Boar);
 }
 static float Stride(Role role,float bound,float reverse) {
   const auto stride=[&](A a){return bestiary::Get(role,a).stride;};
   return Mix(Mix(stride(A::Prowl),stride(A::Bound),bound),stride(A::Retreat),reverse);
 }
 static bestiary::Layer Preparation(Role role,A action,float windup,float duration) {
   const auto& marks=bestiary::Get(role,action).marks;
   duration=std::max(.001f,duration);
   const float progress=std::clamp(1-windup/duration,0.f,1.f);
   const float lead=role==Role::Leader?.28f:role==Role::Wolf?.228f:role==Role::Matriarch?.46f:.365f;
   const float start=std::clamp(1-lead/duration,.14f,.92f);
   const float gather=Smooth(progress/start);
   const float drive=std::clamp((progress-start)/(1-start),0.f,1.f);
   // Decelerate into the grip. The bite still advances just a fraction
   // of a key during the first tick after contact, even at 30 Hz.
   const float endRate=role<Role::Boar?.13f:.51f;
   const float close=drive*drive*((3-endRate)-(2-endRate)*drive);
   const float t=drive>0?Mix(float(marks[0]),float(marks[1]),close):gather*marks[0];
   return {action,t,Smooth(progress/.27f)};
 }
 void Load(bestiary::Performance& p,bool wolf,bool elite,float remaining,float duration) {
   p.role=Select(wolf,elite);
   // At ordinary bite range the wolf snaps low. The leader drives upward.
   // The stocky boar uses the shorter hook and the matriarch a full toss.
   strike=elite?A::Maul:A::Snap;
   preparing=remaining>0;
   if(preparing)p.attack=Preparation(p.role,strike,remaining,duration);
 }
 void Update(bestiary::Performance& p,float dt,float windup,float duration,float releaseAge,
             float speed,bool active,bool struck,Outcome released,bool advancing,float obstruction=-1) {
   const bool wolf=p.role<Role::Boar;
   p.cycle=cycle;
   // A stop holds the last pose while fading to rest. Changing to a
   // different gait at zero displacement would slide the planted feet.
   if(advancing) {p.bound=Bound(speed,wolf);p.reverse=reverse;}
   // A full stride needs time to emerge from rest. A speed threshold
   // alone made the feet snap to the opposite end of a stride at push-off.
   if(!advancing) {
     // Preserve the outgoing support pose on the first braking tick.
     // Exponential decay here used to undo 35% of a stride in one frame.
     stopAge=std::min(1.f,stopAge+dt);
     const float brake=wolf?(p.role==Role::Leader?.252f:.228f):(p.role==Role::Matriarch?.286f:.243f);
     p.moving=stopFrom*(1-Smooth(stopAge/brake));
   } else {
     p.moving=motion::Ease(p.moving,advancing?Smooth(speed/.58f):0.f,advancing?17.f:13.f,dt);
     stopAge=0;stopFrom=p.moving;
   }
   const bool winding=active && windup>0;
   if(!active) {
     preparing=false;recovery=reactionAge=wallAge=2;cancelled=false;
     p.attack={};p.reaction={};return;
   }
   wallAge=obstruction>=0?obstruction:std::min(2.f,wallAge+dt);
   if(released!=Outcome::None) {
     outcome=released;recovery=std::clamp(releaseAge,0.f,dt);cancelled=false;
   } else if(preparing && !winding) {
     // The caller did not emit a release. Hold the interrupted key and
     // blend out, without running the rest of a bite or throwing soil.
     stored=p.attack;recovery=0;cancelled=true;
   } else recovery=std::min(2.f,recovery+dt);
   preparing=winding;
   if(winding) {
     p.attack=Preparation(p.role,strike,windup,duration);
     recovery=2;cancelled=false;
   } else if(cancelled) {
     p.attack=stored;p.attack.weight*=1-Smooth(recovery/.19f);
   } else {
     const auto& marks=bestiary::Get(p.role,strike).marks;
     const bool missed=outcome==Outcome::Miss || outcome==Outcome::Evaded;
     const float durationOut=wolf?(missed?.59f:.41f):(missed?.77f:.56f);
     // A missed tusk sweep carries farther and takes longer to arrest.
     // Keep momentum through the impact key instead of pausing on it.
     const float u=std::min(1.f,recovery/durationOut);
     // Match the derivative of the closing stroke through the impact
     // key. Brake continuously instead of freezing, then fast-forwarding.
     const float drive=p.role==Role::Leader?.28f:.228f;
     const float rate=.13f*(marks[1]-marks[0])*durationOut/(drive*(marks[2]-marks[1]));
     const float tusk=.51f*(marks[1]-marks[0])*durationOut/((p.role==Role::Matriarch?.46f:.365f)*(marks[2]-marks[1]));
     const float recover=Smooth(u)+(wolf?rate:tusk)*u*(1-u)*(1-u);
     p.attack={strike,Mix(float(marks[1]),float(marks[2]),recover),
       1-Smooth((recovery/durationOut-.48f)/.52f)};
   }
   // A blocked attack checks sharply. A miss carries the shoulders farther
   // before the animal catches its weight. The defender's later movement
   // cannot change the already committed reaction.
   if(wallAge<1.1f)p.attack.weight*=1-Smooth(wallAge/.12f);
   const bool deflected=obstruction>=0 || released==Outcome::Absorbed || released==Outcome::Partial;
   const bool missed=released==Outcome::Miss || released==Outcome::Evaded;
   if(deflected || missed || struck) {
     reaction=deflected || missed?A::Break:A::Stagger;
     reactionAge=obstruction>=0?obstruction:deflected?releaseAge:missed?releaseAge-.085f:0;
   } else reactionAge=std::min(2.f,reactionAge+dt);
   const auto& m=bestiary::Get(p.role,reaction).marks;
   const bool broken=reaction==A::Break;
   const float peak=broken?(wolf?.17f:.23f):.105f;
   const float end=broken?(wolf?.54f:.69f):.39f;
   const float rise=Smooth(reactionAge/peak),settle=Smooth((reactionAge-peak)/(end-peak));
   const float reactionFrame=Mix(Mix(float(m[0]),float(m[1]),rise),float(m[2]),settle);
   float strength=broken?(outcome==Outcome::Absorbed?.84f:outcome==Outcome::Partial?.38f:.57f):.67f;
   if(wallAge<.69f && broken)strength=.97f;
   else if(winding || (!broken && recovery<.13f))strength*=1-.86f*p.attack.weight;
   p.reaction={reaction,reactionFrame,strength*rise*(1-settle)};
 }
};
}
