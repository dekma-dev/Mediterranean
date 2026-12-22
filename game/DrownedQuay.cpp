#include "game/Simulation.h"
#include <istream>
#include <ostream>

namespace rpg {
namespace {
using Q=DrownedQuay;
using P=Q::Stage;
using O=WatchOrder;
using K=CombatVisualKind;
}

void Simulation::DescribeQuay(GateWatch& view)const {
  auto& q=view.quay;
  auto close=[&](Vec2 p){return Q::Distance(p,player_)<=2.2f && HasLineOfSight(player_,p);};
  q.atShore=Q::Distance(player_,Q::centre)<26;
  q.atWreck=close(Q::wreck);q.atTower=close(Q::tower);
  q.atWheel=close(Q::wheel);q.atCage=close(Q::cage);q.atLea=close(FeverWard::cot);
  q.stake=Q::StakeAt(player_);
  q.safe=q.Fighting()?q.InGap(player_):q.Sheltered(player_) && Grounded();
  q.submerged=Q::InBasin(player_) && Grounded();
  if(q.Crossing())q.goal=q.beacon?Q::tower:Q::stakes[q.links];
  else if(q.stage==P::Ready)q.goal=Q::wheel;
  else if(q.Fighting()) {
    for(unsigned i=0;i<q.Crew();++i)if(watchActors_[i].health>0) {
      ++q.alive;q.goal=watchActors_[i].position;
    }
  } else if(q.stage==P::Rescue)q.goal=Q::cage;
  else if(q.Report() || q.Paid())q.goal=FeverWard::cot;
  q.range=Q::Distance(q.goal,player_);
}

void Simulation::OrderQuay(WatchOrder order) {
  auto& q=watch_.quay;
  if(!watch_.fever.Paid() || q.Paid() || !CanTakeCoach())return;
  const auto view=Watch();
  if(order==O::Chart) {
    if(q.Report() || !(view.atVillage || view.quay.atLea || view.convoy.atCart))return;
    if(q.Offer())q.stage=P::Survey;
    player_=Q::landing;facing_=0;
    StopMovement();frostSeconds_=0;target_=friendlyTarget_=-1;
    feedback_.clear();lootReport_={};
    message_="Lea's chart. Read the tide marks on the wreck.";
  } else if((order==O::Ford || order==O::Beacon) && view.quay.atWreck &&
            q.stage==P::Chart) {
    q.stage=P::Crossing;q.beacon=order==O::Beacon;
    q.tide=0;q.pulse=0;
    message_=q.beacon?"Take the watchtower. Match its moving light to the three mirrors.":
      "Cut the chains in order at low tide. Shelter at a stake when the sea rises.";
    EmitVisual(K::WatchCut,Q::wreck,1.2f,0);
  } else return;
  watch_.tracking=true;trackedHunt_=-1;
}

void Simulation::PlaceQuayEnemy(unsigned i) {
  auto& e=watchActors_[i];e=Enemy{};
  e.id=Q::first+i;e.kind=i?EnemyKind::Wraith:EnemyKind::Captain;e.rank=i?1:4;
  e.position=e.home=i?Vec2{-17,117}:Vec2{-22,118.5f};
  e.health=e.MaxHealth();e.facing=3.14f;e.state=EnemyState::Pursuing;
  if(i)e.stunned=2.35f;
}

bool Simulation::QuayInteraction() {
  auto& q=watch_.quay;
  if(q.Fighting())return true;
  const auto v=Watch().quay;
  if(!((q.stage==P::Survey && v.atWreck) || (q.stage==P::Ready && v.atWheel) ||
       (q.Crossing() && (q.beacon?v.atTower:v.stake>=0)) ||
       (q.stage==P::Rescue && v.atCage) || (q.Report() && v.atLea)))return false;
  if(!CanTakeCoach()){message_="Finish your action and leave combat first.";return true;}
  if(q.stage==P::Survey) {
    q.stage=P::Chart;
    message_="Three fresh cuts in the keel. Choose your approach in F8.";
    EmitVisual(K::FocusingGlass,Q::wreck,1.32f,0);
  } else if(q.Crossing()) {
    if(q.beacon) {
      if(!q.Aligned()) {
        message_="Wait for the beam to touch the gold mirror.";
        return true;
      }
    } else {
      if(v.stake!=int(q.links)){message_="Follow the numbered chain from the wreck.";return true;}
      if(!q.Low()){message_="The chain is underwater. Hold the ring until the ebb.";return true;}
    }
    const auto p=Q::stakes[q.links++];
    q.pulse=1;
    EmitVisual(q.beacon?K::FocusingGlass:K::WatchCut,p,1.25f,0);
    if(q.links==3) {
      q.stage=P::Ready;q.tide=0;
      message_=q.beacon?"The tower is sighted. Ring the capstan to call both guards.":
        "The singer's skiff has drifted away. Turn the capstan to challenge Veles.";
    } else message_=q.beacon?"Mirror lit. Wait for the next bearing.":"Mooring cut. Keep to the marked stakes.";
  } else if(q.stage==P::Ready) {
    q.stage=P::Battle;
    for(unsigned i=0;i<q.Crew();++i)PlaceQuayEnemy(i);
    watch_.tracking=true;trackedHunt_=-1;target_=friendlyTarget_=-1;
    message_="Find the gap in the breaker. Draw the guards into the white water.";
    EmitVisual(K::MusterHorn,Q::centre,1.6f,0);
  } else if(q.stage==P::Rescue) {
    q.stage=P::Report;q.pulse=1;
    EmitVisual(K::WatchCut,Q::cage,1.f,0);
    message_=q.beacon?"The keeper saw the stolen beacon code. Take his testimony to Lea.":
      "The keeper salvaged a sealed log. Bring it to Lea at the infirmary.";
  } else {
    const int level=Level();
    q.stage=P::Paid;watch_.tracking=false;gold_+=q.Reward();
    Emit(FeedbackKind::Experience,player_,Q::xp);RestoreForLevel(level);
    EmitVisual(K::WatchPaid,FeverWard::cot,1.35f,0);
    message_=q.beacon?"Lea deciphers the signal. The smugglers meet under the salt mill.":
      "Lea opens the log. The next shipment leaves from the salt mill.";
  }
  return true;
}

// Resolve a moving front against moving bodies, including the frame in which
// a sidestep crosses the edge of the gap. Each contact is latched once.
void Simulation::AdvanceBreaker(float step,float tail,Vec2 from,Vec2 to,const Vec2* guards) {
  auto& q=watch_.quay;
  const float before=q.Front(),old=q.clock;
  q.clock+=step;
  if(old<Q::warning && q.clock>=Q::warning)
    EmitVisual(K::Quench,{q.Gap(),Q::centre.z+9},1.1f,0,0,tail);
  if(q.clock>Q::warning && old<Q::warning+Q::travel) {
    const auto crossed=[&](unsigned bit,Vec2 a,Vec2 b,float& x) {
      if(q.contacts&bit)return false;
      const float u=before-a.z,v=q.Front()-b.z;
      if(v>0)return false;
      const float portion=u>0?u/(u-v):0;
      x=a.x+(b.x-a.x)*portion;
      q.contacts|=bit;
      return true;
    };
    float x=0;
    if(crossed(1,from,to,x)) {
      q.hitFlash=1;
      if(std::abs(x-q.Gap())>Q::halfGap) {
        q.faults=std::min(3u,q.faults+1);
        DamagePlayer(35,3.14159f,tail,Q::first,nullptr);
        message_="The breaker hit you. Move into the next blue lane.";
      } else if(watch_.fever.thunder) {
        for(unsigned i=0;i<q.Crew();++i)if(watchActors_[i].health>0)
          watchActors_[i].exposed=std::max(watchActors_[i].exposed,4.f);
        EmitVisual(K::FocusingGlass,to,1.3f,0,0,tail);
        message_="Thunder echoes across the water. The guards are exposed.";
      } else {
        const float gain=std::min(24.f,MaxHealth()-health_);
        if(gain>0){health_+=gain;Emit(FeedbackKind::Heal,to,int(gain));}
        EmitVisual(K::FocusingGlass,to,1.3f,0,0,tail);
        message_="Refuge answers the tide. The safe lane restores health.";
      }
    }
    for(unsigned i=0;i<q.Crew();++i) {
      auto& e=watchActors_[i];
      if(e.health<=0 || !crossed(2u<<i,guards[i],e.position,x) || std::abs(x-q.Gap())<=Q::halfGap)continue;
      if(!e.windup || e.Interruptible()){e.windup=0;e.stunned=std::max(e.stunned,1.6f);}
      e.exposed=std::max(e.exposed,3.5f);
      if(q.beacon) {
        // Tower support stops short of a kill. Only a real player hit may
        // finish an actor and trigger the normal combat death cleanup.
        const int damage=std::min(55,std::max(0,int(e.health)-1));
        e.health-=float(damage);
        if(damage)Emit(FeedbackKind::Damage,e.position,damage);
        EmitVisual(K::BallistaShot,e.position,1.35f,0,e.id,tail);
      } else EmitVisual(K::Quench,e.position,1.27f,0,e.id,tail);
    }
  }
  if(q.clock>=Q::interval) {
    q.clock=0;q.contacts=0;q.salvo=(q.salvo+1)%3;
    EmitVisual(K::RamBrace,{q.Gap(),Q::centre.z+9},1.f,0,0,tail);
  }
}

void Simulation::AdvanceQuay(float dt) {
  auto& q=watch_.quay;
  if(!q.Active())return;
  q.pulse=std::max(0.f,q.pulse-dt*1.4f);q.hitFlash=std::max(0.f,q.hitFlash-dt*1.7f);
  if(q.Crossing() && health_>0 && Q::Distance(player_,Q::centre)<26) {
    const float old=q.tide;
    q.tide=std::fmod(old+dt,Q::period);
    if(!q.beacon && old<Q::crest && old+dt>=Q::crest && Q::InBasin(player_) &&
       (!Grounded() || Q::StakeAt(player_)<0)) {
      q.faults=std::min(q.faults+1,3u);q.hitFlash=1;
      DamagePlayer(23,3.14159f,0,0,nullptr);
      EmitVisual(K::Quench,player_,.79f,0);
      message_="The tide swept the flats. Take shelter inside a ring.";
    }
  }
  if(!q.Fighting())return;
  bool alive=false;
  for(unsigned i=0;i<q.Crew();++i)alive|=watchActors_[i].health>0;
  if(health_>0 && alive && Q::InCourt(player_))return;
  if(attackTarget_ && Q::Member(attackTarget_))CancelAttack();
  target_=friendlyTarget_=-1;
  q.clock=0;q.contacts=q.salvo=0;q.hitFlash=0;
  if(!alive && health_>0) {
    q.stage=P::Rescue;
    EmitVisual(K::WatchArrival,Q::cage,1.6f,0);
    message_="Guards defeated. Free the keeper at the north cage.";
  } else {
    q.stage=P::Ready;
    if(health_>0)message_="Return to the capstan. All three moorings remain secured.";
  }
}

void Simulation::SaveQuay(std::ostream& out)const {
  const auto& q=watch_.quay;
  out<<"QUAY "<<int(q.stage)<<' '<<q.beacon<<' '<<q.links<<' '<<q.faults<<' '<<q.tide<<' '
     <<q.salvo<<' '<<q.clock<<' '<<q.contacts<<'\n';
}

bool Simulation::LoadQuay(std::istream& in) {
  auto& q=watch_.quay;
  int stage=0;std::string word;
  if(!(in>>word>>stage>>q.beacon>>q.links>>q.faults>>q.tide>>q.salvo>>q.clock>>q.contacts) ||
     word!="QUAY" || stage<1 || stage>int(P::Paid) || q.links>3 || q.faults>3 ||
     !(q.tide>=0 && q.tide<Q::period && q.clock>=0 && q.clock<Q::interval) || q.salvo>2)return false;
  q.stage=P(stage);
  if(stage<int(P::Crossing) && (q.beacon || q.links || q.faults || q.tide))return false;
  if((stage>=int(P::Ready))!=(q.links==3) || (q.Crossing() && q.beacon && q.faults))return false;
  if(!q.Fighting())return !q.clock && !q.salvo && !q.contacts;
  if(!Q::InCourt(player_) || health_<=0 || q.contacts>=(2u<<q.Crew()) ||
     (q.clock<=Q::warning && q.contacts))return false;
  // A dash can overtake a wave that has already touched the player.
  if(q.clock>Q::warning && !(q.contacts&1) && player_.z>q.Front()+.01f)return false;
  return true;
}
}
