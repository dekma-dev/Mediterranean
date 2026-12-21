#include "engine/FemaleArt.h"
#include "engine/PlayerBody.h"
#include "engine/Renderer.h"
#include "game/CharacterRig.h"
#include "game/AuthoredLocomotion.h"
#include "platform/Win32Window.h"
#include <cmath>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
void Check(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
void Reject(std::string_view b){bool rejected=false;try{femaleart::Decode(b);}catch(const std::runtime_error&){rejected=true;}Check(rejected,"Damaged female wardrobe accepted");}
void Archive() {
 using namespace visual;
 Check(CharacterOutfit{}.model==BodyModel::Male,"Existing default character changed");
 Check(CharacterOutfit::From(rpg::Inventory{}).model==BodyModel::Male,"Inventory conversion selected female implicitly");
 const auto male=playerbody::EmbeddedBytes(),female=playerbody::EmbeddedBytes(BodyModel::Female);
 Check(male!=female,"Female body reuses male archive");
 auto body=playerbody::Decode(female);
 for(unsigned lod=0;lod<bodyLodCount;++lod) {
  ValidateBodyGeometry(body[lod]);Check(body[lod].mesh.indices.size()>=5000,"Female body lost anatomical topology");
  Check(&CharacterBody(lod,BodyModel::Female)==&playerbody::Collection(BodyModel::Female)[lod],"Female body did not use immutable library");
  Check(IsBodyMesh(Mesh(unsigned(Mesh::FemaleBody)+lod)),"Female LOD not skinned");
 }
 auto bytes=femaleart::EmbeddedBytes();auto library=femaleart::Decode(bytes);
 Reject(bytes.substr(0,15));Reject(bytes.substr(0,bytes.size()-1));Reject(std::string(bytes)+"tail");
 for(unsigned offset:{0u,4u,8u,12u,16u,20u,24u}) {std::string bad(bytes);unsigned v=0xffffffff;std::memcpy(bad.data()+offset,&v,4);Reject(bad);}
 {std::string bad(bytes);float v=std::numeric_limits<float>::quiet_NaN();std::memcpy(bad.data()+28,&v,4);Reject(bad);}
 for(unsigned part=0;part<femaleart::garmentCount;++part)for(unsigned lod=0;lod<2;++lod) {
  const auto original=Mesh(unsigned(Mesh::OldWarriorChest)+femaleart::parts[part]*2+lod);
  const auto mesh=femaleart::GarmentMesh(original);
  Check(IsFemaleGarmentMesh(mesh)&&IsGarmentMesh(mesh),"Female wardrobe mapping lost skinning");
  const auto& piece=femaleart::Garment(mesh);Check(piece.influences.size()==piece.mesh.vertices.size(),"Garment skin count mismatch");
  Check(AttachmentMesh(mesh,2)==Mesh(unsigned(Mesh::FemaleWarriorChest)+part*2+1),"Female garment attachment LOD missing");
 }
 Check(femaleart::GarmentMesh(Mesh::OldWarriorSword)==Mesh::OldWarriorSword,"Female changed interchangeable weapon");
 Check(AttachmentMesh(Mesh::FemaleHead,1)==Mesh::FemaleHeadMedium&&AttachmentMesh(Mesh::FemaleHead,2)==Mesh::FemaleHeadFar,"Female face LOD mapping");
 Check(AttachmentMesh(Mesh::FemaleHair,2)==Mesh::FemaleHairLow,"Female hair LOD mapping");
 Check(ModelScale(BodyModel::Female)>.85f&&ModelScale(BodyModel::Female)<.90f,"Petite stature lost");
}
void SleeveFit(const visual::BodyGeometry& mesh,const CharacterPose& pose,const visual::BodyPalette& rig) {
 using namespace DirectX;
 unsigned count[2]{};
 for(std::size_t i=0;i<mesh.influences.size();++i) {
  const auto& v=mesh.mesh.vertices[i];
  if(v.position.y<1.12f || v.position.y>1.235f || std::abs(v.position.x)<.235f)continue;
  const unsigned side=v.position.x>0;
  ++count[side];
  const auto& arm=pose.arms[side];
  const auto point=visual::SkinVertex(v,mesh.influences[i],rig).position;
  const auto distance=[&](XMFLOAT3 end) {
   const auto pivot=XMLoadFloat3(&arm.joint);
   const auto axis=XMLoadFloat3(&end)-pivot;
   const auto offset=XMLoadFloat3(&point)-pivot;
   const float t=XMVectorGetX(XMVector3Dot(offset,axis))/XMVectorGetX(XMVector3LengthSq(axis));
   return XMVectorGetX(XMVector3Length(offset-axis*std::clamp(t,0.f,1.f)));
  };
  Check(std::min(distance(arm.root),distance(arm.end))<.105f,"Torso dragged an elbow or sleeve away from the arm");
 }
 Check(count[0]&&count[1],"Elbow coverage missing from fitted body or sleeve");
}
void Motion() {
 using namespace DirectX;using namespace visual;
 for(auto id:{rpg::ClassId::Warrior,rpg::ClassId::Scout,rpg::ClassId::Mage}) {
  auto kit=CharacterOutfit::From(rpg::Inventory{},id);kit.model=BodyModel::Female;
  const auto eq=id==rpg::ClassId::Warrior?playerclips::Equipment::Sword:id==rpg::ClassId::Scout?playerclips::Equipment::Bow:playerclips::Equipment::Staff;
  animation::State state;
  for(unsigned step=0;step<360;++step) {
   state.Update(1.f/120,0,0,3.f/120,true,0);state.locomotion.Update(1.f/120,3.f/120,1,0,0,true,0,0,true);
   state.pose.motion=state.locomotion.pose;animation::ApplyAuthoredLocomotion(state,1.f/120,eq);
   const float strike=(float(step)-100)/120.f;
   state.authoredWeapon.Update(1.f/120,strike>=0&&strike<combat::Duration(true)?strike:-1,true,id==rpg::ClassId::Mage,true,1,id==rpg::ClassId::Scout);
   const auto& weapon=state.authoredWeapon;
   state.pose.authoredStrike=weapon.frame;state.pose.authoredStrikeWeight=weapon.weight;
   state.pose.authoredStrikePhase=weapon.phase;state.pose.authoredStrikeHeavy=weapon.heavy;
   state.pose.authoredReady=weapon.ready;state.pose.authoredEntryReady=weapon.entryReady;
   state.pose.authoredAccent=weapon.accent;state.pose.authoredMechanics=weapon.mechanics;state.pose.authoredMechanicsTracked=true;
   const auto male=BuildCharacterPose(0,0,false,state.pose,rpg::WeaponFor(id).form);
   const auto pose=BuildCharacterPose(0,0,false,state.pose,rpg::WeaponFor(id).form,BodyModel::Female);
   Check(std::abs(pose.shoulderOffset[0].x-male.shoulderOffset[0].x-.035f)<1e-6f,"Female left shoulder retarget drift");
   Check(std::abs(pose.shoulderOffset[1].x-male.shoulderOffset[1].x+.035f)<1e-6f,"Female right shoulder retarget drift");
   const auto rig=BuildCharacterRig(pose,kit,{.3f,.3f,.3f,1});
   if(step==125 || step==137 || step==165) {
    for(unsigned lod=0;lod<bodyLodCount;++lod)SleeveFit(CharacterBody(lod,BodyModel::Female),pose,rig);
    for(unsigned part=0;part<6;++part)
     for(const auto& garment:femaleart::Collection()[part])SleeveFit(garment,pose,rig);
   }
   for(const auto& limb:pose.arms) {
    const float upper=XMVectorGetX(XMVector3Length(XMLoadFloat3(&limb.joint)-XMLoadFloat3(&limb.root)));
    const float lower=XMVectorGetX(XMVector3Length(XMLoadFloat3(&limb.end)-XMLoadFloat3(&limb.joint)));
    Check(std::isfinite(upper+lower)&&std::abs(upper-CharacterPose::upperArm)<.005f&&std::abs(lower-CharacterPose::forearm)<.005f,"Female arm stretched");
   }
   const auto& body=CharacterBody(0,BodyModel::Female);
   for(unsigned v=0;v<body.mesh.vertices.size();v+=83){const auto out=SkinVertex(body.mesh.vertices[v],body.influences[v],rig);Check(std::isfinite(out.position.x+out.position.y+out.position.z+out.normal.x+out.normal.y+out.normal.z),"Nonfinite female skinned vertex");}
  }
 }
}
void Native() {
 using namespace DirectX;using namespace visual;
 Win32Window window;Renderer renderer;
 Check(window.Create(GetModuleHandleW(nullptr),960,720,L"Female integration",false),"Native window failed");
 Check(renderer.Initialize(window.GetHandle(),960,720),"Female renderer initialization failed");
 std::filesystem::create_directories("female-character-check");
 for(float distance:{3.f,12.f,35.f}) {
  renderer.BeginFrame();renderer.SetCamera({0,1.2f,distance},{0,.9f,0});
  for(unsigned n=0;n<4;++n){auto kit=CharacterOutfit::From(rpg::Inventory{},n==2?rpg::ClassId::Scout:n==3?rpg::ClassId::Mage:rpg::ClassId::Warrior);kit.model=n?BodyModel::Female:BodyModel::Male;DrawCharacter(renderer,{(float(n)-1.5f)*.65f,0},0,0,{.4f,.4f,.4f,1},0,0,kit,{},n+1);}
  Check(renderer.Capture(L"female-character-check/mixed-"+std::to_wstring(int(distance))+L".png"),"Mixed male/female capture failed");
  Check(renderer.EndFrame(false)&&renderer.ValidateDebugMessages(),"Female native GPU validation failed");
  auto counts=renderer.LastBodyLodCounts();Check(counts[0]+counts[1]+counts[2]==4,"Mixed female/male LOD lost an actor");
 }
}
}
int main(){try{Archive();Motion();Native();std::cout<<"Female archives, retargeted motion, class wardrobe and mixed native LOD passed\n";}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
