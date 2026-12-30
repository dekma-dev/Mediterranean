#include "tests/AfterBellFixture.h"
#include <iostream>

namespace {
using namespace belltest;
void Check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
void Restore(Simulation& s) {
  const auto txt=s.Save();
  if(!s.Load(txt) || s.Save()!=txt) {
    std::cerr<<txt.substr(txt.rfind("WALL "))<<std::endl;
    throw std::runtime_error("Reconstruction save mismatch");
  }
}
void Reject(Simulation& s,const std::string& row) {
  const auto before=s.Save();
  auto mod=before;
  const auto p=mod.find("REBUILD ");
  Check(p!=mod.npos,"Missing reconstruction");
  mod.replace(p,mod.find('\n',p)-p,row);
  Check(!s.Load(mod) && s.Save()==before,"Bad progress accepted or dirty on failure");
}
void Freight(Simulation& s,int hz,unsigned mask) {
  using T=TimberRun;
  const auto gold=s.Gold(),xp=s.Experience();
  const auto tick=[&](Command c){s.Update(1.f/hz,c);};
  Check(s.Watch().after.atMill && s.Map().CanStand(T::yard,T::radius),"Mill loading area blocked");
  int rest=0;unsigned ticks=0;
  bool parked=false,reloaded=false;
  for(int n=0;n<45*hz && !s.Watch().after.cargo.Done();++n) {
    auto before=s.Watch().after.cargo;
    if(rest>0){--rest;tick({});continue;}
    if(!parked && before.pulling && before.odometer>2) {
      tick(Order(O::MillHome));
      Check(!s.Watch().atVillage && s.Watch().after.cargo.pulling,"Coach carried a loaded cart");
      Command jump;jump.jump=true;
      tick(jump);
      Check(!s.Watch().after.cargo.pulling && s.Watch().after.cargo.Road(),"Cart lost on jump");
      Restore(s);parked=true;rest=hz;continue;
    }
    tick(Drive(s,mask));
    const auto c=s.Watch().after.cargo;
    for(unsigned i=0;i<s.VisualEventCount();++i)
      if(s.VisualEvents()[i].kind==CombatVisualKind::Axle)++ticks;
    Check(Range(c.cart,before.cart)<.18f && s.Map().CanStand(c.cart,T::radius),"Cart teleported or blocked");
    if(parked && !reloaded && c.pulling && c.odometer>12) {
      Restore(s);reloaded=true;
      const auto a=s.Save();
      const auto start=a.find("TIMBER ");
      Check(start!=a.npos,"Missing cart save");
      for(auto row:{"TIMBER 2 0 -18 0 0 1 3","TIMBER 1 0 -22 0 0 0 4","TIMBER 1 12 -46 0 0 1 0"}) {
        auto wrong=a;wrong.replace(start,a.find('\n',start)-start,row);
        Check(!s.Load(wrong) && a==s.Save(),"Invalid freight state accepted");
      }
    }
  }
  auto c=s.Watch().after.cargo;
  if(!c.Done())std::cerr<<"Stuck: "<<hz<<"Hz "<<mask<<" crates, "<<s.Message()<<" "<<s.Player().x<<" "<<s.Player().z<<" cart "<<c.cart.x<<" "<<c.cart.z<<" sub "<<c.pulling<<" boxes "<<c.boxes<<" dist "<<c.odometer<<'\n';
  Check(ticks>15 && ticks==unsigned(c.odometer/(3.14159265f*.539f*.8f)),"Wheel sounds left physical travel");
  Check(parked && reloaded && c.Done() && c.boxes==mask && !c.pulling && !s.Watch().tracking,"Incomplete delivery");
  Restore(s);
  tick(Use());tick(Use());
  Check(s.Gold()==gold+24+12*int(c.Count()) && s.Experience()==xp,"Bad freight fare");
  tick(Order(O::Sawmill));
  Check(s.Watch().after.atMill,"Cannot depart from dock");
  Check(!s.Watch().after.cargo.nearCart,"Cart reappeared at mill");
  tick(Order(O::MillHome));Restore(s);
  Check(s.Watch().atVillage && s.Watch().after.cargo.Done() && s.Gold()==gold+c.Fare(),"Reopened freight or missed home");
}
void Campaign(const std::string& data,bool wood,bool reverse,int hz) {
  Simulation s;Check(s.Load(data),"Siege save");
  const auto w=s.Watch();
  const auto before=s.Gold(),xp=s.Experience();
  const auto quest=s.CurrentQuest();
  Check(w.defence.Secured() && w.after.Offer() && w.after.wood==wood,"Wrong route");
  const auto mill=Order(O::Sawmill);
  s.Update(.02f,mill);Check(!s.Watch().after.atMill,"Early sawmill");
  unsigned count=0,steps=0,filled=0,quenched=0,nailed=0,focused=0;
  bool wet=false,haul=false,aim=false;
  for(int n=0;n<85*hz && !s.Watch().after.Paid();++n) {
    const auto old=s.Watch().after;
    s.Update(1.f/hz,Play(s,reverse));
    Check(s.Watch().lanterns.Offered(),"Reconstruction started the escort");
    const auto b=s.Watch().after;
    for(unsigned i=0;i<s.VisualEventCount();++i) {
      const auto kind=s.VisualEvents()[i].kind;
      count+=kind==CombatVisualKind::WatchPaid;
      filled+=kind==CombatVisualKind::FillPail;
      quenched+=kind==CombatVisualKind::Quench;
      nailed+=kind==CombatVisualKind::HammerBrace;
      focused+=kind==CombatVisualKind::FocusingGlass;
    }
    Check(s.Watch().defence.wall==w.defence.wall,"Changed original receipt");
    if(b.phase!=old.phase || old.wet!=b.wet || old.braced!=b.braced || old.lit!=b.lit) {
      ++steps;Restore(s);
    }
    if(!wet && b.water){wet=true;Restore(s);}
    if(!haul && b.Hauling() && Range(b.sled,B::wreck[b.tow])>2){haul=true;Restore(s);}
    if(!aim && b.aiming && b.focus>.32f){aim=true;Restore(s);}
    if(n%hz==hz-1 && n>43*hz) {
      std::cerr<<"Stuck "<<hz<<" "<<int(b.phase)<<" at "<<s.Player().x<<" "<<s.Player().z
               <<" aim "<<b.aiming<<" water "<<b.water<<" lit "<<b.lit<<" tow "<<b.tow<<" wet "<<b.wet<<" braced "<<b.braced<<std::endl;
      throw std::runtime_error("No progress");
    }
  }
  Check(wood?(filled==2 && quenched==2 && nailed==2 && !focused):(!filled && !quenched && !nailed && focused==3),"Wrong work sounds");
  Check(count==1 && steps==6 && (wood?wet && haul:aim),"Skipped live work or payout");
  Check(s.Watch().after.Paid() && !s.Watch().tracking && quest==s.CurrentQuest(),"Main quest or tracking");
  s.Update(.02f,Use());s.Update(.02f,Order(O::JoinWork));Restore(s);
  Check(s.Gold()==before+B::gold && s.Experience()==xp+B::xp,"Bad reward");
  for(int n=0;n<8*hz && !s.Watch().atVillage;++n)s.Update(1.f/hz,Go(s,WorldMap::spawn));
  s.Update(.02f,mill);
  Check(s.Watch().after.atMill && s.Map().CanStand(s.Player(),.46f),"Mill arrival");Restore(s);
  auto backup=s.Save();Freight(s,hz,hz==30?0:hz==60?1:hz==120?2:3);
  Check(s.Load(backup),"Restore mill");
  s.Update(.02f,Order(O::MillHome));
  Check(s.Watch().atVillage && s.Watch().after.Paid(),"Return road");
  s.Update(.02f,Order(O::Infirmary));Check(s.Watch().convoy.atCart,"Lost infirmary");
  s.Update(.02f,Order(O::Home));Check(s.Watch().atVillage,"Lost coach");Restore(s);
}
void Interrupt(const std::string& data,bool wood) {
  Simulation s;Check(s.Load(data),"Initial load");
  const auto step=[&](const Command& c){s.Update(1.f/120,c);};
  for(int i=0;i<3000 && !s.Watch().after.Busy();++i)step(Play(s));
  Check(s.Watch().after.Busy(),"Start work");
  Reject(s,"REBUILD 1 4 0 0 2 0 0 0 0 0");
  Reject(s,"REBUILD 2 0 0 0 2 0 0 0 0 0");
  Reject(s,"REBUILD 1 0 1 1 0 0 0 1 0 0");
  Reject(s,"REBUILD 1 3 0 0 0 500 500 0 0 0");
  Reject(s,"REBUILD 1 0 0 0 2 0 0 3 1 0.1");
  Reject(s,"REBUILD 1 0 0 0 2 0 0 0 0 0.2");
  const auto p=s.Player();
  step(Order(O::Infirmary));step(Order(O::Road));step(Order(O::Sawmill));
  Check(Range(p,s.Player())<.01f && s.Watch().after.Busy(),"Travel during work");
  Command jump;jump.jump=true;
  if(wood) {
    step(jump);
    Check(!s.Watch().after.water && !s.Watch().after.wet,"Jump should spill water");
    for(int i=0;i<3600 && !s.Watch().after.Hauling();++i)step(Play(s));
    Check(s.Watch().after.Hauling(),"Hitch not recovered");
    step(jump);Check(!s.Watch().after.Busy() && s.Watch().after.wet==3,"Lost fire progress");
  } else {
    for(int i=0;i<480 && s.Watch().after.focus<.3f;++i)step(Play(s));
    Check(s.Watch().after.focus>0,"Cannot focus");
    step(Use());
    Check(!s.Watch().after.aiming && !s.Watch().after.lit && !s.Watch().after.focus,"Released light counted");
  }
  Restore(s);
}
}
int main()try{
  for(bool wood:{true,false}) {
    const auto data=EndSiege(wood);
    Interrupt(data,wood);
    for(int hz:{30,60,120,144}) {
      Campaign(data,wood,false,hz);
      if(wood)Campaign(data,true,true,hz);
    }
  }
  std::cout<<"PASS: 12 complete routes and freight runs, both repair orders, interruptions, receipts, old saves and two-way travel\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
