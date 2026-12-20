#pragma once
#include "game/Simulation.h"
#include <string>

// Only the approach and the defender's commands are staged. The wildlife
// roster, habitat positions, AI, cast choice, damage and gear stay live.
namespace packtest {
struct Shot {rpg::Vec2 position;float yaw;unsigned wolf,boar;bool hud;};
inline constexpr Shot shots[]={
  {{-80.89f,38.65f},-1.54f,413,414,true},
  {{-80.89f,38.65f},-1.54f,413,414,false},
  {{-85.91f,31.15f},-.25f,415,414,false},
  {{88.09f,102.71f},.68f,434,433,true},
  {{-83.2304f,31.0457f},-.23f,0,414,false}
};
inline std::string Start(unsigned scene,bool veteran=false) {
  using namespace rpg;
  Simulation create;
  if(veteran || scene==2 || scene==3) {
    // The existing veteran trade fixture has legitimately earned its gold.
    // Purchase first so that even the equipment in this capture can reload.
    if(!create.Load("MEDITERRANEAN 3\n3 -10 140 0 3 90\n5 1 1 0\n4\n0 0 0 0\n"
      "100 -4 7 0 0 1 3 0 0\n101 4 9 0 0 1 3 0 0\n102 0 12 0 0 1 3 0 0\n"))return {};
    Command shop;shop.purchase=2;create.Update(.01f,shop);
    const auto slot=create.Items().Find(Item::Shield);
    if(slot<0)return {};
    Command equip;equip.inventory={InventoryAction::Equip,slot,int(GearSlot::Offhand),Item::Shield};
    create.Update(.01f,equip);
    if(create.Items().Find(Item::Shield)>=0)return {};
  } else if(!create.CreateCharacter(ClassId::Warrior,"Valen"))return {};
  const auto p=shots[scene].position;
  auto save=create.Save();const auto at=save.find('\n',save.find("PROFILE "))+1;
  save.replace(at,save.find(' ',save.find(' ',at)+1)-at,std::to_string(p.x)+" "+std::to_string(p.z));
  return save;
}
inline rpg::Command Input(unsigned scene,int n,int hz) {
  const auto& shot=shots[scene];
  rpg::Command c;c.steerFacing=true;c.facingYaw=shot.yaw;
  if(n==0)c.selectActor=shot.boar;
  if(shot.wolf && n==hz)c.selectThreat=shot.wolf;
  if(scene==1 && n*30>=28*hz && n*30<48*hz){c.movement={1,0};c.sprint=true;}
  if((scene==2 || scene==3) && n==(34*hz+29)/30)c.ability=3;
  return c;
}
}
