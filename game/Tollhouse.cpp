#include "game/Simulation.h"
#include <istream>
#include <ostream>

namespace rpg {
namespace {
using T=Tollhouse;
using S=T::Stage;
using O=WatchOrder;
using K=CombatVisualKind;
}
void Simulation::DescribeToll(GateWatch& w)const {
  auto& t=w.toll;
  t.proof=!w.mill.HasMedicine()?T::Proof::Warrant:w.quay.beacon?T::Proof::Witness:T::Proof::Ledger;
  t.nearby=T::Dist(player_,T::centre)<=18 || T::Dist(player_,T::lever)<=16;
  if(t.stage==S::Evidence)t.goal=t.Source();
  if(t.stage==S::Ready)t.goal=T::lever;
  if(t.Racing())t.goal=t.catches<2?T::brakes[t.catches]:T::gate;
  if(t.stage==S::Sealed)t.goal=T::gate;
  if(t.Fighting()) {
    t.covered=T::Sheltered(player_,t.round);
    t.goal=t.Refuge();
  }
  if(t.stage>=S::Arrest)t.goal=T::dock;
  t.range=T::Dist(player_,t.goal);
  t.here=t.range<=T::reach && HasLineOfSight(player_,t.goal);
}

void Simulation::OrderToll(WatchOrder order) {
  auto& t=watch_.toll;
  if(!watch_.mill.Paid() || t.Paid() || !CanTakeCoach())return;
  const auto w=Watch();
  if(order==O::TollRoad) {
    if(!(w.mill.atLea || w.atVillage || w.convoy.atCart))return;
    if(t.Offer())t.stage=S::Evidence;
    player_=T::steps;facing_=0;StopMovement();frostSeconds_=0;
    target_=friendlyTarget_=-1;feedback_.clear();lootReport_={};
    watch_.tracking=true;trackedHunt_=-1;
    message_=t.stage!=S::Evidence?"Resume the pursuit at the customs barrier.":
      !watch_.mill.HasMedicine()?"Show the warrant to the guard at the barrier.":
      watch_.quay.beacon?"Reach the keeper west of the road when the light moves away.":"Copy the freight ledger east of the road when the light moves away.";
  } else if((order==O::Trial || order==O::Informant) && t.stage==S::Terms && w.toll.here) {
    const int level=Level();
    t.verdict=order==O::Trial?T::Verdict::Trial:T::Verdict::Informant;
    t.stage=S::Paid;watch_.tracking=false;gold_+=t.Reward();
    Emit(FeedbackKind::Experience,player_,T::xp);RestoreForLevel(level);
    EmitVisual(K::WatchPaid,T::dock,1.3f,0);
    message_=t.Deal()?"Orsen gave up the smugglers' password. The watch will shadow him.":"The watch has Orsen and his ledger. A black sail is stamped on every page.";
  }
}

void Simulation::PlaceProvost() {
  auto& e=watchActors_[0];e=Enemy{};
  e.id=T::orsen;e.kind=EnemyKind::Captain;e.rank=6;
  e.position=e.home=T::centre;e.health=e.MaxHealth();
  e.facing=3.14159f;e.state=EnemyState::Pursuing;
}

bool Simulation::TollInteraction() {
  auto& t=watch_.toll;
  if(!t.Active())return false;
  const auto v=Watch().toll;
  if(t.Fighting())return true;
  if(!v.here)return t.Racing();
  if(t.Racing()) {
    if(t.catches>=2 || !Grounded() || Dashing() || health_<=0 || Attacking() || Channeling())return true;
    EmitVisual(K::HammerBrace,v.goal,1.2f,0);
    if(++t.catches==2) {
      message_="Both brakes set. Wait for the lift to stop.";
    } else message_="West brake set. Sprint to the east lever!";
    return true;
  }
  if(!CanTakeCoach()){message_="Finish your action and leave combat first.";return true;}
  if(t.stage==S::Evidence) {
    if(v.Lit()) {
      message_="The watchlight is on the evidence. Wait for darkness.";
      EmitVisual(K::BarrierHit,v.goal,1,0);return true;
    }
    t.stage=S::Ready;t.clock=0;
    EmitVisual(K::FocusingGlass,v.goal,1,0);
    message_=v.proof==T::Proof::Warrant?"Warrant accepted. The garrison will block the first volley.":
      v.proof==T::Proof::Witness?"The keeper identified Orsen. Start the cable lift.":"The shipping numbers match. Start the cable lift.";
  } else if(t.stage==S::Ready) {
    t.stage=S::Race;t.clock=0;t.catches=0;
    EmitVisual(K::MusterHorn,T::lever,1.5f,0);
    message_="Catch the lift! Pull the west brake, then the east brake.";
  } else if(t.stage==S::Sealed) {
    t.stage=S::Duel;t.clock=0;t.round=0;t.flash=0;
    target_=friendlyTarget_=-1;PlaceProvost();
    EmitVisual(K::WatchAlarm,T::gate,1.4f,0);
    message_="Shelter in the blue shadow before the volley. Fight back when Orsen staggers.";
  } else if(t.stage==S::Arrest) {
    t.stage=S::Terms;
    EmitVisual(K::WatchCut,T::dock,1.1f,0);
    message_="Orsen surrenders. Decide his fate in F8.";
  } else return false;
  watch_.tracking=true;trackedHunt_=-1;
  return true;
}

// The contact belongs to the exact substep in which the volley arrives.
// Camera yaw, presentation frames and the next shield cannot change the hit.
void Simulation::AdvanceVolley(float step,float tail,Vec2 player) {
  auto& t=watch_.toll;
  t.clock+=step;
  if(t.Remaining()>.000001f)return;
  auto& boss=watchActors_[0];
  const bool escort=t.round==0 && !watch_.mill.HasMedicine();
  const bool safe=T::Sheltered(player,t.round);
  t.previous=t.round;t.blocked=safe || escort;t.flash=1;
  t.round=T::Next(t.round);t.clock=0;
  EmitVisual(K::BallistaShot,T::Local(t.previous,T::tower,T::offset),2.3f,0,0,tail);
  if(t.blocked) {
    EmitVisual(K::ConvoyBlock,player,1,0,0,tail);
    if(safe && !T::Sheltered(boss.position,t.previous)) {
      boss.windup=0;boss.stunned=2.15f;boss.exposed=3.5f;
      message_="The volley caught Orsen. Strike now!";
    } else message_=escort && !safe?"The warrant saved you. Find cover for the next volley.":"Both of you took cover. Draw Orsen out next time.";
  } else if(T::Dist(player,T::centre)<=T::radius) {
    t.faults=std::min(t.faults+1,3u);
    DamagePlayer(37,0,tail,T::orsen,nullptr);
    message_="Caught in the open. Get behind the raised shield.";
  }
}

void Simulation::AdvanceToll(float dt) {
  auto& t=watch_.toll;
  t.flash=std::max(0.f,t.flash-dt*1.72f);
  if(t.stage==S::Evidence && watch_.mill.HasMedicine())t.clock=std::fmod(t.clock+dt,T::cycle);
  if(t.Racing()) {
    const float previous=t.clock;
    t.clock+=dt;
    if(t.clock>=T::limit || health_<=0 || T::Dist(player_,T::lever)>24) {
      if(t.catches==2) {
        t.stage=S::Sealed;t.clock=0;
        EmitVisual(K::GateImpact,T::gate,1.9f,0);
        message_="The gate fell. Challenge Orsen at the portcullis.";
        return;
      }
      t.faults=std::min(t.faults+1,3u);
      t.clock=0;t.catches=0;t.stage=S::Ready;
      message_="The lift slipped past. Rewind the cable at the starting lever.";
    } else if(int(t.clock*2)!=int(previous*2))EmitVisual(K::Axle,t.Coach(),.45f,0);
  }
  if(!t.Fighting())return;
  const bool won=watchActors_[0].health<=0 && health_>0;
  if(!won && health_>0 && T::Dist(player_,T::centre)<=T::radius)return;
  if(attackTarget_==T::orsen)CancelAttack();
  target_=friendlyTarget_=-1;
  t.round=0;t.clock=t.flash=0;
  t.stage=won?S::Arrest:S::Sealed;
  if(won) {
    EmitVisual(K::WatchArrival,T::dock,1.4f,0);
    message_="Orsen has dropped his blade. Question him beside the lift.";
  } else if(health_>0)message_="The brakes held. Challenge Orsen again at the gate.";
}

void Simulation::SaveToll(std::ostream& out)const {
  const auto& t=watch_.toll;
  out<<"TOLL "<<int(t.stage)<<' '<<int(t.verdict)<<' '<<t.catches<<' '<<t.round<<' '<<t.faults<<' '<<t.clock<<'\n';
}
bool Simulation::LoadToll(std::istream& in) {
  auto& t=watch_.toll;
  int phase=0,decision=0;std::string tag;
  if(!(in>>tag>>phase>>decision>>t.catches>>t.round>>t.faults>>t.clock) || tag!="TOLL" ||
     phase<1 || phase>int(S::Paid) || decision<0 || decision>2 || t.round>5 ||
     t.faults>3 || !std::isfinite(t.clock) || t.clock<0)return false;
  t.stage=S(phase);t.verdict=T::Verdict(decision);
  if(t.Paid()!=(decision!=0) || (!t.Fighting() && t.round) ||
     (t.Racing()?t.catches>2:t.catches!=(t.stage>=S::Sealed?2u:0u)))return false;
  if(t.Fighting())return t.clock<t.Interval() && health_>0 && T::Dist(player_,T::centre)<=T::radius;
  if(t.Racing())return t.clock<T::limit && health_>0 && T::Dist(player_,T::lever)<=24;
  if(t.stage==S::Evidence && watch_.mill.HasMedicine())return t.clock<T::cycle;
  return t.clock==0;
}
}
