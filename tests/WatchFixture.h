#pragma once
#include "game/Simulation.h"
#include <cmath>

namespace watchtest {
using namespace rpg;
inline Command Start(bool trail) {Command c;c.watchOrder=trail?WatchOrder::Trail:WatchOrder::Road;return c;}
inline const Enemy* Find(const Simulation& s,unsigned id) {
  for(const auto& e:s.Combatants())if(e.id==id)return &e;
  return nullptr;
}
inline Command Play(const Simulation& s,int n,int hz,int take) {
  Command c;c.queueAttack=true;
  const auto w=s.Watch();
  const auto move=[&](Vec2 goal) {
    const auto p=s.Player();const auto d=std::hypot(goal.x-p.x,goal.z-p.z);
    if(d>.25f)c.movement={(goal.x-p.x)/d,(goal.z-p.z)/d};
  };
  if(w.Paid() || !w.Posted() || s.Health()<=0)return {};
  if(take==1 && !w.cut && w.CanRing()) {
    if(w.nearBell)c.interact=w.work==0;
    else move({17,-62.6f});
    return c;
  }
  if(w.Clear()) {
    if(w.nearLedger)c.interact=true;
    else move({21.45f,-57.2f});
    return c;
  }

  const auto p=s.Player();
  const auto* archer=Find(s,110);
  const auto* blade=Find(s,111);
  const auto* foe=take==1 && blade->health>0?blade:archer->health>0?archer:blade->health>0?blade:Find(s,112);
  if(!foe || foe->health<=0)return c;
  const auto q=foe->position;
  if(!s.Map().CanTravel(p,q,.05f)) {move({19.9f,-62.5f});return c;}
  const auto d=std::hypot(q.x-p.x,q.z-p.z);
  if(d>6.3f)move(q);
  if(!s.TargetActor() || s.TargetActor()->id!=foe->id)c.selectActor=foe->id;
  if(d<=6.4f && !s.Attacking() && !s.CastingRecovery()) {
    if(s.Cooldown(1)<=0)c.ability=1;
    else if(s.Cooldown(3)<=0)c.ability=3;
    else if(s.Cooldown(0)<=0)c.ability=0;
  }
  if(s.Health()<s.MaxHealth()*.5f && s.Potions()>0 && s.PotionCooldown()<=0)c.usePotion=true;
  return c;
}
}
