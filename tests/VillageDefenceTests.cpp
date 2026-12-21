#include "tests/DefenceFixture.h"
#include <iostream>
#include <stdexcept>
namespace {
using namespace defencetest;
void Check(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
void Restore(Simulation& s) {
  const auto data=s.Save();
  if(!s.Load(data) || data!=s.Save()) {
    std::cerr<<data.substr(data.find("BELL "))<<'\n';
    throw std::runtime_error("Unstable defence save");
  }
}
void Reject(Simulation& s,const std::string& tag,const std::string& record) {
  const auto before=s.Save();
  auto edited=before;
  const auto pos=edited.find("\n"+tag+" ");
  Check(pos!=edited.npos,"Missing save section");
  edited.replace(pos+1,edited.find('\n',pos+1)-pos-1,record);
  Check(!s.Load(edited) && s.Save()==before,"Accepted impossible siege or changed profile");
}
void Prepare(Simulation& s,const std::string& from,O order) {
  Check(s.Load(from) && s.Watch().defence.Dormant(),"No pre-siege save");
  for(int i=0;i<1200 && !s.Watch().defence.Assault();++i)s.Update(1.f/120,Play(s,order));
  Check(s.Watch().defence.Assault() && s.Watch().defence.station==0 && !s.CanTakeCoach(),"No assault");
}
void Checkpoint(const std::string& armed,const std::string& empty) {
  Simulation s;
  Check(s.Load(empty),"Empty stores");
  const auto step=[&](const Command& c){s.Update(1.f/120,c);};
  step(Order(O::DivertBow));step(Order(O::DivertBlade));
  Check(s.Watch().defence.Dormant(),"Forged order without seal");
  Check(s.Load(armed),"Recovered stores");
  step(Order(O::Muster));Check(s.Watch().defence.Dormant(),"Skipped seal choice");
  step(Order(O::DivertBlade));step(Order(O::DivertBow));
  Check(s.Watch().defence.diverted==3,"Changed choice after muster");
  step(Order(O::Untrack));Check(!s.Watch().tracking,"Cannot untrack siege");
  step(Order(O::Trace));Check(s.Watch().tracking,"Cannot retrack siege");
  Reject(s,"WALL","WALL 1 0 0 100 2 100 2 0 0 0 0 0 0");
  Reject(s,"WALL","WALL 1 3 1 99 2 99 2 0 0 0 0 0 0");
  Reject(s,"WALL","WALL 1 3 0 100 3 100 3 0 0 0 0 0 0");
  Reject(s,"WALL","WALL 4 3 1 100 2 100 2 0 0 0 0 0 0");
  Reject(s,"WALL","WALL 1 3 0 100 2 100 2 0 0 6.4 0.45 0 0");
  Prepare(s,armed,O::DivertBlade);
  const int gold=s.Gold(),xp=s.Experience();
  Reject(s,"WALL","WALL 2 3 0 100 2 100 2 0.6 0 0 0 0 0");
  Reject(s,"WALL","WALL 2 3 0 100 2 100 2 0 0 6.4 0.45 1 1");
  Reject(s,"WALL","WALL 2 3 0 98 2 100 2 0 0 0 0 0 0");
  Reject(s,"SENTRY","SENTRY 124 1 -33 140 1 0 0 0 0 0 0 0 0");
  step(Order(O::Home));step(Order(O::Infirmary));
  Check(s.Watch().defence.Assault() && s.Watch().defence.station==0,"Travel during attack");
  for(int i=0;i<300 && s.Watch().defence.station!=1;++i)step(Go(s,{2.f,-20.45f}));
  step(Use());step(Use());
  Check(s.Watch().defence.stock==1 && s.Watch().defence.bolt>0,"Powder double-spent");
  Restore(s);
  for(int i=0;i<480 && s.Watch().defence.Assault();++i)step(Go(s,WorldMap::spawn));
  Check(s.Watch().defence.Breach() && s.Watch().defence.stock==2 && !s.TargetActor(),"Desertion left actors or spent powder");
  Restore(s);
  for(int i=0;i<1200 && !s.Watch().defence.Assault();++i)step(Play(s,O::DivertBlade));
  Check(s.Watch().defence.Assault() && watchtest::Find(s,D::first)->health==140,"Retry roster");
  for(int i=0;i<7200 && s.Health()>0;++i)step({});
  Check(s.Health()==0 && s.Watch().defence.Breach(),"Death must end the wave");
  Command revive;revive.respawn=true;step(revive);Restore(s);
  Check(s.Health()>0 && s.Watch().defence.Breach() && s.Gold()==gold && s.Experience()==xp,"Retry payout");
}
void Impact(const std::string& empty) {
  Simulation s;
  Prepare(s,empty,O::Muster);
  auto tick=[&](const Command& cmd){s.Update(1.f/120,cmd);};
  for(int i=0;i<1200 && watchtest::Find(s,D::first+1)->health>0;++i)tick(Play(s,O::Muster,false));
  Check(watchtest::Find(s,D::first+1)->health==0,"First escort");
  for(int i=0;i<480 && s.Watch().defence.station!=0;++i)tick(Go(s,D::winch[0]));
  for(int i=0;i<1800 && s.Watch().defence.charge<1.087f;++i)tick({});
  Check(s.Watch().defence.CanFire() && s.Watch().defence.charge<1.1f,"Return before the hit");
  const auto charge=s.Save();Restore(s);
  const auto hp=s.Health();
  for(int pass=0;pass<2;++pass) {
    Check(s.Load(charge),"Restore live windup");
    const float until=D::brace-D::flight-s.Watch().defence.charge;
    s.Update(until+(pass?.003f:-.003f),{});
    for(int frame=0;frame<28;++frame)s.Update(.02f,frame==0?Use():Command{});
    const auto d=s.Watch().defence;
    Check(d.wall==(pass?78:100) && (s.Health()<hp)==bool(pass),"Bolt and gate impact order reversed");
    Check(watchtest::Find(s,D::first)->health==88 && d.charge==0 && d.burst>0,"Bad chain damage");
    Restore(s);
  }
  // The empty route has no powder. The same winch can still win on its own.
  for(int i=0;i<2700 && s.Watch().defence.Assault();++i)tick(s.Watch().defence.CanFire()?Use():Command{});
  Check(s.Watch().defence.Rally() && s.Watch().defence.wave==1 && s.Health()<s.MaxHealth(),"Unlimited chain");
  for(int i=0;i<1200 && !s.Watch().atVillage;++i)tick(Go(s,WorldMap::spawn));
  for(int i=0;i<1200 && !s.CanTakeCoach();++i)tick({});
  Check(s.Watch().atVillage && s.CanTakeCoach(),"Cannot travel after the wave");
  tick(Order(O::Infirmary));Check(s.Watch().convoy.atCart,"Infirmary between waves");
  tick(Use());
  for(int i=0;i<600 && s.Watch().convoy.work;++i)tick({});
  Check(!s.Watch().convoy.work && s.Health()==s.MaxHealth() && s.Watch().defence.wave==1,"Stuck in treatment");
  Check(s.Load(charge),"Restore before gate destruction");
  for(int i=0;i<5000 && s.Watch().defence.Assault();++i)tick(Go(s,{-3.5f,-23.5f}));
  Check(s.Health()>0 && s.Watch().defence.Breach() && s.Watch().defence.wall==0,"Cannot lose by gate alone");
  Restore(s);
  for(int i=0;i<1400 && !s.Watch().defence.Assault();++i)tick(Play(s,O::Muster));
  Check(s.Watch().defence.Assault() && s.Watch().defence.wall==100,"Repair on retry");
}
void Fight(const std::string& from,int hz,O order,int ammo) {
  Simulation s;Check(s.Load(from),"Load fifth contract");
  const auto count=s.Combatants().size();
  const auto gold=s.Gold(),xp=s.Experience();
  const auto quest=s.CurrentQuest();
  bool projectile=false,windup=false;
  unsigned stages=0,receipts=0,shots=0,horns=0;
  for(int i=0;i<120*hz && !s.Watch().defence.Secured();++i) {
    const auto before=s.Watch().defence;
    s.Update(1.f/hz,Play(s,order));
    const auto d=s.Watch().defence;
    if(before.Dormant())Check(d.stock==ammo,"Missing saved supplies");
    Check(s.Combatants().size()==count+d.Count(),"Roster");
    for(unsigned j=0;j<s.VisualEventCount();++j){
      const auto k=s.VisualEvents()[j].kind;
      receipts+=k==CombatVisualKind::WatchPaid;
      horns+=k==CombatVisualKind::MusterHorn;
      shots+=k==CombatVisualKind::BallistaShot;
    }
    if(before.phase!=d.phase || i%(hz*10)==hz*10-1) {
      std::cout<<i/hz<<" phase "<<int(d.phase)<<" wave "<<d.wave<<" wall "<<d.wall<<" stock "<<d.stock
               <<" hp "<<s.Health()<<" position "<<s.Player().x<<","<<s.Player().z;
      for(const auto& e:s.Combatants())if(D::Member(e.id))std::cout<<" "<<e.id<<"="<<e.health;
      std::cout<<std::endl;
      Check(!d.Breach(),"Defence failed");
      Restore(s);
    }
    if(d.Assault()) {
      stages|=1u<<d.wave;
      const unsigned expected=d.wave==0 || (d.wave==1 && order==O::DivertBow) || (d.wave==2 && order==O::DivertBlade)?2:3;
      Check(d.Count()==expected,"Diversion");
      if(!projectile && d.bolt>.1f && d.bolt<.3f){projectile=true;Restore(s);}
      if(!windup && d.charge>.25f){windup=true;Restore(s);}
    }
  }
  auto d=s.Watch().defence;
  Check(d.Secured() && stages==7 && horns==3 && receipts==1 && shots>0 && projectile && d.stock==0,"Incomplete assault");
  Check(s.Experience()==xp+D::xp && s.Gold()==gold+d.Reward(),"Payment");
  Check(s.CurrentQuest()==quest && !s.Watch().tracking,"Ordinary quest");
  s.Update(1.f/hz,Use());s.Update(1.f/hz,Order(order));Restore(s);
  Check(s.Experience()==xp+D::xp && s.Gold()==gold+d.Reward() && s.Watch().defence.Secured(),"Reward twice");
}
}
int main()try{
  const auto empty=AfterRaid(false,false,0);
  const auto west=AfterRaid(true,false,0);
  const auto armed=AfterRaid(false,true,3);
  const auto single=AfterRaid(false,false,2);
  Checkpoint(armed,empty);
  Impact(empty);
  for(int hz:{30,60,120,144}) {
    Fight(empty,hz,O::Muster,0);
    Fight(west,hz,O::DivertBlade,0);
    Fight(armed,hz,O::DivertBow,2);
    Fight(single,hz,O::Muster,1);
  }
  std::cout<<"PASS: sixteen defences at four rates\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
