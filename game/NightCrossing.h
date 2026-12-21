#pragma once
#include "game/WorldMap.h"
#include <algorithm>
#include <cmath>

namespace rpg {
// Guide a wounded scout and a bearer to the coach. The scanning arcs and the
// carried light use the same positions for detection, map and presentation.
struct NightCrossing {
  enum class Phase { None, Crossing, Home };
  static constexpr unsigned first=119;
  static constexpr int xp=60;
  static constexpr float reach=8.f,halfArc=.73f,notice=.82f,leadRange=8.f;
  static constexpr Vec2 posts[2]={{32.15f,57.f},{29.5f,42.35f}};
  static constexpr Vec2 start{21,62},exit{35,36};
  static bool Member(unsigned id){return id>=first && id<first+2;}
  Phase phase=Phase::None;
  float u=0,clock=0,breath=1,exposure[2]{};
  bool lit=true;
  unsigned alarm=0;
  // Transient movement and values computed from the current world.
  float step=0,light=0,distance=0;
  unsigned standing=0,seen=0;
  bool leading=false;
  bool Active()const{return phase==Phase::Crossing;}
  bool Home()const{return phase==Phase::Home;}
  bool Escaped()const{return u==1;}
  bool Fighting()const{return (standing&alarm)!=0;}
  int Reward()const{return 40-10*int((alarm&1)+(alarm>>1));}
  static Vec2 Path(float f) {
    return {start.x+14*f+3.6f*std::sin(3.14159265f*f),start.z-26*f};
  }
  Vec2 Position()const{return Path(u);}
  Vec2 Ahead()const{return Path(std::min(1.f,u+.105f));}
  float Heading()const{return std::atan2(14.f+11.309734f*std::cos(3.14159265f*u),-26.f);}
  float Facing(unsigned i)const {
    const auto p=Path(i?.72f:.3f);
    const float yaw=std::atan2(p.x-posts[i].x,p.z-posts[i].z);
    return yaw+.82f*std::sin(.78539816f*clock+(i?1.8f:0.f));
  }
  bool Swept(unsigned i,Vec2 p)const {
    const auto yaw=Facing(i);
    const auto x=p.x-posts[i].x,z=p.z-posts[i].z;
    const auto d=std::hypot(x,z);
    return d<=reach && x*std::sin(yaw)+z*std::cos(yaw)>=std::cos(halfArc)*d;
  }
};
}
