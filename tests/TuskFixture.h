#pragma once
#include "tests/WatchFixture.h"

namespace watchtest {
// Same movement, target and ability inputs for native captures and simulation.
inline Command Lure(const Simulation& s) {
  using H=TuskHunt;
  using P=H::Phase;
  const auto h=s.Watch().hunt;
  const Vec2 p=s.Player();
  Command c;
  auto move=[&](Vec2 q){
    const float d=H::Distance(q,p);
    if(d>.18f)c.movement={(q.x-p.x)/d,(q.z-p.z)/d};
  };
  if(!h.Active())return c;
  const int stake=!h.Broken(0)?0:!h.Broken(1)?1:2;
  const auto bait=H::Pad(stake);
  if(h.Pulse()) {
    if(h.broken!=7) {
      move(bait);c.sprint=true;
    } else if(!h.Passed()) {
      c.jump=s.Grounded() && h.Arrival(p)<=.29f;
    } else if(H::Distance(p,h.Position())>1.48f)move(h.Position());
  } else if(h.phase==P::Lock || h.phase==P::Charge) {
    move(H::Along(H::Along(H::centre,h.yaw,3.05f),h.yaw+1.57079633f,2.32f));
  } else if(!h.Armoured() && h.phase==P::Stamp) {
    // Move back towards the middle if still inside the danger radius.
    if(H::Distance(p,h.Position())<H::stomp+.55f)move(H::centre);
  } else if(!h.Armoured()) {
    if(H::Distance(p,h.Position())>(s.ClassInfo().range>3?6.f:1.5f))move(h.Position());
    else if(!s.Attacking() && !s.CastingRecovery()) {
      if(s.Cooldown(1)<=0)c.ability=1;
      else if(s.Cooldown(0)<=0)c.ability=0;
    }
  } else move(bait);
  return c;
}
}
