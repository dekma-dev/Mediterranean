#pragma once
#include "game/Simulation.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace ui {
// Keep combat controls close to their native pixel size on desktop displays.
// Small windows retain the original layout; large windows gain world space.
// The same affine map is used for drawing, picking and collision reservations.
struct HudTransform {
  float scale=1,x=0,y=0;
  static HudTransform At(float width,float height,float anchorX,float anchorY) {
    const float canvas=std::min(width/1280.f,height/720.f);
    const float density=std::isfinite(canvas) && canvas>0?std::clamp(1/canvas,.68f,1.f):1.f;
    return {density,anchorX*(1-density),anchorY*(1-density)};
  }
  float X(float value) const {return x+value*scale;}
  float Y(float value) const {return y+value*scale;}
  template<class T> T Map(T rect) const {return {X(rect.x),Y(rect.y),rect.w*scale,rect.h*scale};}
};
// Action artwork is deliberately larger than the compact minimap/warning HUD.
// Keep a single transform for drawing, picking, tooltips and carried spells.
struct ActionHudLayout {
  HudTransform bars,casts;
  static ActionHudLayout At(float width,float height,int percent=100) {
    const float canvas=std::min(width/1280.f,height/720.f);
    const float desktop=std::isfinite(canvas) && canvas>0?std::min(1.f,2.f/canvas):1.f;
    const float scale=desktop*std::clamp(percent,80,120)/100.f;
    const HudTransform bars{scale,640*(1-scale),710*(1-scale)};
    // Grow down from the cast stack into the dock, never into the unit frames.
    // Bound the cast width separately to clear the target's windup meter;
    // anchor its lower edge to the dock's actual top so the two cannot collide.
    const float castScale=std::min(scale,.8f);
    return {bars,{castScale,640*(1-castScale),bars.Y(592)-2*scale-590*castScale}};
  }
};
struct HudAnchor { float x,y; };
struct CombatHudLayout {
  HudAnchor player,target;
  static constexpr float statusOffset=73,castOffset=109;
};
inline CombatHudLayout CombatHudAnchors(bool panels) {
  return panels?CombatHudLayout{{18,23},{475,23}}:CombatHudLayout{{18,23},{18,178}};
}

struct OpportunityView {
  enum class Phase { None, Guard, Elements, Ready, Casting, GuardQueued };
  Phase phase=Phase::None;
  float remaining=0,duration=1;
  unsigned elements=0;
  int icon=0;
};
inline OpportunityView ReadOpportunity(const rpg::Simulation& s) {
  using P=OpportunityView::Phase;using C=rpg::ClassId;
  if(s.Health()<=0 || !rpg::HasDiscipline(s.Class()))return {};
  if(s.Class()==C::Warrior && s.QueuedAttack()==3 && s.Attacking()) {
    const float until=(combat::Contact(s.HeavyAttack())-s.AttackSeconds())/s.AttackRate();
    return {P::GuardQueued,std::max(0.f,until),.22f,0,3};
  }
  if(s.ConfluenceCast() && s.AttackSeconds()<combat::StrokeStart(s.HeavyAttack())) {
    const float duration=combat::StrokeStart(s.HeavyAttack())/s.AttackRate();
    return {P::Casting,std::max(0.f,duration-s.AttackSeconds()/s.AttackRate()),duration,7,s.AttackAbility()};
  }
  if(s.DisciplineSeconds()>0)return {P::Ready,s.DisciplineSeconds(),s.Class()==C::Mage?8.f:s.Class()==C::Priest?6.f:5.f,
    s.Class()==C::Mage?7u:0u,s.Class()==C::Mage?13:s.Class()==C::Priest?1:0};
  if(s.ElementMask())return {P::Elements,s.ElementSeconds(),6,s.ElementMask(),13};
  if(s.Class()==C::Warrior && s.GuardWindow()>0)return {P::Guard,s.GuardWindow(),.8f,0,3};
  return {};
}

// A cast meter describes preparation, not the entire attack/recovery cycle.
// Use the same accepted clock and release boundary as simulation and effects.
struct PlayerCastView {
  int ability=-1;
  float progress=0,remaining=0;
};
inline PlayerCastView ReadPlayerCast(const rpg::Simulation& state) {
  if(state.Health()<=0) return {};
  if(state.CastingRecovery())
    return {3,state.RecoveryProgress(),state.RecoveryCastDuration()*(1-state.RecoveryProgress())};
  if(!state.Attacking() || state.ClassInfo().range<=3) return {};
  const float release=combat::StrokeStart(state.HeavyAttack());
  if(state.AttackSeconds()>=release) return {};
  return {state.AttackAbility(),std::clamp(state.AttackSeconds()/release,0.f,1.f),
    std::max(0.f,(release-state.AttackSeconds())/state.AttackRate())};
}

// Selection and movement can change while the original projectile flies.
// Keep this display on the original actor through impact or failure.
struct ReleaseMeter {
  enum class Phase { None, Preparing, Flying, Landed, Pinned, Pursuit, Absorbed, Cancelled, Missed };
  Phase phase=Phase::None;
  rpg::EntityId target=0;
  int ability=-1;
  float age=0,fraction=0,seconds=0;
  rpg::CastFailure failure=rpg::CastFailure::None;
  bool Active() const {return phase==Phase::Preparing || phase==Phase::Flying;}
  float Opacity() const {
    return phase==Phase::None?0:Active()?1:std::clamp((.75f-age)/.22f,0.f,1.f);
  }
  void Reset(){*this={};}
  template<class State> const char* TargetName(const State& s) const {
    for(const auto& e:s.Combatants())if(e.id==target)return e.Name();
    if(s.Sparring() && s.SparringOpponent().id==target)return s.SparringOpponent().Name();
    for(const auto& d:s.Dummies())if(d.id==target)return d.Name();
    return "";
  }
  template<class State> void Update(float dt,const State& s) {
    using K=rpg::CombatVisualKind;
    if(!(dt>0 && dt<=.25f) || s.Health()<=0 || (s.Class()!=rpg::ClassId::Mage && s.Class()!=rpg::ClassId::Scout && s.Class()!=rpg::ClassId::Priest)){Reset();return;}
    if(s.CastingRecovery()){Reset();return;}
    if(s.PreparingProjectile() || s.ProjectileInFlight()) {
      target=s.AttackTargetId();ability=s.AttackAbility();age=0;
      const bool casting=s.PreparingProjectile();
      phase=casting?Phase::Preparing:Phase::Flying;
      const float release=combat::StrokeStart(s.HeavyAttack());
      const float start=casting?0:release,end=casting?release:combat::Contact(s.HeavyAttack());
      fraction=std::clamp((s.AttackSeconds()-start)/(end-start),0.f,1.f);
      seconds=std::max(0.f,(end-s.AttackSeconds())/s.AttackRate());
      failure=s.ProjectileAim();
      return;
    }
    age+=dt;
    for(std::size_t n=0;n<s.VisualEventCount();++n) {
      const auto& e=s.VisualEvents()[n];
      if(e.school!=s.Class())continue;
      if(e.kind==K::CastStart && e.ability==3){Reset();continue;}
      if((e.kind==K::Hit || e.kind==K::HeavyHit) && e.primary && e.actor && e.actor==e.target) {
        phase=e.pinned?Phase::Pinned:e.school==rpg::ClassId::Scout && e.discipline?Phase::Pursuit:Phase::Landed;
        target=e.actor;ability=e.ability;
      } else if(e.kind==K::BarrierHit && phase==Phase::Flying && e.actor==target) {
        phase=Phase::Absorbed;
      } else if((e.kind==K::CastCancelled || e.kind==K::SpellMiss) && e.target) {
        phase=e.kind==K::SpellMiss?Phase::Missed:Phase::Cancelled;
        target=e.target;ability=e.ability;
      } else continue;
      age=std::clamp(e.elapsed,0.f,dt);failure=e.castFailure;fraction=1;seconds=0;
    }
    if(Active() || age>=.75f || !rpg::ValidSpell(ability))Reset();
  }
};

// A short receipt after a real release/cancellation, never a fabricated cast.
// Driven by simulation updates so repeated renders cannot advance its lifetime.
struct PrayerReceipt {
  float restored=0,absorbed=0,initial=0,age=2;
  rpg::EntityId attacker=0;
  rpg::CastFailure interrupted=rpg::CastFailure::None;
  bool broken=false;
  void Reset(){*this={};}
  bool Visible()const{return age<1.35f;}
  template<class State> void Update(float dt,const State& s) {
    using K=rpg::CombatVisualKind;
    if(!(dt>0 && dt<=.25f) || s.Health()<=0 || s.Class()!=rpg::ClassId::Priest){Reset();return;}
    age+=dt;
    for(std::size_t n=0;n<s.VisualEventCount();++n){
      const auto& e=s.VisualEvents()[n];
      if(e.actor || e.school!=rpg::ClassId::Priest)continue;
      if(e.kind==K::CastStart && e.ability==3){Reset();continue;}
      if(e.kind==K::Mend || e.kind==K::PrayerWard) {
        Reset();restored=e.restored;initial=e.wardGain;
      } else if(e.kind==K::CastCancelled && e.ability==3){
        Reset();interrupted=e.castFailure;
      } else if(e.kind==K::BarrierHit && e.absorbed>0){
        if(!Visible() || interrupted!=rpg::CastFailure::None)Reset();
        absorbed+=e.absorbed;attacker=e.target;broken|=e.prayerBroken;
      } else continue;
      age=std::clamp(e.elapsed,0.f,dt);
    }
  }
};

struct CastReceipt {
  int ability=-1,pending=-1;
  float age=1;
  bool interrupted=false;
  rpg::ClassId school=rpg::ClassId::Warrior;
  void Reset() { *this={}; }
  float Opacity() const {
    const float duration=interrupted?.48f:.28f;
    return ability<0?0:1-std::clamp(age/duration,0.f,1.f);
  }
  template<class State> void Update(float dt,const State& state) {
    if(!std::isfinite(dt) || dt<=0 || dt>.25f || state.Health()<=0) {Reset();return;}
    if(school!=state.Class())Reset();school=state.Class();age+=dt;
    const auto cast=ReadPlayerCast(state);bool released=false;int action=-1;float elapsed=0;
    for(std::size_t n=0;n<state.VisualEventCount();++n) {
      const auto& e=state.VisualEvents()[n];if(e.actor!=0)continue;
      if((e.kind==rpg::CombatVisualKind::SpellCast && state.ClassInfo().range>3 && rpg::ValidSpell(e.ability)) ||
         ((e.kind==rpg::CombatVisualKind::Mend || e.kind==rpg::CombatVisualKind::PrayerWard) && pending==3)) {
        released=true;action=e.kind==rpg::CombatVisualKind::Mend?3:e.ability;elapsed=std::clamp(e.elapsed,0.f,dt);
      }
    }
    if(cast.ability>=0) {pending=cast.ability;ability=-1;return;}
    if(released) {ability=action;interrupted=false;age=elapsed;}
    else if(pending>=0) {ability=pending;interrupted=true;age=0;}
    // Cancel events after a completed release must not paint a successful shot
    // red when movement merely ends its follow-through.
    pending=-1;if(Opacity()<=0)ability=-1;
  }
};

// Selected enemy feedback is keyed by actor and accepted events. Losing sight
// of a still-running windup is not an interrupt, and a missed attack still
// releases. Rendering cannot invent a success from an empty timer.
struct TargetCastReceipt {
  enum class Result { None, Released, Interrupted, Stopped };
  rpg::EntityId actor=0;
  const char* name="";
  Result result=Result::None;
  float age=1,progress=0;
  bool pending=false;
  void Reset(){*this={};}
  float Opacity() const {
    const float life=result==Result::Interrupted?.85f:result==Result::Stopped?.45f:.35f;
    return result==Result::None?0:1-std::clamp(age/life,0.f,1.f);
  }
  template<class State> void Update(float dt,const State& state) {
    const auto* target=state.TargetActor();
    if(!std::isfinite(dt)||dt<=0||dt>.25f||state.Health()<=0||!target||target->health<=0||target->kind==rpg::EnemyKind::Dummy){Reset();return;}
    if(actor!=target->id){Reset();actor=target->id;}
    age+=dt;
    if(state.VisibleEnemyCast(*target)) {
      name=target->AttackName();pending=true;result=Result::None;
      progress=std::clamp(1-target->windup/target->WindupDuration(),0.f,1.f);return;
    }
    // Off-screen/occluded windups may continue. Do not keep a misleading meter.
    if(target->windup>0){pending=false;result=Result::None;return;}
    Result event=Result::None;float elapsed=0;
    for(std::size_t n=0;n<state.VisualEventCount();++n) {
      const auto& e=state.VisualEvents()[n];if(e.actor!=actor)continue;
      using K=rpg::CombatVisualKind;
      if(e.kind==K::Interrupt){event=Result::Interrupted;elapsed=e.elapsed;break;}
      if(e.kind==K::EnemySwing||e.kind==K::EnemyLance||e.kind==K::EnemyQuake||e.kind==K::EnemyTempest||
         e.kind==K::EnemyExecution||e.kind==K::BeastBite||e.kind==K::BeastCharge){event=Result::Released;elapsed=e.elapsed;}
    }
    if(event!=Result::None){if(!pending)name=target->AttackName();result=event;age=std::clamp(elapsed,0.f,dt);}
    else if(pending){result=Result::Stopped;age=0;}
    pending=false;if(Opacity()<=0)result=Result::None;
  }
};

// Confirmed combat events outlive selection changes. A partial or rear
// absorption without a valid parry cannot light the counter stage.
struct CounterReceipt {
  rpg::EntityId stopped=0,blocked=0,returned=0;
  float age=2;
  void Reset(){*this={};}
  float Opacity()const{
    return stopped?std::clamp((1.55f-age)/.32f,0.f,1.f):0;
  }
  template<class State> void Update(float dt,const State& state) {
    if(state.Class()!=rpg::ClassId::Warrior || state.Health()<=0 ||
       !std::isfinite(dt) || dt<=0 || dt>.25f){Reset();return;}
    age=std::min(age+dt,2.f);
    using K=rpg::CombatVisualKind;
    for(std::size_t n=0;n<state.VisualEventCount();++n) {
      const auto& e=state.VisualEvents()[n];
      if(e.school!=rpg::ClassId::Warrior)continue;
      const float elapsed=std::clamp(e.elapsed,0.f,dt);
      if(e.kind==K::Interrupt && e.actor) {
        stopped=e.actor;blocked=returned=0;age=elapsed;
      } else if(stopped && !blocked && e.kind==K::DisciplineReady && e.target &&
                e.target!=stopped && age-elapsed<=1.55f) {
        blocked=e.target;age=elapsed;
      } else if(blocked && !returned && e.kind==K::Hit && e.primary &&
                e.discipline && e.actor==blocked && age-elapsed<=1.55f) {
        returned=e.actor;age=elapsed;
      }
    }
    if(age>=1.55f)Reset();
  }
};

// Show the attacker's remaining clock against the committed sword contact.
// A deadline is a prediction. Only the event receipt confirms an interrupt.
struct InterruptTiming {
  float marker=-1;
  bool late=false;
};
template<class State,class Actor>
InterruptTiming CompareInterrupt(const State& s,const Actor& foe) {
  if(s.Class()!=rpg::ClassId::Warrior || !s.Attacking() || s.AttackTargetId()!=foe.id ||
     !foe.Interruptible() || foe.windup<=0 ||
     (s.AttackAbility()!=1 && s.AttackAbility()!=9 && s.AttackAbility()!=10))return {};
  const float delay=(combat::Contact(s.HeavyAttack())-s.AttackSeconds())/s.AttackRate();
  if(delay<=0)return {};
  return {1-std::max(0.f,foe.windup-delay)/foe.WindupDuration(),delay>=foe.windup};
}

// Per ability, not per slot: rearranging icons cannot move the wrong receipt.
// Rendering never advances these clocks or spends a spell.
struct AbilityFeedback {
  std::array<float,rpg::spells.size()> previous{},readyAge{},useAge{};
  rpg::ClassId school=rpg::ClassId::Count;
  bool initialized=false;
  AbilityFeedback(){readyAge.fill(1);useAge.fill(1);}
  void Reset(){*this=AbilityFeedback{};}
  float Ready(int ability) const {return ability<0 || ability>=int(readyAge.size())?0:std::max(0.f,1-readyAge[ability]/.55f);}
  float Used(int ability) const {return ability<0 || ability>=int(useAge.size())?0:std::max(0.f,1-useAge[ability]/.24f);}
  template<class State> void Update(float dt,const State& state) {
    if(!std::isfinite(dt) || dt<=0 || dt>.25f || state.Health()<=0){Reset();return;}
    if(school!=state.Class())Reset();school=state.Class();
    for(int i=0;i<int(previous.size());++i){
      readyAge[i]=std::min(1.f,readyAge[i]+dt);useAge[i]=std::min(1.f,useAge[i]+dt);
      const float remaining=i==4?state.PotionCooldown():state.Cooldown(i);
      if(initialized && previous[i]>0 && remaining<=0)readyAge[i]=std::max(0.f,dt-previous[i]);
      // Buffered/instant actions do not necessarily have a preparation bar.
      if(initialized && remaining>previous[i]+.001f){useAge[i]=0;readyAge[i]=1;}
      previous[i]=remaining;
    }
    for(std::size_t n=0;n<state.VisualEventCount();++n){
      const auto& event=state.VisualEvents()[n];if(event.actor!=0)continue;
      using K=rpg::CombatVisualKind;
      const int ability=event.kind==K::CastStart?event.ability:event.kind==K::DashStart?2:event.kind==K::Potion?4:
        event.kind==K::Mend && state.RecoveryCastDuration()<=0?3:-1;
      if(ability>=0 && ability<int(useAge.size())){useAge[ability]=std::clamp(event.elapsed,0.f,dt);readyAge[ability]=1;}
    }
    initialized=true;
  }
};

struct WorldPlate {
  rpg::EntityId id=0;
  float anchorX=0,anchorY=0,width=128,height=30,distance=0;
  int priority=0;
  float x=0,y=0;
  bool visible=false;
};
// Fixed capacity and bounded displacement: selected actors retain their place;
// less important labels never cover a higher-priority label or migrate across
// the screen. Identity breaks ties, independent of simulation roster ordering.
struct WorldPlates {
  static constexpr std::size_t capacity=24;
  std::array<WorldPlate,capacity> rows{};
  static constexpr std::size_t maxReserved=20;
  std::array<WorldPlate,maxReserved> reserved{};
  std::size_t count=0;
  std::size_t reservedCount=0;
  void Reserve(float x,float y,float width,float height) {
    if(reservedCount==reserved.size()) return;
    auto& area=reserved[reservedCount++];area.x=x;area.y=y;area.width=width;area.height=height;
  }
  static bool Before(const WorldPlate& a,const WorldPlate& b) {
    if(a.priority!=b.priority) return a.priority>b.priority;
    if(a.distance!=b.distance) return a.distance<b.distance;
    return a.id<b.id;
  }
  void Add(WorldPlate plate) {
    if(!std::isfinite(plate.anchorX) || !std::isfinite(plate.anchorY) || !std::isfinite(plate.distance)) return;
    std::size_t at=0;
    while(at<count && Before(rows[at],plate)) ++at;
    if(at==capacity) return;
    for(auto i=std::min(count,capacity-1);i>at;--i) rows[i]=rows[i-1];
    rows[at]=plate;count=std::min(count+1,capacity);
  }
  static bool Overlaps(const WorldPlate& a,const WorldPlate& b) {
    return a.x<b.x+b.width+4 && a.x+a.width+4>b.x && a.y<b.y+b.height+4 && a.y+a.height+4>b.y;
  }
  void Arrange() {
    for(std::size_t i=0;i<count;++i) {
      auto& plate=rows[i];plate.visible=false;
      plate.x=std::clamp(plate.anchorX-plate.width*.5f,4.f,1276.f-plate.width);
      const float desired=plate.anchorY-plate.height;
      // Candidate edges move continuously with their actors, avoiding the
      // staircase motion of quantized vertical packing.
      std::array<float,(capacity+maxReserved)*2+1> candidates{};std::size_t choices=1;
      candidates[0]=desired;
      for(std::size_t j=0;j<reservedCount;++j) {
        candidates[choices++]=reserved[j].y-plate.height-4;
        candidates[choices++]=reserved[j].y+reserved[j].height+4;
      }
      for(std::size_t j=0;j<i;++j) if(rows[j].visible) {
        candidates[choices++]=rows[j].y-plate.height-4;
        candidates[choices++]=rows[j].y+rows[j].height+4;
      }
      float best=65,bestY=0;
      for(std::size_t attempt=0;attempt<choices;++attempt) {
        plate.y=std::clamp(candidates[attempt],8.f,578.f-plate.height);
        if(std::abs(plate.y-desired)>64) continue;
        bool blocked=false;
        for(std::size_t j=0;j<reservedCount;++j) if(Overlaps(plate,reserved[j])) {blocked=true;break;}
        for(std::size_t j=0;j<i;++j) if(rows[j].visible && Overlaps(plate,rows[j])) {blocked=true;break;}
        if(!blocked && std::abs(plate.y-desired)<best) {
          plate.visible=true;best=std::abs(plate.y-desired);bestY=plate.y;
        }
      }
      if(plate.visible) plate.y=bestY;
    }
  }
};
}
