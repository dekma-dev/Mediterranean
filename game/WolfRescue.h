#pragma once
#include "game/TuskHunt.h"
#include <array>

namespace rpg {
// The snare and the tusker share a clearing and a single combat slot.
// The wolf has no hostile actor id and never participates in auto targeting.
struct WolfRescue {
  enum class Phase { Trapped, Draw, Bolt, Turn, Mark, Blast, Flank, Follow, Rest };
  using H=TuskHunt;
  static constexpr unsigned hunter=148;
  static constexpr Vec2 centre=H::centre, arrival{centre.x,centre.z-1.35f};
  static constexpr float reach=1.48f,guardRadius=1.08f,blastRadius=2.36f;
  Phase phase=Phase::Trapped;
  unsigned lane=0,broken=0,wounds=0;
  float time=0;
  Vec2 mark{};
  bool Active()const{return phase>=Phase::Draw && phase<=Phase::Flank;}
  bool Saved()const{return phase==Phase::Follow || phase==Phase::Rest;}
  bool Guarded()const{return Active() && broken<3;}
  static bool Near(Vec2 p){return H::Distance(p,centre)<=reach;}
  static Vec2 Post(unsigned i,float d=4.85f){return H::Along(centre,H::bearings[i]+1.04719755f,d);}
  Vec2 Guard()const{return Post(lane,2.46f);}
  bool Blocking(Vec2 p,float height)const{return height<.18f && H::Distance(p,Guard())<=guardRadius;}
  bool Aiming()const{return phase==Phase::Draw || phase==Phase::Bolt;}
  float Duration()const{
    switch(phase) {
      case Phase::Draw:return 2.18f;
      case Phase::Bolt:return .49f;
      case Phase::Turn:return broken==3?3.85f:.86f;
      case Phase::Mark:return 1.14f;
      case Phase::Blast:return 1.12f;
      case Phase::Flank:return 1.82f;
      default:return 0;
    }
  }
  float Remaining()const{return Duration()-time;}
  float Fraction()const{return Active()?std::clamp(time/Duration(),0.f,1.f):0.f;}
  void Begin(Phase next){phase=next;time=0;if(next!=Phase::Blast)mark={};}
  Vec2 Position()const{
    if(phase!=Phase::Flank)return Post(lane);
    const float u=Fraction();
    return H::Along(centre,H::bearings[lane]+1.04719755f+2.0943951f*u*u*(3-2*u),
                    4.85f-1.14f*std::sin(u*3.14159265f));
  }
  const char* Cue()const{
    switch(phase) {
      case Phase::Draw:return "Strike the trapper or guard the circle!";
      case Phase::Bolt:return "Intercept the bolt!";
      case Phase::Turn:return Guarded()?"The trapper turns on you.":"Chains broken! Finish the trapper!";
      case Phase::Mark:return "The next shot tracks you.";
      case Phase::Blast:return "Get out of the red circle!";
      case Phase::Flank:return Guarded()?"Move to the next chain.":"Stay on the trapper!";
      default:return "E   Free Iskra";
    }
  }
  // A held map instruction contains the next two points, never a pointer
  // into the atlas. The wolf chooses how far it can safely walk toward them.
  struct Guide {
    Vec2 corner{},next{};
    bool active=false;
  };
  static constexpr float lead=5.f;
  // Presentation and path following are rebuilt on arrival and load.
  struct Companion {
    struct Print {Vec2 position{};float yaw=0,life=0;};
    std::array<Print,8> tracks{};
    unsigned cursor=0;
    float travelled=0;
    Vec2 position{};
    float yaw=0,speed=0,stride=0,travel=0;
    unsigned scent=0;
    bool visible=false,pointing=false;
    bool guiding=false,waiting=false;
    Vec2 lookTo{};
  } wolf;
};
}
