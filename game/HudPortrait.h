#pragma once
#include "game/Appearance.h"
#include "game/Inventory.h"

namespace ui {
// Only the two unanimated unit-frame busts are reusable. Health, level,
// hostility and selection ornaments are painted outside this opaque patch.
struct PortraitIdentity {
  int school=0,friendly=-1,enemy=-1,costume=-1;
  rpg::Appearance appearance{};
  std::array<rpg::Item,rpg::Inventory::gearCount> gear{};
  bool Player() const { return friendly<0 && enemy<0; }
  bool operator==(const PortraitIdentity& other) const {
    return school==other.school && friendly==other.friendly && enemy==other.enemy &&
      costume==other.costume && appearance==other.appearance && gear==other.gear;
  }
};
}
