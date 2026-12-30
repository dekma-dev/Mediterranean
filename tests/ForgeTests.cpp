#include "game/Simulation.h"
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {
using namespace rpg;
void Check(bool ok,const char* why) {if(!ok)throw std::runtime_error(why);}
InventoryCommand Request(const Inventory& bag,Item item,Temper temper) {
  return {InventoryAction::Forge,bag.Find(item),-1,item,0,bag.Tempering(item),temper};
}
void Grades() {
  constexpr ForgeBudget rich{100,Quality::Legendary,true};
  Inventory bag;Check(bag.Add(Item::Rustedge),"Initial grey");
  const auto first=Request(bag,Item::Rustedge,Temper::Edge);
  Check(!bag.Forge(first,{0,Quality::Legendary,true}) && !bag.Forge(first,{100,Quality::Legendary,false}),"Budget or safety bypass");
  bag.Sort();
  constexpr int costs[]={1,2,5,9,14};
  int total=0;
  for(int i=0;i<5;++i) {
    const auto c=Request(bag,Item::Rustedge,Temper::Edge);
    const auto plan=bag.Quote(c.expected,c.temper,rich);
    Check(plan.Ready() && plan.cost==costs[i] && int(plan.result.quality)==i+1,"Bad quality preview");
    Check(!bag.Forge(c,{100,Quality(i),true}),"Missing campaign gate");
    Check(bag.Forge(c,rich) && !bag.Forge(c,rich),"Stale double application");
    total+=costs[i];Check(bag.TotalInvested()==total,"Wrong investment");
    const auto error=bag.Stats(c.expected)-plan.projected;
    Check(!error.strike && !error.heavy && !error.armor,"Preview mismatch");
    std::ostringstream out;bag.Write(out);Inventory copy;std::istringstream in(out.str());
    Check(copy.Read(in) && copy.TotalInvested()==total && copy.ValidForge(rich),"Serialized finish drift");
  }
  Check(bag.Equip(Item::Rustedge) && bag.Stats().strike>38 && !bag.Forge(Request(bag,Item::Rustedge,Temper::Edge),rich),"Legendary cap");
  Check(bag.Forge(Request(bag,Item::Rustedge,Temper::None),rich) && !bag.TotalInvested() && bag.Stats().strike==14,"Refund must restore base stats");
  Check(!bag.Forge(first,rich),"Stale source after equip");
  Check(bag.Add(Item::FirstLight) && bag.Forge(Request(bag,Item::FirstLight,Temper::Force),rich),"Native legendary temper");
  Check(bag.Rated(Item::FirstLight).heavy==63 && bag.TotalInvested()==6,"Legendary boost");
  Check(!bag.Forge(Request(bag,Item::Potion,Temper::Edge),rich) && !bag.Forge(Request(bag,Item::None,Temper::Edge),rich),"Invalid item");
  for(auto item:{Item::Boots,Item::Gloves,Item::Cloak})
    Check(bag.Forge(Request(bag,item,Temper::Guard),rich),"Guard");
  Check(!bag.Forge(Request(bag,Item::Belt,Temper::Guard),rich) && bag.Stats().armor==3,"Guard limit");
  const int investment=bag.TotalInvested();
  Check(bag.Forge(Request(bag,Item::Boots,Temper::Force),rich) && bag.GuardCount()==2 &&
    bag.TotalInvested()==investment+5 && bag.Stats().armor==2,"Change path without free rank or stacking");
  Check(!bag.ValidForge({investment,Quality::Legendary,true}),"Overspend");
}
void Loans() {
  constexpr ForgeBudget rich{300,Quality::Legendary,true};
  Inventory bag;
  Check(bag.Add(Item::ReefCloak),"Spare cloak");
  for(auto item:{Item::Gloves,Item::ReefCloak,Item::Starter}) {
    auto c=Request(bag,item,Temper::Guard);
    c.target=Quality::Legendary;
    Check(bag.Forge(c,rich),"Veteran temper");
  }
  std::ostringstream original;
  bag.Write(original);
  const auto selected=bag.TrialPieces();
  Check(selected[0]==Item::Gloves && selected[1]==Item::Starter && selected[2]==Item::Tunic,
        "Prefer worn guard pieces, then fill from armour");
  for(auto path:{Temper::Guard,Temper::Edge,Temper::Force}) {
    const auto loan=bag.TrialOutfit(path);
    Check(loan.ValidForge(rich) && loan.GuardCount()==(path==Temper::Guard?3:0) &&
          loan.Rated(Item::Gloves).quality==Quality::Legendary &&
          loan.Rated(Item::Starter).quality==Quality::Legendary &&
          loan.Rated(Item::Tunic).quality==Quality::Uncommon,"Loan cap or grade drift");
    // Build the same outfit at the ordinary forge and check the preview.
    auto smith=bag;
    Check(smith.Forge(Request(smith,Item::ReefCloak,Temper::None),rich),"Clear spare guard");
    for(auto item:selected)if(smith.Tempering(item).temper!=path)
      Check(smith.Forge(Request(smith,item,path),rich),"Permanent retemper");
    const auto delta=loan.Stats()-smith.Stats();
    Check(!delta.strike && !delta.heavy && !delta.armor,"Loan differs from the forge");
  }
  std::ostringstream after;
  bag.TrialOutfit(Temper::None).Write(after);
  Check(original.str()==after.str(),"Loan rewrote original inventory");
}
void Catalogue() {
  constexpr ForgeBudget rich{100,Quality::Legendary,true};
  int tested=0;
  for(int i=0;i<int(Item::Count);++i) {
    const auto id=Item(i);
    const auto& base=DescribeItem(id);
    if(base.slot==GearSlot::None)continue;
    ++tested;
    for(auto path:{Temper::Edge,Temper::Force,Temper::Guard}) {
      Inventory bag;
      Check(bag.Count(id) || bag.Add(id),"Catalogue setup");
      const auto start=bag.Stats();
      const auto offer=bag.Quote(id,path,rich,Quality::Legendary);
      auto c=Request(bag,id,path);c.target=Quality::Legendary;
      Check(offer.Ready() && bag.Forge(c,rich) && bag.TotalInvested()==offer.cost,"Final grade unavailable");
      if(c.source>=0) {
        const auto drift=bag.Stats()-start;
        Check(!drift.strike && !drift.heavy && !drift.armor,"Stored gear increased player stats");
        bag.Sort();
        Check(bag.Equip(id),"Could not equip tempered item after sorting");
      }
      const auto delta=bag.Stats()-offer.projected;
      Check(!delta.strike && !delta.heavy && !delta.armor && bag.Rated(id).quality==Quality::Legendary &&
        bag.Rated(id).group==base.group,"Equipment and preview disagree");
      Check(bag.Forge(Request(bag,id,Temper::None),rich) && !bag.TotalInvested() &&
        bag.Rated(id).quality==base.quality && bag.Worn(base.slot)==id,"Refund lost the original");
    }
  }
  Check(tested==29,"Update the gear coverage count");
  Inventory bag;
  Check(bag.Add(Item::SignalCoat) && bag.Add(Item::SignalHelm) && bag.Add(Item::SignalWeapon) &&
    bag.Equip(Item::SignalCoat) && bag.Equip(Item::SignalHelm),"Set fixture");
  auto smith=Request(bag,Item::SignalWeapon,Temper::Force);smith.target=Quality::Epic;
  const auto expected=bag.Quote(smith.expected,smith.temper,rich,smith.target);
  Check(bag.Forge(smith,rich) && bag.Equip(smith.expected) && bag.SetPieces(GearSet::Signal)==3 &&
    bag.Stats().heavy==expected.projected.heavy && bag.Stats().heavy==59,"Promotion lost the three-piece bonus");
}
void SelectGrade() {
  Inventory bag;Check(bag.Add(Item::SplitBoots),"Grey boots");
  constexpr ForgeBudget all{31,Quality::Legendary,true};
  auto c=Request(bag,Item::SplitBoots,Temper::Force);
  for(int i:{-1,0,7,255}) {
    c.target=Quality(i);Check(!bag.Forge(c,all),"Invalid tier applied");
  }
  c.target=Quality::Legendary;
  Check(!bag.Forge(c,{30,Quality::Legendary,true}) && !bag.Forge(c,{31,Quality::Epic,true}) &&
    bag.TotalInvested()==0,"Skipped price or story gate");
  Check(bag.Forge(c,all) && bag.TotalInvested()==31 && bag.Tempering(c.expected).steps==5,"Full upgrade");
  c=Request(bag,c.expected,Temper::Edge);
  c.target=Quality::Epic;Check(!bag.Forge(c,all),"Silent downgrade");
  c.target=Quality::Legendary;Check(bag.Forge(c,all) && bag.TotalInvested()==31 && !bag.Forge(c,all),"Free switch");
  Check(!bag.Forge(Request(bag,c.expected,Temper::Edge),all),"Identical temper");
  Check(bag.Forge(Request(bag,c.expected,Temper::None),all) && !bag.TotalInvested(),"Lost refund");
}
void Campaign() {
  const char* old="MEDITERRANEAN 3\n3 -10 140 0 3 90\n5 1 1 0\n4\n0 0 0 0\n100 -4 7 0 0 1 3 0 0\n101 4 9 0 0 1 3 0 0\n102 0 12 0 0 1 3 0 0\n";
  Simulation s;Check(s.Load(old),"Old save");
  Check(s.ForgeResources().earned==8 && s.ForgeResources().safe,"Retroactive ore");
  Command c;c.inventory=Request(s.Items(),Item::Starter,Temper::Force);s.Update(.01f,c);
  Check(s.Items().TotalInvested()==2 && s.Items().Rated(Item::Starter).quality==Quality::Uncommon,"First promotion");
  const int at=s.Items().Find(Item::Starter);
  Check(s.CanTrade() && std::string(s.TradeStatus({TradeAction::Sell,Item::Starter,at}))!="Available","Tempered sale");
  c={};c.trade={TradeAction::Sell,Item::Starter,at};s.Update(.01f,c);
  Check(s.Gold()==90 && s.Items().Count(Item::Starter)==1,"Sale lost bound ore");
  c={};c.inventory={InventoryAction::Equip,at,0,Item::Starter};s.Update(.01f,c);
  c={};c.inventory=Request(s.Items(),Item::Starter,Temper::Edge);s.Update(.01f,c);
  Check(s.Items().TotalInvested()==7 && s.StrikeDamage()==36 && s.HeavyDamage()==58,"Live stats");
  const auto good=s.Save();Simulation restored;
  Check(restored.Load(good) && restored.Save()==good && restored.StrikeDamage()==s.StrikeDamage(),"Campaign round trip");
  for(const auto* line:{"FORGE 0","FORGE 1 0 3 1","FORGE 1 2 1 1","FORGE 1 0 5 1","FORGE 1 0 1 260",
      "FORGE 2 0 1 1 0 1 1","FORGE 1 28 1 1","FORGE 1 0 0 3","FORGE 1 -1 2 1","FORGE 1 0 2 0","FORGE 2 0 2 1 1 1 2"}) {
    auto bad=good;const auto offset=bad.find("FORGE ");
    bad.replace(offset,bad.find('\n',offset)-offset,line);
    Check(!restored.Load(bad) && restored.Save()==good,"Forged record accepted");
  }
  c={};c.inventory=Request(s.Items(),Item::Starter,Temper::None);c.jump=true;s.Update(.01f,c);
  Check(s.Items().TotalInvested()==7,"Airborne refund");
  c.jump=false;restored.Update(.01f,c);
  Check(!restored.Items().TotalInvested() && restored.Save().find("FORGE ")==std::string::npos,"Empty optional record");
}
}
int main()try {Grades();Loans();Catalogue();SelectGrade();Campaign();std::cout<<"PASS forge grades, scarcity, stale commands, legacy saves and combat totals\n";}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
