#pragma once
#include "tests/DrownedQuayFixture.h"

namespace milltest {
using namespace quaytest;
using Mill=SaltMill;
using Step=Mill::Stage;

inline std::string Evidence(bool beacon,bool refuge) {
  Simulation s;
  if(!s.Load(Chart(refuge)))throw std::runtime_error("Missing quay chart");
  for(int n=0;n<120*100 && !s.Watch().quay.Paid();++n)
    s.Update(1.f/120,s.Watch().quay.Fighting()?Breakers(s):Sail(s,beacon));
  if(!s.Watch().quay.Paid())throw std::runtime_error("No evidence at the mill");
  return s.Save();
}
inline Command ApproachMill(const Simulation& s,bool medicine) {
  const auto m=s.Watch().mill;
  if(m.Offer())return Order(O::SaltRoad);
  if(m.Search()) {
    const auto i=m.Correct();
    return m.bay==int(i)?Use():Go(s,Mill::bays[i]);
  }
  if(m.stage==Step::Primed)return m.atWheel?Use():Go(s,Mill::capstan);
  if(m.stage==Step::Vault)return m.atDesk?(s.CanTakeCoach()?Use():Command{}):Go(s,Mill::desk);
  if(m.stage==Step::Choice)return Order(medicine?O::Medicine:O::Warrant);
  if(m.Report()) {
    if(m.nearby)return Order(O::Infirmary);
    return m.atLea?Use():Go(s,F::cot);
  }
  return {};
}
inline Command Pressure(const Simulation& s,bool miss=false) {
  const auto m=s.Watch().mill;
  Command c;
  if(!m.Fighting())return c;
  if(!s.TargetActor() || s.TargetActor()->id!=Mill::radek)c.selectActor=Mill::radek;
  const bool ready=!s.Attacking() && !s.CastingRecovery();
  if(s.Health()<s.MaxHealth()*.59f && ready && s.Potions() && s.PotionCooldown()<=0) {
    c.usePotion=true;return c;
  }
  if(!m.Latched()) {
    const auto goal=miss && !m.faults?Mill::centre:Mill::valves[m.Pad()];
    if(Mill::Distance(goal,s.Player())>.5f) {
      c.movement=Go(s,goal).movement;c.sprint=true;return c;
    }
  }
  if(!m.Shield() && ready)
    for(int i:{1,3,0})if(!s.Cooldown(i)){c.ability=i;break;}
  return c;
}
}
