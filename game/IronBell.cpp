#include "game/Simulation.h"
#include <algorithm>
#include <istream>
#include <ostream>

namespace rpg {
void BellRecords::Write(std::ostream& out)const {
  if(best[0])out<<"TRIALS "<<best[0]<<' '<<best[1]<<' '<<best[2]<<' '<<clean<<'\n';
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
  return true;
}

const char* IronBell::Hint()const {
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
  gate_.phase=GateDrill::Phase::Approach;
  StopMovement();velocityY_=height_=0;
  rune_.ClearChain();rune_.glow=0;rune_.flash=RuneState::Flash::None;
  chain_.Clear();discipline_.Clear();frostSeconds_=0;guardFoe_=0;
  if(wave!=1) {
    const float heal=std::min(MaxHealth()-health_,MaxHealth()*(.52f-.07f*t.tier));
    health_+=heal;
    if(heal>0)Emit(FeedbackKind::Heal,player_,int(heal));
  }
  enemies_.assign(wave==3?1:2,Enemy{});
  target_=0;friendlyTarget_=-1;
  for(unsigned i=0;i<enemies_.size();++i) {
    auto& e=enemies_[i];
    e.id=B::first+2*(wave-1)+i;
    e.kind=wave==3?EnemyKind::Captain:wave==2?EnemyKind::Reaver:i?EnemyKind::Raider:EnemyKind::Wraith;
    e.rank=std::max(wave==3?1:0,Level()-1+(t.tier-1)*2);
    e.health=e.MaxHealth();
    e.home=B::centre;
    const float side=player_.z>B::centre.z?-1.f:1.f;
    e.position={B::centre.x+(wave==3?0.f:i?1.9f:-1.9f),B::centre.z+side*(wave==3?2.f:1.35f)};
    e.facing=std::atan2(player_.x-e.position.x,player_.z-e.position.z);
    e.attackCooldown=i?.65f:1.15f;
    e.state=EnemyState::Pursuing;
  }
  message_=B::Wave(wave);
  EmitVisual(CombatVisualKind::MusterHorn,B::centre,1.f,0);
}

void Simulation::FinishBell(GateDrill::Phase result) {
  auto& t=gate_.bell;
  gate_.phase=result;
  for(auto& e:enemies_){e.windup=e.movementSpeed=0;e.path.clear();}
  StopMovement();care_={};
  if(result!=GateDrill::Phase::Victory)return;
  auto& best=trials_.best[t.tier-1];
  const int elapsed=int(std::ceil(10*gate_.time));
  t.payout=best?0:2*t.tier;
  t.personalBest=!best || elapsed<best;
  if(t.personalBest)best=elapsed;
  if(!t.errors)trials_.clean|=1u<<(t.tier-1);
  // Only the record crosses the rehearsal boundary. Never mutate a shared
  // checkpoint or let a retry, load or return lose a reward earned here.
  auto updated=std::make_shared<Simulation>(*campaign_);
  updated->trials_=trials_;
  campaign_=std::move(updated);
  EmitVisual(CombatVisualKind::WatchPaid,player_,1.f,0);
  message_="The forge is silent. The bell is yours.";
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
    t.mark=player_;
    t.Start(t.wave==1?Beat::Waiting:t.wave==2?Beat::Track:Beat::Gather,t.wave==1?0.f:2.7f);
    return;
  }
  if(std::none_of(enemies_.begin(),enemies_.end(),[](const Enemy& e){return e.health>0;})) {
    if(t.wave==3)return FinishBell(Phase::Victory);
    BeginBellWave(t.wave+1);return;
  }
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
