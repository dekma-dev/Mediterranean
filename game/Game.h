#pragma once
#include "engine/Input.h"
#include <optional>
#include "game/Simulation.h"
#include "game/CommandExecution.h"
#include "game/Interface.h"
#include "game/Motion.h"
#include "game/Animation.h"
#include "game/CombatEffects.h"
#include "game/SustainedEffects.h"
#include "game/FootPlacement.h"
#include "game/WorldView.h"
#include "game/CharacterSelection.h"
#include "game/ActorPresentation.h"
#include "game/SceneSnapshot.h"
#include "game/CommandSchedule.h"
class Renderer;
namespace trainer {struct PracticeSession;}
namespace presentation {class RenderFrame;}
namespace ui {class SelectionFrame;struct SelectionLayout;}

class Game {
public:
  Game();
  ~Game();
  Game(const Game&)=delete;
  Game& operator=(const Game&)=delete;
  // Capture on the update owner after a complete step; drawing needs no Game.
  bool CaptureRenderFrame(presentation::RenderFrame&,bool showInterface=true) const;
  bool CaptureSelectionFrame(ui::SelectionFrame&) const;
  void SetRenderViewport(int width,int height);
  bool ApplyRenderLayout(const ui::HudLayout&);
  struct RenderPublicationStats {
    std::uint64_t frames=0,actorGrowths=0;
    double lastMicroseconds=0,peakMicroseconds=0;
  };
  const RenderPublicationStats& RenderStats() const {return renderStats_;}
  void Initialize();
  void ChooseCharacter(const std::filesystem::path& save);
  bool ChoosingCharacter() const { return choosingCharacter_; }
  bool ShowingMetrics() const { return debugOverlay_; }
  const ui::CharacterSelection& Selection() const { return selection_; }
  void Update(double deltaSeconds, const Input& input, float wheel);
  void Render(Renderer& renderer,bool showInterface = true);
  void SetCameraOrbit(float yaw,float pitch,float distance);
  bool SwitchGateDrill(bool retry=false,int tier=0,rpg::IronBell::Lesson lesson=rpg::IronBell::Lesson::None);
  bool RestoreSnapshot(const std::string& snapshot);
  std::wstring WindowTitle() const;
  bool TakeFullscreenRequest() { const bool value=fullscreenRequest_; fullscreenRequest_=false; return value; }
  bool QuitRequested() const { return quitRequested_; }
  bool WantsMouseLook() const { return orbitButtons_!=0; }
  unsigned MouseLookButtons() const { return orbitButtons_; }
  void SetFullscreenState(bool enabled) { InvalidateRenderLayout();interface_.fullscreen=enabled; }
  void OpenPanel(ui::Panel panel) { InvalidateRenderLayout();interface_.SetOnly(panel); }
  void ShowPanel(ui::Panel panel) { InvalidateRenderLayout();interface_.Show(panel); }
  void CancelUiGesture() {
    InvalidateRenderLayout();
    selection_.SuspendPreview();
    interface_.CancelDrag(); interface_.CancelBuildConfirmation(); interface_.InvalidateHitRegions(); CancelOrbit();
  }
  void SuspendInput() { SuspendTrialPractice();execution_.InvalidateTrace(); soundDelivery_.Reset();soundEvents_.Reset();CancelUiGesture(); creatureSteps_.Reset(); simulation_.StopMovement(true); effects_.CancelDash(); playerAnimation_.CancelDash();
    shieldTransferTime_=0;
    effects_.CancelTrail(0); playerAnimation_.pose.attackSeconds=-1; playerPose_.attack=playerPose_.attackVelocity=0;
    playerAnimation_.authoredWeapon={};playerAnimation_.pose.authoredStrikeWeight=0;
    simulation_.CloseQuestDialogue(); if (interface_.panel==ui::Panel::Quest) interface_.Close(ui::Panel::Quest);
    scene_.Capture(simulation_,scene_.Sequence());hud_.Capture(simulation_,scene_.Sequence());interface_.AdvanceHud(0,hud_); }
  rpg::StepReceipt ExecuteCommand(const rpg::Command& command,float seconds=.01f);
  struct FrameResult {
    bool tradeRequested=false,boundary=false;
    unsigned steps=0,events=0,droppedEvents=0;
    std::uint64_t eventKinds=0;
    std::array<float,64> firstEventOffsets{};
    std::string notice;
    bool Has(rpg::CombatVisualKind kind) const {
      const auto index=static_cast<unsigned>(kind);return index<64 && (eventKinds&(std::uint64_t(1)<<index))!=0;
    }
    float FirstOffset(rpg::CombatVisualKind kind) const {return Has(kind)?firstEventOffsets[static_cast<unsigned>(kind)]:-1.f;}
  };
  FrameResult ExecuteFrame(const rpg::Command& command,float seconds);
  const rpg::CommandSchedule::Statistics& ScheduleStats() const {return schedule_.Stats();}
  sound::Events TakeSoundEvents(){return soundDelivery_.Take();}
  const sound::Frame& TakeAudioFrame(float seconds);
  const sound::DeliveryQueue::Statistics& SoundDeliveryStats()const{return soundDelivery_.Stats();}
  const rpg::ExecutionStats& StepStats()const{return execution_.Stats();}
  void BeginCommandTrace(std::size_t capacity=90){execution_.BeginTrace(simulation_,capacity);}
  rpg::ReplayResult VerifyCommandTrace()const{return execution_.VerifyTrace();}
  std::string StepDiagnostics()const;
  const presentation::SceneSnapshot& Scene() const {return scene_;}
  const ui::HudSnapshot& Hud()const{return hud_;}
  const ui::Interface& HudInterface()const{return interface_;}
  const rpg::Simulation& State() const { return simulation_; }
  const motion::Actor& PlayerPose() const { return playerPose_; }
  const motion::Actor& EnemyPose(std::size_t index) const { return enemyActors_.at(index).motion; }
  const animation::Sample& PlayerAnimation() const { return playerAnimation_.pose; }
  const animation::Sample& EnemyAnimation(std::size_t index) const { return enemyActors_.at(index).animation.pose; }
  const animation::Sample& DummyAnimation(std::size_t index) const { return dummyAnimations_.at(index).pose; }
  float CameraRange() const { return cameraBoom_.distance; }
  float CameraYaw() const { return cameraYaw_; }
  float CameraPitch() const { return cameraPitch_; }
  float CameraHeight() const { return cameraHeight_; }
  const CombatEffects& Effects() const { return effects_; }
  const SustainedEffects& Sustained() const { return sustained_; }
  const presentation::CreatureContacts& CreatureSteps() const { return creatureSteps_; }
  std::size_t StaticSceneInstances() const { return worldView_.StaticInstances(); }
  void PreloadWorld(Renderer& renderer) {worldView_.PrepareScenery(renderer,State().Map());}
  std::size_t StaticSceneBytes() const { return worldView_.StaticBytes(); }
  unsigned AudioGeneration() const { return audioGeneration_; }
  float MusicVolume() const { return interface_.musicVolume/100.f; }
  float EffectsVolume() const { return interface_.effectsVolume/100.f; }
  void SetAudioAvailable(bool value) { InvalidateRenderLayout();interface_.audioAvailable=value; }
private:
  void ResetTrialView(bool inside);
  bool CompareTrial(bool swap);
  const std::uint64_t renderSource_;
  std::uint64_t renderRevision_=0,appliedRenderLayout_=0;
  int renderWidth_=0,renderHeight_=0;
  void InvalidateRenderLayout(){++renderRevision_;}
  std::filesystem::path saveFile_,rosterFile_;
  std::optional<std::string> savedSnapshot_,savedHotbars_;
  void LoadHotbarSettings();
  bool SaveHotbarSettings();
  ui::CharacterSelection selection_;
  bool choosingCharacter_=false,inputBarrier_=false;
  rpg::Simulation simulation_;
  rpg::CommandExecution execution_;
  rpg::CommandSchedule schedule_;
  presentation::SceneSnapshot scene_;
  ui::HudSnapshot hud_;
  sound::Events soundEvents_;
  sound::DeliveryQueue soundDelivery_;
  sound::Frame audioFrame_;
  std::optional<rpg::Vec2> PresentStep(const rpg::StepReceipt& step);
  void Notify(const std::string& message){execution_.InvalidateTrace();simulation_.Notify(message);}
  WorldView worldView_;
  std::unique_ptr<presentation::RenderFrame> renderFrame_;
  ui::HudLayout renderLayout_;
  std::unique_ptr<ui::SelectionFrame> selectionFrame_;
  std::unique_ptr<ui::SelectionLayout> selectionLayout_;
  mutable RenderPublicationStats renderStats_;
  unsigned audioGeneration_=0;
  std::array<float,3> gateCamera_{};
  std::unique_ptr<ui::TrialTape> trialTape_;
  std::unique_ptr<trainer::PracticeSession> practice_;
  void SuspendTrialPractice();
  void RequestTrialPractice();
  void RestoreTrialResult();
  void PrepareTrialAttempt();
  bool UpdateTrialPractice(const Input&);
  void BeginTrialRecording();
  bool OpenTrialReview();
  void UpdateTrialReview(const Input&,float dt);
  float yaw_ = 0, pitch_ = .45f, distance_ = 10, time_ = 0;
  double atmosphereTime_=0;
  motion::Actor playerPose_;
  std::vector<presentation::Actor> enemyActors_;
  animation::State playerAnimation_;
  float shieldTransferTime_=0;
  animation::HairMotion hairMotion_;
  std::array<animation::State,3> dummyAnimations_{};
  facial::State playerFace_,keeperFace_,merchantFace_;
  animation::FootPlacement playerFeet_;
  CombatEffects effects_;
  SustainedEffects sustained_;
  presentation::CreatureContacts creatureSteps_;
  motion::CameraBoom cameraBoom_;
  float cameraYaw_=0,cameraPitch_=.45f,cameraHeight_=1.4f;
  bool debugOverlay_ = false;
  bool hudVisible_ = true;
  unsigned orbitButtons_=0;
  bool freeLook_=false,leftOrbitDragged_=false;
  float movementYaw_=0,leftOrbitTravel_=0;
  rpg::EntityId pendingWorldTarget_=0;
  ui::Interface interface_;
  bool fullscreenRequest_ = false,quitRequested_ = false;
  bool SaveProgress();
  void LoadProgress();
  void ResetMotion();
  void UpdateFaces(float dt);
  void UpdateCamera(float dt,bool immediate=false);
  void CancelOrbit() { orbitButtons_=0;pendingWorldTarget_=0;leftOrbitTravel_=0;leftOrbitDragged_=false; yaw_=cameraYaw_; pitch_=cameraPitch_; }
};
