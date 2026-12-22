#include "game/Simulation.h"
#include <algorithm>
#include <cmath>
#include <istream>
#include <ostream>

namespace rpg {
namespace {
using V=LastVigil;
using P=V::Phase;
using K=CombatVisualKind;
float Distance(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}

// Seven shots and at most two repairs. Reconstruct the possible histories
// from the original delivery, including the locked lane on the current shot.
// Totals alone cannot tell a fabricated broken east lamp after shot one
// from genuine damage to the west lamp.
bool Reachable(const V& saved,V state) {
  if(state.counters>saved.counters || state.oil<saved.oil || state.repairs<saved.repairs ||
     state.light[0]+state.light[1]==0)return false;
  if(state.shots==saved.shots && state.counters==saved.counters && state.oil==saved.oil &&
     state.repairs==saved.repairs && state.light[0]==saved.light[0] && state.light[1]==saved.light[1] &&
     state.target==saved.target && (saved.phase!=P::Second || state.phase==P::Second))return true;
  if(state.repairs>saved.repairs) {
    for(int i=0;i<2;++i)if(state.light[i]<V::full && i!=state.Lane()) {
      auto fixed=state;fixed.light[i]=V::full;--fixed.repairs;
      if(Reachable(saved,fixed))return true;
    }
  }
  if(state.shots==V::split && state.phase==P::First &&
      (saved.shots>V::split || saved.phase==P::Second)) {
    state.phase=P::Second;state.target=state.Aim();
    return Reachable(saved,state);
  }
  if(state.shots>=saved.shots)return false;
  ++state.shots;
  if(state.counters<saved.counters) {
    auto blocked=state;++blocked.counters;blocked.target=blocked.Aim();
    if(Reachable(saved,blocked))return true;
  }
  if(state.oil)--state.oil;
  else --state.light[state.target];
  state.target=state.Aim();
  return Reachable(saved,state);
}
}

void Simulation::DescribeVigil(GateWatch& w) const {
  auto& v=w.vigil;
  v.atScout=w.raid.nearScout;
  v.atHearth=Distance(player_,V::hearth)<=2.25f && HasLineOfSight(player_,V::hearth);
  for(int i=0;i<2;++i)
    if(Distance(player_,V::post[i])<=V::reach && HasLineOfSight(player_,V::post[i]))v.station=i;
  if(v.Report())v.goal=BrokenSeal::scout;
  else if(v.Fighting()) {
    for(unsigned i=0;i<v.Count();++i)if(watchActors_[i].health>0) {
      v.goal=watchActors_[i].position;
    }
    if(v.Incoming() && !v.armed)v.goal=V::post[v.Lane()];
  }
  v.range=Distance(player_,v.goal);
}

void Simulation::OrderVigil(WatchOrder order) {
  const auto w=Watch();
  auto& v=watch_.vigil;
  if(!w.after.cargo.Done() || !(v.Offer() || v.Ready()) || !CanTakeCoach() ||
     !(w.atVillage || w.vigil.atHearth))return;
  const auto crates=w.after.cargo.Count();
  unsigned kits=0;
  if(order==WatchOrder::SplitStores && crates==2)kits=1;
  else if(order==WatchOrder::RepairKits && crates)kits=crates;
  else if(order!=WatchOrder::LampOil)return;
  v.phase=P::Ready;
  v.kits=v.repairs=kits;v.oil=crates-kits;
  watch_.tracking=true;trackedHunt_=-1;
  message_="Light the brazier outside the south gate. Keep at least one lamp burning.";
  EmitVisual(K::WatchCut,player_,1,0);
}

void Simulation::PlaceNightRaider(unsigned i) {
  const auto& v=watch_.vigil;
  auto& e=watchActors_[i];
  e=Enemy{};
  e.id=v.Id(i);
  e.kind=i?EnemyKind::Wraith:v.phase==P::First?EnemyKind::Reaver:EnemyKind::Captain;
  e.rank=1;
  e.position=e.home=VillageDefence::Origin(i+1);
  e.health=e.MaxHealth();
}

void Simulation::BeginVigilWave(bool second) {
  auto& v=watch_.vigil;
  v.phase=second?P::Second:P::First;
  v.remaining=v.Interval();
  v.target=v.Aim();
  for(unsigned i=0;i<v.Count();++i)PlaceNightRaider(i);
  target_=friendlyTarget_=-1;
  EmitVisual(K::MusterHorn,V::hearth,1.62f,0);
  message_=second?"The Lamplighter is here. Watch the shorter volleys!":"Incoming fire! Use E inside the marked ring when it turns gold.";
}

bool Simulation::VigilInteraction() {
  const auto view=Watch().vigil;
  auto& v=watch_.vigil;
  if(view.Ready() && view.atHearth) {
    if(!CanTakeCoach()){message_="Wait for combat to end before sounding the horn.";return true;}
    BeginVigilWave(false);
    watch_.tracking=true;trackedHunt_=-1;
    return true;
  }
  if(view.Report() && view.atScout) {
    if(!CanTakeCoach()){message_="Return to the scout when the road is safe.";return true;}
    const auto level=Level();
    v.phase=P::Paid;
    gold_+=v.Reward();
    watch_.tracking=false;
    Emit(FeedbackKind::Experience,player_,V::xp);
    EmitVisual(K::WatchPaid,BrokenSeal::scout,1.4f,0);
    RestoreForLevel(level);
    message_="Dawn breaks. The scout paid for each surviving flame and each reflected shell.";
    return true;
  }
  if(!view.InField())return false;
  if(!Grounded() || Dashing() || Attacking() || CastingRecovery() || Channeling())return true;
  if(view.CanCounter()) {
    v.armed=true;
    EmitVisual(K::FocusingGlass,V::post[v.target],1.7f,0);
    message_="Mirror locked. You can move and fight.";
  } else if(view.CanRepair()) {
    v.light[view.station]=V::full;
    --v.repairs;
    v.flash=1;v.pulse=V::Pulse::Repair;v.last=view.station;
    EmitVisual(K::HammerBrace,V::post[v.last],1.1f,0);
    message_="Lamp restored to full strength.";
  } else if(view.station>=0 && view.station==view.Lane() && !view.armed)
    message_="Wait for the gold ring before turning the mirror.";
  return true;
}

// The launch fixes a lane. Repairing a dark neighbour cannot bend a shell
// already in flight. Resolve at the combat substep so a later hit can be stopped.
void Simulation::AdvanceSalvo(float dt,float tail) {
  auto& v=watch_.vigil;
  const float before=v.remaining;
  v.remaining-=dt;
  if(before>V::flight && v.remaining<=V::flight)
    EmitVisual(K::BallistaShot,V::post[v.target],2.f,0,0,tail);
  if(before>V::window && v.remaining<=V::window)
    EmitVisual(K::WatchAlarm,V::post[v.target],2.f,0,0,tail);
  if(v.remaining>1.e-6f)return;
  const int side=v.target;
  const Vec2 at=V::post[side];
  v.flash=1;v.last=side;
  if(v.armed) {
    ++v.counters;v.pulse=V::Pulse::Return;
    EmitVisual(K::ConvoyBlock,at,1.62f,0,0,tail);
    for(unsigned i=0;i<v.Count();++i) {
      auto& e=watchActors_[i];
      if(e.health<=0 || e.state==EnemyState::Returning || !HasLineOfSight(at,e.position))continue;
      e.exposed=std::max(e.exposed,5.f);
      if(e.windup<=0 || e.Interruptible()) {
        if(e.windup>0)EmitVisual(K::Interrupt,e.position,1.35f,0,e.id,tail);
        e.windup=0;e.stunned=std::max(e.stunned,2.4f);
        e.attackCooldown=std::max(e.attackCooldown,.65f);
      }
    }
    message_="Reflected! Raiders in sight are exposed for five seconds.";
  } else if(v.oil) {
    --v.oil;v.pulse=V::Pulse::Shield;
    EmitVisual(K::Quench,at,1.6f,0,0,tail);
    message_="The reserve oil saved the lamp.";
  } else {
    --v.light[side];v.pulse=V::Pulse::Hit;
    EmitVisual(K::GateImpact,at,1.48f,0,0,tail);
    message_=v.light[side]?"Lamp struck. Repair it when the other side is marked.":"A lamp went dark. Guard the last flame!";
  }
  ++v.shots;v.armed=false;
  v.target=v.Aim();
  v.remaining=v.Incoming()?v.Interval():0;
}

void Simulation::AdvanceVigil(float dt) {
  auto& v=watch_.vigil;
  v.flash=std::max(0.f,v.flash-dt*1.36f);
  v.dusk=std::clamp(v.dusk+dt*(v.InField()?.42f:-.22f),0.f,1.f);
  if(!v.InField())return;
  if(health_<=0 || !(v.light[0]+v.light[1]) || Distance(player_,V::hearth)>V::boundary) {
    const auto kits=v.kits;
    const float dusk=v.dusk;
    v={};v.phase=P::Failed;v.dusk=dusk;
    v.kits=v.repairs=kits;v.oil=watch_.after.cargo.Count()-kits;
    target_=friendlyTarget_=-1;
    if(LastVigil::Member(attackTarget_))CancelAttack();
    if(health_>0)message_="The watch fell back. Relight the brazier to retry with fresh stores.";
    return;
  }
  if(v.phase==P::Lull) {
    v.remaining-=dt;
    if(v.remaining<=0)BeginVigilWave(true);
    return;
  }
  if(v.Incoming())return;
  for(unsigned i=0;i<v.Count();++i)if(watchActors_[i].health>0)return;
  target_=friendlyTarget_=-1;
  if(v.phase==P::First) {
    v.phase=P::Lull;v.remaining=V::rest;
    const auto heal=std::min(MaxHealth()-health_,35.f);
    health_+=heal;
    if(heal>0)Emit(FeedbackKind::Heal,player_,int(heal));
    message_="Six seconds to regroup. Repair damaged lamps before the next volley.";
  } else {
    v.phase=P::Report;
    EmitVisual(K::WatchArrival,V::hearth,2,0);
    message_="The lamps held until dawn. Collect your pay at the scout's standard.";
  }
}

void Simulation::SaveVigil(std::ostream& out) const {
  const auto& v=watch_.vigil;
  out<<"VIGIL "<<int(v.phase)<<' '<<v.kits<<' '<<v.repairs<<' '<<v.oil<<' '<<v.shots<<' '
     <<v.counters<<' '<<v.light[0]<<' '<<v.light[1]<<' '<<v.remaining<<' '<<v.target<<' '<<v.armed<<'\n';
}

bool Simulation::LoadVigil(std::istream& in) {
  auto& v=watch_.vigil;
  const unsigned boxes=watch_.after.cargo.Count();
  int phase=0;
  std::string tag;
  if(!(in>>tag>>phase>>v.kits>>v.repairs>>v.oil>>v.shots>>v.counters>>v.light[0]>>v.light[1]
       >>v.remaining>>v.target>>v.armed) || tag!="VIGIL" || phase<1 || phase>int(P::Paid) ||
       v.kits>boxes || v.repairs>v.kits || v.oil>boxes-v.kits ||
       v.shots>V::total || v.counters>v.shots || v.target<0 || v.target>1 ||
       !(v.remaining>=0 && v.remaining<=V::rest))return false;
  v.phase=P(phase);
  for(int n:v.light)if(n<0 || n>V::full)return false;
  if((v.Ready() && v.shots) ||
     (v.phase==P::First && v.shots>V::split) || (v.phase==P::Second && v.shots<V::split) ||
     (v.phase==P::Lull && v.shots!=V::split) || ((v.Paid() || v.Report()) && v.shots!=V::total))return false;
  if(v.InField() && (health_<=0 || Distance(player_,V::hearth)>V::boundary+.001f))return false;
  if(v.Incoming()) {
    if(!v.light[v.target] || v.remaining<=0 || v.remaining>v.Interval() ||
       (v.armed && v.remaining>V::window))return false;
  } else if(v.target || v.armed || (v.phase==P::Lull ? v.remaining<=0 : v.remaining!=0))return false;
  v.dusk=v.InField()?1.f:0.f;
  V initial;
  initial.phase=P::First;initial.repairs=v.kits;initial.oil=boxes-v.kits;
  return Reachable(v,initial);
}
}
