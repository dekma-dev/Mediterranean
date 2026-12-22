#pragma once
#include "tests/DawnTrailFixture.h"
namespace fevertest {
using namespace dawntest;
using F=FeverWard;
using Stage=F::Phase;

inline std::string Manifest(unsigned broken=0) {
  Simulation s;
  if(!s.Load(Dawn(broken?21:0)))throw std::runtime_error("Dawn");
  s.Update(.01f,Order(broken?O::WheelTracks:O::Bearings));
  for(int i=0;i<120*90 && !s.Watch().wagon.Paid();++i)s.Update(1.f/120,Lead(s,broken));
  if(!s.Watch().wagon.Paid() || s.Watch().wagon.broken!=broken)throw std::runtime_error("Missing manifest");
  return s.Save();
}

inline Command Approach(const Simulation& s,bool thunder) {
  const auto f=s.Watch().fever;
  if(f.Offer())return Order(O::Manifest);
  if(f.phase==Stage::Witness)return f.atDriver?Use():Go(s,D::shelter);
  if(f.phase==Stage::Patient && f.atDriver)return Order(O::Infirmary);
  if(f.phase==Stage::Counsel)return f.atCot?Order(thunder?O::Thunder:O::Refuge):Go(s,F::cot);
  if(f.phase==Stage::Armed)return f.atGate?Use():Go(s,F::entrance);
  if(f.phase==Stage::Patient || f.Report())return f.atCot?(s.CanTakeCoach()?Use():Command{}):Go(s,F::cot);
  return {};
}

inline Command Fight(const Simulation& s,bool miss=false,bool bait=true) {
  const auto f=s.Watch().fever;
  Command c;
  if(!s.TargetActor() || s.TargetActor()->id!=F::miron)c.selectActor=F::miron;
  if(f.Tether()) {
    int i=0;
    while(i<3 && f.Broken(i))++i;
    Vec2 dest=F::Guide(i);
    if(miss && !f.misses && !f.mask)dest={41.5f,59.18f};
    if(f.locked) {
      if(f.aligned<0)dest=F::Guide(i);
      else if(i<2)dest=F::Guide(i+1);
      else dest={46.14f,66.51f};
    }
    if(Range(s.Player(),dest)>.42f)c.movement=Go(s,dest).movement;
    return c;
  }
  if(!f.Duel())return {};
  const bool free=!s.Attacking() && !s.CastingRecovery();
  if(f.locked && Range(s.Player(),f.aim)<3.03f) {
    const float sign=f.aim.x>F::heart.x?-1.f:1.f;
    c.movement=Go(s,{f.aim.x+sign*3.57f,f.aim.z}).movement;
    return c;
  }
  if(bait && f.misses==0 && !f.locked && f.timer<3.f && f.timer>F::echoWarning) {
    if(f.range>1.7f)c.movement=Go(s,f.goal).movement;
    return c;
  }
  if(s.Health()<s.MaxHealth()*.55f && free && s.Potions() && s.PotionCooldown()<=0){c.usePotion=true;return c;}
  if(f.range>6.5f)c.movement=Go(s,f.goal).movement;
  else if(free)for(int i:{1,3,0})if(!s.Cooldown(i)){c.ability=i;break;}
  return c;
}
}
