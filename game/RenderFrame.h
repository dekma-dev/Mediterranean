#pragma once
#include "game/SceneSnapshot.h"
#include "game/Interface.h"
#include "game/CombatEffects.h"
#include "game/SustainedEffects.h"
#include "game/WorldView.h"
#include "game/EnemyDefeat.h"
#include "game/CastEffects.h"
#include "game/Localization.h"
class Game;

namespace presentation {
// One independently retained display frame. All dynamic values are owned;
// immutable map data is shared by HudSnapshot. No Game/Simulation/controller
// pointer, callback, GPU resource, or borrowed vector survives publication.
class RenderFrame {
public:
  struct ActorVisual {
    rpg::EntityId id=0;
    float facing=0,attack=0,gait=0,phase=0,travel=0;
    double clock=0;
    authored::Gesture gesture;
    EnemyDefeat defeat;
  };
  struct Camera { DirectX::XMFLOAT3 eye{},target{};float yaw=0; };
  bool Ready() const {return ready_;}
  std::uint64_t Sequence() const {return sequence_;}
  const SceneSnapshot& Scene() const {return scene_;}
  const ui::HudSnapshot& Hud() const {return hud_;}
  const Camera& View() const {return camera_;}
  const PreparedCharacter& Player() const {return player_;}
  const std::vector<ActorVisual>& Actors() const {return actors_;}
  std::size_t ActorCapacity() const {return actors_.capacity();}
  // Consumer-owned result contains only hit geometry and display reconciliation.
  // It cannot restore captured input state into the publisher.
  // Static scene resources are supplied by the render consumer, not captured.
  // A HUD-free review may use a second camera on this same snapshot.
  bool Draw(Renderer&,WorldView& resources,ui::HudLayout& result,const Camera* review=nullptr) const;
private:
  friend class ::Game;
  bool ready_=false,drawInterface_=false,debug_=false,preparing_=false;
  std::uint64_t sequence_=0;
  std::uint64_t source_=0,revision_=0;
  double atmosphereTime_=0;
  float time_=0,facing_=0;
  Camera camera_;
  localization::Language language_=localization::Language::Russian;
  SceneSnapshot scene_;
  ui::HudSnapshot hud_;
  ui::Interface interface_;
  PreparedCharacter player_,trainer_;
  std::vector<ActorVisual> actors_;
  CombatEffects effects_;
  SustainedEffects sustained_;
  WorldPresentation world_;
  facial::Pose merchant_,keeper_;
  std::array<TrainingPropPose,3> training_{};
  castfx::Attachments sockets_;
  std::array<std::optional<castfx::Attachments>,WarningBatch::capacity> warnings_{};
};
}
