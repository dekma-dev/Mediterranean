#include "game/CastEffects.h"
#include "game/AttackWarning.h"
#include "game/Localization.h"
#include "game/Game.h"
#include "game/TrialPractice.h"
#include "game/RenderFrame.h"
#include "game/SelectionFrame.h"
#include "game/CourtView.h"
#include "game/ProfileStorage.h"

#include "engine/Renderer.h"
#include "game/WorldView.h"
#include "game/AuthoredActorMotion.h"
#include "game/HandPose.h"
#include "engine/Polearm.h"
#include "game/AuthoredLocomotion.h"
#include "game/CharacterView.h"
#include "game/HandPose.h"
#include "game/CharacterPose.h"
#include "game/ClassEffects.h"
#include "game/TerrainSurface.h"
#include "game/ExpeditionView.h"
#include "game/PopulationView.h"
#include "game/CombatText.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <atomic>

namespace {
float SmoothRange(float t) {
  t=std::clamp(t,0.f,1.f);
  return t*t*(3-2*t);
}
// The foreground below the character disappears behind the action bar when
// looking down at close range. Use the same pivot for terrain probes and
// drawing. The framing depends only on the chosen zoom and viewing angle.
rpg::Vec2 OrbitPivot(rpg::Vec2 player,float zoom,float pitch,float yaw) {
  const float nearView=SmoothRange(std::min(zoom-4.5f,9.f-zoom)*.5f);
  const float foreground=.64f*nearView*SmoothRange((pitch-.36f)/.31f);
  return {player.x-std::sin(yaw)*foreground,player.z-std::cos(yaw)*foreground};
}
// The target is captured in world space. Convert through the *displayed*
// facing, so the upper body can finish aiming while the feet complete a turn.
DirectX::XMFLOAT3 LocalAim(rpg::Vec2 from,float height,float yaw,visual::BodyModel model,
                          rpg::Vec2 target,float aboveGround) {
  const float dx=target.x-from.x,dz=target.z-from.z;
  const float c=std::cos(yaw),s=std::sin(yaw),scale=visual::ModelScale(model);
  return {(dx*c-dz*s)/scale,(rpg::WorldMap::Height(target)+aboveGround-height)/scale,
          (dx*s+dz*c)/scale};
}
// Guard and counter are separate simulation decisions. A different actor
// can receive the return. Selection and proximity never award a reaction.
struct ClashContacts {
  rpg::EntityId blocked=0,returned=0;
  float blockAge=1,returnAge=1;
  explicit ClashContacts(const rpg::StepEvents& events) {
    using K=rpg::CombatVisualKind;
    for(std::size_t i=0;i<events.count;++i) {
      const auto& e=events.values[i];
      if(e.school!=rpg::ClassId::Warrior)continue;
      if(e.kind==K::DisciplineReady && e.target) {blocked=e.target;blockAge=e.elapsed;}
      if(e.kind==K::Hit && e.primary && e.discipline) {returned=e.actor;returnAge=e.elapsed;}
    }
  }
};
void AdvanceGuard(animation::ClashMotion& pose,const presentation::PlayerFrame& player,
                  const ClashContacts& contact,float dt,bool cancel) {
  if(cancel || player.health<=0 || player.classId!=rpg::ClassId::Warrior ||
     player.dashing || !player.outfit.weapon) {pose={};return;}
  pose.blockAge=contact.blocked?std::clamp(contact.blockAge,0.f,dt):std::min(1.f,pose.blockAge+dt);
  const bool ready=player.guardWindow>0 && player.barrier>0 && (!player.attacking || player.shieldTransfer);
  pose.guard=motion::Ease(pose.guard,ready?1.f:0.f,ready?22.f:14.f,dt);
  if(pose.guard<.001f)pose.guard=0;
  const bool eligible=player.attacking && (player.attackAbility==0 || player.attackAbility==12);
  const bool continued=pose.counter>=0 && player.attackSeconds>=pose.counter;
  pose.counter=eligible && (continued || player.disciplineSeconds>0 ||
      (contact.returned && player.attackTarget==contact.returned))?player.attackSeconds:-1.f;
}
void AdvanceOpponent(animation::ClashMotion& pose,const presentation::ActorFrame& actor,
                     const presentation::PlayerFrame& player,const ClashContacts& contact,
                     const presentation::WarningBatch& warnings,float dt,bool active) {
  using K=rpg::EnemyKind;
  if(!active || player.classId!=rpg::ClassId::Warrior || actor.Beast() || actor.kind==K::Wraith ||
     actor.kind==K::Trainer || actor.state==rpg::EnemyState::Returning) {pose={};return;}
  pose.blockAge=contact.blocked==actor.id?std::clamp(contact.blockAge,0.f,dt):std::min(1.f,pose.blockAge+dt);
  pose.returnAge=contact.returned==actor.id?std::clamp(contact.returnAge,0.f,dt):std::min(1.f,pose.returnAge+dt);
  // Never steer an axe into a guard from outside the real damage cone.
  // A fading approach can finish its animation but cannot grant contact.
  const float dx=actor.position.x-player.position.x,dz=actor.position.z-player.position.z;
  const bool preparing=actor.windup>0 && actor.stunned<=0 && actor.WindupDuration()>0 &&
    player.guardWindow>0 && player.barrier>0 && !actor.Boss() &&
    std::sin(player.facing)*dx+std::cos(player.facing)*dz>=.25f*std::hypot(dx,dz) &&
    std::any_of(warnings.rows.begin(),warnings.rows.begin()+warnings.count,
      [&](const auto& row){return row.actor.id==actor.id && row.threatens;});
  if(preparing)pose.approach=animation::Unit(1-actor.windup/actor.WindupDuration());
  pose.approachWeight=motion::Ease(pose.approachWeight,preparing?1.f:0.f,24.f,dt);
  if(!preparing && pose.approachWeight<.001f)pose.approach=-1;
}
// Aim at the shield in the *same solved frame* that the player renders.
// Only an actual block holds contact through the first moments of rebound.
void MeetShield(authored::Gesture& gesture,const animation::ClashMotion& clash,
                const presentation::ActorFrame& enemy,float yaw,
                const presentation::PlayerFrame& player,float facing,const CharacterPose& hero) {
  if(!player.outfit.shield || enemy.Boss() || (clash.approach<0 && clash.blockAge>=.24f))return;
  using namespace DirectX;
  const auto local=SpellReleasePoint(hero,true);
  const float height=visual::ModelScale(player.outfit.model);
  const auto toEnemy=XMMatrixScaling(height,height,height)*XMMatrixRotationY(facing)*
    XMMatrixTranslation(player.position.x-enemy.position.x,player.worldHeight-rpg::WorldMap::Height(enemy.position),
                        player.position.z-enemy.position.z)*XMMatrixRotationY(-yaw);
  XMFLOAT3 spot;XMStoreFloat3(&spot,XMVector3TransformCoord(XMLoadFloat3(&local),toEnemy));
  if(spot.z<.22f || spot.z>2.25f || std::abs(spot.x)>1.4f)return;
  const float heading=std::sin(facing)*(enemy.position.x-player.position.x)+
                      std::cos(facing)*(enemy.position.z-player.position.z);
  if(heading<=0)return;
  const float approach=animation::SmoothStep((clash.approach-.56f)/.42f)*clash.approachWeight;
  const float rebound=1-animation::SmoothStep((clash.blockAge-.035f)/.205f);
  gesture.braceTarget=spot;
  gesture.braceWeight=std::max(approach,rebound);
}
std::uint64_t NextRenderSource() {
  static std::atomic<std::uint64_t> next{0};return next.fetch_add(1,std::memory_order_relaxed)+1;
}
float EnemyStrike(const presentation::ActorFrame& enemy,bool active,float releaseAge=1) {
  // Cooldowns are frozen while defeated or outside a sparring round. They must
  // not keep driving the presentation toward an unfinished strike indefinitely.
  if (!active || enemy.health<=0) return 0;
  return enemy.windup>0?combat::Smooth(1-enemy.windup/enemy.WindupDuration()):
    1-combat::Smooth(releaseAge/.4f);
}
float EnemyAttackSeconds(const presentation::ActorFrame& enemy,bool active,float releaseAge) {
  if (!active || enemy.health<=0) return -1;
  const bool heavy=enemy.kind==rpg::EnemyKind::Captain || enemy.kind==rpg::EnemyKind::Reaver || enemy.kind==rpg::EnemyKind::Wraith;
  const float contact=enemy.kind==rpg::EnemyKind::Wraith?combat::StrokeStart(true):combat::Contact(heavy),start=contact-.09f;
  if (enemy.windup>0) {
    if (enemy.windup<=.09f) return contact-enemy.windup;
    return start*combat::Smooth((enemy.WindupDuration()-enemy.windup)/(enemy.WindupDuration()-.09f));
  }
  const float age=contact+releaseAge;
  return age<combat::Duration(heavy)?age:-1.f;
}
}

Game::Game():renderSource_(NextRenderSource()) {}
Game::~Game()=default;

void Game::Initialize() {
  interface_.kair={};
  saveFile_=std::filesystem::path(RPG_SAVE_DIRECTORY)/"patrol.save";
  rosterFile_=saveFile_;
  savedSnapshot_.reset();
  choosingCharacter_=inputBarrier_=false; quitRequested_=fullscreenRequest_=false;
  simulation_=rpg::Simulation{}; time_=0; atmosphereTime_=0;
  execution_={};schedule_={};scene_={};soundEvents_.Reset();soundDelivery_={};
  // Construct the immutable particle collision grid during loading, not on
  // the first accepted hit. No scenery allocations occur during combat.
  (void)impactfx::Environment();
  worldView_.Reset();
  interface_.SetOnly(ui::Panel::None); LoadHotbarSettings(); CancelOrbit();
  yaw_=0; pitch_=.45f; distance_=10;
  ResetMotion();
}

void Game::ChooseCharacter(const std::filesystem::path& save) {
  execution_.InvalidateTrace();soundEvents_.Reset();soundDelivery_.Reset();
  rosterFile_=save;LoadHotbarSettings();
  CancelUiGesture(); selection_.Open(save); choosingCharacter_=true; inputBarrier_=false;
}

bool Game::SwitchGateDrill(bool retry,int tier,rpg::IronBell::Lesson lesson) {
  if(interface_.review.practice.Active())RestoreTrialResult();
  const bool inside=simulation_.Gate().Active();
  if(choosingCharacter_ || (!inside && retry))return false;
  if(inside && !retry)simulation_.LeaveGateDrill();
  else if(!simulation_.EnterGateDrill(tier,lesson))return false;
  if(!inside && simulation_.Gate().bell.Cadence())interface_.kair={};
  ResetTrialView(inside);
  return true;
}
bool Game::CompareTrial(bool swap) {
  if(choosingCharacter_)return false;
  if(swap) {
    if(interface_.HasPanels() || !simulation_.SwapTrialKit())return false;
  } else if(interface_.panel!=ui::Panel::Trials || !interface_.pairPage ||
      !simulation_.BeginTrialPair(interface_.pairTier,interface_.pairKits))return false;
  ResetTrialView(swap);
  return true;
}
void Game::ResetTrialView(bool inside) {
  if(!inside)gateCamera_={yaw_,pitch_,distance_};
  execution_.InvalidateTrace();
  CancelUiGesture();
  interface_.SetOnly(ui::Panel::None);
  interface_.noticeTime=0;
  if(simulation_.Gate().Active()) {
    const auto& bell=simulation_.Gate().bell;
    yaw_=bell.Choir()?.42f:0.f;
    pitch_=(bell.Choir() || bell.Peal())?.77f:bell.Active()?.67f:.46f;
    distance_=(bell.Choir() || bell.Peal())?12.3f:bell.Active()?10.f:8.f;
  } else {
    yaw_=gateCamera_[0];pitch_=gateCamera_[1];distance_=gateCamera_[2];
  }
  worldView_.ResetWildlife();
  ResetMotion();
  BeginTrialRecording();
}

void Game::BeginTrialRecording() {
  const auto& g=simulation_.Gate();
  if(!g.bell.Active())return;
  auto& review=interface_.review;
  if(!practice_ || !g.pair.Active() || !g.pair.runs[1-g.pair.side].elapsed) {
    const auto prior=review.transfer;
    review={};practice_=std::make_unique<trainer::PracticeSession>();
    if(g.bell.Peal() && !g.bell.Storm() && !g.bell.Rehearsing())review.transfer=prior;
  }
  review.side=g.pair.Active()?g.pair.side:0;
  review.runs[review.side].reset();
  practice_->logs[review.side].Begin(simulation_,{cameraYaw_,cameraPitch_,distance_});
  trialTape_=std::make_unique<ui::TrialTape>(simulation_);
  interface_.kair.Begin(g.bell);
}

void Game::SuspendTrialPractice() {
  auto& review=interface_.review;
  review.playing=false;
  if(trialTape_ && practice_)practice_->logs[review.side].Suspend();
  if(review.practice.phase==trainer::Drill::Phase::Live)
    review.practice.phase=trainer::Drill::Phase::Ready;
}

void Game::RequestTrialPractice() {
  auto& review=interface_.review;
  if(!practice_ || !review.Current() || !simulation_.Gate().Finished())return;
  if(!practice_->Request(review))return;
  CancelUiGesture();
  practice_->resultView={yaw_,pitch_,distance_};
}

void Game::PrepareTrialAttempt() {
  CancelUiGesture();execution_.InvalidateTrace();
  if(!practice_->result)practice_->result=std::make_unique<rpg::Simulation>(std::move(simulation_));
  simulation_=*practice_->checkpoint;
  practice_->Begin(interface_.review.practice);
  interface_.SetOnly(ui::Panel::None);
  const auto& review=interface_.review;
  const auto& view=practice_->logs[review.side].views[review.practice.start];
  yaw_=view[0];pitch_=view[1];distance_=view[2];
  ResetMotion();
}

void Game::RestoreTrialResult() {
  if(!practice_ || !interface_.review.practice.Active())return;
  CancelUiGesture();execution_.InvalidateTrace();
  interface_.review.practice={};
  practice_->checkpoint.reset();
  if(practice_->result) {
    simulation_=std::move(*practice_->result);practice_->result.reset();
    const auto& view=practice_->resultView;
    yaw_=view[0];pitch_=view[1];distance_=view[2];
    ResetMotion();
  }
  interface_.SetOnly(ui::Panel::Review);
}

bool Game::UpdateTrialPractice(const Input& input) {
  using Phase=trainer::Drill::Phase;
  using A=ui::Action;
  auto& review=interface_.review;
  auto& d=review.practice;
  if(!input.Focused()) {
    if(d.phase==Phase::Live)d.phase=Phase::Ready;
    CancelUiGesture();return true;
  }
  if(input.Pressed(VK_F6)) {SwitchGateDrill();return true;}
  if(input.Pressed(VK_ESCAPE) || input.Pressed('R')) {RestoreTrialResult();return true;}
  if(d.phase==Phase::Loading) {
    if(practice_->Rebuild(review,simulation_))PrepareTrialAttempt();
    return true;
  }
  if(input.Pressed(VK_F7)) {PrepareTrialAttempt();return true;}
  if(input.Pressed('Y'))d.path=!d.path;
  if(d.phase==Phase::Live)return false;
  const auto event=interface_.Pointer(input.ClientX(),input.ClientY(),input.Width(),input.Height(),
    input.Pressed(VK_LBUTTON),false,input.Held(VK_LBUTTON),input.Released(VK_LBUTTON),0);
  const bool enter=input.Pressed(VK_RETURN) && !input.Held(VK_MENU);
  if(event.action==A::PracticeBack)RestoreTrialResult();
  else if(event.action==A::PracticePath)d.path=!d.path;
  else if(d.phase==Phase::Result && (event.action==A::PracticeNext || input.Pressed('E'))) {
    const int next=review.NextMistake();
    if(next>=0) {
      const bool keepPath=d.path;
      RestoreTrialResult();
      review.Seek(review.Current()->frames[next].time);
      RequestTrialPractice();
      d.path=keepPath;
    }
  }
  else if(d.phase==Phase::Ready && (enter || event.action==A::PracticeBegin)) {
    d.phase=Phase::Live;CancelUiGesture();
  } else if(d.phase==Phase::Result && (enter || event.action==A::PracticeAgain))PrepareTrialAttempt();
  return true;
}

bool Game::OpenTrialReview() {
  const auto& g=simulation_.Gate();
  const int side=g.pair.Active()?g.pair.side:0;
  if(!g.Finished() || !interface_.review.runs[side] || interface_.HasPanels() || interface_.Dragging())return false;
  CancelUiGesture();
  interface_.review.Start(side);
  interface_.SetOnly(ui::Panel::Review);
  return true;
}

void Game::UpdateTrialReview(const Input& input,float dt) {
  using A=ui::Action;
  auto& review=interface_.review;
  if(!input.Focused()) {review.playing=false;CancelUiGesture();return;}
  const auto event=interface_.Pointer(input.ClientX(),input.ClientY(),input.Width(),input.Height(),
    input.Pressed(VK_LBUTTON),false,input.Held(VK_LBUTTON),input.Released(VK_LBUTTON),0);
  if(!review.Current() || input.Pressed(VK_ESCAPE) || input.Pressed('R') || event.action==A::Close) {
    review.playing=false;interface_.Close(ui::Panel::Review);return;
  }
  if(input.Pressed(VK_F6) || input.Pressed(VK_F7)) {
    SwitchGateDrill(!input.Pressed(VK_F6));return;
  }
  if(input.Pressed('E') || event.action==A::PracticeMoment) {RequestTrialPractice();return;}
  if(input.Pressed(VK_TAB) || event.action==A::ReviewSwap) {
    review.Switch();interface_.InvalidateHitRegions();return;
  }
  if(input.Pressed(VK_SPACE) || event.action==A::ReviewPlay)review.Play();
  else if(input.Pressed('V') || event.action==A::ReviewLeadIn)review.LeadIn();
  else if(input.Pressed(VK_LEFT) || input.Pressed(VK_RIGHT))
    review.Step(input.Pressed(VK_LEFT)?-1:1,input.Held(VK_SHIFT));
  else if(input.Pressed(VK_HOME))review.Seek(0);
  else if(input.Pressed(VK_END))review.Seek(review.Current()->Duration());
  else if(event.action==A::ReviewStep)review.Step(event.value);
  else if(event.action==A::ReviewSeek)review.Scrub(event.value*.0001f,ui::Interface::reviewClock.w);
  else if(event.action==A::ReviewStage && event.value>=0 && event.value<3)
    review.SelectStage(event.value);
  else review.Tick(dt);
}

bool Game::RestoreSnapshot(const std::string& snapshot) {
  if (!simulation_.Load(snapshot)) return false;
  interface_.kair={};
  execution_.InvalidateTrace();
  worldView_.ResetWildlife();
  CancelUiGesture();
  interface_.SetOnly(ui::Panel::None);
  interface_.previewYaw=0;
  interface_.menuNotice.clear();
  interface_.inventoryNotice.clear();
  interface_.merchantNotice.clear();
  interface_.noticeTime=0;
  yaw_=0; pitch_=.45f; distance_=10; time_=0; atmosphereTime_=0;
  // Frame the new task once on entry. The player retains the normal orbit
  // immediately afterwards, including when a tree or a roof crosses it.
  const auto watch=simulation_.Watch();
  if(watch.defence.Secured()) {
    const auto& job=watch.after;
    if(watch.cutters.Paid() && watch.inquest.nearby) {
      yaw_=0;pitch_=watch.inquest.Fighting()?.88f:.41f;distance_=watch.inquest.Fighting()?14.f:9.f;
    } else if(watch.cutters.Busy()) {
      pitch_=watch.cutters.Fighting()?.87f:.245f;
      distance_=watch.cutters.Fighting()?13.f:11.f;
    } else if(watch.light.nearby) {
      if(watch.light.Fighting())yaw_=-3.14159265f;
      pitch_=watch.light.Fighting()?.93f:watch.light.Guiding()?.135f:.4f;
      distance_=watch.light.Fighting()?13.f:watch.light.Guiding()?10.8f:8.3f;
    } else if(watch.harbour.Active() && watch.harbour.nearby) {
      pitch_=watch.harbour.Fighting()?.81f:watch.harbour.Timed()?.65f:.39f;
      distance_=watch.harbour.Fighting()?12.f:9.7f;
    } else if(watch.toll.Active() && watch.toll.nearby) {
      yaw_=0;pitch_=watch.toll.Fighting()?.84f:watch.toll.Racing()?.62f:.37f;
      distance_=watch.toll.Fighting()?12.f:9.4f;
    } else if(watch.mill.Active() && watch.mill.nearby) {
      yaw_=0;pitch_=watch.mill.Fighting()?.82f:.42f;
      distance_=watch.mill.Fighting()?12.f:9.2f;
    } else if(watch.quay.Active() && watch.quay.atShore) {
      const auto& q=watch.quay;
      yaw_=q.Fighting()?0.f:std::atan2(q.goal.x-simulation_.Player().x,q.goal.z-simulation_.Player().z);
      pitch_=q.Fighting()?.78f:.48f;
      distance_=q.Fighting()?12.f:9.f;
    } else if(watch.wagon.Paid() && !watch.fever.Paid() && (watch.atVillage || watch.fever.range<22.f)) {
      const auto& f=watch.fever;
      const auto goal=f.Fighting()?f.source:f.goal;
      yaw_=std::atan2(goal.x-simulation_.Player().x,goal.z-simulation_.Player().z);
      pitch_=f.Fighting()?.81f:.45f;
      distance_=f.Fighting()?11.7f:8.f;
    } else if(watch.vigil.Paid() && !watch.wagon.Paid() && (watch.atVillage || watch.wagon.range<14.f)) {
      const auto& d=watch.wagon;
      yaw_=d.Offer()?3.14f:d.Escort()?.29f:std::atan2(d.goal.x-simulation_.Player().x,d.goal.z-simulation_.Player().z);
      pitch_=d.Busy()?.76f:.53f;
      distance_=d.Busy()?10.7f:8.f;
    } else if(job.cargo.Done() && !watch.vigil.Paid() && !job.atMill && (watch.atVillage || watch.vigil.range<16)) {
      yaw_=watch.vigil.Report()?0.f:3.14f;
      pitch_=watch.vigil.InField()?.79f:.54f;
      distance_=watch.vigil.InField()?11.2f:8.f;
    } else if(job.Offer() && watch.atVillage) {
      yaw_=job.wood?-2.84f:0.f;
      pitch_=job.wood?.46f:.39f;
      distance_=job.wood?7.4f:6.7f;
    } else if(job.cargo.pulling || job.Hauling()) {
      yaw_=std::remainder(simulation_.Facing()+.88f,6.2831853f);
      pitch_=.61f;distance_=7.1f;
    } else if(job.aiming) {
      yaw_=std::remainder(rpg::AfterBell::Heading(job.lit)+.74f,6.2831853f);
      pitch_=.76f;distance_=6.4f;
    }
  }
  ResetMotion();
  return true;
}

void Game::Update(double seconds,const Input& input,float wheel) {
  InvalidateRenderLayout();SetRenderViewport(input.Width(),input.Height());
  creatureSteps_.Reset();
  const float dt=std::isfinite(seconds)?static_cast<float>(std::clamp(seconds,0.0,.05)):0.f;
  // Require a fresh gesture on either side of the roster/world transition.
  if(inputBarrier_) {
    for(int key=1;key<256;++key) if(input.Held(key)) return;
    inputBarrier_=false;return;
  }
  if(choosingCharacter_) {
    const auto action=selection_.Update(dt,input,wheel);
    if(action==ui::CharacterSelection::Action::Quit) quitRequested_=true;
    if(action==ui::CharacterSelection::Action::Enter) {
      if(!RestoreSnapshot(selection_.Snapshot())) return;
      saveFile_=selection_.SaveFile();savedSnapshot_=selection_.Snapshot();
      choosingCharacter_=false;inputBarrier_=true;
    }
    return;
  }
  interface_.noticeTime=std::max(0.f,interface_.noticeTime-dt);
  // Engine changes the window after this update. Cancel before dispatching a
  // simultaneous mouse release, or that release would commit a stale drop.
  interface_.previewHeld=input.Focused() && input.Held('V');
  if (input.Pressed(VK_F11)) { CancelUiGesture(); interface_.InvalidateHitRegions(); }
  const bool practising=interface_.review.practice.Active();
  if (input.Pressed(VK_F2) && !practising) { hudVisible_=!hudVisible_; interface_.InvalidateHitRegions(); }
  if (input.Pressed(VK_F3)) debugOverlay_=!debugOverlay_;
  if(practising && UpdateTrialPractice(input))return;
  if(interface_.panel==ui::Panel::Review){UpdateTrialReview(input,dt);return;}
  if(input.Focused() && input.Pressed('R') && !input.Pressed(VK_ESCAPE) && OpenTrialReview())return;
  if(input.Focused() && !interface_.HasPanels() && !interface_.Dragging() &&
     (input.Pressed(VK_F6) || (simulation_.Gate().Active() && input.Pressed(VK_F7)))) {
    SwitchGateDrill(!input.Pressed(VK_F6));
    return;
  }
  if(!practising && input.Focused() && input.Pressed(VK_F4) && !input.Held(VK_MENU) && !interface_.Dragging() &&
      (!interface_.HasPanels() || interface_.panel==ui::Panel::Runes || interface_.panel==ui::Panel::Trials || interface_.forgeOpen)) {
    CancelUiGesture();
    interface_.SetOnly(interface_.panel==ui::Panel::Runes?ui::Panel::None:ui::Panel::Runes);
    return;
  }
  if(input.Focused() && input.Pressed(VK_F7) && !simulation_.Gate().Active() && !interface_.Dragging() &&
      (!interface_.HasPanels() || interface_.panel==ui::Panel::Trials || interface_.panel==ui::Panel::Runes || interface_.forgeOpen)) {
    CancelUiGesture();
    interface_.SetOnly(interface_.panel==ui::Panel::Trials?ui::Panel::None:ui::Panel::Trials);
    return;
  }
  if(input.Focused() && simulation_.Gate().pair.Active() && simulation_.Gate().Finished() &&
     input.Pressed(VK_RETURN) && !input.Held(VK_MENU) && !input.Pressed(VK_ESCAPE) &&
     !interface_.Dragging() && CompareTrial(true))return;
  const auto enterStorm=[&] {
    using Lesson=rpg::IronBell::Lesson;
    constexpr auto tier=rpg::BellRecords::storm;
    if(simulation_.Gate().Active()) {
      if(!simulation_.Gate().Finished() || !simulation_.Gate().bell.Peal() ||
         simulation_.Gate().bell.Storm() || practising || !SwitchGateDrill(false))return;
    }
    if(simulation_.CanEnterTrial())
      SwitchGateDrill(false,tier,simulation_.Trials().Open(tier)?Lesson::None:Lesson::Storm);
  };
  if(input.Focused() && interface_.panel==ui::Panel::Trials && !interface_.Dragging() &&
     !input.Held(VK_MENU) && !input.Held(VK_CONTROL) && !input.Pressed(VK_ESCAPE)) {
    if(interface_.pairPage) {
      if(input.Pressed(VK_TAB)){interface_.CompareKits(simulation_.Trials());return;}
      if(input.Pressed(VK_RETURN)){CompareTrial(false);return;}
      for(int i=1;i<=8;++i)if(input.Pressed('0'+i)) {
        interface_.EditKit(i,simulation_.Trials());
        return;
      }
    } else {
      if(input.Pressed('8')){enterStorm();return;}
      if(input.Pressed('5')) {
        constexpr int tier=rpg::BellRecords::peal;
        if(simulation_.CanEnterTrial() && simulation_.Trials().Open(tier))SwitchGateDrill(false,tier);
        return;
      }
      if(input.Pressed('6') || input.Pressed('7')) {
        using Lesson=rpg::IronBell::Lesson;
        if(simulation_.CanEnterTrial())SwitchGateDrill(false,rpg::BellRecords::peal,
            input.Pressed('6')?Lesson::Cadence:Lesson::Crossfire);
        return;
      }
      if(input.Pressed('4')) {
        interface_.CompareKits(simulation_.Trials());
        return;
      }
      if(input.Pressed(VK_TAB)) {
        CancelUiGesture();
        interface_.choirPage=!interface_.choirPage;
        interface_.InvalidateHitRegions();
        return;
      }
      if(interface_.choirPage && input.Pressed(VK_RETURN)) {
        if(simulation_.CanEnterTrial())SwitchGateDrill(false,rpg::BellRecords::choir);
        return;
      }
      for(int i=1;i<=3;++i)if(input.Pressed('0'+i)) {
        if(simulation_.CanEnterTrial()) {
          if(interface_.choirPage)SwitchGateDrill(false,rpg::BellRecords::choir,rpg::IronBell::Lesson(i));
          else SwitchGateDrill(false,i);
        }
        return;
      }
    }
  }
  if(!practising && input.Focused() && input.Pressed(VK_F8) && simulation_.WatchVisible() &&
      simulation_.Health()>0 && !simulation_.Sparring() && !interface_.Dragging() &&
      (!interface_.HasPanels() || interface_.panel==ui::Panel::Dispatch)) {
    CancelUiGesture();
    interface_.SetOnly(interface_.panel==ui::Panel::Dispatch?ui::Panel::None:ui::Panel::Dispatch);
    return;
  }
  if (!practising && input.Pressed(VK_F5)) {SaveProgress();interface_.menuNotice=simulation_.Message();}
  if (!practising && input.Pressed(VK_F9)) LoadProgress();
  const auto previousUi=interface_.StateKey();
  if(!practising) {
    if (input.Pressed(VK_ESCAPE)) interface_.Escape();
    if (input.Pressed('C')) interface_.Toggle(ui::Panel::Character);
    if (input.Pressed('I') || input.Pressed('B')) interface_.Toggle(ui::Panel::Inventory);
    if (input.Pressed('J')) interface_.Toggle(ui::Panel::Journal);
    if (input.Pressed('M')) interface_.Toggle(ui::Panel::Map);
    if (input.Pressed('N')) interface_.Toggle(ui::Panel::Build);
  }
  const bool closingQuest=interface_.panel==ui::Panel::Quest && input.Pressed('E');
  if (closingQuest) interface_.Close(ui::Panel::Quest);
  const bool closingMerchant=interface_.panel==ui::Panel::Merchant && input.Pressed('E');
  if (closingMerchant) interface_.Close(ui::Panel::Merchant);
  ui::Event event;
  if (!input.Focused()) CancelUiGesture();
  const bool uiVisible=practising || hudVisible_ || interface_.HasPanels() || simulation_.Health()<=0;
  const bool worldGesture=orbitButtons_!=0;
  const bool wasDragging=interface_.Dragging();
  if (uiVisible && input.Focused())
    event=interface_.Pointer(input.ClientX(),input.ClientY(),input.Width(),input.Height(),
      !worldGesture && input.Pressed(VK_LBUTTON),!worldGesture && input.Pressed(VK_RBUTTON),
      !worldGesture && input.Held(VK_LBUTTON),!worldGesture && input.Released(VK_LBUTTON),worldGesture?0.f:wheel);
  // An actor press may become a free-look drag. Commit the original actor only
  // on a stationary release; moving the camera must not silently retarget combat.
  if(event.action==ui::Action::SelectActor && input.Pressed(VK_LBUTTON)) {
    pendingWorldTarget_=event.value>0?rpg::EntityId(event.value):0;event={};
  }
  if(!practising && uiVisible && input.Focused() && !interface_.HasPanels() && !wasDragging &&
     simulation_.Gate().Finished() && simulation_.Gate().bell.Peal() && !simulation_.Gate().bell.Storm() &&
     !input.Held(VK_CONTROL) && !input.Held(VK_MENU) && !input.Pressed(VK_ESCAPE) &&
     (input.Pressed('8') || (event.action==ui::Action::EnterTrial && event.value==rpg::BellRecords::storm))) {
    enterStorm();return;
  }
  // Only the completed lesson owns these shortcuts. Keep skill keys in
  // combat and use normal campaign entry so no loan or trial HP survives.
  if(!practising && uiVisible && input.Focused() && !interface_.HasPanels() && !wasDragging &&
     simulation_.Gate().Finished() && simulation_.Gate().bell.Cadence() &&
     !input.Held(VK_CONTROL) && !input.Held(VK_MENU) && !input.Pressed(VK_ESCAPE)) {
    using Lesson=rpg::IronBell::Lesson;
    constexpr int tier=rpg::BellRecords::peal;
    const bool scored=(input.Pressed('5') || (event.action==ui::Action::EnterTrial && event.value==tier))
      && simulation_.Trials().Open(tier);
    const bool challenge=input.Pressed('7') ||
      (event.action==ui::Action::Rehearse && event.value==int(Lesson::Crossfire));
    if(scored || challenge) {
      if(SwitchGateDrill(false))SwitchGateDrill(false,tier,scored?Lesson::None:Lesson::Crossfire);
      return;
    }
  }
  rpg::Command command;
  if(practising && event.action!=ui::Action::Ability && event.action!=ui::Action::Hotbar &&
     event.action!=ui::Action::Invoke && event.action!=ui::Action::GateTarget &&
     event.action!=ui::Action::SelectThreat && event.action!=ui::Action::FieldDressing)event={};
  command.uiClick=event.action!=ui::Action::None || previousUi!=interface_.StateKey();
  switch (event.action) {
  case ui::Action::FieldDressing: {
    const auto& care=simulation_.Care();
    const bool start=event.value==1;
    command.firstAid=start!=care.active && !care.Threatened() && care.wait<=0;
    break;
  }
  case ui::Action::Runes:
    interface_.SetOnly(ui::Panel::Runes);
    break;
  case ui::Action::Invoke:
    if(!interface_.HasPanels())command.invoke=true;
    break;
  case ui::Action::Inscribe:
    if(interface_.panel==ui::Panel::Runes && event.value>=0 && event.value<16)
      command.inscription={rpg::Rune(event.value/4),rpg::Rune(event.value%4)};
    break;
  case ui::Action::Trials:
    if(!simulation_.Gate().Active()) {
      interface_.SetOnly(ui::Panel::Trials);
      interface_.choirPage=event.value==rpg::BellRecords::choir;
    }
    break;
  case ui::Action::CompareKits:
    interface_.CompareKits(simulation_.Trials());
    break;
  case ui::Action::Review:
    if(OpenTrialReview()) {
      auto& review=interface_.review;
      const auto& tape=*review.Current();
      if(tape.Peal() && event.value>=1 && event.value<=((tape.cadence || tape.crossfire)?6:3)) {
        const auto& stage=tape.stages[(event.value-1)%3];
        const auto at=event.value>3?stage.reply:stage.opening;
        if(at>=0)review.Seek(at);
      }
      return;
    }
    break;
  case ui::Action::EditKit:
    interface_.EditKit(event.value,simulation_.Trials());
    break;
  case ui::Action::StartPair:
  case ui::Action::SwapKit:
    if(CompareTrial(event.action==ui::Action::SwapKit))return;
    break;
  case ui::Action::Rehearse:
    if(interface_.panel==ui::Panel::Trials && !interface_.pairPage && simulation_.CanEnterTrial() &&
       (event.value==int(rpg::IronBell::Lesson::Cadence) || event.value==int(rpg::IronBell::Lesson::Crossfire)) &&
       SwitchGateDrill(false,rpg::BellRecords::peal,rpg::IronBell::Lesson(event.value)))return;
    if(interface_.panel==ui::Panel::Trials && interface_.choirPage && event.value>=1 && event.value<=3 &&
       simulation_.CanEnterTrial() &&
       SwitchGateDrill(false,rpg::BellRecords::choir,rpg::IronBell::Lesson(event.value)))return;
    break;
  case ui::Action::EnterTrial:
    if(interface_.panel==ui::Panel::Trials && !interface_.pairPage && event.value==rpg::BellRecords::storm) {
      enterStorm();return;
    }
    if(interface_.panel==ui::Panel::Trials && simulation_.CanEnterTrial() &&
       simulation_.Trials().Open(event.value) && SwitchGateDrill(false,event.value))return;
    break;
  case ui::Action::Dispatch:
    if(simulation_.WatchVisible() && simulation_.Health()>0 && !simulation_.Sparring())interface_.SetOnly(ui::Panel::Dispatch);
    break;
  case ui::Action::WatchOrder:
    if(interface_.panel==ui::Panel::Dispatch) {
      command.watchOrder=static_cast<rpg::WatchOrder>(event.value);
      if(!rpg::TurnSeal(command.watchOrder))interface_.Close(ui::Panel::Dispatch);
      if(interface_.hasWaypoint) {
        const auto watch=simulation_.Watch();
        const bool coach=command.watchOrder==rpg::WatchOrder::Hunt || command.watchOrder==rpg::WatchOrder::Tempest ||
          command.watchOrder==rpg::WatchOrder::Rescue ||
          command.watchOrder==rpg::WatchOrder::FarmCoach || command.watchOrder==rpg::WatchOrder::FarmHome ||
          command.watchOrder==rpg::WatchOrder::Home || command.watchOrder==rpg::WatchOrder::Trail;
        const auto pin=interface_.waypoint;
        const bool campPin=std::any_of(std::begin(rpg::TrailCamp::sites),std::end(rpg::TrailCamp::sites),
          [&](const auto& site){return rpg::LanternRun::Distance(pin,site.point)<.01f;});
        if(command.watchOrder!=rpg::WatchOrder::RestWolf && command.watchOrder!=rpg::WatchOrder::CallWolf)
          interface_.hasWaypoint=coach && watch.bread.Delivered() &&
            (campPin || rpg::LanternRun::Distance(pin,watch.bread.Oven())<.01f);
      }
    }
    break;
  case ui::Action::WatchTarget:
    if((simulation_.Watch().Posted() && rpg::GateWatch::Member(event.value)) ||
       (simulation_.Watch().north.Active() && rpg::NorthRoad::Member(event.value)) ||
       (simulation_.Watch().defence.Assault() && rpg::VillageDefence::Member(event.value)) ||
       (simulation_.Watch().inquest.Fighting() && event.value==rpg::TideLedger::buyer) ||
       (simulation_.Watch().cutters.Fighting() && event.value==rpg::SaltCutters::skipper) ||
       (simulation_.Watch().light.Fighting() && event.value==rpg::Lighthouse::clerk) ||
       (simulation_.Watch().harbour.Fighting() && event.value==rpg::Anchorage::captain) ||
       (simulation_.Watch().toll.Fighting() && event.value==rpg::Tollhouse::orsen) ||
       (simulation_.Watch().mill.Fighting() && event.value==rpg::SaltMill::radek) ||
       (simulation_.Watch().quay.Fighting() && rpg::DrownedQuay::Member(event.value)) ||
       (simulation_.Watch().fever.Fighting() && event.value==rpg::FeverWard::miron) ||
       (simulation_.Watch().wagon.Fighting() && rpg::DawnTrail::Member(event.value)) ||
       (simulation_.Watch().vigil.Fighting() && rpg::LastVigil::Member(event.value)) ||
       (simulation_.Watch().raid.Fighting() && rpg::BrokenSeal::Member(event.value)) ||
       (simulation_.Watch().night.Active() && rpg::NightCrossing::Member(event.value)) ||
       (simulation_.Watch().convoy.Defending() && rpg::ReliefConvoy::Member(event.value)))
      command.selectActor=rpg::EntityId(event.value);
    break;
  case ui::Action::GateTarget:
    if(simulation_.Gate().Active() && !simulation_.Gate().Finished() && event.value>0) {
      for(const auto& e:simulation_.Enemies())
        if(e.id==rpg::EntityId(event.value) && e.health>0 && !e.Searching())command.selectActor=e.id;
    }
    break;
  case ui::Action::SelectThreat: if(event.value>0) command.selectThreat=rpg::EntityId(event.value); break;
  case ui::Action::SelectActor: if(event.value>0) command.selectActor=rpg::EntityId(event.value); break;
  case ui::Action::Language:
    interface_.InvalidateHitRegions();
    interface_.menuNotice=localization::Select(event.value==0?localization::Language::Russian:localization::Language::English)?"":"Could not save language preference.";
    break;
  case ui::Action::MusicVolume: interface_.musicVolume=std::clamp(interface_.musicVolume+event.value,0,100); break;
  case ui::Action::EffectsVolume: interface_.effectsVolume=std::clamp(interface_.effectsVolume+event.value,0,100); break;
  case ui::Action::ActionBarSize:
    interface_.SetActionBarPercent(interface_.ActionBarPercent()+event.value);
    interface_.menuNotice=SaveHotbarSettings()?"":"Could not save action-bar settings.";
    break;
  case ui::Action::Close: interface_.Close(static_cast<ui::Panel>(event.value)); break;
  case ui::Action::Menu: interface_.Escape(); break;
  case ui::Action::Character: interface_.Toggle(ui::Panel::Character); break;
  case ui::Action::Inventory: interface_.Toggle(ui::Panel::Inventory); break;
  case ui::Action::Map: interface_.Toggle(ui::Panel::Map); break;
  case ui::Action::Journal: interface_.Toggle(ui::Panel::Journal); break;
  case ui::Action::TrackHunt:
    execution_.InvalidateTrace();
    simulation_.TrackHunt(event.value);interface_.hasWaypoint=false;interface_.InvalidateHitRegions();break;
  case ui::Action::CollectLoot: command.collectLoot=true; break;
  case ui::Action::SelectJournal:
    execution_.InvalidateTrace();
    if (event.value>=-1 && event.value<rpg::frontierQuestCount+8) {
      interface_.journalSelection=event.value; if(event.value==-1)simulation_.TrackHunt(-1); interface_.InvalidateHitRegions();
    }
    break;
  case ui::Action::Build: interface_.Toggle(ui::Panel::Build); break;
  case ui::Action::Spellbook:
    interface_.CancelBuildConfirmation();interface_.loadoutsPage=false;
    interface_.selectedSpell=interface_.lastSpell;
    interface_.InvalidateHitRegions();break;
  case ui::Action::FilterSpells:
    if(interface_.EditingSpells() && event.value>=0 && event.value<=int(ui::SpellFilter::Missing))
      interface_.FilterBook(ui::SpellFilter(event.value),simulation_.Class(),simulation_.Level());
    break;
  case ui::Action::SpellDetails:
    if(interface_.EditingSpells()) {
      interface_.spellDetails=!interface_.spellDetails;
      interface_.InvalidateHitRegions();
    }
    break;
  case ui::Action::BindSpell: {
    const int slot=interface_.FreeBinding(event.value,simulation_.Class());
    if(slot>=0)interface_.PlaceSpell(event.value,slot,simulation_.Class(),simulation_.Level());
    break;
  }
  case ui::Action::TurnBook:
    if(interface_.EditingSpells() && interface_.ListedSpells(simulation_.Class(),simulation_.Level()).Contains(event.value)) {
      interface_.lastSpell=interface_.selectedSpell=event.value;
      interface_.spellDetails=false;interface_.InvalidateHitRegions();
    }
    break;
  case ui::Action::UnbindSpell:
    if(interface_.EditingSpells() && interface_.HotbarSpell(event.value,simulation_.Class())==interface_.selectedSpell)
      interface_.RemoveBinding(event.value,simulation_.Class(),simulation_.Level());
    break;
  case ui::Action::SelectTalent:
    interface_.CancelBuildConfirmation();interface_.loadoutsPage=false;
    interface_.selectedTalent=event.value; interface_.selectedSpell=-1;
    interface_.confirmTalentReset=false; interface_.InvalidateHitRegions(); break;
  case ui::Action::LearnTalent: command.learnTalent=event.value; break;
  case ui::Action::InspectChain:
    if(!interface_.EditingSpells() || !interface_.spellDetails || !rpg::ValidSpell(event.value))break;
    [[fallthrough]];
  case ui::Action::SelectSpell:
    interface_.lastSpell=interface_.selectedSpell=event.value;
    if(!interface_.ListedSpells(simulation_.Class(),simulation_.Level()).Contains(event.value))
      interface_.spellFilter=ui::SpellFilter::All;
    interface_.confirmTalentReset=false; interface_.InvalidateHitRegions(); break;
  case ui::Action::ConfirmTalentReset:
    interface_.confirmTalentReset=true; interface_.InvalidateHitRegions(); break;
  case ui::Action::CancelTalentReset:
    interface_.confirmTalentReset=false; interface_.InvalidateHitRegions(); break;
  case ui::Action::ResetTalents:
    command.resetTalents=true; interface_.confirmTalentReset=false; interface_.InvalidateHitRegions(); break;
  case ui::Action::BuildPage:
    if(interface_.loadoutsPage)break;
    interface_.CancelBuildConfirmation(); interface_.loadoutsPage=true;
    if(!interface_.planningBuild) interface_.previewBuild=int(simulation_.BuildMask());
    interface_.selectedLoadout=0;
    interface_.InvalidateHitRegions(); break;
  case ui::Action::PlanBuild:
    interface_.CancelBuildConfirmation();interface_.planningBuild=!interface_.planningBuild;
    interface_.previewBuild=int(simulation_.BuildMask());interface_.InvalidateHitRegions();break;
  case ui::Action::EditBuild:
    interface_.CancelBuildConfirmation();interface_.planningBuild=true;interface_.loadoutsPage=false;interface_.selectedSpell=-1;
    if(interface_.previewBuild<0) interface_.previewBuild=int(simulation_.BuildMask());
    interface_.InvalidateHitRegions();break;
  case ui::Action::DraftTalent: {
    if(!interface_.planningBuild || interface_.previewBuild<0) break;
    if(event.value==-1) {interface_.previewBuild=0;interface_.InvalidateHitRegions();break;}
    const auto path=rpg::PreviewTalentPath(unsigned(interface_.previewBuild),rpg::Talent(event.value));
    if(path.fits)interface_.previewBuild=int(path.mask);
    else Notify("Draft needs its prerequisite and must fit the five-point budget.");
    interface_.InvalidateHitRegions();break;
  }
  case ui::Action::SelectLoadout:
    if (event.value>=0 && event.value<3) {
      interface_.CancelBuildConfirmation(); interface_.selectedLoadout=event.value;
      if (simulation_.Loadout(event.value)>=0) interface_.previewBuild=simulation_.Loadout(event.value);
      interface_.InvalidateHitRegions();
    }
    break;
  case ui::Action::SelectBuildPreset:
    if (event.value>=-1 && event.value<int(rpg::buildPresets.size())) {
      interface_.CancelBuildConfirmation();
      interface_.previewBuild=event.value<0?int(simulation_.BuildMask()):int(rpg::buildPresets[event.value].mask);
      interface_.InvalidateHitRegions();
    }
    break;
  case ui::Action::RequestBuildApply:
  case ui::Action::RequestBuildStore:
    interface_.pendingBuild={event.action==ui::Action::RequestBuildApply?rpg::BuildAction::Apply:rpg::BuildAction::Store,
      interface_.previewBuild,interface_.selectedLoadout};
    interface_.InvalidateHitRegions(); break;
  case ui::Action::ConfirmBuild:
    if (interface_.loadoutsPage && interface_.pendingBuild.action!=rpg::BuildAction::None)
      command.build=interface_.pendingBuild;
    interface_.CancelBuildConfirmation(); break;
  case ui::Action::CancelBuild: interface_.CancelBuildConfirmation(); break;
  case ui::Action::QuestConfirm: command.questAction=static_cast<rpg::QuestAction>(event.value); break;
  case ui::Action::EndReplay: command.endReplay=true; break;
  case ui::Action::QuestPage:
    interface_.questPage=std::max(0,interface_.questPage+event.value); interface_.InvalidateHitRegions(); break;
  case ui::Action::Save: SaveProgress(); interface_.menuNotice=simulation_.Message(); break;
  case ui::Action::Load: LoadProgress(); interface_.menuNotice=simulation_.Message(); break;
  case ui::Action::Fullscreen: fullscreenRequest_=true; break;
  case ui::Action::Quit: quitRequested_=true; break;
  case ui::Action::CharacterSelection:
    if(!SaveProgress()) {interface_.menuNotice=simulation_.Message();break;}
    if(simulation_.Gate().Active())simulation_.LeaveGateDrill();
    SuspendInput();
    interface_.SetOnly(ui::Panel::None);
    interface_.menuNotice.clear();
    ResetMotion();
    selection_.Open(rosterFile_,simulation_.Class(),saveFile_);
    choosingCharacter_=true;
    inputBarrier_=true;
    return;
  case ui::Action::SelectItem:
    if(interface_.forgeOpen && interface_.selected!=ui::Item(event.value)) {
      interface_.forgeGrade=rpg::Quality::Count;
      auto finish=simulation_.Items().Tempering(ui::Item(event.value));
      if(finish.steps)interface_.forgeStyle=finish.temper;
    }
    interface_.selected=static_cast<ui::Item>(event.value); interface_.selectedBag=event.inventory.source; interface_.Show(ui::Panel::Inventory); break;
  case ui::Action::UseItem: ui::ApplyItem(command,simulation_,static_cast<ui::Item>(event.value),event.inventory.source); break;
  case ui::Action::ForgeWindow: {
    interface_.forgeOpen=!interface_.forgeOpen;
    interface_.trophiesOpen=false;
    interface_.CancelDrag();interface_.InvalidateHitRegions();
    if(interface_.forgeOpen) {
      const auto& items=simulation_.Items();
      auto& item=interface_.selected;
      if(!items.Count(item) || rpg::DescribeItem(item).slot==rpg::GearSlot::None) {
        item=items.Worn(rpg::GearSlot::Weapon);
        if(item==rpg::Item::None)for(int i=0;i<int(rpg::Item::Count);++i)
          if(items.Count(rpg::Item(i)) && rpg::DescribeItem(rpg::Item(i)).slot!=rpg::GearSlot::None){item=rpg::Item(i);break;}
        interface_.selectedBag=items.Find(item);
      }
      interface_.forgeGrade=rpg::Quality::Count;
      const auto style=items.Tempering(item).temper;
      interface_.forgeStyle=style==rpg::Temper::None?rpg::Temper::Edge:style;
    }
    break;
  }
  case ui::Action::ForgeGrade:
    if(event.value>=0 && event.value<int(rpg::Quality::Count))interface_.forgeGrade=rpg::Quality(event.value);
    break;
  case ui::Action::ForgeStyle:
    if(event.value>0 && event.value<int(rpg::Temper::Count))interface_.forgeStyle=rpg::Temper(event.value);
    break;
  case ui::Action::Trophies:
    interface_.forgeOpen=false;
    if(!interface_.inventoryOpen)interface_.Show(ui::Panel::Inventory);
    interface_.trophiesOpen=!interface_.trophiesOpen;
    interface_.trophyIndex=-1;interface_.CancelDrag();interface_.InvalidateHitRegions();break;
  case ui::Action::InspectTrophy:
    if(unsigned(event.value)<rpg::trophyCount)interface_.trophyIndex=event.value;
    break;
  case ui::Action::BuybackPage:interface_.trophyBuyback=!interface_.trophyBuyback;break;
  case ui::Action::InventoryChange:
    if(event.inventory.action!=rpg::InventoryAction::Forge ||
       (interface_.forgeOpen && interface_.selected==event.inventory.expected))command.inventory=event.inventory;
    break;
  case ui::Action::Purchase: command.purchase=event.value; break;
  case ui::Action::Sell: command.trade={rpg::TradeAction::Sell,static_cast<ui::Item>(event.value),event.inventory.source}; break;
  case ui::Action::Buyback: command.trade={rpg::TradeAction::Buyback,static_cast<ui::Item>(event.value)}; break;
  case ui::Action::RotatePreview:
    if(event.value==0){interface_.previewYaw=0;interface_.fitting.Front();}
    else interface_.previewYaw=std::remainder(interface_.previewYaw+event.value*.45f,motion::tau);
    break;
  case ui::Action::TryOn:
    if(interface_.fitting.Toggle(simulation_.Items(),rpg::Item(event.value)))interface_.Show(ui::Panel::Character);
    break;
  case ui::Action::ClearFitting:interface_.fitting.Clear();break;
  case ui::Action::PreviewStrike:interface_.fitting.Demonstrate(event.value!=0);break;
  case ui::Action::ShowGear: {
    command.toggleVisibility=rpg::GearSlot(event.value);
    interface_.fitting.Remove(command.toggleVisibility);
    break;
  }
  case ui::Action::Ability: command.ability=event.value; break;
  case ui::Action::CampTrail:
    if(interface_.panel==ui::Panel::Dispatch && simulation_.Watch().bread.Delivered() &&
       event.value>=0 && event.value<=rpg::TrailCamp::count) {
      interface_.waypoint=event.value==rpg::TrailCamp::count?simulation_.Watch().bread.Oven():
        rpg::TrailCamp::sites[event.value].point;
      interface_.hasWaypoint=true;
      interface_.Close(ui::Panel::Dispatch);
    }
    break;
  case ui::Action::ClearWaypoint: interface_.hasWaypoint=false; break;
  case ui::Action::PlaceWaypoint:
    if (simulation_.CanStand(interface_.pendingWaypoint)) { interface_.waypoint=interface_.pendingWaypoint; interface_.hasWaypoint=true; }
    else Notify("Place your waypoint on traversable ground.");
    break;
  default: break;
  }
  const bool pointerCaptured=uiVisible && (wasDragging || interface_.PointerOverUi());
  const unsigned priorOrbit=orbitButtons_;
  // Pointer actions above can open or close a modal panel in this very frame.
  command.haltMovement=interface_.CapturesMovement() || !input.Focused();
  const bool cameraBlocked=!input.Focused() || interface_.CapturesMovement() || interface_.Dragging() || pointerCaptured ||
    previousUi!=interface_.StateKey() || input.Pressed(VK_F11) || input.Pressed(VK_F9);
  if(cameraBlocked) CancelOrbit();
  else {
    const bool releasedLeft=(orbitButtons_&MK_LBUTTON) && input.Released(VK_LBUTTON);
    orbitButtons_&=(input.Held(VK_LBUTTON)?MK_LBUTTON:0u)|(input.Held(VK_RBUTTON)?MK_RBUTTON:0u);
    if(input.Pressed(VK_LBUTTON)) {
      orbitButtons_|=MK_LBUTTON;leftOrbitTravel_=0;leftOrbitDragged_=false;
      if(!(orbitButtons_&MK_RBUTTON))freeLook_=true;
    }
    if(input.Pressed(VK_RBUTTON)) {orbitButtons_|=MK_RBUTTON;freeLook_=false;}
    if((orbitButtons_&MK_LBUTTON) && !(orbitButtons_&MK_RBUTTON))freeLook_=true;
    if(orbitButtons_&MK_RBUTTON) {leftOrbitDragged_=true;pendingWorldTarget_=0;}
    if(orbitButtons_&MK_LBUTTON) {
      if(orbitButtons_&priorOrbit)leftOrbitTravel_+=std::hypot(input.MouseX(),input.MouseY());
      if(leftOrbitTravel_>4)leftOrbitDragged_=true;
    }
    if(releasedLeft) {
      if(!leftOrbitDragged_ && pendingWorldTarget_) {command.selectActor=pendingWorldTarget_;command.uiClick=true;}
      pendingWorldTarget_=0;
    }
  }
  if (!interface_.CapturesMovement()) {
    if (!pointerCaptured && !interface_.Dragging()) {
      // Do not inherit motion from a held UI button when the other button
      // starts a fresh world gesture. Only an already-owned drag supplies it.
      const bool orbitMotion=(orbitButtons_&priorOrbit)!=0;
      yaw_=std::remainder(yaw_+(orbitMotion?input.MouseX()*.006f:0),motion::tau);
      pitch_=std::clamp(pitch_+(orbitMotion?input.MouseY()*.004f:0),-.75f,1.1f);
      if (std::isfinite(wheel)) distance_=std::clamp(distance_-wheel,3.f,18.f);
    }
    const float forward=float(input.Held('W'))-float(input.Held('S'));
    const float right=float(input.Held('D'))-float(input.Held('A'));
    // Predict the same filtered heading used by UpdateCamera below. Steering
    // against the raw target makes WASD drift sideways during fast mouse turns.
    const float movementYaw=freeLook_?movementYaw_:motion::FollowAngle(cameraYaw_,yaw_,30.f,dt);
    command.steerFacing=(orbitButtons_&MK_RBUTTON) && input.Focused(); command.facingYaw=movementYaw;
    command.movement={std::sin(movementYaw)*forward+std::cos(movementYaw)*right,
      std::cos(movementYaw)*forward-std::sin(movementYaw)*right};
    command.firstAid|=input.Pressed('H');
    command.invoke|=input.Pressed('T');
    command.cancelCast=input.Pressed('X');
    command.dodgeSide=int(right);
    command.sprint=input.Held(VK_SHIFT); command.jump=input.Pressed(VK_SPACE);
    if(input.Pressed(VK_TAB)) {
      if(input.Modifiers(VK_TAB)&KeyTransitions::Control)command.selectThreat=rpg::NextThreat(simulation_);
      else command.nextTarget=true;
    }
    command.interact=input.Pressed('E') && !closingMerchant && !closingQuest;
    command.restart=!simulation_.Gate().Active() && input.Pressed('R');
    command.usePotion=command.usePotion || input.Pressed('Q'); command.equipWeapon=command.equipWeapon || input.Pressed('G');
    for (int i=0;i<10;++i) if (input.Pressed(i==9?'0':'1'+i)) {
      const bool control=(input.Modifiers(i==9?'0':'1'+i)&KeyTransitions::Control)!=0;
      const int spell=interface_.HotbarSpell(i+(control?10:0),simulation_.Class());
      if(spell==4) command.usePotion=true; else if(spell>=0) command.ability=spell;
      break;
    }
  }
  // Recovery stays reachable even if the player opens a central panel after death.
  command.respawn=!simulation_.Gate().Active() && simulation_.Health()<=0 && input.Pressed(VK_RETURN);
  command.returnToCamp=command.respawn && (input.Modifiers(VK_RETURN)&KeyTransitions::Shift)!=0;
  if (command.restart || command.respawn) {
    CancelUiGesture();
    interface_.SetOnly(ui::Panel::None); yaw_=0; pitch_=.45f; distance_=10;
    interface_.previewYaw=0;
    if (command.restart) interface_.hasWaypoint=false;
  }
  if (simulation_.QuestDialogue()!=rpg::QuestId::None &&
    (interface_.panel!=ui::Panel::Quest || !input.Focused())) command.questAction=rpg::QuestAction::Close;
  const bool wasAlive=simulation_.Health()>0;
  // Menus capture local commands, but never stop simulation time.
  command.queueAttack=true;
  if(interface_.hasWaypoint && !command.restart && !command.respawn)
    command.wolfGuide=interface_.Navigation().Scout(interface_.waypoint);
  const auto frame=ExecuteFrame(command,dt);
  if (wasAlive && simulation_.Health()<=0) {
    CancelUiGesture(); interface_.Close(interface_.panel);
  }
  if (frame.tradeRequested) { CancelOrbit(); interface_.merchantNotice.clear(); interface_.Show(ui::Panel::Merchant); }
  if (command.purchase!=-1 || command.trade.action!=rpg::TradeAction::None) interface_.merchantNotice=frame.notice;
  if(command.trade.action==rpg::TradeAction::Sell && simulation_.BuybackCount(command.trade.item))
    interface_.trophyBuyback=rpg::IsTrophy(command.trade.item);
  if (interface_.panel==ui::Panel::Merchant && !simulation_.CanTrade()) interface_.Close(ui::Panel::Merchant);
  if (command.inventory.action!=rpg::InventoryAction::None) {
    interface_.inventoryNotice=frame.notice; interface_.noticeTime=3;
    if(command.inventory.action==rpg::InventoryAction::Forge)interface_.forgeGrade=rpg::Quality::Count;
    if(command.inventory.action==rpg::InventoryAction::Claim && simulation_.Items().Find(command.inventory.expected)>=0) {
      interface_.selected=command.inventory.expected;
      interface_.selectedBag=simulation_.Items().Find(command.inventory.expected);
    }
  }
}
Game::FrameResult Game::ExecuteFrame(const rpg::Command& command,float seconds) {
  InvalidateRenderLayout();
  const auto plan=schedule_.Begin(seconds,command);FrameResult result;
  unsigned executed=0;
  for(unsigned i=0;i<plan.count;++i) {
    const auto generation=audioGeneration_;
    const auto step=ExecuteCommand(plan.At(i),plan.seconds);++executed;
    result.events+=static_cast<unsigned>(step.events.count);result.droppedEvents+=step.events.dropped;
    static_assert(static_cast<unsigned>(rpg::CombatVisualKind::DisciplineSpent)<64);
    for(std::size_t n=0;n<step.events.count;++n) {
      const auto& event=step.events.values[n];const auto kind=static_cast<unsigned>(event.kind);
      if(kind>=result.firstEventOffsets.size())continue;
      const auto bit=std::uint64_t(1)<<kind;
      const float offset=i*plan.seconds+step.seconds-std::clamp(event.elapsed,0.f,step.seconds);
      if(!(result.eventKinds&bit))result.firstEventOffsets[kind]=offset;
      else result.firstEventOffsets[kind]=std::min(result.firstEventOffsets[kind],offset);
      result.eventKinds|=bit;
    }
    result.tradeRequested|=simulation_.TradeRequested();
    if(i==0 && (command.purchase!=-1 || command.trade.action!=rpg::TradeAction::None ||
        command.inventory.action!=rpg::InventoryAction::None))result.notice=simulation_.Message();
    // A reset has already published the replacement world. Remaining held
    // controls from the outgoing frame must not move it or restart a cast.
    if(generation!=audioGeneration_ || interface_.review.practice.phase==trainer::Drill::Phase::Result) {
      result.boundary=true;break;
    }
  }
  schedule_.Complete(plan,executed);
  result.steps=executed;
  return result;
}
rpg::StepReceipt Game::ExecuteCommand(const rpg::Command& command,float seconds) {
  const auto phase=interface_.review.practice.phase;
  if(phase!=trainer::Drill::Phase::Off && (phase!=trainer::Drill::Phase::Live || command.restart || command.respawn))
    return {};
  InvalidateRenderLayout();
  creatureSteps_.Reset();
  const auto origin=simulation_.Player();
  // Phase edges are meaningful even on movement-only frames. A default
  // watch would recenter an active fight camera on every mouse delta.
  const auto beforeWatch=simulation_.Watch();
  const auto& beforeRaid=beforeWatch.raid;
  const auto step=execution_.Advance(simulation_,seconds,command);
  if(command.respawn && command.returnToCamp && beforeWatch.camp.canReturn && simulation_.Health()>0) {
    // Greyfield's pine sits on the western shoulder of the approach.
    yaw_=simulation_.Facing()+(beforeWatch.camp.home==0?1.02f:-.54f);
    pitch_=.29f;distance_=6.2f;
    worldView_.ResetWildlife();ResetMotion();
  }
  if(interface_.hasWaypoint && beforeWatch.bread.Delivered()) {
    const auto p=simulation_.Player(),pin=interface_.waypoint;
    const auto site=rpg::TrailCamp::Nearby(p);
    if((site>=0 && rpg::TrailCamp::AtFire(site,p) &&
        rpg::LanternRun::Distance(pin,rpg::TrailCamp::sites[site].point)<.01f) ||
       (command.interact && beforeWatch.bread.ByHeat(p) &&
        rpg::LanternRun::Distance(pin,beforeWatch.bread.Oven())<.01f))interface_.hasWaypoint=false;
  }
  if(command.watchOrder==rpg::WatchOrder::Lanterns && beforeWatch.lanterns.Offered() &&
     simulation_.Watch().lanterns.Active()) {
    const auto a=rpg::LanternRun::start,b=rpg::LanternRun::posts[0];
    yaw_=std::atan2((a.x+b.x)*.5f-origin.x,(a.z+b.z)*.5f-origin.z);
    pitch_=.61f;distance_=10.6f;
  }
  if(!beforeWatch.bread.Started() && simulation_.Watch().bread.Started() &&
     origin.x==simulation_.Player().x && origin.z==simulation_.Player().z) {
    const auto cart=simulation_.Watch().bread.Cart();
    yaw_=std::atan2(cart.x-origin.x,cart.z-origin.z);
    pitch_=.65f;distance_=10.6f;
  }
  if(command.restart && !simulation_.Gate().Active())interface_.kair={};
  if(phase==trainer::Drill::Phase::Live) {
    if(step.seconds>0) {
      practice_->Observe(simulation_,interface_.review);
      if(interface_.review.practice.phase==trainer::Drill::Phase::Result)CancelUiGesture();
    }
  } else if(simulation_.Gate().bell.Active()) {
    if(!simulation_.Gate().time && step.seconds>0 && (command.restart || command.respawn))BeginTrialRecording();
    if(trialTape_) {
      auto& log=practice_->logs[interface_.review.side];
      if(simulation_.Gate().time>0)log.Record(step.seconds,command,simulation_.Gate().time,*trialTape_);
      log.Capture(simulation_,*trialTape_,{cameraYaw_,cameraPitch_,distance_});
      interface_.kair.Capture(*trialTape_);
      interface_.review.transfer.Score(simulation_.Gate().bell);
      // Publish once. A captured render frame can outlive a retry or F6.
      if(simulation_.Gate().Finished())interface_.review.runs[interface_.review.side]=std::move(trialTape_);
    }
  }
  if((command.interact || command.watchOrder==rpg::WatchOrder::Trial || command.watchOrder==rpg::WatchOrder::Informant ||
      command.watchOrder==rpg::WatchOrder::Publish || command.watchOrder==rpg::WatchOrder::Decoy) && interface_.panel==ui::Panel::None) {
    const auto& caseFile=simulation_.Watch().raid;
    if((caseFile.Searching() && (beforeRaid.Waiting() || caseFile.nearPress || (beforeRaid.nearCache && caseFile.wick))) ||
       (beforeRaid.Report() && caseFile.Paid()) ||
       (beforeWatch.defence.Report() && simulation_.Watch().defence.Secured()) ||
       (beforeWatch.after.Report() && simulation_.Watch().after.Paid()) ||
       (!beforeWatch.after.cargo.Done() && simulation_.Watch().after.cargo.Done()) ||
       (beforeWatch.fever.phase==rpg::FeverWard::Phase::Witness && simulation_.Watch().fever.phase==rpg::FeverWard::Phase::Patient) ||
       (beforeWatch.fever.phase==rpg::FeverWard::Phase::Patient && simulation_.Watch().fever.phase==rpg::FeverWard::Phase::Counsel) ||
       (beforeWatch.quay.stage==rpg::DrownedQuay::Stage::Survey && simulation_.Watch().quay.stage==rpg::DrownedQuay::Stage::Chart) ||
       (beforeWatch.quay.stage==rpg::DrownedQuay::Stage::Rescue && simulation_.Watch().quay.Report()) ||
       (beforeWatch.quay.Report() && simulation_.Watch().quay.Paid()) ||
       (beforeWatch.mill.stage==rpg::SaltMill::Stage::Vault && simulation_.Watch().mill.stage==rpg::SaltMill::Stage::Choice) ||
       (beforeWatch.mill.Report() && simulation_.Watch().mill.Paid()) ||
       (beforeWatch.toll.stage==rpg::Tollhouse::Stage::Arrest && simulation_.Watch().toll.stage==rpg::Tollhouse::Stage::Terms) ||
       (beforeWatch.light.stage==rpg::Lighthouse::Stage::Papers && beforeWatch.light.here) ||
       (beforeWatch.harbour.Active() && simulation_.Watch().harbour.Paid()) ||
       (beforeWatch.toll.Active() && simulation_.Watch().toll.Paid()) ||
       (beforeWatch.fever.Report() && simulation_.Watch().fever.Paid()) ||
       (beforeWatch.wagon.Report() && simulation_.Watch().wagon.Paid()) ||
       (beforeWatch.vigil.Report() && simulation_.Watch().vigil.Paid())) {
      CancelOrbit();CancelUiGesture();
      interface_.SetOnly(ui::Panel::Dispatch);
    }
  }
  const auto start=std::chrono::steady_clock::now();
  scene_.Capture(simulation_,step.sequence);
  hud_.Capture(simulation_,step.sequence,&step.events);
  if(command.watchOrder==rpg::WatchOrder::TidePassage && !beforeWatch.inquest.nearby && simulation_.Watch().inquest.nearby) {
    yaw_=0;pitch_=.41f;distance_=9.f;
  }
  if(!beforeWatch.inquest.Fighting() && simulation_.Watch().inquest.Fighting()) {
    yaw_=0;pitch_=.88f;distance_=14.f;
  }
  if(!beforeWatch.cutters.Running() && simulation_.Watch().cutters.Running()) {
    yaw_=0;pitch_=.245f;distance_=11.f;
  }
  if(!beforeWatch.cutters.Fighting() && simulation_.Watch().cutters.Fighting()) {
    yaw_=0;pitch_=.87f;distance_=13.f;
  }
  if(!beforeWatch.light.Guiding() && simulation_.Watch().light.Guiding()) {
    yaw_=0;pitch_=.135f;distance_=10.8f;
  }
  if(!beforeWatch.light.Fighting() && simulation_.Watch().light.Fighting()) {
    yaw_=-3.14159265f;pitch_=.93f;distance_=13.f;
  }
  if(!beforeWatch.harbour.Timed() && simulation_.Watch().harbour.Timed()) {
    yaw_=0;pitch_=.65f;distance_=10.3f;
  }
  if(!beforeWatch.toll.Racing() && simulation_.Watch().toll.Racing()) {
    yaw_=0;pitch_=.62f;distance_=9.4f;
  }
  if((!beforeWatch.harbour.Fighting() && simulation_.Watch().harbour.Fighting()) ||
     (!beforeWatch.toll.Fighting() && simulation_.Watch().toll.Fighting()) ||
     (!beforeWatch.mill.Fighting() && simulation_.Watch().mill.Fighting())) {
    yaw_=0;pitch_=.82f;distance_=12.f;
  }
  const bool departure=command.watchOrder==rpg::WatchOrder::Ridge || command.watchOrder==rpg::WatchOrder::Hollow;
  const bool escort=departure || command.watchOrder==rpg::WatchOrder::Night || command.watchOrder==rpg::WatchOrder::Rejoin;
  const bool boarded=command.interact && simulation_.Watch().night.Home() && std::hypot(origin.x-simulation_.Player().x,origin.z-simulation_.Player().z)>20.f;
  if((boarded || command.watchOrder!=rpg::WatchOrder::None) && (origin.x!=simulation_.Player().x || origin.z!=simulation_.Player().z ||
      (departure && simulation_.Watch().convoy.phase==rpg::ReliefConvoy::Phase::March && simulation_.Watch().convoy.progress==0))) {
    const bool north=command.watchOrder==rpg::WatchOrder::North && !simulation_.Watch().north.paid;
    yaw_=simulation_.Facing();pitch_=escort?.32f:north?.13f:.46f;distance_=escort?9.8f:north?8.7f:8.f;
    if(command.watchOrder==rpg::WatchOrder::Rescue) {
      // Separate the wolf and the hero in screen space. Keep the first
      // ward and the trapper on the open side of the right-hand tracker.
      yaw_=1.96f;pitch_=.56f;distance_=10.5f;
    }
    if((command.watchOrder==rpg::WatchOrder::Hunt || command.watchOrder==rpg::WatchOrder::Tempest) &&
       rpg::TuskHunt::NearHorn(simulation_.Player())) {
      // Show the first run side-on so the impact clears the action bar.
      yaw_=-2.04f;pitch_=.65f;distance_=13.8f;
    }
    if(command.watchOrder==rpg::WatchOrder::Trail && beforeWatch.bread.phase==rpg::BreadRun::Phase::Pass) {
      // Arrive on the open side of the arch. Facing the stove from directly
      // behind the traveller puts the camera inside the old bell tower.
      yaw_=-.88f;pitch_=.31f;distance_=5.4f;
    }
    worldView_.ResetWildlife();ResetMotion();
    return step;
  }
  if(step.seconds<=0){interface_.AdvanceHud(0,hud_);return step;}
  const auto generation=audioGeneration_;
  soundDelivery_.Advance(step.seconds);
  const auto footfall=PresentStep(step);
  // Resets cancel old transients instead of replaying pre-reset receipts.
  if(generation==audioGeneration_) {
    soundEvents_.Update(scene_,simulation_.Map(),&creatureSteps_,step.events,footfall);
    soundDelivery_.Append(soundEvents_);
  }
  execution_.RecordPresentation(std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
  return step;
}
const sound::Frame& Game::TakeAudioFrame(float seconds){
  audioFrame_.Capture(scene_);++audioFrame_.sequence;audioFrame_.generation=audioGeneration_;
  audioFrame_.events=soundDelivery_.Take();audioFrame_.preparationToken=soundEvents_.preparationSerial;
  audioFrame_.musicVolume=MusicVolume();audioFrame_.effectsVolume=EffectsVolume();audioFrame_.cameraYaw=cameraYaw_;
  audioFrame_.seconds=std::isfinite(seconds)?std::clamp(seconds,0.f,.1f):0;
  audioFrame_.menu=choosingCharacter_;audioFrame_.hasAudition=choosingCharacter_;
  audioFrame_.audition=choosingCharacter_?selection_.PreviewAudio():sound::Audition{};
  return audioFrame_;
}
std::string Game::StepDiagnostics()const {
  const auto& step=execution_.Stats();const auto& sound=soundDelivery_.Stats();std::ostringstream out;
  const auto& frames=schedule_.Stats();
  out<<"Simulation steps / empty steps: "<<step.steps<<" / "<<step.emptySteps
    <<"\nScheduled frames / subdivided / steps / peak / cancelled: "<<frames.frames<<" / "<<frames.subdivided<<" / "<<frames.steps<<" / "<<frames.peakSteps<<" / "<<frames.cancelledSteps
    <<"\nScheduled admitted / boundary-cancelled seconds: "<<frames.admittedSeconds<<" / "<<frames.cancelledSeconds
    <<"\nScheduled ignored / capped frames / capped seconds: "<<frames.invalid<<" / "<<frames.cappedFrames<<" / "<<frames.cappedSeconds
    <<"\nAdmitted simulation seconds: "<<step.admittedSeconds
    <<"\nSimulation / presentation CPU seconds: "<<step.simulationSeconds<<" / "<<step.presentationSeconds
    <<"\nAccepted / dropped visual events: "<<step.events<<" / "<<step.droppedEvents
    <<"\nScene revision / sequence / actors / bytes / storage growths: "<<scene_.Revision()<<" / "<<scene_.Sequence()<<" / "<<scene_.Combatants().size()<<" / "<<scene_.Bytes()<<" / "<<scene_.StorageGrowths()
    <<"\nSound accepted / delivered / expired / dropped / peak: "<<sound.accepted<<" / "<<sound.delivered<<" / "<<sound.expired<<" / "<<sound.dropped<<" / "<<sound.peak<<'\n';
  out<<"Audio publication / emitters / owned bytes: "<<audioFrame_.sequence<<" / "<<audioFrame_.emitters.size()<<" / "<<audioFrame_.Bytes()<<'\n';
  out<<"HUD revision / sequence / actors / bytes / growths: "<<hud_.Revision()<<" / "<<hud_.Sequence()<<" / "<<hud_.Combatants().size()<<" / "<<hud_.Bytes()<<" / "<<hud_.StorageGrowths()<<'\n';
  out<<"Render publications / actor storage growths / last / peak CPU us: "<<renderStats_.frames<<" / "<<renderStats_.actorGrowths
    <<" / "<<renderStats_.lastMicroseconds<<" / "<<renderStats_.peakMicroseconds<<'\n';
  return out.str();
}
std::optional<rpg::Vec2> Game::PresentStep(const rpg::StepReceipt& step) {
  const float dt=step.seconds;const auto& command=step.command;
  const bool wasDead=step.wasDead,wasSparring=step.wasSparring,wasReplay=step.wasReplay;
  const auto previousVelocity=step.previousVelocity,previousPosition=step.previousPosition;
  const float previousFacing=playerPose_.facing;
  const auto priorDialogue=step.priorDialogue;const auto priorStage=step.priorStage;
  if (scene_.Dialogue()!=rpg::QuestId::None) {
    if (interface_.panel!=ui::Panel::Quest) { CancelUiGesture(); interface_.SetOnly(ui::Panel::Quest); }
    if (priorDialogue!=scene_.Dialogue() || priorStage!=scene_.DialogueStage()) {
      interface_.questPage=0; interface_.InvalidateHitRegions();
    }
  } else if (interface_.panel==ui::Panel::Quest) interface_.Close(ui::Panel::Quest);
  time_+=dt;
  // Runtime wildlife belongs to Simulation; the old ambient preview is test-only.
  atmosphereTime_=std::fmod(atmosphereTime_+dt,1800.0);
  // During a committed mobile attack, aim at the original actor even
  // if the HUD selection changes. The controller still owns the camera,
  // movement and collision heading. Only the displayed stance turns.
  const auto& playerFrame=scene_.Player();
  const auto* lockedTarget=scene_.FindActor(playerFrame.attackTarget);
  float strikeFacing=playerFrame.facing,focusWeight=0;
  // Keep the blade on its first victim through impact. Then let the shield
  // take over the shoulders while the feet continue the player's movement.
  // A late key press starts its blend now, not at an earlier weapon marker.
  // The first sample of a queued guard is exactly the contact frame.
  const float pastContact=(playerFrame.attackSeconds-combat::Contact(playerFrame.heavy))/playerFrame.attackRate;
  shieldTransferTime_=playerFrame.shieldTransfer?
    std::clamp(shieldTransferTime_+dt,0.f,std::clamp(pastContact,0.f,.165f)):
    shieldTransferTime_>0 && !playerFrame.attacking?std::min(.165f,shieldTransferTime_+dt):0;
  const float shieldBlend=combat::Smooth(shieldTransferTime_/.165f);
  if(playerFrame.attacking && lockedTarget && lockedTarget->health>0 &&
      rpg::AdvancedClass(playerFrame.classId)) {
    const float x=lockedTarget->position.x-playerFrame.position.x;
    const float z=lockedTarget->position.z-playerFrame.position.z;
    const float range=std::hypot(x,z);
    if(range>.25f) {
      const float contact=combat::Contact(playerFrame.heavy);
      // Unwind the upper body independently of the long spell cooldown.
      // Finish the draw on the first target, then free the shoulders.
      const bool ranged=playerFrame.classId==rpg::ClassId::Mage || playerFrame.classId==rpg::ClassId::Scout;
      const float follow=ranged?
        1-combat::Smooth((playerFrame.attackSeconds-combat::StrokeStart(playerFrame.heavy))/
          ((playerFrame.classId==rpg::ClassId::Scout?.19f:.26f)*playerFrame.attackRate)):
        1-combat::Smooth((playerFrame.attackSeconds-contact-.055f)/
          (combat::Duration(playerFrame.heavy)-contact-.055f));
      // A queued cut can still carry most of the preceding arm pose.
      // Pitching that whole pose to a low target in 55 ms punched the
      // sword down before every backswing. Acquire aim during the wind-up
      // and finish before impact, including at faster attack rates.
      const float acquire=ranged?.055f:contact*.82f;
      focusWeight=(1-shieldBlend)*follow*combat::Smooth(playerFrame.attackSeconds/acquire);
      const float aim=std::atan2(x,z);
      const float delta=motion::AngleDelta(playerFrame.facing,aim);
      strikeFacing+=delta*(1-shieldBlend)*follow*combat::Smooth((range-.25f)/.42f);
    }
  }
  if (command.restart || (wasDead && scene_.Player().health>0) || wasReplay!=scene_.Replay()) { worldView_.ResetWildlife(); ResetMotion(); return {}; }
  interface_.UpdateCombatFeedback(dt,hud_);
  interface_.AdvanceHud(dt,hud_);
  effects_.Advance(dt);
  sustained_.Update(scene_,dt);
  const auto plateHit=[&](const rpg::CombatVisualEvent& e) {
    return e.kind==rpg::CombatVisualKind::BarrierHit && e.actor==0 && e.target &&
           e.school==rpg::ClassId::Warrior && scene_.Player().outfit.shield;
  };
  for (std::size_t i=0;i<step.events.count;++i) {
    const auto& event=step.events.values[i];
    // Attach shield hits and hostile beams after both poses have advanced.
    // Hurt still drives body recoil, HUD, and sound. A physical bite or
    // tusk already emits sparks where it met the player, never at chest level.
    if(event.kind==rpg::CombatVisualKind::Hurt && event.beastOutcome!=rpg::BeastOutcome::None)continue;
    if(plateHit(event) || event.kind==rpg::CombatVisualKind::BeastBite || event.kind==rpg::CombatVisualKind::BeastCharge)continue;
    if(event.kind==rpg::CombatVisualKind::EnemyLance || event.kind==rpg::CombatVisualKind::EnemyExecution)continue;
    if(event.kind==rpg::CombatVisualKind::CastCancelled && (event.school==rpg::ClassId::Mage || event.school==rpg::ClassId::Scout || event.school==rpg::ClassId::Priest) &&
       event.castFailure!=rpg::CastFailure::None) {
      // Capture the last charged hand, before the cancellation pose relaxes.
      const auto& outfit=playerFrame.outfit;
      const auto pose=BuildCharacterPose(0,playerPose_.gait,false,playerAnimation_.pose,
        rpg::WeaponFor(event.school).form,outfit.model);
      const auto sockets=castfx::FromPose(pose,{event.position.x,event.height,event.position.z},
        playerPose_.facing,rpg::WeaponFor(event.school).form,false,outfit.weapon,true,outfit.model);
      effects_.Emit(event,&sockets.focus);
      continue;
    }
    if(event.kind==rpg::CombatVisualKind::SpellCast) {
      auto launch=playerAnimation_.pose;
      launch.attackSeconds=-1; launch.cast=0;
      launch.action=animation::SampleAction(event.school,event.opening?animation::ActionClip::Opening:event.signature?animation::ActionClip::Signature:event.technique?animation::ActionClip::Technique:event.heavy?animation::ActionClip::Heavy:animation::ActionClip::Basic,
        combat::StrokeStart(event.heavy));
      const bool shield=scene_.Player().outfit.shield;
      const auto form=rpg::WeaponFor(event.school).form;
      // Events are timestamped inside the step. Evaluate the release socket
      // at the crossing itself, without advancing the live controller twice.
      const int style=animation::HeroStyle(event.school);
      if(style>=1 && scene_.Player().outfit.weapon) {
        auto weapon=playerAnimation_.authoredWeapon;
        const bool archery=style==1;
        weapon.Update(std::max(.00001f,dt-event.elapsed),combat::StrokeStart(event.heavy),
          event.heavy,!archery,true,scene_.Player().attackRate,archery,event.ability,style);
        launch.heroStyle=style;
        launch.authoredGait=true;
        launch.authoredEquipment=archery?playerclips::Equipment::Bow:
          style==2?playerclips::Equipment::Staff:playerclips::Equipment::None;
        animation::ApplyWeapon(launch,weapon);
      }
      auto actor=playerPose_;
      const bool tracking=style>=1 && playerFrame.attacking && playerFrame.attackTarget==event.target;
      actor.Update(tracking?strikeFacing:event.facing,0,scene_.Player().grounded,true,0,std::max(0.f,dt-event.elapsed),false,42.f);
      launch.focusWeight=1;
      launch.focusPoint=LocalAim(event.position,event.height,actor.facing,scene_.Player().outfit.model,
        event.destination,event.destinationHeight);
      const auto releasePose=BuildCharacterPose(0,playerPose_.gait,shield,launch,form,scene_.Player().outfit.model);
      const auto local=rpg::PhysicalLauncher(form)?WeaponReleasePoint(releasePose,form):SpellReleasePoint(releasePose,shield);
      const float scale=visual::ModelScale(scene_.Player().outfit.model);
      const float sx=std::sin(actor.facing)*scale,cx=std::cos(actor.facing)*scale;
      const DirectX::XMFLOAT3 origin{event.position.x+cx*local.x+sx*local.z,event.height+local.y*scale,
        event.position.z-sx*local.x+cx*local.z};
      effects_.Emit(event,&origin);
    } else effects_.Emit(event);
  }
  effects_.TrackProjectiles(scene_);
  const auto dashPosition=scene_.Player().position;
  effects_.TrackDash({dashPosition.x,scene_.Player().worldHeight,dashPosition.z},scene_.Player().dashing,dt,
    scene_.Player().dashing?motion::DashSpeed(scene_.Player().dashPhase):0);
  if (command.haltMovement || scene_.Player().health<=0) effects_.CancelDash();
  if (scene_.Player().health<=0) effects_.CancelTrails();
  if (wasSparring && !scene_.Sparring()) effects_.CancelTrail(scene_.Trainer().id);
  playerPose_.Update(strikeFacing,scene_.Player().groundMovementDistance,scene_.Player().grounded && !scene_.Player().dashing,
    scene_.Player().health>0,scene_.Player().attackFlash*5,dt,scene_.Player().dashing || scene_.Player().dashed,
    scene_.Player().attacking?42.f:22.f);
  const auto velocity=scene_.Player().velocity;
  const auto applyImpacts=[&](animation::State& state,rpg::EntityId actor,bool alive,float facing) {
    if (!alive) return;
    for (std::size_t i=0;i<step.events.count;++i) {
      const auto& event=step.events.values[i];
      if (event.actor==actor && (event.kind==rpg::CombatVisualKind::Hurt ||
          event.kind==rpg::CombatVisualKind::Hit || event.kind==rpg::CombatVisualKind::HeavyHit)) {
        const auto profile=event.kind==rpg::CombatVisualKind::Hurt?animation::ImpactProfile{}:
          animation::ClassImpact(event.school,event.heavy || event.kind==rpg::CombatVisualKind::HeavyHit);
        // Contacts carry the incoming attack direction. Rear hits bend forward;
        // lateral contacts roll the body instead of always throwing it backward.
        state.ApplyImpact(std::clamp(event.elapsed,0.f,dt),std::sin(event.facing-facing),profile,-std::cos(event.facing-facing));
      }
    }
  };
  bool castStarted=false,dashImpact=false,dashFinished=false;
  float dashEndElapsed=0;
  for(std::size_t i=0;i<step.events.count;++i) {
    // Guard already has a physical left-arm action. Do not stack the
    // two-handed healing gesture over a shield transfer.
    castStarted|=step.events.values[i].kind==rpg::CombatVisualKind::Mend &&
      !(playerFrame.classId==rpg::ClassId::Warrior && playerFrame.outfit.shield);
    const auto& event=step.events.values[i];
    if (event.kind==rpg::CombatVisualKind::DashImpact || event.kind==rpg::CombatVisualKind::DashStop) {
      dashImpact=event.kind==rpg::CombatVisualKind::DashImpact; dashFinished=true; dashEndElapsed=event.elapsed;
    }
  }
  const float forwardAcceleration=command.haltMovement?0:
    ((velocity.x-previousVelocity.x)*std::sin(playerPose_.facing)+
     (velocity.z-previousVelocity.z)*std::cos(playerPose_.facing))/dt;
  const float rootYawRate=std::remainder(playerPose_.facing-previousFacing,6.2831853f)/dt;
  playerAnimation_.Update(dt,scene_.Player().height,scene_.Player().verticalSpeed,scene_.Player().movementDistance,
    scene_.Player().health>0,playerPose_.attack,
    scene_.Player().landingSpeed,scene_.Player().landingElapsed,forwardAcceleration,castStarted,
    rootYawRate,true);
  applyImpacts(playerAnimation_,0,scene_.Player().health>0,playerPose_.facing);
  for(std::size_t i=0;i<dummyAnimations_.size();++i) {
    const auto& dummy=scene_.Dummies()[i]; auto& reaction=dummyAnimations_[i];
    if(!scene_.ShowsDummy(dummy)) {reaction.Reset();continue;}
    reaction.Update(dt,0,0,0,true,0);
    applyImpacts(reaction,dummy.id,true,DirectX::XM_PI);
  }
  playerAnimation_.UpdateDash(dt,scene_.Player().dashing,scene_.Player().dashPhase,dashImpact,scene_.Player().health>0,dashFinished,dashEndElapsed);
  playerAnimation_.pose.attackSeconds=scene_.Player().attackSeconds;
  playerAnimation_.pose.retreat=scene_.Player().retreat;
  if(playerFrame.dashing)playerAnimation_.pose.dodgeSide=float(playerFrame.dodgeSide);
  else if(!playerAnimation_.pose.dash && !playerAnimation_.pose.dashBrake)playerAnimation_.pose.dodgeSide=0;
  if(rpg::DescribeClass(scene_.Player().classId).range>3 && scene_.Player().attacking)
    playerAnimation_.pose.attackSeconds=-1;
  playerAnimation_.actions.Update(dt,scene_.Player().classId,scene_.Player().attackSeconds,scene_.Player().heavy,
    scene_.Player().recovery?std::min(.30f,scene_.Player().recoveryProgress*1.5f):playerAnimation_.castAge,scene_.Player().health>0,scene_.Player().technique,scene_.Player().signature,scene_.Player().opening,-1,scene_.Player().attackAbility);
  playerAnimation_.pose.action=playerAnimation_.actions.pose;
  // Bind the free forearm, then draw the wrap tight. The hands approach at
  // mid-stroke and return to equipment grips before each healing pulse.
  if(playerFrame.wrapPhase>0) {
    auto& a=playerAnimation_.pose.action;
    const float phase=playerFrame.wrapPhase;
    const float arc=std::sin(DirectX::XM_PI*phase);
    const float reach=arc*arc;
    const float pull=std::sin(DirectX::XM_2PI*phase)*reach;
    const float factor=playerFrame.outfit.shield?.42f:1.f;
    a.left=a.left+animation::ActionVector{.21f*reach-.055f*pull,.23f*reach,.12f*reach}*factor;
    a.right=a.right+animation::ActionVector{-.17f*reach-.085f*pull,.11f*reach+.048f*pull,.09f*reach};
    a.pitch+=.18f*reach;
    a.yaw-=.13f*reach+.05f*pull;
    a.hip-=.045f*reach;
  }
  if(scene_.Player().classId!=rpg::ClassId::Warrior) playerAnimation_.pose.cast=0;
  playerAnimation_.pose.heavyAttack=scene_.Player().heavy;
  playerAnimation_.SettleWeapon(dt,scene_.Player().health>0);
  const float lateralAcceleration=command.haltMovement?0:
    ((velocity.x-previousVelocity.x)*std::cos(playerPose_.facing)-
     (velocity.z-previousVelocity.z)*std::sin(playerPose_.facing))/dt;
  motion::Spring(playerAnimation_.pose.bank,playerAnimation_.bankVelocity,
    scene_.Player().grounded?std::clamp(lateralAcceleration/50.f,-1.f,1.f):0.f,18.f,dt);
  if (!scene_.Player().attacking) { playerPose_.attack=0; playerPose_.attackVelocity=0; effects_.CancelTrail(0); }
  if (command.haltMovement) effects_.CancelTrail(0);
  if (command.haltMovement) playerAnimation_.CancelDash();
  playerAnimation_.pose.lean*=1-playerAnimation_.pose.dash;
  const float dx=scene_.Player().position.x-previousPosition.x,dz=scene_.Player().position.z-previousPosition.z;
  const float moved=std::hypot(dx,dz),c=std::cos(playerPose_.facing),s=std::sin(playerPose_.facing);
  playerAnimation_.locomotion.Update(dt,scene_.Player().groundMovementDistance,moved>.000001f?(s*dx+c*dz)/moved:0,
    moved>.000001f?(c*dx-s*dz)/moved:0,motion::AngleDelta(previousFacing,playerPose_.facing)/dt,
    scene_.Player().grounded,scene_.Player().verticalSpeed,scene_.Player().height,scene_.Player().health>0,scene_.Player().landingElapsed);
  playerAnimation_.pose.motion=playerAnimation_.locomotion.pose;
  const auto weaponForm=rpg::WeaponFor(scene_.Player().classId).form;
  const bool hasWeapon=scene_.Player().outfit.weapon;
  const bool staff=rpg::StaffWeapon(weaponForm);
  const bool prayer=weaponForm==rpg::WeaponForm::Scepter;
  const bool bow=weaponForm==rpg::WeaponForm::Handbow;
  const bool blade=weaponForm==rpg::WeaponForm::Blade||weaponForm==rpg::WeaponForm::Mace||weaponForm==rpg::WeaponForm::Cleaver;
  const auto equipment=hasWeapon&&staff?playerclips::Equipment::Staff:
    hasWeapon&&blade?playerclips::Equipment::Sword:hasWeapon&&bow?playerclips::Equipment::Bow:playerclips::Equipment::None;
  if(scene_.Player().health>0) animation::ApplyAuthoredLocomotion(playerAnimation_,dt,equipment);
  const auto school=scene_.Player().classId;
  const int heroStyle=animation::HeroStyle(school);
  auto& heroPose=playerAnimation_.pose;
  const ClashContacts clash(step.events);
  AdvanceGuard(heroPose.clash,playerFrame,clash,dt,command.haltMovement);
  heroPose.heroStyle=hasWeapon&&scene_.Player().health>0?heroStyle:-1;
  if(heroPose.heroStyle>=0)for(std::size_t i=0;i<step.events.count;++i) {
    const auto& event=step.events.values[i];
    if(event.actor!=0)continue;
    if(event.kind==rpg::CombatVisualKind::BarrierHit || event.kind==rpg::CombatVisualKind::PrayerWard) {
      heroPose.reaction=!event.evaded?hero::Action::Ward:std::sin(event.facing-playerPose_.facing)>0?
        hero::Action::EvadeLeft:hero::Action::EvadeRight;
    } else if(event.kind==rpg::CombatVisualKind::Hurt) {
      // Keep a partial block visible if some damage also got through.
      if(heroPose.reaction==hero::Action::Ward && heroPose.reactionAge<=dt)continue;
      heroPose.reaction=hero::Action::Stagger;
    } else continue;
    heroPose.reactionAge=std::clamp(event.elapsed,0.f,dt);
  }
  playerAnimation_.authoredWeapon.Update(dt,scene_.Player().attackSeconds,scene_.Player().heavy,staff||prayer,
    scene_.Player().health>0&&hasWeapon&&(staff||blade||bow||prayer)&&(!playerFrame.dashing || bow)&&!command.haltMovement,scene_.Player().attackRate,bow,
    scene_.Player().attackAbility,heroStyle);
  // The weapon controller normally follows through for 1.35 seconds,
  // longer than gameplay recovery. Retire that tail in the controller
  // itself so neither the first idle frame nor the next queued stroke
  // can resurrect the already replaced sword pose.
  auto& weaponMotion=playerAnimation_.authoredWeapon;
  if(shieldBlend>0) {
    weaponMotion.weight*=1-shieldBlend;
    heroPose.carriedAttackWeight*=1-shieldBlend;
    if(shieldBlend>=1 && !playerFrame.attacking) {
      weaponMotion.tail=false;weaponMotion.cancelAge=1;
      playerAnimation_.weaponReleaseAge=1;
      shieldTransferTime_=0;
    }
  }
  animation::ApplyWeapon(heroPose,weaponMotion);
  if(shieldBlend>0) {
    heroPose.heroTechnique*=1-shieldBlend;
    if(shieldBlend>=1) {
      // Clear the fallback swing too. Otherwise an empty clock means
      // "untimed attack" and snaps the wrist back to full extension.
      heroPose.attackSeconds=-1;
      playerPose_.attack=playerPose_.attackVelocity=0;
    }
  }
  const auto& body=playerAnimation_.pose;
  const auto& player=scene_.Player();
  heroPose.focusPoint={};heroPose.focusWeight=focusWeight;
  if(heroPose.heroStyle>=0 && player.attacking && lockedTarget)
    heroPose.focusPoint=LocalAim(player.position,player.worldHeight,playerPose_.facing,
      player.outfit.model,lockedTarget->position,lockedTarget->contactHeight);
  if(player.health<=0)hairMotion_.Reset();
  else hairMotion_.Update(dt,playerPose_.facing+body.action.yaw*.6f+body.strikeYaw*.45f,
    player.movementDistance/dt,forwardAcceleration,player.verticalSpeed,body.landing,body.bank,body.hitSide);
  playerAnimation_.pose.hair=hairMotion_.Pose();
  const auto footfall=playerFeet_.Update(dt,scene_.Player().position,playerPose_.facing,scene_.Player().grounded && !scene_.Player().dashing,
    scene_.Player().health>0,playerAnimation_.pose,scene_.Player().outfit.model,scene_.Player().outfit.boots,
    scene_.Player().outfit.shield);
  // Feed the cloth the fitted sleeves, heel sweeps and collar from this
  // contact tick. No extra integration during colour or shadow rendering.
  if(player.health>0)playerAnimation_.UpdateCloak(dt,player.movementDistance,player.verticalSpeed,
    forwardAcceleration,rootYawRate);
  std::optional<CharacterPose> defender;
  const auto guardPose=[&]() -> const CharacterPose& {
    if(!defender)defender=BuildCharacterPose(playerPose_.attack,playerPose_.gait,player.outfit.shield,
      playerAnimation_.pose,weaponForm,player.outfit.model);
    return *defender;
  };
  const auto& enemies=scene_.Combatants();
  presentation::Bind(enemyActors_,enemies,scene_.Trainer());
  for (std::size_t i=0;i<enemyActors_.size();++i) {
    const auto& enemy=i<enemies.size()?enemies[i]:scene_.Trainer();
    if (i==enemies.size() && !wasSparring && scene_.Sparring()) {
      enemyActors_[i].Reset(enemy);
    }
    const bool active=scene_.Player().health>0 && enemy.health>0 && (i<enemies.size() || scene_.Sparring());
    auto& actor=enemyActors_[i];
    actor.defeat.UpdatePose(dt,enemy.health>0,actor.motion.attack,actor.motion.phase,
      actor.animation.pose.travel,actor.Gesture(),float(actor.clock));
    if(enemy.health>0)actor.clock+=dt;
    auto& releaseAge=enemyActors_[i].animation.enemyReleaseAge;
    releaseAge=std::min(1.f,releaseAge+dt);
    float obstruction=-1;
    bool struck=false,released=false;
    auto outcome=rpg::BeastOutcome::None;
    for(std::size_t eventIndex=0;eventIndex<step.events.count;++eventIndex) {
      const auto& event=step.events.values[eventIndex];
      if(event.actor==enemy.id && event.kind==rpg::CombatVisualKind::BeastCollision)
        obstruction=std::clamp(event.elapsed,0.f,dt);
      if(event.actor==enemy.id && (event.kind==rpg::CombatVisualKind::Hit || event.kind==rpg::CombatVisualKind::HeavyHit))
        struck=true;
      if(event.actor==enemy.id && (event.kind==rpg::CombatVisualKind::EnemySwing || event.kind==rpg::CombatVisualKind::BeastBite || event.kind==rpg::CombatVisualKind::BeastCharge || event.kind==rpg::CombatVisualKind::EnemyLance)) {
        released=true;outcome=event.beastOutcome;
        releaseAge=std::clamp(event.elapsed,0.f,dt);
      }
    }
    if(!active || enemy.windup>0) releaseAge=1;
    const float strike=EnemyStrike(enemy,active,releaseAge);
    const float turnRate=motion::AngleDelta(enemyActors_[i].motion.facing,enemy.facing)/dt;
    // Enemy heading is already smoothed by simulation, then frozen for attacks.
    // Use it exactly so the character always faces the displayed damage cone.
    enemyActors_[i].motion.Update(enemy.facing,enemy.movementDistance,true,enemy.health>0,strike,dt,true);
    auto& movement=enemyActors_[i].movement;
    movement.Update(enemy.position.x,enemy.position.z,enemy.facing,dt,enemy.health>0);
    enemyActors_[i].animation.Update(dt,0,0,enemy.movementDistance,enemy.health>0,strike,0,0,movement.acceleration);
    motion::Spring(enemyActors_[i].animation.pose.bank,enemyActors_[i].animation.bankVelocity,
      enemy.health>0?std::clamp(movement.lateralAcceleration/50.f,-1.f,1.f):0.f,18.f,dt);
    applyImpacts(enemyActors_[i].animation,enemy.id,enemy.health>0,enemy.facing);
    AdvanceOpponent(actor.animation.pose.clash,enemy,playerFrame,clash,scene_.Warnings(),dt,active && !command.haltMovement);
    actor.frontier.Advance(dt,enemy,movement,released?releaseAge:1.f,active,struck);
    if(enemy.Beast()) {
      const auto p=scene_.Player().position;
      const bool detailed=std::hypot(enemy.position.x-p.x,enemy.position.z-p.z)<40;
      if(enemy.id==rpg::TuskHunt::id) {
        // Preload the shoulders on the exact target lock. This drives the
        // authored boar's gait without scheduling a second ordinary attack.
        auto pose=enemy;
        const auto& h=scene_.World().watch.hunt;
        using Phase=rpg::TuskHunt::Phase;
        if(h.phase==Phase::Lock || h.phase==Phase::Stamp)
          pose.windup=pose.WindupDuration()*(h.Pulse()?std::max(0.f,1-h.time/rpg::TuskHunt::warn):1-h.Fraction());
        actor.beast.Update(dt,pose,movement,actor.animation.pose,releaseAge,active,detailed,outcome,struck,&p,obstruction);
      } else {
        auto target=p;
        float highGuard=0;
        if(enemy.kind==rpg::EnemyKind::Wolf && enemy.windup>0 && player.outfit.shield &&
           player.guardWindow>0 && player.barrier>0 && active && detailed) {
          // A raised plate intercepts the bite before the chest. Project
          // only along the committed heading, so a dodge cannot steer it.
          // BeastLocomotion freezes the distance at hind-foot takeoff.
          const float sx=std::sin(enemy.facing),sz=std::cos(enemy.facing);
          const auto plate=SpellReleasePoint(guardPose(),true);
          const float scale=visual::ModelScale(player.outfit.model);
          const float plateX=scale*(c*plate.x+s*plate.z);
          const float plateZ=scale*(c*plate.z-s*plate.x);
          const float lateral=(p.x+plateX-enemy.position.x)*sz-(p.z+plateZ-enemy.position.z)*sx;
          if(s*sx+c*sz<-.25f && std::abs(lateral)<.52f*scale) {
            // The open mandible trails the nasal tip by a different
            // distance in the low snap and the leader's overhead bite.
            const bool leader=presentation::BeastLocomotion::Elite(enemy);
            if(leader)highGuard=std::clamp((scale*plate.y-.76f)/.32f,0.f,1.f);
            const float inset=leader?.18f:.30f;
            const float stop=std::clamp(-sx*plateX-sz*plateZ-inset,0.f,leader?.334f:.181f);
            target.x-=sx*stop;
            target.z-=sz*stop;
          }
        }
        actor.beast.Update(dt,enemy,movement,actor.animation.pose,releaseAge,active,detailed,outcome,struck,&target,obstruction,highGuard);
      }
      for(unsigned contact=0;contact<actor.beast.feet.count;++contact)creatureSteps_.Add(actor.beast.feet.events[contact],p);
      actor.motion.phase=actor.beast.phase;
      actor.animation.pose.travel=actor.beast.travel;
      continue;
    }
    const float actionSeconds=EnemyAttackSeconds(enemy,active,releaseAge);
    enemyActors_[i].animation.pose.attackSeconds=actionSeconds;
    enemyActors_[i].animation.pose.heavyAttack=enemy.kind==rpg::EnemyKind::Captain || enemy.kind==rpg::EnemyKind::Reaver;
    const auto gestureClass=enemy.kind==rpg::EnemyKind::Wraith?rpg::ClassId::Mage:
      enemy.kind==rpg::EnemyKind::Reaver?rpg::ClassId::Demonologist:enemy.Boss()?rpg::ClassId::Paladin:rpg::ClassId::Warrior;
    enemyActors_[i].animation.actions.Update(dt,gestureClass,actionSeconds,
      enemyActors_[i].animation.pose.heavyAttack || enemy.kind==rpg::EnemyKind::Wraith,-1,active,false,enemy.Boss(),false,enemy.Boss()?int(enemy.bossAttack):-1);
    enemyActors_[i].animation.pose.action=enemyActors_[i].animation.actions.pose;
    if(enemy.kind==rpg::EnemyKind::Wraith) {
      enemyActors_[i].animation.pose.attackSeconds=-1;
      enemyActors_[i].animation.pose.cast=0;
    }
    enemyActors_[i].animation.SettleWeapon(dt,active);
    enemyActors_[i].feet.Update(dt,enemy.position,enemy.facing,true,enemy.health>0,enemyActors_[i].animation.pose);
    enemyActors_[i].animation.locomotion.Update(dt,enemy.movementDistance,movement.forward,movement.right,turnRate,true,0,0,enemy.health>0);
    enemyActors_[i].animation.pose.motion=enemyActors_[i].animation.locomotion.pose;
  }
  UpdateFaces(dt);
  const auto plateContact=[&](rpg::EntityId id,const DirectX::XMFLOAT3* muzzle=nullptr) {
    const auto plate=castfx::FromPose(guardPose(),{player.position.x,player.worldHeight,player.position.z},
      playerPose_.facing,weaponForm,true,hasWeapon,player.health>0,player.outfit.model);
    if(muzzle)return castfx::ShieldContact(plate,*muzzle);
    for(std::size_t n=0;n<enemies.size();++n) {
      const auto& foe=enemies[n];
      if(foe.id!=id || !foe.Beast())continue;
      const auto& actor=enemyActors_[n];
      const auto tip=actor.beast.Mouth(foe.position,actor.motion.facing,
        foe.kind==rpg::EnemyKind::Wolf,float(actor.clock),actor.motion.attack);
      return castfx::ShieldContact(plate,tip);
    }
    return plate.focus;
  };
  // Publish one solution for the character draw, blade trails and impact.
  // Once contact has happened the weapon recoils from that point, even
  // when the player turns away or lowers the shield immediately.
  for(std::size_t i=0;i<enemies.size();++i) {
    auto& actor=enemyActors_[i];
    const auto& reaction=actor.animation.pose.clash;
    if(reaction.blockAge<.24f && clash.blocked!=actor.id) {
      actor.brace=actor.brace>0?1-animation::SmoothStep((reaction.blockAge-.035f)/.205f):0;
      continue;
    }
    actor.brace=0;
    if(!player.outfit.shield || (reaction.approach<0 && reaction.blockAge>=.24f))continue;
    authored::Gesture contact{};
    MeetShield(contact,reaction,enemies[i],actor.motion.facing,player,playerPose_.facing,guardPose());
    actor.plate=contact.braceTarget;actor.brace=contact.braceWeight;
  }
  for(std::size_t i=0;i<step.events.count;++i) {
    const auto& event=step.events.values[i];
    if(plateHit(event)) {
      // Lock the spark to the impact on the shield face at release.
      const auto socket=plateContact(event.target);
      auto contact=event;
      contact.source={socket.x,socket.z};contact.sourceHeight=socket.y;
      contact.discipline=true;
      effects_.Emit(contact);
      continue;
    }
    const bool beast=event.kind==rpg::CombatVisualKind::BeastBite || event.kind==rpg::CombatVisualKind::BeastCharge;
    if(!beast && event.kind!=rpg::CombatVisualKind::EnemyLance && event.kind!=rpg::CombatVisualKind::EnemyExecution)continue;
    const auto enemy=std::find_if(enemies.begin(),enemies.end(),[&](const presentation::ActorFrame& e){return e.id==event.actor;});
    const auto actor=std::find_if(enemyActors_.begin(),enemyActors_.end(),[&](const presentation::Actor& a){return a.id==event.actor;});
    if(enemy!=enemies.end() && actor!=enemyActors_.end()) {
      if(beast) {
        if(event.beastOutcome==rpg::BeastOutcome::Obstructed)continue;
        // Use the rendered jaw/tusk socket once. A dodge or retarget in the
        // next frame cannot drag this strike through the air after the hero.
        const auto mouth=actor->beast.Mouth(enemy->position,actor->motion.facing,
          enemy->kind==rpg::EnemyKind::Wolf,float(actor->clock),actor->motion.attack);
        auto contact=event;
        if(player.outfit.shield && clash.blocked==event.actor) {
          // The tusk or jaw path and the metal flash terminate at one
          // world-space point, even if the defender immediately strafes.
          const auto socket=plateContact(event.actor,&mouth);
          contact.destination={socket.x,socket.z};
          contact.destinationHeight=socket.y-rpg::WorldMap::Height(contact.destination);
        } else if(contact.beastOutcome==rpg::BeastOutcome::Hit || contact.beastOutcome==rpg::BeastOutcome::Absorbed ||
           contact.beastOutcome==rpg::BeastOutcome::Partial) {
          const auto center=event.destination;
          const auto floor=rpg::WorldMap::Height(center);
          const float base=event.destinationHeight;
          contact.destinationHeight=std::clamp(mouth.y-floor,base+.31f,base+1.24f);
        }
        effects_.Emit(contact,&mouth);
      } else {
        const auto origin=castfx::FromEnemy(*enemy,*actor).focus;effects_.Emit(event,&origin);
      }
    } else effects_.Emit(event);
  }
  for(unsigned i=0;i<creatureSteps_.count;++i)effects_.EmitFootstep(creatureSteps_.events[i],simulation_.Map());
  const auto track=[&](rpg::EntityId id,rpg::Vec2 position,float height,const motion::Actor& motion,
    const animation::Sample& animation,bool shield,bool armed) {
    if (!armed) { effects_.CancelTrail(id); return; }
    if (!effects_.Tracking(id)) return;
    const auto form=id==0?rpg::WeaponFor(scene_.Player().classId).form:rpg::WeaponForm::Blade;
    const auto model=id==0?scene_.Player().outfit.model:visual::BodyModel::Male;
    const auto pose=BuildCharacterPose(motion.attack,motion.gait,shield,animation,form,model);
    const auto point=[&](float distance) -> DirectX::XMFLOAT3 {
      auto p=pose.WeaponPoint(distance);const float scale=visual::ModelScale(model);p={p.x*scale,p.y*scale,p.z*scale};
      return {position.x+std::cos(motion.facing)*p.x+std::sin(motion.facing)*p.z,height+p.y,
        position.z-std::sin(motion.facing)*p.x+std::cos(motion.facing)*p.z};
    };
    effects_.TrackWeapon(id,point(rpg::weaponTraceRoot),point(rpg::WeaponTraceTip(form)));
  };
  track(0,scene_.Player().position,scene_.Player().worldHeight,playerPose_,playerAnimation_.pose,
    scene_.Player().outfit.shield,
    scene_.Player().health>0 && scene_.Player().outfit.weapon);
  for (std::size_t i=0;i<enemyActors_.size();++i) {
    const auto& enemy=i<enemies.size()?enemies[i]:scene_.Trainer();
    // The original hostile trail was a sword sampled on the player rig.
    // Track the same rigid blade and shoulder correction as the hostile draw.
    if(i<enemies.size() && player.health>0 && enemy.health>0 && !enemy.Beast() &&
       enemy.kind!=rpg::EnemyKind::Wraith && effects_.Tracking(enemy.id)) {
      using namespace DirectX;
      const auto& foe=enemyActors_[i];
      const bool axe=enemy.kind==rpg::EnemyKind::Captain || enemy.kind==rpg::EnemyKind::Reaver;
      const auto asset=axe?authored::Asset::Orc:authored::Asset::Skeleton;
      const auto& bind=axe?authored::polearm::axe:authored::polearm::spear;
      const auto gesture=foe.Gesture();
      const auto rig=authored::Pose(asset,float(foe.clock),foe.motion.phase,foe.motion.attack,
        foe.animation.pose.travel,gesture);
      const auto world=XMLoadFloat4x4(&rig.joints[authored::polearm::socket])*XMMatrixRotationY(foe.motion.facing)*
        XMMatrixTranslation(enemy.position.x,rpg::WorldMap::Height(enemy.position),enemy.position.z);
      XMFLOAT3 root,tip;
      XMStoreFloat3(&root,XMVector3TransformCoord(XMVectorLerp(XMLoadFloat3(&bind.grip),XMLoadFloat3(&bind.edge),.46f),world));
      XMStoreFloat3(&tip,XMVector3TransformCoord(XMLoadFloat3(&bind.edge),world));
      effects_.TrackWeapon(enemy.id,root,tip);
      continue;
    }
    track(enemy.id,enemy.position,rpg::WorldMap::Height(enemy.position),enemyActors_[i].motion,enemyActors_[i].animation.pose,false,
      scene_.Player().health>0 && enemy.health>0 && !enemy.Beast() && enemy.kind!=rpg::EnemyKind::Wraith && (i<enemies.size() || scene_.Sparring()));
  }
  UpdateCamera(dt);
  return footfall;
}
void Game::UpdateFaces(float dt) {
  const auto player=scene_.Player().position;
  // Do not turn the eyes and head toward a newly selected actor while
  // the hands are still performing a committed strike on the old one.
  const auto& body=scene_.Player();
  const auto target=body.attacking && !body.shieldTransfer && rpg::AdvancedClass(body.classId)?
    scene_.FindActor(body.attackTarget):scene_.Target();
  const bool talking=scene_.Dialogue()!=rpg::QuestId::None;
  const bool shopping=interface_.panel==ui::Panel::Merchant;
  const bool alive=scene_.Player().health>0;
  facial::Aim aim;
  if(talking || shopping) {
    const auto npc=talking?scene_.DialoguePosition():rpg::WorldMap::quartermaster;
    aim=facial::LookAt(npc.x-player.x,rpg::WorldMap::Height(npc)-scene_.Player().worldHeight,npc.z-player.z,playerPose_.facing);
  } else if(target && target->health>0)
    aim=facial::LookAt(target->position.x-player.x,rpg::WorldMap::Height(target->position)-scene_.Player().worldHeight,target->position.z-player.z,playerPose_.facing);
  playerFace_.Update(dt,aim,scene_.Player().attacking?.85f:target && target->health>0?.25f:
    std::max(playerAnimation_.pose.cast,playerAnimation_.pose.action.open)*.35f,
    playerAnimation_.FacialImpact(),talking?.18f:0,alive);
  playerAnimation_.pose.face=playerFace_.pose;
  playerAnimation_.pose.lookAuthority=motion::Ease(playerAnimation_.pose.lookAuthority,
    (talking || shopping || (target && target->health>0))?1.f:0.f,16.f,dt);
  const auto& enemies=scene_.Combatants();
  for(std::size_t i=0;i<enemyActors_.size();++i) {
    const auto& enemy=i<enemies.size()?enemies[i]:scene_.Trainer();
    const bool active=alive && enemy.health>0 && (i<enemies.size() || scene_.Sparring());
    const float distance=std::hypot(enemy.position.x-player.x,enemy.position.z-player.z);
    const auto gaze=active && distance<8?facial::LookAt(player.x-enemy.position.x,scene_.Player().worldHeight-rpg::WorldMap::Height(enemy.position),
      player.z-enemy.position.z,enemyActors_[i].motion.facing):facial::Aim{};
    enemyActors_[i].face.Update(dt,gaze,active && distance<8?.65f:0,enemyActors_[i].animation.FacialImpact(),0,active);
    enemyActors_[i].animation.pose.face=enemyActors_[i].face.pose;
  }
  const auto npc=[&](facial::State& state,rpg::Vec2 position,float facing,bool interaction) {
    const float distance=std::hypot(player.x-position.x,player.z-position.z);
    const auto gaze=alive && distance<4?facial::LookAt(player.x-position.x,scene_.Player().worldHeight-rpg::WorldMap::Height(position),player.z-position.z,facing):facial::Aim{};
    state.Update(dt,gaze,0,0,interaction?.5f:distance<3?.12f:0);
  };
  npc(keeperFace_,rpg::WorldMap::questGiver,1.25f,talking && scene_.Dialogue()<rpg::QuestId::Watch8);
  npc(merchantFace_,rpg::WorldMap::quartermaster,0,shopping);
  worldView_.UpdateResidents(dt,player,alive,talking,scene_.DialoguePosition());
}
void Game::SetCameraOrbit(float yaw,float pitch,float distance) {
  InvalidateRenderLayout();
  if (!std::isfinite(yaw) || !std::isfinite(pitch) || !std::isfinite(distance)) return;
  yaw_=std::remainder(yaw,6.2831853f);
  pitch_=std::clamp(pitch,-.75f,1.1f); distance_=std::clamp(distance,3.f,18.f);
  freeLook_=false;
  // Explicit positioning is used by captures/tools; interactive input sets targets.
  UpdateCamera(0,true);
}
void Game::ResetMotion() {
  if(!simulation_.Gate().bell.Active()) {trialTape_.reset();practice_.reset();interface_.review={};}
  shieldTransferTime_=0;
  InvalidateRenderLayout();
  scene_.Capture(simulation_,scene_.Sequence());
  soundEvents_.Reset();soundDelivery_.Reset();
  freeLook_=false;movementYaw_=yaw_;
  creatureSteps_.Reset();
  interface_.ResetCombatFeedback();
  hud_.Capture(simulation_,scene_.Sequence());interface_.AdvanceHud(0,hud_);
  ++audioGeneration_;
  effects_.Reset();
  sustained_.Reset();
  playerPose_.Reset(scene_.Player().facing);
  playerAnimation_.Reset();
  hairMotion_.Reset();interface_.ResetFitting();
  for(auto& reaction:dummyAnimations_)reaction.Reset();
  playerFace_.Reset(1); keeperFace_.Reset(3); merchantFace_.Reset(2);
  worldView_.ResetResidents();
  playerFeet_.Reset(scene_.Player().position,scene_.Player().facing,scene_.Player().outfit.model);
  enemyActors_.clear();
  presentation::Bind(enemyActors_,scene_.Combatants(),scene_.Trainer());
  for(std::size_t i=0;i<enemyActors_.size();++i) {
    if(scene_.Player().health<=0 || (i==scene_.Combatants().size() && !scene_.Sparring())) {
      enemyActors_[i].motion.attack=0;
      enemyActors_[i].beast.gesture.jaw=enemyActors_[i].beast.jaw=0;
    }
  }
  UpdateCamera(0,true);
}
void Game::UpdateCamera(float dt,bool immediate) {
  // Keep the horizon stable: the actor jumps within the frame instead of
  // dragging the entire camera through the full ballistic arc.
  cameraYaw_=immediate?yaw_:motion::FollowAngle(cameraYaw_,yaw_,30.f,dt);
  if(!freeLook_)movementYaw_=cameraYaw_;
  cameraPitch_=immediate?pitch_:motion::Ease(cameraPitch_,pitch_,30.f,dt);
  const auto focus=OrbitPivot(scene_.Player().position,distance_,cameraPitch_,cameraYaw_);
  const float pivot=1.4f-.68f*SmoothRange((9.f-distance_)/2.5f)*SmoothRange(cameraPitch_/.45f);
  const float height=rpg::WorldMap::Height(scene_.Player().position)+scene_.Player().height*.35f+pivot;
  cameraHeight_=immediate?height:motion::Ease(cameraHeight_,height,18.f,dt);
  const rpg::Vec2 direction{-std::sin(cameraYaw_)*std::cos(cameraPitch_),-std::cos(cameraYaw_)*std::cos(cameraPitch_)};
  const float probe=immediate?distance_:std::max(distance_,cameraBoom_.distance);
  const float clearance=simulation_.CameraDistance(focus,cameraHeight_,direction,std::sin(cameraPitch_),probe);
  if (immediate) cameraBoom_.Reset(clearance);
  else cameraBoom_.Update(distance_,clearance,dt);
}

bool Game::CaptureRenderFrame(presentation::RenderFrame& frame,bool showInterface) const {
  frame.ready_=false;
  if(choosingCharacter_ || !hud_.Ready())return false;
  const auto begin=std::chrono::steady_clock::now();
  const auto count=scene_.Combatants().size()+1;
  if(enemyActors_.size()!=count)return false;
  // Identity checks prevent a roster replacement from attaching old bones to
  // a new actor. ResetMotion must publish/rebind both halves together.
  for(std::size_t i=0;i<count;++i) {
    const auto id=i<scene_.Combatants().size()?scene_.Combatants()[i].id:scene_.Trainer().id;
    if(enemyActors_[i].id!=id)return false;
  }
  static_assert(sizeof(presentation::RenderFrame::ActorVisual)<sizeof(presentation::Actor));
  frame.scene_=scene_;frame.hud_=hud_;frame.interface_=interface_;frame.language_=localization::Current();
  frame.time_=time_;frame.atmosphereTime_=atmosphereTime_;frame.facing_=playerPose_.facing;
  frame.debug_=debugOverlay_;
  frame.drawInterface_=showInterface && (hudVisible_ || interface_.HasPanels() || interface_.review.practice.Active() || scene_.Player().health<=0);
  const auto player=scene_.Player().position;const float y=scene_.Player().worldHeight;
  const rpg::Vec2 direction{-std::sin(cameraYaw_)*std::cos(cameraPitch_),-std::cos(cameraYaw_)*std::cos(cameraPitch_)};
  const float distance=cameraBoom_.distance;
  auto focus=OrbitPivot(player,distance_,cameraPitch_,cameraYaw_);
  if(hud_.Gate().bell.Choir() || hud_.Gate().bell.Peal()) {
    // At raid distance leave room for the far side of the cast. The
    // fixed centre cannot jump when a target dies or a crystal breaks.
    // Zooming in returns to the ordinary over-the-shoulder framing.
    const float extent=rpg::IronBell::Distance(player,rpg::IronBell::centre);
    const float lead=std::clamp((distance-7.f)/5.f,0.f,1.f)*
      std::min(.39f,1.85f/std::max(.01f,extent));
    focus.x+=lead*(rpg::IronBell::centre.x-focus.x);
    focus.z+=lead*(rpg::IronBell::centre.z-focus.z);
  }
  frame.camera_={{focus.x+direction.x*distance,cameraHeight_+std::sin(cameraPitch_)*distance,focus.z+direction.z*distance},
    {focus.x,cameraHeight_,focus.z},cameraYaw_};
  const auto playerOutfit=scene_.Player().outfit;
  frame.player_=PrepareCharacter(rpg::DescribeClass(scene_.Player().classId).range>3?0:playerPose_.attack,
    playerPose_.gait,playerOutfit,playerAnimation_.pose);
  if(frame.actors_.capacity()<count){frame.actors_.reserve(count);++renderStats_.actorGrowths;}
  frame.actors_.resize(count);
  for(std::size_t i=0;i<count;++i) {
    const auto& source=enemyActors_[i];auto& target=frame.actors_[i];
    target.id=source.id;target.facing=source.motion.facing;target.attack=source.motion.attack;
    target.gait=source.motion.gait;target.phase=source.motion.phase;target.clock=source.clock;
    target.travel=source.animation.pose.travel;target.gesture=source.Gesture();target.defeat=source.defeat;
  }
  if(scene_.Sparring()) {
    const auto& trainer=enemyActors_.back();
    auto stance=trainer.animation.pose;
    // A relaxed leading shoulder between practice cuts. Fade with the
    // actual strike and recoil, leaving foot anchors and contact times intact.
    const float ready=(1-std::clamp(stance.travel,0.f,1.f))*(1-std::clamp(stance.hit,0.f,1.f));
    stance.motion.yaw+=ready*(.093f+.026f*stance.sway);
    stance.motion.pitch+=ready*.024f;
    stance.motion.reach+=ready*(.041f+.014f*stance.breath);
    stance.lean+=.19f*stance.travel;
    frame.trainer_=PrepareCharacter(trainer.motion.attack,trainer.motion.gait,CharacterOutfit::Trainer(),stance);
  }
  frame.effects_=effects_;frame.sustained_=sustained_;
  frame.world_=worldView_.CapturePresentation();frame.merchant_=merchantFace_.pose;frame.keeper_=keeperFace_.pose;
  for(std::size_t i=0;i<frame.training_.size();++i) {
    const auto& reaction=dummyAnimations_[i].pose;
    frame.training_[i]=TrainingPropPose::FromRecoil(animation::ForwardRecoil(reaction),reaction.hitSide);
  }
  frame.warnings_={};
  for(unsigned i=0;i<scene_.Warnings().count;++i) {
    const auto& e=scene_.Warnings().rows[i].actor;
    if(e.kind!=rpg::EnemyKind::Wraith && !e.Boss())continue;
    const auto actor=std::find_if(enemyActors_.begin(),enemyActors_.end(),[&](const presentation::Actor& a){return a.id==e.id;});
    if(actor!=enemyActors_.end())frame.warnings_[i]=castfx::FromEnemy(e,*actor);
  }
  frame.preparing_=scene_.Player().recovery || (scene_.Player().attacking && rpg::DescribeClass(scene_.Player().classId).range>3 &&
    scene_.Player().attackSeconds<combat::StrokeStart(scene_.Player().heavy));
  auto sockets=castfx::Preview({player.x,y,player.z},{player.x,y+1.25f,player.z},playerPose_.facing);
  sockets.alive=scene_.Player().health>0;
  if(frame.preparing_ || effects_.NeedsPose() || scene_.Player().disciplineSeconds>0 || scene_.Player().guardWindow>0 || scene_.Player().elementMask!=0) {
    const bool shield=playerOutfit.shield;
    const auto form=rpg::WeaponFor(scene_.Player().classId).form;
    const auto pose=BuildCharacterPose(rpg::DescribeClass(scene_.Player().classId).range>3?0:playerPose_.attack,playerPose_.gait,shield,playerAnimation_.pose,form,playerOutfit.model);
    sockets=castfx::FromPose(pose,{player.x,y,player.z},playerPose_.facing,form,
      shield && !(scene_.Player().classId==rpg::ClassId::Scout && playerOutfit.weapon),playerOutfit.weapon,sockets.alive,playerOutfit.model);
  }
  frame.sockets_=sockets;
  frame.source_=renderSource_;frame.revision_=renderRevision_;
  frame.sequence_=++renderStats_.frames;frame.ready_=true;
  renderStats_.lastMicroseconds=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-begin).count();
  renderStats_.peakMicroseconds=std::max(renderStats_.peakMicroseconds,renderStats_.lastMicroseconds);
  return true;
}

bool Game::CaptureSelectionFrame(ui::SelectionFrame& frame) const {
  if(!choosingCharacter_)return false;
  frame.Capture(selection_);return true;
}
void Game::SetRenderViewport(int width,int height) {
  width=std::max(0,width);height=std::max(0,height);
  if(width==renderWidth_ && height==renderHeight_)return;
  renderWidth_=width;renderHeight_=height;InvalidateRenderLayout();
  interface_.CancelDrag();interface_.InvalidateHitRegions();
}
bool Game::ApplyRenderLayout(const ui::HudLayout& layout) {
  if(choosingCharacter_ || !layout.valid || layout.source!=renderSource_ || layout.revision!=renderRevision_ ||
     layout.publication!=renderStats_.frames || layout.publication<=appliedRenderLayout_ ||
     layout.width!=renderWidth_ || layout.height!=renderHeight_ || renderWidth_<=0 || renderHeight_<=0)return false;
  if(!interface_.ApplyLayout(layout))return false;
  appliedRenderLayout_=layout.publication;return true;
}
void Game::Render(Renderer& renderer,bool showInterface) {
  if(!renderer.FrameActive())return;
  if(choosingCharacter_) {
    if(!selectionFrame_)selectionFrame_=std::make_unique<ui::SelectionFrame>();
    if(!selectionLayout_)selectionLayout_=std::make_unique<ui::SelectionLayout>();
    if(CaptureSelectionFrame(*selectionFrame_)) {
      if(selectionFrame_->Draw(renderer,*selectionLayout_))selection_.ApplyLayout(*selectionLayout_);
    }
    return;
  }
  SetRenderViewport(renderer.Width(),renderer.Height());
  if(!renderFrame_)renderFrame_=std::make_unique<presentation::RenderFrame>();
  if(!CaptureRenderFrame(*renderFrame_,showInterface) || !renderFrame_->Draw(renderer,worldView_,renderLayout_) || !ApplyRenderLayout(renderLayout_)) {
    interface_.CancelDrag();interface_.InvalidateHitRegions();
  }
}

std::wstring Game::WindowTitle() const {
  return L"Mediterranean - Astral Frontier | Native prototype";
}

void Game::LoadHotbarSettings() {
  savedHotbars_.reset();std::string content;
  ui::Interface defaults;interface_.LoadHotbars(defaults.SaveHotbars());
  auto file=rosterFile_;file+=L".hotbars";
  if(profile::Read(file,content)==profile::ReadResult::Ready && interface_.LoadHotbars(content)) savedHotbars_=content;
}
bool Game::SaveHotbarSettings() {
  auto file=rosterFile_;file+=L".hotbars";
  const auto bars=interface_.SaveHotbars();
  if(savedHotbars_ && *savedHotbars_==bars) return true;
  if(profile::Write(file,bars,savedHotbars_?&*savedHotbars_:nullptr)!=profile::WriteResult::Saved) return false;
  savedHotbars_=bars;return true;
}
bool Game::SaveProgress() {
  const auto content=simulation_.Save();
  const auto result=profile::Write(saveFile_,content,savedSnapshot_?&*savedSnapshot_:nullptr);
  switch(result) {
  case profile::WriteResult::Saved:savedSnapshot_=content;Notify("Progress saved.");break;
  case profile::WriteResult::Conflict:Notify("Save changed outside this game. F9 loads it; current progress was not written.");break;
  case profile::WriteResult::Busy:Notify("Another game is saving this character. Try again.");break;
  case profile::WriteResult::Error:Notify("Save failed. Previous save retained. Check project folder access.");break;
  }
  if(result==profile::WriteResult::Saved) {
    if(!SaveHotbarSettings()) Notify("Progress saved; action-bar settings could not be saved (external change or file access).");
  }
  return result==profile::WriteResult::Saved;
}

void Game::LoadProgress() {
  std::string content;
  if(profile::Read(saveFile_,content)!=profile::ReadResult::Ready) {Notify("No valid save found.");return;}
  rpg::Simulation candidate;
  if(!candidate.Load(content) || candidate.Class()!=simulation_.Class() || !RestoreSnapshot(content)) {
    Notify("Save rejected. Current progress retained.");return;
  }
  savedSnapshot_=std::move(content);
  LoadHotbarSettings();
}
