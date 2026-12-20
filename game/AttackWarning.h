#pragma once
#include "game/Simulation.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace rpg {
// Shared read-only selection for world warnings and the incoming-attack HUD.
// Re-evaluate on each snapshot. A sidestep, a root expiring or a second
// animal moving out of the lane can all change the expected contact point.
inline bool AttackFootprintContainsPlayer(const Simulation& s,const Enemy& e) {
  return s.InStrike(e,s.ForecastCharge(e));
}
struct AttackWarning {const Enemy* enemy=nullptr;bool threatens=false;float advance=0;};
template<std::size_t Capacity> struct AttackWarnings {
  std::array<AttackWarning,Capacity> rows{};
  unsigned count=0;
};
template<std::size_t Capacity> AttackWarnings<Capacity> ReadAttackWarnings(const Simulation& s) {
  static_assert(Capacity>0);
  AttackWarnings<Capacity> result;
  if(s.Health()<=0)return result;
  const auto before=[](const AttackWarning& a,const AttackWarning& b){
    if(a.threatens!=b.threatens)return a.threatens;
    if(a.enemy->windup!=b.enemy->windup)return a.enemy->windup<b.enemy->windup;
    return a.enemy->id<b.enemy->id;
  };
  const auto add=[&](const Enemy& e){
    if(!s.VisibleEnemyCast(e) || !std::isfinite(e.position.x+e.position.z+e.facing+e.windup))return;
    const float advance=s.ForecastCharge(e);
    const AttackWarning row{&e,s.InStrike(e,advance),advance};
    unsigned slot=0;while(slot<result.count && before(result.rows[slot],row))++slot;
    if(slot>=Capacity)return;
    for(unsigned n=std::min<unsigned>(result.count,unsigned(Capacity)-1);n>slot;--n)result.rows[n]=result.rows[n-1];
    result.rows[slot]=row;result.count=std::min<unsigned>(result.count+1,unsigned(Capacity));
  };
  for(const auto& e:s.Combatants())add(e);
  if(s.Sparring())add(s.SparringOpponent());
  return result;
}
// Use exactly the three displayed threats. Reading the identity before
// dispatch also makes the input safe if the rows re-sort during a step.
inline EntityId NextThreat(const Simulation& s) {
  const auto list=ReadAttackWarnings<3>(s);
  if(!list.count)return 0;
  if(const auto* selected=s.TargetActor())
    for(unsigned i=0;i<list.count;++i)
      if(list.rows[i].enemy->id==selected->id)return list.rows[(i+1)%list.count].enemy->id;
  return list.rows[0].enemy->id;
}
}
