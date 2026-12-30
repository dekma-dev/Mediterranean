#include "game/Simulation.h"
#include <algorithm>

namespace rpg {
namespace {
constexpr int cost[]={0,1,2,5,9,14};
constexpr int crownCost=6;
constexpr int last=int(Quality::Legendary);
static_assert(sizeof(cost)/sizeof(*cost)==int(Quality::Count));
int MaxSteps(Quality base) {return std::max(1,last-int(base));}
bool Style(Temper t) {return t>Temper::None && t<Temper::Count;}
}
const char* TemperName(Temper temper) {
  switch(temper) {
    case Temper::Edge:return "Precision";
    case Temper::Force:return "Momentum";
    case Temper::Guard:return "Fortitude";
    default:return "Original";
  }
}
const char* ForgeGate(Quality target) {
  switch(target) {
    case Quality::Rare:return "Finish the patrol or search a pack leader.";
    case Quality::Epic:return "Win Black Sail, finish eight chapters or search three leaders.";
    case Quality::Legendary:return "Defeat Korda or search all six pack leaders.";
    default:return "Quality locked";
  }
}

ForgeBudget Simulation::ForgeResources() const {
  // All ore is backed by permanent search and completion records. A replay,
  // respawn or save/load can never grant the same deposit a second time.
  const auto book=Trophies();
  auto progress=[&](Item key){return book[int(key)-originalItems].progress;};
  const int leaders=progress(Item::ReefGloves);
  int ore=trials_.Ore()+progress(Item::MessengerBelt)+2*leaders;
  for(auto bits=beastLoot_;bits;bits&=bits-1)++ore;
  for(auto state:hunts_)if(state==2)ore+=2;
  ore+=frontierCompleted_+(quest_==Quest::Complete?2:0)+(HasWardArmor()?3:0);
  if(watch_.raid.Paid())ore+=5;
  if(watch_.quay.Paid())ore+=5;
  if(watch_.cutters.Paid())ore+=10;
  if(watch_.inquest.Paid())ore+=10;
  Quality limit=Quality::Uncommon;
  if(quest_==Quest::Complete || leaders)limit=Quality::Rare;
  if(watch_.raid.Paid() || frontierCompleted_>=8 || leaders>=3)limit=Quality::Epic;
  if(watch_.cutters.Paid() || leaders==6)limit=Quality::Legendary;
  const bool safe=!gate_.Active() && !ReplayActive() && !care_.Threatened() && !care_.wait &&
    !watch_.inquest.Fighting() && !watch_.cutters.Busy() && !watch_.light.Busy() &&
    !*BuildChangeStatus() && questDialogue_==QuestId::None &&
    std::none_of(watchActors_.begin(),watchActors_.begin()+WatchCount(),[](const Enemy& e) {
      return e.health>0 && (e.windup>0 || e.state==EnemyState::Pursuing);
    });
  return {ore,limit,safe};
}

ItemInfo Inventory::Rated(ItemInfo info) const {
  const auto finish=Tempering(info.id);
  if(!finish.steps)return info;
  const int rank=std::min(last,int(DescribeItem(info.id).quality)+finish.steps);
  info.quality=Quality(rank);
  // Bring a reforged weapon close to a native drop of the same grade.
  // The specialisation then trades one attack for another. Sets never change.
  if(info.slot==GearSlot::Weapon) {
    constexpr int basic[]={14,19,25,29,32,36},heavy[]={22,33,41,47,53,58};
    info.strike=std::max(info.strike,float(basic[rank]));
    info.heavy=std::max(info.heavy,float(heavy[rank]));
  }
  const int n=finish.steps;
  switch(finish.temper) {
    case Temper::Edge:info.strike+=1+(n-1)/2;info.heavy+=n/2;break;
    case Temper::Force:info.heavy+=n+1;break;
    case Temper::Guard:info.armor+=1;info.heavy+=n-1;break;
    default:break;
  }
  return info;
}
int Inventory::Invested(Item item) const {
  const int steps=Tempering(item).steps;
  if(!steps)return 0;
  const int base=int(DescribeItem(item).quality);
  if(base==last)return crownCost;
  int total=0;
  for(int i=1;i<=steps;++i)total+=cost[base+i];
  return total;
}
int Inventory::TotalInvested() const {
  int total=0;
  for(int i=0;i<int(Item::Count);++i)if(finishes_[i].steps)total+=Invested(Item(i));
  return total;
}
int Inventory::GuardCount() const {
  return int(std::count_if(finishes_.begin(),finishes_.end(),[](Finish f){return f.temper==Temper::Guard;}));
}
std::array<Item,3> Inventory::TrialPieces() const {
  // Retemper the very same items on both runs. Prefer existing Fortitude
  // pieces, then armour, so the weapon grade normally stays unchanged.
  std::array<Item,3> pieces{Item::None,Item::None,Item::None};
  int count=0;
  for(bool guard:{true,false})for(int i=1;i<=gearCount;++i) {
    const auto item=gear_[i%gearCount];
    if(item==Item::None || (Tempering(item).temper==Temper::Guard)!=guard)continue;
    pieces[count++]=item;
    if(count==3)return pieces;
  }
  return pieces;
}
Inventory Inventory::TrialOutfit(Temper path) const {
  auto loan=*this;
  if(!Style(path))return loan;
  // A stowed Guard finish must not count against a loan. Equipment changes
  // are locked during the comparison and this copy is never serialized.
  for(auto stack:bag_)if(Tempering(stack.item).temper==Temper::Guard)
    loan.finishes_[int(stack.item)]={};
  for(auto item:TrialPieces())if(item!=Item::None) {
    auto& f=loan.finishes_[int(item)];
    if(!f.steps)f.steps=1;
    f.temper=path;
  }
  return loan;
}
bool Inventory::ValidForge(ForgeBudget budget) const {
  for(int i=0;i<int(Item::Count);++i) {
    const auto f=finishes_[i];
    if(!f.steps)continue;
    const auto& base=DescribeItem(Item(i));
    if(!Style(f.temper) || base.slot==GearSlot::None || f.steps>MaxSteps(base.quality) ||
       Count(Item(i))!=1 || Rated(Item(i)).quality>budget.limit)return false;
  }
  return GuardCount()<=3 && TotalInvested()<=budget.earned;
}
ForgeOffer Inventory::Quote(Item item,Temper path,ForgeBudget budget,Quality target) const {
  ForgeOffer offer;
  const auto& base=DescribeItem(item);
  const auto old=Tempering(item);
  offer.result=Rated(item);offer.projected=Stats(item);
  if(base.slot==GearSlot::None || Count(item)!=1 || (path!=Temper::None && !Style(path))) {
    offer.blocked="Select owned equipment.";return offer;
  }
  if(path==Temper::None) {
    if(!old.steps) {offer.blocked="No ore invested.";return offer;}
  } else {
    // A direct jump pays every intervening step. Only a full refund can reduce a grade.
    const int now=int(offer.result.quality);
    const int rank=target==Quality::Count?std::min(last,now+1):int(target);
    if(rank<now || rank>last || (rank==now && !old.steps && now<last)) {
      offer.blocked="Select a higher grade.";return offer;
    }
    const int steps=base.quality==Quality::Legendary?1:rank-int(base.quality);
    offer.next={std::uint8_t(steps),path};
    if(steps==old.steps && old.temper==path) {
      offer.blocked=now==last?"At maximum quality":"Pick another temper or a higher grade.";return offer;
    }
  }
  auto preview=*this;
  preview.finishes_[int(item)]=offer.next;
  offer.result=preview.Rated(item);
  offer.projected=preview.Stats(item);
  offer.cost=preview.Invested(item)-Invested(item);
  if(!budget.safe)offer.blocked="Leave combat and finish your action first.";
  else if(path!=Temper::None && offer.result.quality>budget.limit)offer.blocked=ForgeGate(offer.result.quality);
  else if(preview.GuardCount()>3)offer.blocked="Only three pieces can carry Fortitude.";
  else if(offer.cost>budget.earned-TotalInvested())offer.blocked="More ore needed. Search new foes or complete contracts.";
  return offer;
}
bool Inventory::Forge(const InventoryCommand& command,ForgeBudget budget) {
  const auto item=command.expected;
  if(command.action!=InventoryAction::Forge || !ValidItem(item))return false;
  const auto old=Tempering(item);
  if(old.steps!=command.previous.steps || old.temper!=command.previous.temper ||
     Find(item)!=command.source)return false;
  const auto offer=Quote(item,command.temper,budget,command.target);
  if(!offer.Ready())return false;
  finishes_[int(item)]=offer.next;
  return true;
}
}
