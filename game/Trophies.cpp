#include "game/Simulation.h"
#include <algorithm>

namespace rpg {
// Use durable facts, not another set of independent quest completion flags.
// Veteran saves can collect past rewards and replaying a kill cannot mint equipment.
TrophyBook Simulation::Trophies() const {
  if(campaign_)return campaign_->Trophies();
  const int raiders=(frontierActive_ || frontierCompleted_ || ReplayActive())?legacyLoot_:
    int(std::count_if(enemies_.begin(),enemies_.end(),[](const Enemy& e){return e.looted;}));
  int beasts=0,leaders=0,hunts=0;
  for(int j=0;j<36;++j)if(beastLoot_&(std::uint64_t(1)<<j)) {++beasts;if(j%6==5)++leaders;}
  for(auto state:hunts_)if(state==2)++hunts;
  TrophyBook book{};
  const auto add=[&](Item id,const char* goal,int done,int need=1) {
    book[int(id)-originalItems]={goal,std::min(done,need),need};
  };
  add(Item::Rustedge,"Search a fallen raider",raiders);
  add(Item::SplitBoots,"Search a wild beast",beasts);
  add(Item::MessengerBelt,"Search three raiders",raiders,3);
  add(Item::HideGloves,"Search three different beasts",beasts,3);
  add(Item::TrackerLegs,"Search six different beasts",beasts,6);
  add(Item::TrackerMantle,"Search a pack leader",leaders);
  add(Item::TrackerCloak,"Finish a hunting contract",hunts);
  add(Item::SignalWeapon,"Finish two frontier chapters",frontierCompleted_,2);
  add(Item::SignalHelm,"Search three different pack leaders",leaders,3);
  add(Item::SignalCoat,"Defend the village",watch_.defence.Secured());
  add(Item::SignalBoots,"Finish four hunting contracts",hunts,4);
  add(Item::ReefWeapon,"Finish the Black Sail raid",watch_.raid.Paid());
  add(Item::ReefGloves,"Search all six pack leaders",leaders,6);
  add(Item::ReefCloak,"Finish eight frontier chapters",frontierCompleted_,8);
  add(Item::ReefShield,"Settle the drowned quay",watch_.quay.Paid());
  add(Item::FirstLight,"Defeat Korda and collect the bounty",watch_.cutters.Paid());
  add(Item::HighTide,"Settle the Tide Ledger",watch_.inquest.Paid());
  return book;
}
bool Simulation::ValidTrophies()const {
  const auto book=Trophies();
  for(int i=0;i<trophyCount;++i) {
    const auto item=TrophyItem(i);
    if(inventory_.Count(item)+BuybackCount(item)>int(book[i].Earned()))return false;
  }
  return true;
}
void Simulation::ClaimTrophy(Item item) {
  if(!IsTrophy(item) || !Trophies()[int(item)-originalItems].Earned() ||
     inventory_.Count(item) || BuybackCount(item) || gate_.Active() || ReplayActive() || sparring_) {
    message_="This trophy is unavailable.";return;
  }
  if(!inventory_.Add(item)) {message_="Make room in your bag";return;}
  message_="Trophy stored in your bag.";
}
void Simulation::AwardDrops(const TrophyBook& previous,LootSummary& result) {
  const auto book=Trophies();
  for(int i=0;i<trophyCount;++i) {
    if(previous[i].Earned() || !book[i].Earned())continue;
    const auto item=TrophyItem(i);
    if(!inventory_.Add(item)) {++result.pending;continue;}
    if(result.best==Item::None || DescribeItem(item).quality>DescribeItem(result.best).quality)result.best=item;
    ++result.equipment;
  }
}
}
