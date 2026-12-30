#pragma once
#include <array>
#include <cstdint>
#include <iosfwd>

namespace rpg {
enum class Item { None=-1,Starter,Watchguard,Potion,Tunic,Trousers,Boots,Ward,Helm,Shield,Shoulders,Gloves,Belt,Cloak,
  Rustedge,SplitBoots,MessengerBelt,HideGloves,TrackerLegs,TrackerMantle,TrackerCloak,
  SignalWeapon,SignalHelm,SignalCoat,SignalBoots,ReefWeapon,ReefGloves,ReefCloak,ReefShield,
  FirstLight,HighTide,Count };
enum class GearSlot { None=-1,Weapon,Chest,Legs,Feet,Head,Offhand,Shoulders,Hands,Waist,Back,Count };
enum class Quality { Poor,Common,Uncommon,Rare,Epic,Legendary,Count };
enum class GearSet { None,Tracker,Signal,Reef,Tide,Count };
const char* QualityName(Quality quality);
struct GearStats {
  int strike=0,heavy=0,armor=0;
  GearStats operator-(GearStats b) const { return {strike-b.strike,heavy-b.heavy,armor-b.armor}; }
  GearStats& operator+=(GearStats b) {strike+=b.strike;heavy+=b.heavy;armor+=b.armor;return *this;}
};
struct SetInfo {
  const char* name;
  int size;
  GearStats pair,trio;
};
const SetInfo& DescribeSet(GearSet group);
struct ItemInfo {
  Item id;
  const char* name;
  const char* type;
  const char* description;
  GearSlot slot;
  int stackLimit;
  float strike=0,heavy=0,armor=0;
  Quality quality=Quality::Common;
  GearSet group=GearSet::None;
};
const ItemInfo& DescribeItem(Item item);
bool ValidItem(Item item);
constexpr int originalItems=int(Item::Rustedge);
constexpr int trophyCount=int(Item::Count)-originalItems;
constexpr bool IsTrophy(Item item){return int(item)>=originalItems && item<Item::Count;}
constexpr Item TrophyItem(int index){return index>=0 && index<trophyCount?Item(originalItems+index):Item::None;}
struct Trophy {
  const char* source="";
  int progress=0,required=1;
  bool Earned()const{return progress>=required;}
};
using TrophyBook=std::array<Trophy,trophyCount>;
struct ItemStack { Item item=Item::None; int count=0; };
enum class Temper : std::uint8_t { None,Edge,Force,Guard,Count };
struct Finish {
  std::uint8_t steps=0;
  Temper temper=Temper::None;
};
struct ForgeBudget {
  int earned=0;
  Quality limit=Quality::Uncommon;
  bool safe=false;
};
struct ForgeOffer {
  Finish next{};
  ItemInfo result{};
  GearStats projected{};
  int cost=0;
  const char* blocked="";
  bool Ready()const{return !*blocked;}
};
const char* TemperName(Temper temper);
const char* ForgeGate(Quality target);
enum class InventoryAction { None,Move,Equip,Unequip,Sort,Split,Claim,Forge };
struct InventoryCommand {
  InventoryAction action=InventoryAction::None;
  int source=-1,destination=-1;
  Item expected=Item::None;
  int amount=0;
  Finish previous{};
  Temper temper=Temper::None; // None returns all ore and restores the original item.
  Quality target=Quality::Count; // Default to the next grade, or retemper at the cap.
};
class Inventory {
public:
  static constexpr int capacity=24,gearCount=int(GearSlot::Count);
  Inventory();
  const std::array<ItemStack,capacity>& Bag() const { return bag_; }
  Item Worn(GearSlot slot) const;
  Finish Tempering(Item item) const {return ValidItem(item)?finishes_[int(item)]:Finish{};}
  ItemInfo Rated(ItemInfo base) const;
  ItemInfo Rated(Item item) const {return Rated(DescribeItem(item));}
  int Invested(Item item) const;
  int TotalInvested() const;
  int GuardCount() const;
  std::array<Item,3> TrialPieces() const;
  Inventory TrialOutfit(Temper path) const;
  ForgeOffer Quote(Item item,Temper path,ForgeBudget budget,Quality target=Quality::Count) const;
  bool Forge(const InventoryCommand& command,ForgeBudget budget);
  bool ValidForge(ForgeBudget budget) const;
  // A replacement can be inspected even if it is still on a corpse or at the merchant.
  GearStats Stats(Item replacement=Item::None) const;
  int SetPieces(GearSet group,Item replacement=Item::None) const;
  int Count(Item item) const;
  int Find(Item item) const;
  int UsedSlots() const;
  bool Add(Item item,int count=1);
  bool Consume(Item item,int source=-1);
  bool Remove(int source,Item expected);
  bool Equip(Item item);
  bool Apply(const InventoryCommand& command);
  void Sort();
  void Write(std::ostream& out) const;
  bool Read(std::istream& input,int savedGearCount=gearCount);
  bool MatchesCampaign(bool rewardWeapon,bool wardArmor,int potions,bool helm=false,bool shield=false,
    const std::array<int,int(Item::Count)>& sold={}) const;
  static Inventory Migrate(int potions,bool rewardWeapon,bool equipped,bool wardArmor);
private:
  std::array<ItemStack,capacity> bag_{};
  std::array<Item,gearCount> gear_{};
  // First-run gear is unique. A finish follows its item through swaps and sorting.
  std::array<Finish,int(Item::Count)> finishes_{};
};
}
