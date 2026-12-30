#include "game/Simulation.h"
#include <istream>

namespace rpg {
namespace {
using H=TuskHunt;
using P=H::Phase;
using V=CombatVisualKind;

// Time of closest approach along the two simultaneously swept segments.
// Checking only the endpoint loses a crossing when the hero dashes.
float Closest(Vec2 a,Vec2 b,Vec2 p,Vec2 q) {
  const float x=p.x-a.x,z=p.z-a.z,dx=q.x-b.x-x,dz=q.z-b.z-z;
  return std::clamp(-(x*dx+z*dz)/std::max(.000001f,dx*dx+dz*dz),0.f,1.f);
}
Vec2 Mix(Vec2 a,Vec2 b,float t){return {a.x+t*(b.x-a.x),a.z+t*(b.z-a.z)};}

// First contact between a moving point and the expanding front. A fast dash
// can cross the circle twice in a single step with both endpoints outside.
float CrossingTime(Vec2 origin,Vec2 from,Vec2 to,float r0,float r1) {
  const double x=from.x-origin.x,z=from.z-origin.z,vx=to.x-from.x,vz=to.z-from.z,dr=r1-r0;
  const double a=vx*vx+vz*vz-dr*dr,b=x*vx+z*vz-r0*dr,c=x*x+z*z-r0*r0;
  if(c<=0)return 0;
  const double disc=b*b-a*c;
  if(disc<0 || (a>=0 && b>=0))return 2;
  const double root=std::sqrt(disc);
  // Use the conjugate when the numerator of the smaller root loses precision.
  const double u=b<0?c/(root-b):(-b-root)/a;
  return u>=0 && u<=1.000001?float(std::min(1.,u)):2.f;
}
}

void Simulation::HuntCoach(bool storm) {
  if(!CanTakeCoach() || watch_.HuntConflict() || rune_.call.pending)return;
  const bool home=H::InField(player_);
  if(home && storm)return;
  if(!home && (watch_.hunt.Won()!=storm || (!Watch().atVillage && !BreadRun::AtFarm(player_) &&
     H::Distance(player_,TrailCamp::sites[0].point)>4.f)))return;
  player_=home?WorldMap::spawn:H::horn;
  facing_=home?0.f:3.14159265f;
  target_=friendlyTarget_=-1;
  StopMovement();frostSeconds_=0;feedback_.clear();lootReport_={};
  message_=home?"Back at Dawnwatch.":storm?"Press E at the tusks to start the storm.":"Press E at the horn when ready.";
}

void Simulation::CallTusker(float hp) {
  auto& h=watch_.hunt;
  if(hp==0) {
    if(h.Won()) {
      h.storm.ResetRun(h.broken);
      h.broken=0;h.fallRemaining=0;
    } else h={};
    h.Begin(P::Sight);h.Aim(player_);
    EmitVisual(V::MusterHorn,H::horn,1,0);
    message_=h.Order();
  }
  auto& e=fieldEnemy_;
  e=Enemy{};
  e.kind=EnemyKind::Boar;e.id=H::id;e.elite=true;
  e.state=EnemyState::Pursuing;e.home=H::centre;e.position=h.Position();
  e.facing=h.phase==P::Return?std::remainder(h.yaw+3.14159265f,6.28318531f):h.yaw;
  e.health=hp>0?hp:e.MaxHealth();
  e.rushing=h.phase==P::Charge;
  e.stunned=h.phase==P::Stagger?h.Remaining():0;
  target_=int(Combatants().size())-1;friendlyTarget_=-1;
}

void Simulation::EndHunt(bool won) {
  const int before=Level();
  auto& h=watch_.hunt;
  if(!h.Active())return;
  if(target_>=int(Combatants().size())-1)target_=-1;
  fieldEnemy_.looted=true;fieldEnemy_.health=0;fieldEnemy_.state=EnemyState::Dead;
  if(h.Challenge()) {
    if(won) {
      h.storm.Finish();
      h.fallPoint=fieldEnemy_.position;h.fallYaw=fieldEnemy_.facing;h.fallRemaining=H::fallDuration;
      EmitVisual(V::MusterHorn,H::horn,1,0);
      message_="Storm survived. Your marks are on the trophy rack.";
    } else if(health_>0)message_="Storm ended. Your trophy is safe.";
    h.broken=h.storm.trophy;
    h.storm.ResetRun(0);
    h.Begin(P::Won);h.yaw=0;
    return;
  }
  if(!won) {
    h={};
    if(health_>0)message_="The tusker escaped. Sound the horn to try again.";
    return;
  }
  h.fallPoint=fieldEnemy_.position;h.fallYaw=fieldEnemy_.facing;h.fallRemaining=H::fallDuration;
  h.Begin(P::Won);h.yaw=0;
  gold_+=H::gold;
  Emit(FeedbackKind::Experience,fieldEnemy_.position,H::xp);
  EmitVisual(V::WatchPaid,fieldEnemy_.position,1,0);
  RestoreForLevel(before);message_="Iron Tusker slain. 70 XP and 26 gold. F8 for the ride home.";
}

void Simulation::AdvanceHunt(float dt,float tail,Vec2 from,Vec2 to,float h0,float h1) {
  auto& h=watch_.hunt;
  auto& e=fieldEnemy_;
  // UpdateCombat splits the step at every phase boundary and weapon contact.
  const Vec2 start=e.position;
  if(h.phase==P::Sight)h.Aim(to);
  const float before=h.time;
  auto& storm=h.storm;
  if(h.Challenge())storm.elapsed=std::min(3600.,storm.elapsed+dt);
  h.time+=dt;
  e.position=h.Position();
  e.movementDistance+=H::Distance(start,e.position);
  e.facing=h.phase==P::Return?std::remainder(h.yaw+3.14159265f,6.28318531f):h.yaw;
  e.exposed=std::max(0.f,e.exposed-dt);
  e.snared=e.rooted=0;
  e.stunned=h.phase==P::Stagger?std::max(0.f,h.Remaining()):0;
  if(h.phase==P::Charge && !h.struck) {
    const float u=Closest(start,e.position,from,to);
    if(H::Distance(Mix(start,e.position,u),Mix(from,to,u))<=H::hitWidth && h0+u*(h1-h0)<1.15f) {
      h.struck=true;
      if(h.Challenge())storm.touched=true;
      DamagePlayer(43,h.yaw,tail+dt*(1-u),H::id,nullptr);
    }
  }
  if(h.Pulse()) {
    if(before<H::warn && (dt>=H::warn-before || h.time>=H::warn)) {
      h.time=H::warn;
      EmitVisual(V::EnemyTempest,e.position,.18f,h.yaw,H::id,tail);
    }
    // Sound the bell at the local jump cue, not when the beast starts
    // winding up on the far side of the field.
    if(!h.Passed() && !h.Sheltered(to) && h.Arrival(to)<=.39f &&
       H::warn+H::Distance(from,e.position)/H::waveSpeed-before>.39f)
      EmitVisual(V::TollCue,to,.85f,h.yaw,H::id,tail);
    if(before>=H::warn && !h.Passed()) {
      const float u=CrossingTime(e.position,from,to,std::max(0.f,before-H::warn)*H::waveSpeed,h.Front());
      if(u<=1) {
        const Vec2 p=Mix(from,to,u);
        const float age=tail+dt*(1-u);
        if(h.Sheltered(p)) {
          storm.crossing=H::Crossing::Shelter;
          EmitVisual(V::ConvoyBlock,p,.22f,h.yaw,H::id,age);
        } else if(h0+u*(h1-h0)>=H::leap) {
          storm.crossing=H::Crossing::Jump;
        } else {
          storm.crossing=H::Crossing::Hit;storm.touched=true;
          DamagePlayer(36,std::atan2(p.x-e.position.x,p.z-e.position.z),age,H::id,nullptr);
        }
      }
    }
  }
  if(h.Remaining()>.000001f || health_<=0)return;
  switch(h.phase) {
  case P::Sight:
    h.Begin(P::Lock);
    EmitVisual(V::EnemyPrepare,e.position,.5f,h.yaw,H::id,tail);
    break;
  case P::Lock:
    h.Begin(P::Charge);e.rushing=true;
    EmitVisual(V::BeastCharge,e.position,.15f,h.yaw,H::id,tail);
    break;
  case P::Charge:
    e.rushing=false;
    if(h.Challenge()) {
      storm.crash=h.Aligned();
      if(!storm.crash && h.Armoured())storm.missed=true;
    }
    if(h.Aligned()) {
      const int i=h.HitStake();
      h.broken|=1u<<i;
      h.Begin(h.Challenge()?P::Stamp:P::Stagger);
      if(!h.Challenge())e.stunned=h.Duration();
      EmitVisual(V::BeastCollision,H::Stake(i),.38f,h.yaw,H::id,tail);
      EmitVisual(V::GateImpact,H::Stake(i),.47f,h.yaw,H::id,tail);
    } else h.Begin(P::Stamp);
    break;
  case P::Stagger:h.Begin(h.Challenge()?P::Return:P::Stamp);break;
  case P::Stamp:
    if(h.Challenge()) {
      h.Begin(storm.crash?P::Stagger:P::Return);
      if(storm.crash)e.stunned=h.Duration();
      storm.crash=false;storm.crossing=H::Crossing::Pending;
      break;
    }
    EmitVisual(V::EnemyQuake,e.position,.1f,h.yaw,H::id,tail);
    if(H::Distance(e.position,to)<=H::stomp && h1<H::leap)
      DamagePlayer(32,std::atan2(to.x-e.position.x,to.z-e.position.z),tail,H::id,nullptr);
    h.Begin(P::Return);
    break;
  case P::Return:
    h.Begin(P::Sight);h.Aim(to);
    break;
  default:return;
  }
  if(health_>0)message_=h.Order();
}

bool Simulation::ReadHunt(std::istream& in) {
  int phase=0;
  std::string tag;
  float hp=0;
  auto& h=watch_.hunt;
  if(!(in>>tag>>phase>>h.broken>>h.time>>h.yaw>>h.struck>>hp) || tag!="HUNT" ||
     phase<int(P::Sight) || phase>int(P::Won) || h.broken>7 ||
     !std::isfinite(h.time) || !std::isfinite(h.yaw) || std::abs(h.yaw)>3.141593f || !std::isfinite(hp))return false;
  h.phase=P(phase);
  in>>std::ws;
  if(in.peek()=='T') {
    auto& s=h.storm;
    int crossing=0;
    if(!(in>>tag>>s.trophy>>s.elapsed>>s.missed>>s.touched>>s.crash>>crossing
         >>s.last.seals>>s.last.ticks>>s.best.seals>>s.best.ticks) || tag!="TEMPEST" ||
       !s.last.Valid() || !s.best.Valid() || s.last.Beats(s.best) || bool(s.last.seals)!=bool(s.best.seals) ||
       crossing<0 || crossing>int(H::Crossing::Hit) || !std::isfinite(s.elapsed))return false;
    s.crossing=H::Crossing(crossing);
    if(h.Won()) {
      if(!s.best.seals || s.trophy || s.elapsed!=0 || s.missed || s.touched || s.crash || crossing)return false;
    } else {
      if((s.trophy!=3 && s.trophy!=5 && s.trophy!=6 && s.trophy!=7) ||
         s.elapsed<h.time-.0001 || s.elapsed>3600 || (s.crash && (!h.Pulse() || h.HitStake()<0 || h.Aligned())) ||
         (h.struck && !s.touched) || (h.Passed() && (!h.Pulse() || h.time<H::warn)) ||
         (s.crossing==H::Crossing::Hit && !s.touched) ||
         (s.crossing==H::Crossing::Shelter && h.broken==7) ||
         (h.Pulse() && !h.Passed() && h.Arrival(player_)<-.0001f))return false;
      // Reloading between take-off and the ring must not ground the hero.
      if(!(in>>height_>>velocityY_) || !std::isfinite(height_) || !std::isfinite(velocityY_) ||
         height_<0 || height_>2.f || velocityY_<-10.f || velocityY_>7.21f ||
         (height_==0 && velocityY_!=0))return false;
    }
  }
  if(h.Won())return !h.Armoured() && h.time==0 && h.yaw==0 && !h.struck && hp==0;
  if(health_<=0 || !H::InField(player_) || h.time<0 || h.time>=h.Duration() || hp<=0 ||
     (h.struck && h.phase!=P::Charge) || (h.phase==P::Stagger && (h.HitStake()<0 || h.Aligned())) ||
     ((h.phase==P::Stamp || h.phase==P::Return) && h.Aligned()))return false;
  CallTusker(hp);
  return hp<=fieldEnemy_.MaxHealth() && (!h.Armoured() || hp==fieldEnemy_.MaxHealth());
}
}
