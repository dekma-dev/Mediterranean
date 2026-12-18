#pragma once
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>

namespace visual {
// Dimensions in the boot's bind space. The narrow instep stays on the
// ankle. Ahead of it a circular arc carries the flat toe pad without stretching
// its contact surface. These parameters also drive BendBoot in the shader.
struct Sole {
  float grade=0,bank=0,flex=0;
  static constexpr float ankle=.17f,hinge=.052f,span=.104f,maxFlex=.60f;
  DirectX::XMFLOAT3 Bend(DirectX::XMFLOAT3 p) const {
    // Local points are relative to the ankle, the arc is tangent to the sole.
    if(flex<=.0001f || p.z<=hinge)return p;
    const float along=std::min(p.z-hinge,span),tip=p.z-hinge-along;
    const float theta=flex*along/span,c=std::cos(theta),s=std::sin(theta);
    const float radius=span/flex,y=p.y+ankle;
    // 1-cos(theta) loses most of its precision just before release.
    p.y=radius*s*s/(1+c)+y*c+tip*s-ankle;
    p.z=hinge+(radius-y)*s+tip*c;
    return p;
  }
  DirectX::XMMATRIX Frame(float pitch,float yaw) const {
    using namespace DirectX;
    return XMMatrixRotationX(pitch)*XMMatrixRotationZ(bank)*XMMatrixRotationX(grade)*XMMatrixRotationY(yaw);
  }
};
}
