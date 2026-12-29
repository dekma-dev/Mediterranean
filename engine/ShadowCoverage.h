#pragma once
#include "engine/Shadow.h"
#include <algorithm>

namespace visual {
// Both world layers look along the same light axis. Shadow() only samples
// layer 1 inside the central 40% of its clip rectangle, provided z is valid.
// Portrait lighting has a separate projection and never uses this proof.
class DetailCoverage {
 DirectX::XMFLOAT4X4 projection_;
 float floor_,ceiling_;
 static constexpr float core=.40f;
 static constexpr float halfWidth=detailShadowSpan*.5f;
 // Filter taps reach two texels from a receiver. Leave one more texel
 // for raster quantisation, then a margin for projection round-off.
 static constexpr float inset=(3.f*wideShadowSpan/shadowSize+.05f)/halfWidth;
 float Lateral(const DirectX::XMFLOAT3& p) const {
  const auto& m=projection_;
  return std::max(std::abs(p.x*m._11+p.y*m._21+p.z*m._31+m._41),
                  std::abs(p.x*m._12+p.y*m._22+p.z*m._32+m._42));
 }
public:
 explicit DetailCoverage(const DirectX::XMFLOAT4X4& detail):projection_(detail) {
  using namespace DirectX;
  XMFLOAT4X4 inverse;
  XMStoreFloat4x4(&inverse,XMMatrixInverse(nullptr,XMLoadFloat4x4(&detail)));
  // For any x,y within the core, what world heights guarantee 0 < z < 1?
  const float a=inverse._42,b=a+inverse._32;
  const float padding=core*(std::abs(inverse._12)+std::abs(inverse._22))+.1f;
  floor_=std::min(a,b)+padding;
  ceiling_=std::max(a,b)-padding;
 }
 bool ContainsCaster(const DirectX::XMFLOAT3& p,float radius) const {
  return radius<(core-inset)*halfWidth && Lateral(p)+radius/halfWidth<core-inset;
 }
 bool ReceiverSafe(const DirectX::XMFLOAT3& p,float radius) const {
  // Normal-offset receivers can move several centimetres in the shader.
  return (p.y-radius>floor_ && p.y+radius<ceiling_) ||
         Lateral(p)>core+(radius+.1f)/halfWidth;
 }
 bool RigidReceiverSafe(const DirectX::XMFLOAT3& c,const DirectX::XMFLOAT3& h,
                        const DirectX::XMFLOAT4X4& w) const {
  const float y=c.x*w._12+c.y*w._22+c.z*w._32+w._42;
  const float span=h.x*std::abs(w._12)+h.y*std::abs(w._22)+h.z*std::abs(w._32);
  return y-span>floor_ && y+span<ceiling_;
 }
};
}
