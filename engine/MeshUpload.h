#pragma once
#include "engine/ClassArt.h"
#include "engine/FemaleArt.h"
#include "engine/HandSkinning.h"
#include "engine/PlayerBody.h"
#include <optional>
#include <utility>

namespace visual {
// One owner per pipeline build. Take each slot once, skinned slots first.
// Device recovery decodes fresh data from the embedded assets. The persistent
// read-only collections used by authoring tools aren't needed by the client.
class MeshUpload {
 std::optional<playerbody::Library> male_,female_;
 std::optional<decltype(BuildHands())> hands_;
 std::optional<femaleart::Library> garments_;
 std::optional<classart::CampaignLibrary> campaign_;
 std::optional<classart::Library> parts_;
 std::optional<classart::GarmentWeights> weights_;
public:
 BodyGeometry Take(Mesh kind) {
  if(IsBodyMesh(kind)) {
   const auto model=MeshBodyModel(kind);
   auto& bodies=model==BodyModel::Female?female_:male_;
   if(!bodies)bodies.emplace(playerbody::Load(model));
   return std::move((*bodies)[BodyMeshLevel(kind)]);
  }
  if(IsHandMesh(kind)) {
   if(!hands_)hands_.emplace(BuildHands());
   return std::move((*hands_)[unsigned(kind)-unsigned(Mesh::Hand)]);
  }
  if(IsFemaleGarmentMesh(kind)) {
   if(!garments_)garments_.emplace(femaleart::Load());
   const auto n=unsigned(kind)-unsigned(Mesh::FemaleWarriorChest);
   return std::move((*garments_)[n/2][n%2]);
  }
  BodyGeometry result;
  if(IsCampaignMesh(kind)) {
   if(!campaign_)campaign_.emplace(classart::LoadCampaign());
   const auto n=unsigned(kind)-unsigned(Mesh::SaltBlade);
   result.mesh=std::move((*campaign_)[n/2][n%2]);
   if(IsCampaignClothing(kind))result.influences=classart::FitCampaignGarment(kind,result.mesh);
  } else if(IsClassArt(kind) || IsFittedArmor(kind)) {
   if(!parts_) {
    parts_.emplace(classart::Load());
    weights_.emplace(classart::FitGarments(*parts_));
   }
   if(IsClassArt(kind)) {
    const auto n=unsigned(kind)-unsigned(Mesh::OldWarriorChest);
    const auto part=classart::Part(n/2);
    auto& source=(*parts_)[n/2][n%2];
    // Fitted shells below still need these two originals later in the pass.
    if(part==classart::Part::WarriorShoulder || part==classart::Part::WarriorBracer)
     result.mesh=source;
    else result.mesh=std::move(source);
    if(IsGarmentMesh(kind))result.influences=std::move((*weights_)[n/2][n%2]);
   } else result.mesh=BuildClassMesh(kind,*parts_);
  } else result.mesh=BuildMesh(kind);
  return result;
 }
};
}
