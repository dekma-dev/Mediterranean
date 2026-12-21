#pragma once
#include "tests/WatchFixture.h"
#include <stdexcept>

namespace northtest {
using namespace rpg;
using N=NorthRoad;
using P=N::Phase;
inline Command Order(WatchOrder o) {Command c;c.watchOrder=o;return c;}
inline float Range(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
inline std::string Ledger(bool alarm) {
  Simulation s;
  if(!s.CreateCharacter(ClassId::Mage,"Raven"))throw std::runtime_error("Mage profile");
  s.Update(1.f/120,watchtest::Start(!alarm));
  for(int n=0;n<30*120 && !s.Watch().Paid();++n)s.Update(1.f/120,watchtest::Play(s,n,120,alarm?2:1));
  if(!s.Watch().Paid() || s.Watch().rung!=alarm)throw std::runtime_error("Ledger not earned");
  for(int i=0;i<600;++i) {
    Command c;c.firstAid=i==240;
    s.Update(1.f/120,c);
  }
  return s.Save();
}
// 0: follow the lantern, 1: shoot at departure, 2: crowd the runner and fight the post.
inline Command Play(const Simulation& s,int take) {
  Command c;
  const auto n=s.Watch().north;
  if(!n.Active() || s.Health()<=0)return c;
  const auto p=s.Player();
  const auto move=[&](Vec2 q) {
    const auto dist=Range(p,q);
    if(dist>.08f)c.movement={(q.x-p.x)/dist,(q.z-p.z)/dist};
  };
  if(n.Clear()) {
    if(!n.nearSignal)move(N::signal);
    else if(!n.raising && !s.Attacking())c.interact=true;
    return c;
  }
  const auto* runner=watchtest::Find(s,N::messenger);
  const auto* captain=watchtest::Find(s,N::officer);
  if(!runner || !captain)throw std::runtime_error("Missing courier or captain");
  const auto* foe=runner->health>0?runner:captain;
  if(!s.TargetActor() || s.TargetActor()->id!=foe->id)c.selectActor=foe->id;
  if(!n.Fight() && take!=1) {
    if(n.phase==P::Waiting || n.range>(take==0?8.0f:n.phase==P::Running?6.7f:2.0f))move(n.mark);
    return c;
  }
  const auto d=Range(p,foe->position);
  const float toBoss=Range(p,captain->position);
  if(take==2 && captain->windup>0 && captain->windup<1.10f &&
      ((captain->bossAttack==0 && toBoss<5.85f && Range(p,N::captain)<9.5f) || (captain->bossAttack==1 && toBoss<4.2f))) {
    c.sprint=true;move({p.x+(p.x-captain->position.x),p.z+(p.z-captain->position.z)});
    return c;
  }
  if(take==2 && captain->windup>0 && captain->windup<.9f && captain->bossAttack==2 &&
     std::abs((p.x-captain->position.x)*std::cos(captain->facing)-(p.z-captain->position.z)*std::sin(captain->facing))<2.1f) {
    c.sprint=true;const float side=p.x>captain->home.x?-1.f:1.f;c.movement={side*std::cos(captain->facing),-side*std::sin(captain->facing)};return c;
  }
  if(d>5.85f)move(foe->position);
  else if(!s.Attacking() && !s.CastingRecovery()) {
    if(s.Cooldown(1)<=0)c.ability=1;
    else if(s.Cooldown(3)<=0)c.ability=3;
    else if(s.Cooldown(0)<=0)c.ability=0;
  }
  if(s.Health()<s.MaxHealth()*.54f && s.Potions()>0 && s.PotionCooldown()<=0)c.usePotion=true;
  return c;
}
}
