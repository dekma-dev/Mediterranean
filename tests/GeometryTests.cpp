#include "engine/Geometry.h"
#include "engine/ClassArt.h"
#include "engine/MailLinks.h"
#include "engine/MeshUpload.h"
#include "engine/ShadowCoverage.h"
#include "engine/TransientLights.h"
#include "engine/Landscape.h"
#include "engine/InstanceTransform.h"
#include "game/WorldMap.h"
#include "game/CharacterPose.h"
#include "game/TerrainSurface.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>

namespace {
void Check(bool condition,const char* message) {
  if (!condition) { std::cerr << message << '\n'; std::exit(1); }
}
template<class T> bool SameBytes(const std::vector<T>& a,const std::vector<T>& b) {
  return a.size()==b.size() && (a.empty() || std::memcmp(a.data(),b.data(),a.size()*sizeof(T))==0);
}
void CheckMeshUpload() {
  using namespace visual;
  MeshUpload upload;
  for(unsigned pass=0;pass<2;++pass)for(unsigned i=0;i<unsigned(Mesh::Count);++i) {
    const auto kind=Mesh(i);
    const bool skin=IsBodyMesh(kind)||IsHandMesh(kind)||IsGarmentMesh(kind);
    if(skin!=(pass==0) || (!skin&&!IsClassArt(kind)&&!IsFittedArmor(kind)&&!IsCampaignMesh(kind)))continue;
    const auto taken=upload.Take(kind);
    const auto expected=BuildMesh(kind);
    Check(SameBytes(taken.mesh.vertices,expected.vertices)&&taken.mesh.indices==expected.indices,
          "One-shot upload changed geometry or consumed a shared shell twice");
    if(!skin) {
      Check(taken.influences.empty(),"Unexpected skin stream for a rigid mesh");
      continue;
    }
    const unsigned hand=i-unsigned(Mesh::Hand);
    const auto& weights=IsBodyMesh(kind)?CharacterBody(BodyMeshLevel(kind),MeshBodyModel(kind)).influences:
      IsHandMesh(kind)?CharacterHand(hand/2,hand%2!=0).influences:classart::GarmentInfluences(kind);
    Check(!weights.empty()&&SameBytes(taken.influences,weights),"One-shot upload changed skinning");
  }
}
bool Finite(DirectX::XMFLOAT3 p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
float Cross2(DirectX::XMFLOAT3 a,DirectX::XMFLOAT3 b,DirectX::XMFLOAT3 p) {
  return (b.x-a.x)*(p.z-a.z)-(b.z-a.z)*(p.x-a.x);
}
bool Covers(const visual::Geometry& g,DirectX::XMFLOAT3 p) {
  for (std::size_t i=0;i<g.indices.size();i+=3) {
    const auto a=g.vertices[g.indices[i]].position,b=g.vertices[g.indices[i+1]].position,c=g.vertices[g.indices[i+2]].position;
    const float x=Cross2(a,b,p),y=Cross2(b,c,p),z=Cross2(c,a,p);
    if ((x>=-.001f && y>=-.001f && z>=-.001f) || (x<=.001f && y<=.001f && z<=.001f)) return true;
  }
  return false;
}
}
int main() {
  {
    visual::SoleContacts marks;
    visual::TransientLightBlock block{};
    block.count.x=2;
    for(int n=5;n>0;--n) {
      std::array<DirectX::XMFLOAT3,4> steps{};
      for(int k=0;k<4;++k)steps[k]={float(n),0,.01f*k};
      marks.Add({},steps);
    }
    std::array<DirectX::XMFLOAT3,4> invalid{};
    invalid[3].y=std::numeric_limits<float>::quiet_NaN();
    marks.Add({},invalid);
    marks.Write(block);
    Check(block.count.z==8 && block.count.x==2,"Boot contacts changed lighting or exceeded the pair budget");
    for(unsigned i=0;i<16;++i) {
      const auto p=block.soleContacts[i];
      Check(p.x>=1 && p.x<=4 && p.z==.01f*(i%4) && p.w==1,"Lost a sole endpoint or retained a distant boot");
    }
    marks.Reset();
    marks.Write(block);
    Check(block.count.z==0,"Stale footwear in a new frame");
  }
  CheckMeshUpload();
  using namespace DirectX;
  // Compare the optimized instance path to the general inverse, including
  // nonuniform scale, arbitrary rotation and distant translated objects.
  for (int i=0;i<120;++i) {
    const float x=.01f+i*.17f,y=.03f+(i%7)*.31f,z=.02f+(i%11)*.73f;
    const auto world=XMMatrixScaling(x,y,z)*XMMatrixRotationRollPitchYaw(i*.13f,i*.37f,-i*.21f)*
      XMMatrixTranslation(i*13.f,-i*3.f,i*7.f);
    const auto prepared=visual::PrepareInstanceTransform(world);
    const auto reference=XMMatrixTranspose(XMMatrixInverse(nullptr,world));
    for (auto normal : {XMVectorSet(1,0,0,0),XMVectorSet(0,1,0,0),XMVectorSet(0,0,1,0),XMVectorSet(.3f,.7f,-.4f,0)}) {
      const auto a=XMVector3Normalize(XMVector3TransformNormal(normal,prepared.normal));
      const auto b=XMVector3Normalize(XMVector3TransformNormal(normal,reference));
      Check(XMVectorGetX(XMVector3Length(a-b))<.000001f,"Optimized normal transform changed nonuniform-scale lighting.");
    }
    Check(std::abs(prepared.radiusScale-std::max({x,y,z}))<.00001f,"Optimized transform changed culling bounds.");
  }
  const auto coat=visual::BuildMesh(visual::Mesh::CoatPanel);
  for(auto kind:{visual::Mesh::OldWarriorSkirt,visual::Mesh::OldWarriorSkirtLow,
                 visual::Mesh::FemaleWarriorSkirt,visual::Mesh::FemaleWarriorSkirtLow}) {
    auto cloth=visual::BuildMesh(kind);
    auto weights=classart::GarmentInfluences(kind);
    Check(weights.size()==cloth.vertices.size(),"Missing skirt skinning weights");
    visual::FitMailLinks(cloth,cloth.vertices.data(),weights.data());
    unsigned links=0;
    for(std::size_t k=0;k<cloth.indices.size();k+=3) {
      const auto i=cloth.indices[k];
      if(cloth.vertices[i].color.w!=float(visual::Material::RivetedMail))continue;
      ++links;
      for(unsigned j=1;j<3;++j) {
        const auto n=cloth.indices[k+j];
        const auto& a=weights[i];const auto& b=weights[n];
        Check(a.bones==b.bones && XMVector4Equal(XMLoadFloat4(&a.weights),XMLoadFloat4(&b.weights)),
              "Metal link is pulled apart by the two legs");
        Check(std::abs(cloth.vertices[i].position.x-cloth.vertices[n].position.x)<.015f,
              "Mail still spans the centre vent");
      }
    }
    if(kind==visual::Mesh::OldWarriorSkirt)Check(links>0,"Missing mail fringe");
  }
  for(auto plate:{visual::Mesh::Instep,visual::Mesh::SabatonLame,visual::Mesh::ToeCap}) {
    const auto nearShell=visual::BuildMesh(plate);
    const auto farShell=visual::BuildMesh(visual::AttachmentMesh(plate,1));
    Check(nearShell.indices.size()/3<2400 && farShell.indices.size()<nearShell.indices.size()/4,
          "Sabaton did not shed fine fluting at a distance");
    for(const auto& v:nearShell.vertices) {
      const auto p=v.position;
      Check(std::abs(p.x)<.15f && p.z>-.01f && p.z<.41f && p.y>.04f && p.y<(plate==visual::Mesh::Instep?.48f:.30f),
            "Sabaton escaped the fitted last");
    }
  }
  for(auto plate:{visual::Mesh::Rerebrace,visual::Mesh::Couter,visual::Mesh::ElbowLame}) {
    const auto nearShell=visual::BuildMesh(plate);
    const auto distant=visual::BuildMesh(visual::AttachmentMesh(plate,1));
    const bool wing=plate==visual::Mesh::Couter;
    Check(nearShell.indices.size()/3<(wing?12000u:3000u) && distant.indices.size()<nearShell.indices.size()/4,
          "Arm harness did not switch to its lighter distance shell");
    for(const auto* mesh:{&nearShell,&distant}) {
      float left=0,right=0,top=-1,bottom=1;
      const float scale=plate==visual::Mesh::Rerebrace?.5f:.1f;
      for(const auto& v:mesh->vertices) {
        const auto p=v.position;
        left=std::min(left,p.x*scale);right=std::max(right,p.x*scale);
        top=std::max(top,p.y*scale);bottom=std::min(bottom,p.y*scale);
        Check(std::abs(p.x)*scale<.11f && std::abs(p.z)*scale<.125f &&
              p.y*scale>(plate==visual::Mesh::ElbowLame?-.117f:-.11f) && p.y*scale<.245f,
              "Arm harness escaped its elbow-local fit");
      }
      if(wing)Check(left<-.105f && right>.105f && bottom<-.08f,"Missing elbow wing or rolled return");
      if(plate==visual::Mesh::ElbowLame)
        Check(top>-.026f && top<-.02f && bottom<-.11f,"Slide cannot bridge the elbow and vambrace");
    }
  }
  Check(coat.vertices.size()==198 && coat.indices.size()==960,"Coat panel must retain bounded two-sided topology");
  for(const auto& v:coat.vertices)
    Check(std::abs(v.position.x)<=.501f && v.position.y>=-.501f && v.position.y<=.501f &&
      v.position.z>=.65f && v.position.z<=1.01f,"Tailored coat escaped its attachment envelope");
  for(auto mesh:{visual::Mesh::Helm,visual::Mesh::HelmLow}) {
    const auto helm=visual::BuildMesh(mesh);
    for(const auto& v:helm.vertices)
      Check(std::abs(v.position.x)<=.501f && std::abs(v.position.z)<=.501f &&
        v.position.y>=-.501f && v.position.y<=.531f,"Helmet must retain its fitted head envelope");
  }
  std::size_t terrainBytes=0,terrainTriangles=0,bytes=0,triangles=0,weaponBytes=0,weaponTriangles=0,armorBytes=0,armorTriangles=0,ridgeBytes=0,ridgeTriangles=0,authoredGearBytes=0,authoredGearTriangles=0,headBytes=0,headTriangles=0;
  std::size_t femalePortraitBytes=0,femalePortraitTriangles=0,femaleWardrobeBytes=0;
  std::size_t playerPortraitBytes=0,playerPortraitTriangles=0;
  std::size_t cloakBytes=0,cloakTriangles=0,sabatonBytes=0,sabatonTriangles=0;
  std::size_t poleynBytes=0,poleynTriangles=0;
  std::size_t tassetBytes=0,tassetTriangles=0;
  std::size_t swordBytes=0,swordTriangles=0,campaignBytes=0;
  for (unsigned mesh=0;mesh<static_cast<unsigned>(visual::Mesh::Count);++mesh) {
    const auto g=visual::BuildMesh(static_cast<visual::Mesh>(mesh));
    Check(!g.vertices.empty() && !g.indices.empty() && g.indices.size()%3==0,"Missing or incomplete mesh.");
    // The separately budgeted weighted body is covered by SkinningTests.
    if(!visual::IsBodyMesh(static_cast<visual::Mesh>(mesh)) && !visual::IsHandMesh(static_cast<visual::Mesh>(mesh))) {
      const auto cost=g.vertices.size()*sizeof(visual::Vertex)+g.indices.size()*sizeof(std::uint32_t);
      if(mesh==unsigned(visual::Mesh::Terrain) || mesh==unsigned(visual::Mesh::Cliff)) {terrainBytes+=cost;terrainTriangles+=g.indices.size()/3;}
      // The existing dense two-sided capes have their own cloth budget;
      // neither belongs to the small reusable props or rigid guard plates.
      else if(mesh==unsigned(visual::Mesh::Cloak) || mesh==unsigned(visual::Mesh::GuardCloak)) {cloakBytes+=cost;cloakTriangles+=g.indices.size()/3;}
      else if(visual::IsFemaleHeadMesh(static_cast<visual::Mesh>(mesh)) || visual::IsFemaleHairMesh(static_cast<visual::Mesh>(mesh))) {femalePortraitBytes+=cost;femalePortraitTriangles+=g.indices.size()/3;}
      else if(mesh==unsigned(visual::Mesh::Head) || mesh==unsigned(visual::Mesh::HeadMedium) || mesh==unsigned(visual::Mesh::HeadFar) || mesh==unsigned(visual::Mesh::Hair) || mesh==unsigned(visual::Mesh::HairLow)) {playerPortraitBytes+=cost;playerPortraitTriangles+=g.indices.size()/3;}
      else if(visual::IsCreatorHair(static_cast<visual::Mesh>(mesh))) {Check(cost<12*1024*1024,"Creator groom exceeds dedicated mesh budget");}
      else if(visual::IsHeadMesh(static_cast<visual::Mesh>(mesh)) || visual::IsHairMesh(static_cast<visual::Mesh>(mesh))) {headBytes+=cost;headTriangles+=g.indices.size()/3;}
      else if(mesh==unsigned(visual::Mesh::Eye) || mesh==unsigned(visual::Mesh::EyeLow)) {
        Check(cost<320*1024 && g.indices.size()/3<=(mesh==unsigned(visual::Mesh::Eye)?10000u:1000u),"Fitted cornea exceeded its dedicated geometry budget");
      }
      else if(visual::IsAnatomicalFoot(static_cast<visual::Mesh>(mesh))) {
        Check(cost<200*1024 && g.indices.size()/3<=5000,"Anatomical foot exceeded its dedicated shared geometry budget");
      }
      else if(visual::IsSkinnedBoot(static_cast<visual::Mesh>(mesh))) {
        // Check the actual contact patches on all eight left/right lasts.
        const bool petite=mesh>=unsigned(visual::Mesh::BootFemaleLeft);
        // An entire shell can be inverted while still agreeing with its
        // own normals. Check the outside of each vamp against gravity.
        float exposed=0;
        for(std::size_t i=0;i<g.indices.size();i+=3) {
          const auto& a=g.vertices[g.indices[i]].position;
          if(a.z<.076f || a.y<.042f)continue;
          const auto ab=XMLoadFloat3(&g.vertices[g.indices[i+1]].position)-XMLoadFloat3(&a);
          const auto ac=XMLoadFloat3(&g.vertices[g.indices[i+2]].position)-XMLoadFloat3(&a);
          exposed+=XMVectorGetY(XMVector3Cross(ab,ac));
        }
        Check(exposed>.005f,"Boot vamp is inside out and disappears under back-face culling");
        for(float end:{-.108f,.179f}) {
          float left=1,right=-1;
          for(const auto& v:g.vertices) {
            const auto p=v.position;
            if(p.y>.025f || std::abs(p.z-end*(petite?.93f:1.f))>.009f)continue;
            left=std::min(left,std::abs(p.x));right=std::max(right,std::abs(p.x));
          }
          Check(right>left && std::abs(.5f*(left+right)-.18f)<.009f,
                "Heel or toe points across the planted ankle axis");
        }
        // Both boots must retain the rolled upper in the shin frame.
        // A mirrored winding error disappears from profile under culling.
        unsigned upper=0;
        for(const auto& v:g.vertices)if(v.position.y>.355f) {
          Check(v.position.y<.413f,"The gaiter crosses the knee hinge");
          ++upper;
        }
        Check(upper>=36,"Missing leather gaiter on this side or body LOD");
        const bool low=(mesh-unsigned(visual::Mesh::BootMaleLeft))%2!=0;
        Check(cost<(low?128u:512u)*1024 && g.indices.size()/3<=(low?2000u:12000u),
          "Calf-fitted footwear exceeded its per-LOD geometry budget");
      }
      else if(mesh==unsigned(visual::Mesh::PlayerBoot) || mesh==unsigned(visual::Mesh::PlayerBootLow)) {
        Check(cost<320*1024 && g.indices.size()/3<=8000,"Fitted boot exceeds its dedicated geometry budget");
        if(mesh==unsigned(visual::Mesh::PlayerBootLow))Check(g.indices.size()/3<=1000,"Distant boot retained unnecessary close detail");
      }
      else if(visual::IsFemaleGarmentMesh(static_cast<visual::Mesh>(mesh))) {Check(cost<4*1024*1024,"Female garment exceeds per-mesh budget");femaleWardrobeBytes+=cost;}
      else if(visual::IsCampaignMesh(visual::Mesh(mesh))) {
        using M=visual::Mesh;
        campaignBytes+=cost;
        const M kind=M(mesh);
        const bool low=(mesh-unsigned(M::SaltBlade))%2!=0;
        Check(cost<1024*1024,"Campaign attachment exceeds individual budget");
        if(!low) {
          const auto farMesh=visual::AttachmentMesh(kind,1);
          Check(unsigned(farMesh)==mesh+1 && visual::AttachmentMesh(kind,2)==farMesh &&
                classart::CampaignMesh(farMesh).indices.size()*2<g.indices.size(),
                "Equipment is missing its reduced mesh");
        }
        if(visual::IsCampaignClothing(kind)) {
          const auto& weights=classart::GarmentInfluences(kind);
          Check(weights.size()==g.vertices.size(),"Incomplete outerwear binding");
          for(const auto& skin:weights)
            Check(skin.bones[0]==0 && skin.bones[1]==1 && skin.weights.x>=0 && skin.weights.y>=0 &&
                  std::abs(skin.weights.x+skin.weights.y-1)<1e-6f,"Invalid chest or waist weights");
        }
        if(kind<=M::DawnReliquaryLow) {
          const bool bow=kind>=M::SaltBow && kind<=M::BeaconBowLow;
          bool string=false,arrow=false;
          float handle=0,height=0;
          for(const auto& v:g.vertices) {
            const auto& p=v.position;
            if(bow && v.color.w==6){arrow|=p.z>.75f;continue;}
            if(bow && v.color.w==15){string|=std::abs(p.y)>.638f;continue;}
            if(std::abs(p.y)<.05f && v.color.w==float(visual::Material::SaddleLeather))
              handle=std::max(handle,std::hypot(p.x,p.z));
            height=std::max(height,p.y);
          }
          Check(handle>.014f && handle<.0256f,"Campaign weapon has no fitted grip");
          if(bow)Check(arrow && string && std::abs(height-.64f)<.006f,"Bow lost nock, arrow or working span");
          if(kind<=M::BeaconBladeLow)Check(std::abs(height-.96f)<.002f,"Sword length disagrees with the strike trace");
        }
      }
      else if(visual::IsClassArt(static_cast<visual::Mesh>(mesh))) {Check(cost<4*1024*1024,"Class attachment exceeds per-mesh budget");}
      else if(mesh==unsigned(visual::Mesh::TradingPlatform)) {
        Check(cost<96*1024 && g.indices.size()/3<800,"Trading platform exceeds shared prop budget");
        unsigned wood=0,iron=0;
        for(const auto& v:g.vertices) {
          const auto& p=v.position;
          const float floor=rpg::WorldMap::Height({rpg::platform::x+p.x,rpg::platform::z+p.z});
          Check(std::abs(floor-p.y)<.0091f,"Landing mesh diverged from the walking surface");
          wood+=v.color.w==float(visual::Material::Wood);
          iron+=v.color.w==float(visual::Material::Metal);
        }
        Check(wood && iron,"Missing boards or iron fittings");
      }
      else if(mesh==unsigned(visual::Mesh::StandingCollar)) {
        // One shared procedural lining across all outfits, independent of
        // the authored shoulder and fauld collection below.
        Check(cost<=225*1024 && g.indices.size()/3<=4416,"Collar exceeded its shared geometry budget");
      }
      // The six authored plates end at the low-detail fauld. Later world
      // props such as the watch bell belong in the reusable mesh total.
      else if(mesh>=unsigned(visual::Mesh::GuardShoulderLeft) && mesh<=unsigned(visual::Mesh::GuardFauldLow)) {
        authoredGearBytes+=cost;authoredGearTriangles+=g.indices.size()/3;
      }
      else if(mesh>=unsigned(visual::Mesh::Instep) && mesh<=unsigned(visual::Mesh::ToeCapLow)) {
        sabatonBytes+=cost;sabatonTriangles+=g.indices.size()/3;
      }
      else if(mesh>=unsigned(visual::Mesh::Poleyn) && mesh<=unsigned(visual::Mesh::KneeLameLow)) {
        poleynBytes+=cost;poleynTriangles+=g.indices.size()/3;
      }
      else if(mesh>=unsigned(visual::Mesh::TassetMount) && mesh<=unsigned(visual::Mesh::TassetLowerLow)) {
        tassetBytes+=cost;tassetTriangles+=g.indices.size()/3;
      }
      else if(mesh>=unsigned(visual::Mesh::ArmingSword) && mesh<=unsigned(visual::Mesh::VigilSwordLow)) {
        swordBytes+=cost;swordTriangles+=g.indices.size()/3;
        float gripX=0,gripZ=0,tip=0,span=0,web=0;
        for(const auto& v:g.vertices) {
          const float x=std::abs(v.position.x)*visual::swordUnit,z=std::abs(v.position.z)*visual::swordUnit;
          const float y=v.position.y*visual::swordUnit;
          if(v.color.w==float(visual::Material::SaddleLeather) && std::abs(y)<.04f) {
            gripX=std::max(gripX,x);gripZ=std::max(gripZ,z);
          }
          if(y>.32f && y<.66f && x<.0002f)web=std::max(web,z);
          if(y>.08f && y<.17f)span=std::max(span,x);
          tip=std::max(tip,y);
        }
        Check(std::abs(gripX-.020f)<.0012f && std::abs(gripZ-.016f)<.0013f,
              "Replacement sword grip no longer fits the finger pads");
        Check(web>.001f && web<.0055f && span>.11f && span<.145f && std::abs(tip-.96f)<.004f,
              "Fuller, guard or sword tip moved outside the fitted weapon");
      }
      else if(mesh>=unsigned(visual::Mesh::HeelCounter) && mesh<=unsigned(visual::Mesh::AnkleCuffLow)) {
        const unsigned part=mesh-unsigned(visual::Mesh::HeelCounter);
        const bool low=part%2!=0;
        Check(cost<(low?68:256)*1024 && g.indices.size()/3<=(low?1600:6600),
              "Heel fitting exceeded its geometry budget");
        if(!low)Check(unsigned(visual::AttachmentMesh(visual::Mesh(mesh),1))==mesh+1,
                      "Heel fitting lost its distance version");
        float height=0,rear=0;
        for(const auto& v:g.vertices) {
          const auto p=v.position;
          Check(std::abs(p.x)<.78f && p.y>.19f && p.y<2.71f && p.z> -1.31f && p.z<.58f,
                "Heel fitting escaped its boot or cuts into the floor");
          height=std::max(height,p.y);rear=std::min(rear,p.z);
        }
        Check(height>(part<2?1.59f:2.50f) && rear< -1.09f,"Heel or ankle overlap missing");
      }
      else if(mesh==unsigned(visual::Mesh::GreaveBack) || mesh==unsigned(visual::Mesh::GreaveBackLow)) {
        const bool low=mesh==unsigned(visual::Mesh::GreaveBackLow);
        Check(cost<(low?68:280)*1024 && g.indices.size()/3<=(low?1200:7200),"Calf plate over budget");
        Check(visual::AttachmentMesh(visual::Mesh::GreaveBack,1)==visual::Mesh::GreaveBackLow,
              "Rear greave lost its distance version");
        float rear=0,top=0,bottom=0;
        for(const auto& v:g.vertices) {
          rear=std::min(rear,v.position.z);
          top=std::max(top,v.position.y);bottom=std::min(bottom,v.position.y);
        }
        Check(top>1.3f && bottom< -1.3f && rear< -1.1f,"Rear greave misses a fastening");
      }
      else if(mesh==unsigned(visual::Mesh::Couter)||mesh==unsigned(visual::Mesh::CouterLow)||
              mesh==unsigned(visual::Mesh::ElbowLame)||mesh==unsigned(visual::Mesh::ElbowLameLow)) {
        const bool cup=mesh<=unsigned(visual::Mesh::CouterLow);
        const bool nearPart=mesh==unsigned(cup?visual::Mesh::Couter:visual::Mesh::ElbowLame);
        Check(cost<=(cup?(nearPart?440:52):(nearPart?110:10))*1024u,"Articulated elbow exceeded its mesh budget");
      }
      else if(mesh>=unsigned(visual::Mesh::MantleClasp) && mesh<=unsigned(visual::Mesh::MantleClaspSlimLow)) {
        const bool slim=mesh>=unsigned(visual::Mesh::MantleClaspSlim);
        const auto part=slim?visual::Mesh::MantleClaspSlim:visual::Mesh::MantleClasp;
        const bool low=mesh!=unsigned(part);
        Check(cost<(low?54:375)*1024 && g.indices.size()/3<=(low?1250:10000),"Clasp over budget");
        Check(unsigned(visual::AttachmentMesh(part,1))==unsigned(part)+1,"Missing distant mantle fastening");
        float outer=0,inner=10;
        for(const auto& v:g.vertices) {
          outer=std::max(outer,std::abs(v.position.x));
          inner=std::min(inner,std::abs(v.position.x));
        }
        Check(std::abs(outer-(slim?2.10f:2.27f))<.025f && inner<.36f,
              "Mantle fitting misses the leather tab or shoulder");
      }
      else if(mesh>=unsigned(visual::Mesh::Gauntlet) && mesh<=unsigned(visual::Mesh::WristLameLow)) {
        const auto part=mesh<unsigned(visual::Mesh::WristLame)?visual::Mesh::Gauntlet:visual::Mesh::WristLame;
        const bool low=mesh!=unsigned(part);
        Check(cost<(low?64:280)*1024 && g.indices.size()/3<=(low?1100:6700),"Gauntlet over budget");
        Check(unsigned(visual::AttachmentMesh(part,1))==unsigned(part)+1,"Missing distant gauntlet");
        float bottom=0,top=0,width=0;
        for(const auto& v:g.vertices) {
          bottom=std::min(bottom,v.position.y);top=std::max(top,v.position.y);
          width=std::max(width,std::abs(v.position.x));
          if(part==visual::Mesh::WristLame && v.position.z>.15f)
            Check(v.position.y<.05f,"Palm side of the cuff intrudes into the sword grip");
        }
        Check(bottom<(part==visual::Mesh::Gauntlet?-.79f:-.48f) && top>.24f && width>.45f,
              "The hand defence no longer overlaps the wrist");
      }
      else if(mesh>=unsigned(visual::Mesh::PauldronCrown) && mesh<=unsigned(visual::Mesh::PauldronSkirtLow)) {
        const unsigned id=mesh-unsigned(visual::Mesh::PauldronCrown);
        const bool low=id%2!=0;
        constexpr unsigned faces[4][2]={{29000,6518},{7672,1722},{8464,1866},{7888,1778}};
        const unsigned shell=faces[id/2][low];
        Check(g.indices.size()/3>shell && g.indices.size()/3<=shell+(low?1200:4096),
              "Pauldron lost a plate or exceeded the relief budget");
        for(const auto& v:g.vertices)
          Check(std::abs(v.position.x)<1.8f && std::abs(v.position.z)<1.8f &&
                v.position.y> -1.85f && v.position.y<.96f,"Pauldron escaped the shoulder fitting");
        if(!low)Check(unsigned(visual::AttachmentMesh(visual::Mesh(mesh),1))==mesh+1,
                      "Missing distance mesh for a pauldron plate");
      }
      else if(mesh==unsigned(visual::Mesh::LinedBracer)||mesh==unsigned(visual::Mesh::LinedBracerLow)) {
        const bool low=mesh==unsigned(visual::Mesh::LinedBracerLow);
        const auto original=visual::BuildMesh(low?visual::Mesh::OldWarriorBracerLow:visual::Mesh::OldWarriorBracer);
        const auto extra=g.indices.size()-original.indices.size();
        Check(extra>0 && extra<=3*(low?1000:4096) && cost<(low?200:800)*1024,
              "Warrior bracer is missing its pad or exceeded its geometry budget");
        // Probe the surface at the centre and flanks of the straps.
        // The distance mesh spans a strap with a single quad.
        const auto depth=[&](float x,float y) {
          float outer=0;
          for(auto i=original.indices.size();i<g.indices.size();i+=3) {
            const auto a=g.vertices[g.indices[i]].position,b=g.vertices[g.indices[i+1]].position,
                       c=g.vertices[g.indices[i+2]].position;
            const float area=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
            if(std::abs(area)<1e-9f)continue;
            const float u=((x-a.x)*(c.y-a.y)-(y-a.y)*(c.x-a.x))/area;
            const float v=((b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x))/area;
            if(u>=0 && v>=0 && u+v<=1)
              outer=std::max(outer,-(a.z+u*(b.z-a.z)+v*(c.z-a.z)));
          }
          return outer;
        };
        for(float x:{-.11f,0.f,.11f}) {
          Check(std::abs(depth(x,-.32f)-(x==0?.394f:.375f))<.010f &&
                std::abs(depth(x,.30f)-(x==0?.458f:.444f))<.010f,
                "The leather pad detached from a retaining strap");
        }
      }
      else if(mesh==unsigned(visual::Mesh::RoadCowl) || mesh==unsigned(visual::Mesh::RoadCowlLow)) {
        const bool close=mesh==unsigned(visual::Mesh::RoadCowl);
        Check(cost<=(close?132u:32u)*1024 && g.indices.size()/3<=(close?4096u:900u),"Road cowl exceeds its dressing budget");
        float bottom=1,top=0,width=0;
        for(const auto& v:g.vertices) {
          const auto p=v.position;
          bottom=std::min(bottom,p.y*.8f);
          top=std::max(top,p.y*.8f);
          width=std::max(width,std::abs(p.x)*.8f);
          Check(p.y<.19f && p.y>-.23f && std::abs(p.z)<.40f,"Cowl leaves collar space");
        }
        Check(bottom<-.11f && top>.082f && width>.29f && width<.33f,"Lost the cowl overhang");
      }
      else if(mesh==unsigned(visual::Mesh::PilgrimPin) || mesh==unsigned(visual::Mesh::PilgrimPinLow)) {
        const bool close=mesh==unsigned(visual::Mesh::PilgrimPin);
        Check(cost<=(close?68u:16u)*1024 && g.indices.size()/3<=(close?2100u:450u),"Cloak pin exceeds its budget");
        Check(visual::AttachmentMesh(visual::Mesh::PilgrimPin,1)==visual::Mesh::PilgrimPinLow,"No field cloak pin");
        float inner=1,outer=0;
        for(const auto& v:g.vertices) {
          const float x=.8f*v.position.x-.113f,y=.8f*v.position.y-.012f,z=.8f*v.position.z-.236f;
          const float radius=std::sqrt(x*x+y*y+z*z);
          inner=std::min(inner,radius);outer=std::max(outer,radius);
          Check(std::abs(.38f*x+.329f*y+.862f*z)<.016f,"Cloak pin outside the cloth seat");
        }
        Check(inner<.022f && outer>.034f && outer<.05f,"Cloak pin lost its tongue or rim");
      }
      else if(mesh>=unsigned(visual::Mesh::GothicTippet) && mesh<=unsigned(visual::Mesh::PorterGuardLow)) {
        using M=visual::Mesh;
        const bool cape=mesh<=unsigned(M::GothicTippetLow);
        const auto nearMesh=cape?M::GothicTippet:M::PorterGuard;
        const auto fieldMesh=cape?M::GothicTippetLow:M::PorterGuardLow;
        const bool close=mesh==unsigned(nearMesh);
        Check(visual::AttachmentMesh(nearMesh,1)==fieldMesh,"Missing workwear field mesh");
        Check(cost<=(close?300u:44u)*1024 && g.indices.size()/3<=(close?9300u:1300u),"Town outerwear budget");
        float top=-1,bottom=1,width=0;
        for(const auto& point:g.vertices) {
          const auto p=point.position;
          top=std::max(top,p.y*.8f);bottom=std::min(bottom,p.y*.8f);
          width=std::max(width,std::abs(p.x*.8f));
          Check(std::abs(p.z*.8f)<(cape?.305f:.133f),"Town outerwear depth");
        }
        if(cape)Check(width>.35f && width<.395f && bottom>-.425f && bottom<-.33f &&
                      top>.04f && top<.085f,"Cape disconnected from folded collar");
        else Check(width>.114f && width<.13f && bottom>.05f && bottom<.082f &&
                   top>.29f && top<.325f,"Leather guard leaves sleeve frame");
      }
      else if(mesh==unsigned(visual::Mesh::GuildSleeve) || mesh==unsigned(visual::Mesh::GuildSleeveLow)) {
        const bool closeSleeve=mesh==unsigned(visual::Mesh::GuildSleeve);
        Check(cost<=(closeSleeve?132u:25u)*1024 && g.indices.size()/3<=(closeSleeve?4096u:800u),"Resident sleeve exceeded its own clothing budget");
        float lower=1,upper=0;
        for(const auto& v:g.vertices) {
          const auto p=v.position;
          lower=std::min(lower,p.y*.8f);upper=std::max(upper,p.y*.8f);
          Check(p.x*p.x+p.z*p.z<.16f*.16f,"Guild sleeve projects through the work harness");
        }
        Check(lower<.018f && lower>-.015f && upper>.29f && upper<.34f,"Sleeve moved off the elbow pivot");
      }
      else if(mesh==unsigned(visual::Mesh::Ridge)) {ridgeBytes+=cost;ridgeTriangles+=g.indices.size()/3;}
      else if(mesh>=unsigned(visual::Mesh::GuardCuirass) && mesh<=unsigned(visual::Mesh::GuardCloak)) {armorBytes+=cost;armorTriangles+=g.indices.size()/3;}
      else if(mesh>=unsigned(visual::Mesh::WeaponMace) && mesh<=unsigned(visual::Mesh::WeaponCleaver)) {weaponBytes+=cost;weaponTriangles+=g.indices.size()/3;}
      else {bytes+=cost;triangles+=g.indices.size()/3;}
    }
    for (const auto& v : g.vertices) {
      Check(Finite(v.position) && Finite(v.normal),"Non-finite mesh data would poison bounds or lighting.");
      const float length=XMVectorGetX(XMVector3Length(XMLoadFloat3(&v.normal)));
      Check(std::abs(length-1)<.001f,"Lighting requires normalized vertex normals.");
    }
    for (auto index : g.indices) Check(index<g.vertices.size(),"GPU index exceeds the vertex buffer.");
    for (std::size_t i=0;i<g.indices.size();i+=3) {
      const auto& a=g.vertices[g.indices[i]]; const auto& b=g.vertices[g.indices[i+1]]; const auto& c=g.vertices[g.indices[i+2]];
      if(mesh==unsigned(visual::Mesh::StandingCollar))
        Check(a.color.w==b.color.w && a.color.w==c.color.w,"Collar material changed inside a triangle");
      const auto normal=XMVector3Cross(XMLoadFloat3(&b.position)-XMLoadFloat3(&a.position),XMLoadFloat3(&c.position)-XMLoadFloat3(&a.position));
      // Skin, garments and fitted footwear use metre coordinates; normalized
      // props retain their larger area threshold. Hands include fine creases.
      const float minimumArea=visual::IsHandMesh(static_cast<visual::Mesh>(mesh))?1e-18f:visual::IsCreatorHair(static_cast<visual::Mesh>(mesh))||visual::IsSkinnedBoot(static_cast<visual::Mesh>(mesh))||visual::IsClassArt(static_cast<visual::Mesh>(mesh))||visual::IsCampaignMesh(visual::Mesh(mesh))||visual::IsGarmentMesh(static_cast<visual::Mesh>(mesh))||visual::IsBodyMesh(static_cast<visual::Mesh>(mesh))?1e-16f:1e-12f;
      if(XMVectorGetX(XMVector3LengthSq(normal))<=minimumArea)std::cerr<<"Mesh "<<mesh<<", triangle "<<i/3<<": ";
      Check(XMVectorGetX(XMVector3LengthSq(normal))>minimumArea,"Degenerate procedural triangle.");
      const auto average=XMLoadFloat3(&a.normal)+XMLoadFloat3(&b.normal)+XMLoadFloat3(&c.normal);
      if (XMVectorGetX(XMVector3Dot(normal,average))<=0) {
        std::cerr << "Mesh " << mesh << ", triangle " << i/3 << ": ";
        Check(false,"Vertex normals oppose the triangle winding.");
      }
    }
  }
  Check(authoredGearBytes<=160*1024 && authoredGearTriangles<=3400,"Authored shoulder/fauld geometry exceeded its dedicated budget");
  Check(sabatonBytes<=256*1024 && sabatonTriangles<=6800,"Shared sabatons exceeded their geometry budget");
  Check(poleynBytes<=384*1024 && poleynTriangles<=10240,"Shared knee plates exceeded their geometry budget");
  Check(tassetBytes<=352*1024 && tassetTriangles<=9300,"Paired tassets exceeded their geometry budget");
  Check(campaignBytes<=24*1024*1024,"Campaign equipment exceeded its combined budget");
  Check(swordBytes<=2560*1024 && swordTriangles<=68000,"Player swords exceeded their shared geometry budget");
  for(auto part:{visual::Mesh::ArmingSword,visual::Mesh::VigilSword}) {
    const auto detail=visual::BuildMesh(part),distant=visual::BuildMesh(visual::AttachmentMesh(part,1));
    Check(5*distant.indices.size()<detail.indices.size(),"Player sword retained too much detail at distance");
  }
  for(auto part:{visual::Mesh::TassetMount,visual::Mesh::TassetUpper,visual::Mesh::TassetLower}) {
    const auto nearPlate=visual::BuildMesh(part),farPlate=visual::BuildMesh(visual::AttachmentMesh(part,1));
    Check(!farPlate.indices.empty() && 3*farPlate.indices.size()<nearPlate.indices.size(),
          "Tasset failed to switch to its reduced mesh");
  }
  for(auto part:{visual::Mesh::Poleyn,visual::Mesh::KneeLame}) {
    const auto nearPlate=visual::BuildMesh(part),farPlate=visual::BuildMesh(visual::AttachmentMesh(part,1));
    Check(!farPlate.indices.empty() && farPlate.indices.size()*4<nearPlate.indices.size(),
          "Knee plate failed to switch to its reduced mesh");
  }
  std::cout<<"Authored shoulder/fauld: "<<authoredGearBytes<<" bytes / "<<authoredGearTriangles<<" triangles\n";
  Check(terrainBytes<=1280*1024 && terrainTriangles<=35000,"Playable heightfield exceeded its bounded geometry budget");
  std::cout<<"Heightfield: "<<terrainBytes<<" bytes / "<<terrainTriangles<<" triangles\n";
  Check(bytes<=640*1024 && triangles<=16000,"Reusable mesh library exceeded its startup geometry budget.");
  Check(headBytes<=1024*1024*visual::faceVariantCount && headTriangles<=26000*visual::faceVariantCount,
    "NPC anatomical identities exceeded their bounded shared geometry budget");
  Check(playerPortraitBytes<8*1024*1024 && playerPortraitTriangles<=192000,"Adult player portrait exceeds its independent geometry budget");
  std::cout<<"Anatomical head/hair, all LODs: "<<headBytes<<" bytes / "<<headTriangles<<" triangles\n";
  Check(femalePortraitBytes<8*1024*1024 && femalePortraitTriangles<=192000,"Female portrait exceeds its independent budget");
  Check(femaleWardrobeBytes<24*1024*1024,"Female wardrobe exceeds its independent geometry budget");
  // Two existing double-sided sheets plus their closed thickness edges:
  // 28,672 surface triangles and 960 edge triangles.
  std::cout<<"Continuous cloth: "<<cloakBytes<<" bytes / "<<cloakTriangles<<" triangles\n";
  Check(cloakBytes<1024*1024 && cloakTriangles<=30000,"Continuous cloth exceeded its independent geometry budget");
  Check(ridgeBytes<=20*1024 && ridgeTriangles<=512,"Shared landscape ridge exceeded its dedicated 20 KiB / 512 triangle budget");
  std::cout<<"Landscape ridge: "<<ridgeBytes<<" bytes / "<<ridgeTriangles<<" triangles\n";
  std::cout<<"Guard armor: "<<armorBytes<<" bytes / "<<armorTriangles<<" triangles\n";
  Check(armorBytes<=320*1024 && armorTriangles<=8500,"Guard outfit exceeded its bounded shared geometry budget");
  for(auto mesh:{visual::Mesh::GuardCuirass,visual::Mesh::GuardPlate,visual::Mesh::GuardShoulderLeft,visual::Mesh::GuardShoulderRight,visual::Mesh::GuardFauld}) {
    const auto high=visual::BuildMesh(mesh),low=visual::BuildMesh(visual::AttachmentMesh(mesh,1));
    Check(low.indices.size()<high.indices.size()/2,"Guard armor must reduce topology at distance");
    for(const auto& v:high.vertices) Check(std::abs(v.position.x)<=.51f && std::abs(v.position.y)<=.51f && std::abs(v.position.z)<=.51f,
      "Guard armor escaped its authored attachment envelope");
  }
  std::cout<<"Equipment budget measured: "<<weaponBytes<<" bytes / "<<weaponTriangles<<" triangles\n";
  Check(weaponBytes<=416*1024 && weaponTriangles<=8500,"Class equipment exceeded its separate cached geometry budget.");
  std::cout<<"Class weapon bytes: "<<weaponBytes<<"; triangles: "<<weaponTriangles<<'\n';
  const auto cloak=visual::BuildMesh(visual::Mesh::Cloak);
  for(auto id:{visual::Mesh::Cloak,visual::Mesh::GuardCloak}) {
    const auto garment=visual::BuildMesh(id);
    std::size_t rolled=0,interior=0;
    for(const auto& v:garment.vertices) {
      const float margin=v.color.w;
      Check(margin>=0 && margin<=.361f,"Binding distance escaped the cut");
      if(v.position.y<-.67f && margin<.0001f)++rolled;
      if(margin>.18f && v.position.y<-.25f)++interior;
    }
    Check(rolled>=200 && interior>=350,"Missing rolled hem or inset embroidery coordinates");
  }
  for (const auto& vertex : cloak.vertices) {
    const auto p=vertex.position;
    Check(std::abs(p.x)<=.361f && p.y>=-.821f && p.y<=0 && p.z<0,
      "Resting cloth must stay behind the shoulder seam and above the knees.");
  }
  const rpg::Obstacle stall{{3,-13.3f},1.1f,.4f,.85f,rpg::PropKind::Counter};
  for (const auto& vertex : visual::BuildMesh(visual::Mesh::Canopy).vertices) {
    const auto p=vertex.position;
    Check(std::abs(p.x*2.75f)<stall.CameraHalfX() && std::abs(p.z*1.35f)<stall.CameraHalfZ() &&
      p.y+2.63f<stall.CameraHeight() && p.y+2.63f>2.05f,
      "Canopy geometry must fit the upper camera envelope and clear the open bay.");
  }
  for (const auto& vertex : visual::BuildMesh(visual::Mesh::Arch).vertices) {
    const auto p=vertex.position;
    Check(std::abs(p.x)<=.5f && p.y>=0 && p.y<=.5f && std::abs(p.z)<=.5f,
      "Reusable masonry arch must stay inside its authored landmark bounds.");
    Check(std::hypot(p.x,p.y)>=.359f,"Arch masonry must not fill its intended opening.");
  }
  for (const auto& vertex : visual::BuildMesh(visual::Mesh::Foliage).vertices) {
    const auto p=vertex.position;
    Check(std::hypot(p.x,p.z)<.6f && std::abs(p.y)<.5f,
      "Leaf crowns exceed the tree camera envelope at their authored scale.");
    Check(.30f+p.y*.65f>=0,"Shrub leaves penetrate the gameplay floor.");
  }
  for (const auto& vertex : visual::BuildMesh(visual::Mesh::Grass).vertices)
    Check(vertex.position.y>=0 && vertex.position.y<.5f && std::hypot(vertex.position.x,vertex.position.z)<.35f,
      "Grass must fit its placement clearance and remain above ground.");
  // Check pose outcomes across the whole gait/attack envelope, including malformed input.
  const auto length=[](XMFLOAT3 a,XMFLOAT3 b) { return XMVectorGetX(XMVector3Length(XMLoadFloat3(&a)-XMLoadFloat3(&b))); };
  for (bool shield : {false,true}) for (int step=0;step<=40;++step) for (int attack=0;attack<=20;++attack) {
    const auto pose=BuildCharacterPose(attack/20.f,step/20.f-1,shield);
    for (int side=0;side<2;++side) {
      const auto& arm=pose.arms[side]; const auto& leg=pose.legs[side];
      Check(Finite(arm.root) && Finite(arm.joint) && Finite(arm.end) && Finite(leg.joint) && Finite(leg.end),"Non-finite animated joints.");
      Check(std::abs(length(arm.root,arm.joint)-CharacterPose::upperArm)<.0001f &&
        std::abs(length(arm.joint,arm.end)-CharacterPose::forearm)<.0001f,"Attack pose stretches the arm.");
      Check(std::abs(length(leg.root,leg.joint)-CharacterPose::thigh)<.0001f &&
        std::abs(length(leg.joint,leg.end)-CharacterPose::shin)<.0001f,"Walking pose stretches the leg.");
      Check(leg.end.y>=.17f-.0001f && leg.joint.z>-.12f,"Foot penetrates ground or knee bends backward.");
    }
    Check(std::abs(length(pose.weaponDirection,{0,0,0})-1)<.0001f,"Weapon attachment direction must be normalized.");
    const float tipY=pose.arms[1].end.y+pose.weaponDirection.y*.96f;
    Check(tipY>.1f,"Resting blade penetrates the floor.");
  }
  const auto neutral=BuildCharacterPose(0,0,false);
  Check(std::abs(neutral.legs[0].joint.x+neutral.legs[1].joint.x)<.0001f &&
    length(neutral.legs[0].end,{-CharacterPose::standingHalfWidth,.17f,0})<.0001f &&
    length(neutral.legs[1].end,{CharacterPose::standingHalfWidth,.17f,0})<.0001f,
    "Neutral pose must retain its symmetric planted stance.");
  for (float invalid : {std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity(),-100.f,100.f}) {
    const auto pose=BuildCharacterPose(invalid,invalid,true);
    Check(Finite(pose.arms[1].end) && Finite(pose.legs[0].joint) && Finite(pose.weaponDirection),"Pose inputs must sanitize safely.");
  }
  const auto terrain=visual::BuildMesh(visual::Mesh::Terrain);
  const auto ridge=visual::BuildMesh(visual::Mesh::Ridge);
  for(const auto& vertex:ridge.vertices) {
    const auto p=vertex.position;
    Check(p.x*p.x+p.z*p.z<=1.001f && p.y>=-.701f && p.y<=1.001f,"Ridge must stay in its culling/placement envelope");
    if(p.y>=0) Check(std::abs(p.y-visual::RidgeHeight(p.x,p.z))<.001f,"Ridge geometry and tree grounding must use the same profile");
  }
  for(int x=-120;x<=120;x+=6) for(int z=-128;z<=128;z+=8)
    Check(Covers(terrain,{float(x),0,float(z)}),"Hole in playable heightfield");
  // The mainland mesh extends one cell past the playable boundary.
  // In the northern apron WorldMap already selects the offshore floor.
  // Validate that surface separately, and still test every soil triangle.
  const auto terrainError=[](XMFLOAT3 p) {
    const float ground=rpg::terrain::Height(p.x,p.z);
    const float floor=rpg::WorldMap::Height({p.x,p.z});
    if(p.z>rpg::terrain::halfDepth)
      Check(floor==rpg::WorldMap::quayFloor,"Offshore feet left the quay surface");
    else
      Check(floor>=ground && (floor==ground || rpg::platform::Contains(p.x,p.z)),
            "Unexpected height outside raised structure");
    return std::abs(p.y-ground);
  };
  for(const auto& v:terrain.vertices)
    Check(terrainError(v.position)<.0001f && v.normal.y>0,"Terrain vertex differs from physical soil");
  float maximumFloorError=0;
  for(std::size_t i=0;i<terrain.indices.size();i+=3) {
    const auto a=terrain.vertices[terrain.indices[i]].position,b=terrain.vertices[terrain.indices[i+1]].position,c=terrain.vertices[terrain.indices[i+2]].position;
    const XMFLOAT3 p{a.x*.2f+b.x*.3f+c.x*.5f,a.y*.2f+b.y*.3f+c.y*.5f,a.z*.2f+b.z*.3f+c.z*.5f};
    maximumFloorError=std::max(maximumFloorError,terrainError(p));
  }
  std::cout<<"Maximum triangulated floor error (m): "<<maximumFloorError<<'\n';
  Check(maximumFloorError<.0001f,"Physics must interpolate the actual rendered triangle within 0.1 mm at province-scale coordinates");
  const auto cliff=visual::BuildMesh(visual::Mesh::Cliff);
  for(std::size_t i=0;i<cliff.vertices.size()/2;++i) {
    const auto p=cliff.vertices[i].position;
    Check(std::abs(p.y-rpg::terrain::Height(p.x,p.z))<.0001f && (std::abs(p.x)==122 || std::abs(p.z)==130),"Cliff does not meet the heightfield rim");
  }
  XMFLOAT4X4 camera;
  XMStoreFloat4x4(&camera,XMMatrixPerspectiveFovLH(XM_PIDIV2,1,1,20));
  Check(visual::VisibleSphere({0,0,5},.5f,camera),"Visible object was culled.");
  Check(visual::VisibleSphere({5.3f,0,5},.5f,camera),"Object intersecting the frustum edge was culled.");
  Check(!visual::VisibleSphere({0,0,-5},.5f,camera),"Object behind the camera was retained.");
  Check(!visual::VisibleSphere({0,0,30},.5f,camera),"Object beyond the far plane was retained.");
  Check(!visual::VisibleSphere({20,0,5},.5f,camera),"Object outside the side plane was retained.");
  const visual::Frustum receivers(camera);
  XMFLOAT4X4 world;
  XMStoreFloat4x4(&world,XMMatrixTranslation(6,0,5));
  Check(!receivers.VisibleBox({0,0,0},{.1f,4,.1f},world),"Tall offscreen scenery was retained");
  Check(receivers.VisibleBox({-1,0,0},{.1f,4,.1f},world),"Offset mesh origin ignored");
  XMStoreFloat4x4(&world,XMMatrixScaling(1,-2,1)*XMMatrixRotationZ(.6f)*XMMatrixTranslation(6,0,5));
  Check(receivers.VisibleBox({0,0,0},{.1f,4,.1f},world),"Rotated mirrored silhouette clipped");
  for(const auto focus:{XMFLOAT3{0,0,0},XMFLOAT3{-96,7,108},XMFLOAT3{71,-5,-110}}) {
    const auto detail=visual::ShadowProjections(focus)[1];
    const visual::DetailCoverage coverage(detail);
    Check(coverage.ContainsCaster(focus,1)&&!coverage.ContainsCaster(focus,3.8f),"Cascade filter margin");
    const auto inverse=XMMatrixInverse(nullptr,XMLoadFloat4x4(&detail));
    const auto fromLight=[&](float x,float y,float z) {
      XMFLOAT3 result;
      XMStoreFloat3(&result,XMVector3TransformCoord(XMVectorSet(x,y,z,1),inverse));
      return result;
    };
    Check(coverage.ReceiverSafe(focus,3)&&!coverage.ContainsCaster(fromLight(.34f,0,.5f),.1f),
          "Full-detail core confused with its blend band");
    for(float z:{-.01f,1.01f})for(float x:{-.39f,.39f})for(float y:{-.39f,.39f}) {
      const auto outside=fromLight(x,y,z);
      Check(!coverage.ReceiverSafe(outside,.1f),"Depth fallback missed a receiver");
      XMStoreFloat4x4(&world,XMMatrixTranslation(outside.x,outside.y,outside.z));
      Check(!coverage.RigidReceiverSafe({},{1,1,1},world),"Depth fallback missed rigid scenery");
    }
  }
  Check(receivers.IntersectsSweep({0,0,-5},.5f,{0,0,1}),"Offscreen shadow reaching a visible receiver was culled.");
  Check(receivers.IntersectsSweep({5.3f,0,5},.5f,{1,0,0}),"Grazing sphere was clipped as a point.");
  Check(!receivers.IntersectsSweep({0,0,-5},.5f,{0,0,-1}),"Light travels away from every receiver.");
  Check(!receivers.IntersectsSweep({30,0,1},.5f,{0,0,1}),"Side entry occurs beyond the far plane.");
  Check(!receivers.IntersectsSweep({0,0,-5},.5f,{1,0,0}),"Ray parallel to near plane was retained.");
  std::size_t textureBytes=visual::shadowSize*visual::shadowSize*4*visual::shadowLayers;
  Check(visual::BuildMaterialLayer(visual::Material::Leather,128)!=
    visual::BuildMaterialLayer(visual::Material::Cloth,128),"Leather must not reuse cloth weave");
  Check(visual::BuildMaterialLayer(visual::Material::Hair,128)!=
    visual::BuildMaterialLayer(visual::Material::Cloth,128),"Hair must not reuse cloth weave");
  for (unsigned layer=0;layer<static_cast<unsigned>(visual::Material::Count);++layer) {
    const auto pixels=visual::BuildMaterialLayer(static_cast<visual::Material>(layer),visual::materialSize);
    Check(pixels.size()==visual::materialSize*visual::materialSize*4,"Material upload dimensions are invalid.");
    Check(pixels==visual::BuildMaterialLayer(static_cast<visual::Material>(layer),visual::materialSize),
      "Procedural materials must be deterministic.");
    int relief=0;
    for (std::size_t i=0;i<pixels.size();i+=4) {
      Check(pixels[i+3]>=64,"Packed roughness must keep subpixel highlights broad enough to filter.");
      relief+=std::abs(int(pixels[i+1])-128)+std::abs(int(pixels[i+2])-128);
      if (layer==unsigned(visual::Material::Plain) || layer==unsigned(visual::Material::Glow))
        Check(pixels[i]==255 && pixels[i+1]==128 && pixels[i+2]==128,"Plain/glow layers must retain a neutral surface.");
    }
    if (layer==unsigned(visual::Material::Stone) || layer==unsigned(visual::Material::Wood) || layer==unsigned(visual::Material::Roof))
      Check(relief>1000,"Authored hard surfaces must contain a usable relief signal.");
    for (unsigned size=visual::materialSize;size;size/=2) textureBytes+=size*size*4;
  }
  for (unsigned size=terrainSurfaceSize;size;size/=2) textureBytes+=size*size*4;
  Check(textureBytes<11*1024*1024,"Materials, ground weights and both shadow maps exceeded the 11 MiB budget.");
  std::cout << "PASS: mesh topology, fixed-length poses, floor coverage, joined boundary and resource budgets. Mesh bytes: "<<bytes<<"; triangles: "<<triangles<<"\n";
}
