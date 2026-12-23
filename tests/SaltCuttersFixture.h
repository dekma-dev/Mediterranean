#pragma once
#include "tests/LighthouseFixture.h"

namespace salttest {
using namespace lighttest;
using Reef=SaltCutters;
using ReefStage=Reef::Stage;

inline std::string Charts(bool decoy) {
  Simulation s;
  if(!s.Load(Released(decoy,true,decoy)))throw std::runtime_error("No relief crew");
  for(int i=0;i<12000 && !s.Watch().light.Paid();++i)
    s.Update(1.f/120,s.Watch().light.Fighting()?MirrorFight(s):Island(s,decoy));
  if(!s.Watch().light.Paid())throw std::runtime_error("No orders from the lighthouse");
  return s.Save();
}
inline Command ActionAtReef(const Simulation& s,bool miss=false) {
  const auto c=s.Watch().cutters;
  if(!c.nearby)return Order(O::Lightship);
  if(!c.Fighting()) {
    if(c.distance>1.f) {auto cmd=Go(s,c.goal);cmd.sprint=c.Running();return cmd;}
    if(c.Running())return c.CanFire() && std::abs(c.Lead())<.28f && !miss?Use():Command{};
    return s.CanTakeCoach()?Use():Command{};
  }
  Command cmd;
  if(!s.TargetActor() || s.TargetActor()->id!=Reef::skipper)cmd.selectActor=Reef::skipper;
  if(c.JumpNow() && c.eta<.36f && !miss && s.Grounded())cmd.jump=true;
  if(!s.Attacking() && !s.CastingRecovery() && !cmd.jump) {
    if(s.Health()<s.MaxHealth()*.61f && !s.PotionCooldown() && (s.Potions() || s.FieldDoses()))
      cmd.usePotion=true;
    else if(!c.Shield() && (c.eta>1.35f || c.eta<0)) {
      const auto e=s.TargetActor();
      if(e && s.Class()==ClassId::Warrior && Lamp::Dist(e->position,s.Player())>1.6f)
        cmd.movement=Go(s,e->position).movement;
      else for(int i:{1,3,0})if(!s.Cooldown(i)){cmd.ability=i;break;}
    }
  }
  return cmd;
}
}
