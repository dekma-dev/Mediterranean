#pragma once
#include <array>
#include <chrono>
#include <cstdint>

namespace diagnostics {
// Wall time spent preparing the published world. CPU times can be coarsely
// quantized. Faults include soft faults and are process-wide.
struct SceneCost {
  enum Stage { Publication, Scenery, Encounters, Actors, Hud, Count };
  std::array<double,Count> ms{};
  double threadMs=-1;
  std::int64_t faults=-1, readBytes=-1;
};

// The engine owns the trace for a single draw. Captures and rendering tests
// that draw on other threads must never charge time to a profiled game.
class SceneTrace {
  using Clock=std::chrono::steady_clock;
  inline static thread_local SceneTrace* active_=nullptr;
  Clock::time_point last_{};
  SceneCost::Stage stage_=SceneCost::Publication;
  SceneTrace* previous_=nullptr;
  SceneCost& cost_;
public:
  explicit SceneTrace(SceneCost& cost):previous_(active_),cost_(cost) {
    last_=Clock::now();
    active_=this;
  }
  SceneTrace(const SceneTrace&)=delete;
  SceneTrace& operator=(const SceneTrace&)=delete;
  static void Begin(SceneCost::Stage stage) {
    if(!active_)return;
    const auto now=Clock::now();
    active_->cost_.ms[active_->stage_]+=std::chrono::duration<double,std::milli>(now-active_->last_).count();
    active_->last_=now;
    active_->stage_=stage;
  }
  ~SceneTrace() {
    Begin(SceneCost::Publication);
    active_=previous_;
  }
};
}
