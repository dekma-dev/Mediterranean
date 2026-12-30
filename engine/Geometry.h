#pragma once
#include <DirectXMath.h>
#include "engine/CharacterModel.h"
#include <array>
#include <algorithm>
#include <cstdint>
#include <vector>

namespace visual {
enum class ShadowMode { Cast, None };
inline constexpr unsigned materialSize=128,shadowSize=1024,shadowLayers=2;
enum class Mesh : unsigned { Box, Roof, Sphere, Rock, Trunk, Foliage, Torso, Limb, Blade, Crystal, Terrain, Cliff, Head, Boot, Hair, Grass, Barrel,Arch,Canopy,Masonry,Cloak,Body,BodyMedium,BodyFar,Feature,Palm,Finger,HeadMedium,HeadFar,HairLow,BootLow,SphereLow,TorsoLow,LimbLow,Hand,HandMirrored,HandMedium,HandMirroredMedium,HandFar,HandMirroredFar,CoatPanel,Helm,HelmLow,Pauldron,PauldronLow,GuardCuirass,GuardCuirassLow,GuardPlate,GuardPlateLow,GuardCloak,WeaponMace,WeaponHandbow,WeaponScepter,WeaponGroveStaff,WeaponAstralStaff,WeaponAshStaff,WeaponFocus,WeaponBaton,WeaponPistol,WeaponCleaver,Ridge,GuardShoulderLeft,GuardShoulderLeftLow,GuardShoulderRight,GuardShoulderRightLow,GuardFauld,GuardFauldLow,OldWarriorChest,OldWarriorChestLow,OldWarriorVeteranChest,OldWarriorVeteranChestLow,OldWarriorShoulder,OldWarriorShoulderLow,OldWarriorHelm,OldWarriorHelmLow,OldWarriorShield,OldWarriorShieldLow,OldWarriorSword,OldWarriorSwordLow,OldWarriorVeteranSword,OldWarriorVeteranSwordLow,OldScoutChest,OldScoutChestLow,OldScoutVeteranChest,OldScoutVeteranChestLow,OldScoutShoulder,OldScoutShoulderLow,OldScoutHood,OldScoutHoodLow,OldScoutShield,OldScoutShieldLow,OldScoutBow,OldScoutBowLow,OldScoutVeteranBow,OldScoutVeteranBowLow,OldMageChest,OldMageChestLow,OldMageVeteranChest,OldMageVeteranChestLow,OldMageShoulder,OldMageShoulderLow,OldMageHood,OldMageHoodLow,OldMageShield,OldMageShieldLow,OldMageStaff,OldMageStaffLow,OldMageVeteranStaff,OldMageVeteranStaffLow,OldWarriorSkirt,OldWarriorSkirtLow,OldScoutSkirt,OldScoutSkirtLow,OldMageSkirt,OldMageSkirtLow,OldWarriorBelt,OldWarriorBeltLow,OldScoutBelt,OldScoutBeltLow,OldMageBelt,OldMageBeltLow,OldWarriorBracer,OldWarriorBracerLow,OldWarriorGreave,OldWarriorGreaveLow,OldWarriorKnee,OldWarriorKneeLow,OldWarriorThigh,OldWarriorThighLow,OldScoutBracer,OldScoutBracerLow,OldMageCuff,OldMageCuffLow,PlayerBoot,PlayerBootLow,FaceBroadHead,FaceBroadHeadMedium,FaceBroadHeadFar,FaceBroadHair,FaceBroadHairLow,FaceLeanHead,FaceLeanHeadMedium,FaceLeanHeadFar,FaceLeanHair,FaceLeanHairLow,FaceYoungHead,FaceYoungHeadMedium,FaceYoungHeadFar,FaceYoungHair,FaceYoungHairLow,FaceMatureHead,FaceMatureHeadMedium,FaceMatureHeadFar,FaceMatureHair,FaceMatureHairLow,FaceElderHead,FaceElderHeadMedium,FaceElderHeadFar,FaceElderHair,FaceElderHairLow,FemaleBody,FemaleBodyMedium,FemaleBodyFar,FemaleHead,FemaleHeadMedium,FemaleHeadFar,FemaleHair,FemaleHairLow,FemaleWarriorChest,FemaleWarriorChestLow,FemaleWarriorVeteranChest,FemaleWarriorVeteranChestLow,FemaleScoutChest,FemaleScoutChestLow,FemaleScoutVeteranChest,FemaleScoutVeteranChestLow,FemaleMageChest,FemaleMageChestLow,FemaleMageVeteranChest,FemaleMageVeteranChestLow,FemaleWarriorSkirt,FemaleWarriorSkirtLow,FemaleScoutSkirt,FemaleScoutSkirtLow,FemaleMageSkirt,FemaleMageSkirtLow,FemaleWarriorBelt,FemaleWarriorBeltLow,FemaleScoutBelt,FemaleScoutBeltLow,FemaleMageBelt,FemaleMageBeltLow,FootLeft,FootRight,FootLeftLow,FootRightLow,BootMaleLeft,BootMaleLeftLow,BootMaleRight,BootMaleRightLow,BootFemaleLeft,BootFemaleLeftLow,BootFemaleRight,BootFemaleRightLow,Eye,EyeLow,CreatorHair0,CreatorHair1,CreatorHair2,CreatorHair3,CreatorHair4,CreatorHair5,CreatorHair6,CreatorHair7,CreatorHair8,CreatorHair9,CreatorHair10,CreatorHair11,CreatorHair12,CreatorHair13,CreatorHair14,CreatorHair15,CreatorBrows0,CreatorBrows1,CreatorBrows2,CreatorBrows3,
  PortraitHair0,PortraitHair1,PortraitHair2,PortraitHair3,PortraitHair4,PortraitHair5,PortraitHair6,PortraitHair7,Brow0,Brow1,Brow2,Brow3,Brow4,Brow5,Brow6,Brow7,Brow8,Brow9,Brow10,Brow11,Beard0,Beard1,Beard2,Beard3,Beard4,Beard5,Moustache0,Moustache1,Moustache2,Moustache3,StandingCollar,TradingPlatform,WatchBell,
  Rerebrace,RerebraceLow,Couter,CouterLow,Instep,InstepLow,SabatonLame,SabatonLameLow,ToeCap,ToeCapLow,
  Poleyn,PoleynLow,KneeLame,KneeLameLow,TassetMount,TassetMountLow,TassetUpper,TassetUpperLow,
  TassetLower,TassetLowerLow,ArmingSword,ArmingSwordLow,VigilSword,VigilSwordLow,
  LinedBracer,LinedBracerLow,
  PauldronCrown,PauldronCrownLow,PauldronSpaulder,PauldronSpaulderLow,
  PauldronLame,PauldronLameLow,PauldronSkirt,PauldronSkirtLow,
  HeelCounter,HeelCounterLow,AnkleCuff,AnkleCuffLow,GreaveBack,GreaveBackLow,
  Gauntlet,GauntletLow,WristLame,WristLameLow,
  MantleClasp,MantleClaspLow,MantleClaspSlim,MantleClaspSlimLow,
  ElbowLame,ElbowLameLow,
  // Campaign equipment, paired near/distant records in campaign.kit.
  SaltBlade,SaltBladeLow,EmberBlade,EmberBladeLow,ReefBlade,ReefBladeLow,
  BeaconBlade,BeaconBladeLow,SaltBow,SaltBowLow,EmberBow,EmberBowLow,
  ReefBow,ReefBowLow,BeaconBow,BeaconBowLow,SaltStaff,SaltStaffLow,
  EmberStaff,EmberStaffLow,ReefStaff,ReefStaffLow,BeaconStaff,BeaconStaffLow,
  SaltScepter,SaltScepterLow,EmberScepter,EmberScepterLow,ReefScepter,ReefScepterLow,
  BeaconScepter,BeaconScepterLow,DawnCenser,DawnCenserLow,DawnReliquary,DawnReliquaryLow,
  ReefShield,ReefShieldLow,EmberCoat,EmberCoatLow,EmberCoatLight,EmberCoatLightLow,
  EmberCoatSlim,EmberCoatSlimLow,TideCuirass,TideCuirassLow,TideCuirassLight,TideCuirassLightLow,
  TideCuirassSlim,TideCuirassSlimLow,FangMantle,FangMantleLow,FangMantleLight,FangMantleLightLow,
  FangMantleSlim,FangMantleSlimLow,CourierSash,CourierSashLow,CourierSashSlim,CourierSashSlimLow,
  WayfarerClasp,WayfarerClaspLow,WayfarerClaspSlim,WayfarerClaspSlimLow,StewardApron,StewardApronLow,
  KeeperStole,KeeperStoleLow,SurveyorCase,SurveyorCaseLow,HerbalistSatchel,HerbalistSatchelLow,
  SawyerHarness,SawyerHarnessLow,QuarryApron,QuarryApronLow,HunterHarness,HunterHarnessLow,
  ArchivistLedger,ArchivistLedgerLow,MarshalBaldric,MarshalBaldricLow,
  CaptainGorget,CaptainGorgetLow,WardenTabard,WardenTabardLow,KeeperStoleLight,KeeperStoleLightLow,
  WardenMace,GuildSleeve,GuildSleeveLow,RoadCowl,RoadCowlLow,PilgrimPin,PilgrimPinLow,
  GothicTippet,GothicTippetLow,PorterGuard,PorterGuardLow,
  Count };
inline bool IsCampaignMesh(Mesh mesh){return mesh>=Mesh::SaltBlade && mesh<=Mesh::KeeperStoleLightLow;}
inline bool IsCampaignClothing(Mesh mesh){return mesh>=Mesh::EmberCoat && mesh<=Mesh::KeeperStoleLightLow;}
inline constexpr unsigned campaignParts=(unsigned(Mesh::KeeperStoleLightLow)-unsigned(Mesh::SaltBlade)+1)/2;
// Fine fittings use ten local units per metre to preserve the narrow bevels.
inline constexpr float swordUnit=.10f;
inline constexpr unsigned faceVariantCount=5;
inline bool IsSkinnedBoot(Mesh mesh) {return mesh>=Mesh::BootMaleLeft && mesh<=Mesh::BootFemaleRightLow;}
inline unsigned BootSide(Mesh mesh) {return ((unsigned(mesh)-unsigned(Mesh::BootMaleLeft))/2)%2;}

inline bool IsAnatomicalFoot(Mesh mesh) {return mesh>=Mesh::FootLeft && mesh<=Mesh::FootRightLow;}
inline bool IsFaceVariant(Mesh mesh) {return mesh>=Mesh::FaceBroadHead && mesh<=Mesh::FaceElderHairLow;}
static_assert(unsigned(Mesh::FaceElderHairLow)-unsigned(Mesh::FaceBroadHead)+1==faceVariantCount*5);
inline bool IsClassArt(Mesh mesh) {return mesh>=Mesh::OldWarriorChest && mesh<=Mesh::OldMageCuffLow;}
inline bool IsFittedArmor(Mesh mesh) {
 return (mesh>=Mesh::PauldronCrown && mesh<=Mesh::PauldronSkirtLow) ||
        mesh==Mesh::LinedBracer || mesh==Mesh::LinedBracerLow;
}
inline bool IsFemaleBodyMesh(Mesh mesh) {return mesh>=Mesh::FemaleBody && mesh<=Mesh::FemaleBodyFar;}
inline bool IsBodyMesh(Mesh mesh) {return (mesh>=Mesh::Body && mesh<=Mesh::BodyFar) || IsFemaleBodyMesh(mesh);}
inline unsigned BodyMeshLevel(Mesh mesh) {return unsigned(mesh)-unsigned(IsFemaleBodyMesh(mesh)?Mesh::FemaleBody:Mesh::Body);}
inline BodyModel MeshBodyModel(Mesh mesh) {return IsFemaleBodyMesh(mesh)?BodyModel::Female:BodyModel::Male;}
inline bool IsFemaleGarmentMesh(Mesh mesh) {return mesh>=Mesh::FemaleWarriorChest && mesh<=Mesh::FemaleMageBeltLow;}
inline bool IsFemaleHeadMesh(Mesh mesh) {return mesh>=Mesh::FemaleHead && mesh<=Mesh::FemaleHeadFar;}
inline bool IsFemaleHairMesh(Mesh mesh) {return mesh==Mesh::FemaleHair || mesh==Mesh::FemaleHairLow;}
inline bool IsGarmentMesh(Mesh mesh) {
 return IsCampaignClothing(mesh) || IsFemaleGarmentMesh(mesh) || (mesh>=Mesh::OldWarriorSkirt && mesh<=Mesh::OldMageBeltLow) ||
   (mesh>=Mesh::OldWarriorChest && mesh<=Mesh::OldWarriorVeteranChestLow) ||
   (mesh>=Mesh::OldScoutChest && mesh<=Mesh::OldScoutVeteranChestLow) ||
   (mesh>=Mesh::OldMageChest && mesh<=Mesh::OldMageVeteranChestLow);
}
inline bool IsHandMesh(Mesh mesh) { return mesh>=Mesh::Hand && mesh<=Mesh::HandMirroredFar; }
inline bool IsHeadMesh(Mesh mesh) { return IsFemaleHeadMesh(mesh) || mesh==Mesh::Head || mesh==Mesh::HeadMedium || mesh==Mesh::HeadFar ||
  (IsFaceVariant(mesh) && (unsigned(mesh)-unsigned(Mesh::FaceBroadHead))%5<3); }
inline bool IsCreatorHair(Mesh mesh){return mesh>=Mesh::CreatorHair0 && mesh<=Mesh::Moustache3;}
inline bool IsHairMesh(Mesh mesh) {return IsCreatorHair(mesh) || IsFemaleHairMesh(mesh) || mesh==Mesh::Hair || mesh==Mesh::HairLow ||
  (IsFaceVariant(mesh) && (unsigned(mesh)-unsigned(Mesh::FaceBroadHead))%5>=3);}
inline Mesh AttachmentMesh(Mesh mesh,unsigned level) {
  if(!level) return mesh;
  if(IsCampaignMesh(mesh))return Mesh(unsigned(Mesh::SaltBlade)+(unsigned(mesh)-unsigned(Mesh::SaltBlade))/2*2+1);
  if(IsCreatorHair(mesh))return Mesh(unsigned(Mesh::CreatorHair0)+(unsigned(mesh)-unsigned(Mesh::CreatorHair0))/2*2+1);
  if(IsFaceVariant(mesh)) {
    const unsigned index=unsigned(mesh)-unsigned(Mesh::FaceBroadHead),part=index%5;
    return Mesh(unsigned(Mesh::FaceBroadHead)+index/5*5+(part<3?std::min(2u,part+level):4u));
  }
  if(IsSkinnedBoot(mesh))return Mesh(unsigned(Mesh::BootMaleLeft)+(unsigned(mesh)-unsigned(Mesh::BootMaleLeft))/2*2+1);
  if(IsFemaleHeadMesh(mesh))return Mesh(unsigned(Mesh::FemaleHead)+std::min(2u,unsigned(mesh)-unsigned(Mesh::FemaleHead)+level));
  if(IsFemaleHairMesh(mesh))return Mesh::FemaleHairLow;
  if(IsFemaleGarmentMesh(mesh))return Mesh(unsigned(Mesh::FemaleWarriorChest)+(unsigned(mesh)-unsigned(Mesh::FemaleWarriorChest))/2*2+1);
  if(IsClassArt(mesh))return Mesh(unsigned(Mesh::OldWarriorChest)+(unsigned(mesh)-unsigned(Mesh::OldWarriorChest))/2*2+1);
  switch(mesh) {
    case Mesh::Head: return level==1?Mesh::HeadMedium:Mesh::HeadFar;
    case Mesh::Hair: return Mesh::HairLow;
    case Mesh::Helm: return Mesh::HelmLow;
    case Mesh::Pauldron: return Mesh::PauldronLow;
    case Mesh::GuardCuirass: return Mesh::GuardCuirassLow;
    case Mesh::GuardPlate: return Mesh::GuardPlateLow;
    case Mesh::GuardShoulderLeft: return Mesh::GuardShoulderLeftLow;
    case Mesh::Rerebrace: return Mesh::RerebraceLow;
    case Mesh::GuildSleeve: return Mesh::GuildSleeveLow;
    case Mesh::RoadCowl: return Mesh::RoadCowlLow;
    case Mesh::PilgrimPin: return Mesh::PilgrimPinLow;
    case Mesh::GothicTippet: return Mesh::GothicTippetLow;
    case Mesh::PorterGuard: return Mesh::PorterGuardLow;
    case Mesh::Couter: return Mesh::CouterLow;
    case Mesh::ElbowLame: return Mesh::ElbowLameLow;
    case Mesh::Instep: return Mesh::InstepLow;
    case Mesh::HeelCounter: return Mesh::HeelCounterLow;
    case Mesh::AnkleCuff: return Mesh::AnkleCuffLow;
    case Mesh::GreaveBack: return Mesh::GreaveBackLow;
    case Mesh::Gauntlet: return Mesh::GauntletLow;
    case Mesh::WristLame: return Mesh::WristLameLow;
    case Mesh::MantleClasp: return Mesh::MantleClaspLow;
    case Mesh::MantleClaspSlim: return Mesh::MantleClaspSlimLow;
    case Mesh::SabatonLame: return Mesh::SabatonLameLow;
    case Mesh::ToeCap: return Mesh::ToeCapLow;
    case Mesh::Poleyn: return Mesh::PoleynLow;
    case Mesh::KneeLame: return Mesh::KneeLameLow;
    case Mesh::TassetMount: return Mesh::TassetMountLow;
    case Mesh::TassetUpper: return Mesh::TassetUpperLow;
    case Mesh::TassetLower: return Mesh::TassetLowerLow;
    case Mesh::ArmingSword: return Mesh::ArmingSwordLow;
    case Mesh::VigilSword: return Mesh::VigilSwordLow;
    case Mesh::LinedBracer: return Mesh::LinedBracerLow;
    case Mesh::PauldronCrown: return Mesh::PauldronCrownLow;
    case Mesh::PauldronSpaulder: return Mesh::PauldronSpaulderLow;
    case Mesh::PauldronLame: return Mesh::PauldronLameLow;
    case Mesh::PauldronSkirt: return Mesh::PauldronSkirtLow;
    case Mesh::GuardShoulderRight: return Mesh::GuardShoulderRightLow;
    case Mesh::GuardFauld: return Mesh::GuardFauldLow;
    case Mesh::Boot: return Mesh::BootLow;
    case Mesh::PlayerBoot: return Mesh::PlayerBootLow;
    case Mesh::FootLeft: return Mesh::FootLeftLow;
    case Mesh::FootRight: return Mesh::FootRightLow;
    case Mesh::Eye: return Mesh::EyeLow;
    case Mesh::Sphere: return Mesh::SphereLow;
    case Mesh::Torso: return Mesh::TorsoLow;
    case Mesh::Limb: return Mesh::LimbLow;
    case Mesh::Hand: case Mesh::HandMirrored: return Mesh(unsigned(mesh)+std::min(level,2u)*2);
    default: return mesh;
  }
}
enum class Material : unsigned { Plain, Ground, Stone, Wood, Plaster, Roof, Cloth, Metal, Leaves, Skin, Glow, Leather, Hair, WornMetal, WornLeather, WornCloth, Bark, Fur, ForgedSteel, SaddleLeather, ArmingCloth, RivetedMail, Count };
struct Vertex {
  DirectX::XMFLOAT3 position, normal;
  DirectX::XMFLOAT4 color{1,1,1,1};
};
struct Geometry { std::vector<Vertex> vertices; std::vector<std::uint32_t> indices; };
Geometry BuildMesh(Mesh mesh);
class Frustum {
public:
  explicit Frustum(const DirectX::XMFLOAT4X4& viewProjection);
  bool VisibleSphere(const DirectX::XMFLOAT3& center,float radius) const;
  bool VisibleBox(const DirectX::XMFLOAT3& center,const DirectX::XMFLOAT3& half,
                  const DirectX::XMFLOAT4X4& world) const;
  bool IntersectsSweep(const DirectX::XMFLOAT3& center,float radius,const DirectX::XMFLOAT3& direction) const;
private:
  std::array<DirectX::XMFLOAT4,6> planes_;
  std::array<float,6> lengths_;
};
bool VisibleSphere(const DirectX::XMFLOAT3& center,float radius,const DirectX::XMFLOAT4X4& viewProjection);
// 128-square packed layers: R albedo value, GB signed height slopes (128=zero,
// 32 codes per slope unit), A roughness. Opaque output; mips average the slopes.
std::vector<std::uint8_t> BuildMaterialLayer(Material material,unsigned size);
}
