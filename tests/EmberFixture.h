#pragma once
#include "tests/PackFixture.h"

// Clock edges in 120 Hz units. Both pairs use identical live enemies, gear,
// approach and aim. Only movement input changes between the paired takes.
namespace embertest {
struct Take {
 rpg::Vec2 start;
 float yaw;
 unsigned target,next;
 int ability,begin,select,blink,cancel,move,stop;
 rpg::Vec2 direction;
 bool sprint;
};
inline constexpr Take takes[]={
 {packtest::shots[0].position,-1.54f,413,414,1,18,59,-1,-1,-1,-1,{},false},
 {packtest::shots[0].position,-1.54f,413,414,1,18,59,103,-1,-1,-1,{},false},
 {packtest::shots[3].position,.68f,434,433,0,64,78,-1,-1,47,123,{.78f,-.63f},false},
 {packtest::shots[3].position,.68f,434,433,1,25,62,104,112,-1,-1,{},false},
 {{-81.4335f,33.1448f},-1.00531f,414,0,0,24,-1,-1,-1,24,56,{-.535827f,-.844328f},true},
 {{-81.4335f,33.1448f},-1.00531f,414,0,0,24,-1,-1,-1,52,84,{-.535827f,-.844328f},true},
 {packtest::shots[2].position,-.25f,415,414,1,40,76,148,-1,-1,-1,{},false}
};
inline std::string Start(unsigned take) {
 rpg::Simulation s;
 if(!s.CreateCharacter(rpg::ClassId::Mage,"Arlen"))return {};
 const auto p=takes[take].start;
 auto save=s.Save();const auto at=save.find('\n',save.find("PROFILE "))+1;
 save.replace(at,save.find(' ',save.find(' ',at)+1)-at,std::to_string(p.x)+" "+std::to_string(p.z));
 return save;
}
inline rpg::Command Input(unsigned take,int n,int hz) {
 const auto& t=takes[take];
 const auto tick=[hz](int time){return time<0?-1:(time*hz+60)/120;};
 rpg::Command c;c.steerFacing=!t.sprint;c.facingYaw=t.yaw;c.queueAttack=true;
 if(n==tick(t.begin)) {c.selectActor=t.target;c.ability=t.ability;}
 if(n==tick(t.select))c.selectActor=t.next;
 if(n==tick(t.blink))c.ability=2;
 if(n==tick(t.cancel))c.cancelCast=true;
 if(n>=tick(t.move) && n<tick(t.stop)){c.movement=t.direction;c.sprint=t.sprint;}
 return c;
}
}
