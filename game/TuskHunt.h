#pragma once
#include "game/LanternRun.h"

namespace rpg {
// All distances are measured in the ground plane. Prediction, contact, animation
// and restoration read the same radial path. The actor never chooses a new aim
// after Lock, even if the target dashes across the centre.
struct TuskHunt {
  enum class Phase { Open, Sight, Lock, Charge, Stagger, Stamp, Return, Won };
  // A rematch borrows the field, never the original trophy or its payment.
  // Keep times as tenths in the record. Compare seals before elapsed time.
  struct Result {
    unsigned seals=0;
    int ticks=0;
    int Count()const{return int(seals&1)+int((seals>>1)&1)+int((seals>>2)&1);}
    bool Beats(Result other)const {
      return Count()!=other.Count()?Count()>other.Count():ticks<other.ticks;
    }
    bool Valid()const{return seals==0?ticks==0:seals<8 && (seals&1) && ticks>=150 && ticks<=36000;}
  };
  struct Storm {
    enum class Crossing { Pending, Shelter, Jump, Hit };
    unsigned trophy=0;
    double elapsed=0;
    bool missed=false,touched=false,crash=false;
    Crossing crossing=Crossing::Pending;
    Result last,best;
    void ResetRun(unsigned saved) {
      const auto previous=last,record=best;
      *this={};trophy=saved;last=previous;best=record;
    }
    void Finish() {
      last={1u|(missed?0u:2u)|(touched?0u:4u),int(std::ceil(elapsed*10))};
      if(last.Beats(best))best=last;
    }
  } storm;
  using Crossing=Storm::Crossing;
  Phase phase=Phase::Open;
  unsigned broken=0;
  float time=0, yaw=0;
  bool struck=false;
  // The fall is presentation only. A loaded trophy never replays the kill.
  Vec2 fallPoint{};
  float fallYaw=0,fallRemaining=0;
  static constexpr float fallDuration=4.f;
  static constexpr unsigned id=147;
  static constexpr int gold=26,xp=70;
  static constexpr Vec2 centre{-17.5f,-41.5f}, horn{-17.5f,-38.1f};
  static constexpr float radius=5.9f, hitWidth=1.08f, stakeWidth=1.55f, stomp=3.55f;
  static constexpr float rim=9.f, leap=.43f;
  static constexpr float refuge=1.16f,warn=.96f,waveSpeed=10.f,waveLife=1.56f;
  static constexpr float bearings[]{0,2.0943951f,-2.0943951f};
  static float Distance(Vec2 a,Vec2 b){return LanternRun::Distance(a,b);}
  static Vec2 Along(Vec2 p,float a,float d){return {p.x+d*std::sin(a),p.z+d*std::cos(a)};}
  static Vec2 Stake(int i){return Along(centre,bearings[i],radius);}
  static Vec2 Pad(int i){return Along(centre,bearings[i],3.05f);}
  static bool NearHorn(Vec2 p){return Distance(p,horn)<=1.85f;}
  static bool InField(Vec2 p){return Distance(p,centre)<=rim;}
  bool Active()const{return phase>Phase::Open && phase<Phase::Won;}
  bool Won()const{return phase==Phase::Won;}
  bool Challenge()const{return storm.trophy!=0;}
  bool Paid()const{return Won() || Challenge();}
  bool Pulse()const{return Challenge() && phase==Phase::Stamp;}
  bool Passed()const{return storm.crossing!=Crossing::Pending;}
  float Front()const{return std::max(0.f,time-warn)*waveSpeed;}
  float Arrival(Vec2 p)const{return warn+Distance(p,End())/waveSpeed-time;}
  int Plates()const{return Challenge()?3:2;}
  bool Broken(int i)const{return (broken&(1u<<i))!=0;}
  bool Sheltered(Vec2 p)const{
    for(int i=0;i<3;++i)if(!Broken(i) && Distance(p,Pad(i))<=refuge)return true;
    return false;
  }
  // The last pulse has to resolve before the vulnerable window opens.
  bool LastPulse()const{return Pulse() && storm.crash && broken==7;}
  int Cracks()const{return int(Broken(0))+int(Broken(1))+int(Broken(2));}
  bool Armoured()const{return Cracks()<Plates() || LastPulse();}
  bool Aiming()const{return phase==Phase::Sight || phase==Phase::Lock;}
  Vec2 End()const{return Along(centre,yaw,radius);}
  int HitStake()const {
    for(int i=0;i<3;++i)if(Distance(End(),Stake(i))<=stakeWidth)return i;
    return -1;
  }
  bool Aligned()const{const int i=HitStake();return i>=0 && !Broken(i);}
  float Duration()const{
    switch(phase) {
    case Phase::Sight:return Armoured()?(Challenge()?2.05f:2.6f):1.65f;
    case Phase::Lock:return Armoured() && !Challenge()?.94f:.74f;
    case Phase::Charge:return .48f;
    case Phase::Stagger:return Armoured()?1.85f:4.5f;
    case Phase::Stamp:return Challenge()?warn+waveLife:1.12f;
    case Phase::Return:return 1.33f;
    default:return 0;
    }
  }
  float Remaining()const{return Duration()-time;}
  float NextContact()const{return Pulse() && time<warn?warn-time:Remaining();}
  float Fraction()const{return Active()?std::clamp(time/Duration(),0.f,1.f):0;}
  Vec2 Position()const{
    if(!Active() || Aiming())return centre;
    const float u=Fraction();
    if(phase==Phase::Return)return Along(centre,yaw,radius*(1-u*u*(3-2*u)));
    return phase==Phase::Charge?Along(centre,yaw,radius*u):End();
  }
  void Aim(Vec2 p){
    if(Distance(p,centre)>.03f)yaw=std::atan2(p.x-centre.x,p.z-centre.z);
  }
  void Begin(Phase next){phase=next;time=0;struck=false;}
  const char* Order()const{
    switch(phase) {
    case Phase::Sight:return !Armoured()?"Keep attacking. Watch the red lane.":Aligned()?"Hold this line until it locks.":"Stand between the tusker and a lit stake.";
    case Phase::Lock:return "Sidestep now!";
    case Phase::Charge:return "Clear the charge!";
    case Phase::Stagger:return !Armoured()?"Armour broken! Strike now!":
      Plates()-Cracks()==2?"Two plates left. Change stakes.":"One plate left. Line up the next stake.";
    case Phase::Stamp:return !Challenge()?"Jump at the flash or leave the ring!":
      broken==7?"No shelter. Jump the wave!":"Find a blue circle or jump!";
    case Phase::Return:return Armoured()?"Move to a fresh stake.":"Armour down. Finish the hunt.";
    case Phase::Won:return "Hunt complete. The tusks are yours.";
    default:return "Sound the horn to call the tusker.";
    }
  }
};
}
