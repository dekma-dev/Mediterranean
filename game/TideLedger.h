#pragma once
#include "game/DrownedQuay.h"

namespace rpg {
// The two pieces of evidence are independent. Neither the objective nor
// the compass discloses the correct stall during identification.
struct TideLedger {
  enum class Stage { Offer, Evidence, Identify, Ready, Duel, Verdict, Paid };
  enum class Ending { None, Treasury, Fleet };
  enum class Beat { Bait, Locked, Catch, Shelter, Scatter, Open };
  static constexpr unsigned buyer=146;
  static constexpr int xp=375, breach=68;
  static constexpr Vec2 pilot{-21,101}, evidence[]{{-25,104},{-17,104}};
  static constexpr Vec2 stalls[]{{-27,108},{-23,108},{-19,108},{-15,108}};
  static constexpr Vec2 court{-21,116},bell{-21,112.5f},moons[]{{-25,116},{-17,116}};
  static constexpr Vec2 verdict[]{{-25,111},{-17,111}};
  static constexpr float reach=1.84f, radius=9.35f, pool=2.38f, pad=1.58f, eye=3.35f, outer=4.75f;
  Stage stage=Stage::Offer;
  Ending ending=Ending::None;
  unsigned clues=0,ruledOut=0,doses=0;
  Beat beat=Beat::Bait;
  unsigned broken=0;
  float elapsed=0;
  Vec2 stain{};
  // Derived and visual fields do not own persistent state.
  bool hold=false,nearby=false,here=false,safe=false;
  int contact=-1;
  unsigned suspect=0;
  Vec2 goal=pilot;
  float distance=0,flash=0;
  bool Offer()const{return stage==Stage::Offer;}
  bool Paid()const{return stage==Stage::Paid;}
  bool Active()const{return !Offer() && !Paid();}
  bool Fighting()const{return stage==Stage::Duel;}
  bool Shield()const{return Fighting() && broken<2;}
  bool HasStain()const{return beat==Beat::Locked || beat==Beat::Catch;}
  int Fine()const{return 15*int((ruledOut&1)+((ruledOut>>1)&1)+((ruledOut>>2)&1)+((ruledOut>>3)&1));}
  int Reward()const{return (ending==Ending::Fleet?180:315)-Fine();}
  Vec2 Pad()const{return moons[(broken+unsigned(hold))%2];}
  static float Dist(Vec2 a,Vec2 b){return DrownedQuay::Distance(a,b);}
  float Duration()const {
    switch(beat) {
      case Beat::Bait:return 2.7f;
      case Beat::Locked:return 1.38f;
      case Beat::Catch:return 1.62f;
      case Beat::Shelter:return 3.6f;
      case Beat::Scatter:return 2.15f;
      default:return 4.5f;
    }
  }
  float Remaining()const{return Duration()-elapsed;}
  bool Safe(Vec2 p)const {
    switch(beat) {
      case Beat::Bait:return Dist(p,Pad())>pool+pad;
      case Beat::Locked:return Dist(p,stain)>pool;
      case Beat::Catch:return Dist(p,stain)>pool && Dist(p,Pad())<=pad;
      case Beat::Shelter:return Dist(p,court)<=eye;
      case Beat::Scatter:return Dist(p,court)>outer;
      default:return true;
    }
  }
  const char* Order()const;
  const char* Clue(unsigned index)const;
  const char* Prompt()const;
};
}
