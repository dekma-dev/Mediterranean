#pragma once
#include "engine/FrontierMotion.h"
#include "game/SceneSnapshot.h"
#include "game/Motion.h"

namespace presentation {
// Stateful only on the simulation owner. The renderer receives Performance
// by value, including any interrupted recovery and planted-foot corrections.
struct FrontierController {
 frontier::Role role=frontier::Role::Count;
 frontier::Performance performance{};
 float phase=0,breath=0,forward=0,right=0,travel=0,run=0;
 float recovery=1,contact=1;
 struct Plant {rpg::Vec2 position{};float blend=0;bool fixed=false;};
 std::array<Plant,2> feet{};
 float transition=1;
 bool winding=false;
 unsigned pattern=0;
 frontier::Performance interrupted{};
 void Reset(rpg::EnemyKind kind,int rank,float windup,float duration,unsigned attack);
 void Advance(float dt,const ActorFrame&,const motion::MovementSample&,float releaseAge,
              bool active,bool struck);
private:
 void Compose(float windup,float duration);
};
}
