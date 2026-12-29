#pragma once
#include "game/WorldMap.h"
#include "game/ClassEquipment.h"
#include "game/Appearance.h"
#include "game/CharacterFace.h"
#include <DirectXMath.h>
#include <cstdint>
#include "game/Animation.h"
#include "game/CharacterPose.h"
class Renderer;
struct CharacterOutfit {
  bool armor=false,rewardWeapon=false,weapon=true,tunic=true,trousers=true,boots=true;
  bool helm=false,shield=false;
  bool shoulders=false,gloves=false,belt=true,cloak=false;
  rpg::ClassId classId=rpg::ClassId::Warrior;
  rpg::Appearance appearance;
  HumanFace face=HumanFace::Player;
  visual::BodyModel model=visual::BodyModel::Male;
  // Item identity is local to the presentation snapshot. The preview and
  // the live actor can wear different gear without touching the inventory.
  struct Pieces {
    rpg::Item weapon=rpg::Item::None,chest=rpg::Item::None,waist=rpg::Item::None,
              shoulders=rpg::Item::None,offhand=rpg::Item::None,back=rpg::Item::None;
  } pieces{};
  visual::Mesh workwear=visual::Mesh::Count;
  static CharacterOutfit Resident(unsigned index);
  static CharacterOutfit Trainer();
  static CharacterOutfit From(const rpg::Inventory& inventory,rpg::ClassId id=rpg::ClassId::Warrior,rpg::Appearance look={});
};
void DrawCharacter(Renderer& renderer,rpg::Vec2 position,float base,float yaw,DirectX::XMFLOAT4 color,
  float swing,float gait,CharacterOutfit outfit = {},animation::Sample dynamics = {},std::uint64_t actor=0);

// Value-owned solved presentation. No animation controller or renderer lifetime.
struct PreparedCharacter {
  CharacterPose pose;
  animation::Sample dynamics;
  bool showHeldItems=true;
};
PreparedCharacter PrepareCharacter(float swing,float gait,CharacterOutfit outfit,animation::Sample dynamics);
void DrawPreparedCharacter(Renderer&,rpg::Vec2 position,float base,float yaw,DirectX::XMFLOAT4 color,
  CharacterOutfit outfit,const PreparedCharacter&,std::uint64_t actor=0);
