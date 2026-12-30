#pragma once
#include "game/WorldMap.h"
#include "game/Motion.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iosfwd>

namespace rpg {
// Permanent records belong to the original hero. Replaying an easier tier
// never replaces a harder record or credits its ore a second time.
struct BellRecords {
  static constexpr int choir=4,choirOre=6,duetOre=3;
  static constexpr int peal=5,storm=6;
  std::array<int,storm> best{}; // tenths of a second, including intermissions
  unsigned seals=0; // different victories can earn different first-try seals
  unsigned clean=0;
  bool duet=false;
  bool Open(int tier)const {
    if(tier==storm)return best[peal-1]!=0;
    if(tier==peal)return best[3]!=0;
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
  enum class Lesson { None, Duet, Prisms, Echo, Cadence, Crossfire, Storm };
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
  static constexpr float jumpClearance=.24f;
  static constexpr EntityId first=6100,warden=6104;
  static constexpr EntityId cantor=6105,regent=6107;
  static constexpr float Limit(int tier){return tier>=BellRecords::peal?120.f:tier==BellRecords::choir?150.f:180.f-20.f*(tier-1);}
  static float Distance(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
  static const char* Name(int tier) {
    if(tier==BellRecords::storm)return "Storm bell";
    if(tier==BellRecords::peal)return "The Last Peal";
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
  bool Storm()const{return tier==BellRecords::storm;}
  bool Peal()const{return tier==BellRecords::peal || Storm();}
  enum class Test { Pending, Clean, Hit, Shielded, Grounded, Beam, Both, Inner, Outer };
  std::array<Test,3> openings{};
  Test last=Test::Pending;
  // The scored duel and the three practice rounds share the exact release,
  // takeoff and contact checks. All times below come from simulation steps.
  struct Toll {
    float lock=0,exit=-1,jump=-1,edge=0,height=0,counter=-1;
    Test verdict=Test::Pending;
    bool sounded=false,lateShot=false;
    bool Returned()const{return counter>=0;}
    bool Clean()const{return verdict==Test::Clean;}
    const char* Fault()const {
      if(verdict==Test::Inner)return "Too close";
      if(verdict==Test::Outer)return "Too far";
      if(verdict==Test::Both)return "Beam and floor";
      if(verdict==Test::Beam)return exit<0?"Stayed in beam":"Stepped back in";
      if(verdict==Test::Grounded)return jump<0?"No jump":jump>apex?"Too early":"Too late";
      return Clean()?"Clear":"-";
    }
  };
  // Physics gives the ideal lead on level ground. Only measured clearance
  // decides the result, including on slopes and buffered rebounds.
  static constexpr float apex=motion::jumpSpeed/motion::gravity;
  static constexpr float cueLead=apex+.14f;
  static constexpr std::array<float,3> lockTimes{2.15f,1.75f,1.40f};
  static constexpr std::array<float,3> replies{4.f,3.50f,3.f};
  static const char* Tempo(int i){return i==0?"Measured":i==1?"Fight pace":"Rapid";}
  std::array<Toll,3> tolls{};
  int round=0;
  bool Cadence()const{return lesson==Lesson::Cadence;}
  bool Crossfire()const{return lesson==Lesson::Crossfire || Storm();}
  static const char* StormPhase(int n) {return n==0?"Turning blade":n==1?"Closing eye":"Breaking eye";}
  static const char* Pattern(int n) {return n==0?"Single beam":n==1?"Crossed beams":"Six spokes";}
  // One fixed boss. Damage already dealt to the current third survives
  // a re-shield. The next third is inaccessible until its own release.
  static constexpr std::array<float,3> breaches{5.f,4.5f,4.f};
  int Lanes()const{return Crossfire()?round+1:1;}
  // The axis committed at lock is the one that will hit. The moving
  // warning converges on it, never tracking the hero after commitment.
  static constexpr float turnTime=1.05f;
  static constexpr float innerLimit=4.65f,outerLimit=5.25f;
  static Vec2 Rotate(Vec2 a,float angle) {
    const float c=std::cos(angle),s=std::sin(angle);
    return {a.x*c-a.z*s,a.z*c+a.x*s};
  }
  float Sweep()const {
    // Stay inside one lane width at ordinary engagement distance.
    // The turn alone must not give a stationary hero a free dodge.
    const float angle=round==0?.2443461f:round==1?.2094395f:.1396263f;
    return ((pulses[round]+round)&1)?-angle:angle;
  }
  Vec2 MovingAxis()const {
    if(!Storm() || beat!=Beat::Echo || elapsed>=turnTime)return axis;
    const float t=elapsed/turnTime;
    const float wind=std::sin(3.14159265f*std::min(1.f,t*1.24f));
    return Rotate(axis,-Sweep()*(1-t*t*(3-2*t)+2.1f*wind*wind));
  }
  static float RingMargin(Vec2 p,int phase) {
    return phase==1?innerLimit-Distance(p,centre):phase==2?Distance(p,centre)-outerLimit:boundary;
  }
  bool OnSafeFloor(Vec2 p)const{return !Storm() || RingMargin(p,round)>=0;}
  Test Strike(Vec2 p,float height)const {
    if(!OnSafeFloor(p))return round==1?Test::Outer:Test::Inner;
    return Pulse(InBeam(p),height);
  }
  float HealthFloor(float maximum)const {
    return Crossfire()?std::ceil(maximum*(2-round)/3.f):Cadence()?1.f:0.f;
  }
  float AvailableDamage(EntityId id,float hp,float maximum)const {
    return id==regent?std::max(0.f,hp-HealthFloor(maximum)):hp;
  }
  bool Breached()const{return Crossfire() && !plates;}
  bool phaseBroken=false;
  std::array<int,3> pulses{};
  const Toll& CurrentToll()const{return tolls[round];}
  int Replies()const {
    int count=0;
    for(const auto& toll:tolls)if(toll.Returned())++count;
    return count;
  }
  bool Answering()const{return Cadence() && !plates && CurrentToll().Clean() && !CurrentToll().Returned();}
  float AnswerAge()const{return beat==Beat::Aftershock?elapsed:elapsed+.95f;}
  float AnswerLeft()const{return std::max(0.f,replies[round]-AnswerAge());}
  // Combat resolves before the bell clock advances. The event carries
  // the unconsumed frame tail, including any split at projectile release.
  float ContactTime(float dt,float tail)const {
    return AnswerAge()+std::clamp(dt-tail,0.f,dt);
  }
  bool LateContact(EntityId id,float dt,float tail)const {
    if(id!=regent)return false;
    if(Breached())return phaseBroken || ContactTime(dt,tail)>breaches[round]+.00001f;
    return Answering() && ContactTime(dt,tail)>replies[round]+.00001f;
  }
  // Unit directions, not screen-space angles. Use these for damage,
  // world telegraphs, the minimap, the review and practice feedback.
  static Vec2 LaneAxis(Vec2 a,int count,int i) {
    if(!i)return a;
    if(count==2)return {-a.z,a.x};
    const float c=i==1?.5f:-.5f;
    return {a.x*c-a.z*.8660254f,a.z*c+a.x*.8660254f};
  }
  static float Clearance(Vec2 p,Vec2 a,int count) {
    const float x=p.x-centre.x,z=p.z-centre.z;
    float nearest=boundary*3;
    for(int i=0;i<count;++i) {
      const auto d=LaneAxis(a,count,i);
      nearest=std::min(nearest,std::abs(z*d.x-x*d.z));
    }
    return nearest-lane;
  }
  float Edge(Vec2 p)const{return Clearance(p,axis,Lanes());}
  // Project a missed dodge into the nearest gap. At the centre stepping
  // one lane width sideways can put the player in another beam. Work in
  // the bisector frame of each sector and clip its edges to the arena.
  static Vec2 DodgePoint(Vec2 p,Vec2 a,int count,float margin=.32f) {
    if(Clearance(p,a,count)>0)return p;
    const float sine=count==1?1.f:count==2?.70710678f:.5f;
    const float cosine=count==1?0.f:count==2?.70710678f:.8660254f;
    const float width=lane+margin,rim=boundary-margin;
    const float tip=width/sine;
    const float length=std::sqrt(rim*rim-width*width)-tip*cosine;
    float best=boundary*3;
    Vec2 result=p;
    for(int i=0;i<count;++i)for(float sign:{1.f,-1.f}) {
      const auto ray=LaneAxis(a,count,i);
      const Vec2 u{sign*(ray.x*cosine-ray.z*sine),sign*(ray.z*cosine+ray.x*sine)};
      const float x=(p.x-centre.x)*u.x+(p.z-centre.z)*u.z;
      const float y=(p.z-centre.z)*u.x-(p.x-centre.x)*u.z;
      const float t=std::clamp((x-tip)*cosine+std::abs(y)*sine,0.f,length);
      const float along=tip+t*cosine,side=std::copysign(t*sine,y);
      const Vec2 q{centre.x+along*u.x-side*u.z,centre.z+along*u.z+side*u.x};
      const float distance=Distance(p,q);
      if(distance<best){best=distance;result=q;}
    }
    return result;
  }
  unsigned Seals()const {
    unsigned bits=0;
    for(int i=0;i<3;++i)if(openings[i]==Test::Clean)bits|=1u<<i;
    return bits;
  }
  static const char* Soloist(int act) {
    return act==1?"ROAN THE ELDER":act==2?Wave(3):"Choirmaster Kair";
  }
  static Test Pulse(bool inside,float height) {
    if(inside)return height<jumpClearance?Test::Both:Test::Beam;
    return height<jumpClearance?Test::Grounded:Test::Clean;
  }
  const char* ActName()const {
    if(Storm())return StormPhase(round);
    if(Crossfire())return Pattern(round);
    if(Cadence())return Tempo(round);
    if(Peal())return Soloist(wave);
    if(!Choir())return Wave(wave);
    return wave==1?"The two cantors":"Choirmaster Kair";
  }
  static Vec2 Prism(int i) {
    return {centre.x+orbit*chords[i].x,centre.z+orbit*chords[i].z};
  }
  Vec2 BeamAt(float along,float side=0,int rail=0)const {
    const auto a=LaneAxis(axis,Lanes(),rail);
    return {centre.x+a.x*along-a.z*side,centre.z+a.z*along+a.x*side};
  }
  bool InBeam(Vec2 p)const {
    if(Crossfire())return Edge(p)<=0;
    const float x=p.x-centre.x,z=p.z-centre.z,d=x*axis.x+z*axis.z;
    return (echo || d>=0) && std::abs(d)<=boundary && std::abs(z*axis.x-x*axis.z)<=lane;
  }
  // A perpendicular correction alone could send the player into fire.
  static Vec2 StormGap(Vec2 p,Vec2 a,int phase) {
    if(!phase)return DodgePoint(p,a,1);
    const float radius=std::clamp(Distance(p,centre),phase==1?2.4f:outerLimit+.32f,
                                 phase==1?innerLimit-.32f:boundary-.32f);
    const float sector=3.14159265f/(phase+1);
    const float offset=std::asin((lane+.32f)/radius);
    const float x=p.x-centre.x,z=p.z-centre.z;
    const float angle=std::atan2(z*a.x-x*a.z,x*a.x+z*a.z);
    const float start=sector*std::floor(angle/sector);
    const auto dir=Rotate(a,start+std::clamp(angle-start,offset,sector-offset));
    return {centre.x+dir.x*radius,centre.z+dir.z*radius};
  }
  int Aligned()const {
    if(Peal())return 0;
    for(int i=0;i<3;++i)if((plates&(1<<i)) && InBeam(Prism(i)))return 1<<i;
    return 0;
  }
  bool Warning()const{return beat==Beat::Aim || beat==Beat::Chant || beat==Beat::Echo;}
  EntityId FirstActor()const{
    if(Peal())return wave==1?first+1:wave==2?warden:regent;
    return Choir()?(wave==1?cantor:regent):first+2*(wave-1);
  }
  bool Active()const{return tier!=0;}
  bool Protected(EntityId id)const {
    if(!Active())return false;
    if(Peal())return id==FirstActor() && plates!=0;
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
