#pragma once
#include "game/WorldMap.h"
#include <algorithm>
#include <cmath>

namespace rpg {
// One engraving follows the character across weapon changes. Only the choice
// is permanent. All other data is local to the current combat session.
enum class Rune { None, Ember, Storm, Bastion };
struct Inscription { Rune from=Rune::None,to=Rune::None; };
struct RuneState {
  enum class Flash { None, Ember, Storm, Raised, Caught, Return };
  static constexpr float window=6.f, stride=2.5f, lifetime=.72f;
  static bool Valid(Rune r){return r>=Rune::None && r<=Rune::Bastion;}
  static const char* Name(Rune r) {
    switch(r) {
      case Rune::Ember:return "Emberbrand";
      case Rune::Storm:return "Stormstep";
      case Rune::Bastion:return "Watch chime";
      default:return "No engraving";
    }
  }
  static int Power(Rune r,int rank,float heavy,float health) {
    if(rank<1 || rank>3)return 0;
    if(r==Rune::Ember)return int(std::round(heavy*(.35f+.15f*rank)));
    if(r==Rune::Storm)return int(std::round(heavy*(.2f+.10f*rank)));
    if(r==Rune::Bastion)return int(std::ceil(health*(6+4*rank)/100.f));
    return 0;
  }
  Rune kind=Rune::None;
  int charges=0,previous=-1;
  EntityId foe=0;
  Vec2 start{},source{},impact{};
  float left=0,ward=0,retort=0,glow=0;
  Flash flash=Flash::None;
  bool practice=false;
  // Totals count damage that actually reached an actor, excluding overkill.
  int bursts=0;
  float dealt=0,blocked=0;
  float Distance(Vec2 p)const{return std::hypot(p.x-start.x,p.z-start.z);}
  bool Moved(Vec2 p,EntityId id)const{return (id && id!=foe) || Distance(p)>=stride;}
  void ClearChain();
  void Reset();
  void Advance(float dt);
  float Hit(int ability,EntityId target,Vec2 player,Vec2 position,bool dummy,int power);
  float Catch(float incoming,Vec2 player);
private:
  void Light(Flash mode,Vec2 from,Vec2 to);
};
}
