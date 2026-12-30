#pragma once
#include "engine/Skinning.h"
#include <algorithm>

namespace visual {
// Interpolate two normalized palette entries in joint space.
inline SkinInfluence MixSkin(const SkinInfluence& a,const SkinInfluence& b,float wB) {
  const float wA=1-wB;
  const auto& x=a.weights;const auto& y=b.weights;
  if(a.bones==b.bones)
    return {a.bones,{x.x*wA+y.x*wB,x.y*wA+y.y*wB,x.z*wA+y.z*wB,x.w*wA+y.w*wB}};
  // Different rigid pieces can have the same palette in opposite order.
  // Combine by joint, then keep and normalise the four largest weights.
  const float input[]={x.x,x.y,x.z,x.w,y.x,y.y,y.z,y.w};
  unsigned joints[8]{},used=0;float sum[8]{};
  for(unsigned i=0;i<8;++i)if(input[i]>0) {
    const unsigned bone=i<4?a.bones[i]:b.bones[i-4];
    unsigned j=0;while(j<used && joints[j]!=bone)++j;
    if(j==used)joints[used++]=bone;
    sum[j]+=input[i]*(i<4?wA:wB);
  }
  SkinInfluence out{};float w[4]{},total=0;
  for(unsigned i=0;i<4;++i) {
    const auto j=std::max_element(sum,sum+8)-sum;
    out.bones[i]=joints[j];total+=w[i]=sum[j];sum[j]=0;
  }
  out.weights={w[0]/total,w[1]/total,w[2]/total,w[3]/total};
  return out;
}
}
