#pragma once
#include "game/WorldMap.h"
#include <algorithm>
#include <cmath>

namespace rpg {
// A patrol slot belongs to one wave only. A second pair of IDs prevents a
// delayed cast, target click or animation from being inherited at the bend.
struct ReliefConvoy {
  enum class Phase { None, March, Ambush, Rally, Arrival, Delivered };
  static constexpr Vec2 departure{-4.2f,54.2f},depot{21,64},coach{20.2f,62.4f};
  static constexpr unsigned first=115;
  static constexpr int xp=75;
  static constexpr float flight=.72f,escortRange=9.5f;
  static bool Member(unsigned id){return id>=first && id<first+4;}

  Phase phase=Phase::None;
  bool ridge=false;
  unsigned cleared=0,damage=0,losses=0,blocks=0;
  float progress=0,aim=0,bolt=0,work=0,odometer=0;
  // Transient feedback. Never use presentation effects to resolve a hit.
  float jolt=0,guard=0,pace=0;
  Vec2 catchPoint{};
  // Player-relative values are filled when publishing the simulation.
  float distance=0;
  bool atCart=false,waiting=false,inLane=false;
  unsigned down=0;

  bool Started() const {return phase!=Phase::None;}
  bool Paid() const {return phase==Phase::Delivered;}
  bool Active() const {return Started() && !Paid();}
  bool Defending() const {return phase==Phase::Ambush;}
  bool Stopped() const {return phase==Phase::Rally || phase==Phase::Arrival;}
  int Integrity() const {return std::max(0,100-34*int(damage));}
  int Reward() const {return (ridge?45:35)-5*int(std::min(3u,losses));}
  float WorkTime() const {return Paid()?2.f:phase==Phase::Arrival?1.f:damage==3?2.2f:damage?1.4f:.55f;}
  float Stop() const {return cleared==0?.30f:cleared==1?.72f:1.f;}
  unsigned Shooter() const {return first+2*cleared;}
  static Vec2 Route(bool high,float u) {
    const float bend=(high?6.8f:-6.8f)*std::sin(u*3.14159265f);
    return {departure.x+u*(depot.x-departure.x)-.35f*bend,
            departure.z+u*(depot.z-departure.z)+bend};
  }
  Vec2 Position() const {return Route(ridge,progress);}
  float Heading() const {
    const float slope=(ridge?6.8f:-6.8f)*3.14159265f*std::cos(progress*3.14159265f);
    return std::atan2(depot.x-departure.x-.35f*slope,depot.z-departure.z+slope);
  }
  Vec2 Post(unsigned slot) const {
    if(ridge)return cleared==0?(slot?Vec2{6.4f,61}:Vec2{-1.6f,66.1f}):
                                 (slot?Vec2{11,61}:Vec2{15.6f,71.5f});
    return cleared==0?(slot?Vec2{8.9f,55.6f}:Vec2{3.8f,46.6f}):
                      (slot?Vec2{20.5f,54.1f}:Vec2{14,61.1f});
  }
  // Fire always crosses the marked line in world space. Test the swept
  // segment, including both endpoints, to avoid misses on long frames.
  Vec2 At(float u) const {
    const auto a=Post(0),b=Position();
    return {a.x+u*(b.x-a.x),a.z+u*(b.z-a.z)};
  }
  bool Covers(Vec2 p,float begin,float end) const {
    const auto a=Post(0),b=Position();
    const float dx=b.x-a.x,dz=b.z-a.z;
    const auto q=At(std::clamp(((p.x-a.x)*dx+(p.z-a.z)*dz)/std::max(.01f,dx*dx+dz*dz),begin,end));
    return std::hypot(q.x-p.x,q.z-p.z)<=.78f;
  }
};
}
