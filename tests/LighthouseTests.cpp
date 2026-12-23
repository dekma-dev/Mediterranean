#include "tests/LighthouseFixture.h"
#include <iostream>

namespace {
using namespace lighttest;
void Check(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
void Reload(Simulation& s) {
  const auto data=s.Save();
  if(!s.Load(data) || s.Save()!=data) {
    std::cerr<<data.substr(data.find("ANCHOR "),175)<<std::endl;
    throw std::runtime_error("Lighthouse save drift");
  }
}
void Reject(Simulation& s,const char* record) {
  const auto data=s.Save();const auto pos=data.find("LIGHT ");
  Check(pos!=data.npos,"Missing light");
  auto bad=data;bad.replace(pos,bad.find('\n',pos)-pos,record);
  Check(!s.Load(bad) && s.Save()==data,"Invalid lighthouse record accepted");
}
void MapChecks() {
  WorldMap m;
  Lamp lamp;
  for(int i=0;i<4;++i){
    lamp.clock=lamp.Period();
    const auto last=Lamp::Focus(lamp.Angle());
    Check(Lamp::Dist(last,lamp.Safe())<.0001f,"Beam misses its rune");
    lamp.pulses=(lamp.pulses+1)%4;lamp.clock=0;
    Check(Lamp::Dist(last,Lamp::Focus(lamp.Angle()))<.0001f,"Beam jumps between pulses");
  }
  for(unsigned j=0;j<3;++j) {
    lamp.moored=j;
    for(int k=0;k<=60;++k) {
      lamp.voyage=Lamp::transit*k/60;
      const auto p=lamp.Ship();
      for(auto buoy:Lamp::beacons)Check(Lamp::Dist(p,buoy)>4.5f,"Pilot collides with buoy");
    }
  }
  Check(m.CanStand(Lamp::console,.45f) && !m.CanStand(Lamp::wheel,.45f) &&
        m.CanStand(Lamp::book,.45f) && !m.CanStand(Lamp::table,.45f),"Interaction footprint");
  Check(!m.CanStand({51,135},.4f) && !m.CanStand(Lamp::tower,.4f),"Water or tower walkable");
  Check(!m.CanTravel(Ship::skiff,Lamp::pier,.4f) && m.FindPath(Ship::skiff,Lamp::pier).empty(),"Across water");
  auto edge=m.MoveAndSlide(Lamp::pier,{0,-80},.4f);
  Check(edge.z>=142.399f && edge.z<142.41f,"Fell off the pier");
  Check(!m.CanTravel({46,149},{56,149},.45f) && m.FindPath({46,149},{56,149}).size()>1,"Tower collision");
}
void Emergency(const std::string& start) {
  Simulation s;Check(s.Load(start),"Prior contract");
  constexpr float dt=1.f/60;
  s.Update(dt,Island(s));
  Reject(s,"LIGHT 0 0 0 0 0 0 0 0 0");
  Reject(s,"LIGHT 1 0 1 0 0 0 0 0 0");
  Reject(s,"LIGHT 4 0 3 0 0 0 1 0 0");
  Reject(s,"LIGHT 6 0 3 0 0 2 6 0 0");
  Reject(s,"LIGHT 8 0 3 0 0 0 0 0 0");
  Reject(s,"LIGHT 4 0 0 0 0 0 0 1 .5");
  auto l=s.Watch().light;
  if(l.witness) {
    auto wrong=Lamp::crew[(l.signal+1)%3];
    for(int i=0;i<480 && Lamp::Dist(s.Player(),wrong)>1;++i)s.Update(dt,Go(s,wrong));
    s.Update(dt,Use());
    Check(s.Watch().light.stage==PhaseL::Search && Lamp::Dist(s.Player(),wrong)<2,"False keeper");
  }
  for(int i=0;i<1800 && !s.Watch().light.Guiding();++i)s.Update(dt,Island(s));
  Check(s.Watch().light.Guiding(),"No lamp");
  Reject(s,"LIGHT 4 0 0 0 0 0 0 1 0");
  s.Update(dt,Use());s.Update(dt,Use());
  Check(s.Watch().light.faults==1 && s.Watch().light.latch>0,"Miss without lockout");
  Reload(s);
  for(int i=0;i<1000 && !s.Watch().light.moored;++i)s.Update(dt,Island(s));
  for(int i=0;i<140 && s.Watch().light.Guiding();++i)s.Update(dt,Go(s,Lamp::centre));
  l=s.Watch().light;
  Check(l.stage==PhaseL::Ready && l.moored==1 && !l.clock && !l.voyage,"Lost pilot");
  Reload(s);
  s.Update(dt,Order(O::Home));
  Check(s.Watch().atVillage && !s.Watch().light.nearby,"No passage home");
  Reload(s);
  for(int i=0;i<2100 && !s.Watch().light.Fighting();++i)s.Update(dt,Island(s));
  Check(s.Watch().light.Fighting(),"No Veyr");
  for(int i=0;i<280;++i)s.Update(dt,{});
  Check(s.Watch().light.faults==2 && !s.Watch().light.shards,"Missed pulse had no cost");
  for(int i=0;i<300 && s.Watch().light.Fighting();++i)s.Update(dt,Go(s,{66,163}));
  l=s.Watch().light;
  Check(s.Health()>0 && l.stage==PhaseL::Landing && l.moored==3 && !l.pulses && !s.TargetActor(),"Retreat failed");
  Reload(s);
  for(int i=0;i<560 && !s.Watch().light.Fighting();++i)s.Update(dt,Island(s));
  for(int i=0;i<6000 && s.Health()>0;++i)s.Update(dt,{});
  Check(s.Health()<=0 && s.Watch().light.stage==PhaseL::Landing && s.Watch().light.moored==3,"Lost ship on defeat");
}
void Journey(std::string start,int hz,bool decoy,ClassId id) {
  const auto pos=start.find("PROFILE ")+8;
  start.replace(pos,start.find(' ',pos)-pos,std::to_string(int(id)));
  Simulation s;Check(s.Load(start) && s.Class()==id && s.Watch().light.Offer(),"Crew profile");
  const float dt=1.f/hz;
  const int gold=s.Gold(),xp=s.Experience();
  int last=-1;unsigned seen=0;bool mirror=false,broken=false;
  for(int i=0;i<hz*95 && !s.Watch().light.Paid() && s.Health()>0;++i) {
    auto l=s.Watch().light;
    Check(s.Gold()==gold && s.Experience()==xp && (!l.Busy() || !s.CanTakeCoach()),"Early reward or travel");
    Check(l.witness==s.Watch().toll.Deal(),"Lost verdict");
    const int state=int(l.stage)*100+10*l.moored+2*l.shards+(l.voyage>1.f);
    if(state!=last){Reload(s);last=state;}
    if(l.voyage>1.f){
      seen|=1u<<l.moored;
      Check(l.Beam()==l.Bearing() && Lamp::Dist(l.Ship(),l.Berth())<Lamp::Dist(Lamp::course[l.moored],l.Berth()),"Pilot drift");
    }
    if(l.Fighting()) {
      mirror|=l.shards==1;broken|=!l.Shield();
      if(l.shards==1) {
        bool hit=false;
        for(const auto& e:s.Combatants())if(e.id==Lamp::clerk)hit=e.health==e.MaxHealth()-Lamp::reflected;
        Check(hit,"Mirror health");
      }
    }
    s.Update(dt,l.Fighting()?MirrorFight(s):Island(s,decoy));
  }
  const auto l=s.Watch().light;
  std::cout<<hz<<" Hz class "<<int(id)<<" crew "<<l.witness<<" stage "<<int(l.stage)<<" hp "<<s.Health()
    <<" faults "<<l.faults<<" at "<<s.Player().x<<","<<s.Player().z<<" "<<s.Message()<<std::endl;
  Check(l.Paid() && seen==7 && !l.faults && mirror && broken,"Incomplete crossing");
  Check((l.orders==Lamp::Orders::Decoy)==decoy,"Wrong order");
  Reload(s);s.Update(dt,Order(O::Publish));s.Update(dt,Order(O::Decoy));
  Check(s.Gold()==gold+l.Reward() && s.Experience()==xp+Lamp::xp && s.Watch().light.orders==l.orders,"Double payment");
}
}
int main()try{
  MapChecks();
  for(bool witness:{false,true}) {
    const auto start=Released(witness,true,witness);
    for(auto id:{ClassId::Mage,ClassId::Scout,ClassId::Warrior,ClassId::Priest})
      Journey(start,id==ClassId::Mage?144:id==ClassId::Scout?30:id==ClassId::Priest?60:120,witness,id);
    Emergency(start);
  }
  return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
