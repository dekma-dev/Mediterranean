#include "tests/DrownedQuayFixture.h"
#include <iostream>
namespace {
using namespace quaytest;
void Check(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
void Resume(Simulation& s) {
  const auto data=s.Save();
  if(!s.Load(data) || data!=s.Save()) {
    std::cerr<<data.substr(data.find("FEVER "))<<std::endl;
    throw std::runtime_error("Quay roundtrip");
  }
}
void Reject(Simulation& s,const std::string& row) {
  auto data=s.Save();const auto original=data;
  auto at=data.find("QUAY ");
  data.replace(at,data.find('\n',at)-at,row);
  Check(!s.Load(data) && original==s.Save(),"Bad quay record accepted");
}
void Tide(const std::string& profile) {
  Simulation s;Check(s.Load(profile),"Load tide");
  constexpr float dt=1.f/60;
  for(int i=0;i<600 && !s.Watch().quay.Crossing();++i)s.Update(dt,Sail(s,false));
  Check(s.Watch().quay.Crossing(),"Reach wreck");
  s.Update(dt,Order(O::Beacon));
  Check(!s.Watch().quay.beacon,"Changed committed route");
  for(int i=0;i<600 && s.Watch().quay.tide<Q::ebb+.2f;++i) {
    if(s.Watch().quay.stake==0)s.Update(dt,{});
    else s.Update(dt,Go(s,Q::stakes[0]));
  }
  Check(s.Watch().quay.safe && s.Watch().quay.stake==0,"Reach shelter");
  s.Update(dt,Use());Check(!s.Watch().quay.links,"Cut submerged chain");
  Resume(s);
  const auto sheltered=s.Save();
  for(int i=0;i<210;++i)s.Update(dt,{});
  Check(!s.Watch().quay.faults,"Tide hit shelter");
  Check(s.Load(sheltered),"Restore rising tide");
  for(int i=0;i<210;++i)s.Update(dt,Go(s,Q::centre));
  Check(s.Watch().quay.faults==1 && !s.Watch().quay.safe,"Crest missed exposed player");
  Resume(s);
  Check(s.Load(profile),"Restore tower");
  for(int i=0;i<600 && !s.Watch().quay.atTower;++i)s.Update(dt,Sail(s,true));
  Check(s.Watch().quay.atTower && !s.Watch().quay.Aligned(),"Reach dark mirror");
  s.Update(dt,Use());Check(!s.Watch().quay.links,"Lit unaligned mirror");
}
void FirstFront(const std::string& profile,bool tower) {
  Simulation s;Check(s.Load(profile),"Load first front");
  constexpr float dt=1.f/120;
  for(int i=0;i<120*35 && !s.Watch().quay.Fighting();++i)s.Update(dt,Sail(s,tower));
  Check(s.Watch().quay.Fighting(),"Reach first front");
  const auto arrival=s.Save();
  bool protectedHit=false,beamHit=false;
  for(int i=0;i<120*6 && s.Watch().quay.Fighting();++i) {
    const auto q=s.Watch().quay;
    const float health=s.Health();
    float before[2]{};
    for(const auto& e:s.Combatants())if(Q::Member(e.id))before[e.id-Q::first]=e.health;
    Command c;
    if(std::abs(s.Player().x-q.Gap())>.39f)c.movement=Go(s,{q.Gap(),s.Player().z}).movement;
    s.Update(dt,c);
    const auto after=s.Watch().quay;
    if(!(q.contacts&1) && (after.contacts&1)) {
      Check(!after.faults && after.safe,"Clean crossing");
      if(s.Watch().fever.thunder) {
        for(const auto& e:s.Combatants())if(Q::Member(e.id))Check(e.exposed>3.95f,"Thunder not applied");
      } else Check(s.Health()==std::min(s.MaxHealth(),health+24),"Refuge amount");
      protectedHit=true;
      Resume(s);
    }
    for(const auto& e:s.Combatants())if(Q::Member(e.id)) {
      const auto k=e.id-Q::first;
      if(e.health<before[k]) {
        Check(tower && before[k]-e.health==55 && e.exposed>3.4f,"Unexpected support damage");
        beamHit=true;
      }
    }
  }
  Check(protectedHit && beamHit==tower,"First front mechanics");
  Check(s.Load(arrival),"Restore capstan");
  for(int i=0;i<60*120 && s.Health()>0;++i)s.Update(dt,{});
  const auto q=s.Watch().quay;
  Check(s.Health()<=0 && q.stage==Leg::Ready && q.links==3 && !q.contacts && !q.clock,"Death reset");
}
void Run(const std::string& profile,int hz,bool tower,bool fault,bool flee) {
  Simulation s;Check(s.Load(profile),"Chart load");
  const auto start=s.Watch();const int gold=s.Gold(),xp=s.Experience();
  Check(start.fever.Paid() && start.quay.Offer(),"Offer after Miron");
  const float dt=1.f/hz;
  s.Update(dt,Order(O::Ford));Check(s.Watch().quay.Offer(),"Skipped wreck");
  s.Update(dt,Order(O::Chart));
  Check(s.Watch().quay.stage==Leg::Survey,"Chart departure");
  Reject(s,"QUAY 1 1 0 0 0 0 0 0");
  Reject(s,"QUAY 4 0 2 0 0 0 0 0");
  Reject(s,"QUAY 8 1 3 4 1 0 0 0");
  Reject(s,"QUAY 4 1 3 0 13 0 0 0");
  Reject(s,"QUAY 3 1 3 0 12 2 0 0");
  int state=-1;
  bool started=false,returned=false,wave=false,freed=false;
  for(int i=0;i<100*hz && !s.Watch().quay.Paid();++i) {
    const auto w=s.Watch();
    const auto q=w.quay;
    const int key=1000*int(q.stage)+100*q.links+10*q.salvo+q.contacts;
    if(state!=key){Resume(s);state=key;}
    Check(s.Gold()==gold && s.Experience()==xp,"Early payment");
    Check(w.fever.thunder==start.fever.thunder && w.fever.Reward()==start.fever.Reward() &&
      start.wagon.Supplies()==w.wagon.Supplies(),"Changed history");
    if(q.Fighting()) {
      if(!started) {
        Check(q.beacon==tower && q.alive==(tower?2:1),"Route roster");
        Reject(s,"QUAY 5 0 3 0 1 0 3 1");
        Reject(s,"QUAY 5 1 3 0 1 0 7 0");
        Check(!s.CanTakeCoach(),"Fight travel");started=true;
      }
      if(q.contacts&1)wave=true;
      if(flee && !returned && wave){s.Update(dt,Go(s,Q::landing));continue;}
      s.Update(dt,Breakers(s,fault));
    } else {
      if(started && q.stage==Leg::Ready && flee) {
        Check(q.links==3 && !q.contacts && !q.clock && q.beacon==tower,"Route lost on retreat");
        returned=true;
      }
      if(q.Report())freed=true;
      if(s.Health()<=0)break;
      s.Update(dt,Sail(s,tower));
    }
  }
  const auto q=s.Watch().quay;
  if(!q.Paid())std::cerr<<hz<<" beacon "<<tower<<" stage "<<int(q.stage)<<" at "<<s.Player().x<<","<<s.Player().z
    <<" links "<<q.links<<" clock "<<q.clock<<" faults "<<q.faults<<" hp "<<s.Health()<<" "<<s.Message()<<std::endl;
  Check(q.Paid() && started && wave && freed && (!flee || returned),"Incomplete route");
  Check(q.faults==unsigned(fault),"Incorrect wave hits");
  Check(s.Gold()==gold+q.Reward() && s.Experience()==xp+Q::xp,"Quay receipt");
  Resume(s);s.Update(dt,Use());s.Update(dt,Order(O::Chart));
  Check(s.Watch().quay.Paid() && s.Gold()==gold+q.Reward() && !s.Watch().tracking,"Repeat collection");
}
}
int main()try {
  const auto ford=Chart(),tower=Chart(true);
  Tide(ford);
  FirstFront(ford,false);FirstFront(tower,true);
  Run(ford,30,false,false,false);Run(tower,60,true,false,false);
  Run(ford,120,true,true,false);Run(tower,144,false,false,true);
  return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
