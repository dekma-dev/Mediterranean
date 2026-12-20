#pragma once
#include "tests/PackFixture.h"
#include "game/AttackWarning.h"

// Source positions are shared with the mixed-wildlife review. No enemy
// state is authored here. Times describe key edges in 1/120 s units.
namespace countertest {
struct Take {
  unsigned scene;
  int strike,guard,reply;
  bool parry;
  float strafe;
};
inline constexpr Take takes[]={
  {0,96,-1,-1,false,0},     // Control: interrupt only.
  {0,96,116,201,true,1},    // Same approach, queued guard.
  {3,126,146,202,true,-1},  // Quarry: buffer the reply during recovery.
  {2,158,178,-1,false,0},   // The boar arrives before sword contact.
  {0,88,136,201,true,-1}    // Shield raised directly after contact.
};
inline std::string Start(unsigned take){return packtest::Start(takes[take].scene,true);}
inline rpg::Command Input(const rpg::Simulation& s,unsigned take,int n,int hz) {
  const auto& t=takes[take];
  const auto& shot=packtest::shots[t.scene];
  const auto tick=[hz](int k){return (k*hz+60)/120;};
  rpg::Command c;c.queueAttack=true;c.steerFacing=true;c.facingYaw=shot.yaw;
  if(n==tick(t.strike)){c.selectThreat=shot.wolf;c.ability=1;}
  if(t.guard>=0 && n==tick(t.guard)){c.selectThreat=rpg::NextThreat(s);c.ability=3;}
  if(t.reply>=0) {
    if(n==tick(t.reply))c.ability=0;
    if(n>=tick(t.reply-4) && n<tick(t.reply+28))
      c.movement={std::cos(shot.yaw)*t.strafe,-std::sin(shot.yaw)*t.strafe};
  }
  return c;
}
}
