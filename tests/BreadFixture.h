#pragma once
#include "tests/LanternFixture.h"

namespace breadtest {
using namespace rpg;
using B=BreadRun;
inline Command Use() {Command c;c.interact=true;return c;}
inline Command Order(WatchOrder o){Command c;c.watchOrder=o;return c;}
inline Command Drive(const Simulation& s,unsigned spill=0) {
  const auto b=s.Watch().bread;
  const auto p=s.Player();
  if(!b.Active() || b.Choosing())return {};
  if(b.Flying() && (spill&b.Bit()))return {};
  if(b.Reachable(p))return Use();
  if(b.Moving() && LanternRun::Distance(p,b.Cart())<1.95f)return {};
  return lanterntest::Approach(p,b.Goal());
}
}
