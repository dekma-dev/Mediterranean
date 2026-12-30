#include "game/Simulation.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace rpg {
namespace {
using W=GateWatch;
float Range(Vec2 a,Vec2 b) {return std::hypot(a.x-b.x,a.z-b.z);}
constexpr Vec2 posts[]{{20.35f,-56.72f},{21.63f,-59.62f},{20.55f,-51.45f}};
}

GateWatch Simulation::Watch() const {
  if(!WatchVisible())return {};
  auto v=watch_;
  if(health_<=0 && v.camp.home>=0)v.camp.canReturn=CampReturnSafe();
  if(v.bread.Flying())v.bread.canCatch=CanCatchGrain() && Range(player_,v.bread.Landing())<=v.bread.Radius(v.lanterns);
  if(v.Paid()) {v.fallen=v.rung?7:3;DescribeNorth(v);DescribeConvoy(v);DescribeCrossing(v);if(v.night.Home())DescribeRaid(v);if(v.raid.Paid())DescribeDefence(v);}
  if(v.defence.Secured())DescribeAfterBell(v);
  if(v.after.cargo.Done())DescribeVigil(v);
  if(v.vigil.Paid())DescribeWagon(v);
  if(v.wagon.Paid())DescribeFever(v);
  if(v.fever.Paid())DescribeQuay(v);
  if(v.quay.Paid())DescribeMill(v);
  if(v.mill.Paid())DescribeToll(v);
  if(v.toll.Paid())DescribeHarbour(v);
  if(v.harbour.Paid())DescribeLight(v);
  if(v.light.Paid())DescribeCutters(v);
  if(v.cutters.Paid())DescribeLedger(v);
  v.atVillage=Range(player_,WorldMap::spawn)<=8;
  v.atPass=Range(player_,W::bell)<=16;
  if(v.Posted()) {
    for(unsigned i=0;i<WatchCount();++i)if(watchActors_[i].health<=0)v.fallen|=1u<<i;
    const auto close=[&](Vec2 p){return Range(player_,p)<=2.15f && HasLineOfSight(player_,p);};
    v.nearBell=close(W::bell);
    v.nearLedger=close(W::ledger);
  }
  return v;
}
void Simulation::SetWatchActor(unsigned i) {
  auto& e=watchActors_[i];e=Enemy{};
  e.id=W::first+i;e.position=e.home=posts[i];
  e.kind=i==0?EnemyKind::Wraith:i==1?EnemyKind::Reaver:EnemyKind::Raider;
  e.rank=1;e.health=e.MaxHealth();
  e.facing=std::atan2(W::road.x-e.position.x,W::road.z-e.position.z);
}
bool Simulation::CanTakeCoach() const {
  return !watch_.camp.Busy() && CampSafe();
}
bool Simulation::CampSafe() const {
  if(Hunting() || watch_.OtherFieldWork())return false;
  return WatchVisible() && !sparring_ && health_>0 && Grounded() && questDialogue_==QuestId::None &&
    !care_.Threatened() && !care_.active && care_.wait<=0 && !Attacking() && !CastingRecovery() &&
    !Dashing() && !Channeling() && supplySite_<0 && courtChannelSite_<0 && watch_.work<=0 &&
    watch_.alarm<=0 && watch_.arrival<=0;
}
void Simulation::OrderWatch(WatchOrder order) {
  if(!WatchVisible() || sparring_ || health_<=0 || questDialogue_!=QuestId::None)return;
  const auto view=Watch();
  if(Hunting())return;
  if(order==WatchOrder::Rescue || order==WatchOrder::CallWolf || order==WatchOrder::RestWolf){OrderWolf(order);return;}
  if(order==WatchOrder::Hunt || order==WatchOrder::Tempest){HuntCoach(order==WatchOrder::Tempest);return;}
  if(order>=WatchOrder::Bread) {OrderBread(order);return;}
  if(order==WatchOrder::Lanterns) {
    if(view.atVillage)StartLanterns();
    return;
  }
  if(order==WatchOrder::Untrack) {watch_.tracking=false;return;}
  if(order==WatchOrder::TidePassage){SailToLedger();return;}
  if(order>=WatchOrder::Lightship){OrderLight(order);return;}
  if((view.inquest.Active() || view.cutters.Active() || view.light.Active()) && order==WatchOrder::Trace){watch_.tracking=true;trackedHunt_=-1;return;}
  if(order==WatchOrder::BlackSail){SailToAnchorage();return;}
  if(view.harbour.Active() && order==WatchOrder::Trace){watch_.tracking=true;trackedHunt_=-1;return;}
  if(order>=WatchOrder::TollRoad){OrderToll(order);return;}
  if(view.toll.Active() && order==WatchOrder::Trace){watch_.tracking=true;trackedHunt_=-1;return;}
  if(order>=WatchOrder::SaltRoad){OrderMill(order);return;}
  if(view.mill.Active() && order==WatchOrder::Trace){watch_.tracking=true;trackedHunt_=-1;return;}
  if(order>=WatchOrder::Chart){OrderQuay(order);return;}
  if(view.quay.Active() && order==WatchOrder::Trace){watch_.tracking=true;trackedHunt_=-1;return;}
  if(order>=WatchOrder::Manifest){OrderFever(order);return;}
  if(view.fever.Active() && order==WatchOrder::Trace){watch_.tracking=true;trackedHunt_=-1;return;}
  if(order>=WatchOrder::Bearings){OrderWagon(order);return;}
  if(view.wagon.Active() && order==WatchOrder::Trace){watch_.tracking=true;trackedHunt_=-1;return;}
  if(order>=WatchOrder::LampOil){OrderVigil(order);return;}
  if(view.vigil.Active() && order==WatchOrder::Trace){watch_.tracking=true;trackedHunt_=-1;return;}
  if(order>=WatchOrder::JoinWork){OrderAfterBell(order);return;}
  if(order>=WatchOrder::Muster){OrderDefence(order);return;}
  if((view.after.Active() || view.defence.Active()) && order==WatchOrder::Trace){watch_.tracking=true;trackedHunt_=-1;return;}
  if(order>=WatchOrder::Investigate || (order==WatchOrder::Trace && view.raid.Active())) {
    OrderRaid(order);return;
  }
  if(view.night.Active()) {
    if(order==WatchOrder::Trace){watch_.tracking=true;trackedHunt_=-1;}
    else if(order==WatchOrder::Rejoin)OrderCrossing(order);
    return;
  }
  if(order==WatchOrder::Night){OrderCrossing(order);return;}
  if(order==WatchOrder::Ridge || order==WatchOrder::Hollow || order==WatchOrder::Rejoin) {
    OrderConvoy(order);return;
  }
  if(view.convoy.Active() && order==WatchOrder::Trace) {
    watch_.tracking=true;trackedHunt_=-1;return;
  }
  // A lit signal opens the route permanently. Route these orders separately
  // so revisiting a post never restarts either encounter or replaces tracking.
  if(order==WatchOrder::Trail && view.Paid() && view.bread.phase==BreadRun::Phase::Pass) {
    // The ordinary western approach retires after collecting the ledger.
    // Reuse its safe landing without reposting the sentries or a new order.
    if(!view.atVillage || !CanTakeCoach())return;
    player_=W::trail;
    const auto oven=view.bread.Oven();
    facing_=std::atan2(oven.x-player_.x,oven.z-player_.z);
    message_="The bread coach has reached the watch oven.";
  } else if(view.north.paid) {
    const bool onward=order==WatchOrder::Infirmary && view.fever.atDriver && view.fever.phase==FeverWard::Phase::Patient;
    if(!CanTakeCoach() || !(onward || (view.cutters.Paid() && view.quay.atShore) || view.light.nearby || view.harbour.nearby || view.toll.nearby || (view.mill.nearby && view.mill.Active()) || (view.quay.Active() && (view.quay.atWreck || (view.quay.Report() && view.quay.atShore))) || view.atVillage || view.atPass || view.north.atRoad || (view.convoy.Paid() && view.convoy.atCart))) {
      message_="Travel from a watch post or Dawnwatch when safe.";return;
    }
    if(order==WatchOrder::Infirmary && view.convoy.Paid() && !view.convoy.atCart) {
      player_=ReliefConvoy::coach;facing_=.86f;
      message_=view.mill.Report() || view.mill.doses?"Field infirmary. Visit Lea at the cot.":view.fever.Active()?"Field infirmary. Find Lea at the cot east of the wagon.":"Field infirmary. Press E at the wagon to receive treatment.";
    } else if(order==WatchOrder::North && !view.north.atRoad) {
      player_=NorthRoad::meeting;facing_=-1.93f;
      message_="Northern outpost. The watch road is open.";
    } else if(order==WatchOrder::Road && !view.atPass) {
      player_=W::road;facing_=0;
      message_="South gate. The watch road is open.";
    } else if(order==WatchOrder::Home && !view.atVillage) {
      player_=WorldMap::spawn;facing_=0;
      message_="Back at Dawnwatch. The gate remembers your progress.";
    } else return;
  } else if(order==WatchOrder::North || order==WatchOrder::Trace) {OrderNorth(order);return;}
  else if(order==WatchOrder::Home) {
    if((!view.atPass && !view.north.atRoad) || view.stage==W::Stage::Available || !CanTakeCoach()) {
      message_="Leave the fight before taking the road home.";return;
    }
    player_=WorldMap::spawn;facing_=0;
    message_="Back at Dawnwatch. The gate remembers your progress.";
  } else {
    const bool coach=order==WatchOrder::Road || order==WatchOrder::Trail;
    if(view.Paid() || (!coach && order!=WatchOrder::Track))return;
    if(coach && (!view.atVillage || !CanTakeCoach())) {
      message_="The coach leaves from Dawnwatch outside combat.";return;
    }
    if(!view.Posted()) {
      if(!CanTakeCoach() || (!coach && view.atPass)) {
        message_="Take the contract outside the pass on safe ground.";return;
      }
      watch_.stage=W::Stage::Posted;
      for(unsigned i=0;i<2;++i)SetWatchActor(i);
      target_=friendlyTarget_=-1;
    }
    trackedHunt_=-1;
    watch_.tracking=true;
    message_="The silent bell. Recover the ledger at the south gate.";
    if(!coach)return;
    player_=order==WatchOrder::Trail?W::trail:W::road;
    facing_=order==WatchOrder::Trail?1.09f:0.f;
    message_=order==WatchOrder::Trail?"Stay behind the wall. Cut the rope with E.":"The lookout can call reinforcements. Break his sight.";
  }
  StopMovement();frostSeconds_=0;target_=friendlyTarget_=-1;
  feedback_.clear();lootReport_={};
}
Vec2 Simulation::WatchObjective() const {
  const auto v=Watch();
  if(v.inquest.Active())return v.inquest.goal;
  if(v.cutters.Active())return v.cutters.nearby?v.cutters.goal:(v.atVillage?WorldMap::spawn:Anchorage::skiff);
  if(v.light.Active())return v.light.nearby?v.light.goal:(v.atVillage?WorldMap::spawn:Anchorage::skiff);
  if(v.harbour.Active())return v.harbour.goal;
  if(v.toll.Active())return v.toll.goal;
  if(v.mill.Active())return v.mill.goal;
  if(v.quay.Active())return v.quay.goal;
  if(v.fever.Active())return v.fever.goal;
  if(v.wagon.Active())return v.wagon.goal;
  if(v.vigil.Active())return v.vigil.goal;
  if(v.after.Active())return v.after.goal;
  if(v.defence.Active())return v.defence.goal;
  if(v.raid.Active())return v.raid.goal;
  if(v.night.Active())return v.night.distance>NightCrossing::leadRange?v.night.Position():v.night.Ahead();
  if(v.convoy.Active())return v.convoy.Position();
  if(v.north.Active())return NorthObjective();
  if(v.Clear())return W::ledger;
  if(v.CanRing() && (!v.atPass || player_.x<19))return W::bell;
  for(unsigned i=0;i<WatchCount();++i)if(watchActors_[i].health>0)return watchActors_[i].position;
  return posts[2];
}
bool Simulation::WatchInteraction() {
  if(watch_.rescue.Active() && WatchVisible()){message_=watch_.rescue.Cue();return true;}
  if(Hunting() && TuskHunt::NearHorn(player_)){message_=watch_.hunt.Order();return true;}
  if(Hunting())return false;
  if(WatchVisible() && watch_.hunt.Won() && !watch_.rescue.Saved() && WolfRescue::Near(player_)) {
    if(CanTakeCoach() && !watch_.HuntConflict() && !rune_.call.pending)BeginRescue();
    else message_="Finish your action before freeing Iskra.";
    return true;
  }
  if(WatchVisible() && TuskHunt::NearHorn(player_)) {
    if(CanTakeCoach() && !watch_.HuntConflict() && !rune_.call.pending)CallTusker();
    else message_="Finish your action before sounding the horn.";
    return true;
  }
  if(WatchVisible() && !sparring_ && watch_.bread.Delivered() && TrailInteraction())return true;
  if(WatchVisible() && !sparring_ && watch_.bread.Reachable(player_) && BreadInteraction())return true;
  if(WatchVisible() && !sparring_ && watch_.lanterns.Near(player_) && LanternInteraction())return true;
  if(WatchVisible() && watch_.cutters.Paid() && LedgerInteraction())return true;
  if(WatchVisible() && watch_.light.Paid() && CutterInteraction())return true;
  if(WatchVisible() && watch_.harbour.Paid() && LightInteraction())return true;
  if(WatchVisible() && watch_.toll.Paid() && HarbourInteraction())return true;
  if(WatchVisible() && watch_.mill.Paid() && TollInteraction())return true;
  if(WatchVisible() && watch_.quay.Paid() && MillInteraction())return true;
  if(WatchVisible() && watch_.quay.Active() && QuayInteraction())return true;
  if(WatchVisible() && watch_.fever.Active() && FeverInteraction())return true;
  if(WatchVisible() && (watch_.wagon.Active() || watch_.wagon.Supplies()) && WagonInteraction())return true;
  if(WatchVisible() && watch_.vigil.Active() && VigilInteraction())return true;
  if(WatchVisible() && watch_.defence.Secured() && AfterBellInteraction())return true;
  if(WatchVisible() && watch_.defence.Active() && DefenceInteraction())return true;
  if(WatchVisible() && watch_.night.Home() && !watch_.raid.Paid() && RaidInteraction())return true;
  if(WatchVisible() && watch_.night.Active())return CrossingInteraction();
  if(WatchVisible() && watch_.convoy.Started())return ConvoyInteraction();
  if(WatchVisible() && watch_.north.Active())return SignalInteraction();
  if(!WatchVisible() || !watch_.Posted())return false;
  const auto v=Watch();
  if(v.Clear() && v.nearLedger) {
    if(!Grounded() || Attacking() || Dashing() || CastingRecovery()) {
      message_="Finish your action before taking the ledger.";return true;
    }
    const int level=Level();
    watch_.stage=W::Stage::Paid;watch_.tracking=false;
    gold_+=v.Reward();
    target_=friendlyTarget_=-1;
    Emit(FeedbackKind::Experience,player_,W::xp);
    EmitVisual(CombatVisualKind::WatchPaid,W::ledger,.85f,0);
    RestoreForLevel(level);
    message_=v.rung?"Ledger recovered. +40 XP, +15 gold. F8 for the return coach.":
      "Silent victory. +40 XP, +25 gold. F8 for the return coach.";
    return true;
  }
  if(v.nearBell && v.CanRing()) {
    if(!Grounded() || Dashing() || Attacking() || CastingRecovery()) {
      message_="Stand still to cut the bell rope.";return true;
    }
    if(watch_.work<=0) {
      care_.Stop();
      StopMovement();watch_.work=W::cutTime;
      message_="Cutting the rope. Stay still.";
    }
    return true;
  }
  if(v.nearLedger) {message_="Defeat the guards before collecting the ledger.";return true;}
  return false;
}
void Simulation::DisruptWatch() {
  if(!watch_.Posted() || watch_.cut || watch_.rung)return;
  watch_.alarm=0;watch_.delay=4.f;
  message_="Signal interrupted. Four seconds of silence.";
}
void Simulation::StartLanterns() {
  using L=LanternRun;
  auto& l=watch_.lanterns;
  if(!l.Offered() || !CanTakeCoach())return;
  l.phase=L::Phase::Walk;
  message_="Iva is taking the farm road. Follow the light and protect her at three posts.";
  EmitVisual(CombatVisualKind::WatchArrival,l.Position(),1,0);
}

bool Simulation::LanternInteraction() {
  using L=LanternRun;
  auto& l=watch_.lanterns;
  if(l.Offered()) {
    if(!CanTakeCoach())return false;
    StartLanterns();return true;
  }
  if(!l.Down() && l.phase!=L::Phase::Report)return false;
  if(!Grounded() || Attacking() || Dashing() || CastingRecovery() || care_.Threatened()) {
    message_="Come back to Iva on safe ground.";return true;
  }
  if(l.Down()) {
    if(!l.aid) {
      care_.Stop();StopMovement();l.aid=L::bandage;
      EmitVisual(CombatVisualKind::WrapStart,l.Position(),.6f,0);
      message_="Binding the wound. Stay close and still.";
    }
    return true;
  }
  l.phase=L::Phase::Paid;
  gold_+=l.Reward();
  EmitVisual(CombatVisualKind::WatchPaid,l.Position(),1,0);
  message_="Iva paid you. Open F8 to bring Darya's grain to Dawnwatch.";
  return true;
}

void Simulation::OrderBread(WatchOrder order) {
  using B=BreadRun;
  using P=B::Phase;
  using O=WatchOrder;
  auto& b=watch_.bread;
  if(!watch_.lanterns.Paid() || !CanTakeCoach())return;
  const bool village=Range(player_,WorldMap::spawn)<=8;
  const bool farm=B::AtFarm(player_);
  if(order==O::VillageOven || order==O::GateOven) {
    if(!b.Choosing() || !village || (order==O::GateOven && !watch_.Paid()))return;
    b.phase=order==O::VillageOven?P::Village:P::Pass;
    EmitVisual(CombatVisualKind::WatchPaid,B::stops[3],1,0);
    message_=order==O::VillageOven?"The village oven is lit. F8 now runs a coach to the farm.":
      "The watch has fresh bread. F8 now runs a coach to the farm.";
    return;
  }
  if(order==O::Bread) {
    if(b.Started() || !(village || farm))return;
    b.phase=P::Ready;
    message_="Meet the grain cart. Press E at the axle to call for a sack.";
    if(!village)return;
  } else if(!b.Delivered() || !((order==O::FarmCoach && village) || (order==O::FarmHome && farm)))return;
  player_=village?B::farm:WorldMap::spawn;
  facing_=village?1.92f:0.f;
  target_=friendlyTarget_=-1;
  StopMovement();frostSeconds_=0;feedback_.clear();lootReport_={};
  b.warmth=0;
  if(b.Delivered())message_=village?"You arrive at the farm. F8 for the ride back.":"The grain coach has returned to Dawnwatch.";
}

bool Simulation::BreadInteraction() {
  using P=BreadRun::Phase;
  auto& b=watch_.bread;
  if(!Grounded() || care_.Threatened() || care_.wait>0 || Attacking() || Dashing() || CastingRecovery() ||
     watch_.after.Busy() || watch_.defence.Assault() || !HasLineOfSight(player_,b.Goal())) {
    message_="Stand on safe ground beside the cargo.";return true;
  }
  if(b.phase==P::Ready && !CanTakeCoach())return false;
  care_.Stop();
  if(b.phase==P::Ready) {
    b.phase=P::Toss;
    EmitVisual(CombatVisualKind::FocusingGlass,b.Chute(),1,0);
    message_=b.Torn(watch_.lanterns)?"The lamp is cracked. Hurry to the small circle!":
      "Run into the gold circle. Catch the sack before it lands.";
  } else if(b.Dropped()) {
    b.phase=P::Carry;
    EmitVisual(CombatVisualKind::FillPail,player_,.8f,facing_);
    message_="You saved the torn sack. Take it back to the cart.";
  } else {
    b.phase=P::Rolling;
    EmitVisual(CombatVisualKind::HammerBrace,b.Cart(),.84f,0);
    message_="The sack is aboard. Stay near the cart.";
  }
  return true;
}

bool Simulation::CanCatchGrain() const {
  return health_>0 && Grounded() && !Attacking() && !Dashing() && !CastingRecovery() && !damagedThisUpdate_;
}

bool Simulation::CampReturnSafe() const {
  const auto& camp=watch_.camp;
  if(!WatchVisible() || !watch_.bread.Delivered() || WorldMap::Offshore(player_) ||
     camp.home<0 || !camp.loaves || sparring_)return false;
  const Vec2 p=TrailCamp::ReturnPoint(camp.home);
  if(!map_.CanStand(p,.5f))return false;
  // Recovery resets living enemies to their posts. Include dormant beasts.
  for(const auto& e:Combatants())if((e.health>0 || e.Beast()) &&
      Range(e.home,p)<(e.Beast()?9.f:e.id>=GateWatch::first && e.id<200?16.f:10.f))return false;
  return true;
}

bool Simulation::TrailInteraction() {
  auto& c=watch_.camp;
  const auto& b=watch_.bread;
  const int site=TrailCamp::Nearby(player_);
  if(!c.Busy() && site<0 && !b.ByHeat(player_))return false;
  if(!CampSafe()) {
    message_="Wait for a quiet moment on solid ground.";
    return true;
  }
  if(c.kindling>=0)return true;
  if(c.Baking()) {
    if(c.pressed)return true;
    c.pressed=true;
    if(c.InTime(b)) {
      c.good|=1<<c.stroke;
      EmitVisual(CombatVisualKind::HammerBrace,b.Oven(),.68f,facing_);
      message_="Good crust! Wait for the next stroke.";
    } else {
      EmitVisual(CombatVisualKind::GateImpact,b.Oven(),.27f,facing_);
      message_="That loaf burned. Wait for the next stroke.";
    }
  } else if(site>=0) {
    if(!TrailCamp::AtFire(site,player_))message_="Walk around the canvas to the fire.";
    else if(c.home==site)message_="Your return fire is already here.";
    else if(!c.loaves)message_="Bake bread at your oven before lighting a camp.";
    else {
      c.kindling=site;c.tending=0;
      message_="Lighting the camp. Remain still.";
    }
  } else if(c.loaves==TrailCamp::capacity)message_="Your bread bag is full. F8 shows the camps.";
  else {
    c.stroke=0;
    message_="Press E once in each gold band. Moving stops the batch.";
  }
  return true;
}

void Simulation::AdvanceCamp(float dt,const Command& cmd,Vec2 from) {
  auto& c=watch_.camp;
  const bool bake=c.Baking();
  const bool inPlace=bake?watch_.bread.ByHeat(player_):TrailCamp::Nearby(player_)==c.kindling;
  if(!inPlace || !CampSafe() || damagedThisUpdate_ || cmd.jump || cmd.ability>=0 ||
     Range(from,player_)>.001f || std::hypot(cmd.movement.x,cmd.movement.z)>.001f) {
    c.Stop();
    if(health_>0)message_="Work interrupted. Your packed bread is safe.";
    return;
  }
  if(!bake) {
    c.tending+=dt;
    if(c.tending+.00001f<TrailCamp::lighting)return;
    c.home=c.kindling;
    EmitVisual(CombatVisualKind::FocusingGlass,TrailCamp::sites[c.home].point,1,0);
    c.Stop();
    message_="Camp lit. After a fall, Shift + Enter spends one loaf to return here.";
    return;
  }
  c.elapsed+=dt;
  if(c.elapsed<c.Interval())return;
  c.elapsed-=c.Interval();
  c.pressed=false;
  if(++c.stroke<3)return;
  const int baked=c.FreshLoaves();
  c.loaves=std::min(TrailCamp::capacity,c.loaves+baked);
  c.Stop();
  if(baked)EmitVisual(CombatVisualKind::FillPail,player_,1,facing_);
  message_=baked?"Bread packed. Pick a camp on F8, then light its fire with E.":
    "No bread this time. Press E at the oven to try again.";
}

void Simulation::AdvanceBread(float dt,const Command& c,Vec2 from) {
  using B=BreadRun;
  using P=B::Phase;
  using K=CombatVisualKind;
  auto& b=watch_.bread;
  if(b.Delivered()) {
    if(watch_.camp.Busy()) {b.warmth=0;AdvanceCamp(dt,c,from);return;}
    if(!b.ByHeat(player_) || health_>=MaxHealth() || !CanTakeCoach() || damagedThisUpdate_ ||
       c.jump || c.ability>=0 || Range(from,player_)>.0001f || std::hypot(c.movement.x,c.movement.z)>.001f) {
      b.warmth=0;return;
    }
    b.warmth+=dt;
    if(b.warmth+.00001f>=1.f) {
      b.warmth=std::max(0.f,b.warmth-1.f);
      const float heal=std::min(MaxHealth()-health_,float(b.Healing()));
      health_+=heal;
      Emit(FeedbackKind::Heal,player_,int(heal));
      EmitVisual(K::WrapTick,player_,height_,facing_);
    }
    return;
  }
  if(b.Flying()) {
    const float left=b.Window(watch_.lanterns)-b.elapsed;
    if(dt<left && b.elapsed+dt<b.Window(watch_.lanterns)){b.elapsed+=dt;return;}
    const float u=dt>0?std::clamp(left/dt,0.f,1.f):1.f;
    const Vec2 impact{from.x+u*(player_.x-from.x),from.z+u*(player_.z-from.z)};
    b.elapsed=0;
    if(CanCatchGrain() && Range(impact,b.Landing())<=b.Radius(watch_.lanterns)) {
      b.phase=P::Carry;b.caught|=b.Bit();
      EmitVisual(K::FillPail,impact,1,0);
      message_="Caught intact! Take the sack to the cart and press E.";
    } else {
      b.phase=P::Fallen;
      EmitVisual(K::GateImpact,b.Landing(),.3f,0);
      message_="The sack split. Press E beside it to salvage the flour.";
    }
  } else if(b.Carrying()) {
    if(health_<=0 || damagedThisUpdate_ || Dashing() || Attacking() || CastingRecovery() ||
       Range(player_,b.Cart())>B::leash) {
      b.caught&=~b.Bit();b.phase=P::Fallen;
      message_="The porter left your sack at the drop point. Recover it with E.";
    }
  } else if(b.Moving() && health_>0 && !b.Waiting(player_)) {
    const float d=b.Mileage();
    b.elapsed+=dt;
    if(int(d/.7f)!=int(b.Mileage()/.7f))EmitVisual(K::Axle,b.Cart(),.4f,0);
    if(b.elapsed>=b.Duration()) {
      b.elapsed=0;
      b.phase=++b.stop==3?P::Choice:P::Ready;
      EmitVisual(K::WatchArrival,b.Cart(),.7f,0);
      message_=b.Choosing()?"The grain is home. Open F8 in Dawnwatch and choose an oven.":
        "The cart has stopped. Press E beside it for the next sack.";
    }
  }
}

void Simulation::AdvanceLanterns(float dt,const Command& c,Vec2 from) {
  using L=LanternRun;
  using P=L::Phase;
  auto& l=watch_.lanterns;
  const auto warn=[&] {
    l.phase=P::Volley;l.elapsed=l.charge=l.aid=0;
    message_=l.Instruction();
    EmitVisual(CombatVisualKind::FocusingGlass,l.Ward(),.5f,0);
  };
  if(l.Down()) {
    if(!l.aid)return;
    if(health_<=0 || damagedThisUpdate_ || !Grounded() || !l.Near(player_) || care_.Threatened() ||
       Attacking() || Dashing() || CastingRecovery() || c.haltMovement || c.cancelCast || c.jump ||
       c.usePotion || c.ability>=0 || std::hypot(c.movement.x,c.movement.z)>.001f) {
      l.aid=0;
      if(health_>0)message_="Treatment interrupted. Press E by Iva to try again.";
    } else if((l.aid-=dt)<=.00001f) {
      EmitVisual(CombatVisualKind::WrapTick,l.Position(),1,0);
      warn();
    }
    return;
  }
  if(l.phase==P::Walk) {
    if(health_<=0 || l.Waiting(player_))return;
    const float duration=l.WalkTime();
    if(l.elapsed+dt<duration){l.elapsed+=dt;return;}
    dt=std::max(0.f,dt-(duration-l.elapsed));
    warn();
  }
  if(l.Incoming()) {
    const float before=l.Remaining();
    const float slice=std::min(before,dt);
    // Sample the exact impact, even when one long frame crosses the deadline.
    const float u=dt>0?slice/dt:1.f;
    const Vec2 at{from.x+(player_.x-from.x)*u,from.z+(player_.z-from.z)*u};
    const bool safe=health_>0 && Grounded() && !Dashing() && l.Conducts(at);
    l.elapsed+=slice;
    // Count the grounded share of the step on entry. Never turn a last-frame
    // landing into a full tick of protection.
    float standing=landingSpeed_>0?std::max(0.f,slice-(dt-landingElapsed_)):slice;
    if(safe && !l.Conducts(from)) {
      float low=0,high=1;
      for(int i=0;i<10;++i) {
        const float f=(low+high)*.5f;
        if(l.Conducts({from.x+f*(at.x-from.x),from.z+f*(at.z-from.z)}))high=f;
        else low=f;
      }
      standing=std::min(standing,slice*(1-high));
    }
    l.charge=safe?std::min(L::hold,l.charge+standing):0.f;
    if(before>L::flight && l.Remaining()<=L::flight)
      EmitVisual(CombatVisualKind::ConvoyShot,l.Spire(),2.5f,0);
    if(l.Remaining()>.00001f)return;
    const bool saved=l.Ready();
    l.elapsed=l.charge=0;
    if(!saved) {
      l.phase=P::Wounded;l.wounds|=1u<<l.post;
      EmitVisual(CombatVisualKind::ConvoyHit,l.Position(),.85f,0);
      message_="Iva is down. Return to her and press E. The lit posts are safe.";
      return;
    }
    l.phase=P::ReturnFire;
    EmitVisual(CombatVisualKind::ConvoyBlock,l.Ward(),1,0);
    message_=l.Lit(2)?"All three lamps lit":"The seal reflected the bolt. Follow Iva.";
    dt=std::max(0.f,dt-slice);
  }
  if(l.Reflected() && (l.elapsed+=dt)>=L::recoil) {
    l.elapsed=0;
    if(l.post<2){++l.post;l.phase=P::Walk;}
    else {
      l.phase=P::Report;
      message_="The road is lit. Speak to Iva at the last lantern.";
    }
  }
}
void Simulation::AdvanceWatch(float dt,const Command& c) {
  // Treatment is also available between waves and on the return trip.
  if(WatchVisible() && watch_.convoy.work && watch_.convoy.Paid()){AdvanceConvoy(dt,c);return;}
  if(WatchVisible() && watch_.after.cargo.Done()){
    AdvanceVigil(dt);
    if(watch_.vigil.Paid())AdvanceWagon(dt);
    if(watch_.wagon.Paid())AdvanceFever(dt);
    if(watch_.fever.Paid())AdvanceQuay(dt);
    if(watch_.quay.Paid())AdvanceMill(dt);
    if(watch_.mill.Paid())AdvanceToll(dt);
    if(watch_.toll.Paid())AdvanceHarbour(dt);
    if(watch_.harbour.Paid())AdvanceLight(dt);
    if(watch_.light.Paid())AdvanceCutters(dt);
    if(watch_.cutters.Paid())AdvanceLedger(dt);
    return;
  }
  if(WatchVisible() && watch_.defence.Secured()){AdvanceAfterBell(dt);return;}
  if(WatchVisible() && watch_.defence.Active()){AdvanceDefence(dt);return;}
  if(WatchVisible() && watch_.raid.Active()){AdvanceRaid(dt);return;}
  if(WatchVisible() && watch_.night.Active()){AdvanceCrossing(dt);return;}
  if(WatchVisible() && (watch_.convoy.Active() || watch_.convoy.work)){AdvanceConvoy(dt,c);return;}
  if(WatchVisible() && watch_.north.Active()){AdvanceNorth(dt,c);return;}
  if(!WatchVisible() || !watch_.Posted())return;
  auto& w=watch_;
  if(w.arrival>0) {
    w.arrival-=dt;
    if(w.arrival<=.00002f) {
      w.arrival=0;SetWatchActor(2);
      auto& runner=watchActors_[2];
      runner.state=EnemyState::Pursuing;
      runner.lastSeenPlayer=posts[0];runner.hasSeenPlayer=true;
      EmitVisual(CombatVisualKind::WatchArrival,runner.position,1,0);
      message_="The reserve has reached the gate.";
    }
    return;
  }
  const auto& lookout=watchActors_[0];
  if(w.cut || w.rung || lookout.health<=0) {
    w.work=w.alarm=w.delay=0;return;
  }
  if(w.work>0) {
    if(health_<=0 || !Grounded() || Dashing() || Attacking() || CastingRecovery() || damagedThisUpdate_ ||
       c.haltMovement || c.cancelCast || c.jump || c.usePotion || c.ability>=0 || std::hypot(c.movement.x,c.movement.z)>.001f ||
       !Watch().nearBell) {
      w.work=0;
      if(health_>0)message_="Rope left intact. Press E to try again.";
    } else if((w.work-=dt)<=.00002f) {
      w.work=w.delay=w.alarm=0;w.cut=true;
      EmitVisual(CombatVisualKind::WatchCut,W::bell,1,0);
      message_="Rope cut. The watch cannot call for help.";
      return;
    }
  }
  w.delay=std::max(0.f,w.delay-dt);
  const bool spotted=health_>0 && lookout.state==EnemyState::Pursuing && lookout.stunned<=0 &&
    !lookout.Searching() && w.delay<=0 && HasLineOfSight(lookout.position,player_);
  if(!spotted) {
    if(w.alarm>0 && health_>0)message_="Sight broken. The alarm stopped.";
    w.alarm=0;return;
  }
  if(w.alarm==0)message_="Lookout raising the alarm. Interrupt or break sight!";
  w.alarm+=dt;
  if(w.alarm+.00002f>=W::soundTime) {
    if(w.lanterns.Paid() && !w.lanterns.diversionUsed) {
      w.lanterns.diversionUsed=true;
      w.alarm=0;w.delay=4.f;
      EmitVisual(CombatVisualKind::WatchCut,W::bell,1,0);
      message_="Iva sent a false signal. Four seconds before the lookout can call again.";
      return;
    }
    w.alarm=w.work=0;w.rung=true;w.arrival=W::arrivalTime;
    EmitVisual(CombatVisualKind::WatchAlarm,W::bell,1.8f,0);
    message_="Bell sounded! Reinforcements from the north.";
  }
}

// One optional, tagged extension to the wilderness record. The reserve is
// either en route or present, never both. Mid-cut actions restart on load.
std::string Simulation::SaveWatch() const {
  const auto& w=watch_;
  std::ostringstream out;
  const auto& l=w.lanterns;
  if(!l.Offered())out<<std::setprecision(9)<<"LANTERNS "<<int(l.phase)<<' '<<l.post<<' '<<l.wounds
    <<' '<<l.elapsed<<' '<<l.charge<<' '<<l.diversionUsed<<'\n';
  const auto& bread=w.bread;
  if(bread.Started())out<<"GRAIN "<<int(bread.phase)<<' '<<bread.stop<<' '<<bread.caught<<' '<<bread.elapsed<<'\n';
  const auto& camp=w.camp;
  if(camp.Stored())out<<"OVEN "<<camp.loaves<<' '<<camp.home<<' '<<camp.stroke<<' '<<camp.good
    <<' '<<camp.pressed<<' '<<camp.elapsed<<'\n';
  const auto& h=w.hunt;
  if(h.Active() || h.Won())out<<std::setprecision(9)<<"HUNT "<<int(h.phase)<<' '<<h.broken<<' '
    <<h.time<<' '<<h.yaw<<' '<<h.struck<<' '<<(h.Won()?0.f:fieldEnemy_.health)<<'\n';
  const auto& storm=h.storm;
  if(h.Challenge() || storm.best.seals) {
    out<<"TEMPEST "<<storm.trophy<<' '<<std::setprecision(17)<<storm.elapsed<<std::setprecision(9)
      <<' '<<storm.missed<<' '<<storm.touched<<' '<<storm.crash<<' '<<int(storm.crossing)
      <<' '<<storm.last.seals<<' '<<storm.last.ticks<<' '<<storm.best.seals<<' '<<storm.best.ticks;
    if(h.Challenge())out<<' '<<height_<<' '<<velocityY_;
    out<<'\n';
  }
  const auto& rescue=w.rescue;
  if(rescue.Active() || rescue.Saved()) {
    out<<"SNARE "<<int(rescue.phase)<<' '<<rescue.lane<<' '<<rescue.broken<<' '<<rescue.wounds<<' '<<rescue.time
       <<' '<<rescue.mark.x<<' '<<rescue.mark.z<<' '<<(rescue.Active()?fieldEnemy_.health:0.f)<<'\n';
  }
  if(w.stage==W::Stage::Available)return out.str();
  out<<std::setprecision(9)<<"BELL "<<int(w.stage)<<' '<<w.tracking<<' '<<w.cut<<' '<<w.rung<<' '
     <<w.alarm<<' '<<w.delay<<' '<<w.arrival<<'\n';
  if(w.north.Started())SaveNorth(out);
  if(w.convoy.Started())SaveConvoy(out);
  if(w.night.Active() || w.night.Home())SaveCrossing(out);
  if(!w.raid.Waiting())SaveRaid(out);
  if(!w.defence.Dormant())SaveDefence(out);
  if(!w.after.Offer())SaveAfterBell(out);
  if(!w.vigil.Offer())SaveVigil(out);
  if(!w.wagon.Offer())SaveWagon(out);
  if(!w.fever.Offer())SaveFever(out);
  if(!w.quay.Offer())SaveQuay(out);
  if(!w.mill.Offer())SaveMill(out);
  if(!w.toll.Offer())SaveToll(out);
  if(!w.harbour.Offer())SaveHarbour(out);
  if(!w.light.Offer())SaveLight(out);
  if(!w.cutters.Offer())SaveCutters(out);
  if(!w.inquest.Offer())SaveLedger(out);
  for(unsigned i=0;i<WatchCount();++i) {
    const auto& e=watchActors_[i];
    out<<"SENTRY "<<e.id<<' '<<e.position.x<<' '<<e.position.z<<' '<<std::max(0.f,e.health)<<' '
       <<int(e.state)<<' '<<e.attackCooldown<<' '<<e.windup<<' '<<e.facing<<' '<<e.stunned<<' '
       <<e.snared<<' '<<e.rooted<<' '<<e.exposed;
    // The player may save behind a wall. Resume the same search, including
    // the approach direction the guard actually observed before losing sight.
    const bool memory=e.state==EnemyState::Pursuing && e.hasSeenPlayer;
    out<<' '<<memory;
    if(memory)out<<' '<<e.lostSightTime<<' '<<e.lastSeenPlayer.x<<' '<<e.lastSeenPlayer.z
                 <<' '<<e.seenStride.x<<' '<<e.seenStride.z<<' '<<e.searchFacing;
    if(e.Boss())out<<' '<<e.bossAttack<<' '<<e.nextBossAttack;
    out<<'\n';
  }
  return out.str();
}
bool Simulation::LoadWatch(std::istream& in) {
  watch_={};watchActors_={};fieldEnemy_={};
  std::string tag;int stage=0;
  auto& w=watch_;
  if(in.peek()=='L') {
    auto& l=w.lanterns;
    using P=LanternRun::Phase;
    int phase=0;
    if(!(in>>tag>>phase>>l.post>>l.wounds>>l.elapsed>>l.charge>>l.diversionUsed) ||
       tag!="LANTERNS" || phase<int(P::Walk) || phase>int(P::Paid) || l.post>2 ||
       l.wounds>7 || !std::isfinite(l.elapsed) || l.elapsed<0 ||
       !std::isfinite(l.charge) || l.charge<0 || l.charge>LanternRun::hold)return false;
    l.phase=P(phase);
    const float duration=l.Incoming()?l.Window():l.phase==P::Walk?l.WalkTime():l.Reflected()?l.recoil:0.f;
    if((duration>0?l.elapsed>=duration:l.elapsed!=0) || (!l.Incoming() && l.charge>0) ||
       l.charge>l.elapsed || (l.charge>0 && !l.Conducts(player_)) ||
       (l.wounds>>(l.post+(l.phase==P::Walk?0:1))) ||
       (l.Down() && !(l.wounds&(1u<<l.post))) ||
       ((l.Paid() || l.phase==P::Report) && l.post!=2) || (l.diversionUsed && !l.Paid()))return false;
    in>>std::ws;
  }
  auto& bread=w.bread;
  if(in.peek()=='G') {
    int phase=0;
    if(!(in>>tag>>phase>>bread.stop>>bread.caught>>bread.elapsed) || tag!="GRAIN" ||
       phase<int(BreadRun::Phase::Ready) || phase>int(BreadRun::Phase::Pass))return false;
    bread.phase=BreadRun::Phase(phase);
    in>>std::ws;
  }
  if(in.peek()=='O' && bread.Delivered()) {
    auto& c=w.camp;
    if(!(in>>tag>>c.loaves>>c.home>>c.stroke>>c.good>>c.pressed>>c.elapsed) ||
       tag!="OVEN" || !c.Valid(bread,player_))return false;
    in>>std::ws;
  }
  if(in.peek()=='H') {
    if(!ReadHunt(in))return false;
    in>>std::ws;
    if(in.peek()=='S') {
      if(!ReadRescue(in))return false;
      in>>std::ws;
    }
  }
  if(in.peek()!='B')return !w.lanterns.diversionUsed && (!bread.Started() || bread.Valid(w.lanterns,false));
  if(!(in>>tag>>stage>>w.tracking>>w.cut>>w.rung>>w.alarm>>w.delay>>w.arrival) ||
      tag!="BELL" || stage<1 || stage>2 || (w.cut && w.rung))return false;
  w.stage=W::Stage(stage);
  if(bread.Started() && !bread.Valid(w.lanterns,w.Paid()))return false;
  const auto valid=[](float value,float max){return std::isfinite(value) && value>=0 && value<=max;};
  if(!valid(w.alarm,W::soundTime) || w.alarm>=W::soundTime || !valid(w.delay,4.f) ||
     !valid(w.arrival,W::arrivalTime) || (w.arrival && !w.rung) ||
     ((w.alarm || w.delay) && (w.rung || w.cut || w.Paid())) || (w.alarm && w.delay) ||
     (w.Paid() && w.arrival))return false;
  in>>std::ws;
  if(in.peek()=='N' && (!w.Paid() || !LoadNorth(in)))return false;
  in>>std::ws;
  if(in.peek()=='C' && (!w.north.paid || !LoadConvoy(in)))return false;
  in>>std::ws;
  if(in.peek()=='E' && (!w.convoy.Paid() || !LoadCrossing(in)))return false;
  if(w.night.Home()) {
    in>>std::ws;
    if(in.peek()=='S' && !LoadRaid(in))return false;
  }
  if(w.raid.Paid()) {
    in>>std::ws;
    if(in.peek()=='W' && !LoadDefence(in))return false;
  }
  if(w.defence.Secured()) {
    in>>std::ws;
    if(in.peek()=='R' && !LoadAfterBell(in))return false;
  }
  if(w.after.cargo.Done()) {
    in>>std::ws;
    if(in.peek()=='V' && !LoadVigil(in))return false;
  }
  if(w.vigil.Paid()) {
    in>>std::ws;
    if(in.peek()=='W' && !LoadWagon(in))return false;
  }
  if(w.wagon.Paid()) {
    in>>std::ws;
    if(in.peek()=='F' && !LoadFever(in))return false;
  }
  if(w.fever.Paid()) {
    in>>std::ws;
    if(in.peek()=='Q' && !LoadQuay(in))return false;
  }
  if(w.quay.Paid()) {
    in>>std::ws;
    if(in.peek()=='S' && !LoadMill(in))return false;
  }
  if(w.mill.Paid()) {
    in>>std::ws;
    if(in.peek()=='T' && !LoadToll(in))return false;
  }
  if(w.toll.Paid()) {
    in>>std::ws;
    if(in.peek()=='A' && !LoadHarbour(in))return false;
  }
  if(w.harbour.Paid()) {
    in>>std::ws;
    if(in.peek()=='L' && !LoadLight(in))return false;
  }
  if(w.light.Paid()) {
    in>>std::ws;
    if(in.peek()=='R' && !LoadCutters(in))return false;
  }
  if(w.cutters.Paid()) {
    in>>std::ws;
    if(in.peek()=='T' && !LoadLedger(in))return false;
  }
  if((w.Paid() && w.tracking && !w.inquest.Active() && !w.cutters.Active() && !w.light.Active() && !w.harbour.Active() && !w.toll.Active() && !w.mill.Active() && !w.quay.Active() && !w.fever.Active() && !w.wagon.Active() && !w.vigil.Active() && !w.after.Active() && !w.defence.Active() && !w.north.Active() && !w.convoy.Active() && !w.night.Active() && !w.raid.Active()) || (w.tracking && trackedHunt_>=0))return false;
  for(unsigned i=0;i<WatchCount();++i) {
    if(w.inquest.Fighting())PlaceBuyer();
    else if(w.cutters.Fighting())PlaceSkipper();
    else if(w.light.Fighting())PlaceClerk();
    else if(w.harbour.Fighting())PlaceCorsair();
    else if(w.toll.Fighting())PlaceProvost();
    else if(w.mill.Fighting())PlaceMiller();
    else if(w.quay.Fighting())PlaceQuayEnemy(i);
    else if(w.fever.Fighting())PlaceBellkeeper();
    else if(w.wagon.Fighting())PlacePillager(i);
    else if(w.vigil.Fighting())PlaceNightRaider(i);
    else if(w.defence.Assault())PlaceBesieger(i);
    else if(w.raid.Fighting())PlaceRaider(i);
    else if(w.night.Active())PlaceLookout(i);
    else if(w.convoy.Defending())SpawnAmbusher(i);
    else if(w.north.Active())StartNorthActor(i);
    else SetWatchActor(i);
    auto& e=watchActors_[i];
    int state=0;unsigned id=0;
    if(!(in>>tag>>id>>e.position.x>>e.position.z>>e.health>>state>>e.attackCooldown>>e.windup>>
         e.facing>>e.stunned>>e.snared>>e.rooted>>e.exposed) || tag!="SENTRY" || id!=e.id ||
       !valid(Range(e.home,e.position),20) || !CanStand(e.position,.45f) || !valid(e.health,e.MaxHealth()) ||
       state<0 || state>3 || (state==3)!=(e.health==0) || !valid(e.windup,e.WindupDuration()) ||
       !valid(e.attackCooldown,std::max(2.f,e.AttackInterval())) || !valid(std::abs(e.facing),3.142f) ||
       !valid(e.stunned,30) || !valid(e.snared,30) || !valid(e.rooted,30) || !valid(e.exposed,30))return false;
    e.state=EnemyState(state);e.looted=e.health<=0;
    if(!(in>>e.hasSeenPlayer))return false;
    if(e.hasSeenPlayer) {
      if(e.state!=EnemyState::Pursuing ||
         !(in>>e.lostSightTime>>e.lastSeenPlayer.x>>e.lastSeenPlayer.z>>
           e.seenStride.x>>e.seenStride.z>>e.searchFacing) ||
         !valid(e.lostSightTime,Enemy::memorySeconds) || !valid(std::abs(e.searchFacing),3.142f) ||
         !valid(Range(e.lastSeenPlayer,e.home),20.f) || !map_.CanStand(e.lastSeenPlayer,.4f))return false;
      const auto stride=std::hypot(e.seenStride.x,e.seenStride.z);
      if(stride!=0 && (!valid(stride,1.001f) || stride<.999f))return false;
    }
    if(w.night.Active() && !(w.night.alarm&(1u<<i)) &&
       (e.state!=EnemyState::Idle || e.health!=e.MaxHealth() || Range(e.position,e.home)>.001f ||
        e.attackCooldown || e.windup || e.stunned || e.snared || e.rooted || e.exposed))return false;
    if(w.convoy.Defending() && i==0 && w.convoy.aim>0 &&
       (e.state!=EnemyState::Idle || Range(e.home,e.position)>.001f))return false;
    if(VillageDefence::Ram(e.id)) {
      const auto& d=w.defence;
      if(e.position.x!=0 || e.position.z<VillageDefence::startZ || e.position.z>VillageDefence::contactZ ||
         e.windup || e.attackCooldown || e.hasSeenPlayer || e.facing ||
         (e.health>0 && e.state!=EnemyState::Pursuing) ||
         ((d.charge || d.recoil) && e.position.z!=VillageDefence::contactZ) ||
         (e.health<=0 && (d.bolt || d.charge || d.recoil)))return false;
    }
    if(e.Boss() && (!(in>>e.bossAttack>>e.nextBossAttack) ||
        e.bossAttack>2 || e.nextBossAttack>2 || (e.id==NorthRoad::officer && !w.north.Fight() && (e.bossAttack || e.nextBossAttack)) ||
        (e.windup>0 && e.nextBossAttack!=(e.bossAttack+1)%3)))return false;
    if(w.fever.Fighting() && (e.health<=0 || (w.fever.Tether() &&
       (e.health!=e.MaxHealth()-(w.fever.thunder?w.fever.Count()*FeverWard::backlash:0) ||
        Range(e.position,e.home)>.001f || e.state!=EnemyState::Pursuing || e.hasSeenPlayer ||
        e.attackCooldown || e.windup || e.stunned || e.exposed || e.rooted || e.snared || e.bossAttack || e.nextBossAttack))))return false;
    if(w.north.Active() && !w.north.Fight() &&
       (e.state!=EnemyState::Idle || e.health!=e.MaxHealth() || Range(e.position,e.home)>.001f ||
        e.attackCooldown || e.stunned || e.snared || e.rooted || e.exposed))return false;
    if((e.windup>0 && (e.state!=EnemyState::Pursuing || e.attackCooldown>0)) ||
       (i==0 && ((w.alarm && (e.state!=EnemyState::Pursuing || e.Searching())) || (w.delay && e.health<=0))))return false;
  }
  if(w.inquest.Fighting() && (watchActors_[0].health<=0 ||
     (w.inquest.Shield() && watchActors_[0].health!=watchActors_[0].MaxHealth()-w.inquest.broken*TideLedger::breach)))return false;
  if(w.cutters.Fighting() && (watchActors_[0].health<=0 || !WorldMap::Offshore(watchActors_[0].position) ||
     (w.cutters.Shield() && watchActors_[0].health!=watchActors_[0].MaxHealth()-w.cutters.plates*SaltCutters::breach)))return false;
  if(w.light.Fighting() && (watchActors_[0].health<=0 || !WorldMap::Offshore(watchActors_[0].position) ||
     (w.light.Shield() && watchActors_[0].health!=watchActors_[0].MaxHealth()-w.light.shards*Lighthouse::reflected)))return false;
  if(w.harbour.Fighting() && (watchActors_[0].health<=0 ||
     (w.harbour.Shield() && watchActors_[0].health!=watchActors_[0].MaxHealth()-Anchorage::Count(w.harbour.broken)*Anchorage::cannonDamage)))return false;
  if(w.toll.Fighting() && watchActors_[0].health<=0)return false;
  if(w.mill.Fighting() && (watchActors_[0].health<=0 ||
     (w.mill.Shield() && watchActors_[0].health!=watchActors_[0].MaxHealth())))return false;
  if(w.quay.Fighting() && watchActors_[0].health<=0 && (!w.quay.beacon || watchActors_[1].health<=0))return false;
  return true;
}
}
