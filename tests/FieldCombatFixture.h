#pragma once
#include "game/Game.h"
#include <stdexcept>
#include <string>

// This encounter belongs to the offline camera and integration tests only.
// The player walks across the same sloped field as the sole regression.
// No player profile is read or written. After setup the actors, timing,
// contacts and damage all run through normal game commands.
namespace fieldtest {
inline void Start(Game& game,rpg::ClassId id,bool female,bool downhill=false) {
  rpg::Simulation create;
  rpg::Appearance look;
  look.sex=female?rpg::Sex::Female:rpg::Sex::Male;
  look.hairstyle=female?2:1;
  if(!create.CreateCharacter(id,"Valen",look))throw std::runtime_error("Field character");
  auto save=create.Save();
  const auto pos=save.find('\n',save.find("PROFILE "))+1;
  save.replace(pos,save.find(' ',save.find(' ',pos)+1)-pos,"-38.5 24.7");
  if(!game.RestoreSnapshot(save))throw std::runtime_error("Field start");
  // Move only the offline fixture's existing actors. Set the first one
  // on the grade and leave a second selectable actor in the other direction.
  const auto& camp=game.State();
  if(id==rpg::ClassId::Warrior) {
    auto& inventory=const_cast<rpg::Inventory&>(camp.Items());
    if(!inventory.Add(rpg::Item::Shield) || !inventory.Equip(rpg::Item::Shield))
      throw std::runtime_error("Field shield");
  }
  const auto start=camp.Player();
  const float axis=downhill?1.f:-1.f;
  for(unsigned i=0;i<2;++i) {
    auto& enemy=const_cast<rpg::Enemy&>(camp.Enemies()[i]);
    const float gap=id==rpg::ClassId::Warrior?1.58f:4.20f;
    enemy.kind=rpg::EnemyKind::Raider;
    enemy.position=enemy.home={start.x+axis*(i?1.7f:gap),start.z+(i?7.f:0.f)};
    enemy.state=rpg::EnemyState::Idle;
    enemy.health=enemy.MaxHealth();
    enemy.attackCooldown=8;
    enemy.rooted=8;
    enemy.facing=-axis*1.57079633f;
  }
  for(int i=0;i<48;++i) {
    rpg::Command face;face.steerFacing=true;face.facingYaw=axis*1.57079633f;
    if(!i)face.selectActor=100;
    game.ExecuteCommand(face,1.f/120);
  }
  if(!game.State().TargetActor() || game.State().TargetActor()->id!=100)
    throw std::runtime_error("Field target");
}
enum class Exchange { Frontal, Miss, Behind, Late, Interrupted, Lost, Redirect, Lethal };
inline void Challenge(Game& game,bool female,Exchange how=Exchange::Frontal) {
  Start(game,rpg::ClassId::Warrior,female,true);
  auto& enemy=const_cast<rpg::Enemy&>(game.State().Enemies()[0]);
  enemy.kind=rpg::EnemyKind::Captain;
  enemy.health=enemy.MaxHealth();
  enemy.state=rpg::EnemyState::Pursuing;
  enemy.windup=how==Exchange::Late?1.15f:.58f;
  if(how==Exchange::Miss)enemy.facing=DirectX::XM_PIDIV2;
  if(how==Exchange::Behind) {
    enemy.position.x=game.State().Player().x-1.58f;
    enemy.home=enemy.position;
    enemy.facing=DirectX::XM_PIDIV2;
  }
  if(how==Exchange::Interrupted)enemy.stunned=1.5f;
  if(how==Exchange::Redirect) {
    auto& second=const_cast<rpg::Enemy&>(game.State().Enemies()[1]);
    second.home=second.position={game.State().Player().x+1.f,game.State().Player().z+1.5f};
    second.health=second.MaxHealth();
  }
  if(how==Exchange::Lethal)enemy.health=1;
}
// The two real player inputs are the defensive skill and an optional
// follow-up. The defender cannot schedule an impact or grant an opportunity.
inline rpg::Command DuelInput(int tick,int hz,Exchange how=Exchange::Frontal,int ability=0) {
  rpg::Command c;
  if(tick<hz*9/10) {c.steerFacing=true;c.facingYaw=DirectX::XM_PIDIV2;}
  if(tick==hz/5)c.ability=3;
  if(tick==hz/3)c.selectActor=101;
  if(tick==hz*4/5 && how!=Exchange::Redirect)c.selectActor=100;
  if(tick==hz && (how==Exchange::Frontal || how==Exchange::Lost ||
      how==Exchange::Redirect || how==Exchange::Lethal))c.ability=ability;
  return c;
}
}
