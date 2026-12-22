#pragma once
#include "game/WorldMap.h"
#include <algorithm>
#include <cmath>

namespace rpg {
struct Tollhouse {
  enum class Stage { Offer, Evidence, Ready, Race, Sealed, Duel, Arrest, Terms, Paid };
  enum class Proof { Warrant, Witness, Ledger };
  enum class Verdict { None, Trial, Informant };
  static constexpr unsigned orsen=142;
  static constexpr int xp=240;
  static constexpr Vec2 steps{-52,76},office{-52,81},keeper{-58,83},archive{-46,83};
  static constexpr Vec2 lever{-53.65f,87},brakes[]{{-55.4f,93},{-48.6f,99}};
  static constexpr Vec2 gate{-52,102},centre{-52,112},dock{-50.1f,104};
  static constexpr float reach=2.12f,limit=7.8f,radius=12.4f,cycle=6.f;
  static constexpr float wall=6,offset=3.45f,half=1.36f,tower=14;
  Stage stage=Stage::Offer;
  Verdict verdict=Verdict::None;
  // One clock belongs to the lamp, the carriage or the incoming volley.
  float clock=0;
  unsigned catches=0,faults=0,round=0;
  // Derived on the public watch copy. The route is never a second save flag.
  Proof proof=Proof::Warrant;
  Vec2 goal=steps;
  float range=0;
  bool nearby=false,here=false,covered=false;
  // A spent shot has no gameplay effect and is not restored.
  float flash=0;
  unsigned previous=0;
  bool blocked=false;
  bool Offer()const{return stage==Stage::Offer;}
  bool Paid()const{return stage==Stage::Paid;}
  bool Active()const{return !Offer() && !Paid();}
  bool Racing()const{return stage==Stage::Race;}
  bool Fighting()const{return stage==Stage::Duel;}
  bool Busy()const{return Racing() || Fighting();}
  bool Deal()const{return verdict==Verdict::Informant;}
  int Bounty(bool deal)const{return (deal?135:165)-int(faults)*5;}
  int Reward()const{return Bounty(Deal());}
  static float Dist(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
  Vec2 Source()const{return proof==Proof::Warrant?office:proof==Proof::Witness?keeper:archive;}
  float Beam()const{return centre.x+7.f*std::sin(clock*6.2831853f/cycle);}
  bool Lit()const{return proof!=Proof::Warrant && std::abs(Source().x-Beam())<2.22f;}
  float Escape()const{return Racing()?clock/limit:stage>=Stage::Sealed?1.f:0.f;}
  Vec2 Coach()const{return {centre.x,86+18*Escape()};}
  float Interval()const{return round>=2?4.15f:5.25f;}
  float Remaining()const{return Interval()-clock;}
  // Each tower fires through a raised shield into the court. Local +u points
  // towards the tower and +v runs along the shield. The wedge expands behind it.
  static Vec2 Local(unsigned side,float u,float v) {
    constexpr Vec2 n[]{{0,1},{1,0},{0,-1},{-1,0}};
    const auto d=n[side%4];
    return {centre.x+d.x*u+d.z*v,centre.z+d.z*u-d.x*v};
  }
  static float Width(float u){return half*(tower-u)/(tower-wall);}
  static bool Sheltered(Vec2 p,unsigned side) {
    const auto n=Local(side,1,0);
    const float x=p.x-centre.x,z=p.z-centre.z,dx=n.x-centre.x,dz=n.z-centre.z;
    const float u=x*dx+z*dz,v=x*dz-z*dx;
    return u<=wall && std::abs(v-offset)<=Width(u) && Dist(p,centre)<=radius;
  }
  Vec2 Refuge()const{return Local(round,1.3f,offset);}
  static unsigned Next(unsigned n){return n==5?2:n+1;}
};
}
