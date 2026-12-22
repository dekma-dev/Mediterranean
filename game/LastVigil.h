#pragma once
#include "game/WorldMap.h"

namespace rpg {
// The cart is a receipt. Only these separate, per-attempt stores can be spent.
struct LastVigil {
  enum class Phase { Offer, Ready, First, Lull, Second, Failed, Report, Paid };
  enum class Pulse { None, Hit, Shield, Return, Repair };
  static constexpr Vec2 post[2]{{-3.62f,-26.48f},{3.62f,-26.48f}};
  static constexpr Vec2 hearth{0,-21.45f};
  static constexpr float reach=1.94f, window=1.55f, flight=3.2f, rest=6.f, boundary=17.f;
  static constexpr int full=3, xp=135;
  static constexpr unsigned first=133, split=3, total=7;
  static bool Member(unsigned id){return id>=first && id<first+3;}
  Phase phase=Phase::Offer;
  unsigned kits=0,repairs=0,oil=0,shots=0,counters=0;
  int light[2]{full,full};
  float remaining=0;
  bool armed=false;
  int target=0;
  // Presentation only. A save has the committed target but never the proximity flags.
  float flash=0, dusk=0;
  Pulse pulse=Pulse::None;
  int last=0,station=-1;
  bool atHearth=false,atScout=false;
  Vec2 goal=hearth;
  float range=0;
  bool Offer()const{return phase==Phase::Offer;}
  bool Ready()const{return phase==Phase::Ready || phase==Phase::Failed;}
  bool Fighting()const{return phase==Phase::First || phase==Phase::Second;}
  bool InField()const{return Fighting() || phase==Phase::Lull;}
  bool Report()const{return phase==Phase::Report;}
  bool Paid()const{return phase==Phase::Paid;}
  bool Active()const{return !Offer() && !Paid();}
  unsigned Count()const{return phase==Phase::First?1u:phase==Phase::Second?2u:0u;}
  unsigned Id(unsigned i)const{return first+(phase==Phase::Second?1u:0u)+i;}
  unsigned Limit()const{return phase==Phase::First?split:total;}
  bool Incoming()const{return Fighting() && shots<Limit();}
  float Interval()const{return phase==Phase::First?5.2f:4.2f;}
  int Lane()const{return Incoming()?target:-1;}
  int Aim()const{
    if(!Incoming())return 0;
    constexpr int pattern[total]{0,1,0,1,0,0,1};
    const int i=pattern[shots];
    return light[i]?i:1-i;
  }
  bool Open()const{return Incoming() && remaining<=window && !armed;}
  bool CanCounter()const{return Open() && station==Lane();}
  bool CanRepair()const{
    return InField() && station>=0 && light[station]<full && repairs && station!=Lane();
  }
  int Reward()const{return 40+4*(light[0]+light[1])+3*int(counters);}
};
}
