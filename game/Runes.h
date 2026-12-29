#pragma once
#include "game/WorldMap.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace rpg {
// One engraving follows the character across weapon changes. Only the choice
// is permanent. All other data is local to the current combat session.
enum class Rune { None, Ember, Storm, Bastion };
struct Inscription { Rune from=Rune::None,to=Rune::None; };
struct RuneAim {
  Vec2 centre{};
  std::array<Vec2,8> marks{};
  int targets=0;
  bool valid=false;
  void Add(Vec2 p) {
    if(targets<int(marks.size()))marks[targets]=p;
    ++targets;
  }
};
// A completed combat sequence banks a single invocation. An invocation
// owns its launch values and actual contacts independently of the next cast.
struct Invocation {
  static constexpr float bank=12.f,lock=8.f,reach=16.f,blast=3.6f,jump=6.f,halo=3.25f;
  static constexpr float fall=.68f,bolt=.24f,beat=1.25f,linger=.82f;
  static const char* Name(Rune r) {
    return r==Rune::Ember?"Skyfall":r==Rune::Storm?"Forked current":"Vigil";
  }
  static int Power(Rune r,float heavy) {
    return int(std::round(heavy*(r==Rune::Ember?1.15f:r==Rune::Storm?.32f:.24f)));
  }
  static int Mend(float health){return int(std::ceil(health*.04f));}
  struct Contact {Vec2 from{},to{}; EntityId actor=0; float age=0;};
  std::array<Contact,3> hits{};
  Vec2 centre{},origin{};
  EntityId target=0;
  int count=0,pending=0,power=0,mend=0;
  float stored=0,cooldown=0,next=0;
  bool Ready()const{return stored>0 && cooldown<=0;}
  bool Visible()const{return pending || (count && hits[count-1].age<linger);}
  void Advance(float step) {
    stored=std::max(0.f,stored-step);
    cooldown=std::max(0.f,cooldown-step);
    next=std::max(0.f,next-step);
    for(int i=0;i<count;++i)hits[i].age=std::min(linger,hits[i].age+step);
  }
};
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
  Invocation call;
  int uses=0,contacts=0;
  float invoked=0,restored=0;
  float Distance(Vec2 p)const{return std::hypot(p.x-start.x,p.z-start.z);}
  bool Moved(Vec2 p,EntityId id)const{return (id && id!=foe) || Distance(p)>=stride;}
  void ClearChain();
  void EndEncounter(){ClearChain();call={};glow=0;flash=Flash::None;}
  void Reset();
  void Advance(float dt);
  float Hit(int ability,EntityId target,Vec2 player,Vec2 position,bool dummy,int power);
  float Catch(float incoming,Vec2 player);
private:
  void Light(Flash mode,Vec2 from,Vec2 to);
};
}
