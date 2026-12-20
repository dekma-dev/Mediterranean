#pragma once
#include "engine/AuthoredAssets.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace authored::polearm {
// The axe and spear share a mesh with their owners, but never skin to
// individual arm/shoulder vertices. Bone 10 is free on these biped rigs.
inline constexpr unsigned socket=10;
static_assert(socket<visual::bodyBones);
struct Bind {
  DirectX::XMFLOAT3 grip,edge;
};
inline constexpr Bind axe{{.667f,1.075f,.070f},{1.042f,2.115f,.080f}};
inline constexpr Bind spear{{.570f,1.080f,0},{.570f,2.610f,0}};
inline bool Armed(Asset a){return a==Asset::Orc || a==Asset::Skeleton;}

// Identify complete connected pieces in bind space once at upload. A single
// triangle may overlap shoulder trim or a glove in every projection. Classify
// its whole island, including the grip wraps, spike and both cutting edges.
// No dependence on vertex order or the triangle count of a reduction level.
inline void Attach(Asset asset,const visual::Geometry& mesh,visual::SkinInfluence* weights) {
  if(!Armed(asset))return;
  const auto n=mesh.vertices.size();
  std::vector<unsigned> parent(n);
  std::iota(parent.begin(),parent.end(),0u);
  const auto root=[&](unsigned i){
    while(i!=parent[i]) {parent[i]=parent[parent[i]];i=parent[i];}
    return i;
  };
  for(std::size_t i=0;i<mesh.indices.size();i+=3) {
    const auto a=root(mesh.indices[i]);
    parent[root(mesh.indices[i+1])]=a;
    parent[root(mesh.indices[i+2])]=a;
  }
  using M=visual::Material;
  std::vector<unsigned char> rigid(n,1);
  for(unsigned i=0;i<n;++i) {
    const auto& v=mesh.vertices[i];
    const auto p=v.position;
    const auto m=M(unsigned(v.color.w));
    const bool wood=m==M::Wood;
    const bool steel=m==M::WornMetal;
    const bool part=asset==Asset::Orc?
      (p.x>.585f && (wood || m==M::WornLeather)) ||
      (p.x>.20f && p.y>1.60f && p.z>.055f && p.z<.101f && (steel || m==M::Metal)) ||
      (p.x>.60f && p.y>2 && steel):
      p.x>.48f && (wood || (steel && p.y>2.1f));
    if(!part)rigid[root(i)]=0;
  }
  for(unsigned i=0;i<n;++i)if(rigid[root(i)])weights[i]={{socket,0,0,0},{1,0,0,0}};
}

inline void Articulate(visual::BodyPalette& palette,Asset asset,float attack,
                       const Gesture& gesture,DirectX::FXMMATRIX torso,const DirectX::XMMATRIX* authoredRotation=nullptr,
                       const DirectX::XMVECTOR* contactWrist=nullptr) {
  using namespace DirectX;
  if(!Armed(asset))return;
  const bool orc=asset==Asset::Orc;
  const Bind& bind=orc?axe:spear;
  const auto grip=XMLoadFloat3(&bind.grip);
  auto wrist=XMVector3TransformCoord(grip,XMLoadFloat4x4(&palette.joints[9]));
  // Flex at the wrist as the arm rises. Following its forearm rotation alone
  // used to throw the blade back over the shoulder on a forward strike.
  const float strike=std::max(attack,0.f);
  auto rotation=XMMatrixRotationY(orc?-strike*1.40f:0.f)*
    XMMatrixRotationX((orc?1.37f:1.58f)*strike)*torso;
  if(authoredRotation)rotation=*authoredRotation;
  const float w=std::isfinite(gesture.braceWeight)?std::clamp(gesture.braceWeight,0.f,1.f):0.f;
  const auto target=XMLoadFloat3(&gesture.braceTarget);
  if(w>0 && !XMVector3IsNaN(target) && !XMVector3IsInfinite(target) && (authoredRotation || gesture.collapse==0)) {
    const auto shoulder=XMVector3TransformCoord(XMVectorSet(orc?.488f:.4f,1.69f,0,1),XMLoadFloat4x4(&palette.joints[8]));
    const auto upper=wrist-shoulder,aim=target-shoulder,edge=XMLoadFloat3(&bind.edge)-grip;
    const auto length=[](FXMVECTOR v){return XMVectorGetX(XMVector3Length(v));};
    const float a=length(upper),b=length(aim),c=length(edge);
    const auto axis=XMVector3Cross(aim,upper);
    // Preserve the elbow bend. Rotate the whole arm about the shoulder
    // until the wrist lies on the blade-length sphere around the contact.
    if(!authoredRotation && a>.1f && b>.15f && length(axis)>.0001f) {
      const float before=XMVectorGetX(XMVector3AngleBetweenVectors(aim,upper));
      const float after=std::acos(std::clamp((a*a+b*b-c*c)/(2*a*b),-1.f,1.f));
      const auto swivel=XMMatrixRotationAxis(axis,w*std::clamp(after-before,-1.25f,1.25f));
      const auto correction=XMMatrixTranslationFromVector(-shoulder)*swivel*XMMatrixTranslationFromVector(shoulder);
      for(unsigned i:{8u,9u}) {
        XMStoreFloat4x4(&palette.joints[i],XMLoadFloat4x4(&palette.joints[i])*correction);
        XMStoreFloat4x4(&palette.normals[i],XMLoadFloat4x4(&palette.normals[i])*swivel);
      }
      wrist=XMVector3TransformCoord(wrist,correction);
    }
    // Blend toward the orientation at contact rather than continually
    // re-aiming along a moving wrist's very short intermediate ray.
    const auto direction=target-(contactWrist?*contactWrist:wrist);
    const auto down=XMVector3Cross(g_XMIdentityR0,direction);
    if(length(down)>.01f) {
      const auto y=XMVector3Normalize(direction),x=XMVector3Normalize(down);
      const XMMATRIX basis(x,y,XMVector3Cross(x,y),g_XMIdentityR3);
      const float yaw=std::atan2(bind.edge.z-bind.grip.z,bind.edge.x-bind.grip.x);
      const auto exact=XMMatrixRotationY(yaw)*XMMatrixRotationZ(std::acos(std::clamp(XMVectorGetY(edge)/c,-1.f,1.f)))*basis;
      rotation=XMMatrixRotationQuaternion(XMQuaternionSlerp(XMQuaternionRotationMatrix(rotation),
        XMQuaternionRotationMatrix(exact),w));
    }
  }
  XMStoreFloat4x4(&palette.normals[socket],rotation);
  XMStoreFloat4x4(&palette.joints[socket],XMMatrixTranslationFromVector(-grip)*rotation*XMMatrixTranslationFromVector(wrist));
}
}
