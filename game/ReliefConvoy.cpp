#include "game/Simulation.h"
#include <istream>
#include <ostream>

namespace rpg {
namespace {
using C=ReliefConvoy;
using P=C::Phase;
using O=WatchOrder;
float Range(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
float Fuse(const GateWatch& w) {
  if(w.convoy.cleared)return w.convoy.ridge?3.8f:2.9f;
  return w.north.phase==NorthRoad::Phase::Exposed?2.45f:
         w.north.phase==NorthRoad::Phase::Intercept?5.5f:4.3f;
}
}

void Simulation::DescribeConvoy(GateWatch& v) const {
  auto& c=v.convoy;
  if(!c.Started())return;
  c.distance=Range(player_,c.Position());
  c.atCart=c.distance<=(c.Paid()?5.5f:2.65f) && HasLineOfSight(player_,c.Position());
  c.waiting=c.phase==P::March && (c.distance>C::escortRange || !HasLineOfSight(player_,c.Position()));
  if(c.Defending()) {
    for(unsigned i=0;i<v.Ambushers();++i)if(watchActors_[i].health<=0)c.down|=1u<<i;
    c.inLane=(c.aim>0 || c.bolt>0) && c.Covers(player_,c.bolt>0?1-c.bolt/C::flight:0,1);
  }
}
void Simulation::OrderConvoy(O order) {
  const auto v=Watch();
  auto& c=watch_.convoy;
  if(!v.north.paid || c.Paid() || !CanTakeCoach())return;
  if(order==O::Rejoin) {
    if(!c.Active() || v.convoy.distance<=C::escortRange || !(v.atVillage || v.atPass || v.north.atRoad))return;
    const auto p=C::Route(c.ridge,std::max(0.f,c.progress-.16f));
    if(!map_.CanStand(p,.45f))return;
    player_=p;
  } else {
    if(c.Started() || !v.north.atRoad || (order!=O::Ridge && order!=O::Hollow))return;
    c.phase=P::March;c.ridge=order==O::Ridge;
    player_=NorthRoad::meeting;
  }
  watch_.tracking=true;trackedHunt_=-1;
  facing_=c.Heading();StopMovement();frostSeconds_=0;
  target_=friendlyTarget_=-1;feedback_.clear();lootReport_={};
  message_=order==O::Rejoin?"Rejoined the relief wagon.":"Escort the supplies. Stay within nine metres of the wagon.";
}
void Simulation::SpawnAmbusher(unsigned slot) {
  const auto& c=watch_.convoy;
  auto& e=watchActors_[slot];e=Enemy{};
  e.id=c.Shooter()+slot;e.rank=1;
  e.kind=slot==0?EnemyKind::Wraith:c.ridge && c.cleared?EnemyKind::Reaver:EnemyKind::Raider;
  e.position=e.home=c.Post(slot);e.health=e.MaxHealth();
  const auto p=c.Position();
  e.facing=std::atan2(p.x-e.position.x,p.z-e.position.z);
}
bool Simulation::ConvoyInteraction() {
  const auto v=Watch().convoy;
  if(!v.atCart)return false;
  if(v.Paid()) {
    if(v.work>0)return true;
    if(health_>=MaxHealth()){message_="Already at full health.";return true;}
    if(!CanTakeCoach()){message_="Leave combat before receiving treatment.";return true;}
    StopMovement();watch_.convoy.work=v.WorkTime();
    EmitVisual(CombatVisualKind::WrapStart,player_,height_,facing_);
    message_="The medic is tending your wounds. Stay still.";
    return true;
  }
  if(!v.Stopped())return false;
  if(!Grounded() || Attacking() || Dashing() || CastingRecovery() || care_.Threatened()) {
    message_="Finish the fight beside the wagon.";return true;
  }
  if(v.work<=0) {
    StopMovement();care_.Stop();
    watch_.convoy.work=v.WorkTime();
    message_=v.phase==P::Arrival?"Unloading medicine. Stay beside the wagon.":"Securing the cargo. Stand still.";
  }
  return true;
}
void Simulation::AdvanceConvoy(float dt,const Command& cmd) {
  auto& c=watch_.convoy;
  c.pace=0;c.jolt=std::max(0.f,c.jolt-dt);c.guard=std::max(0.f,c.guard-dt);
  if(health_<=0) {c.work=0;return;}
  if(c.work>0) {
    if(!Grounded() || Attacking() || Dashing() || CastingRecovery() || damagedThisUpdate_ || care_.Threatened() ||
       cmd.haltMovement || cmd.cancelCast || cmd.usePotion || cmd.jump || cmd.ability>=0 ||
       std::hypot(cmd.movement.x,cmd.movement.z)>.001f || !Watch().convoy.atCart) {
      c.work=0;message_="Work interrupted. Press E at the wagon to retry.";return;
    }
    if((c.work-=dt)>.00002f)return;
    c.work=0;
    if(c.Paid()) {
      const auto missing=MaxHealth()-health_;
      health_=MaxHealth();
      Emit(FeedbackKind::Heal,player_,int(std::ceil(missing)));
      EmitVisual(CombatVisualKind::WrapTick,player_,height_+1.f,0);
      message_="Your wounds have been treated.";
    } else if(c.phase==P::Arrival) {
      const auto before=Level();
      c.phase=P::Delivered;watch_.tracking=false;
      gold_+=c.Reward();
      Emit(FeedbackKind::Experience,player_,C::xp);
      EmitVisual(CombatVisualKind::WatchPaid,C::depot,1.8f,0);RestoreForLevel(before);
      message_=c.losses?"The infirmary has received the surviving supplies.":"All supplies delivered intact. The infirmary is open.";
    } else {
      // Each cleared wave unlocks one dressing. Spend it when the cart
      // actually sets off, so interrupted repairs and reloads cannot farm it.
      const float aid=std::min(MaxHealth()-health_,std::ceil(MaxHealth()*(.40f-.06f*c.damage)));
      if(aid>0) {
        health_+=aid;
        Emit(FeedbackKind::Heal,player_,int(aid));
        EmitVisual(CombatVisualKind::WrapTick,player_,height_+1.f,0);
      }
      c.damage=0;c.phase=P::March;
      EmitVisual(CombatVisualKind::ReserveReady,c.Position(),1,0);
      message_="Cart ready. Follow the wagon to the infirmary.";
    }
    return;
  }
  if(c.Stopped())return;
  if(c.phase==P::March) {
    if(Watch().convoy.waiting)return;
    const auto p=c.Position();
    // Integrate in metres along the curved path, so steep turns do not
    // accelerate the wagon. Keep the two stopping points exact across rates.
    const float speed=c.ridge?2.15f:2.45f;
    const auto q=C::Route(c.ridge,c.progress+.0005f);
    const float rate=speed*.0005f/std::max(.0001f,Range(p,q));
    c.progress=std::min(c.Stop(),c.progress+dt*rate);
    const float step=Range(p,c.Position());
    c.odometer+=step;c.pace=step/dt;
    if(c.progress<c.Stop())return;
    c.pace=0;
    if(c.cleared==2) {
      c.phase=P::Arrival;
      message_="Infirmary reached. Press E beside the cart to deliver.";
      EmitVisual(CombatVisualKind::ReserveReady,c.Position(),1,0);
      return;
    }
    c.phase=P::Ambush;c.aim=Fuse(watch_);
    for(unsigned i=0;i<watch_.Ambushers();++i)SpawnAmbusher(i);
    EmitVisual(CombatVisualKind::WatchArrival,c.Post(0),1,0);
    message_="Ambush! Hit the slinger or stand on the line of fire.";
    return;
  }
  // An arrow that has already left the bow survives the shooter's death.
  // Keep the same slot and shot until the last projectile is resolved.
  auto& shooter=watchActors_[0];
  const bool aiming=shooter.health>0 && shooter.state==EnemyState::Idle && c.damage<3;
  if(!aiming)c.aim=0;
  const auto v=Watch().convoy;
  if(!c.bolt && v.down==((1u<<watch_.Ambushers())-1u)) {
    if(TargetActor() && C::Member(TargetActor()->id))target_=-1;
    ++c.cleared;c.aim=0;c.phase=P::Rally;
    message_=c.damage==3?"Axle broken. Repair the wagon with E.":"Pass clear. Press E to secure the cargo and move on.";
    EmitVisual(CombatVisualKind::ReserveReady,c.Position(),1.4f,0);
    return;
  }
  if(v.distance>15.f)return;
  float remaining=dt;
  if(!c.bolt && aiming) {
    if(!c.aim)c.aim=3.25f;
    remaining=std::max(0.f,dt-c.aim);
    c.aim=std::max(0.f,c.aim-dt);
    if(c.aim>0)return;
    c.bolt=C::flight;
    EmitVisual(CombatVisualKind::ConvoyShot,c.Post(0),1.3f,shooter.facing,c.Shooter(),dt-remaining);
  }
  if(c.bolt>0) {
    const auto before=c.bolt;
    c.bolt=std::max(0.f,c.bolt-remaining);
    if(c.Covers(player_,1-before/C::flight,1-c.bolt/C::flight)) {
      c.bolt=0;++c.blocks;c.guard=.5f;c.catchPoint=player_;
      EmitVisual(CombatVisualKind::ConvoyBlock,player_,1.2f,shooter.facing);
      DamagePlayer(9.f,shooter.facing,dt,c.Shooter(),nullptr);
      if(health_>0)message_="Shot intercepted. The supplies are safe.";
    } else if(c.bolt<=0) {
      ++c.damage;++c.losses;c.jolt=.55f;
      EmitVisual(CombatVisualKind::ConvoyHit,c.Position(),.8f,0);
      message_=c.damage==3?"The axle snapped! Defeat the ambushers before repairing.":"The cart is burning! Get between the slinger and the cart.";
    }
  }
}

void Simulation::SaveConvoy(std::ostream& out) const {
  const auto& c=watch_.convoy;
  out<<"CONVOY "<<int(c.phase)<<' '<<c.ridge<<' '<<c.cleared<<' '<<c.damage<<' '<<c.losses<<' '
     <<c.blocks<<' '<<c.progress<<' '<<c.aim<<' '<<c.bolt<<' '<<c.odometer<<'\n';
}
bool Simulation::LoadConvoy(std::istream& in) {
  auto& c=watch_.convoy;
  std::string tag;int phase=0;
  if(!(in>>tag>>phase>>c.ridge>>c.cleared>>c.damage>>c.losses>>c.blocks>>c.progress>>c.aim>>c.bolt>>c.odometer)
     || tag!="CONVOY" || phase<=0 || phase>int(P::Delivered) || c.cleared>2)return false;
  c.phase=P(phase);
  const auto valid=[](float f,float bound){return std::isfinite(f) && f>=0 && f<=bound;};
  if(!valid(c.progress,1) || !valid(c.aim,5.5f) || !valid(c.bolt,C::flight) || !valid(c.odometer,36) ||
     (c.aim && c.bolt) || (c.damage>=3 && (c.aim || c.bolt)) || c.damage>3 || c.losses>6 ||
     c.damage>c.losses || c.losses-c.damage>3*c.cleared || c.blocks>1000000)return false;
  const float prev=c.cleared==2?.72f:c.cleared==1?.30f:0;
  if(!c.Defending() && (c.aim || c.bolt))return false;
  if(c.phase!=P::Rally && !c.Defending() && c.damage)return false;
  if(c.phase==P::March)return c.progress>=prev && c.progress<c.Stop();
  if(c.Defending())return c.cleared<2 && c.progress==c.Stop();
  if(c.phase==P::Rally)return c.cleared && c.progress==prev;
  return c.cleared==2 && c.progress==1;
}
}
