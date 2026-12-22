#pragma once
#include "tests/AnchorageFixture.h"

namespace lighttest {
using namespace anchortest;
using Lamp=Lighthouse;
using PhaseL=Lamp::Stage;

inline std::string Released(bool password,bool medicine=true,bool witness=false) {
  Simulation s;
  if(!s.Load(Verdict(password,medicine,witness)))throw std::runtime_error("Lighthouse verdict");
  for(int n=0;n<12000 && !s.Watch().harbour.Paid();++n)
    s.Update(1.f/120,s.Watch().harbour.Fighting()?Duel(s):Board(s));
  if(!s.Watch().harbour.Paid())throw std::runtime_error("Gunners still prisoner");
  return s.Save();
}
inline Command Island(const Simulation& s,bool decoy=false) {
  const auto l=s.Watch().light;
  if(l.Paid())return {};
  if(!l.nearby)return Order(O::Lightship);
  if(l.Guiding())return l.Aligned() && std::abs(l.Beam()-l.Bearing())<.016f?Use():Command{};
  if(l.distance>1.24f)return Go(s,l.goal);
  if(!s.CanTakeCoach())return {};
  return l.stage==PhaseL::Papers?Order(decoy?O::Decoy:O::Publish):Use();
}
inline Command MirrorFight(const Simulation& s,bool miss=false) {
  Command c;
  const auto l=s.Watch().light;
  if(!l.Fighting())return c;
  const auto actor=s.TargetActor();
  if(!actor || actor->id!=Lamp::clerk)c.selectActor=Lamp::clerk;
  const bool ready=!s.Attacking() && !s.CastingRecovery();
  if(ready && s.Health()<.65f*s.MaxHealth() && s.PotionCooldown()<=0 && (s.Potions() || s.FieldDoses()))
    c.usePotion=true;
  if(miss && !l.faults)return c;
  auto move=[&](Vec2 p){c.movement=Go(s,p).movement;c.sprint=true;};
  if(l.Shield() || l.Remaining()<2.2f) {
    if(l.distance>.7f){move(l.Safe());return c;}
  } else if(s.Class()==ClassId::Warrior && actor && Lamp::Dist(actor->position,s.Player())>1.6f) {
    move(actor->position);return c;
  }
  if(!l.Shield() && ready && !c.usePotion)
    for(int i:{1,3,0})if(!s.Cooldown(i)){c.ability=i;break;}
  return c;
}
}
