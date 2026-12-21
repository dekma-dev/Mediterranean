#include "tests/WatchFixture.h"
#include "game/CommandExecution.h"
#include <iostream>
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
int main()try {
  for(int hz:{30,60,120,144}) for(int take:{0,1,2}) Routes(hz,take);
  Progress();WithdrawAndReturn();AlarmLifecycle();
  std::cout<<"PASS: contract branches, interruption, pursuit, death, travel, save validation and rewards\n";
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}
