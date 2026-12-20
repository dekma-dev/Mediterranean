#include "game/FrontierController.h"
#include <algorithm>
#include <cmath>

namespace presentation {
namespace {
using A=frontier::Action;
using R=frontier::Role;
using P=frontier::Performance;
float Smooth(float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
float Lerp(float x,float y,float t){return x+(y-x)*t;}
R Style(rpg::EnemyKind kind,int rank) {
 using K=rpg::EnemyKind;
 if(kind==K::Raider)return R::Raider;
 if(kind==K::Reaver)return R::Reaver;
 if(kind==K::Wraith)return R::Hunter;
 if(kind!=K::Captain)return R::Count;
 if(!rank)return R::Captain;
 return rank<=3?R::Breaker:rank<=6?R::Warden:rank<=10?R::Overlord:R::Regent;
}
float BlendPhase(float t,float peak,float end){
 return Smooth(t/peak)*(1-Smooth((t-peak)/(end-peak)));
}
void Crossfade(P& next,const P& last,float t) {
 next.pose=frontier::Mix(last.pose,next.pose,t);
 for(auto field:{&P::wind,&P::impact,&P::rebound,&P::flinch,&P::sweep,&P::overhead,&P::thrust})
   next.*field=Lerp(last.*field,next.*field,t);
}
}

void FrontierController::Reset(rpg::EnemyKind kind,int rank,float windup,float duration,unsigned attack) {
 *this={};role=Style(kind,rank);
 if(role==R::Count)return;
 pattern=attack;
 winding=windup>0;
 Compose(windup,duration);
}

void FrontierController::Compose(float windup,float duration) {
 const bool boss=role>=R::Breaker;
 const bool tempest=boss && pattern==1;
 const bool line=boss && pattern==2;
 const bool pole=role==R::Raider || role==R::Warden || role==R::Reaver || role==R::Overlord;
 P out;out.weight=1;out.grip=pole?(role==R::Raider?.38f:.32f):0.f;
 const auto clip=[&](A action)->const frontier::Clip&{return frontier::Get(role,action);};
 const auto& ward=clip(A::Ward);
 auto& p=out.pose;
 p=ward.At(0);
 // All five cycles align the -X plant to phase zero. A reversal can blend
 // into the opposite walk without swapping the foot supporting the body.
 if(travel>.001f) {
   const auto stride=[&](A a) {
     const auto& gait=clip(a);
     return gait.At(phase*gait.Last()+float(gait.marks[1]));
   };
   auto walk=forward<0?stride(A::Back):frontier::Mix(stride(A::Walk),stride(A::Run),run);
   const float side=right*right/std::max(.001f,right*right+forward*forward);
   walk=frontier::Mix(walk,stride(right<0?A::Left:A::Right),side);
   if(side>.5f) {
     // A fast sidestep can borrow the shoulder dip, never the root
     // displacement or invulnerability, from the authored slip.
     const auto& slip=clip(right<0?A::SlipLeft:A::SlipRight);
     const auto dip=slip.At(float(slip.marks[0]));
     walk.turn=frontier::Mix(walk,dip,.36f*side*run).turn;
   }
   p=frontier::Mix(p,walk,travel);
 }
 const bool recovering=!winding && recovery<.76f;
 if(winding || recovering) {
   const auto& attack=clip(tempest?A::Riposte:A::Strike);
   const auto& m=attack.marks;
   const float progress=winding?std::clamp(1-windup/duration,0.f,1.f):1.f;
   // Hold most of the preparation for a boss. Keep the final downswing
   // short and hit the catalogue impact on the actual damage step.
   const float start=std::clamp(1-(tempest?.36f:line?.285f:boss?.32f:.265f)/duration,.1f,.95f);
   const float commit=std::clamp((progress-start)/(1-start),0.f,1.f);
   const float time=winding?(progress<start?float(m[1])*progress/start:
     Lerp(float(m[1]),float(m[2]),commit*(.60f+.40f*commit))):
     Lerp(float(m[2]),float(m[3]),Smooth(recovery/.73f));
   const float weight=Smooth(progress/.22f)*(1-Smooth((recovery-.42f)/.34f)*float(recovering));
   auto action=attack.At(time);
   // Keep the supporting ankle during the last pursuit step. The weight
   // transfer from a planted strike then replaces the moving stride.
   for(unsigned i=0;i<2;++i) {
     const auto foot=frontier::Mix(p,action,Smooth(progress/.42f)).limb[i].foot;
     action.limb[i].foot=foot;
   }
   p=frontier::Mix(p,action,weight);
   out.wind=Smooth(progress/start)*(1-Smooth(commit));
   out.impact=Smooth(commit)*(1-Smooth((recovery-.025f)/.40f)*float(recovering));
   out.rebound=recovering?BlendPhase(recovery,.17f,.68f):0;
   out.sweep=tempest?weight:0;
   out.overhead=boss && !line && !tempest?weight:0;
   out.thrust=line || role==R::Raider || role==R::Hunter?weight:0;
 } else if(contact<.74f) {
   const auto cover=ward.At(float(ward.marks[0]));
   p=frontier::Mix(p,cover,.38f*BlendPhase(contact,.23f,.74f));
 }
 if(contact<.50f) {
   const auto& stagger=clip(A::Flinch);
   const float frame=contact<.085f?float(stagger.marks[0])*contact/.085f:
     Lerp(float(stagger.marks[0]),float(stagger.marks[1]),(contact-.085f)/.415f);
   out.flinch=BlendPhase(contact,.085f,.50f)*(1-.78f*std::max(out.wind,out.impact));
   auto flinch=stagger.At(frame);
   for(int i=0;i<2;++i)flinch.limb[i].foot=p.limb[i].foot;
   p=frontier::Mix(p,flinch,out.flinch*.82f);
 }
 if(transition<1)Crossfade(out,interrupted,Smooth(transition));
 performance=out;
}

void FrontierController::Advance(float dt,const ActorFrame& e,const motion::MovementSample& move,
                                 float releaseAge,bool active,bool struck) {
 if(role==R::Count || !(dt>0) || !std::isfinite(dt))return;
 if(!active) {
   Reset(e.kind,e.rank,0,e.WindupDuration(),0);return;
 }
 const bool wind=e.windup>0 && e.stunned<=0;
 // Only a release event in this step carries an age below one. A slow
 // frame after a fast one must not restart the downswing.
 const bool released=releaseAge<1;
 if(!wind && winding && !released) {
   interrupted=performance;transition=0;recovery=1;
 }
 transition=std::min(1.f,transition+dt/.19f);
 winding=wind;
 if(wind || (released && !winding))pattern=e.bossAttack;
 recovery=wind?1.f:released?releaseAge:std::min(1.f,recovery+dt);
 contact=struck?0:std::min(1.f,contact+dt);
 const float speed=std::hypot(move.vx,move.vz);
 const bool moving=speed>.035f && e.stunned<=0 && !wind;
 if(moving) {
   const float response=travel<.001f?1.f:motion::Ease(0,1,20,dt);
   forward=Lerp(forward,move.forward,response);right=Lerp(right,move.right,response);
   run=motion::Ease(run,Smooth((speed-1.18f)/1.16f),14,dt);
   const float longitudinal=forward<0?frontier::Get(role,A::Back).travel:
      Lerp(frontier::Get(role,A::Walk).travel,frontier::Get(role,A::Run).travel,run);
   const float stride=Lerp(longitudinal,frontier::Get(role,right<0?A::Left:A::Right).travel,
     right*right/std::max(.001f,forward*forward+right*right));
   phase=std::fmod(phase+speed*dt/(stride*.79f),1.f);
 }
 travel=motion::Ease(travel,moving?Smooth(speed/.55f):0.f,wind?15.f:12.f,dt);
 Compose(wind?e.windup:0.f,e.WindupDuration());
 const float s=std::sin(e.facing),c=std::cos(e.facing);
 const float base=rpg::WorldMap::Height(e.position);
 for(unsigned i=0;i<2;++i) {
   auto& foot=performance.pose.limb[i].foot;
   auto& plant=feet[i];
   const float side=i?.20f:-.20f;
   const auto point=[&](){
     const float x=side+foot.x*.85f,z=foot.z*.86f;
     return rpg::Vec2{e.position.x+c*x+s*z,e.position.z-s*x+c*z};
   };
   const float local=std::fmod(phase+.5f*i,1.f);
   const bool down=moving && local<.39f && travel>.35f && foot.y<.065f;
   if(down && !plant.fixed)plant.position=point();
   plant.fixed=down;
   plant.blend=motion::Ease(plant.blend,down?1.f:0.f,down?44.f:25.f,dt);
   if(plant.blend>.001f) {
     const auto p=point();
     const float dx=plant.position.x-p.x,dz=plant.position.z-p.z;
     const float strength=plant.blend*.16f/std::max(.16f,std::hypot(dx,dz));
     foot.x+=strength*(dx*c-dz*s)/.85f;foot.z+=strength*(dx*s+dz*c)/.86f;
   }
   performance.ground[i]=std::clamp(rpg::WorldMap::Height(point())-base,-.14f,.14f);
 }
}
}
