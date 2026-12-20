#pragma once
#include "engine/AuthoredAssets.h"

namespace atlas {
// VI is fitted over the editable collection. Each piece shares its owner's
// palette, pose, colour/shadow LOD and lifetime, never a second actor.
enum class Cut : unsigned { Warrior,Scout,Mage,Priest,Count };
enum class Piece : unsigned { Tunic,Yoke,Count };
enum class Frontier : unsigned {
  Raider,Captain,Reaver,Hunter,Breaker,Overlord,Warden,Regent,Wolf,Leader,Boar,Matriarch,Count
};
inline constexpr unsigned heroes=2*unsigned(Cut::Count),pieces=heroes*unsigned(Piece::Count);
inline constexpr unsigned models=pieces+unsigned(Frontier::Count)+1,lods=2;
inline constexpr unsigned first=authored::totalMeshes,firstEnemy=first+pieces*lods,end=first+models*lods;
inline constexpr unsigned helmet=end-lods;
constexpr bool IsMesh(unsigned id) {return id>=first && id<end;}
constexpr bool Skinned(unsigned id) {return id>=first && id<helmet;}
constexpr unsigned Reduced(unsigned id) {return id-(id-first)%lods+1;}
constexpr unsigned Slot(Cut cut,bool female,Piece piece) {
  return first+((unsigned(cut)+(female?unsigned(Cut::Count):0))*unsigned(Piece::Count)+unsigned(piece))*lods;
}
constexpr unsigned Slot(Frontier model) {return firstEnemy+unsigned(model)*lods;}
constexpr authored::Asset Base(Frontier model) {
  using A=authored::Asset;
  switch(model) {
    case Frontier::Raider:return A::Skeleton;
    case Frontier::Hunter:return A::Revenant;
    case Frontier::Wolf:case Frontier::Leader:return A::Wolf;
    case Frontier::Boar:case Frontier::Matriarch:return A::Boar;
    case Frontier::Count:return A::Count;
    default:return A::Orc;
  }
}
using Library=std::array<visual::BodyGeometry,models*lods>;
Library Decode(std::string_view bytes);
std::string_view EmbeddedBytes();
}
