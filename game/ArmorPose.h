#pragma once
#include "game/CharacterPose.h"
#include <array>
#include <algorithm>
#include <cmath>

// Rigid fittings are authored around local Y, with the chased face at +Z.
// All coordinates below are in the same unscaled space as the final IK chains.
namespace armor {
using namespace DirectX;
inline XMVECTOR Hinge(const LimbPose& chain,bool arm) {
  const auto upper=XMLoadFloat3(&chain.joint)-XMLoadFloat3(&chain.root);
  const auto lower=XMLoadFloat3(&chain.end)-XMLoadFloat3(&chain.joint);
  const auto normal=arm?XMVector3Cross(lower,upper):XMVector3Cross(upper,lower);
  // The live solver retains extension reserve. Also support straight bind poses.
  if(XMVectorGetX(XMVector3LengthSq(normal))>1.e-11f)return XMVector3Normalize(normal);
  const auto up=XMVector3Normalize(-lower);
  const auto axis=std::abs(XMVectorGetX(up))<.9f?XMVectorSet(1,0,0,0):XMVectorSet(0,0,1,0);
  return XMVector3Normalize(axis-up*XMVector3Dot(axis,up));
}
inline XMMATRIX Shell(FXMVECTOR right,FXMVECTOR up,FXMVECTOR centre,float width,
                      float length,float depth,float inset) {
  const auto front=XMVector3Cross(right,up);
  return {right*width,up*length,front*depth,XMVectorSetW(centre+front*inset,1)};
}
struct LegPlates { XMMATRIX thigh,knee,greave; };
// The two buckles are fixed to the belt. Project the solved femur into
// the forward plane of each buckle, including a turned pelvis on a strafe.
inline float TassetYaw(unsigned side) {return side?.268f:-.268f;}
inline float ThighLift(const CharacterPose& pose,unsigned side) {
  const auto& leg=pose.legs[side];
  const auto local=XMMatrixTranspose(pose.PelvisTransform())*XMMatrixRotationY(-TassetYaw(side));
  const auto d=XMVector3TransformNormal(XMLoadFloat3(&leg.joint)-XMLoadFloat3(&leg.root),local);
  const float angle=std::atan2(XMVectorGetZ(d),std::max(.03f,-XMVectorGetY(d)));
  // Smooth the first few degrees of engagement with the padding.
  const float u=std::clamp(angle/.14f,0.f,1.f);
  return std::clamp(angle*u*(2-u),0.f,1.18f);
}
struct TassetFrames { XMMATRIX mount,upper,lower; };
inline constexpr float tassetHinge=.091f;
inline TassetFrames Tasset(const CharacterPose& pose,unsigned side,bool petite,float swing) {
  const float sign=side?1.f:-1.f;
  const float lift=ThighLift(pose,side);
  const float free=std::clamp(swing-lift,0.f,.54f);
  // The folded skirt and mail lift the upper edge first. Keep the buckle
  // axis fixed when the knee reaches across the body.
  const float engagement=std::clamp((lift+.5f*free)/.42f,0.f,1.f);
  const float padding=engagement*engagement*(3-2*engagement);
  const float first=std::min(1.53f,.13f+1.13f*lift+.19f*padding+.52f*free);
  const float second=std::min(1.46f,.047f+.98f*lift+.17f*padding+.92f*free);
  const float width=petite?.84f:1.f;
  const auto socket=XMMatrixRotationY(TassetYaw(side))*
    XMMatrixTranslation(sign*(petite?.096f:.112f),.919f,petite?.162f:.171f)*pose.PelvisTransform();
  const auto scale=XMMatrixScaling(.5f*width,.5f,.5f*width);
  const auto top=XMMatrixRotationX(-first)*socket;
  // Each OBJ is relative to its own hinge. Transport the second pin
  // through the upper plate before applying the lower plate's rotation.
  const auto lower=XMMatrixRotationX(first-second)*XMMatrixTranslation(0,-tassetHinge,0)*top;
  return {scale*socket,scale*top,scale*lower};
}
// In actor space the two inner faces share the lateral axis and the pin.
// Pack them without the OBJ scale for the cloth contact in WardrobeShader.
inline XMFLOAT4X4 TassetContact(const TassetFrames& frame) {
  const auto unit=[](FXMVECTOR v){return XMVector3Normalize(v);};
  XMFLOAT4X4 contact;
  const float halfWidth=.17f*XMVectorGetX(XMVector3Length(frame.upper.r[0]));
  XMStoreFloat4x4(&contact,XMMATRIX(
    XMVectorSetW(frame.upper.r[3],halfWidth),
    XMVectorSetW(unit(frame.upper.r[0]),tassetHinge),
    XMVectorSetW(unit(frame.upper.r[2]),0),
    XMVectorSetW(unit(frame.lower.r[2]),0)));
  return contact;
}
// The rigid cuisse rides on leather straps underneath the tasset. Seat
// the padding where the crown of the cuisse meets the lower pin. Sample
// its longitudinal ridge in the original WarriorThigh mesh coordinates.
inline XMMATRIX SeatCuisse(XMMATRIX thigh,const TassetFrames& frame) {
  const auto upper=XMVector3Normalize(frame.upper.r[2]);
  const auto lower=XMVector3Normalize(frame.lower.r[2]);
  const auto into=XMVector3Normalize(thigh.r[2]);
  const auto lateral=XMVector3Normalize(frame.upper.r[0]);
  const auto down=XMVector3Cross(lateral,upper);
  const float radius=XMVectorGetX(XMVector3Length(frame.upper.r[0]))*.17f;
  float sink=0;
  for(auto ridge:{XMFLOAT2{.28f,.368f},XMFLOAT2{.04f,.396f},XMFLOAT2{-.166f,.386f},
                  XMFLOAT2{-.383f,.353f}}) {
    const auto relative=thigh.r[3]+ridge.x*thigh.r[1]+ridge.y*thigh.r[2]-frame.lower.r[3];
    const float across=std::abs(XMVectorGetX(XMVector3Dot(relative,lateral)));
    const float along=XMVectorGetX(XMVector3Dot(relative,down));
    const float overlap=std::clamp((radius+.045f-across)/.05f,0.f,1.f)*
                        std::clamp((.178f-std::abs(along-.020f))/.06f,0.f,1.f);
    const auto normal=XMVector3Normalize(XMVectorLerp(upper,lower,std::clamp(.5f+along*22,0.f,1.f)));
    const float depth=XMVectorGetX(XMVector3Dot(relative,normal))+.009f;
    const float incidence=XMVectorGetX(XMVector3Dot(into,normal));
    if(incidence>.25f)sink=std::max(sink,overlap*depth/incidence);
  }
  thigh.r[3]-=into*std::min(sink,.032f);
  return thigh;
}
inline LegPlates Leg(const LimbPose& chain,float fit) {
  const auto hip=XMLoadFloat3(&chain.root),knee=XMLoadFloat3(&chain.joint),ankle=XMLoadFloat3(&chain.end);
  const auto thigh=XMVector3Normalize(hip-knee),shin=XMVector3Normalize(knee-ankle);
  const auto hinge=Hinge(chain,false);
  // A floating poleyn pivots between the two lames. Keep its leather band
  // around the hinge even when the calf folds behind the thigh in flight.
  const auto bisector=XMVector3Normalize(thigh+shin);
  const float flex=1.f-XMVectorGetX(XMVector3Dot(thigh,shin));
  return {
    Shell(hinge,thigh,XMVectorLerp(hip,knee,.39f),.215f*fit,.242f,.245f*fit,.010f*fit),
    Shell(hinge,bisector,knee,.192f*fit,.186f,.166f*fit,(.022f+.007f*flex)*fit),
    Shell(hinge,shin,XMVectorLerp(ankle,knee,.491f),.19f*fit,.291f,.19f*fit,.009f*fit)
  };
}
// The two sliding lames split the angle between the knee cop and the
// adjacent bone. All three parts rotate about the same pair of rivets.
struct KneeHarness { XMMATRIX cop,upper,lower; };
inline KneeHarness Poleyn(const LimbPose& leg,float fit) {
  const auto pivot=XMLoadFloat3(&leg.joint);
  const auto thigh=XMVector3Normalize(XMLoadFloat3(&leg.root)-pivot);
  const auto shin=XMVector3Normalize(pivot-XMLoadFloat3(&leg.end));
  const auto hinge=Hinge(leg,false);
  const auto middle=thigh+shin;
  const auto up=XMVectorGetX(XMVector3LengthSq(middle))>1.e-8f?XMVector3Normalize(middle):
    XMVector3Normalize(XMVector3Cross(hinge,thigh));
  const float scale=.5f*fit;
  // Turn the upper instance over about its outward normal. This keeps
  // positive winding and the finished rim facing the thigh.
  const auto slide=XMVector3Normalize(up+thigh);
  const auto lower=XMVector3Normalize(up+shin);
  return {Shell(hinge,up,pivot,scale,scale,scale,0),
          Shell(-hinge,-slide,pivot,scale,scale,scale,0),
          Shell(hinge,lower,pivot,scale,scale,scale,0)};
}
// The three shells overlap like shingles. Follow the local tangent of
// the bent sole at each fastening without bending the steel itself.
inline constexpr float fastenings[]={.052f,.102f,.156f};
inline XMMATRIX Sabaton(const CharacterPose& pose,unsigned side,unsigned plate,bool petite) {
  const auto& sole=pose.soles[side];
  const auto& ankle=pose.legs[side].end;
  const float length=petite?.93f:1.f,width=petite?.84f:1.f;
  const float z=fastenings[plate]*length;
  const auto fastener=sole.Bend({0,-visual::Sole::ankle,z});
  const float angle=sole.flex*std::clamp((z-visual::Sole::hinge)/visual::Sole::span,0.f,1.f);
  return XMMatrixScaling(.5f*width,.5f,.5f*length)*XMMatrixTranslation(0,0,-z)*
    XMMatrixRotationX(-angle)*XMMatrixTranslation(0,fastener.y,fastener.z)*
    sole.Frame(pose.footPitch[side],pose.footYaw[side])*XMMatrixTranslation(ankle.x,ankle.y,ankle.z);
}
struct HeelHarness { XMMATRIX counter,cuff; };
inline HeelHarness Heel(const CharacterPose& pose,unsigned side,bool petite) {
  // The instep and heel share the last, including the rolled ankle on
  // uneven ground. Only the padded upper follows the shin. Swing about
  // the ankle without importing the knee's twist into the boot.
  const auto& leg=pose.legs[side];
  const auto foot=pose.soles[side].Frame(pose.footPitch[side],pose.footYaw[side]);
  const auto ankle=XMLoadFloat3(&leg.end);
  const auto shin=XMVector3Normalize(XMLoadFloat3(&leg.joint)-ankle);
  const auto up=foot.r[1];
  const auto arc=XMQuaternionNormalize(XMVectorSetW(XMVector3Cross(up,shin),
    std::max(.12f,1+XMVectorGetX(XMVector3Dot(up,shin)))));
  const auto swing=XMMatrixRotationQuaternion(XMQuaternionSlerp(XMQuaternionIdentity(),arc,.57f));
  const auto last=XMMatrixScaling(petite?.084f:.1f,.1f,petite?.093f:.1f)*
                  XMMatrixTranslation(0,-visual::Sole::ankle,0)*foot;
  const auto pivot=XMMatrixTranslationFromVector(ankle);
  return {last*pivot,last*swing*pivot};
}
struct ArmHarness { XMMATRIX upper,elbow,slide; };
inline ArmHarness Harness(const LimbPose& chain,float fit) {
  // The OBJ pivot is the elbow. The open side of the cop faces the
  // crease. Both hinges stay independent of the roll of the sword hand.
  const auto pivot=XMLoadFloat3(&chain.joint);
  const auto upper=XMVector3Normalize(XMLoadFloat3(&chain.root)-pivot);
  const auto lower=XMVector3Normalize(pivot-XMLoadFloat3(&chain.end));
  const auto hinge=Hinge(chain,true);
  const auto middle=upper+lower;
  const auto bisector=XMVectorGetX(XMVector3LengthSq(middle))>1e-8f?XMVector3Normalize(middle):upper;
  // The lower lame turns through half the remaining bend. Both lips
  // thus overlap the elbow and vambrace even at full flexion. Only
  // the rerebrace still uses the half-metre kit scale.
  const auto slide=XMVector3Normalize(bisector+lower);
  return {Shell(hinge,upper,pivot,.50f*fit,.50f,.50f*fit,0),
          Shell(hinge,bisector,pivot,.10f*fit,.10f,.10f*fit,0),
          Shell(hinge,slide,pivot,.10f*fit,.10f,.10f*fit,0)};
}
// The narrow wrist lame rides between the vambrace and the hand defence.
// Split the bend without losing palm roll or changing the scale of the cuff.
inline XMMATRIX WristLame(const LimbPose& chain,const XMMATRIX& palm) {
  const auto pivot=XMLoadFloat3(&chain.end);
  const auto radius=XMVector3Normalize(pivot-XMLoadFloat3(&chain.joint));
  const auto axis=palm.r[1];
  const float dot=XMVectorGetX(XMVector3Dot(axis,radius));
  const auto arc=XMQuaternionNormalize(XMVectorSetW(XMVector3Cross(axis,radius),std::max(.025f,1+dot)));
  const auto swing=XMQuaternionSlerp(XMQuaternionIdentity(),arc,.54f);
  auto mount=palm*XMMatrixRotationQuaternion(swing);
  mount.r[3]=XMVectorSetW(pivot,1);
  return XMMatrixScaling(.1f,.1f,.1f)*mount;
}
// The straps and the forearm under them share one roll reference.
// Axes here point towards the elbow, opposite the skin's bind axes.
inline XMVECTOR ForearmRight(FXMVECTOR hinge,FXMVECTOR up,const XMMATRIX& palm) {
  // Transport the shell with the elbow plane. Only part of pronation
  // reaches the straps. This bounded sine stays continuous when a weapon
  // passes through vertical or the palm turns past a half rotation.
  const float twist=.38f*XMVectorGetX(XMVector3Dot(palm.r[2],hinge));
  return hinge*std::cos(twist)-XMVector3Cross(hinge,up)*std::sin(twist);
}
inline XMMATRIX Bracer(const LimbPose& chain,const XMMATRIX& palm,float fit,float end) {
  const auto wrist=XMLoadFloat3(&chain.end),elbow=XMLoadFloat3(&chain.joint);
  const auto up=XMVector3Normalize(elbow-wrist);
  const auto right=ForearmRight(Hinge(chain,true),up,palm);
  constexpr float start=.035f;
  return Shell(right,up,XMVectorLerp(wrist,elbow,(start+end)*.5f),
               .145f*fit,(end-start)*CharacterPose::forearm,.145f*fit,0);
}
}

// Evaluate the hinge in torso space from the final arm solve. Elevation
// includes forward reach, so a bow draw and a cross-body cast lift the shell
// even when there is little lateral movement. No pole at an overhead pose.
inline DirectX::XMMATRIX MantleSocket(const CharacterPose& pose,unsigned arm,bool plate) {
  using namespace DirectX;
  arm=std::min(arm,1u);
  const auto& chain=pose.arms[arm];
  const float side=arm?1.f:-1.f;
  const auto chest=pose.UpperTransform();
  const auto local=XMVector3TransformNormal(XMLoadFloat3(&chain.joint)-XMLoadFloat3(&chain.root),XMMatrixTranspose(chest));
  XMFLOAT3 unit;
  XMStoreFloat3(&unit,XMVectorGetX(XMVector3LengthSq(local))>.000001f?XMVector3Normalize(local):XMVectorSet(0,-1,0,0));
  const float outward=std::max(0.f,side*unit.x),across=std::max(0.f,-side*unit.x);
  const float t=std::clamp((1+unit.y)*.78f,0.f,1.f);
  const float lift=t*t*(3-2*t);
  // The cloth cap is much shallower than the rigid pauldron. When the
  // elbow comes level with the shoulder, move its crown onto the upper arm.
  // Use the direction of the elbow, including the rearward draw of a bow.
  const float tilt=plate?.49f:.52f;
  const float pitch=-unit.z*tilt;
  const float roll=side*(outward*(plate?.70f:.62f)+lift*(plate?.21f:.12f));
  const auto& shift=pose.shoulderOffset[arm];
  const float clearance=(plate?.016f:.007f)*lift+.009f*across;
  const float rim=plate?.027f*lift:.008f+.041f*lift;
  const float travel=plate?.014f:.029f;
  const float follow=plate?0.f:travel*(outward-across)*lift;
  return XMMatrixRotationX(pitch)*XMMatrixRotationZ(roll)*
    XMMatrixTranslation(side*(CharacterPose::shoulderHalfWidth+.013f+clearance+follow)+shift.x,
                        1.465f+shift.y+rim,shift.z+travel*unit.z)*chest;
}

// Each row is rigid. Its centre slides down the humerus while its angle
// opens progressively away from the fixed collar clasp. Work in the socket
// frame to avoid inheriting wrist pronation or flipping on an overhead cut.
inline std::array<DirectX::XMMATRIX,4> PauldronFrames(const CharacterPose& pose,unsigned arm,float fit) {
  using namespace DirectX;
  const auto socket=MantleSocket(pose,arm,true);
  const auto& chain=pose.arms[arm];
  const auto root=XMLoadFloat3(&chain.root);
  const auto axis=XMLoadFloat3(&chain.joint)-root;
  const auto along=XMVectorGetX(XMVector3LengthSq(axis))>.000001f?XMVector3Normalize(axis):-socket.r[1];
  const auto down=XMVectorSet(0,-1,0,0);
  const auto d=XMVector3TransformNormal(along,XMMatrixTranspose(socket));
  const float cosine=XMVectorGetX(XMVector3Dot(down,d));
  const auto delta=XMQuaternionNormalize(XMVectorSetW(XMVector3Cross(down,d),std::max(.14f,1+cosine)));
  const auto lateral=pose.UpperTransform().r[0]*(arm?.010f:-.010f);
  const float lift=std::clamp(1-cosine,0.f,1.f);
  struct Row {float depth,rotation,slide;};
  constexpr Row rows[]={{0,.16f,0},{.072f,.49f,.59f},{.113f,.73f,.83f},{.144f,.89f,.95f}};
  std::array<XMMATRIX,4> plates;
  for(unsigned i=0;i<plates.size();++i) {
    const auto row=rows[i];
    const float drop=row.depth*fit;
    const auto hinge=socket.r[3]-socket.r[1]*drop;
    const auto track=root+along*(drop-.035f-.013f*lift)+lateral;
    const auto centre=XMVectorLerp(hinge,track,row.slide);
    const auto q=XMQuaternionSlerp(XMQuaternionIdentity(),delta,row.rotation);
    auto basis=XMMatrixRotationQuaternion(q)*socket;
    basis.r[3]=XMVectorSetW(centre+basis.r[1]*drop,1);
    plates[i]=XMMatrixScaling(fit,fit,fit)*basis;
  }
  return plates;
}

// Rigid plate articulation over the final IK pose. The shoulder hinge follows
// the upper arm only partially: a pauldron must not turn over with the hand.
inline DirectX::XMMATRIX GuardianShoulderTransform(const CharacterPose& pose,unsigned arm) {
  using namespace DirectX;
  arm=std::min(arm,1u);
  const float side=arm==0?1.f:-1.f;
  const auto torso=XMMatrixRotationX(pose.upperPitch)*XMMatrixRotationZ(pose.upperRoll)*
    XMMatrixRotationY(pose.upperYaw);
  auto direction=XMVector3TransformNormal(XMLoadFloat3(&pose.arms[arm].joint)-
    XMLoadFloat3(&pose.arms[arm].root),XMMatrixTranspose(torso));
  const float length=XMVectorGetX(XMVector3Length(direction));
  direction=length>.0001f?direction/length:XMVectorSet(0,-1,0,0);
  const float outward=std::max(0.f,side*XMVectorGetX(direction));
  const float elevation=std::atan2(outward,-XMVectorGetY(direction));
  const float amount=std::clamp((elevation-.18f)/1.39f,0.f,1.f);
  const float roll=side*.72f*amount*amount*(3-2*amount);
  const float pitch=-std::clamp(XMVectorGetZ(direction)*.38f,-.30f,.30f);
  // Export origin is above/outside the anatomical shoulder socket.
  return XMMatrixTranslation(side*.035f,.05f,0)*XMMatrixRotationX(pitch)*XMMatrixRotationZ(roll)*
    XMMatrixTranslation(side*CharacterPose::shoulderHalfWidth,1.43f-.95f,0)*torso*
    XMMatrixTranslation(pose.bodyShift,.95f+pose.bodyLift,pose.bodyForward);
}
