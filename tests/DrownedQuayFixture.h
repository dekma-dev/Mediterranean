#pragma once
#include "tests/FeverWardFixture.h"
namespace quaytest {
using namespace fevertest;
using Q=DrownedQuay;
using Leg=Q::Stage;
inline std::string Chart(bool beacon=false) {
  Simulation s;
  if(!s.Load(Manifest(beacon?7:0)))throw std::runtime_error("Manifest");
  for(int i=0;i<120*90 && !s.Watch().fever.Paid();++i)
    s.Update(1.f/120,s.Watch().fever.Fighting()?Fight(s,beacon):Approach(s,!beacon));
  if(!s.Watch().fever.Paid())throw std::runtime_error("Missing chart");
  return s.Save();
}

inline Command Sail(const Simulation& s,bool beacon) {
  const auto q=s.Watch().quay;
  if(q.Offer())return Order(O::Chart);
  if(q.stage==Leg::Survey)return q.atWreck?Use():Go(s,Q::wreck);
  if(q.stage==Leg::Chart)return Order(beacon?O::Beacon:O::Ford);
  if(q.Crossing()) {
    if(q.beacon) {
      if(!q.atTower)return Go(s,Q::tower);
      return q.Aligned()?Use():Command{};
    }
    if(q.stake==int(q.links))return q.Low()?Use():Command{};
    return Go(s,Q::stakes[q.links]);
  }
  if(q.stage==Leg::Ready)return q.atWheel?Use():Go(s,Q::wheel);
  if(q.stage==Leg::Rescue)return q.atCage?(s.CanTakeCoach()?Use():Command{}):Go(s,Q::cage);
  if(q.Report()) {
    if(q.atShore)return Order(O::Infirmary);
    return q.atLea?Use():Go(s,F::cot);
  }
  return {};
}

inline Command Breakers(const Simulation& s,bool miss=false) {
  const auto q=s.Watch().quay;
  Command c;
  if(!q.Fighting())return c;
  const Enemy* target=nullptr;
  for(const auto& a:s.Combatants())if(a.health>0 && Q::Member(a.id))target=&a;
  if(!target)return c;
  if(!s.TargetActor() || s.TargetActor()->id!=target->id)c.selectActor=target->id;
  const bool free=!s.Attacking() && !s.CastingRecovery();
  if(s.Health()<s.MaxHealth()*.62f && free && s.Potions() && s.PotionCooldown()<=0){c.usePotion=true;return c;}
  const bool moving=!(q.contacts&1) && q.clock>.62f;
  if(moving) {
    const float x=miss && !q.faults?Q::centre.x:q.Gap();
    if(std::abs(s.Player().x-x)>.41f) {
      c.movement=Go(s,{x,s.Player().z}).movement;c.sprint=true;
      return c;
    }
  }
  if(Range(target->position,s.Player())>7.25f && !moving)c.movement=Go(s,target->position).movement;
  else if(free)for(int i:{1,3,0})if(!s.Cooldown(i)){c.ability=i;break;}
  return c;
}
}
