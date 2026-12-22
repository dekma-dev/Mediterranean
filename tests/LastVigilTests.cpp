#include "tests/LastVigilFixture.h"
#include <iostream>

namespace {
using namespace vigiltest;
void Check(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
void Reload(Simulation& s){
  const auto txt=s.Save();
  if(!s.Load(txt) || s.Save()!=txt) {
    std::cerr<<txt.substr(txt.find("TIMBER "))<<std::endl;
    throw std::runtime_error("Vigil reload");
  }
}
void Reject(Simulation& s,const char* row) {
  auto txt=s.Save(),wrong=txt;
  auto pos=txt.find("VIGIL ");
  wrong.replace(pos,txt.find('\n',pos)-pos,row);
  Check(!s.Load(wrong) && txt==s.Save(),"Accepted invalid receipt");
}
void Run(const std::string& data,int hz,O plan,unsigned miss,bool expectFailure=false) {
  Simulation s;
  Check(s.Load(data),"Delivery save");
  const auto w=s.Watch();
  Check(w.atVillage && w.vigil.Offer(),"Wrong delivery");
  const auto gold=s.Gold(),xp=s.Experience();
  const auto quest=s.CurrentQuest();
  s.Update(.01f,Order(O::Sawmill));Check(s.Watch().after.atMill,"Coach outbound");
  s.Update(.01f,Order(plan));Check(s.Watch().vigil.Offer(),"Supplied away from post");
  s.Update(.01f,Order(O::MillHome));
  if(w.after.cargo.Count()<2){
    s.Update(.01f,Order(O::SplitStores));Check(s.Watch().vigil.Offer(),"Created extra crate");
  }
  s.Update(.01f,Order(plan));
  const auto start=s.Watch().vigil;
  Check(start.Ready() && start.oil+start.repairs==w.after.cargo.Count() && s.Watch().tracking,"Stores");
  Check(start.kits==(plan==O::SplitStores?1:plan==O::RepairKits?w.after.cargo.Count():0),"Allocation");
  Reload(s);
  Reject(s,"VIGIL 1 3 3 0 0 0 3 3 0 0 0");
  Reject(s,"VIGIL 2 0 0 0 0 0 3 3 5 0 1");
  Reject(s,"VIGIL 6 0 0 0 7 8 3 3 0 0 0");
  Reject(s,"VIGIL 2 0 0 0 0 0 3 3 4 2 0");
  if(!w.after.cargo.Count()) {
    Reject(s,"VIGIL 3 0 0 0 3 2 3 3 2 0 0");
    Reject(s,"VIGIL 3 0 0 0 3 0 0 3 2 0 0");
  }
  unsigned parries=0,hits=0,blocks=0,fixes=0;
  bool active=false,armed=false,checkSalvo=false,exposure=false;
  for(int i=0;i<100*hz;++i) {
    const auto a=s.Watch().vigil;
    if(a.Paid() || a.phase==P::Failed || s.Health()<=0)break;
    if(a.InField() && !active) {
      Check(!s.CanTakeCoach() && a.Incoming(),"Allowed travel in combat");
      s.Update(.01f,Order(O::North));Check(s.Watch().vigil.InField() && !s.Watch().north.atRoad,"Escaped by coach");
      s.Update(.01f,Order(O::RepairKits));Check(s.Watch().vigil.kits==start.kits,"Refit mid fight");
      active=true;
    }
    s.Update(1.f/hz,Step(s,miss));
    const auto v=s.Watch().vigil;
    if(v.armed && !armed){armed=true;Reload(s);}
    if(v.Incoming() && v.remaining<V::flight && !checkSalvo){checkSalvo=true;Reload(s);}
    if(v.shots>a.shots) {
      if(v.pulse==V::Pulse::Return){
        ++parries;
        for(const auto& e:s.Combatants())if(V::Member(e.id) && e.health>0 && e.exposed>4)exposure=true;
      }
      hits+=v.pulse==V::Pulse::Hit;blocks+=v.pulse==V::Pulse::Shield;
    }
    if(v.repairs<a.repairs)++fixes;
    if(v.phase!=a.phase || v.repairs<a.repairs || v.shots>a.shots)Reload(s);
    Check(w.defence.wall==s.Watch().defence.wall && w.after.cargo.boxes==s.Watch().after.cargo.boxes &&
          quest==s.CurrentQuest(),"Campaign changed");
  }
  const auto v=s.Watch().vigil;
  std::cout<<hz<<"Hz, crates "<<w.after.cargo.Count()<<", phase "<<int(v.phase)<<", HP "<<s.Health()
           <<", parried "<<parries<<", blocked "<<blocks<<", hits "<<hits<<", fixes "<<fixes<<" "<<s.Message()<<std::endl;
  Check(active && checkSalvo,"No waves");
  if(expectFailure) {
    Check(v.phase==P::Failed && s.Gold()==gold && s.Experience()==xp && v.repairs==start.kits &&
          v.oil==start.oil && v.shots==0,"No clean failure");
    Reload(s);
    for(int i=0;i<8*hz && !s.Watch().vigil.Fighting();++i)
      s.Update(1.f/hz,s.Health()<=0?Use():s.Watch().vigil.atHearth?Use():Go(s,V::hearth));
    Check(s.Watch().vigil.Fighting(),"No retry");
    return;
  }
  Check(v.Paid() && v.shots==7 && !s.Watch().tracking && v.counters==parries && armed,"No finish");
  Check(hits+blocks+parries==7 && (miss || (parries==7 && exposure)),"Bad impact");
  if(miss && start.oil)Check(blocks>0,"No oil consumed");
  if(miss && start.kits)Check(fixes>0,"No lamp repaired");
  s.Update(.01f,Use());s.Update(.01f,Order(plan));Reload(s);
  Check(s.Gold()==gold+v.Reward() && s.Experience()==xp+V::xp && s.Watch().vigil.Paid(),"Payout");
  s.Update(.01f,Order(O::Sawmill));Check(s.Watch().after.atMill,"Travel lost after payment");
}
void Retreat(const std::string& data) {
  Simulation s;
  Check(s.Load(data),"Retreat setup");
  s.Update(.01f,Order(O::SplitStores));
  for(int n=0;n<2400 && !s.Watch().vigil.armed;++n)s.Update(1.f/120,Step(s));
  Check(s.Watch().vigil.armed,"Did not arm before retreat");
  const auto gold=s.Gold();
  const auto quest=s.CurrentQuest();
  for(int i=0;i<1200 && s.Watch().vigil.InField();++i) {
    auto move=Go(s,{0,-41});move.sprint=true;
    s.Update(1.f/120,move);
  }
  const auto v=s.Watch().vigil;
  Check(v.phase==P::Failed && s.Health()>0 && !v.armed && !v.remaining && v.oil==1 && v.repairs==1 &&
        s.Gold()==gold && s.CurrentQuest()==quest,"Retreat lost supplies or campaign");
  for(const auto& e:s.Combatants())Check(!V::Member(e.id),"Leaked raider");
  Reload(s);
}
}
int main()try{
  const auto empty=Delivery(0,true);
  for(int hz:{30,60,120,144})Run(empty,hz,O::LampOil,0);
  Run(empty,60,O::LampOil,127,true);
  Run(Delivery(1),60,O::RepairKits,1);
  const auto both=Delivery(3);
  Retreat(both);
  Run(both,120,O::LampOil,3);
  Run(both,60,O::SplitStores,3);
  Run(both,30,O::RepairKits,3);
  return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
