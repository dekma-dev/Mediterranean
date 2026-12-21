#include "game/Simulation.h"
#include <algorithm>
#include <istream>
#include <ostream>

namespace rpg {
namespace {
using B=AfterBell;
using K=CombatVisualKind;
using P=B::Phase;
float Dist(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
}

void Simulation::DescribeAfterBell(GateWatch& view) const {
  auto& b=view.after;
  b.wood=view.defence.wall<B::threshold;
  const auto close=[&](Vec2 p){return Dist(player_,p)<=B::reach && HasLineOfSight(player_,p);};
  b.atBoss=close(b.Boss());
  b.atWater=close(B::cistern);
  b.atMill=Dist(player_,B::mill)<5;
  b.goal=b.Boss();
  if(b.Paid() && !b.cargo.Done()) {
    DescribeTimber(b.cargo);
    b.goal=b.cargo.pulling?TimberRun::dock:b.cargo.cart;
  } else if(b.Working() && b.wood) {
    for(int i=0;i<2;++i) {
      if(close(B::pier[i]))b.nearPier=i;
      if(close(B::wreck[i]))b.nearWreck=i;
    }
    const auto nearest=[&](const Vec2* p,unsigned done) {
      return (done&1) || (!(done&2) && Dist(player_,p[1])<Dist(player_,p[0]))?p[1]:p[0];
    };
    if(b.Hauling())b.goal=B::pier[b.tow];
    else if(b.water)b.goal=nearest(B::pier,b.wet);
    else if(b.wet!=3)b.goal=B::cistern;
    else b.goal=nearest(B::wreck,b.braced);
  } else if(b.Working()) {
    b.goal=b.Lens();
    b.atLens=close(b.goal);
    if(b.lit<3) {
      const auto p=b.Lens();
      b.yaw=b.aiming?std::atan2(player_.x-p.x,player_.z-p.z):B::Heading(b.lit)+1.2f;
      const float distance=Dist(player_,p);
      b.aligned=b.aiming && distance>=1.02f && distance<=B::focusRadius &&
         std::cos(b.yaw-B::Heading(b.lit))>=.975f;
      if(b.aiming)b.goal=B::Seat(b.lit);
    }
  }
  b.range=Dist(player_,b.goal);
}

void Simulation::OrderAfterBell(WatchOrder order) {
  const auto v=Watch();
  auto& b=watch_.after;
  if(!v.defence.Secured() || !CanTakeCoach())return;
  if(order==WatchOrder::JoinWork && v.after.atBoss && b.Offer()) {
    b.phase=P::Work;b.wood=v.after.wood;
    watch_.tracking=true;trackedHunt_=-1;
    message_=b.wood?"Fetch water at the trough. Put out both fires before hauling timber.":
      "Start at the brass lamp beyond the gate. Stand between it and the next lens.";
    EmitVisual(K::WatchCut,b.Boss(),1.1f,0);
    return;
  }
  if(!b.Paid())return;
  if(order==WatchOrder::Sawmill && v.atVillage) {
    player_=B::mill;facing_=3.14f;
    message_="Timber road. Boris is by the sawmill. F8 returns you to the village.";
  } else if(order==WatchOrder::MillHome && v.after.atMill) {
    player_=WorldMap::spawn;facing_=3.14f;
    message_="Back at Dawnwatch. The gate remembers your progress.";
  } else return;
  StopMovement();frostSeconds_=0;target_=friendlyTarget_=-1;
  feedback_.clear();lootReport_={};
}

void Simulation::DescribeTimber(TimberRun& v) const {
  v.nearCart=TimberRun::InValley(player_) && Dist(player_,v.cart)<=TimberRun::rope && HasLineOfSight(player_,v.cart);
  v.nearDock=Dist(player_,WorldMap::spawn)<=8.f && Dist(player_,v.dock)<=2.18f && Dist(v.cart,v.dock)<3.15f;
  for(int i=0;i<2;++i)
    if(!v.Loaded(i) && Dist(player_,v.crate[i])<=2.34f && HasLineOfSight(player_,v.crate[i]))v.pickup=i;
}

bool Simulation::TimberInteraction(const TimberRun& v) {
  auto& cargo=watch_.after.cargo;
  if(v.Done())return false;
  if(!v.pulling) {
    if(!v.nearCart)return false;
    if(!CanTakeCoach()){message_="Finish your action before loading.";return true;}
    cargo.phase=TimberRun::Phase::Road;
    cargo.pulling=true;
    watch_.tracking=true;trackedHunt_=-1;
    EmitVisual(K::WatchCut,cargo.cart,1,0);
    message_="Tow the cart through the gate. Pick up lost crates with E for extra pay.";
    return true;
  }
  if(!Grounded() || Attacking() || Dashing() || CastingRecovery() || care_.Threatened())return true;
  if(v.nearDock) {
    cargo.pulling=false;
    cargo.phase=TimberRun::Phase::Done;
    watch_.tracking=false;
    gold_+=v.Fare();
    EmitVisual(K::WatchPaid,TimberRun::dock,1.34f,0);
    message_=v.Count()==2?"All the timber and both crates delivered. Full wages paid.":"The village has its timber. The watch paid for your load.";
  } else if(v.pickup>=0) {
    cargo.boxes|=1u<<v.pickup;
    EmitVisual(K::ReserveReady,v.cart,1.5f,0);
    message_=v.Count()==0?"Crate secured. One more lies along the road.":"Both crates secured. Take the load through the gate.";
  } else {
    cargo.pulling=false;
    message_="Cart parked. Use E beside it to continue.";
  }
  return true;
}

void Simulation::PullTimber() {
  auto& cargo=watch_.after.cargo;
  const auto park=[&] {
    cargo.pulling=false;
    message_="Cart stopped. Return to the road and hitch it again with E.";
  };
  if(!TimberRun::InValley(player_)){park();return;}
  const Vec2 p=cargo.cart;
  const float d=Dist(p,player_);
  if(d<=TimberRun::rope)return;
  const float k=TimberRun::rope/d;
  // Slide the axle along a glancing obstacle. A blocked drawbar still
  // releases instead of stretching or pulling the bed through the trunk.
  const Vec2 q=map_.MoveAndSlide(p,{(player_.x-p.x)*(1-k),(player_.z-p.z)*(1-k)},TimberRun::radius);
  if(TimberRun::InValley(q) && Dist(q,player_)<=2.82f && HasLineOfSight(q,player_)) {
    const float next=cargo.odometer+Dist(p,q);
    // Two uneven contacts per wheel revolution, never a timer while parked.
    constexpr float halfTurn=3.14159265f*.539f*.8f;
    if(int(next/halfTurn)!=int(cargo.odometer/halfTurn))EmitVisual(K::Axle,q,.43f,cargo.yaw);
    cargo.odometer=std::fmod(next,4096.f);
    cargo.yaw=std::atan2(player_.x-q.x,player_.z-q.z);
    cargo.cart=q;
  } else if(d>2.82f)park();
}

bool Simulation::AfterBellInteraction() {
  const auto v=Watch().after;
  auto& b=watch_.after;
  if(v.Paid())return TimberInteraction(v.cargo);
  if(v.atBoss && (v.Offer() || v.Report())) {
    if(!CanTakeCoach()){message_="Finish your action before speaking.";return true;}
    if(v.Offer()){OrderAfterBell(WatchOrder::JoinWork);return true;}
    const auto before=Level();
    b.phase=P::Paid;
    watch_.tracking=false;
    gold_+=B::gold;
    Emit(FeedbackKind::Experience,player_,B::xp);
    EmitVisual(K::WatchPaid,b.Boss(),1.4f,0);
    RestoreForLevel(before);
    message_="The timber road is open. F8 now takes you to the sawmill.";
    return true;
  }
  if(!v.Working())return false;
  if(v.Busy()) {
    if(v.aiming) {b.Release();message_="Lamp released. The lit lamps stay on.";return true;}
    const int side=v.nearPier;
    if(side<0)return false;
    if(!Grounded() || Attacking() || Dashing() || CastingRecovery() || care_.Threatened())return true;
    if(v.water) {
      if(v.Cold(side)){message_="This post is cold. Take the water across the road.";return true;}
      b.wet|=1u<<side;
      EmitVisual(K::Quench,B::pier[side],1.7f,0);
      message_=b.wet==3?"Both posts are cold. Salvage the two ram beams.":"One fire left. Refill the bucket at the trough.";
    } else {
      if(unsigned(side)!=v.tow){message_="This timber fits the other side.";return true;}
      if(Dist(b.sled,B::pier[side])>3.18f) {
        message_="Pull the beam closer to the post.";return true;
      }
      b.braced|=1u<<side;
      EmitVisual(K::HammerBrace,B::pier[side],.98f,0);
      if(b.braced==3){b.phase=P::Report;message_="Both braces are fast. Report to the carpenter.";}
      else message_="The first brace is set. Recover the other beam.";
    }
    b.pulse=1;b.splash=B::pier[side];b.Release();return true;
  }
  if(!CanTakeCoach())return false;
  if(v.wood) {
    if(v.atWater && b.wet!=3) {
      b.water=true;
      message_="Walk the bucket to a burning post. Jumping spills it.";
      EmitVisual(K::FillPail,B::cistern,1,0);return true;
    }
    if(v.nearWreck>=0 && !v.Tied(v.nearWreck)) {
      if(b.wet!=3){message_="Extinguish both fires before moving the timber.";return true;}
      b.tow=unsigned(v.nearWreck);b.sled=B::wreck[b.tow];
      message_="Pull the beam to the matching post. Jump to undo the hitch.";
      EmitVisual(K::WatchCut,b.sled,.52f,0);return true;
    }
    return false;
  }
  if(!v.atLens)return false;
  if(b.lit==3) {
    b.phase=P::Report;b.pulse=1;b.splash=B::lamps[3];
    EmitVisual(K::ReserveReady,b.splash,1.34f,0);
    message_="The lockbox holds the sawmill pass. Take it back to the scout.";
  } else {
    b.aiming=true;
    message_="Move onto the gold mark and hold the beam steady.";
    EmitVisual(K::WatchCut,b.Lens(),1.45f,0);
  }
  return true;
}

void Simulation::AdvanceAfterBell(float dt) {
  auto& b=watch_.after;
  b.pulse=std::max(0.f,b.pulse-dt);
  if(!b.Busy())return;
  const auto drop=[&] {
    b.Release();
    if(health_>0)message_="Work interrupted. The last completed step is safe.";
  };
  if(health_<=0 || !Grounded() || Dashing() || Attacking() || damagedThisUpdate_ ||
     CastingRecovery() || Channeling() || sparring_ || care_.Threatened()) {
    drop();return;
  }
  if(b.cargo.pulling){PullTimber();return;}
  if(b.aiming) {
    if(Dist(player_,b.Lens())>B::focusRadius || !HasLineOfSight(player_,b.Lens())) {drop();return;}
    if(!Watch().after.aligned){b.focus=0;return;}
    b.focus+=dt;
    if(b.focus+1.e-6f<B::focusTime)return;
    ++b.lit;b.Release();b.pulse=1;b.splash=b.Lens();
    EmitVisual(K::FocusingGlass,B::lamps[b.lit-1],1.75f,0);
    message_=b.lit==3?"Follow the last beam to the lockbox.":"The beam caught. Go to the next lamp.";
    return;
  }
  if(Dist(player_,VillageDefence::rally)>18.f){drop();return;}
  if(!b.Hauling())return;
  // A slack rope can turn freely. A taut rope pulls the timber along the
  // walked route. Do not warp it through a tree or let a jam trap the hero.
  const float distance=Dist(player_,b.sled);
  if(distance<=B::lead)return;
  const float k=B::lead/distance;
  const Vec2 next{player_.x+(b.sled.x-player_.x)*k,player_.z+(b.sled.z-player_.z)*k};
  if(map_.CanTravel(b.sled,next,.36f) && HasLineOfSight(next,player_))b.sled=next;
  else if(distance>2.65f)drop();
}

void Simulation::SaveAfterBell(std::ostream& out) const {
  const auto& b=watch_.after;
  out<<"REBUILD "<<int(b.phase)<<' '<<b.wet<<' '<<b.braced<<' '<<b.water<<' '<<b.tow<<' '
     <<b.sled.x<<' '<<b.sled.z<<' '<<b.lit<<' '<<b.aiming<<' '<<b.focus<<'\n';
  const auto& c=b.cargo;
  if(c.Road() || c.Done())
    out<<"TIMBER "<<int(c.phase)<<' '<<c.cart.x<<' '<<c.cart.z<<' '<<c.yaw<<' '<<c.odometer<<' '<<c.pulling<<' '<<c.boxes<<'\n';
}
bool Simulation::LoadAfterBell(std::istream& in) {
  auto& b=watch_.after;
  std::string tag;int phase=0;
  if(!(in>>tag>>phase>>b.wet>>b.braced>>b.water>>b.tow>>b.sled.x>>b.sled.z>>b.lit>>b.aiming>>b.focus)
     || tag!="REBUILD" || phase<1 || phase>int(P::Paid) || b.wet>3 || b.braced>3 ||
     b.tow>B::none || b.lit>3 || !(b.focus>=0 && b.focus<B::focusTime))return false;
  b.phase=P(phase);
  b.wood=watch_.defence.wall<B::threshold;
  if(b.Busy() && (!b.Working() || health_<=0))return false;
  if(!b.Hauling() && (b.sled.x || b.sled.z))return false;
  if(b.wood) {
    if(b.lit || b.aiming || b.focus || (b.water && b.wet==3) || ((b.braced || b.Hauling()) && b.wet!=3) ||
       (b.braced==3)==b.Working() || (b.Busy() && Dist(player_,VillageDefence::rally)>18.001f))return false;
    if(b.Hauling() && (b.Tied(b.tow) || !(Dist(player_,b.sled)<=2.651f) || !map_.CanStand(b.sled,.36f)))return false;
  } else {
    if(b.water || b.wet || b.braced || b.Hauling() || (!b.Working() && b.lit!=3) ||
       (!b.aiming && b.focus) || (b.aiming && (b.lit==3 || Dist(player_,b.Lens())>B::focusRadius+.001f ||
         (b.focus && !Watch().after.aligned))))return false;
  }
  if(b.Paid()) {
    in>>std::ws;
    if(in.peek()=='T') {
      auto& c=b.cargo;
      int run=0;
      if(!(in>>tag>>run>>c.cart.x>>c.cart.z>>c.yaw>>c.odometer>>c.pulling>>c.boxes) ||
         tag!="TIMBER" || (run!=1 && run!=2) || c.boxes>3 || !(std::abs(c.yaw)<=3.142f) ||
         !(c.odometer>=0 && c.odometer<4096) || !TimberRun::InValley(c.cart) ||
         !map_.CanStand(c.cart,TimberRun::radius))return false;
      c.phase=TimberRun::Phase(run);
      if(c.Done() && (c.pulling || Dist(c.cart,c.dock)>3.151f))return false;
      if(c.pulling && (health_<=0 || !TimberRun::InValley(player_) || Dist(player_,c.cart)>2.821f))return false;
    }
  }
  return true;
}
}
