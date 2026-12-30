#pragma once
#include "game/Simulation.h"

namespace lanterntest {
using namespace rpg;
using L=LanternRun;
using Phase=L::Phase;
inline Command Begin(){Command c;c.watchOrder=WatchOrder::Lanterns;return c;}
inline Command Approach(Vec2 p,Vec2 target) {
  Command c;
  const float distance=L::Distance(p,target);
  if(distance>.17f) {
    c.movement={(target.x-p.x)/distance,(target.z-p.z)/distance};
    c.sprint=distance>1.4f;
  }
  return c;
}
inline Command Cover(const Simulation& s,unsigned miss=0) {
  const auto l=s.Watch().lanterns;
  const auto p=s.Player();
  if(l.Down() || l.phase==Phase::Report) {
    if(!l.Near(p))return Approach(p,l.Position());
    Command c;c.interact=l.aid==0;return c;
  }
  if(l.Incoming() && (miss&~l.wounds&(1u<<l.post)))return Approach(p,{l.Beacon().x-1.35f,l.Beacon().z});
  if(l.Incoming())return Approach(p,l.Guide());
  if(L::Distance(p,l.Position())<1.35f)return {};
  return Approach(p,l.Position());
}
}
