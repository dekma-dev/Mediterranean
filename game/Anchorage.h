#pragma once
#include "game/WorldMap.h"
#include <cmath>

namespace rpg {
// The court inventory and the password both come from the previous contract.
// Only changes made on the ship are stored in the ANCHOR record.
struct Anchorage {
  enum class Stage { Offer, Board, Holds, Transfer, Rally, Duel, Rescued, Paid };
  static constexpr unsigned captain=143;
  static constexpr int xp=285, cannonDamage=84;
  static constexpr Vec2 pier{54,87}, registerDesk{50,91}, sentry{58,92};
  static constexpr Vec2 doors[]{{47,98},{54,98},{61,98}};
  static constexpr Vec2 wheel{54,106}, centre{54,114}, skiff{54,122};
  static constexpr Vec2 anchors[]{{48.8f,114},{59.2f,114}};
  static constexpr float reach=2.12f, transfer=8.5f, radius=11.35f, blast=2.75f;
  Stage stage=Stage::Offer;
  unsigned freed=0, broken=0, faults=0;
  float clock=0;
  Vec2 aim{};
  bool locked=false;

  // View data, computed by DescribeHarbour on a copy.
  bool inside=false, nearby=false, here=false;
  unsigned manifest=0;
  Vec2 goal=pier;
  float distance=0;

  // Transient impact presentation never reapplies damage on loading.
  Vec2 scorch{},gunTarget{};
  unsigned hit=0;
  float flash=0;
  bool paired=false;
  // Visual handoffs only. Loading a checkpoint places crew at their posts.
  float run[2]{}, launch=0, embark=0;

  bool Offer()const{return stage==Stage::Offer;}
  bool Paid()const{return stage==Stage::Paid;}
  bool Fighting()const{return stage==Stage::Duel;}
  bool Timed()const{return stage==Stage::Transfer;}
  bool Busy()const{return Timed() || Fighting();}
  bool Active()const{return !Offer() && !Paid();}
  bool Shield()const{return Fighting() && broken!=3;}
  int Reward()const{return 195-10*int(faults);}
  static float Dist(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
  static Vec2 Mirror(Vec2 a){return {2*centre.x-a.x,2*centre.z-a.z};}
  static unsigned Count(unsigned bits){return (bits&1)+((bits>>1)&1);}
  static Vec2 Hatch(unsigned index){return doors[index==0?0:2];}
  unsigned Hold()const{return (manifest+(freed?2:0))%3;}
  unsigned Closest(Vec2 p)const{
    unsigned n=0;
    for(unsigned i=1;i<3;++i)if(Dist(p,doors[i])<Dist(p,doors[n]))n=i;
    return n;
  }
  unsigned Chain(Vec2 p)const{
    if(broken==1)return 1;
    if(broken==2)return 0;
    return Dist(p,anchors[0])<=Dist(p,anchors[1])?0:1;
  }
  float Track()const{return broken==3?2.45f:3.55f;}
  float Interval()const{return Track()+1.55f;}
  float Boundary()const{return (locked?Interval():Track())-clock;}
  Vec2 Mark(Vec2 hero)const{return locked?aim:hero;}
  static bool InsideBlast(Vec2 p,Vec2 mark){return Dist(p,mark)<=blast;}
  bool OnChain(Vec2 mark)const{return Shield() && InsideBlast(anchors[Chain(mark)],mark);}
};
}
