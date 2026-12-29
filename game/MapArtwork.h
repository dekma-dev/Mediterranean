#pragma once
#include "game/WorldMap.h"
#include <cstdint>
#include <functional>
#include <vector>
class Renderer;
// An interrupted survey is discarded. No partial texture is published.
std::vector<std::uint8_t> BuildMapArtwork(const rpg::WorldMap& world,
  const std::function<bool()>& keepLoading={});
bool PrepareMapArtwork(Renderer& renderer,const rpg::WorldMap& world,
  const std::function<bool()>& keepLoading={});
bool PrepareWorldArtwork(Renderer& renderer,const rpg::WorldMap& world,
  const std::function<bool()>& keepLoading={});
