#pragma once
#include "tests/CrossingFixture.h"
namespace sealtest {
using namespace rpg;
using R=BrokenSeal;
using O=WatchOrder;
using convoytest::Range;
using convoytest::Order;
inline Command Use(){Command c;c.interact=true;return c;}
inline std::string Village(unsigned alarms=0) {
  Simulation s;
  if(!s.Load(nighttest::Hospital()))throw std::runtime_error("Load infirmary");
  s.Update(1.f/120,Order(O::Night));
  for(int i=0;i<60*120 && s.Watch().night.Active();++i)s.Update(1.f/120,nighttest::Lead(s,alarms));
  if(!s.Watch().night.Home())throw std::runtime_error("Scout did not return");
  for(int i=0;i<360;++i)s.Update(1.f/120,{});
  return s.Save();
}

// Drive the same movement, selection and ability inputs as ordinary play.
// The fourth itinerary deliberately lets the kegs blow.
struct Play {
  bool west,both,tracksFirst=false;
  unsigned saveMask=3;
  std::vector<Vec2> path;
  Vec2 destination{};
  int nextClick=0;
  Play(bool w,bool b,bool t=false,unsigned save=3):west(w),both(b),tracksFirst(t),saveMask(save){}
  Command Step(const Simulation& s,int hz) {
    const auto r=s.Watch().raid;
    const auto p=s.Player();
    const auto move=[&](Vec2 q) {
      Command c;
      if(Range(q,p)<.15f)return c;
      if(s.Map().CanTravel(p,q,.46f))path.clear();
      else {
        if(Range(q,destination)>.01f || path.empty()) {
          destination=q;path=s.Map().FindPath(p,q,.46f);
        }
        while(!path.empty() && Range(p,path.front())<.25f)path.erase(path.begin());
        if(!path.empty())q=path.front();
      }
      const auto d=Range(p,q);
      if(d>.05f)c.movement={(q.x-p.x)/d,(q.z-p.z)/d};
      return c;
    };
    if(r.Paid() || s.Health()<=0)return {};
    if(r.Waiting() || r.Report())return r.nearScout?(s.CanTakeCoach()?Use():Command{}):move(R::scout);
    if(r.Searching()) {
      if(nextClick>0){--nextClick;return {};}
      if(!r.Seal() && (west || both) && !(tracksFirst && both && !r.wick)) {
        if(!r.nearPress)return move(R::press);
        nextClick=hz/4;
        for(int i=0;i<3;++i)if(r.ring[i])return Order(O(int(O::OuterRing)+i));
      }
      if(!r.wick && (!west || both))return r.nearCache?Use():move(r.TrailGoal());
      return Order(west?O::WestRoad:O::EastYard);
    }
    if(r.Marching())return move(r.Site());
    if(!r.west) {
      for(unsigned i=0;i<2;++i)if((saveMask&(1u<<i)) && r.Armed(i))
        return r.nearFuse==int(i)?Use():move(r.Device(i));
    }
    const Enemy* e=nullptr;
    for(const auto& a:s.Combatants())if(R::Member(a.id) && a.health>0){e=&a;break;}
    if(!e)return {};
    if(r.west && !r.spent && e->health==e->MaxHealth() && !s.Attacking() &&
       Range(e->position,r.Device(0))>R::snare)return move({-6.55f,-22.35f});
    Command c;
    if(Range(e->position,p)>5.8f)c=move(e->position);
    else if(!s.Attacking() && !s.CastingRecovery()) {
      for(int i:{1,3,0})if(s.Cooldown(i)<=0){c.ability=i;break;}
    }
    if(!s.TargetActor() || s.TargetActor()->id!=e->id)c.selectActor=e->id;
    if(s.Health()<=s.MaxHealth()*.6f && s.Potions() && s.PotionCooldown()<=0)c.usePotion=true;
    return c;
  }
};
}
