#pragma once
#include "game/CharacterView.h"

namespace campaignGear {
inline visual::Mesh Weapon(const CharacterOutfit& outfit) {
  using M=visual::Mesh;using I=rpg::Item;using C=rpg::ClassId;
  if(!outfit.weapon || outfit.face!=HumanFace::Player)return M::Count;
  // Grip, length and arrow deformer belong to the class. The trophy
  // defines the forge pattern independently of quality or tempering.
  unsigned pattern;
  switch(outfit.pieces.weapon) {
    case I::Rustedge:pattern=0;break;
    case I::SignalWeapon:pattern=1;break;
    case I::ReefWeapon:pattern=2;break;
    case I::FirstLight:pattern=3;break;
    default:return outfit.classId==C::Priest?(outfit.rewardWeapon?M::DawnReliquary:M::DawnCenser):M::Count;
  }
  switch(outfit.classId) {
    case C::Warrior:return M(unsigned(M::SaltBlade)+2*pattern);
    case C::Scout:return M(unsigned(M::SaltBow)+2*pattern);
    case C::Mage:return M(unsigned(M::SaltStaff)+2*pattern);
    case C::Priest:return M(unsigned(M::SaltScepter)+2*pattern);
    default:return M::Count;
  }
}

// The collection guardian and mage are taller than the portrait rig.
// Seat the watch belt under the original medallion. The archivist's
// satchel follows the slope from the abdomen up to the sternum.
// Only their clothing is scaled. The authored actor keeps its own pose.
inline DirectX::XMMATRIX ResidentFit(visual::Mesh layer) {
  using namespace DirectX;
  if(layer==visual::Mesh::WardenTabard)
    return XMMatrixScaling(1.134f,1.425f,1.022f)*XMMatrixTranslation(0,-.266f,.014f);
  if(layer==visual::Mesh::ArchivistLedger)
    return XMMatrixScaling(1.17f,1.10f,1.07f)*XMMatrixTranslation(0,-1.09f,0)*
      XMMatrixRotationX(-.097f)*XMMatrixTranslation(0,1.195f,.024f);
  return XMMatrixIdentity();
}

inline std::array<visual::Mesh,3> Layers(const CharacterOutfit& outfit) {
  using M=visual::Mesh;using I=rpg::Item;
  std::array<M,3> layers{M::Count,M::Count,M::Count};
  if(outfit.face!=HumanFace::Player) {
    if(outfit.tunic)layers[0]=outfit.workwear;
    return layers;
  }
  const bool slim=outfit.model==visual::BodyModel::Female;
  const bool heavy=outfit.classId==rpg::ClassId::Warrior;
  const auto fit=[&](M part){return M(unsigned(part)+(slim?4:heavy?0:2));};
  if(outfit.tunic) {
    if(outfit.pieces.chest==I::SignalCoat)layers[0]=fit(M::EmberCoat);
    if(outfit.pieces.chest==I::HighTide)layers[0]=fit(M::TideCuirass);
  }
  if(outfit.shoulders && outfit.pieces.shoulders==I::TrackerMantle)layers[1]=fit(M::FangMantle);
  if(outfit.belt)layers[2]=outfit.pieces.waist==I::MessengerBelt?
    (slim?M::CourierSashSlim:M::CourierSash):(slim?M::WayfarerClaspSlim:M::WayfarerClasp);
  return layers;
}
}

