#pragma once
#include "game/WorldMap.h"
#include "game/BrokenSeal.h"
#include <cmath>

namespace rpg {
// Optional first delivery. The cart stays in the world when unhitched.
// Completed carriage pays once, even if the player takes the coach again.
struct TimberRun {
  enum class Phase { Waiting, Road, Done };
  static constexpr Vec2 yard{25.1f,-27.69f},dock{0,-17.35f};
  static constexpr Vec2 crate[2]{{20.38f,-21.38f},{9.24f,-28.26f}};
  static constexpr float rope=2.24f,radius=.78f;
  Phase phase=Phase::Waiting;
  Vec2 cart=yard;
  float yaw=-1.52f,odometer=0;
  bool pulling=false;
  unsigned boxes=0;
  // Published proximity flags, never accepted from a save.
  bool nearCart=false,nearDock=false;
  int pickup=-1;
  bool Road()const{return phase==Phase::Road;}
  bool Done()const{return phase==Phase::Done;}
  bool Loaded(int i)const{return (boxes&(1u<<i))!=0;}
  unsigned Count()const{return unsigned(Loaded(0))+unsigned(Loaded(1));}
  int Fare()const{return 24+12*int(Count());}
  static bool InValley(Vec2 p){return p.x>=-6 && p.x<=35 && p.z>=-35 && p.z<=-15.35f;}
};

// The siege receipt remains immutable. Reconstruction records which repairs
// the hero actually made, independently of the original wall score.
struct AfterBell {
  enum class Phase { Offer, Work, Report, Paid };
  static constexpr int xp=95, gold=42, threshold=70;
  static constexpr Vec2 carpenter{-3.54f,-15.52f},cistern{-.85f,-12.62f};
  static constexpr Vec2 pier[2]{{-2.46f,-20.4f},{2.46f,-20.4f}};
  static constexpr Vec2 wreck[2]{{-3.85f,-28.3f},{4.12f,-31.32f}};
  static constexpr Vec2 lamps[4]{{-2.67f,-23.28f},{-2.67f,-32.6f},{7.4f,-32.6f},{7.4f,-40.2f}};
  static constexpr Vec2 mill{29.f,-28.f};
  static constexpr float reach=2.12f,lead=1.72f,focusTime=1.08f,focusRadius=3.72f;
  static constexpr unsigned none=2;

  TimberRun cargo{};
  Phase phase=Phase::Offer;
  bool wood=false,water=false,aiming=false;
  unsigned wet=0,braced=0,tow=none,lit=0;
  Vec2 sled{};
  float focus=0;
  // Transient feedback and derived, player-relative information.
  float pulse=0,range=0,yaw=0;
  Vec2 splash{},goal{};
  int nearPier=-1,nearWreck=-1;
  bool atBoss=false,atWater=false,atLens=false,aligned=false,atMill=false;
  bool Offer()const{return phase==Phase::Offer;}
  bool Working()const{return phase==Phase::Work;}
  bool Report()const{return phase==Phase::Report;}
  bool Paid()const{return phase==Phase::Paid;}
  bool Active()const{return Working() || Report() || cargo.Road();}
  bool Hauling()const{return tow<none;}
  bool Busy()const{return water || Hauling() || aiming || cargo.pulling;}
  Vec2 Boss()const{return wood?carpenter:BrokenSeal::scout;}
  Vec2 Lens()const{return lamps[lit];}
  // Aiming uses the hero's actual position, independent of the camera orbit.
  static Vec2 Seat(unsigned index) {
    auto from=lamps[index],to=lamps[index+1];
    const float k=2.22f/std::hypot(to.x-from.x,to.z-from.z);
    return {from.x+(to.x-from.x)*k,from.z+(to.z-from.z)*k};
  }
  static float Heading(unsigned index) {
    return std::atan2(lamps[index+1].x-lamps[index].x,lamps[index+1].z-lamps[index].z);
  }
  bool Tied(unsigned i)const{return (braced&(1u<<i))!=0;}
  bool Cold(unsigned i)const{return (wet&(1u<<i))!=0;}
  void Release(){cargo.pulling=false;tow=none;water=aiming=false;focus=0;sled={};}
};
}
