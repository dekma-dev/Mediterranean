#pragma once
#include "game/Inventory.h"
#include "game/PreviewMotion.h"

namespace ui {
// References to items by type survive a bag sort. Resolve against a copy of
// the current inventory on each draw so a preview never grants real gear.
class FittingRoom {
  std::array<rpg::Item,rpg::Inventory::gearCount> items_;
  animation::HairMotion hair_;
  animation::ActionController action_;
  animation::AuthoredWeaponController weapon_;
  float attack_=-1;
  bool heavy_=false;
  float zoomGoal_=0,zoom_=0;
public:
  FittingRoom(){Clear();}
  void Clear(){items_.fill(rpg::Item::None);}
  void Remove(rpg::GearSlot slot) {
    if(unsigned(slot)<items_.size())items_[unsigned(slot)]=rpg::Item::None;
  }
  bool Trying(rpg::Item item) const {
    if(!rpg::ValidItem(item))return false;
    const auto slot=unsigned(rpg::DescribeItem(item).slot);
    return slot<items_.size() && items_[slot]==item;
  }
  bool Toggle(const rpg::Inventory& actual,rpg::Item item) {
    if(!rpg::ValidItem(item) || actual.Find(item)<0)return false;
    const auto slot=unsigned(rpg::DescribeItem(item).slot);
    if(slot>=items_.size())return false;
    items_[slot]=Trying(item)?rpg::Item::None:item;
    return true;
  }
  int ApplyToCopy(rpg::Inventory& copy) const {
    int count=0;
    for(auto item:items_)if(item!=rpg::Item::None && copy.Equip(item))++count;
    return count;
  }
  struct Difference {int strike=0,heavy=0,armor=0;};
  static Difference Compare(const rpg::Inventory& actual,const rpg::Inventory& fitted) {
    Difference delta;
    for(int i=0;i<rpg::Inventory::gearCount;++i) {
      const auto slot=rpg::GearSlot(i);
      const auto& equipped=rpg::DescribeItem(actual.Worn(slot));
      const auto& proposed=rpg::DescribeItem(fitted.Worn(slot));
      if(slot==rpg::GearSlot::Weapon) {
        delta.strike=int(proposed.strike-equipped.strike);
        delta.heavy=int(proposed.heavy-equipped.heavy);
      }
      delta.armor+=int(proposed.armor-equipped.armor);
    }
    return delta;
  }
  void Demonstrate(bool heavy){attack_=0;heavy_=heavy;zoomGoal_=0;}
  bool Demonstrating()const{return attack_>=0;}
  void Update(float dt,const rpg::Inventory& actual,float yaw,rpg::ClassId id) {
    for(auto& item:items_)if(item!=rpg::Item::None && actual.Find(item)<0)item=rpg::Item::None;
    if(dt<=0 || !std::isfinite(dt))return;
    zoom_+=(zoomGoal_-zoom_)*-std::expm1(-14.f*dt);
    const auto slot=rpg::GearSlot::Weapon;
    const bool armed=actual.Worn(slot)!=rpg::Item::None || items_[unsigned(slot)]!=rpg::Item::None;
    constexpr float rate=.74f;
    if(Demonstrating()) {
      attack_+=dt*rate;
      if(!armed || attack_>=combat::Duration(heavy_))attack_=-1;
    }
    action_.Update(dt,id,attack_,heavy_,-1,true,false,false,false,-1,int(heavy_));
    PreviewWeapon(id).Advance(weapon_,dt,attack_,heavy_,armed,rate,int(heavy_));
    hair_.Update(dt,yaw+action_.pose.yaw);
  }
  void ZoomBy(float wheel) {
    if(std::isfinite(wheel))zoomGoal_=std::clamp(zoomGoal_+wheel*.2f,0.f,1.f);
  }
  float Zoom() const {return zoom_;}
  void Front(){zoomGoal_=0;hair_.Reset();}
  animation::Sample Pose(float time,rpg::ClassId id,bool armed)const{
    auto pose=animation::Idle(time);
    pose.action=action_.pose;pose.hair=hair_.Pose();
    PreviewWeapon(id).Apply(pose,weapon_,time,armed);
    if(armed && Demonstrating() && !animation::RangedClass(id)){
      pose.attackSeconds=attack_;pose.heavyAttack=heavy_;
    }
    return pose;
  }
};
}
