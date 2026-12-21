#include "tests/ConvoyFixture.h"
#include <iostream>

namespace {
using namespace convoytest;
void Check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void Step(Simulation& s,Command cmd={},int steps=1) {while(steps-->0)s.Update(1.f/120,cmd);}
void Reload(Simulation& s) {
  const auto data=s.Save();
  Check(s.Load(data) && data==s.Save(),"Road state not restored");
}
void Reject(Simulation& s,const std::string& data) {
  const auto before=s.Save();
  Check(!s.Load(data) && before==s.Save(),"Invalid convoy data changed the campaign");
}

// Edit only the health field in a snapshot earned by playing the encounter.
// The rest of the fixture, including the shot timing, remains live.
void Wound(std::string& data,std::size_t start,int field) {
  Check(start!=data.npos,"Missing health record");
  for(int n=0;n<field;++n)start=data.find(' ',start)+1;
  data.replace(start,data.find(' ',start)-start,"1");
}
void LastShot(const std::string& signal) {
  Simulation s;Check(s.Load(signal),"Blue signal");
  Step(s,Order(O::Hollow));
  for(int i=0;i<1200 && !s.Watch().convoy.Defending();++i)Step(s,Play(s,0));
  auto ambush=s.Save();
  Wound(ambush,ambush.find("SENTRY 115 "),4);
  Check(s.Load(ambush),"Wounded slinger");
  for(int i=0;i<720 && !s.Watch().convoy.down;++i) {
    auto cmd=Play(s,0);
    if(s.Watch().convoy.aim>.85f)cmd.ability=-1;
    Step(s,cmd);
  }
  const auto shot=s.Watch().convoy;
  Check(shot.Defending() && shot.down==1 && shot.bolt>0 && shot.losses==0,"Killing the slinger erased a shot in flight");
  Reload(s);Step(s,{},140);
  Check(s.Watch().convoy.phase==P::Rally && s.Watch().convoy.losses==1,"Final shot not resolved before rally");
}

void Infirmary(Simulation& s) {
  const auto gold=s.Gold(),xp=s.Experience();
  Step(s,Order(O::Infirmary));
  Check(s.Watch().convoy.atCart && Range(s.Player(),C::coach)<.01f,"Lost infirmary route");
  auto save=s.Save();
  Wound(save,save.find('\n',save.find("PROFILE "))+1,2);
  Check(s.Load(save) && s.Health()==1,"Wounded visitor");
  Command aid;aid.interact=true;Step(s,aid);Step(s,{},72);
  Check(s.Watch().convoy.work>0 && !s.CanTakeCoach() && s.Health()==1,"Treatment paid too early");
  const auto partial=s.Save();
  Command stop;stop.jump=true;Step(s,stop);
  Check(!s.Watch().convoy.work && s.Health()==1,"Jump did not cancel treatment");
  Check(s.Load(partial) && !s.Watch().convoy.work && s.Health()==1,"Loading completed treatment");
  Step(s,aid);Step(s,{},250);
  Check(s.Health()==s.MaxHealth() && !s.Watch().convoy.work && s.Gold()==gold && s.Experience()==xp,"Invalid treatment reward");
  Step(s,Order(O::Road));Check(s.Watch().atPass,"No return from the field");
  Step(s,Order(O::Infirmary));Reload(s);
  Check(s.Watch().convoy.atCart,"No gate to infirmary coach");
}
void Paths() {
  WorldMap map;
  Check(map.CanStand(C::coach,.45f) && map.CanTravel(C::coach,C::depot,.45f),"Blocked infirmary stop");
  for(bool high:{false,true}) {
    C c;c.ridge=high;
    for(int i=0;i<1000;++i) {
      const auto p=c.Route(high,i*.001f),q=c.Route(high,(i+1)*.001f);
      Check(map.CanStand(p,1.08f) && map.CanTravel(p,q,.89f),"Blocked wheel track");
    }
    for(unsigned w=0;w<2;++w) {
      c.cleared=w;c.progress=c.Stop();
      const auto p=c.Position();
      for(unsigned j=0;j<2;++j)Check(map.CanStand(c.Post(j),.60f) &&
        map.CanTravel(p,c.Post(j),.45f),"Blocked reinforcement or shot");
      Check(c.Covers(c.At(.35f),.30f,.40f) && !c.Covers(c.At(.35f),.70f,1),"Shot sweep");
    }
  }
}

void Escort(const std::string& save,int history,bool high,int action,int hz) {
  Simulation s;Check(s.Load(save),"Start with a paid signal");
  const auto xp=s.Experience(),gold=s.Gold();
  const auto roster=s.Combatants().size();
  const auto quest=s.CurrentQuest();
  Step(s,Order(high?O::Ridge:O::Hollow));
  int receipts=0,stops=0,arrivals=0,damage=0,blocks=0,shots=0;
  bool restoredBolt=false;
  unsigned waves=0;
  for(int n=0;n<80*hz && !s.Watch().convoy.Paid();++n) {
    auto before=s.Watch().convoy;
    s.Update(1.f/hz,Play(s,action));
    const auto v=s.Watch();const auto& c=v.convoy;
    Check(c.progress>=before.progress && c.progress-before.progress<.005f,"Road jump");
    Check(s.Health()>0,"Hero died during escort");
    if(c.Defending() && !before.Defending()) {
      ++waves;
      const auto count=waves==1 && history==0?1u:2u;
      Check(v.Ambushers()==count && s.Combatants().size()==roster+count,"Guard roster");
      if(waves==1)Check(std::abs(c.aim-(history==0?4.3f:history==1?5.5f:2.45f))<.001f,"Signal warning");
      Check(watchtest::Find(s,c.Shooter())!=nullptr,"Missing slinger");
      if(waves==2)Check(!watchtest::Find(s,C::first) &&
        watchtest::Find(s,c.Shooter()+1)->kind==(high?EnemyKind::Reaver:EnemyKind::Raider),"Wrong second wave");
      Reload(s);
    }
    if(c.bolt>0 && c.bolt<C::flight*.85f && !restoredBolt) {
      restoredBolt=true;Reload(s);
      Check(s.Watch().convoy.bolt==c.bolt,"Restarted bolt");
    }
    if(c.phase!=before.phase && c.phase==P::Rally)++stops;
    if(c.phase!=before.phase && c.phase==P::Arrival)++arrivals;
    for(unsigned i=0;i<s.VisualEventCount();++i) {
      const auto k=s.VisualEvents()[i].kind;
      receipts+=k==CombatVisualKind::WatchPaid;
      shots+=k==CombatVisualKind::ConvoyShot;blocks+=k==CombatVisualKind::ConvoyBlock;
      damage+=k==CombatVisualKind::ConvoyHit;
    }
  }
  const auto c=s.Watch().convoy;
  Check(c.Paid() && waves==2 && stops==2 && arrivals==1 && c.cleared==2,"Delivery incomplete");
  Check(c.blocks==unsigned(blocks) && c.losses==unsigned(damage) && shots==blocks+damage,"Shot receipt mismatch");
  Check(action==2?c.losses==3:action==1?c.blocks==1 && !c.losses:!c.blocks && !c.losses,"Unexpected cargo loss");
  Check(s.Experience()==xp+75 && s.Gold()==gold+(high?45:35)-(action==2?15:0) && receipts==1,"Incorrect reward");
  Check(s.Combatants().size()==roster && s.CurrentQuest()==quest && !s.Watch().tracking,"Campaign contamination");
  Reload(s);
  Command repeat;repeat.interact=true;Step(s,repeat,300);
  Step(s,Order(O::Home));Check(s.Watch().atVillage,"No home coach at infirmary");
  if(history==0 && hz==120 && action==1)Infirmary(s);
  Step(s,Order(O::North));Step(s,Order(O::Ridge));Step(s,Order(O::Hollow));
  Check(s.Watch().convoy.Paid() && s.Watch().north.atRoad && s.Gold()==gold+c.Reward() && s.Experience()==xp+75,"Repeated delivery");
}

void Recovery(const std::string& save) {
  Simulation s;Step(s,Order(O::Hollow));Check(!s.Watch().convoy.Started(),"Sequence bypass");
  Check(s.Load(save) && save.find("CONVOY ")==save.npos,"Old signal save");
  const auto p=s.Player();Step(s,Order(O::Infirmary));Check(Range(s.Player(),p)==0,"Pre-delivery infirmary bypass");
  Step(s,Order(O::Home));Step(s,Order(O::Ridge));Check(!s.Watch().convoy.Started(),"Started at wrong post");
  Step(s,Order(O::North));Step(s,Order(O::Ridge));
  Step(s,Order(O::Untrack));Step(s,{},10*120);
  Check(s.Watch().convoy.waiting && !s.Watch().tracking,"Convoy left its escort");
  auto mark=s.Watch().convoy.progress;Step(s,{},600);
  Check(mark==s.Watch().convoy.progress,"Wagon continued beyond range");
  Step(s,Order(O::Trace));Reload(s);
  for(int i=0;i<15*120 && !s.Watch().convoy.Defending();++i)Step(s,Play(s,0));
  Check(s.Watch().convoy.Defending() && !s.EnterGateDrill(),"Drill interrupted the ambush");
  Reload(s);
  const auto at=s.Save();
  auto bad=at;bad.replace(bad.find("SENTRY 115"),10,"SENTRY 117");Reject(s,bad);
  bad=at;bad.replace(bad.find("CONVOY 2"),8,"CONVOY 5");Reject(s,bad);
  bad=at;bad.replace(bad.find("CONVOY 2 1 0"),12,"CONVOY 2 1 4");Reject(s,bad);
  Reject(s,at.substr(0,at.find("SENTRY 115")));Reject(s,at+at.substr(at.find("CONVOY ")));
  // Move deliberately into the cutter's reach, then let him strike.
  for(int i=0;i<360 && s.Watch().convoy.distance>1.f;++i) {
    const auto p=s.Player(),q=s.Watch().convoy.Position();
    Command advance;advance.movement={q.x-p.x,q.z-p.z};Step(s,advance);
  }
  for(int i=0;i<75*120 && s.Health()>0;++i)Step(s);
  Check(s.Health()==0,"No consequence for abandoning the defence");
  Command spawn;spawn.respawn=true;Step(s,spawn);Step(s,{},300);Reload(s);
  Check(s.Watch().atVillage && s.Watch().convoy.Defending(),"Wipe cleared convoy");
  Step(s,Order(O::Rejoin));Check(s.Watch().convoy.distance<7,"No way back to wagon");
  Check(s.Load(at),"Reload first ambush");
  for(int i=0;i<30*120 && !s.Watch().convoy.work;++i)Step(s,Play(s,0));
  Check(s.Watch().convoy.work>0,"Repair missing");
  const auto partial=s.Save();const auto health=s.Health();
  Command move;move.movement={1,0};Step(s,move);
  Check(!s.Watch().convoy.work && s.Watch().convoy.phase==P::Rally && s.Health()==health,"Interrupted repair healed");
  Check(s.Load(partial) && !s.Watch().convoy.work && s.Watch().convoy.phase==P::Rally,"Loading completed repair");
}
}
int main()try {
  Paths();
  for(int history=0;history<3;++history) {
    const auto save=Signal(history);
    if(history==0)LastShot(save);
    if(history==1)Recovery(save);
    for(int hz:{30,60,120,144})for(bool ridge:{false,true})for(int action:{0,1,2}) {
      std::cout<<"signal "<<history<<" hz "<<hz<<" ridge "<<ridge<<" tactic "<<action<<'\n';
      Escort(save,history,ridge,action,hz);
    }
  }
  std::cout<<"PASS: 72 escorts, direct combat, interception, axle repair, saves and rejoining after death\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
