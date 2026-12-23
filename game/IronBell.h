#pragma once
#include "game/WorldMap.h"
#include <array>
#include <cmath>
#include <iosfwd>

namespace rpg {
// Permanent records belong to the original hero. Replaying an easier tier
// never replaces a harder record or credits its ore a second time.
struct BellRecords {
  std::array<int,3> best{}; // tenths of a second, including intermissions
  unsigned clean=0;
  bool Open(int tier)const{return tier>=1 && tier<=3 && (tier==1 || best[tier-2]);}
  int Ore()const{return (best[0]?2:0)+(best[1]?4:0)+(best[2]?6:0);}
  bool Read(std::istream& in);
  void Write(std::ostream& out)const;
};

struct IronBell {
  enum class Beat { Waiting, Linked, Track, Locked, Break, Gather, Surge, Refuge, Exposed };
  static constexpr Vec2 centre{-60,-64};
  static constexpr float boundary=9.5f,blast=3.25f,sanctuary=1.95f,warning=2.f;
  static constexpr EntityId first=6100,warden=6104;
  static constexpr float Limit(int tier){return 180.f-20.f*(tier-1);}
  static float Distance(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
  static const char* Name(int tier) {
    return tier==1?"Copper bell":tier==2?"Silver bell":"Iron bell";
  }
  static const char* Wave(int wave) {
    return wave==1?"Sworn brothers":wave==2?"The living crucible":"Varg the Bellfounder";
  }
  int tier=0,wave=0,plates=0,cycle=0,errors=0,revivals=0;
  unsigned shields=0;
  Beat beat=Beat::Waiting;
  float elapsed=0,duration=0,flash=0;
  Vec2 mark{};
  bool crossed=false,success=false,personalBest=false;
  int payout=0;
  bool Active()const{return tier!=0;}
  bool Protected(EntityId id)const {
    if(!Active())return false;
    if(id==warden)return plates>0;
    return id>=first+2 && id<warden && (shields&(1u<<(id-first-2)));
  }
  float Fraction()const{return duration>0?elapsed/duration:0;}
  float Remaining()const{return duration-elapsed;}
  float Radius()const{return boundary*Fraction();}
  void Start(Beat next,float seconds) {beat=next;duration=seconds;elapsed=0;}
  const char* Hint()const;
};
}
