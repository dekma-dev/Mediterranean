#include "game/Simulation.h"
#include <istream>
#include <ostream>

namespace rpg {
namespace {
using N=NightCrossing;
float Dist(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
}
void Simulation::DescribeCrossing(GateWatch& v) const {
  auto& n=v.night;
  if(!n.Active())return;
  const auto q=n.Position();
  n.distance=Dist(q,player_);
  const auto h=n.Heading();
  const auto ahead=(player_.x-q.x)*std::sin(h)+(player_.z-q.z)*std::cos(h);
  n.leading=n.distance<=N::leadRange && ahead>.4f && HasLineOfSight(player_,q);
  for(unsigned i=0;i<2;++i) {
    const auto& e=watchActors_[i];
    if(e.health<=0)continue;
    n.standing|=1u<<i;
    if(n.alarm&(1u<<i))continue;
    // Closing the hood hides the bearer, but brushing a guard still gives
    // the party away. Their lamp sweeps in the direction drawn in the world.
    if((n.lit && n.Swept(i,q) && HasLineOfSight(e.home,q)) ||
       (Dist(player_,e.home)<2.45f && HasLineOfSight(e.home,player_)))n.seen|=1u<<i;
  }
}
void Simulation::PlaceLookout(unsigned i) {
  auto& e=watchActors_[i];
  e=Enemy{};
  e.id=N::first+i;e.kind=i?EnemyKind::Reaver:EnemyKind::Raider;e.rank=1;
  e.position=e.home=N::posts[i];e.facing=watch_.night.Facing(i);e.health=e.MaxHealth();
}
void Simulation::OrderCrossing(WatchOrder order) {
  const auto v=Watch();
  auto& n=watch_.night;
  if(!v.convoy.Paid() || n.Home() || !CanTakeCoach())return;
  if(order==WatchOrder::Night) {
    if(n.Active() || !v.convoy.atCart)return;
    n.phase=N::Phase::Crossing;
    for(unsigned i=0;i<2;++i)PlaceLookout(i);
    message_="Lead the wounded south. Cover the lantern with E before the sweep.";
  } else if(order==WatchOrder::Rejoin) {
    if(!n.Active() || v.night.distance<=N::leadRange ||
       !(v.atVillage || v.atPass || v.north.atRoad || v.convoy.atCart))return;
    message_="Back with the wounded. The escort can continue.";
  } else return;
  player_=N::Path(std::min(1.f,n.u+.05f));facing_=n.Heading();
  StopMovement();frostSeconds_=0;target_=friendlyTarget_=-1;feedback_.clear();lootReport_={};
  watch_.tracking=true;trackedHunt_=-1;
}
void Simulation::RaiseAlarm(unsigned i) {
  auto& n=watch_.night;
  if(!n.Active() || n.alarm&(1u<<i))return;
  n.alarm|=1u<<i;n.exposure[i]=0;
  auto& e=watchActors_[i];
  e.state=EnemyState::Pursuing;
  EmitVisual(CombatVisualKind::WatchAlarm,e.home,1.65f,e.facing);
  message_="Spotted! The wounded have stopped. Defeat the alerted guard.";
}
bool Simulation::CrossingInteraction() {
  auto& n=watch_.night;
  const auto v=Watch().night;
  if(v.distance>N::leadRange || !HasLineOfSight(player_,v.Position()))return false;
  if(n.Escaped()) {
    if(v.distance>3.f || v.Fighting() || !CanTakeCoach()) {
      message_="Come to the coach when the road is safe.";return true;
    }
    const int old=Level();
    n.phase=N::Phase::Home;n.exposure[0]=n.exposure[1]=0;
    watch_.tracking=false;
    player_=WorldMap::spawn;facing_=0;StopMovement();frostSeconds_=0;
    target_=friendlyTarget_=-1;lootReport_={};feedback_.clear();
    gold_+=n.Reward();
    Emit(FeedbackKind::Experience,player_,N::xp);
    EmitVisual(CombatVisualKind::WatchPaid,player_,1.5f,0);
    RestoreForLevel(old);
    message_=n.alarm?"The patrol is behind us. The wounded are home.":"No one saw you. The wounded are home.";
    return true;
  }
  n.lit=!n.lit;
  EmitVisual(n.lit?CombatVisualKind::ReserveReady:CombatVisualKind::WatchCut,n.Position(),1.1f,0);
  message_=n.lit?"Lantern open. The scout can catch his breath.":"Lantern covered. Walk quietly and watch the scout's breath.";
  return true;
}
void Simulation::AdvanceCrossing(float dt) {
  auto& n=watch_.night;
  n.step=0;
  if(health_<=0)return;
  const auto q=n.Position();
  if(Dist(player_,q)>16.f)return;
  n.clock=std::fmod(n.clock+dt,8.f);
  n.light=std::clamp(n.light+(n.lit?1.f:-1.f)*dt*5,0.f,1.f);
  auto v=Watch().night;
  for(unsigned i=0;i<2;++i) {
    const auto bit=1u<<i;
    if(n.alarm&bit)continue;
    auto& e=watchActors_[i];
    e.facing=n.Facing(i);
    n.exposure[i]=std::clamp(n.exposure[i]+dt*((v.seen&bit)?1.f:-1.65f),0.f,N::notice);
    if(n.exposure[i]>=N::notice)RaiseAlarm(i);
  }
  if((v.standing&n.alarm) || n.Escaped())return;
  if(n.lit)n.breath=std::min(1.f,n.breath+.16f*dt);
  if(!v.leading || (!n.lit && n.breath==0))return;
  const float speed=n.lit?2.18f:1.24f;
  const float elapsed=n.lit?dt:std::min(dt,n.breath*13.f);
  const float dx=14.f+11.309734f*std::cos(n.u*3.14159265f);
  n.u=std::min(1.f,n.u+speed*elapsed/std::hypot(dx,26.f));
  n.step=Dist(q,n.Position())/dt;
  if(!n.lit) {
    n.breath=std::max(0.f,n.breath-elapsed/13.f);
    if(n.breath<.00001f) {n.breath=0;message_="The scout is exhausted. Open the lantern with E.";}
  }
  if(n.Escaped()) {
    n.step=0;
    EmitVisual(CombatVisualKind::ReserveReady,N::exit,1.f,0);
    message_="The coach is ready. Press E beside the wounded to return home.";
  }
}

void Simulation::SaveCrossing(std::ostream& out) const {
  const auto& n=watch_.night;
  out<<"EVAC "<<int(n.phase)<<' '<<n.u<<' '<<n.clock<<' '<<n.breath<<' '<<n.lit<<' '<<n.alarm
     <<' '<<n.exposure[0]<<' '<<n.exposure[1]<<'\n';
}
bool Simulation::LoadCrossing(std::istream& in) {
  auto& n=watch_.night;
  std::string tag;int phase=0;
  if(!(in>>tag>>phase>>n.u>>n.clock>>n.breath>>n.lit>>n.alarm>>n.exposure[0]>>n.exposure[1])
      || tag!="EVAC" || phase<1 || phase>2 || n.alarm>3)return false;
  n.phase=N::Phase(phase);
  const auto unit=[](float t){return t>=0 && t<=1;};
  if(!unit(n.u) || !unit(n.breath) || !(n.clock>=0 && n.clock<8) || (n.Home() && !n.Escaped()))return false;
  for(unsigned i=0;i<2;++i)if(!(n.exposure[i]>=0 && n.exposure[i]<N::notice) ||
     (n.exposure[i] && (n.Home() || (n.alarm&(1u<<i)))))return false;
  n.light=n.lit?1.f:0.f;
  return true;
}
}
