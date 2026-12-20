#pragma once
#include "game/Simulation.h"
#include <cmath>
#include <stdexcept>

namespace huntreview {
using namespace rpg;
inline constexpr ClassId roles[]{ClassId::Warrior,ClassId::Mage,ClassId::Scout,ClassId::Priest};
inline constexpr EntityId wolf=413,boar=414;
inline constexpr Vec2 ridge{-80.89f,38.65f};
inline std::string Start(ClassId school) {
  Simulation s;
  if(!s.CreateCharacter(school,"Raven"))return {};
  auto save=s.Save();
  const auto pos=save.find('\n',save.find("PROFILE "))+1;
  save.replace(pos,save.find(' ',save.find(' ',pos)+1)-pos,"-80.89 38.65");
  return save;
}
inline const Enemy& Animal(const Simulation& s,EntityId id) {
  for(const auto& e:s.Beasts())if(e.id==id)return e;
  throw std::runtime_error("Missing wilderness actor");
}
inline Command Input(const Simulation& s,int frame,int hz) {
  const float t=float(frame)/hz;
  const auto at=[&](float time){return frame==int(time*hz+.5f);};
  Command c;
  const auto move=[&](Vec2 p){
    const float x=p.x-s.Player().x,z=p.z-s.Player().z;
    const float d=std::hypot(x,z);
    if(d>.32f){c.movement={x/d,z/d};c.sprint=true;}
  };
  c.queueAttack=true;
  if(at(0))c.selectActor=wolf;
  if(s.Class()==ClassId::Warrior) {
    if(at(.58f))c.ability=0;
    if(at(.14f))c.ability=3;
    if(at(1.87f))c.ability=1;
  } else if(s.Class()==ClassId::Mage) {
    if(at(.31f))c.ability=1;
    if(at(.05f))c.ability=3;
    if(at(1.84f))c.ability=0;
  } else if(s.Class()==ClassId::Scout) {
    if(at(.03f))c.ability=5;
    if(at(.0f))c.ability=3;
    if(at(1.7f))c.ability=12;
  } else {
    if(at(.03f))c.ability=0;
    if(at(1.72f))c.ability=3;
    if(at(3.12f))c.ability=1;
  }
  if(at(3.88f)){c.selectActor=boar;c.ability=0;}
  if(t>=5.51f && t<8.9f)move(t<6.94f?Vec2{-72.3f,37.05f}:Vec2{-66.45f,35.5f});
  if(t>=8.9f && t<10.65f)move(t<9.36f?Vec2{-65.75f,37.1f}:Vec2{-60.90f,36.32f});
  if(t>=10.65f && t<15.f && !s.Care().Threatened() && s.Care().wait<=0 &&
      s.Health()<s.MaxHealth() && !s.Care().active)c.firstAid=true;
  if(t>=15.f && t<18.85f)move(t<17.15f?Vec2{-73,37.48f}:ridge);
  if(at(18.9f)){c.selectActor=wolf;c.ability=0;}
  if(at(19.72f))c.ability=s.Class()==ClassId::Priest?3:s.Class()==ClassId::Warrior?1:2;
  if(at(20.37f) && (s.Class()==ClassId::Scout || s.Class()==ClassId::Mage))c.ability=12;
  return c;
}
}
