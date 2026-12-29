#pragma once
#include "engine/Geometry.h"
#include <array>
#include <cmath>

namespace visual {
// Selection owns the blend. The renderer never advances it while drawing a
// retained frame. The unassigned fraction is the warm light in the hall.
struct StageLighting {
  float sky=0,fire=0;
  bool selfShadow=true;
  bool Valid() const {
    return std::isfinite(sky) && std::isfinite(fire) && sky>=0 && fire>=0 && sky+fire<=1.00001f;
  }
  DirectX::XMFLOAT4 Key() const {
    return {-.66f+.28f*sky+1.45f*fire,.62f+.38f*sky-.39f*fire,.82f+.08f*sky-.14f*fire,0};
  }
  static float Span(float zoom,float scale) {return (2.72f-1.74f*zoom)*scale;}
  DirectX::XMFLOAT4X4 Projection(float zoom,float scale) const {
    using namespace DirectX;
    const auto key=Key();
    const auto target=XMVectorSet(0,(1.01f+.68f*zoom)*scale,0,1);
    const auto eye=XMVectorAdd(target,XMVectorScale(XMVector3Normalize(XMLoadFloat4(&key)),3.f*scale));
    const auto view=XMMatrixLookAtLH(eye,target,XMVectorSet(0,1,0,0));
    const float span=Span(zoom,scale);
    XMFLOAT4X4 result;
    XMStoreFloat4x4(&result,view*XMMatrixOrthographicLH(span,span,.1f*scale,5.9f*scale));
    return result;
  }
};
// Shared source for the visible sun, directional illumination and both shadow maps.
inline const DirectX::XMFLOAT4 daylightSun{-36,32,-22,.00465f}; // xyz light position, w angular radius
inline constexpr float wideShadowSpan=360.f,detailShadowSpan=20.f;
// A fixed whole-island map plus a fixed-size detail region. Only the latter's
// origin moves, in whole light-space texels; orbiting cannot rotate its grid.
inline std::array<DirectX::XMFLOAT4X4,shadowLayers> ShadowProjections(DirectX::XMFLOAT3 focus) {
  using namespace DirectX;
  const auto view=XMMatrixLookAtLH(XMVectorSet(daylightSun.x,daylightSun.y,daylightSun.z,1),XMVectorZero(),XMVectorSet(0,1,0,0));
  std::array<XMFLOAT4X4,shadowLayers> result;
  XMStoreFloat4x4(&result[0],view*XMMatrixOrthographicLH(wideShadowSpan,wideShadowSpan,-210,350));
  XMFLOAT3 center; XMStoreFloat3(&center,XMVector3TransformCoord(XMLoadFloat3(&focus),view));
  constexpr float span=detailShadowSpan,texel=span/shadowSize;
  const float x=std::round(center.x/texel)*texel,y=std::round(center.y/texel)*texel;
  const float depth=std::round(center.z);
  XMStoreFloat4x4(&result[1],view*XMMatrixOrthographicOffCenterLH(x-span*.5f,x+span*.5f,y-span*.5f,y+span*.5f,depth-55,depth+55));
  return result;
}
}
