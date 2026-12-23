#include "tests/SaltCuttersFixture.h"
#include <iostream>
#include "game/ProfileStorage.h"

namespace {
using namespace salttest;
void Require(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
void ReloadReef(Simulation& s) {
  const auto data=s.Save();
  if(!s.Load(data) || data!=s.Save()){
    std::cerr<<data.substr(data.find("LIGHT "),225)<<std::endl;
    throw std::runtime_error("Reef save drift");
  }
}
void RejectReef(Simulation& s,const char* record) {
  const auto data=s.Save();auto bad=data;
  const auto pos=bad.find("REEF ");Require(pos!=data.npos,"Missing record");
  bad.replace(pos,bad.find('\n',pos)-pos,record);
  Require(!s.Load(bad) && s.Save()==data,"Corrupt record changed campaign");
}
void Patrol(std::string start,bool decoy,ClassId id,int hz) {
  const auto pos=start.find("PROFILE ")+8;
  start.replace(pos,start.find(' ',pos)-pos,std::to_string(int(id)));
  Simulation s;
  Require(s.Load(start) && s.Class()==id && s.Watch().cutters.Offer(),"Legacy orders");
  ReloadReef(s);
  const int gold=s.Gold(),xp=s.Experience();
  int last=-1;unsigned shots=0,net=0;bool airborne=false,second=false;
  for(int i=0;i<hz*120 && s.Health()>0 && !s.Watch().cutters.Paid();++i) {
    const auto c=s.Watch().cutters;
    Require(c.ambush==decoy && (!c.Busy() || !s.CanTakeCoach()),"Branch or travel");
    Require(s.Gold()==gold && s.Experience()==xp,"Early bounty");
    if(c.ball)shots|=1u<<c.taken;
    if(c.foremast) {
      Require(c.taken==2,"Mast state leaked");
      if(!second){ReloadReef(s);second=true;}
      if(c.ball)shots|=8;
    }
    if(c.Snare() && c.settle)++net;
    const int phase=int(c.stage)*100+10*c.taken+2*c.plates+(c.ball>0 || c.settle>0);
    if(phase!=last || (!airborne && c.Fighting() && s.Height()>.68f)) {
      airborne|=s.Height()>.68f;ReloadReef(s);last=phase;
    }
    s.Update(1.f/hz,ActionAtReef(s));
  }
  auto c=s.Watch().cutters;
  std::cout<<hz<<" Hz class "<<int(id)<<" decoy "<<decoy<<" stage "<<int(c.stage)<<" at "
    <<s.Player().x<<","<<s.Player().z<<" hp "<<s.Health()<<" faults "<<c.faults<<" "<<s.Message()<<std::endl;
  Require(c.Paid() && !c.faults && airborne && second && shots==(decoy?14u:15u) && bool(net)==decoy,"Missing encounter");
  ReloadReef(s);s.Update(.01f,Use());s.Update(.01f,Order(O::Decoy));
  Require(s.Gold()==gold+c.Reward() && s.Experience()==xp+Reef::xp && !s.Watch().tracking,"Double payment");
  s.Update(.01f,Order(O::Home));Require(s.Watch().atVillage,"No passage home");
}
void Mishaps(const std::string& start) {
  Simulation s;Require(s.Load(start),"Setup");constexpr float dt=1.f/60;
  for(int i=0;i<960 && !s.Watch().cutters.Running();++i)s.Update(dt,ActionAtReef(s));
  Require(s.Watch().cutters.Running(),"No pursuit");
  RejectReef(s,"REEF 3 3 0 0 0 0 0 0 0 0 0");
  RejectReef(s,"REEF 3 0 3 0 0 0 0 0 0 0 0");
  RejectReef(s,"REEF 3 0 0 0 3 .4 0 0 0 0 0");
  RejectReef(s,"REEF 3 0 0 0 2 0 0 .7 0 0 0");
  RejectReef(s,"REEF 3 0 0 0 3 0 0 0 0 0 1");
  s.Update(dt,Order(O::Home));Require(s.Watch().cutters.nearby,"Travel during combat");
  for(int i=0;i<360 && !s.Watch().cutters.here;++i)s.Update(dt,ActionAtReef(s));
  s.Update(dt,Use());Require(s.Watch().cutters.ball>0,"No shot");
  for(int i=0;i<55;++i)s.Update(dt,Use());
  Require(!s.Watch().cutters.ball && s.Watch().cutters.cooldown>0,"Early reload");
  for(int i=0;i<720 && !s.Watch().cutters.faults;++i)s.Update(dt,{});
  Require(s.Watch().cutters.faults==1 && !s.Watch().cutters.taken,"Missed pass");
  for(int i=0;i<960 && !s.Watch().cutters.taken;++i)s.Update(dt,ActionAtReef(s));
  for(int i=0;i<420 && s.Watch().cutters.Running();++i)s.Update(dt,Go(s,{41,157}));
  Require(s.Watch().cutters.stage==ReefStage::Ready && s.Watch().cutters.taken==1,"Pass checkpoint");
  ReloadReef(s);
  for(int i=0;i<2500 && !s.Watch().cutters.foremast;++i)s.Update(dt,ActionAtReef(s));
  Require(s.Watch().cutters.foremast,"Flagship never lost the first mast");
  for(int i=0;i<420 && s.Watch().cutters.Running();++i)s.Update(dt,Go(s,{41,157}));
  Require(s.Watch().cutters.stage==ReefStage::Ready && s.Watch().cutters.foremast,"Foremast reset");
  ReloadReef(s);
  s.Update(dt,Order(O::Home));
  Require(s.Watch().atVillage && s.Watch().cutters.Active(),"Missing mainland objective");
  s.Update(dt,Order(O::Lightship));
  Require(s.Watch().cutters.nearby && s.Watch().cutters.foremast,"Lost flagship on return");
  for(int i=0;i<2500 && !s.Watch().cutters.Fighting();++i)s.Update(dt,ActionAtReef(s));
  Require(s.Watch().cutters.Fighting(),"Boarding");
  const auto startFight=s.Save();
  for(int i=0;i<2400 && s.Health()>0;++i)s.Update(dt,{});
  Require(!s.Health() && s.Watch().cutters.stage==ReefStage::Board,"Death checkpoint");
  ReloadReef(s);
  Command revive;revive.respawn=true;s.Update(dt,revive);
  Require(s.Health()>0 && s.Watch().cutters.taken==3,"Recovery lost boats");
  Require(s.Load(startFight),"Boarding checkpoint");
  for(int i=0;i<300 && s.Watch().cutters.faults==1;++i)s.Update(dt,ActionAtReef(s,true));
  Require(s.Watch().cutters.crossing==Reef::Crossing::Tripped && s.Watch().cutters.Shield(),"Grounded sweep");
  ReloadReef(s);
  for(int i=0;i<450 && s.Watch().cutters.Fighting();++i)s.Update(dt,Go(s,{36,163}));
  Require(s.Watch().cutters.stage==ReefStage::Board && !s.TargetActor(),"Lost captures or stale target");
  ReloadReef(s);
}
}
int main(int argc,char** argv)try {
  if(argc==2 && std::string(argv[1])=="--prepare-preview") {
    using namespace salttest;
    Simulation s;
    Require(s.Load(Released(false)),"Relief crew");
    for(int i=0;i<12000 && !(s.Watch().light.stage==PhaseL::Papers && s.Watch().light.here && s.CanTakeCoach());++i)
      s.Update(1.f/120,s.Watch().light.Fighting()?MirrorFight(s):Island(s));
    Require(s.Watch().light.stage==PhaseL::Papers && s.Watch().light.here,"Chart choice");
    const auto folder=std::filesystem::absolute(argv[0]).parent_path()/"reef-preview";
    std::filesystem::create_directories(folder);
    for(auto id:{ClassId::Warrior,ClassId::Mage,ClassId::Scout,ClassId::Priest}) {
      auto data=s.Save();const auto pos=data.find("PROFILE ")+8;
      const auto name=id==ClassId::Warrior?"Brann":id==ClassId::Mage?"Iria":id==ClassId::Scout?"Linn":"Marek";
      data.replace(pos,data.find('"',data.find('"',pos)+1)-pos+1,std::to_string(int(id))+" \""+name+"\"");
      Simulation test;
      Require(test.Load(data) && test.Class()==id && test.Watch().light.here && test.CanTakeCoach(),"Preview profile");
      const auto path=folder/(id==ClassId::Warrior?"patrol.save":"hero-"+std::to_string(int(id))+".save");
      const auto result=profile::Write(path,test.Save());
      Require(result==profile::WriteResult::Saved || result==profile::WriteResult::Conflict,"Preview write");
      std::cout<<name<<(result==profile::WriteResult::Saved?" ready":" kept")<<std::endl;
    }
    return 0;
  }
  for(bool decoy:{false,true}) {
    const auto data=salttest::Charts(decoy);
    for(auto id:{rpg::ClassId::Scout,rpg::ClassId::Priest,rpg::ClassId::Mage,rpg::ClassId::Warrior})
      Patrol(data,decoy,id,id==rpg::ClassId::Scout?30:id==rpg::ClassId::Priest?60:id==rpg::ClassId::Mage?144:120);
    if(!decoy)Mishaps(data);
  }
  return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
