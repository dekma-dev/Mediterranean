#include "game/Simulation.h"
#include "tests/PrayerFixture.h"
#include <cmath>
#include <iostream>
#include <set>
#include <stdexcept>

namespace {
using namespace rpg;
void Check(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
void Tick(Simulation& s,float duration,int hz,std::vector<CombatVisualEvent>* events=nullptr){while(duration>1e-6f){const float dt=std::min(duration,1.f/hz);s.Update(dt,{});duration-=dt;
 if(events)for(size_t i=0;i<s.VisualEventCount();++i)events->push_back(s.VisualEvents()[i]);}}
Simulation Hero(bool actors=true){
 Simulation s;Check(s.Load("MEDITERRANEAN 3\n-4 5.2 50 0 3 90\n5 1 1 0\n4\n0 0 0 0\n100 -4 7 0 0 1 3 0 0\n101 4 9 0 0 1 3 0 0\n102 0 12 0 0 1 3 0 0\n"),"Practice fixture");
 auto save=s.Save();const auto at=save.find("PROFILE ");save.replace(at,save.find('\n',at)-at,"PROFILE 3 \"Tester\" 7 0 3");
 if(!actors){const auto player=save.find('\n',save.find("PROFILE "))+1;save.replace(player,save.find('\n',player)-player,"12 -3.8 50 0 3 90");}
 Check(s.Load(save) && s.Class()==ClassId::Priest && s.Level()==10,"Priest veteran");
 if(!actors){Command c;c.selectActor=210;s.Update(.001f,c);Check(s.TargetActor() && s.TargetActor()->id==210,"Persistent training target");return s;}
 for(int i=0;i<3;++i){auto& e=const_cast<Enemy&>(s.Enemies()[i]);e.kind=EnemyKind::Raider;e.rank=20;e.health=e.MaxHealth();e.looted=false;
  e.position=e.home={-4.f+i*2.f,7};e.state=EnemyState::Idle;e.windup=0;e.rooted=100;e.attackCooldown=100;}
 Command c;c.selectActor=100;s.Update(.001f,c);Check(s.TargetActor() && s.TargetActor()->id==100,"Select priest target");return s;
}
void Start(Simulation& s,int ability){Command c;c.ability=ability;s.Update(.001f,c);Check(s.Attacking() && s.AttackAbility()==ability,"Priest action rejected");}
void Cast(Simulation& s,int ability,int hz){Start(s,ability);Tick(s,s.Spell(ability).recovery+.01f,hz);Check(!s.Attacking(),"Priest recovery did not finish");}
void Charge(Simulation& s,int hz){for(int i=0;i<8 && !s.EmpoweredReady();++i){if(s.Cooldown(0)>0)Tick(s,s.Cooldown(0)+.01f,hz);Cast(s,0,hz);}Check(s.EmpoweredReady(),"Faith generation");}
void Area(int hz){
 auto s=Hero();const auto hp=s.Health();const float before=s.Enemies()[0].health,near=s.Enemies()[1].health,far=s.Enemies()[2].health;
 Start(s,8);Tick(s,s.Spell(8).contact-.002f,hz);
 Check(s.Enemies()[0].health==before && s.Barrier()==0,"Consecration rewarded before contact");
 std::vector<CombatVisualEvent> contacts;Tick(s,.004f,hz,&contacts);
 Check(std::abs(before-s.Enemies()[0].health-s.HeavyDamage()*.65f)<.01f,"Consecration primary damage");
 Check(s.Enemies()[1].health<near && s.Enemies()[2].health==far,"Consecration area boundary");
 Check(s.Enemies()[0].exposed>2.9f && s.Enemies()[1].exposed>2.9f && s.Enemies()[2].exposed==0,"Consecration exposure footprint");
 Check(s.Barrier()==18 && s.Health()==hp,"Consecration duplicated or invented recovery");
 int primary=0,secondary=0;for(const auto& e:contacts)if(e.kind==CombatVisualKind::HeavyHit){primary+=e.primary;secondary+=!e.primary;}
 Check(primary==1 && secondary==1,"Area spectacle needs one primary owner");
 auto ascension=Hero();Charge(ascension,hz);const float life=ascension.Health(),reserve=ascension.ClassResource();
 auto missed=ascension;Start(missed,11);const_cast<Enemy&>(missed.Enemies()[0]).position.x+=30;Tick(missed,4,hz);
 Check(missed.Health()==life && missed.Barrier()==0 && missed.ClassResource()==0,"Missed ascension granted recovery or refunded Faith");
 auto cancelled=ascension;Start(cancelled,11);cancelled.StopMovement();Tick(cancelled,4,hz);
 Check(cancelled.Health()==life && cancelled.Barrier()==0 && cancelled.ClassResource()==0 && cancelled.Cooldown(11)>0,"Cancelled ascension replayed rewards");
 const auto nearBefore=ascension.Enemies()[1].health,farBefore=ascension.Enemies()[2].health;
 Start(ascension,11);Check(reserve>0 && ascension.ClassResource()==0,"Ascension spends reserve on commitment");
 Tick(ascension,ascension.Spell(11).contact+.01f,hz);
 Check(std::abs(ascension.Health()-life-30)<.01f && ascension.Barrier()==24,"Area victims duplicated healing or ward");
 Check(ascension.Enemies()[1].health<nearBefore && ascension.Enemies()[2].health==farBefore,"Ascension area boundary");
 // The area fixture intentionally relocates/raises enemy ranks. Save checks
 // use an unmodified campaign and its immortal practice target instead.
 auto persistent=Hero(false);Charge(persistent,hz);Start(persistent,11);Simulation restored;
 Check(restored.Load(persistent.Save()) && restored.Cooldown(11)>0 && !restored.Attacking(),"Load replays ascension or loses cooldown");
 const float restoredHealth=restored.Health();Tick(restored,4,hz);Check(restored.Health()==restoredHealth && restored.Barrier()==0,"Loaded cast granted a delayed reward");
}
void Judgment(int hz){
 auto s=Hero();auto& enemy=const_cast<Enemy&>(s.Enemies()[0]);enemy.exposed=10;
 const float before=enemy.health,life=s.Health();Cast(s,9,hz);
 Check(enemy.exposed==0 && std::abs(before-enemy.health-s.HeavyDamage()*1.60f*1.25f)<.01f,"Judgment did not consume exposure for damage");
 Check(std::abs(s.Health()-life-16)<.01f,"Judgment recovery");
 auto plain=Hero();const float unmarked=plain.Enemies()[0].health;Cast(plain,9,hz);
 Check(std::abs(unmarked-plain.Enemies()[0].health-plain.HeavyDamage()*1.25f)<.01f,"Unmarked judgment invented setup bonus");
 auto miss=Hero();const float missedHealth=miss.Health();Start(miss,9);const_cast<Enemy&>(miss.Enemies()[0]).position.x+=30;Tick(miss,3,hz);
 Check(miss.Health()==missedHealth && miss.ClassResource()==0,"Missed judgment rewarded");
}
void Bell(int hz){
 for(bool protectedCast:{false,true}){auto s=Hero();auto& enemy=const_cast<Enemy&>(s.Enemies()[0]);
  enemy.kind=protectedCast?EnemyKind::Captain:EnemyKind::Wraith;enemy.bossAttack=1;enemy.health=enemy.MaxHealth();enemy.windup=2;
  Check(enemy.Interruptible()!=protectedCast,"Interrupt fixture");Start(s,10);Tick(s,s.Spell(10).contact+.01f,hz);
  Check((enemy.windup>0)==protectedCast && s.ClassResource()==1,"Bell interrupted a protected cast or lost Faith");
  Check(s.Barrier()==(protectedCast?0:24),"Bell ward must require an actual interrupt");
 }
}
void Chains(int hz){
 for(int links:{0,2,3}){auto s=Hero();if(links){Cast(s,0,hz);Cast(s,12,hz);}if(links==3)Cast(s,13,hz);
  const float life=s.Health();Start(s,14);Tick(s,s.Spell(14).contact-.002f,hz);Check(s.Health()==life,"Verdict healed before contact");
  Tick(s,.004f,hz);Check(std::abs(s.Health()-life-8*links)<.01f && s.Barrier()==8*links && s.ChainSteps()==0,"Verdict chain reward/consumption");
 }
 auto benediction=Hero();Command recover;recover.ability=3;benediction.Update(.001f,recover);Tick(benediction,4,hz);
 Check(benediction.DisciplineSeconds()>0,"Benediction fixture");Cast(benediction,12,hz);
 Check(benediction.DisciplineSeconds()>0,"Votive spark consumed reserved Benediction");Cast(benediction,0,hz);
 Check(benediction.DisciplineSeconds()==0,"Radiance stopped consuming Benediction");
}
void PrayerRoutes(int hz) {
 using K=CombatVisualKind;
 constexpr int finalHealth[]{13,52,84,36,13,33,46,36,52,54};
 constexpr int finalWard[]{0,18,0,0,0,18,18,0,18,18};
 constexpr int caught[]{0,39,28,0,0,40,10,0,39,10};
 for(unsigned i=0;i<std::size(prayertest::takes);++i) {
   Simulation s;Check(s.Load(prayertest::Start(i)),"Load priest approach");
   const auto a=prayertest::Approach(i);
   const bool full=i==2 || i==6 || i==9;
   const bool shelter=i==1 || i==8;
   int casts=0,fold=0,broke=0,ready=0,spent=0,hits=0;
   float total=0,healed=0;
   CastFailure failure=CastFailure::None;
   bool buffered=false,layered=false;
   for(int n=0;n<3*hz;++n) {
     s.Update(1.f/hz,prayertest::Input(i,n,hz));
     if(i==7 && n==hz/2){
       Simulation loaded;
       Check(s.PrayerWard() && loaded.Load(s.Save()) && !loaded.PrayerWard() &&
         loaded.Cooldown(3)>0 && !loaded.CastingRecovery(),"Saved a transient prayer");
     }
     buffered|=s.CastingRecovery() && s.QueuedAttack()>=0;
     layered|=s.PrayerWard()==1 && s.Barrier()==19;
     for(unsigned j=0;j<s.VisualEventCount();++j){
       const auto& e=s.VisualEvents()[j];
       if(e.kind==K::Mend){++casts;healed+=e.restored;Check(e.wardGain==10,"Full prayer ward");}
       if(e.kind==K::CastCancelled)failure=e.castFailure;
       if(e.kind==K::PrayerWard){++fold;Check(e.wardGain==(i==7?24:40),"Prayer tier drift");}
       if(e.kind==K::BarrierHit){
         if(shelter)Check(e.prayerContact && e.target==(total==0?a.wolf:a.boar),"Wrong ward attacker");
         total+=e.absorbed;broke+=e.prayerBroken;
       }
       if(e.kind==K::DisciplineReady)++ready;
       if((e.kind==K::Hit || e.kind==K::HeavyHit) && e.primary) {
         Check(e.actor==(hits?a.wolf:a.boar),"Committed prayer follow-up redirected");
         spent+=e.discipline;++hits;
       }
     }
   }
   Check(fold==int(shelter || i==5 || i==7) && casts==int(full) && healed==(full?43:0),"Prayer spent twice or fake healing");
   Check(ready==int(full || shelter || i==5) && ready==spent,"Benediction granted without absorption or spent twice");
   Check(hits==(shelter?2:spent) && buffered==(full || i==3 || i==4),"Priest queue or attack lost");
   Check(failure==(i==0?CastFailure::Damage:i==3?CastFailure::Movement:i==4?CastFailure::Manual:CastFailure::None),"Prayer interruption reason");
   Check(total==caught[i] && broke==int(i==5) && layered==shelter,"Wrong timed layer or overflow");
   Check(s.Health()==finalHealth[i] && s.Barrier()==finalWard[i] && !s.PrayerSeconds() &&
      s.QueuedAttack()<0 && !s.CastingRecovery() && s.Cooldown(3)>0,"Priest route outcome");
 }
}
void PrayerEdges(int hz) {
 Command heal;heal.ability=3;
 auto s=Hero();s.Update(.001f,heal);
 const float duration=s.RecoveryCastDuration();
 Tick(s,duration*.20f,hz);s.Update(.001f,heal);
 Check(s.CastingRecovery() && !s.PrayerWard() && !s.CanFoldPrayer(),"Early repeat spent a prayer");
 for(int tier=0;tier<3;++tier){
   Tick(s,duration*(tier?.25f:.06f),hz);
   auto copy=s;const float hp=s.Health(),cd=s.Cooldown(3);
   Check(copy.PrayerCapacity()==24+8*tier && std::string(copy.AbilityStatus(3))=="READY","Wrong prayer offer");
   copy.Update(.001f,heal);copy.Update(.001f,heal);
   Check(copy.PrayerWard()==24+8*tier && copy.Barrier()==copy.PrayerWard() &&
      copy.Cooldown(3)<cd && copy.Health()==hp && !copy.DisciplineSeconds(),"Folding cast refunded or primed");
   Tick(copy,1.26f,hz);
   Check(!copy.Barrier() && !copy.PrayerSeconds() && !copy.DisciplineSeconds(),"Unused prayer rewarded or leaked");
 }
 Tick(s,duration*(1-s.RecoveryProgress())-.021f,hz);
 Command queue;queue.queueAttack=true;queue.ability=0;
 s.Update(.001f,queue);Check(s.QueuedAttack()==0,"No prayer queue");
 auto changed=s;Command swap;swap.selectActor=101;changed.Update(.04f,swap);
 Check(!changed.Attacking() && changed.QueuedAttack()<0 && changed.Health()>s.Health(),"Retarget fired queued contact");
 auto folded=s;folded.Update(.04f,heal);
 Check(folded.PrayerWard()==40 && folded.QueuedAttack()<0 && !folded.Attacking(),"Late fold kept a reply");
 for(bool healFirst:{false,true}) {
   auto duel=s;
   auto& actor=const_cast<Enemy&>(duel.Enemies()[0]);actor.state=EnemyState::Pursuing;
   actor.facing=3.14159f;actor.attackCooldown=0;actor.windup=healFirst?.032f:.008f;
   actor.rank=1;actor.rooted=0;
   duel.Update(.045f,{});
   bool healEvent=false,blocked=false,interrupted=false;
   for(unsigned j=0;j<duel.VisualEventCount();++j) {
     const auto& e=duel.VisualEvents()[j];
     healEvent|=e.kind==CombatVisualKind::Mend;
     blocked|=e.kind==CombatVisualKind::BarrierHit;
     interrupted|=e.kind==CombatVisualKind::CastCancelled && e.castFailure==CastFailure::Damage;
   }
   Check(healEvent==healFirst && blocked==healFirst && interrupted!=healFirst &&
     duel.Attacking()==healFirst && duel.QueuedAttack()<0,"Sub-frame healing/attack order");
 }
}
void Gates(){
 Simulation fresh;Check(fresh.CreateCharacter(ClassId::Priest,"Tester"),"Fresh priest");
 std::set<std::string> names;for(int spell=8;spell<=14;++spell){names.insert(fresh.Spell(spell).name);
  Check(std::string(fresh.AbilityStatus(spell))!="DISABLED","Priest advanced spell disabled");
  if(spell!=12)Check(std::string(fresh.AbilityStatus(spell)).find("REQUIRES LEVEL")==0,"Priest level gate");}
 Check(names.size()==7,"Priest disciplines share names");
 for(int spell:{8,9,10,11,12,13,14}){auto s=Hero();if(spell==11)Charge(s,60);Start(s,spell);
  Command move;move.movement={.2f,0};s.Update(.03f,move);
  Check(s.Attacking()==(spell==10 || spell>=12),"Priest stationary/mobile rule");}
}
}
int main(){try{Gates();for(int hz:{30,60,120,144,1000}){PrayerRoutes(hz);PrayerEdges(hz);Area(hz);Judgment(hz);Bell(hz);Chains(hz);}
 std::cout<<"PASS: seven Priest disciplines, contact-only recovery, area ownership, real interrupts, Faith, chains, timed wards, twin assaults, movement and load at 30/60/120/144/1000 Hz.\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
