#include "game/Simulation.h"
#include <algorithm>
#include <istream>
#include <ostream>

namespace rpg {
namespace {
using F=FeverWard;
using P=F::Phase;
using K=CombatVisualKind;
}

void Simulation::DescribeFever(GateWatch& view)const {
  auto& f=view.fever;
  const auto close=[&](Vec2 p){return F::Distance(player_,p)<=2.2f && HasLineOfSight(player_,p);};
  f.atDriver=close(DawnTrail::shelter);
  f.atCot=close(F::cot);
  f.atGate=close(F::entrance);
  if(f.Offer() || f.phase==P::Witness)f.goal=DawnTrail::shelter;
  if(f.phase==P::Armed)f.goal=F::entrance;
  if(f.Fighting()) {
    f.source=watchActors_[0].position;
    if(!f.locked)f.aim=player_;
    if(f.Tether()) {
      f.aligned=f.Aligned(f.aim);
      f.inside=F::InRay(player_,f.aim);
      for(int i=0;i<3;++i)if(!f.Broken(i) &&
        (f.suggested<0 || F::Distance(F::Guide(i),player_)<F::Distance(F::Guide(f.suggested),player_)))f.suggested=i;
      f.goal=F::Guide(f.aligned<0?f.suggested:f.aligned);
    } else {
      f.goal=f.source;
      f.inside=F::Distance(player_,f.aim)<=F::blast;
    }
  }
  f.range=F::Distance(player_,f.goal);
}

void Simulation::OrderFever(WatchOrder order) {
  if(!watch_.wagon.Paid() || !CanTakeCoach())return;
  const auto view=Watch();
  auto& f=watch_.fever;
  if(order==WatchOrder::Manifest && f.Offer() && (view.atVillage || view.fever.atDriver)) {
    f.phase=P::Witness;
    message_="Ask the driver by the south gate who signed the manifest. No medicine is required.";
  } else if((order==WatchOrder::Refuge || order==WatchOrder::Thunder) &&
            (f.phase==P::Counsel || f.phase==P::Armed) && view.fever.atCot) {
    f.phase=P::Armed;f.thunder=order==WatchOrder::Thunder;
    message_="Carry the tuning fork east. Ring the western bell to challenge Miron.";
  } else return;
  watch_.tracking=true;trackedHunt_=-1;
  EmitVisual(K::WatchCut,player_,1.08f,0);
}

void Simulation::PlaceBellkeeper() {
  auto& e=watchActors_[0];e=Enemy{};
  e.id=F::miron;e.kind=EnemyKind::Captain;e.rank=3;
  e.position=e.home=F::heart;e.health=e.MaxHealth();
  e.facing=-1.57f;e.state=EnemyState::Pursuing;
}

bool Simulation::FeverInteraction() {
  const auto v=Watch().fever;
  auto& f=watch_.fever;
  if(v.Fighting())return true;
  if(!((f.phase==P::Witness && v.atDriver) || (f.phase==P::Patient && v.atCot) ||
       (f.phase==P::Armed && v.atGate) || (f.Report() && v.atCot)))return false;
  if(!CanTakeCoach()){message_="Finish your action and leave combat first.";return true;}
  if(f.phase==P::Witness) {
    f.phase=P::Patient;
    EmitVisual(K::WatchCut,DawnTrail::shelter,1.1f,0);
    message_="The driver recognised Miron's signature. Find Lea at the field infirmary.";
  } else if(f.phase==P::Patient) {
    f.phase=P::Counsel;
    EmitVisual(K::FocusingGlass,F::cot,1.3f,0);
    message_="Lea gives you her tuning fork. Choose its resonance in F8.";
  } else if(f.phase==P::Armed) {
    f.phase=P::Tether;f.timer=F::cycle;
    PlaceBellkeeper();
    watch_.tracking=true;trackedHunt_=-1;
    target_=friendlyTarget_=-1;
    EmitVisual(K::MusterHorn,F::heart,1.7f,0);
    message_="Stand beyond a bell. Wait for the beam to turn red, then step aside.";
  } else {
    const int before=Level();
    f.phase=P::Paid;watch_.tracking=false;gold_+=f.Reward();
    Emit(FeedbackKind::Experience,player_,F::xp);
    EmitVisual(K::WatchPaid,F::cot,1.55f,0);
    RestoreForLevel(before);
    message_="Lea can breathe again. Inside the bell she found a chart of the drowned quay.";
  }
  return true;
}

// Resolve at the same substep as weapon contacts. The sample passed in is the
// interpolated player position at that boundary, including pre-release movement.
void Simulation::AdvanceSignal(float step,float tail,Vec2 pos) {
  auto& f=watch_.fever;
  auto& e=watchActors_[0];
  f.timer-=step;
  if(!f.locked) {
    if(f.Tether())e.facing=std::atan2(pos.x-F::heart.x,pos.z-F::heart.z);
    if(f.timer<=f.LockTime()+.000001f) {
      f.locked=true;f.timer=f.LockTime();f.aim=pos;
      EmitVisual(K::WatchAlarm,pos,1.2f,0,e.id,tail);
      message_=f.Duel()?"Echo fixed. Lure Miron inside, then leave the circle.":
        f.Aligned(pos)>=0?"Bell aligned! Sidestep now.":"Beam fixed. Escape the red lane.";
    }
    return;
  }
  if(f.timer>.000001f)return;
  f.previous=f.aim;f.flash=1;f.echoFlash=f.Duel();f.shattered=-1;
  const bool hit=f.Duel()?F::Distance(f.aim,pos)<=F::blast:F::InRay(pos,f.aim);
  if(f.Duel()) {
    EmitVisual(K::GateImpact,f.aim,1.5f,0,e.id,tail);
    if(F::Distance(e.position,f.aim)<=F::blast) {
      e.exposed=std::max(e.exposed,4.5f);
      if(!e.windup || e.Interruptible()) {
        e.windup=0;e.stunned=std::max(e.stunned,1.76f);
        EmitVisual(K::Interrupt,e.position,1.45f,0,e.id,tail);
      }
      message_="Miron was caught in the echo. Strike his exposed flank!";
    }
  } else {
    const int i=f.Aligned(f.aim);
    if(i<0) {
      f.misses=std::min(f.misses+1,3u);
      message_="No bell struck. Move past an intact bell before the next lock.";
      EmitVisual(K::GateImpact,f.aim,1.2f,0,e.id,tail);
    } else {
      f.mask|=1u<<i;f.shattered=i;
      EmitVisual(K::ConvoyBlock,F::bell[i],1.42f,0,e.id,tail);
      if(f.thunder) {
        e.health-=F::backlash;
        Emit(FeedbackKind::Damage,e.position,F::backlash);
      } else {
        const float gain=std::min(MaxHealth()-health_,28.f);
        health_+=gain;
        if(gain>0)Emit(FeedbackKind::Heal,player_,int(gain));
      }
      message_=f.thunder?"Thunder struck Miron through the ward.":"The broken bell releases a healing pulse.";
      if(f.mask==7) {
        f.phase=P::Duel;e.stunned=1.6f;e.exposed=4.5f;
        EmitVisual(K::Interrupt,e.position,1.9f,0,e.id,tail);
        message_="Ward shattered! Attack Miron. His echoes can strike both of you.";
      }
    }
  }
  if(hit) {
    // DamagePlayer expects the incoming direction of travel for front guard.
    const auto source=f.echoFlash?f.aim:F::heart;
    const float bearing=F::Distance(source,pos)>.001f?std::atan2(pos.x-source.x,pos.z-source.z):e.facing;
    DamagePlayer(f.echoFlash?29.f:34.f,bearing,tail,F::miron,nullptr);
  }
  f.timer=f.Period();f.locked=false;f.aim={};
}

void Simulation::AdvanceFever(float dt) {
  auto& f=watch_.fever;
  f.flash=std::max(0.f,f.flash-dt*1.55f);
  if(!f.Fighting())return;
  if(health_<=0 || F::Distance(player_,F::heart)>F::radius) {
    const bool thunder=f.thunder;
    f={};f.thunder=thunder;f.phase=P::Armed;
    if(attackTarget_==F::miron)CancelAttack();
    target_=friendlyTarget_=-1;
    if(health_>0)message_="The circle closed. Ring the western bell to retry or retune at Lea's cot.";
  } else if(watchActors_[0].health<=0) {
    f.phase=P::Report;f.timer=0;f.locked=false;f.aim={};f.flash=0;
    target_=friendlyTarget_=-1;
    EmitVisual(K::WatchArrival,F::heart,1.8f,0);
    message_="The false call has fallen silent. Return the tuning fork to Lea.";
  }
}

void Simulation::SaveFever(std::ostream& out)const {
  const auto& f=watch_.fever;
  out<<"FEVER "<<int(f.phase)<<' '<<f.thunder<<' '<<f.mask<<' '<<f.misses<<' '
     <<f.timer<<' '<<f.locked<<' '<<f.aim.x<<' '<<f.aim.z<<'\n';
}

bool Simulation::LoadFever(std::istream& in) {
  auto& f=watch_.fever;
  std::string tag;int phase=0;
  if(!(in>>tag>>phase>>f.thunder>>f.mask>>f.misses>>f.timer>>f.locked>>f.aim.x>>f.aim.z) ||
      tag!="FEVER" || phase<1 || phase>int(P::Paid) || f.mask>7 || f.misses>3)return false;
  f.phase=P(phase);
  if((phase<int(P::Armed) && f.thunder) || (phase<int(P::Tether) && (f.mask || f.misses)) ||
      (phase>=int(P::Duel))!=(f.mask==7))return false;
  if(!f.locked && (f.aim.x || f.aim.z))return false;
  if(!f.Fighting())return !f.locked && f.timer==0;
  if(!(health_>0 && F::Distance(player_,F::heart)<=F::radius+.001f &&
       f.timer>0 && f.timer<=f.Period()) || (f.timer<=f.LockTime())!=f.locked)return false;
  return !f.locked || (F::Distance(f.aim,F::heart)<=F::radius+.001f && map_.CanStand(f.aim,.38f));
}
}
