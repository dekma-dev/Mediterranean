#pragma once
#include "tests/PackFixture.h"
#include <cmath>

namespace arrowtest {
// Inputs on a 120 Hz clock. Enemies, terrain, damage and cooldowns are live.
struct Run {
  unsigned approach;
  int shot,draw,switchAt,escape,side,follow;
  int sprint=-1,cancel=-1;
};
inline constexpr Run runs[]{
  {0,5,16,55,-1,0,-1},
  {0,5,16,55,86,1,136},
  {3,5,20,57,87,-1,141},
  {3,5,20,57,87,1,141},
  {4,0,40,-1,-1,0,-1,24},
  {4,0,40,-1,-1,0,-1,55},
  {3,5,20,57,87,-1,-1,-1,94},
  {2,5,30,60,120,1,147}
};
inline constexpr unsigned pursuitRun=unsigned(std::size(runs));
inline packtest::Shot Approach(unsigned i) {
  if(i==pursuitRun)return {{-76.9919f,38.5299f},-1.54f,413,414,true};
  const auto index=runs[i].approach;
  if(index==4)return {{-81.4335f,33.1448f},-1.00531f,414,0,true};
  return packtest::shots[index];
}
inline std::string Start(unsigned i) {
  rpg::Simulation s;
  if(!s.CreateCharacter(rpg::ClassId::Scout,"Rowan"))return {};
  auto save=s.Save();
  const auto p=Approach(i).position;
  const auto at=save.find('\n',save.find("PROFILE "))+1;
  save.replace(at,save.find(' ',save.find(' ',at)+1)-at,std::to_string(p.x)+" "+std::to_string(p.z));
  return save;
}
inline rpg::Command Input(unsigned i,int n,int hz) {
  const auto a=Approach(i);
  const auto tick=[hz](int k){return k<0?-1:(k*hz+60)/120;};
  rpg::Command c;c.queueAttack=true;
  if(i==pursuitRun) {
    // Sweep the ridge, plant to pin, then step left to keep the second
    // foe in range. The final pair is fired while moving across its rush.
    if(n==tick(2)){c.selectActor=a.wolf;c.ability=0;}
    if(n==tick(54))c.ability=12;
    if(n==tick(132))c.ability=5;
    if(n==tick(181))c.selectActor=a.boar;
    if(n==tick(201)){c.ability=2;c.dodgeSide=1;}
    if(n==tick(209))c.dodgeSide=-1;
    if(n==tick(255))c.ability=0;
    if(n==tick(318))c.ability=12;
    const float side=n<tick(85)?.36f:n>tick(284)?-.65f:0;
    c.movement={side*std::cos(a.yaw),-side*std::sin(a.yaw)};
    return c;
  }
  const auto& t=runs[i];
  if(n==tick(t.draw)){c.selectActor=a.wolf;c.ability=t.shot;}
  if(n==tick(t.switchAt))c.selectActor=a.boar;
  if(n==tick(t.escape)){
    c.ability=2;c.dodgeSide=t.side;c.movement={float(t.side),0};
  }
  if(n==tick(t.follow))c.ability=0;
  if(n==tick(t.cancel))c.cancelCast=true;
  if(t.sprint>=0 && n>=tick(t.sprint) && n<tick(t.sprint+32)) {
    c.movement={-.535827f,-.844328f};c.sprint=true;
  }
  return c;
}
}
