#include "tests/FoundryFixture.h"
#include "tests/IronBellFixture.h"
#include <iostream>
#include <memory>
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
  Check(rune.call.Ready() && !rune.uses,"Missing charge in the campaign");
  Command focus;focus.selectActor=102;s.Update(1.f/hz,focus);
  const auto aim=s.InvocationAim();
  Check(aim.valid && aim.targets==2 && !rune.uses,"Storm did not predict a neighbouring conductor");
  // A fresh selection while a bolt is travelling must not retarget the bolt.
  Command cast;cast.invoke=true;cast.selectActor=102;s.Update(1.f/hz,cast);
  Check(rune.uses==1 && rune.call.pending==3 && rune.call.target==102,"No field cast on captain");
  auto restored=std::make_unique<Simulation>(s);
  Check(restored->Load(s.Save()) && restored->Engraving().kind==Rune::Storm,"In-flight save");
  for(int i=0;i<hz;++i) {
    restored->Update(1.f/hz,{});
    const auto& fresh=restored->Engraving();
    Check(!fresh.call.pending && !fresh.call.stored && !fresh.call.Visible() &&
          !fresh.invoked && !fresh.uses,"Reload repeated a bolt");
  }
  Command again;again.invoke=true;again.selectActor=101;
  s.Update(1.f/hz,again);
  for(int i=0;i<hz && rune.call.pending;++i)s.Update(1.f/hz,{});
  Check(!rune.call.pending && rune.uses==1 && rune.call.count>0 && rune.call.hits[0].actor==102 &&
        rune.invoked>0,"Selection moved a committed impact");
  Check(rune.call.count==3 && rune.call.hits[1].actor!=102 && rune.call.hits[2].actor==102 &&
        rune.invoked>3*rune.call.power,"Storm did not bounce and gain damage");
  Check(s.Load(s.Save()) && rune.kind==Rune::Storm && !rune.bursts && !rune.retort && !rune.glow,
        "Reload carried temporary effects into the world");
  Check(!rune.call.stored && !rune.call.pending && !rune.uses && !rune.invoked,"Invocation survived reload");
}
void CheckInvocationFork(const Simulation& original,int hz) {
  const float dt=1.f/hz;
  auto copy=std::make_unique<Simulation>(original);
  const auto& r=copy->Engraving();
  const auto aim=copy->InvocationAim();
  Check(aim.valid,"Missing invocation footprint");
  const auto prior=copy->Save();
  Command spend;spend.invoke=true;
  copy->Update(dt,spend);
  Check(!copy->InvocationAim().valid && !r.call.Ready() && r.call.pending,"Double spend");
  Check(copy->EnterGateDrill() && !r.call.pending && !r.uses && !r.call.stored &&
        copy->Save()==prior,"Retry retained an active invocation");
  if(r.kind!=Rune::Bastion)return;
  // The priest's attack can heal to full before the first charge. Let a
  // real enemy land a blow before forking the two movement paths.
  *copy=original;
  for(int i=0;i<hz*10 && copy->Health()>copy->MaxHealth()-12;++i)copy->Update(dt,{});
  Check(r.call.Ready() && copy->Health()>0 && copy->Health()<=copy->MaxHealth()-12,"Vigil setup");
  const auto damaged=std::make_unique<Simulation>(*copy);
  // Stay on the seal in one run. Cross its edge before beat two in the other.
  auto recover=[&](bool leave) {
    *copy=*damaged;
    copy->Update(dt,spend);
    const auto p=copy->Player();
    for(int i=0;i<hz*3 && r.call.pending;++i) {
      Command walk;
      if(leave && B::Distance(copy->Player(),p)<4.2f) {
        walk.movement={p.x<B::centre.x?1.f:-1.f,0};walk.sprint=true;
      }
      copy->Update(dt,walk);
    }
    Check(r.call.count==3 && B::Distance(p,r.call.centre)<.001f,"Vigil moved or skipped a beat");
    std::cout<<"Vigil left="<<leave<<" start="<<damaged->Health()<<" end="<<copy->Health()
      <<" distance="<<B::Distance(p,copy->Player())<<" healed="<<r.restored<<"\n";
    return r.restored;
  };
  const float stayed=recover(false),left=recover(true);
  Check(stayed>left && left<=Invocation::Mend(original.MaxHealth()),"Vigil followed the player");
}
void InvokeTrial(const std::string& profile,int hz) {
  Simulation s;
  Check(s.Load(profile) && s.EnterGateDrill(1),"Invocation setup");
  const auto& r=s.Engraving();
  const auto& call=r.call;
  const float dt=1.f/hz;
  int pulses=0,casts=0,invalid=0;
  bool sawWard=false;
  float since=-1,peak=0;
  for(int i=0;i<hz*180 && !s.Gate().Finished();++i) {
    auto c=Act(s);
    const int uses=r.uses;
    const bool active=call.pending>0;
    if(!uses && call.Ready() && !invalid) {
      // Captured input should neither fire a charge nor refresh it.
      c={};c.haltMovement=true;c.invoke=true;
      s.Update(dt,c);
      Check(!r.uses && call.stored>0 && call.stored<Invocation::bank,"Menu invoked rune");
      ++invalid;continue;
    }
    if(!uses && !*s.InvocationStatus())CheckInvocationFork(s,hz);
    if(s.Gate().bell.wave==2 && s.Gate().bell.shields==3 && !sawWard &&
       s.Gate().phase==Phase::Battle && !s.Attacking() && !s.Cooldown(0))
      c.ability=0;
    c.invoke=true; // Deliberately try every frame, including every protected target.
    const bool unready=!call.Ready();
    const auto before=s.Gate().bell.exposedTime;
    s.Update(dt,c);
    Check(s.Gate().bell.exposedTime<=before+dt+.0001f,"Double-counted exposure");
    if(unready || active)Check(r.uses==uses,"Cast without a charge or during a cooldown");
    if(r.uses>uses){since=0;Check(call.cooldown>0,"No lock");}
    if(since>=0)since+=dt;
    for(std::size_t j=0;j<s.VisualEventCount();++j) {
      const auto& e=s.VisualEvents()[j];
      if(e.kind==CombatVisualKind::RuneCast){++casts;Check(e.discharge==r.kind,"Cast identity");}
      if(e.kind==CombatVisualKind::RunePulse) {
        ++pulses;
        Check(e.discharge==r.kind,"Impact identity");
        const float expected=r.kind==Rune::Ember?Invocation::fall:
          r.kind==Rune::Storm?.12f+(call.count-1)*Invocation::bolt:.08f+(call.count-1)*Invocation::beat;
        if(call.count)Check(std::abs(since-expected)<=dt+.001f,"Beat drift");
      }
    }
    if(s.Gate().bell.wardHits)sawWard=true;
    peak=std::max(peak,r.invoked);
  }
  std::cout<<"T "<<int(r.kind)<<" at "<<hz<<" Hz, casts "<<casts<<" pulses "<<pulses
    <<" hits "<<r.contacts<<" damage "<<peak<<" healed "<<r.restored
    <<" shields "<<s.Gate().bell.wardHits<<" exposed "<<s.Gate().bell.exposedTime
    <<" result "<<int(s.Gate().phase)<<"\n";
  Check(invalid && casts>0 && r.uses==casts && r.contacts>0 && pulses>0 && peak>0,"No invocation hit");
  Check(s.Gate().bell.wardHits==1,"A single shielded primary must count exactly once");
  if(r.kind==Rune::Ember)Check(s.Gate().bell.exposedTime>0,"Exposure missing");
  if(r.kind==Rune::Bastion)Check(r.restored>0,"No vigil recovery");
  Check(!call.pending && !call.stored && !call.Visible(),"Finished trial retained a spell");
  Check(s.Gate().phase==Phase::Victory,"Lost a Copper run with invocations");
  // A faster victory legitimately changes the personal best.
  const auto checkpoint=s.Save();
  Check(s.LeaveGateDrill() && !r.uses && !r.contacts && !r.invoked && !r.restored &&
        s.Save()==checkpoint && s.ForgeResources().earned==2,"Invocation leaked into campaign");
}

void Timers() {
  Invocation a;
  a.stored=Invocation::bank;
  a.cooldown=Invocation::lock;
  a.Advance(7.9f);Check(!a.Ready(),"Double cast");
  a.Advance(.2f);Check(a.Ready(),"Buffered charge lost");
  a.Advance(4);Check(!a.Ready(),"Stored charge did not expire");
  RuneState r;r.kind=Rune::Ember;r.uses=1;r.call.stored=5;r.call.pending=1;
  r.ClearChain();Check(r.call.pending && r.call.Ready(),"Ordinary combo reset killed a cast");
  r.EndEncounter();Check(!r.call.pending && !r.call.Ready() && r.uses==1,"Transition lost totals");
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
  for(int rate:{30,60,144})InvokeTrial(engraved,rate);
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
  Rules();Timers();
  Unlock(ClassId::Warrior,Rune::Ember);
  Unlock(ClassId::Mage,Rune::Storm);
  Unlock(ClassId::Scout,Rune::Storm);
  Unlock(ClassId::Priest,Rune::Bastion);
  TemperComparison();
  std::cout<<"PASS Runes\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
