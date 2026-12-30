#include "engine/CreatorArt.h"
#include "game/CharacterView.h"
#include "game/Portraits.h"
#include "game/CharacterPose.h"
#include "game/CharacterRig.h"
#include "game/HandPose.h"
#include "game/WeaponVisual.h"
#include "game/ClassClothing.h"
#include "game/CampaignGear.h"
#include "game/ArmorPose.h"
#include "game/MantleFit.h"
#include "engine/Renderer.h"
#include <cmath>
#include <algorithm>
namespace {
// Rest the pads on the cover or let the fingers hang in a loose cascade.
// Angles are absolute in the palm frame. Reuse the solved bone lengths.
void RestingFingers(HandPose& hand,float hold,float pressure,visual::Mesh layer) {
  using namespace DirectX;
  const bool book=layer==visual::Mesh::SurveyorCase || layer==visual::Mesh::ArchivistLedger;
  const bool herbs=layer==visual::Mesh::HerbalistSatchel;
  constexpr float hanging[4][3]={
    {.134f,.461f,.693f},{.192f,.632f,.867f},{.263f,.774f,1.033f},{.282f,.826f,1.087f}};
  constexpr float carrying[4][3]={
    {.198f,.682f,.914f},{.349f,.948f,1.245f},{.475f,1.178f,1.505f},{.627f,1.418f,1.889f}};
  const float mirror=hand.mirrored?-1.f:1.f;
  for(unsigned f=0;f<4;++f) {
    auto& joints=hand.fingers[f].joints;
    const auto original=joints;
    // One finger lies along the strap while the others hook under the welt.
    const float hook=book?0.f:hold;
    const float fan=mirror*(float(f)-1.35f)*(.016f+.012f*hold+.036f*hook);
    for(unsigned b=0;b<3;++b) {
      constexpr float rim[4][3]={{-.06f,.35f,.75f},{.38f,1.08f,1.66f},{.72f,1.56f,1.94f},{.82f,1.83f,2.16f}};
      constexpr float pinch[4][3]={{.138f,.625f,.956f},{.17f,.596f,.997f},{.445f,1.245f,1.613f},{.54f,1.456f,1.835f}};
      const float bend=hanging[f][b]+hold*(carrying[f][b]-hanging[f][b])+
        hook*((herbs?pinch:rim)[f][b]-carrying[f][b])+hook*(herbs?.16f+.124f*b:.02f)+pressure*(.061f+.053f*b);
      const auto segment=XMLoadFloat3(&original[b+1])-XMLoadFloat3(&original[b]);
      const auto direction=XMVector3Normalize(XMVectorSet(-fan,std::cos(bend),std::sin(bend),0));
      XMStoreFloat3(&joints[b+1],XMLoadFloat3(&joints[b])+direction*XMVector3Length(segment));
    }
  }
  // The relaxed thumb follows the index. Oppose the pad behind the edge
  // when the other four fingers support a strap or a bound volume.
  auto& thumb=hand.fingers[4].joints;
  const auto original=thumb;
  const XMFLOAT3 loose[]={{mirror*.41f,.84f,.38f},{mirror*.14f,.89f,.43f},{-mirror*.19f,.86f,.47f}};
  const XMFLOAT3 brace[]={{mirror*.24f,.35f,.91f},{-mirror*.21f,.57f,.79f},{-mirror*.61f,.75f,.26f}};
  const XMFLOAT3 spine[]={{mirror*.24f,.34f,.91f},{-mirror*.14f,.58f,.80f},{-mirror*.34f,.91f,.22f}};
  for(unsigned b=0;b<3;++b) {
    const auto length=XMVector3Length(XMLoadFloat3(&original[b+1])-XMLoadFloat3(&original[b]));
    const XMFLOAT3 pinch[]={{mirror*.12f,.42f,.89f},{-mirror*.276f,.726f,.64f},{-mirror*.45f,.86f,.12f}};
    const auto axis=XMVectorLerp(XMLoadFloat3(&loose[b]),XMLoadFloat3(book?&spine[b]:herbs?&pinch[b]:&brace[b]),hold);
    XMStoreFloat3(&thumb[b+1],XMLoadFloat3(&thumb[b])+length*XMVector3Normalize(axis));
  }
}
// Project the solved knee and hip into the actual hanging frame. This is a
// render-time envelope only. Repeated camera and depth passes cannot add energy.
void FitMantle(visual::BodyPalette& palette,const CharacterPose& pose,float seam,bool guard) {
  using namespace DirectX;
  static_assert(animation::cloakLinks+1==RPG_SKIN_DRAPE_COUNT);
  static_assert(RPG_SKIN_DRAPE_WIDTH==5);
  const auto origin=pose.UpperPoint({0,1.49f,seam});
  const auto local=XMMatrixTranslation(-origin.x,-origin.y,-origin.z)*
    XMMatrixTranspose(XMMatrixRotationRollPitchYaw(pose.upperPitch+.068f,pose.upperYaw,pose.upperRoll));
  std::array<XMFLOAT3,2> hip{},knee{};
  for(int k=0;k<2;++k) {
    XMStoreFloat3(&hip[k],XMVector3TransformCoord(XMLoadFloat3(&pose.legs[k].root),local));
    XMStoreFloat3(&knee[k],XMVector3TransformCoord(XMLoadFloat3(&pose.legs[k].joint),local));
    // The calf can pass behind the thigh at the top of recovery. Pack
    // the actual boot pivot, including yaw, sole flex and terrain bank.
    const auto heel=pose.FootPoint(k,{0,-.102f,-.060f});
    const auto ankle=XMVector3TransformCoord(XMLoadFloat3(&pose.legs[k].end),local);
    auto& leg=palette.joints[visual::cloakLegSlot+k];
    XMStoreFloat4x4(&leg,XMMATRIX(
      XMVectorSetW(XMLoadFloat3(&hip[k]),.134f),
      XMVectorSetW(XMLoadFloat3(&knee[k]),guard?.103f:.089f),
      XMVectorSetW(ankle,.083f),
      XMVectorSetW(XMVector3TransformCoord(XMLoadFloat3(&heel),local),.074f)));
  }
  const auto sheet=mantle::Fit(pose,guard,hip,knee);
  for(int row=0;row<mantle::rows;++row)for(int col=0;col<mantle::columns;++col) {
    const unsigned index=row*RPG_SKIN_DRAPE_WIDTH+col;
    const auto& d=sheet[row][col];
    auto& target=palette.joints[visual::drapeSlot+index/4].m[index%4];
    target[0]=d.x;target[1]=d.y;target[2]=d.z;target[3]=0;
  }
}
}
CharacterOutfit CharacterOutfit::Trainer() {
  CharacterOutfit outfit;
  outfit.face=HumanFace::Broad;outfit.appearance={0,1,0};
  outfit.workwear=visual::Mesh::EmberCoatLight;
  outfit.gloves=true;
  return outfit;
}
CharacterOutfit CharacterOutfit::Resident(unsigned i) {
  using M=visual::Mesh;
  constexpr std::array<M,residentAppearances.size()> work{{
    M::WardenTabard,M::SurveyorCase,M::ArchivistLedger,M::HunterHarness,M::KeeperStoleLight,
    M::MarshalBaldric,M::SurveyorCase,M::KeeperStoleLight,M::CaptainGorget,M::StewardApron,
    M::SawyerHarness,M::HerbalistSatchel,M::HunterHarness,M::HerbalistSatchel,M::QuarryApron}};
  CharacterOutfit outfit;
  if(i>=work.size())return outfit;
  outfit.face=residentAppearances[i].face;outfit.appearance=residentAppearances[i].colors;
  outfit.weapon=i==0 || i==12;outfit.armor=i==0 || i==12;outfit.cloak=i<9 || i==11 || i==12;outfit.helm=i==0 || i==14;
  outfit.classId=i==0?rpg::ClassId::Paladin:i==1 || i==12?rpg::ClassId::Scout:i==9 || i==10 || i==14?rpg::ClassId::Warrior:rpg::ClassId::Mage;
  // Dye the base cloth only. Keep the original skin, hair, metal and trim.
  constexpr std::array<int,residentAppearances.size()> dyes{{0,3,4,2,3,3,1,2,1,4,0,2,0,1,3}};
  outfit.appearance.dye=dyes[i];
  outfit.workwear=work[i];
  return outfit;
}
CharacterOutfit CharacterOutfit::From(const rpg::Inventory& inventory,rpg::ClassId id,rpg::Appearance look) {
 return {rpg::DescribeItem(inventory.Worn(rpg::GearSlot::Chest)).armor>0,
  inventory.Rated(inventory.Worn(rpg::GearSlot::Weapon)).quality>=rpg::Quality::Uncommon,
  inventory.Worn(rpg::GearSlot::Weapon)!=rpg::Item::None,inventory.Worn(rpg::GearSlot::Chest)!=rpg::Item::None,
  inventory.Worn(rpg::GearSlot::Legs)!=rpg::Item::None,inventory.Worn(rpg::GearSlot::Feet)!=rpg::Item::None,
  !look.hideHelm && inventory.Worn(rpg::GearSlot::Head)!=rpg::Item::None,inventory.Worn(rpg::GearSlot::Offhand)!=rpg::Item::None,
  inventory.Worn(rpg::GearSlot::Shoulders)!=rpg::Item::None,inventory.Worn(rpg::GearSlot::Hands)!=rpg::Item::None,
  inventory.Worn(rpg::GearSlot::Waist)!=rpg::Item::None,!look.hideCloak && inventory.Worn(rpg::GearSlot::Back)!=rpg::Item::None,id,look,HumanFace::Player,
  look.sex==rpg::Sex::Female?visual::BodyModel::Female:visual::BodyModel::Male,
  {inventory.Worn(rpg::GearSlot::Weapon),inventory.Worn(rpg::GearSlot::Chest),inventory.Worn(rpg::GearSlot::Waist),
   inventory.Worn(rpg::GearSlot::Shoulders),inventory.Worn(rpg::GearSlot::Offhand),inventory.Worn(rpg::GearSlot::Back)}};
}
PreparedCharacter PrepareCharacter(float swing,float gait,CharacterOutfit outfit,animation::Sample dynamics) {
    const auto form=rpg::WeaponFor(outfit.classId).form;
    const bool oldStyle=oldstyle::Focused(outfit.classId);
    const bool guard=outfit.classId==rpg::ClassId::Warrior;
    const bool bow=outfit.classId==rpg::ClassId::Scout && outfit.weapon;
    if(oldStyle && !dynamics.authoredGait && swing==0 && dynamics.attackSeconds<0) {
      dynamics.authoredGait=true;dynamics.authoredBlend=1;
      dynamics.authoredEquipment=!outfit.weapon?playerclips::Equipment::None:bow?playerclips::Equipment::Bow:guard?playerclips::Equipment::Sword:playerclips::Equipment::Staff;
    }
    auto pose=BuildCharacterPose(swing,gait,outfit.shield,dynamics,form,outfit.model);
    // Keep the fingers outside the satchels. The free hand can rest
    // against the belt or the upper strap while the other arm hangs.
    using M=visual::Mesh;
    const bool instructor=guard && outfit.weapon && !outfit.shield && outfit.workwear==M::EmberCoatLight;
    if((!outfit.weapon || instructor) && outfit.face!=HumanFace::Player && outfit.workwear!=M::Count &&
       dynamics.travel<.18f && dynamics.air<1 && dynamics.attackSeconds<0 && swing==0) {
      const auto job=outfit.workwear;
      const bool books=job==M::SurveyorCase || job==M::ArchivistLedger;
      const bool keeper=job==M::KeeperStoleLight || job==M::KeeperStole;
      const bool pouch=job==M::HerbalistSatchel || job==M::HunterHarness;
      const bool rest=job==M::CaptainGorget;
      const float lift=.012f*dynamics.breath;
      // Curl the relaxed fingers around the book edge or the top strap.
      // Keep the wrist frame shared by body skinning and the detailed hand.
      const bool worker=job==M::SawyerHarness || job==M::StewardApron || job==M::QuarryApron;
      const float settle=animation::SmoothStep(1.f-dynamics.travel/.18f)*(1-animation::Unit(dynamics.air))*
                         (instructor?(1-animation::Unit(dynamics.hit))*(1-animation::Unit(dynamics.action.open)):1.f);
      const float curl=books?.51f:pouch?.60f:rest?.57f:worker?.44f:.49f;
      pose.freeHandCurl+=(curl-pose.freeHandCurl)*settle;
      // Let the shoulders follow the loaded side. Keep the rigged palm
      // targets relative to the same chest space as the satchel and book.
      const auto prior=pose;
      const bool saw=job==M::SawyerHarness;
      const bool herbs=job==M::HerbalistSatchel;
      const float lean=books?-.034f:pouch?.032f:worker?(saw?.037f:-.028f):keeper?.019f:-.025f;
      // Offset the relaxed foot in the character's ground plane before
      // solving the pelvis. Never move a contact set by the terrain solver.
      if(!dynamics.feetActive && dynamics.departure<=0 && dynamics.air<=0) {
        const float reach=instructor?.081f:books?.056f:worker?(saw?-.074f:.043f):keeper?-.033f:herbs?.069f:-.052f;
        const float spread=instructor?.029f:worker?.024f:books?-.015f:keeper?-.009f:pouch?.012f:.006f;
        for(unsigned i=0;i<2;++i) {
          const float side=i?1.f:-1.f;
          pose.legs[i].end.z+=side*reach*settle;
          pose.legs[i].end.x+=side*spread*settle;
          pose.footYaw[i]+=side*settle*(side*lean<0?.126f:.042f);
        }
      }
      pose.ShiftStance(settle*lean);
      // Eyes and face stay in their original head frame. Turn the complete
      // attachment toward the work, with a counterturn for the shoulder.
      const float glance=books?(job==M::ArchivistLedger?-.16f:.134f):herbs?.127f:
        worker?(saw?-.184f:.173f):keeper?-.11f:pouch?.18f:.113f;
      pose.headYaw+=settle*(glance+.013f*dynamics.breath);
      pose.headPitch+=settle*(books?.168f:herbs?.203f:worker?.099f:rest?.012f:.069f);
      // A book is cradled on the forearm, a loaded strap weighs down
      // the other shoulder. Keep the torso and all sewn gear in one frame.
      const bool quarry=job==M::QuarryApron;
      const float slant=books?.073f:herbs?-.068f:pouch?-.047f:saw?-.070f:
                        quarry?.062f:worker?.041f:keeper?-.023f:.027f;
      pose.upperRoll+=settle*slant;
      pose.upperPitch+=settle*(books?.067f:saw?.090f:quarry?.048f:worker?.074f:rest?-.021f:.015f);
      pose.upperYaw+=settle*(instructor?-.144f:books?-.155f:pouch?.107f:saw?.159f:quarry?-.162f:worker?-.094f:.035f);
      for(unsigned i=0;i<2;++i) {
        const float sign=i?1.f:-1.f;
        auto& root=pose.arms[i].root;
        const DirectX::XMFLOAT3 clavicle{sign*.198f,1.43f,.008f};
        const auto oldPoint=prior.UpperPoint(clavicle),newPoint=pose.UpperPoint(clavicle);
        root.x+=newPoint.x-oldPoint.x;root.y+=newPoint.y-oldPoint.y;root.z+=newPoint.z-oldPoint.z;
        if(instructor && i==1) {
          // Carry the complete sword arm by its clavicle displacement.
          // Preserve the authored wrist, grip socket and blade orientation.
          const auto carry=[&](DirectX::XMFLOAT3& q) {
            q.x+=newPoint.x-oldPoint.x;q.y+=newPoint.y-oldPoint.y;q.z+=newPoint.z-oldPoint.z;
          };
          carry(pose.arms[i].joint);
          carry(pose.arms[i].end);
          if(pose.hasGripSocket)carry(pose.weaponGrip);
          continue;
        }
        DirectX::XMFLOAT3 hand{sign*(pouch?.321f:.294f),root.y-.542f+sign*.012f,root.z+.082f+lift+sign*.024f};
        if(books && i==0)hand=pose.UpperPoint({job==M::ArchivistLedger?-.116f:-.146f,1.112f+lift*.38f,.272f});
        if(keeper && i==0)hand=pose.UpperPoint({-.267f,.923f+lift,.145f});
        if(job==M::MarshalBaldric && i==0)hand=pose.UpperPoint({-.251f,.982f,.11f});
        // The belt carries the hatchet. Move the free hand to the
        // diagonal strap, clear of its hanging handle.
        if(saw && i==1)hand=pose.UpperPoint({.189f,1.297f+lift,.224f});
        if(quarry && i==0)hand=pose.UpperPoint({-.252f,.974f+lift,.137f});
        if(instructor)hand=pose.UpperPoint({-.214f,1.017f+lift,.178f});
        if(worker && !quarry && !saw && i==1)hand=pose.UpperPoint({.253f,1.013f+lift,.159f});
        if((pouch || rest) && i==1)hand=pose.UpperPoint({rest?.207f:.105f,rest?.989f:1.157f+lift*.55f,rest?.165f:.241f});
        if(job==M::HerbalistSatchel && i==1)hand=outfit.cloak?
          pose.UpperPoint({.084f,1.14f+lift*.45f,.247f}):
          pose.UpperPoint({.287f,.913f+lift,.122f});
        const auto& old=prior.arms[i].end;
        pose.RestArm(i,{old.x+(hand.x-old.x)*settle,old.y+(hand.y-old.y)*settle,old.z+(hand.z-old.z)*settle});
      }
    }
    return {pose,dynamics};
}
void DrawCharacter(Renderer& renderer,rpg::Vec2 p,float base,float yaw,DirectX::XMFLOAT4 color,float swing,float gait,CharacterOutfit outfit,animation::Sample dynamics,std::uint64_t actor) {
    DrawPreparedCharacter(renderer,p,base,yaw,color,outfit,PrepareCharacter(swing,gait,outfit,dynamics),actor);
}
void DrawPreparedCharacter(Renderer& renderer,rpg::Vec2 p,float base,float yaw,DirectX::XMFLOAT4 color,CharacterOutfit outfit,const PreparedCharacter& prepared,std::uint64_t actor) {
 using namespace DirectX; using M=visual::Mesh; using S=visual::Material;
    const auto stature=renderer.ScaleModel({p.x,base,p.z},visual::ModelScale(outfit.model));
    const bool petite=outfit.model==visual::BodyModel::Female;
    const float fittingWidth=petite?.80f:1.f;
    const auto form=rpg::WeaponFor(outfit.classId).form;
    const bool guard=outfit.classId==rpg::ClassId::Warrior;
    const bool oldStyle=oldstyle::Focused(outfit.classId);
    const bool bow=outfit.classId==rpg::ClassId::Scout && outfit.weapon;
    const auto classPaint=oldstyle::Paint(outfit.classId,outfit.appearance);
    const auto& pose=prepared.pose;
    const auto& dynamics=prepared.dynamics;
    const bool playerFace=outfit.face==HumanFace::Player;
    const bool resident=!playerFace && outfit.workwear!=M::Count;
    const bool warden=resident && outfit.workwear==M::WardenTabard && outfit.armor;
    const auto& look=outfit.appearance;
    const auto tone=playerFace?rpg::portrait::Color(look,rpg::Appearance::Skin):rpg::skinTones[look.skin];
    const auto hairColor=[&](rpg::Appearance::Pigment area) {
      const auto hair=playerFace?rpg::portrait::Color(look,area):rpg::hairColors[look.hair];
      const float silver=playerFace?look.silver*.01f:0;
      return XMFLOAT4{hair.r+(.62f-hair.r)*silver,hair.g+(.63f-hair.g)*silver,hair.b+(.61f-hair.b)*silver,1};
    };
    // Scalp hair uses the pigment at the root. The shader distributes silver
    // over individual locks. Facial hair has its own, independent swatches.
    const auto pigment=playerFace?rpg::portrait::Color(look,rpg::Appearance::Hair):rpg::hairColors[look.hair];
    const XMFLOAT4 hairTint{pigment.r,pigment.g,pigment.b,playerFace?1-look.silver*.01f:1.f};
    const XMFLOAT4 skin{tone.r,tone.g,tone.b,1},leather{.20f,.14f,.095f,1},steel{.52f,.59f,.61f,1};
    const XMFLOAT4 blade=outfit.rewardWeapon?XMFLOAT4{.76f,.67f,.42f,1}:steel;
    const auto point=[&](float x,float h,float z) -> XMFLOAT3 {
      return {p.x+std::cos(yaw)*x+std::sin(yaw)*z,base+h,p.z-std::sin(yaw)*x+std::cos(yaw)*z};
    };
    const auto world=[&](XMFLOAT3 local) { return point(local.x,local.y,local.z); };
    if(resident && outfit.boots) {
      const float scale=visual::ModelScale(outfit.model);
      std::array<XMFLOAT3,4> sole{};
      for(unsigned i=0;i<2;++i)for(unsigned j=0;j<2;++j) {
        const auto q=pose.FootPoint(i,{0,-.168f,j?.176f:-.064f});
        sole[2*i+j]=world({q.x*scale,q.y*scale,q.z*scale});
      }
      renderer.AddSoleContacts(sole);
    }
    const auto upper=[&](XMFLOAT3 local) { return world(pose.UpperPoint(local)); };
    const auto part=[&](M mesh,float x,float h,float z,XMFLOAT3 scale,XMFLOAT4 tint,S material,unsigned maxDetail=2) {
      renderer.DrawMesh(mesh,upper({x,h,z}),scale,tint,material,yaw+pose.upperYaw,pose.upperPitch,visual::ShadowMode::Cast,pose.upperRoll,maxDetail);
    };
    // Skin, eyes, hair and helmet remain one frozen assembly on the corrected
    // neck attachment; lowering only the skin would detach facial features.
    const auto headTransform=pose.HeadAttachmentTransform(guard || petite || outfit.face==HumanFace::Player)*XMMatrixRotationY(yaw)*XMMatrixTranslation(p.x,base,p.z);
    const auto actorTransform=XMMatrixRotationY(yaw)*XMMatrixTranslation(p.x,base,p.z);
    const auto head=[&](M mesh,float x,float h,float z,XMFLOAT3 scale,XMFLOAT4 tint,S material,float roll=0.f,unsigned maxDetail=3) {
      const unsigned detail=maxDetail==3?(mesh==M::Feature?1u:2u):maxDetail;
      renderer.DrawMeshTransformed(mesh,XMMatrixScaling(scale.x,scale.y,scale.z)*XMMatrixRotationZ(roll)*
        XMMatrixTranslation(x,h,z)*headTransform,tint,material,mesh==M::Feature?visual::ShadowMode::None:visual::ShadowMode::Cast,detail);
    };
    const bool vestments=clothing::Vestments(outfit);
    const bool tailored=oldStyle || vestments || warden;
    const float bracerEnd=(guard || warden)?.83f:outfit.classId==rpg::ClassId::Scout?.76f:.52f;
    const auto cut=warden?atlas::Cut::Warrior:vestments?atlas::Cut::Priest:oldStyle?atlas::Cut(oldstyle::Index(outfit.classId)):atlas::Cut::Count;
    auto palette=BuildCharacterRig(pose,outfit,color);
    const bool wearsTassets=playerFace && guard && oldStyle && outfit.armor &&
                            outfit.belt && outfit.trousers && outfit.tunic;
    std::array<armor::TassetFrames,2> tassets{};
    if(wearsTassets)for(unsigned side=0;side<2;++side) {
      tassets[side]=armor::Tasset(pose,side,petite,dynamics.tassetSwing[side].angle);
      palette.normals[visual::drapeSlot+side]=armor::TassetContact(tassets[side]);
    }
    if(warden || (playerFace && guard && outfit.armor && outfit.shoulders)) {
      // The solid upper shell follows the humerus, not the wrist. The
      // shader seats the padded sleeve under both rolled edges.
      const auto& a=pose.arms[0];
      const auto& b=pose.arms[1];
      const float radius=.056f*fittingWidth;
      palette.normals[visual::contactSlot+1]={
        a.joint.x,a.joint.y,a.joint.z,radius,a.root.x,a.root.y,a.root.z,.217f,
        b.joint.x,b.joint.y,b.joint.z,radius,b.root.x,b.root.y,b.root.z,.217f};
    }
    if(warden || (playerFace && tailored && outfit.gloves)) {
      // The cuff and its underlayer must use the same posed axis, including
      // during pronation. Spare human normal rows hold two endpoint pairs.
      const auto& a=pose.arms[0];
      const auto& b=pose.arms[1];
      const float radius=.039f*fittingWidth,length=CharacterPose::forearm*bracerEnd;
      palette.normals[visual::contactSlot]={
        a.end.x,a.end.y,a.end.z,radius,a.joint.x,a.joint.y,a.joint.z,length,
        b.end.x,b.end.y,b.end.z,radius,b.joint.x,b.joint.y,b.joint.z,length};
    }
    const float seam=playerFace?(petite?-.105f:-.117f):(guard || warden?-.105f:-.19f);
    if(playerFace&&outfit.cloak&&pose.mantle.active)FitMantle(palette,pose,seam,guard);
    if(palette.deformation.z>0 && pose.mantle.active && std::isfinite(pose.mantle.flutter) &&
       std::isfinite(pose.mantle.phase) && std::isfinite(pose.mantle.twist)) {
      // The cloth controller belongs to the character, even with the cape
      // unequipped. Store its continuous phase, independent of render time.
      auto& cloth=palette.joints[visual::contactSlot];
      cloth._41=std::clamp(pose.mantle.flutter,0.f,.04f);
      cloth._42=std::sin(pose.mantle.phase);
      cloth._43=std::cos(pose.mantle.phase);
      cloth._44=std::clamp(pose.mantle.twist,-.055f,.055f);
    }
    const auto body=renderer.DrawBody({p.x,base,p.z},yaw,palette,actor,outfit.model,playerFace);
    const auto attachments=renderer.AttachToBody(body);
    // The residents use the same garment weights as the player. Keep
    // their profession-specific apron, harness or ledger on the outside.
    if(resident && outfit.tunic) {
      const auto job=outfit.workwear;
      const bool trade=job==M::QuarryApron || job==M::StewardApron || job==M::SawyerHarness;
      const auto pattern=trade || job==M::HerbalistSatchel?atlas::Cut::Scout:
        job==M::KeeperStoleLight?atlas::Cut::Priest:cut==atlas::Cut::Count?atlas::Cut::Warrior:cut;
      const XMFLOAT4 dyes[]={{.78f,.76f,.71f,1},{.87f,.79f,.68f,1},{.63f,.81f,.66f,1},{.66f,.76f,.82f,1},{.87f,.63f,.55f,1}};
      const auto toneCloth=job==M::HerbalistSatchel && !outfit.cloak?XMFLOAT4{.66f,.49f,.375f,1}:dyes[unsigned(look.dye)%5];
      const auto outer=XMMatrixScaling(1.054f,1.f,1.081f)*actorTransform;
      renderer.DrawAtlasPiece(pattern,atlas::Piece::Tunic,body,outer,toneCloth);
      // Attach the folded collar to the thorax. Its low corners sit over
      // the sleeve caps, leaving their elbow rotation independent.
      const bool field=job==M::HunterHarness || job==M::HerbalistSatchel;
      const bool cleric=job==M::KeeperStole || job==M::KeeperStoleLight;
      const bool cowl=(field && outfit.cloak) || (cleric && (look.dye==3 || job==M::KeeperStole)) || job==M::ArchivistLedger;
      if(cowl) {
        const XMFLOAT4 wool=field?XMFLOAT4{.489f,.514f,.319f,1}:cleric?
          XMFLOAT4{.58f,.206f,.15f,1}:XMFLOAT4{.304f,.374f,.487f,1};
        const auto collar=XMMatrixScaling(field?.803f:.791f,cleric?.766f:.717f,field?.789f:.793f)*
          XMMatrixRotationY(field?.135f:cleric?-.112f:.021f)*XMMatrixTranslation(0,1.459f,.003f);
        const auto mount=collar*pose.UpperTransform()*actorTransform;
        // The turned shoulder cape lies underneath the folded neck and pin.
        // Both edges rise with the sternum through the resting weight shift.
        const XMFLOAT4 broadcloth=field?XMFLOAT4{.49f,.455f,.289f,1}:cleric?
          XMFLOAT4{.68f,.308f,.21f,1}:XMFLOAT4{.338f,.439f,.579f,1};
        renderer.DrawMeshTransformed(M::GothicTippet,mount,broadcloth,S::ArmingCloth);
        renderer.DrawMeshTransformed(M::RoadCowl,mount,wool,S::ArmingCloth);
        // The pin and the compressed wool share their pattern origin and
        // clasp bed. Both follow the sternum through a turn or an inhale.
        const XMFLOAT4 patina=field?XMFLOAT4{.67f,.68f,.53f,1}:cleric?
          XMFLOAT4{1.05f,.94f,.79f,1}:XMFLOAT4{.69f,.94f,1.26f,1};
        renderer.DrawMeshTransformed(M::PilgrimPin,mount,patina,S::ForgedSteel);
      }
      if(outfit.belt) {
        // The new piped panel returns under the clasp. Keep the buckle
        // clear of the folded wool without lifting the entire coat.
        const bool sash=trade || job==M::MarshalBaldric || job==M::EmberCoatLight;
        const bool stole=job==M::KeeperStole || job==M::KeeperStoleLight;
        const float lift=warden || job==M::EmberCoatLight?0.f:job==M::QuarryApron?.038f:sash?.017f:
          job==M::CaptainGorget?.046f:stole?.036f:.025f;
        renderer.DrawGarment(sash?M::CourierSash:M::WayfarerClasp,body,
          XMMatrixTranslation(0,0,lift)*outer,{1,1,1,1},0,0,.8f);
      }
      if(!cowl && (outfit.cloak || job==M::HunterHarness))
        renderer.DrawAtlasPiece(pattern,atlas::Piece::Yoke,body,outer,toneCloth);
    }
    // The trainer's short coat stops at the sash. The long mail skirt
    // belongs to the full cuirass and breaks through ordinary trousers.
    if(tailored && outfit.tunic && !warden && !(resident && outfit.workwear==M::EmberCoatLight)) {
      const bool longCoat=outfit.workwear==M::KeeperStoleLight;
      const auto index=resident && !longCoat && !guard?1u:vestments?2u:oldstyle::Index(outfit.classId);
      const auto fabric=resident?XMFLOAT4{.62f,.58f,.53f,-1}:vestments?clothing::VestmentPaint(outfit):classPaint;
      if(playerFace) {
        // VI cloth carries its own base colours. The old priest undercoat
        // still uses the mage cut and its separate undyed conversion.
        const auto paint=outfit.appearance.dye?fabric:XMFLOAT4{1,1,1,1};
        renderer.DrawAtlasPiece(cut,atlas::Piece::Tunic,body,actorTransform,paint);
        if(outfit.cloak) {
          renderer.DrawAtlasPiece(cut,atlas::Piece::Yoke,body,actorTransform,paint);
          if(cut==atlas::Cut::Warrior) {
            // The metal backing and the existing leather tab share the
            // chest bone. The fur ends and the hanging panel move freely.
            const auto clasp=XMMatrixScaling(.1f,.1f,.1f)*XMMatrixTranslation(0,1.43f,-.21f);
            renderer.DrawMeshTransformed(petite?M::MantleClaspSlim:M::MantleClasp,
              clasp*pose.UpperTransform()*actorTransform,{1,1,1,1},S::WornMetal);
          }
        }
      }
      const float lengths[]={.32f,.35f,.69f};
      const float flexibility=index==2?.8f:index==1?.55f:.35f;
      renderer.DrawGarment(classart::Mesh(classart::Part(unsigned(classart::Part::WarriorSkirt)+index)),body,
        actorTransform,fabric,dynamics.clothSide*flexibility,dynamics.clothBack*flexibility,1-lengths[index]);
    }
    if(tailored || outfit.workwear!=M::Count) {
      for(auto layer:campaignGear::Layers(outfit))if(layer!=M::Count)
        renderer.DrawGarment(layer,body,resident?XMMatrixScaling(1.065f,1.f,1.113f)*actorTransform:actorTransform,
          {1,1,1,1},0,0,.8f);
    }
    // The watch tabard and mantle cover the arming coat. Leave space over
    // the weapon arm for the overlapping crown and two sliding plates.
    if(warden)for(unsigned arm=0;arm<2;++arm) {
      const auto plates=PauldronFrames(pose,arm,arm?.98f:.94f);
      for(unsigned i=0;i<plates.size();++i)
        renderer.DrawMeshTransformed(M(unsigned(M::PauldronCrown)+2*i),
          XMMatrixScaling(.1f,.1f,.1f)*plates[i]*actorTransform,{.86f,.89f,.94f,1},S::WornMetal);
    }
    const auto fittings=clothing::Build(outfit);
    for(unsigned n=0;n<fittings.count;++n) {
      const auto& fitting=fittings.parts[n];
      if(warden)continue;
      // The VI tunic and bound sash replace the legacy coat and its free-standing belt bags.
      if(resident && oldStyle && visual::IsGarmentMesh(fitting.mesh) &&
         !(outfit.armor && fitting.mesh==oldstyle::Mesh(outfit.classId,1)))continue;
      if(tailored && visual::IsGarmentMesh(fitting.mesh)) {
        // Upper fabric and waist fittings use their authored skin weights.
        // Passing no drag keeps breastplates, closures and pouches rigid where
        // their source weights demand it, without twisting the waist with the chest.
        renderer.DrawGarment(fitting.mesh,body,actorTransform,fitting.color,0,0,.8f);
        continue;
      }
      if((oldStyle && fitting.mesh==oldstyle::Mesh(outfit.classId,2)) || (fitting.shoulder && playerFace)) {
        const unsigned arm=fitting.position.x>0?1u:0u;
        if(playerFace) {
          const float side=arm?1.f:-1.f;
          const auto local=fitting.shoulder?XMMatrixTranslation(fitting.position.x-side*.32f,
            fitting.position.y-1.48f,fitting.position.z):XMMatrixIdentity();
          const float fit=petite && tailored?.93f:1.f;
          if(guard && fitting.mesh==M::OldWarriorShoulder) {
            const auto plates=PauldronFrames(pose,arm,fit*fitting.scale.x);
            for(unsigned i=0;i<plates.size();++i)
              renderer.DrawMeshTransformed(M(unsigned(M::PauldronCrown)+i*2),
                XMMatrixScaling(.1f,.1f,.1f)*plates[i]*actorTransform,fitting.color,fitting.material);
            continue;
          }
          const float span=outfit.classId==rpg::ClassId::Scout?1.16f:1.f;
          renderer.DrawMeshTransformed(fitting.mesh,
            XMMatrixScaling(fitting.scale.x*fit*span,fitting.scale.y*fit,fitting.scale.z*fit*span)*local*
            MantleSocket(pose,arm,guard)*actorTransform,fitting.color,fitting.material);
          continue;
        }
        const auto torso=XMMatrixRotationX(pose.upperPitch)*XMMatrixRotationZ(pose.upperRoll)*XMMatrixRotationY(pose.upperYaw);
        const auto direction=XMVector3Normalize(XMVector3TransformNormal(XMLoadFloat3(&pose.arms[arm].joint)-XMLoadFloat3(&pose.arms[arm].root),XMMatrixTranspose(torso)));
        const float side=arm?1.f:-1.f;
        const float roll=side*.55f*std::clamp(std::atan2(std::max(0.f,side*XMVectorGetX(direction)),-XMVectorGetY(direction))-.18f,0.f,1.4f);
        const float pitch=-.25f*XMVectorGetZ(direction);
        // The priest's trim and cloth share a single pivot. Their legacy
        // coordinates used a wider shoulder than the current rig.
        const auto local=fitting.shoulder?XMMatrixTranslation(fitting.position.x-side*.32f,fitting.position.y-1.48f,fitting.position.z):XMMatrixIdentity();
        const float pivot=fitting.shoulder?side*(CharacterPose::shoulderHalfWidth+.018f):fitting.position.x;
        renderer.DrawMeshTransformed(fitting.mesh,XMMatrixScaling(fitting.scale.x,fitting.scale.y,fitting.scale.z)*local*XMMatrixRotationX(pitch)*XMMatrixRotationZ(roll)*
          XMMatrixTranslation(pivot+pose.shoulderOffset[arm].x,1.465f+pose.shoulderOffset[arm].y,pose.shoulderOffset[arm].z)*
          pose.UpperTransform()*actorTransform,fitting.color,fitting.material);
        continue;
      }
      if(fitting.mesh==M::GuardShoulderLeft || fitting.mesh==M::GuardShoulderRight) {
        const unsigned arm=fitting.mesh==M::GuardShoulderLeft?0u:1u;
        renderer.DrawMeshTransformed(fitting.mesh,GuardianShoulderTransform(pose,arm)*actorTransform,
          fitting.color,fitting.material,visual::ShadowMode::Cast,2);
        continue;
      }
      part(fitting.mesh,fitting.position.x,fitting.position.y,fitting.position.z,
        fitting.scale,fitting.color,fitting.material,2);
    }
    if (outfit.belt && !tailored && !resident) {
      part(M::Limb,0,.95f,0,{.55f,.085f,.37f},leather,S::Leather);
      part(M::Box,0,.95f,.19f,{.10f,.075f,.025f},{.67f,.49f,.22f,1},S::Metal);
      for (float side : {-1.f,1.f}) {
        part(M::Torso,side*.245f,.86f,-.10f,{.16f,.22f,.16f},leather,S::Leather);
        part(M::Box,side*.245f,.91f,-.005f,{.15f,.065f,.03f},{.36f,.24f,.13f,1},S::Cloth);
        part(M::Sphere,side*.245f,.90f,.015f,{.025f,.025f,.012f},{.67f,.49f,.22f,1},S::Metal,0);
      }
    }
    if (outfit.cloak) {
      // The cloth already has a rearward drape. Start the seam under the
      // collar and ease out below it to clear the belt during a stride.
      renderer.DrawCloak(upper({0,1.49f,seam}),yaw+pose.upperYaw,pose.upperPitch+(playerFace?.068f:0.f),pose.upperRoll,
        dynamics.clothSide,dynamics.clothBack,guard,
        outfit.pieces.back==rpg::Item::ReefCloak?XMFLOAT4{.22f,.27f,.30f,1}:
        outfit.pieces.back==rpg::Item::TrackerCloak?XMFLOAT4{.39f,.49f,.38f,1}:
        vestments?XMFLOAT4{.70f,.31f,.23f,1}:!oldStyle?XMFLOAT4{1,1,1,1}:
        guard?XMFLOAT4{.62f,.52f,.45f,1}:outfit.classId==rpg::ClassId::Scout?XMFLOAT4{.48f,.68f,.46f,1}:XMFLOAT4{.67f,.48f,.67f,1},
        {pose.mantle.midSide,pose.mantle.midBack,pose.mantle.hemSide,pose.mantle.hemBack},
        pose.mantle.active?XMFLOAT3{pose.mantle.flutter,pose.mantle.phase,pose.mantle.twist}:XMFLOAT3{},
        pose.upperYaw,cut,cut==atlas::Cut::Scout && outfit.belt);
      if(!tailored)for (float side : {-1.f,1.f})
        part(M::Torso,side*.13f,1.49f,.015f,{.12f,.09f,.39f},{.12f,.24f,.36f,1},S::Cloth);
      if(!tailored)part(M::Sphere,0,1.48f,.195f,{.09f,.065f,.03f},{.72f,.54f,.24f,1},S::Metal);
    }
    if (outfit.tunic && !guard && !tailored) {
      const XMFLOAT3 placket[]={{0,1.02f,.15f},{0,1.064f,.16f},{0,1.198f,.183f},{0,1.371f,.175f},{0,1.448f,.145f}};
      for (int i=0;i<4;++i) renderer.DrawMeshBetween(M::Box,
        upper(placket[i]),upper(placket[i+1]),
        .022f,.009f,{.63f,.50f,.25f,1},S::Cloth,{std::sin(yaw),0,std::cos(yaw)});
      part(M::Torso,0,1.51f,0,{.25f,.065f,.24f},leather,S::Leather);
    }
    if (outfit.armor && !guard && !tailored) {
      // Overlapping abdominal lames and fasteners give the cuirass real relief.
      for(int plate=0;plate<3;++plate) {
        const float h=1.04f+plate*.065f;
        part(M::Torso,0,h,.125f,{.43f+plate*.035f,.11f,.095f},steel,S::Metal,1);
        for(float side : {-1.f,1.f})
          part(M::Sphere,side*(.15f+plate*.014f),h+.018f,.17f,{.018f,.018f,.012f},blade,S::Metal,0);
      }
      part(M::Torso,0,1.29f,.18f,{.17f,.22f,.035f},{.68f,.53f,.26f,1},S::Metal);
      part(M::Torso,0,1.29f,.20f,{.09f,.14f,.02f},{.21f,.37f,.43f,1},S::Metal);
    }
    if(guard && outfit.tunic && !oldStyle) {
      part(M::GuardFauld,0,1.03f,0,{1,1,1},{.8f,.86f,.93f,1},S::Metal);
      part(M::Torso,0,1.51f,-.005f,{.25f,.085f,.25f},{.24f,.22f,.17f,1},S::Leather);
    }
    const auto& face=playerFace?pose.expression:dynamics.face;
    const float pain=facial::Unit(face.pain),focus=facial::Unit(face.focus),smile=facial::Unit(face.smile)*(1-pain);
    const bool femaleFace=playerFace && outfit.model==visual::BodyModel::Female;
    const float expressionClosed=std::max(facial::Unit(face.blink),pain*.68f+focus*.16f);
    const float closed=playerFace?.12f+.88f*expressionClosed:expressionClosed;
    renderer.DrawHead(XMMatrixScaling(.265f,.42f,.26f)*XMMatrixTranslation(0,1.71f,.012f)*headTransform,
      skin,closed,smile-pain,femaleFace?M::FemaleHead:FaceHead(outfit.face),playerFace?&outfit.appearance:nullptr);
    if(playerFace) {
      // The brow cards have their own socket in head space. They stay on
      // under helmets and follow the small lift / knit of the expression.
      const float lift=.0012f*smile-.0016f*focus+.0014f*pain;
      const auto socket=[&](float dy){return XMMatrixScaling(.265f,.42f,.26f)*XMMatrixTranslation(0,1.71f+dy,.012f)*headTransform;};
      const auto browTint=hairColor(rpg::Appearance::Brow),beardTint=hairColor(rpg::Appearance::Beard);
      if(look.brows)
        renderer.DrawFacialHair(M(unsigned(M::Brow0)+(femaleFace?6:0)+2*(look.brows-1)),socket(lift),browTint);
      else renderer.DrawFacialHair(femaleFace?M::CreatorBrows2:M::CreatorBrows0,socket(lift),browTint);
      if(!femaleFace && look.beard)
        renderer.DrawFacialHair(M(unsigned(M::Beard0)+2*(look.beard-1)),socket(0),beardTint,smile-pain);
      if(!femaleFace && look.moustache)
        renderer.DrawFacialHair(M(unsigned(M::Moustache0)+2*(look.moustache-1)),socket(0),beardTint,smile-pain);
    }
    if(playerFace?look.hairstyle!=6:!outfit.helm) {
      if(playerFace) {
        // Measured free lengths below the common attachment, in source metres.
        constexpr float lengths[2][6]={{0,0,0,.088f,0,0},{.117f,.198f,.215f,0,.145f,.175f}};
        const auto style=std::clamp(outfit.appearance.hairstyle,0,5);const auto& h=dynamics.hair;
        using Fit=Renderer::HairFit;
        const auto fit=!outfit.helm?Fit::Free:!oldStyle?Fit::OpenHelm:guard?Fit::Steel:Fit::Hood;
        const auto scale=XMMatrixScaling(.265f,.42f,.26f);
        renderer.DrawHair(creator::Hair(femaleFace,style),
          scale*XMMatrixTranslation(0,1.71f,.012f)*headTransform,hairTint,
          lengths[femaleFace][style],XMFLOAT3{h.side,h.lift,-h.back},
          XMFLOAT3{h.tipSide,h.tipLift,-h.tipBack},fit);
      }
      else head(FaceHair(outfit.face),0,playerFace?1.73f:1.71f,.012f,{.265f,playerFace?.48f:.42f,.26f},hairTint,S::Hair);
    }
    // Eye centres come from the study's eyeballs, fitted by the same export
    // transform as the face. The sculpt already includes lips, nose and ears.
    const float eyeX=animation::Signed(face.eyeYaw/.22f)*.003f,eyeY=-animation::Signed(face.eyePitch/.105f)*.002f;
      const bool feminine=outfit.face>=HumanFace::Young && outfit.face<=HumanFace::Elder;
      const XMFLOAT4 irises[]={{.19f,.27f,.25f,1},{.22f,.15f,.07f,1},{.20f,.22f,.23f,1},
        {.15f,.24f,.30f,1},{.27f,.16f,.08f,1},{.23f,.22f,.14f,1}};
      const auto eyeColor=rpg::portrait::Color(look,rpg::Appearance::Iris);
        const auto iris=playerFace?XMFLOAT4{eyeColor.r,eyeColor.g,eyeColor.b,1}:irises[unsigned(outfit.face)<unsigned(HumanFace::Count)?unsigned(outfit.face):0];
    for(float side : {-1.f,1.f}) {
      const float x=side*(.04205f+(playerFace?look.EyeOffset():0)),y=1.78241f,z=.09406f;
      if(playerFace) {
        const auto other=rpg::portrait::Color(look,rpg::Appearance::SecondIris);
        const float mix=side>0?look.heterochromia*.01f:0;
        renderer.DrawEye(XMMatrixScaling(.0307f,.02775f,.0266f)*XMMatrixTranslation(x,y,z)*headTransform,
          {iris.x+(other.r-iris.x)*mix,iris.y+(other.g-iris.y)*mix,iris.z+(other.b-iris.z)*mix},
          {eyeX,eyeY},look.iris,look.pupil);
        continue;
      }
      head(M::Sphere,x,y,z,{.0307f,.02775f,.0266f},{.55f,.56f,.51f,1},S::Plain,0,1);
      // Spherical eye surface and restrained iris/pupil stay behind the lids.
      if(playerFace)head(M::Feature,x+eyeX,y+eyeY,z+.0128f,{.0132f,.0132f,.0016f},{.045f,.038f,.026f,1},S::Plain);
      head(M::Feature,x+eyeX,y+eyeY,z+.0129f,{playerFace?.0122f:.0105f,playerFace?.0122f:.011f,.0017f},iris,S::Plain);
      head(M::Feature,x+eyeX,y+eyeY,z+.014f,{playerFace?.0054f:.0043f,.0055f,.0012f},{.025f,.028f,.025f,1},S::Plain);
      const float browRoll=-side*(.05f+focus*.15f-pain*.12f);
        if(!playerFace)head(M::Feature,x,1.805f-focus*.002f+pain*.002f,.100f,{feminine?.036f:.041f,feminine?.0032f:.0045f,.006f},hairTint,S::Hair,browRoll);
    }
    if (outfit.helm) {
      if((playerFace && (guard || !oldStyle)) || (!playerFace && outfit.workwear!=M::Count)) {
        // Set the brim from the brow line and lift the rear rim clear of the
        // neck. Both metal fits share the lining and the head's pitch pivot.
        const auto mount=XMMatrixTranslation(0,-1.78f,-.012f)*XMMatrixScaling(.842f,.91f,.857f)*
          XMMatrixRotationX(guard?-.067f:-.019f)*XMMatrixTranslation(0,guard?1.824f:1.827f,.019f)*headTransform;
        renderer.DrawMeshTransformed(M(atlas::helmet),mount,guard?classPaint:XMFLOAT4{1.22f,1.12f,.92f,1},S::Count);
      } else if(oldStyle) {
        renderer.DrawMeshTransformed(oldstyle::Mesh(outfit.classId,3),headTransform,classPaint,S::Count);
      } else {
      head(M::Helm,0,1.86f,.012f,{.31f,.21f,.30f},steel,S::Metal);
      head(M::Box,0,1.817f,.15f,{.26f,.035f,.04f},{.72f,.54f,.24f,1},S::Metal);
      head(M::Blade,0,1.99f,0,{.04f,.19f,.16f},{.26f,.38f,.47f,1},S::Cloth);
      for (float side : {-1.f,1.f}) head(M::Torso,side*.13f,1.73f,.075f,{.055f,.18f,.115f},steel,S::Metal);
      }
    }
    // Fixed-length joints prevent the old stretched forearms during a strike.
    for (int i=0;i<2;++i) {
      const float side=i==0?-1.f:1.f;
      const auto& leg=pose.legs[i]; const auto& arm=pose.arms[i];
      const auto knee=world(leg.joint),ankle=world(leg.end);
      const bool coat=outfit.classId==rpg::ClassId::Priest || outfit.classId==rpg::ClassId::Druid ||
        outfit.classId==rpg::ClassId::Mage || outfit.classId==rpg::ClassId::Necromancer ||
        outfit.classId==rpg::ClassId::Psionic || outfit.classId==rpg::ClassId::Bard;
      if(outfit.tunic && coat && !tailored) {
        auto cloth=color;
        if(outfit.appearance.dye) {const auto& dye=rpg::tunicDyes[outfit.appearance.dye];cloth={dye.r,dye.g,dye.b,1};}
        else {cloth.x*=.65f;cloth.y*=.65f;cloth.z*=.65f;}
        auto hem=knee;hem.y-=.04f;
        const auto waist=world(leg.root);
        // Split panels follow the solved thighs: walking/jumping retains a
        // leg opening instead of stretching one rigid skirt across both legs.
        for(float panelSide:{-1.f,1.f}) {
          const XMFLOAT3 facing{panelSide*std::sin(yaw),0,panelSide*std::cos(yaw)};
          renderer.DrawMeshBetween(M::CoatPanel,hem,waist,.33f,.23f,cloth,S::Cloth,facing);
        }
      }
      // Keep the flexing sole and stitched shaft on the common foot rig.
      // Road leather, quarry dust and waxed town boots wear differently.
      auto bootHide=leather;
      if(resident) {
        const auto job=outfit.workwear;
        if(job==M::SawyerHarness || job==M::QuarryApron)bootHide={.423f,.282f,.168f,1};
        else if(job==M::HunterHarness || job==M::HerbalistSatchel)bootHide={.326f,.205f,.108f,1};
        else if(job==M::SurveyorCase || job==M::ArchivistLedger)bootHide={.262f,.138f,.086f,1};
        else if(job==M::KeeperStole || job==M::KeeperStoleLight)bootHide={.247f,.172f,.141f,1};
      }
      if(outfit.boots)renderer.DrawBoot(i,body,actorTransform,bootHide,pose.soles[i].flex);
      else {
        const auto& joint=pose.legs[i].end;
        renderer.DrawMeshTransformed(i?M::FootRight:M::FootLeft,
          XMMatrixScaling(.16f*fittingWidth,.25f,.36f)*XMMatrixTranslation(0,-.07f,.07f)*
          pose.soles[i].Frame(pose.footPitch[i],pose.footYaw[i])*
          XMMatrixTranslation(joint.x,joint.y,joint.z)*actorTransform,skin,S::Skin);
      }
      if (outfit.boots) {
        if(!tailored)renderer.DrawSegment({knee.x,knee.y-.025f,knee.z},{knee.x,knee.y+.025f,knee.z},.245f,.26f,{.39f,.29f,.15f,1},S::Cloth);
      }
      // The authored boot already has its own shaft and stitched rim. Extra
      // primitive rings floated around the calf and broke ankle continuity.
      const auto elbow=world(arm.joint),hand=world(arm.end);
      // The instructor drills in practice plate over a light coat. Use
      // the same moving knee and instep fittings as the wardens, keeping
      // the chest, shield and weapon loadout independent of this choice.
      const bool practicePlate=resident && guard && outfit.weapon && outfit.workwear==M::EmberCoatLight;
      const bool platedLegs=warden || practicePlate || (guard && outfit.armor && oldStyle);
      if(resident && outfit.boots && !platedLegs) {
        // The watch uses the player's articulated instep. Town boots
        // keep the stitched leather and sole bend of the skinned mesh.
        const auto job=outfit.workwear;
        const bool watch=job==M::WardenTabard || job==M::CaptainGorget || job==M::MarshalBaldric;
        if(watch) {
          const XMFLOAT4 bootTint{.84f,.84f,.82f,1};
          const auto plates=armor::Leg(leg,fittingWidth);
          renderer.DrawMeshTransformed(M::OldWarriorGreave,plates.greave*actorTransform,bootTint,S::Count);
          constexpr M pieces[]={M::Instep,M::SabatonLame,M::ToeCap};
          for(unsigned piece=0;piece<3;++piece)
            renderer.DrawMeshTransformed(pieces[piece],armor::Sabaton(pose,i,piece,petite)*actorTransform,bootTint,S::WornMetal);
        }
      }
      if(platedLegs) {
        const auto plates=armor::Leg(leg,fittingWidth);
        const auto plate=[&](M mesh,const XMMATRIX& socket) {
          renderer.DrawMeshTransformed(mesh,socket*actorTransform,{1,1,1,1},S::Count);
        };
        // The light coat has no suspended cuisse. Its trousers cover
        // the upper thigh down to the sliding knee lame.
        if(!practicePlate && outfit.trousers && outfit.tunic)
          plate(M::OldWarriorThigh,wearsTassets?armor::SeatCuisse(plates.thigh,tassets[i]):plates.thigh);
        if(wearsTassets) {
          const auto& panels=tassets[i];
          renderer.DrawMeshTransformed(M::TassetMount,panels.mount*actorTransform,{1,1,1,1},S::WornMetal);
          renderer.DrawMeshTransformed(M::TassetUpper,panels.upper*actorTransform,{1,1,1,1},S::WornMetal);
          renderer.DrawMeshTransformed(M::TassetLower,panels.lower*actorTransform,{1,1,1,1},S::WornMetal);
        }
        if(outfit.boots) {
          plate(M::OldWarriorGreave,plates.greave);
          if(playerFace || warden || practicePlate) {
            // Both strap ends are in the same frame as the forged front.
            // The rear plate is authored in decimetres, the front in box units.
            const auto back=XMMatrixScaling(.1f/.19f,.1f/.291f,.1f/.19f)*plates.greave;
            renderer.DrawMeshTransformed(M::GreaveBack,back*actorTransform,{1,1,1,1},S::WornMetal);
            const auto kneePlates=armor::Poleyn(leg,fittingWidth);
            renderer.DrawMeshTransformed(M::Poleyn,kneePlates.cop*actorTransform,{1,1,1,1},S::WornMetal);
            renderer.DrawMeshTransformed(M::KneeLame,kneePlates.upper*actorTransform,{1,1,1,1},S::WornMetal);
            renderer.DrawMeshTransformed(M::KneeLame,kneePlates.lower*actorTransform,{1,1,1,1},S::WornMetal);
            constexpr M pieces[]={M::Instep,M::SabatonLame,M::ToeCap};
            const auto heel=armor::Heel(pose,i,petite);
            renderer.DrawMeshTransformed(M::HeelCounter,heel.counter*actorTransform,{1,1,1,1},S::WornMetal);
            renderer.DrawMeshTransformed(M::AnkleCuff,heel.cuff*actorTransform,{1,1,1,1},S::SaddleLeather);
            for(unsigned piece=0;piece<3;++piece)
              renderer.DrawMeshTransformed(pieces[piece],armor::Sabaton(pose,i,piece,petite)*actorTransform,
                {1,1,1,1},S::WornMetal);
          } else plate(M::OldWarriorKnee,plates.knee);
        }
      } else if(guard && outfit.armor) {
        const XMFLOAT3 forward{std::sin(yaw),0,std::cos(yaw)};
        const auto offset=[&](XMFLOAT3 a,float depth) {return XMFLOAT3{a.x+forward.x*depth,a.y,a.z+forward.z*depth};};
        const auto along=[](XMFLOAT3 a,XMFLOAT3 b,float t) {return XMFLOAT3{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};};
        if(outfit.trousers && outfit.tunic) {
          const auto hip=world(leg.root);
          // Split weathered tabard hangs below the articulated waist plates.
          // Each half follows its thigh, retaining the opening during a stride.
          auto cloth=XMFLOAT4{.31f,.105f,.065f,1};
          if(outfit.appearance.dye) {const auto& dye=rpg::tunicDyes[outfit.appearance.dye];cloth={dye.r,dye.g,dye.b,1};}
          renderer.DrawMeshBetween(M::CoatPanel,offset(along(hip,knee,.95f),-.01f),offset(hip,-.01f),
            .22f,.17f,cloth,S::Cloth,forward);
          renderer.DrawMeshBetween(M::GuardPlate,offset(along(hip,knee,.54f),.13f),offset(along(hip,knee,.04f),.14f),
            .235f*fittingWidth,.18f*fittingWidth,{.43f,.435f,.405f,1},S::WornMetal,forward);
        }
        if(outfit.boots) {
          renderer.DrawMeshBetween(M::GuardPlate,offset(along(ankle,knee,.12f),.07f),offset(along(ankle,knee,.87f),.08f),
            .19f*fittingWidth,.19f*fittingWidth,{.43f,.435f,.405f,1},S::WornMetal,forward);
          renderer.DrawMesh(M::GuardPlate,offset(knee,.10f),{.22f,.19f,.22f},{.43f,.435f,.405f,1},S::WornMetal,yaw);
        }
        if(outfit.gloves)
          renderer.DrawMeshBetween(M::GuardPlate,offset(along(hand,elbow,.12f),.055f),offset(along(hand,elbow,.80f),.055f),
            .17f,.17f,{.43f,.435f,.405f,1},S::WornMetal,forward);
      }
      const bool workGloves=resident && (outfit.workwear==M::QuarryApron || outfit.workwear==M::SawyerHarness);
      const auto handColor=workGloves?XMFLOAT4{.32f,.191f,.099f,1}:outfit.gloves || warden?leather:skin;
      const auto handMaterial=workGloves?S::WornLeather:outfit.gloves || warden?S::Leather:S::Skin;
      auto fingers=CharacterHand(pose,outfit,unsigned(i));
      if(resident && !outfit.weapon && !outfit.shield && pose.handCast==0.f) {
        const auto job=outfit.workwear;
        const bool ledger=job==M::SurveyorCase || job==M::ArchivistLedger;
        const bool strap=job==M::SawyerHarness || job==M::HunterHarness || (job==M::HerbalistSatchel && outfit.cloak);
        const float support=(ledger && !i) || (strap && i)?
          animation::SmoothStep(1.f-dynamics.travel/.18f)*(1-animation::Unit(dynamics.air)):0.f;
        RestingFingers(fingers,support,(strap?.58f:ledger?.12f:-.22f)+.11f*dynamics.breath,job);
      }
      const auto handFrame=XMLoadFloat4x4(&fingers.frame)*actorTransform;
      const auto handPoint=[&](XMFLOAT3 local) { return world(fingers.Point(local)); };
      if(resident && !warden && outfit.tunic) {
        // The bound edge sits just above the elbow. Rotate about the
        // humerus so that rolling a hand never winds the sleeve around it.
        const auto job=outfit.workwear;
        const bool trade=job==M::QuarryApron || job==M::StewardApron || job==M::SawyerHarness;
        const bool travel=job==M::HunterHarness || job==M::HerbalistSatchel;
        const bool order=job==M::KeeperStoleLight || job==M::KeeperStole || job==M::MarshalBaldric;
        const XMFLOAT4 wool=trade?XMFLOAT4{.49f,.415f,.32f,1}:travel?XMFLOAT4{.24f,.32f,.215f,1}:
          order?XMFLOAT4{.45f,.166f,.127f,1}:XMFLOAT4{.216f,.26f,.345f,1};
        const float ease=trade?.968f:travel?.904f:.928f;
        const auto axis=XMVector3Normalize(XMLoadFloat3(&arm.root)-XMLoadFloat3(&arm.joint));
        const auto frame=armor::Shell(armor::Hinge(arm,true),axis,XMLoadFloat3(&arm.joint),
          .8f*ease,.80f,.8f*ease,0);
        renderer.DrawMeshTransformed(M::GuildSleeve,frame*actorTransform,wool,S::ArmingCloth);
        // The working shoulder carries the load. The three overlapping
        // leather lames use the sleeve frame and stop above the elbow.
        const bool carrying=job==M::QuarryApron || job==M::SawyerHarness || job==M::HunterHarness;
        if((carrying && i==(job==M::SawyerHarness?1:0)) ||
           job==M::MarshalBaldric || job==M::CaptainGorget) {
          const XMFLOAT4 hide=trade?XMFLOAT4{.67f,.547f,.435f,1}:travel?
            XMFLOAT4{.514f,.421f,.303f,1}:XMFLOAT4{.535f,.455f,.421f,1};
          renderer.DrawMeshTransformed(M::PorterGuard,frame*actorTransform,hide,S::WornLeather);
        }
      }
      if(warden || (playerFace && guard && outfit.armor)) {
        const auto harness=armor::Harness(arm,fittingWidth);
        if(outfit.shoulders || warden)
          renderer.DrawMeshTransformed(M::Rerebrace,harness.upper*actorTransform,{1,1,1,1},S::WornMetal);
        if(outfit.gloves || warden) {
          renderer.DrawMeshTransformed(M::ElbowLame,harness.slide*actorTransform,{1,1,1,1},S::WornMetal);
          renderer.DrawMeshTransformed(M::Couter,harness.elbow*actorTransform,{1,1,1,1},S::WornMetal);
        }
      }
      if (outfit.gloves || (resident && tailored)) {
        const XMFLOAT3 cuff{hand.x+(elbow.x-hand.x)*.32f,hand.y+(elbow.y-hand.y)*.32f,hand.z+(elbow.z-hand.z)*.32f};
        if(tailored) {
          const bool scout=outfit.classId==rpg::ClassId::Scout || (resident && (outfit.workwear==M::HunterHarness || outfit.workwear==M::HerbalistSatchel));
          const auto socket=armor::Bracer(arm,XMLoadFloat4x4(&fingers.frame),fittingWidth,bracerEnd);
          const auto guardBracer=playerFace || resident?M::LinedBracer:M::OldWarriorBracer;
          renderer.DrawMeshTransformed(guard || warden?guardBracer:scout?M::OldScoutBracer:M::OldMageCuff,
            socket*actorTransform,{1,1,1,1},S::Count);
          if(warden || (guard && playerFace)) {
            const auto bell=armor::WristLame(arm,XMLoadFloat4x4(&fingers.frame));
            renderer.DrawMeshTransformed(M::WristLame,bell*actorTransform,{1,1,1,1},S::WornMetal);
            renderer.DrawMeshTransformed(M::Gauntlet,XMMatrixScaling(.1f,.1f,.1f)*handFrame,
              {1,1,1,1},S::WornMetal);
          }
        } else renderer.DrawSegment(cuff,hand,.205f,.22f,leather,S::Leather);
      }
      // Anatomical skin now continues into the palm on the wrist skin joint.
      renderer.DrawHand(handFrame,BuildHandRig(fingers),fingers.mirrored,handColor,handMaterial);
      if(outfit.armor && !guard && !tailored) {
        renderer.DrawMesh(M::Torso,{knee.x+std::sin(yaw)*.105f,knee.y,knee.z+std::cos(yaw)*.105f},
          {.22f,.24f,.075f},steel,S::Metal,yaw);
      }
      if (prepared.showHeldItems && side>0 && outfit.weapon) {
        const auto weaponFrame=WeaponFrame(pose)*actorTransform;
        const auto weaponPart=[&](M mesh,float offset,XMFLOAT3 scale,XMFLOAT4 tint,S material) {
          renderer.DrawMeshTransformed(mesh,XMMatrixScaling(scale.x,scale.y,scale.z)*XMMatrixTranslation(0,offset,0)*weaponFrame,tint,material);
        };
        const auto weapon=campaignGear::Weapon(outfit);
        if(bow)renderer.DrawBow(weapon!=M::Count?weapon:oldstyle::Mesh(outfit.classId,outfit.rewardWeapon?6:5),
          weaponFrame,pose.bowDraw,pose.bowArrow,pose.bowPull,pose.bowNockShift);
        else if(warden && form==rpg::WeaponForm::Mace)
          renderer.DrawMeshTransformed(M::WardenMace,weaponFrame,{1,1,1,1},S::Count);
        else if(weapon!=M::Count)renderer.DrawMeshTransformed(weapon,weaponFrame,{1,1,1,1},S::Count);
        else if(playerFace && guard && oldStyle && form==rpg::WeaponForm::Blade) {
          constexpr float unit=visual::swordUnit;
          renderer.DrawMeshTransformed(outfit.rewardWeapon?M::VigilSword:M::ArmingSword,
            XMMatrixScaling(unit,unit,unit)*weaponFrame,{1,1,1,1},S::Count);
        }
        else if(oldStyle)renderer.DrawMeshTransformed(oldstyle::Mesh(outfit.classId,outfit.rewardWeapon?6:5),weaponFrame,{1,1,1,1},S::Count);
        else if(form==rpg::WeaponForm::Blade) {
          weaponPart(M::Blade,.53f,{.12f,.86f,.07f},blade,S::Metal);
          weaponPart(M::Limb,.005f,{.065f,.19f,.065f},leather,S::Leather);
          if(guard) {
            for(float wing:{-1.f,1.f}) renderer.DrawMeshTransformed(M::Blade,
              XMMatrixScaling(.055f,.17f,.05f)*XMMatrixRotationZ(wing*1.35f)*XMMatrixTranslation(wing*.095f,.10f,0)*weaponFrame,
              {.69f,.53f,.29f,1},S::Metal);
            for(int ring=0;ring<6;++ring) weaponPart(M::Limb,-.075f+ring*.027f,{.069f,.009f,.069f},{.36f,.27f,.16f,1},S::Leather);
            weaponPart(M::Crystal,-.12f,{.085f,.12f,.065f},{.67f,.49f,.25f,1},S::Metal);
            weaponPart(M::Torso,.17f,{.13f,.12f,.07f},{.65f,.49f,.26f,1},S::Metal);
          } else {
            weaponPart(M::Box,.10f,{.26f,.045f,.055f},blade,S::Metal);
            weaponPart(M::Sphere,-.11f,{.08f,.08f,.08f},blade,S::Metal);
          }
        } else renderer.DrawMeshTransformed(WeaponMesh(form),weaponFrame,
          outfit.rewardWeapon?XMFLOAT4{1,.92f,.70f,1}:XMFLOAT4{.88f,.91f,.94f,1},S::Metal);
      }
      if (prepared.showHeldItems && side<0 && outfit.shield && !bow) {
        const auto shieldFrame=ShieldMount(pose,fingers);
        const auto shieldPart=[&](M mesh,XMFLOAT3 offset,XMFLOAT3 scale,XMFLOAT4 tint,S material) {
          renderer.DrawMeshTransformed(mesh,XMMatrixScaling(scale.x,scale.y,scale.z)*XMMatrixTranslation(offset.x,offset.y,offset.z)*shieldFrame*actorTransform,tint,material);
        };
        if(outfit.pieces.offhand==rpg::Item::ReefShield)
          shieldPart(M::ReefShield,{-.035f,-.04f,.14f},{1,1,1},{1,1,1,1},S::Count);
        else if(oldStyle)shieldPart(oldstyle::Mesh(outfit.classId,4),{-.035f,-.04f,.14f},{1,1,1},{1,1,1,1},S::Count);
        else {
          shieldPart(M::Torso,{-.035f,-.04f,.12f},{.54f,.75f,.15f},{.66f,.49f,.22f,1},S::Metal);
          shieldPart(M::Torso,{-.035f,-.04f,.205f},{.45f,.64f,.045f},{.18f,.31f,.43f,1},S::Cloth);
          shieldPart(M::Sphere,{-.035f,0,.25f},{.16f,.16f,.09f},steel,S::Metal);
        }
      }
    }
    if(bow && outfit.shield)renderer.DrawMesh(outfit.pieces.offhand==rpg::Item::ReefShield?M::ReefShield:oldstyle::Mesh(outfit.classId,4),upper({-.16f,1.21f,-.31f}),{1,1,1},{1,1,1,1},S::Count,
      yaw+pose.upperYaw+DirectX::XM_PI,pose.upperPitch,visual::ShadowMode::Cast,pose.upperRoll);
    if (outfit.armor && !outfit.shoulders && !guard && !tailored) {
      const auto guardColor=outfit.shoulders?leather:steel;
      const auto guardMaterial=outfit.shoulders?S::Leather:S::Metal;
      for (float side : {-1.f,1.f}) {
        part(M::Pauldron,side*.31f,1.46f,0,{.26f,.18f,.31f},guardColor,guardMaterial);
        part(M::Torso,side*.31f,1.41f,0,{.27f,.03f,.32f},{.66f,.50f,.23f,1},S::Metal);
        for(int layer=0;layer<3;++layer) {
          part(M::Torso,side*(.32f+layer*.018f),1.43f-layer*.045f,0,
            {.27f,.07f,.32f-layer*.015f},outfit.shoulders?leather:layer==2?blade:steel,guardMaterial);
          part(M::Sphere,side*(.32f+layer*.018f),1.44f-layer*.045f,.13f,
            {.024f,.024f,.018f},blade,S::Metal,0);
        }
      }
    }
}

