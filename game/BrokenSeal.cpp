#include "game/Simulation.h"
#include <algorithm>
#include <cmath>
#include <istream>
#include <ostream>

namespace rpg {
namespace {
using R=BrokenSeal;
using P=R::Phase;
using O=WatchOrder;
float Range(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
}
void Simulation::DescribeRaid(GateWatch& v) const {
  auto& r=v.raid;
  const auto close=[&](Vec2 p){return Range(player_,p)<=R::inspect && HasLineOfSight(player_,p);};
  r.nearScout=close(R::scout);
  r.nearPress=r.Searching() && !r.Seal() && close(R::press);
  r.nearCache=r.Searching() && !r.wick && r.tracks==3 && close(R::cache);
  r.goal=r.Searching()?(r.Both()?player_:r.SearchGoal()):r.Marching()?r.Site():R::scout;
  if(r.Fighting()) {
    r.goal=r.Site();
    for(unsigned i=0;i<r.Count();++i)if(watchActors_[i].health>0) {
      r.goal=watchActors_[i].position;
      break;
    }
    if(!r.west)for(unsigned i=0;i<2;++i)if(r.Armed(i)) {
      r.goal=r.Device(i);
      if(close(r.Device(i)))r.nearFuse=int(i);
      // The next fuse takes priority unless the player can reach the other one now.
      if(r.nearFuse>=0 || (!i && (!r.Armed(1) || !close(r.Device(1)))))break;
    }
  }
  r.distance=Range(player_,r.goal);
}

void Simulation::OrderRaid(WatchOrder order) {
  const auto v=Watch().raid;
  auto& r=watch_.raid;
  if(!watch_.night.Home() || r.Paid())return;
  if(order==O::Investigate) {
    if(!r.Waiting() || !v.nearScout || !CanTakeCoach())return;
    r.phase=P::Search;
    message_="Find the broken seal by the cart or follow the soot south of the stall.";
  } else if(order==O::Trace && r.Active()) {
    // Resume tracking without changing the lead or the committed battle.
  } else if(!r.Searching())return;
  else if(order==O::SealLead && !r.Seal())r.trail=false;
  else if(order==O::TrackLead && !r.wick)r.trail=true;
  else if(TurnSeal(order)) {
    if(!v.nearPress || !CanTakeCoach())return;
    auto& ring=r.ring[int(order)-int(O::OuterRing)];
    ring=(ring+1)%6;
    if(!r.Seal()) {
      EmitVisual(CombatVisualKind::UiClick,R::press,1,0);
      return;
    }
    r.trail=!r.wick;
    EmitVisual(CombatVisualKind::WatchCut,R::press,1,0);
    message_="Seal restored. The captain rides west. His pass can divert the yard sentry.";
  } else if((order==O::WestRoad && r.Seal()) || (order==O::EastYard && r.wick)) {
    if(!CanTakeCoach() || Range(player_,WorldMap::spawn)>21.f)return;
    r.west=order==O::WestRoad;
    r.phase=P::Approach;
    message_=r.west?"Draw the captain onto the blue snares.":"Cut both fuses with E before the powder catches.";
  } else return;
  watch_.tracking=true;
  trackedHunt_=-1;
}

bool Simulation::RaidInteraction() {
  const auto v=Watch().raid;
  auto& r=watch_.raid;
  if(v.nearScout && r.Waiting()) {
    OrderRaid(O::Investigate);
    return true;
  }
  if(v.nearScout && r.Report()) {
    if(!CanTakeCoach()){message_="Return to the scout when the road is safe.";return true;}
    const auto old=Level();
    r.phase=P::Paid;
    watch_.tracking=false;
    gold_+=r.Reward();
    Emit(FeedbackKind::Experience,player_,R::xp);
    EmitVisual(CombatVisualKind::WatchPaid,R::scout,1.3f,0);
    RestoreForLevel(old);
    message_=r.west?"The captain's seal now belongs to Dawnwatch.":"The fire raiser is dead. The watch takes the yard.";
    return true;
  }
  if(v.nearPress) {
    message_="Turn the three rings until their notches meet at the top.";
    return true;
  }
  if(v.nearCache && CanTakeCoach()) {
    r.wick=true;r.trail=false;
    watch_.tracking=true;trackedHunt_=-1;
    EmitVisual(CombatVisualKind::ReserveReady,R::cache,.9f,0);
    message_="Stolen powder. The cord makes a second snare or leads to the east yard.";
    return true;
  }
  if(v.nearFuse>=0) {
    if(!Grounded() || Dashing() || Attacking() || CastingRecovery() || Channeling()) {
      message_="Finish your attack before cutting the fuse.";
      return true;
    }
    r.saved|=1u<<v.nearFuse;
    r.pulse[v.nearFuse]=1;
    EmitVisual(CombatVisualKind::WatchCut,r.Device(v.nearFuse),.75f,0);
    message_="Fuse cut. Cargo secured.";
    return true;
  }
  return false;
}

void Simulation::PlaceRaider(unsigned i) {
  auto& e=watchActors_[i];
  const bool west=watch_.raid.west;
  e=Enemy{};
  e.id=west?R::captain:i?R::knife:R::torch;
  e.kind=west?EnemyKind::Captain:i?EnemyKind::Raider:EnemyKind::Wraith;
  e.rank=west?1:0;
  e.position=e.home=west?Vec2{-8.25f,-29.5f}:i?Vec2{9.4f,-27.8f}:Vec2{7.7f,-29.2f};
  e.health=e.MaxHealth();
}

void Simulation::AdvanceRaid(float dt) {
  auto& r=watch_.raid;
  for(float& timer:r.pulse)timer=std::max(0.f,timer-dt);
  if(health_<=0)return;
  if(r.Searching() && r.tracks<3 && Grounded()) {
    const auto mark=r.TrailGoal();
    if(Range(player_,mark)<1.65f && HasLineOfSight(player_,mark)) {
      ++r.tracks;r.trail=true;
      EmitVisual(CombatVisualKind::WatchCut,mark,.25f,0);
      message_=r.tracks==3?"Search the chest at the end of the tracks.":"Soot on the road. Follow the next boot print.";
    }
  }
  if(r.Marching() && Range(player_,r.Site())<=R::trigger && HasLineOfSight(player_,r.Site())) {
    r.phase=P::Battle;
    for(unsigned i=0;i<r.Count();++i)PlaceRaider(i);
    EmitVisual(CombatVisualKind::WatchArrival,r.Site(),1,0);
    message_=r.west?"The captain has arrived. Lure him into a snare!":"The fuses are lit! Press E beside each keg.";
  }
  if(!r.Fighting())return;
  if(r.west) {
    auto& e=watchActors_[0];
    for(unsigned i=0;i<2;++i)if(r.Armed(i) && e.health>0 && e.state==EnemyState::Pursuing &&
        Range(e.position,r.Device(i))<=R::snare) {
      r.spent|=1u<<i;r.pulse[i]=1;
      // A trap opens a combat window. The finishing blow remains the player's.
      e.windup=0;e.stunned=2.7f;e.exposed=4.f;e.movementSpeed=0;
      e.attackCooldown=.8f;
      const float loss=std::min(64.f,std::max(0.f,e.health-1));
      e.health-=loss;e.hitFlash=.25f;
      Emit(FeedbackKind::Damage,e.position,int(loss));
      EmitVisual(CombatVisualKind::ConvoyBlock,e.position,1.1f,e.facing);
      message_="Snare sprung! Strike while the captain is exposed.";
    }
  } else {
    r.clock=std::min(R::Fuse(1),r.clock+dt);
    for(unsigned i=0;i<2;++i)if(r.Armed(i) && r.clock>=R::Fuse(i)) {
      r.spent|=1u<<i;r.pulse[i]=1;
      const auto p=r.Device(i);
      EmitVisual(CombatVisualKind::ConvoyHit,p,.65f,0);
      if(Range(player_,p)<=R::blast && HasLineOfSight(p,player_))
        DamagePlayer(26.f,std::atan2(player_.x-p.x,player_.z-p.z),dt,R::torch,nullptr);
      if(health_<=0)return;
      message_="Powder blast! The cargo is lost.";
    }
    if((r.spent|r.saved)!=3)return;
  }
  for(unsigned i=0;i<r.Count();++i)if(watchActors_[i].health>0)return;
  r.phase=P::Report;
  EmitVisual(CombatVisualKind::ReserveReady,r.Site(),1,0);
  message_="Road secured. Report to the wounded scout in Dawnwatch.";
}

void Simulation::SaveRaid(std::ostream& out)const {
  const auto& r=watch_.raid;
  out<<"SEAL "<<int(r.phase)<<' '<<r.ring[0]<<' '<<r.ring[1]<<' '<<r.ring[2]<<' '
     <<r.tracks<<' '<<r.wick<<' '<<r.trail<<' '<<r.west<<' '<<r.spent<<' '<<r.saved<<' '<<r.clock<<'\n';
}
bool Simulation::LoadRaid(std::istream& in) {
  auto& r=watch_.raid;
  int phase=0;
  std::string tag;
  if(!(in>>tag>>phase>>r.ring[0]>>r.ring[1]>>r.ring[2]>>r.tracks>>r.wick>>r.trail>>
        r.west>>r.spent>>r.saved>>r.clock) || tag!="SEAL" || phase<1 || phase>int(P::Paid))return false;
  r.phase=P(phase);
  for(auto ring:r.ring)if(ring>=6)return false;
  if(r.tracks>3 || (r.wick && r.tracks!=3) || (r.trail && r.wick) ||
      (!r.trail && r.Seal() && !r.wick) || r.saved>3 || r.spent>3 || (r.saved&r.spent) ||
      !(r.clock>=0 && r.clock<=R::Fuse(1)))return false;
  if(r.Searching() && r.west)return false;
  if(!r.Searching() && !(r.west?r.Seal():r.wick))return false;
  if(r.Searching() || r.Marching())return !(r.saved || r.spent || r.clock);
  if(r.west)return !r.saved && !r.clock && (r.wick || !(r.spent&2));
  for(unsigned i=0;i<2;++i) {
    if(r.spent&(1u<<i)) {if(r.clock<R::Fuse(i))return false;}
    else if(r.Armed(i) && (r.clock>=R::Fuse(i) || !r.Fighting()))return false;
  }
  return true;
}
}
