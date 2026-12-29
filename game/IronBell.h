#pragma once
#include "game/WorldMap.h"
#include <array>
#include <cmath>
#include <iosfwd>

namespace rpg {
// Permanent records belong to the original hero. Replaying an easier tier
// never replaces a harder record or credits its ore a second time.
struct BellRecords {
  static constexpr int choir=4,choirOre=6,duetOre=3;
  std::array<int,4> best{}; // tenths of a second, including intermissions
  unsigned clean=0;
  bool duet=false;
  bool Open(int tier)const {
    if(tier==choir)return best[0]!=0;
    return tier>=1 && tier<=3 && (tier==1 || best[tier-2]);
  }
  int Ore()const {
    return (best[0]?2:0)+(best[1]?4:0)+(best[2]?6:0)+(best[3]?choirOre:0)+(duet?duetOre:0);
  }
  bool Read(std::istream& in);
  void Write(std::ostream& out)const;
};

struct IronBell {
  enum class Lesson { None, Duet, Prisms, Echo };
  enum class InvocationResult { Unused, Flying, Single, Moved, Empty, Both };
  Lesson lesson=Lesson::None;
  InvocationResult outcome=InvocationResult::Unused;
  bool forecastPair=false;
  int dodged=0,cleanBreaks=0;
  unsigned echoHistory=0;
  bool Rehearsing()const{return lesson!=Lesson::None;}
  const char* LessonName()const;
  const char* DuetReport()const;
  bool Guide(Vec2 player,Vec2& destination)const;
  enum class Beat { Waiting, Linked, Track, Locked, Break, Gather, Surge, Refuge, Exposed,
                    Aim, Chant, Aftershock, Echo };
  static constexpr Vec2 centre{-60,-64};
  static constexpr float boundary=9.5f,blast=3.25f,sanctuary=1.95f,warning=2.f;
  static constexpr EntityId first=6100,warden=6104;
  static constexpr EntityId cantor=6105,regent=6107;
  static constexpr float Limit(int tier){return tier==BellRecords::choir?150.f:180.f-20.f*(tier-1);}
  static float Distance(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
  static const char* Name(int tier) {
    if(tier==BellRecords::choir)return "Night Choir";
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
  // Time with at least one living, unshielded enemy exposed, never per-enemy seconds.
  int wardHits=0;
  float exposedTime=0;
  // The same finite lane is projected in the world, on the map and on impact.
  static constexpr float lane=1.18f,orbit=5.4f;
  static constexpr std::array<Vec2,3> chords{{{0,-1},{.8660254f,.5f},{-.8660254f,.5f}}};
  Vec2 axis{0,-1};
  int broken=0,touched=0;
  bool duet=false,echo=false;
  bool Choir()const{return tier==BellRecords::choir;}
  const char* ActName()const {
    if(!Choir())return Wave(wave);
    return wave==1?"The two cantors":"Choirmaster Kair";
  }
  static Vec2 Prism(int i) {
    return {centre.x+orbit*chords[i].x,centre.z+orbit*chords[i].z};
  }
  Vec2 BeamAt(float along,float side=0)const {
    return {centre.x+axis.x*along-axis.z*side,centre.z+axis.z*along+axis.x*side};
  }
  bool InBeam(Vec2 p)const {
    const float x=p.x-centre.x,z=p.z-centre.z,d=x*axis.x+z*axis.z;
    return (echo || d>=0) && std::abs(d)<=boundary && std::abs(z*axis.x-x*axis.z)<=lane;
  }
  int Aligned()const {
    for(int i=0;i<3;++i)if((plates&(1<<i)) && InBeam(Prism(i)))return 1<<i;
    return 0;
  }
  bool Warning()const{return beat==Beat::Aim || beat==Beat::Chant || beat==Beat::Echo;}
  EntityId FirstActor()const{return Choir()?(wave==1?cantor:regent):first+2*(wave-1);}
  bool Active()const{return tier!=0;}
  bool Protected(EntityId id)const {
    if(!Active())return false;
    if(Choir())return id==regent && (plates!=0 || Rehearsing());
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
