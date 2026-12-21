#include "game/EnemyTactics.h"
#include "game/AttackWarning.h"
#include "tests/CounterFixture.h"
#include "tests/HuntFixture.h"
#include "tests/GateFixture.h"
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
void HuntPersistence(const rpg::Simulation& s,rpg::EntityId id) {
  using namespace huntreview;
  const auto& original=Animal(s,id);
  Require(original.windup>0 && original.followUp,"Expected a committed second stroke");
  const auto snapshot=s.Save();
  Simulation copy;
  Require(copy.Load(snapshot),"Mid-stroke snapshot was rejected");
  const auto& e=Animal(copy,id);
  Require(e.windup==original.windup && e.followUp && e.Reach()==original.Reach() &&
    e.HalfAngle()==original.HalfAngle() && e.Advances()==original.Advances(),"Changed attack on load");
  const auto mask=snapshot.find("FOLLOWUPS ");
  Require(mask!=std::string::npos,"Missing pack timing");
  const auto before=copy.Save();
  for(auto value:{"0","-1","68719476736","1","bad"}) {
    auto damaged=snapshot;
    damaged.replace(mask+10,damaged.find('\n',mask)-mask-10,value);
    Require(!copy.Load(damaged) && copy.Save()==before,"Malformed follow-up mask changed encounter");
  }
  int releases=0;
  for(int n=0;n<150;++n) {
    copy.Update(1.f/120,{});
    for(size_t j=0;j<copy.VisualEventCount();++j) {
      auto& event=copy.VisualEvents()[j];
      if(event.actor==id && event.followUp && (event.kind==CombatVisualKind::BeastCharge ||
           event.kind==CombatVisualKind::BeastBite))++releases;
    }
  }
  Require(releases==1,"Resumed stroke missing or repeated");
}

void FieldDressing() {
  using namespace rpg;
  Simulation s;
  Require(s.CreateCharacter(ClassId::Priest,"Marin"),"New wounded character");
  auto save=s.Save();
  const auto line=save.find('\n',save.find("PROFILE "))+1;
  const auto hp=save.find(' ',save.find(' ',line)+1)+1;
  save.replace(hp,save.find(' ',hp)-hp,"1");
  Command aid;aid.firstAid=true;
  s.Update(.02f,aid);
  Require(!s.Care().active,"Wrap at full health");
  for(int hz:{30,60,120,144}) {
    const float dt=1.f/hz;
    Require(s.Load(save),"Wounded hero");
    const int stock=s.Potions();
    int count=0;
    float total=0;
    for(int n=0;n<4*hz;++n) {
      s.Update(dt,n==0?aid:Command{});
      Require(!s.PrayerWard() && !s.CastingRecovery() && !s.PrayerAnswered(),"Free prayer from aid");
      for(size_t j=0;j<s.VisualEventCount();++j) {
        const auto& v=s.VisualEvents()[j];
        if(v.kind==CombatVisualKind::WrapTick){
          ++count;total+=v.restored;
          Require(std::abs((n+1)*dt-count*FieldCare::interval)<dt+.0001f,"Healing clock drift");
        }
      }
    }
    Require(!s.Care().active && count==4 && s.Health()==s.MaxHealth() && total==s.Health()-1 &&
      s.Potions()==stock,"First aid over-healed, duplicated or cost supplies");
  }
  for(int reason=0;reason<8;++reason) {
    Require(s.Load(save),"Fresh dressing");
    s.Update(.02f,aid);
    for(int n=0;n<32;++n)s.Update(.02f,{});
    Require(s.Care().active && s.Health()==1,"Paid out before the bandage was tied");
    Command stop;
    switch(reason) {
      case 0:stop.movement={1,0};break;
      case 1:stop.jump=true;break;
      case 2:stop.haltMovement=true;break;
      case 3:stop.cancelCast=true;break;
      case 4:stop.firstAid=true;break;
      case 5:stop.interact=true;break;
      case 6:stop.ability=0;break;
      case 7:Require(s.Load(s.Save()),"Reload during dressing");break;
    }
    s.Update(.02f,stop);
    for(int n=0;n<60;++n)s.Update(.02f,{});
    Require(!s.Care().active && s.Health()==1,"Cancelled dressing resumed");
  }
}

void SearchPersistence(const rpg::Simulation& s) {
  using namespace huntreview;
  const auto saved=s.Save();
  Simulation copy;
  Require(copy.Load(saved) && copy.Care().searching==2,"Lost trail on load");
  for(auto id:{wolf,boar}) {
    const auto& a=Animal(s,id);
    const auto& b=Animal(copy,id);
    Require(b.Searching() && b.hasSeenPlayer && a.lostSightTime==b.lostSightTime &&
      a.searchFacing==b.searchFacing && Distance(a.lastSeenPlayer,b.lastSeenPlayer)==0 &&
      Distance(a.seenStride,b.seenStride)==0,"Search restarted or acquired unseen movement");
  }
  const auto offset=saved.find("TRAIL ");
  const auto end=saved.find('\n',offset);
  const auto before=copy.Save();
  for(auto bad:{"TRAIL 413 6 0 0 0 0 0","TRAIL 413 1 -70 36 4 0 0","TRAIL 400 1 -70 36 0 0 0"}) {
    auto changed=saved;
    changed.replace(offset,end-offset,bad);
    Require(!copy.Load(changed) && copy.Save()==before,"Invalid trail changed save");
  }
  const auto duplicate=saved.substr(0,offset)+saved.substr(offset,end-offset+1)+saved.substr(offset);
  Require(!copy.Load(duplicate) && copy.Save()==before,"Accepted duplicate search");
  auto legacy=saved.substr(0,offset);
  Require(copy.Load(legacy) && copy.Care().Threatened(),"Previous wilderness record rejected");
}

void Pursuit() {
  using namespace huntreview;
  using K=CombatVisualKind;
  for(int hz:{30,60,120,144})for(auto role:roles) {
    Simulation s;
    Require(s.Load(Start(role)),"Load long hunt");
    const int stock=s.Potions();
    float search=0,back=0,peak=0;
    int leaps=0,sweeps=0,ticks=0,second=0,firstHits=0;
    bool rested=false,both=false;
    for(int n=0;n<21*hz;++n) {
      auto command=Input(s,n,hz);
      if(n==2*hz || n==int(8.35f*hz))command.firstAid=true;
      s.Update(1.f/hz,command);
      const auto& w=Animal(s,wolf);
      const auto& b=Animal(s,boar);
      const auto& status=s.Care();
      if(status.Threatened())Require(!status.active,"Dressing while hunted");
      if(hz==120 && role==ClassId::Warrior) {
        if(n==420)HuntPersistence(s,wolf);
        if(n==640)HuntPersistence(s,boar);
        if(n==1040)SearchPersistence(s);
        if(n==1280) {
          Simulation copy;
          const auto saved=s.Save();
          Require(status.wait>0 && copy.Load(saved) && copy.Care().wait==status.wait,"Skipped respite");
          Command aid;aid.firstAid=true;
          copy.Update(1.f/hz,aid);
          Require(!copy.Care().active,"Reload bypassed respite");
        }
      }
      peak=std::max(peak,WorldMap::Height(s.Player())-WorldMap::Height(ridge));
      both|=status.hunting>=2;
      if(status.searching) {
        search+=1.f/hz;
        Require(status.searchLeft>=0 && status.searchLeft<=Enemy::memorySeconds,"Search window");
      }
      if(status.returning)back+=1.f/hz;
      for(const auto* e:{&w,&b})if(e->state==EnemyState::Returning)
        Require(!e->followUp && !e->hasSeenPlayer && !e->windup && !e->rushing,"Carried hunt into reset");
      if(n>14*hz && n<15*hz && s.Health()==s.MaxHealth() && !status.active &&
        w.health==w.MaxHealth() && b.health==b.MaxHealth() && !status.Threatened() && !status.returning)
        rested=true;
      for(size_t j=0;j<s.VisualEventCount();++j) {
        const auto& v=s.VisualEvents()[j];
        if(v.kind==K::WrapTick){
          Require(!status.Threatened() && v.restored>0 && n>10*hz && n<15*hz,"Spurious recovery");
          ++ticks;
        }
        if(v.kind==K::Hit || v.kind==K::HeavyHit)firstHits+=n<6*hz;
        if(v.kind!=K::BeastCharge && v.kind!=K::BeastBite)continue;
        Require(n<7*hz || n>16*hz,"Contact across cover or during retreat");
        if(n>16*hz) {
          Require(!v.followUp,"Re-engagement skipped opening attack");
          ++second;
        } else if(v.followUp) {
          leaps+=v.actor==wolf && v.kind==K::BeastBite;
          sweeps+=v.actor==boar && v.kind==K::BeastCharge;
        }
      }
    }
    std::cout<<"Pursuit "<<int(role)<<" at "<<hz<<" Hz, lost "<<search<<" returning "<<back
      <<" reset "<<rested<<" healed "<<ticks<<" fresh attacks "<<second<<" hp "<<s.Health()<<"\n";
    Require(firstHits && both && leaps==1 && sweeps==1 && second>=2 && s.Health()>0,"Long pull attacks");
    Require(peak>3.5f && search>.5f && back>3 && rested,"Hillside cover and home reset");
    Require(s.Potions()==stock && (role==ClassId::Priest?ticks==0:ticks>0),"Unexpected field supplies");
  }
}

void GateDrillTests() {
  using namespace rpg;
  using Phase=GateDrill::Phase;
  Simulation base;
  Require(!base.LeaveGateDrill() && base.EnterGateDrill(),"Safe rehearsal entry");
  auto duo=base.Enemies();
  auto& caster=duo[0];auto& guard=duo[1];
  caster.position={17,-63};
  Require(base.LanceLength(caster,0)>1.3f && base.LanceLength(caster,0)<1.6f &&
          base.LanceLength(caster,3.14159f)>6.99f,"Solid gate wall did not clip the actual lance");
  caster.position={0,-5};caster.facing=0;caster.windup=.6f;
  guard.position=guard.home={1.4f,-2.2f};guard.attackCooldown=1;
  caster.state=guard.state=EnemyState::Pursuing;
  const auto clear=[](Vec2,bool){return true;};
  const auto flank=ScreenLance(guard,{},duo,clear);
  Require(flank.x>1.2f && flank.z>-.8f && CorridorGap(guard.position,flank,{})>1.14f,"Guard did not screen a visible lance");
  for(bool blockCaster:{false,true})
    Require(Distance(guard.position,ScreenLance(guard,{},duo,[&](Vec2,bool isCaster){return blockCaster!=isCaster;}))==0,
      "Reaver planned through cover or into a blocked flank");
  guard.windup=.1f;
  Require(Distance(guard.position,ScreenLance(guard,{},duo,clear))==0,"Reaver steered a committed attack");
  guard.windup=0;caster.stunned=1;
  Require(Distance(guard.position,ScreenLance(guard,{},duo,clear))==0,"Reaver protected a cancelled lance");
  Require(base.LeaveGateDrill(),"Missing suspended campaign");
  const auto home=base.Save();
  Require(base.EnterGateDrill(),"Rehearsal entry after return");
  for(int t=0;t<300;++t)base.Update(1.f/30,{});
  Require(base.Gate().phase==Phase::Defeat && base.Health()==0 && base.Gate().taken>0,"Passive player should lose");
  const float clock=base.Gate().time;
  for(int t=0;t<60;++t)base.Update(1.f/30,{});
  Require(base.Gate().time==clock && base.Save()==home,"Defeat changed progress or advanced combat");
  Require(base.EnterGateDrill() && base.Health()>0 && base.Gate().time==0 && base.Gate().taken==0,"Retry carried over damage");
  Command flee;flee.movement={0,-1};
  for(int t=0;t<240 && !base.Gate().Finished();++t)base.Update(1.f/30,flee);
  Require(base.Gate().phase==Phase::Boundary && base.Save()==home,"Leaving the gate must end the attempt");
  Require(base.Load(home) && !base.Gate().Active() && !base.LeaveGateDrill(),"Load retained a suspended campaign");
  Require(base.Load(huntreview::Start(ClassId::Warrior)),"Pursuit start");
  for(int i=0;i<40;++i)base.Update(1.f/60,{});
  Require(base.Care().Threatened() && !base.EnterGateDrill(),"Rehearsal escaped live pursuit");
  for(int hz:{30,60,120,144})for(int i=0;i<int(std::size(gatetest::roles));++i) {
    Simulation s;
    Require(s.CreateCharacter(gatetest::roles[i],"Raven"),"Create patrol hero");
    const auto before=s.Save();
    const auto start=s.Player();
    const auto level=s.Level();
    Require(s.EnterGateDrill() && s.TargetActor() && s.TargetActor()->id==100 && s.Enemies().size()==2,"Gate target setup");
    int overlap=0;
    bool protectedHit=false;
    for(int n=-2*hz;n<6*hz;++n) {
      s.Update(1.f/hz,gatetest::Actions(s,i,n,hz));
      if(n<0)Require(Distance(s.Player(),GateDrill::start)==0 && s.Gate().taken==0,"Countdown leaked commands");
      overlap+=s.Enemies()[0].windup>0 && s.Enemies()[1].windup>0;
      for(unsigned k=0;k<s.VisualEventCount();++k) {
        const auto& shot=s.VisualEvents()[k];
        if(shot.kind==CombatVisualKind::EnemyLance && shot.destinationHeight>0 &&
           Distance(shot.destination,s.Player())<.01f)protectedHit=true;
      }
    }
    const auto& g=s.Gate();
    Require(g.phase==Phase::Battle && overlap>hz/4 && g.dealt>30 && s.Level()==level,"Missing live response to overlapping attacks");
    if(i==0) {
      Require(g.interrupts==2 && g.absorbed>=30 && s.Enemies()[1].health==0,"Warrior break, guard and return");
      for(int n=6*hz;n<11*hz;++n)s.Update(1.f/hz,gatetest::Actions(s,i,n,hz));
      Require(g.phase==Phase::Victory && s.Health()==15 && g.dealt==221 && g.taken==60,"Warrior failed the full gate route");
    }
    if(i==1)Require(g.interrupts==1 && s.Enemies()[0].health==0 && g.absorbed>30,"Mage failed the caster priority route");
    if(i==2)Require(g.interrupts==1 && g.dealt>89 && s.Enemies()[1].health<100,"Scout did not interrupt and retarget");
    if(i==3)Require(g.absorbed>=50 && g.interrupts==1 && g.taken<=8,"Priest lost the ward response");
    if(i==4)Require(g.cover && protectedHit && g.taken==0 && s.Health()==s.MaxHealth(),"Priest did not complete a protected heal");
    if(i==5)Require(g.dodges && !g.cover && g.absorbed>30,"Open sidestep counted as cover");
    Require(s.Save()==before && s.LeaveGateDrill() && !s.Gate().Active() && s.Save()==before &&
            Distance(s.Player(),start)==0 && !s.VisualEventCount(),"Drill persisted in the campaign");
  }
}
}
int main(){
  GateDrillTests();
  FieldDressing();Pursuit();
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
