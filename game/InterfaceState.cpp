#include "game/Interface.h"
#include "game/BuildLayout.h"
#include <algorithm>
#include <cmath>
#include <sstream>
namespace ui {
int Interface::SpellList::PageStart(int selected) const {
  return std::max(0,Index(selected))/buildlayout::rows*buildlayout::rows;
}
int Interface::SpellList::Turn(int selected,int direction) const {
  const int start=PageStart(selected)+direction*buildlayout::rows;
  return start>=0 && start<count?ids[start]:-1;
}
Interface::SpellList Interface::ListedSpells(rpg::ClassId school,int level,SpellFilter filter) const {
  SpellList list;
  // Group by unlock level without shuffling the pages when the character levels.
  for(int id=0;id<(rpg::AdvancedClass(school)?int(rpg::spells.size()):8);++id) {
    if(!rpg::ValidSpell(id))continue;
    if(filter!=SpellFilter::All && level<rpg::SpellLevel(id))continue;
    if(filter==SpellFilter::Missing && IsBound(id,school))continue;
    int pos=list.count++;
    while(pos>0 && rpg::SpellLevel(list.ids[pos-1])>rpg::SpellLevel(id)) {
      list.ids[pos]=list.ids[pos-1];--pos;
    }
    list.ids[pos]=id;
  }
  return list;
}
void Interface::FilterBook(SpellFilter filter,rpg::ClassId school,int level) {
  spellFilter=filter;spellDetails=false;
  const auto list=ListedSpells(school,level);
  if(list.count && !list.Contains(selectedSpell))lastSpell=selectedSpell=list.ids[0];
  InvalidateHitRegions();
}
void Interface::PlaceSpell(int spell,int slot,rpg::ClassId school,int level) {
  if(!EditingSpells() || slot<0 || slot>=hotbarSlots || !rpg::ValidClass(school) ||
     !rpg::ValidSpell(spell) || (spell>7 && !rpg::AdvancedClass(school)) || level<rpg::SpellLevel(spell))return;
  const auto before=ListedSpells(school,level);
  if(!before.Contains(spell))return;
  AssignHotbar(spell,slot,school);
  int focus=spell;
  if(spellFilter==SpellFilter::Missing) {
    const auto after=ListedSpells(school,level);
    // Keep the next unbound ability under the same pointer. A replacement
    // may itself return the displaced ability to this list.
    if(after.count)focus=after.ids[std::min(before.Index(spell),after.count-1)];
  }
  if(selectedSpell!=focus)spellDetails=false;
  lastSpell=selectedSpell=focus;
  InvalidateHitRegions();
}
void Interface::RemoveBinding(int slot,rpg::ClassId school,int level) {
  const int previous=HotbarSpell(slot,school);
  if(previous<0)return;
  ClearHotbar(slot,school);
  if(!EditingSpells())return;
  const auto list=ListedSpells(school,level);
  if(spellFilter==SpellFilter::Missing && !list.Contains(selectedSpell) && list.count)
    selectedSpell=lastSpell=list.ids[0];
  InvalidateHitRegions();
}
template<class State> std::string OpportunityKeys(const Interface& ui,const State& s) {
  std::string result;int count=0;std::array<bool,rpg::spells.size()> seen{};
  for(int slot=0;slot<Interface::hotbarSlots;++slot){
    const int ability=ui.HotbarSpell(slot,s.Class());
    if(!rpg::ValidSpell(ability) || !s.DisciplineReady(ability) || s.Level()<rpg::SpellLevel(ability) || seen[ability])continue;
    seen[ability]=true;
    if(count<3){if(count)result+=" / ";result+=Interface::BindingLabel(slot);}++count;
  }
  if(count>3)result+=" +"+std::to_string(count-3);
  return result;
}
std::string Interface::OpportunityBindings(const rpg::Simulation& s)const{return OpportunityKeys(*this,s);}
std::string Interface::OpportunityBindings(const HudSnapshot& s)const{return OpportunityKeys(*this,s);}
template<class Actor> std::vector<StatusEffect> StatusEffects(const Actor& enemy) {
  std::vector<StatusEffect> result;
  if(enemy.health<=0) return result;
  if(enemy.stunned>0) result.push_back({"Stunned","Unable to act until the stun expires.",24,enemy.stunned,0});
  if(enemy.rooted>0) result.push_back({"Rooted","Movement is prevented while the root lasts.",22,enemy.rooted,1});
  if(enemy.snared>0) result.push_back({"Snared","Movement speed is reduced while the snare lasts.",22,enemy.snared,2});
  if(enemy.exposed>0) result.push_back({"Exposed","Incoming attack damage is increased by 25%.",24,enemy.exposed,3});
  return result;
}
std::vector<StatusEffect> TargetStatusEffects(const rpg::Enemy& a){return StatusEffects(a);}
std::vector<StatusEffect> TargetStatusEffects(const HudActor& a){return StatusEffects(a);}
std::string Interface::SaveHotbars() const {
  std::ostringstream out;out<<"HOTBARS 9\n"<<actionBarPercent_<<'\n';
  for(const auto& bar:hotbars_) {for(int spell:bar) out<<spell<<' ';out<<'\n';}
  return out.str();
}
bool Interface::LoadHotbars(const std::string& data) {
  if(data.size()>4096) return false;
  std::istringstream in(data);std::string tag;int version=0;
  if(!(in>>tag>>version) || tag!="HOTBARS" || (version<1 || version>9)) return false;
  int percent=100;
  if(version>=9 && (!(in>>percent) || percent<80 || percent>120)) return false;
  auto candidate=hotbars_;
  for(auto& bar:candidate) {
    // Old layouts retain every existing binding; new modifier slots start empty.
    bar.fill(-1);
    for(int slot=0;slot<(version<5?10:hotbarSlots);++slot)
      if(!(in>>bar[slot]) || bar[slot] < -1 || bar[slot]>(version==1?4:version==2?5:version==3?6:version<6?7:version==6?9:version==7?11:14)) return false;
  }
  in>>std::ws;if(!in.eof()) return false;
  hotbars_=candidate;actionBarPercent_=percent;CancelDrag();InvalidateHitRegions();return true;
}
void Interface::Show(Panel next) {
  CancelBuildConfirmation();
  if (next==Panel::Build && panel!=Panel::Build) loadoutsPage=false;
  if (next==Panel::Journal && panel!=Panel::Journal) journalSelection=-1;
  const auto before=StateKey();
  if (next==Panel::Character) { characterOpen=true; if (panel!=Panel::Merchant) panel=Panel::None; }
  else if (next==Panel::Inventory) { inventoryOpen=true; if (panel!=Panel::Merchant) panel=Panel::None; }
  else { CancelDrag(); panel=next; }
  if (next==Panel::Merchant) {inventoryOpen=true;trophyBuyback=false;}
  if(panel!=Panel::None)trophiesOpen=forgeOpen=false;
  if (before!=StateKey()) InvalidateHitRegions();
}
void Interface::CompareKits(const rpg::BellRecords& book) {
  if(panel!=Panel::Trials)return;
  pairPage=!pairPage;
  if(pairPage)pairTier=choirPage && book.Open(rpg::BellRecords::choir)?rpg::BellRecords::choir:1;
  InvalidateHitRegions();
}
void Interface::EditKit(int key,const rpg::BellRecords& book) {
  if(panel!=Panel::Trials || !pairPage || key<1 || key>8)return;
  if(key<=4) {
    if(!book.Open(key))return;
    pairTier=key;
  } else {
    auto& kit=pairKits[(key-5)/2];
    if(key%2)kit.temper=rpg::Temper((int(kit.temper)+1)%int(rpg::Temper::Count));
    else kit.rune=rpg::Rune((int(kit.rune)+1)%(int(rpg::Rune::Bastion)+1));
  }
  InvalidateHitRegions();
}
void Interface::SetOnly(Panel next) {
  choirPage=pairPage=false;
  ResetFitting();
  selectedSpell=lastSpell=0; spellFilter=SpellFilter::All; spellDetails=false; CancelBuildConfirmation(); loadoutsPage=false; planningBuild=false; previewBuild=-1; selectedLoadout=0;
  CancelDrag(); InvalidateHitRegions(); characterOpen=inventoryOpen=trophiesOpen=forgeOpen=false; panel=Panel::None; Show(next);
}
void Interface::Toggle(Panel next) {
  if (panel!=Panel::None && panel!=Panel::Merchant && (next==Panel::Character || next==Panel::Inventory)) { Show(next); return; }
  if (IsOpen(next)) Close(next); else Show(next);
}
void Interface::Close(Panel next) {
  CancelBuildConfirmation();
  CancelDrag(); InvalidateHitRegions();
  if (next==Panel::Character) {characterOpen=false;ResetFitting();}
  else if (next==Panel::Inventory) inventoryOpen=trophiesOpen=forgeOpen=false;
  else panel=Panel::None;
}
bool Interface::IsOpen(Panel next) const {
  return next==Panel::Character?characterOpen:next==Panel::Inventory?inventoryOpen:panel==next;
}
bool Interface::PointerOverWindow() const {
  // Visible windows still occlude world input while their new hit geometry is
  // pending. A resize must neither activate an old button nor click through.
  return panel==Panel::Menu || (EditingSpells()?buildlayout::BookWindow:WindowBounds(panel)).Contains(mouseX_,mouseY_) ||
    (characterOpen && WindowBounds(Panel::Character).Contains(mouseX_,mouseY_)) ||
    (inventoryOpen && WindowBounds(Panel::Inventory).Contains(mouseX_,mouseY_)) ||
    (inventoryOpen && (trophiesOpen || forgeOpen) && panel==Panel::None && WindowBounds(Panel::Merchant).Contains(mouseX_,mouseY_));
}
Rect Interface::WindowBounds(Panel panel) {
  switch(panel) {
  case Panel::Character:return {12,106+sheetOffsetY,438,510};
  case Panel::Inventory:return {994,186,276,462};
  case Panel::Merchant:return {470,126,506,522};
  case Panel::Runes:return {231,47,818,555};
  case Panel::Trials:return {283,100,714,507};
  case Panel::Review:return {184,51,912,606};
  case Panel::Dispatch:return {16,100,450,445};
  case Panel::Quest:return {16,110,450,526};
  case Panel::Build:return {96,52,1088,595};
  case Panel::Map:return {130,44,1020,604};
  case Panel::Journal:return {180,70,920,572};
  default:return {};
  }
}
bool Interface::PointerOverUi() const {
  return PointerOverWindow() || std::any_of(regions_.begin(),regions_.end(),[&](const Region& region) {
    return region.event.action!=Action::SelectActor && region.Contains(mouseX_,mouseY_);
  });
}
bool Interface::ApplyLayout(const HudLayout& result) {
  if(!result.valid || result.state!=StateKey() || !std::isfinite(result.width) || !std::isfinite(result.height) ||
     result.width<=0 || result.height<=0)return false;
  regions_=result.regions;renderedState_=result.state;renderedWidth_=result.width;renderedHeight_=result.height;
  renderedClass_=result.school;renderedLevel_=result.level;
  if(result.reconcile) {
    selected=result.selected;selectedBag=result.selectedBag;selectedTalent=result.selectedTalent;
    questPage=result.questPage;questTextKey_=result.questTextKey;
  }
  return true;
}
bool Interface::ApplyLayout(HudLayout&& result) {
  // Transfer the reusable geometry buffer without allocating in legacy draws.
  // Metadata installation is shared with the copied-result path.
  auto geometry=std::move(result.regions);
  if(!ApplyLayout(static_cast<const HudLayout&>(result)))return false;
  regions_=std::move(geometry);return true;
}
Layout::Layout(float width,float height) {
  scale=std::max(.01f,std::min(width/1280.f,height/720.f)); x=(width-1280*scale)*.5f; y=(height-720*scale)*.5f;
}
const ItemInfo& Describe(Item item) { return rpg::DescribeItem(item); }
template<class State> bool OwnedValue(const State& s,Item item) { return s.Items().Count(item)>0; }
template<class State> bool EquippedValue(const State& s,Item item) {
  return rpg::ValidItem(item) && Describe(item).slot!=rpg::GearSlot::None && s.Items().Worn(Describe(item).slot)==item;
}
template<class State> bool CanUseValue(const State& s,Item item) {
  if (!Owned(s,item) || s.Health()<=0) return false;
  if(s.Gate().pair.Active() && item!=Item::Potion)return false;
  return item==Item::Potion?s.PotionCooldown()==0 && s.Health()<s.MaxHealth():Describe(item).slot!=rpg::GearSlot::None;
}
template<class State> ItemSummary SummarizeItemValue(const State& s,Item item) {
  if (!rpg::ValidItem(item)) return {};
  const auto info=s.ItemDefinition(item);
  const auto signedValue=[](auto value) { return (value>=0?std::string("+"):std::string())+std::to_string(int(value)); };
  if (item==Item::Potion) return {"Restores up to 40 health","Shared cooldown: 3 seconds",0};
  const auto worn=s.Items().Worn(info.slot);
  const auto next=s.Items().Stats(item),delta=next-s.Items().Stats();
  ItemSummary result;
  if (info.slot==rpg::GearSlot::Weapon) {
    result.stats="Strike "+std::to_string(int(next.strike+s.StrikeBonus()+s.ClassInfo().strike))+"  /  Heavy "+std::to_string(int(next.heavy+s.HeavyBonus()+s.ClassInfo().heavy));
    result.difference=float(delta.strike);
    result.comparison="Strike "+signedValue(result.difference)+"  /  Heavy "+signedValue(delta.heavy);
    if(delta.armor)result.comparison+="  /  "+std::string("Protection ")+signedValue(delta.armor);
  } else {
    result.stats="Damage reduction: "+std::to_string(int(info.armor));
    if(info.strike || info.heavy)result.stats="Strike "+signedValue(info.strike)+"  /  Heavy "+signedValue(info.heavy);
    if(info.armor && (info.strike || info.heavy))result.stats+="  /  "+std::string("Protection ")+signedValue(info.armor);
    result.difference=float(delta.strike?delta.strike:delta.heavy?delta.heavy:delta.armor);
    if(delta.strike || delta.heavy)result.comparison="Strike "+signedValue(delta.strike)+"  /  Heavy "+signedValue(delta.heavy);
    if(result.comparison.empty() || delta.armor) {
      if(!result.comparison.empty())result.comparison+="  /  ";
      result.comparison+="Protection "+signedValue(delta.armor);
    }
  }
  result.comparison=worn==item?"Currently equipped":result.comparison+(worn==Item::None?" vs empty slot":" vs worn gear");
  return result;
}
bool Owned(const rpg::Simulation& s,Item item){return OwnedValue(s,item);}
bool Equipped(const rpg::Simulation& s,Item item){return EquippedValue(s,item);}
bool CanUse(const rpg::Simulation& s,Item item){return CanUseValue(s,item);}
ItemSummary SummarizeItem(const rpg::Simulation& s,Item item){return SummarizeItemValue(s,item);}
bool Owned(const HudSnapshot& s,Item item){return OwnedValue(s,item);}
bool Equipped(const HudSnapshot& s,Item item){return EquippedValue(s,item);}
bool CanUse(const HudSnapshot& s,Item item){return CanUseValue(s,item);}
ItemSummary SummarizeItem(const HudSnapshot& s,Item item){return SummarizeItemValue(s,item);}
void ApplyItem(rpg::Command& command,const rpg::Simulation& s,Item item,int bagSlot) {
  if (!CanUse(s,item)) return;
  if (bagSlot!=-1 && (bagSlot<0 || bagSlot>=rpg::Inventory::capacity || s.Items().Bag()[bagSlot].item!=item)) return;
  if (item==Item::Potion) { command.usePotion=true; command.potionSource=bagSlot; }
  else if (Equipped(s,item)) command.inventory={rpg::InventoryAction::Unequip,int(Describe(item).slot),-1,item};
  else command.inventory={rpg::InventoryAction::Equip,bagSlot==-1?s.Items().Find(item):bagSlot,int(Describe(item).slot),item};
}
Event Interface::Pointer(float x,float y,float width,float height,bool clicked,bool rightClicked,bool held,bool released,float wheel) {
  pointerHeld_=held;
  const Layout layout(width,height); mouseX_=layout.LocalX(x); mouseY_=layout.LocalY(y);
  // Hit regions describe the last drawn layout, not a panel opened this frame.
  if (renderedState_!=StateKey() || width!=renderedWidth_ || height!=renderedHeight_) {
    CancelDrag(); InvalidateHitRegions(); return {};
  }
  const Region* hit=nullptr;
  for (auto it=regions_.rbegin();it!=regions_.rend();++it) if (it->Contains(mouseX_,mouseY_)) { hit=&*it; break; }
  if(panel==Panel::Review && hit && hit->event.action==Action::ReviewSeek && (held || clicked))
    return {Action::ReviewSeek,int(std::round(10000*(mouseX_-reviewClock.x)/reviewClock.w))};
  if(EditingSpells() && !spellDetails && !held && !clicked && !released && !rightClicked && dragSpell_<0 &&
     std::isfinite(wheel) && wheel!=0 && buildlayout::Spells.Contains(mouseX_,mouseY_)) {
    const int id=ListedSpells(renderedClass_,renderedLevel_).Turn(selectedSpell,wheel<0?1:-1);
    return id<0?Event{}:Event{Action::TurnBook,id};
  }
  if(turningHero_) {
    if(rightClicked || !(held || released))CancelDrag();
    else {
      previewYaw=std::remainder(pressYaw_+(mouseX_-pressX_)*.019f,motion::tau);
      if(released)turningHero_=false;
    }
    return {};
  }
  if(hit && hit->event.action==Action::InspectOutfit && !dragging_ && dragItem_==Item::None && dragSpell_<0) {
    if(rightClicked){previewYaw=0;fitting.Front();return {};}
    fitting.ZoomBy(wheel);
    if(clicked){turningHero_=true;pressYaw_=previewYaw;pressX_=mouseX_;}
    return {};
  }
  if (panel==Panel::Map && rightClicked) {
    if (hit && hit->event.action==Action::PlaceWaypoint) hasWaypoint=false;
    CancelDrag(); return {};
  }
  // A secondary click cancels an in-flight gesture before interpreting the
  // slot beneath it as a new remove/use action.
  if(rightClicked && (dragSpell_>=0 || dragItem_!=Item::None)) {CancelDrag();return {};}
  if(rightClicked && hit && hit->event.action==Action::Hotbar) {
    CancelDrag();RemoveBinding(hit->event.value,renderedClass_,renderedLevel_);return {};
  }
  if(dragSpell_>=0 && (held || released) && std::hypot(mouseX_-pressX_,mouseY_-pressY_)>6) dragging_=true;
  if(released && dragSpell_>=0) {
    Event result;
    if(hit && hit->event.action==Action::Hotbar) {
      if(dragging_) {
        if(dragHotbar_>=0) MoveHotbar(dragHotbar_,hit->event.value,renderedClass_);
        else PlaceSpell(dragSpell_,hit->event.value,renderedClass_,renderedLevel_);
      } else if(dragHotbar_==hit->event.value && EditingSpells()) {
        // Inspect the existing binding without firing a spell or consuming a potion.
        if(rpg::ValidSpell(dragSpell_) && (dragSpell_<=7 || rpg::AdvancedClass(renderedClass_)))
          result={Action::SelectSpell,dragSpell_};
      } else if(dragHotbar_==hit->event.value && hit->enabled) {
        result=dragSpell_==4?Event{Action::UseItem,int(Item::Potion)}:Event{Action::Ability,dragSpell_};
      }
    }
    if(dragging_ && dragHotbar_>=0 && !PointerOverUi() && x>=0 && y>=0 && x<width && y<height)
      RemoveBinding(dragHotbar_,renderedClass_,renderedLevel_);
    CancelDrag();return result;
  }
  if(clicked && hit && (hit->event.action==Action::Hotbar || hit->event.action==Action::SelectSpell)) {
    CancelDrag();
    // Level-gated spells still open their description. They cannot start a drag.
    if(hit->event.action==Action::SelectSpell && !hit->enabled)return hit->event;
    if(EditingSpells() && hit->event.action==Action::Hotbar && HotbarSpell(hit->event.value,renderedClass_)<0) {
      if(hit->enabled && FreeBinding(selectedSpell,renderedClass_)>=0) {
        PlaceSpell(selectedSpell,hit->event.value,renderedClass_,renderedLevel_);
      }
      return {};
    }
    dragHotbar_=hit->event.action==Action::Hotbar?hit->event.value:-1;
    dragSpell_=dragHotbar_>=0?HotbarSpell(dragHotbar_,renderedClass_):hit->event.value;
    pressX_=mouseX_;pressY_=mouseY_;
    return hit->event.action==Action::SelectSpell?hit->event:Event{};
  }
  if (rightClicked) {
    CancelDrag();
    if (hit && hit->enabled && hit->event.action==Action::SelectItem && rpg::ValidItem(Item(hit->event.value))) {
      auto result=hit->event; result.action=Action::UseItem; return result;
    }
    return {};
  }
  if (dragItem_!=Item::None && (held || released) && std::hypot(mouseX_-pressX_,mouseY_-pressY_)>6) dragging_=true;
  if (released) {
    Event result;
    if (dragging_ && hit && (panel==Panel::None || panel==Panel::Merchant)) {
      if (hit->event.action==Action::InspectOutfit && dragBag_>=0 && Describe(dragItem_).slot!=rpg::GearSlot::None)
        result={Action::TryOn,int(dragItem_)};
      else if (hit->gear>=0 && dragBag_>=0) result={Action::InventoryChange,0,{rpg::InventoryAction::Equip,dragBag_,hit->gear,dragItem_}};
      else if (hit->bag>=0 && dragGear_>=0) result={Action::InventoryChange,0,{rpg::InventoryAction::Unequip,dragGear_,hit->bag,dragItem_}};
      else if (hit->bag>=0 && dragBag_>=0) result={Action::InventoryChange,0,{rpg::InventoryAction::Move,dragBag_,hit->bag,dragItem_}};
    }
    CancelDrag(); return result;
  }
  if (!held && !clicked) CancelDrag();
  if (!clicked) return {};
  CancelDrag();
  if (!hit || !hit->enabled) return {};
  if (hit->event.action==Action::SelectItem && (hit->bag>=0 || hit->gear>=0)) {
    dragBag_=hit->bag; dragGear_=hit->gear; dragItem_=Item(hit->event.value); pressX_=mouseX_; pressY_=mouseY_;
  }
  if (hit->event.action==Action::PlaceWaypoint) {
    const float spanX=rpg::WorldMap::atlasDepth*hit->rect.w/hit->rect.h;
    pendingWaypoint={(mouseX_-hit->rect.x)/hit->rect.w*spanX-spanX*.5f,
      (.5f-(mouseY_-hit->rect.y)/hit->rect.h)*rpg::WorldMap::atlasDepth};
  }
  return hit->event;
}
}
