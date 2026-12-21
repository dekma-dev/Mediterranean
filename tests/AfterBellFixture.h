#pragma once
#include "tests/DefenceFixture.h"

namespace belltest {
using namespace rpg;
using B=AfterBell;
using O=WatchOrder;
using defencetest::Range;
using defencetest::Order;
using defencetest::Use;
using defencetest::Go;

inline std::string EndSiege(bool wood) {
  Simulation s;
  if(!s.Load(defencetest::AfterRaid(false,!wood,wood?0:3)))throw std::runtime_error("Scout orders");
  for(int n=0;n<120*100 && !s.Watch().defence.Secured();++n)
    s.Update(1.f/120,defencetest::Play(s,wood?O::Muster:O::DivertBow));
  for(int i=0;i<180;++i)s.Update(1.f/120,{});
  if(!s.Watch().defence.Secured() || s.Watch().after.wood!=wood)
    throw std::runtime_error("Wrong siege result");
  return s.Save();
}

inline Command Play(const Simulation& s,bool reverse=false) {
  const auto b=s.Watch().after;
  if(b.Paid())return {};
  auto approach=[&](Vec2 p,float tolerance=1.2f) {
    if(Range(s.Player(),p)>tolerance)return Go(s,p);
    return b.Busy() || s.CanTakeCoach()?Use():Command{};
  };
  if(b.Offer() || b.Report())return approach(b.Boss());
  if(!b.wood) {
    if(b.aiming)return b.aligned?Command{}:Go(s,B::Seat(b.lit));
    return approach(b.Lens());
  }
  const auto next=[&](unsigned mask) {return mask==1 || (!mask && reverse)?1:0;};
  if(b.water)return approach(B::pier[next(b.wet)]);
  if(b.wet!=3)return approach(B::cistern);
  if(b.Hauling())return approach(B::pier[b.tow],.79f);
  return approach(B::wreck[next(b.braced)]);
}
// Drive along the bend to avoid the east half of the palisade.
// The two crates are optional detours on opposite sides of the trail.
inline Command Drive(const Simulation& s,unsigned mask) {
  const auto b=s.Watch().after;
  const auto& c=b.cargo;
  if(c.Done())return {};
  if(!c.pulling)return c.nearCart?(s.CanTakeCoach()?Use():Command{}):Go(s,c.cart);
  if(s.Player().x>22.f && mask==2)return Go(s,{21.6f,-25.1f});
  for(unsigned i=0;i<2;++i)if((mask&(1u<<i)) && !c.Loaded(i))
    return c.pickup==int(i)?Use():Go(s,c.crate[i]);
  if(c.nearDock)return Use();
  auto p=s.Player();
  if(p.x>1.28f)return Go(s,{.18f,-24.6f});
  return Go(s,c.dock);
}

}
