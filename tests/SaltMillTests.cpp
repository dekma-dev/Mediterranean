#include "tests/SaltMillFixture.h"
#include <iostream>

namespace {
using namespace milltest;
void Check(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
void Resume(Simulation& s) {
  const auto data=s.Save();
  if(!s.Load(data) || s.Save()!=data) {
    std::cerr<<data.substr(data.find("QUAY "))<<std::endl;
    throw std::runtime_error("Mill round trip");
  }
}
void Reject(Simulation& s,const std::string& row) {
  auto data=s.Save();const auto original=data;
  const auto at=data.find("SALT ");
  data.replace(at,data.find('\n',at)-at,row);
  Check(!s.Load(data) && original==s.Save(),"Invalid mill accepted");
}
void CheckDoses(Simulation& s) {
  constexpr float dt=1.f/60;
  const int bottles=s.Potions();
  auto data=s.Save();
  const auto pos=data.find('\n',data.find("PROFILE "))+1;
  const auto hp=data.find(' ',data.find(' ',pos)+1)+1;
  data.replace(hp,data.find(' ',hp)-hp,"58");
  Check(s.Load(data) && s.Health()==58,"Wounded profile");
  Command drink;drink.usePotion=true;drink.potionSource=99;
  s.Update(dt,drink);
  Check(s.FieldDoses()==2 && s.Health()==58,"Invalid slot consumed a dose");
  drink.potionSource=-1;s.Update(dt,drink);
  Check(s.FieldDoses()==1 && s.Health()==138 && s.Potions()==bottles,"First dose");
  s.Update(dt,drink);
  Check(s.FieldDoses()==1 && s.PotionCooldown()>0,"Cooldown ignored");
  Resume(s);
  for(int n=0;n<190;++n)s.Update(dt,{});
  s.Update(dt,drink);
  Check(!s.FieldDoses() && s.Health()==std::min(s.MaxHealth(),218.f) && s.Potions()==bottles,"Last dose");
  Resume(s);
}
void Failures(const std::string& profile) {
  Simulation s;Check(s.Load(profile),"Missing profile");
  constexpr float dt=1.f/60;
  s.Update(dt,Order(O::SaltRoad));
  if(s.Watch().mill.signals) {
    for(int n=0;n<400 && !s.Watch().mill.sequence;++n)s.Update(dt,ApproachMill(s,false));
    Check(s.Watch().mill.sequence==1,"First chime");
  }
  const int wrong=(s.Watch().mill.Correct()+1)%3;
  for(int n=0;n<480 && s.Watch().mill.bay!=wrong;++n)s.Update(dt,Go(s,Mill::bays[wrong]));
  s.Update(dt,Use());
  Check(s.Watch().mill.Search() && !s.Watch().mill.sequence && s.Watch().mill.faults==1,"False seal or chime");
  Resume(s);
  for(int n=0;n<1450 && !s.Watch().mill.Fighting();++n)s.Update(dt,ApproachMill(s,false));
  for(int n=0;n<180 && s.Watch().mill.hold<.24f;++n)s.Update(dt,Pressure(s));
  Check(s.Watch().mill.hold>=.24f && !s.Watch().mill.Latched(),"Partial charge");
  Command leap;leap.jump=true;s.Update(dt,leap);
  Check(!s.Grounded() && !s.Watch().mill.hold,"Airborne hold");
  for(int n=0;n<60*120 && s.Health()>0;++n)s.Update(dt,{});
  const auto m=s.Watch().mill;
  Check(s.Health()<=0 && m.stage==Step::Primed && !m.clock && !m.hold && !m.broken && m.faults<=3,"Death reset");
}
void Journey(const std::string& profile,int hz,bool medicine,bool miss,bool flee) {
  Simulation s;Check(s.Load(profile),"Evidence");
  const auto history=s.Watch();
  const int gold=s.Gold(),xp=s.Experience();
  const float dt=1.f/hz;
  Check(history.quay.Paid() && history.mill.Offer() && history.mill.atLea && history.quay.atLea,"Quay receipt");
  s.Update(dt,Order(O::Medicine));Check(s.Watch().mill.Offer(),"Skipped mill");
  s.Update(dt,Order(O::SaltRoad));
  Check(s.Watch().mill.Search(),"Departure");
  Reject(s,"SALT 1 0 3 0 0 0 0 0 0");
  Reject(s,"SALT 2 0 0 0 0 1 0 0 0");
  Reject(s,"SALT 5 2 0 0 1 0 0 0 0");
  Reject(s,"SALT 1 0 0 0 0 0 0 0 0.5");
  int state=-1;bool latch=false,broken=false,fought=false,vault=false,retreated=false;
  for(int i=0;i<hz*115 && !s.Watch().mill.Paid();++i) {
    const auto w=s.Watch();const auto m=w.mill;
    Check(w.quay.beacon==history.quay.beacon && w.quay.Reward()==history.quay.Reward() &&
          w.fever.thunder==history.fever.thunder && w.wagon.Stock()==history.wagon.Stock(),"Lost history");
    Check(s.Gold()==gold && s.Experience()==xp,"Early payment");
    const int key=int(m.stage)*1000+int(m.sequence)*100+int(m.broken)*10+int(m.Latched())*2+int(m.hold>0);
    if(key!=state){Resume(s);state=key;}
    if(m.Fighting()) {
      Check(!s.CanTakeCoach(),"Travel in combat");
      latch|=m.Latched();broken|=!m.Shield();fought=true;
      if(flee && !retreated && m.broken){s.Update(dt,Go(s,Mill::landing));continue;}
      s.Update(dt,Pressure(s,miss));
    } else {
      if(fought && !retreated && m.stage==Step::Primed) {
        Check(flee && !retreated && !m.broken && !m.hold && !m.clock,"Unexpected reset");
        retreated=true;
      }
      vault|=m.stage==Step::Vault;
      s.Update(dt,ApproachMill(s,medicine));
    }
    if(s.Health()<=0)break;
  }
  const auto m=s.Watch().mill;
  std::cout<<hz<<" Hz beacon "<<history.quay.beacon<<" medicine "<<medicine<<" stage "<<int(m.stage)
    <<" faults "<<m.faults<<" HP "<<s.Health()<<" at "<<s.Player().x<<","<<s.Player().z<<" "<<s.Message()<<std::endl;
  Check(m.Paid() && vault && broken && latch && retreated==flee,"Incomplete mill");
  Check(m.HasMedicine()==medicine && m.faults==unsigned(miss) && m.doses==(medicine?2u:0u),"Cargo");
  Check(s.Gold()==gold+m.Reward() && s.Experience()==xp+Mill::xp,"Mill receipt");
  Resume(s);s.Update(dt,Use());s.Update(dt,Order(O::SaltRoad));
  Check(s.Gold()==gold+m.Reward() && s.Experience()==xp+Mill::xp && s.Watch().mill.Paid(),"Repeat receipt");
  Resume(s);
  if(medicine)CheckDoses(s);
}
}
int main()try {
  for(bool beacon:{false,true})for(bool refuge:{false,true}) {
    const auto data=Evidence(beacon,refuge);
    if(!refuge)Failures(data);
    Journey(data,refuge?30:60,refuge,false,!refuge && !beacon);
    Journey(data,beacon?144:120,!refuge,true,false);
  }
  return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
