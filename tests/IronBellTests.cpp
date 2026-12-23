#include "tests/IronBellFixture.h"
#include "tests/FoundryFixture.h"
#include <iostream>
#include <memory>
#include <stdexcept>
namespace {
using namespace irontest;
void Check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
void Fight(Simulation& s,int tier,int hz) {
  Check(s.EnterGateDrill(tier),"Entry rejected");
  for(int i=0;i<hz*185 && !s.Gate().Finished();++i)s.Update(1.f/hz,Act(s));
  const auto& g=s.Gate();const auto& t=g.bell;
  std::cout<<int(s.Class())<<" tier="<<tier<<" wave="<<t.wave<<" result="<<int(g.phase)
    <<" sec="<<g.time<<" hp="<<s.Health()<<" taken="<<g.taken<<" errors="<<t.errors
    <<" damage="<<g.dealt<<" plates="<<t.plates<<" shields="<<t.shields<<"\n";
  Check(g.phase==Phase::Victory,"Could not clear the trial");
}
void Veteran() {
  Simulation s;
  PrepareVeteran(s);
  const int ore=s.ForgeResources().earned;
  for(int tier=1;tier<=3;++tier) {
    const auto load=s.Save();
    const auto health=s.Health();
    const auto gold=s.Gold(),xp=s.Experience();
    Fight(s,tier,tier==1?30:tier==2?60:120);
    Check(s.Gate().bell.payout==tier*2 && s.Trials().best[tier-1]>0,"Higher tier reward");
    const auto save=s.Save();
    Check(s.LeaveGateDrill() && s.Save()==save && s.Load(save) && s.Save()==save &&
      s.Health()==health && s.Gold()==gold && s.Experience()==xp && s.Items().Worn(GearSlot::Weapon)==Item::FirstLight,
      "Veteran campaign changed");
    auto stripped=save;const auto a=stripped.find("TRIALS ");Check(a!=save.npos,"No record");
    stripped.erase(a,stripped.find('\n',a)-a+1);
    auto old=load;const auto prior=old.find("TRIALS ");
    if(prior!=old.npos)old.erase(prior,old.find('\n',prior)-prior+1);
    Check(stripped==old,"Trial leaked state");
    for(auto line:{"TRIALS 0 0 0 0","TRIALS 100 0 141 1","TRIALS 1 0 0 1","TRIALS 300 0 0 2",
                   "TRIALS 1810 0 0 0","TRIALS 300 200 100 8","TRIALS 400 0 0 1\nTRIALS 400 0 0 1"}) {
      auto bad=save;bad.replace(a,bad.find('\n',a)-a,line);
      Check(!s.Load(bad) && s.Save()==save,"Invalid result accepted");
    }
  }
  Check(s.ForgeResources().earned==ore+12,"Incorrect ore");
}
void Failures() {
  Simulation s;const auto home=s.Save();
  Check(s.EnterGateDrill(1),"Begin");
  Command leave;leave.movement={0,-1};leave.sprint=true;
  for(int i=0;i<300;++i)s.Update(.02f,leave);
  Check(s.Gate().phase==Phase::Boundary && s.Save()==home,"Boundary exit");
  Check(s.EnterGateDrill() && s.Gate().bell.tier==1,"Lost tier on retry");
  for(int i=0;i<2400 && !s.Gate().Finished();++i)s.Update(.02f,{});
  Check(s.Gate().phase==Phase::Defeat && s.Save()==home && s.LeaveGateDrill(),"Loss paid or stranded hero");
  Check(s.EnterGateDrill(1),"Second entry");
  for(int i=0;i<1500 && s.Gate().bell.beat!=Beat::Linked;++i)s.Update(1.f/60,Act(s));
  Check(s.Gate().bell.beat==Beat::Linked,"No resurrection countdown");
  for(int i=0;i<500 && !s.Gate().bell.revivals;++i)s.Update(1.f/60,{});
  Check(s.Gate().bell.revivals==1 && s.Enemies()[0].health>0 && s.Enemies()[1].health>0,"Link failed");
  Check(s.LeaveGateDrill() && s.Save()==home,"Retreat changed campaign");
  Check(s.EnterGateDrill(1),"Heat entry");
  for(int i=0;i<3600 && s.Gate().bell.beat!=Beat::Locked && !s.Gate().Finished();++i)s.Update(1.f/60,Act(s));
  const auto& t=s.Gate().bell;
  Check(t.beat==Beat::Locked && t.shields==3,"No locked crucible");
  const float hp=s.Health();
  const int mistakes=t.errors;
  const auto mark=t.mark;
  for(int i=0;i<130 && t.beat==Beat::Locked && !s.Gate().Finished();++i) {
    Command attack;attack.ability=0;
    s.Update(1.f/60,attack);
    if(t.beat==Beat::Locked)for(const auto& e:s.Enemies())
      Check(e.health==e.MaxHealth(),"Damage through an intact shell");
  }
  Check(t.beat==Beat::Break && !t.shields && B::Distance(t.mark,mark)==0 &&
    t.errors==mistakes+1 && s.Health()<hp,"Standing in the blast must hurt");
  Check(s.LeaveGateDrill() && s.Save()==home,"Explosion leaked into campaign");
}
void SecondChance() {
  Simulation s;
  const auto home=s.Save();
  Check(s.EnterGateDrill(1),"Third wave entry");
  auto advance=[](Simulation& run,Beat goal,bool jump) {
    for(int i=0;i<3600 && !run.Gate().Finished() && run.Gate().bell.beat!=goal;++i) {
      auto c=Act(run);
      if(!jump)c.jump=false;
      run.Update(1.f/60,c);
    }
    Check(run.Gate().bell.beat==goal && !run.Gate().Finished(),"Boss phase unavailable");
  };
  advance(s,Beat::Surge,true);
  auto alternate=std::make_unique<Simulation>(s);
  const int mistakes=s.Gate().bell.errors;
  advance(s,Beat::Refuge,false);
  Check(s.Gate().bell.plates==3 && s.Gate().bell.errors==mistakes+1,"Missed ring must hit exactly once");
  advance(s,Beat::Exposed,true);
  Check(s.Gate().bell.plates==1 && s.Barrier()>0 && s.Enemies()[0].stunned>0,"Seal must work before a jump");
  advance(s,Beat::Refuge,true);
  Check(!s.Gate().bell.plates && s.Gate().bell.errors==mistakes+1,"Jump on second cycle failed");
  for(int i=0;i<3600 && !s.Gate().Finished();++i)s.Update(1.f/60,Act(s));
  Check(s.Gate().phase==Phase::Victory && !s.Trials().clean && s.Trials().Ore()==2,"Incorrect recovery award");
  Check(alternate->Save()==home && alternate->LeaveGateDrill() && alternate->Save()==home,
    "Victory mutated a shared campaign checkpoint");
}
void Journey(ClassId id,int hz) {
  Simulation s;Check(s.CreateCharacter(id,"Calder"),"New hero");
  const auto original=s.Save();
  Check(!s.EnterGateDrill(-1) && !s.EnterGateDrill(2) && !s.EnterGateDrill(4) && original==s.Save(),"Locked trial");
  Fight(s,1,hz);
  Check(s.Gate().bell.payout==2 && s.Trials().Ore()==2,"First ore");
  const auto won=s.Save();
  Simulation copy;Check(copy.Load(won) && copy.Save()==won && !copy.Gate().Active(),"Bad return snapshot");
  Check(s.LeaveGateDrill() && s.Save()==won && s.Health()==s.MaxHealth(),"Failed return");
  Fight(s,1,hz);
  Check(!s.Gate().bell.payout && s.LeaveGateDrill() && s.ForgeResources().earned==2,"Duplicate ore");
  Command forge;
  forge.inventory={InventoryAction::Forge,s.Items().Find(Item::Starter),-1,Item::Starter,0,{},Temper::Edge};
  s.Update(.01f,forge);
  const auto upgraded=s.Save();
  Check(s.Items().TotalInvested()==2 && copy.Load(upgraded) && copy.Items().TotalInvested()==2,"Unusable trial ore");
  auto invalid=upgraded;
  const auto start=invalid.find("TRIALS ");
  Check(start!=invalid.npos,"Trial record missing after forging");
  invalid.erase(start,invalid.find('\n',start)-start+1);
  Check(!copy.Load(invalid) && copy.Save()==upgraded,"Forged gear without supporting ore");
}
}
int main()try {
  for(auto id:{rpg::ClassId::Warrior,rpg::ClassId::Mage,rpg::ClassId::Scout,rpg::ClassId::Priest})Journey(id,60);
  Veteran();Failures();SecondChance();
  std::cout<<"PASS Iron Bell\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
