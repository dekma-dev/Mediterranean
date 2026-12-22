#include "game/Simulation.h"
#include <algorithm>
#include <istream>
#include <ostream>

namespace rpg {
namespace {
using D=DawnTrail;
using P=D::Phase;
using K=CombatVisualKind;
float Gap(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
int PadAt(Vec2 p,unsigned leg) {
  if(leg<D::forks)for(int side=0;side<2;++side)
    if(Gap(p,D::Pad(leg,side))<=D::reach)return side;
  return -1;
}
}

void Simulation::DescribeWagon(GateWatch& view)const {
  auto& d=view.wagon;
  d.atScout=view.raid.nearScout;
  d.atDispensary=d.Supplies()>0 && Gap(player_,D::shelter)<=2.2f && HasLineOfSight(player_,D::shelter);
  if(d.Searching()) {
    if(d.mirrors) {
      const float west=Gap(player_,LastVigil::post[0]),east=Gap(player_,LastVigil::post[1]);
      int best=d.reads==1?1:d.reads==2?0:int(east<west);
      d.goal=LastVigil::post[best];
      if(Gap(player_,d.goal)<=LastVigil::reach && HasLineOfSight(player_,d.goal))d.lens=best;
    } else d.goal=D::clues[d.reads];
  } else if(d.Fighting()) {
    d.atNet=d.CanSpring() && Gap(player_,D::snare)<=D::reach && HasLineOfSight(player_,D::snare);
    for(int i=0;i<2;++i)if(watchActors_[i].health>0)d.goal=watchActors_[i].position;
    if(d.CanSpring())d.goal=D::snare;
  } else if(d.Escort()) {
    d.pad=PadAt(player_,d.leg);
    if(d.Walking())d.goal=d.Destination();
    else {
      const int suggested=d.leg==2?int(player_.x>D::posts[2].x):int(d.NeedBrake(d.leg,0));
      d.goal=D::Pad(d.leg,d.pad>=0?d.pad:suggested);
    }
  } else if(d.Report() || d.Paid() || d.Offer())d.goal=BrokenSeal::scout;
  d.range=Gap(player_,d.goal);
  d.atGoal=d.range<=D::reach && HasLineOfSight(player_,d.goal);
}

void Simulation::OrderWagon(WatchOrder order) {
  if(!watch_.vigil.Paid() || !watch_.wagon.Offer() || !Watch().atVillage || !CanTakeCoach())return;
  const bool mirrors=order==WatchOrder::Bearings;
  if(mirrors?(!watch_.vigil.light[0] || !watch_.vigil.light[1]):order!=WatchOrder::WheelTracks)return;
  auto& d=watch_.wagon;
  d.mirrors=mirrors;d.phase=P::Search;
  watch_.tracking=true;trackedHunt_=-1;
  EmitVisual(K::WatchCut,BrokenSeal::scout,1,0);
  message_=mirrors?"Take a bearing at each lit mirror. Their beams will cross at the wreck.":
    "Look beyond the gate for twin ruts. The driver marked the way with red cloth.";
}

void Simulation::PlacePillager(unsigned i) {
  auto& e=watchActors_[i];e=Enemy{};
  e.id=D::first+i;e.kind=i?EnemyKind::Wraith:EnemyKind::Reaver;
  e.rank=2;e.home=e.position=D::sentries[i];
  e.health=e.MaxHealth();
  if(watch_.wagon.mirrors){e.exposed=6;e.stunned=2.2f;}
}

bool Simulation::WagonInteraction() {
  const auto view=Watch().wagon;
  auto& d=watch_.wagon;
  if(!Grounded() || Dashing() || Attacking() || CastingRecovery() || Channeling())return d.Busy();
  if(view.atDispensary) {
    if(!CanTakeCoach()){message_="Return to the driver when the camp is safe.";return true;}
    if(!inventory_.Add(Item::Potion)){message_="Clear a bag slot before taking the medicine.";return true;}
    ++d.issued;
    message_=d.Supplies()?"The driver gave you a healing draught. More cases remain.":"The driver gave you the last healing draught.";
    EmitVisual(K::WatchPaid,D::shelter,.82f,0);
    return true;
  }
  if(d.Searching() && (view.lens>=0 || (!d.mirrors && view.atGoal))) {
    if(d.mirrors)d.reads|=1u<<view.lens;
    else ++d.reads;
    d.flash=1;
    EmitVisual(d.mirrors?K::FocusingGlass:K::WatchCut,view.goal,1.25f,0);
    if(d.reads==3) {
      d.phase=P::Found;
      message_=d.mirrors?"A flash in the hollow! Approach the wagon to blind the pillagers.":
        "The cord leads to a snare. Lure the pillagers to its ring and pull it with E.";
    } else message_=d.mirrors?"First bearing set. Turn the other mirror.":
        d.reads==1?"A fresh wheel mark. Follow the bend to the west.":"A splintered spoke. Look for the driver's satchel.";
    return true;
  }
  if(d.Fighting() && view.atNet) {
    bool caught=false;
    for(int i=0;i<2;++i) {
      auto& e=watchActors_[i];
      if(e.health<=0 || e.state==EnemyState::Returning || Gap(e.position,D::snare)>5.4f)continue;
      e.windup=0;e.stunned=4;e.exposed=8;caught=true;
      EmitVisual(K::Interrupt,e.position,1.6f,0,e.id);
    }
    if(!caught){message_="No pillager in the snare. Draw one inside the rope.";return true;}
    d.flash=1;d.net=true;
    EmitVisual(K::HammerBrace,D::snare,1.4f,0);
    message_="Caught! Strike while their guard is down.";
    return true;
  }
  if(d.phase==P::Rescue && view.atGoal) {
    if(!CanTakeCoach()){message_="Return to the driver when the camp is safe.";return true;}
    d.phase=P::Guide;
    watch_.tracking=true;trackedHunt_=-1;
    EmitVisual(K::WatchArrival,D::camp,1.45f,0);
    message_="Lead the driver. Press E on a plate. Stay on a red plate until he arrives.";
    return true;
  }
  if(d.Choosing() && view.pad>=0 && view.atGoal) {
    d.lane=view.pad;
    EmitVisual(K::WatchCut,view.goal,1,0);
    message_=d.Armed()?"Hold the spring down until he reaches you!":"Clear path. You can scout the next crossing.";
    return true;
  }
  if(d.Report() && view.atScout) {
    if(!CanTakeCoach()){message_="Return to the scout when the road is safe.";return true;}
    const auto level=Level();
    d.phase=P::Paid;watch_.tracking=false;
    gold_+=d.Reward();
    Emit(FeedbackKind::Experience,player_,D::xp);
    EmitVisual(K::WatchPaid,BrokenSeal::scout,1.55f,0);
    RestoreForLevel(level);
    message_=d.Stock()==3?"The driver made it. Every vial reached the infirmary.":"The driver is safe. The scout paid for each intact case.";
    return true;
  }
  return d.Busy();
}

void Simulation::AdvanceWagon(float dt) {
  auto& d=watch_.wagon;
  d.flash=std::max(0.f,d.flash-dt*1.18f);
  d.daybreak=std::clamp(d.daybreak+dt*(d.Active() && !d.Report()?.21f:-.14f),0.f,.35f);
  if(!d.Active())return;
  if(d.phase==P::Found && health_>0 && Gap(player_,D::camp)<=6.9f && HasLineOfSight(player_,D::camp)) {
    d.phase=P::Fight;d.flash=1;
    for(int i=0;i<2;++i)PlacePillager(i);
    EmitVisual(d.mirrors?K::FocusingGlass:K::WatchAlarm,D::camp,2,0);
    message_=d.mirrors?"Blinded! Both pillagers are exposed for six seconds.":"Pillagers! Pull the rope on the west side of the camp.";
    return;
  }
  if(d.Fighting()) {
    if(health_<=0 || Gap(player_,D::camp)>D::distanceLimit) {
      d.phase=P::Found;d.net=false;d.flash=0;
      if(D::Member(attackTarget_))CancelAttack();
      target_=friendlyTarget_=-1;
      message_="The pillagers regrouped. Follow the trail back to the camp.";
    } else if(watchActors_[0].health<=0 && watchActors_[1].health<=0) {
      d.phase=P::Rescue;d.flash=0;target_=friendlyTarget_=-1;
      EmitVisual(K::WatchArrival,D::camp,1.25f,0);
      message_="The camp is clear. Help the driver out of the wreck.";
    }
    return;
  }
  if(!d.Escort())return;
  if(health_<=0 || Gap(player_,d.Driver())>D::distanceLimit) {
    d.phase=P::Rescue;d.lane=-1;d.leg=d.path=d.broken=0;
    d.elapsed=d.pressure=d.flash=0;
    message_="The driver took cover at the cart. Return to him to try the crossing again.";
    return;
  }
  // Commit each fork exactly once, including a step that also starts the final walk.
  while(d.Walking() && dt>0) {
    const auto duration=d.Duration();
    const auto step=std::min(dt,duration-d.elapsed);
    if(d.Armed()) {
      const bool held=Grounded() && !Dashing() && PadAt(player_,d.leg)==d.lane;
      d.pressure=held?std::min(D::brakeTime,d.pressure+step):0.f;
    }
    d.elapsed+=step;dt-=step;
    if(d.elapsed<duration)break;
    const auto end=d.Destination();
    d.elapsed=0;
    if(d.leg==D::forks) {
      d.phase=P::Report;d.lane=-1;
      EmitVisual(K::WatchArrival,end,1.55f,0);
      message_="Safe behind the barricade. Report to the scout.";
      break;
    }
    const bool hit=d.Armed() && d.pressure<D::brakeTime;
    if(hit)d.broken|=1u<<d.leg;
    d.path|=unsigned(d.lane)<<d.leg;
    d.pressure=0;d.flash=1;
    ++d.leg;d.lane=d.leg==D::forks?0:-1;
    EmitVisual(hit?K::GateImpact:K::ConvoyBlock,end,1.42f,0);
    message_=hit?"A medicine case shattered. Keep moving.":d.leg==2?"Both final plates are armed. Stay on one until the driver arrives.":
      "Crossing clear. The driver is following you.";
  }
}

void Simulation::SaveWagon(std::ostream& out)const {
  const auto& d=watch_.wagon;
  out<<"WAGON "<<int(d.phase)<<' '<<d.mirrors<<' '<<d.reads<<' '<<d.net<<' '<<d.leg<<' '
     <<d.path<<' '<<d.broken<<' '<<d.lane<<' '<<d.elapsed<<' '<<d.pressure<<' '<<d.issued<<'\n';
}

bool Simulation::LoadWagon(std::istream& in) {
  auto& d=watch_.wagon;
  std::string tag;int phase=0;
  if(!(in>>tag>>phase>>d.mirrors>>d.reads>>d.net>>d.leg>>d.path>>d.broken>>d.lane>>d.elapsed>>d.pressure>>d.issued)
     || tag!="WAGON" || phase<1 || phase>int(P::Paid) || d.reads>3 || d.leg>D::forks ||
     d.path>=(1u<<d.leg) || d.broken>=(1u<<d.leg) || d.lane< -1 || d.lane>1 ||
     !(d.pressure>=0 && d.pressure<=D::brakeTime) || !(d.elapsed>=0))return false;
  d.phase=P(phase);
  if(d.issued<0 || d.issued>(d.Paid()?int(d.Stock()):0))return false;
  if(d.mirrors && (!watch_.vigil.light[0] || !watch_.vigil.light[1] || d.net))return false;
  if(d.Searching()!=(d.reads<3) || (phase<int(P::Fight) && d.net))return false;
  if((phase<int(P::Guide) && d.leg) || (phase>int(P::Guide) && d.leg!=D::forks))return false;
  if((!d.Escort() && d.lane!=-1) || (d.Escort() && d.leg==D::forks && d.lane!=0))return false;
  for(unsigned i=0;i<d.leg;++i)
    if((d.broken&(1u<<i)) && !d.NeedBrake(i,d.Chosen(i)))return false;
  if(d.Walking()?d.elapsed>=d.Duration():d.elapsed!=0)return false;
  if(d.pressure>0 && (!d.Armed() || d.pressure>d.elapsed || Gap(player_,d.Destination())>D::reach+.001f))return false;
  if(d.Busy() && (health_<=0 || Gap(player_,d.Driver())>D::distanceLimit+.001f))return false;
  d.daybreak=d.Active() && !d.Report()?.35f:0;
  return true;
}
}
