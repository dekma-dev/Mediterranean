#include "game/Inventory.h"
#include <algorithm>
#include <istream>
#include <ostream>
#include <string>

namespace rpg {
const char* QualityName(Quality quality) {
  static constexpr const char* names[]={"Poor","Common","Uncommon","Rare","Epic","Legendary"};
  static_assert(sizeof(names)/sizeof(*names)==int(Quality::Count));
  return unsigned(quality)<unsigned(Quality::Count)?names[int(quality)]:"";
}
const SetInfo& DescribeSet(GearSet group) {
  static constexpr SetInfo sets[]={
    {"",0,{},{}},
    {"Hunt of the Grey Wolf",3,{1,2,0},{0,0,1}},
    {"Signal fire",4,{2,0,0},{0,4,0}},
    {"Ward of the reef",4,{0,0,1},{2,3,0}},
    {"Crown of tides",2,{2,4,0},{}}
  };
  static_assert(sizeof(sets)/sizeof(*sets)==int(GearSet::Count));
  return sets[unsigned(group)<unsigned(GearSet::Count)?int(group):0];
}
bool ValidItem(Item item) { return int(item)>=0 && item<Item::Count; }
const ItemInfo& DescribeItem(Item item) {
  static const ItemInfo empty{Item::None,"Empty slot","No equipment","No item equipped.",GearSlot::None,0,6,10,0};
  static const ItemInfo items[]={
    {Item::Starter,"Frontier sword","Main hand / Common","A serviceable iron blade carried by the\nDawnwatch militia.",GearSlot::Weapon,1,20,35},
    {Item::Watchguard,"Watchguard blade","Main hand / Uncommon","A brass-hilted sword awarded for the\nfrontier patrol.",GearSlot::Weapon,1,27,45,0,Quality::Uncommon},
    {Item::Potion,"Healing draught","Consumable","Restores up to 40 health.\nThree-second shared potion cooldown.",GearSlot::None,20},
    {Item::Tunic,"Dawnwatch tunic","Chest / Travel clothes","Blue wool with brass buttons.\nYour starting chest piece.",GearSlot::Chest,1},
    {Item::Trousers,"Traveller's trousers","Legs / Travel clothes","Durable cloth trousers for long patrols.",GearSlot::Legs,1},
    {Item::Boots,"Weathered boots","Feet / Travel clothes","Leather boots with reinforced soles.",GearSlot::Feet,1},
    {Item::Ward,"Astral ward armor","Chest / Uncommon","Plate and pauldrons earned at the anchor.\nReduces incoming damage by 2.",GearSlot::Chest,1,0,0,2,Quality::Uncommon},
    {Item::Helm,"Watchman's helm","Head / Uncommon","Steel cap with a brass brow and cheek guards.\nReduces incoming damage by 1.",GearSlot::Head,1,0,0,1,Quality::Uncommon},
    {Item::Shield,"Dawnwatch shield","Off hand / Uncommon","An oak shield faced with blue cloth and brass.\nReduces incoming damage by 2.",GearSlot::Offhand,1,0,0,2,Quality::Uncommon},
    {Item::Shoulders,"Patrol shoulder guards","Shoulders / Travel gear","Layered leather guards with brass rivets.",GearSlot::Shoulders,1},
    {Item::Gloves,"Ranger's gloves","Hands / Travel gear","Supple leather gloves with fitted cuffs.",GearSlot::Hands,1},
    {Item::Belt,"Wayfarer's belt","Waist / Travel gear","A brass-buckled belt with two supply pouches.",GearSlot::Waist,1},
    {Item::Cloak,"Dawnwatch cloak","Back / Travel gear","A short blue travelling cloak with a brass clasp.",GearSlot::Back,1},
    {Item::Rustedge,"Saltbitten","Main hand","Stolen from a flooded armoury. Salt has eaten into the grip.",GearSlot::Weapon,1,14,22,0,Quality::Poor},
    {Item::SplitBoots,"Gnawed boots","Feet","Only the copper buckles are worth saving.",GearSlot::Feet,1,0,0,0,Quality::Poor},
    {Item::MessengerBelt,"Courier's sash","Waist","The wide belt braces the hips for a heavy blow.",GearSlot::Waist,1,0,1},
    {Item::HideGloves,"Rawhide wraps","Hands","A tight binding steadies the weapon hand.",GearSlot::Hands,1,1},
    {Item::TrackerLegs,"Wolfskin leggings","Legs","Double layers of cured hide guard the knees.",GearSlot::Legs,1,0,0,1,Quality::Uncommon,GearSet::Tracker},
    {Item::TrackerMantle,"Fang mantle","Shoulders","Each fang marks a pack leader brought down.",GearSlot::Shoulders,1,1,1,0,Quality::Uncommon,GearSet::Tracker},
    {Item::TrackerCloak,"Cloak of the pack","Back","A hunter embroiders the paths of six packs in silver thread.",GearSlot::Back,1,0,2,0,Quality::Uncommon,GearSet::Tracker},
    {Item::SignalWeapon,"Emberwake","Main hand","Coals from the first watchfire still glow beneath the steel.",GearSlot::Weapon,1,31,49,0,Quality::Rare,GearSet::Signal},
    {Item::SignalHelm,"Beacon keeper's helm","Head","A hammered brass visor shields the eyes from sparks.",GearSlot::Head,1,0,0,2,Quality::Rare,GearSet::Signal},
    {Item::SignalCoat,"Watchfire hauberk","Chest","Soot blackens the rivets around a gilded sun.",GearSlot::Chest,1,0,0,3,Quality::Rare,GearSet::Signal},
    {Item::SignalBoots,"Cinder treads","Feet","Studded heels hold firm on the ramparts.",GearSlot::Feet,1,1,2,0,Quality::Rare,GearSet::Signal},
    {Item::ReefWeapon,"Keelbreaker","Main hand","Forged from the iron of a shipwreck off the reef.",GearSlot::Weapon,1,34,56,0,Quality::Epic,GearSet::Reef},
    {Item::ReefGloves,"Gloves of the deep","Hands","Dark pearls shine along the fingers of the gauntlets.",GearSlot::Hands,1,2,3,0,Quality::Epic,GearSet::Reef},
    {Item::ReefCloak,"Black sail","Back","A strip of silk from a captured flagship.",GearSlot::Back,1,2,2,0,Quality::Epic,GearSet::Reef},
    {Item::ReefShield,"Breakwater shield","Off hand","Splinters of reef coral line the steel rim.",GearSlot::Offhand,1,0,0,3,Quality::Epic,GearSet::Reef},
    {Item::FirstLight,"First light","Main hand","A beam from the rescued lighthouse shines in its heart.",GearSlot::Weapon,1,38,61,0,Quality::Legendary,GearSet::Tide},
    {Item::HighTide,"Heart of the tide","Chest","Sevran's broken seals are reforged into a cuirass.",GearSlot::Chest,1,0,0,4,Quality::Legendary,GearSet::Tide}};
  static_assert(sizeof(items)/sizeof(items[0])==int(Item::Count),"Every item needs a catalog entry.");
  return ValidItem(item)?items[int(item)]:empty;
}
Inventory::Inventory() {
  gear_={Item::Starter,Item::Tunic,Item::Trousers,Item::Boots,Item::None,Item::None,
    Item::Shoulders,Item::Gloves,Item::Belt,Item::Cloak}; bag_[0]={Item::Potion,2};
}
Item Inventory::Worn(GearSlot slot) const { return int(slot)>=0 && int(slot)<gearCount?gear_[int(slot)]:Item::None; }
int Inventory::SetPieces(GearSet group,Item replacement) const {
  if(group==GearSet::None)return 0;
  const int overrideSlot=int(DescribeItem(replacement).slot);
  int n=0;
  for(int i=0;i<gearCount;++i)if(DescribeItem(i==overrideSlot?replacement:gear_[i]).group==group)++n;
  return n;
}
GearStats Inventory::Stats(Item replacement) const {
  GearStats result;
  const int overrideSlot=int(DescribeItem(replacement).slot);
  std::array<int,int(GearSet::Count)> pieces{};
  for(int i=0;i<gearCount;++i) {
    const auto info=Rated(i==overrideSlot?replacement:gear_[i]);
    // The empty item carries the unarmed base attack only for the weapon slot.
    if(info.id==Item::None && i!=int(GearSlot::Weapon))continue;
    result+={int(info.strike),int(info.heavy),int(info.armor)};
    if(info.group==GearSet::None)continue;
    const int n=++pieces[int(info.group)];
    const auto& set=DescribeSet(info.group);
    if(n==2)result+=set.pair;
    if(n==3)result+=set.trio;
  }
  return result;
}
int Inventory::Count(Item item) const {
  if (!ValidItem(item)) return 0;
  int count=0; for (const auto& stack : bag_) if (stack.item==item) count+=stack.count;
  for (auto worn : gear_) if (worn==item) ++count;
  return count;
}
int Inventory::Find(Item item) const {
  if (!ValidItem(item)) return -1;
  for (int i=0;i<capacity;++i) if (bag_[i].item==item) return i;
  return -1;
}
int Inventory::UsedSlots() const { return int(std::count_if(bag_.begin(),bag_.end(),[](const ItemStack& s) { return s.count>0; })); }
bool Inventory::Add(Item item,int count) {
  if (!ValidItem(item) || count<=0 || count>capacity*DescribeItem(item).stackLimit) return false;
  if (DescribeItem(item).stackLimit==1 && (count!=1 || Count(item)>0)) return false;
  auto next=bag_; const int limit=DescribeItem(item).stackLimit;
  for (auto& stack : next) if (stack.item==item) {
    const int added=std::min(count,limit-stack.count); stack.count+=added; count-=added;
  }
  for (auto& stack : next) if (stack.item==Item::None && count>0) {
    const int added=std::min(count,limit); stack={item,added}; count-=added;
  }
  if (count!=0) return false;
  bag_=next; return true;
}
bool Inventory::Consume(Item item,int source) {
  if (item!=Item::Potion) return false;
  return Remove(source==-1?Find(item):source,item);
}
bool Inventory::Remove(int source,Item expected) {
  if (source<0 || source>=capacity || !ValidItem(expected) || bag_[source].item!=expected || bag_[source].count<=0) return false;
  if (Tempering(expected).steps)return false;
  if (--bag_[source].count==0) bag_[source]={};
  return true;
}
bool Inventory::Equip(Item item) {
  return Apply({InventoryAction::Equip,Find(item),int(DescribeItem(item).slot),item});
}
bool Inventory::Apply(const InventoryCommand& command) {
  const int from=command.source,to=command.destination;
  if (command.action==InventoryAction::Sort) { Sort(); return true; }
  if (command.action==InventoryAction::Unequip) {
    if (from<0 || from>=gearCount || gear_[from]==Item::None || gear_[from]!=command.expected) return false;
    int target=to;
    if (target==-1) for (int i=0;i<capacity;++i) if (bag_[i].item==Item::None) { target=i; break; }
    if (target<0 || target>=capacity) return false;
    const auto replacement=bag_[target];
    if (replacement.item!=Item::None && (replacement.count!=1 || int(DescribeItem(replacement.item).slot)!=from)) return false;
    bag_[target]={gear_[from],1}; gear_[from]=replacement.item; return true;
  }
  if (from<0 || from>=capacity || bag_[from].item==Item::None || bag_[from].item!=command.expected) return false;
  if (command.action==InventoryAction::Split) {
    if (command.amount<=0 || command.amount>=bag_[from].count) return false;
    int target=to;
    if (target==-1) for (int i=0;i<capacity;++i) if (bag_[i].item==Item::None) { target=i; break; }
    if (target<0 || target>=capacity || bag_[target].item!=Item::None) return false;
    bag_[target]={bag_[from].item,command.amount}; bag_[from].count-=command.amount; return true;
  }
  if (command.action==InventoryAction::Equip) {
    if (to<0 || to>=gearCount || int(DescribeItem(bag_[from].item).slot)!=to || bag_[from].count!=1) return false;
    const auto old=gear_[to]; gear_[to]=bag_[from].item; bag_[from]={old,old==Item::None?0:1}; return true;
  }
  if (command.action!=InventoryAction::Move || to<0 || to>=capacity || from==to) return false;
  if (bag_[to].item==bag_[from].item) {
    const int transferred=std::min(bag_[from].count,DescribeItem(bag_[to].item).stackLimit-bag_[to].count);
    if (transferred==0) return false;
    bag_[to].count+=transferred; bag_[from].count-=transferred;
    if (bag_[from].count==0) bag_[from]={};
  } else std::swap(bag_[from],bag_[to]);
  return true;
}
void Inventory::Sort() {
  std::array<int,int(Item::Count)> totals{};
  for (auto stack : bag_) if (ValidItem(stack.item)) totals[int(stack.item)]+=stack.count;
  bag_.fill({}); int index=0;
  for (int item=0;item<int(Item::Count);++item) while (totals[item]>0) {
    const int count=std::min(totals[item],DescribeItem(Item(item)).stackLimit);
    bag_[index++]={Item(item),count}; totals[item]-=count;
  }
  std::stable_sort(bag_.begin(),bag_.begin()+index,[this](const ItemStack& a,const ItemStack& b) {
    if(a.item==Item::Potion || b.item==Item::Potion)return a.item==Item::Potion && b.item!=Item::Potion;
    return Rated(a.item).quality>Rated(b.item).quality;
  });
}
void Inventory::Write(std::ostream& out) const {
  out<<"GEAR"; for (auto item : gear_) out<<' '<<int(item);
  out<<"\nBAG"; for (auto stack : bag_) out<<' '<<int(stack.item)<<' '<<stack.count;
  out<<'\n';
  const int n=int(std::count_if(finishes_.begin(),finishes_.end(),[](Finish f){return f.steps!=0;}));
  if(n) {
    out<<"FORGE "<<n;
    for(int i=0;i<int(Item::Count);++i)if(auto f=finishes_[i];f.steps)
      out<<' '<<i<<' '<<int(f.steps)<<' '<<int(f.temper);
    out<<'\n';
  }
}
bool Inventory::Read(std::istream& input,int savedGearCount) {
  if (savedGearCount!=4 && savedGearCount!=6 && savedGearCount!=gearCount) return false;
  const int itemLimit=savedGearCount==gearCount?int(Item::Count):int(Item::Shoulders);
  Inventory candidate; std::string tag;
  if (!(input>>tag) || tag!="GEAR") return false;
  for (int i=0;i<savedGearCount;++i) {
    int item=0; if (!(input>>item) || item<-1 || item>=itemLimit ||
      (item!=-1 && int(DescribeItem(Item(item)).slot)!=i)) return false;
    candidate.gear_[i]=Item(item);
  }
  if (!(input>>tag) || tag!="BAG") return false;
  for (auto& stack : candidate.bag_) {
    int item=0,count=0;
    if (!(input>>item>>count) || item<-1 || item>=itemLimit || count<0 ||
      (item==-1 && count!=0) || (item!=-1 && (count==0 || count>DescribeItem(Item(item)).stackLimit))) return false;
    stack={Item(item),count};
  }
  for (int i=0;i<int(Item::Count);++i) if (DescribeItem(Item(i)).stackLimit==1 && candidate.Count(Item(i))>1) return false;
  if(savedGearCount==gearCount && !input.eof() && (input>>std::ws) && !input.eof() && input.peek()=='F') {
    int n=0,previous=-1;
    if(!(input>>tag>>n) || tag!="FORGE" || n<=0 || n>=int(Item::Count))return false;
    for(int i=0;i<n;++i) {
      int item=-1,steps=0,path=0;
      if(!(input>>item>>steps>>path) || item<=previous || item>=int(Item::Count) ||
         steps<1 || steps>=int(Quality::Count) || path<=0 || path>=int(Temper::Count))return false;
      candidate.finishes_[item]={std::uint8_t(steps),Temper(path)};
      previous=item;
    }
    // The campaign budget is checked after reading wildlife and story progress.
    if(!candidate.ValidForge({1000,Quality::Legendary,true}))return false;
  }
  *this=candidate; return true;
}
bool Inventory::MatchesCampaign(bool rewardWeapon,bool wardArmor,int potions,bool helm,bool shield,
  const std::array<int,int(Item::Count)>& sold) const {
  const auto total=[&](Item item) { return Count(item)+sold[int(item)]; };
  for (auto item : {Item::Starter,Item::Tunic,Item::Trousers,Item::Boots,Item::Shoulders,Item::Gloves,Item::Belt,Item::Cloak}) if (total(item)!=1) return false;
  return total(Item::Watchguard)==int(rewardWeapon) && total(Item::Ward)==int(wardArmor) && Count(Item::Potion)==potions &&
    total(Item::Helm)==int(helm) && total(Item::Shield)==int(shield);
}
Inventory Inventory::Migrate(int potions,bool rewardWeapon,bool equipped,bool wardArmor) {
  Inventory result; result.bag_.fill({}); if (potions>0) result.Add(Item::Potion,potions);
  if (rewardWeapon) { result.Add(Item::Watchguard); if (equipped) result.Equip(Item::Watchguard); }
  if (wardArmor) { result.Add(Item::Ward); result.Equip(Item::Ward); }
  return result;
}
}
