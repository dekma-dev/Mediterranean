#include "tests/TollhouseFixture.h"
#include <iostream>

namespace {
using namespace tolltest;
void Check(bool condition,const char* what){if(!condition)throw std::runtime_error(what);}
void Restore(Simulation& s) {
  auto data=s.Save();
  if(!s.Load(data) || s.Save()!=data) {
    std::cerr<<data.substr(data.find("SALT "))<<std::endl;
    throw std::runtime_error("Tollhouse save drift");
  }
}
void Reject(Simulation& s,const char* line) {
  const auto original=s.Save();auto bad=original;
  auto pos=bad.find("TOLL ");bad.replace(pos,bad.find('\n',pos)-pos,line);
  Check(!s.Load(bad) && s.Save()==original,"Invalid toll record");
}
void Consequences(const std::string& start) {
  constexpr float dt=1.f/60;
  Simulation s;Check(s.Load(start),"Spent medicine start");
  auto saved=s.Save();
  const auto at=saved.find("SALT ");
  auto i=at;
  for(unsigned word=0;word<5;++word)i=saved.find(' ',i)+1;
  Check(saved[i]=='2',"Missing initial medicine");
  saved[i]='0';
  Check(s.Load(saved) && !s.FieldDoses(),"Spent both doses");
  const auto expected=s.Watch().toll.proof;
  Check(expected!=Customs::Proof::Warrant,"Empty satchel created a warrant");
  s.Update(dt,Order(O::TollRoad));
  for(int n=0;n<360 && !s.Watch().toll.here;++n)s.Update(dt,Go(s,s.Watch().toll.goal));
  for(int n=0;n<380 && !s.Watch().toll.Lit();++n)s.Update(dt,{});
  Check(s.Watch().toll.Lit() && s.Watch().toll.here,"Searchlight never crossed");
  s.Update(dt,Use());
  Check(s.Watch().toll.stage==LegT::Evidence,"Evidence accepted in light");
  Restore(s);
  for(int n=0;n<1440 && !s.Watch().toll.Racing();++n)s.Update(dt,Intercept(s));
  Check(s.Watch().toll.Racing(),"Missing lift");
  for(int n=0;n<180 && Customs::Dist(s.Player(),Customs::brakes[1])>1.4f;++n) {
    auto c=Go(s,Customs::brakes[1]);c.sprint=true;s.Update(dt,c);
  }
  Check(Customs::Dist(s.Player(),Customs::brakes[1])<1.6f,"East lever unreachable");
  s.Update(dt,Use());
  Check(!s.Watch().toll.catches,"Pulled the brakes in reverse order");
  for(int n=0;n<480 && s.Watch().toll.Racing();++n)s.Update(dt,{});
  for(int n=0;n<2700 && !s.Watch().toll.Fighting();++n)s.Update(dt,Intercept(s));
  Check(s.Watch().toll.Fighting(),"Fight after lost cargo");
  for(int n=0;n<300 && s.Watch().toll.Fighting();++n)s.Update(dt,Go(s,Customs::lever));
  Check(s.Watch().toll.stage==LegT::Sealed && !s.Watch().toll.clock && s.Watch().toll.catches==2 &&
        !s.TargetActor() && !s.FieldDoses() && s.Watch().toll.proof==expected,"Retreat lost progress");
  Restore(s);
  for(int n=0;n<400 && !s.Watch().toll.Fighting();++n)s.Update(dt,Intercept(s));
  Check(s.Watch().toll.Fighting(),"Could not retry");
  for(int n=0;n<60*130 && s.Health()>0;++n)s.Update(dt,{});
  Check(s.Health()<=0 && s.Watch().toll.stage==LegT::Sealed && !s.Watch().toll.round &&
        !s.Watch().toll.clock && s.Watch().toll.catches==2 && s.Watch().toll.faults<=3,"Death did not reset encounter");
}
void Journey(const std::string& start,int hz,bool deal,bool missed,bool retry) {
  Simulation s;Check(s.Load(start),"Old mill save");
  const auto w=s.Watch();
  Check(w.toll.Offer() && w.mill.Paid() && w.mill.atLea && s.CanTakeCoach(),"No carriage");
  const auto proof=w.toll.proof;
  Check(proof==(!w.mill.HasMedicine()?Customs::Proof::Warrant:w.quay.beacon?Customs::Proof::Witness:Customs::Proof::Ledger),"Wrong evidence");
  const int gold=s.Gold(),xp=s.Experience();
  const float dt=1.f/hz;
  s.Update(dt,Order(O::Trial));Check(s.Watch().toll.Offer(),"Early arrest");
  s.Update(dt,Order(O::TollRoad));Check(s.Watch().toll.stage==LegT::Evidence,"No departure");
  Reject(s,"TOLL 0 0 0 0 0 0");
  Reject(s,"TOLL 1 2 0 0 0 0");
  Reject(s,"TOLL 2 0 0 1 0 0");
  Reject(s,"TOLL 3 0 1 0 0 8");
  Reject(s,"TOLL 4 0 1 0 0 0");
  Reject(s,"TOLL 5 0 2 8 0 6");
  Reject(s,"TOLL 8 0 2 0 0 0");
  int key=-1;bool secured=false,blocked=false,hit=false,escaped=false;
  for(int i=0;i<hz*110 && !s.Watch().toll.Paid() && s.Health()>0;++i) {
    auto t=s.Watch().toll;
    const int now=int(t.stage)*100+int(t.catches)*10+int(t.round);
    if(now!=key){Restore(s);key=now;}
    Check(s.Gold()==gold && s.Experience()==xp && s.Watch().mill.Reward()==w.mill.Reward(),"Lost payment");
    Check(t.proof==proof && (!t.Busy() || !s.CanTakeCoach()),"Lost route");
    if(t.Racing() && retry && !escaped) {
      s.Update(dt,{});
      if(s.Watch().toll.stage==LegT::Ready)escaped=true;
      continue;
    }
    if(t.stage==LegT::Sealed)secured=true;
    if(t.Fighting() && t.flash>0) {blocked|=t.blocked;hit|=!t.blocked;}
    s.Update(dt,t.Fighting()?ShelteredDuel(s,missed):Intercept(s,deal));
  }
  auto t=s.Watch().toll;
  std::cout<<hz<<" Hz proof "<<int(t.proof)<<" stage "<<int(t.stage)<<" blocked "<<blocked<<" hit "<<hit<<" faults "<<t.faults
           <<" hp "<<s.Health()<<" at "<<s.Player().x<<","<<s.Player().z<<" "<<s.Message()<<std::endl;
  Check(secured && t.Paid() && t.Deal()==deal && escaped==retry,"Tollhouse incomplete");
  Check(blocked && hit==(missed && w.mill.HasMedicine()),"Shadow or warrant");
  Check(s.Experience()==xp+Customs::xp && s.Gold()==gold+t.Reward(),"Incorrect reward");
  Restore(s);s.Update(dt,Order(deal?O::Trial:O::Informant));s.Update(dt,Use());
  Check(s.Gold()==gold+t.Reward() && s.Watch().toll.Deal()==deal && s.Experience()==xp+Customs::xp,"Double payment");
  Restore(s);
}
}
int main()try{
  for(unsigned n=0;n<4;++n) {
    const auto safe=Customs::Local(n,0,Customs::offset);
    Check(Customs::Sheltered(safe,n) && !Customs::Sheltered(Customs::centre,n) &&
      !Customs::Sheltered(Customs::Local(n,7,Customs::offset),n),"Invalid shadow axis");
    Check(Customs::Sheltered(Customs::Local(n,0,Customs::offset+Customs::Width(0)-.01f),n) &&
      !Customs::Sheltered(Customs::Local(n,0,Customs::offset+Customs::Width(0)+.01f),n),"Invalid shadow width");
  }
  for(bool witness:{false,true})for(bool medicine:{false,true}) {
    const auto data=Papers(witness,medicine);
    if(medicine)Consequences(data);
    Journey(data,witness?30:60,false,false,medicine);
    Journey(data,witness?144:120,true,true,false);
  }
  return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
