#pragma once
#include "tests/SaltCuttersFixture.h"

namespace ledgertest {
using namespace salttest;
using Debt=rpg::TideLedger;
using Stage=Debt::Stage;
using Beat=Debt::Beat;
inline std::string Sealed(bool decoy) {
  Simulation s;
  if(!s.Load(Charts(decoy)))throw std::runtime_error("Missing charts");
  for(int i=0;i<120*140 && !s.Watch().cutters.Paid();++i)s.Update(1.f/120,ActionAtReef(s));
  if(!s.Watch().cutters.Paid())throw std::runtime_error("Failed to seize the ledger");
  return s.Save();
}
inline Command Approach(const Simulation& s,Vec2 goal,float stop=.82f) {
  if(Debt::Dist(goal,s.Player())<=stop)return {};
  auto c=Go(s,goal);c.sprint=true;return c;
}
inline Command Act(const Simulation& s,bool fleet=false,bool wrong=false) {
  const auto v=s.Watch().inquest;
  if(v.Paid())return {};
  if(!v.nearby)return Order(O::TidePassage);
  if(!v.Fighting()) {
    auto p=v.goal;
    if(v.stage==Stage::Identify)p=Debt::stalls[v.suspect^unsigned(wrong && !v.ruledOut)];
    if(v.stage==Stage::Verdict)p=Debt::verdict[fleet];
    if(Debt::Dist(p,s.Player())>.82f)return Approach(s,p);
    return s.CanTakeCoach()?Use():Command{};
  }
  auto p=Debt::court;
  if(v.beat==Beat::Bait)p.z-=3.4f;
  if(v.HasStain())p=v.Pad();
  if(v.beat==Beat::Scatter)p.x+=6;
  const auto* e=s.TargetActor();
  if(v.beat==Beat::Open && e && s.Class()==ClassId::Warrior)p=e->position;
  auto c=Approach(s,p,1);
  if(!e || e->id!=Debt::buyer)c.selectActor=Debt::buyer;
  if(!s.Attacking() && !s.CastingRecovery()) {
    if(s.Health()<s.MaxHealth()*.56f && !s.PotionCooldown() && (s.Potions() || s.FieldDoses()))c.usePotion=true;
    else if(v.beat==Beat::Open && e && Debt::Dist(s.Player(),p)<1.1f)
      for(int k:{1,0,12})if(!s.Cooldown(k)){c.ability=k;break;}
  }
  return c;
}
}
