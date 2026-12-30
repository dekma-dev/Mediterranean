#include "game/CharacterPose.h"
#include "game/HeroPerformance.h"
#include "engine/PlayerClips.h"
#include "game/CombatWeight.h"
#include "game/WeaponGrip.h"
#include "game/HandPose.h"
#include "game/GaitTiming.h"
#include "game/Motion.h"
#include <algorithm>
#include <cmath>

namespace {
using namespace DirectX;
LimbPose Solve(XMFLOAT3 root,XMFLOAT3 target,XMFLOAT3 bend,float upper,float lower,float margin=.001f) {
  const auto origin=XMLoadFloat3(&root),delta=XMLoadFloat3(&target)-origin;
  const float requested=XMVectorGetX(XMVector3Length(delta));
  const auto axis=requested>.0001f?delta/requested:XMVectorSet(0,-1,0,0);
  const float distance=std::clamp(requested,std::abs(upper-lower)+.001f,upper+lower-margin);
  auto plane=XMLoadFloat3(&bend); plane-=axis*XMVector3Dot(plane,axis);
  if (XMVectorGetX(XMVector3LengthSq(plane))<.0001f) plane=XMVector3Cross(axis,XMVectorSet(1,0,0,0));
  plane=XMVector3Normalize(plane);
  const float along=(upper*upper-lower*lower+distance*distance)/(2*distance);
  const float height=std::sqrt(std::max(0.f,upper*upper-along*along));
  LimbPose result; result.root=root;
  XMStoreFloat3(&result.joint,origin+axis*along+plane*height);
  XMStoreFloat3(&result.end,origin+axis*distance);
  return result;
}
// During a lateral pass the leading and trailing boots can point in
// different directions. Keep the inside edges of the knee guards apart
// by swivelling about each hip-ankle axis. The straighter leg has very
// little leverage, so the more folded leg takes most of the adjustment.
void ClearPassingKnees(std::array<LimbPose,2>& legs,float yaw,float weight) {
  if(weight<=0)return;
  const auto across=XMVectorSet(std::cos(yaw),0,-std::sin(yaw),0);
  const auto separation=XMLoadFloat3(&legs[1].joint)-XMLoadFloat3(&legs[0].joint);
  const float width=XMVectorGetX(XMVector3Dot(separation,across));
  const auto stagger=separation-across*width;
  // A staggered stride needs less width. Ease into the constraint
  // ahead of the crossing so the knee doesn't pop out at contact.
  constexpr float clearance=.195f,soft=.085f;
  const float gap=clearance-width-XMVectorGetX(XMVector3LengthSq(stagger))/(2*clearance);
  if(gap<=-soft)return;
  const float edge=std::max(0.f,soft-std::abs(gap));
  const float shift=weight*(std::max(0.f,gap)+edge*edge/(4*soft));
  XMVECTOR axis[2],upper[2];
  float lever[2];
  for(int i=0;i<2;++i) {
    const auto origin=XMLoadFloat3(&legs[i].root);
    axis[i]=XMVector3Normalize(XMLoadFloat3(&legs[i].end)-origin);
    upper[i]=XMLoadFloat3(&legs[i].joint)-origin;
    lever[i]=(i?1.f:-1.f)*XMVectorGetX(XMVector3Dot(XMVector3Cross(axis[i],upper[i]),across));
  }
  const float scale=shift/(.002f+lever[0]*lever[0]+lever[1]*lever[1]);
  for(int i=0;i<2;++i) {
    const float angle=.50f*std::tanh(scale*lever[i]/.50f);
    const auto swivel=XMQuaternionRotationNormal(axis[i],angle);
    XMStoreFloat3(&legs[i].joint,XMLoadFloat3(&legs[i].root)+XMVector3Rotate(upper[i],swivel));
  }
}
LimbPose BlendArmRotations(const LimbPose& a,const LimbPose& b,float w) {
  LimbPose result;result.root=a.root;
  const auto direction=[](XMFLOAT3 from,XMFLOAT3 to) {
    XMFLOAT3 v;XMStoreFloat3(&v,XMVector3Normalize(XMLoadFloat3(&to)-XMLoadFloat3(&from)));return v;
  };
  const auto upper=animation::BlendWeaponAim(direction(a.root,a.joint),direction(b.root,b.joint),w);
  const auto lower=animation::BlendWeaponAim(direction(a.joint,a.end),direction(b.joint,b.end),w);
  XMStoreFloat3(&result.joint,XMLoadFloat3(&a.root)+XMLoadFloat3(&upper)*CharacterPose::upperArm);
  XMStoreFloat3(&result.end,XMLoadFloat3(&result.joint)+XMLoadFloat3(&lower)*CharacterPose::forearm);
  return result;
}
LimbPose SolveArm(XMFLOAT3 root,XMFLOAT3 target,XMFLOAT3 authoredBend) {
  const auto delta=XMLoadFloat3(&target)-XMLoadFloat3(&root);
  const auto axis=XMVector3Normalize(delta);
  // Transport from an outward/downward reference. Its opposite lies inward
  // and above the shoulder, outside the authored reach. Transporting from
  // straight down put the singularity directly in the overhead sword arc.
  const auto reference=XMVectorSet(root.x>=0?.70710678f:-.70710678f,-.70710678f,0,0);
  auto q=XMVectorSetW(XMVector3Cross(reference,axis),1+XMVectorGetX(XMVector3Dot(reference,axis)));
  const auto base=XMVectorGetX(XMVector4LengthSq(q))>.000001f?
    XMVector3Rotate(XMVectorSet(0,0,-1,0),XMQuaternionNormalize(q)):XMVectorSet(0,0,-1,0);
  auto desired=XMLoadFloat3(&authoredBend);desired-=axis*XMVector3Dot(desired,axis);
  const float length=XMVectorGetX(XMVector3Length(desired));
  auto bend=base;
  if(length>.00001f) {
    desired/=length;
    const float agreement=std::max(0.f,XMVectorGetX(XMVector3Dot(base,desired)));
    // Retain the authored swivel within the anatomical hemisphere. Fade it
    // out continuously when grip retargeting would invert the bend plane.
    bend=XMVector3Normalize(XMVectorLerp(base,desired,agreement*.85f));
  }
  XMFLOAT3 pole;XMStoreFloat3(&pole,bend);
  // A hanging arm can approach extension; reaching/striking needs a small
  // elbow reserve to avoid the IK singularity and sudden elbow acceleration.
  const float hanging=animation::SmoothStep((-XMVectorGetY(axis)-.96f)/.03f);
  return Solve(root,target,pole,CharacterPose::upperArm,CharacterPose::forearm,.006f-.0054f*hanging);
}
}
void CharacterPose::RestArm(unsigned side,DirectX::XMFLOAT3 target) {
  arms[side]=SolveArm(arms[side].root,target,{side?.52f:-.52f,-.26f,-.76f});
}
// Transfer the standing weight without translating either planted boot.
// Lower the pelvis only enough to keep the longer of the two reaches legal.
void CharacterPose::ShiftStance(float lateral) {
  using namespace DirectX;
  if(!std::isfinite(lateral) || std::abs(lateral)<.00001f)return;
  bodyShift+=std::clamp(lateral,-.043f,.043f);
  constexpr float limit=thigh+shin-.00005f;
  for(unsigned i=0;i<2;++i) {
    const auto hip=PelvisPoint({i?hipHalfWidth:-hipHalfWidth,.93f,0});
    const auto& ankle=legs[i].end;
    const float dx=hip.x-ankle.x,dz=hip.z-ankle.z;
    const float rise=std::sqrt(std::max(0.f,limit*limit-dx*dx-dz*dz));
    bodyLift-=std::max(0.f,hip.y-ankle.y-rise);
  }
  for(unsigned i=0;i<2;++i) {
    const auto hip=PelvisPoint({i?hipHalfWidth:-hipHalfWidth,.93f,0});
    const auto& old=legs[i];
    const XMFLOAT3 pole{std::sin(footYaw[i]),0,std::cos(footYaw[i])};
    legs[i]=Solve(hip,old.end,pole,thigh,shin,.00005f);
  }
}
DirectX::XMFLOAT3 CharacterPose::UpperDirection(DirectX::XMFLOAT3 p) const {
  const float y=p.y*std::cos(upperPitch)-p.z*std::sin(upperPitch);
  const float z=p.y*std::sin(upperPitch)+p.z*std::cos(upperPitch);
  const float x=p.x*std::cos(upperRoll)-y*std::sin(upperRoll);
  return {x*std::cos(upperYaw)+z*std::sin(upperYaw),p.x*std::sin(upperRoll)+y*std::cos(upperRoll),
    -x*std::sin(upperYaw)+z*std::cos(upperYaw)};
}
DirectX::XMFLOAT3 CharacterPose::UpperPoint(DirectX::XMFLOAT3 p) const {
  DirectX::XMStoreFloat3(&p,DirectX::XMVector3TransformCoord(DirectX::XMLoadFloat3(&p),UpperTransform()));return p;
}
DirectX::XMMATRIX CharacterPose::SpineTransform(unsigned segment) const {
  using namespace DirectX;
  const auto rotation=[](XMFLOAT3 r){return XMMatrixRotationX(r.x)*XMMatrixRotationZ(r.z)*XMMatrixRotationY(r.y);};
  const auto chest=rotation({upperPitch,upperYaw,upperRoll});
  if(spineWeight<=0)return XMMatrixTranslation(0,-.95f,0)*chest*XMMatrixTranslation(bodyShift,.95f+bodyLift,bodyForward);
  const auto lower=rotation(spineRotation[0]),upper=rotation(spineRotation[1]);
  const auto a=PelvisPoint({0,.95f,0});
  auto center=XMLoadFloat3(&a);
  if(segment>=1)center+=XMVector3TransformNormal(XMVectorSet(0,.15f,0,0),lower);
  if(segment>=2)center+=XMVector3TransformNormal(XMVectorSet(0,.17f,0,0),upper);
  const float y=segment==0?.95f:segment==1?1.10f:1.27f;
  const auto legacyCenter=XMVector3TransformNormal(XMVectorSet(0,y-.95f,0,0),chest)+XMVectorSet(bodyShift,.95f+bodyLift,bodyForward,0);
  center=XMVectorLerp(legacyCenter,center,spineWeight);
  const auto desired=segment==0?lower:segment==1?upper:chest;
  const auto q=XMQuaternionSlerp(XMQuaternionRotationMatrix(chest),XMQuaternionRotationMatrix(desired),spineWeight);
  auto matrix=XMMatrixTranslation(0,-y,0)*XMMatrixRotationQuaternion(q);
  matrix.r[3]+=XMVectorSetW(center,0);return matrix;
}
DirectX::XMMATRIX CharacterPose::UpperTransform() const {return SpineTransform(2);}
DirectX::XMMATRIX CharacterPose::PelvisTransform() const {
  using namespace DirectX;
  return XMMatrixTranslation(0,-.93f,0)*XMMatrixRotationX(pelvisRotation.x)*
    XMMatrixRotationZ(pelvisRotation.z)*XMMatrixRotationY(pelvisRotation.y)*
    XMMatrixTranslation(bodyShift,.93f+bodyLift,bodyForward);
}
DirectX::XMFLOAT3 CharacterPose::PelvisPoint(DirectX::XMFLOAT3 p) const {
  DirectX::XMStoreFloat3(&p,DirectX::XMVector3TransformCoord(DirectX::XMLoadFloat3(&p),PelvisTransform()));return p;
}
DirectX::XMFLOAT3 CharacterPose::WeaponPoint(float distance) const {
  const auto hand=hasGripSocket?weaponGrip:arms[1].end;
  return {hand.x+weaponDirection.x*distance,hand.y+weaponDirection.y*distance,hand.z+weaponDirection.z*distance};
}
DirectX::XMFLOAT3 CharacterPose::FootPoint(unsigned side,DirectX::XMFLOAT3 local) const {
  using namespace DirectX;
  const auto& ankle=legs[side].end;
  local=soles[side].Bend(local);
  XMStoreFloat3(&local,XMVector3TransformCoord(XMLoadFloat3(&local),soles[side].Frame(footPitch[side],footYaw[side])*
    XMMatrixTranslation(ankle.x,ankle.y,ankle.z)));return local;
}
DirectX::XMFLOAT3 CharacterPose::BowNockPoint() const {
  using namespace DirectX;
  const auto up=XMLoadFloat3(&weaponDirection),forward=XMVector3Cross(XMLoadFloat3(&weaponRight),up);
  XMFLOAT3 result;XMStoreFloat3(&result,XMLoadFloat3(&weaponGrip)+up*(.035f+bowNockShift.y)+
    XMLoadFloat3(&weaponRight)*bowNockShift.x-forward*(.07f+bowPull));return result;
}
DirectX::XMMATRIX CharacterPose::HeadTransform() const {
  using namespace DirectX;
  // The frozen mesh contains the neck as well as the cranium. Rotate that
  // assembly at its base; a jaw-height pivot swings its lower end out of cloth.
  return XMMatrixTranslation(0,-headPivotHeight,0)*XMMatrixRotationX(headPitch)*XMMatrixRotationY(headYaw)*
    XMMatrixTranslation(0,headPivotHeight,0)*UpperTransform();
}
DirectX::XMMATRIX CharacterPose::HeadAttachmentTransform(bool warrior) const {
  using namespace DirectX;
  // Preserve the existing facial dimensions and move the complete assembly.
  const auto fit=warrior?XMMatrixTranslation(0,-1.61f,0)*XMMatrixScaling(.92f,.97f,.92f)*
    XMMatrixTranslation(0,1.61f,0):XMMatrixIdentity();
  return fit*XMMatrixTranslation(0,-headDrop,0)*HeadTransform();
}
DirectX::XMFLOAT3 CharacterPose::HeadPoint(DirectX::XMFLOAT3 point) const {
  DirectX::XMFLOAT3 result;
  DirectX::XMStoreFloat3(&result,DirectX::XMVector3TransformCoord(DirectX::XMLoadFloat3(&point),HeadTransform()));
  return result;
}
static CharacterPose SolveCharacterPose(float swing,float gait,bool shield,animation::Sample& dynamics,
    rpg::WeaponForm form,visual::BodyModel model,animation::PelvisSpring* spring,float dt,const animation::IncomingPlants& landingPlan={}) {
  using namespace DirectX;
  // FootSolver already publishes the contacts, takeoff snapshot and
  // pelvis limit in model metres. Applying stature here a second time
  // would move an anchored toe while the root travels over it.
  swing=std::isfinite(swing)?std::clamp(swing,0.f,1.f):0;
  gait=std::isfinite(gait)?std::clamp(gait,-1.f,1.f):0;
  const float air=animation::Unit(dynamics.air),rise=animation::Signed(dynamics.rise);
  const float landing=animation::Unit(dynamics.landing),hit=animation::Unit(dynamics.hit);
  const float breath=animation::Signed(dynamics.breath),sway=animation::Signed(dynamics.sway);
  const float travel=animation::Unit(dynamics.travel);
  const float dash=animation::Unit(dynamics.dash),brake=animation::Unit(dynamics.dashBrake);
  const float dashImpact=animation::Unit(dynamics.dashImpact);
  const float sidestep=dynamics.retreat?animation::Signed(dynamics.dodgeSide):0;
  const float driveSign=dynamics.retreat?-(1-.5f*std::abs(sidestep)):1.f;
  // The drive/bracing pose takes priority over an earlier attack or cast pose.
  const float burst=std::max(dash,brake);
  const bool carried=dynamics.attackSeconds<0 && dynamics.carriedAttackWeight>0;
  const bool newStrike=dynamics.authoredGait&&dynamics.authoredStrikeWeight>0;
  const bool bow=dynamics.authoredGait&&dynamics.authoredEquipment==playerclips::Equipment::Bow;
  if(bow)shield=false;
  const bool heavy=newStrike?dynamics.authoredStrikeHeavy:carried?dynamics.carriedHeavyAttack:dynamics.heavyAttack;
  auto stroke=combat::Sample(carried?dynamics.carriedAttackSeconds:dynamics.attackSeconds,heavy);
  const bool timed=dynamics.attackSeconds>=0 || carried || newStrike;
  const bool authoredAttack=timed&&(newStrike||form==rpg::WeaponForm::Blade||form==rpg::WeaponForm::Mace||form==rpg::WeaponForm::Cleaver);
  const auto selectedClip=heavy?playerclips::Clip::LegacyOverhead:playerclips::Clip::LegacySlash;
  const auto attackClip=newStrike?dynamics.authoredStrike:authoredAttack?playerclips::Sample(selectedClip,
    playerclips::AttackPhase(selectedClip,carried?dynamics.carriedAttackSeconds:dynamics.attackSeconds,combat::StrokeStart(heavy),combat::Contact(heavy),combat::Duration(heavy))):playerclips::Frame{};
  const float authoredAir=air*(1-animation::Unit(dynamics.departure))*(1-burst);
  const float flight=dynamics.flightPhase>=0?animation::Unit(dynamics.flightPhase):animation::Unit((1-rise)*.5f);
  auto jumpClip=authoredAir>0?playerclips::Sample(dynamics.authoredGait?playerclips::Clip::Jump:playerclips::Clip::LegacyJump,
    dynamics.authoredGait?playerclips::FlightPhase(flight):.23f+.53f*flight):playerclips::Frame{};
  if(dynamics.authoredGait&&authoredAir>0)jumpClip=playerclips::Blend(jumpClip,
    playerclips::Sample(playerclips::Clip::Fall,.5f),animation::Unit(dynamics.extendedFall));
  const bool authoredLanding=dynamics.landingSeconds>=0&&dynamics.landingSeconds<.42f&&landing>0;
  const auto& landingTrack=playerclips::Collection()[unsigned(playerclips::Clip::Land)];
  const auto landClip=authoredLanding?playerclips::Sample(dynamics.authoredGait?playerclips::Clip::Land:playerclips::Clip::LegacyLand,
    dynamics.authoredGait?landingTrack.contact+(1-landingTrack.contact)*dynamics.landingSeconds/.42f:dynamics.landingSeconds/.42f):playerclips::Frame{};
  const bool equippedFlight=dynamics.authoredGait&&dynamics.authoredEquipment!=playerclips::Equipment::None;
  const auto equippedJump=dynamics.authoredEquipment==playerclips::Equipment::Staff?playerclips::Clip::StaffJump:
    dynamics.authoredEquipment==playerclips::Equipment::Bow?playerclips::Clip::BowJump:playerclips::Clip::SwordJump;
  const bool trackedArms=dynamics.authoredGait&&dynamics.flightArms>=0;
  const float armAir=trackedArms?animation::Unit(dynamics.flightArms)*(1-burst):authoredAir;
  const bool armLanding=trackedArms?dynamics.armLandingSeconds>=0&&dynamics.armLandingSeconds<.42f:authoredLanding;
  const float armAge=trackedArms?dynamics.armLandingSeconds:dynamics.landingSeconds;
  const float armLandingWeight=trackedArms?armAir:landing;
  const auto flightArms=trackedArms?animation::AuthoredArmFrame(dynamics):armAir>0&&dynamics.authoredGait?
    playerclips::Sample(equippedFlight?equippedJump:playerclips::Clip::Jump,playerclips::FlightPhase(flight)):jumpClip;
  const auto& jumpTrack=playerclips::Collection()[unsigned(playerclips::Clip::Jump)];
  const auto landingArms=trackedArms?flightArms:armLanding&&dynamics.authoredGait?playerclips::Sample(equippedFlight?equippedJump:playerclips::Clip::Land,
    equippedFlight?jumpTrack.landing+(1-jumpTrack.landing)*armAge/.42f:
    landingTrack.contact+(1-landingTrack.contact)*armAge/.42f):landClip;
  if(carried) {stroke.weight*=animation::Unit(dynamics.carriedAttackWeight);stroke.coil*=animation::Unit(dynamics.carriedAttackWeight);}
  if(newStrike) {stroke.weight=animation::Unit(dynamics.authoredStrikeWeight);stroke.cut=animation::SmoothStep(dynamics.authoredStrikePhase);}
  if (timed) swing=stroke.weight;
  swing*=1-burst;
  const float cast=animation::Unit(dynamics.cast)*(1-swing)*(1-hit)*(1-burst);
  CharacterPose pose;
  // A relaxed carrying hand holds the bow alone. The arrow is nocked during
  // the actual draw and stays absent through recovery and locomotion.
  if(bow)pose.bowArrow=0;
  if(bow&&newStrike) {
    const auto& track=playerclips::Collection()[unsigned(heavy?playerclips::Clip::BowPowerRelease:playerclips::Clip::BowRelease)];
    const float p=dynamics.authoredStrikePhase;
    pose.bowDraw=std::min(stroke.weight,animation::SmoothStep(p/track.contact))*(1-animation::SmoothStep((p-track.contact)/.18f));
    pose.bowStringGrip=stroke.weight*stroke.weight*stroke.weight*animation::SmoothStep(p/(track.contact*.45f))*(1-animation::SmoothStep((p-track.contact)/.055f));
    pose.bowArrow=p<=track.contact?stroke.weight*animation::SmoothStep(p/.035f):0;
  }
  pose.handCast=cast;
  // A running hand is loosely closed, rather than the flat, splayed palm of
  // a casting gesture. Occupied grips remain controlled by their equipment.
  pose.freeHandCurl=.32f+.28f*animation::Unit(dynamics.runBlend)*travel+.10f*air;
  if(dynamics.authoredGait && dynamics.heroStyle==0 && !shield) {
    // Keep the fingers soft through passing. Brace before the sword arrives,
    // then let the hand relax as the shoulder follows through.
    const float phase=dynamics.authoredPhase*motion::tau;
    const float cycle=animation::Unit(dynamics.runBlend)*travel*(1-air);
    pose.freeHandCurl+=cycle*(.182f+.066f*std::cos(phase-2.87f));
    if(newStrike) {
      const auto clip=heavy?playerclips::Clip::Overhead:playerclips::Clip::Slash;
      const float contact=playerclips::Collection()[unsigned(clip)].contact;
      const float relative=dynamics.authoredStrikePhase-contact;
      const float load=animation::SmoothStep(1+relative/contact)*
        (1-animation::SmoothStep((relative-.018f)/.19f));
      const float clench=.42f+(heavy?.37f:.31f)*load;
      pose.freeHandCurl+=stroke.weight*(clench-pose.freeHandCurl);
    }
  }
  pose.headYaw=animation::Signed(dynamics.face.yaw/.62f)*.62f;
  pose.headPitch=animation::Signed(dynamics.face.pitch/.245f)*.245f;
  // Quiet breathing belongs in the thorax. Driving the pelvis by six
  // millimetres flexed both otherwise straight support knees on every breath.
  pose.bodyLift=gait*gait*.015f*(1-air)+breath*.0006f*(1-air)-landing*.14f;
  pose.bodyLift+=jumpClip.hip*authoredAir;
  if(authoredLanding)pose.bodyLift+=(landClip.hip+.14f)*landing;
  pose.bodyLift-=dash*.09f+brake*.055f+dashImpact*.04f+animation::Unit(dynamics.dashLoad)*.035f;
  pose.upperPitch=travel*.09f+animation::Signed(dynamics.lean)*.10f+landing*.12f+air*std::max(0.f,rise)*.06f-animation::ForwardRecoil(dynamics)*.12f+sway*.015f*(1-air);
  pose.upperPitch+=jumpClip.torso.x*authoredAir;
  pose.upperPitch+=(dash*.42f-brake*.16f-dashImpact*.14f)*driveSign;
  pose.upperPitch-=cast*.08f;
  // Clip body motion is layered before foot/hand IK. Committed combat keeps
  // priority over locomotion, while contacts still compensate pelvis height.
  const float clipWeight=(1-swing)*(1-burst)*(1-hit);
  const float authoredBlend=dynamics.authoredGait?animation::Unit(dynamics.authoredBlend):0;
  pose.upperPitch-=travel*.09f*authoredBlend;
  const auto& gesture=dynamics.action;
  const float gestureWeight=animation::SmoothStep(std::max(std::hypot(gesture.left.x,gesture.left.y,gesture.left.z),
    std::hypot(gesture.right.x,gesture.right.y,gesture.right.z))/.25f);
  const float castLayer=std::max(cast,std::max(gestureWeight,animation::Unit(gesture.open))*(1-burst)*(1-hit));
  const float authoredWeight=authoredBlend*clipWeight*(1-air)*(1-castLayer);
  float gaitAmount=0;for(float w:dynamics.gaitWeights)gaitAmount+=animation::Unit(w);
  gaitAmount=animation::Unit(gaitAmount);
  auto gaitClip=dynamics.authoredMotion;
  const auto guardClip=playerclips::Sample(dynamics.authoredEquipment==playerclips::Equipment::Staff?playerclips::Clip::StaffGuard:
    dynamics.authoredEquipment==playerclips::Equipment::Sword?playerclips::Clip::SwordGuard:bow?playerclips::Clip::BowGuard:playerclips::Clip::Idle,dynamics.authoredClock/4);
  const auto carryClip=playerclips::Sample(dynamics.authoredEquipment==playerclips::Equipment::Staff?playerclips::Clip::StaffCarry:
    dynamics.authoredEquipment==playerclips::Equipment::Sword?playerclips::Clip::SwordCarry:bow?playerclips::Clip::BowCarry:playerclips::Clip::Idle,dynamics.authoredClock/4);
  float ready=animation::Unit(dynamics.authoredReady);
  const bool enteringStrike=newStrike || (dynamics.authoredGait && dynamics.authoredEntryReady>=0 &&
    dynamics.authoredStrikePhase==0 && dynamics.authoredReady>dynamics.authoredEntryReady);
  if(enteringStrike&&dynamics.authoredEntryReady>=0) {
    // The wind-up departs from the actual incoming carry. Raising its base
    // toward guard at the same time doubled the first attack's acceleration.
    // Bring that base to combat guard only through the recovery after contact.
    const auto entryClip=dynamics.authoredEquipment==playerclips::Equipment::Staff?
      (heavy?playerclips::Clip::StaffSweep:playerclips::Clip::StaffThrust):bow?
      (heavy?playerclips::Clip::BowPowerRelease:playerclips::Clip::BowRelease):
      (heavy?playerclips::Clip::Overhead:playerclips::Clip::Slash);
    const float contact=playerclips::Collection()[unsigned(entryClip)].contact;
    const float recovery=animation::SmoothStep((dynamics.authoredStrikePhase-contact)/(1-contact));
    const float entry=animation::Unit(dynamics.authoredEntryReady);
    ready=entry+(ready-entry)*recovery;
  }
  auto idleClip=playerclips::Blend(carryClip,guardClip,ready);
  const auto blendDirection=[](XMFLOAT3 from,XMFLOAT3 to,float amount) {
    const auto a=XMVector3Normalize(XMLoadFloat3(&from)),b=XMVector3Normalize(XMLoadFloat3(&to));
    const float angle=std::acos(std::clamp(XMVectorGetX(XMVector3Dot(a,b)),-.9999f,1.f));
    XMFLOAT3 result;XMStoreFloat3(&result,angle>.0001f?
      (a*std::sin((1-amount)*angle)+b*std::sin(amount*angle))/std::sin(angle):a);
    return result;
  };
  if(!playerclips::HasWeaponFrame(idleClip))
    idleClip.weapon=dynamics.authoredEquipment==playerclips::Equipment::Sword?
      animation::BlendSwordReadyAim(carryClip.weapon,guardClip.weapon,ready):
      blendDirection(carryClip.weapon,guardClip.weapon,ready);
  // Retain the authored directional swing while bringing the carry towards
  // guard. The blend is presentation state, never a second combat timer.
  const float readyGait=ready*gaitAmount;
  for(unsigned i=0;i<2;++i) {
    gaitClip.hands[i].x+=(guardClip.hands[i].x-carryClip.hands[i].x)*readyGait;
    gaitClip.hands[i].y+=(guardClip.hands[i].y-carryClip.hands[i].y)*readyGait;
    gaitClip.hands[i].z+=(guardClip.hands[i].z-carryClip.hands[i].z)*readyGait;
  }
  if(gaitAmount>.00001f) {
    const auto direction=blendDirection(gaitClip.weapon,guardClip.weapon,ready);
    gaitClip.weapon={direction.x*gaitAmount,direction.y*gaitAmount,direction.z*gaitAmount};
    if(playerclips::HasWeaponFrame(gaitClip)&&playerclips::HasWeaponFrame(guardClip)) {
      auto source=dynamics.authoredMotion;
      playerclips::BlendWeaponFrame(gaitClip,source,guardClip,ready);
      gaitClip.weapon.x*=gaitAmount;gaitClip.weapon.y*=gaitAmount;gaitClip.weapon.z*=gaitAmount;
    }
  }
  const float idleWeight=authoredBlend*(1-gaitAmount)*clipWeight*(1-air)*(1-castLayer);
  // Hands are interpolated to the strike later; fading their carry here too
  // would pull the wrists towards the unarmed rest pose halfway through a cut.
  // Flight interpolates from this complete carry below. Fading it here as
  // well applies (1-air) twice and pulls the wrists through the rest pose.
  const float handAuthoredWeight=authoredBlend*(1-burst)*(1-hit)*(1-castLayer);
  const float handIdleWeight=handAuthoredWeight*(1-gaitAmount);
  pose.bodyLift+=gaitClip.hip*authoredWeight+idleClip.hip*idleWeight;
  pose.upperPitch+=gaitClip.torso.x*authoredWeight+idleClip.torso.x*idleWeight;
  pose.bodyLift+=dynamics.motion.hip*clipWeight;
  pose.upperPitch+=dynamics.motion.pitch*clipWeight;
  pose.upperYaw=animation::Signed(dynamics.bank)*.08f;
  pose.upperYaw+=dynamics.motion.yaw*clipWeight;
  pose.upperYaw+=gaitClip.torso.y*authoredWeight+idleClip.torso.y*idleWeight;
  const float carrying=(1-air)*(1-burst)*(1-swing)*(1-hit)*(1-animation::Unit(dynamics.action.open));
  if(rpg::PhysicalLauncher(form)) {pose.upperYaw-=.045f*carrying;pose.upperPitch+=.02f*carrying;}
  else if(rpg::StaffWeapon(form)) {pose.upperYaw+=.025f*carrying;pose.upperPitch-=.018f*carrying;}
  else if(form==rpg::WeaponForm::Cleaver) {pose.bodyLift-=.012f*carrying;pose.upperPitch+=.025f*carrying;}
  const float departure=animation::Unit(dynamics.departure);
  const float contactWeight=dynamics.feetActive?1.f:departure;
  const auto& sourceFeet=dynamics.feetActive?dynamics.feet:dynamics.departureFeet;
  const float support=(animation::Signed(dynamics.support)*(1-departure)+
    animation::Signed(dynamics.departureSupport)*departure)*(1-air)*(1-burst);
  const float bank=animation::Signed(dynamics.bank)*(1-air)*(1-burst);
  pose.bodyShift=support*.032f+bank*.018f;
  // Load the rear side during anticipation and transfer weight through contact.
  // Feet remain solved against their planted targets below.
  if(timed&&!newStrike)pose.bodyShift+=stroke.weight*(stroke.cut*2-1)*(heavy?.035f:.022f)*(1-air)*(1-burst);
  pose.upperRoll=-support*.035f-bank*.08f+dynamics.motion.roll*clipWeight;
  pose.upperRoll+=gaitClip.torso.z*authoredWeight+idleClip.torso.z*idleWeight;
  // Lateral contacts roll away from the blow and twist the shoulders slightly.
  // This remains above the pelvis; the existing limb IK retains foot support.
  // Bank into the departing step, then counterbalance over the outside boot.
  pose.upperRoll-=sidestep*(dash*.26f-brake*.14f-dashImpact*.09f);
  pose.upperYaw+=sidestep*(dash*.16f-brake*.07f);
  pose.upperRoll-=animation::Signed(dynamics.hitSide)*.10f;
  pose.upperYaw+=animation::Signed(dynamics.hitSide)*.07f;
  // The shoulders counter the planted-leg transfer; descending opens the
  // chest and lowers the hips before the existing impact compression.
  pose.upperYaw+=animation::Signed((sourceFeet[0].z-sourceFeet[1].z)/.6f)*.072f*(1-swing)*contactWeight*(1-authoredBlend);
  const float actionWeight=(1-burst)*(1-hit);
  auto action=dynamics.action*(actionWeight*(newStrike?1-stroke.weight:1));
  if(newStrike && !shield && (rpg::StaffWeapon(form)||form==rpg::WeaponForm::Scepter)) {
    // Authored attacks own the weapon hand, but an invocation still needs
    // its free-hand path. Suppressing every additive channel at full stroke
    // weight erased the spell gesture and pinned the supporting staff hand.
    const float bodyWeight=actionWeight*(1-.5f*stroke.weight);
    // The clip already provides the broad arm travel; retain a half-strength
    // additive path at its peak instead of stacking two full-sized reaches.
    action.left=dynamics.action.left*bodyWeight;
    action.open=dynamics.action.open*actionWeight;
    action.pitch=dynamics.action.pitch*bodyWeight;action.yaw=dynamics.action.yaw*bodyWeight;
    action.roll=dynamics.action.roll*bodyWeight;action.hip=dynamics.action.hip*bodyWeight;
  }
  pose.upperPitch+=action.pitch; pose.upperYaw+=action.yaw; pose.upperRoll+=action.roll;
  pose.bodyLift+=action.hip*(1-air);
  pose.handCast=std::max(pose.handCast,animation::Unit(action.open));
  pose.upperPitch-=air*animation::SmoothStep(-rise)*.08f;
  pose.bodyLift-=air*animation::SmoothStep(-rise)*.025f;
  if (timed) {
    if(authoredAttack) {
      const float w=stroke.weight*(1-burst);
      pose.upperYaw+=attackClip.torso.y*w;pose.upperPitch+=attackClip.torso.x*w;pose.upperRoll+=attackClip.torso.z*w;
      if(!newStrike)pose.upperYaw+=w*((heavy?-.46f:-.36f)+stroke.cut*.82f);
      pose.bodyLift+=attackClip.hip*w*(1-air);
    } else {
      pose.upperYaw+=stroke.weight*((heavy?-.46f:-.36f)+stroke.cut*.82f)*(1-burst);
      pose.upperPitch+=stroke.weight*(-.10f+stroke.cut*.22f)*(1-burst);
      pose.bodyLift-=stroke.coil*(heavy?.065f:.035f)*(1-air);
    }
  }
  // Full-body source channels share the same layer weights as the chest.
  // Feet retain world anchors; the pelvis moves over them and IK compensates.
  XMFLOAT3 sourceChest{};
  const auto addBody=[&](const playerclips::Frame& f,float weight) {
    pose.pelvisRotation.x+=f.pelvis.x*weight;pose.pelvisRotation.y+=f.pelvis.y*weight;pose.pelvisRotation.z+=f.pelvis.z*weight;
    pose.bodyShift+=f.shift.x*weight;pose.bodyForward+=f.shift.y*weight;
    const float w=animation::Unit(f.articulated)*weight;pose.spineWeight+=w;
    if(f.articulated>0){sourceChest.x+=f.torso.x*weight;sourceChest.y+=f.torso.y*weight;sourceChest.z+=f.torso.z*weight;}
    for(unsigned i=0;i<2;++i){
      XMStoreFloat3(&pose.spineRotation[i],XMLoadFloat3(&pose.spineRotation[i])+XMLoadFloat3(&f.spine[i])*weight);
      XMStoreFloat3(&pose.shoulderOffset[i],XMLoadFloat3(&pose.shoulderOffset[i])+XMLoadFloat3(&f.shoulders[i])*weight);
    }
  };
  addBody(gaitClip,authoredWeight);addBody(idleClip,idleWeight);
  pose.pelvisRotation.y+=animation::TravelHeading(dynamics.gaitWeights,dynamics.runBlend)*.75f*authoredWeight;
  addBody(jumpClip,authoredAir*(1-swing));
  if(authoredLanding)addBody(landClip,landing*(1-swing));
  if(newStrike)addBody(attackClip,stroke.weight*(1-air)*(1-burst));
  if(newStrike && (dynamics.authoredEquipment==playerclips::Equipment::Sword || bow)) {
    const auto clip=bow?(heavy?playerclips::Clip::BowPowerRelease:playerclips::Clip::BowRelease):(heavy?playerclips::Clip::Overhead:playerclips::Clip::Slash);
    const float contact=playerclips::Collection()[unsigned(clip)].contact;
    const auto motion=dynamics.authoredMechanicsTracked?dynamics.authoredMechanics:
      animation::AttackWeight(bow,heavy,dynamics.authoredStrikePhase,contact);
    const float weight=stroke.weight*(1-air)*(1-burst)*(1-hit);
    pose.upperPitch+=motion.pitch*weight;pose.upperYaw+=motion.yaw*weight;pose.upperRoll+=motion.roll*weight;
    pose.bodyLift+=motion.lift*weight;pose.bodyShift+=motion.side*weight;pose.bodyForward+=motion.forward*weight;
    pose.pelvisRotation.x+=motion.pelvisPitch*weight;pose.pelvisRotation.y+=motion.pelvisYaw*weight;pose.pelvisRotation.z+=motion.pelvisRoll*weight;
  }
  std::array<XMFLOAT3,2> elbowPoles{};
  if(newStrike){
    const auto motion=dynamics.authoredAccent*(stroke.weight*(1-air)*(1-burst)*(1-hit));
    pose.upperPitch+=motion.pitch;pose.upperYaw+=motion.yaw;pose.upperRoll+=motion.roll;
    pose.bodyLift+=motion.lift;pose.bodyShift+=motion.side;pose.bodyForward+=motion.forward;
    pose.pelvisRotation.x+=motion.pelvisPitch;pose.pelvisRotation.y+=motion.pelvisYaw;pose.pelvisRotation.z+=motion.pelvisRoll;
  }
  const auto performance=animation::Perform(dynamics,flight);
  auto take=performance.pose;
  pose.expression=dynamics.face;
  if(performance.weight>0 && dynamics.expressionMix>0) {
    auto& face=pose.expression;
    const float w=animation::Unit(dynamics.authoredBlend)*animation::Unit(dynamics.expressionMix);
    const auto authored=take.expression;
    // Preserve procedural blinks, flinches, speech and explicit gaze.
    // Only use the lateral glance in the portion the live target leaves free.
    const float attention=std::max(animation::Unit(dynamics.lookAuthority),animation::Unit(dynamics.focusWeight));
    face.blink=std::max(face.blink,animation::Unit(authored.x)*w);
    face.focus=animation::Unit(face.focus+(1-face.focus)*authored.y*w);
    face.eyeYaw=std::clamp(face.eyeYaw+authored.z*.19f*w*(1-attention),-.22f,.22f);
  }
  pose.mantle=dynamics.cloak;
  if(performance.weight>0 && pose.mantle.active) {
    // Layer authored folds over inertial drag. Front/back and lateral
    // motion use the same pinned curve for the shadow and colour passes.
    const auto& top=take.drape[0];
    const auto& mid=take.drape[1];
    const auto& hem=take.drape[2];
    auto& cloth=pose.mantle;
    const float w=performance.weight;
    // The recorded forward stride already has a wake. Remove its aft
    // bias on side and reverse travel. The solver owns lateral momentum,
    // so changing a gait weight never teleports the hem to the other side.
    const float other=animation::Unit(dynamics.gaitWeights[1]+dynamics.gaitWeights[2]+dynamics.gaitWeights[3]);
    const float trail=w*(1-.85f*other*(1-stroke.weight));
    const auto gather=[](float x,float limit) {
      // Round the last third of travel. A hard stop made the binding
      // stay perfectly still while the character changed direction.
      const float band=limit/3,free=limit-band;
      const float excess=std::max(0.f,std::abs(x)-free);
      return std::abs(x)<=free?x:std::copysign(free+band*excess/std::hypot(band,excess),x);
    };
    cloth.midSide=gather(cloth.midSide+trail*(.57f*mid.x+.26f*top.x),.10f);
    cloth.hemSide=gather(cloth.hemSide+trail*.65f*hem.x,.20f);
    cloth.midBack=std::clamp(cloth.midBack*(1-.28f*trail)-trail*(mid.z*.58f+top.z*.23f),0.f,.16f);
    cloth.hemBack=std::clamp(cloth.hemBack*(1-.28f*trail)-trail*hem.z*.71f,0.f,.39f);
    cloth.twist=std::clamp(cloth.twist+trail*(hem.x-2*mid.x+top.x)*.50f,-.055f,.055f);
  }
  const auto aim=dynamics.focusPoint;
  const float range=std::hypot(aim.x,aim.z);
  const float aimWeight=range>.25f && std::isfinite(range+aim.y) && newStrike?
    animation::Unit(dynamics.focusWeight)*animation::SmoothStep((range-.25f)/.35f)*
    animation::SmoothStep(aim.z/range/.40f):0.f;
  if(aimWeight>0) {
    const float load=performance.arms*stroke.weight*aimWeight;
    const float pitch=std::clamp(std::atan2(1.43f-aim.y,range),-.54f,.54f)*load;
    const float yaw=std::clamp(std::atan2(aim.x,aim.z),-.76f,.76f)*load;
    const auto correction=XMQuaternionRotationRollPitchYaw(pitch,yaw,0);
    for(auto& limb:take.side) {
      XMStoreFloat3(&limb.reach,XMVector3Rotate(XMLoadFloat3(&limb.reach),correction));
      XMStoreFloat3(&limb.elbow,XMVector3Rotate(XMLoadFloat3(&limb.elbow),correction));
    }
    XMStoreFloat4(&take.weapon,XMQuaternionMultiply(XMLoadFloat4(&take.weapon),correction));
    take.chest.y+=yaw*.70f;take.chest.x+=pitch*.54f;
    take.head.y+=yaw*.30f;take.head.x+=pitch*.46f;
  }
  const float bodyWeight=performance.weight;
  if(bodyWeight>0) {
    const float base=bodyWeight*(1-.52f*travel)*(1-.56f*landing);
    pose.upperPitch+=(take.chest.x-pose.upperPitch)*bodyWeight;
    pose.upperYaw+=(take.chest.y-pose.upperYaw)*bodyWeight;
    pose.upperRoll+=(take.chest.z-pose.upperRoll)*bodyWeight;
    pose.bodyShift+=(take.shift.x-pose.bodyShift)*base;
    pose.bodyForward+=(take.shift.z-pose.bodyForward)*base;
    pose.bodyLift+=(take.shift.y-pose.bodyLift)*base;
    XMStoreFloat3(&pose.pelvisRotation,XMVectorLerp(XMLoadFloat3(&pose.pelvisRotation),XMLoadFloat3(&take.pelvis),base));
    // The torso aims at the target. Let the hips follow the two boot
    // tracks underneath it, even when the upper-body take is at full weight.
    const float heading=animation::TravelHeading(dynamics.gaitWeights,dynamics.runBlend);
    pose.pelvisRotation.y+=heading*.75f*base*authoredWeight*contactWeight;
  }
  if(dynamics.feetActive && dynamics.swordDrive>0 && contactWeight>0) {
    // Follow whichever foot actually caught the stop. Press the front
    // hip over the foot while the chest finishes travelling over it.
    const float span=sourceFeet[1].z-sourceFeet[0].z;
    const float direction=animation::Signed(span/.28f);
    const float load=dynamics.swordDrive*animation::SmoothStep(dynamics.baseSettled)*
      contactWeight*(1-air)*(1-landing)*(1-hit)*(1-burst);
    pose.bodyShift+=.047f*direction*load;
    pose.bodyLift+=.028f*load;
    pose.pelvisRotation.z-=.054f*direction*load;
    pose.upperRoll+=.042f*direction*load;
    pose.upperPitch-=.047f*load;
  }
  // The source step was recorded on level ground with a free root.
  // Once the rear boot is planted, drive the lunge over the lead foot
  // without folding the whole spine or forcing the back shin past the toe.
  const float cutting=dynamics.heroStyle==0 && form==rpg::WeaponForm::Blade?
    performance.arms*stroke.weight*(1-performance.counter)*(1-hit)*(1-burst):0.f;
  if(cutting>0) {
    const float transfer=cutting*contactWeight*(1-air);
    const float low=animation::SmoothStep((pose.upperPitch-.045f)/.32f);
    const float hinge=low*cutting;
    const float flexion=std::max(0.f,pose.upperPitch-.085f)*.45f*hinge;
    pose.upperPitch-=flexion;
    pose.headPitch+=.48f*flexion;
    pose.upperRoll*=1-.38f*hinge;
    pose.upperYaw*=1-.16f*hinge;
    pose.bodyForward*=1-.55f*transfer;
    pose.bodyShift*=1-.38f*transfer;
    pose.bodyLift+=.39f*transfer*std::max(0.f,-.018f-pose.bodyLift);
  }
  // Blend the loaded runner towards one compression per support. The
  // ankle solver below still has final say on extension and terrain.
  const float forwardRun=dynamics.authoredGait?
    animation::Unit(dynamics.gaitWeights[0])*animation::Unit(dynamics.runBlend)*travel*
    contactWeight*(1-air)*(1-landing)*(1-burst)*(newStrike?1.f:1-swing)*(1-hit)*(1-cast):0.f;
  if(forwardRun>0) {
    const float phase=motion::tau*dynamics.authoredPhase;
    const float load=std::cos(2*(phase-.43f));
    const float side=std::cos(phase-.58f);
    // A single low point over each support leg. The previous separate
    // push pulse compressed the runner a second time before toe-off.
    // Broaden the bottom of the arc so the rear knee still has room
    // to unfold before the shorter, airborne part of the stride.
    // Let the pelvis keep rising after the toe rolls off. Concentrate
    // the extra extension in flight so it does not lift a planted sole.
    const float airborneArc=.5f-.5f*std::cos(2*phase-1.20f);
    // Keep the runner's vertical velocity continuous across a weapon
    // action. The upper body can coil without cancelling the support leg.
    const float supportArc=-.070f+airborneArc*(.068f+.008f*airborneArc)+.002f*std::cos(4*phase-1.81f);
    const float runner=animation::SmoothStep(forwardRun/.93f);
    pose.bodyLift+=.96f*runner*(supportArc-pose.bodyLift);
    // The source lunge moves a stationary root over a planted boot.
    // Keep that drive in the chest while travelling: the pelvis is
    // already moving with the simulation and must stay between the feet.
    pose.bodyForward*=1-.78f*runner*swing;
    // Delay the hip just through the trailing toe pivot. This preserves
    // flexion as the pelvis passes the end of the support lane.
    const float pushOff=std::cos(2*phase-2.68f);
    // The source also translates the pelvis along the track. Retain
    // the slow lunge, attenuate its stride-frequency component on a run.
    pose.bodyForward*=1-.52f*runner*(1-swing);
    pose.bodyForward-=.026f*runner*pushOff;
    pose.bodyShift-=.012f*side*forwardRun;
    pose.pelvisRotation.z+=.027f*side*forwardRun;
    pose.upperRoll-=.023f*side*forwardRun;
    pose.upperPitch+=.015f*std::cos(2*(phase-.87f))*forwardRun;
    pose.headPitch-=.044f*(1+.48f*load)*forwardRun;
    pose.headYaw-=.45f*pose.upperYaw*forwardRun;
  }
  // On a climb lead with the chest. On a descent lower the hips and
  // brake through the support knee. Counterbalance a side slope through
  // the pelvis while preserving the gaze and both world-space foot anchors.
  const float grade=animation::Signed(dynamics.grade),cross=animation::Signed(dynamics.crossfall);
  const float groundedWeight=(1-air)*(1-burst);
  const float strideLoad=animation::Unit(dynamics.travel)*groundedWeight;
  const float brace=std::max(0.f,-grade)*strideLoad;
  const float lean=grade*strideLoad*(grade>0?.34f:.20f)*(1-.66f*stroke.weight);
  pose.upperPitch+=lean;pose.headPitch-=lean*.68f;
  // Carry the sternum ahead of the hips while sprinting. The scapula on
  // the reaching side glides over the ribs before the wrist comes through.
  // Follow the arm layer through a take-off or cut, not the binary ground
  // contact: the entire shoulder girdle should travel with the weapon.
  const float sprint=dynamics.authoredGait?
    animation::Unit(dynamics.gaitWeights[0])*animation::Unit(dynamics.runBlend)*travel*
    performance.arms*(1-performance.action)*(1-performance.flight)*(1-hit)*(1-burst)*(1-cast):0.f;
  if(sprint>0) {
    const float phase=motion::tau*dynamics.authoredPhase;
    const float reach=std::cos(phase+.43f)*sprint;
    const float pitch=(.113f+.016f*std::cos(2*phase-1.92f))*sprint;
    pose.upperPitch+=pitch;
    pose.headPitch-=.71f*pitch;
    // Carry the sternum through the stride. Keep the head level
    // and leave most of the reach to the shoulder blades and elbows.
    pose.upperYaw-=.031f*reach;
    pose.upperYaw*=1-.16f*sprint;
    pose.headYaw+=.024f*reach;
    pose.bodyShift*=1-.27f*sprint;
    for(unsigned i=0;i<2;++i) {
      const float drive=i?reach:-reach;
      auto& joint=pose.shoulderOffset[i];
      joint.z+=drive*(i?.016f:.022f);
      joint.y+=.007f*drive-.005f*sprint*std::cos(2*phase-.64f);
    }
  }
  pose.upperRoll-=cross*groundedWeight*.11f;
  pose.pelvisRotation.z+=cross*groundedWeight*.31f;
  pose.bodyShift+=cross*groundedWeight*.034f;
  pose.bodyForward+=grade*strideLoad*.047f;
  pose.bodyLift-=brace*.066f+std::abs(cross)*strideLoad*.021f;
  pose.spineWeight=animation::Unit(pose.spineWeight);
  // Archery turns the torso side-on while the eyes continue toward the shot.
  // This moves the complete head attachment; it never changes facial geometry.
  if(bow)pose.headYaw-=pose.upperYaw*authoredBlend*(1-cast)*(1-bodyWeight);
  pose.headYaw+=take.head.y*bodyWeight;
  pose.headPitch+=take.head.x*bodyWeight;
  const auto finalChest=XMVectorSet(pose.upperPitch,pose.upperYaw,pose.upperRoll,0);
  const auto residual=finalChest*pose.spineWeight-XMLoadFloat3(&sourceChest);
  for(unsigned i=0;i<2;++i)XMStoreFloat3(&pose.spineRotation[i],XMLoadFloat3(&pose.spineRotation[i])+
    finalChest*(1-pose.spineWeight)+residual*(i?.60f:.25f));
  if(bodyWeight>0)for(unsigned i=0;i<2;++i) {
    const auto segment=XMVectorLerp(XMLoadFloat3(&pose.pelvisRotation),finalChest,i?.68f:.29f);
    XMStoreFloat3(&pose.spineRotation[i],XMVectorLerp(XMLoadFloat3(&pose.spineRotation[i]),segment,bodyWeight));
  }
  for(int i=0;i<2;++i) {
    const XMFLOAT3 fallback{i==0?-.8f:.8f,-.2f,-1};
    auto pole=XMLoadFloat3(&fallback);
    const auto addPole=[&](const playerclips::Frame& f,float w) {
      const auto p=XMLoadFloat3(&f.elbows[i]);
      if(XMVectorGetX(XMVector3LengthSq(p))>.0001f)pole=XMVectorLerp(pole,XMVector3Normalize(p),std::clamp(w,0.f,1.f));
    };
    addPole(idleClip,authoredBlend*(1-gaitAmount));addPole(gaitClip,authoredBlend*gaitAmount);
    if(armLanding)addPole(landingArms,armLandingWeight);else addPole(flightArms,armAir);
    if(newStrike)addPole(attackClip,stroke.weight*(1-burst)*(1-hit));
    XMStoreFloat3(&elbowPoles[i],XMVector3Normalize(pole));
    elbowPoles[i]=pose.UpperDirection(elbowPoles[i]);
  }
  std::array<XMFLOAT3,2> contacts{};
  if (contactWeight>0) for (int i=0;i<2;++i) {
    const auto& foot=sourceFeet[i];
    const float hip=pose.PelvisPoint({i==0?-CharacterPose::hipHalfWidth:CharacterPose::hipHalfWidth,.93f,0}).x;
    // Use the same bounded contact for standing and departure, including its
    // heading. Losing the heading at release visibly twists a turning boot.
    float x=std::isfinite(foot.x)?foot.x-hip:0,z=std::isfinite(foot.z)?foot.z:0;
    const float distance=std::hypot(x,z),scale=distance>.58f?.58f/distance:1.f;
    x*=scale; z*=scale;
    const float y=std::isfinite(foot.y) && foot.y>=-.2f && foot.y<=1.f?std::clamp(foot.y,-.16f,.76f):.17f;
    contacts[i]={hip+x,y,z};
    pose.footYaw[i]=std::isfinite(foot.yaw)?std::remainder(foot.yaw,motion::tau)*contactWeight:0;
    pose.footPitch[i]=std::isfinite(foot.pitch)?std::clamp(foot.pitch,-.3f,1.3f)*contactWeight:0;
    const auto& sole=dynamics.feetActive?dynamics.soles[i]:dynamics.departureSoles[i];
    pose.soles[i]={animation::Signed(sole.grade)*contactWeight,animation::Signed(sole.bank)*contactWeight,
                   std::min(visual::Sole::maxFlex,animation::Unit(sole.flex))*contactWeight};
  }
  // The push leg sweeps back, then the opposite leg reaches into the catch.
  const float drive=1-2*animation::SmoothStep((animation::Unit(dynamics.dashPhase)-.20f)/.50f);
  std::array<XMFLOAT3,2> targets{};
  std::array<float,2> strides{};
  pose.unconstrainedLift=pose.bodyLift;
  for (int i=0;i<2;++i) {
    const float side=i==0?-1.f:1.f,stride=side*(gait*(1-burst)+(dash*.95f*drive-brake*.65f)*driveSign)*(1-air);
    strides[i]=stride;
    const float positiveRise=std::max(0.f,rise),step=std::max(0.f,stride);
    const float descent=animation::SmoothStep(-rise);
    const float lift=air*(.17f*(1-.85f*descent)+positiveRise*positiveRise*.15f+(i==0?.045f:0)*(1-descent))*
      (1-animation::Unit(dynamics.takeoff)*(i==0?.45f:.9f));
    auto& target=targets[i];
    target={side*(CharacterPose::standingHalfWidth+air*.015f),.17f+step*step*.055f+lift,stride*.22f+air*(i==0?.13f:-.10f)*(1-descent)};
    if(sidestep!=0 && burst>0) {
      const bool lead=side*sidestep>0;
      const float reach=lead?(.17f*brake+.11f*dash*(1-drive)):(.12f*dash*(1+drive));
      // The outside foot opens into the catch while the trailing knee folds.
      target.x+=side*reach*(1-air);
      target.y+=dash*(lead?.075f:.13f)*(1-air);
      pose.footYaw[i]+=sidestep*(lead?.33f:.14f)*burst;
    }
    if(authoredAir>0) {
      const auto delta=jumpClip.feet[i];const XMFLOAT3 authored{side*.18f+delta.x,.17f+delta.y,delta.z};
      target={target.x+(authored.x-target.x)*authoredAir,target.y+(authored.y-target.y)*authoredAir,target.z+(authored.z-target.z)*authoredAir};
      pose.footPitch[i]+=jumpClip.ankles[i].x*authoredAir*(1-contactWeight);
      pose.footYaw[i]+=jumpClip.ankles[i].y*authoredAir*(1-contactWeight);
      if(dynamics.flightPhase>=0){
        // A moving takeoff keeps its leading leg. The old fixed tuck brought
        // both legs together regardless of the stride that launched the jump.
        // Fade back to the authored landing extension before ground contact.
        const float lead=animation::Signed((dynamics.departureFeet[0].z-dynamics.departureFeet[1].z)/.45f);
        const float leg=i==0?1.f:-1.f,envelope=std::sin(flight*motion::tau*.5f)*authoredAir;
        target.z+=leg*lead*.07f*envelope;
        target.y=std::max(.17f,target.y+leg*(lead*.045f-std::abs(lead)*.015f)*envelope);
      }
    }
    if (contactWeight>0) {
      target={target.x+(contacts[i].x-target.x)*contactWeight,
        target.y+(contacts[i].y-target.y)*contactWeight,target.z+(contacts[i].z-target.z)*contactWeight};
    }
    if(bodyWeight>0) {
      // A stationary guard or lunge can change the base of support on level
      // ground. Moving, banked and stepped contacts keep their world anchors.
      // A heel rolling off the ground is not a change in terrain height.
      // Use the measured recovery envelope for world-locked feet. Otherwise
      // a two-centimetre change could apply the whole lunge within one frame.
      const bool locked=dynamics.feetActive&&dynamics.authoredGait;
      const float uneven=std::max(std::max(std::abs(grade),std::abs(cross)),locked?0.f:std::abs(contacts[0].y-contacts[1].y)*6);
      const float plant=bodyWeight*(locked?dynamics.baseSettled:1.f)*(1-air)*(1-animation::SmoothStep(travel/.35f))*
        (1-animation::SmoothStep(uneven/.14f));
      const auto& offset=performance.step[i];
      // World-space sword steps already include the lunge, sole pivot and
      // lift. Applying the take's translation again slid a planted boot.
      const bool plantedCut=locked&&dynamics.heroStyle==0&&dynamics.heroTechnique<.5f&&
        dynamics.clash.counter<0&&dynamics.authoredStrikeWeight>0;
      if(!plantedCut) {
        target.x+=offset.x*plant;target.z+=offset.z*plant;
        target.y+=std::max(0.f,offset.y)*plant;
      }
      const auto& tuck=performance.tuck[i];
      const float free=performance.flight*(1-contactWeight)*bodyWeight;
      target.x+=(tuck.x-target.x)*free;
      target.y+=(.055f+tuck.y-target.y)*free;
      target.z+=(tuck.z-target.z)*free;
    }
    // Fit both targets before solving either leg, including fallback/preview
    // poses without a world contact controller. With anatomical shin length,
    // even breathing can otherwise lift a standing ankle beyond its reach.
    // Retaining this fit through departure also prevents a takeoff hip snap.
    const auto hip=pose.PelvisPoint({side*CharacterPose::hipHalfWidth,.93f,0});
    const float x=target.x-hip.x,z=target.z-hip.z;
    // Keep a small non-singular bend without reintroducing a visible idle
    // crouch. The solver itself reserves 0.05 mm of extension.
    const float movingLoad=dynamics.authoredGait?contactWeight*animation::SmoothStep((travel-.17f)/.24f):0;
    const float reach=CharacterPose::thigh+CharacterPose::shin-.0002f-.009f*movingLoad;
    // A planted leg constrains the body; a recovering leg is free to shorten
    // its reach. Fitting the pelvis to both ankle targets dragged the entire
    // runner down every time the trailing foot left its reach sphere.
    const float fit=dynamics.authoredGait&&contactWeight>0?animation::Unit(
      dynamics.feetActive?dynamics.feetReachWeight[i]:dynamics.departureReachWeight[i]):1.f;
    const float hipOffset=hip.y-pose.bodyLift;
    const float limit=target.y+std::sqrt(std::max(0.f,reach*reach-x*x-z*z))-hipOffset;
    const float cushion=.034f*movingLoad;
    const float gap=limit-pose.bodyLift;
    const float edge=std::max(0.f,cushion-std::abs(gap));
    pose.bodyLift+=(std::min(0.f,gap)-edge*edge/(4*cushion+.00001f))*fit*fit;
    // Predict with the same hip frame and leg lengths used for the real
    // contact. The forecast only lowers the centre of mass, never drags
    // an unloaded boot to its final position.
    const auto& incoming=landingPlan[i];
    if(incoming.load>0) {
      const float dx=incoming.ankle.x-hip.x,dz=incoming.ankle.z-hip.z;
      const float arrival=incoming.ankle.y+std::sqrt(std::max(0.f,reach*reach-dx*dx-dz*dz))-hipOffset;
      pose.bodyLift=std::min(pose.bodyLift,pose.unconstrainedLift+incoming.load*(arrival-.008f-pose.unconstrainedLift));
    }
  }
  if(spring) {
    // Smooth the release of the reach correction only. Fit the knees to
    // this height now, before the cloak, tassets and boots take samples.
    const float limit=pose.bodyLift-pose.unconstrainedLift;
    if(!spring->ready) {
      spring->offset=limit;spring->velocity=0;spring->ready=true;
    } else {
      motion::Spring(spring->offset,spring->velocity,limit,35,dt);
      if(spring->offset>limit) {
        spring->offset=limit;
        spring->velocity=std::min(0.f,spring->velocity);
      }
    }
    dynamics.pelvisLimit=pose.unconstrainedLift+spring->offset;
    dynamics.pelvisStabilized=true;
  }
  if(dynamics.pelvisStabilized&&std::isfinite(dynamics.pelvisLimit))
    pose.bodyLift=std::min(pose.bodyLift,std::clamp(dynamics.pelvisLimit,-.45f,.30f));
  // Release the planted pelvis constraint with the departing foot arrangement.
  // Dropping it in one frame pops the body upward during a repeat jump or a
  // takeoff from a long stride. This affects the pose, never the ballistic root.
  if(departure>0 && dynamics.departurePelvisStabilized && std::isfinite(dynamics.departurePelvisLimit)) {
    const float departureLift=std::min(pose.bodyLift,std::clamp(dynamics.departurePelvisLimit,-.45f,.30f));
    pose.bodyLift+=(departureLift-pose.bodyLift)*departure;
  }
  XMFLOAT3 supportingCarryHand{},primaryCarryHand{};
  for (int i=0;i<2;++i) {
    const float side=i==0?-1.f:1.f;
    XMFLOAT3 knee{std::sin(pose.pelvisRotation.y)*.35f,0,std::cos(pose.pelvisRotation.y)};
    auto bend=XMLoadFloat3(&knee);
    const auto addKnee=[&](const playerclips::Frame& f,float w){
      auto authored=XMLoadFloat3(&f.knees[i]);
      if(XMVectorGetX(XMVector3LengthSq(authored))>.0001f){
        authored=XMVector3Normalize(XMVector3TransformNormal(authored,pose.PelvisTransform()));
        bend=XMVectorLerp(bend,authored,animation::Unit(w));
      }
    };
    addKnee(gaitClip,authoredWeight);addKnee(jumpClip,authoredAir);
    // A narrower pelvis needs a small outward knee swivel during side travel.
    // The source poles were fitted to the old wide hips and pulled the knees
    // together even with separate ankle tracks. Keep the swivel in the travel
    // frame; fixed-length IK still owns both bones and the planted ankle.
    const float lateralTravel=std::abs(dynamics.gaitWeights[3]-dynamics.gaitWeights[2])*authoredWeight;
    const float trackHeading=animation::TravelHeading(dynamics.gaitWeights,dynamics.runBlend);
    // Point the patella along the travel plane as the hips open.
    // Retain the authored outward swivel, especially on the inside leg.
    const auto line=XMVectorSet(std::sin(trackHeading),0,std::cos(trackHeading),0);
    bend=XMVectorLerp(bend,line,.64f*lateralTravel);
    bend+=XMVectorSet(side*std::cos(trackHeading),0,-side*std::sin(trackHeading),0)*(.12f*lateralTravel);
    const auto root=pose.PelvisPoint({side*CharacterPose::hipHalfWidth,.93f,0});
    if(dynamics.authoredGait && contactWeight>0) {
      // Resolve each patella in its own boot frame. During a reversal
      // the two soles can have very different headings. Rotate the pole
      // towards the toe rail, keeping a small outward allowance for the
      // inside leg and never changing the planted point or segment lengths.
      // Support can arrive in one display frame on a short recovery.
      // Guide the knee throughout the free swing, well before contact.
      const float s=std::sin(pose.footYaw[i]),c=std::cos(pose.footYaw[i]);
      const float offset=(targets[i].x-root.x)*c-(targets[i].z-root.z)*s;
      const float guide=.36f*std::tanh(4.2f*offset)+.037f*side;
      const auto rail=XMVector3Normalize(XMVectorSet(s+c*guide,0,c-s*guide,0));
      // In a stop the gait weights decay before the last lateral
      // support releases. Keep that knee over its still-turned boot.
      const float planted=animation::SmoothStep((std::abs(pose.footYaw[i])-.29f)/.69f);
      // Opposing strafe clips cancel in the net travel direction
      // for a few frames on a reversal. Follow the still-turning
      // boots through that hand-off instead of aiming straight ahead.
      const float pivot=animation::SmoothStep(std::min(dynamics.gaitWeights[3],dynamics.gaitWeights[2])/.074f);
      const float steer=std::max({lateralTravel,cutting,planted,pivot});
      const float align=contactWeight*(.19f+.68f*steer);
      bend=XMVectorLerp(bend,rail,align);
    }
    XMStoreFloat3(&knee,XMVector3Normalize(bend));
    // Retain the departing support weight on the first airborne frame.
    const float reachWeight=dynamics.feetActive?dynamics.feetReachWeight[i]:dynamics.departureReachWeight[i];
    const float strideRecovery=dynamics.authoredGait?contactWeight*(1-air):0.f;
    if(strideRecovery>0 && reachWeight<1.f) {
      // A fully straight knee is singular under two-bone IK. Ease into
      // a shorter arc during recovery, while the airborne ankle can still
      // move. Never shorten a supporting leg or change its ground anchor.
      // Weight the reach radius itself. Blending the solved position
      // back towards an unreachable target still hit the straight-knee
      // singularity, especially on the inside leg after a reversal.
      const float weight=animation::Unit(reachWeight);
      const float free=strideRecovery*(1-weight);
      const auto axis=XMLoadFloat3(&targets[i])-XMLoadFloat3(&root);
      const float distance=XMVectorGetX(XMVector3Length(axis));
      const float margin=.009f*strideRecovery*animation::SmoothStep((travel-.17f)/.24f);
      const float limit=CharacterPose::thigh+CharacterPose::shin-margin-(.026f-margin)*free;
      const float zone=.092f*free+.00001f;
      if(distance>limit-zone) {
        const float excess=distance-limit;
        const float ease=std::max(0.f,zone-std::abs(excess));
        const float shorten=std::max(0.f,excess)+ease*ease/(4*zone);
        XMStoreFloat3(&targets[i],XMLoadFloat3(&targets[i])-axis*(shorten/distance));
      }
    }
    pose.legs[i]=Solve(root,targets[i],knee,CharacterPose::thigh,CharacterPose::shin,.00005f);
    if(strideRecovery>0 && reachWeight<1 && forwardRun>0) {
      // When the calf folds high the shin can rotate past horizontal.
      // Follow it with the free ankle, then release to the recorded
      // heel approach. Never rotate a loaded sole or its ground pivot.
      const auto& leg=pose.legs[i];
      const auto delta=XMLoadFloat3(&leg.joint)-XMLoadFloat3(&leg.end);
      const float along=XMVectorGetX(delta)*std::sin(pose.footYaw[i])+XMVectorGetZ(delta)*std::cos(pose.footYaw[i]);
      const float follow=std::atan2(std::max(0.f,along),XMVectorGetY(delta))-pose.footPitch[i]-.24f;
      const float free=animation::SmoothStep((1-reachWeight)/.84f)*animation::SmoothStep((leg.end.y-.266f)/.136f);
      const float angle=std::max(0.f,follow)*animation::SmoothStep(follow/.14f);
      pose.footPitch[i]+=.46f*std::tanh(angle/.46f)*free*forwardRun;
    }
    const float armStride=strides[i]+(std::clamp(contacts[i].z/.30f,-1.f,1.f)-strides[i])*contactWeight;
    const float attack=i==1&&!newStrike?swing:0;
    XMFLOAT3 hand{side*(.40f+air*.035f),1.02f+attack*.52f+air*.12f+landing*.08f+hit*.08f+dash*.12f+brake*.07f,
      .10f-armStride*.13f+attack*.21f+sway*side*.014f-dash*.20f+brake*.12f};
    hand.z+=dynamics.motion.reach*clipWeight;
    hand.x+=gaitClip.hands[i].x*handAuthoredWeight+idleClip.hands[i].x*handIdleWeight;
    hand.y+=gaitClip.hands[i].y*handAuthoredWeight+idleClip.hands[i].y*handIdleWeight;
    // The imported gait plus idle blend already supplies the entire arm path.
    // Cancel the legacy contact swing throughout that blend, including stops.
    hand.z+=(gaitClip.hands[i].z+armStride*.13f)*handAuthoredWeight+idleClip.hands[i].z*handIdleWeight;
    // Reach forward on descent to brace for impact; rising arms trail the push.
    hand.z+=air*(.18f*animation::SmoothStep(-rise)-.10f*std::max(0.f,rise))*(1-swing);
    if(armAir>0&&!armLanding) {
      const auto delta=flightArms.hands[i];const XMFLOAT3 authored{side*.40f+delta.x,1.02f+delta.y,.10f+delta.z};
      const float w=armAir*(1-swing)*(1-cast);
      hand={hand.x+(authored.x-hand.x)*w,hand.y+(authored.y-hand.y)*w,hand.z+(authored.z-hand.z)*w};
    }
    if(armLanding) {
      if(dynamics.authoredGait) {
        const auto d=landingArms.hands[i];const float w=armLandingWeight*(1-swing)*(1-cast);
        hand={hand.x+(side*.40f+d.x-hand.x)*w,hand.y+(1.02f+d.y-hand.y)*w,hand.z+(.10f+d.z-hand.z)*w};
      } else {hand.y+=landClip.hands[i].y*landing;hand.z+=landClip.hands[i].z*landing;}
    }
    if (i==0 && shield) hand={-.39f,1.13f+air*.08f+landing*.08f,.23f-armStride*.04f+dash*.09f};
    if(i==0 && shield) {
      hand.y+=gaitClip.hands[i].y*authoredWeight*.25f;
      hand.z+=gaitClip.hands[i].z*authoredWeight*.25f;
    }
    if(i==0)supportingCarryHand=hand;else primaryCarryHand=hand;
    if (timed) {
      const float cut=stroke.cut;
      float weight=stroke.weight*(1-burst);
      // The action envelope already loads the supporting hand. Multiplying
      // another preparation ramp delayed it, then snapped it onto the shaft.
      // Coil beside the shoulder, cut across the body, then return to guard.
      XMFLOAT3 attackHand=i==1?
        XMFLOAT3{.46f-cut*.34f,(heavy?1.66f:1.48f)-cut*.38f,-.13f+cut*.59f}:
        XMFLOAT3{-.34f,1.25f,.23f-cut*.10f};
      if(authoredAttack) {const auto delta=attackClip.hands[i];const float scale=newStrike?1.f:.65f;
        attackHand={side*.40f+delta.x*scale,1.02f+delta.y*scale,.10f+delta.z*scale};}
      if(i==1 && form==rpg::WeaponForm::Mace) {
        // A compact raised hammer path, distinct from the sword's cross-cut.
        attackHand.x+=.035f*cut;attackHand.y+=.055f*cut*(1-cut);
        attackHand.z-=.025f*cut;
      } else if(i==1 && form==rpg::WeaponForm::Cleaver) {
        // Forward-weighted blade follows a wider, lower diagonal.
        attackHand.x+=.065f*(1-cut)-.035f*cut;
        attackHand.y-=.035f*cut;attackHand.z+=.04f*cut;
      }
      hand.x+=(attackHand.x-hand.x)*weight;
      hand.y+=(attackHand.y-hand.y)*weight;
      hand.z+=(attackHand.z-hand.z)*weight;
    }
    // The free hand opens forward while the weapon arm lifts clear of the cast.
    const XMFLOAT3 spellHand{i==0?-.29f:.43f,i==0?1.39f:1.19f,i==0?.40f:.23f};
    hand.x+=(spellHand.x-hand.x)*cast; hand.y+=(spellHand.y-hand.y)*cast; hand.z+=(spellHand.z-hand.z)*cast;
    auto offset=i==0?action.left:action.right;
    if(i==0 && shield && rpg::PhysicalLauncher(form)) offset=offset*.15f;
    hand.x+=offset.x; hand.y+=offset.y; hand.z+=offset.z;
    if(i==1 && rpg::PhysicalLauncher(form)&&!bow) {
      hand.y+=.20f*animation::Unit(action.aim);hand.z+=.20f*animation::Unit(action.aim);
      if(form==rpg::WeaponForm::Handbow) hand.x-=.12f*animation::Unit(action.aim);
    }
    pose.shoulderOffset[i].x-=side*visual::ShoulderInset(model);
    const auto offsetShoulder=pose.shoulderOffset[i];
    // Translate each authored hand path with its shoulder. Keeping the old
    // absolute targets would abduct both arms after correcting the bind span.
    // Grip orientation and weapon-relative supporting-hand constraints below
    // remain unchanged, including cross-body cuts and bow/string contact.
    // Both carrying and drawing paths were authored in the same shoulder
    // coordinates. The string constraint below owns the final bow-hand fit.
    hand.x-=side*(.305f-CharacterPose::shoulderHalfWidth);
    hand.x+=offsetShoulder.x;hand.y+=offsetShoulder.y;hand.z+=offsetShoulder.z;
    const auto shoulder=pose.UpperPoint({side*CharacterPose::shoulderHalfWidth+offsetShoulder.x,1.43f+offsetShoulder.y,offsetShoulder.z});
    auto wrist=pose.UpperPoint(hand);
    if(performance.arms>0) {
      const auto& limb=take.side[i];
      auto reach=XMLoadFloat3(&limb.reach);
      // Sceptres use the wrist as their parent instead of a fitted handle.
      if(i==1 && form==rpg::WeaponForm::Scepter)
        reach-=XMVector3Rotate(XMVectorSet(0,.052f,0,0),XMLoadFloat4(&take.weapon));
      const float match=performance.arms*(i==0 && shield?.68f:1.f);
      XMStoreFloat3(&wrist,XMVectorLerp(XMLoadFloat3(&wrist),XMLoadFloat3(&shoulder)+reach,match));
      XMStoreFloat3(&elbowPoles[i],XMVectorLerp(XMLoadFloat3(&elbowPoles[i]),XMLoadFloat3(&limb.elbow),match));
    }
    if(i==0 && !shield && dynamics.heroStyle==0 && performance.arms>0) {
      // A bare hand can pass the hip. A shield or nocked arrow cannot.
      // Lead with the elbow, folding the forearm on the forward swing.
      const float freeArm=performance.arms*(1-performance.action)*(1-performance.flight);
      const float armWeight=freeArm*animation::Unit(dynamics.gaitWeights[0])*
        (.37f+.63f*animation::Unit(dynamics.runBlend))*(1-.56f*ready);
      const float cycle=dynamics.authoredPhase*motion::tau;
      // Keep the free forearm opposite the recovering knee. At speed the
      // elbow starts back a little before the wrist clears the breastplate.
      const float beat=cycle+1.43f*animation::Unit(dynamics.runBlend);
      const float sweep=std::cos(beat-3.98f);
      const float back=.5f-.5f*sweep;
      const float returnStroke=std::sin(beat-3.98f)*animation::Unit(dynamics.runBlend);
      const auto walk=XMVectorSet(-.037f+.065f*sweep+.016f*returnStroke,
        -.434f+.104f*sweep+.082f*sweep*sweep+.041f*returnStroke,.102f+.325f*sweep,0);
      const auto walkPole=XMVectorSet(-.51f-.25f*back,-.58f-.21f*sweep,-.90f-.15f*returnStroke,0);
      // Resolve the sprint as two swinging links. The upper arm reverses
      // first, the forearm folds toward the chest on the way through and
      // the hand clears the belt on the way back. Derive the pole from
      // those same links to keep the elbow in the plane of the swing.
      const float run=animation::Unit(dynamics.runBlend);
      const float upper=-.389f+.716f*std::cos(cycle-2.54f);
      // The heavy sleeve follows a flexed elbow. Keep the hand
      // coming in towards the sternum as the upper arm slows.
      // Avoid an almost vertical forearm whipping straight as the hand
      // passes the seam of the tunic. Carry a soft bend behind the hip
      // and delay the return of the heavier cuff relative to the elbow.
      const float lower=1.062f+.923f*std::cos(cycle-3.13f);
      const auto humerus=XMVector3Normalize(XMVectorSet(-.13f-.066f*back,-std::cos(upper),std::sin(upper),0));
      const auto radius=XMVector3Normalize(XMVectorSet(.181f+.193f*sweep,-std::cos(lower),std::sin(lower),0));
      const auto target=humerus*CharacterPose::upperArm+radius*CharacterPose::forearm;
      const auto reach=XMLoadFloat3(&shoulder)+XMVectorLerp(walk,target,run)-
        XMVectorSet(0,pose.bodyLift+.037f,pose.bodyForward,0)*(.46f*sprint);
      const auto pole=XMVectorLerp(XMVector3Normalize(walkPole),XMVector3Normalize(humerus-radius),run);
      XMStoreFloat3(&wrist,XMVectorLerp(XMLoadFloat3(&wrist),reach,(.84f+.116f*run)*armWeight));
      XMStoreFloat3(&elbowPoles[i],XMVectorLerp(XMLoadFloat3(&elbowPoles[i]),pole,(.62f+.27f*run)*armWeight));
    }
    if(i==0 && !shield && dynamics.heroStyle==0 && performance.cover>0) {
      // The paired block assumes a broad plate in front of the forearm.
      // With an empty off hand, raise the forearm itself across the chest.
      const auto guard=pose.UpperPoint({-.145f,1.415f,.35f});
      XMStoreFloat3(&wrist,XMVectorLerp(XMLoadFloat3(&wrist),XMLoadFloat3(&guard),
        performance.arms*performance.cover));
    }
    if(i==0 && shield && dynamics.heroStyle==0) {
      // Keep the rim outside the returning blade. Lead with the shield on
      // a ward and fold it against the flank for a cross-body cut.
      const float guard=dynamics.reaction==hero::Action::Ward?
        std::max(0.f,performance.action-stroke.weight):0.f;
      pose.shieldCover=performance.arms*std::max(guard,.82f*performance.cover);
      pose.guardOrientation=take.guard;
      pose.guardBlend=performance.arms*(.78f-.50f*stroke.weight);
      // Run with the shield alongside the ribs. The load shortens the
      // pendulum of the left arm, with the rim banking a little later than
      // the hand. Ward, flight and the opening of the cut retain priority.
      const float carry=performance.arms*animation::Unit(dynamics.gaitWeights[0])*
        animation::Unit(dynamics.runBlend)*(1-performance.action)*(1-performance.flight)*
        (1-.75f*ready)*(1-hit)*(1-burst);
      if(carry>0) {
        const float phase=dynamics.authoredPhase*motion::tau+1.28f*animation::Unit(dynamics.runBlend);
        const float sweep=std::cos(phase-4.32f);
        const auto close=XMLoadFloat3(&shoulder)+XMVectorSet(-.085f+.012f*sweep,
          -.382f+.032f*sweep-.009f*std::cos(2*phase-1.16f),.145f+.053f*sweep,0);
        XMStoreFloat3(&wrist,XMVectorLerp(XMLoadFloat3(&wrist),close,.84f*carry));
        const auto banked=XMQuaternionRotationRollPitchYaw(.096f+.055f*std::sin(phase-4.21f),
          -.93f+.076f*sweep,-.12f+.074f*std::cos(phase-4.86f));
        XMStoreFloat4(&pose.guardOrientation,XMQuaternionSlerp(XMLoadFloat4(&take.guard),banked,.85f*carry));
      }
      pose.shieldOpen=animation::Unit(dynamics.authoredBlend)*stroke.weight*
        (.38f+.62f*std::max(performance.counter,animation::Unit(dynamics.heroTechnique)))*(1-burst)*(1-hit);
      const auto cover=pose.UpperPoint({-.165f,1.275f,.365f});
      // A cross-body technique brings the edge back past the shield rim.
      // Draw the shield elbow towards the ribs as the hand opens the line.
      // The regular overhead, travelling guard and block keep their reach.
      const float draw=.056f*animation::Unit(dynamics.heroTechnique);
      const auto open=pose.UpperPoint({-.505f,1.08f,.155f-draw});
      auto target=XMVectorLerp(XMLoadFloat3(&wrist),XMLoadFloat3(&cover),pose.shieldCover);
      XMStoreFloat3(&wrist,XMVectorLerp(target,XMLoadFloat3(&open),pose.shieldOpen));
      if(dynamics.authoredGait && form==rpg::WeaponForm::Blade) {
        // The handle now sits beyond the wrist along the forearm. Leave
        // room for the fist beside the belt as the arm drops out of guard.
        const float spacing=performance.arms*(1-.22f*pose.shieldCover);
        wrist.x-=.074f*spacing;
        wrist.z-=.014f*spacing;
      }
    }
    // Legacy procedural gestures have no authored elbow channel. Retain their
    // established bend plane; the transported solver belongs to authored clips.
    const bool sourceGrip=i==1&&(form==rpg::WeaponForm::Blade||rpg::StaffWeapon(form)||bow)&&
      dynamics.authoredGait&&playerclips::HasWeaponFrame(idleClip);
    pose.arms[i]=(sourceGrip||bow&&i==0)?Solve(shoulder,wrist,elbowPoles[i],CharacterPose::upperArm,CharacterPose::forearm,.006f):
      dynamics.authoredGait || newStrike?SolveArm(shoulder,wrist,elbowPoles[i]):
      Solve(shoulder,wrist,elbowPoles[i],CharacterPose::upperArm,CharacterPose::forearm);
    // PCL6 targets the handle. It may lie beyond the wrist's reach sphere;
    // defer that clamp until its fitted hand offset has been applied below.
    if(sourceGrip)pose.arms[i].end=wrist;
  }
  if(dynamics.authoredGait) {
    const float lateral=std::abs(dynamics.gaitWeights[3]-dynamics.gaitWeights[2]);
    ClearPassingKnees(pose.legs,pose.pelvisRotation.y,
      contactWeight*authoredWeight*animation::SmoothStep((lateral-.15f)/.45f));
  }
  XMFLOAT3 weapon{.12f,-.76f+swing*1.72f+landing*.25f+air*.20f+dash*.32f+brake*.16f,.63f-swing*.45f};
  if(rpg::StaffWeapon(form))weapon={.10f,.99f,.04f+dash*.18f};
  // The archery layer fades in from an upright bow, not the sword's lowered
  // blade. Otherwise spawning or enabling authored locomotion flips the bow.
  if(bow)weapon=carryClip.weapon;
  if(dynamics.authoredGait&&dynamics.authoredEquipment==playerclips::Equipment::Sword)
    weapon=carryClip.weapon;
  if(dynamics.authoredGait&&dynamics.authoredEquipment!=playerclips::Equipment::None) {
    const XMFLOAT3 carry{idleClip.weapon.x*(1-gaitAmount)+gaitClip.weapon.x,
      idleClip.weapon.y*(1-gaitAmount)+gaitClip.weapon.y,idleClip.weapon.z*(1-gaitAmount)+gaitClip.weapon.z};
    const float w=(1-burst)*(1-hit)*(1-animation::Unit(dynamics.action.open))*authoredBlend;
    XMStoreFloat3(&weapon,XMVectorLerp(XMLoadFloat3(&weapon),XMLoadFloat3(&carry),w));
  }
  if(equippedFlight&&armAir>0&&!armLanding)
    weapon=blendDirection(weapon,flightArms.weapon,armAir*(1-burst)*(1-hit));
  if(equippedFlight&&armLanding)
    weapon=blendDirection(weapon,landingArms.weapon,armLandingWeight*(1-burst)*(1-hit));
  if (timed) {
    const float weight=stroke.weight*(1-burst);
    XMFLOAT3 cut{.22f-stroke.cut*.38f,1.05f-stroke.cut*1.25f,.05f+stroke.cut*1.05f};
    if(authoredAttack)cut=attackClip.weapon;
    if(form==rpg::WeaponForm::Mace) {const float x=cut.x;cut.x=x*std::cos(.12f)-cut.y*std::sin(.12f);cut.y=x*std::sin(.12f)+cut.y*std::cos(.12f);cut.z-=.025f*stroke.cut;}
    else if(form==rpg::WeaponForm::Cleaver) {cut.x+=.10f*(1-2*stroke.cut);cut.z+=.06f*stroke.cut;}
    // Blend out to the current movement layer, not a fixed standing blade.
    // Otherwise the first/last timed-attack sample snaps during flight or a
    // landing, and a suppressed attack overrides the dash's weapon clearance.
    const XMFLOAT3 rest=newStrike?weapon:rpg::StaffWeapon(form)?XMFLOAT3{.10f,.99f,.04f+dash*.18f}:
      XMFLOAT3{.12f,-.76f+landing*.25f+air*.20f+dash*.32f+brake*.16f,.63f};
    // Keep the retargeted blade in the forward weapon hemisphere. This avoids
    // a shortest-arc reversal behind the smaller player shoulder/shield rig.
    if(authoredAttack&&!newStrike)cut.z=std::max(.65f,cut.z);
    const auto a=XMVector3Normalize(XMLoadFloat3(&rest)),b=XMVector3Normalize(XMLoadFloat3(&cut));
    const float blend=weight;
    const float angle=std::acos(std::clamp(XMVectorGetX(XMVector3Dot(a,b)),-.9999f,1.f));
    // Interpolate orientation on the unit sphere: linear direction blending
    // accelerated sharply as the blade crossed from hanging down to raised.
    const auto blended=angle>.0001f?
      (a*std::sin((1-blend)*angle)+b*std::sin(blend*angle))/std::sin(angle):a;
    // Legacy direction-only sword clips need an outboard return to the next
    // cut. The direct arc crossed the forearm axis during alternating attacks,
    // making the fallback grip roll swivel rapidly around an almost axial
    // forearm. The loaded source direction is still reached at full weight;
    // a complete authored grip frame below remains authoritative.
    if(newStrike && form==rpg::WeaponForm::Blade)
      weapon=animation::BlendSwordReadyAim(rest,cut,blend);
    else XMStoreFloat3(&weapon,blended);
  }
  if(rpg::StaffWeapon(form)&&!newStrike&&dynamics.authoredEquipment!=playerclips::Equipment::Staff)weapon={.10f,.99f,.04f+dash*.18f};
  if(rpg::PhysicalLauncher(form)&&!bow) {
    const float raised=animation::Unit(action.aim);
    weapon={0,.75f+.25f*raised,.66f*(1-raised)};
  } else if(form==rpg::WeaponForm::Scepter || form==rpg::WeaponForm::Focus || form==rpg::WeaponForm::Baton)
    weapon={.08f,.93f,.32f+dash*.15f};
  // Retain Blender's complete gripping frame. Reconstructing its transverse
  // axis from the IK forearm discarded authored pronation and blade alignment.
  auto gripFrame=playerclips::Blend(idleClip,gaitClip,gaitAmount);
  if(equippedFlight&&armAir>0&&!armLanding)gripFrame=playerclips::Blend(gripFrame,flightArms,armAir*(1-burst)*(1-hit));
  if(equippedFlight&&armLanding)gripFrame=playerclips::Blend(gripFrame,landingArms,armLandingWeight*(1-burst)*(1-hit));
  if(timed&&authoredAttack) {
    const float mix=stroke.weight*(1-burst);
    const auto from=gripFrame;
    gripFrame=playerclips::Blend(from,attackClip,mix);
    if(form==rpg::WeaponForm::Blade && mix>0 && mix<1 && playerclips::HasWeaponFrame(from) &&
       playerclips::HasWeaponFrame(attackClip) && playerclips::HasWeaponFrame(guardClip)) {
      // A broad sweep passes 180 degrees from the lowered carry. Picking
      // the shortest quaternion arc each frame changes sides mid-lift.
      // Unwrap the incoming frame about the guard and guide opposed
      // poses through it. For ordinary cuts the midpoint is unchanged.
      const auto rotation=[](const playerclips::Frame& f) {
        const auto up=XMVector3Normalize(XMLoadFloat3(&f.weapon));
        const auto front=XMVector3Normalize(XMVector3Cross(XMLoadFloat3(&f.weaponRight),up));
        return XMQuaternionRotationMatrix(XMMATRIX(XMVector3Cross(up,front),up,front,XMVectorSet(0,0,0,1)));
      };
      const auto guard=rotation(guardClip);
      const auto align=[](XMVECTOR q,XMVECTOR reference) {
        return XMVectorGetX(XMQuaternionDot(q,reference))<0?-q:q;
      };
      const auto reference=playerclips::HasWeaponFrame(carryClip)?
        XMQuaternionSlerp(guard,rotation(carryClip),.5f):guard;
      const auto a=align(rotation(from),reference);
      const auto b=align(rotation(attackClip),guard);
      const float guide=animation::SmoothStep((.24f-XMVectorGetX(XMQuaternionDot(a,b)))/.75f);
      if(guide>0) {
        const auto mid=XMQuaternionNormalize(a+b+guard*(1.55f*guide));
        const auto q=XMQuaternionSlerp(XMQuaternionSlerp(a,mid,mix),XMQuaternionSlerp(mid,b,mix),mix);
        const auto m=XMMatrixRotationQuaternion(q);
        XMStoreFloat3(&gripFrame.weaponRight,m.r[0]);
        XMStoreFloat3(&gripFrame.weapon,m.r[1]);
      }
    }
  }
  const bool authoredGripFrame=dynamics.authoredGait&&playerclips::HasWeaponFrame(gripFrame)&&
    ((form==rpg::WeaponForm::Blade&&dynamics.authoredEquipment==playerclips::Equipment::Sword)||
     (rpg::StaffWeapon(form)&&dynamics.authoredEquipment==playerclips::Equipment::Staff)||bow);
  if(authoredGripFrame)weapon=gripFrame.weapon;
  const auto direction=pose.UpperDirection(weapon);
  XMStoreFloat3(&pose.weaponDirection,XMVector3Normalize(XMLoadFloat3(&direction)));
  // Retargeted wrist heights differ from the source actor. Preserve a small
  // floor clearance for the longest held blade without moving its grip.
  const float minimumY=std::clamp((.085f-pose.arms[1].end.y)/.96f,-1.f,1.f);
  if(pose.weaponDirection.y<minimumY) {
    const float horizontal=std::hypot(pose.weaponDirection.x,pose.weaponDirection.z);
    const float scale=std::sqrt(1-minimumY*minimumY)/std::max(horizontal,.00001f);
    pose.weaponDirection.x*=scale;pose.weaponDirection.z*=scale;pose.weaponDirection.y=minimumY;
  }
  pose.hasGripSocket=dynamics.authoredGait&&dynamics.authoredEquipment!=playerclips::Equipment::None;
  // The hand's bind wrist is (0,-.055,-.043) in its gripping frame. Solve
  // the forearm to that point, keeping the authored handle path as a socket.
  auto shaftUp=XMLoadFloat3(&pose.weaponDirection);
  const auto across=pose.UpperDirection({1,0,0});const auto lateral=XMLoadFloat3(&across);
  auto shaftRight=XMVector3Normalize(lateral-shaftUp*XMVector3Dot(lateral,shaftUp));
  auto shaftForward=XMVector3Cross(shaftRight,shaftUp);
  auto wristOffset=-shaftRight*.055f+shaftForward*.043f;
  const bool bladeGrip=pose.hasGripSocket &&
    (form==rpg::WeaponForm::Blade || form==rpg::WeaponForm::Mace || form==rpg::WeaponForm::Cleaver);
  pose.fittedBladeGrip=pose.hasGripSocket&&form==rpg::WeaponForm::Blade;
  pose.fittedStaffGrip=pose.hasGripSocket&&rpg::StaffWeapon(form)&&dynamics.authoredEquipment==playerclips::Equipment::Staff;
  pose.fittedBowGrip=pose.hasGripSocket&&bow;
  if(bladeGrip) {
    // A cutting grip closes across the handle while the knuckles continue
    // the forearm. Fixing this axis to torso +X bent the wrist sideways and
    // presented the broad blade edge-on, like a fencing foil.
    const auto socket=XMLoadFloat3(&pose.arms[1].end);
    // Parallel-transport the grip from forward instead of projecting +X.
    // Carry-to-guard can sweep across +X; projection collapses at that point
    // and otherwise turns a continuous blade path into a wrist flip.
    const auto frontPoint=pose.UpperDirection({0,0,1});
    const auto front=XMLoadFloat3(&frontPoint);
    const auto transport=XMVectorSetW(XMVector3Cross(front,shaftUp),1+XMVectorGetX(XMVector3Dot(front,shaftUp)));
    if(XMVectorGetX(XMVector4LengthSq(transport))>.000001f)
      shaftRight=XMVector3Rotate(lateral,XMQuaternionNormalize(transport));
    shaftForward=XMVector3Cross(shaftRight,shaftUp);
    const auto forearm=XMVector3Normalize(socket-XMLoadFloat3(&pose.arms[1].joint));
    // Follow the forearm's roll without exchanging sides of the handle when
    // its projection becomes parallel or crosses the blade's local axis.
    const auto radial=forearm-shaftUp*XMVector3Dot(forearm,shaftUp);
    // Stabilize only near an axial forearm. A global positive-axis clamp
    // reverses the relaxed down/back grip and bends the wrist sideways.
    const float radialLength=XMVectorGetX(XMVector3Length(radial));
    const float gripSupport=.12f*(1-animation::SmoothStep((radialLength-.05f)/.25f));
    const auto held=radial+shaftRight*gripSupport;
    if(XMVectorGetX(XMVector3LengthSq(held))>.000001f)
      shaftRight=XMVector3Normalize(held);
    shaftForward=XMVector3Cross(shaftRight,shaftUp);
    wristOffset=-shaftRight*.055f+shaftForward*.043f;
  }
  if(authoredGripFrame) {
    const auto authoredRight=pose.UpperDirection(gripFrame.weaponRight);
    const auto r=XMLoadFloat3(&authoredRight);
    shaftRight=XMVector3Normalize(r-shaftUp*XMVector3Dot(r,shaftUp));
    shaftForward=XMVector3Cross(shaftRight,shaftUp);
    wristOffset=-shaftRight*.055f+shaftForward*.043f;
  }
  if(performance.arms>0) {
    // One rotation drives the prop and the palm. Blending axes separately
    // shears the grip when a sword changes from carry to overhead.
    const XMMATRIX frame(shaftRight,shaftUp,shaftForward,XMVectorSet(0,0,0,1));
    const auto q=XMQuaternionNormalize(XMQuaternionSlerp(XMQuaternionRotationMatrix(frame),
      XMLoadFloat4(&take.weapon),performance.arms));
    shaftUp=XMVector3Rotate(XMVectorSet(0,1,0,0),q);
    shaftRight=XMVector3Rotate(XMVectorSet(1,0,0,0),q);
    if(XMVectorGetY(shaftUp)<minimumY) {
      const auto projected=XMVectorSetY(shaftUp,0);
      const auto flat=XMVectorGetX(XMVector3LengthSq(projected))>1e-8f?XMVector3Normalize(projected):XMVectorSet(0,0,1,0);
      const auto safe=XMVectorSetY(flat*std::sqrt(1-minimumY*minimumY),minimumY);
      const auto correction=XMQuaternionNormalize(XMVectorSetW(XMVector3Cross(shaftUp,safe),
        1+XMVectorGetX(XMVector3Dot(shaftUp,safe))));
      shaftRight=XMVector3Rotate(shaftRight,correction);
      shaftUp=safe;
    }
    shaftForward=XMVector3Cross(shaftRight,shaftUp);
    if(pose.fittedBladeGrip && dynamics.heroStyle==0 && authoredGripFrame) {
      // The performance take supplies the path of the hilt, but its roll
      // was keyed for a different palm. Index the oval handle to the
      // elbow-to-grip line before solving the actual offset wrist.
      const auto arm=XMVector3Normalize(XMLoadFloat3(&pose.arms[1].end)-XMLoadFloat3(&pose.arms[1].joint));
      const float x=XMVectorGetX(XMVector3Dot(arm,shaftRight));
      const float z=XMVectorGetX(XMVector3Dot(arm,shaftForward));
      // Centre the continuous roll interval on the loaded carry. A small
      // bias towards that axis keeps a nearly axial arm from flipping.
      constexpr float rest=1.53f;
      const float along=x*std::cos(rest)+z*std::sin(rest);
      const float acrossArm=z*std::cos(rest)-x*std::sin(rest);
      const float carry=rest+std::atan2(acrossArm,.5f*(along+std::hypot(along,.32f))+.38f);
      const auto edge=dynamics.cuttingEdge;
      const float impact=stroke.weight*(1-performance.counter);
      const float roll=performance.arms*(carry*(1-impact*edge.x)+impact*edge.y);
      shaftRight=shaftRight*std::cos(roll)+shaftForward*std::sin(roll);
      shaftForward=XMVector3Cross(shaftRight,shaftUp);
    }
    wristOffset=-shaftRight*.055f+shaftForward*.043f;
    XMStoreFloat3(&pose.weaponDirection,shaftUp);
  }
  XMStoreFloat3(&pose.weaponRight,shaftRight);
  if(pose.fittedBladeGrip)
    wristOffset+=shaftUp*weapongrip::swordAlong-shaftForward*weapongrip::swordPalmInset;
  if(pose.fittedStaffGrip||pose.fittedBowGrip)
    wristOffset=weapongrip::WristOffset(weapongrip::RangedPalm(shaftUp,shaftRight,pose.fittedBowGrip,1));
  if(pose.hasGripSocket) {
    XMFLOAT3 wrist;XMStoreFloat3(&wrist,XMLoadFloat3(&pose.arms[1].end)+wristOffset);
    const bool sword=pose.fittedBladeGrip && dynamics.heroStyle==0 && authoredGripFrame;
    const float relaxed=sword?performance.arms*(1-performance.action)*(1-performance.flight)*
      (1-animation::Unit(dynamics.authoredReady))*(1-animation::SmoothStep(travel/.51f)):0.f;
    if(sword) {
      // Ease into the available reach AFTER fitting the wrist to the
      // hilt. A hard clamp on the source hand locked the elbow throughout
      // the cut. Keep the full reach at contact and on special techniques.
      const float load=performance.arms*stroke.weight*(1-performance.counter);
      // During a stride the hand sweeps through the bottom of the arc
      // without locking. Hand over to the action before contact.
      const float carry=forwardRun*performance.arms*(1-performance.action)*(1-performance.flight)*
        (1-animation::Unit(dynamics.authoredReady));
      if(sprint>0) {
        // The original carry was captured with a light prop. Its rear
        // elbow rises almost level with the shoulder. Swing the loaded
        // arm about the shoulder, letting the forearm trail through the
        // reversal. Fit the wrist first and keep the sword on its socket.
        const float cycle=motion::tau*dynamics.authoredPhase;
        // The loaded arm follows a smaller arc. The elbow leads the
        // extension, the pommel continues forward as the elbow checks.
        const float upper=-.342f+.456f*std::cos(cycle+.39f);
        const float lower=1.029f+.366f*std::cos(cycle-.26f);
        const float back=.5f-.5f*std::cos(cycle+.52f);
        const auto humerus=XMVector3Normalize(XMVectorSet(.152f+.088f*back,-std::cos(upper),std::sin(upper),0));
        const auto radius=XMVector3Normalize(XMVectorSet(.038f-.163f*std::cos(cycle+.064f),
          -std::cos(lower),std::sin(lower),0));
        // The ribcage rides up on toe-off and dips as the next leg
        // accepts weight. Absorb part of that common translation in
        // the elbow so it does not lift and jab the blade on every step.
        const auto inertia=XMVectorSet(0,.54f*std::clamp(pose.bodyLift+.035f,-.066f,.066f),
          .64f*std::clamp(pose.bodyForward,-.09f,.09f),0);
        const auto swingTarget=XMLoadFloat3(&pose.arms[1].root)+
          humerus*CharacterPose::upperArm+radius*CharacterPose::forearm-inertia;
        const float amount=sprint*(.79f-.32f*animation::Unit(dynamics.authoredReady));
        XMStoreFloat3(&wrist,XMVectorLerp(XMLoadFloat3(&wrist),swingTarget,amount));
        const auto lead=XMVector3Normalize(humerus-radius);
        XMStoreFloat3(&elbowPoles[1],XMVectorLerp(XMVector3Normalize(XMLoadFloat3(&elbowPoles[1])),lead,amount));
      }
      // Let the elbow hang below the deltoid. At rest the hand sits
      // alongside the thigh, not out ahead of the belt. Move the hilt
      // before fitting the grip so the wrist does not have to break.
      wrist.z-=.080f*relaxed;
      wrist.x+=.023f*relaxed;
      // Keep the wrist riding around the elbow as the lowered carry
      // turns into a cut. A chord between these grips collapses reach
      // before the upper arm moves, then straightens the elbow twice.
      if(load>0 && load<1 && dynamics.authoredEntryReady>=0) {
        const float low=(1-animation::Unit(dynamics.authoredEntryReady))*(1-travel);
        const float lift=low*load*(1-animation::SmoothStep(load/.64f));
        wrist.y-=.169f*lift;
        wrist.z+=.074f*lift;
      }
      if(load>0) {
        // Scapular glide around the rib cage follows the direction of
        // the reach. The chest plate remains centred, while the pivot
        // shared by the skin, sleeve and shoulder defence comes forward.
        const auto reach=XMLoadFloat3(&wrist)-XMLoadFloat3(&pose.arms[1].root);
        const auto frame=pose.UpperTransform();
        const float elevation=animation::SmoothStep((XMVectorGetY(reach)+.25f)/.46f);
        const float protract=animation::SmoothStep((XMVectorGetX(XMVector3Dot(reach,frame.r[2]))-.035f)/.36f);
        const float gather=load*(.52f*elevation+.48f*protract);
        const auto glide=XMVectorSet(-.012f*gather,.029f*elevation*load,.041f*gather,0);
        auto& offset=pose.shoulderOffset[1];
        auto& pivot=pose.arms[1].root;
        XMStoreFloat3(&offset,XMLoadFloat3(&offset)+glide);
        const auto advance=XMVector3TransformNormal(glide,frame);
        XMStoreFloat3(&pivot,XMLoadFloat3(&pivot)+advance);
        XMStoreFloat3(&wrist,XMLoadFloat3(&wrist)+advance*.54f);
      }
      const float reserve=std::clamp(dynamics.elbowReserve*load+.030f*carry,0.f,.10f);
      const auto axis=XMLoadFloat3(&wrist)-XMLoadFloat3(&pose.arms[1].root);
      const float distance=XMVectorGetX(XMVector3Length(axis));
      constexpr float reach=CharacterPose::upperArm+CharacterPose::forearm-.006f;
      const float zone=std::min(.082f,2.2f*reserve);
      const float excess=distance-reach+reserve;
      if(zone>1.e-6f && excess>-zone) {
        const float ease=std::max(0.f,zone-std::abs(excess));
        const float pull=std::max(0.f,excess)+ease*ease/(4*zone);
        XMStoreFloat3(&wrist,XMLoadFloat3(&wrist)-axis*(pull/distance));
      }
    }
    if(sword && performance.arms>0) {
      // Near a hanging arm, the authored elbow hint runs almost down
      // the humerus. Projecting it at the wrist flipped the crease from
      // front to back in the first two frames of a low cut. Transport
      // the hanging elbow into the reach plane before turning the palm.
      const auto reach=XMVector3Normalize(XMLoadFloat3(&wrist)-XMLoadFloat3(&pose.arms[1].root));
      const float hanging=animation::SmoothStep((-XMVectorGetY(reach)-.52f)/.43f);
      const auto back=XMVectorSet(.39f,-.18f,-.90f,0);
      const auto hint=XMVector3Normalize(XMLoadFloat3(&elbowPoles[1]));
      XMStoreFloat3(&elbowPoles[1],XMVectorLerp(hint,back,.82f*hanging*performance.arms));
    }
    pose.arms[1]=authoredGripFrame?Solve(pose.arms[1].root,wrist,elbowPoles[1],CharacterPose::upperArm,CharacterPose::forearm,.006f):
      SolveArm(pose.arms[1].root,wrist,elbowPoles[1]);
    // Re-index the complete fist to the final forearm, including the
    // inertia of the loaded sleeve. On the shorter rig, fitting the grip
    // before IK left the handle nearly parallel to the radius on a cut.
    // Rotate in the cutting plane about the wrist. Rebuild the socket
    // once so the fingers, guard, blade and pommel stay together.
    if(sword && performance.arms>0) {
      const auto& arm=pose.arms[1];
      const auto forearm=XMVector3Normalize(XMLoadFloat3(&arm.end)-XMLoadFloat3(&arm.joint));
      const float along=XMVectorGetX(XMVector3Dot(shaftUp,forearm));
      const float acrossGrip=XMVectorGetX(XMVector3Dot(shaftRight,forearm));
      // A carrying hand allows less ulnar deviation than the extended
      // cutting hand. Compress the angle smoothly over the whole arc.
      const float extensionWeight=stroke.weight*(1-performance.counter);
      const float flex=std::atan2(along,std::max(.06f,acrossGrip));
      const float limit=.38f+.22f*extensionWeight+.24f*performance.counter+.21f*relaxed;
      const float bend=flex-limit*std::tanh(flex/limit);
      const float engage=performance.arms*animation::SmoothStep((along+.06f)/.42f)*
        (1-.85f*animation::Unit(dynamics.heroTechnique));
      // As the arm unfolds, the wrist rolls the edge through the target.
      // Couple this release to the actual elbow reserve, which is also
      // blended through interrupted cuts. The point trails on the wind-up.
      const float extend=extensionWeight*dynamics.cuttingEdge.x*
        (1-animation::SmoothStep(dynamics.elbowReserve/.040f));
      const float trail=animation::SmoothStep((extensionWeight-.10f)/.48f)*
        (1-dynamics.cuttingEdge.x)*(1-extensionWeight);
      const float turn=(.85f*std::tanh(bend/.85f)-.14f*extend-.186f*trail-.068f*relaxed)*engage;
      const auto previous=shaftRight;
      shaftRight=previous*std::cos(turn)+shaftUp*std::sin(turn);
      shaftUp=shaftUp*std::cos(turn)-previous*std::sin(turn);
      XMStoreFloat3(&pose.weaponDirection,shaftUp);
      XMStoreFloat3(&pose.weaponRight,shaftRight);
      wristOffset=-shaftRight*.055f+shaftForward*(.043f-weapongrip::swordPalmInset)+shaftUp*weapongrip::swordAlong;
    }
    XMStoreFloat3(&pose.weaponGrip,XMLoadFloat3(&pose.arms[1].end)-wristOffset);
  }
  if(rpg::StaffWeapon(form)&&!shield&&dynamics.authoredGait&&dynamics.authoredEquipment==playerclips::Equipment::Staff) {
    // The free hand leads the shaft during preparation, then reduces its
    // closing speed as the weapon accelerates. Endpoints remain exact.
    const float gripLoad=stroke.weight*(1+.65f*(1-stroke.weight));
    pose.staffGripWeight=dynamics.heroSupport*authoredBlend*(1-burst)*(1-hit)*(1-cast)*
      std::max(ready,gripLoad)*(1-animation::SmoothStep(action.open/.70f))*(1-performance.arms*performance.action);
    // A spell's open-hand gesture releases the supporting grip throughout
    // preparation as well as recovery. Full stroke weight must not repin the
    // casting palm to the shaft and erase its ability-specific choreography.
    // Retarget the two-handed shaft onto the shorter, wider native skeleton.
    // Project the shared grip into BOTH reach spheres before solving either arm.
    auto grip=XMLoadFloat3(&pose.weaponGrip),axis=shaftUp;
    const auto supportingOffset=weapongrip::WristOffset(weapongrip::RangedPalm(shaftUp,shaftRight,false,0));
    const auto right=XMLoadFloat3(&pose.arms[1].root),left=XMLoadFloat3(&pose.arms[0].root);
    const float reach=CharacterPose::upperArm+CharacterPose::forearm-.007f;
    for(int iteration=0;iteration<12;++iteration)for(auto centre:{left-supportingOffset-axis*.26f,right-wristOffset}) {
      const auto d=grip-centre;const float len=XMVectorGetX(XMVector3Length(d));
      if(len>reach)grip=centre+d*(reach/len);
    }
    XMFLOAT3 r,l;XMStoreFloat3(&r,XMVectorLerp(XMLoadFloat3(&pose.arms[1].end),grip+wristOffset,pose.staffGripWeight));
    auto incoming=XMLoadFloat3(&pose.arms[0].end);
    if(newStrike&&action.open<.01f&&performance.arms==0){
      // Blend the final shaft constraint from the actual carrying wrist.
      // The source attack has already been blended above; starting there
      // applied the same lift twice (2*w-w*w) and accelerated the free hand.
      supportingCarryHand.x+=.305f-CharacterPose::shoulderHalfWidth+pose.shoulderOffset[0].x;
      supportingCarryHand.y+=pose.shoulderOffset[0].y;supportingCarryHand.z+=pose.shoulderOffset[0].z;
      const auto carry=pose.UpperPoint(supportingCarryHand);
      const auto settled=SolveArm(pose.arms[0].root,carry,elbowPoles[0]);
      incoming=XMLoadFloat3(&settled.end);
    }
    XMStoreFloat3(&l,XMVectorLerp(incoming,grip+axis*.26f+supportingOffset,pose.staffGripWeight));
    pose.arms[1]=authoredGripFrame?Solve(pose.arms[1].root,r,elbowPoles[1],CharacterPose::upperArm,CharacterPose::forearm,.006f):
      SolveArm(pose.arms[1].root,r,elbowPoles[1]);
    pose.arms[0]=SolveArm(pose.arms[0].root,l,elbowPoles[0]);
    XMStoreFloat3(&pose.weaponGrip,XMLoadFloat3(&pose.arms[1].end)-wristOffset);
  }
  if(pose.fittedStaffGrip && dynamics.heroStyle==2 && performance.arms>0) {
    // Keep the released sleeve clear of the shaft. The opposite hand
    // may deliberately close on it during a two-handed support pose.
    const float freedom=performance.arms*(1-animation::SmoothStep(pose.staffGripWeight/.80f));
    auto& arm=pose.arms[0];
    const auto grip=XMLoadFloat3(&pose.weaponGrip);
    for(int pass=0;pass<3 && freedom>0;++pass) {
      const auto base=XMLoadFloat3(&arm.joint)-grip;
      const auto span=XMLoadFloat3(&arm.end)-XMLoadFloat3(&arm.joint);
      const auto radial=span-shaftUp*XMVector3Dot(span,shaftUp);
      const float t=std::clamp(-XMVectorGetX(XMVector3Dot(base,radial))/
        std::max(.000001f,XMVectorGetX(XMVector3LengthSq(radial))),0.f,1.f);
      const auto offset=base+span*t;
      const float along=std::clamp(XMVectorGetX(XMVector3Dot(offset,shaftUp)),-.724f,.918f);
      const auto gap=offset-shaftUp*along;
      const float distance=XMVectorGetX(XMVector3Length(gap));
      if(distance>=.14f)break;
      const auto away=distance>.0001f?gap/distance:-lateral;
      const float push=std::min(.05f,(.14f-distance)*1.25f)*freedom;
      XMFLOAT3 wrist;
      XMStoreFloat3(&wrist,XMLoadFloat3(&arm.end)+away*push);
      arm=SolveArm(arm.root,wrist,elbowPoles[0]);
    }
  }
  if(bow && pose.bowDraw>0 && dynamics.heroStyle==1) {
    // The atlas already expresses both arms in the shooting plane. Preserve
    // that armature on both sides of release. Reconstructing the old carry
    // pose here would apply a second shoulder rotation at the nock crossing.
    const float contact=playerclips::Collection()[unsigned(heavy?playerclips::Clip::BowPowerRelease:playerclips::Clip::BowRelease)].contact;
    const float after=(dynamics.authoredStrikePhase-contact)/(1-contact);
    const float fit=pose.bowDraw*performance.arms;
    const auto cheek=pose.HeadPoint({-.066f,1.585f,.025f});
    const auto anchor=XMLoadFloat3(&cheek);
    if(aimWeight>0) {
      // Preserve authored roll, including Twin Shot, and move the shooting
      // plane as a unit. The string anchor remains at the cheek.
      const auto toward=XMVector3Normalize(XMLoadFloat3(&aim)-anchor);
      const float dot=XMVectorGetX(XMVector3Dot(shaftForward,toward));
      if(dot>-.95f) {
        const auto arc=XMQuaternionNormalize(XMVectorSetW(XMVector3Cross(shaftForward,toward),1+dot));
        const auto align=XMQuaternionSlerp(XMQuaternionIdentity(),arc,aimWeight*animation::SmoothStep(fit));
        shaftForward=XMVector3Rotate(shaftForward,align);
        shaftUp=XMVector3Rotate(shaftUp,align);
        shaftRight=XMVector3Cross(shaftUp,shaftForward);
        XMStoreFloat3(&pose.weaponDirection,shaftUp);
        XMStoreFloat3(&pose.weaponRight,shaftRight);
        wristOffset=weapongrip::WristOffset(weapongrip::RangedPalm(shaftUp,shaftRight,true,1));
      }
    }
    const auto base=anchor-shaftUp*.035f+wristOffset;
    const auto difference=base-XMLoadFloat3(&pose.arms[1].root);
    const float along=XMVectorGetX(XMVector3Dot(difference,shaftForward));
    const float acrossSq=XMVectorGetX(XMVector3LengthSq(difference))-along*along;
    constexpr float reach=CharacterPose::upperArm+CharacterPose::forearm-.004f;
    const float limit=std::clamp(-along+std::sqrt(std::max(0.f,reach*reach-acrossSq)),.48f,.76f);
    const float draw=animation::Unit((take.nock-.178f)/.419f);
    const float span=limit-(limit-.46f)*(1-draw)*.62f;
    const auto fitArm=[&](unsigned i,XMVECTOR goal,XMVECTOR pole,float weight) {
      XMFLOAT3 wrist,bend;XMStoreFloat3(&wrist,goal);XMStoreFloat3(&bend,pole);
      auto& arm=pose.arms[i];
      const auto full=Solve(arm.root,wrist,bend,CharacterPose::upperArm,CharacterPose::forearm,.004f);
      arm=BlendArmRotations(arm,full,weight);
    };
    fitArm(1,base+shaftForward*span,shaftRight*.35f-shaftUp,fit);
    XMStoreFloat3(&pose.weaponGrip,XMLoadFloat3(&pose.arms[1].end)-wristOffset);
    const auto hook=weapongrip::WristOffset(weapongrip::RangedPalm(shaftUp,shaftRight,true,0),true);
    const float recoil=animation::SmoothStep(after/.15f);
    fitArm(0,anchor+hook-shaftForward*(.075f*recoil),shaftUp*.25f-shaftForward,fit);
    // Keep the thumb by the cheek in follow-through. The string itself is
    // free to spring back immediately and no longer tows the wrist with it.
    pose.bowPull=(span-.07f)*pose.bowDraw;
    if(after<=0) {
      pose.bowStringGrip=animation::SmoothStep(fit/.55f);
      const auto finger=BuildHandPose(pose,0,true,false,0).Point(weapongrip::bowStringContact);
      const auto nock=pose.BowNockPoint();
      const auto local=XMVectorLerp(XMLoadFloat3(&nock),XMLoadFloat3(&finger),pose.bowStringGrip)-XMLoadFloat3(&pose.weaponGrip);
      pose.bowNockShift={XMVectorGetX(XMVector3Dot(local,shaftRight)),XMVectorGetX(XMVector3Dot(local,shaftUp))-.035f};
      pose.bowPull=-XMVectorGetX(XMVector3Dot(local,shaftForward))-.07f;
      pose.bowArrow*=pose.bowStringGrip;
    }
  } else if(bow && pose.bowDraw>0) {
    // The existing character is a left-handed archer: right hand carries
    // the riser, left fingers draw. Fit the entire shooting triangle to the
    // actual shoulder span and facial anchor, rather than dragging a short
    // fixed string across the chest to satisfy two intersecting reach balls.
    const auto up=XMLoadFloat3(&pose.weaponDirection),forward=shaftForward;
    const auto palm=weapongrip::RangedPalm(up,shaftRight,true,0);
    const auto stringOffset=weapongrip::WristOffset(palm,true);
    const auto anchorPoint=pose.HeadPoint({-.066f,1.585f,.025f});
    const auto anchor=XMLoadFloat3(&anchorPoint),root=XMLoadFloat3(&pose.arms[1].root);
    // The shooting axis belongs to the authored action, not to the partially
    // turned chest. Applying the chest's loading angle again sweeps the nock
    // across the torso before bringing it back to the cheek.
    const float unloaded=1-stroke.weight;
    const auto actionRotation=XMMatrixRotationX(pose.upperPitch+(attackClip.torso.x-idleClip.torso.x)*unloaded)*
      XMMatrixRotationZ(pose.upperRoll+(attackClip.torso.z-idleClip.torso.z)*unloaded)*
      XMMatrixRotationY(pose.upperYaw+(attackClip.torso.y-idleClip.torso.y)*unloaded);
    const auto actionUp=XMVector3Normalize(XMVector3TransformNormal(XMLoadFloat3(&attackClip.weapon),actionRotation));
    const auto actionRight=XMVector3Normalize(XMVector3TransformNormal(XMLoadFloat3(&attackClip.weaponRight),actionRotation));
    const auto actionForward=XMVector3Cross(actionRight,actionUp);
    const auto actionWristOffset=weapongrip::WristOffset(weapongrip::RangedPalm(actionUp,actionRight,true,1));
    const auto base=anchor-actionUp*.035f+actionWristOffset;
    const auto delta=base-root;const float along=XMVectorGetX(XMVector3Dot(delta,actionForward));
    const float transverse=XMVectorGetX(XMVector3LengthSq(delta))-along*along;
    constexpr float reach=CharacterPose::upperArm+CharacterPose::forearm-.004f;
    const float span=std::clamp(-along+std::sqrt(std::max(0.f,reach*reach-transverse)),.48f,.76f);
    pose.bowPull=(span-.07f)*pose.bowDraw;
    const float align=pose.bowDraw;
    // Fit the authored action before its carry/guard loading envelope. Fitting
    // the already blended hand to the full-draw point applied that lift twice
    // and made the first shot snap upward much faster than a prepared shot.
    const auto sourceHand=attackClip.hands[1],shoulderOffset=pose.shoulderOffset[1];
    const auto sourceSocket=pose.UpperPoint({.40f+sourceHand.x-(.305f-CharacterPose::shoulderHalfWidth)+shoulderOffset.x,
      1.02f+sourceHand.y+shoulderOffset.y,.10f+sourceHand.z+shoulderOffset.z});
    XMFLOAT3 sourceWrist;XMStoreFloat3(&sourceWrist,XMLoadFloat3(&sourceSocket)+actionWristOffset);
    const auto sourceArm=Solve(pose.arms[1].root,sourceWrist,elbowPoles[1],CharacterPose::upperArm,CharacterPose::forearm,.006f);
    const auto sourceGrip=XMLoadFloat3(&sourceArm.end)-actionWristOffset;
    const auto grip=XMLoadFloat3(&pose.weaponGrip)+(anchor-actionUp*.035f+actionForward*span-sourceGrip)*align;
    XMFLOAT3 holdingWrist,bowPole;
    XMStoreFloat3(&holdingWrist,grip+wristOffset);
    XMStoreFloat3(&bowPole,XMVectorLerp(XMLoadFloat3(&elbowPoles[1]),shaftRight*.35f-up,align));
    pose.arms[1]=Solve(pose.arms[1].root,holdingWrist,bowPole,CharacterPose::upperArm,CharacterPose::forearm,.004f);
    const auto& bowTrack=playerclips::Collection()[unsigned(heavy?playerclips::Clip::BowPowerRelease:playerclips::Clip::BowRelease)];
    if(dynamics.authoredEntryReady>=0&&dynamics.authoredStrikePhase<=bowTrack.contact) {
      auto carriedHand=primaryCarryHand;
      carriedHand.x-=.305f-CharacterPose::shoulderHalfWidth;
      carriedHand.x+=pose.shoulderOffset[1].x;carriedHand.y+=pose.shoulderOffset[1].y;carriedHand.z+=pose.shoulderOffset[1].z;
      const auto carryUpPoint=pose.UpperDirection(idleClip.weapon),carryRightPoint=pose.UpperDirection(idleClip.weaponRight);
      const auto carryOffset=weapongrip::WristOffset(weapongrip::RangedPalm(XMLoadFloat3(&carryUpPoint),XMLoadFloat3(&carryRightPoint),true,1));
      const auto carryPoint=pose.UpperPoint(carriedHand);XMFLOAT3 carryWrist,fullWrist,fullBend;
      XMStoreFloat3(&carryWrist,XMLoadFloat3(&carryPoint)+carryOffset);
      const auto carryBend=pose.UpperDirection(idleClip.elbows[1]);
      const auto carryArm=Solve(pose.arms[1].root,carryWrist,carryBend,CharacterPose::upperArm,CharacterPose::forearm,.006f);
      XMStoreFloat3(&fullWrist,anchor-actionUp*.035f+actionForward*span+actionWristOffset);
      XMStoreFloat3(&fullBend,actionRight*.35f-actionUp);
      const auto fullArm=Solve(pose.arms[1].root,fullWrist,fullBend,CharacterPose::upperArm,CharacterPose::forearm,.004f);
      pose.arms[1]=BlendArmRotations(carryArm,fullArm,stroke.weight);
    }
    XMStoreFloat3(&pose.weaponGrip,XMLoadFloat3(&pose.arms[1].end)-wristOffset);
    const auto nockPoint=pose.BowNockPoint();
    XMFLOAT3 target,drawPole;
    XMStoreFloat3(&target,XMVectorLerp(XMLoadFloat3(&pose.arms[0].end),XMLoadFloat3(&nockPoint)+stringOffset,pose.bowStringGrip));
    // Keep the draw elbow behind the arrow throughout the stroke. A pole
    // aimed at a moving elbow-line point crossed the wrist axis on release
    // and inverted the entire upper arm. Both endpoints now share one bend
    // hemisphere, including the return to the authored guard.
    XMStoreFloat3(&drawPole,XMVectorLerp(XMLoadFloat3(&elbowPoles[0]),actionUp*.25f-actionForward,align));
    const auto contactArm=Solve(pose.arms[0].root,target,drawPole,CharacterPose::upperArm,CharacterPose::forearm,.006f);
    if(dynamics.authoredStrikePhase<=bowTrack.contact) {
      auto carriedHand=supportingCarryHand;
      carriedHand.x+=.305f-CharacterPose::shoulderHalfWidth+pose.shoulderOffset[0].x;
      carriedHand.y+=pose.shoulderOffset[0].y;carriedHand.z+=pose.shoulderOffset[0].z;
      const auto carryBend=pose.UpperDirection(idleClip.elbows[0]);
      const auto carryArm=Solve(pose.arms[0].root,pose.UpperPoint(carriedHand),carryBend,CharacterPose::upperArm,CharacterPose::forearm,.006f);
      XMFLOAT3 fullWrist,fullBend;
      XMStoreFloat3(&fullWrist,anchor+weapongrip::WristOffset(weapongrip::RangedPalm(actionUp,actionRight,true,0),true));
      XMStoreFloat3(&fullBend,actionUp*.25f-actionForward);
      const auto fullArm=Solve(pose.arms[0].root,fullWrist,fullBend,CharacterPose::upperArm,CharacterPose::forearm,.006f);
      // Load joint rotations, not a wrist line passing through the shoulder.
      // The latter has an almost zero IK radius and whips the elbow around.
      // The string constraint then settles onto this finite-length arm.
      pose.arms[0]=BlendArmRotations(carryArm,fullArm,stroke.weight);
      if(dynamics.authoredEntryReady<0)pose.arms[0]=contactArm;
      else {
        // During the lift the nock is not confined to the bow's centre plane.
        // Let the string follow the hooked fingers instead of visibly drawing
        // itself in mid-air while a smooth skeletal arm catches up.
        const float catchWeight=animation::SmoothStep(stroke.weight/.40f);
        pose.bowStringGrip=catchWeight;
        const auto fingerPoint=BuildHandPose(pose,0,true,false,0).Point(weapongrip::bowStringContact);
        const auto nock=XMVectorLerp(XMLoadFloat3(&nockPoint),XMLoadFloat3(&fingerPoint),animation::SmoothStep(stroke.weight/.35f));
        const auto local=nock-XMLoadFloat3(&pose.weaponGrip);
        pose.bowNockShift={XMVectorGetX(XMVector3Dot(local,shaftRight)),XMVectorGetX(XMVector3Dot(local,up))-.035f};
        pose.bowPull=-XMVectorGetX(XMVector3Dot(local,forward))-.07f;
        pose.bowDraw=animation::Unit(pose.bowPull/std::max(.1f,span-.07f));
        pose.bowArrow*=catchWeight;
      }
    } else pose.arms[0]=contactArm;
  }
  return pose;
}

CharacterPose BuildCharacterPose(float swing,float gait,bool shield,animation::Sample dynamics,
                                 rpg::WeaponForm form,visual::BodyModel model) {
  return SolveCharacterPose(swing,gait,shield,dynamics,form,model,nullptr,0);
}

CharacterPose animation::PelvisSpring::Advance(Sample& sample,bool shield,rpg::WeaponForm form,
                                               visual::BodyModel model,float dt,const IncomingPlants& landing) {
  return SolveCharacterPose(0,0,shield,sample,form,model,this,dt,landing);
}
