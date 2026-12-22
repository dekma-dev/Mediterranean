#pragma once
#include "tests/TollhouseFixture.h"

namespace anchortest {
using namespace tolltest;
using Ship=Anchorage;
using LegA=Ship::Stage;

inline std::string Verdict(bool password,bool medicine=true,bool witness=false) {
  Simulation s;
  if(!s.Load(Papers(witness,medicine)))throw std::runtime_error("Toll receipt");
  for(int n=0;n<10800 && !s.Watch().toll.Paid();++n)
    s.Update(1.f/120,s.Watch().toll.Fighting()?ShelteredDuel(s):Intercept(s,password));
  if(!s.Watch().toll.Paid())throw std::runtime_error("No verdict");
  return s.Save();
}
inline Command Board(const Simulation& s) {
  const auto a=s.Watch().harbour;
  if(a.Offer())return Order(O::BlackSail);
  if(a.here)return Use();
  auto c=Go(s,a.goal);c.sprint=a.Timed();return c;
}
inline Command Duel(const Simulation& s,bool takeHit=false) {
  Command c;
  const auto a=s.Watch().harbour;
  if(!a.Fighting())return c;
  if(!s.TargetActor() || s.TargetActor()->id!=Ship::captain)c.selectActor=Ship::captain;
  const bool ready=!s.Attacking() && !s.CastingRecovery();
  if(ready && s.Health()<.63f*s.MaxHealth() && s.PotionCooldown()<=0 && (s.Potions() || s.FieldDoses()))
    c.usePotion=true;
  auto run=[&](Vec2 p){c.movement=Go(s,p).movement;c.sprint=true;};
  if(a.locked && !(takeHit && !a.broken)) {
    if(Ship::Dist(s.Player(),a.aim)<3.6f || (!a.Shield() && Ship::Dist(s.Player(),Ship::Mirror(a.aim))<3.6f)) {
      const auto aim=a.aim;
      run(std::abs(aim.x-54)>4.f?Ship::centre:Vec2{54,aim.z>114?108.f:120.f});
      return c;
    }
  } else if(a.Shield() && a.distance>.75f)run(a.goal);
  if(!a.Shield() && ready && !c.usePotion && !a.locked && a.Boundary()>.39f)
    for(int i:{1,3,0})if(!s.Cooldown(i)){c.ability=i;break;}
  return c;
}
}
