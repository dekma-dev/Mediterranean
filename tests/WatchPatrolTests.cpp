#include "tests/WatchFixture.h"
#include "tests/LanternFixture.h"
#include "tests/BreadFixture.h"
#include "tests/TrailCampFixture.h"
#include "tests/TuskFixture.h"
#include "tests/WolfFixture.h"
#include "game/CommandExecution.h"
#include "game/CommandSchedule.h"
#include "game/NavigationRoute.h"
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {
using namespace watchtest;
using W=GateWatch;
using O=WatchOrder;
void Check(bool ok,const char* why) {if(!ok)throw std::runtime_error(why);}
void Step(Simulation& s,Command c={},int count=1) {while(count-->0)s.Update(1.f/120,c);}
void Order(Simulation& s,O order) {Command c;c.watchOrder=order;Step(s,c);}
void Roundtrip(const Simulation& s) {
  const auto before=s.Save();Simulation copy;
  Check(copy.Load(before) && copy.Save()==before,"Watch save failed to round-trip");
}
void Reject(Simulation& s,const std::string& data) {
  const auto before=s.Save();
  Check(!s.Load(data) && s.Save()==before,"Invalid watch record accepted or partially applied");
}
void Routes(int hz,int take) {
  Simulation s;
  Check(s.CreateCharacter(take==0?ClassId::Scout:ClassId::Mage,"Raven"),"Create hero");
  const auto count=s.Combatants().size();
  const auto quest=s.CurrentQuest();
  const auto update=[&](Command c){s.Update(1.f/hz,c);};
  update(Start(take==1));
  Check(s.Watch().Posted() && s.Watch().tracking && s.Combatants().size()==count+2,"Missing sentries");
  int bell=0,cuts=0,reinforcements=0,paid=0;
  bool isolated=false,disrupted=false;
  for(int n=0;n<30*hz && !s.Watch().Paid();++n) {
    update(Play(s,n,hz,take));
    const auto w=s.Watch();
    if(w.Posted()) {
      disrupted|=w.delay>3.f && w.alarm==0;
      isolated|=Find(s,110)->state==EnemyState::Idle && Find(s,111)->state==EnemyState::Pursuing;
    }
    for(unsigned k=0;k<s.VisualEventCount();++k) {
      const auto kind=s.VisualEvents()[k].kind;
      bell+=kind==CombatVisualKind::WatchAlarm;
      cuts+=kind==CombatVisualKind::WatchCut;
      reinforcements+=kind==CombatVisualKind::WatchArrival;
      paid+=kind==CombatVisualKind::WatchPaid;
    }
    if(n%hz==0)Roundtrip(s);
  }
  const auto end=s.Watch();
  Check(end.Paid() && s.Health()>0 && paid==1 && end.Defeated()==end.Required(),"Contract incomplete");
  Check(bell==(take==2) && reinforcements==bell && cuts==(take==1),"Duplicate or missing signal");
  Check(take!=0 || disrupted,"Aimed shot failed to delay the call");
  Check(take!=1 || isolated,"West route could not isolate a guard");
  Check(s.CurrentQuest()==quest && s.DefeatedCount()==0 && s.Combatants().size()==count,"Contract changed campaign objectives");
  const auto gold=take==2?15:25;
  Check(s.Gold()==gold && s.Experience()==40 && !s.Watch().tracking,"Incorrect payout");
  Roundtrip(s);
  Check(s.Load(s.Save()),"Paid reload");
  Command repeat;repeat.interact=true;update(repeat);
  Step(s,{},250);Order(s,O::Home);
  Check(s.Watch().atVillage && s.Player().z==WorldMap::spawn.z,"Return coach");
  Order(s,O::Road);Order(s,O::Trail);Order(s,O::Track);
  Check(s.Watch().Paid() && s.Gold()==gold && s.Experience()==40 &&
        !Find(s,110) && !Find(s,112),"Duplicate payout or sentry after return");
  Check(s.EnterGateDrill() && !s.Watch().Posted() && s.LeaveGateDrill() &&
        s.Watch().Paid() && s.Gold()==gold,"Drill overwrote paid contract");
  if(hz==60) {
    update(lanterntest::Begin());
    for(int j=0;j<60*30 && !s.Watch().lanterns.Paid();++j)update(lanterntest::Cover(s));
    Check(s.Watch().Paid() && s.Watch().lanterns.Paid() && s.Gold()==gold+30 &&
          !s.Watch().lanterns.diversionUsed && s.Experience()==40,"Escort after paid contract");
    Roundtrip(s);
  }
  std::cout<<hz<<" Hz / route "<<take<<" / gold "<<gold<<" / hp "<<s.Health()<<'\n';
}
void Progress() {
  Simulation s;
  const auto old=s.Save();
  Check(old.find("BELL ")==std::string::npos && s.Load(old),"Unrelated saves gained a mandatory section");
  Order(s,O::Track);
  Check(s.Watch().tracking && s.Player().z==WorldMap::spawn.z,"Walk route moved player");
  Order(s,O::Untrack);Check(!s.Watch().tracking && s.Watch().Posted(),"Untracking abandoned objective");
  Order(s,O::Trail);
  Command move;move.movement={1,0};Step(s,move,60);
  Command use;use.interact=true;Step(s,use);Step(s,{},45);
  Check(s.Watch().work>0 && !s.EnterGateDrill(),"A live cut must not be abandoned via rehearsal");
  Simulation interrupted;
  Check(interrupted.Load(s.Save()) && !interrupted.Watch().cut && interrupted.Watch().work==0,"Load finished a partial cut");
  Step(s,move);Check(s.Watch().work==0,"Movement must cancel cutting");
  Step(s,use);Step(s,{},160);
  Check(s.Watch().cut && !s.Watch().CanRing(),"Second attempt did not cut the rope");
  Order(s,O::Home);Check(s.Watch().atVillage,"Safe withdrawal failed");
  Roundtrip(s);
  const auto before=s.Save();
  Check(s.EnterGateDrill() && !Find(s,110) && s.Save()==before,"Live sentries leaked into gate rehearsal");
  Check(s.LeaveGateDrill() && s.Save()==before && s.Load(before),"Lost side objective on restore");
  Order(s,O::Road);
  Check(s.Watch().cut && s.Watch().atPass && !s.Watch().rung,"Returning repaired a severed rope");
  const auto data=s.Save();
  auto corrupt=data;corrupt.replace(corrupt.find("SENTRY 111"),10,"SENTRY 110");Reject(s,corrupt);
  corrupt=data;corrupt.replace(corrupt.find("BELL 1 1 1 0"),12,"BELL 1 1 1 1");Reject(s,corrupt);
  Reject(s,data.substr(0,data.find("SENTRY 111")));
  Reject(s,data+data.substr(data.find("BELL ")));
  Check(s.Load(old) && !s.Watch().Posted() && !Find(s,110),"Old campaign retained the contract");
}
void WithdrawAndReturn() {
  Simulation s;
  Check(s.CreateCharacter(ClassId::Mage,"Raven"),"Create returning hero");
  Order(s,O::Trail);
  for(int n=0;n<12*120 && !s.Watch().Defeated();++n)Step(s,Play(s,n,120,1));
  Check(s.Watch().fallen==2 && s.Watch().cut,"Failed to isolate the reaver");
  Step(s,{},400);
  Order(s,O::Home);
  Check(s.Watch().atVillage,"Could not withdraw after the first kill");
  Simulation next;
  Check(next.Load(s.Save()),"Could not load partially completed contract");
  Order(next,O::Road);
  Check(next.Watch().atPass && next.Watch().fallen==2 && next.Watch().cut &&
        Find(next,111)->health==0 && Find(next,110)->health>0 && !Find(next,112),"Return reset the patrol");
  for(int n=0;n<18*120 && !next.Watch().Paid();++n)Step(next,Play(next,n,120,1));
  Check(next.Watch().Paid() && next.Gold()==25 && next.Experience()==40,"Could not finish after returning");
}
void AlarmLifecycle() {
  Simulation s;Order(s,O::Road);
  Command move;move.movement={0,1};Step(s,move,96);
  Check(s.Watch().alarm>0,"Approach did not warn");
  Roundtrip(s);
  Order(s,O::Home);Check(!s.Watch().atVillage,"Coach escaped active pursuit");
  move.movement={-1,0};Step(s,move,103);
  Check(s.Watch().alarm==0 && !s.Watch().rung,"Sight break did not cancel alarm");
  const auto lookout=*Find(s,110);
  Check(lookout.Searching() && lookout.hasSeenPlayer,"Lookout should search at the broken sightline");
  Roundtrip(s);
  Check(s.Load(s.Save()),"Hidden reload");
  const auto* resumed=Find(s,110);
  Check(resumed->Searching() && resumed->lostSightTime==lookout.lostSightTime &&
        resumed->lastSeenPlayer.x==lookout.lastSeenPlayer.x && resumed->lastSeenPlayer.z==lookout.lastSeenPlayer.z,
        "Loading gave the guard a fresh pursuit or a new sighting");
  Order(s,O::Home);Check(!s.Watch().atVillage,"A search must prevent fast travel after loading");
  Simulation battle;Order(battle,O::Road);move.movement={0,1};Step(battle,move,96);
  for(int n=0;n<480 && !battle.Watch().rung;++n)Step(battle);
  Check(battle.Watch().arrival>2 && !Find(battle,112),"Reserve should still be in transit");
  Roundtrip(battle);
  const auto ringing=battle.Save();
  Check(battle.Load(ringing),"Signal reload");
  Step(battle,{},315);
  Check(Find(battle,112) && battle.Watch().Called(),"Reinforcements missing after reload");
  Roundtrip(battle);
  const auto present=battle.Save();
  Check(battle.Load(present),"Arrival reload");
  Step(battle,{},5);
  int bodies=0;for(const auto& e:battle.Combatants())bodies+=W::Member(e.id);
  Check(bodies==3 && !battle.Watch().arrival,"Duplicate arrival after reload");
  for(int n=0;n<1500 && battle.Health()>0;++n)Step(battle);
  Check(battle.Health()==0,"Passive hero survived indefinitely");
  Command revive;revive.respawn=true;Step(battle,revive);
  Check(battle.Watch().atVillage && battle.Watch().Called() && Find(battle,112),"Death erased reserve");
  Roundtrip(battle);
}
}
namespace {
void LanternRoad(int hz,unsigned miss) {
  using namespace lanterntest;
  Simulation s;
  const auto update=[&](Command c){s.Update(1.f/hz,c);};
  const auto before=s.Gold();
  const auto baseline=s.Save();
  Check(baseline.find("LANTERNS")==std::string::npos,"Default record changed");
  if(hz==30) {
    for(int i=0;i<hz*4 && !s.Watch().lanterns.Near(s.Player());++i)update(Approach(s.Player(),L::start));
    Command talk;talk.interact=true;update(talk);
  } else update(Begin());
  Check(s.Watch().lanterns.Active() && !s.Watch().Posted(),"Lantern entry replaced the gate order");
  Roundtrip(s);
  unsigned rescued=0,protectedPosts=0,reloaded=0;
  for(int n=0;n<60*hz && !s.Watch().lanterns.Paid();++n) {
    const auto l=s.Watch().lanterns;
    const auto bit=1u<<l.post;
    if(l.Incoming() && l.Ready() && !(reloaded&bit)) {
      const auto file=s.Save();
      Check(s.Load(file) && s.Save()==file && s.Watch().lanterns.Ready(),"Charged seal lost");
      reloaded|=bit;
    }
    if(l.Down() && !(rescued&bit)) {
      Check(l.wounds&bit,"Unrecorded wound");
      const auto file=s.Save();
      Check(s.Load(file) && s.Watch().lanterns.Down(),"Wounded save");
      rescued|=bit;
    }
    if(l.Reflected() && !(protectedPosts&bit)) {
      Check(l.Lit(l.post),"Dark post after reflection");
      Roundtrip(s);protectedPosts|=bit;
    }
    update(Cover(s,miss));
  }
  const auto end=s.Watch().lanterns;
  Check(end.Paid() && end.wounds==miss && rescued==miss && protectedPosts==7 && reloaded==7,"Lantern route incomplete");
  Check(s.Gold()==before+30-4*int(end.Losses()) && !s.Trials().best[0],"Lantern pay or trial leak");
  const auto paid=s.Save();
  Check(s.Load(paid) && s.Save()==paid && s.Watch().lanterns.Paid(),"End of road receipt");
  Command talk;talk.interact=true;update(talk);update(Begin());
  Check(s.Gold()==before+end.Reward(),"Double lantern pay");
  const auto row=paid.find("LANTERNS ");
  for(auto bad:{"6 2 8 0 0 0","6 3 0 0 0 0","6 2 0 0 0 1","4 1 0 0 0 0","6 1 0 0 0 0","6 2 0 0 0.2 0","6 2 0 0.5 0 0","1 0 7 0 0 0","2 3 0 0 0 0","3 1 1 0 0 0"})
    Reject(s,paid.substr(0,row)+"LANTERNS "+bad+"\n");
  Check(s.Load(baseline) && !s.Watch().lanterns.Active() && s.Save()==baseline,"Old campaign migration");
}
void AidAndSignal() {
  using namespace lanterntest;
  Simulation s;Order(s,O::Lanterns);
  Step(s,{},1200);
  const auto wait=s.Watch().lanterns;
  Check(wait.Waiting(s.Player()) && !wait.wounds,"Iva did not wait for the player");
  const auto campaign=s.Save();
  Check(s.EnterGateDrill() && !s.Watch().lanterns.Active() && s.Save()==campaign &&
        s.LeaveGateDrill() && s.Save()==campaign,"Waiting escort leaked into trial");
  for(int n=0;n<2000 && !s.Watch().lanterns.aid;++n)Step(s,Cover(s,1));
  Check(s.Watch().lanterns.aid>0,"Wound never treated");
  Check(!s.CanEnterTrial() && !s.CanTakeCoach(),"Treatment travel");
  Command move;move.movement={0,1};Step(s,move);
  Check(!s.Watch().lanterns.aid && s.Watch().lanterns.Down(),"Interrupted treatment moved on");
  for(int n=0;n<4000 && !s.Watch().lanterns.Paid();++n)Step(s,Cover(s,1));
  Check(s.Watch().lanterns.Paid(),"Failed to finish after aid");
  for(int i=0;i<1100 && !s.Watch().atVillage;++i)Step(s,Approach(s.Player(),WorldMap::spawn));
  Order(s,O::Road);
  Check(s.Watch().Posted(),"Gate contract not available");
  Step(s,move,96);
  for(int n=0;n<480 && !s.Watch().lanterns.diversionUsed;++n)Step(s);
  Check(s.Watch().lanterns.diversionUsed && !s.Watch().rung && s.Watch().delay>3.9f,"Missed false signal");
  const auto save=s.Save();
  Check(s.Load(save) && s.Watch().lanterns.diversionUsed,"False signal lost");
  for(int n=0;n<920 && !s.Watch().rung;++n) {
    Command c;c.usePotion=s.Health()<65 && !s.PotionCooldown();
    Step(s,c);
  }
  Check(s.Watch().rung && s.Watch().lanterns.diversionUsed,"Unlimited alarm protection");
  Roundtrip(s);
}
void LanternEdges() {
  using namespace lanterntest;
  Simulation s;
  L spot;
  Check(L::Distance(L::start,AfterBell::carpenter)>L::offerReach+AfterBell::reach,"Overlapping offers at the carpenter");
  Check(L::Distance(L::start,BrokenSeal::press)>L::offerReach+BrokenSeal::inspect,"Escort masks the seal press");
  Check(L::Distance(L::start,WorldMap::questGiver)>2*L::offerReach,"Escort masks the closer quest giver");
  Check(s.Map().CanTravel(WorldMap::spawn,L::start,.4f),"Cannot reach Iva from the village");
  for(;spot.post<3;++spot.post) {
    Check(s.Map().CanStand(spot.Ward(),L::radius+.4f),"Prop in the seal");
    Check(spot.Conducts(spot.Guide()) && s.Map().CanTravel(spot.Beacon(),spot.Guide(),.4f),"Seal guide inaccessible");
    Check(spot.Conducts(spot.Ward())==(spot.post==0),"Safe centre on the wrong post");
    Check(s.Map().CanTravel(spot.From(),spot.Beacon(),.4f),"Iva walks through scenery");
    const auto p=spot.Ward();
    for(float a:{-1.f,1.f})for(float b:{-1.f,1.f}) {
      Check(spot.Conducts({p.x+a,p.z+b}),"Valid quarter rejected");
      Check(spot.Conducts({p.x+1.6f*a,p.z})==(spot.post!=2),"Cross stripe");
      Check(!spot.Conducts({p.x+a*2.2f,p.z}),"Beyond outer circle");
    }
  }
  Order(s,O::Lanterns);
  for(int i=0;i<1600 && !s.Watch().lanterns.Ready();++i)Step(s,Cover(s));
  Check(s.Watch().lanterns.Ready() && !s.CanTakeCoach() && !s.CanEnterTrial(),"Storm travel");
  const auto save=s.Save();
  const auto ward=s.Watch().lanterns.Ward();
  Command run;run.movement={1,0};run.sprint=true;
  for(int i=0;i<120 && s.Watch().lanterns.Ready();++i)Step(s,run);
  Check(!s.Watch().lanterns.charge && L::Distance(ward,s.Player())>L::radius,"Stale shield");
  Check(s.Load(save),"Jump setup");
  for(int i=0;i<480 && s.Watch().lanterns.Remaining()>.23f;++i)Step(s,Cover(s));
  Command jump;jump.jump=true;Step(s,jump);
  Check(!s.Grounded() && !s.Watch().lanterns.charge,"Jump retained charge");
  Step(s,{},40);
  Check(s.Watch().lanterns.Down() && !s.Watch().lanterns.Lit(0),"Airborne defence");
  for(int n=0;n<200 && !s.Watch().lanterns.aid;++n)Step(s,Cover(s));
  Check(s.Watch().lanterns.aid && s.Load(s.Save()) && !s.Watch().lanterns.aid && s.Watch().lanterns.Down(),
    "Reload completed a dressing");
  for(int n=0;n<200 && !s.Watch().lanterns.Incoming();++n)Step(s,Cover(s));
  Check(s.Watch().lanterns.Incoming(),"Treatment did not restart the volley");
  for(int n=0;n<530 && s.Watch().lanterns.Incoming();++n)
    Step(s,Approach(s.Player(),{L::posts[0].x-1.35f,L::posts[0].z}));
  Check(s.Watch().lanterns.Down() && s.Watch().lanterns.Reward()==26,"Charged twice at one post");
  Roundtrip(s);
}

void CheckHearth(Simulation& s,int hz) {
  const auto before=s.Save();
  const auto b=s.Watch().bread;
  const auto wounded=[&](Vec2 position) {
    std::string sample=before;
    const auto offset=sample.find('\n',sample.find("PROFILE "))+1;
    std::istringstream player(sample.substr(offset));
    float x,z,hp;player>>x>>z>>hp;
    std::ostringstream row;row<<position.x<<' '<<position.z<<" 32";
    sample.replace(offset,size_t(player.tellg()),row.str());
    Check(s.Load(sample) && s.Health()==32,"Injured oven visitor");
  };
  const auto tick=[&](int steps){for(int i=0;i<steps;++i)s.Update(1.f/hz,{});};
  wounded(b.phase==BreadRun::Phase::Village?BreadRun::gateOven:LanternRun::start);
  tick(2*hz);
  Check(s.Health()==32 && !s.Watch().bread.warmth,"Bread healed at the wrong location");
  wounded({b.Oven().x+1.f,b.Oven().z});
  tick(hz/2);
  Check(s.Watch().bread.warmth>0 && s.Health()==32,"Early oven healing");
  Command move;move.movement={1,0};s.Update(1.f/hz,move);
  Check(!s.Watch().bread.warmth,"Movement did not break rest");
  wounded({b.Oven().x+1.f,b.Oven().z});
  tick(hz);
  Check(s.Health()==32+b.Healing(),"Incorrect oven recovery rate");
  tick(hz*40);
  Check(s.Health()==s.MaxHealth() && !s.Watch().bread.warmth,"Oven overhealed");
  Check(s.Load(before) && s.Save()==before,"Oven checkpoint");
}
// Fork the route at a live checkpoint. The player can abandon a clean
// catch or fail one while jumping. Both cases must still allow delivery.
void InterruptDelivery(Simulation& s,int hz) {
  using B=BreadRun;
  const auto before=s.Save();
  const auto cargo=s.Watch().bread;
  const auto tick=[&](Command c){s.Update(1.f/hz,c);};
  if(cargo.Flying()) {
    for(int i=0;i<hz*3 && s.Watch().bread.Flying();++i) {
      const auto v=s.Watch();
      auto c=breadtest::Drive(s);
      c.jump=v.bread.canCatch && v.bread.Window(v.lanterns)-v.bread.elapsed<.19f;
      tick(c);
    }
    Check(!s.Grounded() && s.Watch().bread.Dropped(),"Caught a sack in midair");
  } else if(cargo.Carrying()) {
    for(int i=0;i<hz*3 && s.Watch().bread.Carrying();++i)
      tick(lanterntest::Approach(s.Player(),{-24.f,-30.f}));
    Check(s.Watch().bread.Dropped() && !(s.Watch().bread.caught&cargo.Bit()),"Lost sack still counted intact");
  } else {
    for(int i=0;i<6*hz && !s.Watch().bread.Waiting(s.Player());++i)tick({});
    const auto parked=s.Watch().bread;
    Check(parked.Waiting(s.Player()),"Cart abandoned a lagging player");
    for(int i=0;i<hz;++i)tick({});
    Check(parked.elapsed==s.Watch().bread.elapsed,"Waiting cart continued to roll");
    Roundtrip(s);
    for(int i=0;i<hz*6 && s.Watch().bread.Moving();++i)tick(breadtest::Drive(s));
    Check(s.Watch().bread.Choosing(),"Cart never resumed");
  }
  if(!cargo.Moving()) {
    Roundtrip(s);
    for(int i=0;i<hz*7 && !s.Watch().bread.Moving();++i)tick(breadtest::Drive(s));
    Check(s.Watch().bread.Moving() && !s.Watch().bread.caught,"Spill recovery lost cargo or repaired a torn sack");
  }
  Check(s.Load(before) && s.Save()==before,"Interruption damaged original checkpoint");
}
void DeferOven() {
  Simulation s;
  Check(s.CreateCharacter(ClassId::Mage,"Lida"),"Deferred oven fixture");
  const auto tick=[&](Command c){s.Update(1.f/60,c);};
  tick(lanterntest::Begin());
  for(int n=0;n<3600 && !s.Watch().lanterns.Paid();++n)tick(lanterntest::Cover(s));
  // Walk back before taking the job, as on an old save with the lamps lit.
  for(auto p:{LanternRun::posts[1],LanternRun::posts[0],LanternRun::start})
    for(int i=0;i<360 && LanternRun::Distance(s.Player(),p)>.4f;++i)
      tick(lanterntest::Approach(s.Player(),p));
  Check(s.Watch().atVillage && !s.Watch().bread.Started(),"Cannot return to the village on foot");
  const auto profile=s.Save();
  Check(s.Load(profile),"Paid escort profile");
  Order(s,O::Bread);
  Check(BreadRun::AtFarm(s.Player()) && s.Watch().bread.Started(),"Village cart departure");
  for(int n=0;n<3600 && !s.Watch().bread.Choosing();++n)tick(breadtest::Drive(s));
  Order(s,O::GateOven);
  Check(s.Watch().bread.Choosing(),"Assigned a locked oven");
  tick(Start(true));
  for(int n=0;n<2400 && !s.Watch().Paid();++n)tick(Play(s,n,60,1));
  Check(s.Watch().Paid() && s.Watch().bread.Choosing(),"Gate contract cancelled a pending decision");
  Step(s,{},300);
  const auto pending=s.Save();
  Check(s.Load(pending),"Cannot restore unassigned oven at the gate");
  Order(s,O::GateOven);
  Check(s.Watch().bread.Choosing(),"Assigned bread outside village");
  Order(s,O::Home);
  Order(s,O::GateOven);
  Check(s.Watch().bread.phase==BreadRun::Phase::Pass && s.Watch().bread.caught==7 &&
        s.Watch().cut,"Deferred delivery lost lamp or bell results");
  Roundtrip(s);
}
void Provisions(Simulation& s,int hz) {
  using C=TrailCamp;
  const auto saved=s.Save();
  const auto b=s.Watch().bread;
  const auto step=[&](Command c={}){s.Update(1.f/hz,c);};
  const auto use=breadtest::Use();
  const auto batch=[&](unsigned mask) {
    step(use);
    Check(s.Watch().camp.Baking(),"Missing oven");
    int tested=-1;
    for(int n=0;n<hz*10 && s.Watch().camp.Baking();++n) {
      const auto w=s.Watch();
      Check(!s.CanTakeCoach() && !s.CanEnterTrial(),"Departed while baking");
      if(w.camp.pressed && tested!=w.camp.stroke) {
        tested=w.camp.stroke;
        const auto keep=s.Save();
        Check(s.Load(keep) && s.Save()==keep,"Oven clock reload");
        step(use);
        Check(s.Watch().camp.good==w.camp.good,"Second input changed result");
      } else step(camptest::Bake(w,mask));
    }
    Check(tested==2 && !s.Watch().camp.Busy(),"Batch did not end");
  };
  Check(s.Load(camptest::At(s,{b.Oven().x+1.1f,b.Oven().z})),"Oven fixture");
  batch(0);
  Check(!s.Watch().camp.loaves && s.Health()==60,"Early input yielded bread or passive healing");
  batch(5);
  Check(s.Watch().camp.loaves==2,"Wrong partial yield");
  step(use);Command move;move.movement={1,0};step(move);
  Check(!s.Watch().camp.Busy() && s.Watch().camp.loaves==2,"Movement did not cancel oven");
  Step(s,{},90);
  batch(7);
  step(use);
  Check(!s.Watch().camp.Busy() && s.Watch().camp.loaves==3,"Excess bread");
  const auto stocked=s.Save();
  for(auto invalid:{"4 -1 -1 0 0 0","1 8 -1 0 0 0","-1 0 -1 0 0 0","1 -1 1 4 0 0","1 -1 3 0 0 0",
                    "1 -1 0 1 1 0","1 -1 0 0 0 3.1","1 -1 -1 0 1 0","1 -1 -1 0 0 -1","1 -1 1 0 0 nan"}) {
    auto broken=stocked;const auto p=broken.find("OVEN ");
    broken.replace(p,broken.find('\n',p)-p,"OVEN "+std::string(invalid));Reject(s,broken);
  }
  Command normal;normal.respawn=true;
  Command camp=normal;camp.returnToCamp=true;
  for(int i=0;i<C::count;++i) {
    const Vec2 p=C::sites[i].point,q=C::ReturnPoint(i);
    Check(s.Map().CanStand(p,2.5f) && s.Map().CanTravel(p,q,.46f) &&
          !s.Map().FindPath(WorldMap::spawn,p).empty(),"Camp not accessible");
    const Vec2 behind{p.x,p.z+1.75f*C::ShelterSide(i)};
    Check(s.Load(camptest::At(s,behind)),"Shelter approach");
    step(use);
    Check(!s.Watch().camp.Busy(),"Lighting through tent");
    Check(s.Load(camptest::At(s,q)),"Camp fixture");
    const auto old=s.Watch().camp.home;
    step(use);
    Check(s.Watch().camp.kindling==i,"Cannot build camp");
    Roundtrip(s);
    step(move);
    Check(!s.Watch().camp.Busy() && s.Watch().camp.home==old,"Interruption replaced camp");
    Step(s,{},90);step(use);
    for(int n=0;n<hz*2;++n)step();
    Check(s.Watch().camp.home==i && s.Watch().camp.loaves==3,"Camp cost bread to set up");
    const auto built=s.Save();
    if(!i) {
      Order(s,O::Hunt);step(use);
      Check(s.Watch().hunt.Active() && s.Watch().camp.loaves==3,"No orchard departure");
      Roundtrip(s);
      for(int n=0;n<hz*50 && s.Health()>0;++n)step();
      Check(!s.Health() && !s.Watch().hunt.Active() && s.Watch().camp.canReturn,"Hunt locked camp revival");
      step(camp);
      Check(s.Watch().camp.loaves==2 && s.Health()==s.MaxHealth() && LanternRun::Distance(s.Player(),q)<.1f,
            "Hunt return changed the price or fire");
      Order(s,O::Hunt);step(use);
      Check(s.Watch().hunt.Active() && !s.Watch().hunt.broken,"Second hunt did not reset plates");
      Check(s.Load(built),"Restore after orchard hunt");
    }
    if(!i && !s.Watch().Paid()) {
      // Let the actual lookout and reaver kill an idle hero. A camp must
      // not undo an alarm, an expended diversion or an outstanding order.
      Check(s.Load(camptest::At(s,WorldMap::spawn,int(s.MaxHealth()))),"Patrol departure");
      Check(s.EnterGateDrill() && !s.Watch().camp.Stored() && s.LeaveGateDrill() &&
            s.Watch().camp.home==i && s.Watch().camp.loaves==3,"Camp leaked into a rehearsal");
      Order(s,O::Road);
      Command walk;walk.movement={0,1};Step(s,walk,96);
      for(int n=0;n<3600 && s.Health()>0;++n)Step(s);
      const auto lost=s.Watch();
      Check(!s.Health() && lost.Posted() && lost.camp.canReturn,"Patrol defeat did not offer camp");
      const int gold=s.Gold(),xp=s.Experience();
      step(camp);
      const auto back=s.Watch();
      Check(s.Health()==s.MaxHealth() && back.Posted() && back.rung==lost.rung &&
            back.lanterns.diversionUsed==lost.lanterns.diversionUsed && back.camp.loaves==2 &&
            s.Gold()==gold && s.Experience()==xp && LanternRun::Distance(s.Player(),q)<.1f,
            "Camp recovery changed the gate or rewards");
      Roundtrip(s);
      Check(s.Load(built),"Restoring camp before patrol");
    }
    Check(s.Load(camptest::At(s,WorldMap::spawn,0)) && s.Watch().camp.canReturn,"Camp return locked");
    const auto fallen=s.Save();
    step(normal);
    Check(s.Watch().atVillage && s.Watch().camp.loaves==3,"Normal return spent bread");
    Check(s.Load(fallen),"Death reload");step(camp);step(camp);
    Check(s.Watch().camp.loaves==2 && LanternRun::Distance(s.Player(),q)<.1f &&
          s.Health()==s.MaxHealth(),"Camp revival did not consume exactly one loaf");
    for(int n=0;n<2*hz;++n)step();
    Check(!s.Care().Threatened() && s.Health()==s.MaxHealth(),"Unsafe camp spawn");
    if(i+1<C::count)Check(s.Load(built),"Camp checkpoint");
  }
  for(int n=0;n<3;++n){
    Check(s.Load(camptest::At(s,WorldMap::spawn,0)),"Empty bag death");
    step(camp);
    Check(s.Watch().camp.loaves==std::max(0,1-n) && s.Watch().atVillage==(n==2),"Last bread fallback");
  }
  Check(s.Load(saved) && s.Save()==saved,"Old grain profile failed");
}
void BreadRoad(int hz,unsigned wounds,unsigned spill,int gate) {
  using B=BreadRun;
  using L=LanternRun;
  Simulation s;
  const auto tick=[&](Command c){s.Update(1.f/hz,c);};
  for(unsigned i=0;i<3;++i) {
    Check(s.Map().CanTravel(B::stops[i],B::stops[i+1],.72f),"Cart path through a prop");
    B route;route.phase=B::Phase::Rolling;route.stop=i;
    for(unsigned step=0;step<=80;++step) {
      route.elapsed=step*route.Duration()/80;
      for(auto lamp:L::posts)
        Check(L::Distance(route.Cart(),{lamp.x+.79f,lamp.z+.43f})>1.12f,"Cart intersects lamppost");
    }
    Check(s.Map().CanStand(B::landings[i],1.96f),"Blocked catch ring");
    Check(s.Map().CanTravel(B::stops[i],B::landings[i],.46f),"Blocked return to the cart");
  }
  Check(s.Map().CanStand(B::farm,.46f) && s.Map().CanStand(B::gateOven,.75f),"Unsafe coach stop or oven");
  Order(s,O::Bread);Order(s,O::VillageOven);Order(s,O::FarmCoach);
  Check(!s.Watch().bread.Started() && s.Watch().atVillage,"Early bread order");
  if(gate>=0) {
    Check(s.CreateCharacter(ClassId::Mage,"Mira"),"Gate fixture");
    tick(Start(gate==1));
    for(int i=0;i<hz*32 && !s.Watch().Paid();++i)tick(Play(s,i,hz,gate));
    Check(s.Watch().Paid() && s.Watch().cut==(gate==1) && s.Watch().rung==(gate==2),"Missing gate outcome");
    const auto old=s.Watch();Step(s,{},260);Order(s,O::Home);
    Check(s.Watch().atVillage && std::string(s.Watch().GateReport())==old.GateReport(),"Gate report changed");
  }
  tick(lanterntest::Begin());
  for(int n=0;n<hz*60 && !s.Watch().lanterns.Paid();++n)tick(lanterntest::Cover(s,wounds));
  const auto initial=s.Save();
  const int before=s.Gold(),xp=s.Experience();
  Check(s.Watch().lanterns.Paid() && initial.find("GRAIN ")==initial.npos,"A paid lamp should be enough");
  Order(s,O::Bread);
  Check(s.Watch().bread.phase==B::Phase::Ready,"No bread run at the farm");
  const auto first=s.Save();
  for(auto bad:{"0 0 0 0","1 0 4 0","2 3 0 0","3 1 2 0","5 1 7 0","5 3 0 0","6 0 0 0","7 1 0 0","9 3 0 0","2 1 0 100","5 2 0 -1"}) {
    auto data=first;const auto start=data.find("GRAIN ");
    data.replace(start,data.find('\n',start)-start,"GRAIN "+std::string(bad));Reject(s,data);
  }
  unsigned fly=0,held=0,fell=0,rolled=0,axles=0;
  for(int n=0;n<hz*60 && !s.Watch().bread.Choosing();++n) {
    const auto old=s.Watch().bread;
    if(old.Busy()) {
      Check(!s.CanTakeCoach() && !s.CanEnterTrial(),"Left with a moving sack");
      Check(old.Torn(s.Watch().lanterns)==bool(wounds&old.Bit()),"Wrong outbound lamp");
    }
    auto* seen=old.Flying() && old.elapsed>.45f?&fly:old.Carrying()?&held:old.Dropped()?&fell:
      old.Moving() && old.elapsed>.5f?&rolled:nullptr;
    if(seen && !(*seen&old.Bit())) {
      const auto save=s.Save();
      Check(s.Load(save) && save==s.Save(),"Bread checkpoint failed to reload");
      if(!spill && ((!old.stop && old.Busy()) || (old.stop==2 && old.Moving())))
        InterruptDelivery(s,hz);
      *seen|=old.Bit();
    }
    tick(breadtest::Drive(s,spill));
    const auto now=s.Watch().bread;
    Check(L::Distance(old.Cart(),now.Cart())<.1f,"Cart jumped forward");
    for(unsigned k=0;k<s.VisualEventCount();++k)axles+=s.VisualEvents()[k].kind==CombatVisualKind::Axle;
  }
  const auto result=s.Watch().bread;
  if(!result.Choosing() || result.caught!=(7u^spill))
    std::cerr<<"Bread "<<hz<<" phase "<<int(result.phase)<<" stop "<<result.stop<<" caught "<<result.caught<<" hero "<<s.Player().x<<" "<<s.Player().z<<" "<<s.Message()<<'\n';
  Check(result.Choosing() && result.caught==(7u^spill) && rolled==7 && fly==7 && held==7 && fell==spill,"Bad delivery");
  Check(axles==unsigned(result.Mileage()/.7f),"Wheel cue detached from travel");
  Roundtrip(s);
  Order(s,O::GateOven);
  if(gate<0) {
    Check(s.Watch().bread.Choosing(),"Gate before ledger");
    Order(s,O::VillageOven);
  }
  const auto done=s.Watch().bread;
  Check(done.Delivered() && (done.phase==B::Phase::Pass)==(gate>=0),"Oven was not assigned");
  Order(s,O::Bread);Order(s,O::VillageOven);
  Check(s.Watch().bread.phase==done.phase,"Oven moved");
  Order(s,O::FarmCoach);
  Check(B::AtFarm(s.Player()) && s.Map().CanStand(s.Player(),.46f),"No return service");
  Roundtrip(s);Order(s,O::FarmHome);
  Check(s.Watch().atVillage && s.Gold()==before && s.Experience()==xp && s.Watch().lanterns.wounds==wounds,"Delivery changed rewards");
  if(gate>=0) {
    const auto old=s.Watch();
    Order(s,O::Trail);
    Check(s.Watch().atPass && done.ByHeat(s.Player()) && s.Watch().Paid() &&
          !s.Watch().Posted() && s.Map().CanStand(s.Player(),.46f),"Pass oven coach reopened the fight");
    Roundtrip(s);
    Order(s,O::Home);
    Check(s.Watch().atVillage && s.Gold()==before && s.Experience()==xp &&
          std::string(s.Watch().GateReport())==old.GateReport(),"Gate coach changed original outcome");
  }
  const auto saved=s.Save();
  Check(s.EnterGateDrill() && !s.Watch().bread.Started() && s.LeaveGateDrill() && s.Save()==saved,"Trial rewrote deliveries");
  CheckHearth(s,hz);
  Provisions(s,hz);
  if(gate<0) {
    auto wrong=saved;wrong.replace(wrong.find("GRAIN 7"),7,"GRAIN 8");
    Reject(s,wrong);
    Order(s,O::Road);
    Check(s.Watch().Posted() && s.Watch().bread.Delivered(),"Bread closed the gate mission");
    Command alarm;alarm.movement={0,1};Step(s,alarm,96);
    for(int n=0;n<480 && !s.Watch().lanterns.diversionUsed;++n)Step(s);
    Check(s.Watch().lanterns.diversionUsed && !s.Watch().rung,"Delivery consumed Iva's signal");
    const auto firstLine=std::string(s.Watch().GateReport());
    for(int n=0;n<920 && !s.Watch().rung;++n) {
      Command heal;heal.usePotion=s.Health()<65 && !s.PotionCooldown();Step(s,heal);
    }
    Check(s.Watch().rung && firstLine!=s.Watch().GateReport(),"Gate report lost the second alarm");
    Roundtrip(s);
  }
  Check(s.Load(initial) && s.Save()==initial && !s.Watch().bread.Started(),"Pre-delivery save changed");
}
void LeadRoad(Simulation s,int hz) {
  using H=TuskHunt;
  const auto start=s.Player();
  const Vec2 pin{-13,-8};
  ui::NavigationRoute route;
  auto refresh=[&](float dt){route.Update(dt,s,true,pin);};
  refresh(0);
  Check(route.Points().size()>1 && !s.Map().CanTravel(start,pin,.45f),"Guide fixture needs a cottage corner");
  Check(!route.Scout({1,-3}).active,"Stale pin directed the wolf");
  CommandSchedule schedule;
  CommandExecution execution;
  execution.BeginTrace(s,120);
  bool prints=false;
  const auto frame=[&](Vec2 move){
    Command c;c.wolfGuide=route.Scout(pin);c.movement=move;
    const auto plan=schedule.Begin(1.f/hz,c);
    for(unsigned i=0;i<plan.count;++i){
      Check(plan.At(i).wolfGuide.active==c.wolfGuide.active,"Substep lost pin");
      const auto a=s.Watch().rescue.wolf;
      execution.Advance(s,plan.seconds,plan.At(i));
      const auto b=s.Watch().rescue.wolf;
      Check(b.visible && s.Map().CanTravel(a.position,b.position,.28f) &&
        H::Distance(a.position,b.position)<.081f,"Scout crossed a wall or teleported");
      for(const auto& print:b.tracks)if(print.life>0){
        prints=true;
        Check(b.guiding && s.Map().CanStand(print.position,.1f),"Footprint inside a prop or left after recall");
      }
    }
    schedule.Complete(plan,plan.count);refresh(1.f/hz);
  };
  for(int i=0;i<3*hz;++i)frame({});
  const auto wait=s.Watch().rescue.wolf;
  Check(wait.guiding && wait.waiting && prints && H::Distance(start,s.Player())==0 &&
    H::Distance(start,wait.position)<=WolfRescue::lead+.3f,"Scout failed to stop in sight of a stationary hero");
  Check(execution.VerifyTrace().matched,"Scout changed on command replay");
  for(int i=0;i<2*hz;++i)frame({});
  for(const auto& print:s.Watch().rescue.wolf.tracks)Check(print.life==0,"Idle wolf kept painting the road");
  {
    Simulation fight=s;
    auto& foe=const_cast<Enemy&>(fight.Enemies().front());
    foe.position={start.x,start.z+2};foe.home=foe.position;
    foe.health=foe.MaxHealth();foe.state=EnemyState::Pursuing;foe.attackCooldown=1.f;
    Command c;c.wolfGuide=route.Scout(pin);Step(fight,c,3);
    Check(!fight.Watch().rescue.wolf.guiding,"The wolf ignored a pursuing raider");
  }
  Simulation reloaded;
  Check(reloaded.Load(s.Save()) && !reloaded.Watch().rescue.wolf.guiding,"A map direction entered the save");
  Command bad;bad.wolfGuide={{-8,-8},pin,true};Step(s,bad);
  Check(!s.Watch().rescue.wolf.guiding,"Wolf followed a pin inside a house");
  bad.wolfGuide={WorldMap::station,WorldMap::station,true};Step(s,bad);
  Check(!s.Watch().rescue.wolf.guiding,"Wolf was sent across open water");
  const auto first=route.Points().front();
  bool rounded=false;
  for(int i=0;i<16*hz && !route.Points().empty();++i){
    const auto p=s.Player(),q=route.Points().front();
    const float d=std::max(.001f,H::Distance(p,q));
    frame({(q.x-p.x)/d,(q.z-p.z)/d});
    const auto dog=s.Watch().rescue.wolf;
    rounded|=dog.guiding && H::Distance(first,dog.position)>1 && dog.position.x<-7;
  }
  Check(rounded && route.Status()==ui::NavigationRoute::State::Arrived,"Scout failed the village turn");
  Step(s,{},360);
  const auto home=s.Watch().rescue.wolf;
  Check(!home.guiding && !home.waiting && H::Distance(home.position,s.Player())<2.2f,"Wolf did not heel at arrival");
}
void FetchRoad(const Simulation& rescued) {
  using H=TuskHunt;
  // Leave a normal campaign drop in a clear spot. The test changes only
  // the cloned fixture. Pickup still uses the ordinary interaction command.
  Simulation s=rescued;
  auto& body=const_cast<Enemy&>(s.Enemies().front());
  if(H::NearHorn(s.Player())) {
    body.position=H::Along(s.Player(),2.1f,4.5f);
    body.state=EnemyState::Dead;body.health=0;body.looted=false;
    Step(s,{},260);
    Check(!s.NearbyLoot().bodies && !s.Watch().rescue.wolf.pointing &&
      s.InteractionPrompt()=="E   Challenge the storm","Fetch obscured the storm control");
    Command move;move.movement={0,-1};
    Step(s,move,65);Step(s,{},80);
    Check(!H::NearHorn(s.Player()),"Failed to leave the rack");
  }
  const Vec2 p=s.Player();
  const float angle=std::atan2(H::centre.x-p.x,H::centre.z-p.z);
  body.position=H::Along(p,angle,5.6f);
  body.state=EnemyState::Dead;body.health=0;body.looted=false;
  const int gold=s.Gold(),potions=s.Potions();
  Check(!s.NearbyLoot().bodies && s.Map().CanTravel(p,body.position,.28f),"Remote loot available before search");
  Order(s,O::RestWolf);Step(s,{},280);
  Check(!s.NearbyLoot().bodies && !s.Watch().rescue.wolf.visible,"Sleeping wolf fetched loot");
  Order(s,O::CallWolf);
  Command guide;guide.wolfGuide={H::Along(p,angle+1.57f,3.f),p,true};
  Check(s.Map().CanTravel(p,guide.wolfGuide.corner,.45f),"Fetch diversion needs a walkable pin");
  for(int i=0;i<450 && !s.NearbyLoot().bodies;++i) {
    const auto a=s.Watch().rescue.wolf.position;
    Step(s,guide);
    const auto b=s.Watch().rescue.wolf.position;
    Check(s.Map().CanTravel(a,b,.28f) && H::Distance(a,b)<.08f,"Wolf crossed an obstacle or skipped ahead");
  }
  Check(s.NearbyLoot().bodies==1 && s.Watch().rescue.wolf.pointing && !body.looted &&
    s.Gold()==gold && H::Distance(p,s.Player())==0,"Wolf failed to offer a distant drop");
  const auto found=body.position;
  body.position=H::Along(p,angle,11.f);
  Check(!s.NearbyLoot().bodies,"Stale scent reached beyond leash");
  body.position=found;
  Check(!s.Watch().rescue.wolf.guiding,"Navigation displaced the pending pickup");
  Command take=guide;take.interact=true;Step(s,take);
  if(!body.looted)std::cerr<<"Unclaimed at "<<p.x<<", "<<p.z<<" / "<<s.Message()<<" / "<<s.InteractionPrompt()<<"\n";
  Check(body.looted && s.Gold()==gold+5 && s.Potions()==potions+1 && !s.NearbyLoot().bodies,"Wolf delivery missed E");
  Step(s,take,2);
  Check(s.Gold()==gold+5 && s.Potions()==potions+1 && !s.Watch().rescue.wolf.pointing,"Repeated fetch paid again");
  Step(s,guide,60);
  Check(s.Watch().rescue.wolf.guiding,"Guide failed to resume after loot delivery");
}
void RescueRoad(Simulation& s,int hz,ClassId hero) {
  using R=WolfRescue;using P=R::Phase;
  const auto before=s.Save();
  const auto roster=s.Combatants().size();
  const auto gold=s.Gold(),xp=s.Experience();
  const bool interrupt=hero==ClassId::Mage;
  Order(s,O::Rescue);
  Check(R::Near(s.Player()) && !s.Watch().rescue.Active() && !s.Watch().hunt.fallRemaining,"Missing snare coach or stale quarry");
  Command help;help.interact=true;Step(s,help);
  Check(s.Watch().rescue.Active() && s.TargetActor() && s.TargetActor()->id==R::hunter &&
    s.Combatants().size()==roster+1 && !s.CanTakeCoach() && !s.CanEnterTrial(),"Trapper did not reserve hunt slot");
  const auto first=s.Save();
  int phases=0,blocks=0,shots=0,interrupts=0;
  const bool miss=hz==30 && !interrupt;
  for(int n=0;n<hz*65 && s.Watch().rescue.Active();++n) {
    const auto w=s.Watch().rescue;
    const auto* e=Find(s,R::hunter);
    Check(e && s.WardProtected(*e)==w.Guarded() && (!w.Guarded() || e->health==e->MaxHealth()),"Chain protection");
    if(!(phases&(1<<int(w.phase)))) {
      phases|=1<<int(w.phase);Roundtrip(s);
      if(w.phase==P::Bolt || w.phase==P::Blast) {
        const auto snap=s.Save();
        Check(s.Load(snap) && s.TargetActor() && s.TargetActor()->id==R::hunter,"Lost shot or target on load");
      }
    }
    auto cmd=SaveWolf(s,interrupt,miss);
    if(!n)cmd.watchOrder=O::Hunt;
    s.Update(1.f/hz,cmd);
    for(unsigned j=0;j<s.VisualEventCount();++j) {
      const auto kind=s.VisualEvents()[j].kind;
      blocks+=kind==CombatVisualKind::ConvoyBlock;
      shots+=kind==CombatVisualKind::ConvoyShot;
      interrupts+=kind==CombatVisualKind::Interrupt;
    }
  }
  const auto freed=s.Watch().rescue;
  std::cout<<hz<<" Hz rescue "<<int(hero)<<" / shots "<<shots<<" / blocked "<<blocks<<" / interrupted "<<interrupts
    <<" / links "<<freed.broken<<" / wounds "<<freed.wounds<<" / health "<<s.Health()<<"\n";
  Check(freed.phase==P::Follow && freed.wolf.visible && freed.wounds==unsigned(miss) &&
    (interrupt?interrupts==3:blocks==3 && shots==3+int(miss)),"Rescue approach or result");
  Check(s.Health()==s.MaxHealth() && s.Combatants().size()==roster && s.Watch().hunt.Won() &&
    s.Gold()==gold && s.Experience()==xp && !s.TargetActor(),"Rescue changed campaign, got hit or paid twice");
  Roundtrip(s);
  for(int t=0;t<600 && !s.CanTakeCoach();++t)Step(s);
  if(hz==60)FetchRoad(s);
  Order(s,O::RestWolf);Roundtrip(s);
  Check(s.Watch().rescue.phase==P::Rest && !s.Watch().rescue.wolf.visible,"Wolf did not rest");
  Order(s,O::CallWolf);Order(s,O::Rescue);
  Check(s.Watch().rescue.phase==P::Follow && s.Watch().rescue.wolf.visible,"Rescue replayed");
  Order(s,O::Hunt);
  Check(s.Watch().atVillage && TuskHunt::Distance(s.Player(),s.Watch().rescue.wolf.position)<2,"Companion missed coach");
  if(interrupt)LeadRoad(s,hz);
  if(hz==60) {
    Order(s,O::Tempest);Step(s,help);Roundtrip(s);
    Check(s.Watch().hunt.Challenge() && !s.Watch().rescue.wolf.visible,"Companion walked into storm");
    Check(s.Load(first),"Reload snare");
    for(int n=0;n<2000 && s.Watch().rescue.Active();++n)Step(s);
    Check(!s.Watch().rescue.Active() && !s.Watch().rescue.Saved() && s.Watch().hunt.Won() &&
      s.Combatants().size()==roster && !s.TargetActor() && s.Health()>0,"Failed rescue retained combat or paid");
    Check(s.Load(first),"Reload before retreat");
    Command out;out.movement={0,-1};
    for(int n=0;n<480 && s.Watch().rescue.Active();++n)Step(s,out);
    Check(!s.Watch().rescue.Active() && s.Watch().hunt.Won() && !s.Watch().rescue.Saved(),"Retreat did not reset snare");
    for(const auto* line:{"SNARE 1 3 0 0 0 0 0 116","SNARE 1 0 0 0 0 0 0 80","SNARE 5 0 1 0 0 120 30 116",
        "SNARE 7 0 2 0 0 0 0 0","SNARE 7 0 3 2 0 0 0 0","SNARE 2 1 1 0 9 0 0 116"}) {
      auto bad=first;bad.replace(bad.find("SNARE "),bad.size(),line);Reject(s,bad);
    }
  }
  Check(s.Load(before) && s.Save()==before && !s.Watch().rescue.Saved(),"Old trophy gained a wolf");
}
void HuntRoad(int hz,ClassId hero) {
  using H=TuskHunt;using P=H::Phase;
  Simulation s;
  Check(s.CreateCharacter(hero,"Marsh"),"Create hunter");
  const auto start=s.Save();
  const auto roster=s.Combatants().size();
  const auto quest=s.CurrentQuest();
  const int gold=s.Gold(),xp=s.Experience();
  Check(s.Map().CanStand(H::centre,7.15f) && !s.Map().FindPath(TrailCamp::sites[0].point,H::horn).empty(),"Clearing or camp path blocked");
  for(int i=0;i<3;++i) {
    Check(std::string(s.Map().AreaName(H::Stake(i)))==s.Map().AreaName(H::horn),"Hunt switched area during a charge");
    Check(s.Map().SurfaceAt(H::Along(H::centre,H::bearings[i],3.f)).dirt>.6f,"Missing track to stake");
  }
  Order(s,O::Tempest);
  Check(s.Watch().atVillage,"Challenge unlocked without a trophy");
  Order(s,O::Hunt);
  Check(H::NearHorn(s.Player()) && s.Combatants().size()==roster,"Coach started battle");
  Command horn;horn.interact=true;Step(s,horn);
  Check(s.TargetActor() && s.TargetActor()->id==H::id && s.Combatants().size()==roster+1 &&
    !s.CanEnterTrial() && !s.CanTakeCoach(),"No hunt target or unsafe travel");
  const float beforeOrder=s.Watch().hunt.time;
  Order(s,O::Road);Order(s,O::Hunt);
  Check(s.Watch().hunt.time>beforeOrder,"Rejected order paused the hunt");
  Step(s,horn);
  Check(!s.Watch().Posted() && s.Watch().hunt.Active() && s.Watch().hunt.time>0,"Repeated hunting horn changed the attempt");
  Roundtrip(s);
  int charges=0,crashes=0,phases=0;
  bool hurt=false,spell=false;
  for(int i=0;i<35*hz && s.Watch().hunt.Active();++i) {
    const auto h=s.Watch().hunt;
    const auto* e=Find(s,H::id);
    Check(e && s.WardProtected(*e)==h.Armoured(),"Plate protection out of sync");
    if(h.Armoured())Check(e->health==e->MaxHealth(),"Plate leaked");
    if(!(phases&(1<<int(h.phase)))) {
      phases|=1<<int(h.phase);
      Roundtrip(s);
    }
    auto c=Lure(s);
    if(hero==ClassId::Mage && i==0)c.ability=0;
    if(c.ability>=0 && !h.Armoured())spell=true;
    s.Update(1.f/hz,c);
    if(const auto* actor=Find(s,H::id);actor && actor->health<actor->MaxHealth() && !hurt) {
      hurt=true;
      const auto saved=s.Save();
      Check(s.Load(saved) && s.Save()==saved && s.TargetActor() && s.TargetActor()->id==H::id,"Lost wounded tusker on load");
    }
    for(unsigned j=0;j<s.VisualEventCount();++j) {
      charges+=s.VisualEvents()[j].kind==CombatVisualKind::BeastCharge;
      crashes+=s.VisualEvents()[j].kind==CombatVisualKind::BeastCollision;
    }
  }
  std::cout<<hz<<" Hz hunt "<<int(hero)<<" / charges "<<charges<<" / stakes "<<crashes<<" / hp "<<s.Health()<<" / xp "<<s.Experience()<<"\n";
  Check(s.Watch().hunt.Won() && charges>=2 && crashes>=2 && hurt && spell && s.Health()==s.MaxHealth(),"Hunt not won cleanly");
  Check(s.Gold()==gold+H::gold && s.Experience()==xp+H::xp && s.CurrentQuest()==quest &&
    s.Combatants().size()==roster && !s.TargetActor(),"Hunt credit or target leaked");
  Roundtrip(s);
  auto bad=s.Save();bad.replace(bad.find("HUNT 7 ")+7,1,"0");Reject(s,bad);
  for(int n=0;n<600 && !s.CanTakeCoach();++n)Step(s);
  Check(s.CanTakeCoach(),"Travel never re-opened");
  Order(s,O::Hunt);Order(s,O::Hunt);
  Check(s.Watch().atVillage && s.Gold()==gold+H::gold,"Hunt return or duplicate payout");
  RescueRoad(s,hz,hero);
  const auto trophy=s.Watch().hunt.broken;
  Order(s,O::Tempest);Step(s,horn);
  Check(s.Watch().hunt.Challenge() && s.Watch().hunt.Plates()==3 && !s.Watch().hunt.broken,"No storm challenge");
  const auto first=s.Save();
  int shelters=0,jumps=0,waves=0,cues=0;
  std::string beforeWave;
  bool restored=false;
  for(int i=0;i<60*hz && s.Watch().hunt.Active();++i) {
    const auto h=s.Watch().hunt;
    if(h.Pulse() && !h.Passed() && h.broken==7 && h.time>.55f && beforeWave.empty())beforeWave=s.Save();
    if(h.Pulse() && h.broken==7 && !h.Passed() && s.Height()>.66f && !restored) {
      const auto snap=s.Save();
      const float height=s.Height(),speed=s.VerticalSpeed();
      Check(s.Load(snap) && s.Height()==height && s.VerticalSpeed()==speed,"Storm reload lost jump");
      restored=true;
    }
    if(i%hz==0)Roundtrip(s);
    s.Update(1.f/hz,Lure(s));
    const auto now=s.Watch().hunt;
    if(!h.Passed() && now.Passed()) {
      shelters+=now.storm.crossing==H::Crossing::Shelter;
      jumps+=now.storm.crossing==H::Crossing::Jump;
      Roundtrip(s);
    }
    for(unsigned k=0;k<s.VisualEventCount();++k) {
      cues+=s.VisualEvents()[k].kind==CombatVisualKind::TollCue && s.VisualEvents()[k].actor==H::id;
      waves+=s.VisualEvents()[k].kind==CombatVisualKind::EnemyTempest && s.VisualEvents()[k].actor==H::id;
    }
  }
  const auto done=s.Watch().hunt;
  std::cout<<hz<<" Hz storm "<<int(hero)<<" / waves "<<waves<<" / shelters "<<shelters<<" / jumps "<<jumps
           <<" / seals "<<done.storm.last.seals<<" / hp "<<s.Health()<<" / time "<<done.storm.last.ticks<<"\n";
  Check(done.Won() && done.broken==trophy && !done.Challenge() && restored && shelters==2 && jumps>=1 &&
    waves==shelters+jumps && cues==jumps && done.storm.last.seals==7 && done.storm.best.seals==7,"Storm win or timing");
  Check(s.Gold()==gold+H::gold && s.Experience()==xp+H::xp && s.CurrentQuest()==quest &&
        s.Health()==s.MaxHealth() && s.Combatants().size()==roster,"Storm changed reward or campaign");
  Roundtrip(s);
  if(hz==60) {
    const auto win=s.Save();
    auto bad=win;bad.replace(bad.find("TEMPEST "),bad.size(),"TEMPEST 0 0 0 0 0 0 7 251 1 300\n");Reject(s,bad);
    bad=first;bad.replace(bad.find("TEMPEST "),bad.size(),"TEMPEST 1 0 0 0 0 0 0 0 0 0 0 0\n");Reject(s,bad);
    bad=first;bad.replace(bad.find("TEMPEST "),bad.size(),"TEMPEST 3 1 0 0 0 2 0 0 0 0 0 0\n");Reject(s,bad);
    Check(s.Load(beforeWave),"Third wave did not save");
    const float beforeHit=s.Health();
    for(int n=0;n<350 && !s.Watch().hunt.Passed();++n)Step(s);
    Check(s.Watch().hunt.storm.crossing==H::Crossing::Hit && s.Health()<beforeHit,"Stationary hero ignored crest");
    const auto hit=s.Save();
    const float wounded=s.Health();
    Check(s.Load(hit),"Lost wave hit");
    for(int n=0;n<200 && s.Watch().hunt.Pulse();++n)Step(s);
    Check(s.Health()==wounded && !s.Watch().hunt.Armoured(),"Spent wave struck twice or failed to open armour");
    for(int n=0;n<3000 && s.Watch().hunt.Active();++n)s.Update(1.f/60,Lure(s));
    Check(s.Watch().hunt.storm.last.seals==3 && s.Watch().hunt.Won(),"Hit did not cost the untouched mark");
    // Play an entirely new attempt on the same trophy. Deliberately aim
    // between the stakes once, then recover. The earlier clean run must win.
    Check(s.Load(win),"Lost best hunt");
    for(int n=0;n<700 && !s.CanTakeCoach();++n)Step(s);
    Order(s,O::Hunt);Order(s,O::Tempest);Step(s,horn);
    Check(s.Watch().hunt.Challenge() && s.Watch().hunt.storm.best.seals==7,"Record missing on retry");
    for(int n=0;n<60*65 && s.Watch().hunt.Active();++n) {
      const auto h=s.Watch().hunt;
      auto c=Lure(s);
      if(h.phase==P::Sight && !h.storm.missed && !h.broken)c.movement={h.time<.54f?1.f:0.f,0};
      s.Update(1.f/60,c);
    }
    const auto retry=s.Watch().hunt.storm;
    Check(s.Watch().hunt.Won() && retry.last.seals==5 && retry.best.seals==7 &&
      retry.best.ticks==done.storm.best.ticks && s.Gold()==gold+H::gold,"Missed charge lost the personal record or paid twice");
    Roundtrip(s);
    Check(s.Load(first),"Storm saved opening lost");
    Command retreat;retreat.movement={0,1};Step(s,retreat,280);
    Check(s.Watch().hunt.Won() && s.Watch().hunt.broken==trophy && !s.Watch().hunt.storm.best.seals &&
          s.Gold()==gold+H::gold,"Storm retreat lost trophy");
    Check(s.Load(first),"Storm restore before defeat");
    for(int n=0;n<3000 && s.Health()>0;++n)Step(s);
    Check(!s.Health() && s.Watch().hunt.Won() && s.Watch().hunt.broken==trophy,"Storm defeat lost trophy");
    Roundtrip(s);
  }
  Check(s.Load(start) && s.Save()==start && !s.Watch().hunt.Won(),"Older profile inherited trophy");
}
void HuntFailures() {
  using H=TuskHunt;
  Simulation s;
  Command horn;horn.interact=true;
  Order(s,O::Hunt);Step(s,horn);
  const auto begin=s.Save();
  auto invalid=begin;invalid.replace(invalid.find("HUNT "),invalid.size(),"HUNT 3 8 0 0 0 185\n");Reject(s,invalid);
  invalid=begin;invalid.replace(invalid.find("HUNT "),invalid.size(),"HUNT 4 1 0 0 0 5\n");Reject(s,invalid);
  Command leave;leave.movement={0,1};Step(s,leave,280);
  Check(!s.Watch().hunt.Active() && !s.TargetActor() && !s.Gold(),"Disengage failed");
  Check(s.Load(begin),"Retry hunt save");
  for(int n=0;n<600 && !s.Watch().hunt.struck;++n)Step(s);
  const float hp=s.Health();
  Check(hp<s.MaxHealth() && s.Watch().hunt.struck,"Standing on lane did not hurt");
  const auto hit=s.Save();
  Check(s.Load(hit),"Rejected a spent charge");
  Step(s,{},75);
  Check(s.Health()==hp && s.Watch().hunt.Cracks()==1,"Repeated charge damage after load");
  const auto stamp=s.Save();
  for(int n=0;n<480 && (s.Watch().hunt.phase!=H::Phase::Stamp || s.Watch().hunt.Remaining()>.27f);++n)Step(s);
  Command jump;jump.jump=true;Step(s,jump);Step(s,{},52);
  Check(s.Height()>H::leap && s.Watch().hunt.phase==H::Phase::Return && s.Health()==hp,"Jump did not avoid the stamp");
  Check(s.Load(stamp),"Stamp restore");
  for(int n=0;n<480 && s.Watch().hunt.phase!=H::Phase::Return;++n)Step(s);
  Check(s.Health()<hp,"A grounded hero ignored the stamp");
  Command drink;drink.usePotion=true;Step(s,drink);
  // A second collision at the same shattered barrier cannot count twice.
  for(int n=0;n<900 && s.Watch().hunt.phase!=H::Phase::Stamp;++n)Step(s);
  Check(s.Watch().hunt.phase==H::Phase::Stamp && s.Watch().hunt.broken==1 && s.Watch().hunt.Armoured(),"Reused a broken stake");
  for(int n=0;n<3800 && s.Health()>0;++n)Step(s);
  Check(!s.Health() && !s.Watch().hunt.Active() && !s.TargetActor(),"Death did not clear the field");
  Roundtrip(s);
  Command rise;rise.respawn=true;Step(s,rise);Order(s,O::Hunt);Step(s,horn);
  Check(s.Watch().hunt.Active() && !s.Watch().hunt.broken,"Hunt retry kept broken stakes");
  Command right;right.movement={1,0};
  Step(s,right,78);
  for(int n=0;n<680 && s.Watch().hunt.phase!=H::Phase::Stamp;++n)Step(s);
  Check(s.Watch().hunt.phase==H::Phase::Stamp && !s.Watch().hunt.broken,"Missed the stakes but gained a break");
}
}
int main()try {
  for(int hz:{30,60,144})for(auto hero:{ClassId::Warrior,ClassId::Mage})HuntRoad(hz,hero);
  HuntFailures();
  DeferOven();
  BreadRoad(30,0,0,-1);BreadRoad(60,2,5,1);BreadRoad(144,7,7,2);
  for(int hz:{30,60,144})for(unsigned miss:{0u,2u,7u})LanternRoad(hz,miss);
  AidAndSignal();
  LanternEdges();
  for(int hz:{30,60,120,144}) for(int take:{0,1,2}) Routes(hz,take);
  Progress();WithdrawAndReturn();AlarmLifecycle();
  std::cout<<"PASS: contract branches, grain, ovens, interruption, pursuit, death, travel, saves and rewards\n";
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}
