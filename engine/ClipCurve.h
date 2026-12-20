#pragma once
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>

// Equal-spaced Blender keys, including the duplicate closing key of a loop.
// Cross-fades between different actions still use their own blend weights.
namespace clipcurve {
using namespace DirectX;
struct Interval {
  unsigned previous,next;
  float t;
  Interval(unsigned i,unsigned last,bool loop,float fraction)
    :previous(i?i-1:loop?last-1:0),next(i+1<last?i+2:loop?1:last),t(fraction) {}

  // A slope shared by both adjacent cubics. Limit it independently on
  // each component so a planted sole cannot drift past its two samples.
  static float Slope(float left,float right) {
    if(left*right<=0)return 0;
    return std::copysign(std::min(.5f*std::abs(left+right),
                         2*std::min(std::abs(left),std::abs(right))),left);
  }
  float Value(float a,float b,float c,float d) const {
    const float delta=c-b;
    return b+t*(t*(3-2*t)*delta+(1-t)*((1-t)*Slope(b-a,delta)-t*Slope(delta,d-c)));
  }
  XMFLOAT3 Value(XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 d) const {
    return {Value(a.x,b.x,c.x,d.x),Value(a.y,b.y,c.y,d.y),Value(a.z,b.z,c.z,d.z)};
  }
  XMFLOAT3 Axis(XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 d) const {
    auto v=Value(a,b,c,d);
    const auto axis=XMLoadFloat3(&v);
    if(XMVectorGetX(XMVector3LengthSq(axis))<1.e-8f)return b;
    XMStoreFloat3(&v,XMVector3Normalize(axis));
    return v;
  }
  XMVECTOR Rotation(FXMVECTOR a,FXMVECTOR b,FXMVECTOR c,GXMVECTOR d) const {
    // q and -q are the same orientation. Unwrap the *neighbouring*
    // pairs as well, or an exporter sign change introduces a false spin.
    const auto align=[](FXMVECTOR from,FXMVECTOR to) {
      return XMVectorGetX(XMVector4Dot(from,to))<0?-to:to;
    };
    const auto end=align(b,c);
    // Component-wise monotone tangents survive a sign change together.
    // Normalize only after evaluating the curve in this common hemisphere.
    XMFLOAT4 p,q,r,s;
    XMStoreFloat4(&p,align(b,a));XMStoreFloat4(&q,b);XMStoreFloat4(&r,end);XMStoreFloat4(&s,align(end,d));
    return XMQuaternionNormalize(XMVectorSet(Value(p.x,q.x,r.x,s.x),Value(p.y,q.y,r.y,s.y),
                                             Value(p.z,q.z,r.z,s.z),Value(p.w,q.w,r.w,s.w)));
  }
  XMFLOAT4 Rotation(const XMFLOAT4& a,const XMFLOAT4& b,const XMFLOAT4& c,const XMFLOAT4& d) const {
    XMFLOAT4 result;
    XMStoreFloat4(&result,Rotation(XMLoadFloat4(&a),XMLoadFloat4(&b),XMLoadFloat4(&c),XMLoadFloat4(&d)));
    return result;
  }
};
}
