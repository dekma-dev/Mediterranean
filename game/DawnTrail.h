#pragma once
#include "game/WorldMap.h"
#include <cmath>

namespace rpg {
// Three forks connect the wreck to the gate. A committed crossing is reconstructed
// from two path bits and elapsed time. No free-standing NPC position in the save.
struct DawnTrail {
  enum class Phase { Offer, Search, Found, Fight, Rescue, Guide, Report, Paid };
  static constexpr Vec2 clues[]{{-.3f,-31.6f},{-5.6f,-35.7f},{-8.1f,-41.8f}};
  static constexpr Vec2 camp{-9,-48}, cart{-10.7f,-49.4f}, snare{-11.8f,-44.4f}, shelter{-.54f,-23.84f};
  static constexpr Vec2 posts[]{{-6.9f,-42.2f},{-3.48f,-35.74f},{0,-29.31f}};
  static constexpr Vec2 sentries[]{{-11.7f,-50.9f},{-6.15f,-48.9f}};
  static constexpr float reach=1.7f, brakeTime=.85f, speed=2.18f, distanceLimit=21;
  static constexpr unsigned first=136, forks=3;
  static constexpr int xp=150;
  Phase phase=Phase::Offer;
  bool mirrors=false,net=false;
  int issued=0;
  unsigned reads=0,leg=0,path=0,broken=0;
  int lane=-1;
  float elapsed=0,pressure=0;
  // Derived or transient. The HUD and scene share the same interaction radius.
  bool atGoal=false,atScout=false,atNet=false,atDispensary=false;
  int pad=-1,lens=-1;
  Vec2 goal=camp;
  float range=0,flash=0,daybreak=0;
  static bool Member(unsigned id){return id==first || id==first+1;}
  bool Offer()const{return phase==Phase::Offer;}
  bool Paid()const{return phase==Phase::Paid;}
  bool Active()const{return !Offer() && !Paid();}
  bool Searching()const{return phase==Phase::Search;}
  bool Fighting()const{return phase==Phase::Fight;}
  bool Escort()const{return phase==Phase::Guide;}
  bool Report()const{return phase==Phase::Report;}
  bool Busy()const{return Fighting() || Escort();}
  bool Walking()const{return Escort() && lane>=0;}
  bool Choosing()const{return Escort() && lane<0;}
  bool NeedBrake(unsigned i,int side)const{return i<forks && (i==2 || side==int((i+mirrors)%2));}
  bool Armed()const{return Walking() && NeedBrake(leg,lane);}
  bool Holding()const{return Armed() && pad==lane;}
  bool CanSpring()const{return Fighting() && !mirrors && !net;}
  static Vec2 Pad(unsigned i,int side){return {posts[i].x+(side?2.23f:-2.23f),posts[i].z};}
  int Chosen(unsigned i)const{return int((path>>i)&1);}
  Vec2 Origin()const{return leg?Pad(leg-1,Chosen(leg-1)):camp;}
  Vec2 Destination()const{return leg==forks?shelter:Pad(leg,lane<0?0:lane);}
  float Duration()const{
    const auto a=Origin(),b=Destination();
    return std::hypot(a.x-b.x,a.z-b.z)/speed;
  }
  float Facing()const{
    const auto a=Origin(),b=Destination();
    return std::atan2(b.x-a.x,b.z-a.z);
  }
  Vec2 Driver()const{
    if(Paid() || Report())return shelter;
    if(!Walking())return Origin();
    const auto a=Origin(),b=Destination();
    const float u=elapsed/Duration();
    return {a.x+(b.x-a.x)*u,a.z+(b.z-a.z)*u};
  }
  unsigned Stock()const{return forks-(broken&1)-((broken>>1)&1)-((broken>>2)&1);}
  int Supplies()const{return Paid()?int(Stock())-issued:0;}
  int Reward()const{return 46+14*int(Stock());}
};
}
