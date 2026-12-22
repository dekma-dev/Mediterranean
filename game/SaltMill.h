#pragma once
#include "game/WorldMap.h"
#include <algorithm>
#include <cmath>

namespace rpg {
struct SaltMill {
  enum class Stage { Offer, Search, Primed, Battle, Vault, Choice, Report, Paid };
  enum class Cargo { None, Warrant, Medicine };
  static constexpr unsigned radek=141;
  static constexpr int xp=220;
  static constexpr Vec2 landing{22,95}, capstan{22,108}, centre{22,114}, desk{22,121};
  static constexpr Vec2 bays[]{{16,102},{22,102},{28,102}};
  static constexpr Vec2 valves[]{{17.5f,111.4f},{22,119.2f},{26.5f,111.4f}};
  static constexpr float holdTime=.92f,radius=1.62f,halfWidth=1.18f,court=9.7f;
  Stage stage=Stage::Offer;
  Cargo cargo=Cargo::None;
  unsigned sequence=0,faults=0,broken=0,doses=0,sector=0;
  float clock=0,hold=0;
  // Transient discharge and the last socket are presentation-only.
  float spray=0,opening=0;
  struct Strike { float remaining=0; bool accepted=false; };
  Strike strikes[3]{}; // Oscillation fades independently on each bell.
  unsigned outlet=0;
  bool reversed=false,crossed=false;
  // Derived fields are refreshed by DescribeMill on the public watch copy.
  Vec2 goal=landing;
  float range=0;
  bool signals=false,alternate=false,nearby=false,atWheel=false,atDesk=false,atLea=false,onPad=false,inBlast=false;
  int bay=-1;
  bool Offer()const{return stage==Stage::Offer;}
  bool Paid()const{return stage==Stage::Paid;}
  bool Active()const{return !Offer() && !Paid();}
  bool Search()const{return stage==Stage::Search;}
  bool Fighting()const{return stage==Stage::Battle;}
  bool Shield()const{return Fighting() && broken<2;}
  bool Report()const{return stage==Stage::Report;}
  bool HasMedicine()const{return cargo==Cargo::Medicine;}
  int Reward()const{return (HasMedicine()?115:150)-int(faults)*5;}
  static float Distance(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
  // The keeper taught the fork a different reply for each resonance.
  // The log identifies a seal by notch count, not by crate position.
  unsigned Mark()const{return alternate?3:2;}
  unsigned Reply(unsigned n)const {
    constexpr unsigned calls[][3]={{2,0,1},{0,2,0}};
    return calls[alternate][n%3];
  }
  unsigned Correct()const{return signals?Reply(sequence):Mark()-1;}
  unsigned Pad()const{return sector;}
  float Period()const{return broken<2?4.65f:3.84f;}
  float Remaining()const{return Period()-clock;}
  bool Latched()const{return hold>=holdTime;}
  static bool OnValve(Vec2 p,unsigned i){return Distance(p,valves[i])<=radius;}
  static Vec2 Axis(unsigned i) {
    const auto v=valves[i];const float len=Distance(v,centre);
    return {(v.x-centre.x)/len,(v.z-centre.z)/len};
  }
  static bool Hit(Vec2 p,unsigned i,bool cross) {
    const Vec2 a=Axis(i);const float x=p.x-centre.x,z=p.z-centre.z;
    return std::abs(x*a.z-z*a.x)<=halfWidth || (cross && std::abs(x*a.x+z*a.z)<=halfWidth);
  }
};
}
