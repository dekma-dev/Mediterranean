#pragma once
#include "game/CharacterPose.h"
#include <algorithm>
#include <cmath>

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
