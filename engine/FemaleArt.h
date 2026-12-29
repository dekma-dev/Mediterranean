#pragma once
#include "engine/Skinning.h"
#include <array>
#include <string_view>

namespace femaleart {
inline constexpr unsigned garmentCount=12;
inline constexpr std::array<unsigned,garmentCount> parts{0,1,7,8,14,15,21,22,23,24,25,26};
using Library=std::array<std::array<visual::BodyGeometry,2>,garmentCount>;
Library Decode(std::string_view bytes);
Library Load();
std::string_view EmbeddedBytes();
const Library& Collection();
visual::Mesh GarmentMesh(visual::Mesh original);
const visual::BodyGeometry& Garment(visual::Mesh mesh);
}
