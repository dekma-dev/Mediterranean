#pragma once
#include "tests/SaltMillFixture.h"

namespace tolltest {
using namespace milltest;
using Customs=Tollhouse;
using LegT=Customs::Stage;
inline std::string Papers(bool witness,bool medicine) {
  Simulation s;
  if(!s.Load(Evidence(witness,witness)))throw std::runtime_error("No mill route");
  for(int n=0;n<120*100 && !s.Watch().mill.Paid();++n)
    s.Update(1.f/120,s.Watch().mill.Fighting()?Pressure(s):ApproachMill(s,medicine));
  if(!s.Watch().mill.Paid())throw std::runtime_error("Missing tollhouse papers");
  return s.Save();
}
inline Command Intercept(const Simulation& s,bool deal=false) {
  const auto t=s.Watch().toll;
  if(t.Offer())return Order(O::TollRoad);
  if(t.stage==LegT::Terms)return Order(deal?O::Informant:O::Trial);
  if(t.stage==LegT::Evidence && t.here && t.Lit())return {};
  if(t.here)return t.Racing() && t.catches==2?Command{}:Use();
  auto c=Go(s,t.goal);c.sprint=t.Racing();return c;
}
inline Command ShelteredDuel(const Simulation& s,bool risk=false) {
  const auto t=s.Watch().toll;
  Command c;
  if(!t.Fighting())return c;
  if(!s.TargetActor() || s.TargetActor()->id!=Customs::orsen)c.selectActor=Customs::orsen;
  const bool ready=!s.Attacking() && !s.CastingRecovery();
  if(s.Health()<s.MaxHealth()*.64f && ready && (s.Potions() || s.FieldDoses()) && s.PotionCooldown()<=0) {
    c.usePotion=true;return c;
  }
  const bool open=risk && !t.round;
  if(open && Customs::Dist(s.Player(),Customs::centre)>.45f) {
    c.movement=Go(s,Customs::centre).movement;c.sprint=true;return c;
  }
  if(!open && t.Remaining()<2.64f && !t.covered) {
    c.movement=Go(s,t.Refuge()).movement;c.sprint=true;return c;
  }
  if(ready && (open || t.Remaining()>2.74f || t.covered))
    for(int i:{1,3,0})if(!s.Cooldown(i)){c.ability=i;break;}
  return c;
}
}
