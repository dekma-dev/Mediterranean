#pragma once
#include "tests/TideLedgerFixture.h"
#include <stdexcept>

namespace irontest {
inline void PrepareVeteran(rpg::Simulation& s) {
  using namespace rpg;
  const auto Check=[](bool ok,const char* message){if(!ok)throw std::runtime_error(message);};
  Check(s.Load(ledgertest::Sealed(false)) && s.Level()==10,"Coastal veteran");
  for(int i=0;i<240;++i)s.Update(1.f/60,{});
  Command c;c.inventory={InventoryAction::Claim,-1,-1,Item::FirstLight};
  s.Update(.01f,c);
  c.inventory={InventoryAction::Equip,s.Items().Find(Item::FirstLight),0,Item::FirstLight};s.Update(.01f,c);
  Check(s.Items().Worn(GearSlot::Weapon)==Item::FirstLight,"Missing legendary blade");
  for(auto item:{Item::ReefShield,Item::SignalCoat,Item::SignalHelm,Item::ReefCloak}) {
    if(!s.Trophies()[int(item)-originalItems].Earned())continue;
    c.inventory={InventoryAction::Claim,-1,-1,item};s.Update(.01f,c);
    c.inventory={InventoryAction::Equip,s.Items().Find(item),int(DescribeItem(item).slot),item};s.Update(.01f,c);
  }
  for(auto item:{Item::Cloak,Item::Boots,Item::Belt,Item::Gloves}) {
    if(s.Items().Find(item)>=0 || s.Items().GuardCount()==3)continue;
    c.inventory={InventoryAction::Forge,-1,-1,item,0,{},Temper::Guard};s.Update(.01f,c);
  }
  Check(s.Items().GuardCount()==3,"Defensive veteran equipment");
  for(auto talent:{Talent::Vitality,Talent::WeaponTraining,Talent::Bulwark,Talent::WeaponMastery,Talent::Tempo,
                   Talent::Endurance,Talent::Executioner,Talent::Pressure,Talent::Resilience}) {
    Command learn;learn.learnTalent=int(talent);s.Update(.01f,learn);
  }
}
}
