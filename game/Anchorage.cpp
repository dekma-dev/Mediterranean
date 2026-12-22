#include "game/Simulation.h"
#include <istream>
#include <ostream>

namespace rpg {
namespace {
using A=Anchorage;
using S=A::Stage;
using K=CombatVisualKind;
}

void Simulation::DescribeHarbour(GateWatch& w)const {
  auto& a=w.harbour;
  a.inside=w.toll.Deal();
  a.manifest=unsigned(w.toll.proof);
  a.nearby=A::Dist(player_,A::centre)<=17 || A::Dist(player_,A::doors[1])<=15;
  if(a.stage==S::Board)a.goal=a.inside?A::sentry:A::registerDesk;
  if(a.stage==S::Holds)a.goal=A::doors[a.Hold()];
  if(a.Timed())a.goal=A::Hatch(a.freed==1 || (!a.freed && player_.x>A::centre.x));
  if(a.stage==S::Rally)a.goal=A::wheel;
  if(a.Fighting())a.goal=a.Shield()?A::anchors[a.Chain(a.Mark(player_))]:watchActors_[0].position;
  if(a.stage>=S::Rescued)a.goal=A::skiff;
  a.distance=A::Dist(player_,a.goal);
  a.here=a.distance<=A::reach && HasLineOfSight(player_,a.goal);
}

void Simulation::SailToAnchorage() {
  auto& a=watch_.harbour;
  if(!watch_.toll.Paid() || !CanTakeCoach() || a.Paid())return;
  const auto w=Watch();
  if(!(w.atVillage || w.toll.nearby || w.convoy.atCart || w.mill.atLea))return;
  if(a.Offer())a.stage=S::Board;
  player_=A::pier;facing_=0;StopMovement();frostSeconds_=0;
  target_=friendlyTarget_=-1;feedback_.clear();lootReport_={};
  watch_.tracking=true;trackedHunt_=-1;
  message_=a.stage!=S::Board?"Back on the pier. Finish the rescue.":
    w.toll.Deal()?"Give Orsen's password to the sentry on the right.":"Read the court inventory at the desk on the left.";
}

void Simulation::PlaceCorsair() {
  auto& e=watchActors_[0];e=Enemy{};
  e.id=A::captain;e.kind=EnemyKind::Captain;e.rank=7;
  e.position=e.home=A::centre;e.facing=3.14159f;
  e.health=e.MaxHealth();e.state=EnemyState::Pursuing;
}

bool Simulation::HarbourInteraction() {
  auto& a=watch_.harbour;
  if(!a.Active())return false;
  if(a.Fighting())return true;
  const auto v=Watch().harbour;
  const auto nearest=v.Closest(player_);
  const auto door=A::doors[nearest];
  const bool hatch=a.stage==S::Holds || a.Timed();
  if(hatch?(A::Dist(player_,door)>A::reach || !HasLineOfSight(player_,door)):!v.here)return a.Timed();
  if(a.Timed()) {
    if(!Grounded() || Dashing() || Attacking() || Channeling() || health_<=0)return true;
  } else if(!CanTakeCoach()) {
    message_="Finish your action and leave combat first.";return true;
  }
  if(a.stage==S::Board) {
    a.stage=v.inside?S::Transfer:S::Holds;
    EmitVisual(v.inside?K::MusterHorn:K::FocusingGlass,v.goal,1.3f,0);
    message_=v.inside?"The sentry is away. Cut both outer ropes before the transfer!":"The docket lists two holds in order. Match the brass marks on the hatches.";
  } else if(hatch) {
    if(a.Timed()) {
      if(nearest==1){message_="Only the two outer ropes hold the cage.";return true;}
      const unsigned bit=nearest==0?1:2;
      if(a.freed&bit)return true;
      a.run[bit==1?0:1]=1;
      a.freed|=bit;
    } else {
      if(nearest!=v.Hold()) {
        EmitVisual(K::BarrierHit,door,.95f,0);
        message_="Wrong hatch. Check the next number on the inventory.";return true;
      }
      a.run[a.freed?1:0]=1;
      a.freed=a.freed?3:1;
    }
    EmitVisual(K::WatchCut,door,1.3f,0);
    if(a.freed==3) {
      a.stage=S::Rally;a.clock=0;
      message_="Both gunners are free. Ring the ship's bell at the wheel.";
    } else message_=v.inside?"One rope left. Cross the deck now!":"First gunner free. Open the second numbered hold.";
  } else if(a.stage==S::Rally) {
    a.stage=S::Duel;target_=friendlyTarget_=-1;PlaceCorsair();
    EmitVisual(K::WatchAlarm,A::wheel,1.5f,0);
    message_="Draw the mortar onto a chain. Leave the circle once it locks.";
  } else if(a.stage==S::Rescued) {
    const int level=Level();
    a.stage=S::Paid;a.launch=1;a.embark=0;watch_.tracking=false;gold_+=a.Reward();
    Emit(FeedbackKind::Experience,player_,A::xp);RestoreForLevel(level);
    EmitVisual(K::WatchPaid,A::skiff,1.4f,0);
    message_=v.inside?"The gunners sail free. Orsen names the lighthouse keeper.":"The gunners sail free. The manifest bears the lighthouse seal.";
    return true;
  } else return false;
  watch_.tracking=true;trackedHunt_=-1;return true;
}

// Advance precisely to the lock or impact. A player can move after lock and
// the reticle, both damage checks and the replay will still agree.
void Simulation::AdvanceMortar(float dt,float tail,Vec2 hero) {
  auto& a=watch_.harbour;
  a.clock+=dt;
  if(a.Boundary()>.000001f)return;
  if(!a.locked) {
    a.aim=hero;a.locked=true;
    EmitVisual(K::FocusingGlass,hero,1,0,0,tail);
    return;
  }
  auto& captain=watchActors_[0];
  const auto mark=a.aim;
  a.scorch=mark;a.paired=!a.Shield();a.hit=0;a.flash=1;
  const bool danger=A::InsideBlast(hero,mark) || (a.paired && A::InsideBlast(hero,A::Mirror(mark)));
  EmitVisual(K::GateImpact,mark,1.65f,0,0,tail);
  if(a.paired)EmitVisual(K::GateImpact,A::Mirror(mark),1.55f,0,0,tail);
  if(a.OnChain(mark)) {
    a.hit=1u<<a.Chain(mark);a.broken|=a.hit;
    // Each gunner fires through one broken link, even while the other
    // mooring still protects Runa against direct attacks.
    a.gunTarget=captain.position;
    captain.health-=A::cannonDamage;
    Emit(FeedbackKind::Damage,captain.position,A::cannonDamage);
    captain.stunned=2.35f;captain.windup=0;captain.exposed=4;
    EmitVisual(K::BallistaShot,captain.position,2.2f,0,0,tail);
    message_=a.Shield()?"One chain shattered. Lead the next shell to the other ring.":
      "Both chains shattered. Strike Captain Runa and dodge the twin shells!";
  }
  if(a.paired && (A::InsideBlast(captain.position,mark) || A::InsideBlast(captain.position,A::Mirror(mark)))) {
    captain.stunned=1.5f;captain.windup=0;captain.exposed=2.7f;
    Emit(FeedbackKind::Interrupt,captain.position);
  }
  a.clock=0;a.locked=false;a.aim={};
  if(danger) {
    a.faults=std::min(3u,a.faults+1);
    DamagePlayer(43,0,tail,A::captain,nullptr);
    message_="Mortar hit! Dodge as soon as the target turns red.";
  }
}

void Simulation::AdvanceHarbour(float dt) {
  auto& a=watch_.harbour;
  a.flash=std::max(0.f,a.flash-dt*1.37f);
  for(auto& walk:a.run)walk=std::max(0.f,walk-dt/3.4f);
  a.launch=std::max(0.f,a.launch-dt/6.5f);
  a.embark=std::max(0.f,a.embark-dt/1.68f);
  if(a.Timed()) {
    a.clock+=dt;
    if(a.clock>=A::transfer || health_<=0 || A::Dist(player_,A::doors[1])>17) {
      a.stage=S::Board;a.clock=0;a.freed=0;a.faults=std::min(3u,a.faults+1);
      message_="The sentry returned. Use the password again to restart the diversion.";
    }
  }
  if(!a.Fighting())return;
  const bool win=watchActors_[0].health<=0 && health_>0;
  if(!win && health_>0 && A::Dist(player_,A::centre)<=A::radius)return;
  if(attackTarget_==A::captain)CancelAttack();
  target_=friendlyTarget_=-1;
  a.clock=a.flash=0;a.aim={};a.locked=false;a.broken=0;
  a.stage=win?S::Rescued:S::Rally;
  if(win) {
    a.embark=1;
    EmitVisual(K::WatchArrival,A::skiff,1.4f,0);
    message_="The deck is clear. Launch the rescue skiff at the bow.";
  } else if(health_>0)message_="The gunners are safe. Ring the bell to retry the boarding.";
}

void Simulation::SaveHarbour(std::ostream& out)const {
  const auto& a=watch_.harbour;
  out<<"ANCHOR "<<int(a.stage)<<' '<<a.freed<<' '<<a.broken<<' '<<a.faults<<' '<<a.clock<<' '
     <<a.locked<<' '<<a.aim.x<<' '<<a.aim.z<<'\n';
}
bool Simulation::LoadHarbour(std::istream& in) {
  auto& a=watch_.harbour;
  int phase=0;std::string tag;
  if(!(in>>tag>>phase>>a.freed>>a.broken>>a.faults>>a.clock>>a.locked>>a.aim.x>>a.aim.z) ||
     tag!="ANCHOR" || phase<1 || phase>int(S::Paid) || a.faults>3 || a.broken>3 ||
     !std::isfinite(a.clock) || a.clock<0 || !std::isfinite(a.aim.x) || !std::isfinite(a.aim.z))return false;
  a.stage=S(phase);
  if(a.freed>3 || (a.freed==3)!=(a.stage>=S::Rally) || (a.stage==S::Board && a.freed) ||
    (a.stage==S::Holds && (watch_.toll.Deal() || a.freed>1)) ||
    (a.Timed() && !watch_.toll.Deal()) || (!a.Fighting() && (a.broken || a.locked)) ||
    (!a.locked && (a.aim.x!=0 || a.aim.z!=0)))return false;
  if(a.Fighting())return health_>0 && A::Dist(player_,A::centre)<=A::radius && a.clock<a.Interval() &&
      a.locked==(a.clock>=a.Track()-.000001f) && (!a.locked || A::Dist(a.aim,A::centre)<=A::radius+.001f);
  if(a.Timed())return health_>0 && A::Dist(player_,A::doors[1])<=17 && a.clock<A::transfer;
  return a.clock==0;
}
}
