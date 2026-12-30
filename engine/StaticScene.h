#pragma once
#include "engine/Geometry.h"
#include "engine/AtlasArt.h"
#include <array>
#include <memory>

class Renderer;
namespace visual {
// CPU records only. Camera visibility and shadow passes are evaluated afresh
// when submitted; these records own no device, viewport or frame resources.
struct SceneInstance { DirectX::XMFLOAT4X4 world,normal; DirectX::XMFLOAT4 color,surface; };
struct SceneItem {
  SceneInstance instance;
  DirectX::XMFLOAT3 center;
  float radius;
  // Reuse the visibility word: character ownership is CPU-only and must not
  // enlarge cached scenery or the GPU instance layout. 255 means independent.
  // reserved bits: 1 = authored fixed LOD, 2 = immutable unskinned shadow caster,
  // remaining bits = one-based Frontier costume on a dynamic actor.
  std::uint8_t visibility=0,body=255,maxDetail=2,reserved=0;
};
static_assert(sizeof(SceneItem)==180,"Keep the immutable scenery record budget unchanged.");
class StaticScene {
public:
  void Invalidate() { batches_.reset(); }
  std::size_t Instances() const {
    std::size_t count=0;
    if(batches_)for (const auto& batch : *batches_) count+=batch.size();
    return count;
  }
  std::size_t Bytes() const {
    std::size_t bytes=0;
    if(batches_)for (const auto& batch : *batches_) bytes+=batch.capacity()*sizeof(SceneItem);
    return bytes;
  }
private:
  friend class ::Renderer;
  // Each recording is published once. A queued frame can finish with its
  // original records even if the owner is reset or destroyed before flush.
  using Batches=std::array<std::vector<SceneItem>,atlas::end>;
  std::shared_ptr<const Batches> batches_;
};
}
