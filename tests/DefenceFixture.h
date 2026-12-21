#pragma once
#include "tests/SealFixture.h"

namespace defencetest {
using namespace rpg;
using D=VillageDefence;
using O=WatchOrder;
using sealtest::Use;
using sealtest::Order;
using sealtest::Range;

// The saved supplies are earned through the campaign. No hand-authored state.
inline std::string AfterRaid(bool west,bool both,unsigned mask) {
  Simulation s;
  if(!s.Load(sealtest::Village()))throw std::runtime_error("Load investigation");
  sealtest::Play plan(west,both,!west,mask);
  for(int i=0;i<80*120 && !s.Watch().raid.Paid();++i)s.Update(1.f/120,plan.Step(s,120));
  if(!s.Watch().raid.Paid())throw std::runtime_error("Complete the investigation");
  for(int i=0;i<360;++i)s.Update(1.f/120,{});
  return s.Save();
}
inline Command Go(const Simulation& s,Vec2 goal) {
  Command c;
  auto p=s.Player();
  if(!s.Map().CanTravel(p,goal,.46f)) {
    const auto path=s.Map().FindPath(p,goal,.46f);
    if(!path.empty())goal=path.front();
  }
  const float d=Range(p,goal);
  if(d>.16f)c.movement={(goal.x-p.x)/d,(goal.z-p.z)/d};
  return c;
}

inline Command Play(const Simulation& s,O order,bool fire=true) {
  const auto d=s.Watch().defence;
  const auto p=s.Player();
  if(s.Health()<=0 || d.Secured())return {};
  if(d.Dormant())return Order(order);
  if(d.Report())return d.atScout?(s.CanTakeCoach()?Use():Command{}):Go(s,BrokenSeal::scout);
  const int right=d.wave && d.stock?1:0;
  const Vec2 pad{right?1.81f:-1.81f,-21.17f};
  if(d.Ready()) {
    if(Range(p,pad)>.48f)return Go(s,pad);
    return s.CanTakeCoach()?Use():Command{};
  }
  const auto* ram=watchtest::Find(s,d.Id(0));
  if(!ram)throw std::runtime_error("Missing ram");
  // Sprint out of the captain's tempest and sidestep his committed thrust.
  if(d.wave==2) {
    const auto& boss=*watchtest::Find(s,d.Id(1));
    if(boss.health>0 && boss.windup>0 && boss.windup<1.32f && boss.bossAttack) {
      Command dodge;dodge.sprint=true;
      if(boss.bossAttack==1) {
        const auto distance=Range(p,boss.position);
        if(distance>4.15f)return {};
        dodge.movement={(p.x-boss.position.x)/std::max(.01f,distance),(p.z-boss.position.z)/std::max(.01f,distance)};
      } else {
        const float x=std::cos(boss.facing),z=-std::sin(boss.facing);
        const auto lateral=(p.x-boss.position.x)*x+(p.z-boss.position.z)*z;
        if(std::abs(lateral)>2)return {};
        const float sign=lateral<0?-1.f:1.f;
        dodge.movement={x*sign,z*sign};
      }
      return dodge;
    }
  }
  if(!s.Attacking() && !s.CastingRecovery()) {
    if(s.Health()<s.MaxHealth()*.64f && s.Potions()>0 && s.PotionCooldown()==0) {
      Command c;c.usePotion=true;return c;
    }
    if(fire && d.liveRam && d.cooldown<=0) {
      if(d.station==right)return Use();
      if(Range(p,pad)<6 && ram->position.z<-25.f)return Go(s,pad);
    }
  }
  const Enemy* target=nullptr;
  for(unsigned i=d.Count();i>1;--i) {
    const auto* escort=watchtest::Find(s,d.Id(i-1));
    if(escort && escort->health>0){target=escort;break;}
  }
  if(d.liveRam && (!target || ram->position.z>=-25.f))target=ram;
  if(!target)return {};
  Command c;
  if(!s.TargetActor() || s.TargetActor()->id!=target->id)c.selectActor=target->id;
  if(Range(p,target->position)>6.3f) {
    auto goal=target->position;
    if(target!=ram || !fire || d.cooldown>2.2f)c.movement=Go(s,goal).movement;
    else c.movement=Go(s,pad).movement;
  } else if(!s.Attacking() && !s.CastingRecovery()) {
    for(int i:{1,3,0})if(s.Cooldown(i)<=0){c.ability=i;break;}
  }
  return c;
}
}
