#include "game/Simulation.h"
#include <algorithm>
#include <istream>
#include <ostream>

namespace rpg {
void BellRecords::Write(std::ostream& out)const {
  if(best[0])out<<"TRIALS "<<best[0]<<' '<<best[1]<<' '<<best[2]<<' '<<(clean&7)<<'\n';
  if(best[3])out<<"CHOIR "<<best[3]<<' '<<((clean>>3)|(duet?2u:0u))<<'\n';
}
bool BellRecords::Read(std::istream& in) {
  in>>std::ws;
  if(in.peek()!='T')return true;
  std::string tag;
  if(!(in>>tag) || tag!="TRIALS" || !(in>>best[0]>>best[1]>>best[2]>>clean) || !best[0] || clean>7)return false;
  for(int i=0;i<3;++i) {
    if(!best[i]){if(clean&(1u<<i))return false;continue;}
    if(!Open(i+1) || best[i]<60 || best[i]>int(IronBell::Limit(i+1)*10))return false;
  }
  if((in>>std::ws).peek()=='C') {
    unsigned flags=0;
    if(!(in>>tag>>best[3]>>flags) || tag!="CHOIR" || flags>3 ||
       best[3]<180 || best[3]>int(IronBell::Limit(choir)*10))return false;
    clean|=(flags&1u)<<3;
    duet=(flags&2u)!=0;
  }
  return true;
}

const char* IronBell::LessonName()const {
  if(lesson==Lesson::Duet)return "Duet rehearsal";
  if(lesson==Lesson::Prisms)return "Crystal rehearsal";
  return "Echo rehearsal";
}

const char* IronBell::DuetReport()const {
  switch(outcome) {
    case InvocationResult::Both:return "One invocation struck both cantors.";
    case InvocationResult::Flying:return "The invocation is still in flight.";
    case InvocationResult::Empty:return "No cantor was hit. Wait for them to close in.";
    case InvocationResult::Moved:return "Two in range at cast. Only one was hit.";
    case InvocationResult::Single:return "One hit. Wait for two targets on T.";
    default:return "No invocation. Charge a rune and press T.";
  }
}

// A suggested destination for the two movement lessons. Never steers the
// character. Both the ground marker and the minimap consume this exact point.
bool IronBell::Guide(Vec2 p,Vec2& to)const {
  if(lesson==Lesson::Echo && beat==Beat::Exposed) {
    const auto direction=chords[cycle%3];
    to={centre.x+3.5f*direction.x,centre.z+3.5f*direction.z};
    return true;
  }
  if(!Rehearsing() || !Warning())return false;
  if(beat==Beat::Aim) {
    if(Aligned())return false;
    float best=boundary*3;
    for(int i=0;i<3;++i)if(plates&(1<<i)) {
      const Vec2 spot{centre.x+3.4f*chords[i].x,centre.z+3.4f*chords[i].z};
      const float distance=Distance(p,spot);
      if(distance<best){best=distance;to=spot;}
    }
    return best<boundary*3;
  }
  if(!InBeam(p))return false;
  const float x=p.x-centre.x,z=p.z-centre.z;
  const float along=std::clamp(x*axis.x+z*axis.z,-7.8f,7.8f);
  to=BeamAt(along,(z*axis.x-x*axis.z<0?-1.f:1.f)*(lane+1.2f));
  return true;
}

const char* IronBell::Hint()const {
  if(Choir()) {
    if(beat==Beat::Aftershock && !success) {
      if(echo)return "Echo caught you. Leave the entire red strip.";
      if(broken)return "Crystal broken, but the beam hit you.";
    }
    if(lesson==Lesson::Echo && beat==Beat::Exposed)return "Stand in the gold seal until it turns red.";
    if(lesson==Lesson::Echo && beat==Beat::Aftershock)return "Echo dodged.";
    if(lesson==Lesson::Prisms && beat==Beat::Aftershock && !plates)return "Last crystal broken.";
    if(wave==1)return duet?"Duet secured. Finish the cantors.":
      "Optional: hit both cantors with one T.";
    if(beat==Beat::Chant)return "Beam locked! Step sideways now.";
    if(beat==Beat::Echo)return "Echo! Leave the red lane.";
    if(!plates)return "The ward is broken. Attack Kair!";
    if(beat==Beat::Aftershock)return broken?"Prism shattered. Find the next one.":
      "Miss. Stand between Kair and a crystal.";
    return Aligned()?"Hold the line until it turns red.":
      "Stand between Kair and a crystal.";
  }
  if(wave==1)return beat==Beat::Linked?"Finish the survivor before the bond heals.":
    "Weaken both brothers before killing either.";
  if(wave==2) {
    if(!shields)return "Their armour is broken. Finish the guards.";
    return beat==Beat::Locked?"Get out of the red circle now!":
      "Draw both guards into the moving circle.";
  }
  if(!plates && beat==Beat::Exposed)return "Varg is exposed. Strike before the next wave!";
  if(beat==Beat::Refuge)return "Stand inside the turquoise seal.";
  if(beat==Beat::Surge)return crossed?"Prepare to run to the seal.":
    "Jump as the ring reaches your feet!";
  return "Step away from the centre. Jump the wave.";
}

void Simulation::BeginBellWave(int wave) {
  using B=IronBell;
  auto& t=gate_.bell;
  t.wave=wave;t.Start(B::Beat::Waiting,B::warning);t.flash=0;
  t.shields=wave==2?3u:0;t.plates=wave==3?3:0;
  if(t.Choir() && wave==3)t.plates=t.lesson==B::Lesson::Echo?0:7;
  gate_.phase=GateDrill::Phase::Approach;
  StopMovement();velocityY_=height_=0;
  rune_.EndEncounter();
  chain_.Clear();discipline_.Clear();frostSeconds_=0;guardFoe_=0;
  if(wave!=1) {
    const float heal=std::min(MaxHealth()-health_,MaxHealth()*(t.Choir()?.45f:.52f-.07f*t.tier));
    health_+=heal;
    if(heal>0)Emit(FeedbackKind::Heal,player_,int(heal));
  }
  enemies_.assign(wave==3?1:2,Enemy{});
  target_=0;friendlyTarget_=-1;
  for(unsigned i=0;i<enemies_.size();++i) {
    auto& e=enemies_[i];
    e.id=t.FirstActor()+i;
    e.kind=wave==3?EnemyKind::Captain:wave==2?EnemyKind::Reaver:i?EnemyKind::Raider:EnemyKind::Wraith;
    e.rank=std::max(wave==3?1:0,Level()-1+(t.tier-1)*2);
    if(t.Choir()) {
      e.kind=wave==1?EnemyKind::Raider:EnemyKind::Captain;
      e.rank=Level()+(wave==1?2:3);
    }
    e.health=e.MaxHealth();
    e.home=B::centre;
    const float side=player_.z>B::centre.z?-1.f:1.f;
    e.position={B::centre.x+(wave==3?0.f:i?1.9f:-1.9f),B::centre.z+side*(wave==3?2.f:1.35f)};
    if(t.Choir())e.position=wave==3?B::centre:Vec2{B::centre.x+(i?5.f:-5.f),B::centre.z+2.f};
    e.facing=std::atan2(player_.x-e.position.x,player_.z-e.position.z);
    e.attackCooldown=i?.65f:1.15f;
    e.state=EnemyState::Pursuing;
  }
  message_=t.ActName();
  EmitVisual(CombatVisualKind::MusterHorn,B::centre,1.f,0);
}

void Simulation::FinishBell(GateDrill::Phase result) {
  auto& t=gate_.bell;
  gate_.phase=result;
  rune_.EndEncounter();
  for(auto& e:enemies_){e.windup=e.movementSpeed=0;e.path.clear();}
  StopMovement();care_={};
  if(t.Rehearsing()) {
    message_=result==GateDrill::Phase::Victory?"Lesson complete":"Rehearsal ended";
    return;
  }
  if(result!=GateDrill::Phase::Victory)return;
  auto& best=trials_.best[t.tier-1];
  const int elapsed=int(std::ceil(10*gate_.time));
  const int before=trials_.Ore();
  t.personalBest=!best || elapsed<best;
  if(t.personalBest)best=elapsed;
  if(!t.errors)trials_.clean|=1u<<(t.tier-1);
  if(t.Choir() && t.duet)trials_.duet=true;
  t.payout=trials_.Ore()-before;
  // Only the record crosses the rehearsal boundary. Never mutate a shared
  // checkpoint or let a retry, load or return lose a reward earned here.
  auto updated=std::make_shared<Simulation>(*campaign_);
  updated->trials_=trials_;
  campaign_=std::move(updated);
  EmitVisual(CombatVisualKind::WatchPaid,player_,1.f,0);
  message_=t.Choir()?"The last note fades. Kair has fallen.":"The forge is silent. The bell is yours.";
}

void Simulation::AdvanceChoir() {
  using B=IronBell;
  using Beat=B::Beat;
  auto& t=gate_.bell;
  if(t.wave==1) {
    if(t.lesson==B::Lesson::Duet && !rune_.call.pending) {
      if(t.duet)return FinishBell(GateDrill::Phase::Victory);
      if(enemies_[0].health<=0 || enemies_[1].health<=0)return FinishBell(GateDrill::Phase::Defeat);
    }
    if(!TargetActor() || TargetActor()->health<=0)target_=enemies_[0].health>0?0:1;
    return;
  }
  auto& boss=enemies_.front();
  if(t.beat==Beat::Aim) {
    const float d=B::Distance(player_,B::centre);
    // At the caster's feet keep the last usable bearing. The lane must
    // never disappear or turn into an all-arena hit on a zero vector.
    if(d>.15f)t.axis={(player_.x-B::centre.x)/d,(player_.z-B::centre.z)/d};
    if(t.Remaining()>0)return;
    t.Start(Beat::Chant,1.65f);
    EmitVisual(CombatVisualKind::WatchAlarm,B::centre,1.f,0,boss.id);
    return;
  }
  // In practice each new warning starts with the hero inside its lane.
  // The real encounter keeps its independent rhythm and free positioning.
  if(t.lesson==B::Lesson::Echo && t.beat==Beat::Exposed) {
    Vec2 seal{};
    if(t.Guide(player_,seal) && B::Distance(player_,seal)>.60f) {
      t.elapsed=0;
      return;
    }
  }
  if(t.Remaining()>0)return;
  if(t.beat==Beat::Chant || t.beat==Beat::Echo) {
    const bool hit=t.InBeam(player_);
    t.broken=t.Aligned();
    t.plates&=~t.broken;
    ++t.cycle;
    t.success=!hit && (t.broken || t.echo);
    if(!t.success)++t.errors;
    if(t.echo && !hit) {
      ++t.dodged;
      if(t.lesson==B::Lesson::Echo && t.cycle<=3)t.echoHistory|=1u<<(t.cycle-1);
    }
    if(t.broken && !hit)++t.cleanBreaks;
    t.Start(Beat::Aftershock,.85f);
    t.flash=t.duration;
    for(int i=0;i<3;++i)if(t.broken&(1<<i))
      EmitVisual(CombatVisualKind::HeavyHit,B::Prism(i),1.4f,0);
    if(t.broken && !hit) {
      // Three clean sidesteps can bank half a health bar for the finale.
      // Never reduce a stronger shield or reward a miss on an empty socket.
      const float cap=std::ceil(.50f*MaxHealth());
      barrier_=std::max(barrier_,std::min(cap,barrier_+std::ceil(MaxHealth()/6.f)));
      EmitVisual(CombatVisualKind::BarrierHit,player_,1.06f,facing_);
    }
    if(t.broken && !t.plates) {
      boss.stunned=4.f;boss.exposed=7.f;boss.attackCooldown=1.f;
      EmitVisual(CombatVisualKind::HammerBrace,boss.position,1.5f,boss.facing,boss.id);
    }
    EmitVisual(CombatVisualKind::GateImpact,t.BeamAt(3.f),.35f,0);
    if(hit) {
      DamagePlayer(std::ceil(MaxHealth()*(t.echo?.22f:.31f)),0,0,0,nullptr);
      if(health_<=0)FinishBell(GateDrill::Phase::Defeat);
    }
    return;
  }
  if(t.beat==Beat::Aftershock) {
    if(t.lesson==B::Lesson::Prisms && !t.plates)
      return FinishBell(t.cleanBreaks==3?GateDrill::Phase::Victory:GateDrill::Phase::Defeat);
    if(t.lesson==B::Lesson::Echo && t.cycle>=3)
      return FinishBell(t.dodged==3?GateDrill::Phase::Victory:GateDrill::Phase::Defeat);
    t.broken=0;
    if(t.lesson==B::Lesson::Echo)t.Start(Beat::Exposed,.75f);
    else if(t.plates)t.Start(Beat::Aim,3.85f);
    else t.Start(Beat::Exposed,t.echo?3.6f:4.4f);
    return;
  }
  if(t.beat==Beat::Exposed) {
    // Once Kair leaves the dais, each broken socket in turn calls back
    // along its own diameter. These echoes never track the player.
    t.axis=B::chords[t.cycle%3];t.echo=true;
    t.Start(Beat::Echo,2.1f);
    EmitVisual(CombatVisualKind::WatchAlarm,B::Prism(t.cycle%3),1.f,0);
  }
}

void Simulation::AdvanceBell(float dt) {
  using B=IronBell;
  using Beat=B::Beat;
  using Phase=GateDrill::Phase;
  auto& t=gate_.bell;
  gate_.time+=dt;
  if(health_<=0)return FinishBell(Phase::Defeat);
  const float radius=B::Distance(player_,B::centre);
  if(radius>B::boundary)return FinishBell(Phase::Boundary);
  if(gate_.time>B::Limit(t.tier))return FinishBell(Phase::Timeout);
  t.flash=std::max(0.f,t.flash-dt);
  t.elapsed+=dt;
  const auto cue=[&](bool success,Vec2 at) {
    t.success=success;t.flash=.55f;
    EmitVisual(success?CombatVisualKind::HammerBrace:CombatVisualKind::GateImpact,at,.25f,0);
  };
  const auto burn=[&] {
    ++t.errors;
    DamagePlayer(std::ceil(MaxHealth()*(.18f+.065f*t.tier)),0,0,0,nullptr);
    cue(false,player_);
    if(health_<=0)FinishBell(Phase::Defeat);
  };
  if(gate_.phase==Phase::Approach) {
    if(t.Remaining()>.00001f)return;
    gate_.phase=Phase::Battle;
    if(t.Choir()) {
      if(t.lesson==B::Lesson::Echo)t.Start(Beat::Exposed,0);
      else t.Start(t.wave==1?Beat::Waiting:Beat::Aim,t.wave==1?0.f:4.5f);
      AdvanceChoir();
      return;
    }
    t.mark=player_;
    t.Start(t.wave==1?Beat::Waiting:t.wave==2?Beat::Track:Beat::Gather,t.wave==1?0.f:2.7f);
    return;
  }
  if(t.Rehearsing())return AdvanceChoir();
  if(std::none_of(enemies_.begin(),enemies_.end(),[](const Enemy& e){return e.health>0;})) {
    if(t.Choir() && t.wave==1 && t.outcome==B::InvocationResult::Flying)
      t.outcome=t.touched?B::InvocationResult::Single:B::InvocationResult::Empty;
    if(t.wave==3)return FinishBell(Phase::Victory);
    BeginBellWave(t.Choir()?3:t.wave+1);return;
  }
  if(t.Choir())return AdvanceChoir();
  if(t.wave==1) {
    const int down=enemies_[0].health<=0?0:enemies_[1].health<=0?1:-1;
    if(down<0)return;
    if(t.beat!=Beat::Linked) {
      t.Start(Beat::Linked,9.f-1.5f*t.tier);target_=1-down;
      EmitVisual(CombatVisualKind::WatchAlarm,enemies_[down].position,1,0);
    } else if(t.Remaining()<=0) {
      auto& e=enemies_[down];
      e.health=std::ceil(.45f*e.MaxHealth());e.state=EnemyState::Pursuing;
      e.attackCooldown=.75f;e.looted=false;e.stunned=e.rooted=e.snared=e.exposed=0;
      t.Start(Beat::Waiting,0);++t.revivals;++t.errors;cue(false,e.position);
    }
    return;
  }
  if(t.wave==2) {
    if(!t.shields)return;
    if(t.beat==Beat::Track)t.mark=player_;
    if(t.Remaining()>0)return;
    if(t.beat==Beat::Track) {
      t.Start(Beat::Locked,1.85f-.18f*t.tier);
      for(auto& e:enemies_)if(e.health>0 && B::Distance(e.position,t.mark)<=B::blast) {
        e.stunned=t.duration+.15f;e.windup=0;e.movementSpeed=0;
      }
      EmitVisual(CombatVisualKind::WatchAlarm,t.mark,.5f,0);
    } else if(t.beat==Beat::Locked) {
      const unsigned before=t.shields;
      for(unsigned i=0;i<2;++i)if(B::Distance(enemies_[i].position,t.mark)<=B::blast) {
        t.shields&=~(1u<<i);enemies_[i].stunned=2.4f;
      }
      if(before==3 && !t.shields) {
        // Two hot shells landing together burst into shrapnel. Both
        // guards survive the blast and stay vulnerable for the follow-up.
        for(auto& guard:enemies_) {
          const float shards=std::floor(guard.MaxHealth()*.27f);
          guard.health-=shards;guard.exposed=5.5f;
          Emit(FeedbackKind::Damage,guard.position,int(shards));
          EmitVisual(CombatVisualKind::HeavyHit,guard.position,1.2f,guard.facing,guard.id);
        }
      }
      cue(t.shields!=before,t.mark);
      if(t.shields==before)++t.errors;
      t.Start(Beat::Break,1.2f);
      if(B::Distance(player_,t.mark)<=B::blast)burn();
    } else t.Start(Beat::Track,2.65f);
    return;
  }
  auto& boss=enemies_.front();
  // Each successful mechanic breaks a different plate. The moving edge
  // checks the hero once per pass even if a long frame spans the crossing.
  const auto fracture=[&](int bit) {
    t.plates&=~bit;
    // Turn the bell back on the founder. A successful seal opens a
    // window for a full cast even on subsequent passes.
    boss.windup=0;boss.stunned=bit==2?4.f-.45f*t.tier:1.8f;
    cue(true,boss.position);
  };
  if(t.beat==Beat::Gather && t.Remaining()<=0) {
    t.Start(Beat::Surge,2.5f-.17f*t.tier);t.crossed=false;
    EmitVisual(CombatVisualKind::EnemyQuake,B::centre,.12f,0,boss.id);
  } else if(t.beat==Beat::Surge) {
    if(!t.crossed && radius<=t.Radius()) {
      t.crossed=true;
      if(height_>=.24f)fracture(1);else burn();
      if(gate_.Finished())return;
    }
    if(t.Remaining()<=0) {
      t.mark={B::centre.x+(t.cycle%2?-3.6f:3.6f),B::centre.z+(t.cycle%3?1.5f:-1.5f)};
      t.Start(Beat::Refuge,4.8f-.45f*t.tier);
      EmitVisual(CombatVisualKind::WatchAlarm,t.mark,.5f,0);
    }
  } else if(t.beat==Beat::Refuge && t.Remaining()<=0) {
    if(B::Distance(player_,t.mark)<=B::sanctuary) {
      fracture(2);
      // The seal stays useful once the plates are gone. Its ward does
      // not stack with a larger shield from the player's own abilities.
      barrier_=std::max(barrier_,std::ceil(.30f*MaxHealth()));
      EmitVisual(CombatVisualKind::BarrierHit,player_,1.1f,facing_);
    } else burn();
    if(gate_.Finished())return;
    ++t.cycle;t.Start(Beat::Exposed,t.plates?1.1f:7.f);
  } else if(t.beat==Beat::Exposed && t.Remaining()<=0)t.Start(Beat::Gather,2.4f);
}
}
