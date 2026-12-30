#pragma once
#include <cstddef>

namespace visual {
// Keep imported 2K materials and authored 1K roof/fur and settlement fields at native size.
// Array layers: 2K = stone/wood/plaster/bark; 1K = roof/fur/Dawnwatch/coat/head/flank.
// Wildlife uses both slots for colour (wolf, boar). Relief comes from the
// same fibres in the pixel shader, so it needs no separate normal maps.
constexpr unsigned SurfaceSize(unsigned group){return group==0?2048:1024;}
constexpr unsigned SurfaceLayers(unsigned group){return group==0?4:6;}
constexpr unsigned SurfaceSource(unsigned group,unsigned layer){return group==0?(layer<3?layer:4):(layer==0?3:layer+4);}
constexpr bool ScaleSurface(unsigned group,unsigned layer){return group==1 && layer>=3;}
constexpr std::size_t SurfaceStorageBytes(){
  std::size_t bytes=0;
  for(unsigned group=0;group<2;++group)for(unsigned n=SurfaceSize(group);n;n/=2)
    bytes+=std::size_t(n)*n*4*SurfaceLayers(group)*2;
  return bytes;
}
}
