#include "tests/ChoirFixture.h"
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
void Choir(Simulation& s,int hz,bool withRune) {
  const auto base=s.Save();
  const auto ore=s.ForgeResources().earned;
  const int expected=(s.Trials().best[3]?0:6)+(withRune && !s.Trials().duet?3:0);
  Check(s.EnterGateDrill(BellRecords::choir),"Choir entry");
  const auto& t=s.Gate().bell;
  bool checked=false;
  int broken=0;
  for(int tick=0;tick<hz*151 && !s.Gate().Finished();++tick) {
    const auto before=t.plates;
    const bool hadDuet=t.duet;
    s.Update(1.f/hz,ChoirAct(s,withRune));
    if(!hadDuet && t.duet && t.wave==1) {
      Check(t.touched==3 && s.Engraving().contacts>=2,"Unconfirmed duet");
      for(const auto& a:s.Enemies())if(a.health>0)
        Check(a.stunned>2.f && a.exposed>3.f && !a.windup,"Duet failed to silence the pair");
    }
    if(before && t.plates!=before) {
      ++broken;
      Check(s.Barrier()>0,"Clean prism did not provide protection");
    }
    if(t.plates)Check(s.Enemies()[0].health==s.Enemies()[0].MaxHealth() &&
      B::Distance(s.Enemies()[0].position,B::centre)<.001f,"Kair moved or lost health before the third prism");
    if(t.beat==Beat::Chant && !checked) {
      checked=true;
      Check(t.InBeam(s.Player()) && t.Aligned(),"Lock missed the indicated crystal");
      auto idle=std::make_unique<Simulation>(s);
      float hp=idle->Health();
      const auto& b=idle->Gate().bell;
      Command attack;attack.ability=0;
      for(int i=0;i<2*hz;++i)idle->Update(1.f/hz,attack);
      Check(b.beat==Beat::Aftershock && b.broken && b.errors==1 && idle->Health()<hp &&
        b.axis.x==t.axis.x && b.axis.z==t.axis.z && idle->Save()==base,"Staying in the beam");
      Check(idle->EnterGateDrill() && idle->Gate().bell.Choir() && !idle->Gate().bell.duet &&
        idle->LeaveGateDrill() && idle->Save()==base,"Abandoned duet paid");
    }
  }
  std::cout<<"choir "<<int(s.Class())<<" at "<<hz<<" phase "<<int(s.Gate().phase)<<" wave "<<t.wave
    <<" hp "<<s.Health()<<" duet "<<t.duet<<" shots "<<t.cycle<<" errors "<<t.errors<<" time "<<s.Gate().time
    <<" prisms "<<broken<<" uses "<<s.Engraving().uses<<" earned "<<t.payout
    <<" boss hp "<<s.Enemies().front().health<<" taken "<<s.Gate().taken<<"\n";
  Check(checked && broken==3 && s.Gate().phase==Phase::Victory,"Choir victory");
  Check(t.duet==withRune && t.payout==expected,"Wrong choir credit");
  const auto saved=s.Save();
  Check(s.LeaveGateDrill() && s.Save()==saved && s.Load(saved) && s.Save()==saved &&
        s.ForgeResources().earned==ore+expected,"Lost choir record or ore");
  const auto at=saved.find("CHOIR ");
  Check(at!=saved.npos,"Missing optional section");
  for(auto line:{"CHOIR 500 4","CHOIR 179 0","CHOIR 1501 1","CHOIR 490 0\nCHOIR 450 2"}) {
    auto bad=saved;bad.replace(at,bad.find('\n',at)-at,line);
    Check(!s.Load(bad) && s.Save()==saved,"Invalid choir section changed the campaign");
  }
}
void Bearings() {
  B b;b.tier=BellRecords::choir;b.plates=7;
  for(int j=0;j<3;++j) {
    b.axis=B::chords[j];b.echo=false;
    Check(b.Aligned()==(1<<j) && b.InBeam(b.BeamAt(3.f,1.17f)) &&
         !b.InBeam(b.BeamAt(3.f,1.19f)) && !b.InBeam(b.BeamAt(-5.f)) &&
         !b.InBeam(b.BeamAt(9.7f)),"Projected ray disagrees with hit");
    b.echo=true;b.plates=0;
    Check(b.InBeam(b.BeamAt(-5.f)) && !b.Aligned(),"Echo did not span both sides");
    b.plates=7;
  }
}
void EmptyLane(const std::string& save) {
  Simulation s;Check(s.Load(save) && s.EnterGateDrill(BellRecords::choir),"Miss setup");
  const auto& t=s.Gate().bell;
  for(int k=0;k<60*50 && t.beat!=Beat::Aim;++k)s.Update(1.f/60,ChoirAct(s,false));
  Check(t.beat==Beat::Aim,"No aiming phase");
  for(int k=0;k<60*7 && t.beat!=Beat::Aftershock;++k) {
    Command c;
    const auto goal=t.beat==Beat::Aim?Vec2{B::centre.x+4.f,B::centre.z}:t.BeamAt(3.f,3.f);
    if(B::Distance(s.Player(),goal)>.25f) {
      c.movement={goal.x-s.Player().x,goal.z-s.Player().z};c.sprint=true;
    }
    s.Update(1.f/60,c);
  }
  Check(t.plates==7 && t.errors==1 && !t.broken && s.Save()==save,"Empty lane counted as a break");
  for(int k=0;k<600 && t.plates==7;++k)s.Update(1.f/60,ChoirAct(s,false));
  Check(t.plates==6 && t.errors==1 && t.broken==1,"Could not retarget after a miss");
}
void LateInvocation(const std::string& save) {
  // Fork at the first two-target preview and compare the same banked
  // charge against one surviving cantor. No timer or actor edits.
  Simulation s;Check(s.Load(save) && s.EnterGateDrill(BellRecords::choir),"Duet fork");
  const auto& t=s.Gate().bell;
  for(int j=0;j<900 && s.InvocationAim().targets!=2;++j)s.Update(1.f/60,ChoirAct(s));
  Check(s.InvocationAim().targets==2 && !s.Engraving().uses,"Missed first opportunity");
  auto early=std::make_unique<Simulation>(s);
  Command cast;cast.invoke=true;
  early->Update(1.f/60,cast);
  for(int j=0;j<60;++j)early->Update(1.f/60,{});
  Check(early->Gate().bell.duet && early->Engraving().uses==1,"Shared lightning missed");
  for(int j=0;j<600 && s.Enemies()[0].health>0 && s.Enemies()[1].health>0;++j)
    s.Update(1.f/60,ChoirAct(s,false));
  Check(s.InvocationAim().targets==1 && !s.Engraving().uses,"No single-target follow-up");
  s.Update(1.f/60,cast);
  for(int j=0;j<60;++j)s.Update(1.f/60,{});
  Check(!t.duet && s.Engraving().contacts==3 && s.Engraving().uses==1 &&
        early->Save()==save && s.Save()==save,"Repeat hits paid for two voices");
  Check(early->Gate().bell.outcome==B::InvocationResult::Both &&
        t.outcome==B::InvocationResult::Single,"Result report counted pulses instead of singers");
}
void Rehearsals(ClassId id,int hz) {
  using Lesson=B::Lesson;
  Simulation s;
  Check(s.CreateCharacter(id,"Mira"),"Rehearsal hero");
  const auto save=s.Save();
  const auto ore=s.ForgeResources().earned;
  Check(!s.EnterGateDrill(BellRecords::choir) && !s.EnterGateDrill(1,Lesson::Duet) &&
        !s.EnterGateDrill(BellRecords::choir,Lesson(4)),"Rehearsal bypassed gate validation");
  for(const auto lesson:{Lesson::Duet,Lesson::Prisms,Lesson::Echo}) {
    Check(s.EnterGateDrill(BellRecords::choir,lesson),"Practice locked behind Copper");
    const auto& t=s.Gate().bell;
    Check(t.Rehearsing() && t.lesson==lesson && s.Save()==save,"Entry changed campaign");
    if(lesson==Lesson::Duet)Check(s.Engraving().kind==Rune::Storm,"No training rune");
    else Check(t.Protected(B::regent),"Practice boss vulnerable");
    Vec2 waypoint{};
    bool moving=false;
    int moves=0;
    unsigned warnedInside=0;
    for(int i=0;i<55*hz && !s.Gate().Finished();++i) {
      Command command;
      if(lesson==Lesson::Duet)command=ChoirAct(s);
      else if(s.Gate().phase==Phase::Battle) {
        Vec2 next{};
        if(t.Guide(s.Player(),next)) {
          Check(B::Distance(next,B::centre)<B::boundary,"Guided out of arena");
          if(t.beat==Beat::Echo || t.beat==Beat::Chant)Check(!t.InBeam(next),"Suggested dodge inside actual beam");
          if(t.beat==Beat::Echo && t.InBeam(s.Player()))warnedInside|=1u<<t.cycle;
          if(!moving && B::Distance(s.Player(),next)>.24f)++moves;
          waypoint=next;moving=true;
        }
        if(moving && B::Distance(s.Player(),waypoint)>.24f) {
          command.movement={waypoint.x-s.Player().x,waypoint.z-s.Player().z};
          command.sprint=true;
        } else moving=false;
      }
      s.Update(1.f/hz,command);
    }
    std::cout<<"lesson "<<int(lesson)<<" class "<<int(id)<<" rate "<<hz<<" phase "<<int(s.Gate().phase)
             <<" errors "<<t.errors<<" moves "<<moves<<" time "<<s.Gate().time<<std::endl;
    Check(s.Gate().phase==Phase::Victory && !t.payout && !t.personalBest,"Rehearsal completion");
    Check(lesson==Lesson::Duet?t.duet && t.outcome==B::InvocationResult::Both:
       moves>0 && (lesson==Lesson::Echo?t.dodged==3 && t.echoHistory==7 && warnedInside==7:t.cleanBreaks==3),"Incomplete rehearsal");
    Check(!s.Trials().best[3] && !s.Trials().duet && !s.Trials().clean &&
          s.ForgeResources().earned==ore && s.Save()==save,"Practice generated records");
    Check(s.EnterGateDrill() && t.lesson==lesson && !t.cycle && !t.cleanBreaks && !t.dodged && !t.duet &&
          t.outcome==B::InvocationResult::Unused,"Practice retry leaked state");
    Check(s.LeaveGateDrill() && s.Save()==save && s.Engraving().kind==Rune::None &&
          !s.EnterGateDrill(BellRecords::choir),"Practice altered unlock or engraving");
  }
  Check(s.EnterGateDrill(BellRecords::choir,Lesson::Echo),"Idle echo entry");
  for(int i=0;i<hz*154 && !s.Gate().Finished();++i)s.Update(1.f/hz,{});
  Check(s.Gate().phase==Phase::Timeout && s.Gate().bell.cycle==1 && s.Gate().bell.errors==1 &&
        s.LeaveGateDrill() && s.Save()==save,
        "Idle practice victory or campaign leak");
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
  Check(!s.Trials().Open(5),"Unknown foundry tier");
  if(id==ClassId::Warrior)EmptyLane(upgraded);
  Choir(s,hz,false);
  Check(!s.Trials().Open(3) && s.RuneRank()==1,"Choir bypassed silver");
  Command engrave;engrave.inscription={Rune::None,Rune::Storm};s.Update(.01f,engrave);
  if(id==ClassId::Warrior)LateInvocation(s.Save());
  Choir(s,30,true);
  Choir(s,144,true);
}
void OtherInvocations() {
  for(auto key:{Rune::Ember,Rune::Bastion}) {
    Simulation s;
    Check(s.CreateCharacter(key==Rune::Ember?ClassId::Warrior:ClassId::Priest,"Galen"),"Choir hero");
    Fight(s,1,60);
    Check(s.LeaveGateDrill(),"Leave Copper");
    Command c;c.inscription={Rune::None,key};s.Update(.01f,c);
    Check(s.Engraving().kind==key,"No engraving");
    const auto before=s.Save();
    Check(s.EnterGateDrill(BellRecords::choir,B::Lesson::Duet) && s.Engraving().kind==Rune::Storm &&
          s.LeaveGateDrill() && s.Engraving().kind==key && s.Save()==before,"Loan replaced permanent engraving");
    Choir(s,60,true);
  }
}
}
int main()try {
  Bearings();
  Rehearsals(rpg::ClassId::Warrior,30);
  Rehearsals(rpg::ClassId::Mage,60);
  Rehearsals(rpg::ClassId::Scout,144);
  Rehearsals(rpg::ClassId::Priest,60);
  for(auto id:{rpg::ClassId::Warrior,rpg::ClassId::Mage,rpg::ClassId::Scout,rpg::ClassId::Priest})Journey(id,60);
  Veteran();Failures();SecondChance();OtherInvocations();
  std::cout<<"PASS Iron Bell\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
