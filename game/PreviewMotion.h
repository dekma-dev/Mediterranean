#pragma once
#include "game/Animation.h"
#include "game/ClassEquipment.h"

namespace ui {
// Both presentation cameras consume the same weapon rig and authored hand
// channels. They have separate clocks and never emit a combat command.
struct PreviewWeapon {
  rpg::WeaponForm form;
  bool staff,bow,blade,prayer;
  int style;
  explicit PreviewWeapon(rpg::ClassId id)
    :form(rpg::WeaponFor(id).form),staff(rpg::StaffWeapon(form)),
     bow(form==rpg::WeaponForm::Handbow),
     blade(form==rpg::WeaponForm::Blade || form==rpg::WeaponForm::Mace || form==rpg::WeaponForm::Cleaver),
     prayer(form==rpg::WeaponForm::Scepter),
     style(animation::HeroStyle(id)) {}

  void Advance(animation::AuthoredWeaponController& weapon,float dt,float seconds,bool heavy,
               bool equipped,float rate,int ability) const {
    weapon.Update(dt,seconds,heavy,staff||prayer,equipped && (staff||bow||blade||prayer),rate,bow,ability,style);
  }
  void Apply(animation::Sample& pose,const animation::AuthoredWeaponController& weapon,float time,bool equipped) const {
    pose.heroStyle=equipped?style:-1;
    pose.authoredGait=true;pose.authoredClock=time;
    pose.authoredEquipment=!equipped?playerclips::Equipment::None:staff?playerclips::Equipment::Staff:
      bow?playerclips::Equipment::Bow:blade?playerclips::Equipment::Sword:playerclips::Equipment::None;
    animation::ApplyWeapon(pose,weapon);
  }
};
}
