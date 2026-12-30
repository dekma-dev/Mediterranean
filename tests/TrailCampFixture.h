#pragma once
#include "tests/BreadFixture.h"
#include <sstream>

namespace camptest {
using namespace rpg;
using C=TrailCamp;
// Keep the real campaign and inventory, vary only the hero's location and HP.
inline std::string At(const Simulation& s,Vec2 p,int hp=60) {
  auto data=s.Save();
  const auto pos=data.find('\n',data.find("PROFILE "))+1;
  std::istringstream in(data.substr(pos));
  float x,z,h;in>>x>>z>>h;
  std::ostringstream out;out<<p.x<<' '<<p.z<<' '<<hp;
  data.replace(pos,size_t(in.tellg()),out.str());
  return data;
}
inline Command Bake(const GateWatch& w,unsigned hits=7) {
  const auto& a=w.camp;
  Command c;
  if(a.Baking() && !a.pressed)
    c.interact=!(hits&(1u<<a.stroke)) || std::abs(a.Cursor()-a.Centre(w.bread))<.025f;
  return c;
}
}
