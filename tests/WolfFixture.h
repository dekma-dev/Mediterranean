#pragma once
#include "tests/WatchFixture.h"

namespace watchtest {
// Run through player commands. The two approaches exercise different
// deadlines: damage before release, or reaching the guard at impact.
inline Command SaveWolf(const Simulation& s,bool interrupt,bool missFirst=false) {
  using R=WolfRescue;
  using P=R::Phase;
  using H=TuskHunt;
  const auto w=s.Watch().rescue;
  Command c;
  if(!w.Active())return c;
  const auto p=s.Player();
  const auto move=[&](Vec2 q){
    const float d=H::Distance(p,q);
    if(d>.18f)c.movement={(q.x-p.x)/d,(q.z-p.z)/d};
  };
  const auto fight=[&] {
    if(H::Distance(p,w.Position())>(s.ClassInfo().range>3?5.9f:1.48f))move(w.Position());
    else if(!s.Attacking() && !s.CastingRecovery()) {
      if(!w.Guarded() && s.Cooldown(1)<=0)c.ability=1;
      else if(s.Cooldown(0)<=0)c.ability=0;
    }
  };
  if(w.Aiming()) {
    if(missFirst && !w.wounds)return c;
    if(interrupt && w.phase==P::Draw)fight();
    else move(w.Guard());
  } else if(w.phase==P::Blast) {
    // Do not aim at a moving destination when stepping clear.
    if(H::Distance(p,w.mark)<R::blastRadius+.5f) {
      const auto next=R::Post((w.lane+1)%3,3.f);
      if(H::Distance(w.mark,next)>R::blastRadius+.8f)move(next);
      else move(R::Post(w.lane,3.f));
    }
  } else if(!w.Guarded())fight();
  else if(w.phase==P::Flank)move(R::Post((w.lane+1)%3,interrupt?4.f:2.46f));
  return c;
}
}
