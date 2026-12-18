#pragma once
#include "engine/Geometry.h"
#include <string_view>

// Packed read-only export. Geometry is decoded on demand, not retained twice.
namespace creator {
struct Archive {
  struct Mesh {unsigned vertices=0,indices=0;std::size_t offset=0;};
  std::string_view bytes,deltas;
  unsigned rows=0;
  std::array<Mesh,56> meshes{};
};
Archive Decode(std::string_view);
const Archive& Embedded();
visual::Geometry Geometry(unsigned index);
visual::Mesh Hair(bool female,unsigned style);
}
