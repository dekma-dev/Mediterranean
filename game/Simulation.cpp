#include "game/Simulation.h"
#include "game/BuildRead.h"
#include "game/EnemyAssistance.h"
#include "game/EnemyTactics.h"
#include "game/SupplyPatrol.h"
#include "game/Motion.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <iomanip>
#include <utility>

namespace rpg {
namespace {
float Length(Vec2 v) { return std::sqrt(v.x*v.x + v.z*v.z); }
Vec2 Difference(Vec2 a, Vec2 b) { return {a.x-b.x,a.z-b.z}; }
constexpr float sideAngle=1.04719755f;
constexpr float lanceDisruption=2.f;
Vec2 RetreatAxis(float facing,int side) {
  const float heading=facing-side*sideAngle;
  return {-std::sin(heading),-std::cos(heading)};
}
}

Simulation::Simulation() {
  PopulateBeasts();
  for(int i=0;i<3;++i) { auto& d=dummies_[i]; d.id=210+i; d.kind=EnemyKind::Dummy;
    d.position=d.home={12,-2.f+i*3}; d.health=200; }
  trainer_.position=trainer_.home=WorldMap::trainingPost; trainer_.id=200; trainer_.kind=EnemyKind::Trainer; trainer_.health=trainer_.MaxHealth();
  EntityId id=100;
  for (Vec2 home : {Vec2{-4,7},Vec2{4,9},Vec2{0,12}}) {
    Enemy enemy; enemy.position=home; enemy.home=home; enemy.id=id++;
    if (enemy.id==102) { enemy.kind=EnemyKind::Captain; enemy.health=enemy.MaxHealth(); }
    enemies_.push_back(enemy);
  }
}
bool Simulation::CreateCharacter(ClassId id,const std::string& name,Appearance look) {
  if(!ValidClass(id) || !ValidCharacterName(name) || !look.Valid()) return false;
  *this=Simulation{};class_=id;nickname_=name;appearance_=look;health_=MaxHealth();return true;
}
float Simulation::BuildBonus(unsigned mask,float TalentInfo::*stat) const { return ClassBuildBonus(class_,mask,stat); }
float Simulation::DamageReduction() const {
  float value=ClassInfo().armor+BuildBonus(build_,&TalentInfo::armor);
  value+=inventory_.Stats().armor;
  return value;
}

bool Simulation::CanStand(Vec2 p, float radius) const {
  return map_.CanStand(p,radius);
}

void Simulation::Move(Vec2& p, Vec2 displacement, float radius) {
  p=map_.MoveAndSlide(p,displacement,radius);
}

float Simulation::CameraDistance(Vec2 origin,float originY,Vec2 direction,float slope,float desired) const {
  // Only terrain limits the boom. Props may occlude the actor: trees, roofs,
  // walls and awnings must never auto-zoom the camera into the character.
  if(!std::isfinite(origin.x) || !std::isfinite(origin.z) || !std::isfinite(originY) ||
     !std::isfinite(direction.x) || !std::isfinite(direction.z) || !std::isfinite(slope) ||
     !std::isfinite(desired) || desired<=0)return .25f;
  desired=std::clamp(desired,.25f,18.f);
  if (slope<-.0001f) desired=std::min(desired,std::max(.25f,(originY-.30f)/-slope));
  for (float d=.3f;d<desired;d+=.1f) {
    const Vec2 p{origin.x+direction.x*d,origin.z+direction.z*d};
    const float worldY=originY+slope*d;
    if(worldY<map_.Height(p)+.30f) return std::max(.25f,d-.2f);
  }
  return desired;
}

void Simulation::SelectTarget() {
  friendlyTarget_=-1;
  if (sparring_) { target_=int(Combatants().size()); return; }
  const int count=static_cast<int>(Combatants().size());
  for (int step=1;step<=count;++step) {
    const int index=(target_+step)%count;
    if (CombatantsMutable()[index].health>0 && CombatantsMutable()[index].state!=EnemyState::Returning &&
      Length(Difference(CombatantsMutable()[index].position,player_))<=22) {
      target_=index; message_=std::string("Target selected. 1: ")+Spell(0).name+" | 2: "+Spell(1).name+" | 3: "+Spell(2).name+" | 4: "+Spell(3).name; return;
    }
  }
  target_=-1; message_="No living target nearby.";
}
const Enemy* Simulation::TargetActor() const {
  if(friendlyTarget_>=0) return nullptr;
  const int dummy=target_-int(Combatants().size())-1;
  if(dummy>=0 && dummy<3 && !(dummy==0 && sparring_)) return &dummies_[dummy];
  if (target_==int(Combatants().size()) && sparring_) return &trainer_;
  return target_>=0 && target_<int(Combatants().size())?&Combatants()[target_]:nullptr;
}

bool Simulation::HasLineOfSight(Vec2 from,Vec2 to) const {
  if(!map_.CanTravel(from,to,.05f))return false;
  const float a=map_.Height(from)+1.3f,b=map_.Height(to)+1.3f;
  const int steps=std::max(1,int(std::ceil(Length(Difference(to,from))/.5f)));
  for(int i=1;i<steps;++i) {const float t=float(i)/steps;
    const Vec2 p{from.x+(to.x-from.x)*t,from.z+(to.z-from.z)*t};
    if(map_.Height(p)>a+(b-a)*t)return false;
  }return true;
}

Simulation::DashCheck Simulation::CheckDashTarget() const {
  const auto* target=TargetActor();
  if (!target || target->health<=0) return DashCheck::NoTarget;
  if (target->state==EnemyState::Returning) return DashCheck::Returning;
  const float distance=Length(Difference(target->position,player_));
  if (distance<=motion::dashStandOff+.01f) return DashCheck::TooClose;
  if (distance>motion::dashRange) return DashCheck::TooFar;
  return HasLineOfSight(player_,target->position)?DashCheck::Ready:DashCheck::Blocked;
}

const Enemy* Simulation::DashTargetActor() const {
  for(const auto& dummy:dummies_) if(dummy.id==dashTarget_ && !(sparring_ && dummy.id==210)) return &dummy;
  if (sparring_ && trainer_.id==dashTarget_) return &trainer_;
  for (const auto& enemy : Combatants()) if (enemy.id==dashTarget_) return &enemy;
  return nullptr;
}

void Simulation::UseAbility(int index,float visualElapsed,int side) {
  if (!ValidSpell(index) || health_<=0) return;
  if(index>=8 && (!AdvancedClass(class_) || Level()<SpellLevel(index))) {message_=AbilityStatus(index);return;}
  if(index==3 && CanFoldPrayer()) {FoldPrayer();return;}
  if (cooldowns_[index]>0) { message_="That ability is cooling down."; return; }
  if ((index==6 || index==11) && !EmpoweredReady()) {message_="Build a full class reserve first.";return;}
  if (Dashing()) { message_="Finish the dash before using another ability."; return; }
  if (CastingRecovery()) {message_="Finish or interrupt the current cast.";return;}
  if(index==3 && CanRaiseDuringRecovery()) {RaiseDuringRecovery(visualElapsed);return;}
  if (Attacking() && !(index==2 && CanEvadeAfterRelease())) { message_="Finish the weapon recovery before using another ability."; return; }
  if ((index<2 || index>=5) && PhysicalLauncher(WeaponFor(class_).form) && inventory_.Worn(GearSlot::Weapon)==Item::None) {
    message_="Equip your class weapon before firing."; return;
  }
  if (SteadyAttack(index) && (!Grounded() || Length(movementVelocity_)>.15f)) {
    message_="Stand still to prepare this heavy attack.";return;
  }
  if (index==3) {
    if (ClassHealer(class_) && health_>=MaxHealth()) { message_="Health is already full."; return; }
    if(health_<=ClassRecoveryCost(class_)) {message_="Not enough health for the pact.";return;}
    if(ClassRecoveryCast(class_)>0) {
      if(!Grounded() || Length(movementVelocity_)>.15f) {message_="Stand still to prepare this ability.";return;}
      recoveryCast_=RecoveryCastDuration();
      EmitVisual(CombatVisualKind::CastStart,player_,height_,facing_);
      message_=std::string(Spell(3).name)+" casting.";
    } else CompleteRecovery(visualElapsed);
  } else if (index==2) {
    retreatThreat_=0;dodgeSide_=0;
    if (RetreatMobility()) {
      // A selection change must never turn a pending escape towards the attacker.
      const bool scout=class_==ClassId::Scout;
      if(projectileReleased_)facing_=releaseYaw_;
      const auto* target=projectileReleased_?(scout?AttackVictim():nullptr):TargetActor();
      if (target && target->health>0 && target->state!=EnemyState::Returning) {
        const auto offset=Difference(target->position,player_);
        if(!projectileReleased_ && Length(offset)>.001f) facing_=std::atan2(offset.x,offset.z);
        if(class_==ClassId::Scout && Length(offset)<=9.f) {
          retreatThreat_=target->id;retreatOrigin_=player_;retreatThreatPosition_=target->position;
        }
      }
      // At sixty degrees the 3.8 m step still gains 1.9 m of separation.
      // The actual, collision-limited displacement decides Pursuit.
      dodgeSide_=scout?std::clamp(side,-1,1):0;
      retreatDirection_=RetreatAxis(facing_,dodgeSide_);
      dashTarget_=retreatThreat_;dashTravelLeft_=CombatStyleInfo().retreatDistance;
    } else {
    switch (CheckDashTarget()) {
    case DashCheck::NoTarget: message_="Press Tab to select a living enemy."; return;
    case DashCheck::Returning: message_="That enemy is returning home."; return;
    case DashCheck::TooClose: message_="Already beside the target."; return;
    case DashCheck::TooFar: message_="Target is out of dash range (5 m)."; return;
    case DashCheck::Blocked: message_="The target is behind an obstacle."; return;
    case DashCheck::Ready: break;
    }
    const auto* target=TargetActor();
    dashTarget_=target->id; dashTravelLeft_=motion::dashDistance;
    const auto direction=Difference(target->position,player_);
    facing_=std::atan2(direction.x,direction.z);
    }
    guardFoe_=0;
    dashRemaining_=MobilityDuration(); movementVelocity_={}; jumpBuffer_=0;
    dashedThisUpdate_=true;
    EmitVisual(CombatVisualKind::DashStart,player_,height_,facing_,0,visualElapsed);
    message_=RetreatMobility()?"Retreat while facing the threat.":"Dash to target.";
  } else {
    if (!TargetActor() || TargetActor()->health<=0) { message_="Press Tab to select an enemy."; return; }
    const auto& enemy=*TargetActor();
    if (enemy.state==EnemyState::Returning) { message_="That enemy is returning home."; return; }
    if (Length(Difference(enemy.position,player_))>Spell(index).range || height_>1.5f) {
      message_="Target is out of ability range."; return;
    }
    if (!HasLineOfSight(player_,enemy.position)) { message_="The target is behind an obstacle."; return; }
    const auto direction=Difference(enemy.position,player_);
    facing_=std::atan2(direction.x,direction.z);
    guardFoe_=0;
    attackAbility_=index; attackTarget_=enemy.id; attackAge_=0;
    attackConfluence_=class_==ClassId::Mage && NormallySteadyAttack(index) && discipline_.Take();
    if(attackConfluence_) EmitVisual(CombatVisualKind::DisciplineSpent,player_,height_+1.f,facing_,0,visualElapsed);
    attackEmpowered_=index==1 && EmpoweredReady();
    if(attackEmpowered_) classResource_=0;
    attackDamage_=index==0?StrikeDamage():HeavyDamage();
    if(index>=8) attackDamage_=(index==12?StrikeDamage():HeavyDamage())*AdvancedDamageMultiplier(class_,index);
    if(index==11) classResource_=0;
    if(index==7) attackDamage_=StrikeDamage()*.9f;
    if(index==6) {
      classResource_=0;attackDamage_*=class_==ClassId::Demonologist?1.6f:1.1f;
      if(class_==ClassId::Demonologist) health_-=std::min(12.f,std::max(0.f,health_-1));
    }
    if(index==5) {
      attackDamage_*=class_==ClassId::Demonologist?.85f:.65f;
      if(class_==ClassId::Demonologist) health_-=std::min(6.f,std::max(0.f,health_-1));
    } attackFlash_=.2f;
    if(ClassInfo().range>3)
      EmitVisual(CombatVisualKind::CastStart,player_,height_,facing_);
    message_=std::string(Spell(index).name)+" committed.";
  }
  cooldowns_[index]=AbilityCooldown(index);
}

void Simulation::FoldPrayer() {
  // A second deliberate press spends the existing cast. Keep the original
  // cooldown and track this short layer separately from durable protection.
  const auto capacity=PrayerCapacity();
  prayer_={capacity,prayerDuration,false};
  recoveryCast_=0;
  queuedAttack_=-1;queueRemaining_=0;
  const auto slot=visualEventCount_;
  EmitVisual(CombatVisualKind::PrayerWard,player_,height_,facing_);
  if(slot<visualEventCount_) {
    auto& e=visualEvents_[slot];e.ability=3;e.wardGain=capacity;
  }
  message_="Prayer turned into a ward.";
}

void Simulation::InterruptRecovery(CastFailure reason,float elapsed) {
  if(!CastingRecovery())return;
  recoveryCast_=0;
  queuedAttack_=-1;queueRemaining_=0;
  const auto slot=visualEventCount_;
  EmitVisual(CombatVisualKind::CastCancelled,player_,height_,facing_,0,elapsed);
  if(slot<visualEventCount_) {
    auto& e=visualEvents_[slot];e.ability=3;e.castFailure=reason;
  }
  message_=reason==CastFailure::Manual?"Spell cancelled before release.":
    reason==CastFailure::Damage?"Cast interrupted by damage.":"Cast interrupted by movement.";
}

void Simulation::CompleteRecovery(float visualElapsed) {
  recoveryCast_=0;
  bool benediction=false;
  if(health_<=ClassRecoveryCost(class_)) {message_="Not enough health for the pact.";return;}
  const float oldHealth=health_,oldBarrier=barrier_;
  health_-=ClassRecoveryCost(class_);
  if(ClassHealer(class_)) {
    const float requested=MendHealingNow(),healed=std::min(requested,MaxHealth()-health_);health_+=healed;
    if(HasTalent(Talent::Overflow)) barrier_=std::max(barrier_,(requested-healed)*.5f);
    if(healed>0) Emit(FeedbackKind::Heal,player_,int(healed));
    if(healed>0 && class_==ClassId::Priest){discipline_.Prime(6,visualElapsed);benediction=true;}
  }
  const float ward=RecoveryWard();
  barrier_=std::max(barrier_,ward);
  if(class_==ClassId::Warrior) discipline_.guard=.8f-visualElapsed;
  if(class_==ClassId::Scout) evasion_=3;
  if(class_==ClassId::Demonologist) cooldowns_[1]=std::max(0.f,cooldowns_[1]-2);
  if(class_==ClassId::Psionic) classResource_=CombatStyleInfo().capacity;
  const auto slot=visualEventCount_;
  EmitVisual(CombatVisualKind::Mend,player_,height_,facing_,0,visualElapsed);
  if(slot<visualEventCount_ && class_==ClassId::Priest) {
    auto& e=visualEvents_[slot];e.ability=3;e.restored=std::max(0.f,health_-oldHealth);e.wardGain=barrier_-oldBarrier;
  }
  if(benediction)EmitVisual(CombatVisualKind::DisciplineReady,player_,height_+1.f,facing_,0,visualElapsed);
  message_=std::string(Spell(3).name)+(ClassHealer(class_)?" completed.":" raised protection.");
}

void Simulation::RaiseDuringRecovery(float elapsed) {
  guardTransfer_=true;
  guardFoe_=0;
  // Only a deliberately selected, nearby second wind-up can guide the turn.
  // A blind guard still gives its ward, never an automatic rear parry.
  const auto* other=TargetActor();
  if(other && other->id!=attackTarget_ && VisibleEnemyCast(*other) &&
     Length(Difference(other->position,player_))<=6.f)guardFoe_=other->id;
  CompleteRecovery(elapsed);
  cooldowns_[3]=std::max(0.f,AbilityCooldown(3)-elapsed);
}

void Simulation::TurnShield(float dt,float frameTail) {
  if(!guardFoe_)return;
  const auto* foe=TargetActor();
  if(!foe || foe->id!=guardFoe_ || !VisibleEnemyCast(*foe) || barrier_<=0 ||
      discipline_.guard+frameTail<=0 || inventory_.Worn(GearSlot::Offhand)==Item::None) {
    guardFoe_=0;return;
  }
  const auto offset=Difference(foe->position,player_);
  if(Length(offset)>6.f) {guardFoe_=0;return;}
  // Advance only as far as the next simulation contact. DamagePlayer
  // checks the angle reached by then, including a hit during the pivot.
  facing_=motion::Turn(facing_,std::atan2(offset.x,offset.z),9.f,dt);
}

Enemy* Simulation::AttackVictim() {
  Enemy* victim=nullptr;
  for(auto& dummy:dummies_) if(dummy.id==attackTarget_ && !(sparring_ && dummy.id==210)) victim=&dummy;
  for (auto& enemy : CombatantsMutable()) if (enemy.id==attackTarget_) victim=&enemy;
  const bool trainingTarget=sparring_ && trainer_.id==attackTarget_;
  if (trainingTarget) victim=&trainer_;
  return victim;
}

CastFailure Simulation::CheckProjectileAim(const Enemy* victim,Vec2 from,float height) const {
  if(!victim || victim->health<=0 || victim->state==EnemyState::Returning)return CastFailure::Lost;
  if(height>1.5f || Length(Difference(victim->position,from))>Spell(attackAbility_).range)
    return CastFailure::Range;
  return HasLineOfSight(from,victim->position)?CastFailure::None:CastFailure::Cover;
}
const Enemy* Simulation::CommittedActor() const {
  for(const auto& e:Combatants())if(e.id==attackTarget_)return &e;
  if(sparring_ && attackTarget_==trainer_.id)return &trainer_;
  for(const auto& d:dummies_)if(d.id==attackTarget_ && !(sparring_ && d.id==210))return &d;
  return nullptr;
}
CastFailure Simulation::ProjectileAim() const {
  return PreparingProjectile()?CheckProjectileAim(CommittedActor(),player_,height_):CastFailure::None;
}
RetreatPreview Simulation::ScoutExit() const {
  RetreatPreview result;
  if(class_!=ClassId::Scout || health_<=0 || (!Dashing() && queuedAttack_!=2))return result;
  auto axis=retreatDirection_;
  float distance=dashTravelLeft_;
  if(!Dashing()) {
    const auto* original=CommittedActor();
    if(!original || ProjectileAim()!=CastFailure::None)return result;
    const auto offset=Difference(original->position,player_);
    const float yaw=Length(offset)>.001f?std::atan2(offset.x,offset.z):facing_;
    axis=RetreatAxis(yaw,queuedSide_);
    distance=CombatStyleInfo().retreatDistance;
  }
  result.visible=true;
  const Vec2 move{distance*axis.x,distance*axis.z};
  result.end=map_.MoveUntilContact(player_,move,.4f);
  result.obstructed=Length(Difference(Difference(result.end,player_),move))>.001f;
  const auto* next=TargetActor();
  if(!next || next->health<=0 || next->state==EnemyState::Returning)result.aim=CastFailure::Lost;
  else if(Length(Difference(next->position,result.end))>Spell(0).range)result.aim=CastFailure::Range;
  else if(!HasLineOfSight(result.end,next->position))result.aim=CastFailure::Cover;
  return result;
}
void Simulation::BreakProjectile(CastFailure reason,float elapsed) {
  const auto slot=visualEventCount_;
  EmitVisual(projectileReleased_?CombatVisualKind::SpellMiss:CombatVisualKind::CastCancelled,
    player_,height_,facing_,0,elapsed);
  if(slot<visualEventCount_) {
    auto& event=visualEvents_[slot];
    event.castFailure=reason;event.target=attackTarget_;event.ability=attackAbility_;
    if(projectileReleased_) {
      event.source=releaseOrigin_;event.sourceHeight=releaseHeight_;
      // A missed bolt dissipates at the obstacle or range boundary, never
      // at the caster's new position. A vanished victim has no impact.
      if(const auto* victim=AttackVictim();victim && reason!=CastFailure::Lost) {
        const auto d=Difference(victim->position,releaseOrigin_);
        float lo=0,hi=1;
        for(int i=0;i<12;++i) {
          const float t=(lo+hi)*.5f;
          const Vec2 p{releaseOrigin_.x+t*d.x,releaseOrigin_.z+t*d.z};
          if(Length(d)*t<=Spell(attackAbility_).range && HasLineOfSight(releaseOrigin_,p))lo=t;
          else hi=t;
        }
        event.position={releaseOrigin_.x+lo*d.x,releaseOrigin_.z+lo*d.z};
        event.height=map_.Height(event.position)+victim->ContactHeight();
      }
    }
  }
  if(class_==ClassId::Scout)
    message_=reason==CastFailure::Manual?"Bow lowered.":
      reason==CastFailure::Movement?"Draw broken by movement.":
      reason==CastFailure::Cover?"Arrow blocked by cover.":
      reason==CastFailure::Range?"Target is out of ability range.":"Arrow target lost.";
  else message_=reason==CastFailure::Manual?"Spell cancelled before release.":
    reason==CastFailure::Movement?"Preparation interrupted by movement.":
    reason==CastFailure::Cover?"Spell blocked by cover.":
    reason==CastFailure::Range?"Target is out of ability range.":"Spell target lost.";
  if(!projectileReleased_) {
    CancelAttack();queuedAttack_=-1;queueRemaining_=0;
  } else Emit(FeedbackKind::Miss,player_);
}

void Simulation::ResolveAttack(float elapsed) {
  Enemy* victim=AttackVictim();
  const Vec2 origin=projectileReleased_?releaseOrigin_:player_;
  if(projectileReleased_) {
    const auto failure=CheckProjectileAim(victim,releaseOrigin_,0);
    if(failure!=CastFailure::None){BreakProjectile(failure,elapsed);return;}
  } else if (!victim || victim->health<=0 || victim->state==EnemyState::Returning ||
      Length(Difference(victim->position,player_))>Spell(attackAbility_).range || height_>1.5f ||
      !HasLineOfSight(player_,victim->position)) {
    Emit(FeedbackKind::Miss,player_); message_="The committed strike missed."; return;
  }
  const Vec2 centre=victim->position;const EntityId primary=victim->id;
  const bool acceptedPrimary=!ContactProtected(*victim,elapsed);
  int sweepHits=acceptedPrimary?1:0;
  ResolveContact(*victim,elapsed);
  if(acceptedPrimary && attackAbility_==8 && class_==ClassId::Mage) {
    frostField_=centre;frostSeconds_=std::max(0.f,5.f-elapsed);
  }
  const bool piercing=attackAbility_==9 && class_==ClassId::Scout;
  const bool area=attackAbility_==8 || (attackAbility_==9 && class_==ClassId::Mage) || (attackAbility_==11 && class_!=ClassId::Scout) || piercing;
  if(!area) return;
  const float axis=projectileReleased_?releaseYaw_:facing_;
  const auto line=Difference(centre,origin);const float lineLength=Length(line);
  const auto secondary=[&](Enemy& enemy) {
    if(enemy.id==primary || enemy.health<=0 || enemy.state==EnemyState::Returning) return;
    const auto delta=Difference(enemy.position,origin);const float distance=Length(delta);
    if(distance>Spell(attackAbility_).range || !HasLineOfSight(origin,enemy.position)) return;
    if(piercing) {
      if(lineLength<.01f) return;
      const float along=(delta.x*line.x+delta.z*line.z)/lineLength;
      const float across=std::abs(delta.x*line.z-delta.z*line.x)/lineLength;
      if(along<lineLength || across>.55f || !HasLineOfSight(centre,enemy.position)) return;
    } else if(class_==ClassId::Mage || class_==ClassId::Priest) {
      const float radius=attackAbility_==11?(class_==ClassId::Priest?3.5f:4.5f):3.f;
      if(Length(Difference(enemy.position,centre))>radius || !HasLineOfSight(centre,enemy.position)) return;
    } else if(attackAbility_!=11 && distance>.01f && (delta.x*std::sin(axis)+delta.z*std::cos(axis))/distance<
        std::cos(class_==ClassId::Warrior?1.2f:.48f)) return;
    if(!ContactProtected(enemy,elapsed)) ++sweepHits;
    const float committedDamage=attackDamage_;
    if(piercing) attackDamage_*=.5f;
    ResolveContact(enemy,elapsed);
    attackDamage_=committedDamage;
  };
  for(auto& enemy:CombatantsMutable()) secondary(enemy);
  for(auto& dummy:dummies_) if(!(sparring_ && dummy.id==210)) secondary(dummy);
  if(sparring_) secondary(trainer_);
  if(attackAbility_==8 && class_==ClassId::Warrior && sweepHits>0) {
    barrier_=std::max(barrier_,float(std::min(3,sweepHits)*6));
    EmitVisual(CombatVisualKind::BarrierHit,player_,height_+1.2f,facing_,0,elapsed);
  }
}

void Simulation::UpdateFrostField(float dt) {
  if(health_<=0) {frostSeconds_=0;return;}
  if(frostSeconds_<=0) return;
  frostSeconds_=std::max(0.f,frostSeconds_-dt);
  if(frostSeconds_==0) return;
  const auto chill=[&](Enemy& enemy) {
    // A residual patch alone is not a hit. It must not put an escort on a
    // combat timer while the route clock still owns its position.
    if(NorthRoad::Member(enemy.id) && !watch_.north.Fight())return;
    if(NightCrossing::Member(enemy.id) && !(watch_.night.alarm&(1u<<(enemy.id-NightCrossing::first))))return;
    if(enemy.health<=0 || enemy.state==EnemyState::Returning || WardProtected(enemy) ||
       Length(Difference(enemy.position,frostField_))>frostFieldRadius || !HasLineOfSight(frostField_,enemy.position)) return;
    enemy.snared=std::max(enemy.snared,.3f+dt);
  };
  for(auto& enemy:CombatantsMutable()) chill(enemy);
  for(auto& dummy:dummies_) if(!(sparring_ && dummy.id==210)) chill(dummy);
  if(sparring_) chill(trainer_);
}

void Simulation::ResolveContact(Enemy& enemy,float elapsed) {
  if((gate_.Active() || ReplayActive()) && enemy.Beast())return;
  // The ward is a world objective: protected hits grant no resource or status.
  if(ContactProtected(enemy,elapsed)) {
    if(enemy.id==WolfRescue::hunter) {
      // Only primary contact during the draw cuts a chain. Flying bolts
      // can still be caught, but cannot be recalled by a late projectile.
      if(enemy.id==attackTarget_ && watch_.rescue.phase==WolfRescue::Phase::Draw) {
        ResolveSnare(true,elapsed);
      } else {
        EmitVisual(CombatVisualKind::BarrierHit,enemy.position,1.2f,facing_,enemy.id,elapsed);
        message_=watch_.rescue.Cue();
      }
      return;
    }
    auto& b=gate_.bell;
    if(b.Breached() && enemy.id==IronBell::regent && !b.phaseBroken && projectileReleased_ &&
       b.LateContact(enemy.id,combatStep_,elapsed))b.tolls[b.round].lateShot=true;
    if(gate_.bell.Active() && enemy.id==attackTarget_)++gate_.bell.wardHits;
    Emit(FeedbackKind::Absorb,enemy.position,int(attackDamage_));
    EmitVisual(CombatVisualKind::BarrierHit,enemy.position,1.2f,facing_,enemy.id,elapsed);
    enemy.state=EnemyState::Pursuing;
    if(enemy.id==TuskHunt::id){message_=watch_.hunt.Order();return;}
    if(gate_.bell.Active()){message_=gate_.bell.Hint();return;}
    message_=enemy.id==TideLedger::buyer?"Reflect two bolts on the illuminated seals.":enemy.id==SaltCutters::skipper?"Jump the chain twice to tear off Korda's armour.":enemy.id==Lighthouse::clerk?"Catch the light twice to break Veyr's mirrors.":enemy.id==Anchorage::captain?"Lead the mortar onto the mooring chains.":enemy.id==SaltMill::radek?"Radek is shielded. Hold the lit valve.":enemy.id==FeverWard::miron?"His ward absorbs attacks. Lead his beam through a bell.":"The captain is protected. Break all three court seals.";return;
  }
  const bool trainingTarget=sparring_ && trainer_.id==enemy.id;
  const int index=attackAbility_;
  const int previousLevel=Level();
  const bool exposedAtContact=enemy.exposed>0;
  // Evaluate the finishing condition at actual contact, after earlier enemy
  // actions, while preserving the weapon damage captured when the cast began.
  const float finishing=index==1?HeavyMultiplier(enemy.health,enemy.MaxHealth()):1.f;
  float bonus=0;
  bool disciplineSpent=false;
  if(enemy.id==attackTarget_ && (class_==ClassId::Priest?(index==0 || index==1):(index==0 || index==12)) &&
      (class_==ClassId::Warrior || class_==ClassId::Scout || class_==ClassId::Priest) && discipline_.Take(elapsed)) {
    disciplineSpent=true;
    bonus+=StrikeDamage()*(class_==ClassId::Warrior?.50f:class_==ClassId::Priest?.25f:.45f);
    if(class_==ClassId::Warrior || class_==ClassId::Priest) barrier_=std::max(barrier_,class_==ClassId::Priest?18.f:12.f);
    else enemy.snared=std::max(enemy.snared,2.f);
    EmitVisual(CombatVisualKind::DisciplineSpent,enemy.position,enemy.ContactHeight(),facing_,enemy.id,elapsed);
  }
  if(class_==ClassId::Mage && enemy.id==attackTarget_ && !attackConfluence_ && discipline_.Contact(enemy.id,index,elapsed))
    EmitVisual(CombatVisualKind::DisciplineReady,player_,height_+1.f,facing_,0,elapsed);
  // Only the committed primary contact advances/spends the chain. Secondary
  // victims cannot duplicate the reward or steal a chain bound to another foe.
  int chainSpent=0;
  if(AdvancedClass(class_) && enemy.id==attackTarget_) {
    chainSpent=chain_.Contact(enemy.id,index,elapsed);
    if(chainSpent>=2) {
      bonus+=HeavyDamage()*(index==14?.20f:.12f)*chainSpent;
      if(class_==ClassId::Warrior) barrier_=std::max(barrier_,float(chainSpent*(index==14?12:6)));
      if(class_==ClassId::Scout && index==14) cooldowns_[2]=0;
    }
    if((index==0 || index==12) && chain_.steps>=2 && class_==ClassId::Warrior)
      barrier_=std::max(barrier_,6.f);
  }
  if(index==12 && class_==ClassId::Mage) enemy.snared=std::max(enemy.snared,2.5f);
  if(index==13) {
    if(class_==ClassId::Warrior) {barrier_=std::max(barrier_,18.f);enemy.exposed=std::max(enemy.exposed,3.f);}
    if(class_==ClassId::Scout) {enemy.rooted=std::max(enemy.rooted,2.f);enemy.exposed=std::max(enemy.exposed,4.f);}
    if(class_==ClassId::Mage) classResource_=std::min(CombatStyleInfo().capacity,classResource_+1);
    if(class_==ClassId::Priest) {enemy.exposed=std::max(enemy.exposed,4.f);barrier_=std::max(barrier_,12.f);classResource_=std::min(CombatStyleInfo().capacity,classResource_+1);}
  }
  if(index==14 && class_==ClassId::Mage && (enemy.snared>0 || enemy.rooted>0)) {
    bonus+=HeavyDamage()*.35f;enemy.snared=enemy.rooted=0;
  }
  if(index==1 && class_==ClassId::Scout && Length(Difference(enemy.position,releaseOrigin_))>4) bonus+=8;
  if(index==1 && class_==ClassId::Mage && enemy.health>enemy.MaxHealth()*.75f) bonus+=10;
  if(index==1 && class_==ClassId::Engineer && enemy.kind==EnemyKind::Captain) bonus+=12;
  if(index==1 && class_==ClassId::Demonologist) {health_-=std::min(5.f,std::max(0.f,health_-1));bonus+=10;}
  if(attackEmpowered_) {
    if(class_==ClassId::Warrior) bonus+=24;
    if(class_==ClassId::Scout) bonus+=14;
    if(class_==ClassId::Mage) bonus+=36;
    if(class_==ClassId::Necromancer) bonus+=12;
    if(class_==ClassId::Demonologist) bonus+=20;
  }
  if(index==5 && class_==ClassId::Mage && (enemy.snared>0 || enemy.rooted>0)) bonus+=HeavyDamage()*.45f;
  if(index==6) {
    if(class_==ClassId::Warrior && enemy.health<=enemy.MaxHealth()*.5f) bonus+=attackDamage_;
    if(class_==ClassId::Scout && enemy.rooted>0) bonus+=HeavyDamage()*.7f;
    if(class_==ClassId::Mage && (enemy.snared>0 || enemy.rooted>0)) {bonus+=attackDamage_;enemy.snared=enemy.rooted=0;}
  }
  if(index==9 && class_==ClassId::Scout && enemy.rooted>0) bonus+=HeavyDamage()*.35f;
  if(index==8) {
    if(class_==ClassId::Mage) enemy.rooted=std::max(enemy.rooted,4.f);
    if(class_==ClassId::Scout) enemy.snared=std::max(enemy.snared,2.f);
  }
  if(index==9 && class_==ClassId::Warrior) {
    enemy.stunned=std::max(enemy.stunned,1.f);enemy.exposed=std::max(enemy.exposed,4.f);barrier_=std::max(barrier_,10.f);
  }
  if(index==9 && class_==ClassId::Scout) enemy.exposed=std::max(enemy.exposed,5.f);
  if(class_==ClassId::Priest) {
    if(index==8) {enemy.exposed=std::max(enemy.exposed,3.f);if(enemy.id==attackTarget_)barrier_=std::max(barrier_,18.f);}
    if(index==9 && exposedAtContact) {bonus+=HeavyDamage()*.35f;enemy.exposed=0;}
  }
  if(index==10) {
    if(class_==ClassId::Warrior) enemy.stunned=std::max(enemy.stunned,1.4f);
    if(class_==ClassId::Scout) enemy.snared=std::max(enemy.snared,4.f);
    else classResource_=std::min(CombatStyleInfo().capacity,classResource_+1);
  }
  if(index==11 && class_==ClassId::Warrior) barrier_=std::max(barrier_,25.f);
  if(index==11 && class_==ClassId::Scout && Length(Difference(enemy.position,releaseOrigin_))>6) bonus+=HeavyDamage()*.8f;
  // Consume setup only at a valid contact, once per victim, including AoE.
  if(index==11 && class_==ClassId::Warrior && exposedAtContact) {
    bonus+=HeavyDamage()*.35f;enemy.exposed=0;barrier_=std::max(barrier_,40.f);
  }
  if(index==11 && class_==ClassId::Mage && (enemy.snared>0 || enemy.rooted>0)) {
    bonus+=HeavyDamage()*.50f;enemy.snared=enemy.rooted=0;
  }
  if(index==11 && class_==ClassId::Scout && exposedAtContact) {
    bonus+=HeavyDamage()*.50f;enemy.exposed=0;
  }
  const float mastery=(attackEmpowered_ || index==6 || index==11) && HasTalent(Talent::Overwhelming)?1.2f:1.f;
  const float baseDamage=(attackDamage_*finishing+bonus)*mastery*(exposedAtContact?1.25f:1.f);
  const float available=gate_.bell.AvailableDamage(enemy.id,enemy.health,enemy.MaxHealth());
  float added=0;
  if(rune_.kind!=Rune::None && enemy.id==attackTarget_ && baseDamage>0) {
    const bool dummy=enemy.kind==EnemyKind::Dummy;
    added=rune_.Hit(index,enemy.id,player_,enemy.position,dummy,
      RuneState::Power(rune_.kind,RuneRank(),HeavyDamage(),MaxHealth()));
    if(added>0) {
      if(!dummy && !trainingTarget)rune_.call.stored=Invocation::bank;
      if(rune_.kind==Rune::Storm)enemy.snared=std::max(enemy.snared,2.f);
      if(rune_.kind==Rune::Ember)enemy.exposed=std::max(enemy.exposed,3.f);
      rune_.dealt+=std::clamp(available-(dummy?1.f:0.f)-baseDamage,0.f,added);
    }
  }
  const float damage=std::min(available,baseDamage+added);
  float heal=class_==ClassId::Necromancer?damage*.15f:class_==ClassId::Bard?3.f:class_==ClassId::Priest && index==1?8.f:0.f;
  // Holy recovery belongs to the accepted primary hit. An area cast cannot
  // multiply healing/wards with its secondary victims or protected targets.
  if(class_==ClassId::Priest && enemy.id==attackTarget_) {
    if(index==9)heal+=16;
    if(index==11){heal+=30;barrier_=std::max(barrier_,24.f);}
    if(index==14 && chainSpent>=2){heal+=8.f*chainSpent;barrier_=std::max(barrier_,8.f*chainSpent);}
  }
  if(index==5) {
    // Apply tactical effects only after validated contact.
    switch(class_) {
    case ClassId::Warrior: enemy.snared=std::max(enemy.snared,4.f);break;
    case ClassId::Paladin: barrier_=std::max(barrier_,24.f);break;
    case ClassId::Scout: enemy.rooted=std::max(enemy.rooted,2.f);break;
    case ClassId::Priest: heal=damage*.5f;break;
    case ClassId::Druid: enemy.rooted=std::max(enemy.rooted,3.f);break;
    case ClassId::Mage: enemy.snared=std::max(enemy.snared,6.f);break;
    case ClassId::Necromancer: heal=damage*.6f;break;
    case ClassId::Psionic: enemy.stunned=std::max(enemy.stunned,1.5f);break;
    case ClassId::Bard: enemy.exposed=std::max(enemy.exposed,4.f);break;
    case ClassId::Engineer: enemy.exposed=std::max(enemy.exposed,6.f);break;
    default:break;
    }
  }
  if(index==6) {
    switch(class_) {
    case ClassId::Paladin: barrier_=std::max(barrier_,40.f);break;
    case ClassId::Scout: cooldowns_[2]=0;break;
    case ClassId::Priest: heal=30;barrier_=std::max(barrier_,10.f);break;
    case ClassId::Druid: enemy.rooted=std::max(enemy.rooted,4.f);enemy.snared=std::max(enemy.snared,6.f);break;
    case ClassId::Necromancer: heal=damage*.8f;break;
    case ClassId::Psionic: enemy.stunned=std::max(enemy.stunned,2.5f);break;
    case ClassId::Bard: cooldowns_[0]=0;cooldowns_[5]=std::max(0.f,cooldowns_[5]-5);break;
    case ClassId::Engineer: enemy.exposed=std::max(enemy.exposed,8.f);break;
    case ClassId::Demonologist: barrier_=std::max(barrier_,25.f);break;
    default:break;
    }
  }
  if(index==7) {
    const int gain=class_==ClassId::Priest || class_==ClassId::Mage?2:1;
    classResource_=std::min(CombatStyleInfo().capacity,classResource_+gain);
    switch(class_) {
    case ClassId::Warrior: enemy.exposed=std::max(enemy.exposed,3.f);break;
    case ClassId::Paladin: barrier_=std::max(barrier_,12.f);break;
    case ClassId::Scout: case ClassId::Engineer: enemy.snared=std::max(enemy.snared,class_==ClassId::Scout?2.f:3.f);break;
    case ClassId::Druid: enemy.rooted=std::max(enemy.rooted,1.f);break;
    case ClassId::Necromancer: barrier_=std::max(barrier_,damage*.5f);break;
    case ClassId::Bard: cooldowns_[2]=std::max(0.f,cooldowns_[2]-2);break;
    case ClassId::Demonologist: if(enemy.health<=enemy.MaxHealth()*.5f) heal=damage*.5f;break;
    default:break;
    }
  }
  if(index==0 || index==12) classResource_=std::min(CombatStyleInfo().capacity,classResource_+1);
  if(index==1) {
    if(class_==ClassId::Scout) enemy.snared=std::max(enemy.snared,1.5f);
    if(class_==ClassId::Druid) enemy.rooted=std::max(enemy.rooted,.8f);
    if(class_==ClassId::Psionic) {enemy.stunned=std::max(enemy.stunned,.6f);}
    if(class_==ClassId::Engineer) enemy.exposed=std::max(enemy.exposed,2.f);
    if(class_==ClassId::Paladin) barrier_=std::max(barrier_,6.f);
  }
  if(attackEmpowered_) {
    switch(class_) {
    case ClassId::Paladin: barrier_=std::max(barrier_,24.f);break;
    case ClassId::Priest: heal+=24;barrier_=std::max(barrier_,12.f);break;
    case ClassId::Scout: enemy.snared=3;break;
    case ClassId::Druid: enemy.rooted=2;heal+=18;break;
    case ClassId::Necromancer: heal+=damage*.45f;break;
    case ClassId::Psionic: if(enemy.windup<=0 || enemy.Interruptible()) {enemy.stunned=2;enemy.windup=0;} break;
    case ClassId::Bard: heal+=20;cooldowns_[0]=0;break;
    case ClassId::Engineer: enemy.exposed=5;break;
    case ClassId::Demonologist: heal+=15;break;
    default: break;
    }
  }
  if(enemy.windup>0 && !enemy.Interruptible()) enemy.stunned=0;
  heal=std::min(heal,MaxHealth()-health_);health_+=heal;
  if(heal>0) Emit(FeedbackKind::Heal,player_,int(heal));
  DealContact(enemy,damage,elapsed);
  if (trainingTarget) sparringDealt_+=int(damage);
  const auto eventBefore=visualEventCount_;
  EmitVisual((index==0 || index==7 || index==12)?CombatVisualKind::Hit:CombatVisualKind::HeavyHit,enemy.position,enemy.ContactHeight(),facing_,enemy.id,elapsed);
  if(visualEventCount_>eventBefore) {
    auto& event=visualEvents_[eventBefore];
    event.chain=chainSpent;
    if(added>0)event.discharge=rune_.kind;
    event.discipline=disciplineSpent || attackConfluence_;
    event.pinned=class_==ClassId::Scout && (index==5 || index==13) && enemy.health>0 && enemy.rooted>0;
  }
  attackFlash_=.2f;
  message_=attackEmpowered_?CombatStyleInfo().payoff:"Hit.";
  if ((index==1 || index==10 || (index==9 && class_==ClassId::Warrior) || ((index==6 || index==7) && class_==ClassId::Psionic) || (index==5 && (class_==ClassId::Psionic || class_==ClassId::Bard))) && enemy.windup>0 && enemy.Interruptible()) {
    enemy.windup=0; enemy.attackCooldown=class_==ClassId::Psionic?1.5f:.8f;
    if(index==10) {
      if(class_==ClassId::Warrior) barrier_=std::max(barrier_,40.f);
      if(class_==ClassId::Mage) classResource_=std::min(CombatStyleInfo().capacity,classResource_+1);
      if(class_==ClassId::Scout) {enemy.exposed=std::max(enemy.exposed,6.f);classResource_=std::min(CombatStyleInfo().capacity,classResource_+1);}
      if(class_==ClassId::Priest)barrier_=std::max(barrier_,24.f);
    }
    if(enemy.id==GateWatch::first)DisruptWatch();
    if(gate_.Active())++gate_.interrupts;
    if(enemy.kind==EnemyKind::Wraith)enemy.attackCooldown=std::max(enemy.attackCooldown,lanceDisruption);
    Emit(FeedbackKind::Interrupt,enemy.position);
    if(ReplayActive() && enemy.id>=100 && enemy.id<106) ++replayReport_.interrupts;
    EmitVisual(CombatVisualKind::Interrupt,enemy.position,1.4f,facing_,enemy.id,elapsed);
    if(enemy.id!=GateWatch::first || watch_.delay<=0)
      message_=std::string(Spell(index).name)+" interrupted the enemy attack.";
  }
  if(enemy.health<=0)ResolveDefeat(enemy,previousLevel,trainingTarget);
}

// Rune pulses and weapon hits share aggro, damage reports and kill credit.
// Only weapon contacts can grant class resources or advance a rune sequence.
void Simulation::DealContact(Enemy& enemy,float damage,float elapsed) {
  // Timestamp the first real hit. The cadence echo and the first two
  // crossfire phases already capped damage before healing and reporting.
  if(gate_.bell.Peal() && enemy.id==IronBell::regent && damage>0) {
    auto& bell=gate_.bell;
    if(!bell.plates && bell.CurrentToll().Clean() && !bell.CurrentToll().Returned())
      bell.tolls[bell.round].counter=bell.ContactTime(combatStep_,elapsed);
    if(bell.Crossfire() && bell.round<2 && enemy.health-damage<=bell.HealthFloor(enemy.MaxHealth()))
      bell.phaseBroken=true;
  }
  if(NightCrossing::Member(enemy.id))RaiseAlarm(enemy.id-NightCrossing::first);
  if(NorthRoad::Member(enemy.id))EngageNorth(enemy.id);
  enemy.health-=damage;
  if(gate_.Active())gate_.dealt+=damage;
  if(ReplayActive() && enemy.id>=100 && enemy.id<106)replayReport_.damage+=damage;
  if(enemy.kind==EnemyKind::Dummy)enemy.health=std::max(1.f,enemy.health);
  Emit(FeedbackKind::Damage,enemy.position,int(damage));
  enemy.hitFlash=std::max(enemy.hitFlash,.2f-elapsed);
  enemy.damagedThisUpdate=true;
  enemy.state=enemy.kind==EnemyKind::Dummy?EnemyState::Idle:EnemyState::Pursuing;
}

void Simulation::ResolveDefeat(Enemy& enemy,int previousLevel,bool trainingTarget) {
    if(enemy.id==WolfRescue::hunter){EndRescue(true);return;}
    if(enemy.id==TuskHunt::id){EndHunt(true);return;}
    if (TargetActor() && TargetActor()->id==enemy.id) target_=-1;
    enemy.state=EnemyState::Dead; enemy.path.clear(); enemy.windup=0;enemy.ForgetHunt();
    if(enemy.id==TideLedger::buyer || enemy.id==SaltCutters::skipper || enemy.id==Lighthouse::clerk || enemy.id==Anchorage::captain || enemy.id==Tollhouse::orsen || enemy.id==SaltMill::radek || DrownedQuay::Member(enemy.id) || enemy.id==FeverWard::miron || DawnTrail::Member(enemy.id) || LastVigil::Member(enemy.id)){enemy.looted=true;return;}
    if(VillageDefence::Member(enemy.id)) {
      if(VillageDefence::Ram(enemy.id))watch_.defence.fall=1;
      enemy.looted=true;return;
    }
    if(BrokenSeal::Member(enemy.id)) {enemy.looted=true;return;}
    if(NightCrossing::Member(enemy.id)) {enemy.looted=true;message_="Lookout down. Lead the scout to the coach.";return;}
    if(ReliefConvoy::Member(enemy.id)) {
      enemy.looted=true;message_="Ambusher down.";return;
    }
    if(NorthRoad::Member(enemy.id)) {
      enemy.looted=true;
      message_=Watch().north.Clear()?"Post secured. Raise the signal with E.":"One down. Secure the north post.";
      return;
    }
    if(GateWatch::Member(enemy.id)) {
      enemy.looted=true;
      if(enemy.id==GateWatch::first)watch_.alarm=watch_.delay=watch_.work=0;
      message_=Watch().Clear()?"Gate secured. Take the ledger beside the hall.":"Sentry defeated.";
      return;
    }
    if(gate_.Active()){enemy.looted=true;return;}
    if (trainingTarget) { EndSparring("Victory"); return; }
    if(enemy.Beast()) {BeastDefeated(enemy,previousLevel);return;}
    if(FrontierActive()) {
      enemy.looted=true;
      message_=FrontierReady()?std::string("Squad defeated. Report to ")+DescribeQuest(CurrentQuest()).speaker+".":
        "Frontier enemy defeated. Clear the remaining positions.";
      return;
    }
    Emit(FeedbackKind::Experience,enemy.position,40);
    message_="Raider defeated. Press E nearby to loot.";
    if (quest_==Quest::Active) { quest_=Quest::Return; message_="Patrol complete. Return to the gold beacon and press E."; }
    RestoreForLevel(previousLevel);
}

void Simulation::UpdateCombat(float dt,bool advanceAttack,Vec2 from,float fromHeight,bool advanceHeal) {
  const auto enemies=[&](float remaining,float frameTail=0.f) {
    // Advance all actors to the next committed contact together. Processing a
    // whole frame per actor allowed a later fatal hit to cancel an earlier one
    // just because its actor appeared first in the vector.
    while (remaining>0 && health_>0) {
      float step=prayer_.remaining>0?std::min(remaining,prayer_.remaining):remaining;
      // A bolt arriving before a ram strike interrupts that strike even
      // when both contacts fall in one frame. A tie goes to the attacker.
      const auto& siege=watch_.defence;
      if(siege.Assault() && siege.bolt>0)step=std::min(step,siege.bolt);
      if(Hunting())step=std::min(step,watch_.rescue.Active()?watch_.rescue.Remaining():watch_.hunt.NextContact());
      const auto& f=watch_.fever;
      if(f.Fighting() && watchActors_[0].health>0)step=std::min(step,f.locked?f.timer:f.timer-f.LockTime());
      if(watch_.inquest.Fighting() && watchActors_[0].health>0)step=std::min(step,watch_.inquest.Remaining());
      const auto& cutters=watch_.cutters;
      if(cutters.Fighting() && watchActors_[0].health>0)step=std::min(step,cutters.Period()-cutters.clock);
      const auto& lamp=watch_.light;
      if(lamp.Fighting() && watchActors_[0].health>0)step=std::min(step,lamp.Remaining());
      const auto& ship=watch_.harbour;
      if(ship.Fighting() && watchActors_[0].health>0)step=std::min(step,ship.Boundary());
      const auto& toll=watch_.toll;
      if(toll.Fighting() && watchActors_[0].health>0)step=std::min(step,toll.Remaining());
      const auto& mill=watch_.mill;
      if(mill.Fighting() && watchActors_[0].health>0)step=std::min(step,mill.Remaining());
      const auto& q=watch_.quay;
      Vec2 guards[2]{};
      if(q.Fighting()) {
        using Q=DrownedQuay;
        const float boundary=q.clock<Q::warning?Q::warning:q.clock<Q::warning+Q::travel?Q::warning+Q::travel:Q::interval;
        step=std::min(step,boundary-q.clock);
        for(unsigned i=0;i<q.Crew();++i)guards[i]=watchActors_[i].position;
      }
      if(watch_.vigil.Incoming())step=std::min(step,watch_.vigil.remaining);
      for (const auto& enemy : CombatantsMutable())
        if (enemy.health>0 && enemy.windup>0) step=std::min(step,enemy.windup);
      if (sparring_ && trainer_.windup>0) step=std::min(step,trainer_.windup);
      if(rune_.call.pending)step=std::min(step,rune_.call.next);
      const float tail=std::max(0.f,remaining-step);
      if(gate_.bell.Active()) {
        float overlap=0;
        for(const auto& e:enemies_)
          if(e.health>0 && !WardProtected(e))overlap=std::max(overlap,e.exposed);
        gate_.bell.exposedTime+=std::min(step,overlap);
      }
      rune_.Advance(step);
      TurnShield(step,frameTail+tail);
      for (auto& enemy : CombatantsMutable()) UpdateEnemy(enemy,step,frameTail+tail);
      if(Hunting() && health_>0) {
        const auto at=[&](float u){return Vec2{from.x+(player_.x-from.x)*u,from.z+(player_.z-from.z)*u};};
        const float a=std::clamp(1.f-(frameTail+remaining)/dt,0.f,1.f);
        const float b=std::clamp(1.f-(frameTail+tail)/dt,0.f,1.f);
        if(watch_.rescue.Active())AdvanceRescue(step,frameTail+tail,at(b),fromHeight+(height_-fromHeight)*b);
        else AdvanceHunt(step,frameTail+tail,at(a),at(b),fromHeight+(height_-fromHeight)*a,fromHeight+(height_-fromHeight)*b);
      }
      if(watch_.inquest.Fighting() && health_>0 && watchActors_[0].health>0) {
        const float u=dt>0?std::clamp(1.f-(frameTail+tail)/dt,0.f,1.f):1.f;
        ResolveLedger(step,frameTail+tail,{from.x+(player_.x-from.x)*u,from.z+(player_.z-from.z)*u});
      }
      if(cutters.Fighting() && health_>0 && watchActors_[0].health>0) {
        const auto at=[&](float u){return Vec2{from.x+(player_.x-from.x)*u,from.z+(player_.z-from.z)*u};};
        const float a=std::clamp(1.f-(frameTail+remaining)/dt,0.f,1.f);
        const float b=std::clamp(1.f-(frameTail+tail)/dt,0.f,1.f);
        AdvanceCable(step,frameTail+tail,at(a),at(b),fromHeight+(height_-fromHeight)*a,fromHeight+(height_-fromHeight)*b);
      }
      if(lamp.Fighting() && health_>0 && watchActors_[0].health>0) {
        const float u=dt>0?std::clamp(1.f-(frameTail+tail)/dt,0.f,1.f):1.f;
        AdvanceLens(step,frameTail+tail,{from.x+(player_.x-from.x)*u,from.z+(player_.z-from.z)*u});
      }
      if(ship.Fighting() && health_>0 && watchActors_[0].health>0) {
        const float u=dt>0?std::clamp(1.f-(frameTail+tail)/dt,0.f,1.f):1.f;
        AdvanceMortar(step,frameTail+tail,{from.x+(player_.x-from.x)*u,from.z+(player_.z-from.z)*u});
      }
      if(toll.Fighting() && health_>0 && watchActors_[0].health>0) {
        const float u=dt>0?std::clamp(1.f-(frameTail+tail)/dt,0.f,1.f):1.f;
        AdvanceVolley(step,frameTail+tail,{from.x+(player_.x-from.x)*u,from.z+(player_.z-from.z)*u});
      }
      if(mill.Fighting() && health_>0 && watchActors_[0].health>0) {
        const auto at=[&](float back){
          const float u=dt>0?std::clamp(1.f-back/dt,0.f,1.f):1.f;
          return Vec2{from.x+(player_.x-from.x)*u,from.z+(player_.z-from.z)*u};
        };
        AdvancePressure(step,frameTail+tail,at(frameTail+remaining),at(frameTail+tail));
      }
      if(q.Fighting() && health_>0 && (watchActors_[0].health>0 || (q.beacon && watchActors_[1].health>0))) {
        const auto at=[&](float back){
          const float u=dt>0?std::clamp(1.f-back/dt,0.f,1.f):1.f;
          return Vec2{from.x+(player_.x-from.x)*u,from.z+(player_.z-from.z)*u};
        };
        AdvanceBreaker(step,frameTail+tail,at(frameTail+remaining),at(frameTail+tail),guards);
      }
      if(f.Fighting() && watchActors_[0].health>0 && health_>0) {
        const float u=dt>0?std::clamp(1.f-(frameTail+tail)/dt,0.f,1.f):1.f;
        AdvanceSignal(step,frameTail+tail,{from.x+(player_.x-from.x)*u,from.z+(player_.z-from.z)*u});
      }
      if(siege.Assault() && siege.bolt>0)AdvanceBolt(step);
      if(watch_.vigil.Incoming() && health_>0)AdvanceSalvo(step,frameTail+tail);
      if (sparring_) UpdateEnemy(trainer_,step,frameTail+tail);
      // Hostile actions win exact ties, including a lethal blow at a healing beat.
      if(health_>0 && rune_.call.pending && rune_.call.next<=.000001f) {
        const float u=dt>0?std::clamp(1.f-(frameTail+tail)/dt,0.f,1.f):1.f;
        PulseRune({from.x+(player_.x-from.x)*u,from.z+(player_.z-from.z)*u},frameTail+tail);
      }
      for(auto& dummy:dummies_) {
        dummy.health=std::min(200.f,dummy.health+200.f*step);
        dummy.snared=std::max(0.f,dummy.snared-step); dummy.rooted=std::max(0.f,dummy.rooted-step);
        dummy.stunned=std::max(0.f,dummy.stunned-step); dummy.exposed=std::max(0.f,dummy.exposed-step);
      }
      if(prayer_.remaining>0) {
        prayer_.remaining-=step;
        if(prayer_.remaining<=1e-6f)prayer_={};
      }
      remaining=tail;
    }
  };
  // Resolve hostile contacts up to the heal, then apply its protection
  // before advancing later contacts. An exact tie goes to the attacker.
  if(advanceHeal && CastingRecovery()) {
    const float first=std::min(dt,recoveryCast_),tail=dt-first;
    enemies(first,tail);
    if(CastingRecovery()) {
      recoveryCast_-=first;
      if(recoveryCast_<=1e-6f)CompleteRecovery(tail);
    }
    enemies(tail);
    return;
  }
  if (!advanceAttack || !Attacking()) { enemies(dt); return; }
  const bool heavy=HeavyAttack();
  const float rate=AttackRate();
  const float before=attackAge_,after=before+dt*rate,contact=combat::Contact(heavy);
  // An earlier fatal counterattack cancels contact. Selection changes cannot
  // redirect an already committed stroke. Equal-time enemy contact wins.
  const float stroke=combat::StrokeStart(heavy);
  // Stop exactly at the launch boundary. The target can step into cover
  // during the wind-up. After release only its path from this origin counts.
  if(PreparingProjectile() && after+1e-6f>=stroke) {
    const float first=std::clamp((stroke-before)/rate,0.f,dt);
    const float tail=dt-first;
    enemies(first,tail);
    if(Attacking()) {
      // Movement has integrated the full step. Sample the cast at the
      // crossing, not the end of a long frame around a corner.
      const float u=dt>0?first/dt:0;
      const Vec2 launch{from.x+(player_.x-from.x)*u,from.z+(player_.z-from.z)*u};
      const float altitude=fromHeight+(height_-fromHeight)*u;
      const auto* victim=AttackVictim();
      const auto failure=CheckProjectileAim(victim,launch,altitude);
      if(failure!=CastFailure::None)BreakProjectile(failure,tail);
      else {
        releaseOrigin_=launch;releaseHeight_=map_.Height(launch)+altitude;projectileReleased_=true;
        attackAge_=stroke;
        const auto aim=Difference(victim->position,launch);
        const float yaw=Length(aim)>.001f?std::atan2(aim.x,aim.z):facing_;
        releaseYaw_=yaw;
        EmitVisual(CombatVisualKind::SpellCast,launch,altitude,yaw,0,tail);
        // Queue mobility against the release, independent of the HUD target.
        // Start movement on the next movement step, after sampling the socket.
        if(queuedAttack_==2) {
          queuedAttack_=-1;queueRemaining_=0;
          UseAbility(2,0,queuedSide_);
        }
      }
    }
    // At most one split. The remainder sees a released or cancelled cast.
    if(tail>0)UpdateCombat(tail,Attacking(),player_,height_);
    return;
  }
  const bool contactReached=before<contact && after+1e-6f>=contact;
  if (contactReached) {
    const float first=std::clamp((contact-before)/rate,0.f,dt);
    enemies(first,dt-first);
    if (Attacking()) ResolveAttack(dt-first);
    if(queuedAttack_==3) {
      queuedAttack_=-1;queueRemaining_=0;
      if(health_>0 && ShieldEquippedForStroke() && cooldowns_[3]<=0)
        RaiseDuringRecovery(dt-first);
    }
    enemies(dt-first);
  } else enemies(dt);
  if (!Attacking()) return;
  if (!projectileReleased_ && before<stroke && after>=stroke)
    EmitVisual(ClassInfo().range>3?CombatVisualKind::SpellCast:heavy?CombatVisualKind::HeavyStrike:CombatVisualKind::Strike,
      player_,height_,facing_,0,std::max(0.f,(after-stroke)/rate));
  attackAge_=contactReached?std::max(after,contact):after;
  if (after>=combat::Duration(heavy)) {
    // The intercepted foe may arrive just after the sword settles. Keep
    // facing that selected wind-up until contact or a new action.
    const auto waiting=guardFoe_;
    CancelAttack();
    if(GuardWindow()>0 && barrier_>0)guardFoe_=waiting;
  }
}

const char* Simulation::AbilityStatus(int index) const {
  if (!ValidSpell(index) || health_<=0 || (index>=8 && !AdvancedClass(class_))) return "DISABLED";
  if(Level()<SpellLevel(index)) return index==13?"REQUIRES LEVEL 3":index==14?"REQUIRES LEVEL 4":index==8?"REQUIRES LEVEL 5":index==9?"REQUIRES LEVEL 8":index==10?"REQUIRES LEVEL 6":"REQUIRES LEVEL 10";
  if(index==3 && CanFoldPrayer())return "READY";
  if (cooldowns_[index]>0) return "COOLDOWN";
  if ((index==6 || index==11) && !EmpoweredReady()) return "LOW RESERVE";
  if (Dashing()) return "DASHING";
  if (CastingRecovery()) return "CASTING";
  if (Attacking() && !(index==3 && CanRaiseDuringRecovery()) && !(index==2 && CanEvadeAfterRelease())) return "RECOVERING";
  if ((index<2 || index>=5) && PhysicalLauncher(WeaponFor(class_).form) && inventory_.Worn(GearSlot::Weapon)==Item::None) return "NO WEAPON";
  if(SteadyAttack(index) && (!Grounded() || Length(movementVelocity_)>.15f)) return "STAND STILL";
  if (index==3) {
    if(ClassHealer(class_) && health_>=MaxHealth()) return "FULL HEALTH";
    if(health_<=ClassRecoveryCost(class_)) return "LOW HEALTH";
    if(ClassRecoveryCast(class_)>0 && (!Grounded() || Length(movementVelocity_)>.15f)) return "STAND STILL";
    return "READY";
  }
  if (index==2) {
    if(RetreatMobility()) return "READY";
    switch (CheckDashTarget()) {
    case DashCheck::NoTarget: return "NO TARGET";
    case DashCheck::Returning: return "RETURNING";
    case DashCheck::TooClose: return "TOO CLOSE";
    case DashCheck::TooFar: return "OUT OF RANGE";
    case DashCheck::Blocked: return "BLOCKED";
    case DashCheck::Ready: return "READY";
    }
  }
  const auto* target=TargetActor();
  if (!target || target->health<=0) return "NO TARGET";
  if (target->state==EnemyState::Returning) return "RETURNING";
  if (Length(Difference(target->position,player_))>Spell(index).range || height_>1.5f) return "OUT OF RANGE";
  return HasLineOfSight(player_,target->position)?"READY":"BLOCKED";
}

void Simulation::PrepareFrontierEnemies(int rank) {
  chain_.Clear();discipline_.Clear();rune_.EndEncounter();retreatThreat_=0; // Encounter actors reuse IDs; old contacts must not follow them.
  constexpr Vec2 west[]={{-23,15},{-19,19},{-24,23}};
  constexpr Vec2 north[]={{-6,25},{0,27},{6,25}};
  constexpr Vec2 highlands[6][6]={
    {{-55,30},{-51,35},{-47,42},{-42,47},{-38,48},{-33,53}},
    {{50,39},{56,44},{43,49},{49,54},{33,55},{39,61}},
    {{-20,61},{-16,65},{11,62},{17,66},{-6,68},{0,71}},
    {{-55,-94},{-50,-100},{-40,-105},{-33,-111},{-26,-97},{-20,-104}},
    {{-90,-87},{-82,-87},{-92,-94},{-80,-94},{-89,-98},{-83,-98}},
    {{83,-99},{91,-102},{64,-110},{69,-114},{94,-109},{99,-111}}};
  enemies_.resize(rank>=11?6:3);
  for(std::size_t i=0;i<enemies_.size();++i) {
    const auto home=rank>=11?highlands[std::min(rank-11,5)][i]:rank==8?west[i]:rank>=9?north[i]:enemies_[i].home;const EntityId id=100+EntityId(i);
    enemies_[i]=Enemy{};auto& enemy=enemies_[i];enemy.home=enemy.position=home;enemy.id=id;enemy.rank=rank;
    enemy.kind=(rank>=11?(rank==13 || rank>=15) && i==5:i==2)?EnemyKind::Captain:(rank+i)%2?EnemyKind::Reaver:EnemyKind::Wraith;
    enemy.health=enemy.MaxHealth();
    if(rank==9 || rank==15) {enemy.health=0;enemy.looted=true;enemy.state=EnemyState::Dead;}
  }
  StopMovement();target_=-1;
}
void Simulation::AdvanceRitual() {
  if(!RitualActive() || ritualStage_>=4) return;
  ++ritualStage_;ritualCharge_=0;StopMovement();
  if(ritualStage_==4) {message_="The ridge beacon is secure. Return to Warden Ilar.";return;}
  for(int i=(ritualStage_-1)*2;i<ritualStage_*2;++i) {
    auto& enemy=enemies_[i];enemy.position=enemy.home;enemy.health=enemy.MaxHealth();enemy.looted=false;
    enemy.state=EnemyState::Idle;enemy.attackCooldown=.8f;enemy.windup=0;enemy.path.clear();
  }
  EmitVisual(CombatVisualKind::EnemyQuake,WorldMap::ritualSite,0,0);
  message_="A new wave approaches the beacon. Defeat both attackers.";
}
void Simulation::UpdateRitual(float dt) {
  if(!RitualActive() || ritualStage_==0 || ritualStage_==4) return;
  if(health_<=0 || !Grounded() || Dashing() || Attacking() || damagedThisUpdate_ ||
      Length(Difference(player_,WorldMap::ritualSite))>5 || DefeatedCount()!=int(enemies_.size())) {ritualCharge_=0;return;}
  ritualCharge_+=dt;if(ritualCharge_>=4) AdvanceRitual();
}
bool Simulation::CourtGuarded(int site) const {
  if(!CourtActive() || site<0 || site>=3) return false;
  // Assigned sentries must be defeated, not merely kited away from the plate.
  const int first=site*2,last=std::min(first+2,5);
  for(int i=first;i<last;++i) if(enemies_[i].health>0) return true;
  return false;
}
void Simulation::UpdateCourt(float dt,const Command& command) {
  if(courtChannelSite_<0) return;
  if(!CourtActive() || health_<=0 || !Grounded() || Dashing() || Attacking() || CastingRecovery() ||
    damagedThisUpdate_ || command.haltMovement || Length(command.movement)>.001f || command.jump ||
    Length(movementVelocity_)>.15f || !CanReadSurvey(WorldMap::courtSeals[courtChannelSite_]) || CourtGuarded(courtChannelSite_)) {
    courtChannel_=0;courtChannelSite_=-1;message_="Seal breaking interrupted. Press E to try again.";return;
  }
  // E starts a fresh channel; no retroactive credit for the input frame.
  if(command.interact) return;
  courtChannel_+=dt;
  if(courtChannel_>=2.5f) {
    const auto p=WorldMap::courtSeals[courtChannelSite_];
    courtSeals_|=1u<<courtChannelSite_;courtChannel_=0;courtChannelSite_=-1;
    EmitVisual(CombatVisualKind::Interrupt,p,.3f,0);
    message_=courtSeals_==7?"All seals broken. The captain is vulnerable.":"Court seal broken. Follow the atlas to the next one.";
  }
}
void Simulation::UpdateSupplies(float dt,const Command& command) {
  if(supplySite_<0)return;
  if(!SuppliesActive() || health_<=0 || !Grounded() || Dashing() || Attacking() || CastingRecovery() ||
    damagedThisUpdate_ || command.haltMovement || command.jump || Length(command.movement)>.001f ||
    Length(movementVelocity_)>.15f || !CanReadSurvey(ExpeditionSite(supplySite_))) {
    supplySite_=-1;supplyCharge_=0;message_="Supply recovery interrupted. Press E to try again.";return;
  }
  if(command.interact)return;
  supplyCharge_+=dt;
  if(supplyCharge_>=3) {
    expeditionMask_|=1u<<supplySite_;supplySite_=-1;supplyCharge_=0;
    message_=expeditionMask_==7?"All three caches recovered. Return to Tessa.":"Supplies recovered. The atlas marks the next cache.";
  }
}
void Simulation::Interact() {
  if(WatchInteraction())return;
  if(!ReplayActive() && Grounded() && !Attacking() && !Dashing())
    for(int d:{2,5})if(hunts_[d]==1)for(int i=0;i<3;++i)if(!(huntMarks_[d]&(1u<<i)) && CanReadSurvey(population::Cache(d,i))) {
      huntMarks_[d]|=1u<<i;message_=HuntReady(d)?"Commission ready. Return to its speaker.":"Recovered a commission cache. The remaining sites are marked on the atlas.";return;
    }
  if (sparring_) { EndSparring("Stopped"); return; }
  if(CourtActive()) for(int i=0;i<3;++i) if(CanReadSurvey(WorldMap::courtSeals[i])) {
    if(courtSeals_&(1u<<i)) {message_="This court seal is already broken.";return;}
    if(CourtGuarded(i)) {message_="Defeat this seal's sentries before breaking it.";return;}
    if(!Grounded() || Dashing() || Attacking() || CastingRecovery()) {message_="Stand still beside the seal before breaking it.";return;}
    if(courtChannelSite_!=i) {StopMovement();courtChannelSite_=i;}
    message_="Breaking the court seal. Remain still for 2.5 seconds.";return;
  }
  if(RitualActive() && CanReadSurvey(WorldMap::ritualSite)) {
    if(!Grounded() || Dashing() || Attacking()) {message_="Stand beside the beacon before beginning the vigil.";return;}
    if(ritualStage_==0) AdvanceRitual();
    else message_=ritualStage_==4?"The ridge beacon is secure. Return to Warden Ilar.":"Defeat the wave, then remain within five metres of the beacon for four seconds.";
    return;
  }
  if(SurveyActive()) for(unsigned i=0;i<WorldMap::surveySites.size();++i) {
    const auto site=WorldMap::surveySites[i];
    if(!CanReadSurvey(site)) continue;
    if(!Grounded() || Dashing()) {message_="Land beside the survey stone to read its bearing.";return;}
    const auto bit=1u<<i;
    if(surveyMask_&bit) message_="This bearing is already recorded.";
    else {surveyMask_|=bit;StopMovement();message_=surveyMask_==7?"All three bearings recorded. Return to Surveyor Mara.":"Bearing recorded. The atlas marks the next unread stone.";}
    return;
  }
  if(ExpeditionActive()) for(int i=0;i<3;++i) {
    const auto site=ExpeditionSite(i);if(!CanReadSurvey(site)) continue;
    if(expeditionMask_&(1u<<i)) {message_="This site has already been recovered.";return;}
    if(!Grounded() || Dashing() || Attacking()) {message_=SuppliesActive()?"Stand on the ground to recover supplies.":"Stand on the ground to inspect the stone.";return;}
    if(SuppliesActive()) {
      if(CastingRecovery())return;
      if(supplySite_!=i){StopMovement();supplySite_=i;supplyCharge_=0;}
      message_="Recovering supplies. Remain still for three seconds.";return;
    }
    if(frontierCompleted_==10 && std::any_of(enemies_.begin(),enemies_.end(),[&](const Enemy& e){return e.health>0 && Length(Difference(e.position,site))<7;})) {
      message_="The signal is guarded. Clear enemies within seven metres.";return;
    }
    expeditionMask_|=1u<<i;StopMovement();
    message_=SuppliesActive()?(expeditionMask_==7?"All three caches recovered. Return to Tessa.":"Supplies recovered. The atlas marks the next cache."):
      expeditionMask_==7?"All three sites secured. Return to the expedition leader.":"Site recorded. The atlas marks the next objective.";return;
  }
  const bool nearbyLoot=NearbyLoot().bodies>0;
  if (!nearbyLoot && NearQuartermaster()) {
    if (CanTrade()) { tradeRequested_=true; message_="Quartermaster: supplies and equipment for the Dawnwatch patrol."; }
    else message_="Land before speaking to the quartermaster.";
    return;
  }
  if (!nearbyLoot && Length(Difference(player_,WorldMap::trainingPost))<=2.5f && HasLineOfSight(player_,WorldMap::trainingPost)) {
    if (ReplayActive()) message_="End the veteran rehearsal before sparring.";
    else if (anchorQuest_!=AnchorQuest::Complete) message_="Secure Dawnwatch before starting a sparring round.";
    else if (!Grounded() || Dashing()) message_="Finish moving before starting a sparring round.";
    else StartSparring();
    return;
  }
  if (Length(Difference(player_,WorldMap::astralAnchor))<=2.5f &&
    HasLineOfSight(player_,WorldMap::astralAnchor)) {
    if (anchorQuest_!=AnchorQuest::Active) {
      message_=anchorQuest_>=AnchorQuest::Return?"The astral anchor is stable.":"Speak to the beacon keeper about the astral anchor.";
    } else if (DefeatedCount()!=static_cast<int>(enemies_.size())) {
      message_="Defeat all three raiders before stabilizing the anchor.";
    } else if (!Grounded() || Dashing()) message_="Finish moving before stabilizing the anchor.";
    else if (!Channeling()) { channelRemaining_=channelDuration; message_="Stabilizing the anchor. Stand still for three seconds."; }
    // Loot still takes precedence over an unavailable/already stable anchor.
    if (Channeling()) return;
  }
  QuestId speakerQuest=QuestId::None;
  if(Length(Difference(player_,questGiver))<=3) speakerQuest=std::min(CurrentQuest(),QuestId::Watch7);
  for(unsigned i=0;i<WorldMap::residents.size();++i) {
    const auto& npc=WorldMap::residents[i];
    if(Length(Difference(player_,npc.position))>3 || !HasLineOfSight(player_,npc.position)) continue;
    const auto id=QuestId(int(QuestId::Watch8)+i);
    if(!HuntingQuest(id) && id>CurrentQuest()) {message_=npc.greeting;return;}
    speakerQuest=id;break;
  }
  if (speakerQuest==QuestId::None) {
    if (NearbyLoot().bodies>0) CollectNearbyLoot();
    else if (Length(Difference(player_,WorldMap::astralAnchor))>2.5f)
      message_="Move near a resident, survey stone, astral anchor or loot bag and press E.";
    return;
  }
  const auto speaker=QuestLocation(speakerQuest);
  if(health_<=0 || !Grounded() || Dashing() || !HasLineOfSight(player_,speaker)) {message_="Stand beside the quest speaker to talk.";return;}
  StopMovement();
  questDialogue_=speakerQuest;
  message_=std::string(DescribeQuest(speakerQuest).speaker)+": read the assignment and its rewards.";
}

bool Simulation::LootAccessible(const Enemy& enemy) const {
  return health_>0 && !ReplayActive() && !sparring_ && enemy.health<=0 && !enemy.looted &&
    enemy.kind!=EnemyKind::Dummy && enemy.kind!=EnemyKind::Trainer &&
    (Length(Difference(player_,enemy.position))<=2.5f || WolfFetch(enemy)) && HasLineOfSight(player_,enemy.position);
}
LootSummary Simulation::NearbyLoot() const {
  LootSummary result;
  for(const auto& enemy:Combatants())if(LootAccessible(enemy)) {
    ++result.bodies;
    if(enemy.Beast()) {
      const auto bit=std::uint64_t(1)<<(enemy.id-population::beastBase);
      if(!(beastLoot_&bit)) {
        result.gold+=2;
        result.ore+=(enemy.id-population::beastBase)%6==5?3:1;
      }
    } else {result.gold+=5;++result.potions;++result.ore;}
  }
  return result;
}
void Simulation::CollectNearbyLoot() {
  std::vector<Enemy*> candidates;
  for(auto& enemy:CombatantsMutable())if(LootAccessible(enemy))candidates.push_back(&enemy);
  if(candidates.empty())return;
  // Stable nearest-first acceptance makes a partly full bag deterministic.
  std::sort(candidates.begin(),candidates.end(),[&](const Enemy* a,const Enemy* b) {
    const float da=Length(Difference(player_,a->position)),db=Length(Difference(player_,b->position));
    return da==db?a->id<b->id:da<db;
  });
  const auto previous=Trophies();
  LootSummary result;result.remaining=4;
  for(auto* enemy:candidates) {
    if(enemy->Beast()) {
      const auto bit=std::uint64_t(1)<<(enemy->id-population::beastBase);
      if(!(beastLoot_&bit)){
        gold_+=2;result.gold+=2;
        result.ore+=(enemy->id-population::beastBase)%6==5?3:1;
      }
      beastLoot_|=bit;
    } else {
      // A corpse's original bundle is atomic: failed potion insertion retains
      // both the gold and the corpse, without suppressing other eligible loot.
      if(!inventory_.Add(Item::Potion)){++result.blocked;continue;}
      gold_+=5;result.gold+=5;++result.potions;++result.ore;
    }
    enemy->looted=true;++result.bodies;
  }
  AwardDrops(previous,result);
  lootReport_=result;
  message_=result.blocked?"Some spoils remain. Make room in your bag and collect again.":
    result.gold?"Nearby spoils collected.":"These hunting grounds have already yielded their spoils.";
}
bool Simulation::CanReadSurvey(Vec2 site) const {
  const auto delta=Difference(player_,site);const float distance=Length(delta);
  if(distance<.55f || distance>2.3f) return false;
  // The marker is solid. Test sight to its near face, not into its stone core.
  return HasLineOfSight(player_,{site.x+delta.x*.55f/distance,site.z+delta.z*.55f/distance});
}

QuestId Simulation::CurrentQuest() const {
  if(ReplayActive()) return QuestId(int(QuestId::Watch1)+replayChapter_);
  return quest_!=Quest::Complete?QuestId::Patrol:anchorQuest_!=AnchorQuest::Complete?QuestId::Anchor:
    QuestId(int(QuestId::Watch1)+std::min(frontierCompleted_,frontierQuestCount-1));
}
bool Simulation::CanTalkToKeeper() const {
  const auto speaker=questDialogue_==QuestId::None?QuestLocation(CurrentQuest()):DialoguePosition();
  return health_>0 && Grounded() && !Dashing() && !sparring_ &&
    Length(Difference(player_,speaker))<=3 && HasLineOfSight(player_,speaker);
}

QuestStage Simulation::DialogueStage() const {
  if(HuntingQuest(questDialogue_)) {const int i=HuntIndex(questDialogue_);return hunts_[i]==2?QuestStage::Complete:hunts_[i]==0?QuestStage::Offer:HuntReady(i)?QuestStage::TurnIn:QuestStage::Progress;}
  if(ReplayActive() && questDialogue_==CurrentQuest()) return FrontierReady()?QuestStage::TurnIn:QuestStage::Progress;
  if(questDialogue_>=QuestId::Watch1) {
    if(int(questDialogue_)-int(QuestId::Watch1)<frontierCompleted_) return QuestStage::Complete;
    return !frontierActive_?QuestStage::Offer:FrontierReady()?QuestStage::TurnIn:QuestStage::Progress;
  }
  if (questDialogue_==QuestId::Patrol)
    return quest_==Quest::Available?QuestStage::Offer:quest_==Quest::Active?QuestStage::Progress:
      quest_==Quest::Return?QuestStage::TurnIn:QuestStage::Complete;
  if (questDialogue_==QuestId::Anchor)
    return anchorQuest_==AnchorQuest::Available?QuestStage::Offer:anchorQuest_==AnchorQuest::Active?QuestStage::Progress:
      anchorQuest_==AnchorQuest::Return?QuestStage::TurnIn:QuestStage::Complete;
  return QuestStage::Progress;
}

QuestAction Simulation::QuestPrimaryAction() const {
  if(HuntingQuest(questDialogue_)) {if(ReplayActive())return QuestAction::None;const int i=HuntIndex(questDialogue_);return hunts_[i]==0?QuestAction::AcceptHunt:hunts_[i]==1 && HuntReady(i)?QuestAction::CompleteHunt:QuestAction::None;}
  if(ReplayActive()) return questDialogue_==CurrentQuest() && FrontierReady()?QuestAction::FinishReplay:QuestAction::None;
  if(ReplayAvailable(questDialogue_)) return QuestAction::BeginReplay;
  if(questDialogue_>=QuestId::Watch1 && anchorQuest_==AnchorQuest::Complete) {
    const auto stage=DialogueStage();
    return stage==QuestStage::Offer?QuestAction::AcceptFrontier:stage==QuestStage::TurnIn?QuestAction::CompleteFrontier:QuestAction::None;
  }
  if (questDialogue_==QuestId::Patrol)
    return quest_==Quest::Available?QuestAction::AcceptPatrol:quest_==Quest::Return?QuestAction::CompletePatrol:QuestAction::None;
  if (questDialogue_==QuestId::Anchor)
    return anchorQuest_==AnchorQuest::Available?QuestAction::AcceptAnchor:anchorQuest_==AnchorQuest::Return?QuestAction::CompleteAnchor:QuestAction::None;
  return QuestAction::None;
}

const char* Simulation::QuestConfirmStatus() const {
  if (questDialogue_==QuestId::None || !CanTalkToKeeper()) return "Return to the quest speaker.";
  if (QuestPrimaryAction()==QuestAction::None)
    return DialogueStage()==QuestStage::Complete?"Reward received. Thank you for your service.":"Complete the objectives, then return.";
  if(QuestPrimaryAction()==QuestAction::BeginReplay || QuestPrimaryAction()==QuestAction::FinishReplay) {
    const auto blocked=BuildChangeStatus();if(*blocked) return blocked;
  }
  if(QuestPrimaryAction()==QuestAction::AcceptFrontier && frontierCompleted_==0 &&
      std::any_of(enemies_.begin(),enemies_.end(),[](const Enemy& enemy){return !enemy.looted;}))
    return "Collect the remaining raider spoils before accepting a new patrol.";
  if (questDialogue_<QuestId::Watch1 && DialogueStage()==QuestStage::TurnIn && inventory_.UsedSlots()>=Inventory::capacity)
    return "Make one free bag slot to claim your reward.";
  return "READY";
}

void Simulation::ConfirmQuest(QuestAction action) {
  if (action==QuestAction::Close) { CloseQuestDialogue(); return; }
  if (action==QuestAction::None || action!=QuestPrimaryAction() || !CanTalkToKeeper()) return;
  if (std::string(QuestConfirmStatus())!="READY") { message_=QuestConfirmStatus(); return; }
  if(action==QuestAction::AcceptHunt || action==QuestAction::CompleteHunt) {ConfirmHunt(action);return;}
  if(action==QuestAction::BeginReplay) {BeginReplay();return;}
  if(action==QuestAction::FinishReplay) {EndReplay(true);return;}
  if(action==QuestAction::AcceptFrontier) {
    if(frontierCompleted_==0) legacyLoot_=int(std::count_if(enemies_.begin(),enemies_.end(),[](const Enemy& e){return e.looted;}));
    expeditionMask_=0;ritualStage_=0;ritualCharge_=0;courtSeals_=0;courtChannel_=0;courtChannelSite_=-1;frontierActive_=true;PrepareFrontierEnemies(frontierCompleted_+1);
    message_=DescribeQuest(questDialogue_).objective;return;
  }
  if(action==QuestAction::CompleteFrontier) {
    const int old=Level();++frontierCompleted_;frontierActive_=false;expeditionMask_=0;ritualStage_=0;ritualCharge_=0;courtSeals_=0;courtChannel_=0;courtChannelSite_=-1;RestoreForLevel(old);
    Emit(FeedbackKind::Experience,player_,250);message_="Dispatch completed. Earned 250 experience.";return;
  }
  if (action==QuestAction::AcceptPatrol) {
    quest_=DefeatedCount()>0?Quest::Return:Quest::Active;
    message_=quest_==Quest::Return?"Patrol threat already defeated. You may complete the quest.":
      "Patrol accepted: defeat one raider beyond the outpost.";
  } else if (action==QuestAction::AcceptAnchor) {
    anchorQuest_=AnchorQuest::Active;
    message_="Secure the anchor: defeat the camp and stabilize the northern crystal.";
  } else {
    const auto& reward=DescribeQuest(questDialogue_);
    if (!inventory_.Add(reward.item)) { message_="Make room in your bag to claim the reward."; return; }
    const int previousLevel=Level();
    if (action==QuestAction::CompletePatrol) { quest_=Quest::Complete; anchorQuest_=AnchorQuest::Available; }
    else if (action==QuestAction::CompleteAnchor) anchorQuest_=AnchorQuest::Complete;
    if (reward.autoEquip) inventory_.Equip(reward.item);
    gold_+=reward.gold;
    Emit(FeedbackKind::Experience,player_,reward.experience);
    RestoreForLevel(previousLevel); health_=MaxHealth();
    message_="Quest completed. Your reward has been delivered.";
  }
}

void Simulation::Update(float seconds,const Command& command) {
  if(gate_.bell.Active())bellStrikes_={};
  visualEventCount_=0;
  visualEventsDropped_=0;
  tradeRequested_=false;
  movementDistance_=0;
  groundMovementDistance_=0;
  landingSpeed_=landingElapsed_=0; damagedThisUpdate_=false;
  jumpedThisUpdate_=dashedThisUpdate_=false;
  for (auto& enemy : CombatantsMutable()) { enemy.movementDistance=0; enemy.damagedThisUpdate=false; }
  trainer_.movementDistance=0; trainer_.damagedThisUpdate=false;
  for(auto& dummy:dummies_) dummy.damagedThisUpdate=false;
  if (!std::isfinite(seconds) || seconds<=0) return;
  const float dt=std::min(seconds,.05f);
  if(watch_.hunt.fallRemaining>0)watch_.hunt.fallRemaining=std::max(0.f,watch_.hunt.fallRemaining-dt);
  lootReport_.remaining=std::max(0.f,lootReport_.remaining-dt);
  if(health_<=0)lootReport_={};
  replayReportTime_=std::max(0.f,replayReportTime_-dt);
  if(command.endReplay && ReplayActive()) {EndReplay(false);return;}
  if(ReplayActive() && health_>0 && !FrontierReady()) replayReport_.seconds+=dt;
  if(command.uiClick) EmitVisual(CombatVisualKind::UiClick,player_,height_,facing_);
  // Replayable display preferences. They never unequip an item, interrupt
  // a cast or change protection, inventory capacity or campaign rewards.
  if(command.toggleVisibility==GearSlot::Head)appearance_.hideHelm=!appearance_.hideHelm;
  if(command.toggleVisibility==GearSlot::Back)appearance_.hideCloak=!appearance_.hideCloak;
  if(command.cancelCast && CastingRecovery())InterruptRecovery(CastFailure::Manual);
  else if(command.cancelCast && PreparingProjectile())BreakProjectile(CastFailure::Manual,0);
  const auto stepOrigin=player_;const float stepHeight=height_;
  const bool advanceAttack=Attacking(),advanceRecovery=CastingRecovery(),reserveWasReady=EmpoweredReady();
  if(gate_.Active() && (command.restart || (command.respawn && gate_.Finished()))) {EnterGateDrill();return;}
  if (command.restart) { const auto name=nickname_;const auto look=appearance_;CreateCharacter(class_,name,look);return; }
  for (auto& feedback : feedback_) feedback.age+=dt;
  feedback_.erase(std::remove_if(feedback_.begin(),feedback_.end(),[](const CombatFeedback& f) { return f.age>=1.5f; }),feedback_.end());
  hurtFlash_=std::max(0.f,hurtFlash_-dt);
  // Cosmetic flashes must finish even while combat is suspended after defeat.
  for (auto& enemy : CombatantsMutable()) enemy.hitFlash=std::max(0.f,enemy.hitFlash-dt);
  trainer_.hitFlash=std::max(0.f,trainer_.hitFlash-dt);
  for(auto& dummy:dummies_) dummy.hitFlash=std::max(0.f,dummy.hitFlash-dt);
  sparringReportTime_=std::max(0.f,sparringReportTime_-dt);
  if(command.watchOrder!=WatchOrder::None && WatchVisible() && !Hunting()) {
    OrderWatch(command.watchOrder);
    UpdateCompanion(0);
    return;
  }
  if(gate_.Finished())return;
  if(gate_.phase==GateDrill::Phase::Approach) {
    AdvanceGateDrill(dt);
    return;
  }
  if (health_<=0) {
    chain_.Clear();discipline_.Clear();rune_.EndEncounter();retreatThreat_=0;
    CloseQuestDialogue(); jumpBuffer_=0;
    if (command.respawn) Respawn(command.returnToCamp && CampReturnSafe());
    else message_="You have fallen. Enter returns to Dawnwatch with progress retained. R resets all.";
    return;
  }
  chain_.Advance(dt);
  discipline_.Advance(dt);
  for (auto& cooldown : cooldowns_) cooldown=std::max(0.f,cooldown-dt);
  potionCooldown_=std::max(0.f,potionCooldown_-dt);
  evasion_=std::max(0.f,evasion_-dt);
  // A build command has one meaning, even for malformed/replayed input.
  if(!gate_.pair.Active()) {
    if (command.build.action!=BuildAction::None) ChangeBuild(command.build);
    else if (command.resetTalents) ResetTalents();
    else if (command.learnTalent!=-1) LearnTalent(command.learnTalent);
  }
  if (!Attacking()) attackFlash_=std::max(0.f,attackFlash_-dt);
  const bool steering=command.steerFacing && std::isfinite(command.facingYaw) && !command.haltMovement;
  // Camera steering owns the body heading, including at rest and while strafing.
  // Accepted attacks and active dashes keep their committed heading.
  if (steering && !guardFoe_ && attackFlash_==0 && !Dashing()) facing_=std::remainder(command.facingYaw,6.2831853f);
  const float length=Length(command.movement);
  // A strafe chord inside the nock window chooses the exit side. It must
  // not first move the feet and cancel the stationary shot it was paired with.
  if(class_==ClassId::Scout && queuedAttack_==2 && command.dodgeSide!=0)
    queuedSide_=std::clamp(command.dodgeSide,-1,1);
  const bool brace=class_==ClassId::Scout && PreparingProjectile() && SteadyAttack(attackAbility_) &&
    (queuedAttack_==2 || (command.ability==2 && command.queueAttack && CanBufferAttack(2)));
  const bool moving=!brace && std::isfinite(command.movement.x) && std::isfinite(command.movement.z) &&
    std::isfinite(length) && length>.001f;
  if(CastingRecovery() && (moving || command.jump || command.haltMovement || !Grounded())) {
    InterruptRecovery(CastFailure::Movement);
  }
  if(HeavyAttack() && SteadyAttack(attackAbility_) && attackAge_<combat::StrokeStart(true) &&
      (moving || command.jump || !Grounded())) {
    if(PreparingProjectile())BreakProjectile(CastFailure::Movement,0);
    else {
      if(!PhysicalLauncher(WeaponFor(class_).form)) EmitVisual(CombatVisualKind::CastCancelled,player_,height_,facing_);
      CancelAttack();message_="Preparation interrupted by movement.";
    }
  }
  const float pace=moving && steering?motion::DirectionalPace(
    (command.movement.x*std::sin(facing_)+command.movement.z*std::cos(facing_))/length):1.f;
  const bool changingGear=command.equipWeapon || command.inventory.action==InventoryAction::Equip || command.inventory.action==InventoryAction::Unequip;
  if (Channeling() && (moving || command.jump || command.ability>=0 || command.usePotion || changingGear)) {
    channelRemaining_=0; message_="Stabilization interrupted. Press E at the anchor to try again.";
  }
  // Apply takeoff before horizontal integration, and switch traction at the
  // actual landing instant rather than at the following frame boundary.
  if (command.haltMovement) StopMovement(true);
  else if (command.jump && !Dashing()) jumpBuffer_=.12f;
  const auto launch=[&]() {
    jumpBuffer_=0;
    velocityY_=motion::jumpSpeed; jumpedThisUpdate_=true;
    airSpeedLimit_=(command.sprint?7.f:4.f)*pace;
    // A slow directional takeoff has a leg-driven launch impulse. Running
    // jumps preserve existing momentum, including momentum against new input.
    // Taper the push continuously with speed rather than using a rest threshold.
    if (moving) {
      const float push=airSpeedLimit_*.6f*std::min(1.f,length);
      const float speed=Length(movementVelocity_);
      if (speed<push && movementVelocity_.x*command.movement.x+movementVelocity_.z*command.movement.z>=0) {
        movementVelocity_.x+=command.movement.x/length*(push-speed);
        movementVelocity_.z+=command.movement.z/length*(push-speed);
      }
    }
  };
  if (jumpBuffer_>0 && Grounded()) launch();
  const bool inFlight=!Grounded();
  const auto integrateHorizontal=[&](float interval,bool airborne) {
    if (interval<=0) return;
    const auto intervalStart=player_;
    const int steps=std::max(1,int(std::ceil(interval*120.f)));
    const float step=interval/steps;
    for(int slice=0;slice<steps;++slice) {
    Vec2 target{};
    if (moving) {
      const Vec2 ahead{player_.x+command.movement.x/length*.5f,player_.z+command.movement.z/length*.5f};
      const float grade=airborne?0:(map_.Height(ahead)-map_.Height(player_))*2;
      const auto& quay=watch_.quay;
      const bool wading=quay.Crossing() && !quay.beacon && DrownedQuay::InBasin(player_);
      const float walk=wading?(command.sprint?4.9f:3.6f)*(1.f-.54f*quay.Flood()):watch_.after.cargo.pulling?2.9f:watch_.after.Hauling()?2.45f:watch_.after.water?3.5f:command.sprint?7.f:4.f;
      const float speed=(airborne?airSpeedLimit_:walk*pace)*std::min(1.f,length)/std::sqrt(1+grade*grade);
      target={command.movement.x/length*speed,command.movement.z/length*speed};
    } else if (airborne) target=movementVelocity_; // Keep takeoff momentum without input.
    // Extra planted traction opposes an existing stride during a reversal,
    // tapering away as momentum changes direction. Air control stays limited.
    const float opposition=std::clamp(-(movementVelocity_.x*target.x+movementVelocity_.z*target.z)/
      std::max(.01f,target.x*target.x+target.z*target.z),0.f,1.f);
    const float response=airborne?3.f:map_.GroundTraction(player_)*
      (moving?motion::groundAcceleration+8.f*opposition:motion::groundBraking);
    const Vec2 travel{motion::IntegrateVelocity(movementVelocity_.x,target.x,response,step),
      motion::IntegrateVelocity(movementVelocity_.z,target.z,response,step)};
    const auto before=player_;
    Move(player_,travel,.4f);
    if(!airborne && WatchVisible() && watch_.lanterns.Active())
      player_=watch_.lanterns.Approach(before,player_);
    const auto actual=Difference(player_,before);
    // Ordinary locomotion follows actual travel. RMB keeps the camera heading
    // while strafing or backing up; accepted combat below can commit a new heading.
    movementDistance_+=Length(actual);
    if (!airborne) groundMovementDistance_+=Length(actual);
    // Remove velocity into the contact, preserving motion along the wall.
    const Vec2 blocked{travel.x-actual.x,travel.z-actual.z};
    const float blockedLength=Length(blocked);
    if (blockedLength>.00001f) {
      const Vec2 normal{blocked.x/blockedLength,blocked.z/blockedLength};
      const float into=std::max(0.f,movementVelocity_.x*normal.x+movementVelocity_.z*normal.z);
      movementVelocity_.x-=normal.x*into; movementVelocity_.z-=normal.z*into;
    }
    if (!airborne && !moving && Length(movementVelocity_)<.01f) movementVelocity_={};
    }
    const auto netTravel=Difference(player_,intervalStart);
    if (!steering && !guardFoe_ && !Attacking() && Length(netTravel)>.00001f) facing_=std::atan2(netTravel.x,netTravel.z);
  };
  // Selection is resolved before availability and activation, including Tab+3.
  if (command.nextTarget) SelectTarget();
  if(command.selectActor) {
    const auto selectable=[&](Vec2 p) {return Length(Difference(p,player_))<=22 && HasLineOfSight(player_,p);};
    for(int i=0;i<friendlyCount;++i) if(command.selectActor==friendlyBase+i && selectable(FriendlyPosition(i))) {
      if(!ProjectileInFlight())CancelAttack();
      queuedAttack_=-1; queueRemaining_=0; target_=-1; friendlyTarget_=i; message_=std::string(FriendlyName(i))+" / Friendly";
    }
    for(int i=0;i<int(Combatants().size());++i) if(CombatantsMutable()[i].id==command.selectActor && CombatantsMutable()[i].health>0 && selectable(CombatantsMutable()[i].position)) {
      target_=i; friendlyTarget_=-1;
    }
    for(int i=0;i<3;++i) if(dummies_[i].id==command.selectActor && !(i==0 && sparring_) && selectable(dummies_[i].position)) {
      target_=int(Combatants().size())+1+i; friendlyTarget_=-1;
    }
  }
  if(command.selectThreat) {
    // A UI row can expire between rendering and input. Revalidate identity and
    // visibility; never reinterpret its former row number as another enemy.
    for(std::size_t i=0;i<Combatants().size();++i)
      if(CombatantsMutable()[i].id==command.selectThreat && VisibleEnemyCast(CombatantsMutable()[i])) {target_=int(i);friendlyTarget_=-1;}
    if(sparring_ && trainer_.id==command.selectThreat && VisibleEnemyCast(trainer_)) {target_=int(Combatants().size());friendlyTarget_=-1;}
  }
  if(guardTransfer_ && GuardWindow()>0 && (command.nextTarget || command.selectActor || command.selectThreat)) {
    const auto* other=TargetActor();
    guardFoe_=other && other->id!=attackTarget_ && VisibleEnemyCast(*other) &&
      Length(Difference(other->position,player_))<=6.f?other->id:0;
  }
  const bool dashMotion=Dashing() || (command.ability==2 && (!Attacking() || CanEvadeAfterRelease()) && cooldowns_[2]==0 &&
    !command.haltMovement && (RetreatMobility() || CheckDashTarget()==DashCheck::Ready));
  const bool locked=command.haltMovement || dashMotion;
  if(locked)movementVelocity_={};
  if(!inFlight) {
    if(!locked)integrateHorizontal(dt,false);
  } else {
    // All zones, including the village banks and warehouse approaches, share
    // one ballistic trajectory. Height in a save remains relative to support.
    const int steps=std::max(1,int(std::ceil(dt*120)));
    const float step=dt/steps;
    const float launchY=map_.Height(player_)+height_,initialSpeed=velocityY_;
    const auto altitude=[&](float t){return launchY+t*(initialSpeed-.5f*motion::gravity*t);};
    for(int i=0;i<steps;++i) {
      const auto before=player_,velocity=movementVelocity_;
      const float distance=movementDistance_,angle=facing_;
      if(!locked)integrateHorizontal(step,true);
      const float elapsed=(i+1)*step,clearance=altitude(elapsed)-map_.Height(player_);
      if(clearance>0) {
        height_=clearance;velocityY_=initialSpeed-motion::gravity*elapsed;
        continue;
      }

      // Find first contact within this short sweep. The first air slice
      // starts on the floor, so equality at t=0 does not imply a landing.
      const auto after=player_;
      float low=0,high=step;
      for(int n=0;n<15;++n) {
        const float t=(low+high)*.5f,u=t/step;
        const Vec2 p{before.x+(after.x-before.x)*u,before.z+(after.z-before.z)*u};
        if(altitude(i*step+t)>map_.Height(p))low=t;else high=t;
      }
      const float contact=i*step+high;
      landingSpeed_=std::max(0.f,motion::gravity*contact-initialSpeed);
      landingElapsed_=std::max(0.f,dt-contact);
      // Replace the trial segment with just its airborne part. Apply the
      // actual time left in this frame to the rebound or grounded traction.
      player_=before;movementVelocity_=velocity;movementDistance_=distance;facing_=angle;
      if(!locked)integrateHorizontal(high,true);
      height_=velocityY_=0;
      if(jumpBuffer_>0 && contact<=jumpBuffer_) {
        const float base=map_.Height(player_);
        launch();
        if(!locked)integrateHorizontal(landingElapsed_,true);
        height_=std::max(0.f,base-map_.Height(player_)+landingElapsed_*(velocityY_-.5f*motion::gravity*landingElapsed_));
        velocityY_-=motion::gravity*landingElapsed_;
      } else if(!locked)integrateHorizontal(landingElapsed_,false);
      break;
    }
  }
  jumpBuffer_=std::max(0.f,jumpBuffer_-dt);
  // Establish the movement state before ground-only interactions. Otherwise a
  // purchase or training request on the activation frame sees an idle actor.
  if (command.ability==2 && !command.haltMovement && !(command.queueAttack && CanBufferAttack(2))) UseAbility(2,dt,command.dodgeSide);
  if(!gate_.Active()) {
    if(command.collectLoot) CollectNearbyLoot();
    else if(command.interact) Interact();
    else ConfirmQuest(command.questAction);
  }
  const auto previousWeapon=inventory_.Worn(GearSlot::Weapon);
  if (command.equipWeapon && !gate_.pair.Active()) {
    // Cycle owned weapons in quality order. Keep poor salvage off the quick
    // switch so searching a corpse never silently replaces a useful option.
    Item next=Item::None;
    constexpr int width=int(Item::Count),cycle=width*int(Quality::Count);
    int best=cycle+1;
    const int current=int(inventory_.Rated(previousWeapon).quality)*width+int(previousWeapon);
    for(auto stack:inventory_.Bag()) {
      const auto info=inventory_.Rated(stack.item);
      if(info.slot!=GearSlot::Weapon || info.quality==Quality::Poor)continue;
      const int rank=int(info.quality)*width+int(stack.item);
      const int cost=previousWeapon==Item::None?cycle-rank:(rank-current+cycle)%cycle;
      if(cost<best){best=cost;next=stack.item;}
    }
    if (inventory_.Equip(next)) message_=std::string(ItemDefinition(next).name)+" equipped.";
    else message_="No other weapon in your bag. Reclaim sold gear at the quartermaster.";
  }
  if(command.inscription.from!=command.inscription.to)Inscribe(command.inscription);
  if(gate_.pair.Active() && command.inventory.action!=InventoryAction::None)
    message_="Loaned equipment is fixed until you leave.";
  else if(command.inventory.action==InventoryAction::Claim) ClaimTrophy(command.inventory.expected);
  else if(command.inventory.action==InventoryAction::Forge) {
    if(inventory_.Forge(command.inventory,ForgeResources()))
      message_=command.inventory.temper==Temper::None?"Ore returned. Original item restored.":"Equipment tempered.";
    else message_="Cannot temper this item now. Check the forge.";
  }
  else if (command.inventory.action!=InventoryAction::None) {
    if (inventory_.Apply(command.inventory)) message_=command.inventory.action==InventoryAction::Sort?"Bag sorted.":
      command.inventory.action==InventoryAction::Move?"Item moved.":command.inventory.action==InventoryAction::Split?"Stack split. Drag either stack to move it.":"Equipment updated.";
    else message_="That item cannot go there. Equipment and bag are unchanged.";
  }
  if (command.purchase!=-1 && !gate_.pair.Active()) Buy(command.purchase);
  if (command.trade.action!=TradeAction::None && !gate_.pair.Active()) Trade(command.trade);
  // Removing/swapping a launcher during preparation cannot fire a phantom
  // bolt. A projectile already released keeps its committed damage/contact.
  if(PhysicalLauncher(WeaponFor(class_).form) && previousWeapon!=inventory_.Worn(GearSlot::Weapon) &&
      Attacking() && attackAge_<combat::StrokeStart(HeavyAttack())) CancelAttack();
  if (command.usePotion) {
    const bool saved=command.potionSource==-1 && FieldDoses()>0;
    if (!saved && Potions()==0) message_="No healing potions. Loot defeated raiders with E.";
    else if (health_>=MaxHealth()) message_="Health is already full. Potion retained.";
    else if (potionCooldown_>0) message_="Potion is cooling down.";
    else if (saved || inventory_.Consume(Item::Potion,command.potionSource)) {
      if(saved) {
        if(watch_.inquest.doses)--watch_.inquest.doses;
        else --watch_.mill.doses;
      }
      const float healed=std::min(saved?80.f:40.f,MaxHealth()-health_); health_+=healed;
      Emit(FeedbackKind::Heal,player_,static_cast<int>(healed));
      EmitVisual(CombatVisualKind::Potion,player_,height_,facing_);
      if(gate_.pair.Active())++gate_.pair.runs[gate_.pair.side].potions;
      potionCooldown_=3; message_=saved?"Lea's medicine restored health.":"Healing potion restored health.";
    } else message_="That potion stack has moved. Select it again.";
  }
  if(command.ability>=0) {queuedAttack_=-1;queueRemaining_=0;}
  bool buffered=false;
  if(command.queueAttack && !command.haltMovement && CanBufferAttack(command.ability)) {
      queuedAttack_=command.ability;
      queuedSide_=class_==ClassId::Scout && queuedAttack_==2?std::clamp(command.dodgeSide,-1,1):0;
      queuedTarget_=(queuedAttack_==2 || queuedAttack_==3)?0:TargetActor()->id;
      queueRemaining_=BufferWindow(queuedAttack_)+.03f;buffered=true;
      message_=std::string(Spell(command.ability).name)+" queued.";
  }
  if(command.ability!=2 && !command.haltMovement && !buffered) UseAbility(command.ability);
  if(command.invoke && !command.haltMovement && !command.cancelCast)InvokeRune();
  if(Dashing()) {
    const float from=DashPhase(),step=std::min(dt,dashRemaining_);
    dashRemaining_=std::max(0.f,dashRemaining_-dt);
    const float to=1-dashRemaining_/MobilityDuration();
    const auto* target=DashTargetActor();
    bool blocked=false,endedEarly=false;
    if (!RetreatMobility() && (!target || target->health<=0 || target->state==EnemyState::Returning)) {
      dashRemaining_=0; endedEarly=true;
    } else {
      const auto offset=RetreatMobility()?retreatDirection_:Difference(target->position,player_);
      const float range=Length(offset),gap=RetreatMobility()?dashTravelLeft_:std::max(0.f,range-motion::dashStandOff);
      if (!RetreatMobility() && range>.00001f) facing_=std::atan2(offset.x,offset.z);
      // Spend the remaining eased fraction toward the original actor's current
      // position. A nearer target shortens travel; the total budget stays bounded.
      const float fraction=to>=1?1:std::clamp((motion::DashTravel(to)-motion::DashTravel(from))/
        std::max(.000001f,1-motion::DashTravel(from)),0.f,1.f);
      const float distance=std::min(dashTravelLeft_,gap*fraction);
      const Vec2 travel=range>.00001f?Vec2{offset.x/range*distance,offset.z/range*distance}:Vec2{};
      const auto before=player_;
      // Stop at the first contact. Sliding for the remainder of a frame
      // made the landing depend on frame time and disagree with the preview.
      if(class_==ClassId::Scout)player_=map_.MoveUntilContact(player_,travel,.4f);
      else Move(player_,travel,.4f);
      const auto actual=Difference(player_,before);
      blocked=Length(Difference(actual,travel))>.0001f;
      dashTravelLeft_=std::max(0.f,dashTravelLeft_-Length(actual));
      if (blocked || (gap>.01f && dashTravelLeft_<=.00001f)) {
        endedEarly=dashRemaining_>0; dashRemaining_=0;
      }
    }
    if (!Dashing()) {
      const Vec2 away=Difference(retreatOrigin_,retreatThreatPosition_),travel=Difference(player_,retreatOrigin_);
      const float length=Length(away);
      if(class_==ClassId::Scout && retreatThreat_ && target && target->health>0 && target->state!=EnemyState::Returning &&
          length>.001f && (travel.x*away.x+travel.z*away.z)/length>=1.5f) {
        const float elapsed=endedEarly?0:dt-step;
        // Convert only a completed retreat into a new draw. Do not
        // truncate a slow arrow that has yet to reach its contact clock.
        if(projectileReleased_ && !ProjectileInFlight())CancelAttack();
        discipline_.Prime(5,elapsed);
        EmitVisual(CombatVisualKind::DisciplineReady,player_,height_+1.f,facing_,0,elapsed);
      }
      else if(class_==ClassId::Scout && (queuedAttack_==0 || queuedAttack_==12)) {
        queuedAttack_=-1;queueRemaining_=0;
      }
      retreatThreat_=0;
      if(!blocked && !endedEarly && HasTalent(Talent::SecondWind)) barrier_=std::max(barrier_,18.f);
      EmitVisual(blocked?CombatVisualKind::DashImpact:CombatVisualKind::DashStop,
        player_,height_,facing_,0,endedEarly?0:dt-step);
      dashTarget_=0; dashTravelLeft_=0;
    }
  }
  if (sparring_) {
    sparringRemaining_=std::max(0.f,sparringRemaining_-dt);
    if (Length(Difference(player_,WorldMap::trainingPost))>7) EndSparring("Left the arena");
    else if (sparringRemaining_==0) EndSparring("Time complete");
  }
  if(!gate_.Active())UpdateBeasts(dt);
  UpdateFrostField(dt);
  combatStep_=dt;
  UpdateCombat(dt,advanceAttack,stepOrigin,stepHeight,advanceRecovery);
  combatStep_=0;
  if(WatchVisible() && watch_.lanterns.Active())AdvanceLanterns(dt,command,stepOrigin);
  AdvanceWatch(dt,command);
  UpdateRitual(dt);
  UpdateCourt(dt,command);
  UpdateSupplies(dt,command);
  if(guardFoe_ && (GuardWindow()==0 || barrier_<=0 || !TargetActor() ||
     TargetActor()->id!=guardFoe_ || !VisibleEnemyCast(*TargetActor())))guardFoe_=0;
  if(queuedAttack_>=0) {
    const auto* target=TargetActor();
    const bool invalid=queuedAttack_==2?!PreparingProjectile():
      queuedAttack_==3?!ShieldEquippedForStroke():
      !target || target->id!=queuedTarget_ || target->health<=0 || target->state==EnemyState::Returning;
    if(command.haltMovement || health_<=0 || invalid)
      queuedAttack_=-1;
    else if(!CastingRecovery() && !Attacking() && !Dashing() && cooldowns_[queuedAttack_]==0) {
      // Readiness can cross in the same frame as the buffer deadline. The
      // accepted action gets its ordinary validation before expiring it.
      const int ability=queuedAttack_;queuedAttack_=-1;queueRemaining_=0;UseAbility(ability);
    } else {
      // Input was accepted after this frame's timer tick. Like a fresh attack,
      // a new queue starts now; charging it dt again shortened the window.
      if(!buffered)queueRemaining_=std::max(0.f,queueRemaining_-dt);
      if(queueRemaining_==0)queuedAttack_=-1;
    }
  }
  if (health_>0) SeparateEnemies(dt);
  if (Channeling()) {
    if (moving || !Grounded() || Dashing() || command.ability>=0 || command.usePotion || changingGear ||
      Length(Difference(player_,WorldMap::astralAnchor))>2.5f || !HasLineOfSight(player_,WorldMap::astralAnchor)) {
      channelRemaining_=0; message_="Stabilization interrupted. Stand still at the anchor.";
    } else {
      // Only a validated stationary channel ends approach inertia. Retain the
      // current frame's measured travel for animation; rejected casts do not stop movement.
      movementVelocity_={};
      channelRemaining_=std::max(0.f,channelRemaining_-dt);
      if (channelRemaining_==0) {
        anchorQuest_=AnchorQuest::Return;
        message_="Astral anchor stabilized. Return to the beacon keeper for your reward.";
      }
    }
  }
  if (questDialogue_!=QuestId::None && !CanTalkToKeeper()) CloseQuestDialogue();
  if(Hunting() && (health_<=0 || !TuskHunt::InField(player_))) {
    if(watch_.rescue.Active())EndRescue(false);
    else EndHunt(false);
  }
  UpdateCare(dt,command);
  UpdateCompanion(dt,command.wolfGuide);
  if(WatchVisible() && watch_.bread.Started())AdvanceBread(dt,command,stepOrigin);
  if(gate_.Active())AdvanceGateDrill(dt);
  if(!reserveWasReady && EmpoweredReady() && health_>0) EmitVisual(CombatVisualKind::ReserveReady,player_,height_,facing_);
}

void Simulation::UpdateCare(float dt,const Command& command) {
  auto& care=care_;
  if(health_<=0 || ReplayActive() || sparring_ || gate_.Active()) {care={};return;}
  care.hunting=care.searching=care.returning=0;care.searchLeft=0;
  for(const auto& actor:Combatants()) {
    if(actor.health<=0)continue;
    if(actor.Searching()) {
      ++care.searching;
      care.searchLeft=std::max(care.searchLeft,Enemy::memorySeconds-actor.lostSightTime);
    } else if(actor.state==EnemyState::Pursuing)++care.hunting;
    else if(actor.state==EnemyState::Returning)++care.returning;
  }
  if(care.Threatened() || damagedThisUpdate_ || Attacking() || CastingRecovery() || Dashing())
    care.wait=FieldCare::respite;
  else care.wait=std::max(0.f,care.wait-dt);
  const bool interrupted=command.cancelCast || command.haltMovement || command.jump ||
    command.interact || command.usePotion || command.ability>=0 || Length(command.movement)>.001f ||
    !Grounded() || Channeling() || watch_.lanterns.Busy() || watch_.bread.Busy() || watch_.camp.Busy() || watch_.work>0 || watch_.north.raising>0 || watch_.convoy.work>0 || supplySite_>=0 || courtChannelSite_>=0 || questDialogue_!=QuestId::None;
  if(interrupted || care.wait>0 || health_>=MaxHealth()) {
    if(command.firstAid && !interrupted)message_=care.wait>0?"Break pursuit before dressing wounds.":"Already at full health.";
    care.Stop();
    return;
  }
  if(command.firstAid) {
    if(care.active){care.Stop();return;}
    care.active=true;
    EmitVisual(CombatVisualKind::WrapStart,player_,height_,facing_);
    message_="Dressing wounds. Move or press X to stop.";
  }
  if(!care.active)return;
  care.elapsed+=dt;
  const float due=FieldCare::interval*(care.ticks+1);
  if(care.elapsed+.00001f<due)return;
  ++care.ticks;
  const float restored=std::min(MaxHealth()-health_,std::ceil(MaxHealth()/FieldCare::wraps));
  health_+=restored;
  Emit(FeedbackKind::Heal,player_,int(restored));
  const auto slot=visualEventCount_;
  EmitVisual(CombatVisualKind::WrapTick,player_,height_,facing_,0,std::max(0.f,care.elapsed-due));
  if(slot<visualEventCount_)visualEvents_[slot].restored=restored;
  if(care.ticks==FieldCare::wraps || health_>=MaxHealth()){
    care.Stop();
    message_="Wounds dressed.";
  }
}

void Simulation::SeparateEnemies(float dt) {
  for (std::size_t i=0;i<Combatants().size();++i) for (std::size_t j=i+1;j<Combatants().size();++j) {
    auto& a=CombatantsMutable()[i]; auto& b=CombatantsMutable()[j];
    if (a.health<=0 || b.health<=0) continue;
    // Keep the patrol on its saved route even when a roaming beast brushes it.
    const auto movable=[this](const Enemy& e) {
      if(e.id==TuskHunt::id || e.id==WolfRescue::hunter)return false;
      return !VillageDefence::Ram(e.id) && e.windup<=0 && e.rooted<=0 && e.stunned<=0 &&
             (!NorthRoad::Member(e.id) || watch_.north.Fight()) &&
             (!NightCrossing::Member(e.id) || (watch_.night.alarm&(1u<<(e.id-NightCrossing::first)))) &&
             !(watch_.convoy.Defending() && e.id==watch_.convoy.Shooter() && e.state==EnemyState::Idle);
    };
    const bool moveA=movable(a),moveB=movable(b);
    if(!moveA && !moveB) continue;
    auto delta=Difference(a.position,b.position);
    const float distance=Length(delta);
    if (distance>=.9f) continue;
    if (distance<.0001f) delta={1,0};
    else { delta.x/=distance; delta.z/=distance; }
    const float correction=std::min((.9f-distance)/(moveA && moveB?2.f:1.f),1.5f*dt);
    const auto beforeA=a.position,beforeB=b.position;
    if(moveA) Move(a.position,{delta.x*correction,delta.z*correction},.45f);
    if(moveB) Move(b.position,{-delta.x*correction,-delta.z*correction},.45f);
    a.movementDistance+=Length(Difference(a.position,beforeA));
    b.movementDistance+=Length(Difference(b.position,beforeB));
  }
}

void Simulation::UpdateEnemy(Enemy& enemy,float dt,float frameTail) {
  if(enemy.id==TuskHunt::id || enemy.id==WolfRescue::hunter)return;
  // Split at effect expiry: a snare or stun gets exactly its advertised time
  // at every refresh rate, including the remainder after player contact.
  if((gate_.Active() || ReplayActive()) && enemy.Beast())return;
  if(enemy.id==FeverWard::miron && watch_.fever.Tether())return;
  if(enemy.health<=0) {enemy.snared=enemy.rooted=enemy.stunned=enemy.exposed=enemy.assistance=0;return;}
  while(dt>0) {
    if(enemy.state==EnemyState::Returning) enemy.snared=enemy.rooted=enemy.stunned=enemy.exposed=0;
    float step=dt;
    for(float timer:{enemy.snared,enemy.rooted,enemy.stunned,enemy.exposed})
      if(timer>0) step=std::min(step,timer);
    const float tail=std::max(0.f,dt-step);
    AdvanceEnemy(enemy,step,frameTail+tail);
    for(float* timer:{&enemy.snared,&enemy.rooted,&enemy.stunned,&enemy.exposed}) *timer=std::max(0.f,*timer-step);
    dt=tail;
  }
}
bool Simulation::ClearEnemyStep(const Enemy& enemy,Vec2 delta) const {
  constexpr float spacing=.9f;
  if(delta.x*delta.x+delta.z*delta.z<1.e-16f)return true;
  const float lengthSquared=delta.x*delta.x+delta.z*delta.z;
  const auto blocked=[&](const Enemy& other) {
    if(other.id==enemy.id || other.health<=0) return false;
    const auto relative=Difference(other.position,enemy.position);
    const float initial=relative.x*relative.x+relative.z*relative.z;
    const float t=std::clamp((relative.x*delta.x+relative.z*delta.z)/lengthSquared,0.f,1.f);
    const float x=relative.x-delta.x*t,z=relative.z-delta.z*t;
    // Legacy overlapping placements can separate naturally, but cannot
    // squeeze farther together. Swept tests also reject crossing an actor.
    return x*x+z*z+1e-7f<std::min(spacing*spacing,initial);
  };
  for(const auto& other:Combatants()) if(blocked(other)) return false;
  return !sparring_ || !blocked(trainer_);
}
float Simulation::SweepFraction(const Enemy& enemy,Vec2 delta) const {
  // Stop at the first obstacle. Never bend a committed rush around a trunk.
  const auto safe=[&](float t) {
    const Vec2 step{delta.x*t,delta.z*t};
    return ClearEnemyStep(enemy,step) && map_.CanTravel(enemy.position,
      {enemy.position.x+step.x,enemy.position.z+step.z},.45f);
  };
  if(safe(1))return 1;
  float low=0,high=1;
  for(int i=0;i<16;++i) {
    const float middle=(low+high)*.5f;
    if(safe(middle))low=middle;else high=middle;
  }
  return low;
}
float Simulation::ChargeBudget(const Enemy& enemy,float seconds) const {
  // Integrate the committed stride of a leap or rush. Root and snare
  // expiry can lie inside that window even when the boar is still gathering.
  const float end=std::min(seconds,enemy.windup);
  const float start=std::max({enemy.rooted,enemy.windup-(enemy.Pouncing()?Enemy::leapSeconds:.4f),0.f});
  if(end<=start)return 0;
  const float slowed=std::clamp(enemy.snared-start,0.f,end-start);
  const float travel=(enemy.Pouncing()?8.f:7.f)*(end-start-.55f*slowed);
  const auto toPlayer=Difference(player_,enemy.position);
  const float sn=std::sin(enemy.facing),cs=std::cos(enemy.facing);
  const float along=toPlayer.x*sn+toPlayer.z*cs;
  const float across=std::abs(toPlayer.x*cs-toPlayer.z*sn);
  return across<.85f?std::min(travel,std::max(0.f,along-1.2f)):travel;
}
float Simulation::LanceLength(const Enemy& e,float heading) const {
  const Vec2 ray{std::sin(heading)*e.Reach(),std::cos(heading)*e.Reach()};
  const auto end=map_.MoveUntilContact(e.position,ray,.05f);
  const float length=std::min(e.Reach(),Length(Difference(end,e.position)));
  if(HasLineOfSight(e.position,end))return length;
  // A ridge may cut the ray before the static obstacle.
  float lo=0,hi=length;
  for(int i=0;i<10;++i) {
    const float mid=(lo+hi)*.5f;
    if(HasLineOfSight(e.position,{e.position.x+ray.x*mid/e.Reach(),e.position.z+ray.z*mid/e.Reach()}))lo=mid;
    else hi=mid;
  }
  return lo;
}
float Simulation::ForecastCharge(const Enemy& enemy) const {
  if(!enemy.Advances() || enemy.windup<=0 || enemy.stunned>0)return 0;
  const float advance=ChargeBudget(enemy,enemy.windup);
  if(advance<=0)return 0;
  return advance*SweepFraction(enemy,{std::sin(enemy.facing)*advance,std::cos(enemy.facing)*advance});
}
bool Simulation::InStrike(const Enemy& enemy,float advance) const {
  if(health_<=0 || height_>=1.5f)return false;
  const float sn=std::sin(enemy.facing),cs=std::cos(enemy.facing);
  const Vec2 apex{enemy.position.x+sn*advance,enemy.position.z+cs*advance};
  const auto delta=Difference(player_,apex);
  const float distance=Length(delta);
  const float dot=distance<.001f?1.f:(delta.x*sn+delta.z*cs)/distance;
  return enemy.Hits(distance,dot) && HasLineOfSight(apex,player_);
}
void Simulation::MoveEnemy(Enemy& enemy,Vec2 displacement,bool steer) {
  const float step=Length(displacement);
  if(step<.000001f) return;
  const auto clear=[&](Vec2 delta){return ClearEnemyStep(enemy,delta);};
  const float heading=std::atan2(displacement.x,displacement.z);
  if(!steer) {
    const float t=SweepFraction(enemy,displacement);
    enemy.position.x+=displacement.x*t;enemy.position.z+=displacement.z*t;return;
  }
  const float probe=std::max(step,.40f);
  if(clear({displacement.x/step*probe,displacement.z/step*probe})) {
    Vec2 candidate=enemy.position;Move(candidate,displacement,.45f);
    const auto actual=Difference(candidate,enemy.position);
    if(Length(actual)<.000001f || clear(actual)) {enemy.position=candidate;return;}
  }
  const float preferred=(enemy.id&1)?1.f:-1.f;
  for(float offset:{0.f,preferred*.35f,-preferred*.35f,preferred*.7f,-preferred*.7f,
                    preferred*1.05f,-preferred*1.05f,preferred*1.5707963f,-preferred*1.5707963f}) {
    const Vec2 direction{std::sin(heading+offset),std::cos(heading+offset)};
    const Vec2 ahead{direction.x*probe,direction.z*probe};
    if(!clear(ahead)) continue;
    const Vec2 destination{enemy.position.x+ahead.x,enemy.position.z+ahead.z};
    if(!map_.CanTravel(enemy.position,destination,.45f)) continue;
    Move(enemy.position,{direction.x*step,direction.z*step},.45f);
    return;
  }
  // A wall may invalidate the look-ahead while the requested short step is
  // still safe. Preserve the existing world slide only when no actor blocks it.
  if(clear(displacement)) {
    Vec2 candidate=enemy.position;Move(candidate,displacement,.45f);
    const auto actual=Difference(candidate,enemy.position);
    if(Length(actual)>.000001f && clear(actual)) enemy.position=candidate;
  }
}

void Simulation::AdvanceSupplyPatrol(Enemy& enemy,float dt) {
  const float previousSpeed=enemy.movementSpeed;
  const bool wasWaiting=enemy.patrolWait>0;
  enemy.movementSpeed=0;
  if(!SuppliesActive() || ReplayActive() || enemy.id<100 || enemy.id>=106 ||
     enemy.Beast() || enemy.Boss() || enemy.rooted>0 || enemy.stunned>0 || enemy.assistance>0) return;
  if(!enemy.patrolReady) {
    enemy.patrolEnd=SupplyPatrolEnd(map_,enemy.home,ExpeditionSite(int(enemy.id-100)/2));
    enemy.patrolReady=true;enemy.patrolWait=1.f+float((enemy.id-100)/2);
  }
  if(Length(Difference(enemy.patrolEnd,enemy.home))<.1f)return;
  if(enemy.patrolWait>0) {
    const float wait=std::min(dt,enemy.patrolWait);enemy.patrolWait-=wait;dt-=wait;
    if(dt<=0)return;
  }
  const Vec2 goal=enemy.patrolReturning?enemy.home:enemy.patrolEnd;
  const auto delta=Difference(goal,enemy.position);const float distance=Length(delta);
  if(distance<.03f) {
    enemy.patrolReturning=!enemy.patrolReturning;
    enemy.patrolWait=enemy.patrolReturning?6.f:2.f;return;
  }
  const float desired=std::atan2(delta.x,delta.z);
  enemy.facing=motion::Turn(enemy.facing,desired,3.f,dt);
  const float alignment=std::max(0.f,std::cos(motion::AngleDelta(enemy.facing,desired)));
  enemy.movementSpeed=wasWaiting?0:previousSpeed;
  const float step=std::min(distance,motion::Travel(enemy.movementSpeed,
    std::min(1.1f,distance*4.f)*alignment*(enemy.snared>0?.45f:1.f),3.f,dt));
  const auto before=enemy.position;
  MoveEnemy(enemy,{delta.x/distance*step,delta.z/distance*step},false);
  const float moved=Length(Difference(enemy.position,before));
  enemy.movementDistance+=moved;if(moved<step*.5f)enemy.movementSpeed=0;
}

void Simulation::AdvanceEnemy(Enemy& enemy,float dt,float frameTail) {
  if((enemy.id==IronBell::regent && (gate_.bell.Cadence() || gate_.bell.Crossfire() || gate_.bell.Protected(enemy.id))) ||
     (enemy.id==IronBell::warden && gate_.bell.Peal() && gate_.bell.Protected(enemy.id))) {
    const auto dir=gate_.bell.axis;
    enemy.facing=std::atan2(dir.x,dir.z);
    return;
  }
  if (enemy.health<=0) { enemy.state=EnemyState::Dead; enemy.windup=enemy.movementSpeed=0; return; }
  if (health_<=0) return;
  enemy.attackCooldown=std::max(0.f,enemy.attackCooldown-dt);
  const float distance=Length(Difference(player_,enemy.position));
  if(VillageDefence::Ram(enemy.id)){AdvanceRam(enemy,dt,frameTail);return;}
  const EnemyState previous=enemy.state;
  // The blade watches the opening. From the trail a player can approach
  // the rope without attracting either guard through the west wall.
  const bool lookout=NightCrossing::Member(enemy.id);
  if(lookout && !(watch_.night.alarm&(1u<<(enemy.id-NightCrossing::first))))return;
  const bool northern=NorthRoad::Member(enemy.id);
  if(northern && !watch_.north.Fight())return;
  // Until hit, the slinger targets the wagon. An ordinary damaging spell
  // switches it to the same pursuit and sight rules as any other caster.
  const bool ambusher=ReliefConvoy::Member(enemy.id);
  if(ambusher && enemy.id==watch_.convoy.Shooter() && enemy.state==EnemyState::Idle)return;
  const bool besieger=VillageDefence::Member(enemy.id) || LastVigil::Member(enemy.id) || DawnTrail::Member(enemy.id) || enemy.id==FeverWard::miron || DrownedQuay::Member(enemy.id) || enemy.id==SaltMill::radek || enemy.id==Tollhouse::orsen || enemy.id==Anchorage::captain || enemy.id==Lighthouse::clerk || enemy.id==SaltCutters::skipper || enemy.id==TideLedger::buyer;
  const bool sentry=besieger || GateWatch::Member(enemy.id) || BrokenSeal::Member(enemy.id) || northern || ambusher || lookout;
  const float awareness=besieger?16.f:BrokenSeal::Member(enemy.id)?11.f:lookout?12.f:ambusher?10.f:northern?(watch_.north.phase==NorthRoad::Phase::Exposed?10.f:5.25f):enemy.Beast()?6.5f:!sentry?9.f:enemy.id==GateWatch::first+1?4.45f:
    watch_.cut && enemy.id==GateWatch::first?4.4f:8.f;
  bool sight=(enemy.state==EnemyState::Pursuing ||
    (enemy.state==EnemyState::Idle && distance<awareness)) && HasLineOfSight(enemy.position,player_);
  const bool perception=!enemy.Boss() && enemy.kind!=EnemyKind::Trainer && enemy.kind!=EnemyKind::Dummy;
  if (enemy.state==EnemyState::Idle && distance<awareness && sight)
    enemy.state=EnemyState::Pursuing;
  if(enemy.state==EnemyState::Idle && !sentry && !ReplayActive() && !CourtProtected(enemy)) {
    bool alerted=false;
    for(const auto& ally:Combatants())if(!GateWatch::Member(ally.id) && !NorthRoad::Member(ally.id) && !ReliefConvoy::Member(ally.id) && !NightCrossing::Member(ally.id) && !BrokenSeal::Member(ally.id) && !VillageDefence::Member(ally.id) && !LastVigil::Member(ally.id) && !DawnTrail::Member(ally.id) && ally.id!=FeverWard::miron && !DrownedQuay::Member(ally.id) && ally.id!=SaltMill::radek && ally.id!=Tollhouse::orsen && ally.id!=Anchorage::captain && ally.id!=Lighthouse::clerk && ally.id!=SaltCutters::skipper && ally.id!=TideLedger::buyer &&
      CanRequestAssistance(ally,enemy,player_) &&
      HasLineOfSight(ally.position,enemy.position)&&HasLineOfSight(enemy.position,player_)) {alerted=true;break;}
    enemy.assistance=alerted?enemy.assistance+dt:0;
    if(alerted)enemy.facing=motion::FollowAngle(enemy.facing,std::atan2(player_.x-enemy.position.x,player_.z-enemy.position.z),5.f,dt);
    if(enemy.assistance>=.65f) {enemy.state=EnemyState::Pursuing;sight=true;enemy.repathTimer=0;enemy.path.clear();enemy.waypoint=0;}
  } else enemy.assistance=0;
  if(enemy.state==EnemyState::Pursuing && perception) {
    if(sight) {
      if(enemy.Searching()){enemy.path.clear();enemy.waypoint=0;enemy.repathTimer=0;}
      const auto stride=Difference(player_,enemy.lastSeenPlayer);
      const float len=Length(stride);
      enemy.seenStride=enemy.hasSeenPlayer && !enemy.Searching() && len>.00001f && len<.6f?
        Vec2{stride.x/len,stride.z/len}:Vec2{};
      enemy.lastSeenPlayer=player_;enemy.hasSeenPlayer=true;enemy.lostSightTime=0;
      enemy.searchFacing=std::atan2(player_.x-enemy.position.x,player_.z-enemy.position.z);
    } else {
      if(!enemy.hasSeenPlayer) {
        enemy.lastSeenPlayer=enemy.position;enemy.searchFacing=enemy.facing;enemy.hasSeenPlayer=true;
        enemy.path.clear();enemy.waypoint=0;enemy.repathTimer=0;
      }
      if(!enemy.Searching()){enemy.path.clear();enemy.waypoint=0;enemy.repathTimer=0;}
      enemy.lostSightTime=std::min(Enemy::memorySeconds,enemy.lostSightTime+dt);
      if(enemy.lostSightTime>=Enemy::memorySeconds && enemy.windup<=0 && enemy.rooted<=0 && enemy.stunned<=0)
        enemy.state=EnemyState::Returning;
    }
  }
  if (enemy.state==EnemyState::Pursuing && (Length(Difference(player_,enemy.home))>(besieger?19.f:enemy.Beast()?20.f:13.f) || health_<=0))
    enemy.state=EnemyState::Returning;
  if (enemy.state==EnemyState::Returning) {enemy.windup=0;enemy.ForgetHunt();}
  if (enemy.state==EnemyState::Returning && Length(Difference(enemy.position,enemy.home))<.015f) {
    enemy.position=enemy.home; enemy.health=enemy.MaxHealth(); enemy.state=EnemyState::Idle; enemy.path.clear();
    enemy.bossAttack=enemy.nextBossAttack=0;
    enemy.patrolReturning=false;enemy.patrolWait=2.f;enemy.attackCooldown=enemy.movementSpeed=0;
  }
  if (enemy.state==EnemyState::Idle) { AdvanceSupplyPatrol(enemy,dt); return; }
  if(enemy.stunned>0 && (enemy.windup<=0 || enemy.Interruptible())) {enemy.windup=enemy.movementSpeed=0;return;}
  // Commit facing and position during a windup. Players can step outside its cone,
  // move away, or interrupt it with heavy strike before the impact is resolved.
  if (enemy.windup>0) {
    enemy.movementSpeed=0;
    if(enemy.Advances() && enemy.rooted<=0) {
      const auto before=enemy.position;
      const float travel=ChargeBudget(enemy,dt);
      const Vec2 direction{std::sin(enemy.facing),std::cos(enemy.facing)};
      MoveEnemy(enemy,{direction.x*travel,direction.z*travel},false);
      const float moved=Length(Difference(before,enemy.position));
      enemy.movementDistance+=moved;
      if(moved>.0001f)enemy.rushing=true;
      if(enemy.rushing && !enemy.braced && travel-moved>.00002f &&
         !map_.CanTravel(before,{before.x+direction.x*travel,before.z+direction.z*travel},.45f)) {
        enemy.braced=true;
        const float tail=std::max(0.f,dt-enemy.windup);
        const float speed=(enemy.Pouncing()?8.f:7.f)*(enemy.snared>0?.45f:1.f);
        const float overshoot=(travel-moved)/speed;
        const Vec2 contact{enemy.position.x+direction.x*.43f,enemy.position.z+direction.z*.43f};
        EmitVisual(CombatVisualKind::BeastCollision,contact,.26f,enemy.facing,enemy.id,
                   frameTail+std::min(dt,tail+overshoot));
      }
    }
    const float afterContact=std::max(0.f,dt-enemy.windup);
    enemy.windup=std::max(0.f,enemy.windup-dt);
    if (enemy.windup==0) {
      const float elapsed=frameTail+afterContact;
      const auto releaseIndex=visualEventCount_;
      if(enemy.kind!=EnemyKind::Wraith)
        EmitVisual(enemy.kind==EnemyKind::Wolf?CombatVisualKind::BeastBite:enemy.kind==EnemyKind::Boar?CombatVisualKind::BeastCharge:CombatVisualKind::EnemySwing,enemy.position,0,enemy.facing,enemy.id,elapsed);
      if(enemy.Boss() || enemy.kind==EnemyKind::Wraith)
        EmitVisual(enemy.Boss()?(enemy.bossAttack==1?CombatVisualKind::EnemyTempest:enemy.bossAttack==2?CombatVisualKind::EnemyExecution:CombatVisualKind::EnemyQuake):CombatVisualKind::EnemyLance,
          enemy.position,0,enemy.facing,enemy.id,elapsed);
      const auto delta=Difference(player_,enemy.position);
      const float contactDistance=Length(delta);
      auto* beastRelease=enemy.Beast() && releaseIndex<visualEventCount_?&visualEvents_[releaseIndex]:nullptr;
      if(beastRelease)beastRelease->beastOutcome=enemy.braced?BeastOutcome::Obstructed:BeastOutcome::Miss;
      if(beastRelease)beastRelease->followUp=enemy.followUp;
      const bool connected=InStrike(enemy,0);
      BellStrike* strike=nullptr;
      if(gate_.bell.Active()) {
        // At most two trial opponents, with one release each per step.
        strike=&bellStrikes_[bellStrikes_[0].id?1:0];
        *strike={enemy.id,enemy.position,player_,enemy.facing,enemy.Reach(),enemy.HalfAngle(),
                 gate_.taken,gate_.absorbed,enemy.Boss() && enemy.bossAttack==0,connected};
      }
      const bool lance=enemy.kind==EnemyKind::Wraith;
      const bool screened=lance && !connected && !HasLineOfSight(enemy.position,player_);
      if(lance && releaseIndex<visualEventCount_) {
        auto& shot=visualEvents_[releaseIndex];
        shot.lanceLength=LanceLength(enemy,enemy.facing);
        shot.intercepted=shot.lanceLength<enemy.Reach()-.01f;
        // A jamb can block the central bolt while an exposed edge of the
        // cone still hits. Snapshot that contact, never the next player pose.
        shot.destinationHeight=0;
        if(connected) {
          shot.destination=player_;
          shot.destinationHeight=.9f+height_;
        }
      }
      if(gate_.Active() && !connected) {
        if(screened)++gate_.cover;
        else ++gate_.dodges;
      }
      if (connected) {
        const bool frost=class_==ClassId::Mage && barrier_>0;
        // Circular and annular attacks can land beside or behind the caster.
        // Damage presentation follows the actual incoming direction, while
        // the committed warning/attack orientation remains unchanged.
        if(beastRelease) {
          beastRelease->destination=player_;
          beastRelease->destinationHeight=height_;
        }
        DamagePlayer(enemy.Damage(),contactDistance>.001f?std::atan2(delta.x,delta.z):enemy.facing,elapsed,enemy.id,beastRelease);
        if(frost) enemy.snared=std::max(enemy.snared,2.f);
      }
      else Emit(FeedbackKind::Miss,player_,0,true);
      if(strike) {
        strike->taken=gate_.taken-strike->taken;
        strike->blocked=gate_.absorbed-strike->blocked;
      }
      enemy.attackCooldown=std::max(0.f,enemy.AttackInterval()*(enemy.Enraged()?.65f:1.f)-afterContact);
      // Breaking sight during a cast buys time to move or start a heal.
      // A retreat in the open still gets the normal follow-up cadence.
      if(screened)enemy.attackCooldown+=.95f;
      if(enemy.Beast())enemy.followUp=!enemy.followUp;
    }
    return;
  }
  if(sight && enemy.Beast() && enemy.state==EnemyState::Pursuing) {
    const auto open=[&](Vec2 p) {
      return ClearEnemyStep(enemy,Difference(p,enemy.position)) && map_.CanTravel(enemy.position,p,.45f) &&
        HasLineOfSight(p,player_);
    };
    const bool wolf=enemy.kind==EnemyKind::Wolf;
    const auto goal=wolf?FlankCharge(enemy,player_,Combatants(),open):BoarRetreat(enemy,player_,open);
    const auto delta=Difference(goal,enemy.position);
    const float room=Length(delta);
    if(room>.001f) {
      const auto toward=Difference(player_,enemy.position);
      const float look=wolf && distance>2.15f?std::atan2(delta.x,delta.z):std::atan2(toward.x,toward.z);
      enemy.facing=motion::Turn(enemy.facing,look,9.f,dt);
      const auto before=enemy.position;
      const float speed=wolf?(enemy.attackCooldown>0?1.75f:3.1f):1.18f;
      const float travel=std::min(room,motion::Travel(enemy.movementSpeed,
        std::min(speed,room*8.f)*(enemy.snared>0?.45f:1.f),12.f,dt));
      MoveEnemy(enemy,{delta.x/room*travel,delta.z/room*travel},false);
      enemy.movementDistance+=Length(Difference(before,enemy.position));
      enemy.path.clear();enemy.waypoint=0;enemy.repathTimer=0;
      return;
    }
  }
  if(sight && !CourtProtected(enemy)) {
    const auto flank=ScreenLance(enemy,player_,Combatants(),[&](Vec2 point,bool caster) {
      if(caster)return HasLineOfSight(enemy.position,point) && HasLineOfSight(point,player_);
      return map_.CanTravel(enemy.position,point,.45f) && HasLineOfSight(point,player_) &&
        ClearEnemyStep(enemy,Difference(point,enemy.position));
    });
    const bool screening=Length(Difference(flank,enemy.position))>.08f;
    const auto goal=screening?flank:MeleeRecoveryGoal(enemy,player_,Combatants(),[&](Vec2 p) {
      return map_.CanTravel(enemy.position,p,.45f) && HasLineOfSight(p,player_);
    });
    const auto delta=Difference(goal,enemy.position);
    const float room=Length(delta);
    if(room>.001f) {
      // Keep the torso on the threat while the existing directional locomotion
      // performs the side step. The last 250 ms of recovery settles for a cast.
      enemy.facing=motion::Turn(enemy.facing,std::atan2(player_.x-enemy.position.x,player_.z-enemy.position.z),10.f,dt);
      const float travel=std::min(room,motion::Travel(enemy.movementSpeed,
        std::min(screening?2.85f:1.35f,room*6.f)*(enemy.snared>0?.45f:1.f),screening?13.f:8.f,dt));
      const auto before=enemy.position;
      // Do not let general chase steering replace a chosen flank with an
      // inward detour through the player when another actor blocks this arc.
      MoveEnemy(enemy,{delta.x/room*travel,delta.z/room*travel},false);
      enemy.movementDistance+=Length(Difference(enemy.position,before));
      enemy.path.clear();enemy.waypoint=0;enemy.repathTimer=0;
      return;
    }
  }
  if(enemy.kind==EnemyKind::Wolf && enemy.state==EnemyState::Pursuing && enemy.attackCooldown>0 &&
    distance<3.2f && enemy.rooted<=0 && HasLineOfSight(enemy.position,player_)) {
    const float toward=std::atan2(player_.x-enemy.position.x,player_.z-enemy.position.z);
    enemy.facing=motion::Turn(enemy.facing,toward,8.f,dt);
    const float side=enemy.id&1?1.f:-1.f;
    const float angle=toward+side*1.8f;const auto before=enemy.position;
    const float travel=motion::Travel(enemy.movementSpeed,1.15f*(enemy.snared>0?.45f:1.f),8.f,dt);
    MoveEnemy(enemy,{std::sin(angle)*travel,std::cos(angle)*travel});
    enemy.movementDistance+=Length(Difference(before,enemy.position));return;
  }
  // Ranged recovery is an opportunity to regain space, not another attack.
  // Keep facing the player so the shared directional rig can back/side-step.
  // Once recovery expires the caster must commit, even when cornered.
  if(enemy.kind==EnemyKind::Wraith && enemy.state==EnemyState::Pursuing &&
    enemy.attackCooldown>0 && distance<4.5f && HasLineOfSight(enemy.position,player_)) {
    const float away=distance>.001f?std::atan2(enemy.position.x-player_.x,enemy.position.z-player_.z):enemy.facing+motion::tau*.5f;
    enemy.facing=motion::Turn(enemy.facing,away+motion::tau*.5f,10.f,dt);
    const float side=(enemy.id&1)?1.f:-1.f;
    Vec2 retreat=enemy.position;bool clear=false;
    for(float offset:{0.f,side*.6f,-side*.6f,side*1.1f,-side*1.1f}) {
      const float reach=std::min(.65f,4.5f-distance);
      const Vec2 candidate{enemy.position.x+std::sin(away+offset)*reach,
        enemy.position.z+std::cos(away+offset)*reach};
      if(Length(Difference(candidate,enemy.home))<=12.f && map_.CanTravel(enemy.position,candidate,.45f) &&
        HasLineOfSight(candidate,player_)) {retreat=candidate;clear=true;break;}
    }
    const float room=Length(Difference(retreat,enemy.position));
    if(enemy.rooted>0) enemy.movementSpeed=0;
    const float travel=motion::Travel(enemy.movementSpeed,clear && enemy.rooted<=0?
      std::min(1.55f,(4.5f-distance)*8.f)*(enemy.snared>0?.45f:1.f):0.f,12.f,dt);
    if(clear && room>.00001f && travel>0) {
      const auto before=enemy.position;const auto delta=Difference(retreat,before);
      const float step=std::min(travel,room);
      MoveEnemy(enemy,{delta.x/room*step,delta.z/room*step});
      enemy.movementDistance+=Length(Difference(enemy.position,before));
    }
    enemy.path.clear();enemy.waypoint=0;enemy.repathTimer=0;
    return;
  }
  const bool searching=enemy.state==EnemyState::Pursuing && perception && !sight;
  Vec2 goal=enemy.state==EnemyState::Pursuing?(searching?enemy.lastSeenPlayer:player_):enemy.home;
  if (enemy.state==EnemyState::Pursuing && !map_.CanStand(goal,.45f)) {
    // The player has a slightly smaller collision radius. Find a reachable approach
    // position when the player stands too close to a wall for an enemy center.
    float nearest=1000;
    for (int i=0;i<16;++i) {
      const float angle=i*6.2831853f/16;
      const auto centre=searching?enemy.lastSeenPlayer:player_;
      const Vec2 approach{centre.x+std::cos(angle)*1.3f,centre.z+std::sin(angle)*1.3f};
      const float distanceToEnemy=Length(Difference(approach,enemy.position));
      if (distanceToEnemy<nearest && map_.CanStand(approach,.45f) && HasLineOfSight(approach,centre)) {
        nearest=distanceToEnemy; goal=approach;
      }
    }
  }
  // Once a wolf reaches the trail, check the last visible direction of travel.
  // Stop short of solid scenery and never sample the hidden player's heading.
  if(searching && enemy.kind==EnemyKind::Wolf && enemy.lostSightTime>.28f &&
      Length(enemy.seenStride)>.5f) {
    for(float lead:{2.7f,1.8f,.9f}) {
      const Vec2 p{goal.x+enemy.seenStride.x*lead,goal.z+enemy.seenStride.z*lead};
      if(Length(Difference(p,enemy.home))<19.5f && map_.CanTravel(goal,p,.45f)) {goal=p;break;}
    }
  }
  const float remaining=Length(Difference(goal,enemy.position));
  enemy.repathTimer-=dt;
  if (map_.CanTravel(enemy.position,goal,.45f)) {
    // Track a visible moving destination every update; a cached goal produced
    // sideways pursuit and sharp course corrections every 650 ms.
    enemy.path.resize(1); enemy.path[0]=goal;
    enemy.waypoint=0; enemy.repathTimer=.65f;
  } else if (previous!=enemy.state || enemy.repathTimer<=0 ||
             (!enemy.path.empty() && enemy.waypoint>=enemy.path.size())) {
    // An empty route is a failed search. Respect the retry timer instead of
    // re-running A* every tick. Clear sight above still resumes immediately.
    // Stop just short of the player's center; navigation uses static world clearance.
    enemy.path=map_.FindPath(enemy.position,goal,.45f);
    enemy.waypoint=0; enemy.repathTimer=.65f;
  }
  const bool pursuing=enemy.state==EnemyState::Pursuing;
  const bool clearSight=pursuing && sight;
  // Consume reached waypoints in the same update instead of idling for a frame.
  while (enemy.waypoint<enemy.path.size() && Length(Difference(enemy.path[enemy.waypoint],enemy.position))<.001f)
    ++enemy.waypoint;
  // Preserve the end of the missed charge before closing to sweep range.
  const bool closeForSweep=enemy.Sweeping() && enemy.attackCooldown<=enemy.AttackInterval()-.8f;
  const float standOff=closeForSweep?2.25f:enemy.kind==EnemyKind::Boar?3.4f:
    enemy.Boss()?3.8f:enemy.kind==EnemyKind::Wraith?5.5f:1.6f;
  // In range of a visible defender, turn a charging or leaping beast onto its
  // line. A route round a crate can point to the opposite side of the
  // player and cross the acceptance angle only between updates.
  const bool aimRush=enemy.Advances() && clearSight && distance<=enemy.CastRange() &&
    enemy.attackCooldown<=0 && height_<1.5f && health_>0;
  const bool navigating=!aimRush && !(clearSight && distance<=standOff) && remaining>.001f && enemy.waypoint<enemy.path.size();
  const auto heading=aimRush?Difference(player_,enemy.position):
    navigating?Difference(enemy.path[enemy.waypoint],enemy.position):Difference(goal,enemy.position);
  const float desiredFacing=searching && !navigating?
    enemy.searchFacing+std::sin(enemy.lostSightTime*2.f)*.65f:std::atan2(heading.x,heading.z);
  enemy.facing=motion::Turn(enemy.facing,desiredFacing,10.f,dt);
  const float alignment=std::max(0.f,std::cos(motion::AngleDelta(enemy.facing,desiredFacing)));
  // Close range alone is not arrival: a trunk/corner can still block the swing.
  const float arrival=clearSight?std::max(0.f,distance-standOff):remaining;
  if(enemy.rooted>0) enemy.movementSpeed=0;
  float budget=motion::Travel(enemy.movementSpeed,navigating && enemy.rooted<=0?
    std::min(enemy.kind==EnemyKind::Wolf?3.1f:enemy.kind==EnemyKind::Boar?2.6f:2.2f,arrival*8.f)*alignment*(enemy.snared>0?.45f:1.f):0.f,16.f,dt);
  budget=aimRush?0.f:std::min(budget,arrival);
  while (budget>.00001f && enemy.waypoint<enemy.path.size()) {
    const auto direction=Difference(enemy.path[enemy.waypoint],enemy.position);
    const float length=Length(direction);
    if (length<.001f) { ++enemy.waypoint; continue; }
    const float step=std::min(length,budget);
    const auto before=enemy.position;
    MoveEnemy(enemy,{direction.x/length*step,direction.z/length*step});
    const float travel=Length(Difference(enemy.position,before));
    enemy.movementDistance+=travel; budget-=step;
    if (travel<step*.5f) { enemy.movementSpeed=0; enemy.repathTimer=0; break; }
    if (Length(Difference(enemy.path[enemy.waypoint],enemy.position))<.001f) ++enemy.waypoint;
  }
  if (enemy.waypoint==enemy.path.size()) enemy.repathTimer=0;
  const float attackFacing=std::atan2(player_.x-enemy.position.x,player_.z-enemy.position.z);
  if (pursuing && Length(Difference(player_,enemy.position))<=enemy.CastRange() && height_<1.5f && health_>0 && enemy.attackCooldown<=0 &&
    std::abs(motion::AngleDelta(enemy.facing,attackFacing))<(aimRush?.001f:.1f) && HasLineOfSight(enemy.position,player_)) {
    if(enemy.Boss()) {enemy.bossAttack=enemy.nextBossAttack;enemy.nextBossAttack=(enemy.nextBossAttack+1)%3;}
    enemy.rushing=enemy.braced=false;
    enemy.windup=enemy.WindupDuration(); enemy.path.clear(); enemy.movementSpeed=0;
    const auto slot=visualEventCount_;
    EmitVisual(enemy.Boss()?CombatVisualKind::BossPrepare:CombatVisualKind::EnemyPrepare,
      enemy.position,0,enemy.facing,enemy.id,frameTail);
    if(slot<visualEventCount_)visualEvents_[slot].followUp=enemy.followUp;
  }
}

std::string Simulation::Save() const {
  if(campaign_)return campaign_->Save();
  if(ReplayActive()) {
    // Save live health, equipment, potions and cooldowns, but the original
    // campaign encounter. Loading deliberately leaves the transient rehearsal.
    Simulation campaign=*this;campaign.RestoreCampaignEncounter();return campaign.Save();
  }
  std::ostringstream out;
  out << std::setprecision(9) << "MEDITERRANEAN " << saveVersion << "\n" << "PROFILE " << int(class_) << ' ' << std::quoted(nickname_) << ' ' << frontierCompleted_ << ' ' << frontierActive_ << ' ' << legacyLoot_ << '\n' << player_.x << ' ' << player_.z << ' '
    << health_ << ' ' << facing_ << ' ' << static_cast<int>(quest_) << ' ' << gold_ << '\n';
  out << Potions() << ' ' << HasRewardWeapon() << ' ' << RewardWeaponEquipped() << ' ' << potionCooldown_ << '\n';
  out << static_cast<int>(anchorQuest_) << '\n';
  for (int i=0;i<4;++i) out << cooldowns_[i] << ' ';
  out << '\n';
  for (const auto& enemy : enemies_)
    out << enemy.id << ' ' << enemy.position.x << ' ' << enemy.position.z << ' ' << enemy.health << ' '
      << enemy.attackCooldown << ' ' << enemy.looted << ' ' << static_cast<int>(enemy.state) << ' '
      << enemy.windup << ' ' << enemy.facing << '\n';
  out<<"SHOP"; for (auto count : purchases_) out<<' '<<count; out<<'\n';
  out<<"BUYBACK";for(int i=0;i<originalItems;++i)out<<' '<<buyback_[i];out<<'\n';
  // Keep the old BUYBACK record readable. Trophy gear is unique, so one bit per sale suffices.
  unsigned sales=0;
  for(int i=0;i<trophyCount;++i)if(BuybackCount(TrophyItem(i)))sales|=1u<<i;
  if(sales)out<<"RELICS "<<sales<<'\n';
  inventory_.Write(out);
  trials_.Write(out);
  if(rune_.kind!=Rune::None)out<<"RUNE "<<int(rune_.kind)<<'\n';
  out<<"BUILD "<<build_<<'\n';
  out<<"LOADOUTS "<<loadouts_[0]<<' '<<loadouts_[1]<<' '<<loadouts_[2]<<'\n';
  out<<"APPEARANCE "<<appearance_.skin<<' '<<appearance_.hair<<' '<<appearance_.dye<<' '<<int(appearance_.sex)<<'\n';
  out<<"IDENTITY "<<appearance_.hairstyle<<' '<<appearance_.iris<<' '<<appearance_.eyeColor<<' '<<appearance_.age<<' '
    <<appearance_.scar<<' '<<appearance_.scarAmount<<' '<<appearance_.scarSite<<' '<<appearance_.scarBrowAmount;
  for(int value:appearance_.face)out<<' '<<value;
  for(int value:appearance_.sculpt)out<<' '<<value;
  for(auto field:Appearance::portraitFields)out<<' '<<(appearance_.*field);
  for(int source:appearance_.pigments)out<<' '<<source;
  out<<' '<<(int(appearance_.hideHelm)+2*int(appearance_.hideCloak))<<'\n';
  out<<"SURVEY "<<surveyMask_<<'\n';
  out<<"TECHNIQUE "<<cooldowns_[5]<<'\n';
  out<<"SIGNATURE "<<cooldowns_[6]<<'\n';
  out<<"OPENING "<<cooldowns_[7]<<'\n';
  out<<"ENCOUNTERS";for(const auto& enemy:enemies_) out<<' '<<enemy.bossAttack<<' '<<enemy.nextBossAttack;out<<'\n';
  out<<"EXPEDITION "<<expeditionMask_<<' '<<cooldowns_[8]<<' '<<cooldowns_[9]<<'\n';
  out<<"SOUTHERN "<<ritualStage_<<' '<<ritualCharge_<<' '<<cooldowns_[10]<<' '<<cooldowns_[11]<<'\n';
  out<<"COURT "<<courtSeals_<<'\n';
  out<<"CHAINS "<<cooldowns_[12]<<' '<<cooldowns_[13]<<' '<<cooldowns_[14]<<'\n';
  out<<SaveWilderness();
  return out.str();
}

bool Simulation::Load(const std::string& data) {
  if (data.size()>16384) return false;
  std::istringstream input(data);
  std::string magic; int version=0, quest=0,potions=2,owned=0,equipped=0;
  Simulation candidate;
  if (!(input >> magic >> version) || magic!="MEDITERRANEAN" || version<1 || version>saveVersion) return false;
  if(version>=11) {
    std::string tag,name;int id=0,completed=0,active=0,looted=0;
    if(!(input>>tag>>id>>std::quoted(name)>>completed>>active>>looted) || tag!="PROFILE" ||
      !candidate.CreateCharacter(ClassId(id),name) || completed<0 || completed>(version>=20?frontierQuestCount:version==19?13:version>=13?10:7) || active<0 || active>1 ||
      (completed==(version>=20?frontierQuestCount:version==19?13:version>=13?10:7) && active) || looted<0 || looted>3 || (completed==0 && !active && looted!=0)) return false;
    candidate.frontierCompleted_=completed;candidate.frontierActive_=active!=0;candidate.legacyLoot_=looted;
    if(completed || active) candidate.PrepareFrontierEnemies(completed+active);
  }
  if (!(input >> candidate.player_.x >> candidate.player_.z >> candidate.health_ >> candidate.facing_ >> quest >> candidate.gold_)) return false;
  candidate.map_.RecoverOldSceneryPosition(candidate.player_,.4f,version);
  auto valid=[](float value,float min,float max) { return std::isfinite(value) && value>=min && value<=max; };
  if (!valid(candidate.player_.x,-WorldMap::halfWidth,WorldMap::halfWidth) || !valid(candidate.player_.z,-WorldMap::halfDepth,WorldMap::northLimit) ||
    !candidate.CanStand(candidate.player_) || !std::isfinite(candidate.health_) || candidate.health_<0 ||
    (version<3 && candidate.health_>100) ||
    !valid(candidate.facing_,-3.142f,3.142f) || quest<0 || quest>3 || candidate.gold_<0 || (version<6 && candidate.gold_>90)) return false;
  // Tethers and light alignment are validated against the restored hero.
  // Read their rewards before validating level-dependent inventory and stats.
  if(version>=22) {
    const auto wilderness=data.find("\nWILDERNESS ");
    if(wilderness==std::string::npos || !candidate.LoadWilderness(data.substr(wilderness+1),version))return false;
  }
  if(WorldMap::Offshore(candidate.player_) && candidate.watch_.light.Offer())return false;
  candidate.quest_=static_cast<Quest>(quest);
  const int issuedDraughts=candidate.watch_.wagon.issued;
  if (version>=2) {
    if (!(input >> potions >> owned >> equipped >> candidate.potionCooldown_) ||
      potions<0 || potions>(version>=5?5+shopOffers[0].stock+issuedDraughts:5) || owned<0 || owned>1 || equipped<0 || equipped>1 ||
      (equipped && !owned) || (version<6 && bool(owned)!=(quest==3)) || !valid(candidate.potionCooldown_,0,3)) return false;
  } else owned=quest==3;
  if (version>=3) {
    int anchor=0;
    if (!(input >> anchor) || anchor<0 || anchor>4 || ((quest==3)!=(anchor>0))) return false;
    candidate.anchorQuest_=static_cast<AnchorQuest>(anchor);
  } else candidate.anchorQuest_=quest==3?AnchorQuest::Available:AnchorQuest::Locked;
  for (int i=0;i<4;++i)
    if (!(input >> candidate.cooldowns_[i]) || !valid(candidate.cooldowns_[i],0,abilityCooldowns[i])) return false;
  int defeated=0, looted=0;
  for (auto& enemy : candidate.enemies_) {
    if (version>=2) {
      EntityId id=0;
      if (!(input >> id) || id!=enemy.id) return false;
    }
    if (!(input >> enemy.position.x >> enemy.position.z >> enemy.health >> enemy.attackCooldown)) return false;
    candidate.map_.RecoverOldSceneryPosition(enemy.position,.45f,version);
    // A disrupted lance can outlast the normal interval, even if the
    // interrupt was lethal. Preserve the original bounds for other actors.
    const float recovery=enemy.kind==EnemyKind::Wraith?lanceDisruption:1.5f;
    if (!valid(enemy.position.x,-WorldMap::halfWidth,WorldMap::halfWidth) || !valid(enemy.position.z,-WorldMap::halfDepth,WorldMap::halfDepth) || !candidate.CanStand(enemy.position,.45f) ||
      !valid(enemy.health,0,version<3?80.f:enemy.MaxHealth()) ||
      !valid(enemy.attackCooldown,0,version<3?1.4f:version>=11?std::max(recovery,enemy.AttackInterval()):enemy.AttackInterval())) return false;
    if (version<3) enemy.health=enemy.health/80.f*enemy.MaxHealth();
    if (enemy.health==0) ++defeated;
    if (version>=2) {
      int claimed=0,state=0;
      if (!(input >> claimed >> state) || claimed<0 || claimed>1 || state<0 || state>3 ||
        (claimed && enemy.health>0) || ((state==3)!=(enemy.health==0))) return false;
      enemy.looted=claimed!=0; looted+=claimed; enemy.state=static_cast<EnemyState>(state);
    } else enemy.state=enemy.health==0?EnemyState::Dead:EnemyState::Idle;
    if (version>=3) {
      if (!(input >> enemy.windup >> enemy.facing) || !valid(enemy.windup,0,enemy.WindupDuration()) ||
        !valid(enemy.facing,-3.142f,3.142f) ||
        (enemy.windup>0 && (enemy.state!=EnemyState::Pursuing || enemy.attackCooldown>0))) return false;
    }
  }
  if (version>=5) {
    std::string tag; if (!(input>>tag) || tag!="SHOP") return false;
    for (int i=0;i<int(shopOffers.size());++i) {
      auto& count=candidate.purchases_[i];
      if (!(input>>count) || count<0 || count>shopOffers[i].stock ||
        (count>0 && shopOffers[i].patrolRequired && quest!=int(Quest::Complete))) return false;
    }
  }
  if (version>=6) {
    std::string tag; if (!(input>>tag) || tag!="BUYBACK") return false;
    const int savedItems=version>=7?originalItems:int(Item::Shoulders);
    for (int i=0;i<savedItems;++i)
      if (!(input>>candidate.buyback_[i]) || candidate.buyback_[i]<0 || candidate.buyback_[i]>(Item(i)==Item::Potion?5+shopOffers[0].stock+issuedDraughts:1)) return false;
    if(version>=29 && (input>>std::ws).peek()=='R') {
      static_assert(trophyCount<31);
      int sales=0;
      if(!(input>>tag>>sales) || tag!="RELICS" || sales<=0 || sales>=(1<<trophyCount))return false;
      for(int i=0;i<trophyCount;++i)candidate.buyback_[originalItems+i]=(sales>>i)&1;
    }
  }
  const bool frontier=candidate.frontierCompleted_>0 || candidate.frontierActive_;
  if(frontier && (candidate.anchorQuest_!=AnchorQuest::Complete || quest!=3 ||
      (!candidate.frontierActive_ && candidate.frontierCompleted_!=12 && candidate.frontierCompleted_!=14 && defeated!=int(candidate.enemies_.size())))) return false;
  if(frontier && std::any_of(candidate.enemies_.begin(),candidate.enemies_.end(),
      [](const Enemy& enemy){return enemy.health<=0 && !enemy.looted;})) return false;
  if(frontier) looted=candidate.legacyLoot_;
  if ((quest==int(Quest::Active) && defeated>0) || (quest>=2 && defeated==0 && !frontier) ||
    candidate.gold_!=candidate.WildernessGold()+(quest==3?25:0)+5*looted+(candidate.HasWardArmor()?50:0)-candidate.GoldSpent()+candidate.BuybackValue() ||
    potions+candidate.BuybackCount(Item::Potion)>2+looted+candidate.purchases_[0]+issuedDraughts ||
    (candidate.anchorQuest_>=AnchorQuest::Return && defeated!=3 && !frontier)) return false;
  if (version>=4) {
    if (!candidate.inventory_.Read(input,version>=7?Inventory::gearCount:version==4?4:6) ||
      !candidate.inventory_.MatchesCampaign(quest==3,candidate.HasWardArmor(),potions,candidate.purchases_[1]!=0,candidate.purchases_[2]!=0,candidate.buyback_) ||
      candidate.HasRewardWeapon()!=(owned!=0) ||
      candidate.RewardWeaponEquipped()!=(equipped!=0)) return false;
  } else candidate.inventory_=Inventory::Migrate(potions,owned!=0,equipped!=0,candidate.HasWardArmor());
  if(version>=29 && !candidate.trials_.Read(input))return false;
  if(version>=29 && (input>>std::ws).peek()=='R') {
    std::string tag;
    int selected=0;
    if(!(input>>tag>>selected) || tag!="RUNE" || selected<1 || selected>int(Rune::Bastion))return false;
    candidate.rune_.kind=Rune(selected);
  }
  if (version>=8) {
    std::string tag; int savedBuild=0;
    if (!(input>>tag>>savedBuild) || tag!="BUILD" || savedBuild<0) return false;
    candidate.build_=unsigned(savedBuild);
    if ((version==8 && (candidate.build_>>6)!=0) || (version<14 && (candidate.build_>>9)!=0)) return false;
  }
  // Health depends on the complete earned build, including legacy empty builds.
  if (!ValidBuild(candidate.build_,candidate.Level()) || candidate.health_>candidate.MaxHealth()) return false;
  if (version>=10) {
    std::string tag;
    if (!(input>>tag) || tag!="LOADOUTS") return false;
    for (auto& mask : candidate.loadouts_)
      if (!(input>>mask) || mask<-1 || (mask>=0 && (!ValidBuild(unsigned(mask),candidate.Level()) || (version<14 && (unsigned(mask)>>9)!=0)))) return false;
  }
  if(version>=12) {
    std::string tag;auto& look=candidate.appearance_;
    if(!(input>>tag>>look.skin>>look.hair>>look.dye) || tag!="APPEARANCE") return false;
    if(version>=25){int sex=-1;if(!(input>>sex) || sex<0 || sex>1)return false;look.sex=Sex(sex);}
    if(version>=26) {
      if(!(input>>tag>>look.hairstyle>>look.iris>>look.eyeColor>>look.age>>look.scar>>look.scarAmount>>look.scarSite>>look.scarBrowAmount) || tag!="IDENTITY")return false;
      for(int& value:look.face)if(!(input>>value))return false;
      if(version>=28) {
        for(int& value:look.sculpt)if(!(input>>value))return false;
        for(auto field:Appearance::portraitFields)if(!(input>>(look.*field)))return false;
        if(version>=29)for(int& source:look.pigments)if(!(input>>source))return false;
      }else if(look.hairstyle>3)return false;
      if(version>=27) {
        int hidden=0;
        if(!(input>>hidden) || hidden<0 || hidden>3)return false;
        look.hideHelm=(hidden&1)!=0;
        look.hideCloak=(hidden&2)!=0;
      }
    }
    if(!look.Valid())return false;
  }
  if(version>=13) {
    std::string tag;
    if(!(input>>tag>>candidate.surveyMask_) || tag!="SURVEY" || candidate.surveyMask_>7 ||
      (candidate.surveyMask_ && !candidate.SurveyActive() && candidate.frontierCompleted_<9) ||
      (candidate.frontierCompleted_>=9 && candidate.surveyMask_!=7) ||
      (candidate.SurveyActive() && defeated!=3)) return false;
  }
  if(version>=15) {
    std::string tag;
    if(!(input>>tag>>candidate.cooldowns_[5]) || tag!="TECHNIQUE" || !valid(candidate.cooldowns_[5],0,spells[5].cooldown)) return false;
  }
  if(version>=16) {
    std::string tag;
    if(!(input>>tag>>candidate.cooldowns_[6]) || tag!="SIGNATURE" || !valid(candidate.cooldowns_[6],0,spells[6].cooldown)) return false;
  }
  if(version>=17) {
    std::string tag;
    if(!(input>>tag>>candidate.cooldowns_[7]) || tag!="OPENING" || !valid(candidate.cooldowns_[7],0,spells[7].cooldown)) return false;
  }
  if(version>=18) {
    std::string tag;if(!(input>>tag) || tag!="ENCOUNTERS") return false;
    for(auto& enemy:candidate.enemies_) {
      if(!(input>>enemy.bossAttack>>enemy.nextBossAttack) || enemy.bossAttack>2 || enemy.nextBossAttack>2 ||
        (!enemy.Boss() && (enemy.bossAttack || enemy.nextBossAttack))) return false;
    }
  } else {
    for(auto& enemy:candidate.enemies_) if(enemy.Boss() && enemy.windup>0) enemy.nextBossAttack=1;
  }
  if(version>=19) {
    std::string tag;
    if(!(input>>tag>>candidate.expeditionMask_>>candidate.cooldowns_[8]>>candidate.cooldowns_[9]) || tag!="EXPEDITION" ||
       candidate.expeditionMask_>7 || (!candidate.ExpeditionActive() && candidate.expeditionMask_!=0) ||
       !valid(candidate.cooldowns_[8],0,spells[8].cooldown) || !valid(candidate.cooldowns_[9],0,spells[9].cooldown)) return false;
  }
  if(version>=20) {
    std::string tag;
    if(!(input>>tag>>candidate.ritualStage_>>candidate.ritualCharge_>>candidate.cooldowns_[10]>>candidate.cooldowns_[11]) || tag!="SOUTHERN" ||
      candidate.ritualStage_<0 || candidate.ritualStage_>4 || !valid(candidate.ritualCharge_,0,3.99999f) ||
      (!candidate.RitualActive() && (candidate.ritualStage_!=0 || candidate.ritualCharge_!=0)) ||
      !valid(candidate.cooldowns_[10],0,spells[10].cooldown) || !valid(candidate.cooldowns_[11],0,spells[11].cooldown)) return false;
    if(candidate.RitualActive()) {
      if((candidate.ritualStage_==0 || candidate.ritualStage_==4) && (defeated!=6 || candidate.ritualCharge_!=0))return false;
      for(int i=0;i<6;++i) if((i<(candidate.ritualStage_-1)*2 || i>=candidate.ritualStage_*2) && candidate.enemies_[i].health>0)return false;
      if(candidate.ritualCharge_>0 && (defeated!=6 || candidate.health_<=0 || Length(Difference(candidate.player_,WorldMap::ritualSite))>5))return false;
    }
  }
  if(version>=21) {
    std::string tag;
    if(!(input>>tag>>candidate.courtSeals_) || tag!="COURT" || candidate.courtSeals_>7 ||
      (!candidate.CourtActive() && candidate.courtSeals_)) return false;
    if(candidate.CourtActive()) {
      // A pre-21 save may have already defeated the captain before his guards.
      // Preserve that victory on future round trips; living captains stay strict.
      if(candidate.enemies_.back().health>0)
        for(int i=0;i<3;++i) if((candidate.courtSeals_&(1u<<i)) && candidate.CourtGuarded(i)) return false;
      if(candidate.enemies_.back().health<=0 && candidate.courtSeals_!=7) return false;
    }
  } else if(candidate.CourtActive()) {
    // Existing court progress remains valid: cleared patrols unlock their seals.
    for(int i=0;i<3;++i) if(!candidate.CourtGuarded(i)) candidate.courtSeals_|=1u<<i;
    if(candidate.enemies_.back().health<=0) candidate.courtSeals_=7;
  }
  if(version>=23) {
    std::string tag;if(!(input>>tag) || tag!="CHAINS") return false;
    for(int i=12;i<15;++i) if(!(input>>candidate.cooldowns_[i]) || !valid(candidate.cooldowns_[i],0,spells[i].cooldown)) return false;
  }
  if(version>=22) {
    std::string wilderness;std::getline(input>>std::ws,wilderness,'\0');
    if(!candidate.LoadWilderness(wilderness,version))return false;
  }
  input >> std::ws;
  if (!input.eof()) return false;
  if(!candidate.ValidTrophies() || (version<29 && candidate.inventory_.TotalInvested()) ||
     !candidate.inventory_.ValidForge(candidate.ForgeResources()) ||
     (candidate.rune_.kind!=Rune::None && candidate.ForgeResources().earned<2))return false;
  if(candidate.Hunting()) {
    if(candidate.watch_.HuntConflict())return false;
    candidate.target_=int(candidate.Combatants().size())-1;
  }
  candidate.UpdateCare(0,{});
  candidate.UpdateCompanion(0);
  candidate.message_=candidate.watch_.inquest.Fighting()?candidate.Watch().inquest.Order():candidate.watch_.cutters.Fighting()?"Boarding resumed. Watch the chain.":"Progress loaded. Camera, jump, and unfinished anchor channel reset.";
  *this=std::move(candidate);
  return true;
}
}
