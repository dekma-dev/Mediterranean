#pragma once
#include "game/Simulation.h"

#include <cmath>

namespace gatetest {
using namespace rpg;
inline constexpr ClassId roles[]{ClassId::Warrior,ClassId::Mage,ClassId::Scout,ClassId::Priest,ClassId::Priest,ClassId::Mage};
// Time zero is the first actionable tick following the countdown.
// Only the last approach follows the moving caster's actual position.
inline Command Actions(const Simulation& s,int take,int frame,int hz) {
  Command c;
  const auto at=[&](float t){return frame==int(t*hz+.5f);};
  float t=float(frame)/hz;
  c.queueAttack=true;
  switch(take) {
    case 0:
      if(t>.02f && t<.39f)c.movement={0,1};
      if(at(.54f)){c.selectActor=101;c.ability=1;}
      if(at(1.60f))c.ability=3;
      if(at(2.12f))c.ability=0;
      if(at(2.86f))c.ability=0;
      if(t>2.94f && t<3.49f)c.movement={0,1};
      if(at(3.82f)){c.selectActor=100;c.ability=2;}
      if(at(4.29f))c.ability=0;
      if(at(5.30f)){c.selectActor=101;c.ability=1;}
      if(frame>=6*hz) {
        const auto p=s.Player(),q=s.Enemies()[0].position;
        const float d=std::hypot(q.x-p.x,q.z-p.z);
        if(d>1.5f)c.movement={(q.x-p.x)/d,(q.z-p.z)/d};
        if((frame-6*hz)%int(.93f*hz)==0){c.selectActor=100;c.ability=0;}
      }
      break;
    case 1:
      if(at(.29f))c.ability=1;
      if(at(3.52f))c.ability=3;
      if(at(3.94f))c.ability=0;
      if(at(5.20f))c.ability=0;
      break;
    case 2:
      if(at(.69f))c.ability=1;
      if(t>1.56f && t<2.10f)c.movement={0,-1};
      if(at(2.73f)){c.ability=2;c.dodgeSide=1;}
      if(at(3.48f)){c.selectActor=101;c.ability=0;}
      if(at(4.41f))c.ability=0;
      break;
    case 3:
      if(at(.33f) || at(1.42f))c.ability=3;
      if(at(1.87f))c.ability=0;
      if(at(2.92f))c.ability=1;
      break;
    case 4:
      if(t>=.95f && t<1.51f)c.movement={-1,0};
      if(at(1.92f))c.ability=3;
      if(at(3.64f)){c.selectActor=101;c.ability=1;}
      break;
    case 5:
      if(at(.10f))c.ability=3;
      if(t>=1.10f && t<1.77f)c.movement={1,0};
      if(at(2.21f))c.ability=0;
      if(at(3.70f))c.ability=1;
      break;
  }
  return c;
}
}
