#include "tests/FeverWardFixture.h"
#include <iostream>
namespace {
using namespace fevertest;
void Check(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
void Resume(Simulation& s) {
  const auto text=s.Save();
  if(!s.Load(text) || s.Save()!=text) {
    std::cerr<<text.substr(text.find("WAGON "))<<std::endl;
    throw std::runtime_error("Ward roundtrip");
  }
}
void Reject(Simulation& s,const std::string& row) {
  const auto old=s.Save();
  auto data=old;
  const auto pos=data.find("FEVER ");
  data.replace(pos,data.find('\n',pos)-pos,row);
  Check(!s.Load(data) && old==s.Save(),"Invalid ward state accepted");
}
void Geometry() {
  F f;
  for(int i=0;i<3;++i) {
    Check(f.Aligned(F::Guide(i))==i,"Alignment");
    Check(F::InRay(F::bell[i],F::Guide(i)),"Projected lane");
    Check(!F::InRay(F::bell[(i+1)%3],F::Guide(i)),"Crossed lanes");
    f.mask=1u<<i;
    Check(f.Aligned(F::Guide(i))==-1,"Broken bell reused");
    f.mask=0;
  }
  Check(f.Aligned({40,66})<0 && !F::InRay({38,66},F::heart),"Short cast");
  Check(F::InRay({41.5f,66.8f},F::heart) && !F::InRay({33,66},F::entrance),"Capsule tips");
}
void Consequences(const std::string& initial) {
  Simulation s;
  Check(s.Load(initial),"Load before defeat");
  const auto gold=s.Gold(),xp=s.Experience();
  constexpr float dt=1.f/60;
  for(int i=0;i<60*45 && s.Watch().fever.phase!=Stage::Counsel;++i)s.Update(dt,Approach(s,false));
  s.Update(dt,Order(O::Thunder));
  Check(s.Watch().fever.thunder,"First tuning");
  s.Update(dt,Order(O::Refuge));
  Check(!s.Watch().fever.thunder,"Retune before fight");
  for(int i=0;i<60*8 && !s.Watch().fever.Tether();++i)s.Update(dt,Approach(s,false));
  Check(s.Watch().fever.Tether(),"Enter trial");
  const auto start=s.Save();
  // Take the first beam at full health and dodge the second. The second
  // bell must restore actual HP, without consuming an inventory potion.
  for(int i=0;i<60*7 && !s.Watch().fever.mask;++i)s.Update(dt,{});
  Check(s.Watch().fever.mask==1 && s.Health()<s.MaxHealth(),"Damage inside a locked lane");
  const auto wounded=s.Health();
  for(int i=0;i<60*7 && s.Watch().fever.Count()<2;++i)s.Update(dt,Fight(s));
  Check(s.Watch().fever.Count()==2 && s.Health()==std::min(s.MaxHealth(),wounded+28.f),"Refuge healing");
  Check(s.Load(start),"Reset trial");
  // The broken western bell cannot be struck again. Three misses cap the
  // deduction. Defeat clears the attempt without erasing the investigation.
  for(int i=0;i<60*35 && s.Health()>0 && s.Watch().fever.misses<3;++i)s.Update(dt,{});
  Check(s.Watch().fever.Reward()==66 && s.Watch().fever.mask==1,"Miss cap");
  Resume(s);
  for(int i=0;i<60*55 && s.Health()>0;++i)s.Update(dt,{});
  const auto f=s.Watch().fever;
  Check(s.Health()==0 && f.phase==Stage::Armed && !f.mask && !f.misses && !f.locked,"Death reset");
  Resume(s);
  Command recover;recover.respawn=true;s.Update(dt,recover);
  Check(s.Health()==s.MaxHealth() && s.Gold()==gold && s.Experience()==xp,"Respawn ledger");
  s.Update(dt,Order(O::Infirmary));
  Check(s.Watch().convoy.atCart && s.Watch().fever.phase==Stage::Armed,"Return after death");
  Resume(s);
}
void Run(const std::string& initial,int hz,bool thunder,bool miss,bool withdraw,bool empty) {
  Simulation s;
  Check(s.Load(initial),"Manifest load");
  const float dt=1.f/hz;
  if(empty) {
    for(int i=0;i<12*hz && !s.Watch().fever.atDriver;++i)s.Update(dt,Go(s,D::shelter));
    for(int i=0;i<4;++i)s.Update(dt,Use());
    Check(s.Watch().wagon.issued==3,"Empty cases");
  }
  const auto pay=s.Gold(),xp=s.Experience(),before=s.Potions();
  const auto campaign=s.CurrentQuest();
  s.Update(dt,Order(O::Thunder));Check(s.Watch().fever.Offer(),"Skip investigation");
  s.Update(dt,Order(O::Manifest));
  Check(s.Watch().fever.phase==Stage::Witness && s.Watch().tracking,"Accept");
  s.Update(dt,Order(O::Untrack));Check(!s.Watch().tracking,"Untrack");
  s.Update(dt,Order(O::Trace));Check(s.Watch().tracking,"Tracking");
  Reject(s,"FEVER 1 1 0 0 0 0 0 0");
  Reject(s,"FEVER 3 0 1 0 0 0 0 0");
  Reject(s,"FEVER 3 0 0 0 1 0 0 0");
  Reject(s,"FEVER 9 0 7 0 0 0 0 0");
  Reject(s,"FEVER 7 0 3 0 0 0 0 0");
  Reject(s,"FEVER 7 0 7 4 0 0 0 0");
  bool started=false,retreated=false,interview=false,counsel=false,duel=false,echo=false,protectedHit=false;
  bool counter=false;
  int state=-1;
  for(int frame=0;frame<hz*120 && !s.Watch().fever.Paid();++frame) {
    const auto w=s.Watch();
    const auto f=w.fever;
    const int key=100*int(f.phase)+10*f.Count()+f.locked;
    if(state!=key){Resume(s);state=key;}
    Check(s.Gold()==pay && s.Experience()==xp && s.CurrentQuest()==campaign,"Unrelated reward");
    if(!f.Fighting()) {
      if(f.phase==Stage::Patient)interview=true;
      if(f.phase==Stage::Counsel)counsel=true;
      if(withdraw && started && f.phase==Stage::Armed) {
        Check(!f.mask && !f.timer && !f.misses && !f.locked && f.thunder==thunder,"Retreat");
        retreated=true;
      }
      s.Update(dt,Approach(s,thunder));
      continue;
    }
    Check(!s.CanTakeCoach() && f.thunder==thunder,"Travel or retune during fight");
    if(!started) {
      started=true;
      Check(s.Potions()==before,"Medicine consumed at start");
      Reject(s,"FEVER 5 0 7 0 2 0 0 0");
      Reject(s,"FEVER 5 0 0 0 0.5 0 0 0");
      Reject(s,"FEVER 5 0 0 0 1 1 500 300");
      Reject(s,"FEVER 5 0 0 0 0 1 37 66");
      s.Update(dt,Order(O::Home));Check(s.Watch().fever.Fighting(),"Escaped arena");
    }
    if(withdraw && !retreated && f.mask) {
      s.Update(dt,Go(s,{28,66}));
      continue;
    }
    if(f.Tether() && f.locked) {
      const auto lock=f.aim;
      s.Update(dt,Fight(s,miss));
      if(s.Watch().fever.locked)Check(!Range(lock,s.Watch().fever.aim),"Lock followed hero");
      continue;
    }
    if(f.Tether() && !f.mask && !miss && !protectedHit && f.timer<4.9f) {
      Command cast;cast.selectActor=F::miron;cast.ability=0;s.Update(dt,cast);
      protectedHit=s.Attacking();continue;
    }
    if(f.Duel()) {
      if(!duel) {
        Check(f.mask==7 && f.misses==unsigned(miss),"Bad alignment");
        for(const auto& e:s.Combatants())if(e.id==F::miron)
          Check(e.health==e.MaxHealth()-(thunder?3*F::backlash:0),"Broken shield HP");
      }
      duel=true;
      echo|=f.echoFlash;
      if(f.echoFlash && f.flash>.85f && F::Distance(f.source,f.previous)<=F::blast-.2f)
        for(const auto& e:s.Combatants())if(e.id==F::miron && e.exposed>4.25f)counter=true;
    }
    s.Update(dt,Fight(s,miss));
  }
  const auto w=s.Watch();const auto f=w.fever;
  if(!f.Paid())std::cerr<<hz<<" phase "<<int(f.phase)<<" hp "<<s.Health()<<" at "<<s.Player().x<<","<<s.Player().z
    <<" mask "<<f.mask<<" misses "<<f.misses<<" timer "<<f.timer<<" goal "<<f.goal.x<<","<<f.goal.z<<std::endl;
  Check(f.Paid() && started && interview && counsel && duel && echo,"Incomplete encounter");
  Check(miss || counter,"Baited echo did not expose Miron");
  Check(!withdraw || retreated,"Retreat not reached");
  Check(miss || protectedHit,"Ward attack not attempted");
  Check(!w.tracking && s.Gold()==pay+f.Reward() && s.Experience()==xp+F::xp,"Payment mismatch");
  Check(w.wagon.issued==(empty?3:0),"Dispensary changed");
  Resume(s);
  s.Update(dt,Use());s.Update(dt,Order(O::Manifest));
  Check(s.Watch().fever.Paid() && s.Gold()==pay+f.Reward(),"Duplicate award");
  for(const auto& e:s.Combatants())Check(e.id!=F::miron,"Phantom boss");
}
}
int main()try{
  Geometry();
  const auto all=Manifest(),none=Manifest(7);
  Consequences(none);
  Run(all,60,false,false,false,false);
  Run(all,120,true,false,false,true);
  Run(none,30,true,true,false,false);
  Run(none,144,false,false,true,false);
  return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<std::endl;return 1;}
