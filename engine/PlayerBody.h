#pragma once
#include "engine/Skinning.h"
#include <string_view>

namespace playerbody {
using Library=std::array<visual::BodyGeometry,visual::bodyLodCount>;
Library Decode(std::string_view bytes);
Library Load(visual::BodyModel model);
std::string_view EmbeddedBytes(visual::BodyModel model=visual::BodyModel::Male);
const Library& Collection(visual::BodyModel model=visual::BodyModel::Male);
}
