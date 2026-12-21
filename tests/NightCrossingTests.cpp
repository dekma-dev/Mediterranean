#include "tests/CrossingFixture.h"
#include <iostream>
namespace {
using namespace nighttest;
void Check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
void Step(Simulation& s,const Command& cmd={},int ticks=1) {while(ticks-->0)s.Update(1.f/120,cmd);}
void Restore(Simulation& s) {
  const auto data=s.Save();
  Check(s.Load(data) && s.Save()==data,"Crossing save changed on round trip");
}
void Bad(Simulation& s,const std::string& data) {
  const auto before=s.Save();
  Check(!s.Load(data) && s.Save()==before,"Broken crossing save altered campaign");
}
void Path() {
  WorldMap map;
  for(int i=0;i<=500;++i) {
    const auto q=Night::Path(.002f*i);
    Check(map.CanStand(q,1.05f),"Walking pair collides on road");
    Check(map.CanTravel(q,Night::Path(.002f*i+.068f),.45f),"Unsafe lead position");
  }
  for(auto p:Night::posts)Check(map.CanStand(p,.55f),"Blocked lookout");
  Check(map.CanStand({1.84f,-7.25f},.75f),"Blocked home");
}
void Journey(const std::string& start,int hz,unsigned mode) {
  Simulation s;Check(s.Load(start),"Old infirmary profile");
  auto gold=s.Gold(),xp=s.Experience();
  const auto count=s.Combatants().size();
  const auto quest=s.CurrentQuest();
  Step(s,Order(O::Night));
  Check(s.Watch().night.Active() && s.Combatants().size()==count+2,"Start night");
  Check(!s.EnterGateDrill(),"Trial reset escape");
  Restore(s);
  int receipts=0,alerts=0;bool paused=false,interrupted=false;
  for(int f=0;f<55*hz && s.Watch().night.Active();++f) {
    auto before=s.Watch().night;
    s.Update(1.f/hz,Lead(s,mode));
    auto n=s.Watch().night;
    Check(n.u>=before.u && n.u-before.u<=.09f/hz,"Group path jump");
    Check(s.Health()>0 && n.breath>=0 && n.breath<=1,"Invalid party health");
    for(unsigned j=0;j<s.VisualEventCount();++j) {
      const auto k=s.VisualEvents()[j].kind;
      receipts+=k==CombatVisualKind::WatchPaid;
      alerts+=k==CombatVisualKind::WatchAlarm;
    }
    if(!paused && (n.exposure[0]>.22f || n.exposure[1]>.22f || (!mode && !n.lit))) {
      paused=true;Restore(s);
    }
    if(!interrupted && n.Fighting() && !s.Attacking()) {interrupted=true;Restore(s);}
  }
  const auto n=s.Watch().night;
  Check(n.Home() && n.alarm==mode && paused && (!mode || interrupted),"Wrong patrol result");
  Check(alerts==int((mode&1)+(mode>>1)) && receipts==1,"Alarm or delivery emitted twice");
  Check(s.Watch().atVillage && !s.Watch().tracking && s.Combatants().size()==count && s.CurrentQuest()==quest,"Incorrect village state");
  Check(s.Experience()==xp+60 && s.Gold()==gold+40-10*alerts,"Wrong night payment");
  Restore(s);
  Step(s,{},400);Step(s,Order(O::Infirmary));Step(s,Order(O::Night));
  Check(s.Watch().night.Home() && s.Watch().convoy.atCart && s.Experience()==xp+60 && s.Gold()==gold+n.Reward(),"Repeat payment");
}
void Recovery(const std::string& start) {
  Simulation s;Step(s,Order(O::Night));Check(!s.Watch().night.Active(),"Bypassed delivery");
  Check(s.Load(start) && start.find("EVAC ")==start.npos,"Old save incompatibility");
  Step(s,Order(O::Home));Step(s,Order(O::Night));Check(!s.Watch().night.Active(),"Started outside camp");
  Step(s,Order(O::Infirmary));Step(s,Order(O::Night));Step(s,Order(O::Untrack));
  Step(s,{},360);const auto mark=s.Watch().night.u;
  Step(s,{},240);Check(!s.Watch().tracking && s.Watch().night.u==mark,"Abandoned escort kept moving");
  Step(s,Order(O::Trace));Check(s.Watch().tracking,"No night tracking");Restore(s);
  const auto snap=s.Save();
  auto bad=snap;bad.replace(bad.find("EVAC 1"),6,"EVAC 2");Bad(s,bad);
  bad=snap;bad.replace(bad.find("SENTRY 119"),10,"SENTRY 118");Bad(s,bad);
  bad=snap;bad.replace(bad.find("EVAC 1 ")+7,bad.find("SENTRY 119")-bad.find("EVAC 1 ")-7,"0 0 1 1 4 0 0\n");Bad(s,bad);
  bad=snap;bad.erase(bad.find("CONVOY "),bad.find("EVAC ")-bad.find("CONVOY "));Bad(s,bad);
  Command cover;cover.interact=true;Step(s,cover);
  for(int i=0;i<20*120;++i) {
    auto c=Lead(s,0);c.interact=false;Step(s,c);
  }
  auto n=s.Watch().night;
  Check(!n.lit && n.breath==0 && !n.alarm && n.u>.45f && n.u<.68f,"Darkness cost");
  Restore(s);Step(s,{},100);Check(s.Watch().night.u==n.u,"Exhaustion ignored");
  Step(s,cover);Step(s,{},30);Check(s.Watch().night.breath>0 && s.Watch().night.u>n.u,"Light did not revive march");
  Check(s.Load(snap),"Return to lookout");
  for(int i=0;i<15*120 && !s.Watch().night.alarm;++i)Step(s,Lead(s,3));
  Check(s.Watch().night.Fighting(),"No alarm");
  for(int i=0;i<75*120 && s.Health()>0;++i)Step(s);
  Check(s.Health()==0,"Unguarded patrol did no damage");
  Command spawn;spawn.respawn=true;Step(s,spawn);Step(s,{},380);Restore(s);
  Check(s.Watch().atVillage && s.Watch().night.alarm==1,"Death lost alert");
  Step(s,Order(O::Rejoin));
  Check(s.Watch().night.distance<3,"Rejoin failed");
  for(int i=0;i<60*120 && s.Watch().night.Active();++i)Step(s,Lead(s,1));
  Check(s.Watch().night.Home() && s.Watch().night.alarm==1,"Return after death failed");
}
}
int main()try {
  Path();
  const auto start=nighttest::Hospital();
  for(int hz:{30,60,120,144})for(unsigned mode:{0u,1u,2u,3u}) {
    std::cout<<"Crossing "<<hz<<" Hz, mask "<<mode<<'\n';
    Journey(start,hz,mode);
  }
  Recovery(start);
  std::cout<<"PASS: night crossing, 16 endings, alarm persistence, breath, rescue and return\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
