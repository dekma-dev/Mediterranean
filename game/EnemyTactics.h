#pragma once
#include "game/Simulation.h"
#include <cmath>

namespace rpg {
inline bool UsesMeleeFormation(const Enemy& e) {
  return e.health>0 && e.state==EnemyState::Pursuing && !e.Boss() &&
    (e.kind==EnemyKind::Raider || e.kind==EnemyKind::Reaver || e.kind==EnemyKind::Captain);
}

// Recovery-only local formation. No reserved slots or saved tactical state:
// dead/controlled neighbours and a moving player cannot leave stale claims.
// The caller supplies world clearance; physical actor sweeps still own movement.
template<class Range,class Clear>
Vec2 MeleeRecoveryGoal(const Enemy& actor,Vec2 player,const Range& actors,Clear clear) {
  const auto distance=[](Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);};
  if(!UsesMeleeFormation(actor) || actor.windup>0 || actor.rooted>0 || actor.stunned>0 ||
     actor.attackCooldown<=.25f || distance(actor.position,player)>3.8f)
    return actor.position;
  const auto pressure=[&](Vec2 p) {
    float value=0;
    for(const auto& other:actors) {
      if(other.id==actor.id || !UsesMeleeFormation(other) || distance(other.position,player)>4.f) continue;
      const float crowd=std::max(0.f,2.7f-distance(p,other.position));
      value+=crowd*crowd;
    }
    return value;
  };
  const auto corridor=[&](Vec2 p) {
    const float dx=p.x-actor.position.x,dz=p.z-actor.position.z;
    const float length2=dx*dx+dz*dz;
    if(length2<1e-8f)return false;
    const float px=player.x-actor.position.x,pz=player.z-actor.position.z;
    const float pt=std::clamp((px*dx+pz*dz)/length2,0.f,1.f);
    const float nearPlayerX=px-pt*dx,nearPlayerZ=pz-pt*dz;
    if(nearPlayerX*nearPlayerX+nearPlayerZ*nearPlayerZ+1e-7f<
       std::min(1.25f*1.25f,px*px+pz*pz))return false;
    for(const auto& other:actors) {
      if(other.id==actor.id || other.health<=0)continue;
      const float x=other.position.x-actor.position.x,z=other.position.z-actor.position.z;
      const float t=std::clamp((x*dx+z*dz)/length2,0.f,1.f);
      const float nearX=x-t*dx,nearZ=z-t*dz;
      if(nearX*nearX+nearZ*nearZ+1e-7f<std::min(.9f*.9f,x*x+z*z))return false;
    }
    return true;
  };
  const float initial=pressure(actor.position);
  if(initial<.16f) return actor.position;
  const float bearing=std::atan2(actor.position.x-player.x,actor.position.z-player.z);
  const float radius=std::clamp(distance(actor.position,player),1.65f,1.85f);
  const float side=actor.id&1?1.f:-1.f;
  Vec2 goal=actor.position;
  float best=initial-.12f; // Hysteresis prevents perpetual shuffling at equilibrium.
  for(float turn:{.28f,-.28f,.55f,-.55f,.85f,-.85f,1.1f,-1.1f}) {
    const Vec2 candidate{player.x+std::sin(bearing+turn*side)*radius,
                         player.z+std::cos(bearing+turn*side)*radius};
    const float score=pressure(candidate)+.18f*distance(candidate,actor.position);
    if(score>=best || distance(candidate,actor.home)>12.5f || !corridor(candidate) || !clear(candidate)) continue;
    best=score;goal=candidate;
  }
  return goal;
}

// Tactical movement is transient. Recompute from visible positions without
// reserving a persistent slot or consulting a hidden player's position.
inline float CorridorGap(Vec2 from,Vec2 to,Vec2 point) {
  const float x=to.x-from.x,z=to.z-from.z,px=point.x-from.x,pz=point.z-from.z;
  const float t=std::clamp((px*x+pz*z)/std::max(.000001f,x*x+z*z),0.f,1.f);
  return std::hypot(px-t*x,pz-t*z);
}

// A reaver screens a visible lance from the near flank. While the caster
// commits, keep the line open and approach the exit on the reaver's side.
// Formation never moves an actor during its own committed swing.
template<class Range,class Open>
Vec2 ScreenLance(const Enemy& actor,Vec2 player,const Range& actors,Open open) {
  const auto pos=actor.position;
  if(actor.kind!=EnemyKind::Reaver || actor.windup>0 || actor.stunned>0 ||
     actor.rooted>0 || actor.state!=EnemyState::Pursuing || actor.health<=0 ||
     (actor.attackCooldown<=.25f && std::hypot(pos.x-player.x,pos.z-player.z)<=actor.CastRange()))
    return pos;
  const Enemy* caster=nullptr;
  for(const auto& other:actors) {
    if(other.kind!=EnemyKind::Wraith || other.health<=0 || other.stunned>0 ||
       other.state!=EnemyState::Pursuing || other.Searching() || other.windup<=0 ||
       std::hypot(other.position.x-pos.x,other.position.z-pos.z)>8)continue;
    if(!caster || other.windup<caster->windup)caster=&other;
  }
  if(!caster || !open(caster->position,true))return pos;
  const Vec2 along{std::sin(caster->facing),std::cos(caster->facing)};
  const Vec2 side{along.z,-along.x};
  const auto lateral=[&](Vec2 p){return (p.x-caster->position.x)*side.x+(p.z-caster->position.z)*side.z;};
  const float sign=lateral(pos)>=0?1.f:-1.f;
  for(const float step:{1.82f,1.38f}) {
    const Vec2 goal{player.x+sign*side.x*step-along.x*.52f,player.z+sign*side.z*step-along.z*.52f};
    if(std::abs(lateral(goal))<.95f || std::hypot(goal.x-actor.home.x,goal.z-actor.home.z)>12.5f ||
       CorridorGap(pos,goal,player)<1.15f || !open(goal,false))continue;
    return goal;
  }
  return pos;
}

// Leave a charging ally's lane open. A wolf already within bite range may
// commit immediately. It is never moved out of an accepted attack.
template<class Range,class Clear>
Vec2 FlankCharge(const Enemy& wolf,Vec2 player,const Range& actors,Clear clear) {
  const auto from=wolf.position;
  const float range=std::hypot(player.x-from.x,player.z-from.z);
  if(wolf.kind!=EnemyKind::Wolf || wolf.state!=EnemyState::Pursuing || wolf.health<=0 ||
     wolf.windup>0 || wolf.stunned>0 || wolf.rooted>0 || range>7.f ||
     (range<=wolf.CastRange() && wolf.attackCooldown<=0))return from;
  const Enemy* leader=nullptr;
  for(const auto& other:actors) {
    if(other.kind!=EnemyKind::Boar || other.Sweeping() || other.health<=0 || other.state!=EnemyState::Pursuing ||
       other.windup<=0 || other.stunned>0 || other.rooted>=other.windup ||
       std::hypot(other.position.x-player.x,other.position.z-player.z)>6.f)continue;
    if(!leader || other.windup<leader->windup ||
       (other.windup==leader->windup && other.id<leader->id))leader=&other;
  }
  if(!leader)return from;
  const float sn=std::sin(leader->facing),cs=std::cos(leader->facing);
  const float offset=(from.x-leader->position.x)*cs-(from.z-leader->position.z)*sn;
  const float side=std::abs(offset)>.08f?(offset>0?1.f:-1.f):(wolf.id&1?1.f:-1.f);
  const Vec2 end{leader->position.x+sn*std::min(2.8f,7.f*leader->windup),
                 leader->position.z+cs*std::min(2.8f,7.f*leader->windup)};
  const float now=CorridorGap(leader->position,end,from);
  // Take the near shoulder. Test shorter advances before crossing to a
  // second route. Never cut through the defender to reach the other side.
  for(float lateral:{1.8f,2.3f,1.45f}) {
    const float ahead=wolf.attackCooldown>0?.55f:-.28f;
    const Vec2 slot{player.x+side*lateral*cs+ahead*sn,player.z-side*lateral*sn+ahead*cs};
    const float x=slot.x-from.x,z=slot.z-from.z,dist=std::hypot(x,z);
    if(dist<.12f)return from;
    const float direction=std::atan2(x,z);
    for(float turn:{0.f,side*.50f,-side*.50f,side*1.05f,-side*1.05f}) {
      const float step=std::min(dist,.78f);
      const Vec2 p{from.x+step*std::sin(direction+turn),from.z+step*std::cos(direction+turn)};
      if(CorridorGap(from,p,player)<std::min(1.25f,range)-.001f ||
         CorridorGap(leader->position,end,p)<std::min(1.08f,now+.05f) ||
         (now<1.08f && CorridorGap(from,p,end)<CorridorGap(from,from,end)-.01f) ||
         std::hypot(p.x-wolf.home.x,p.z-wolf.home.z)>19.5f || !clear(p))continue;
      return p;
    }
  }
  return from;
}

// Back out after a rush. Check the entire next step against solid scenery,
// allies and line of sight first. A cornered boar holds its ground.
template<class Clear> Vec2 BoarRetreat(const Enemy& e,Vec2 player,Clear clear) {
  const Vec2 from=e.position;
  const float dx=from.x-player.x,dz=from.z-player.z,range=std::hypot(dx,dz);
  if(e.kind!=EnemyKind::Boar || e.state!=EnemyState::Pursuing || e.health<=0 ||
     e.windup>0 || e.stunned>0 || e.rooted>0 || e.attackCooldown<.45f ||
     (e.Sweeping() && range>=2.2f) ||
     e.attackCooldown>e.AttackInterval()-.8f || range>=3.35f)return from;
  const float heading=range>.01f?std::atan2(dx,dz):e.facing+3.14159265f;
  const float side=e.id&1?1.f:-1.f;
  const float step=std::min(.76f,3.4f-range);
  for(float turn:{0.f,side*.52f,-side*.52f,side*.98f,-side*.98f}) {
    const Vec2 p{from.x+step*std::sin(heading+turn),from.z+step*std::cos(heading+turn)};
    if(std::hypot(p.x-e.home.x,p.z-e.home.z)<19.5f && clear(p))return p;
  }
  return from;
}
}
