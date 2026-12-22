#include "tests/DawnTrailFixture.h"
#include <iostream>
namespace {
using namespace dawntest;
void Check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void Reload(Simulation& s) {
  const auto a=s.Save();
  if(!s.Load(a) || s.Save()!=a){
    std::cerr<<a.substr(a.find("VIGIL "))<<std::endl;
    throw std::runtime_error("Resume");
  }
}
void Reject(Simulation& s,const char* record) {
  auto a=s.Save(),bad=a;
  const auto pos=a.find("WAGON ");
  bad.replace(pos,a.find('\n',pos)-pos,record);
  Check(!s.Load(bad) && a==s.Save(),"Invalid crossing accepted");
}
void Run(const std::string& data,bool mirrors,int hz,unsigned lose,bool reverse=false,bool retreat=false) {
  Simulation s;
  Check(s.Load(data),"Load dawn");
  const auto start=s.Watch();
  Check(start.wagon.Offer() && start.vigil.Paid() && start.atVillage,"Offer");
  const auto gold=s.Gold(),xp=s.Experience();
  const auto quest=s.CurrentQuest();
  s.Update(.01f,Order(O::Sawmill));
  s.Update(.01f,Order(O::WheelTracks));
  Check(s.Watch().wagon.Offer(),"Accepted outside village");
  s.Update(.01f,Order(O::MillHome));
  if(!start.vigil.light[0] || !start.vigil.light[1]){
    s.Update(.01f,Order(O::Bearings));
    Check(s.Watch().wagon.Offer(),"Missing lamp");
  }
  s.Update(.01f,Order(mirrors?O::Bearings:O::WheelTracks));
  s.Update(.01f,Order(mirrors?O::WheelTracks:O::Bearings));
  Check(s.Watch().wagon.Searching() && s.Watch().wagon.mirrors==mirrors,"Lost route");
  s.Update(.01f,Order(O::Untrack));Check(!s.Watch().tracking,"Untrack");
  s.Update(.01f,Order(O::Trace));Check(s.Watch().tracking,"Trace");
  Reload(s);
  Reject(s,"WAGON 1 0 3 0 0 0 0 -1 0 0 0");
  Reject(s,"WAGON 5 0 3 1 4 0 0 0 0 0 0");
  Reject(s,"WAGON 5 0 3 1 1 3 0 1 0 0 0");
  Reject(s,"WAGON 5 0 3 1 0 0 0 1 0 0.1 0");
  Reject(s,"WAGON 5 0 3 1 0 0 0 0 50 0 0");
  Reject(s,"WAGON 5 0 3 1 1 1 1 -1 0 0 0");
  Reject(s,"WAGON 6 0 3 1 1 0 1 -1 0 0 0");
  Reject(s,"WAGON 2 1 3 1 0 0 0 -1 0 0 0");
  if(!start.vigil.light[0] || !start.vigil.light[1])Reject(s,"WAGON 1 1 0 0 0 0 0 -1 0 0 0");
  bool active=false,trapped=false,lit=false,braked=false,ran=false,restarted=false;
  int key=-1;
  for(int i=0;i<hz*110 && !s.Watch().wagon.Paid();++i) {
    const auto d=s.Watch().wagon;
    int k=1000*int(d.phase)+100*d.reads+10*d.leg+d.lane;
    if(k!=key){Reload(s);key=k;}
    if(d.Busy())Check(!s.CanTakeCoach(),"Departed in combat");
    if(d.Searching() && d.reads && !active){
      active=true;
      if(mirrors && reverse)Check(d.reads==2,"East first");
      s.Update(.001f,Use());Check(s.Watch().wagon.reads==d.reads,"Read twice");
    }
    if(d.Fighting()) {
      if(retreat && !ran){s.Update(1.f/hz,Go(s,{0,-21}));continue;}
      if(d.net && !trapped){Reload(s);trapped=true;}
      for(const auto& e:s.Combatants())if(D::Member(e.id) && e.exposed>0 && e.stunned>0)lit=true;
    } else if(retreat && d.phase==Phase::Found && d.reads==3 && s.Player().z>-32 && !ran) {
      ran=true;Check(!d.net,"Net after retreat");
    }
    if(d.Escort() && retreat && !restarted){s.Update(1.f/hz,Go(s,{0,-20}));continue;}
    if(d.phase==Phase::Rescue && retreat && s.Player().z>-31)restarted=true;
    if(d.pressure>.3f && !braked){braked=true;Reload(s);}
    Check(s.Gold()==gold && s.Experience()==xp && s.Watch().vigil.Reward()==start.vigil.Reward(),"Early or repeated pay");
    s.Update(1.f/hz,Lead(s,lose,reverse));
  }
  const auto d=s.Watch().wagon;
  if(!d.Paid())std::cerr<<hz<<" phase "<<int(d.phase)<<" pos "<<s.Player().x<<','<<s.Player().z<<" leg "<<d.leg<<" hp "<<s.Health()<<" reads "<<d.reads<<" goal "<<d.range<<std::endl;
  Check(d.Paid() && d.broken==lose && d.leg==3 && lit && trapped!=mirrors,"Incomplete rescue");
  Check((lose&4) || braked,"No final brake");
  Check(!retreat || (ran && restarted),"No retreat");
  Check(s.Gold()==gold+d.Reward() && s.Experience()==xp+D::xp && s.CurrentQuest()==quest,"Wrong award");
  Reload(s);
  s.Update(.01f,Use());s.Update(.01f,Order(O::WheelTracks));
  Check(s.Watch().wagon.Paid() && s.Gold()==gold+d.Reward() && !s.Watch().tracking,"Duplicate award");
  for(const auto& e:s.Combatants())Check(!D::Member(e.id),"Pillager leak");
  Reject(s,"WAGON 7 0 3 1 3 0 0 -1 0 0 4");
  Reject(s,"WAGON 7 0 3 1 3 0 1 -1 0 0 3");
  Reject(s,"WAGON 6 0 3 1 3 0 0 -1 0 0 1");
  const auto before=s.Potions();
  for(int i=0;i<hz*12 && Range(s.Player(),D::shelter)>1.65f;++i)s.Update(1.f/hz,Go(s,D::shelter));
  for(int i=0;i<hz;++i)s.Update(1.f/hz,{});
  Check(Range(s.Player(),D::shelter)<2.2f,"Reach dispensary");
  for(int i=0;i<4;++i) {
    s.Update(.01f,Use());
    Reload(s);
    Check(s.Potions()==before+std::min(int(d.Stock()),i+1),"Wrong case count");
  }
  Check(!s.Watch().wagon.Supplies() && s.Gold()==gold+d.Reward(),"Spent the payment");
  for(int i=0;i<hz*12 && !s.CanTrade();++i)s.Update(1.f/hz,Go(s,WorldMap::quartermaster));
  Check(s.CanTrade(),"Quartermaster");
  for(int i=0;i<shopOffers[0].stock;++i){Command c;c.purchase=0;s.Update(.01f,c);}
  const int total=s.Potions();
  Reload(s);
  for(int i=0;i<total;++i) {
    Command c;c.trade={TradeAction::Sell,Item::Potion,s.Items().Find(Item::Potion)};
    s.Update(.01f,c);
  }
  Check(!s.Potions() && s.BuybackCount(Item::Potion)==total,"Draught resale");
  Reload(s);
  for(int i=0;i<total;++i){Command c;c.trade={TradeAction::Buyback,Item::Potion};s.Update(.01f,c);}
  Check(s.Potions()==total && !s.Watch().wagon.Supplies(),"Buyback restocked driver");
  Reload(s);
}
}
int main()try{
  const auto both=Dawn();
  Run(both,true,30,0);
  Run(both,true,144,7,true);
  Run(both,false,60,2);
  Run(Dawn(21),false,120,0,false,true);
  Run(Dawn(74),false,30,5);
  return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
