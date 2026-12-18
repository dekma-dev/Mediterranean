#include "game/LandmarkView.h"
#include "engine/Renderer.h"
#include <cmath>

namespace {
using DirectX::XMFLOAT3;
using DirectX::XMFLOAT4;
using M=visual::Mesh;
using S=visual::Material;
const XMFLOAT4 stone{.48f,.46f,.41f,1},wood{.29f,.19f,.105f,1},brass{.65f,.47f,.22f,1};
void Box(Renderer& r,XMFLOAT3 p,XMFLOAT3 size,XMFLOAT4 color,S material) {
  r.DrawMesh(M::Box,p,size,color,material);
}
// Keep the low ends of brackets against the existing wall. All projecting
// spars are overhead, so the approach and the doorway still share one path.
void GuildAwning(Renderer& r,const rpg::Obstacle& o) {
  if(o.role==rpg::BuildingRole::Homestead)return;
  const bool stores=o.role==rpg::BuildingRole::Storehouse;
  const bool training=o.role==rpg::BuildingRole::TrainingHall;
  const float x=o.center.x,z=o.center.z-o.halfZ-.14f;
  const float w=std::min(1.72f,o.halfX*.93f),h=std::max(3.21f,o.height*.93f);
  const float reach=stores?1.26f:1.04f;
  const XMFLOAT4 cloth=stores?XMFLOAT4{.57f,.20f,.105f,1}:training?
    XMFLOAT4{.27f,.37f,.23f,1}:XMFLOAT4{.19f,.32f,.45f,1};
  const XMFLOAT4 dark{.15f,.12f,.09f,1};
  const auto timber=[&](XMFLOAT3 a,XMFLOAT3 b,float size){
    r.DrawMeshBetween(M::Box,a,b,size,size,wood,S::Wood);
  };
  r.DrawMesh(M::Canopy,{x,h,z-reach*.5f},{2*w+.22f,1.52f,reach},cloth,S::Cloth,0,-.27f);
  for(float sign:{-1.f,1.f}) {
    const float u=x+sign*w;
    timber({u,h-.50f,z+.08f},{u,h+.23f,z+.08f},.116f);
    timber({u,h+.07f,z+.12f},{u,h-.135f,z-reach-.055f},.084f);
    timber({u,h-.43f,z+.05f},{u,h-.09f,z-reach*.72f},.072f);
    for(float level:{h-.42f,h+.01f})
      Box(r,{u,level,z+.004f},{.16f,.076f,.07f},dark,S::Metal);
    r.DrawMesh(M::SphereLow,{u,h-.117f,z-reach-.083f},{.116f,.116f,.116f},brass,S::Metal);
  }
  Box(r,{x,h-.116f,z-reach},{2*w+.20f,.048f,.047f},dark,S::Metal);
  Box(r,{x,h-.206f,z-reach-.041f},{2*w+.21f,.028f,.018f},brass,S::WornCloth);
}

// Braced cantilever on the western gable. The sheave, cheek plates and
// bindings are rigid. The suspended lantern is drawn by the live scene.
void WarehouseHoist(Renderer& r) {
  using namespace rpg::platform;
  const XMFLOAT4 steel{.17f,.145f,.108f,1},fibre{.43f,.31f,.17f,1};
  const auto beam=[&](XMFLOAT3 a,XMFLOAT3 b,float w,float h) {
    r.DrawMeshBetween(M::Box,a,b,w,h,wood,S::Wood);
  };
  const XMFLOAT3 axle{x,4.26f,z};
  const XMFLOAT3 root{-10,3.98f,1.60f};
  Box(r,{-10,3.89f,1.40f},{.225f,.94f,.26f},wood,S::Wood);
  beam(root,axle,.21f,.22f);
  beam({-10.68f,3.39f,1.54f},{x+.20f,4.12f,z+.33f},.13f,.13f);
  beam({-9.32f,3.39f,1.54f},{-10.81f,4.08f,.21f},.13f,.13f);
  for(float y:{3.57f,4.12f,4.26f})Box(r,{-10,y,1.36f},{.256f,.068f,.32f},steel,S::Metal);
  for(float side:{-1.f,1.f}) {
    const float u=x+side*.157f;
    Box(r,{u,axle.y,z},{.055f,.44f,.24f},steel,S::Metal);
    r.DrawMesh(M::SphereLow,{u+side*.045f,axle.y,z},{.116f,.116f,.116f},brass,S::Metal);
    r.DrawMeshBetween(M::Barrel,{x+.06f*side,axle.y,z},{x+.126f*side,axle.y,z},.37f,.37f,wood,S::Wood);
  }
  r.DrawMeshBetween(M::Barrel,{x-.062f,axle.y,z},{x+.062f,axle.y,z},.32f,.32f,fibre,S::WornCloth);
  r.DrawSegment({-10,4.34f,1.44f},{x,4.42f,z},.034f,.034f,fibre,S::WornCloth);
}

void Lantern(Renderer& r,float x,float y,float z) {
  r.DrawAuthoredAsset(authored::Asset::Lantern,{x,y-.27f,z},{1,1,1});
}
}

void DrawBuilding(Renderer& r,const rpg::Obstacle& o) {
  const bool wide=o.role==rpg::BuildingRole::WatchHall || o.role==rpg::BuildingRole::TrainingHall;
  const auto asset=o.role==rpg::BuildingRole::Storehouse?authored::Asset::Storehouse:
    o.role==rpg::BuildingRole::TrainingHall?authored::Asset::TrainingHall:
    wide?authored::Asset::Inn:authored::Asset::Cottage;
  const auto& bounds=authored::Metadata()[unsigned(asset)*authored::lodCount].bounds;
  const float width=std::min(o.halfX/(wide?1.4f:1.1f),(o.CameraHalfX()-.03f)/std::max(std::abs(bounds.minimum.x),std::abs(bounds.maximum.x)));
  const float height=std::min(o.height/(wide?2.55f:1.8f),(o.CameraHeight()-.05f)/bounds.maximum.y);
  const float depth=std::min(o.halfZ/.95f,(o.CameraHalfZ()-.03f)/std::max(std::abs(bounds.minimum.z),std::abs(bounds.maximum.z)));
  r.DrawAuthoredAsset(asset,{o.center.x,0,o.center.z},{width,height,depth},DirectX::XM_PI);
  GuildAwning(r,o);
  if(o.role==rpg::BuildingRole::Storehouse && o.center.x==-10 && o.center.z==3)WarehouseHoist(r);
  Lantern(r,o.center.x+o.halfX*.55f,std::min(1.75f,o.height*.68f),o.center.z-o.halfZ-.13f);
}

void DrawSupplyStall(Renderer& r,const rpg::Obstacle& o) {
  const auto& b=authored::Metadata()[unsigned(authored::Asset::SupplyStall)*authored::lodCount].bounds;
  const float width=std::min(o.halfX/1.15f,(o.CameraHalfX()-.03f)/std::max(std::abs(b.minimum.x),std::abs(b.maximum.x)));
  const float depth=std::min(o.halfZ/.47f,(o.CameraHalfZ()-.03f)/std::max(std::abs(b.minimum.z),std::abs(b.maximum.z)));
  r.DrawAuthoredAsset(authored::Asset::SupplyStall,{o.center.x,0,o.center.z},{width,1,depth},DirectX::XM_PI);
}

void DrawWatchRuin(Renderer& r,const rpg::Obstacle& o) {
  const float x=o.center.x,z=o.center.z;
  // The blocked gateway is visibly filled with masonry; it does not promise a passage.
  Box(r,{x,.9f,z},{o.halfX*2,1.8f,1.7f},stone,S::Stone);
  for (float face : {-1.f,1.f}) {
    const float front=z+face*1.07f;
    for (int row=0;row<4;++row) for (int block=0;block<6;++block) {
      const float bx=x-1.65f+block*.66f,by=.23f+row*.44f;
      const float shade=.86f+float((block+row*3)%5)*.045f;
      r.DrawMesh(M::Masonry,{bx,by,front-face*.10f},{.65f,.43f,.25f},
        {stone.x*shade,stone.y*shade,stone.z*shade,1},S::Stone);
    }
    r.DrawMesh(M::Arch,{x,1.45f,front},{2.9f,2.55f,.20f},{.61f,.58f,.49f,1},S::Stone);
    for (float side : {-1.f,1.f}) {
      Box(r,{x+side*1.55f,1.16f,front},{.58f,2.32f,.24f},stone,S::Stone);
      for (int row=0;row<5;++row)
        Box(r,{x+side*1.55f,.23f+row*.45f,front+face*.04f},{.62f,.045f,.25f},{.33f,.32f,.29f,1},S::Stone);
      r.DrawMesh(M::Rock,{x+side*1.55f,2.38f,front},{.64f,.32f,.28f},stone,S::Stone,side);
    }
    Box(r,{x-.45f,1.0f,front+face*.14f},{.36f,1.2f,.04f},{.35f,.15f,.23f,1},S::Cloth);
    Box(r,{x-.45f,1.61f,front+face*.14f},{.47f,.06f,.06f},brass,S::Metal);
  }
  for (int i=0;i<5;++i)
    r.DrawMesh(M::Rock,{x-1.35f+i*.66f,1.94f,z},{.70f,.37f+i%2*.17f,1.65f},stone,S::Stone,i*.5f);
}
