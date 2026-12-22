#pragma once
#include "tests/AfterBellFixture.h"
namespace vigiltest {
using namespace belltest;
using V=LastVigil;
using P=V::Phase;

// The preview and tests drive the entire chain rather than forging a receipt.
inline std::string Delivery(unsigned mask,bool wood=false) {
  Simulation s;
  if(!s.Load(EndSiege(wood)))throw std::runtime_error("Siege");
  for(int i=0;i<120*70 && !s.Watch().after.Paid();++i)s.Update(1.f/120,Play(s));
  for(int i=0;i<120*8 && !s.Watch().atVillage;++i)s.Update(1.f/120,Go(s,WorldMap::spawn));
  s.Update(.01f,Order(O::Sawmill));
  for(int i=0;i<120*50 && !s.Watch().after.cargo.Done();++i)s.Update(1.f/120,Drive(s,mask));
  for(int i=0;i<120;++i)s.Update(1.f/120,{});
  if(!s.Watch().after.cargo.Done() || s.Watch().after.cargo.boxes!=mask)throw std::runtime_error("Delivery");
  return s.Save();
}

inline Command Step(const Simulation& s,unsigned miss=0,bool fix=true) {
  const auto v=s.Watch().vigil;
  if(s.Health()<=0 || v.Paid() || v.Offer() || v.phase==P::Failed)return {};
  if(v.Ready())return v.atHearth?(s.CanTakeCoach()?Use():Command{}):Go(s,V::hearth);
  if(v.Report())return v.atScout?(s.CanTakeCoach()?Use():Command{}):Go(s,BrokenSeal::scout);
  auto run=[&](Vec2 p){auto c=Go(s,p);c.sprint=true;return c;};
  const bool free=!s.Attacking() && !s.CastingRecovery();
  if(v.Incoming() && !(miss&(1u<<v.shots)) && !v.armed && v.remaining<2.95f) {
    if(v.station!=v.Lane())return run(V::post[v.Lane()]);
    if(v.Open())return free?Use():Command{};
    if(v.remaining<2.25f)return {};
  }
  if(free && s.Health()<s.MaxHealth()*.62f && s.Potions()>0 && !s.PotionCooldown()){
    Command c;c.usePotion=true;return c;
  }
  if(fix && v.repairs && (v.phase==P::Lull || !v.Incoming())) {
    if(v.CanRepair())return free?Use():Command{};
    for(int k=0;k<2;++k)if(v.light[k]<V::full)return run(V::post[k]);
  }
  const Enemy* target=nullptr;
  for(const auto& e:s.Combatants())if(V::Member(e.id) && e.health>0)target=&e;
  if(!target)return {};
  Command c;
  if(!s.TargetActor() || s.TargetActor()->id!=target->id)c.selectActor=target->id;
  if(Range(s.Player(),target->position)>6.3f)c.movement=Go(s,target->position).movement;
  else if(free)for(int i:{1,3,0})if(s.Cooldown(i)<=0){c.ability=i;break;}
  return c;
}
}
