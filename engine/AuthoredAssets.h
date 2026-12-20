#pragma once
#include "engine/Geometry.h"
#include "engine/FrontierMotion.h"
#include "engine/BeastClips.h"
#include "engine/Skinning.h"
#include <array>
#include <string_view>
namespace authored {
enum class Asset : unsigned { Guardian, Mage, Orc, Revenant, Skeleton, Wolf, Boar, Oak, Pine, DeadTree, Cottage, Inn, Tower,
 Barrel, Crate, Chest, Handcart, Well, Bench, Lantern, Brazier, Anvil, LogPile, SackStack, Signpost, Fence, TrainingDummy,
 Fern, Shrub, Stump, Gravestone, SupplyStall, Storehouse, TrainingHall, Count };
inline constexpr unsigned assetCount=unsigned(Asset::Count),lodCount=3,meshCount=assetCount*lodCount;
inline constexpr unsigned firstMesh=unsigned(visual::Mesh::Count),totalMeshes=firstMesh+meshCount;
inline constexpr std::size_t archiveBudget=80*1024*1024;
struct Bounds { DirectX::XMFLOAT3 minimum,maximum; };
struct Mesh { visual::Geometry geometry; Bounds bounds; };
using Library=std::array<Mesh,meshCount>;
Library Decode(std::string_view bytes);
const Library& Collection();
// Runtime metadata does not retain decoded vertices after GPU upload.
struct MeshInfo {Bounds bounds;std::uint32_t vertices=0,indices=0;std::size_t offset=0,bytes=0;};
using Catalog=std::array<MeshInfo,meshCount>;
Catalog Inspect(std::string_view bytes);
const Catalog& Metadata();
Mesh DecodeMesh(Asset asset,unsigned lod=0);
std::string_view EmbeddedBytes();
const char* Name(Asset asset);
constexpr unsigned Slot(Asset asset,unsigned lod=0) {return firstMesh+unsigned(asset)*lodCount+lod;}
unsigned SelectLod(float projectedHeight);
constexpr bool Animated(unsigned mesh) {return mesh>=firstMesh && mesh<Slot(Asset::Oak);}
visual::SkinInfluence Influence(Asset asset,DirectX::XMFLOAT3 position);
// Additive presentation channels, in radians/metres, independent of game rules.
struct Gesture {
 float pitch=0,yaw=0,roll=0,hip=0;
 float leftLift=0,rightLift=0,leftOpen=0,rightOpen=0;
 float collapse=0;
 float jaw=0; // Wolf bite opening; overlays its existing authored head/jaw rig.
 float supportPitch=0,supportRoll=0,supportLift=0; // Terrain support, root space.
 float headPitch=0,headYaw=0,ears=0,tail=0; // Species idle/attention overlays.
 struct Paw { DirectX::XMFLOAT3 target{}; float weight=0; };
 std::array<Paw,4> paws{}; // Model space after root support; FL, FR, HL, HR.
 DirectX::XMFLOAT3 braceTarget{}; // Shield boss in the attacker's local space.
 float braceWeight=0;
 frontier::Performance frontier{};
 bestiary::Performance beast{};
};
// gait is a cycle phase in radians, not a precomputed sine displacement.
visual::BodyPalette Pose(Asset asset,float time,float gait=0,float attack=0,float travel=0,Gesture gesture={});
}
