#pragma once
#include "game/WorldMap.h"

namespace rpg {
// The scout's evidence is permanent. The raid is committed only when
// the player reaches its site, so travelling through town stays safe.
struct BrokenSeal {
  enum class Phase { Waiting, Search, Approach, Battle, Report, Paid };
  static constexpr Vec2 scout{1.84f,-7.25f},press{-6,-15.25f},cache{12,-20};
  static constexpr Vec2 prints[]={{2,-15.6f},{6,-15.5f},{10,-15.5f}};
  static constexpr unsigned captain=121,torch=122,knife=123;
  static constexpr int xp=85;
  static constexpr float inspect=2.05f,trigger=5.8f,blast=3.35f,snare=1.52f;
  static constexpr float Fuse(unsigned i){return i?10.5f:5.5f;}
  static bool Member(unsigned id){return id>=captain && id<=knife;}
  Phase phase=Phase::Waiting;
  unsigned ring[3]{5,4,3},tracks=0;
  bool wick=false,trail=false,west=false;
  // On the west road, spent marks sprung snares. In the yard, burnt cargo.
  unsigned spent=0,saved=0;
  float clock=0;
  // A save keeps the resolved result but never replays a blast or snare.
  float pulse[2]{};
  // Derived only for simulation queries and presentation.
  bool nearScout=false,nearPress=false,nearCache=false;
  int nearFuse=-1;
  float distance=0;
  Vec2 goal{};
  bool Seal()const{return !ring[0] && !ring[1] && !ring[2];}
  bool Both()const{return Seal() && wick;}
  bool Waiting()const{return phase==Phase::Waiting;}
  bool Searching()const{return phase==Phase::Search;}
  bool Marching()const{return phase==Phase::Approach;}
  bool Fighting()const{return phase==Phase::Battle;}
  bool Report()const{return phase==Phase::Report;}
  bool Paid()const{return phase==Phase::Paid;}
  bool Active()const{return !Waiting() && !Paid();}
  unsigned Count()const{return Fighting()?(west || Seal()?1u:2u):0u;}
  int Reward()const{return 35+(Both()?10:0)+(west?10:5*int((saved&1)+(saved>>1)));}
  Vec2 Site()const{return {west?-8.f:8.f,-26.f};}
  Vec2 Device(unsigned i)const {
    if(west)return i?Vec2{-10.8f,-27.38f}:Vec2{-7.36f,-26.28f};
    return i?Vec2{10.7f,-26.65f}:Vec2{5.65f,-24.7f};
  }
  bool Armed(unsigned i)const{return (!west || !i || wick) && !((spent|saved)&(1u<<i));}
  Vec2 TrailGoal()const{return tracks<3?prints[tracks]:cache;}
  Vec2 SearchGoal()const{return trail?TrailGoal():press;}
};
}
