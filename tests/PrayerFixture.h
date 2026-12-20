#pragma once
#include "tests/PackFixture.h"
#include <cmath>

namespace prayertest {
// The priest arrives wounded. No changes to enemy clocks, equipment or abilities.
struct Take {
  unsigned shot;
  float back;
  int ward=-1,follow=-1,stop=-1;
  bool manual=false,close=false;
};
inline constexpr Take takes[]{
  {0,0},                           // bite interrupts
  {0,0,144,164},                   // fold the same prayer just in time
  {0,2.1f,-1,165},                 // finish before the bite
  {0,2.1f,-1,165,172},             // move on the last syllable
  {0,2.1f,-1,165,172,true},        // cancel on the same tick
  {3,0,147,179},                   // a partial block in the quarry
  {3,1.5f,-1,165},                 // heal and answer the boar
  {0,3.f,54},                      // expires before contact
  {0,0,144,164,-1,false,true},     // same protection from the side
  {3,2.5f,-1,165}                  // committed rebuke, then a change of target
};
inline auto Approach(unsigned i) {
  auto a=packtest::shots[takes[i].shot];
  a.position.x-=std::sin(a.yaw)*takes[i].back;
  a.position.z-=std::cos(a.yaw)*takes[i].back;
  return a;
}
inline std::string Start(unsigned i) {
  rpg::Simulation s;
  if(!s.CreateCharacter(rpg::ClassId::Priest,"Agnes"))return {};
  auto b=s.Save();const auto p=b.find('\n',b.find("PROFILE "))+1;
  const auto at=Approach(i).position;
  b.replace(p,b.find(' ',b.find(' ',b.find(' ',p)+1)+1)-p,
    std::to_string(at.x)+" "+std::to_string(at.z)+" 52");
  return b;
}
inline rpg::Command Input(unsigned i,int n,int hz) {
  const auto& t=takes[i];const auto a=Approach(i);
  const auto tick=[hz](int k){return k<0?-1:(k*hz+60)/120;};
  rpg::Command c;c.queueAttack=true;
  if(n==tick(2)){c.selectActor=a.wolf;c.ability=3;}
  if(n==tick(99) && t.follow>=0)c.selectActor=a.boar;
  if(n==tick(t.ward))c.ability=3;
  if(n==tick(t.follow))c.ability=i==9?1:0;
  if(n==tick(t.stop))c.cancelCast=t.manual;
  if(t.stop>=0 && !t.manual && n>=tick(t.stop) && n<tick(261))
    c.movement={-std::cos(a.yaw),std::sin(a.yaw)};
  if(t.follow>=0 && t.stop<0 && n==tick(193))c.selectActor=a.wolf;
  if((i==1 || i==8) && n>=tick(219) && n<tick(298))
    c.movement={std::cos(a.yaw),-std::sin(a.yaw)};
  if((i==1 || i==8) && n==tick(246))c.ability=12;
  return c;
}
}
