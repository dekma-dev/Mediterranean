#pragma once
#include "engine/Skinning.h"
#include <algorithm>
#include <numeric>
#include <utility>
#include <vector>

namespace visual {
// The skirt has individual riveted rings below the braid. Skin each
// connected ring from one attachment. Across the centre vent a single
// triangle used to interpolate between two legs moving in opposite
// directions. Work on the upload copy only, before creating the buffers.
inline void FitMailLinks(const Geometry& mesh,Vertex* vertices,SkinInfluence* skin) {
  const auto mail=[&](unsigned i){return vertices[i].color.w==float(Material::RivetedMail);};
  std::vector<unsigned> parent(mesh.vertices.size());
  std::iota(parent.begin(),parent.end(),0u);
  const auto root=[&](unsigned i) {
    while(i!=parent[i]) {
      parent[i]=parent[parent[i]];
      i=parent[i];
    }
    return i;
  };
  for(std::size_t k=0;k<mesh.indices.size();k+=3) {
    const unsigned a=mesh.indices[k],b=mesh.indices[k+1],c=mesh.indices[k+2];
    if(mail(a)&&mail(b)&&mail(c)) {
      const auto first=root(a);
      parent[root(b)]=first;
      parent[root(c)]=first;
    }
  }
  std::vector<std::pair<unsigned,unsigned>> links;
  for(unsigned i=0;i<parent.size();++i)if(mail(i))links.emplace_back(root(i),i);
  std::sort(links.begin(),links.end());
  for(auto first=links.begin();first!=links.end();) {
    auto last=first;
    float lo=vertices[first->second].position.x,hi=lo;
    while(last!=links.end() && last->first==first->first) {
      const float x=vertices[last->second].position.x;
      lo=std::min(lo,x);hi=std::max(hi,x);++last;
    }
    // Leave continuous mail panels and long strips alone. The six rings
    // at the vent were stretched across the slit in the bind mesh. Retain
    // their heights and restore the width of the adjacent oval links.
    if(last-first>=3 && last-first<=96 && hi-lo<.05f) {
      const float middle=.5f*(lo+hi);
      const float scale=.014f/std::max(.014f,hi-lo);
      const auto offset=[&](auto v){return std::abs(vertices[v.second].position.x-middle);};
      const auto pin=std::min_element(first,last,[&](auto a,auto b){return offset(a)<offset(b);});
      const auto anchor=skin[pin->second];
      for(auto it=first;it!=last;++it) {
        const auto i=it->second;
        skin[i]=anchor;
        if(scale<1) {
          auto& v=vertices[i];
          v.position.x=middle+(v.position.x-middle)*scale;
          v.normal.x/=scale;
          DirectX::XMStoreFloat3(&v.normal,DirectX::XMVector3Normalize(DirectX::XMLoadFloat3(&v.normal)));
        }
      }
    }
    first=last;
  }
}
}
