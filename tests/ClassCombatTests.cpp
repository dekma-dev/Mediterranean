#include "tests/AppearanceFixture.h"
#include "tests/EmberFixture.h"
#include "tests/ArrowFixture.h"
#include "game/Simulation.h"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <set>

namespace {
using namespace rpg;
void Check(bool ok,const char* message) {if(!ok) {std::cerr<<message<<'\n';std::exit(1);}}
void Tick(Simulation& s,float seconds,int hz=100,std::vector<CombatVisualEvent>* events=nullptr) {
  while(seconds>1e-6f) {
    const float dt=std::min(seconds,1.f/hz);s.Update(dt,{});seconds-=dt;
    if(events) for(std::size_t n=0;n<s.VisualEventCount();++n) events->push_back(s.VisualEvents()[n]);
  }
}
void Profile(Simulation& s,ClassId id) {
  auto save=s.Save();const auto p=save.find("PROFILE ");
  save.replace(p,save.find('\n',p)-p,"PROFILE "+std::to_string(int(id))+" \"Tester\" 0 0 0");
  Check(s.Load(save),"Class profile fixture");
}
void Duel(Simulation& s,ClassId id) {
  Check(s.Load("MEDITERRANEAN 3\n-4 5.2 50 0 0 0\n2 0 0 0\n0\n0 0 0 0\n"
    "100 -4 7 80 0 0 1 0.65 3.14159\n101 4 9 80 0 0 0 0 0\n102 0 12 120 0 0 0 0 0\n"),"Duel fixture");
  Profile(s,id);Command c;c.nextTarget=true;s.Update(.001f,c);
}
void Cadence() {
  std::set<int> contactTimes;
  for(int id=0;id<int(ClassId::Count);++id) for(int hz:{30,60,144,1000}) for(int ability:{0,1}) {
    Simulation s;Duel(s,ClassId(id));Command c;c.ability=ability;s.Update(.001f,c);
    Check(s.Attacking(),"Accepted class attack");
    const float contact=s.Spell(ability).contact;
    std::vector<CombatVisualEvent> events;
    Tick(s,contact-.002f,hz,&events);Check(s.Enemies()[0].health==80,"Class attack landed early");
    Tick(s,.004f,hz,&events);Check(s.Enemies()[0].health<80,"Class attack missed its contact clock");
    int releases=0,hits=0;
    for(const auto& event:events) {
      if(event.kind==CombatVisualKind::SpellCast || event.kind==CombatVisualKind::Strike || event.kind==CombatVisualKind::HeavyStrike) ++releases;
      else if(event.kind==CombatVisualKind::Hit || event.kind==CombatVisualKind::HeavyHit) ++hits;
      else continue;
      Check(event.school==ClassId(id) && event.heavy==(ability==1) && !event.empowered,"Action effect lost its class/weight snapshot");
      Check(event.source.x==s.Player().x && event.source.z==s.Player().z,"Action effect lost caster position");
    }
    Check(releases==1 && hits==1,"Class attack emitted duplicate or missing release/contact");
    Check(s.ClassResource()==(ability==0?1:0),"Only landed basics generate a reserve");
    contactTimes.insert(int(contact*1000));
    Tick(s,s.Spell(ability).recovery,hz);Check(!s.Attacking(),"Class recovery did not finish");
  }
  Check(contactTimes.size()>=10,"Class cadence collapsed to a shared clock");
}
void Mobility() {
  for(int id=0;id<int(ClassId::Count);++id) for(int hz:{30,60,144,1000}) {
    Simulation s;Check(s.CreateCharacter(ClassId(id),"Tester"),"Mobility hero");
    const auto origin=s.Player();Command c;c.ability=2;
    if(!s.RetreatMobility()) {
      s.Update(.01f,c);Check(!s.Dashing() && s.Cooldown(2)==0,"Melee charge lost target gating");continue;
    }
    const float heading=s.Facing();int starts=0,stops=0;float elapsed=0;
    while(elapsed<s.MobilityDuration()+.02f) {
      const auto before=s.Player();const float dt=1.f/hz;s.Update(dt,elapsed==0?c:Command{});elapsed+=dt;
      Check(s.CanStand(s.Player()),"Retreat penetrated collision");
      Check(std::hypot(before.x-s.Player().x,before.z-s.Player().z)<1.1f,"Retreat teleported");
      for(std::size_t n=0;n<s.VisualEventCount();++n) {
        starts+=s.VisualEvents()[n].kind==CombatVisualKind::DashStart;
        stops+=s.VisualEvents()[n].kind==CombatVisualKind::DashStop;
      }
    }
    Check(starts==1 && stops==1 && !s.Dashing(),"Retreat lifecycle");
    Check(std::abs(s.Facing()-heading)<.00001f && s.Player().z<origin.z,"Retreat turned its back to the threat");
    Check(std::abs(std::hypot(s.Player().x-origin.x,s.Player().z-origin.z)-s.CombatStyleInfo().retreatDistance)<.001f,"Retreat distance depends on refresh rate");
    Simulation loaded;Check(loaded.Load(s.Save()) && !loaded.Dashing(),"Retreat survived save/load");
    Check(s.CreateCharacter(ClassId(id),"Tester"),"Reset escape");s.Update(.01f,c);s.StopMovement();
    const auto stopped=s.Player();Tick(s,.2f,hz);
    Check(s.Player().x==stopped.x && s.Player().z==stopped.z && s.Cooldown(2)>0,"UI cancellation refunded or replayed escape");
  }
  // The southern island boundary must stop, rather than teleport or slide through.
  Simulation wall;Duel(wall,ClassId::Mage);auto save=wall.Save();
  const auto p=save.find('\n',save.find("PROFILE "))+1;
  save.replace(p,save.find('\n',p)-p,"0 "+std::to_string(-WorldMap::halfDepth+1.5f)+" 50 0 0 0");
  Check(wall.Load(save),"Boundary fixture");Command escape;escape.ability=2;wall.Update(.01f,escape);
  Tick(wall,.5f);Check(wall.CanStand(wall.Player()) && wall.Player().z>=-WorldMap::halfDepth+.399f,"Escape crossed island boundary");
}
void ScoutPursuit() {
  using K=CombatVisualKind;
  for(int hz:{30,60,120,144})for(bool correct:{false,true}) {
    const auto run=arrowtest::pursuitRun;
    Simulation s;Check(s.Load(arrowtest::Start(run)),"Pursuit route");
    int hits=0;bool warned=false,adjusted=false;
    for(int n=0;n<hz*3;++n) {
      auto c=arrowtest::Input(run,n,hz);
      if(!correct && c.dodgeSide<0)c.dodgeSide=0;
      s.Update(1.f/hz,c);
      const auto exit=s.ScoutExit();
      if(s.QueuedAttack()==2) {
        Check(exit.visible && !exit.obstructed,"Exit preview missing");
        if(s.DodgeSide()>0 && exit.aim==CastFailure::Range)warned=true;
        if(s.DodgeSide()<0 && exit.aim==CastFailure::None)adjusted=true;
      }
      for(unsigned k=0;k<s.VisualEventCount();++k) {
        const auto& e=s.VisualEvents()[k];
        if(e.kind!=K::Hit && e.kind!=K::HeavyHit)continue;
        constexpr int order[]={0,12,5,0,12};
        Check(hits<5 && e.ability==order[hits] && e.actor==(hits<3?413:414) &&
          e.pinned==(hits==2) && e.discipline==(hits==3),"Wrong target or shot in pursuit");
        ++hits;
      }
    }
    std::cout<<"Pursuit "<<hz<<" corrected "<<correct<<" warned "<<warned<<" adjusted "<<adjusted<<" hits "<<hits<<'\n';
    Check(warned && adjusted==correct && hits==(correct?5:3),"Pursuit range forecast");
  }
}
void ScoutRoutes() {
  using K=CombatVisualKind;
  for(int hz:{30,60,120,144})for(unsigned i=0;i<std::size(arrowtest::runs);++i) {
    const auto& run=arrowtest::runs[i];const auto actors=arrowtest::Approach(i);
    const bool pair=i>=1 && i<=3,cancelled=i==4 || i==6;
    Simulation s;Check(s.Load(arrowtest::Start(i)),"Scout route restore");
    int fired=0,hits=0,cancels=0,dashes=0,ready=0,spent=0,blocked=0;
    float yaw=0;Vec2 origin{},predicted{};bool sawLanding=false;
    for(int n=0;n<hz*3;++n) {
      auto cmd=arrowtest::Input(i,n,hz);
      if(i==5 && s.ProjectileInFlight())cmd.cancelCast=true;
      s.Update(1.f/hz,cmd);
      if(s.Dashing() && !sawLanding) {
        const auto preview=s.ScoutExit();
        Check(preview.visible && preview.obstructed==(i==7),"Collision preview ignored the first wall");
        predicted=preview.end;sawLanding=true;
      }
      if(cmd.ability==2 && i!=7)Check(s.QueuedAttack()==2 && !s.Dashing() &&
        s.DodgeSide()==run.side && s.Cooldown(2)==0,"Disengage spent or lost its side while drawing");
      if(cmd.ability==0 && pair)Check(s.QueuedAttack()==0 && s.Dashing(),"Pursuit press lost on landing");
      for(unsigned k=0;k<s.VisualEventCount();++k) {
        const auto& e=s.VisualEvents()[k];
        if(e.kind==K::SpellCast) {
          Check(e.target==(fired?actors.boar:actors.wolf),"Shot redirected during draw");
          if(!fired){origin=e.position;yaw=e.facing;}
          ++fired;
        } else if(e.kind==K::CastCancelled) {
          ++cancels;Check(e.castFailure==(i==4?CastFailure::Cover:CastFailure::Manual) &&
            e.target==actors.wolf && s.Cooldown(2)==0 && s.QueuedAttack()<0,"Cancelled draw kept a step");
        } else if(e.kind==K::Hit || e.kind==K::HeavyHit) {
          Check(e.actor==(hits?actors.boar:actors.wolf) && e.pinned==(!hits && run.shot==5) &&
            e.discipline==(hits==1),"Wrong arrow, pin or Pursuit receipt");
          if(!hits)Check(std::hypot(e.source.x-origin.x,e.source.z-origin.z)<.001f,"Arrow moved with archer");
          for(const auto& a:s.Combatants())if(a.id==e.actor && e.pinned)
            Check(a.rooted>1.94f && a.rooted<=2,"Root missing on confirmed hit");
          ++hits;
        } else if(e.kind==K::DashStart){++dashes;Check(fired==1,"Dash before loose");}
        else if(e.kind==K::DashImpact)++blocked;
        else if(e.kind==K::DisciplineReady)++ready;
        else if(e.kind==K::DisciplineSpent)++spent;
      }
    }
    Check(fired==hits && hits==(cancelled?0:pair?2:1) && cancels==int(cancelled) &&
      dashes==int(pair || i==7) && blocked==int(i==7) && ready==int(pair) && spent==int(pair) &&
      s.QueuedAttack()<0 && !s.Dashing(),"Missing or duplicate scout outcome");
    if(sawLanding)Check(std::hypot(s.Player().x-predicted.x,s.Player().z-predicted.z)<.002f &&
      !s.ScoutExit().visible,"Step drifted beyond landing mark");
    if(pair) {
      const float x=s.Player().x-origin.x,z=s.Player().z-origin.z;
      Check(std::abs(std::hypot(x,z)-3.8f)<.005f && (x*std::cos(yaw)-z*std::sin(yaw))*run.side>3.24f &&
        s.Health()==s.MaxHealth(),"Wrong landing direction or encounter timing");
    }
    if(i==0)Check(s.Health()==49,"Standing scout should take both attacks");
  }
  // Forced obstruction after release. A vanished victim cannot be rooted
  // and the shot is not transferred to the next selection.
  for(int mode=0;mode<3;++mode) {
    Simulation s;Duel(s,ClassId::Scout);
    auto& victim=const_cast<Enemy&>(s.Enemies()[0]);victim.windup=0;victim.attackCooldown=4;
    Command shoot;shoot.ability=5;s.Update(.001f,shoot);
    for(int n=0;n<100 && !s.ProjectileInFlight();++n)s.Update(.01f,{});
    Check(s.ProjectileInFlight(),"Pin never fired");
    if(mode==0)victim.health=0;
    if(mode==1){victim.position={-4,18};victim.home=victim.position;victim.stunned=1;}
    std::vector<CombatVisualEvent> events;
    Tick(s,.45f,120,&events);int misses=0,hits=0;
    for(const auto& e:events) {
      if(e.kind==K::SpellMiss){++misses;Check(e.castFailure==(mode?CastFailure::Range:CastFailure::Lost),"Arrow miss reason");}
      if(e.kind==K::HeavyHit){++hits;Check(e.pinned,"Pin contact");}
    }
    Check(misses==int(mode!=2) && hits==int(mode==2) && (victim.rooted>0)==(mode==2),"Miss created a pin");
  }
}
void MageRoutes() {
  using K=CombatVisualKind;
  for(int hz:{30,60,120,144}) for(unsigned i=0;i<std::size(embertest::takes);++i) {
    const auto& t=embertest::takes[i];
    Simulation s;Check(s.Load(embertest::Start(i)),"Moving mage fixture");
    int spells=0,cancels=0,dashes=0,hits=0;
    bool queue=false,behindCover=false;Vec2 launch{};float releasedAt=0,flight=0;
    for(int n=0;n<hz*5/2;++n) {
      auto cmd=embertest::Input(i,n,hz);
      if(i==1 && s.ProjectileInFlight())cmd.cancelCast=true; // cannot recall a fired bolt
      s.Update(1.f/hz,cmd);
      if(cmd.selectActor==t.next && t.next)
        Check(s.TargetActor() && s.TargetActor()->id==t.next && s.AttackTargetId()==t.target,"Retarget moved the cast");
      if(s.QueuedAttack()==2) {
        Check(!s.Dashing() && s.Cooldown(2)==0 && s.PreparingProjectile(),"Speculative blink");queue=true;
      }
      for(unsigned j=0;j<s.VisualEventCount();++j) {
        const auto& e=s.VisualEvents()[j];const float moment=float(n+1)/hz-e.elapsed;
        if(e.kind==K::SpellCast) {
          ++spells;launch=e.position;releasedAt=moment;flight=e.flight;
          Check(e.target==t.target && e.ability==t.ability && s.ProjectileInFlight() &&
            std::hypot(launch.x-e.source.x,launch.z-e.source.z)<.0001f,"Release origin or identity mismatch");
        }
        if(e.kind==K::DashStart) {
          Check(spells==1 && s.ProjectileInFlight() && s.Cooldown(2)>0,"Blink bypassed release");
          ++dashes;
        }
        if(e.kind==K::CastCancelled) {
          ++cancels;Check(e.target==t.target && e.ability==t.ability && e.castFailure==
            (i==3?CastFailure::Manual:CastFailure::Cover),"Wrong fizzle reason");
          Check(s.Cooldown(2)==0 && !s.Attacking() && s.QueuedAttack()<0 && s.Cooldown(t.ability)>0,
            "Cancellation spent blink or erased the spell cooldown");
        }
        if(e.kind==K::Hit || e.kind==K::HeavyHit) {
          ++hits;
          Check(spells==1 && e.primary && e.actor==t.target && e.target==t.target &&
            std::abs(moment-releasedAt-flight)<.0001f,"Impact time or victim changed");
          Check(std::hypot(launch.x-e.source.x,launch.z-e.source.z)<.0001f,"Fired bolt followed the player");
          behindCover=!s.Map().CanTravel(s.Player(),e.position,.05f);
        }
      }
    }
    const bool cancelled=i==3 || i==4;
    Check(spells==int(!cancelled) && hits==spells && cancels==int(cancelled) && queue==(i==1 || i==3) &&
      dashes==int(i==1 || i==6) && s.QueuedAttack()<0 && !s.ProjectileInFlight(),"Missing or duplicate mage event");
    if(i==0 || i==1)Check(s.Health()==(i==1?80:39),"Wrong damage after dodging the pair");
    if(i==5)Check(behindCover,"Cover pair no longer tests the release origin");
  }
  for(int mode=0;mode<5;++mode) {
    Simulation s;Duel(s,ClassId::Mage);Command fire;fire.ability=0;
    auto& victim=const_cast<Enemy&>(s.Enemies()[0]);victim.windup=0;victim.attackCooldown=1;
    s.Update(.001f,fire);
    for(int n=0;n<50 && !s.ProjectileInFlight();++n)s.Update(.01f,{});
    Check(s.ProjectileInFlight(),"No in-flight fixture");
    if(mode==0){Simulation restored;Check(restored.Load(s.Save()),"Active mage snapshot invalid");
      Check(!restored.ProjectileInFlight() &&
      !restored.Attacking() && !restored.CanEvadeAfterRelease(),"Save resurrected a projectile");continue;}
    if(mode==1)victim.health=0;
    if(mode==2){victim.position={-4,18};victim.home=victim.position;victim.rooted=1;}
    int hits=0,misses=0;
    for(int n=0;n<35;++n) {
      Command c;c.haltMovement=mode==3;c.cancelCast=mode==4;
      s.Update(.01f,c);
      for(unsigned k=0;k<s.VisualEventCount();++k){
        const auto& e=s.VisualEvents()[k];
        if(e.kind==K::Hit)++hits;
        if(e.kind==K::SpellMiss) {
          ++misses;Check(e.target==100 && e.castFailure==(mode==1?CastFailure::Lost:CastFailure::Range),
            "Missed bolt got the wrong reason");
        }
      }
    }
    Check(hits==(mode>=3) && misses==(mode<=2) && s.ClassResource()==hits,"Miss granted embers or input recalled bolt");
  }
}
void Preparation() {
  for(auto id:{ClassId::Scout,ClassId::Mage,ClassId::Engineer,ClassId::Priest,ClassId::Necromancer,ClassId::Psionic}) {
    Simulation s;Duel(s,id);Command heavy;heavy.ability=1;s.Update(.001f,heavy);
    Command move;move.movement={1,0};s.Update(.01f,move);
    Check(!s.Attacking() && s.Cooldown(1)>0 && s.Enemies()[0].health==80,"Moving preparation was not cancelled");
    Duel(s,id);s.Update(.001f,heavy);const float release=combat::StrokeStart(true)/ClassAttackRate(id,true);
    Tick(s,release+.002f);s.Update(.001f,move);
    Check(s.Attacking(),"Movement recalled a released projectile");Tick(s,s.Spell(1).contact);
    Check(s.Enemies()[0].health<80,"Released projectile lost damage");
    Duel(s,id);s.Update(.05f,move);heavy.movement={1,0};s.Update(.01f,heavy);
    Check(!s.Attacking() && s.Cooldown(1)==0,"Moving heavy spent cooldown on rejection");
    Duel(s,id);Command basic;basic.movement={1,0};basic.ability=0;s.Update(.01f,basic);
    Check(s.Attacking(),"Mobile basic attack was locked by heavy preparation rules");
  }
}
void Reserves() {
  for(int hz:{30,60,144,1000}) for(int i=0;i<int(ClassId::Count);++i) {
    const auto id=ClassId(i);Simulation s;
    Check(s.Load("MEDITERRANEAN 3\n12 -3.8 50 0 3 90\n5 1 1 0\n4\n0 0 0 0\n"
      "100 -4 7 0 0 1 3 0 0\n101 4 9 0 0 1 3 0 0\n102 0 12 0 0 1 3 0 0\n"),"Reserve training fixture");
    Profile(s,id);Command equip;equip.inventory={InventoryAction::Equip,s.Items().Find(Item::Starter),int(GearSlot::Weapon),Item::Starter};s.Update(.001f,equip);
    Command train;train.interact=true;s.Update(.001f,train);Check(s.Sparring(),"Reserve trainer");
    for(int hit=0;hit<s.CombatStyleInfo().capacity;++hit) {
      Command basic;basic.ability=0;s.Update(.001f,basic);Tick(s,std::max(1.f,s.Spell(0).recovery+.01f),hz);
      Check(s.ClassResource()==hit+1,"Landed basic did not build resource exactly once");
    }
    Check(s.EmpoweredReady(),"Full reserve not advertised");
    Simulation loaded;Check(loaded.Load(s.Save()) && loaded.ClassResource()==0 && loaded.Barrier()==0,"Transient reserves duplicated across load");
    auto cancelled=s;Command cancelHeavy;cancelHeavy.ability=1;cancelled.Update(.001f,cancelHeavy);cancelled.StopMovement();
    Check(cancelled.ClassResource()==0 && cancelled.Cooldown(1)>0,"Cancellation refunded a spent reserve");
    const float victimBefore=s.SparringOpponent().health;
    Command heavy;heavy.ability=1;s.Update(.001f,heavy);
    Check(s.EmpoweredAttack() && s.ClassResource()==0,"Heavy did not commit/spend full reserve");
    std::vector<CombatVisualEvent> empoweredEvents;
    Tick(s,s.Spell(1).contact+.001f,hz,&empoweredEvents);
    bool empoweredContact=false;
    for(const auto& event:empoweredEvents) if(event.kind==CombatVisualKind::HeavyHit) {
      Check(event.empowered && event.heavy && event.school==id,"Payoff effect lost committed reserve");empoweredContact=true;
    }
    Check(empoweredContact,"Missing payoff contact event");
    const auto& target=s.SparringOpponent();Check(target.health<victimBefore,"Empowered heavy did not land");
    if(id==ClassId::Paladin) Check(s.Barrier()>0,"Paladin barrier missing");
    if(id==ClassId::Priest) Check(s.Barrier()>0 && s.Health()>40,"Priest healing/ward missing");
    if(id==ClassId::Scout) Check(target.snared>2.9f,"Scout snare missing");
    if(id==ClassId::Druid) Check(target.rooted>1.9f,"Druid root missing");
    if(id==ClassId::Psionic) Check(target.stunned>1.9f && target.windup==0,"Psionic stun missing");
    if(id==ClassId::Engineer) Check(target.exposed>4.9f,"Engineer exposure missing");
    if(id==ClassId::Mage) Check(victimBefore-target.health>=std::min(victimBefore,s.HeavyDamage()+35),"Mage empowered burst missing");
    if(id==ClassId::Warrior) Check(victimBefore-target.health>=std::min(victimBefore,s.HeavyDamage()+23.9f),"Warrior empowered damage missing");
    if(id==ClassId::Bard) Check(s.Cooldown(0)==0 && s.Health()>40,"Bard cadence/healing missing");
    if(id==ClassId::Necromancer) Check(s.Health()>65,"Necromancer empowered drain missing");
    if(id==ClassId::Demonologist) Check(s.Health()>35,"Demonologist empowered recovery missing");
    if(id==ClassId::Paladin || id==ClassId::Priest) {
      s.StopMovement();const float stronger=s.Barrier();Command heal;heal.ability=3;s.Update(.001f,heal);
      Check(s.Cooldown(3)>0 && s.Barrier()==stronger,"Recovery stacked or weakened an existing empowered ward");
      const float ward=s.Barrier(),health=s.Health();
      for(int tick=0;tick<hz*4 && s.Barrier()==ward;++tick) s.Update(1.f/hz,{});
      Check(s.Barrier()<ward && s.Health()>=health && !s.DamagedThisUpdate(),"Barrier did not absorb a real enemy hit");
      int wardHits=0;for(std::size_t n=0;n<s.VisualEventCount();++n) wardHits+=s.VisualEvents()[n].kind==CombatVisualKind::BarrierHit;
      Check(wardHits==1,"Absorbed hit must produce exactly one barrier ripple");
      bool absorb=false;for(const auto& f:s.Feedback()) absorb|=f.kind==FeedbackKind::Absorb;
      Check(absorb,"Absorption feedback missing");
    }
    if(id==ClassId::Psionic) {
      const auto position=target.position;const float health=s.Health();Tick(s,1.5f,hz);
      Check(target.position.x==position.x && target.position.z==position.z && s.Health()==health && target.windup==0,"Stun did not stop movement and attacks");
      Tick(s,.6f,hz);Check(target.stunned==0,"Stun outlived its duration");
    }
    if(id==ClassId::Druid) {
      const auto position=target.position;Command step;step.movement={1,0};
      for(int n=0;n<hz/2;++n) s.Update(1.f/hz,step);
      Check(target.position.x==position.x && target.position.z==position.z,"Root did not prevent pursuit");
      Tick(s,1.6f,hz);Check(target.rooted==0,"Root outlived its duration");
    }
    if(id==ClassId::Scout) {Tick(s,3.1f,hz);Check(target.snared==0,"Snare outlived its duration");}
    if(id==ClassId::Engineer) {
      Tick(s,s.Spell(1).recovery,hz);const float hp=target.health;
      Command basic;basic.ability=0;s.Update(.001f,basic);Tick(s,s.Spell(0).contact+.001f,hz);
      Check(std::abs(hp-target.health-std::min(hp,s.StrikeDamage()*1.25f))<.001f,"Exposure did not amplify actual damage");
    }
    Tick(s,.1f);Check(s.ClassResource()==(id==ClassId::Engineer?1:0),"Heavy incorrectly generated basic resource");
    Command restart;restart.restart=true;s.Update(.01f,restart);
    Check(s.ClassResource()==0 && s.Barrier()==0 && !s.Attacking(),"Reset kept combat reserves");
  }
  Simulation miss;Duel(miss,ClassId::Mage);Command attack;attack.ability=0;miss.Update(.001f,attack);
  miss.StopMovement();Tick(miss,.5f);Check(miss.ClassResource()==0,"Cancelled basic generated resource");
}
}
void Recovery() {
  for(int id=0;id<int(rpg::ClassId::Count);++id) for(int hz:{30,60,144}) {
    rpg::Simulation s;Duel(s,rpg::ClassId(id));
    auto save=s.Save();const auto line=save.find('\n',save.find('\n')+1)+1;
    save.replace(line,save.find('\n',line)-line,"0 -10 50 0 0 0");
    Check(s.Load(save),"Safe recovery fixture");
    const float initial=s.Health(),cast=ClassRecoveryCast(s.Class());
    const float expected=ClassHealer(s.Class())?std::min(s.MaxHealth(),initial+s.MendHealingNow()):initial-ClassRecoveryCost(s.Class());
    rpg::Command heal;heal.ability=3;s.Update(.001f,heal);
    if(cast>0) {
      Check(s.CastingRecovery() && s.Health()==initial,"Healing must wait for cast completion");
      Tick(s,cast-.01f,hz);Check(s.CastingRecovery() && s.Health()==initial,"Cast completed early");
      Tick(s,.02f,hz);
    }
    Check(std::abs(s.Health()-expected)<.001f && s.Barrier()==ClassRecoveryBarrier(s.Class()),"Class recovery health/ward contract");
    Check(s.Load(save),"Interruption fixture");
    s.Update(.001f,heal);const float before=s.Health();
    Command move;move.movement={1,0};s.Update(.01f,move);Tick(s,cast+.1f,hz);
    if(cast>0) Check(!s.CastingRecovery() && s.Health()==before && s.Barrier()==0,"Movement must cancel unfinished recovery");
    Check(s.Load(save),"Menu interruption fixture");s.Update(.001f,heal);
    Command menu;menu.haltMovement=true;s.Update(.01f,menu);Tick(s,cast+.1f,hz);
    if(cast>0) Check(!s.CastingRecovery() && s.Health()==initial,"Escape cannot complete a pending heal");
    Check(s.Load(s.Save()) && !s.CastingRecovery() && s.Barrier()==0,"Transient recovery state survived load");
  }
}
void DefensiveIdentity() {
  {
    Simulation s;Duel(s,ClassId::Priest);
    auto& attacker=const_cast<Enemy&>(s.Enemies()[0]);attacker.windup=.001f;
    Command heal;heal.ability=3;s.Update(.01f,heal);
    Check(s.DamagedThisUpdate() && !s.CastingRecovery(),"Damage on the starting frame must interrupt healing");
  }
  for(int hz:{30,60,144}) for(auto id:{ClassId::Warrior,ClassId::Scout,ClassId::Mage,ClassId::Priest}) {
    Simulation s;Duel(s,id);const float health=s.Health();Command guard;guard.ability=3;s.Update(.001f,guard);
    std::vector<CombatVisualEvent> defenseEvents;Tick(s,.7f,hz,&defenseEvents);
    if(id==ClassId::Priest) Check(!s.CastingRecovery() && s.Health()<health,"Enemy damage must interrupt healing before completion");
    else Check(s.Health()==health,"Class defense must prevent the first attack");
    if(id==ClassId::Warrior) Check(s.ClassResource()==1,"Blocking must generate Rage");
    if(id==ClassId::Mage) Check(s.Enemies()[0].snared>1.8f,"Frost ward must slow the attacker");
    if(id==ClassId::Scout) {
      Check(s.EvasionSeconds()==0 && s.Barrier()==0,"Scout evasion is consumed by one hit, not a barrier");
      bool evaded=false;
      for(const auto& event:defenseEvents)if(event.kind==CombatVisualKind::BarrierHit)evaded=event.evaded;
      Check(evaded,"Confirmed evasion has no distinct presentation receipt");
      Tick(s,2.5f,hz);Check(s.Health()<health,"Evasion cannot suppress later hits");
    }
  }
}
void BufferedAttacks() {
  // Input is accepted after timers tick, just like a fresh attack. Do not age
  // a newly created queue by that same frame again. A ready action also wins
  // when its readiness and queue deadline fall within the same coarse frame.
  for(auto id:{ClassId::Warrior,ClassId::Scout,ClassId::Mage,ClassId::Priest}) {
    Simulation s;Duel(s,id);auto& target=const_cast<Enemy&>(s.Enemies()[0]);
    target.windup=0;target.attackCooldown=100;target.rooted=100;target.health=target.MaxHealth();
    Command input;input.ability=0;s.Update(.001f,input);
    const float delay=id==ClassId::Warrior || id==ClassId::Scout?s.Cooldown(0)-.255f:s.Spell(0).recovery-.215f;
    Tick(s,delay,1000);target.health=target.MaxHealth();
    input.queueAttack=true;s.Update(.05f,input);
    Check(s.QueuedAttack()==0,"Boundary input did not enter the offensive queue");
    bool started=false;
    for(int frame=0;frame<6;++frame){s.Update(.05f,{});started|=s.QueuedAttack()<0 && s.Attacking() && s.AttackSeconds()<.06f;}
    Check(started,"Accepted queued attack was lost at its cooldown/deadline boundary");
  }
  // Queue a technique during the final recovery of an accepted basic. It must
  // retain its target, spend nothing early and revalidate range at execution.
  for(auto id:{ClassId::Warrior,ClassId::Mage,ClassId::Scout,ClassId::Priest})for(int hz:{30,60,144,1000})for(bool leaveRange:{false,true}) {
    Simulation s;Duel(s,id);auto& target=const_cast<Enemy&>(s.Enemies()[0]);target.windup=0;target.attackCooldown=10;
    Command input;input.ability=0;s.Update(.001f,input);
    for(int n=0;n<2000 && !s.CanBufferAttack(5);++n)s.Update(1.f/hz,{});
    Check(s.Attacking() && s.CanBufferAttack(5),"Technique buffer never opened during basic recovery");
    Check(!s.CanBufferAttack(2) && !s.CanBufferAttack(3) && !s.CanBufferAttack(4) && !s.CanBufferAttack(6),"Mobility, healing, potion or uncharged reserve entered offensive queue");
    const int reserve=s.ClassResource();input.ability=5;input.queueAttack=true;s.Update(.001f,input);
    Check(s.QueuedAttack()==5 && s.Cooldown(5)==0 && s.ClassResource()==reserve,"Queue spent cooldown or reserve before execution");
    if(leaveRange){target.position=target.home={40,40};target.state=EnemyState::Idle;}
    Tick(s,.24f,hz);
    Check(s.QueuedAttack()==-1,"Technique did not leave buffer");
    if(leaveRange)Check(s.Cooldown(5)==0,"Out-of-range buffered action spent cooldown");
    else Check(s.Attacking() && s.AttackAbility()==5 && s.Cooldown(5)>0,"Buffered technique did not execute");
  }
  for(int hz:{30,60,144,1000}) {
    Simulation s;Duel(s,ClassId::Warrior);
    auto& target=const_cast<Enemy&>(s.Enemies()[0]);target.windup=0;target.attackCooldown=10;
    Command attack;attack.ability=0;s.Update(.001f,attack);Tick(s,.73f,hz);
    Check(s.CanBufferAttack(0),"Near-ready basic must be bufferable");
    const float hp=target.health;const int resource=s.ClassResource();attack.queueAttack=true;s.Update(.001f,attack);
    Check(s.QueuedAttack()==0 && target.health==hp && s.ClassResource()==resource,"Queue must not hit or grant a resource");
    const float heldCooldown=target.attackCooldown;target.attackCooldown=std::min(target.attackCooldown,target.AttackInterval());
    const auto saved=s.Save();target.attackCooldown=heldCooldown;
    Simulation copy;Check(copy.Load(saved) && copy.QueuedAttack()==-1,"Queue must not survive save/load");
    Tick(s,.19f,hz);Check(s.Attacking() && s.QueuedAttack()==-1,"Buffered basic did not start after cooldown");
    Tick(s,.25f,hz);Check(target.health<hp && s.ClassResource()==resource+1,"Buffered attack must land once");
    Tick(s,.55f,hz);s.Update(.001f,attack);Check(s.QueuedAttack()==0,"Second queue fixture");
    Command menu;menu.haltMovement=true;s.Update(.01f,menu);Tick(s,.3f,hz);
    Check(s.QueuedAttack()==-1 && !s.Attacking(),"Menu must cancel queued actions");
    s.Update(.001f,attack);Tick(s,.73f,hz);s.Update(.001f,attack);
    Check(s.QueuedAttack()==0,"Target-change queue fixture");
    Command change;change.nextTarget=true;s.Update(.001f,change);
    Check(s.QueuedAttack()==-1,"Changing target must not redirect a buffered attack");
  }
}
void Techniques() {
  std::set<std::string> names;
  for(int id=0;id<int(ClassId::Count);++id) for(int hz:{30,60,144,1000}) {
    Simulation s;Duel(s,ClassId(id));
    auto& enemy=const_cast<Enemy&>(s.Enemies()[0]);enemy.windup=0;enemy.attackCooldown=1.4f;
    const float before=enemy.health,health=s.Health();
    names.insert(s.Spell(5).name);
    Command c;c.ability=5;s.Update(.001f,c);
    Check(s.Attacking() && s.Cooldown(5)>11,"Technique must commit with its own cooldown");
    Check(enemy.health==before,"Technique cannot damage on commitment");
    Simulation saved;Check(saved.Load(s.Save()) && saved.Cooldown(5)==s.Cooldown(5) && !saved.Attacking(),"Technique cooldown must persist without replaying contact");
    Tick(s,s.Spell(5).contact-.002f,hz);Check(enemy.health==before,"Technique contact too early");
    Tick(s,.004f,hz);Check(enemy.health<before,"Technique failed to land");
    if(id==int(ClassId::Warrior) || id==int(ClassId::Mage)) Check(enemy.snared>2.9f,"Technique slow missing");
    if(id==int(ClassId::Scout) || id==int(ClassId::Druid)) Check(enemy.rooted>1.9f,"Technique root missing");
    if(id==int(ClassId::Paladin)) Check(s.Barrier()==24,"Seal ward missing");
    if(id==int(ClassId::Psionic)) Check(enemy.stunned>1.4f,"Mental stun missing");
    if(id==int(ClassId::Bard) || id==int(ClassId::Engineer)) Check(enemy.exposed>3.9f,"Exposure missing");
    if(id==int(ClassId::Priest) || id==int(ClassId::Necromancer)) Check(s.Health()>health,"Contact recovery missing");
    if(id==int(ClassId::Demonologist)) Check(s.Health()==health-6,"Sacrifice must happen once");
    const float landed=enemy.health;Tick(s,.15f,hz);Check(enemy.health==landed,"Technique repeated contact");
    Simulation cancelled;Duel(cancelled,ClassId(id));cancelled.Update(.001f,c);Command stop;stop.haltMovement=true;cancelled.Update(.001f,stop);Tick(cancelled,.8f,hz);
    Check(cancelled.Enemies()[0].health==80,"Cancelled technique must not hit");
  }
  Simulation baseline;
  auto legacy=baseline.Save();legacy.erase(legacy.find("TECHNIQUE "));legacy.replace(14,legacy.find('\n')-14,"14");LegacyAppearance(legacy);
  Check(baseline.Load(legacy) && baseline.Cooldown(5)==0,"Version 14 must acquire a ready technique");
  const auto stable=baseline.Save();
  for(const char* value:{"-1","13","nan","inf"}) {
    auto bad=stable;const auto at=bad.find("TECHNIQUE ");bad.replace(at,bad.find('\n',at)-at,std::string("TECHNIQUE ")+value);
    Check(!baseline.Load(bad) && baseline.Save()==stable,"Invalid technique cooldown must reject atomically");
  }
  for(auto id:{ClassId::Scout,ClassId::Mage,ClassId::Engineer}) {
    Simulation s;Duel(s,id);Command c;c.ability=5;s.Update(.001f,c);c={};c.movement={1,0};s.Update(.01f,c);
    Check(!s.Attacking() && s.Cooldown(5)>0,"Planted technique must cancel on movement without refund");
    Tick(s,.8f);Check(s.Enemies()[0].health==80,"Interrupted technique cannot damage later");
  }
  Check(names.size()==unsigned(ClassId::Count),"Technique names must be class-specific");
}
void Signatures() {
  std::set<std::string> names;
  for(int id=0;id<int(ClassId::Count);++id) for(int hz:{30,144,1000}) {
    Simulation s;Duel(s,ClassId(id));Command cast;cast.ability=6;
    s.Update(.001f,cast);
    Check(!s.Attacking() && s.Cooldown(6)==0 && std::string(s.AbilityStatus(6))=="LOW RESERVE","Unfunded signature accepted");
    auto& enemy=const_cast<Enemy&>(s.Enemies()[0]);
    for(int hit=0;hit<s.CombatStyleInfo().capacity;++hit) {
      enemy.health=80;enemy.windup=0;enemy.attackCooldown=100;
      Command basic;basic.ability=0;s.Update(.001f,basic);
      Tick(s,std::max(s.Spell(0).recovery,s.AbilityCooldown(0))+.02f,hz);
    }
    Check(s.EmpoweredReady(),"Signature reserve setup");
    enemy.health=80;enemy.windup=0;enemy.attackCooldown=100;
    auto invalid=s;const_cast<Enemy&>(invalid.Enemies()[0]).position={50,50};invalid.Update(.001f,cast);
    Check(!invalid.Attacking() && invalid.EmpoweredReady() && invalid.Cooldown(6)==0,"Out-of-range signature spent reserve");
    names.insert(s.Spell(6).name);
    auto cancel=s;cancel.Update(.001f,cast);cancel.StopMovement();Tick(cancel,4,hz);
    Check(cancel.ClassResource()==0 && cancel.Cooldown(6)>0 && cancel.Enemies()[0].health==80,"Cancelled signature refunded or hit later");
    const float before=enemy.health;
    if(ClassId(id)==ClassId::Mage) enemy.rooted=2;
    s.Update(.001f,cast);
    Check(s.SignatureAttack() && s.Cooldown(6)>17 && s.ClassResource()==0,"Signature commitment failed");
    enemy.attackCooldown=1.4f;
    Simulation loaded;Check(loaded.Load(s.Save()) && loaded.Cooldown(6)==s.Cooldown(6) && !loaded.Attacking(),"Signature save replayed contact or lost cooldown");
    enemy.attackCooldown=100;
    std::vector<CombatVisualEvent> events;
    Tick(s,s.Spell(6).contact-.002f,hz,&events);Check(enemy.health==before,"Signature damaged before contact");
    Tick(s,.004f,hz,&events);Check(enemy.health<before,"Signature contact missing");
    int hits=0;for(const auto& e:events) if(e.kind==CombatVisualKind::HeavyHit) {++hits;Check(e.signature && !e.technique,"Signature event identity lost");}
    Check(hits==1,"Signature duplicated contact");
    if(ClassId(id)==ClassId::Mage) Check(enemy.rooted==0 && before-enemy.health>=std::min(before,s.HeavyDamage()*2.2f)-.01f,"Glacial shatter failed to consume control for burst");
    if(ClassId(id)==ClassId::Paladin) Check(s.Barrier()==40,"Dawn verdict ward");
    if(ClassId(id)==ClassId::Priest) Check(s.Barrier()==10,"Sanctuary ward");
    if(ClassId(id)==ClassId::Druid) Check(enemy.rooted>3.9f && enemy.snared>5.9f,"Wild judgement control");
    if(ClassId(id)==ClassId::Psionic) Check(enemy.stunned>2.4f,"Mind prison stun");
    if(ClassId(id)==ClassId::Engineer) Check(enemy.exposed>7.9f,"Overload exposure");
    if(ClassId(id)==ClassId::Demonologist) Check(s.Barrier()==25,"Infernal bargain ward");
  }
  Check(names.size()==unsigned(ClassId::Count),"Signatures lack distinct class names");
  Simulation s;const auto stable=s.Save();auto legacy=stable;legacy.erase(legacy.find("SIGNATURE "));legacy.replace(14,legacy.find('\n')-14,"15");LegacyAppearance(legacy);
  Check(s.Load(legacy) && s.Cooldown(6)==0,"Version 15 signature migration");
  for(const char* value:{"-1","19","nan","inf",""}) {
    auto bad=stable;const auto at=bad.find("SIGNATURE ");bad.replace(at,bad.find('\n',at)-at,std::string("SIGNATURE ")+value);
    Check(!s.Load(bad) && s.Save()==stable,"Malformed signature cooldown did not reject atomically");
  }
}
void Openings() {
  std::set<std::string> names;
  for(int id=0;id<int(ClassId::Count);++id) for(int hz:{30,60,144,1000}) {
    Simulation s;Duel(s,ClassId(id));
    auto& enemy=const_cast<Enemy&>(s.Enemies()[0]);enemy.windup=0;enemy.attackCooldown=1.4f;
    names.insert(s.Spell(7).name);
    Command c;c.ability=7;s.Update(.001f,c);
    Check(s.OpeningAttack() && !s.HeavyAttack() && s.Cooldown(7)>7.9f,"Setup cast or basic clock missing");
    Check(enemy.health==80 && s.ClassResource()==0,"Setup rewards granted before contact");
    Simulation loaded;Check(loaded.Load(s.Save()) && loaded.Cooldown(7)==s.Cooldown(7) && !loaded.Attacking(),"Setup save replay/lost cooldown");
    std::vector<CombatVisualEvent> events;
    Tick(s,s.Spell(7).contact-.002f,hz,&events);Check(enemy.health==80,"Setup attack landed early");
    Tick(s,.004f,hz,&events);Check(enemy.health<80,"Setup contact missing");
    Check(s.ClassResource()==(ClassId(id)==ClassId::Priest || ClassId(id)==ClassId::Mage?2:1),"Setup reserve gain incorrect");
    int contacts=0;for(const auto& e:events) if(e.kind==CombatVisualKind::Hit) {++contacts;Check(e.opening && !e.heavy && !e.signature,"Setup effect identity lost");}
    Check(contacts==1,"Setup contact duplicated");
    if(ClassId(id)==ClassId::Warrior) Check(enemy.exposed>2.9f,"Rending cut exposure missing");
    if(ClassId(id)==ClassId::Paladin) Check(s.Barrier()==12,"Oath strike ward missing");
    if(ClassId(id)==ClassId::Scout || ClassId(id)==ClassId::Engineer) Check(enemy.snared>1.9f,"Setup slow missing");
    if(ClassId(id)==ClassId::Druid) Check(enemy.rooted>.9f,"Thorn dart root missing");
    if(ClassId(id)==ClassId::Necromancer) Check(s.Barrier()>0,"Grave touch ward missing");
    const float after=enemy.health;Tick(s,.1f,hz);Check(enemy.health==after,"Setup contact repeated later");
    Simulation cancelled;Duel(cancelled,ClassId(id));cancelled.Update(.001f,c);cancelled.StopMovement();Tick(cancelled,1,hz);
    Check(cancelled.ClassResource()==0 && cancelled.Enemies()[0].health==80 && cancelled.Cooldown(7)>0,"Cancelled setup rewarded/refunded");
  }
  for(auto id:{ClassId::Scout,ClassId::Mage,ClassId::Engineer}) {
    Simulation s;Duel(s,id);Command c;c.ability=7;c.movement={1,0};s.Update(.01f,c);
    Check(s.OpeningAttack(),"Mobile setup incorrectly requires planted heavy stance");
    c.ability=-1;s.Update(.01f,c);Check(s.OpeningAttack(),"Moving cancelled mobile setup");
  }
  Check(names.size()==unsigned(ClassId::Count),"Setup names must differ by class");
  Simulation s;const auto stable=s.Save();auto legacy=stable;legacy.erase(legacy.find("OPENING "));legacy.replace(14,legacy.find('\n')-14,"16");LegacyAppearance(legacy);
  Check(s.Load(legacy) && s.Cooldown(7)==0,"Version 16 setup migration");
  for(const char* v:{"-1","9","nan","inf",""}) {
    auto bad=stable;const auto at=bad.find("OPENING ");bad.replace(at,bad.find('\n',at)-at,std::string("OPENING ")+v);
    Check(!s.Load(bad) && s.Save()==stable,"Invalid setup cooldown must reject atomically");
  }
}
int main() {MageRoutes();ScoutRoutes();ScoutPursuit();Cadence();Mobility();Preparation();Reserves();Recovery();DefensiveIdentity();BufferedAttacks();Techniques();Signatures();Openings();std::cout<<"PASS: class clocks, retreat collision, casting movement, empowered combat, recovery wards and buffered input.\n";}
