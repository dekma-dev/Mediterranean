#pragma once
#include "game/WorldMap.h"
#include <cmath>

namespace rpg {
// The player aims the tether by moving. Lock the point on the ground once.
// The floor projection, aim indicators and combat all use the same segment.
struct FeverWard {
  enum class Phase { Offer, Witness, Patient, Counsel, Armed, Tether, Duel, Report, Paid };
  static constexpr unsigned miron=138;
  static constexpr int xp=170;
  static constexpr Vec2 cot{26.87f,62.28f},heart{41.5f,66.f},entrance{34.6f,66.f};
  static constexpr Vec2 bell[3]{{36.9f,66.f},{43.8f,69.98372f},{43.8f,62.01628f}};
  static constexpr float radius=10.6f,width=1.18f,catchRadius=1.25f,blast=2.42f;
  static constexpr float cycle=5.4f,warning=1.42f,echoCycle=5.2f,echoWarning=1.87f;
  static constexpr int backlash=42;
  Phase phase=Phase::Offer;
  bool thunder=false,locked=false;
  unsigned mask=0,misses=0;
  float timer=0;
  Vec2 aim{};
  // Snapshot and cosmetic state. Never use interpolated transforms to apply damage.
  Vec2 goal=cot,source=heart,previous{};
  bool atDriver=false,atCot=false,atGate=false,inside=false,echoFlash=false;
  float range=0,flash=0;
  int aligned=-1,suggested=-1,shattered=-1;
  bool Offer()const{return phase==Phase::Offer;}
  bool Active()const{return !Offer() && !Paid();}
  bool Paid()const{return phase==Phase::Paid;}
  bool Report()const{return phase==Phase::Report;}
  bool Tether()const{return phase==Phase::Tether;}
  bool Duel()const{return phase==Phase::Duel;}
  bool Fighting()const{return Tether() || Duel();}
  float Period()const{return Tether()?cycle:echoCycle;}
  float LockTime()const{return Tether()?warning:echoWarning;}
  bool Broken(int i)const{return (mask&(1u<<i))!=0;}
  int Count()const{return int(Broken(0))+int(Broken(1))+int(Broken(2));}
  int Reward()const{return 90-8*int(misses);}
  static Vec2 Guide(int i) {
    return {heart.x+1.5f*(bell[i].x-heart.x),heart.z+1.5f*(bell[i].z-heart.z)};
  }
  static float Distance(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
  static float Projection(Vec2 point,Vec2 end) {
    const float x=end.x-heart.x,z=end.z-heart.z;
    return (point.x-heart.x)*x+(point.z-heart.z)*z;
  }
  static float Side(Vec2 point,Vec2 end) {
    return (point.x-heart.x)*(end.z-heart.z)-(point.z-heart.z)*(end.x-heart.x);
  }
  int Aligned(Vec2 end)const {
    const float length=Distance(end,heart);
    if(length<4.6f)return -1;
    for(int i=0;i<3;++i)if(!Broken(i) && Projection(bell[i],end)>0 &&
       std::abs(Side(bell[i],end))<=catchRadius*length)return i;
    return -1;
  }
  // Test a capsule including both tips. A zero-length cast still strikes its origin.
  static bool InRay(Vec2 p,Vec2 end) {
    const float along=Projection(p,end),len=Distance(heart,end);
    if(along<=0)return Distance(p,heart)<=width;
    if(along>=len*len)return Distance(p,end)<=width;
    return std::abs(Side(p,end))<=width*len;
  }
};
}
