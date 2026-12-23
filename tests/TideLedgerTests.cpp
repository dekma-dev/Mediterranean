#include "tests/TideLedgerFixture.h"
#include "game/ProfileStorage.h"
#include <iostream>

namespace {
using namespace ledgertest;
void Check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void Roundtrip(Simulation& s) {
  const auto before=s.Save();
  if(!s.Load(before) || s.Save()!=before) {
    std::cerr<<before.substr(before.find("REEF "),230)<<std::endl;
    throw std::runtime_error("Ledger save drift");
  }
}
void Reject(Simulation& s,const char* line) {
  const auto data=s.Save();auto bad=data;
  const auto at=bad.find("TIDES ");Check(at!=data.npos,"TIDES missing");
  bad.replace(at,bad.find('\n',at)-at,line);
  Check(!s.Load(bad) && s.Save()==data,"Partial or invalid ledger mutation");
}
std::string Profile(std::string data,ClassId id) {
  auto pos=data.find("PROFILE ")+8;
  const auto name=id==ClassId::Warrior?"Brann":id==ClassId::Mage?"Iria":id==ClassId::Scout?"Linn":"Marek";
  data.replace(pos,data.find('"',data.find('"',pos)+1)-pos+1,std::to_string(int(id))+" \""+name+"\"");
  return data;
}
void Run(const std::string& seed,ClassId id,int hz,bool decoy,bool fleet,bool wrong) {
  Simulation s;
  Check(s.Load(Profile(seed,id)) && s.Watch().inquest.Offer(),"Legacy ledger offer");
  const int gold=s.Gold(),xp=s.Experience(),meds=s.FieldDoses();
  int last=-1;unsigned seen=0;
  for(int i=0;i<110*hz && !s.Watch().inquest.Paid() && s.Health()>0;++i) {
    const auto t=s.Watch().inquest;
    Check(t.hold==decoy && s.Gold()==gold && s.Experience()==xp,"Early ledger reward or wrong branch");
    if(t.Fighting()) {
      Check(!s.CanTakeCoach(),"Travel during hearing");
      seen|=1u<<int(t.beat);
    }
    const int state=int(t.stage)*100+int(t.beat)*10+t.clues+t.broken;
    if(state!=last) {Roundtrip(s);last=state;}
    s.Update(1.f/hz,Act(s,fleet,wrong));
  }
  const auto t=s.Watch().inquest;
  std::cout<<"Ledger "<<hz<<" Hz class "<<int(id)<<" stage "<<int(t.stage)<<" beat "<<int(t.beat)
    <<" player "<<s.Player().x<<","<<s.Player().z<<" HP "<<s.Health()<<" "<<s.Message()<<std::endl;
  Check(t.Paid() && seen==63 && !s.Watch().tracking && t.Fine()==(wrong?15:0),"Incomplete hearing");
  Check(s.Experience()==xp+Debt::xp && s.Gold()==gold+t.Reward() && s.FieldDoses()==meds+(fleet?3:0),"Incorrect payout");
  Roundtrip(s);s.Update(.01f,Use());s.Update(.01f,Order(O::TidePassage));
  Check(s.Gold()==gold+t.Reward() && s.Experience()==xp+Debt::xp,"Paid twice");
  Reject(s,"TIDES 6 3 0 1 3 0 0 0 0 0");
  Reject(s,"TIDES 6 3 15 2 0 0 0 0 0 0");
  Reject(s,"TIDES 4 3 0 0 0 1 0 2 -25 116");
  if(fleet && s.Health()<s.MaxHealth()) {
    for(int n=0;n<240 && s.PotionCooldown();++n)s.Update(1.f/60,{});
    if(s.Health()<s.MaxHealth()) {
      Command c;c.usePotion=true;s.Update(.01f,c);
      Check(s.FieldDoses()==meds+2,"Gift medicine not consumed");Roundtrip(s);
    }
  }
  s.Update(.01f,Order(O::Home));Check(s.Watch().atVillage,"Passage back");
  const auto base=s.Items().Stats();
  const auto strike=s.StrikeDamage(),heavy=s.HeavyDamage(),armor=s.DamageReduction();
  for(auto item:{Item::FirstLight,Item::HighTide}) {
    Command c;c.inventory={InventoryAction::Claim,-1,-1,item};
    s.Update(.01f,c);s.Update(.01f,c);
    Check(s.Items().Count(item)==1,"Unclaimed or duplicated legendary");
    c.inventory={InventoryAction::Equip,s.Items().Find(item),int(DescribeItem(item).slot),item};
    s.Update(.01f,c);Roundtrip(s);
  }
  Check(s.Items().SetPieces(GearSet::Tide)==2 && s.StrikeDamage()==strike-base.strike+40 &&
    s.HeavyDamage()==heavy-base.heavy+65 && s.DamageReduction()==armor-base.armor+4,"Legendary bonuses in combat");
  Command drop;drop.inventory={InventoryAction::Unequip,int(GearSlot::Chest),-1,Item::HighTide};
  s.Update(.01f,drop);Roundtrip(s);
  Check(s.StrikeDamage()==strike-base.strike+38 && s.HeavyDamage()==heavy-base.heavy+61,"Unequip retained a set effect");
  Command cycle;cycle.equipWeapon=true;
  s.Update(.01f,cycle);
  Check(s.Items().Worn(GearSlot::Weapon)!=Item::FirstLight,"Quick switch stuck on a legendary");
  for(int n=0;n<6 && s.Items().Worn(GearSlot::Weapon)!=Item::FirstLight;++n)s.Update(.01f,cycle);
  Check(s.Items().Worn(GearSlot::Weapon)==Item::FirstLight,"Quick switch ignores legendary weapons");
}
}
int main(int argc,char** argv)try {
  const bool preview=argc==2 && std::string(argv[1])=="--prepare-preview";
  for(bool decoy:{false,true}) {
    const auto seed=Sealed(decoy);
    if(preview) {
      const auto root=std::filesystem::absolute(argv[0]).parent_path()/"ledger-preview";
      std::filesystem::create_directories(root);
      for(auto id:{ClassId::Warrior,ClassId::Mage,ClassId::Scout,ClassId::Priest}) {
        if((id==ClassId::Mage || id==ClassId::Scout)!=decoy)continue;
        Simulation s;
        Check(s.Load(Profile(seed,id)),"Preview profile");
        s.Update(1.f/60,Order(O::TidePassage));
        Check(s.Watch().inquest.nearby,"Preview landing");
        const auto target=root/(id==ClassId::Warrior?"patrol.save":"hero-"+std::to_string(int(id))+".save");
        if(std::filesystem::exists(target))continue;
        Check(profile::Write(target,s.Save())==profile::WriteResult::Saved,"Write isolated preview");
      }
    } else {
      Run(seed,ClassId::Warrior,120,decoy,false,true);
      Run(seed,ClassId::Mage,144,decoy,true,false);
      Run(seed,ClassId::Scout,30,decoy,true,true);
      Run(seed,ClassId::Priest,60,decoy,false,false);
    }
  }
  return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
