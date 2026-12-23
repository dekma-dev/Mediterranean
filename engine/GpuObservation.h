#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

// Frame start to each boundary, then the tail after the sky. The overlay
// also includes world effects, portraits and any HUD flush.
enum class GpuBoundary : unsigned { Setup,FarShadow,NearShadow,Opaque,Sky,Count };
inline constexpr unsigned gpuBoundaries=unsigned(GpuBoundary::Count);
struct GpuObservation {
  std::uint64_t frame=0;
  double milliseconds=0;
  std::array<double,gpuBoundaries+1> passes{};
  bool detailed=false;
  // A partial or disjoint sequence must never look like zero-cost rendering.
  bool Split(std::uint64_t start,std::uint64_t end,std::uint64_t frequency,
             const std::array<std::uint64_t,gpuBoundaries>& marks) {
    detailed=false;
    if(!frequency || start>end)return false;
    auto previous=start;
    for(unsigned i=0;i<passes.size();++i) {
      const auto tick=i<marks.size()?marks[i]:end;
      if(tick<previous || tick>end)return false;
      passes[i]=1000.*double(tick-previous)/double(frequency);
      previous=tick;
    }
    detailed=true;
    return true;
  }
};
// A query ring can complete several frames at once. Filter by the originating
// frame, never by when the CPU happened to poll the result.
inline void AppendGpuObservations(std::vector<double>& destination,
    const std::array<GpuObservation,4>& ready,std::size_t count,std::uint64_t firstFrame) {
  for(std::size_t i=0;i<count && i<ready.size();++i)
    if(ready[i].frame>=firstFrame) destination.push_back(ready[i].milliseconds);
}
