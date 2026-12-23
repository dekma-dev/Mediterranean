#pragma once
#include "game/Simulation.h"
namespace irontest {
using namespace rpg;
using B=IronBell;
using Beat=B::Beat;
using Phase=GateDrill::Phase;
inline Command Act(const Simulation& s) {
  const auto& t=s.Gate().bell;
  Command c;
  if(s.Gate().phase!=Phase::Battle)return c;
  const auto p=s.Player();
  const auto walk=[&](Vec2 target,float stop=.45f) {
    if(B::Distance(p,target)>stop){c.movement={target.x-p.x,target.z-p.z};c.sprint=true;}
  };
  const auto* e=s.TargetActor();
  if(!e || e->health<=0) {
    for(auto& a:s.Enemies())if(a.health>0){e=&a;c.selectActor=a.id;break;}
  }
  if(!e)return c;
  if(t.wave==1 && s.Level()>=5 && !s.Attacking() && e->health<=e->MaxHealth()*.44f)
    for(const auto& other:s.Enemies())if(other.health>other.MaxHealth()*.44f){e=&other;c.selectActor=e->id;}
  bool attack=!t.Protected(e->id);
  if(t.wave==2 && t.shields) {
    if(t.beat==Beat::Locked)walk({B::centre.x+(t.mark.x>B::centre.x?-5.f:5.f),B::centre.z});
    else walk(B::centre);
    attack=false;
  } else if(t.wave==3 && t.beat!=Beat::Exposed) {
    if(t.beat==Beat::Refuge)walk(t.mark);
    else {
      walk({B::centre.x-3.f,B::centre.z-2.f});
      const float until=B::Distance(p,B::centre)*t.duration/B::boundary-t.elapsed;
      c.jump=t.beat==Beat::Surge && !t.crossed && until<=.27f && s.Grounded();
    }
    attack=!t.plates && s.Class()!=ClassId::Warrior && ((t.beat==Beat::Refuge && t.Remaining()>1.25f) ||
      (t.beat==Beat::Gather && t.Remaining()>1.3f));
  } else if(attack && s.Class()==ClassId::Warrior)walk(e->position,1.55f);
  if(e->Boss() && e->windup>0 && t.beat==Beat::Exposed && !s.Attacking()) {
    const float angle=std::atan2(p.x-e->position.x,p.z-e->position.z);
    walk({e->position.x+5.5f*std::sin(angle),e->position.z+5.5f*std::cos(angle)});
    attack=false;
  }
  if(!s.Attacking() && !s.CastingRecovery()) {
    if(s.Health()<s.MaxHealth()*.62f && !s.PotionCooldown() && s.Potions())c.usePotion=true;
    else if(s.Class()==ClassId::Mage && s.Level()>=5 && !s.Cooldown(3) && !s.Barrier() && t.wave!=3)c.ability=3;
    else if(attack && !c.movement.x && !c.movement.z) {
      if(s.Level()==10 && s.Class()==ClassId::Mage) {
        for(int k:{8,9,1,0})if(!s.Cooldown(k)){c.ability=k;break;}
      } else for(int k:{1,0,12})if(!s.Cooldown(k)){c.ability=k;break;}
    }
  }
  return c;
}
}
