#include "tests/SealFixture.h"
#include <iostream>
namespace {
using namespace sealtest;
void Check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
void Restore(Simulation& s) {
  const auto data=s.Save();
  if(!s.Load(data) || data!=s.Save()) {
    std::cerr<<data.substr(data.find("BELL "))<<'\n';
    throw std::runtime_error("Lost evidence on reload");
  }
}
void Reject(Simulation& s,const std::string& record) {
  auto a=s.Save();
  const auto pos=a.find("\nSEAL ");
  Check(pos!=a.npos,"Missing seal record");
  a.replace(pos+1,a.find('\n',pos+1)-pos-1,record);
  const auto original=s.Save();
  Check(!s.Load(a) && s.Save()==original,"Bad record modified campaign");
}
void Integrity(const std::string& from) {
  Simulation s;
  Check(s.Load(from),"Load pre-investigation save");
  auto step=[&](const Command& cmd){s.Update(1.f/120,cmd);};
  for(auto o:{O::OuterRing,O::TrackLead,O::Investigate,O::WestRoad})step(Order(o));
  Check(s.Watch().raid.Waiting(),"Orders accepted away from scout");
  Play route(false,false,true,0);
  for(int i=0;i<500 && s.Watch().raid.Waiting();++i)step(route.Step(s,120));
  Check(s.Watch().raid.Searching(),"Start investigation");
  for(auto o:{O::OuterRing,O::WestRoad,O::EastYard})step(Order(o));
  Check(s.Watch().raid.Searching() && s.Watch().raid.ring[0]==5,"Skipped evidence");
  step(Order(O::Untrack));Check(!s.Watch().tracking,"Cannot untrack");
  step(Order(O::Trace));Check(s.Watch().tracking,"Cannot retrack");
  const auto before=s.Save();
  Check(s.EnterGateDrill() && !s.WatchVisible() && s.LeaveGateDrill() && s.Save()==before,"Drill altered evidence");
  Reject(s,"SEAL 1 0 0 6 0 0 0 0 0 0 0");
  Reject(s,"SEAL 1 5 4 3 2 1 0 0 0 0 0");
  Reject(s,"SEAL 2 5 4 3 0 0 0 1 0 0 0");
  Reject(s,"SEAL 1 5 4 3 0 0 0 0 1 0 0");
  Reject(s,"SEAL 5 0 0 0 3 1 0 0 1 1 8");
  Reject(s,"SEAL 5 0 0 0 3 1 0 0 0 1 4");
  auto bad=s.Save();
  bad.erase(bad.find("EVAC "),bad.find("SEAL ")-bad.find("EVAC "));
  Check(!s.Load(bad) && s.Save()==before,"Investigation without a rescued scout");
  for(int i=0;i<2400 && !s.Watch().raid.Fighting();++i)step(route.Step(s,120));
  Check(s.Watch().raid.Count()==2 && !s.EnterGateDrill(),"Yard ambush missing");
  Reject(s,"SEAL 3 5 4 3 3 1 0 0 0 0 9");
  step(Order(O::WestRoad));
  Check(!s.Watch().raid.west,"Changed side in combat");
  const auto battle=s.Save();
  for(int i=0;i<120*90 && s.Health()>0;++i)step({});
  Check(!s.Health(),"Abandoned fight did not kill hero");
  Restore(s);
  const auto evidence=s.Watch().raid.spent;
  Command revive;revive.respawn=true;step(revive);
  for(int i=0;i<600;++i)step({});
  Check(s.Health()>0 && s.Watch().raid.Fighting() && (s.Watch().raid.spent&evidence)==evidence,"Death reset the powder");
  Restore(s);
  for(int i=0;i<120*60 && !s.Watch().raid.Paid();++i)step(route.Step(s,120));
  Check(s.Watch().raid.Paid() && s.Watch().raid.spent==3 && s.Watch().raid.Reward()==35,"Failed recovery");
  // Cut the second fuse first, then the first one. Both interactions must
  // use the nearby keg even while the HUD points to the earlier deadline.
  Check(s.Load(battle),"Reopen yard");
  Play backward(false,false,true,2);
  for(int i=0;i<480 && !s.Watch().raid.saved;++i)step(backward.Step(s,120));
  Check(s.Watch().raid.saved==2,"Wrong fuse priority");
  Restore(s);
  backward.saveMask=3;
  for(int i=0;i<480 && s.Watch().raid.saved!=3;++i)step(backward.Step(s,120));
  Check(s.Watch().raid.saved==3 && s.Watch().raid.clock<R::Fuse(0),"Could not cut in reverse order");
}
void Journey(const std::string& from,int hz,bool west,bool both,bool reverse,unsigned save) {
  Simulation s;Check(s.Load(from),"Old night save");
  Play play(west,both,reverse,save);
  const auto gold=s.Gold(),xp=s.Experience();
  const auto quest=s.CurrentQuest();
  const auto count=s.Combatants().size();
  unsigned receipt=0;bool fight=false,mid=false,cast=false;
  std::cout<<"Run "<<hz<<" west "<<west<<" both "<<both<<" reverse "<<reverse<<" protect "<<save<<std::endl;
  for(int i=0;i<hz*80 && !s.Watch().raid.Paid();++i){
    const auto before=s.Watch().raid;
    s.Update(1.f/hz,play.Step(s,hz));
    const auto r=s.Watch().raid;
    for(unsigned j=0;j<s.VisualEventCount();++j)receipt+=s.VisualEvents()[j].kind==CombatVisualKind::WatchPaid;
    Check(s.Combatants().size()==count+r.Count(),"Wrong roster");
    if(before.phase!=r.phase || before.tracks!=r.tracks || before.ring[1]!=r.ring[1] || before.saved!=r.saved || before.spent!=r.spent)Restore(s);
    if(r.Fighting()) {
      fight=true;Check(r.Count()==(west || both?1:2),"Forged pass did not divert the guard");
      if(!mid && (west || r.clock>.8f)){mid=true;Restore(s);}
      for(const auto& e:s.Combatants())if(R::Member(e.id) && e.windup>0 && !cast){cast=true;break;}
      if(cast && i%hz==0)Restore(s);
    }
    if(i%(hz*10)==hz*10-1 || s.Health()<=0) {
      std::cout<<"t "<<i/hz<<" phase "<<int(r.phase)<<" pos "<<s.Player().x<<","<<s.Player().z<<" steps "<<r.tracks<<" seal "<<r.Seal()<<" wick "<<r.wick<<" hp "<<s.Health()<<" spent "<<r.spent<<" saved "<<r.saved<<std::endl;
      Check(s.Health()>0,"Hero fell");
    }
  }
  const auto r=s.Watch().raid;
  Check(r.Paid() && r.west==west && r.Both()==both && fight && mid && receipt==1,"Wrong branch or payment count");
  Check(!west || r.spent,"Missed the snare");
  Check(west || (r.saved==save && (r.saved|r.spent)==3),"Wrong cargo");
  Check(s.Gold()==gold+r.Reward() && s.Experience()==xp+85,"Wrong reward");
  Check(!s.Watch().tracking && quest==s.CurrentQuest(),"Overwrote story");
  s.Update(1.f/60,Use());s.Update(1.f/60,Order(O::EastYard));Restore(s);
  Check(s.Gold()==gold+r.Reward() && s.Experience()==xp+85 && s.Watch().raid.Paid(),"Double payment");
}
}
int main()try{
  const auto start=sealtest::Village();
  Integrity(start);
  for(int hz:{30,60,120,144}) {
    Journey(start,hz,true,false,false,0);
    Journey(start,hz,true,true,true,0);
    Journey(start,hz,false,false,true,3);
    for(unsigned mask=0;mask<4;++mask)Journey(start,hz,false,true,mask&1,mask);
  }
  std::cout<<"PASS: 28 raids at four different update rates\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
