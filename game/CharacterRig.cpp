#include "game/CharacterRig.h"
#include "game/Portraits.h"
#include "game/OldStyle.h"
#include "game/HandPose.h"
#include "game/ArmorPose.h"

HandPose CharacterHand(const CharacterPose& pose,const CharacterOutfit& outfit,unsigned side) {
  using namespace DirectX;
  using M=visual::Mesh;
  const bool bow=outfit.classId==rpg::ClassId::Scout && outfit.weapon;
  auto hand=BuildHandPose(pose,side,outfit.weapon,outfit.shield&&!bow,pose.handCast);
  if(outfit.face==HumanFace::Player || outfit.workwear==M::Count || outfit.weapon || outfit.shield)
    return hand;
  const auto job=outfit.workwear;
  const bool trade=job==M::StewardApron || job==M::QuarryApron || job==M::SawyerHarness;
  for(auto& finger:hand.fingers)finger.width*=trade?1.215f:1.136f;
  const bool carry=side?(job==M::HunterHarness || (job==M::HerbalistSatchel && outfit.cloak) || job==M::CaptainGorget):
    (job==M::SurveyorCase || job==M::ArchivistLedger);
  // Keep the wrist fixed in both skin palettes. A free palm rests at a
  // slight angle to the thigh. Never twist a hand off a strap or book.
  const auto wrist=XMMatrixTranslation(0,-.055f,-.043f);
  const bool satchel=side && (job==M::HunterHarness || (job==M::HerbalistSatchel && outfit.cloak));
  const float contact=satchel?animation::SmoothStep((pose.arms[side].end.y-1.02f)*8.f):0.f;
  const bool herbs=job==M::HerbalistSatchel;
  const float twist=carry?(herbs?.052f:-.298f)*contact:(side?.209f:-.209f)*(1-animation::SmoothStep(pose.handCast));
  const auto fit=XMMatrixScaling(trade?1.146f:1.086f,carry?.95f:.913f,trade?1.36f:1.24f);
  XMStoreFloat4x4(&hand.frame,XMMatrixTranslation(0,.055f,.043f)*fit*
    XMMatrixRotationY(twist)*XMMatrixRotationZ((herbs?.257f:-.211f)*contact)*wrist*XMLoadFloat4x4(&hand.frame));
  return hand;
}

namespace {
struct BindTransform { DirectX::XMFLOAT4X4 inverse,normal; };
const std::array<BindTransform,visual::bodyBones>& BindTransforms() {
  static const auto transforms=[] {
    std::array<BindTransform,visual::bodyBones> result{};
    const auto& bones=visual::BodyBindPose();
    for(unsigned i=0;i<visual::bodyBones;++i) {
      const auto frame=visual::BoneFrame(bones[i].from,bones[i].to);
      DirectX::XMStoreFloat4x4(&result[i].inverse,DirectX::XMMatrixInverse(nullptr,frame));
      DirectX::XMStoreFloat4x4(&result[i].normal,DirectX::XMMatrixTranspose(frame));
    }
    return result;
  }();
  return transforms;
}
}
visual::BodyPalette BuildCharacterRig(const CharacterPose& pose,const CharacterOutfit& outfit,DirectX::XMFLOAT4 cloth) {
  using namespace DirectX;
  visual::BodyPalette result{};
  const auto& bind=BindTransforms();
  const auto store=[&](unsigned bone,const XMMATRIX& matrix,const XMMATRIX& normal) {
    XMStoreFloat4x4(&result.joints[bone],matrix);
    XMStoreFloat4x4(&result.normals[bone],normal);
  };
  const auto pelvis=XMMatrixRotationX(pose.pelvisRotation.x)*XMMatrixRotationZ(pose.pelvisRotation.z)*XMMatrixRotationY(pose.pelvisRotation.y);
  store(0,pose.PelvisTransform(),pelvis);
  const auto torso=XMMatrixRotationX(pose.upperPitch)*XMMatrixRotationZ(pose.upperRoll)*XMMatrixRotationY(pose.upperYaw);
  store(1,pose.UpperTransform(),torso);
  // Only the anatomical BODY neck blends into this joint. Frozen facial
  // meshes keep their rigid attachment, and garment collars stay on the chest.
  const auto neck=pose.HeadTransform();
  store(visual::neckBone,neck,XMMatrixTranspose(XMMatrixInverse(nullptr,neck)));
  for(unsigned i=0;i<2;++i){
    const auto spine=pose.SpineTransform(i);
    store(10+i,spine,XMMatrixTranspose(XMMatrixInverse(nullptr,spine)));
    const auto offset=pose.UpperDirection(pose.shoulderOffset[i]);
    const auto clavicle=pose.UpperTransform()*XMMatrixTranslation(offset.x,offset.y,offset.z);
    store(12+i,clavicle,torso);
  }
  std::array<XMFLOAT4X4,2> palms;
  for(unsigned side=0;side<2;++side)
    palms[side]=CharacterHand(pose,outfit,side).frame;
  for(unsigned side=0;side<2;++side) for(unsigned limb=0;limb<2;++limb) {
    const auto& chain=limb?pose.arms[side]:pose.legs[side];
    // The same anatomical hinge drives the fitted armour and the skin.
    const auto plane=-armor::Hinge(chain,limb!=0);
    const unsigned first=(limb?6:2)+side*2;
    for(unsigned segment=0;segment<2;++segment) {
      const auto& rest=bind[first+segment];
      const auto from=XMLoadFloat3(segment?&chain.joint:&chain.root),to=XMLoadFloat3(segment?&chain.end:&chain.joint);
      const auto delta=to-from,up=XMVector3Normalize(delta);
      auto right=XMVector3Normalize(plane-up*XMVector3Dot(plane,up));
      // Carry part of pronation along the radius, leaving the elbow
      // centre, wrist centre and knuckle attachment exactly on the IK.
      if(limb && segment && outfit.face==HumanFace::Player)
        right=-armor::ForearmRight(-right,-up,XMLoadFloat4x4(&palms[side]));
      const auto forward=XMVector3Cross(right,up);
      const XMMATRIX posedFrame(right,delta,forward,XMVectorSetW(from,1));
      // The solved frame is orthogonal, with length only on its Y axis.
      // Reciprocal squared length gives its normal transform without a general
      // inverse. The bind inverse/normal factor is immutable and cached once.
      const XMMATRIX posedNormal(right,delta/XMVector3LengthSq(delta),forward,XMVectorSet(0,0,0,1));
      store(first+segment,XMLoadFloat4x4(&rest.inverse)*posedFrame,XMLoadFloat4x4(&rest.normal)*posedNormal);
    }
  }
  // The skin ends follow the same palm/foot frames as their attachments.
  // Blend through the forearm/calf, rather than adding a rigid wrist cylinder.
  static const auto wristBind=[] {
    std::array<XMFLOAT4X4,2> result{};CharacterPose rest;
    for(unsigned side=0;side<2;++side) {
      const auto& upper=visual::BodyBindPose()[6+side*2];
      const auto& lower=visual::BodyBindPose()[7+side*2];
      rest.arms[side]={upper.from,upper.to,lower.to};
      const auto hand=BuildHandPose(rest,side,false,false,0);
      XMStoreFloat4x4(&result[side],XMMatrixInverse(nullptr,XMLoadFloat4x4(&hand.frame)));
    }
    return result;
  }();
  for(unsigned side=0;side<2;++side) {
    const auto wrist=XMLoadFloat4x4(&wristBind[side])*XMLoadFloat4x4(&palms[side]);
    store(visual::wristBone+side,wrist,XMMatrixTranspose(XMMatrixInverse(nullptr,wrist)));
    const auto& ankle=visual::BodyBindPose()[3+side*2].to;
    const auto foot=XMMatrixTranslation(-ankle.x,-ankle.y,-ankle.z)*
      pose.soles[side].Frame(pose.footPitch[side],pose.footYaw[side])*
      XMMatrixTranslation(pose.legs[side].end.x,pose.legs[side].end.y,pose.legs[side].end.z);
    store(visual::ankleBone+side,foot,XMMatrixTranspose(XMMatrixInverse(nullptr,foot)));
  }
  visual::PreserveBodyVolume(result);
  const auto tone=outfit.face==HumanFace::Player?rpg::portrait::Color(outfit.appearance,rpg::Appearance::Skin):rpg::skinTones[outfit.appearance.skin];
  if(outfit.appearance.dye!=0) {const auto& dye=rpg::tunicDyes[outfit.appearance.dye];cloth={dye.r,dye.g,dye.b,1};}
  const XMFLOAT4 skin{tone.r,tone.g,tone.b,float(visual::Material::Skin)},steel{.52f,.59f,.61f,float(visual::Material::Metal)},
    leather{.20f,.14f,.095f,float(visual::Material::Leather)},trousers{.24f,.25f,.23f,float(visual::Material::Cloth)};
  if(outfit.appearance.dye==0) {cloth.x*=.82f;cloth.y*=.82f;cloth.z*=.82f;}
  cloth.w=float(visual::Material::Cloth);
  if(!outfit.tunic) cloth={.61f,.58f,.46f,float(visual::Material::Cloth)};
  result.colors={outfit.armor?steel:cloth,cloth,outfit.armor?steel:skin,
    outfit.trousers?trousers:skin,outfit.boots?leather:outfit.trousers?trousers:skin,skin,
    outfit.trousers?trousers:XMFLOAT4{.20f,.19f,.16f,float(visual::Material::Cloth)}};
  if(outfit.classId==rpg::ClassId::Warrior) {
    // The guard's harness sits over a dark padded arming garment. Its sleeves
    // cover the forearms; removing the chest piece still exposes bare skin.
    if(outfit.tunic) {result.colors[1]={.19f,.22f,.23f,float(visual::Material::Cloth)};
      result.colors[2]={.17f,.18f,.17f,float(visual::Material::Cloth)};}
    if(outfit.trousers) result.colors[3]={.13f,.15f,.16f,float(visual::Material::Cloth)};
  }
  if(outfit.trousers) result.colors[6]=result.colors[3];
  const bool vestments=outfit.face==HumanFace::Player && outfit.classId==rpg::ClassId::Priest;
  if(oldstyle::Focused(outfit.classId) || vestments) {
    auto fabric=vestments?XMFLOAT4{.64f,.57f,.43f,1}:oldstyle::Cloth(outfit.classId);
    if(outfit.appearance.dye){const auto& dye=rpg::tunicDyes[outfit.appearance.dye];fabric={dye.r,dye.g,dye.b,1};}
    fabric.w=float(visual::Material::WornCloth);
    if(outfit.tunic)result.colors[0]=result.colors[1]=result.colors[2]=fabric;
    if(outfit.trousers){auto pants=fabric;pants.x*=.72f;pants.y*=.72f;pants.z*=.72f;result.colors[3]=result.colors[6]=pants;}
    if(outfit.boots){result.colors[4]=leather;result.colors[4].w=float(visual::Material::WornLeather);}
  }
  // Keep the guild colour on the outer garment. A darker, undyed lining
  // remains visible at the elbow and in the split above the boot.
  if(outfit.face!=HumanFace::Player && outfit.workwear!=visual::Mesh::Count) {
    const auto weave=float(visual::Material::ArmingCloth);
    if(outfit.tunic) {
      auto wool=result.colors[1];
      const float value=.24f*wool.x+.63f*wool.y+.13f*wool.z;
      wool={.43f*wool.x+.24f*value,.43f*wool.y+.21f*value,.43f*wool.z+.19f*value,weave};
      if(outfit.workwear==visual::Mesh::WardenTabard)wool={.145f,.165f,.183f,weave};
      result.colors[0]=result.colors[1]=result.colors[2]=wool;
    }
    if(outfit.trousers)result.colors[3]=result.colors[6]={.17f,.147f,.125f,weave};
  }
  // Player underlayers use the fine arming weave, not the coarse repeating
  // cloth relief that looked like a knitted grid stretched across anatomy.
  if(outfit.face==HumanFace::Player || outfit.workwear!=visual::Mesh::Count)for(auto& region:result.colors)
    if(region.w==float(visual::Material::Cloth))region.w=float(visual::Material::ArmingCloth);
  // The connected anatomical neck already fits inside the retained head.
  // The previous collar workaround shrank and lowered it, opening a gap when
  // the head tilted. Keep the normal covered-torso fit, but no neck shrink.
  result.deformation.y=0.f;
  if(outfit.face==HumanFace::Player && outfit.tunic &&
     (oldstyle::Focused(outfit.classId) || outfit.classId==rpg::ClassId::Priest)) {
    using Cut=visual::Tailoring;
    const auto cut=outfit.classId==rpg::ClassId::Priest?Cut::Celebrant:
      outfit.classId==rpg::ClassId::Scout?Cut::Ranger:outfit.classId==rpg::ClassId::Warrior?Cut::Guard:Cut::Magus;
    const bool petite=outfit.model==visual::BodyModel::Female;
    result.deformation.z=float(cut);
    result.deformation.w=petite?1.f:0.f;
    // Pack the actual post-IK segments. The garment may be viewed at any
    // scale or yaw, so the solver must operate before the actor transform.
    for(unsigned side=0;side<2;++side) {
      const auto& leg=pose.legs[side];
      const auto hip=leg.root,knee=leg.joint,foot=leg.end;
      const float plate=cut==Cut::Guard && outfit.armor && outfit.trousers?.018f:0.f;
      result.joints[visual::contactSlot+side]={
        hip.x,hip.y,hip.z,(petite?.111f:.131f)+plate,
        knee.x,knee.y,knee.z,(petite?.082f:.096f)+plate,
        foot.x,foot.y,foot.z,(petite?.065f:.078f)+(outfit.boots?.009f:0.f),
        0,0,0,0};
    }
  }
  return result;
}
