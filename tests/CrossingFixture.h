#pragma once
#include "tests/ConvoyFixture.h"
namespace nighttest {
using namespace convoytest;
using Night=NightCrossing;
inline std::string Hospital() {
  Simulation s;
  if(!s.Load(Signal(0)))throw std::runtime_error("Load beacon");
  s.Update(1.f/120,Order(O::Hollow));
  for(int i=0;i<60*120 && !s.Watch().convoy.Paid();++i)s.Update(1.f/120,Play(s,0));
  if(!s.Watch().convoy.Paid())throw std::runtime_error("Deliver supplies");
  for(int i=0;i<360;++i)s.Update(1.f/120,{});
  return s.Save();
}
// Each bit allows the corresponding lookout to see the lantern.
inline Command Lead(const Simulation& s,unsigned reveal) {
  const auto n=s.Watch().night;
  const auto p=s.Player();
  Command c;
  if(s.Health()<=0 || !n.Active())return c;
  const auto move=[&](Vec2 q) {
    const auto d=Range(p,q);
    if(d>.14f)c.movement={(q.x-p.x)/d,(q.z-p.z)/d};
  };
  if(n.Fighting()) {
    const auto* a=watchtest::Find(s,Night::first+((n.alarm&n.standing)&1?0:1));
    if(!a)throw std::runtime_error("Missing lookout");
    if(!s.TargetActor() || s.TargetActor()->id!=a->id)c.selectActor=a->id;
    if(Range(p,a->position)>5.6f)move(a->position);
    else if(!s.Attacking() && !s.CastingRecovery()) {
      for(int id:{1,3,0})if(s.Cooldown(id)<=0) {c.ability=id;break;}
    }
    if(s.Health()<s.MaxHealth()*.53f && s.Potions()>0 && s.PotionCooldown()<=0)c.usePotion=true;
    return c;
  }
  if(n.Escaped()) {
    if(n.distance>2.5f)move(Night::exit);
    else if(s.CanTakeCoach())c.interact=true;
    return c;
  }
  bool cover=false;
  for(int i=0;i<2;++i)if(!((n.alarm|reveal)&(1u<<i)) && n.Swept(i,n.Position()))cover=true;
  c.interact=cover==n.lit;
  move(Night::Path(n.u+.068f));
  return c;
}
}
