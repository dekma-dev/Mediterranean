#pragma once
#include "tests/ChoirFixture.h"

namespace irontest {
inline Command CrossfireAct(const Simulation& s) {
  const auto& b=s.Gate().bell;
  Command c;
  if(s.Gate().phase!=Phase::Battle)return c;
  if(!b.plates)return ChoirAct(s,false);
  const auto p=s.Player();
  Vec2 goal=p;
  if(b.beat==Beat::Aim)goal={B::centre.x,B::centre.z-4.f};
  if(b.beat==Beat::Echo) {
    // Move halfway between adjacent spokes, then jump over the floor.
    const float angle=1.5707963f/b.Lanes();
    if(b.Storm()) {
      // Choose the closer side of the rotating pattern. A fixed direction
      // could require crossing the entire arena during a short lock.
      const float radius=b.round==2?6.45f:3.65f;
      const auto left=b.BeamAt(radius*std::cos(angle),radius*std::sin(angle));
      const auto right=b.BeamAt(radius*std::cos(angle),-radius*std::sin(angle));
      goal=B::Distance(p,left)<B::Distance(p,right)?left:right;
    } else goal=b.BeamAt(4.f*std::cos(angle),4.f*std::sin(angle));
    c.jump=b.Remaining()<=.27f && s.Grounded();
  }
  if(B::Distance(p,goal)>.25f){c.movement={goal.x-p.x,goal.z-p.z};c.sprint=true;}
  return c;
}
inline Command CadenceAct(const Simulation& s,bool respond=true,float lead=.27f) {
  const auto& b=s.Gate().bell;
  Command c;
  if(s.Gate().phase!=Phase::Battle)return c;
  if(!b.plates)return respond?ChoirAct(s,false):c;
  const auto p=s.Player();
  const auto move=[&](Vec2 q){
    if(B::Distance(p,q)>.3f){c.movement={q.x-p.x,q.z-p.z};c.sprint=true;}
  };
  if(b.beat==Beat::Aim)move({B::centre.x,B::centre.z-3.5f});
  if(b.beat==Beat::Echo) {
    move(b.BeamAt(1.1f,b.round==1?-2.3f:2.3f));
    c.jump=b.Remaining()<=lead && b.CurrentToll().jump<0 && s.Grounded();
  }
  return c;
}

// Issue movement, jump and combat inputs only. No privileged positioning,
// health adjustment, inventory injection or skipped countdowns.
inline Command PealAct(const Simulation& s) {
  const auto& b=s.Gate().bell;
  if(!b.plates) {
    auto fight=ChoirAct(s,false);
    const auto& foe=s.Enemies().front();
    if(s.Class()==ClassId::Mage && !s.Barrier() && !s.Cooldown(3) &&
       !s.Attacking() && !s.CastingRecovery() && !fight.usePotion && foe.stunned<1.f && !foe.windup)
      fight.ability=3;
    return fight;
  }
  Command c;
  if(s.Gate().phase!=Phase::Battle)return c;
  const auto p=s.Player();
  const auto& enemy=s.Enemies().front();
  const auto go=[&](Vec2 to) {
    if(B::Distance(to,p)>.32f){c.movement={to.x-p.x,to.z-p.z};c.sprint=true;}
  };
  if(b.wave==1) {
    if(enemy.windup>0) {
      c.movement={-std::sin(enemy.facing),-std::cos(enemy.facing)};
      c.sprint=true;
    } else if(B::Distance(p,enemy.position)>2.f)go(enemy.position);
  } else if(b.wave==2) {
    go({B::centre.x-3.f,B::centre.z-2.f});
    const float left=B::Distance(p,B::centre)*b.duration/B::boundary-b.elapsed;
    c.jump=b.beat==Beat::Surge && !b.crossed && left<=.27f && s.Grounded();
  } else if(b.beat==Beat::Echo) {
    go(b.BeamAt(2.7f,3.1f));
    c.jump=b.Remaining()<=.27f && s.Grounded();
  } else if(b.beat==Beat::Aim)go({B::centre.x,B::centre.z-3.6f});
  return c;
}
}
