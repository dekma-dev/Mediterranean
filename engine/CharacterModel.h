#pragma once

namespace visual {
// Presentation only: character selection/save data choose this explicitly.
// The existing male remains the default for every current caller.
enum class BodyModel { Male, Female };
inline constexpr float ModelScale(BodyModel model) { return model==BodyModel::Female?.88f:1.f; }
inline constexpr float ShoulderInset(BodyModel model) { return model==BodyModel::Female?.035f:0.f; }
}
