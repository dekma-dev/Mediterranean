#pragma once
#include "engine/AtlasArt.h"
#include "game/SceneSnapshot.h"

namespace presentation {
// Resolve from the published snapshot for both the world and the HUD, even
// during the interval between death and looting.
constexpr atlas::Frontier FrontierLook(const ActorFrame& actor) {
  using K=rpg::EnemyKind;
  using F=atlas::Frontier;
  switch(actor.kind) {
    case K::Wolf:return actor.Elite()?F::Leader:F::Wolf;
    case K::Boar:return actor.Elite()?F::Matriarch:F::Boar;
    case K::Raider:return F::Raider;
    case K::Wraith:return F::Hunter;
    case K::Reaver:return F::Reaver;
    case K::Captain:
      if(actor.rank==0)return F::Captain;
      return actor.rank<=3?F::Breaker:actor.rank<=6?F::Warden:actor.rank<=10?F::Overlord:F::Regent;
    default:return F::Count;
  }
}
}
