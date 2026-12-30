#include "tests/PealFixture.h"
#include "tests/FoundryFixture.h"
#include "game/TrialPractice.h"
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
  ui::TrialTape::Frame rear;
  rear.moment=ui::TrialTape::Moment::Prism;
  rear.axis={0,1};rear.crystals=rear.remaining=1;
  const auto correction=rear.AimCorrection();
  Check(correction.socket==0 && correction.degrees>167 && correction.degrees<168,"Prism behind caster");
  rear.remaining=0;
  Check(rear.AimCorrection().socket<0,"Suggested a broken prism");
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
  ui::TrialTape tape(s);
  const auto& t=s.Gate().bell;
  for(int k=0;k<60*50 && t.beat!=Beat::Aim;++k){s.Update(1.f/60,ChoirAct(s,false));tape.Observe(s);}
  Check(t.beat==Beat::Aim,"No aiming phase");
  for(int k=0;k<60*7 && t.beat!=Beat::Aftershock;++k) {
    Command c;
    const auto goal=t.beat==Beat::Aim?Vec2{B::centre.x+4.f,B::centre.z}:t.BeamAt(3.f,3.f);
    if(B::Distance(s.Player(),goal)>.25f) {
      c.movement={goal.x-s.Player().x,goal.z-s.Player().z};c.sprint=true;
    }
    s.Update(1.f/60,c);tape.Observe(s);
  }
  Check(t.plates==7 && t.errors==1 && !t.broken && s.Save()==save,"Empty lane counted as a break");
  const auto& f=tape.frames.back();
  Check(!f.lost && f.AimCorrection().socket==1 && f.AimCorrection().degrees>10 &&
        f.AimCorrection().degrees<25,"Empty lane missed without a correction");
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
    ui::TrialTape recording(s);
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
      recording.Observe(s);
    }
    std::cout<<"lesson "<<int(lesson)<<" class "<<int(id)<<" rate "<<hz<<" phase "<<int(s.Gate().phase)
             <<" errors "<<t.errors<<" moves "<<moves<<" time "<<s.Gate().time<<std::endl;
    Check(s.Gate().phase==Phase::Victory && !t.payout && !t.personalBest,"Rehearsal completion");
    Check(std::all_of(recording.frames.begin(),recording.frames.end(),[&](const auto& f){
      return f.stage==int(lesson)-1;
    }),"Lesson credited a stage outside practice");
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
  auto idle=std::make_shared<ui::TrialTape>(s);
  for(int i=0;i<hz*154 && !s.Gate().Finished();++i){s.Update(1.f/hz,{});idle->Observe(s);}
  ui::TrialReview watch;
  watch.runs[0]=idle;watch.Start(0);
  const auto& miss=idle->frames[idle->Index(watch.cursor)];
  Check(miss.moment==ui::TrialTape::Moment::Echo && miss.errors==1 && miss.lost>0 &&
        idle->stages[2].arena==s.Gate().taken && idle->stages[2].enemy==0 &&
        idle->Duration()==s.Gate().time && idle->frames.size()<idle->capacity,"Echo error or timeout truncated");
  watch.Seek(0);watch.Step(1,true);
  Check(watch.cursor==miss.time,"Wrong first error");
  watch.LeadIn();watch.Tick(.02f);watch.LeadIn();
  Check(watch.cursor==miss.time && !watch.playing,"Lead-in cancel");
  watch.Scrub(miss.time/idle->Duration()+.001f,848);
  Check(watch.cursor==miss.time,"Did not snap to a missed echo");
  Check(s.Gate().phase==Phase::Timeout && s.Gate().bell.cycle==1 && s.Gate().bell.errors==1 &&
        s.LeaveGateDrill() && s.Save()==save,
        "Idle practice victory or campaign leak");
}
int Crossfire(ClassId id,int hz) {
  Simulation s;
  Check(s.CreateCharacter(id,"Fenn"),"Crossfire hero");
  const auto save=s.Save();
  const auto& b=s.Gate().bell;
  Check(!s.EnterGateDrill(BellRecords::choir,B::Lesson::Crossfire) &&
     s.EnterGateDrill(BellRecords::peal,B::Lesson::Crossfire),"Crossfire entry rules");
  B geometry;
  geometry.lesson=B::Lesson::Crossfire;geometry.axis={.6f,-.8f};
  for(int round=0;round<3;++round) {
    geometry.round=round;
    for(int i=0;i<=round;++i) {
      const auto p=geometry.BeamAt(-5.f,0,i);
      Check(geometry.InBeam(p) && geometry.Edge(p)<-1.f,"Back of rotated spoke safe");
      Check(!geometry.InBeam(geometry.BeamAt(5.f,1.35f,i)),"Safe gap judged unsafe");
    }
    const auto cap=geometry.AvailableDamage(B::regent,337,337);
    Check(cap==(round==0?112:round==1?224:337),"Overkill skipped a phase");
  }
  const float dt=1.f/hz;
  auto tape=std::make_shared<ui::TrialTape>(s);
  trainer::PracticeSession session;
  auto& log=session.logs[0];log.Begin(s);
  bool missedWindow=false,partial=false;
  int transitions=0;
  for(int i=0;i<hz*121 && !s.Gate().Finished();++i) {
    auto c=CrossfireAct(s);
    const auto& enemy=s.Enemies().front();
    const int previous=b.round;
    const float hp=enemy.health;
    const bool shield=b.plates!=0;
    // Let the first breach close without attacking. Get one hit into
    // the second opening, then make sure the ward keeps the remaining HP.
    if(b.Breached() && !b.round && (b.pulses[0]==1 || (b.pulses[0]==2 && b.CurrentToll().Returned())))c={};
    s.Update(dt,c);log.Record(dt,c,s.Gate().time,*tape);log.Capture(s,*tape);
    for(std::size_t k=0;k<s.VisualEventCount();++k)
      Check(s.VisualEvents()[k].kind!=CombatVisualKind::TollCue,"Lesson chime leaked into challenge");
    Check(enemy.health<=hp && (!shield || enemy.health==hp),"Damage crossed a ward or partial damage lost");
    if(previous!=b.round) {
      ++transitions;
      Check(b.round==previous+1 && enemy.health==std::ceil(enemy.MaxHealth()*(2-previous)/3.f) && b.plates,
            "Incorrect shield break threshold");
    }
    if(!shield && b.plates && !b.round) {
      if(b.pulses[0]==1)missedWindow=b.errors==1 && hp==enemy.MaxHealth();
      if(b.pulses[0]==2)partial=hp<enemy.MaxHealth() && b.errors==1;
    }
  }
  std::cout<<"Crossfire "<<int(id)<<" hz="<<hz<<" time="<<s.Gate().time<<" attempts="<<b.cycle
    <<" errors="<<b.errors<<" damage="<<s.Gate().dealt<<"\n";
  Check(s.Gate().phase==Phase::Victory && transitions==2 && missedWindow && partial &&
    b.errors==1 && std::abs(s.Gate().dealt-s.Enemies()[0].MaxHealth())<.01f,"Crossfire damage or missed window");
  Check(tape->crossfire && !tape->cadence && tape->stages[0].reply>0 &&
    !tape->stages[0].timing.Returned() && tape->stages[0].timing.Clean(),"First counter overwritten");
  ui::TrialReview review;review.runs[0]=tape;
  for(int n=0;n<3;++n) {
    const auto& a=tape->stages[n];
    Check(a.start>=0 && a.opening>0 && a.reply>a.opening,"Missing pattern checkpoint");
    Check(a.pulses==b.pulses[n] && a.breaches==a.pulses && a.counters==a.breaches-(n==0) &&
      std::abs(a.dealt-112.f)<.01f,"Wrong pattern counters or damage assigned to next phase");
    for(const bool hit:{false,true}) {
      review.Seek(hit?a.reply:a.opening);
      Check(session.Request(review),"Crossfire practice anchor");
      for(int step=0;!session.Rebuild(review,s);++step)Check(step<512,"Crossfire rebuild stalled");
      auto branch=std::make_unique<Simulation>(*session.checkpoint);
      Check(branch->Gate().bell.Lanes()==n+1,"Rebuilt wrong lane count");
      session.Begin(review.practice);
      for(int i=0;i<7*hz && review.practice.verdict==ui::TrialReview::Practice::Verdict::None;++i) {
        branch->Update(dt,CrossfireAct(*branch));session.Observe(*branch,review);
      }
      Check(review.practice.Passed(),"Crossfire retake not credited");
      review.practice={};
    }
  }
  const int cycles=b.cycle;
  Check(s.LeaveGateDrill() && s.Save()==save && !s.Trials().Ore() && !s.Trials().seals,"Crossfire campaign leak");
  Check(s.EnterGateDrill(BellRecords::peal,B::Lesson::Crossfire),"Crossfire retry");
  for(int i=0;i<hz*45 && !s.Gate().Finished();++i)s.Update(dt,{});
  Check(s.Gate().phase==Phase::Defeat && b.errors==b.cycle && b.pulses[0]==b.cycle &&
    !b.round && b.last==B::Test::Both && s.LeaveGateDrill() && s.Save()==save,"Double fault or failed duel leak");
  return cycles;
}

void DodgeCorrections() {
  const Vec2 axis{-.8f,.6f};
  for(int count=1;count<=3;++count) {
    const float tip=B::lane/std::sin(1.570796327f/count);
    Check(std::abs(B::Distance(B::centre,B::DodgePoint(B::centre,axis,count,0))-tip)<.001f,
          "Centre clearance ignored neighbouring spokes");
    for(int turn=0;turn<120;++turn)for(const float radius:{.1f,1.4f,3.f,6.f,9.49f}) {
      const float angle=6.2831853f*turn/120;
      const Vec2 p{B::centre.x+radius*std::cos(angle),B::centre.z+radius*std::sin(angle)};
      const auto gap=B::StormGap(p,axis,count-1);
      Check(B::Distance(gap,B::centre)<=B::boundary && B::RingMargin(gap,count-1)>=0 &&
        B::Clearance(gap,axis,count)>0,"Storm correction crosses the ring or a blade");
      const auto q=B::DodgePoint(p,axis,count);
      const bool hit=B::Clearance(p,axis,count)<=0;
      Check(B::Distance(q,B::centre)<=B::boundary && (hit?B::Clearance(q,axis,count)>.319f:B::Distance(p,q)==0),
         "Review suggests a second hit, unnecessary move or ring exit");
    }
  }
}

void Cadence(ClassId id,int hz) {
  using M=ui::TrialTape::Moment;
  using D=ui::TrialReview::Practice;
  using T=B::Test;
  // A single long frame straddles the last permitted contact. A hit
  // exactly on the deadline is legal, one millisecond later is absorbed.
  B clock;
  clock.tier=BellRecords::peal;clock.lesson=B::Lesson::Cadence;
  clock.beat=Beat::Exposed;clock.elapsed=B::replies[0]-.95f-.020f;
  clock.tolls[0].verdict=T::Clean;
  Check(!clock.LateContact(B::regent,.05f,.031f) && !clock.LateContact(B::regent,.05f,.030f) &&
         clock.LateContact(B::regent,.05f,.029f) && !clock.LateContact(B::warden,.05f,.029f),
         "Counter window rounded to a frame boundary");
  Simulation s;
  Check(s.CreateCharacter(id,"Fenn"),"Cadence hero");
  const auto save=s.Save();
  const auto& b=s.Gate().bell;
  Check(!s.EnterGateDrill(BellRecords::peal) && !s.EnterGateDrill(1,B::Lesson::Cadence) &&
    s.EnterGateDrill(BellRecords::peal,B::Lesson::Cadence),"Invalid cadence access");
  const float dt=1.f/hz;
  for(int tick=0;tick<hz*36 && !s.Gate().Finished();++tick) {
    if(!b.round)s.Update(dt,{});
    else s.Update(dt,CadenceAct(s,false,b.round==1?.86f:.27f));
  }
  Check(s.Gate().phase==Phase::Defeat && b.errors==3 && b.tolls[0].verdict==T::Both &&
    b.tolls[1].verdict==T::Grounded && b.tolls[1].jump>.7f && b.tolls[2].Clean() &&
    !b.Replies() && s.Save()==save,"Failed response, early jump or double fault");
  Check(s.EnterGateDrill(1) && b.Cadence() && b.round==0 && !b.cycle && !b.errors,"Stale cadence retry");
  auto run=std::make_shared<ui::TrialTape>(s);
  trainer::PracticeSession practice;
  auto& log=practice.logs[0];log.Begin(s);
  int signals=0;
  for(int tick=0;tick<hz*36 && !s.Gate().Finished();++tick) {
    const auto c=CadenceAct(s);
    s.Update(dt,c);log.Record(dt,c,s.Gate().time,*run);log.Capture(s,*run);
    for(std::size_t i=0;i<s.VisualEventCount();++i)if(s.VisualEvents()[i].kind==CombatVisualKind::TollCue) {
      Check(b.round==signals && b.beat==Beat::Echo && b.Remaining()<=B::cueLead &&
        b.Remaining()>B::cueLead-dt-.0001f,"Duplicate or late cue");
      ++signals;
    }
  }
  std::cout<<"cadence "<<int(id)<<" hz="<<hz<<" time="<<s.Gate().time<<" replies="<<b.Replies()
    <<" errors="<<b.errors<<" cues="<<signals<<" damage="<<s.Gate().dealt<<"\n";
  Check(s.Gate().phase==Phase::Victory && b.Replies()==3 && b.errors==0 && signals==3 &&
    !s.Trials().best[4] && !s.Trials().seals && !s.Trials().Ore() && s.Save()==save,"Cadence victory");
  ui::TrialReview review;review.runs[0]=run;
  for(int i=0;i<3;++i) {
    const auto& note=b.tolls[i];const auto& stage=run->stages[i];
    Check(note.lock==B::lockTimes[i] && note.jump>.2f && note.jump<.33f &&
      note.height>=B::jumpClearance && note.edge>0 && note.exit>0 && note.exit<note.lock &&
      note.counter>=0 && note.counter<B::replies[i] && stage.timing.counter==note.counter &&
      stage.reply>stage.opening && stage.opening>stage.cueAt && stage.cueAt>stage.lockAt &&
      stage.lockAt>0 && std::abs(stage.opening-stage.cueAt-B::cueLead)<=dt+.001f &&
      run->frames[run->Index(stage.cueAt)].time==stage.cueAt,"Cadence timing");
    for(const bool answer:{false,true}) {
      review.Seek(answer?stage.reply:stage.opening);
      Check(run->frames[run->Index(review.cursor)].moment==(answer?M::Counter:M::Echo) &&
        practice.Request(review),"Cadence missed contact");
      for(int step=0;!practice.Rebuild(review,s);++step)Check(step<512,"Cadence rebuild stalled");
      Check(practice.checkpoint && practice.checkpoint->Gate().bell.round==i,"Wrong round");
      for(int pass=0;pass<2;++pass) {
        auto branch=std::make_unique<Simulation>(*practice.checkpoint);
        auto& d=review.practice;practice.Begin(d);d.path=false;
        for(int tick=0;tick<6*hz && d.phase!=D::Phase::Result;++tick) {
          branch->Update(dt,pass?CadenceAct(*branch):Command{});practice.Observe(*branch,review);
        }
        Check(d.verdict==(pass?D::Verdict::Clean:D::Verdict::Missed) && branch->Save()==save &&
          !review.transfer.rows[2].unaided,"Cadence verdict or practice leaked");
      }
      review.practice={};
    }
  }
  Check(s.LeaveGateDrill() && !s.Trials().Open(5) && s.Save()==save,"Cadence campaign leak");
  if(id==ClassId::Warrior) {
    Check(s.EnterGateDrill(BellRecords::peal,B::Lesson::Cadence),"Return to practice");
    for(int i=0;i<hz*9 && b.CurrentToll().verdict==T::Pending;++i) {
      auto c=CadenceAct(s);
      if(b.beat==Beat::Echo && b.Remaining()<1.2f) {
        const auto goal=b.BeamAt(3.f);
        const auto p=s.Player();c.movement={};
        if(B::Distance(goal,p)>.2f){c.movement={goal.x-p.x,goal.z-p.z};c.sprint=true;}
      }
      s.Update(dt,c);
    }
    const auto& v=b.CurrentToll();
    Check(v.exit>=0 && v.edge<0 && v.height>=B::jumpClearance && v.verdict==T::Beam &&
          std::string(v.Fault())=="Stepped back in" && b.errors==1 && !b.Answering(),
          "First exit erased an unsafe return");
  }
}
void StormShot(int hz,bool late) {
  Simulation s;
  Check(s.CreateCharacter(ClassId::Mage,"Vesta"),"Storm flight hero");
  const auto saved=s.Save();
  Check(!s.EnterGateDrill(BellRecords::storm) && !s.EnterGateDrill(BellRecords::peal,B::Lesson::Storm) &&
    s.EnterGateDrill(BellRecords::storm,B::Lesson::Storm),"Storm rehearsal access");
  const auto& b=s.Gate().bell;
  ui::TrialTape tape(s);
  bool flew=false;
  for(int j=0;j<hz*15 && !(b.pulses[0] && b.plates && b.beat==B::Beat::Aim);++j) {
    auto c=CrossfireAct(s);
    if(b.Breached()) {
      c={};
      const float until=B::breaches[0]-b.AnswerAge();
      if(!s.Attacking() && !flew && until<=combat::Contact(true)/ClassAttackRate(s.Class(),true)+(late?-.14f:.14f))
        c.ability=1;
      if(s.ProjectileInFlight()) {
        flew=true;
        const auto delay=(combat::Contact(s.HeavyAttack())-s.AttackSeconds())/s.AttackRate();
        Check(b.LateContact(B::regent,delay,0)==late,"Impact prediction changed during flight");
      }
    }
    s.Update(1.f/hz,c);tape.Observe(s);
  }
  const auto& row=tape.stages[0];
  Check(flew && row.reply>=0 && row.timing.lateShot==late && row.timing.Returned()!=late &&
    tape.frames[tape.Index(row.reply)].lateShot==late && row.errors==int(late) &&
    (s.Gate().dealt>0)!=late,"Flight crossed the ward or incorrect replay");
  Check(s.LeaveGateDrill() && saved==s.Save(),"Storm rehearsal changed campaign");
}
void Storm(Simulation& s,int hz) {
  const auto saved=s.Save();
  const auto seals=s.Trials().seals;
  const int ore=s.Trials().Ore();
  const auto& b=s.Gate().bell;
  Check(!s.BeginTrialPair(BellRecords::storm,{}) && !s.EnterGateDrill(BellRecords::storm,B::Lesson::Cadence) &&
    s.EnterGateDrill(BellRecords::storm) && b.wave==3 && !b.Rehearsing(),"Storm gate");
  auto tape=std::make_shared<ui::TrialTape>(s);
  trainer::PracticeSession session;auto& log=session.logs[0];log.Begin(s);
  unsigned turns=0;
  for(int i=0;i<121*hz && !s.Gate().Finished();++i) {
    const auto c=CrossfireAct(s);const auto before=b;
    s.Update(1.f/hz,c);log.Record(1.f/hz,c,s.Gate().time,*tape);log.Capture(s,*tape);
    if(b.beat==Beat::Echo) {
      if(before.beat==Beat::Echo)Check(B::Distance(b.axis,before.axis)<.00001f,"Impact axis followed player");
      if(b.elapsed>.3f && b.elapsed<.46f && B::Distance(b.axis,b.MovingAxis())>.34f)turns|=1u<<b.round;
      if(b.elapsed>B::turnTime)Check(B::Distance(b.axis,b.MovingAxis())<.00001f,"Sweep overshot");
    }
  }
  std::cout<<"Storm "<<int(s.Class())<<" hz="<<hz<<" time="<<s.Gate().time<<" turns="<<turns
    <<" errors="<<b.errors<<" damage="<<s.Gate().dealt<<" phase="<<b.round<<"\n";
  Check(s.Gate().phase==Phase::Victory && turns==7 && !b.errors && !b.payout && s.Trials().seals==seals &&
    s.Trials().Ore()==ore && (s.Trials().clean&32) && s.Trials().best[5],"Storm score or ore leak");
  ui::TrialReview review;review.runs[0]=tape;review.transfer.Score(b);
  Check(review.transfer.rows[0].first==B::Test::Pending,"Storm polluted Last Peal");
  for(int i=1;i<=2;++i) {
    review.Seek(tape->stages[i].opening);
    Check(session.Request(review),"Storm anchor");
    for(int j=0;!session.Rebuild(review,s);++j)Check(j<512,"Storm reconstruction");
    Check(session.checkpoint && session.checkpoint->Gate().bell.Storm(),"Lost storm during reconstruction");
    auto fork=std::make_unique<Simulation>(*session.checkpoint);
    session.Begin(review.practice);
    for(int n=0;n<hz*3 && review.practice.verdict==ui::TrialReview::Practice::Verdict::None;++n) {
      const auto& t=fork->Gate().bell;
      auto c=CrossfireAct(*fork);
      const auto q=t.BeamAt(i==1?7.f:3.6f,0);
      const auto p=fork->Player();
      c.sprint=true;c.movement=B::Distance(q,p)>.23f?Vec2{q.x-p.x,q.z-p.z}:Vec2{};
      fork->Update(1.f/hz,c);session.Observe(*fork,review);
    }
    Check(fork->Gate().bell.last==(i==1?B::Test::Outer:B::Test::Inner) && review.practice.shortfall>0 &&
      !review.practice.Passed() && fork->Save()==s.Save(),"Wrong ring contact, lost record or repeated penalty");
    review.practice={};
  }
  const auto win=s.Save();const auto at=win.find("STORM ");
  Check(at!=win.npos && s.LeaveGateDrill() && s.Load(win) && s.Save()==win,"Storm save round trip");
  for(auto line:{"STORM 3 1","STORM 1201 0","STORM 240 2","STORM 230 1\nSTORM 230 0"}) {
    auto bad=win;bad.replace(at,bad.find('\n',at)-at,line);
    Check(!s.Load(bad) && s.Save()==win,"Malformed storm record");
  }
  Check(s.Load(saved) && !s.Trials().best[5] && !(s.Trials().clean&32),"Phantom storm record");
}
void Peal(Simulation& s,int hz) {
  const auto base=s.Save();
  const int ore=s.Trials().Ore();
  Check(!s.Trials().Open(6) && !s.BeginTrialPair(5,TrialPair{}.kits) &&
    s.EnterGateDrill(BellRecords::peal),"Peal availability");
  const auto& b=s.Gate().bell;
  for(int i=0;i<hz*12 && !b.errors;++i)s.Update(1.f/hz,{});
  Check(b.errors==1 && b.plates && b.openings[0]==B::Test::Hit &&
    s.Save()==base && s.EnterGateDrill() && !b.errors,"Roan must connect before scoring");
  if(s.Class()==ClassId::Mage) {
    for(int i=0;i<hz*10 && !b.errors;++i) {
      Command cast;
      if(!s.Cooldown(3) && !s.Barrier())cast.ability=3;
      s.Update(1.f/hz,cast);
    }
    Check(b.errors==1 && b.plates && b.openings[0]==B::Test::Shielded && s.Gate().absorbed>0 &&
      !s.Gate().taken && s.Save()==base && s.EnterGateDrill(),"Frost ward was counted as a dodge");
  }
  auto run=std::make_shared<ui::TrialTape>(s);
  auto& tape=*run;
  trainer::PracticeSession practice;
  auto& log=practice.logs[0];log.Begin(s);
  bool checked=false;
  for(int i=0;i<hz*121 && !s.Gate().Finished();++i) {
    Check(s.Enemies().size()==1 && s.Enemies().front().id==b.FirstActor(),"Wrong opponent");
    if(b.plates)Check(s.Enemies().front().health==s.Enemies().front().MaxHealth(),"Ward bypass");
    if(b.beat==Beat::Echo && !checked) {
      checked=true;
      for(int mode=0;mode<3;++mode) {
        auto miss=std::make_unique<Simulation>(s);
        const auto& pulse=miss->Gate().bell;
        for(int j=0;j<hz*2 && !pulse.cycle;++j) {
          auto c=PealAct(*miss);
          if(mode!=1)c.movement={};
          if(mode!=2)c.jump=false;
          miss->Update(1.f/hz,c);
        }
        Check(pulse.last==(mode==0?B::Test::Both:mode==1?B::Test::Grounded:B::Test::Beam)
           && pulse.plates && pulse.errors==1 && miss->Save()==base,"Wrong combined pulse verdict");
        for(int j=0;j<hz*5 && pulse.plates;++j)miss->Update(1.f/hz,PealAct(*miss));
        Check(!pulse.plates && pulse.Seals()==3 && pulse.cycle==2,"Pulse retry rewrote first contact");
      }
    }
    const auto action=PealAct(s);
    s.Update(1.f/hz,action);log.Record(1.f/hz,action,s.Gate().time,tape);log.Capture(s,tape);
  }
  std::cout<<"peal "<<int(s.Class())<<" at "<<hz<<" phase "<<int(s.Gate().phase)<<" wave "<<b.wave
    <<" hp "<<s.Health()<<" time "<<s.Gate().time<<" errors "<<b.errors<<" seals "<<b.Seals()<<"\n";
  Check(checked && s.Gate().phase==Phase::Victory && b.Seals()==7 && !b.errors &&
    !b.payout && s.Trials().seals==7 && (s.Trials().clean&16) && s.Trials().Ore()==ore,"Peal victory");
  ui::TrialReview review;review.runs[0]=run;review.transfer.Score(b);
  unsigned anchors=0;
  for(std::size_t i=0;i<tape.frames.size();++i) {
    const auto& f=tape.frames[i];using M=ui::TrialTape::Moment;
    if(((f.stage==0 && f.moment==M::Strike) || f.moment==M::Wave || f.moment==M::Echo)
       && !(anchors&(1u<<f.stage))) {
      review.Seek(f.time);
      Check(practice.Request(review),"Peal rewind unavailable");
      for(int step=0;!practice.Rebuild(review,s);++step)Check(step<1024,"Practice rewind stalled");
      Check(bool(practice.checkpoint),"Peal checkpoint divergence");
      auto& d=review.practice;
      for(int attempt=0;attempt<2;++attempt) {
        auto branch=std::make_unique<Simulation>(*practice.checkpoint);
        practice.Begin(d);d.path=!attempt;
        for(int k=0;k<5*hz && d.phase!=ui::TrialReview::Practice::Phase::Result;++k) {
          branch->Update(1.f/hz,PealAct(*branch));practice.Observe(*branch,review);
        }
        Check(d.Passed() && review.transfer.rows[f.stage].unaided==bool(attempt) &&
          branch->Save()==s.Save(),"Peal practice credit or save leak");
      }
      d={};anchors|=1u<<f.stage;
    }
  }
  Check(anchors==7,"Peal warning missing in review");
  for(int i=0;i<3;++i) {
    const auto frame=tape.Index(tape.stages[i].opening);
    Check(tape.stages[i].opening>0 && tape.frames[frame].stage==i && tape.Anchor(frame)>=0,
      "Wrong shortcut in duel results");
  }
  const auto saved=s.Save();const auto at=saved.find("PEAL ");
  Check(at!=saved.npos && s.LeaveGateDrill() && s.Load(saved) && s.Save()==saved &&
    s.Trials().seals==7 && s.Trials().Ore()==ore,"Peal save round trip");
  for(auto line:{"PEAL 99 0 0","PEAL 1201 0 0","PEAL 100 8 0","PEAL 700 3 1","PEAL 400 7 0\nPEAL 400 7 0"}) {
    auto bad=saved;bad.replace(at,bad.find('\n',at)-at,line);
    Check(!s.Load(bad) && s.Save()==saved,"Bad PEAL section changed campaign");
  }
  Storm(s,hz);
  Check(s.Load(base) && !s.Trials().seals && !s.Trials().best[4] && !s.EnterGateDrill(BellRecords::storm),
        "Legacy record inherited a medal");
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
  Check(!s.Trials().Open(5) && !s.EnterGateDrill(5),"Last Peal unlocked before Choir");
  if(id==ClassId::Warrior)EmptyLane(upgraded);
  Choir(s,hz,false);
  for(int rate:{30,60,144})Peal(s,rate);
  Check(!s.Trials().Open(3) && s.RuneRank()==1,"Choir bypassed silver");
  Command engrave;engrave.inscription={Rune::None,Rune::Storm};s.Update(.01f,engrave);
  if(id==ClassId::Warrior)LateInvocation(s.Save());
  Choir(s,30,true);
  Choir(s,144,true);
}
void VerifyTape(const Simulation& s,const ui::TrialTape& tape) {
  const auto& g=s.Gate();
  Check(tape.frames.size()<tape.capacity && tape.frames.front().time==0 && tape.Duration()==g.time &&
    tape.result==g.phase && tape.frames.back().hp==s.Health(),"Missing beginning or end of review");
  float last=-1,lost=0,blocked=0,rune=0,stageLoss=0;
  int errors=0,potions=0;bool duet=false;
  for(const auto& f:tape.frames) {
    Check(f.time>last && f.time-last<=(last<0?1:.151f) && f.lost>=0 && f.blocked>=0 &&
          f.rune>=0 && f.rune<=f.blocked+.001f,"Invalid review clock or shield share");
    last=f.time;lost+=f.lost;blocked+=f.blocked;rune+=f.rune;
    for(const auto& h:f.strikes)if(h.id) {
      Check(h.reach>0 && h.halfAngle>0 && (h.connected || (!h.blocked && !h.taken)),
            "Miss claimed a contact");
    }
  }
  float time=0;
  for(const auto& a:tape.stages)if(a.start>=0) {
    Check(a.start==time && a.end>=a.start && a.contacts<=a.attacks,"Bad stage boundary or contact count");
    time=a.end;stageLoss+=a.enemy+a.arena;errors+=a.errors;potions+=a.potions;duet|=a.duet;
  }
  Check(time==g.time && std::abs(stageLoss-g.taken)<.001f && std::abs(lost-g.taken)<.001f &&
        std::abs(blocked-g.absorbed)<.001f && std::abs(rune-s.Engraving().blocked)<.001f &&
        errors==g.bell.errors && potions==g.pair.runs[g.pair.side].potions && duet==g.bell.duet,
        "Review disagrees with simulation");
}
using Results=std::array<rpg::TrialPair::Result,2>;
Results Compare(Simulation& s,int tier,int hz,TrialPair::Kits kits=TrialPair{}.kits) {
  const auto saved=s.Save();
  const auto before=s.Items().Stats();
  const int ore=s.ForgeResources().earned;
  const auto rune=s.Engraving().kind;
  const auto maxPotions=s.Potions();
  Check(s.BeginTrialPair(tier,kits) && !s.SwapTrialKit(),"Comparison entry");
  const auto& g=s.Gate();
  const auto& pair=g.pair;
  Results results{};
  for(int i=0;i<2;++i) {
    if(i)Check(s.SwapTrialKit(),"Second comparison leg");
    const auto& run=pair.runs[i];
    Check(pair.side==i && !run.elapsed && !run.armour && !run.splits[0] &&
          s.Health()==s.MaxHealth() && s.Potions()==maxPotions && s.Engraving().kind==kits[i].rune,
          "Comparison carried transient combat state");
    if(kits[i].temper==Temper::Guard)Check(s.Items().GuardCount()==3,"Wrong temporary Guard count");
    if(kits[i].temper==Temper::None)Check(s.Items().Stats().armor==before.armor &&
       s.Items().Stats().heavy==before.heavy && s.Items().Stats().strike==before.strike,"Current kit altered");
    ui::TrialTape tape(s);
    for(int k=0;k<hz*185 && !g.Finished();++k) {
      Command c=tier==BellRecords::choir?ChoirAct(s):Act(s);
      if(tier!=BellRecords::choir && s.InvocationAim().valid)c.invoke=true;
      s.Update(1.f/hz,c);
      tape.Observe(s);
    }
    VerifyTape(s,tape);
    results[i]=run;
    std::cout<<"pair class="<<int(s.Class())<<" tier="<<tier<<" hz="<<hz<<" side="<<i<<" phase="<<int(g.phase)
      <<" time="<<run.elapsed<<" taken="<<run.taken<<" armour="<<run.armour<<" absorbed="<<run.absorbed
      <<" rune-block="<<run.runeBlocked<<" rune-dmg="<<run.runeDamage<<" heal="<<run.restored
      <<" errors="<<run.errors<<" potions="<<run.potions<<" duet="<<run.duet
      <<" temper="<<int(kits[i].temper)<<" rune="<<int(kits[i].rune);
    for(const auto& a:tape.stages)std::cout<<" ["<<a.contacts<<"/"<<a.attacks<<" enemy="<<a.enemy
      <<" arena="<<a.arena<<" shields="<<a.blocked<<" rune="<<a.rune<<" errors="<<a.errors
      <<" potions="<<a.potions<<" duet="<<a.duet<<"]";
    std::cout<<std::endl;
    Check(g.phase==Phase::Victory && run.Complete() && run.StageTime(0)>0 && run.StageTime(1)>0 &&
          run.StageTime(2)>0 && run.StageTime(0)+run.StageTime(1)+run.StageTime(2)==run.Hundredths(g.time) &&
          run.splits[2]==g.time && run.taken==g.taken && run.damage==g.dealt &&
          run.runeBlocked==s.Engraving().blocked && run.runeBlocked<=run.absorbed &&
          run.runeDamage==s.Engraving().dealt+s.Engraving().invoked && run.runeDamage<=run.damage,
          "Comparison timing or protection totals");
    Check(!g.bell.personalBest && !g.bell.payout && s.ForgeResources().earned==ore &&
          s.Save()==saved && !s.BeginTrialPair(1,kits),"Loaned loadout credited an award");
  }
  Check(pair.runs[0].Complete() && s.EnterGateDrill(1) && g.bell.tier==tier && pair.side==1 &&
    pair.runs[0].Complete() && !pair.runs[1].elapsed && !pair.runs[1].Complete() && !s.SwapTrialKit(),
    "Retry did not preserve the other result");
  Check(s.LeaveGateDrill() && !pair.Active() && !s.SwapTrialKit() && s.Save()==saved &&
        s.Engraving().kind==rune && s.Items().Stats().armor==before.armor,"Pair loan escaped the arena");
  return results;
}
void PairedTrials() {
  for(auto id:{ClassId::Warrior,ClassId::Mage,ClassId::Scout,ClassId::Priest}) {
    Simulation s;
    Check(s.CreateCharacter(id,"Edda"),"Comparison hero");
    const auto saved=s.Save();
    TrialPair::Kits kits=TrialPair{}.kits;
    Check(!s.BeginTrialPair(0,kits) && !s.BeginTrialPair(2,kits) &&
          !s.BeginTrialPair(4,kits) && !s.BeginTrialPair(5,kits),"Bypassed locks via pair");
    kits[1].rune=Rune(4);
    Check(!s.BeginTrialPair(1,kits),"Invalid loaned rune");
    kits[1]={Temper::Count,Rune::None};
    Check(!s.BeginTrialPair(1,kits) && s.Save()==saved,"Invalid loaned style");
    Compare(s,1,60);
    Check(!s.Trials().Open(4),"Practice unlocked Choir");
    Fight(s,1,60);
    Check(s.LeaveGateDrill(),"Campaign Copper");
    Compare(s,4,60);
    for(auto style:{Temper::Guard,Temper::Force}) {
      const auto ab=Compare(s,4,60,{{{style,Rune::None},{style,Rune::Bastion}}});
      const auto ba=Compare(s,4,60,{{{style,Rune::Bastion},{style,Rune::None}}});
      for(int i=0;i<2;++i) {
        const auto& a=ab[i];const auto& b=ba[1-i];
        Check(a.splits==b.splits && a.taken==b.taken && a.absorbed==b.absorbed &&
          a.runeBlocked==b.runeBlocked && a.damage==b.damage && a.errors==b.errors &&
          a.potions==b.potions && a.duet==b.duet,"Order changed the comparison");
      }
    }
    Compare(s,4,id==ClassId::Warrior?30:144,{{{Temper::None,Rune::None},{Temper::Edge,Rune::Storm}}});
  }
  Simulation s;
  PrepareVeteran(s);
  for(int i=1;i<=2;++i) {
    Fight(s,i,60);
    Check(s.LeaveGateDrill(),"Veteran advance");
  }
  Compare(s,3,60);
  Compare(s,4,60);
  Compare(s,3,60,{{{Temper::Guard,Rune::None},{Temper::Guard,Rune::Bastion}}});
}
void PairRetreat() {
  Simulation s;
  const auto base=s.Save();
  const auto& g=s.Gate();
  Check(s.BeginTrialPair(1,TrialPair{}.kits),"Retreat setup");
  Command leave;leave.movement={0,-1};leave.sprint=true;
  leave.inventory={InventoryAction::Unequip,int(GearSlot::Chest),-1,Item::Tunic};
  leave.inscription={Rune::Bastion,Rune::Storm};
  ui::TrialTape retreat(s);
  for(int i=0;i<400 && !g.Finished();++i){s.Update(.02f,leave);retreat.Observe(s);}
  VerifyTape(s,retreat);
  Check(s.Items().Worn(GearSlot::Chest)==Item::Tunic && s.Engraving().kind==Rune::Bastion &&
        g.phase==Phase::Boundary && !g.pair.runs[0].Complete() && g.pair.runs[0].elapsed==g.time &&
        s.SwapTrialKit(),"Boundary, equipment lock or swap");
  ui::TrialTape defeat(s);
  for(int i=0;i<3000 && !g.Finished();++i){s.Update(.02f,{});defeat.Observe(s);}
  VerifyTape(s,defeat);
  Check(g.phase==Phase::Defeat && !g.pair.runs[1].Complete(),"Defeat not recorded");
  Check(g.pair.runs[1].taken==s.MaxHealth(),"Loss health total");
  Check(s.SwapTrialKit() && !g.pair.side &&
        g.pair.runs[1].elapsed>0 && !g.pair.runs[0].elapsed && s.LeaveGateDrill() && s.Save()==base,
        "Defeat comparison leaked or cleared wrong side");
  for(auto slot:{GearSlot::Chest,GearSlot::Feet,GearSlot::Legs,GearSlot::Back,GearSlot::Hands,GearSlot::Waist}) {
    Command c;c.inventory={InventoryAction::Unequip,int(slot),-1,s.Items().Worn(slot)};
    s.Update(.02f,c);
  }
  Check(!s.BeginTrialPair(1,TrialPair{}.kits) && !g.Active(),"Partial three-piece loan");
  Check(s.BeginTrialPair(1,{{{Temper::None,Rune::Ember},{Temper::None,Rune::Storm}}}) &&
        s.LeaveGateDrill(),"Rune-only comparison needs no armour");
}
// Play the original controls back through each individual checkpoint.
// Test both cadence changes and suspension between two movement commands.
void PractiseContacts() {
  using T=ui::TrialTape;
  using M=T::Moment;
  using D=ui::TrialReview::Practice;
  int restored=0,shields=0;
  bool emptyLane=false,recovered=false;
  std::array<bool,static_cast<int>(M::Finish)+1> seen{};
  constexpr ClassId heroes[]{ClassId::Warrior,ClassId::Warrior,ClassId::Warrior,
    ClassId::Warrior,ClassId::Mage,ClassId::Scout,ClassId::Priest};
  for(int scenario=0;scenario<int(std::size(heroes));++scenario) {
    Simulation s;
    if(scenario>=4)Check(s.CreateCharacter(heroes[scenario],"Calder"),"Practice class setup");
    if(scenario==1)PrepareVeteran(s);
    if(scenario==2) {
      Fight(s,1,60);
      Check(s.LeaveGateDrill(),"Copper unlock");
    }
    const bool choir=scenario==2 || scenario==3;
    Check(s.EnterGateDrill(choir?BellRecords::choir:1,
      scenario==3?B::Lesson::Prisms:B::Lesson::None),"Practice setup");
    trainer::PracticeSession session;
    auto& log=session.logs[0];
    log.Begin(s);
    auto tape=std::make_shared<T>(s);
    const auto& g=s.Gate();
    const auto& b=g.bell;
    for(int i=0;i<30000 && !g.Finished();++i) {
      if(i==350) {s.StopMovement(true);s.CloseQuestDialogue();log.Suspend();}
      auto c=choir?ChoirAct(s):Act(s);
      if(!scenario && b.beat==Beat::Linked && !b.revivals)c={};
      if(scenario==3 && !b.cycle && (b.beat==Beat::Aim || b.beat==Beat::Chant)) {
        // Deliberately aim beside every crystal and sidestep the beam.
        const auto p=b.beat==Beat::Aim?Vec2{B::centre.x+4.f,B::centre.z}:b.BeamAt(3.f,3.f);
        c={};
        if(B::Distance(s.Player(),p)>.25f){c.movement={p.x-s.Player().x,p.z-s.Player().z};c.sprint=true;}
      }
      const float dt=scenario==1?1.f/60:1.f/(i%3==0?30:i%3==1?144:120);
      s.Update(dt,c);
      log.Record(dt,c,g.time,*tape);
      log.Capture(s,*tape,{g.time,.45f,8.f});
    }
    Check(g.Finished(),"Recording did not finish");
    const auto saved=s.Save();
    ui::TrialReview review;
    review.runs[0]=tape;review.Start(0);
    auto& d=review.practice;
    auto prepare=[&]() {
      Check(session.Request(review),"No rewind offered");
      while(d.phase==D::Phase::Loading && !session.Rebuild(review,s)){}
      Check(session.checkpoint && session.checkpoint->Gate().practice,"Checkpoint mismatch");
      Check(log.views[d.start][0]==session.checkpoint->Gate().time,"Camera drifted from the checkpoint");
      auto branch=std::make_unique<Simulation>(*session.checkpoint);
      session.Begin(d);d.phase=D::Phase::Live;
      return branch;
    };
    const int before=restored;
    for(std::size_t index=1;index<tape->frames.size();++index) {
      const auto& f=tape->frames[index];
      if(f.moment<M::Strike || f.moment>M::Echo)continue;
      Check(tape->Anchor(index)>=0,"Missing warning for contact");
      review.Seek(f.time);
      auto branch=prepare();
      Check(!branch->EnterGateDrill() && !branch->SwapTrialKit(),"Practice escaped its recording");
      auto i=session.next;
      while(d.phase==D::Phase::Live && i<log.steps.size()) {
        log.Apply(i++,*branch);
        session.Observe(*branch,review);
      }
      Check(d.phase==D::Phase::Result && branch->Gate().time==f.time &&
            d.loss==d.originalLoss && branch->Health()==f.hp && branch->Save()==saved,
            "Replayed contact diverged");
      ++restored;seen[int(f.moment)]=true;
      if(f.moment==M::Strike && f.strikes[0].blocked>0 && !f.lost) {
        Check(d.verdict==D::Verdict::Shielded && !d.Passed(),"Shield was scored as a dodge");
        ++shields;
      }
      if(!recovered && g.phase==Phase::Victory && !b.Rehearsing()) {
        while(i<log.steps.size())log.Apply(i++,*branch);
        Check(branch->Gate().phase==Phase::Victory && !branch->Gate().bell.payout &&
          !branch->Gate().bell.personalBest && branch->LeaveGateDrill() && branch->Save()==saved,
          "Replayed victory wrote a record");
        recovered=true;
      }
      if(scenario==3 && f.moment==M::Prism && f.errors) {
        Check(!f.lost && d.verdict==D::Verdict::Missed && d.hint==D::Hint::MissedCrystal,
              "Empty lane scored as clean");
        d={};branch=prepare();
        for(int k=0;k<500 && d.phase==D::Phase::Live;++k) {
          branch->Update(1.f/60,ChoirAct(*branch));
          session.Observe(*branch,review);
        }
        Check(d.Passed() && !d.loss && branch->Gate().bell.broken && branch->Save()==saved,
          "Could not correct an empty lane");
        emptyLane=true;
      }
      d={};
    }
    Check(restored>before && s.Save()==saved,"Review was empty or mutated the original campaign");
    // A damaged log must keep the hero on the scorecard. Simulate a
    // mismatch without constructing a fake attack or adjusting damage.
    const auto anchor=tape->Anchor(tape->Index(review.cursor));
    Check(anchor>=0,"Lost playable contact");
    const float hp=tape->frames[anchor].hp;
    tape->frames[anchor].hp=hp+1;
    Check(session.Request(review),"Missing corrupted log test");
    while(d.phase==D::Phase::Loading && !session.Rebuild(review,s)){}
    Check(!session.checkpoint && !d.Active() && review.unavailable && s.Save()==saved,
          "Divergence did not return safely to review");
    tape->frames[anchor].hp=hp;
    tape->recordedUntil=0;
    Check(!session.Request(review) && !d.Active(),"Offered an incomplete log");
  }
  std::cout<<"Practice restored "<<restored<<" contacts including "<<shields<<" shielded hits"<<std::endl;
  for(int i=int(M::Strike);i<=int(M::Echo);++i) {
    if(!seen[i])std::cerr<<"Missing moment "<<i<<std::endl;
    Check(seen[i],"Uncovered mechanic");
  }
  Check(recovered && emptyLane && shields,"Missing practice verdict");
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
  DodgeCorrections();
  for(int rate:{30,60,144})for(bool late:{true,false})StormShot(rate,late);
  for(auto id:{rpg::ClassId::Warrior,rpg::ClassId::Mage,rpg::ClassId::Scout,rpg::ClassId::Priest}) {
    int cycles=0;
    for(int hz:{30,60,144}) {
      const auto count=Crossfire(id,hz);
      Check(!cycles || cycles==count,"Crossfire lost an opening at a different frame rate");
      cycles=count;
      Cadence(id,hz);
    }
  }
  PractiseContacts();
  PairRetreat();PairedTrials();
  Bearings();
  Rehearsals(rpg::ClassId::Warrior,30);
  Rehearsals(rpg::ClassId::Mage,60);
  Rehearsals(rpg::ClassId::Scout,144);
  Rehearsals(rpg::ClassId::Priest,60);
  for(auto id:{rpg::ClassId::Warrior,rpg::ClassId::Mage,rpg::ClassId::Scout,rpg::ClassId::Priest})Journey(id,60);
  Veteran();Failures();SecondChance();OtherInvocations();
  std::cout<<"PASS Iron Bell\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
