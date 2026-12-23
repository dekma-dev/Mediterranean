#pragma once
#include "game/Interface.h"

namespace ui::buildlayout {
// The book ends left of the aiming point. The action dock stays clear up to 120%.
inline constexpr Rect BookWindow{12,46,602,506},BookClose{576,53,27,27};
inline constexpr Rect BookTab{124,96,215,40},TreeTab{344,96,234,40},SetsTab{583,96,249,40};
inline constexpr Rect CompactTabs[]={{31,86,162,39},{196,86,166,39},{365,86,230,39}};
inline constexpr Rect Bind{348,440,230,38},Plan{429,589,204,34},Details{348,484,230,36};
inline constexpr Rect Filter(SpellFilter f) {
  return f==SpellFilter::All?Rect{35,141,49,31}:
         f==SpellFilter::Learned?Rect{86,141,98,31}:Rect{186,141,129,31};
}
inline constexpr Rect Spells{26,132,298,400},Information{329,132,267,400};
inline constexpr Rect Previous{39,495,42,28},Next{269,495,42,28};
inline constexpr Rect Related(int index) {return {348,319.f+39.f*index,230,36};}
inline constexpr int rows=8;
inline constexpr Rect Field(int branch) { return {124.f+238.f*branch,147,232,430}; }
inline constexpr Rect Spell(int card) {
  return {35,175.f+39.5f*(card%rows),280,39.5f};
}
inline constexpr Rect QuickBind(Rect row) {return {row.x+row.w-40,row.y+4,32,31};}
inline constexpr Rect Talent(int index) { return {142.f+238.f*(index%3),186.f+63.f*(index/3),204,55}; }
}
