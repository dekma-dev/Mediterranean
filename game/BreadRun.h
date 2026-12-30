#pragma once
#include "game/LanternRun.h"

namespace rpg {
// The return trip counts from the farm. Receipts use the outbound lamp
// numbers, so the third lantern is the first stop on the way home.
struct BreadRun {
  using L=LanternRun;
  enum class Phase { Idle, Ready, Toss, Fallen, Carry, Rolling, Choice, Village, Pass };
  static constexpr Vec2 stops[]{{-16.f,-24.45f},{-10.6f,-26.12f},{-1.28f,-24.80f},{-1.15f,-15.46f}};
  static constexpr Vec2 landings[]{{-20.45f,-25.7f},{-10.45f,-30.56f},{-1.73f,-29.2f}};
  static constexpr Vec2 chutes[]{{-22.7f,-28.7f},{-13.7f,-32.42f},{-5.75f,-30.1f}};
  static constexpr Vec2 farm{-17.72f,-24.02f},gateOven{12.9f,-64.65f};
  static constexpr float reach=2.18f,leash=7.5f,pace=2.35f;
  Phase phase=Phase::Idle;
  unsigned stop=0,caught=0;
  float elapsed=0,warmth=0;
  bool canCatch=false; // Snapshot only. The impact uses the swept position.
  bool Started()const{return phase!=Phase::Idle;}
  bool Delivered()const{return phase==Phase::Village || phase==Phase::Pass;}
  bool Active()const{return Started() && !Delivered();}
  bool Choosing()const{return phase==Phase::Choice;}
  bool Moving()const{return phase==Phase::Rolling;}
  bool Carrying()const{return phase==Phase::Carry;}
  bool Flying()const{return phase==Phase::Toss;}
  bool Busy()const{return Flying() || Carrying();}
  bool Dropped()const{return phase==Phase::Fallen;}
  unsigned Post()const{return stop<3?2-stop:0;}
  unsigned Bit()const{return 1u<<Post();}
  bool Torn(const L& l)const{return (l.wounds & Bit())!=0;}
  unsigned Intact()const{return (caught&1u)+((caught>>1)&1u)+((caught>>2)&1u);}
  unsigned Loaded()const{return Moving()?stop+1:stop;}
  int Healing()const{return 6+2*int(Intact());}
  Vec2 Oven()const{return phase==Phase::Pass?gateOven:L::start;}
  bool ByHeat(Vec2 p)const{return Delivered() && L::Distance(p,Oven())<=2.85f;}
  static bool AtFarm(Vec2 p){return L::Distance(p,L::posts[2])<=6 || L::Distance(p,WorldMap::residents[9].position)<=4;}
  float Window(const L& l)const{return 2.6f-.22f*stop-(Torn(l)?.35f:0.f);}
  float Radius(const L& l)const{return Torn(l)?.96f:1.52f;}
  Vec2 Landing()const{return landings[2-Post()];}
  Vec2 Chute()const{return chutes[2-Post()];}
  static float Length(unsigned i){return i<3?L::Distance(stops[i],stops[i+1]):0.f;}
  float Duration()const{return Length(stop)/pace;}
  float Fraction()const{
    if(!Moving())return 0;
    // Ease just the first and last tenth of the trip. The wheel angle and
    // the porter's stride are both derived from the distance travelled.
    const float u=std::clamp(elapsed/Duration(),0.f,1.f);
    return u<.1f?u*u/.18f:u>.9f?1-(1-u)*(1-u)/.18f:(u-.05f)/.9f;
  }
  float Mileage()const{
    float d=Length(stop)*Fraction();
    for(unsigned i=0;i<stop;++i)d+=Length(i);
    return d;
  }
  Vec2 Cart()const{
    const Vec2 a=stops[stop];
    if(!Moving())return a;
    const auto b=stops[stop+1];
    const float f=Fraction();
    return {a.x+f*(b.x-a.x),a.z+f*(b.z-a.z)};
  }
  bool Waiting(Vec2 p)const{return Moving() && L::Distance(p,Cart())>leash;}
  Vec2 Goal()const{return Flying() || Dropped()?Landing():Cart();}
  bool Reachable(Vec2 p)const{
    return (phase==Phase::Ready || Dropped() || Carrying()) && L::Distance(p,Goal())<=(Dropped()?1.54f:reach);
  }
  // The only bit allowed beyond the payload is a sack held in the hands.
  bool Valid(const L& l,bool paid)const{
    if(!l.Paid() || !Started() || stop>3 || caught>7 || !std::isfinite(elapsed) || elapsed<0)return false;
    if((stop==3)!=(Choosing() || Delivered()) || (phase==Phase::Pass && !paid))return false;
    if((caught & (7u>>(Loaded()+(Carrying()?1:0))))!=0)return false;
    return Flying()?elapsed<Window(l):Moving()?elapsed<Duration():elapsed==0;
  }
};
}
