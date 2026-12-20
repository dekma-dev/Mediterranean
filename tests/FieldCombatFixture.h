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
// Choose the original live combat profiles on the same hillside. Changes
// stop at setup. Pursuit, warning, release, recovery and HP come from Game.
struct Approach {rpg::EnemyKind kind;int rank;unsigned attack;float distance;};
inline constexpr Approach encounters[]={
 {rpg::EnemyKind::Raider,0,0,4.15f},{rpg::EnemyKind::Captain,0,0,3.85f},
 {rpg::EnemyKind::Reaver,2,0,4.05f},{rpg::EnemyKind::Wraith,3,0,4.1f},
 {rpg::EnemyKind::Captain,1,0,3.2f},{rpg::EnemyKind::Captain,4,1,2.9f},
 {rpg::EnemyKind::Captain,8,2,3.7f},{rpg::EnemyKind::Captain,13,0,3.3f}
};
inline void ApproachPlayer(Game& game,unsigned index) {
 const auto& take=encounters[index];
 Start(game,rpg::ClassId::Warrior,index%2!=0,true);
 auto& e=const_cast<rpg::Enemy&>(game.State().Enemies().front());
 e=rpg::Enemy{};e.id=100;e.kind=take.kind;e.rank=take.rank;e.health=e.MaxHealth();
 const auto player=game.State().Player();
 e.position=e.home={player.x+take.distance,player.z};
 e.state=rpg::EnemyState::Pursuing;e.facing=-DirectX::XM_PIDIV2;
 e.nextBossAttack=take.attack;e.attackCooldown=.30f;
 game.TakeSoundEvents();
}
enum class Defense { Hold, Guard, Dodge };
struct Hunt {bool wolf,elite;Defense defense;};
// Both species attack along the contour and across it. Give the controls to
// Game once the regular roster has been placed, with no injected outcomes.
inline constexpr Hunt hunts[]={
 {true,false,Defense::Hold},{true,true,Defense::Guard},
 {false,false,Defense::Hold},{false,true,Defense::Dodge},
 {true,true,Defense::Dodge},{false,false,Defense::Guard},
 {true,false,Defense::Guard},{false,true,Defense::Hold}
};
inline void StartHunt(Game& game,unsigned index,rpg::ClassId defender=rpg::ClassId::Warrior) {
 const auto& take=hunts[index];
 Start(game,defender,index%2!=0,true);
 const auto& camp=game.State();
 for(unsigned j=0;j<2;++j) {
   auto& other=const_cast<rpg::Enemy&>(camp.Enemies()[j]);
   other.home=other.position={camp.Player().x-9.f,camp.Player().z+6.f+j};
   other.rooted=10;other.windup=0;other.attackCooldown=10;
 }
 auto& foe=const_cast<rpg::Enemy&>(camp.Beasts().front());
 const auto id=foe.id;
 foe=rpg::Enemy{};foe.id=id;foe.elite=take.elite;
 foe.kind=take.wolf?rpg::EnemyKind::Wolf:rpg::EnemyKind::Boar;
 foe.health=foe.MaxHealth();foe.state=rpg::EnemyState::Pursuing;
 const float distance=take.wolf?4.25f:5.15f;
 const bool cross=index>=4;
 foe.position=foe.home={camp.Player().x+(cross?0:distance),camp.Player().z+(cross?distance:0)};
 foe.facing=cross?DirectX::XM_PI:-DirectX::XM_PIDIV2;
 foe.attackCooldown=.42f;
 game.TakeSoundEvents();
}
inline rpg::Command HuntInput(const Game& game,unsigned index,bool start) {
 const auto& foe=game.State().Beasts().front();
 const auto defense=hunts[index].defense;
 rpg::Command c;
 const bool cross=index>=4;
 c.steerFacing=true;c.facingYaw=cross?0.f:DirectX::XM_PIDIV2;
 if(start)c.selectActor=foe.id;
 if(foe.windup>0 && foe.windup<.53f) {
   if(defense==Defense::Guard)c.ability=3;
   if(defense==Defense::Dodge) {
     c.movement=cross?rpg::Vec2{-1,0}:rpg::Vec2{0,-1};c.sprint=true;
   }
 }
 return c;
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
