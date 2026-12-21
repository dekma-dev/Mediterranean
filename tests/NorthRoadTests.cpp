#include "tests/NorthFixture.h"
#include <iostream>

namespace {
using namespace northtest;
using O=WatchOrder;
void Check(bool ok,const char* why) {if(!ok)throw std::runtime_error(why);}
void Step(Simulation& s,Command c={},int steps=1) {while(steps-->0)s.Update(1.f/120,c);}
void Resume(Simulation& s) {
  const auto data=s.Save();
  Check(s.Load(data) && data==s.Save(),"North state round-trip");
}
void Reject(Simulation& s,const std::string& data) {
  const auto before=s.Save();
  Check(!s.Load(data) && before==s.Save(),"Corrupt road state accepted or partially applied");
}

void Route(const std::string& ledger,bool alarm,int take,int hz) {
  Simulation s;
  Check(s.Load(ledger) && s.Watch().rung==alarm,"Missing gate outcome");
  const auto original=s.Combatants().size();
  const auto quest=s.CurrentQuest();
  const int gold=s.Gold(),xp=s.Experience();
  Step(s,Order(O::North));
  Check(s.Watch().north.phase==P::Waiting && s.Combatants().size()==original+2,"Missing northern roster");
  Check(s.Watch().north.radius==(alarm?4.f:3.f),"Southern warning did not matter");
  bool boss=false,warning=false,runner=false,exchange=false,stood=false;
  int turns=0,payout=0;
  bool prev=false;
  for(int f=0;f<47*hz && !s.Watch().north.paid;++f) {
    s.Update(1.f/hz,Play(s,take));
    const auto n=s.Watch().north;
    for(unsigned i=0;i<s.VisualEventCount();++i)payout+=s.VisualEvents()[i].kind==CombatVisualKind::WatchPaid;
    Check(s.Health()>0,"Scripted outcome lost the hero");
    if(n.paid)break;
    const auto* officer=watchtest::Find(s,N::officer);
    Check(!!officer && watchtest::Find(s,N::messenger),"Actor missing before completion");
    if(n.looking && !prev)++turns;
    prev=n.looking;
    warning|=n.suspicion>0;
    runner|=n.phase==P::Running;
    if(n.phase==P::Exchange && n.heard>.5f && !exchange) {
      exchange=true;
      if(hz==120)Resume(s);
    } else if(officer->windup>0 && officer->bossAttack!=0 && !boss) {
      boss=true;
      if(hz==120) {
        const auto strike=officer->bossAttack,next=officer->nextBossAttack;
        Resume(s);
        const auto* loaded=watchtest::Find(s,N::officer);
        Check(loaded && loaded->bossAttack==strike && loaded->nextBossAttack==next,"Captain changed his committed attack");
      }
    }
    if(n.raising>0)stood=true;
    if(hz==60 && f%(2*hz)==0 && !n.raising) {
      Simulation restored;
      Check(restored.Load(s.Save()) && restored.Save()==s.Save(),"Travel checkpoint rejected");
    }
  }
  const auto n=s.Watch().north;
  Check(n.paid && n.phase==(take==0?P::Password:take==1?P::Intercept:P::Exposed),"Incorrect ending");
  Check(take!=0 || (turns==2 && !warning && exchange && !boss),"Missing covert exchange");
  Check(take!=2 || (warning && runner && boss),"Alert did not become a joint encounter");
  Check(stood && payout==1 && s.Gold()==gold+(take==0?35:take==1?30:20) && s.Experience()==xp+60,
        "Signal reward missing or repeated");
  Check(s.CurrentQuest()==quest && s.Combatants().size()==original && !s.Watch().tracking,"Road replaced the main story");
  Resume(s);
  Command repeat;repeat.interact=true;Step(s,repeat,200);
  Step(s,Order(O::Home));Check(s.Watch().atVillage,"Northern return coach");
  Step(s,Order(O::North));Step(s,Order(O::Trace));
  Check(s.Watch().north.atRoad && s.Watch().north.paid && !s.Watch().tracking && s.Watch().north.phase==n.phase &&
        s.Gold()==gold+n.Reward() && s.Experience()==xp+60 && !watchtest::Find(s,N::messenger),"Revisit restarted the signal");
  Resume(s);
  Step(s,Order(O::Road));Check(s.Watch().atPass && !watchtest::Find(s,GateWatch::first),"South stop respawned a sentry");
  Step(s,Order(O::North));Check(s.Watch().north.atRoad,"No cross-island coach");
  Step(s,Order(O::Home));Step(s,Order(O::Road));Check(s.Watch().atPass,"No south coach");
  Step(s,Order(O::Home));Resume(s);
  Check(s.Watch().atVillage && s.Gold()==gold+n.Reward() && s.Experience()==xp+60,"Coach duplicated payout");
  if(hz==120) {
    Check(s.EnterGateDrill() && !s.Watch().north.Started() && s.LeaveGateDrill(),"Drill isolation");
    Check(s.Watch().north.paid,"Paid outcome lost during rehearsal");
  }
  std::cout<<hz<<" Hz gate "<<alarm<<" route "<<take<<" gold "<<s.Gold()<<" xp "<<s.Experience()<<'\n';
}
void SecondChance(const std::string& ledger) {
  Simulation s;
  Check(s.Load(ledger),"Lost gate outcome");
  Step(s,Order(O::North));
  for(int i=0;i<800 && s.Watch().north.phase!=P::Running;++i)Step(s,Play(s,2));
  Check(s.Watch().north.phase==P::Running,"Crowding did not alarm the courier");
  Resume(s);
  for(int i=0;i<720 && !s.Watch().north.Fight();++i)Step(s,Play(s,1));
  Check(s.Watch().north.phase==P::Intercept && watchtest::Find(s,N::officer)->state==EnemyState::Idle,
        "An early hit during flight should prevent the joint attack");
  Resume(s);
  Step(s,Order(O::Home));Check(!s.Watch().atVillage,"Escape during interception");
  Check(s.Load(ledger),"Restore gate before ambush");
  Step(s,Order(O::North));
  for(int i=0;i<2400 && s.Watch().north.phase!=P::Exchange;++i)Step(s,Play(s,0));
  Check(s.Watch().north.phase==P::Exchange,"No exchange before ambush");
  for(int i=0;i<360 && !s.Watch().north.Fight();++i)Step(s,Play(s,1));
  Check(s.Watch().north.phase==P::Exposed,"Late hit split two guards in speaking range");
  Resume(s);
}
void Lifecycle(const std::string& ledger) {
  Simulation s;
  Step(s,Order(O::North));Step(s,Order(O::Trace));
  Check(!s.Watch().north.Started() && !watchtest::Find(s,113),"Sequence bypass before ledger");
  Check(s.Load(ledger) && ledger.find("NORTH ")==std::string::npos,"Older ledger save");
  Step(s,Order(O::Home));Step(s,Order(O::Trace));
  Check(s.Watch().atVillage && s.Watch().north.Active() && s.Watch().tracking,"Walking route");
  Step(s,Order(O::Untrack));Step(s,{},1200);
  Check(s.Watch().north.phase==P::Waiting && !s.Watch().tracking,"Runner left without player");
  Step(s,Order(O::North));
  for(int i=0;i<800 && !s.Watch().north.looking;++i)Step(s,Play(s,0));
  Check(s.Watch().north.looking && !s.EnterGateDrill(),"Rehearsal suspended a live pursuit");
  Step(s,Order(O::Home));Check(!s.Watch().atVillage,"Coach escaped a live pursuit");
  Resume(s);
  auto data=s.Save();
  auto bad=data;bad.replace(bad.find("SENTRY 114"),10,"SENTRY 113");Reject(s,bad);
  bad=data;bad.replace(bad.find("NORTH 2"),7,"NORTH 7");Reject(s,bad);
  Reject(s,data.substr(0,data.find("SENTRY 114")));
  Reject(s,data+data.substr(data.find("NORTH ")));
  // Losing sight indefinitely must cost the password.
  Step(s,{},21*120);
  Check(s.Watch().north.phase==P::Exposed,"Lost the courier and still learned password");
  Resume(s);
  Check(s.Load(ledger),"Reset checkpoint");
  Step(s,Order(O::North));
  for(int f=0;f<22*120 && s.Watch().north.raising<=0;++f)Step(s,Play(s,0));
  Check(s.Watch().north.raising>0,"Signal action");
  const auto partial=s.Save();
  Command c;c.movement={1,0};Step(s,c);
  Check(s.Watch().north.raising==0 && !s.Watch().north.paid,"Moving should interrupt signal");
  Check(s.Load(partial) && !s.Watch().north.raising && !s.Watch().north.paid,"Loading completed the signal");
  Check(s.Load(ledger),"Reload southern gate");
  Step(s,Order(O::North));
  for(int f=0;f<1800 && !s.Watch().north.Fight();++f)Step(s,Play(s,2));
  Check(s.Watch().north.phase==P::Exposed,"Runner did not summon the captain");
  for(int f=0;f<40*120 && s.Health()>0;++f)Step(s);
  Check(s.Health()==0,"No consequence for standing in the assault");
  c={};c.respawn=true;Step(s,c);
  Check(s.Watch().north.phase==P::Exposed && s.Watch().atVillage,"Death cleared the warning");
  Resume(s);
  Step(s,Order(O::North));
  Check(s.Watch().north.atRoad && s.Watch().north.phase==P::Exposed,"Failed to return after death");
}
}
int main()try {
  for(bool alarm:{false,true}) {
    const auto ledger=Ledger(alarm);
    for(int hz:{30,60,120,144})for(int route=0;route<3;++route)Route(ledger,alarm,route,hz);
    SecondChance(ledger);Lifecycle(ledger);
  }
  std::cout<<"PASS: two ledgers, three endings, pursuit, saved captain strikes, interrupted signal, death, isolated drills\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
