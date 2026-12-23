#include "game/Simulation.h"

namespace rpg {
void RuneState::ClearChain() {
  charges=0;previous=-1;foe=0;start={};left=ward=retort=0;practice=false;
}
void RuneState::Reset() {
  const Rune equipped=kind;
  *this={};kind=equipped;
}
void RuneState::Advance(float dt) {
  if(glow>0) {
    glow=std::max(0.f,glow-dt);
    if(!glow)flash=Flash::None;
  }
  if(left>0 && (left-=dt)<=.00001f)ClearChain();
}
void RuneState::Light(Flash mode,Vec2 from,Vec2 to) {
  flash=mode;source=from;impact=to;glow=lifetime;
}

float RuneState::Hit(int ability,EntityId target,Vec2 player,Vec2 position,bool dummy,int power) {
  if(kind==Rune::None || !target || power<=0)return 0;
  if(practice!=dummy)ClearChain();
  practice=dummy;
  switch(kind) {
    case Rune::Ember:
      // A B A works. Repeating a spell neither advances nor renews its window.
      if(previous==ability)return 0;
      if(++charges<3){left=window;previous=ability;return 0;}
      Light(Flash::Ember,player,position);
      break;
    case Rune::Storm:
      if(!charges){charges=1;left=window;start=player;foe=target;return 0;}
      if(!Moved(player,target))return 0;
      Light(Flash::Storm,start,position);
      break;
    case Rune::Bastion:
      if(retort>0) {
        const float counter=retort;
        retort=0;++bursts;Light(Flash::Return,player,position);
        if(!ward)ClearChain();
        return counter;
      }
      if(!ward) {
        if(++charges==2) {
          // A dummy cannot be used to take a free shield into the field.
          if(!dummy)ward=float(power);
          Light(Flash::Raised,player,player);
          charges=0;
        }
        left=window;
      }
      return 0;
    default:return 0;
  }
  ++bursts;ClearChain();return float(power);
}

float RuneState::Catch(float incoming,Vec2 player) {
  if(ward<=0 || incoming<=0)return 0;
  const float caught=std::min(ward,incoming);
  ward-=caught;blocked+=caught;retort+=2*caught;
  Light(Flash::Caught,player,player);
  return caught;
}

void Simulation::Inscribe(Inscription request) {
  if(!RuneState::Valid(request.to) || request.from!=rune_.kind || request.to==request.from)return;
  const auto budget=ForgeResources();
  if(!CanEnterTrial() || !budget.safe || budget.earned<2)return;
  rune_={};rune_.kind=request.to;
  message_=request.to==Rune::None?"Engraving removed.":
    request.to==Rune::Ember?"Emberbrand attuned.":
    request.to==Rune::Storm?"Stormstep attuned.":
    "Bastion attuned.";
}
}
