#pragma once
#include "game/Motion.h"
#include "engine/Sole.h"
#include "game/AttackMotion.h"
#include "game/LocomotionClips.h"
#include "game/FaceMotion.h"
#include "game/ActionClips.h"
#include "engine/PlayerClips.h"
#include "engine/HeroMotion.h"
#include "game/AuthoredWeapon.h"
#include "game/CloakMotion.h"
#include "game/HairMotion.h"
#include <array>

// Presentation-only channels; no collision, combat timing or durable save data.
namespace animation {
inline float Unit(float value) { return std::isfinite(value)?std::clamp(value,0.f,1.f):0; }
inline float Signed(float value) { return std::isfinite(value)?std::clamp(value,-1.f,1.f):0; }
inline float SmoothStep(float value) { const float t=Unit(value); return t*t*(3-2*t); }
struct Foot { float x=0,y=.17f,z=0,yaw=0,pitch=0; };
// Persistent presentation state, advanced on the same actor as the
// cloth and boots. Retain the angular velocity between solved poses.
struct TassetSwing {
  float angle=0,rate=0;
  float Advance(float lift,float dt) {
    // A knee can push a hanging plate out, but cannot pull it back.
    // Retain some angular speed when the thigh starts to drop. The
    // leather and gravity bring the plate back against the leg.
    const float prior=angle;
    motion::Spring(angle,rate,0.f,19.f,dt);
    if(angle<lift) {
      rate=std::clamp((lift-prior)/dt,0.f,5.5f);
      angle=lift;
    }
    if(angle>1.24f){angle=1.24f;rate=0;}
    return angle;
  }
};
// Event ages live on the actor so a render pass, a camera change or a
// second observer cannot advance a block or borrow another enemy's recoil.
struct ClashMotion {
  float guard=0,blockAge=1,returnAge=1;
  float counter=-1; // Accepted basic attack clock, through its recovery.
  float approach=-1,approachWeight=0; // Opponent wind-up and release blend.
};
struct Sample {
  ClashMotion clash{};
  float expressionMix=1,lookAuthority=0;
  float breath=0,sway=0,air=0,rise=0,landing=0,hit=0,travel=0;
  float hitSide=0;
  float hitForward=0;
  bool directedHit=false;
  std::array<Foot,2> feet{};
  std::array<visual::Sole,2> soles{},departureSoles{};
  float grade=0,crossfall=0; // body support under the root, independent of swing height
  std::array<float,2> feetReachWeight{1,1}; // Support or anticipated touchdown.
  bool feetActive=false;
  float baseSettled=1; // hand off from world foot locks to the stationary attack stance
  bool pelvisStabilized=false;
  float pelvisLimit=0; // Stateful contact recovery; never advanced by rendering.
  float lean=0;
  float dash=0,dashBrake=0,dashImpact=0,dashPhase=0,dashLoad=0;
  float cast=0;
  float attackSeconds=-1;
  bool heavyAttack=false;
  float carriedAttackSeconds=-1,carriedAttackWeight=0;
  bool carriedHeavyAttack=false;
  float takeoff=0,bank=0;
  float landingSeconds=-1; // Accepted landing clock for authored clip sampling.
  float support=0,clothSide=0,clothBack=0;
  HairPose hair;
  CloakSample cloak;
  BootSweep bootSweep{};
  std::array<TassetSwing,2> tassetSwing{};
  CloakYoke yoke{};
  std::array<Foot,2> departureFeet{};
  std::array<float,2> departureReachWeight{1,1};
  float departure=0,departureSupport=0;
  float departurePelvisLimit=0;
  bool departurePelvisStabilized=false;
  MotionChannels motion;
  // Player-only authored gait. World foot anchors remain authoritative.
  playerclips::Frame authoredMotion{};
  std::array<float,4> gaitWeights{};
  float runBlend=0;
  bool authoredGait=false;
  float authoredBlend=1;
  float authoredPhase=0,authoredClock=0;
  playerclips::Equipment authoredEquipment=playerclips::Equipment::None;
  playerclips::Frame authoredStrike{};
  float authoredStrikeWeight=0,authoredStrikePhase=0;
  float authoredReady=0,authoredEntryReady=-1;
  bool authoredStrikeHeavy=false;
  CombatWeight authoredAccent{};
  CombatWeight authoredMechanics{};
  bool authoredMechanicsTracked=false;
  facial::Pose face;
  ActionChannels action;
  bool retreat=false;
  float dodgeSide=0; // Preserve the leading side into the catch step.
  float flightPhase=-1; // Actual ballistic progress; -1 keeps preview fallback.
  float flightArms=-1,armLandingSeconds=-1; // Independent contact/recovery blend.
  float armContactWeight=1,armDepartureBlend=0;
  playerclips::Frame armContact{},armDeparture{};
  // Populated only by the four playable hero rigs. Reactions are visual
  // consequences of accepted events, never a second combat timer.
  int heroStyle=-1;
  hero::Action reaction=hero::Action::Idle;
  float reactionAge=2;
  hero::Pose heroStroke{};
  // Committed target in unscaled actor space. Length zero means no aim.
  DirectX::XMFLOAT3 focusPoint{};
  float focusWeight=0;
  float heroTechnique=0,heroSupport=1,strikeYaw=0;
  float elbowReserve=0;
  DirectX::XMFLOAT2 cuttingEdge{};
  float swordDrive=0;
  float extendedFall=0; // Blend to falling only after ordinary jump descent.
};
inline int HeroStyle(rpg::ClassId id) {
  using Id=rpg::ClassId;
  return id==Id::Warrior?0:id==Id::Scout?1:id==Id::Mage?2:id==Id::Priest?3:-1;
}
inline void ApplyWeapon(Sample& pose,const AuthoredWeaponController& weapon) {
  pose.heroSupport=combat::Smooth(weapon.support);
  pose.strikeYaw=weapon.StrikeYaw();
  pose.heroStroke=weapon.heroStroke;pose.heroTechnique=weapon.heroTechnique;
  pose.elbowReserve=weapon.elbowReserve;
  pose.cuttingEdge=weapon.cuttingEdge;
  pose.swordDrive=0;
  if(weapon.style==0 && weapon.weight>0 && weapon.runningEntry.x>0) {
    using namespace DirectX;
    // Evaluate from the live stride so a planted attack keeps its low
    // guard. Turn the entire grip before solving fingers and the elbow.
    const float run=Unit(pose.gaitWeights[0])*SmoothStep(pose.runBlend/.52f);
    const auto q=XMLoadFloat4(&pose.heroStroke.weapon);
    const auto advance=XMQuaternionRotationRollPitchYaw(-run*weapon.runningEntry.x,0,0);
    XMStoreFloat4(&pose.heroStroke.weapon,XMQuaternionNormalize(XMQuaternionMultiply(q,advance)));
    pose.heroStroke.side[1].reach.y+=run*weapon.runningEntry.y;
  }
  if(weapon.style==0 && !weapon.staff && !weapon.bow && weapon.clock>=0) {
    // Plant, roll onto the rear toe, then let the heel take weight
    // again. The authored clock is already adjusted for playback rate.
    const float relative=weapon.clock-combat::Contact(weapon.heavy);
    const float push=weapon.heavy?.139f:.085f;
    const float release=weapon.heavy?.235f:.146f;
    pose.swordDrive=weapon.weight*(1-weapon.heroTechnique)*combat::Smooth((relative+push)/push)*
      (1-combat::Smooth((relative-release)/(weapon.heavy?.29f:.21f)));
  }
  pose.authoredStrike=weapon.frame;pose.authoredStrikeWeight=weapon.weight;
  pose.authoredStrikePhase=weapon.phase;pose.authoredStrikeHeavy=weapon.heavy;
  pose.authoredAccent=weapon.accent;pose.authoredReady=weapon.ready;
  pose.authoredMechanics=weapon.mechanics;pose.authoredMechanicsTracked=true;
  pose.authoredEntryReady=weapon.entryReady;
}
// The outgoing arm frame survives early contact and a second takeoff during
// recovery. Both blend endpoints therefore describe the last visible pose.
inline playerclips::Frame AuthoredArmFrame(const Sample& pose) {
  using C=playerclips::Clip;using E=playerclips::Equipment;
  const C jump=pose.authoredEquipment==E::Staff?C::StaffJump:pose.authoredEquipment==E::Bow?C::BowJump:
    pose.authoredEquipment==E::Sword?C::SwordJump:C::Jump;
  if(pose.armLandingSeconds>=0&&pose.armLandingSeconds<.42f) {
    const auto& track=playerclips::Collection()[unsigned(pose.authoredEquipment==E::None?C::Land:C::Jump)];
    const float contact=pose.authoredEquipment==E::None?track.contact:track.landing;
    const auto landing=playerclips::Sample(pose.authoredEquipment==E::None?C::Land:jump,
      contact+(1-contact)*pose.armLandingSeconds/.42f);
    return playerclips::Blend(pose.armContact,landing,SmoothStep(pose.armLandingSeconds/.10f));
  }
  auto airborne=playerclips::Sample(jump,playerclips::FlightPhase(pose.flightPhase));
  if(pose.authoredEquipment==E::None)airborne=playerclips::Blend(airborne,
    playerclips::Sample(C::Fall,.5f),Unit(pose.extendedFall));
  return playerclips::Blend(airborne,pose.armDeparture,pose.armDepartureBlend);
}
inline float ForwardRecoil(const Sample& sample) { return sample.directedHit?Signed(sample.hitForward):Unit(sample.hit); }
struct ImpactProfile { float strength=1,peak=.055f,sidePeak=.065f; };
inline ImpactProfile ClassImpact(rpg::ClassId school,bool heavy) {
  switch(school) {
    case rpg::ClassId::Scout: return heavy?ImpactProfile{.70f,.045f,.050f}:ImpactProfile{.48f,.038f,.045f};
    case rpg::ClassId::Mage: return heavy?ImpactProfile{1,.100f,.110f}:ImpactProfile{.75f,.070f,.080f};
    case rpg::ClassId::Priest: return heavy?ImpactProfile{.90f,.090f,.100f}:ImpactProfile{.65f,.060f,.070f};
    case rpg::ClassId::Warrior: return heavy?ImpactProfile{1,.085f,.090f}:ImpactProfile{};
    default: return {};
  }
}
inline Sample Idle(float time,float offset=0) {
  const float seconds=std::isfinite(time)?std::remainder(time,motion::tau*2/1.8f):0;
  const float phase=seconds*1.8f+(std::isfinite(offset)?std::remainder(offset,motion::tau*2):0);
  Sample result; result.breath=std::sin(phase); result.sway=std::sin(phase*.5f);
  // Half-integer harmonics stay continuous across the shared 4-pi clock wrap.
  result.clothSide=std::sin(phase*.5f)*.008f; result.clothBack=.025f;
  result.face=facial::Idle(time,std::uint32_t(std::isfinite(offset)?std::fmod(std::abs(offset),97.f)*17:0));
  return result;
}
inline float Pulse(float age,float peak) {
  if (age<0 || age>1) return 0;
  const float t=age/peak;
  return t*std::exp(1-t);
}
// Zero endpoint velocity at anticipation, peak and recovery.
inline float Gesture(float age,float peak,float duration) {
  if (!std::isfinite(age) || age<0 || age>=duration) return 0;
  return age<peak?SmoothStep(age/peak):1-SmoothStep((age-peak)/(duration-peak));
}
inline float DashBrake(float phase) {
  return SmoothStep((phase-.18f)/.48f)*(1-.65f*SmoothStep((phase-.65f)/.35f));
}
struct State {
  // Time since an actual enemy release event, never inferred from cooldown.
  // Cooldowns can change on enrage/interruption without a weapon impact.
  float enemyReleaseAge=1;
  float previousWeaponSeconds=-1,weaponReleaseAge=1;
  bool previousWeaponHeavy=false;
  void SettleWeapon(float dt,bool alive) {
    if(!alive) {previousWeaponSeconds=-1;weaponReleaseAge=1;pose.carriedAttackWeight=0;return;}
    if(pose.attackSeconds>=0) {
      previousWeaponSeconds=pose.attackSeconds;previousWeaponHeavy=pose.heavyAttack;
      weaponReleaseAge=1;pose.carriedAttackWeight=0;return;
    }
    if(previousWeaponSeconds>=0) {
      pose.carriedAttackSeconds=previousWeaponSeconds;pose.carriedHeavyAttack=previousWeaponHeavy;
      previousWeaponSeconds=-1;weaponReleaseAge=0;
    }
    weaponReleaseAge=std::min(.16f,weaponReleaseAge+dt);
    // Freeze the cancelled stroke and lower it to guard; never play a phantom
    // contact. Its authoritative attack clock and hit events remain cancelled.
    pose.carriedAttackWeight=1-SmoothStep(weaponReleaseAge/.16f);
  }
  Sample pose;
  LocomotionController locomotion;
  ActionController actions;
  AuthoredWeaponController authoredWeapon;
  float phase=0,airBlend=0,riseBlend=0,travelBlend=0;
  float runBlend=0,runVelocity=0,authoredAge=0;
  float landingAge=2,landingStrength=0,hitAge=2,hitCarry=0;
  float lateralCarry=0,lateralImpulse=0;
  float forwardCarry=0,forwardImpulse=1;
  float facialHitCarry=0;
  ImpactProfile hitProfile;
  float restWeight=1;
  float castAge=2,leanVelocity=0,riseVelocity=0,travelVelocity=0;
  float bankVelocity=0;
  float clothSideVelocity=0,clothBackVelocity=0;
  CloakMotion cloakMotion;
  float flightAge=1,departureLanding=0,departureLandingSeconds=-1,armRecoveryAge=1;
  float departureArmWeight=0;
  bool wasAirborne=false,hasDeparture=false;
  float dashImpactAge=2,dashCarry=0,brakeCarry=0;
  bool dashCollision=false;
  void Reset(float offset=0) { *this=State{}; phase=std::isfinite(offset)?std::remainder(offset,motion::tau):0; }
  float RecoilAt(float age) const {
    return age>1?0:std::max(hitCarry*std::exp(-24*age),hitProfile.strength*Pulse(age,hitProfile.peak));
  }
  // Preserve the frozen facial response while body impact profiles evolve.
  float FacialImpactAt(float age) const {
    return age>1?0:std::max(facialHitCarry*std::exp(-24*age),Pulse(age,.055f));
  }
  float FacialImpact() const { return FacialImpactAt(hitAge); }
  void RefreshRecoil() {
    pose.hit=RecoilAt(hitAge);
    pose.hitSide=LateralAt(hitAge);
    pose.hitForward=ForwardAt(hitAge); pose.directedHit=true;
    const float rest=restWeight*(1-pose.hit);
    pose.breath=std::sin(phase)*rest; pose.sway=std::sin(phase*.5f)*rest;
  }
  // Apply after Update, in contact order. Elapsed is the time between impact
  // and this frame's end. Sample the old reaction at contact, not at either
  // frame boundary, so two hits in one frame preserve the same recoil as two
  // separate updates. The event stream remains owned by the simulation.
  float LateralAt(float age) const {
    return age>1?0:Signed(lateralCarry*std::exp(-24*age)+lateralImpulse*hitProfile.strength*Pulse(age,hitProfile.sidePeak));
  }
  float ForwardAt(float age) const {
    return age>1?0:Signed(forwardCarry*std::exp(-24*age)+forwardImpulse*hitProfile.strength*Pulse(age,hitProfile.peak));
  }
  void ApplyImpact(float elapsed,float side=0,ImpactProfile profile={},float forward=1) {
    if (!std::isfinite(elapsed) || elapsed<0) return;
    const float age=std::max(0.f,hitAge-elapsed);
    lateralCarry=LateralAt(age); forwardCarry=ForwardAt(age); hitCarry=RecoilAt(age);
    facialHitCarry=FacialImpactAt(age);
    lateralImpulse=Signed(side); forwardImpulse=Signed(forward);
    hitProfile.strength=Unit(profile.strength);
    hitProfile.peak=std::isfinite(profile.peak)?std::clamp(profile.peak,.025f,.14f):.055f;
    hitProfile.sidePeak=std::isfinite(profile.sidePeak)?std::clamp(profile.sidePeak,.025f,.14f):.065f;
    hitAge=elapsed;
    RefreshRecoil();
  }
  void CancelDash() {
    pose.dash=pose.dashBrake=pose.dashImpact=pose.dashPhase=pose.dashLoad=0;
    dashImpactAge=2; dashCarry=brakeCarry=0; dashCollision=false;
  }
  void UpdateDash(float dt,bool active,float dashPhase,bool impact,bool alive,bool finished=false,float endElapsed=0) {
    if (!std::isfinite(dt) || dt<=0) return;
    dt=std::min(dt,.05f);
    if (!alive) { CancelDash(); return; }
    if (active) { dashImpactAge=2; dashCarry=brakeCarry=0; dashCollision=false; }
    else if (impact || finished) {
      dashImpactAge=std::isfinite(endElapsed)?std::clamp(endElapsed,0.f,dt):0;
      dashCarry=impact?pose.dash:0; brakeCarry=impact?pose.dashBrake:.35f; dashCollision=impact;
    } else dashImpactAge=std::min(2.f,dashImpactAge+dt);
    // A normal stop settles out of its catch step; collision retains the prior
    // forward load and adds recoil. Neither recovery delays gameplay commands.
    pose.dashPhase=active?Unit(dashPhase):1;
    pose.dash=active?motion::DashSpeed(pose.dashPhase):dashCarry*(1-SmoothStep(dashImpactAge/.18f));
    pose.dashBrake=active?DashBrake(pose.dashPhase):brakeCarry*(1-SmoothStep(dashImpactAge/.16f));
    pose.dashImpact=dashCollision?Gesture(dashImpactAge,.045f,.23f):0;
    pose.dashLoad=active?Gesture(pose.dashPhase,.10f,.32f):0;
  }
  void Update(float dt,float height,float velocity,float travel,bool alive,float strike,
              float landingSpeed=0,float landingElapsed=0,float forwardAcceleration=0,bool castStarted=false,
              float rootYawRate=0,bool deferCloak=false) {
    if (!std::isfinite(dt) || dt<=0) return;
    dt=std::min(dt,.05f);
    if (!alive) { Reset(); return; }
    pose.reactionAge=std::min(2.f,pose.reactionAge+dt);
    castAge=castStarted?0:std::min(2.f,castAge+dt);
    pose.cast=Gesture(castAge,.18f,.72f);
    height=std::isfinite(height)?std::max(0.f,height):0;
    velocity=std::isfinite(velocity)?std::clamp(velocity,-20.f,20.f):0;
    travel=std::isfinite(travel)?std::max(0.f,travel):0;
    const bool onGround=height<=0 && velocity<=0;
    // Filtered rise is useful for secondary sway, but reverses/delays source
    // playback near takeoff/apex. Joint timing follows actual flight velocity.
    if (!onGround && !wasAirborne) {
      departureArmWeight=Unit(pose.flightArms);
      pose.armDeparture=AuthoredArmFrame(pose);
      flightAge=0; hasDeparture=pose.feetActive;
      departureLanding=pose.landing;
      departureLandingSeconds=pose.landingSeconds;
      pose.departureFeet=pose.feet; pose.departureSoles=pose.soles; pose.departureSupport=pose.support;
      pose.departureReachWeight=pose.feetReachWeight;
      pose.departurePelvisLimit=pose.pelvisLimit;
      pose.departurePelvisStabilized=pose.pelvisStabilized;
    }
    if(onGround&&wasAirborne) {
      armRecoveryAge=std::isfinite(landingElapsed)?std::clamp(landingElapsed,0.f,dt):0;
      pose.armContact=AuthoredArmFrame(pose);
      pose.armContactWeight=Unit(pose.flightArms);
    }
    else armRecoveryAge=std::min(1.f,armRecoveryAge+dt);
    if(!onGround)armRecoveryAge=1;
    flightAge=std::min(1.f,flightAge+dt);
    // Hands retain their airborne carry until contact, then follow the
    // landing action. The foot-height mask otherwise retracts both arms
    // into idle during the last few centimetres of descent.
    // A carried load takes longer to follow the takeoff than the free arms.
    // Keep the hand and weapon on the same blend, preserving the grip.
    const float armDuration=pose.authoredEquipment==playerclips::Equipment::None?.22f:.30f;
    const float armProgress=SmoothStep(flightAge/armDuration);
    pose.flightArms=onGround?pose.armContactWeight*(1-SmoothStep(armRecoveryAge/.42f)):
      armProgress+(1-armProgress)*departureArmWeight;
    pose.armDepartureBlend=onGround||pose.flightArms<=0?0:(1-armProgress)*departureArmWeight/pose.flightArms;
    pose.armLandingSeconds=onGround&&armRecoveryAge<.42f?armRecoveryAge:-1;
    pose.flightPhase=onGround?1.f:Unit((1-velocity/motion::jumpSpeed)*.5f);
    pose.extendedFall=onGround?0.f:SmoothStep((-velocity/motion::jumpSpeed-1.f)/.8f);
    wasAirborne=!onGround;
    if (onGround) { hasDeparture=false; departureLanding=0; }
    // Carry the departing foot arrangement briefly into flight. Both contacts
    // are released immediately; this only blends the airborne joint targets.
    pose.departure=hasDeparture?1-SmoothStep(flightAge/.12f):0;
    landingAge=std::min(2.f,landingAge+dt); hitAge=std::min(2.f,hitAge+dt);
    if (onGround && std::isfinite(landingSpeed) && landingSpeed>0) {
      landingAge=std::isfinite(landingElapsed)?std::clamp(landingElapsed,0.f,dt):0;
      landingStrength=Unit(landingSpeed/motion::jumpSpeed);
    }
    // Discard the old impact event, but release its visible compression over
    // the same short interval as departing feet instead of teleporting upright.
    if (!onGround) { landingAge=2; landingStrength=0; }
    phase=std::remainder(phase+dt*1.8f,motion::tau*2);
    airBlend=motion::Ease(airBlend,onGround?0.f:1.f,18.f,dt);
    motion::Spring(riseBlend,riseVelocity,Signed(velocity/motion::jumpSpeed),24.f,dt);
    motion::Spring(travelBlend,travelVelocity,onGround?Unit(travel/dt/7.f):0.f,20.f,dt);
    const float leanTarget=onGround?Signed(forwardAcceleration/60.f):0;
    motion::Spring(pose.lean,leanVelocity,leanTarget,24.f,dt);
    pose.landing=onGround?landingStrength*Gesture(landingAge,.09f,.42f):
      departureLanding*(1-SmoothStep(flightAge/.12f));
    // Extend the legs before touching down, regardless of filtered air state.
    pose.air=airBlend*SmoothStep(height/.25f); pose.rise=riseBlend; pose.travel=travelBlend;
    pose.landingSeconds=onGround?landingAge:departureLandingSeconds;
    // Keep the push leg extended during the first part of ascent, then tuck.
    // This follows actual flight velocity; it cannot retrigger while falling.
    pose.takeoff=onGround?0:SmoothStep((velocity/motion::jumpSpeed-.55f)/.45f);
    // A bounded, damped cloth response to locomotion and flight. The shoulder
    // seam stays pinned; only the lower sheet responds, with no solver allocations.
    const float flow=Unit(travel/dt/7.f);
    motion::Spring(pose.clothBack,clothBackVelocity,
      std::clamp(.025f+flow*.24f+Signed(velocity/motion::jumpSpeed)*.05f,.005f,.32f),14.f,dt);
    motion::Spring(pose.clothSide,clothSideVelocity,
      -Signed(pose.bank)*.12f+std::sin(phase*3)*flow*.025f+std::sin(phase*.5f)*.008f,12.f,dt);
    if(!deferCloak)UpdateCloak(dt,travel,velocity,forwardAcceleration,rootYawRate);
    pose.bootSweep={};pose.yoke={};
    restWeight=(1-travelBlend)*(1-Unit(strike))*(1-pose.air);
    RefreshRecoil();
  }
  // The world player calls this after weapon and foot IK. Preview and
  // legacy actors can still advance everything with one Update call.
  void UpdateCloak(float dt,float travel,float velocity,float forwardAcceleration,float rootYawRate) {
    if(!std::isfinite(dt)||dt<=0)return;
    dt=std::min(dt,.05f);
    const float clothBodyYaw=pose.authoredMotion.torso.y*(1-pose.authoredStrikeWeight)+
      (pose.heroStyle>=0?pose.strikeYaw:pose.authoredStrike.torso.y*pose.authoredStrikeWeight);
    pose.cloak=cloakMotion.Update(dt,travel/dt,velocity,pose.bank,forwardAcceleration,clothBodyYaw,rootYawRate,
      pose.authoredPhase,pose.gaitWeights[3]-pose.gaitWeights[2],pose.authoredGait||pose.heroStyle>=0,
      wasAirborne?BootSweep{}:pose.bootSweep,pose.yoke,pose.gaitWeights[1]);
  }
};
}
