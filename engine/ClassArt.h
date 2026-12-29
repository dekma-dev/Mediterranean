#pragma once
#include "engine/Geometry.h"
#include "engine/Skinning.h"
#include <array>
#include <string_view>
namespace classart {
enum class Part:unsigned { WarriorChest,WarriorVeteranChest,WarriorShoulder,WarriorHelm,WarriorShield,WarriorSword,WarriorVeteranSword,
 ScoutChest,ScoutVeteranChest,ScoutShoulder,ScoutHood,ScoutShield,ScoutBow,ScoutVeteranBow,
 MageChest,MageVeteranChest,MageShoulder,MageHood,MageShield,MageStaff,MageVeteranStaff,
 WarriorSkirt,ScoutSkirt,MageSkirt,WarriorBelt,ScoutBelt,MageBelt,
 WarriorBracer,WarriorGreave,WarriorKnee,WarriorThigh,ScoutBracer,MageCuff,Count };
using Library=std::array<std::array<visual::Geometry,2>,unsigned(Part::Count)>;
// The v25 continuous warrior garments retain their sculpted fold geometry in
// the near LOD; the far LOD remains reduced. Bound the complete 33-part library.
inline constexpr std::size_t geometryByteBudget=40*1024*1024,weightByteBudget=12*1024*1024;
using GarmentWeights=std::array<std::array<std::vector<visual::SkinInfluence>,2>,unsigned(Part::Count)>;
Library Decode(std::string_view bytes);
using CampaignLibrary=std::array<std::array<visual::Geometry,2>,visual::campaignParts>;
CampaignLibrary DecodeCampaign(std::string_view bytes);
Library Load();
CampaignLibrary LoadCampaign();
GarmentWeights FitGarments(const Library& parts);
std::vector<visual::SkinInfluence> FitCampaignGarment(visual::Mesh mesh,const visual::Geometry& shape);
const visual::Geometry& CampaignMesh(visual::Mesh mesh);
const Library& Collection();
GarmentWeights DecodeGarmentWeights(std::string_view bytes,const Library& meshes);
std::string_view GarmentWeightBytes();
const std::vector<visual::SkinInfluence>& GarmentInfluences(visual::Mesh mesh);
visual::Mesh Mesh(Part part,unsigned lod=0);
}
namespace visual {
Geometry BuildClassMesh(Mesh mesh,const classart::Library& parts);
}
