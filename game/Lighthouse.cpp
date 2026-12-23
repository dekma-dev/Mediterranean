#include "game/Simulation.h"
#include <istream>
#include <ostream>

namespace rpg {
namespace {
using L=Lighthouse;
using S=L::Stage;
using K=CombatVisualKind;
}

void Simulation::DescribeLight(GateWatch& w)const {
  auto& l=w.light;
  l.witness=w.toll.Deal();
  l.signal=(unsigned(w.toll.proof)+1)%3;
  l.nearby=WorldMap::Offshore(player_);
  switch(l.stage) {
    case S::Search:l.goal=l.witness?L::crew[l.signal]:L::store;break;
    case S::Repair:l.goal=l.Socket();break;
    case S::Ready:case S::Guide:case S::Landing:l.goal=L::console;break;
    case S::Duel:l.goal=l.Safe();break;
    case S::Papers:case S::Paid:l.goal=L::book;break;
    default:break;
  }
  l.distance=L::Dist(player_,l.goal);
  l.here=l.nearby && l.distance<=L::reach && HasLineOfSight(player_,l.goal);
  if(l.stage==S::Search && l.witness && l.Contact(player_)!=l.signal)l.here=false;
}

void Simulation::OrderLight(WatchOrder order) {
  auto& l=watch_.light;
  if(!watch_.harbour.Paid() || !CanTakeCoach())return;
  const auto v=Watch();
  if(order==WatchOrder::Lightship) {
    if(v.light.nearby || !(v.atVillage || v.harbour.nearby || v.convoy.atCart || v.toll.nearby || v.mill.atLea))return;
    if(l.Offer())l.stage=S::Search;
    player_=L::pier;facing_=0;StopMovement();frostSeconds_=0;
    target_=friendlyTarget_=-1;feedback_.clear();lootReport_={};
    if(!l.Paid() || watch_.cutters.Active()){watch_.tracking=true;trackedHunt_=-1;}
    message_=l.stage!=S::Search?"The gunners land you at the lighthouse.":
      v.light.witness?"Orsen named a relief crew. Count the lamps above each post.":"The keeper was taken. Use the court seal on his store west of the tower.";
    return;
  }
  if(l.stage!=S::Papers || !v.light.here || (order!=WatchOrder::Publish && order!=WatchOrder::Decoy))return;
  const int level=Level();
  l.orders=order==WatchOrder::Publish?L::Orders::Publish:L::Orders::Decoy;
  l.stage=S::Paid;l.flash=1;watch_.tracking=false;gold_+=l.Reward();
  Emit(FeedbackKind::Experience,player_,L::xp);RestoreForLevel(level);
  EmitVisual(K::WatchPaid,L::book,1.5f,0);
  message_=l.orders==L::Orders::Publish?"The fleet has the true chart. The salt cutters will flee at dawn.":
    "The fleet sails in secret. The false signal lures the salt cutters to the reef.";
}

void Simulation::PlaceClerk() {
  auto& e=watchActors_[0];e=Enemy{};
  e.id=L::clerk;e.kind=EnemyKind::Captain;e.rank=7;
  e.position=e.home=L::centre;e.facing=0;
  e.health=e.MaxHealth();e.state=EnemyState::Pursuing;
}

bool Simulation::LightInteraction() {
  auto& l=watch_.light;
  if(!l.Active() || !WorldMap::Offshore(player_))return false;
  if(l.Fighting())return true;
  const auto v=Watch().light;
  if(!v.here) {
    if(l.stage==S::Search && v.witness && L::Dist(player_,L::crew[v.Contact(player_)])<=L::reach)
      message_="Wrong watch. Count the lamps in Orsen's testimony.";
    return true;
  }
  if(l.Guiding()) {
    if(l.voyage>0 || l.latch>0 || !Grounded() || Dashing() || Attacking() || Channeling() || health_<=0)return true;
    if(!l.Aligned()) {
      l.latch=.58f;l.faults=std::min(3u,l.faults+1);
      EmitVisual(K::BarrierHit,L::console,.9f,0);
      message_="The beam missed. Wait for the white line to enter the gold band.";
    } else {
      l.voyage=.0001f;
      EmitVisual(K::MusterHorn,L::console,1,0);
      message_="Signal received. The pilot is turning.";
    }
    return true;
  }
  if(!CanTakeCoach()) {message_="Finish your action and leave combat first.";return true;}
  switch(l.stage) {
    case S::Search:
      l.stage=S::Repair;
      EmitVisual(K::WatchCut,v.goal,1,0);
      message_=v.witness?"The relief keeper hands you the lens. Fit it on the east side.":
        "The seal opens the store. Fit the lens on the west side.";
      break;
    case S::Repair:
      l.stage=S::Ready;
      EmitVisual(K::HammerBrace,v.goal,1.5f,0);
      message_="Light restored. Turn the wheel on the north parapet.";
      break;
    case S::Ready:
      l.stage=S::Guide;
      EmitVisual(K::FocusingGlass,L::console,1,0);
      message_="Press E when the beam crosses the marked buoy. Guide the ship through three turns.";
      break;
    case S::Landing:
      l.stage=S::Duel;target_=friendlyTarget_=-1;PlaceClerk();
      EmitVisual(K::WatchAlarm,L::centre,1.5f,0);
      message_="Veyr falsified the charts! Catch the light inside the gold circle twice to break his mirrors.";
      break;
    case S::Papers:message_="Open F8 at the chart table. Choose the fleet signal.";return true;
    default:return true;
  }
  watch_.tracking=true;trackedHunt_=-1;return true;
}

void Simulation::AdvanceLens(float dt,float tail,Vec2 hero) {
  auto& l=watch_.light;
  l.clock+=dt;
  if(l.Remaining()>.000001f)return;
  auto& e=watchActors_[0];
  const auto spot=l.Safe();
  l.deflected=L::Dist(hero,spot)<=L::rune;
  l.clock=0;l.pulses=(l.pulses+1)%4;l.flash=1;
  EmitVisual(l.deflected?K::PrayerWard:K::GateImpact,spot,1.65f,0,0,tail);
  if(l.deflected) {
    e.stunned=2.45f;e.exposed=3.5f;e.windup=0;
    if(l.Shield()) {
      ++l.shards;e.health-=L::reflected;
      Emit(FeedbackKind::Damage,e.position,L::reflected);
      message_=l.Shield()?"First mirror broken. Move to the next pool of light!":"Both mirrors broken. Attack Veyr between pulses!";
    } else Emit(FeedbackKind::Interrupt,e.position);
    EmitVisual(K::BallistaShot,e.position,1.4f,0,0,tail);
  } else {
    l.faults=std::min(3u,l.faults+1);
    DamagePlayer(48,0,tail,L::clerk,nullptr);
    message_="Black tide! Stand in the marked circle when the beam arrives.";
  }
}

void Simulation::AdvanceLight(float dt) {
  auto& l=watch_.light;
  l.flash=std::max(0.f,l.flash-dt*(l.Paid()?.2f:1.5f));
  if(l.Guiding()) {
    if(health_<=0 || L::Dist(player_,L::console)>L::reach+.1f) {
      l.stage=S::Ready;l.clock=l.latch=l.voyage=0;
      message_="The pilot holds at the last buoy. Return to the wheel.";return;
    }
    if(l.voyage>0) {
      l.voyage+=dt;
      if(l.voyage>=L::transit) {
        l.voyage=0;++l.moored;
        if(l.moored==3) {
          l.stage=S::Landing;l.clock=0;
          EmitVisual(K::WatchArrival,L::console,1.5f,0);
          message_="The ship made port. Sound the bell to confront the chart forger.";
        } else message_="The pilot awaits the next flash.";
      }
    } else {
      l.clock=std::fmod(l.clock+dt,L::cycle);
      l.latch=std::max(0.f,l.latch-dt);
    }
  }
  if(!l.Fighting())return;
  const bool win=watchActors_[0].health<=0 && health_>0;
  if(!win && health_>0 && L::Dist(player_,L::centre)<=L::radius)return;
  if(attackTarget_==L::clerk)CancelAttack();
  target_=friendlyTarget_=-1;
  l.shards=l.pulses=0;l.clock=l.flash=0;
  l.stage=win?S::Papers:S::Landing;
  if(win) {
    EmitVisual(K::WatchArrival,L::book,1.5f,0);
    message_="Veyr fell. Read the true and forged charts on the eastern table.";
  } else if(health_>0)message_="The ship is safe. Ring the bell to face Veyr again.";
}

void Simulation::SaveLight(std::ostream& out)const {
  const auto& l=watch_.light;
  out<<"LIGHT "<<int(l.stage)<<' '<<int(l.orders)<<' '<<l.moored<<' '<<l.faults<<' '<<l.pulses<<' '
     <<l.shards<<' '<<l.clock<<' '<<l.voyage<<' '<<l.latch<<'\n';
}
bool Simulation::LoadLight(std::istream& in) {
  auto& l=watch_.light;std::string tag;int stage=0,order=0;
  if(!(in>>tag>>stage>>order>>l.moored>>l.faults>>l.pulses>>l.shards>>l.clock>>l.voyage>>l.latch) ||
    tag!="LIGHT" || stage<1 || stage>int(S::Paid) || order<0 || order>2 || l.moored>3 ||
    l.faults>3 || l.pulses>3 || l.shards>2 || !std::isfinite(l.clock) || l.clock<0 ||
    !std::isfinite(l.voyage) || !std::isfinite(l.latch))return false;
  l.stage=S(stage);l.orders=L::Orders(order);
  if(l.Paid()!=(order!=0) || (l.moored==3)!=(l.stage>=S::Landing) ||
     (l.stage<S::Ready && (l.moored || l.faults)) || (!l.Fighting() && (l.shards || l.pulses)) ||
     (!l.Guiding() && (l.latch || l.voyage)))return false;
  if(l.Fighting())return health_>0 && L::Dist(player_,L::centre)<=L::radius && l.Remaining()>0;
  if(l.Guiding() && l.voyage>0) {
    const float atLock=-L::arc*std::cos(2*L::pi*l.clock/L::cycle);
    if(std::abs(atLock-l.Bearing())>L::aperture+.00001f)return false;
  }
  if(l.Guiding())return health_>0 && L::Dist(player_,L::console)<=L::reach+.1f && l.clock<L::cycle &&
    l.latch>=0 && l.latch<=.58f && l.voyage>=0 && l.voyage<L::transit && !(l.voyage && l.latch);
  return l.clock==0;
}
}
