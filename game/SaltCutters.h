#pragma once
#include "game/Lighthouse.h"

namespace rpg {
struct SaltCutters {
  enum class Stage { Offer, Rig, Ready, Run, Board, Duel, Report, Paid };
  static constexpr unsigned skipper=145;
  static constexpr int xp=340, breach=86;
  static constexpr Vec2 guns[]{{41,171.5f},{62.8f,172}};
  static constexpr Vec2 bell{51,166.5f};
  static constexpr float reach=2.05f, flight=.68f, reload=2.45f, width=2.45f;
  static constexpr float impactZ=180, recoil=.91f, clearance=.40f;
  static constexpr float sweepStart=174, sweepEnd=151, speed=9.f;
  Stage stage=Stage::Offer;
  unsigned rig=0, taken=0, faults=0, plates=0;
  bool foremast=false;
  float snap=0; // presentation only, a reload keeps a fallen mast down
  // Run clock stops during a successful capture. Negative cooldowns are never used.
  float clock=0, ball=0, cooldown=0, settle=0;
  enum class Crossing { Waiting, Tripped, Cleared };
  Crossing crossing=Crossing::Waiting;

  // Computed view data, including the inherited order (never a second save flag).
  bool ambush=false, nearby=false, here=false;
  Vec2 goal=Lighthouse::console;
  float distance=0, eta=0;

  bool Offer()const{return stage==Stage::Offer;}
  bool Paid()const{return stage==Stage::Paid;}
  bool Active()const{return !Offer() && !Paid();}
  bool Running()const{return stage==Stage::Run;}
  bool Fighting()const{return stage==Stage::Duel;}
  bool Busy()const{return Running() || Fighting();}
  bool Shield()const{return Fighting() && plates<2;}
  int Reward()const{return 264-10*int(faults);}
  unsigned Side()const{return (taken+unsigned(ambush))%2;}
  bool Snare()const{return ambush && taken==0;}
  bool Flagship()const{return taken==2;}
  static constexpr float spacing=2.1f;
  float Window()const{return Snare()?4.5f:(ambush?10.6f:9.2f)+(Flagship()?1.4f:0.f);}
  float AimWidth()const{return Flagship()?1.72f:width;}
  float MastOffset()const{return Flagship()?(foremast?-spacing:spacing)*(Side()?1.f:-1.f):0.f;}
  float Velocity()const{return 15.f/Window()*(Side()?1.f:-1.f);}
  float OffsetAt(float t)const{return (t-Window())*Velocity();}
  Vec2 Hull()const{return {guns[Side()].x+OffsetAt(clock),impactZ};}
  float Lead()const{return OffsetAt(clock+(ball?ball:flight))+MastOffset();}
  bool Aligned()const{return std::abs(Lead())<=AimWidth();}
  float PassEnd()const{return Window()+(3.35f+(Flagship()?spacing:0.f))/std::abs(Velocity());}
  bool CanFire()const{return Running() && !Snare() && !settle && !cooldown && !ball && clock+flight<PassEnd();}
  float Rest()const{return 2.8f;}
  float Period()const{return Rest()+(sweepStart-sweepEnd)/speed;}
  float Line()const{return sweepStart-speed*std::max(0.f,clock-Rest());}
  float Arrival(float z)const{return Rest()+(sweepStart-z)/speed-clock;}
  bool JumpNow()const{return Fighting() && crossing==Crossing::Waiting && eta>.065f && eta<=.53f;}
};
}
