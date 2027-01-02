#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace geometry {
// Subdivision appends every edge midpoint after all original corners.
// Even one triangle can span the entire buffer. Number the detailed
// surface in first-use order inside each 16-bit window instead. Keep
// original triangle order, including the separate alpha tail.
struct SurfaceOrder {
  std::vector<std::uint32_t> sourceVertex;
  std::vector<std::uint32_t> indices;

  bool Build(const std::vector<std::uint32_t>& triangles,std::size_t vertices,
             std::vector<std::uint32_t>& control){
    sourceVertex.clear();indices.clear();
    if(vertices<=UINT16_MAX || vertices>INT32_MAX || triangles.empty() || triangles.size()%3)return false;
    // Remapping is optional. Limit extra boundary copies to 1% of the
    // vertices and at most a quarter of the potential index saving.
    const auto allowed=std::min(vertices/100,triangles.size()/96);
    std::vector<std::uint32_t> location(vertices,UINT32_MAX);
    sourceVertex.reserve(vertices+allowed);
    indices.reserve(triangles.size());
    std::size_t base=0,duplicates=0;
    for(std::size_t i=0;i<triangles.size();i+=3){
      if(sourceVertex.size()-base>UINT16_MAX-3)base=sourceVertex.size();
      for(unsigned k=0;k<3;++k){
        const auto old=triangles[i+k];
        if(old>=vertices)return false;
        auto& index=location[old];
        if(index==UINT32_MAX || index<base){
          if(index!=UINT32_MAX && ++duplicates>allowed)return false;
          index=unsigned(sourceVertex.size());
          sourceVertex.push_back(old);
        }
        indices.push_back(index);
      }
    }
    // Some control vertices (e.g. hair guides) do not appear in the
    // visible surface. Never lose them or the skin row paired with them.
    for(unsigned id=0;id<vertices;++id)if(location[id]==UINT32_MAX){
      location[id]=unsigned(sourceVertex.size());sourceVertex.push_back(id);
    }
    for(auto id:control)if(id>=vertices)return false;
    for(auto& id:control)id=location[id];
    return true;
  }
};
}
