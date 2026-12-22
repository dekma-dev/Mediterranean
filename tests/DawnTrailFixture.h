#pragma once
#include "tests/LastVigilFixture.h"
namespace dawntest {
using namespace vigiltest;
using D=DawnTrail;
using Phase=D::Phase;
inline std::string Dawn(unsigned missed=0) {
  Simulation s;
  if(!s.Load(Delivery(0,true)))throw std::runtime_error("Supplies");
  s.Update(.01f,Order(O::LampOil));
  for(int i=0;i<120*100 && !s.Watch().vigil.Paid();++i)s.Update(1.f/120,vigiltest::Step(s,missed,false));
  if(!s.Watch().vigil.Paid())throw std::runtime_error("Night watch");
  return s.Save();
}
inline Command Lead(const Simulation& s,unsigned lose=0,bool reverse=false) {
  const auto d=s.Watch().wagon;
  const bool free=!s.Attacking() && !s.CastingRecovery() && s.Grounded();
  if(!d.Active() || s.Health()<=0)return {};
  if(d.Searching() && d.mirrors && !d.reads && reverse && d.lens!=1)return Go(s,LastVigil::post[1]);
  if(d.Fighting()){
    if(d.CanSpring()) {
      if(!d.atNet)return Go(s,D::snare);
      if(free)return Use();
      return {};
    }
    if(free && s.Health()<.6f*s.MaxHealth() && s.Potions() && !s.PotionCooldown()) {
      Command c;c.usePotion=true;return c;
    }
    const Enemy* target=nullptr;
    for(const auto& e:s.Combatants())if(D::Member(e.id) && e.health>0)target=&e;
    if(!target)return {};
    Command c;
    if(!s.TargetActor() || s.TargetActor()->id!=target->id)c.selectActor=target->id;
    if(Range(s.Player(),target->position)>6.3f)c.movement=Go(s,target->position).movement;
    else if(free)for(int i:{1,3,0})if(s.Cooldown(i)<=0){c.ability=i;break;}
    return c;
  }
  if(d.Choosing()) {
    const bool risk=lose&(1u<<d.leg);
    const int side=d.leg==2?int(reverse):int(d.NeedBrake(d.leg,0)!=risk);
    if(d.pad!=side || d.range>1.05f)return Go(s,D::Pad(d.leg,side));
    return free?Use():Command{};
  }
  if(d.Walking()) {
    if(d.leg==D::forks)return d.range>1.9f?Go(s,d.goal):Command{};
    if(lose&(1u<<d.leg))return Go(s,{d.goal.x,d.goal.z+3.5f});
    return d.range>.94f?Go(s,d.goal):Command{};
  }
  if(d.Report())return d.atScout?(s.CanTakeCoach()?Use():Command{}):Go(s,d.goal);
  if(d.phase==Phase::Found)return Go(s,D::camp);
  if(d.atGoal)return free?Use():Command{};
  return Go(s,d.goal);
}
}
