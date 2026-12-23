#pragma once
#include "game/Simulation.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace ui {
// One score shared by the dressing-room performance and dummy coach.
// This observes primary hit receipts. It cannot start an action, modify
// the player's chain, spend a resource or grant progression.
struct ComboPractice {
  static constexpr std::array<int,3> skills{0,12,1};
  static constexpr std::array<int,3> Example(int spell) {
    auto chain=skills;
    if(spell==7 || spell==13)chain[1]=spell;
    if(spell==5 || spell==14)chain[2]=spell;
    return chain;
  }
  rpg::EntityId target=0;
  int confirmed=0;
  unsigned completed=0;
  float receipt=0;

  template<class State> static rpg::EntityId Selected(const State& s) {
    const auto* a=s.TargetActor();
    return a && a->kind==rpg::EnemyKind::Dummy && a->health>0 &&
      rpg::AdvancedClass(s.Class()) && s.Health()>0?a->id:0;
  }
  template<class State> void Update(float dt,const State& s) {
    const auto id=Selected(s);
    if(!id || target!=id)*this={};
    target=id;
    if(!id || !std::isfinite(dt) || dt<=0)return;
    receipt=std::max(0.f,receipt-dt);
    if(!receipt && confirmed==3)confirmed=0;
    using Kind=rpg::CombatVisualKind;
    for(std::size_t i=0;i<s.VisualEventCount();++i) {
      const auto& hit=s.VisualEvents()[i];
      if((hit.kind!=Kind::Hit && hit.kind!=Kind::HeavyHit) || !hit.primary ||
         hit.actor!=target || hit.target!=target || hit.school!=s.Class())continue;
      receipt=0;
      if(hit.ability==skills[0])confirmed=1;
      else if(confirmed==1 && hit.ability==skills[1])confirmed=2;
      else if(confirmed==2 && hit.ability==skills[2] && hit.chain>=2) {
        confirmed=3;
        ++completed;
        receipt=1.45f-std::clamp(hit.elapsed,0.f,1.45f);
      } else confirmed=0;
    }
    // A builder landing after expiry starts a fresh chain in simulation.
    // A missed swing, rejected command or secondary hit earns no step.
    if(confirmed<3 && s.ChainSteps()<confirmed)confirmed=0;
  }
  template<class State> bool Visible(const State& s)const {
    // Other valid routes keep the regular chain display.
    return target && target==Selected(s) && (confirmed || s.ChainSteps()==0);
  }
  int Next()const{return confirmed<3?skills[confirmed]:-1;}
};
}
