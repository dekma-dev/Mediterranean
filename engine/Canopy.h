#pragma once
#include "engine/Geometry.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace visual {
// Close oak leaves are double-sided eight-triangle fans. Each spray of
// needles is a shallow four-point shell or a triangular spray at medium
// detail. Map both windings identically at upload time. Negative red marks
// UV data. Distant canopy hulls keep their original dye.
inline unsigned MapCanopy(Geometry& mesh,bool pine) {
  using namespace DirectX;
  const unsigned count=pine?4:9,span=pine?24:48;
  std::array<unsigned,48> indices{},point{};
  std::array<XMFLOAT3,9> corners{};
  unsigned used=0,mapped=0;
  for(auto index:mesh.indices) {
    const auto& v=mesh.vertices[index];
    if(v.color.w!=float(Material::Leaves))continue;
    indices[used++]=index;
    if(used!=span && !(pine && used==12))continue;
    unsigned unique=0;
    for(unsigned j=0;j<used;++j) {
      const auto& p=mesh.vertices[indices[j]].position;
      unsigned k=0;
      while(k<unique && !XMVector3Equal(XMLoadFloat3(&p),XMLoadFloat3(&corners[k])))++k;
      if(k==unique) {
        if(unique==count){++unique;break;}
        corners[unique++]=p;
      }
      point[j]=k;
    }
    // The middle mesh interleaves shells and double-sided triangular cards.
    // The first two faces already distinguish three from four unique points.
    if(pine && used==12 && unique==4)continue;
    const unsigned batch=used;
    used=0;
    const bool triangle=pine && batch==12 && unique==3;
    if(unique!=count && !triangle)continue;
    const auto pos=[&](unsigned k){return XMLoadFloat3(&corners[k]);};
    std::array<XMFLOAT2,9> uv{};
    unsigned a=0,b=0;
    float best=pine?1e6f:0.f;
    for(unsigned j=1;j<unique;++j)for(unsigned k=0;k<j;++k) {
      const auto distance=XMVectorGetX(XMVector3LengthSq(pos(j)-pos(k)));
      if(pine?distance<best:distance>best){best=distance;a=j;b=k;}
    }
    if(best<1e-10f)continue;
    if(triangle) {
      a=0;
      for(unsigned j=1;j<3;++j)if(corners[j].y>corners[a].y)a=j;
      uv[a]={.5f,.025f};uv[(a+1)%3]={.012f,.98f};uv[(a+2)%3]={.988f,.98f};
    } else if(pine) {
      // Closest pair forms the stem. The two long faces must agree on
      // coverage even where the branch is almost edge-on to the camera.
      uv[a]={.47f,.025f};uv[b]={.53f,.025f};
      bool left=true;
      for(unsigned k=0;k<4;++k)if(k!=a && k!=b){uv[k]={left?.012f:.988f,.98f};left=false;}
    } else {
      const auto center=(pos(a)+pos(b))*.5f;
      const auto axis=XMVector3Normalize(pos(a)-pos(b));
      XMVECTOR across=XMVectorZero();
      float width=0;
      for(unsigned k=0;k<count;++k) {
        const auto d=pos(k)-center,side=d-axis*XMVector3Dot(d,axis);
        float w=XMVectorGetX(XMVector3LengthSq(side));
        if(w>width){width=w;across=side;}
      }
      if(width<1e-10f)continue;
      across*=.48f/width;
      for(unsigned k=0;k<count;++k) {
        const auto d=pos(k)-center;
        uv[k]={.5f+XMVectorGetX(XMVector3Dot(d,across)),.5f+.96f*XMVectorGetX(XMVector3Dot(d,axis))/std::sqrt(best)};
      }
    }
    const auto& anchor=corners[a];
    const float id=anchor.x*92.37f+anchor.y*63.43f+anchor.z*83.71f;
    float dye=mesh.vertices[indices[0]].color.y;
    const float tone=.66f*(id-std::floor(id))+.34f*(dye>(pine?.41f:.38f)?1.f:0.f);
    for(unsigned j=0;j<batch;++j) {
      const auto tc=uv[point[j]];
      mesh.vertices[indices[j]].color={-tc.x,tc.y,tone,float(Material::Leaves)};
    }
    ++mapped;
  }
  return mapped;
}

// The dedicated bark maps supersede the old neutral material slot. Use its
// 128-square mip chain for the two tree species without allocating another
// resource. R = spray coverage, G = leaf veins, B = needles, A = cuticle.
inline std::vector<std::uint8_t> CanopyLayer(unsigned size) {
  std::vector<std::uint8_t> pixels(std::size_t(size)*size*4);
  auto sat=[](float v){return std::clamp(v,0.f,1.f);};
  auto byte=[&](float v){return std::uint8_t(sat(v)*255+.5f);};
  for(unsigned y=0;y<size;++y)for(unsigned x=0;x<size;++x) {
    const float u=(x+.5f)/size,v=(y+.5f)/size;
    const float side=u<.5f?0.f:1.f;
    const float s=std::abs(u-.5f)*2;
    const float noise=std::sin(x*37.1f+y*97.7f)*137.138f;
    const float speck=noise-std::floor(noise);
    // Irregular ribs arch from the midrib towards the margin.
    const float rib=std::abs(u-.5f+.012f*std::sin(v*6.28f));
    float line=v*5.8f-s*(1.13f+.28f*v)+.18f*std::sin(v*6.f+side)+.26f*side+.018f*speck;
    const float veins=sat(1-18*std::abs(line-std::round(line)))*(1-s);
    const float mid=sat(1-rib*72);
    const float net=std::abs(std::sin(51*s+.76f*std::cos(28*v)+line*2.6f));
    float leaf=.59f+.105f*v+.177f*mid+.144f*veins+.027f*std::sin(6.283f*line)+.095f*speck;
    leaf+=.045f*side-.105f*sat(4*s-3)+.03f*sat((net-.84f)*6);
    // The existing elliptical outline supplies the outer hull. Vary the
    // depth and spacing of the sinuses between each pair of oak lobes.
    float lobe=std::cos(6.283f*(line+.29f)+.48f*std::sin(19*v+2*side));
    float outline=std::sqrt(sat(1-4*(v-.5f)*(v-.5f)))*(.79f+.119f*lobe+.104f*v);
    leaf*=sat((outline+.023f*speck-s)*31);
    // Fan short shoots along a crooked central stem, then divide each shoot
    // into tapering needles. Gaps integrate into coverage at the next mips.
    float d=std::abs(u-.5f+.015f*std::sin(v*8))*2;
    float f=v*24-d*4.8f+.32f*side+.52f*std::sin(v*15+side*4)-.81f*d*d+.151f*std::sin(68*v+side*9+8*d);
    float n=std::floor(f+.5f),offset=std::abs(f-n);
    float reach=.81f+.19f*std::sin(n*14.69f+side*23)+.13f*std::cos(n*4.1f);
    const float gaps=.5f+.5f*std::cos(37*v+2.26f*side-8.5f*d+1.2f*std::sin(21*v));
    // Broad groups of shoots remain visible after the needles enter a mip.
    float twig=sat((reach*v+.1f-d-.24f*v*gaps*gaps)*18);
    float tips=sat((.52f-.28f*d-offset)*5);
    float blade=sat((.55f+.44f*std::cos((f-.56f*d)*12.566f)+.28f*speck));
    float coverage=std::max(sat((.113f-.071f*v-d)*26),twig*tips*(.58f+.42f*blade));
    coverage*=sat((1.01f-v+.028f*std::sin(21*u))*19);
    float pigment=.47f+.27f*blade+.12f*d+.105f*v+.084f*std::cos(9*n)+.07f*speck-.19f*gaps;
    const auto i=(std::size_t(y)*size+x)*4;
    pixels[i]=byte(coverage);pixels[i+1]=byte(leaf);pixels[i+2]=byte(pigment);
    pixels[i+3]=byte(.66f+.14f*speck+.085f*mid+.09f*veins);
  }
  return pixels;
}
}
