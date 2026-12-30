#pragma once
#include <DirectXMath.h>
#include <array>
#include "game/Animation.h"
#include "engine/CharacterModel.h"
#include "game/ClassEquipment.h"

// Local visual joints, independent of combat resolution. CharacterRig converts
// the final IK-corrected pose into the shared body/attachment skinning palette.
struct LimbPose { DirectX::XMFLOAT3 root,joint,end; };
struct CharacterPose {
  void RestArm(unsigned side,DirectX::XMFLOAT3 target);
  void ShiftStance(float lateral);
  facial::Pose expression{};
  float bodyLift=0,upperPitch=0,upperYaw=0,upperRoll=0,bodyShift=0;
  float bodyForward=0;
  // Authored vertical motion before world-contact reach correction.
  float unconstrainedLift=0;
  DirectX::XMFLOAT3 pelvisRotation{};
  std::array<DirectX::XMFLOAT3,2> spineRotation{},shoulderOffset{};
  float spineWeight=0;
  float headYaw=0,headPitch=0;
  float handCast=0;
  float freeHandCurl=.32f;
  float shieldCover=0,shieldOpen=0;
  float guardBlend=0;
  DirectX::XMFLOAT4 guardOrientation{0,0,0,1};
  animation::CloakSample mantle{};
  float staffGripWeight=0;
  float bowDraw=0,bowArrow=1;
  float bowStringGrip=0;
  float bowPull=0; // Measured nock travel, shared by hand IK and rendered string.
  DirectX::XMFLOAT2 bowNockShift{}; // The nock follows the drawing hand while the bow is raised.
  std::array<LimbPose,2> arms,legs; // Left, right in character space.
  std::array<float,2> footYaw{};
  std::array<float,2> footPitch{}; // heel strike and push relative to the support plane
  std::array<visual::Sole,2> soles{};
  DirectX::XMFLOAT3 weaponDirection;
  // Authored clips target the handle, whereas the arm solver targets the wrist.
  DirectX::XMFLOAT3 weaponGrip{};
  DirectX::XMFLOAT3 weaponRight{}; // Authored grip roll; forearm fallback for legacy clips.
  bool hasGripSocket=false;
  bool fittedBladeGrip=false;
  bool fittedStaffGrip=false,fittedBowGrip=false;
  // Match BodyBindPose: knee (.17,.53,0), ankle (.18,.17,0).
  // The former .40 m shin stretched the 36 cm bind bone and forced a crouch.
  static constexpr float upperArm=.28f,forearm=.27f,thigh=.40f,shin=.36013886f;
  // Hip centres sit beneath the rib cage; feet rest just outside that span.
  static constexpr float hipHalfWidth=.110f,standingHalfWidth=.115f;
  // Anatomical glenohumeral span, matched by the body and garment bind meshes.
  // The former 61 cm joint span inflated the chest and trapezius silhouette.
  static constexpr float shoulderHalfWidth=.225f;
  // Position the retained head above the anatomical clavicles, rather than
  // above the old raised shoulder yoke. All facial parts share this attachment.
  static constexpr float headDrop=.100f,headPivotHeight=1.490f;
  DirectX::XMFLOAT3 UpperPoint(DirectX::XMFLOAT3 point) const;
  DirectX::XMMATRIX UpperTransform() const;
  DirectX::XMMATRIX SpineTransform(unsigned segment) const;
  DirectX::XMMATRIX PelvisTransform() const;
  DirectX::XMFLOAT3 PelvisPoint(DirectX::XMFLOAT3 point) const;
  DirectX::XMFLOAT3 UpperDirection(DirectX::XMFLOAT3 direction) const;
  DirectX::XMMATRIX HeadTransform() const;
  DirectX::XMMATRIX HeadAttachmentTransform(bool warrior) const;
  DirectX::XMFLOAT3 HeadPoint(DirectX::XMFLOAT3 point) const;
  DirectX::XMFLOAT3 WeaponPoint(float distance) const;
  DirectX::XMFLOAT3 BowNockPoint() const;
  DirectX::XMFLOAT3 FootPoint(unsigned side,DirectX::XMFLOAT3 local) const;
};
CharacterPose BuildCharacterPose(float swing,float gait,bool shield,animation::Sample dynamics = {},rpg::WeaponForm weapon=rpg::WeaponForm::Blade,visual::BodyModel model=visual::BodyModel::Male);

namespace animation {
// Advanced once on the foot controller's clock. Rendering and previews
// replay the recorded limit without stepping this spring a second time.
// A pending plant is expressed in the same local frame as the ankle IK.
struct IncomingPlant {
  DirectX::XMFLOAT3 ankle{};
  float load=0;
};
using IncomingPlants=std::array<IncomingPlant,2>;
struct PelvisSpring {
  float offset=0,velocity=0;
  bool ready=false;
  CharacterPose Advance(Sample& sample,bool shield,rpg::WeaponForm form,visual::BodyModel model,float dt,const IncomingPlants& landing={});
};
}
