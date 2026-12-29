#pragma once
#include "tests/IronBellFixture.h"

namespace irontest {
// A normal command stream, including target changes, sidesteps and invocations.
// The pilot reads the same geometric warnings available to the HUD.
inline Command ChoirAct(const Simulation& s,bool invoke=true) {
  Command c;
  const auto& t=s.Gate().bell;
  if(s.Gate().phase!=Phase::Battle)return c;
  const auto p=s.Player();
  const auto walk=[&](Vec2 to,float stop=.28f) {
    const float d=B::Distance(to,B::centre);
    if(d>7.5f)to={B::centre.x+7.5f*(to.x-B::centre.x)/d,B::centre.z+7.5f*(to.z-B::centre.z)/d};
    if(B::Distance(p,to)>stop){c.movement={to.x-p.x,to.z-p.z};c.sprint=true;}
  };
  if(t.plates) {
    if(t.beat==Beat::Chant)walk(t.BeamAt(3.1f,3.f));
    else {
      int j=0;while(j<2 && !(t.plates&(1<<j)))++j;
      walk({B::centre.x+3.4f*B::chords[j].x,B::centre.z+3.4f*B::chords[j].z});
    }
    return c;
  }
  const auto& r=s.Engraving();
  if(t.wave==1 && invoke && (r.kind==Rune::Ember || r.kind==Rune::Bastion) && !r.uses &&
     !s.Attacking() && !s.CastingRecovery() && s.Enemies()[0].health>0 && s.Enemies()[1].health>0)
    c.selectActor=s.Enemies()[0].health>=s.Enemies()[1].health?B::cantor:B::cantor+1;
  if(t.wave==1 && invoke && r.kind==Rune::Storm && r.charges && !r.uses)
    for(const auto& a:s.Enemies())if(a.id!=r.foe && a.health>0)c.selectActor=a.id;
  if(invoke && s.InvocationAim().valid && (t.wave==3 || s.InvocationAim().targets==2))c.invoke=true;
  auto* e=s.TargetActor();
  if(c.selectActor)for(const auto& a:s.Enemies())if(a.id==c.selectActor)e=&a;
  if(!e || e->health<=0) {
    for(const auto& a:s.Enemies())if(a.health>0){e=&a;c.selectActor=a.id;break;}
  }
  if(!e)return c;
  if(t.wave==1 && invoke && !t.duet && (r.call.pending || c.invoke))return c;
  if(t.beat==Beat::Echo && t.InBeam(p)) {
    walk(t.BeamAt(-2,3.2f));return c;
  }
  if(e->Boss() && e->windup>0 && !s.Attacking()) {
    const float a=std::atan2(p.x-e->position.x,p.z-e->position.z);
    if(e->bossAttack==2)walk({p.x+2.5f*std::cos(a),p.z-2.5f*std::sin(a)});
    else walk({e->position.x+6.5f*std::sin(a),e->position.z+6.5f*std::cos(a)});
    return c;
  }
  if(s.Health()<s.MaxHealth()*.58f && !s.PotionCooldown() && s.Potions())c.usePotion=true;
  else if(s.Class()==ClassId::Warrior && B::Distance(p,e->position)>1.6f)walk(e->position);
  else if(!s.Attacking() && !s.CastingRecovery()) {
    if(t.wave==1 && invoke && r.kind==Rune::Storm && !r.uses) {
      if(!r.call.Ready() && !s.Cooldown(0))c.ability=0;
    } else for(int k:{1,0,12})if(!s.Cooldown(k)){c.ability=k;break;}
  }
  return c;
}
}
