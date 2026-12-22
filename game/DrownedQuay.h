#pragma once
#include "game/WorldMap.h"
#include <algorithm>
#include <cmath>

namespace rpg {
// The outer shore, tide stakes and the fighting lane share world coordinates.
// Only committed stage, clocks and contacts are persisted. Positions of the
// sweep and the water are derived identically for simulation and presentation.
struct DrownedQuay {
  enum class Stage { Offer, Survey, Chart, Crossing, Ready, Battle, Rescue, Report, Paid };
  static constexpr unsigned first=139;
  static constexpr int xp=190;
  static constexpr Vec2 landing{-21,99},wreck{-21,104},tower{-10,110};
  static constexpr Vec2 wheel{-21,111},centre{-21,116},cage{-21,122.5f};
  static constexpr Vec2 stakes[3]{{-26,108},{-29.25f,113},{-26.3f,119}};
  static constexpr float period=13,ebb=6.6f,crest=9.35f,reach=1.65f;
  static constexpr float interval=6.45f,warning=3.4f,travel=2.55f,halfGap=1.84f;
  Stage stage=Stage::Offer;
  bool beacon=false;
  unsigned links=0,faults=0,salvo=0,contacts=0;
  float tide=0,clock=0;
  // Transient feedback is deliberately not replayed on load.
  float pulse=0,hitFlash=0;
  Vec2 goal=wreck;
  float range=0;
  bool atShore=false,atWreck=false,atTower=false,atWheel=false,atCage=false,atLea=false;
  bool safe=false,submerged=false;
  int stake=-1;
  unsigned alive=0;
  static float Distance(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
  static bool Member(unsigned id){return id==first || id==first+1;}
  bool Offer()const{return stage==Stage::Offer;}
  bool Paid()const{return stage==Stage::Paid;}
  bool Active()const{return !Offer() && !Paid();}
  bool Crossing()const{return stage==Stage::Crossing;}
  bool Fighting()const{return stage==Stage::Battle;}
  bool Report()const{return stage==Stage::Report;}
  int Reward()const{return 115-10*int(faults);}
  unsigned Crew()const{return beacon?2u:1u;}
  bool Low()const{return tide<ebb;}
  float Flood()const {
    const float u=std::clamp(tide<crest?(tide-ebb)/(crest-ebb):(period-tide)/(period-crest),0.f,1.f);
    return u*u*(3-2*u);
  }
  // The lantern looks west along a pendulum sweep. Its three mirror
  // bearings are measured from the actual stakes, never from the camera.
  static float Bearing(Vec2 p){return std::atan2(p.x-tower.x,p.z-tower.z);}
  float Sweep()const{return -1.31f+.635f*std::sin(tide*6.28318531f/period);}
  bool Aligned()const{return Crossing() && beacon && links<3 && std::abs(Sweep()-Bearing(stakes[links]))<=.139f;}
  static constexpr Vec2 basin{-21,122},radii{15.5f,16};
  static bool InBasin(Vec2 p) {
    const float x=(p.x-basin.x)/radii.x,z=(p.z-basin.z)/radii.z;
    return x*x+z*z<=1;
  }
  static int StakeAt(Vec2 p) {
    for(int i=0;i<3;++i)if(Distance(p,stakes[i])<=reach)return i;
    return -1;
  }
  bool Sheltered(Vec2 p)const{return !InBasin(p) || StakeAt(p)>=0;}
  float Gap()const{return centre.x+(salvo%3==0?-4.f:salvo%3==1?4.f:0.f);}
  float Front()const{return centre.z+10.f-20.f*std::clamp((clock-warning)/travel,0.f,1.f);}
  bool InGap(Vec2 p)const{return std::abs(p.x-Gap())<=halfGap;}
  static bool InCourt(Vec2 p){return Distance(p,centre)<=9.8f;}
};
}
