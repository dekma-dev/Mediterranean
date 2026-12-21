#pragma once
#include "game/WorldMap.h"
#include "game/BrokenSeal.h"
#include <algorithm>

namespace rpg {
// Each wave owns a separate block of combat ids. Old projectile, HUD and
// selection receipts must never attach to reinforcements in a later wave.
struct VillageDefence {
  enum class Phase { Dormant, Rally, Assault, Breach, Report, Secured };
  static constexpr unsigned first=124,waves=3;
  static constexpr int xp=120;
  static constexpr Vec2 rally{0,-20.5f},gate{0,-19.08f};
  static constexpr float startZ=-33.f,contactZ=-22.1f;
  static constexpr float brace=1.65f,rearm=4.4f,flight=.55f,reload=6.5f;
  static constexpr float shockRadius=3.55f;
  static constexpr Vec2 winch[2]{{-2.45f,-20.42f},{2.45f,-20.42f}};
  static bool Member(unsigned id){return id>=first && id<first+3*waves;}
  static bool Ram(unsigned id){return Member(id) && (id-first)%3==0;}
  static bool Commander(unsigned id){return id==first+7;}
  static int Powder(const BrokenSeal& raid){return int((raid.saved&1)+(raid.saved>>1));}
  Phase phase=Phase::Dormant;
  // 0 = no seal, otherwise the one-based wave losing its second escort.
  unsigned diverted=0,wave=0;
  int wall=100,stock=0,checkpoint=100,reserve=0;
  float charge=0,recoil=0,cooldown=0,bolt=0;
  bool incendiary=false,right=false;
  // Transient response and derived values for the frame.
  float impact=0,burst=0,fall=0,range=0;
  Vec2 goal=rally,wreck{};
  int station=-1;
  bool atGate=false,atScout=false,liveRam=false;
  bool Dormant()const{return phase==Phase::Dormant;}
  bool Rally()const{return phase==Phase::Rally;}
  bool Assault()const{return phase==Phase::Assault;}
  bool Breach()const{return phase==Phase::Breach;}
  bool Report()const{return phase==Phase::Report;}
  bool Secured()const{return phase==Phase::Secured;}
  bool Active()const{return !(Dormant() || Secured());}
  bool Ready()const{return Rally() || Breach();}
  unsigned Count()const{return Assault()?(wave==0 || diverted==wave+1?2u:3u):0u;}
  unsigned Id(unsigned slot)const{return first+3*wave+slot;}
  int Loss()const{return 22+int(wave)*7;}
  int Reward()const{return 45+wall/4;}
  static float Hull(unsigned id){return 140.f+36.f*((id-first)/3);}
  static Vec2 Origin(unsigned slot){
    return slot==0?Vec2{0,startZ}:slot==1?Vec2{-3.25f,-29.8f}:Vec2{3.35f,-28.8f};
  }
  bool CanFire()const{return Assault() && liveRam && station>=0 && cooldown<=0 && !bolt;}
};
}
