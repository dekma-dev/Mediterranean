#include "tests/FoundryFixture.h"
#include "tests/IronBellFixture.h"
#include <iostream>
#include <stdexcept>

namespace {
using namespace irontest;
void Check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
void Choose(Simulation& s,Rune next) {
  Command c;c.inscription={s.Engraving().kind,next};s.Update(.01f,c);
}
void Rules() {
  RuneState r;
  auto hit=[&](int ab,EntityId target=1,float x=0,bool dummy=false) {
    return r.Hit(ab,target,{x,0},{-1,1},dummy,15);
  };
  r.kind=Rune::Ember;
  hit(1);r.Advance(5);hit(1);
  Check(r.left==1 && r.charges==1,"Spam refreshed Emberbrand");
  r.Advance(1);
  Check(!r.charges && !hit(1) && !hit(3) && hit(1)==15 && !r.charges,"Emberbrand rotation");
  r.kind=Rune::Storm;r.Reset();
  Check(!hit(0) && !hit(0,1,2.49f) && hit(0,1,2.5f)==15,"Stormstep distance");
  Check(!hit(0) && hit(0,2)==15 && r.bursts==2,"Stormstep target swap");
  hit(0,9,1,true);
  Check(!hit(0,1) && r.bursts==2,"Used a practice charge in combat");
  r.kind=Rune::Bastion;r.Reset();
  hit(0);hit(0);
  Check(r.ward==15 && r.Catch(4,{})==4 && r.Catch(18,{})==11 && r.blocked==15,"Ward absorption");
  Check(hit(2)==30 && !hit(0) && r.retort==0 && r.bursts==1,"Riposte spent twice");
  hit(0);r.Catch(5,{});r.Advance(6);
  Check(!r.retort && !r.ward && !hit(1),"Expired ward");
  hit(0,1,0,true);hit(0,1,0,true);
  Check(!r.ward && !r.Catch(12,{}),"Dummy supplied a shield");
}
void Simulate(Simulation& s,int tier,int hz) {
  Check(s.EnterGateDrill(tier),"Trial entry");
  bool attackedShell=false;
  for(int i=0;i<hz*185 && !s.Gate().Finished();++i) {
    auto c=Act(s);
    if(i==hz*3)c.inscription={s.Engraving().kind,Rune::None};
    const auto& t=s.Gate().bell;
    if(t.wave==2 && t.beat==Beat::Track && !attackedShell && !s.Attacking() && !s.Cooldown(0)) {
      c.ability=0;attackedShell=true;
    }
    s.Update(1.f/hz,c);
    if(t.wave==2 && t.shields==3)
      Check(!s.Engraving().charges && !s.Engraving().ward,"Shielded enemy granted charges");
  }
  const auto& rune=s.Engraving();
  std::cout<<"class "<<int(s.Class())<<" tier "<<tier<<" rune "<<int(rune.kind)<<" guard "<<s.Items().GuardCount()
    <<" result "<<int(s.Gate().phase)<<" sec "<<s.Gate().time<<" hp "<<s.Health()
    <<" taken "<<s.Gate().taken<<" bursts "<<rune.bursts<<" bonus "<<rune.dealt
    <<" blocked "<<rune.blocked<<" errors "<<s.Gate().bell.errors<<"\n";
}
void Field(const std::string& profile,int hz) {
  // Reposition a real, already engraved mage near the first road raider.
  auto save=profile;
  const auto at=save.find('\n',save.find("PROFILE "))+1;
  const auto stop=save.find(' ',save.find(' ',at)+1);
  save.replace(at,stop-at,"-4 3.5");
  Simulation s;Check(s.Load(save),"Field setup");
  const auto& rune=s.Engraving();
  int contacts=0,discharges=0;
  for(int i=0;i<hz*6 && discharges==0;++i) {
    Command c;
    if(i==0)c.selectActor=100;
    if(rune.charges && rune.Distance(s.Player())<2.63f) {
      c.movement={0,-1};c.sprint=true;
      c.inscription={Rune::Storm,Rune::Ember};
    } else if(!s.Attacking())c.ability=0;
    s.Update(1.f/hz,c);
    for(size_t j=0;j<s.VisualEventCount();++j) {
      const auto& event=s.VisualEvents()[j];
      if(event.kind==CombatVisualKind::Hit) {
        ++contacts;
        Check(event.primary && event.actor==100,"Lost the roadside target");
        discharges+=event.discharge==Rune::Storm;
      }
    }
  }
  std::cout<<"Roadside mage "<<hz<<" Hz, hits "<<contacts<<", lightning "<<discharges<<", bonus "<<rune.dealt<<"\n";
  Check(rune.kind==Rune::Storm && contacts==2 && discharges==1 && rune.bursts==1 && rune.dealt>0,
        "Movement did not discharge Stormstep on the same enemy");
  Check(s.Load(s.Save()) && rune.kind==Rune::Storm && !rune.bursts && !rune.retort && !rune.glow,
        "Reload carried temporary effects into the world");
}
void Unlock(ClassId id,Rune key) {
  Simulation s;
  Check(s.CreateCharacter(id,"Rook"),"Hero");
  const auto home=s.Save();
  Choose(s,key);
  Check(s.Engraving().kind==Rune::None,"Unearned inscription");
  for(const auto line:{"RUNE 1\n","RUNE 0\n","RUNE 4\n","RUNE -1\n","RUNE 1\nRUNE 3\n"}) {
    auto invalid=home;invalid.insert(invalid.find("BUILD "),line);
    Check(!s.Load(invalid) && s.Save()==home,"Invalid rune save");
  }
  Simulate(s,1,60);
  Check(s.Gate().phase==Phase::Victory && s.LeaveGateDrill(),"Copper baseline");
  const auto earned=s.Save();
  Choose(s,key);
  const auto engraved=s.Save();
  Check(engraved!=earned && s.Load(engraved) && s.Engraving().kind==key && s.RuneRank()==1,"Lost engraving");
  if(id==ClassId::Mage)for(int rate:{30,60,144})Field(engraved,rate);
  Command stale;stale.inscription={Rune::None,Rune::Storm};s.Update(.01f,stale);
  Choose(s,Rune(44));
  Check(s.Engraving().kind==key,"Stale or invalid swap");
  Simulate(s,1,60);
  Check(s.Engraving().kind==key && s.Engraving().bursts>0,"No proc or changed in combat");
  if(key==Rune::Bastion)Check(s.Engraving().blocked>0,"No absorption");
  Check(s.Gate().phase==Phase::Victory && !s.Gate().bell.payout,"Copper replay");
  Check(s.EnterGateDrill() && !s.Engraving().bursts && !s.Engraving().left && s.LeaveGateDrill(),"Transient leak");
  Choose(s,Rune::None);
  Check(s.Save().find("RUNE ")==std::string::npos && s.ForgeResources().earned==2,"Remove");
}
void TemperComparison() {
  Simulation s;PrepareVeteran(s);
  for(int i=1;i<=2;++i) {
    Simulate(s,i,60);
    Check(s.Gate().phase==Phase::Victory && s.LeaveGateDrill() && s.RuneRank()==i,"Tier unlock");
  }
  auto veteran=s.Save();
  for(auto style:{Temper::Guard,Temper::Force}) {
    for(auto key:{Rune::None,Rune::Ember,Rune::Storm,Rune::Bastion}) {
      Check(s.Load(veteran),"Veteran restore");
      if(style==Temper::Force) {
        for(auto item:{Item::Cloak,Item::Boots,Item::Belt,Item::Gloves}) {
          const auto before=s.Items().Tempering(item);
          if(before.temper!=Temper::Guard)continue;
          Command c;c.inventory={InventoryAction::Forge,-1,-1,item,0,before,style,s.Items().Rated(item).quality};s.Update(.01f,c);
        }
        Check(!s.Items().GuardCount(),"Free change of temper");
      }
      Choose(s,key);
      Check(s.Engraving().kind==key,"Veteran inscription");
      Simulate(s,3,60);
      Check(s.Gate().phase==Phase::Victory,"Iron comparison failed");
      Check(s.RuneRank()==3 && s.LeaveGateDrill() && s.Load(s.Save()) &&
        s.RuneRank()==3 && s.Engraving().kind==key,"Iron record");
    }
  }
}
}
int main()try {
  Rules();
  Unlock(ClassId::Warrior,Rune::Ember);
  Unlock(ClassId::Mage,Rune::Storm);
  Unlock(ClassId::Scout,Rune::Storm);
  Unlock(ClassId::Priest,Rune::Bastion);
  TemperComparison();
  std::cout<<"PASS Runes\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
