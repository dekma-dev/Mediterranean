#pragma once
#include "tests/NorthFixture.h"
namespace convoytest {
using namespace rpg;
using C=ReliefConvoy;
using P=C::Phase;
using O=WatchOrder;
using northtest::Range;
using northtest::Order;

inline std::string Signal(int take) {
  Simulation s;
  if(!s.Load(northtest::Ledger(take==2)))throw std::runtime_error("Gate save");
  s.Update(1.f/120,Order(O::North));
  for(int n=0;n<50*120 && !s.Watch().north.paid;++n)s.Update(1.f/120,northtest::Play(s,take));
  if(!s.Watch().north.paid)throw std::runtime_error("No signal on the northern road");
  for(int n=0;n<5*120;++n)s.Update(1.f/120,{});
  return s.Save();
}
// Rescue 0 attacks on sight, 1 takes the first shot and 2 lets the axle break.
inline Command Play(const Simulation& s,int rescue) {
  const auto c=s.Watch().convoy;
  const auto p=s.Player(),q=c.Position();
  Command cmd;
  const auto move=[&](Vec2 to) {
    const auto d=Range(p,to);
    if(d>.14f)cmd.movement={(to.x-p.x)/d,(to.z-p.z)/d};
  };
  if(!c.Active() || s.Health()<=0)return cmd;
  if(c.phase==P::March) {
    if(c.distance>3.1f)move(q);
    return cmd;
  }
  if(c.Stopped()) {
    if(!c.atCart)move(q);
    else if((c.damage==3 || (rescue==1 && s.Health()<s.MaxHealth()*.5f)) && !c.work && s.Health()<s.MaxHealth() && c.cleared==1) {
      if(!s.Care().active && s.Care().wait<=0)cmd.firstAid=true;
    } else if(!c.work && !s.Attacking() && !s.CastingRecovery())cmd.interact=true;
    return cmd;
  }
  const auto* slinger=watchtest::Find(s,c.Shooter());
  const auto* blade=watchtest::Find(s,c.Shooter()+1);
  if(!slinger)throw std::runtime_error("Missing ambush leader");
  if(rescue==1 && !c.cleared && !c.blocks && !c.damage) {
    move(c.At(.57f));return cmd;
  }
  if(rescue==2 && !c.cleared && c.damage<3) {
    const float h=c.Heading();
    move({q.x-2.f*std::sin(h),q.z-2.f*std::cos(h)});
    return cmd;
  }
  const auto* target=slinger->health>0?slinger:blade;
  if(!target || target->health<=0)return cmd;
  if(!s.TargetActor() || s.TargetActor()->id!=target->id)cmd.selectActor=target->id;
  if(Range(p,target->position)>5.85f)move(target->position);
  else if(!s.Attacking() && !s.CastingRecovery()) {
    if(s.Cooldown(1)<=0)cmd.ability=1;
    else if(s.Cooldown(3)<=0)cmd.ability=3;
    else if(s.Cooldown(0)<=0)cmd.ability=0;
  }
  if(s.Health()<s.MaxHealth()*.54f && s.Potions()>0 && s.PotionCooldown()<=0)cmd.usePotion=true;
  return cmd;
}
}
