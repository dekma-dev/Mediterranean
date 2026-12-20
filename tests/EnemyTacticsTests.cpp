#include "game/EnemyTactics.h"
#include "game/AttackWarning.h"
#include "tests/CounterFixture.h"
#include "game/Motion.h"
#include "game/Population.h"
#include <cstdlib>
#include <iostream>

namespace {
void Require(bool ok,const char* message) {
  if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
float Distance(rpg::Vec2 a,rpg::Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
const char* fixture="MEDITERRANEAN 1\n-4 5.2 100 3.14159 0 0\n0 0 0 0\n-4 7 80 0\n4 9 80 0\n0 12 80 0\n";
void Arrange(rpg::Simulation& sim) {
  Require(sim.Load(fixture),"Fixture must load");
  auto& actors=const_cast<std::vector<rpg::Enemy>&>(sim.Enemies());
  for(int i=0;i<3;++i){auto& e=actors[i];e.kind=rpg::EnemyKind::Raider;
    e.position=e.home={-4.f+(i-1)*1.0f,6.8f};e.state=rpg::EnemyState::Pursuing;
    e.attackCooldown=2;e.windup=0;e.facing=3.14159265f;}
}
void Roster(){
  using namespace rpg;
  Simulation previous;auto& beasts=const_cast<std::vector<Enemy>&>(previous.Beasts());
  for(int i=0;i<int(beasts.size());++i) {
    const bool wolf=population::districts[i/6].wolves;
    const auto role=wolf?EnemyKind::Wolf:EnemyKind::Boar;
    Require((beasts[i].kind!=role)==bool(population::VisitorBit(i)),"Unrelated hunting roster changed");
  }
  const auto current=previous.Save();
  const auto tag=current.find("PACKS 3");
  Require(tag!=std::string::npos,"Missing gather-site roster");
  for(auto bits:{"0","-1","4","bogus"}) {
    auto bad=current;bad.replace(tag+6,1,bits);
    Require(!previous.Load(bad) && previous.Save()==current,"Invalid migration was not atomic");
  }
  auto& pine=beasts[population::pineBoar];auto& slate=beasts[population::slateWolf];
  pine.kind=EnemyKind::Wolf;pine.health=pine.MaxHealth();
  slate.kind=EnemyKind::Boar;slate.health=slate.MaxHealth()-12;slate.state=EnemyState::Pursuing;
  slate.windup=1.2f;slate.attackCooldown=0;
  const auto legacy=previous.Save();
  Require(legacy.find("PACKS")==std::string::npos,"Original roster should not require a marker");
  Simulation loaded;
  Require(loaded.Load(legacy)&&loaded.Save()==legacy,"Legacy combat save did not round-trip");
  const auto& charging=loaded.Beasts()[population::slateWolf];
  Require(charging.kind==EnemyKind::Boar && charging.windup==1.2f && charging.health==slate.health,"A saved charge changed species");
  loaded.Update(.01f,{});
  Require(loaded.Beasts()[population::pineBoar].kind==EnemyKind::Boar &&
    loaded.Beasts()[population::pineBoar].health==loaded.Beasts()[population::pineBoar].MaxHealth(),
    "Far idle visitor not restored at full health");
  const auto partial=loaded.Save();
  Require(partial.find("PACKS 1")!=std::string::npos && previous.Load(partial) && previous.Save()==partial,
    "Partially migrated roster changed on load");
  for(int i=0;i<60;++i)loaded.Update(1.f/60,{});
  Require(loaded.Beasts()[population::slateWolf].kind==EnemyKind::Wolf,"Returned quarry did not acquire its wolf");
}
void ChargePredictions(){
  using namespace rpg;
  // Stand in a known open lane. No other actors move into it uninvited.
  for(int hz:{30,60,144})for(int mode=0;mode<7;++mode) {
    Simulation s;const auto p=s.Player();
    auto& e=const_cast<Enemy&>(s.Beasts()[0]);
    e.home=e.position={p.x,p.z-4.f};e.windup=e.WindupDuration();e.facing=0;
    e.attackCooldown=0;e.state=EnemyState::Pursuing;
    if(mode==1)e.rooted=2;
    if(mode==2)e.rooted=1.18f;
    if(mode==3)e.snared=2;
    if(mode==4)e.snared=1.2f;
    if(mode==5) {
      auto& other=const_cast<Enemy&>(s.Beasts()[1]);
      other.position=other.home={p.x,p.z-2.1f};other.rooted=other.attackCooldown=3;
    }
    if(mode==6)e.position.x+=1.01f; // Original sector contains hero, actual end misses.
    const float planned=s.ForecastCharge(e);
    const auto before=e.position;
    const bool danger=AttackFootprintContainsPlayer(s,e);
    Require(danger==(mode==0||mode==2||mode==4),"Wrong forecast after control or obstruction");
    bool released=false;
    for(int n=0;n<2*hz&&!released;++n) {
      s.Update(1.f/hz,{});
      for(unsigned j=0;j<s.VisualEventCount();++j){
        const auto& event=s.VisualEvents()[j];
        if(event.actor!=e.id || event.kind!=CombatVisualKind::BeastCharge)continue;
        Require(!released && (event.beastOutcome==BeastOutcome::Hit)==danger,"Warning disagrees with contact");
        Require(std::abs(planned-Distance(before,event.position))<.012f,"Rush landed outside predicted origin");
        released=true;
      }
    }
    Require(released,"Missing committed charge");
  }
}
void Cover() {
  using namespace rpg;
  for(int hz:{30,60,120,144}) {
    Simulation s;
    Require(s.Load(packtest::Start(4)),"Cover fixture");
    const auto& b=s.Beasts()[packtest::shots[4].boar-400];
    Vec2 start{};float planned=-1;int contacts=0,releases=0;
    for(int n=0;n<2*hz;++n) {
      s.Update(1.f/hz,packtest::Input(4,n,hz));
      if(b.windup>0 && planned<0) {
        start=b.position;planned=s.ForecastCharge(b);
        Require(planned>1.6f && planned<1.85f && !AttackFootprintContainsPlayer(s,b),
          "Cover warning extended past chest");
      }
      Require(s.Map().CanStand(b.position,.45f),"Rush clipped chest");
      for(unsigned j=0;j<s.VisualEventCount();++j) {
        const auto& e=s.VisualEvents()[j];
        if(e.actor!=b.id)continue;
        if(e.kind==CombatVisualKind::BeastCollision) {
          Require(!contacts && !releases && b.windup>0 && e.elapsed>=0 && e.elapsed<=1.f/hz+.0001f,
            "Unexpected collision timing");
          Require(std::abs(Distance(e.position,b.position)-.43f)<.005f,"Dust detached from obstacle");
          ++contacts;
        }
        if(e.kind==CombatVisualKind::BeastCharge) {
          Require(contacts==1 && e.beastOutcome==BeastOutcome::Obstructed &&
            std::abs(Distance(start,e.position)-planned)<.012f,"Collision ignored by release");
          ++releases;
        }
      }
    }
    Require(contacts==1 && releases==1 && s.Health()==100,"Failed to stop at cover");
  }
}
void FlankRoutes() {
  using namespace rpg;
  std::array<Enemy,2> pair{};
  auto& w=pair[0];auto& b=pair[1];
  for(auto& e:pair){e.state=EnemyState::Pursuing;e.health=65;}
  w.kind=EnemyKind::Wolf;w.id=413;
  b.kind=EnemyKind::Boar;b.id=414;b.windup=1.1f;b.position={0,4.6f};b.facing=3.14159265f;
  const auto open=[](Vec2){return true;};
  const auto closed=[](Vec2){return false;};
  for(float side:{-1.f,1.f}) {
    w.position={side*.8f,3.45f};
    const auto goal=FlankCharge(w,{},pair,open);
    Require(goal.x*side>1.07f && Distance(goal,w.position)<.79f,"Wolf did not leave rush lane");
    Require(Distance(w.position,FlankCharge(w,{},pair,closed))==0,"Wolf ignored cover");
    w.rooted=.3f;
    Require(Distance(w.position,FlankCharge(w,{},pair,open))==0,"Pinned wolf flanked");
    w.rooted=0;
  }
  b.windup=0;b.position={0,2.1f};b.attackCooldown=2.f;
  Require(Distance(w.position,FlankCharge(w,{},pair,open))==0,"No committed rush to flank");
  Require(BoarRetreat(b,{},open).z>2.8f && Distance(b.position,BoarRetreat(b,{},closed))==0,
    "Retreat ignores recovery space");
  const auto turn=BoarRetreat(b,{},[](Vec2 p){return p.x>.3f;});
  Require(turn.x>.3f && turn.z>b.position.z,"No alternate shoulder when backstep blocked");
}
void CounterRoutes() {
  using namespace rpg;
  using K=CombatVisualKind;
  for(int hz:{30,60,120,144})for(unsigned i=0;i<std::size(countertest::takes);++i) {
    Simulation s;Require(s.Load(countertest::Start(i)),"Counter start");
    const auto& t=countertest::takes[i];
    const auto& a=packtest::shots[t.scene];
    int cut=0,raised=0,parry=0,charged=0,hit=0;bool buffered=false,bufferedReply=false;
    float spent=0,travel=0;
    for(int n=0;n<hz*5/2;++n) {
      const auto input=countertest::Input(s,i,n,hz);
      const auto yaw=s.Facing();
      const bool turning=s.ShieldThreat()!=0;
      s.Update(1.f/hz,input);
      if(turning && s.ShieldThreat())
        Require(std::abs(motion::AngleDelta(yaw,s.Facing()))<9.01f/hz,"Shield turn snapped");
      if(input.ability==3) {
        Require(s.TargetActor() && s.TargetActor()->id==a.boar && s.AttackTargetId()==a.wolf,
          "Target change redirected the blade");
        if(t.guard-t.strike<36)Require(s.QueuedAttack()==3 && s.GuardWindow()==0 &&
            s.Barrier()==0 && s.Cooldown(3)==0,"Guard started before contact");
      }
      buffered|=s.QueuedAttack()==3;bufferedReply|=s.QueuedAttack()==0;
      if(s.Attacking() && s.AttackAbility()==0)travel+=s.GroundMovementDistance();
      for(unsigned j=0;j<s.VisualEventCount();++j) {
        const auto& e=s.VisualEvents()[j];
        if(e.kind==K::Interrupt) {
          const auto& w=s.Beasts()[a.wolf-population::beastBase];
          Require(e.actor==a.wolf && w.windup==0 && !s.VisibleEnemyCast(w),"Interrupted wrong attacker");
          ++cut;
        }
        if(e.kind==K::Mend) {
          Require(s.AttackSeconds()>=combat::Contact(true) && s.Cooldown(3)>0,"Guard erased the recovery");
          ++raised;
        }
        if(e.kind==K::BeastCharge) {
          Require(e.actor==a.boar && e.beastOutcome==(t.parry?BeastOutcome::Absorbed:BeastOutcome::Hit),
            "Rush ignored timing of shield");
          ++charged;
        }
        if(e.kind==K::DisciplineReady) {
          Require(e.target==a.boar && s.Health()==140,"Wrong parry identity");++parry;
        }
        if(e.kind==K::Hit) {
          Require(e.primary && e.actor==a.boar && e.discipline && s.DisciplineSeconds()==0,
            "Failed to spend counter on moving hit");
          spent=float(n)/hz;++hit;
        }
      }
    }
    Require(cut==1 && raised==int(t.guard>=0) && charged==1 && parry==int(t.parry) && hit==parry,
      "Lost or duplicate shield sequence");
    Require(buffered==(t.guard>=0 && t.guard-t.strike<36) && (i!=2 || bufferedReply),"Missing guard or riposte buffer");
    Require(!s.ShieldThreat() && !s.ShieldTransfer() && s.QueuedAttack()<0,"Guard state leaked");
    Require(!t.parry || (travel>.12f && spent>=float(t.strike)/120+.92f),"Free attack or rooted counter");
    Simulation restored;Require(restored.Load(s.Save()),"Cannot load a mixed counter");
    Require(restored.QueuedAttack()<0 && !restored.ShieldTransfer() && !restored.ShieldThreat(),"Reload restored input");
  }
  for(int mode=0;mode<4;++mode) {
    Simulation s;
    Require(s.Load(mode==0?packtest::Start(0):countertest::Start(1)),"Cancelled transfer setup");
    Require(!NextThreat(s),"Idle actor chosen by threat picker");
    for(int n=0;n<=155;++n) {
      auto c=countertest::Input(s,1,n,120);
      if(n==117 && mode==1)c.haltMovement=true;
      if(n==118 && mode==2)c.selectActor=413;
      if(n==119 && mode==3)c.ability=0;
      s.Update(1.f/120,c);
      if(n==100)Require(!s.CanBufferAttack(3),"Queued before the shield window");
    }
    Require(!s.ShieldThreat() && s.QueuedAttack()<0,"Invalid pivot survived");
    Require((s.GuardWindow()>0)==(mode==2),"Cancelled, replaced or unequipped guard accepted");
  }
}
void MixedEncounters() {
  using namespace rpg;
  for(int hz:{30,60,120,144})for(int scene=0;scene<4;++scene) {
    Simulation s;
    Require(s.Load(packtest::Start(scene)),"Pack defender could not be loaded");
    const auto wolf=packtest::shots[scene].wolf,boar=packtest::shots[scene].boar;
    const auto& w=s.Beasts()[wolf-400];const auto& b=s.Beasts()[boar-400];
    float overlap=0,back=0;bool selected=false;
    BeastOutcome bite=BeastOutcome::None,rush=BeastOutcome::None;
    for(int n=0;n<3*hz;++n) {
      const auto c=packtest::Input(scene,n,hz);
      const auto old=b.position;
      s.Update(1.f/hz,c);
      if(scene==0 && n==hz)selected=s.TargetActor() && s.TargetActor()->id==wolf;
      Require(s.Map().CanStand(b.position,.45f)&&s.Map().CanStand(w.position,.45f)&&Distance(b.position,w.position)>.898f,
         "Mixed pair penetrated scenery or each other");
      if(b.attackCooldown>0 && b.attackCooldown<2.45f)back+=Distance(old,b.position);
      const auto warnings=ReadAttackWarnings<3>(s);
      if(warnings.count>=2 && warnings.rows[0].threatens && warnings.rows[1].threatens){
        Require(warnings.rows[0].enemy->windup<=warnings.rows[1].enemy->windup,"Less urgent victim warning first");
        overlap+=1.f/hz;
      }
      for(unsigned j=0;j<s.VisualEventCount();++j){
        const auto& event=s.VisualEvents()[j];
        if(event.actor==wolf && bite==BeastOutcome::None)bite=event.beastOutcome;
        if(event.actor==boar && rush==BeastOutcome::None)rush=event.beastOutcome;
      }
    }
    std::cout<<"Mixed "<<scene<<" at "<<hz<<" Hz, overlap "<<overlap<<" bite "<<int(bite)<<" rush "<<int(rush)<<" back "<<back<<" hp "<<s.Health()<<"\n";
    Require(overlap>.15f,"Missing simultaneous threats");
    if(scene==0)Require(selected && bite==BeastOutcome::Hit && rush==BeastOutcome::Hit && back>.3f,
      "Opening pair failed to connect, select or step back");
    if(scene==1)Require(bite==BeastOutcome::Miss && rush==BeastOutcome::Miss && s.Health()==100,"Lateral escape failed");
    if(scene==2)Require(rush==BeastOutcome::Absorbed && bite==BeastOutcome::Partial,"Guard spill on the second attacker");
    if(scene==3)Require(bite==BeastOutcome::Absorbed && rush==BeastOutcome::Partial,"Quarry shield order");
    Simulation restored;Require(restored.Load(s.Save()),"Mixed encounter save rejected");
  }
}
}
int main(){
  Roster();ChargePredictions();MixedEncounters();Cover();FlankRoutes();CounterRoutes();
  rpg::Simulation base;Arrange(base);
  auto actors=base.Enemies();const auto player=base.Player();
  const auto open=[](rpg::Vec2){return true;};
  const auto original=actors[0].position;
  const auto goal=rpg::MeleeRecoveryGoal(actors[0],player,actors,open);
  Require(Distance(goal,original)>.3f,"Crowded melee recovery must seek a new angle");
  Require(Distance(goal,player)>=1.65f-.001f && Distance(goal,player)<=1.85f+.001f,"Flank must stay at melee distance");
  Require(Distance(rpg::MeleeRecoveryGoal(actors[0],player,actors,[](rpg::Vec2){return false;}),original)==0,"Blocked world must veto repositioning");
  for(auto kind:{rpg::EnemyKind::Dummy,rpg::EnemyKind::Trainer,rpg::EnemyKind::Wolf,rpg::EnemyKind::Boar,rpg::EnemyKind::Wraith}) {
    auto e=actors[0];e.kind=kind;
    Require(Distance(rpg::MeleeRecoveryGoal(e,player,actors,open),e.position)==0,"Special roles retain their existing tactics");
  }
  for(int lock=0;lock<7;++lock){auto e=actors[0];
    if(lock==0)e.rooted=1;if(lock==1)e.stunned=1;if(lock==2)e.windup=1;
    if(lock==3)e.attackCooldown=0;if(lock==4)e.state=rpg::EnemyState::Returning;
    if(lock==5)e.health=0;if(lock==6){e.kind=rpg::EnemyKind::Captain;e.rank=1;}
    Require(Distance(rpg::MeleeRecoveryGoal(e,player,actors,open),e.position)==0,"Locked/committed actors must never flank");
  }
  auto solo=actors;solo[1].health=solo[2].health=0;
  Require(Distance(rpg::MeleeRecoveryGoal(solo[0],player,solo,open),original)==0,"Corpses must not create tactical pressure");
  for(int lock=0;lock<3;++lock) {
    rpg::Simulation sim;Arrange(sim);auto& pinned=const_cast<rpg::Enemy&>(sim.Enemies()[0]);
    if(lock==0)pinned.rooted=2;if(lock==1)pinned.stunned=2;
    if(lock==2){pinned.windup=2;pinned.attackCooldown=0;}
    const auto p=pinned.position;const float facing=pinned.facing;
    for(int n=0;n<60;++n)sim.Update(1.f/60,{});
    Require(Distance(p,pinned.position)<.00001f,"Formation displaced a controlled or committed ally");
    if(lock==2)Require(pinned.facing==facing,"Formation rotated a committed attack warning");
  }
  {
    rpg::Simulation normal,slow;Arrange(normal);Arrange(slow);
    auto& slowed=const_cast<rpg::Enemy&>(slow.Enemies()[0]);slowed.snared=2;
    float normalTravel=0,slowTravel=0;
    for(int n=0;n<30;++n){normal.Update(1.f/60,{});slow.Update(1.f/60,{});
      normalTravel+=normal.Enemies()[0].movementDistance;slowTravel+=slow.Enemies()[0].movementDistance;}
    Require(slowTravel<normalTravel*.75f,"Formation must respect the actual snare movement penalty");
  }
  std::array<rpg::Vec2,3> baseline{};
  for(int hz:{30,60,144,1000}) {
    rpg::Simulation sim;Arrange(sim);const auto initial=sim.Enemies();
    for(int frame=0;frame<hz;++frame){const auto previous=sim.Enemies();sim.Update(1.f/hz,{});
      for(int i=0;i<3;++i){const auto& e=sim.Enemies()[i];
        Require(sim.Map().CanTravel(previous[i].position,e.position,.45f),"Formation movement crossed scenery");
        Require(Distance(previous[i].position,e.position)<=2.21f/hz+.001f,"Formation movement teleported");
        Require(Distance(e.position,sim.Player())>1.2f,"Formation movement crossed the player");
        for(int j=0;j<i;++j)Require(Distance(e.position,sim.Enemies()[j].position)>=.899f,"Formation actors overlapped");
      }
    }
    Require(Distance(sim.Enemies()[0].position,sim.Enemies()[2].position)>Distance(initial[0].position,initial[2].position)+.25f,"Group did not visibly open its front");
    for(int i=0;i<3;++i){if(hz==30)baseline[i]=sim.Enemies()[i].position;
      else Require(Distance(baseline[i],sim.Enemies()[i].position)<.18f,"Recovery formation diverged across refresh rates");}
    const auto saved=sim.Save();rpg::Simulation restored;Require(restored.Load(saved),"Repositioned encounter must remain loadable");
    for(int i=0;i<3;++i)Require(Distance(restored.Enemies()[i].position,sim.Enemies()[i].position)<.001f,"Loading must preserve actual formation positions");
    bool cast=false,hit=false;
    for(int frame=0;frame<hz*4;++frame){sim.Update(1.f/hz,{});for(const auto& e:sim.Enemies())cast|=e.windup>0;hit|=sim.Health()<100;}
    Require(cast&&hit,"Repositioning must yield to actual telegraphed attacks");
    std::cout<<hz<<" Hz: formation, physical clearance, persistence and attacks passed\n";
  }
}
