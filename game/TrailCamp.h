#pragma once
#include "game/BreadRun.h"

namespace rpg {
// A camp is a named mainland clearing. Only the site number is persisted.
// The same positions drive the atlas, the fire ring and the recovery check.
struct TrailCamp {
  struct Site { Vec2 point; const char* name; };
  static constexpr Site sites[]{
    {{-22,-32},"Greyfield orchard"},{{-8.5f,65.5f},"Bastion hill"},
    {{-66.5f,-68.5f},"Ridge shelter"},{{-39,-80.5f},"Caravan ford"},
    {{69.5f,-93},"Iron camp"},{{47,35},"Observatory grove"},
    {{-64,74.5f},"Reed hollow"},{{65,81},"Quarry ledge"}
  };
  static constexpr int count=int(sizeof(sites)/sizeof(Site)),capacity=3;
  static constexpr float reach=2.38f,lighting=1.6f;
  int loaves=0,home=-1;
  // Three oven strokes. A window accepts one input, even on an early miss.
  int stroke=-1,good=0;
  bool pressed=false;
  float elapsed=0;
  // Kindling and the safe return flag are transient.
  int kindling=-1;
  float tending=0;
  bool canReturn=false;
  bool Baking()const{return stroke>=0;}
  bool Busy()const{return Baking() || kindling>=0;}
  bool Stored()const{return Baking() || loaves || home>=0;}
  static int Nearby(Vec2 p) {
    for(int i=0;i<count;++i)if(LanternRun::Distance(p,sites[i].point)<=reach)return i;
    return -1;
  }
  static float ShelterSide(int i){return sites[i].point.z<0?-1.f:1.f;}
  static Vec2 ReturnPoint(int i){const auto p=sites[i].point;return {p.x,p.z-1.42f*ShelterSide(i)};}
  static bool AtFire(int i,Vec2 p){return (p.z-sites[i].point.z)*ShelterSide(i)<.83f;}
  static const char* StepName(int i) {
    return i==0?"Stoke the coals":i==1?"Turn the dough":"Pull the loaves";
  }
  float Interval()const{return 2.95f-.32f*stroke;}
  float Cursor()const {
    const float t=std::clamp(elapsed/Interval(),0.f,1.f);
    return stroke==1?1-t:t;
  }
  float Centre(const BreadRun& b)const {
    // Wind blows down the pass. The sheltered village oven keeps a steadier bed.
    const bool pass=b.phase==BreadRun::Phase::Pass;
    return stroke==0?(pass?.46f:.63f):stroke==1?(pass?.55f:.32f):(pass?.73f:.52f);
  }
  float Width(const BreadRun& b)const{return .117f+.018f*b.Intact();}
  bool InTime(const BreadRun& b)const{return std::abs(Cursor()-Centre(b))<=Width(b);}
  bool Hit()const{return Baking() && (good&(1<<stroke));}
  int FreshLoaves()const{return (good&1)+((good>>1)&1)+((good>>2)&1);}
  void Stop(){stroke=kindling=-1;elapsed=tending=0;pressed=false;good=0;}
  bool Valid(const BreadRun& b,Vec2 player)const {
    if(!b.Delivered() || loaves<0 || loaves>capacity || home< -1 || home>=count ||
       stroke< -1 || stroke>=capacity || !std::isfinite(elapsed) || elapsed<0 || !Stored())return false;
    if(!Baking())return !pressed && good==0 && elapsed==0;
    return b.ByHeat(player) && loaves<capacity && elapsed<Interval() && good>=0 &&
      good<(1<<(stroke+int(pressed))) && (!Hit() || (stroke==1?1-Cursor():Cursor())>=
        (stroke==1?1-Centre(b):Centre(b))-Width(b)-.00001f);
  }
};
}
