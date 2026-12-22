#include "tests/AnchorageFixture.h"
#include <iostream>

namespace {
using namespace anchortest;
void Check(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
void RoundTrip(Simulation& s) {
  const auto data=s.Save();
  if(!s.Load(data) || s.Save()!=data){
    std::cerr<<data.substr(data.find("TOLL "),205)<<std::endl;
    throw std::runtime_error("Ship save drift");
  }
}
void Reject(Simulation& s,const char* record) {
  auto data=s.Save();const auto pos=data.find("ANCHOR ");
  Check(pos!=std::string::npos,"Missing anchor");
  auto bad=data;bad.replace(pos,bad.find('\n',pos)-pos,record);
  Check(!s.Load(bad) && s.Save()==data,"Corrupt ship record accepted");
}
void Checkpoints(const std::string& start,bool inside) {
  Simulation s;Check(s.Load(start),"Missing passage");
  constexpr float dt=1.f/60;
  for(int n=0;n<720 && s.Watch().harbour.stage<LegA::Holds;++n)s.Update(dt,Board(s));
  const auto opened=s.Watch().harbour;
  Check(opened.stage==(inside?LegA::Transfer:LegA::Holds),"Wrong boarding branch");
  if(!inside) {
    auto wrong=Ship::doors[(opened.Hold()+1)%3];
    for(int n=0;n<360 && Ship::Dist(s.Player(),wrong)>1.25f;++n)s.Update(dt,Go(s,wrong));
    Check(Ship::Dist(s.Player(),wrong)<1.5f,"Unreachable false hatch");
    s.Update(dt,Use());
    Check(s.Watch().harbour.freed==0,"Wrong hold opened");
  } else {
    for(int n=0;n<280 && !s.Watch().harbour.freed;++n)s.Update(dt,Board(s));
    Check(s.Watch().harbour.freed==2,"Right rope first");
    RoundTrip(s);
    for(int n=0;n<600 && s.Watch().harbour.Timed();++n)s.Update(dt,{});
    Check(s.Watch().harbour.stage==LegA::Board && !s.Watch().harbour.freed && s.Watch().harbour.faults==1,"Timeout kept a rope");
  }
  for(int n=0;n<1500 && !s.Watch().harbour.Fighting();++n)s.Update(dt,Board(s));
  Check(s.Watch().harbour.Fighting(),"No captain");
  for(int n=0;n<340 && !s.Watch().harbour.broken;++n)s.Update(dt,Duel(s));
  Check(Ship::Count(s.Watch().harbour.broken)==1,"First cannon never fired");
  Check(s.TargetActor() && s.TargetActor()->health==s.TargetActor()->MaxHealth()-Ship::cannonDamage,"Gunner damage drift");
  Check(Ship::Dist(s.Watch().harbour.gunTarget,s.TargetActor()->position)<.15f,"Gunner fired away from Runa");
  RoundTrip(s);
  for(int n=0;n<390 && s.Watch().harbour.Fighting();++n)s.Update(dt,Go(s,Ship::pier));
  const auto retry=s.Watch().harbour;
  Check(retry.stage==LegA::Rally && !retry.broken && !retry.locked && !retry.clock && retry.freed==3 && !s.TargetActor(),"Retreat lost crew");
  RoundTrip(s);
  for(int n=0;n<340 && !s.Watch().harbour.Fighting();++n)s.Update(dt,Board(s));
  Check(s.Watch().harbour.Fighting(),"Cannot retry boarding");
  for(int n=0;n<5400 && s.Health()>0;++n)s.Update(dt,{});
  const auto death=s.Watch().harbour;
  Check(s.Health()<=0 && death.stage==LegA::Rally && !death.broken && !death.locked && death.freed==3,"Defeat lost crew");
}
void OtherCrews(const std::string& start) {
  for(auto id:{ClassId::Warrior,ClassId::Scout,ClassId::Priest}) {
    auto data=start;
    const auto pos=data.find("PROFILE ")+8;
    data.replace(pos,data.find(' ',pos)-pos,std::to_string(int(id)));
    Simulation s;Check(s.Load(data) && s.Class()==id,"Crew profile");
    for(int i=0;i<60*98 && s.Health()>0 && !s.Watch().harbour.Paid();++i){
      const auto a=s.Watch().harbour;
      Command c=a.Fighting()?Duel(s):Board(s);
      if(a.Fighting() && !a.Shield() && !a.locked && id==ClassId::Warrior && a.distance>1.74f) {
        c.ability=-1;c.movement=Go(s,a.goal).movement;c.sprint=true;
      }
      s.Update(1.f/60,c);
    }
    std::cout<<"Crew class "<<int(id)<<" stage "<<int(s.Watch().harbour.stage)<<" health "<<s.Health()
             <<" paid "<<s.Watch().harbour.Paid()<<" faults "<<s.Watch().harbour.faults<<" "<<s.Message()<<std::endl;
    Check(s.Watch().harbour.Paid(),"Alternate class boarding failed");
    RoundTrip(s);
  }
}
void Journey(const std::string& start,int hz,bool risk) {
  Simulation s;Check(s.Load(start),"Previous chapter");
  const auto w=s.Watch();
  Check(w.toll.Paid() && w.harbour.Offer() && w.toll.nearby,"Missing ship offer");
  const auto gold=s.Gold(),xp=s.Experience();
  const float dt=1.f/hz;
  s.Update(dt,Order(O::BlackSail));
  Check(s.Watch().harbour.stage==LegA::Board,"No crossing");
  Reject(s,"ANCHOR 0 0 0 0 0 0 0 0");
  Reject(s,"ANCHOR 1 1 0 0 0 0 0 0");
  Reject(s,"ANCHOR 5 3 0 0 2 1 54 114");
  Reject(s,"ANCHOR 4 3 2 0 0 0 0 0");
  Reject(s,"ANCHOR 7 3 0 4 0 0 0 0");
  Reject(s,w.toll.Deal()?"ANCHOR 2 0 0 0 0 0 0 0":"ANCHOR 3 0 0 0 0 0 0 0");
  int last=-1;bool twin=false,first=false,rescued=false,miss=false;
  Vec2 frozen{};
  for(int n=0;n<hz*112 && !s.Watch().harbour.Paid() && s.Health()>0;++n) {
    const auto a=s.Watch().harbour;
    Check(s.Gold()==gold && s.Experience()==xp && (!a.Busy() || !s.CanTakeCoach()),"Early payment or exit");
    const int state=int(a.stage)*100+int(a.freed)*10+int(a.broken)*2+a.locked;
    if(state!=last){
      RoundTrip(s);last=state;
      if(a.locked)frozen=a.aim;
    }
    if(a.locked)Check(!Ship::Dist(frozen,a.aim),"Lock drift");
    if(a.Timed() && risk && !miss) {
      s.Update(dt,{});
      if(s.Watch().harbour.stage==LegA::Board)miss=true;
      continue;
    }
    if(a.Fighting()) {
      first|=a.broken && a.Shield();twin|=a.paired && a.flash>0;
    }
    rescued|=a.stage==LegA::Rescued;
    s.Update(dt,a.Fighting()?Duel(s,risk):Board(s));
  }
  const auto a=s.Watch().harbour;
  std::cout<<hz<<" Hz password "<<a.inside<<" manifest "<<a.manifest<<" stage "<<int(a.stage)<<" hp "<<s.Health()
           <<" chains "<<a.broken<<" faults "<<a.faults<<" twin "<<twin<<" pos "<<s.Player().x<<","<<s.Player().z<<" "<<s.Message()<<std::endl;
  Check(a.Paid() && first && twin && rescued && a.inside==w.toll.Deal() && miss==(risk && a.inside),"Incomplete boarding");
  Check(a.faults>=unsigned(risk)+unsigned(miss) && (!a.faults || risk),"Unexpected impacts");
  Check(s.Experience()==xp+Ship::xp && s.Gold()==gold+a.Reward(),"Missing reward");
  RoundTrip(s);s.Update(dt,Use());s.Update(dt,Order(O::BlackSail));
  Check(s.Gold()==gold+a.Reward() && s.Experience()==xp+Ship::xp,"Repeat payment");
}
}
int main()try{
  for(unsigned i=0;i<4;++i) {
    const auto start=Verdict(i==3,i!=0,i==1);
    if(i>=2)OtherCrews(start);
    if(i>=2)Checkpoints(start,i==3);
    Journey(start,i%2?30:60,false);Journey(start,i%2?144:120,true);
  }
  return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
