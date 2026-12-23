#pragma once
#include "game/WorldMap.h"
#include <algorithm>
#include <cmath>

namespace rpg {
struct Lighthouse {
  enum class Stage { Offer, Search, Repair, Ready, Guide, Landing, Duel, Papers, Paid };
  enum class Orders { None, Publish, Decoy };
  static constexpr unsigned clerk=144;
  static constexpr int xp=310, reflected=72;
  static constexpr Vec2 pier{45,144.6f}, tower{51,149}, store{40,147.9f};
  static constexpr Vec2 crew[]{{56,146},{60,146},{64,146}};
  static constexpr Vec2 wheel{51,170}, table{59,168}, centre{51,162.5f};
  static constexpr Vec2 console{wheel.x,wheel.z-.84f}, book{table.x,table.z-1.15f};
  // A turn is made in open water behind each beacon. The bow clears
  // the next mark even when the ship has turned broadside to the quay.
  static constexpr Vec2 course[]{{30,215},{45,206},{56,196},{51,187}};
  static constexpr Vec2 beacons[]{{40,201},{63,191},{45,181}};
  static constexpr float reach=2.08f, radius=10.5f, transit=3.15f;
  static constexpr float cycle=6.f, arc=.445f, aperture=.063f;
  static constexpr float pi=3.141592654f, rune=2.31f;
  Stage stage=Stage::Offer;
  Orders orders=Orders::None;
  unsigned moored=0, faults=0, pulses=0, shards=0;
  float clock=0, voyage=0, latch=0;
  // Presentation only. A restored frame never emits a second pulse.
  float flash=0;
  bool deflected=false;

  // Derived from the previous verdict and the current position.
  bool witness=false, nearby=false, here=false;
  unsigned signal=0;
  Vec2 goal=pier;
  float distance=0;

  bool Offer()const{return stage==Stage::Offer;}
  bool Paid()const{return stage==Stage::Paid;}
  bool Active()const{return !Offer() && !Paid();}
  bool Guiding()const{return stage==Stage::Guide;}
  bool Fighting()const{return stage==Stage::Duel;}
  bool Busy()const{return Guiding() || Fighting();}
  bool Shield()const{return Fighting() && shards<2;}
  int Reward()const{return 218-12*int(faults);}
  static float Dist(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
  Vec2 Socket()const{return {tower.x+(witness?4.35f:-4.35f),150.5f};}
  unsigned Contact(Vec2 p)const{
    unsigned n=0;
    for(unsigned i=1;i<3;++i)if(Dist(p,crew[i])<Dist(p,crew[n]))n=i;
    return n;
  }
  Vec2 Buoy()const{return beacons[std::min(2u,moored)];}
  Vec2 Berth()const{return course[std::min(3u,moored+1)];}
  float Bearing()const{auto q=Buoy();return std::atan2(q.x-tower.x,q.z-tower.z);}
  float Beam()const{return voyage>0?Bearing():-arc*std::cos(2*pi*clock/cycle);}
  bool Aligned()const{return Guiding() && voyage<=0 && latch<=0 && std::abs(Beam()-Bearing())<=aperture;}
  Vec2 Ship()const{
    const auto a=course[moored],b=Berth();
    const float t=voyage/transit,u=t*t*(3-2*t);
    return {a.x+(b.x-a.x)*u,a.z+(b.z-a.z)*u};
  }
  float Period()const{return Shield()?4.6f:3.75f;}
  float Remaining()const{return Period()-clock;}
  // The lens alternates direction after each strike. Two broken mirrors
  // release the clerk. Further catches keep interrupting him.
  float Finish()const{return pi*.5f*(1+(pulses%4));}
  float Angle()const {
    // The next sweep starts on the last rune even when the drive reverses.
    const float travel=pulses%2?-1.5f*pi:.5f*pi;
    return Finish()-travel*(1-clock/Period());
  }
  static Vec2 Focus(float angle){return {centre.x+5*std::sin(angle),centre.z+5*std::cos(angle)};}
  Vec2 Safe()const{return Focus(Finish());}
};
}
