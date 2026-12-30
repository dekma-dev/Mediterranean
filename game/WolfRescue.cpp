#include "game/Simulation.h"
#include "game/Motion.h"
#include <istream>

namespace rpg {
namespace {
using W=WolfRescue;
using P=W::Phase;
using H=TuskHunt;
using V=CombatVisualKind;
float Bearing(Vec2 a,Vec2 b){return std::atan2(b.x-a.x,b.z-a.z);}
bool FreeToFetch(const Simulation& s) {
  // The trophy, vendors and residents own E at their posts. Never signal
  // a remote pickup when that press would actually start another fight.
  const auto p=s.Player();
  if(H::NearHorn(p) || s.NearQuartermaster() || H::Distance(p,WorldMap::trainingPost)<=2.5f ||
     H::Distance(p,WorldMap::questGiver)<=3 || H::Distance(p,WorldMap::astralAnchor)<=2.5f)return false;
  for(const auto& npc:WorldMap::residents)if(H::Distance(p,npc.position)<=3)return false;
  return true;
}
}

void Simulation::OrderWolf(WatchOrder order) {
  auto& w=watch_.rescue;
  if(!CanTakeCoach() || watch_.HuntConflict() || rune_.call.pending || !watch_.hunt.Won())return;
  if(order==WatchOrder::Rescue) {
    if(w.Saved() || (!H::InField(player_) && !Watch().atVillage && !BreadRun::AtFarm(player_) &&
       H::Distance(player_,TrailCamp::sites[0].point)>4.f))return;
    // A quick return can beat the four-second collapse of the last quarry.
    // Its purely visual lifetime must not obscure the next interaction.
    watch_.hunt.fallRemaining=0;
    player_=W::arrival;facing_=0;
    StopMovement();target_=friendlyTarget_=-1;frostSeconds_=0;feedback_.clear();lootReport_={};
    message_="The wolf is caught in three chains. Press E to help her.";
    return;
  }
  if(order==WatchOrder::RestWolf && w.phase==P::Follow) {
    w.Begin(P::Rest);
    message_="Iskra is waiting by the orchard fire.";
  } else if(order==WatchOrder::CallWolf && w.phase==P::Rest) {
    w.Begin(P::Follow);
    message_="Iskra will lead you to unclaimed loot.";
  } else return;
  w.wolf={};
  EmitVisual(V::MusterHorn,player_,.4f,facing_);
}

void Simulation::BeginRescue(float hp) {
  auto& w=watch_.rescue;
  if(!hp) {
    w={};w.Begin(P::Draw);
    StopMovement();message_=w.Cue();
    EmitVisual(V::EnemyPrepare,w.Position(),1.f,Bearing(w.Position(),W::centre),W::hunter);
  }
  auto& e=fieldEnemy_;
  e=Enemy{};e.kind=EnemyKind::Wraith;e.rank=2;e.id=W::hunter;
  e.health=hp?hp:e.MaxHealth();e.state=EnemyState::Pursuing;
  e.position=e.home=w.Position();
  e.facing=Bearing(e.position,w.Aiming()?W::centre:w.phase==P::Blast?w.mark:player_);
  target_=int(Combatants().size())-1;friendlyTarget_=-1;
}

void Simulation::EndRescue(bool won) {
  auto& w=watch_.rescue;
  if(!w.Active())return;
  if(target_==int(Combatants().size())-1)target_=-1;
  fieldEnemy_.health=0;fieldEnemy_.looted=true;fieldEnemy_.state=EnemyState::Dead;
  if(won) {
    // The companion is the reward. No ordinary kill, repeat bounty or ore.
    w.lane=0;w.Begin(P::Follow);
    w.wolf.position=W::centre;w.wolf.visible=true;
    EmitVisual(V::WatchPaid,W::centre,.45f,0);
    message_="Iskra is free. Follow her to loot and press E. F8 lets her rest.";
  } else {
    w={};
    if(health_>0)message_="The trapper retied the chains. Return to Iskra to try again.";
  }
}

void Simulation::ResolveSnare(bool defended,float tail) {
  auto& w=watch_.rescue;
  if(!w.Aiming())return;
  if(defended) {
    const bool caught=w.phase==P::Bolt;
    ++w.broken;
    EmitVisual(caught?V::ConvoyBlock:V::Interrupt,caught?w.Guard():w.Position(),1.f,fieldEnemy_.facing,W::hunter,tail);
    EmitVisual(V::WatchCut,W::centre,.42f,fieldEnemy_.facing,0,tail);
  } else {
    EmitVisual(V::ConvoyHit,W::centre,.47f,fieldEnemy_.facing,0,tail);
    if(++w.wounds>=2){EndRescue(false);return;}
  }
  w.Begin(P::Turn);
  message_=defended?w.Cue():"Iskra is hurt. One more hit and the rescue fails.";
}

void Simulation::AdvanceRescue(float dt,float tail,Vec2 hero,float height) {
  auto& w=watch_.rescue;
  auto& e=fieldEnemy_;
  w.time+=dt;
  const auto old=e.position;
  e.position=w.Position();
  e.movementDistance+=H::Distance(old,e.position);
  const bool running=w.phase==P::Flank;
  const auto aim=w.Aiming()?W::centre:w.phase==P::Blast?w.mark:hero;
  e.facing=motion::Turn(e.facing,running?Bearing(old,e.position):Bearing(e.position,aim),10.f,dt);
  e.exposed=std::max(0.f,e.exposed-dt);
  e.snared=e.rooted=e.stunned=0;
  if(w.Remaining()>.000001f)return;
  switch(w.phase) {
    case P::Draw:
      w.Begin(P::Bolt);
      EmitVisual(V::ConvoyShot,e.position,1.14f,e.facing,W::hunter,tail);
      break;
    case P::Bolt:
      ResolveSnare(w.Blocking(hero,height),tail);
      return;
    case P::Turn:w.Begin(P::Mark);break;
    case P::Mark:
      // Commit once at the exact substep. Later movement changes only
      // whether the shot lands, never where the telegraph is drawn.
      w.Begin(P::Blast);w.mark=hero;
      EmitVisual(V::TollCue,hero,.2f,e.facing,W::hunter,tail);
      break;
    case P::Blast:
      EmitVisual(V::GateImpact,w.mark,.12f,e.facing,W::hunter,tail);
      if(H::Distance(hero,w.mark)<=W::blastRadius)DamagePlayer(37,e.facing,tail,W::hunter,nullptr);
      if(w.Guarded() && w.broken==w.lane)w.Begin(P::Draw);
      else w.Begin(P::Flank);
      break;
    case P::Flank:
      w.lane=(w.lane+1)%3;
      w.Begin(w.Guarded()?P::Draw:P::Mark);
      break;
    default:return;
  }
  if(w.phase==P::Draw)EmitVisual(V::EnemyPrepare,e.position,1.f,e.facing,W::hunter,tail);
  if(health_>0)message_=w.Cue();
}

bool Simulation::ReadRescue(std::istream& in) {
  auto& w=watch_.rescue;
  std::string tag;int phase=0;float hp=0;
  if(!(in>>tag>>phase>>w.lane>>w.broken>>w.wounds>>w.time>>w.mark.x>>w.mark.z>>hp) ||
     tag!="SNARE" || !watch_.hunt.Paid() || phase<int(P::Draw) || phase>int(P::Rest) ||
     w.lane>2 || w.broken>3 || w.wounds>1 || !std::isfinite(w.time) || w.time<0 ||
     !std::isfinite(hp) || !std::isfinite(w.mark.x) || !std::isfinite(w.mark.z))return false;
  w.phase=P(phase);
  if(w.phase==P::Blast) {
    if(!H::InField(w.mark))return false;
  } else if(w.mark.x!=0 || w.mark.z!=0)return false;
  if(w.Saved())return !w.lane && w.broken==3 && w.time==0 && hp==0;
  if(!watch_.hunt.Won() || health_<=0 || !H::InField(player_) || w.time>=w.Duration() || hp<=0)return false;
  if(w.Aiming()) {
    if(w.lane!=w.broken)return false;
  } else if(w.Guarded()) {
    const bool failedShot=w.broken==w.lane && w.wounds && w.phase!=P::Flank;
    if(w.broken!=w.lane+1 && !failedShot)return false;
  } else if(w.phase==P::Turn && w.lane!=2)return false;
  BeginRescue(hp);
  return hp<=fieldEnemy_.MaxHealth() && (!w.Guarded() || hp==fieldEnemy_.MaxHealth());
}

bool Simulation::WolfFetch(const Enemy& e) const {
  const auto& w=watch_.rescue;
  // Recheck both ends on use. A respawn, a new pursuer or a corner must
  // invalidate the offer even between the last sniff and the input edge.
  return w.phase==P::Follow && w.wolf.visible && w.wolf.pointing && w.wolf.scent==e.id &&
    !Hunting() && WatchVisible() && !care_.Threatened() && !Attacking() && !Dashing() && !CastingRecovery() &&
    FreeToFetch(*this) &&
    H::Distance(w.wolf.position,e.position)<=1.05f && H::Distance(player_,e.position)<=10.f &&
    map_.CanTravel(player_,e.position,.28f);
}

void Simulation::UpdateCompanion(float dt) {
  auto& w=watch_.rescue;
  auto& dog=w.wolf;
  if(w.phase!=P::Follow || !WatchVisible() || Hunting() || sparring_ || health_<=0) {
    if(dog.visible)dog={};
    return;
  }
  constexpr float clearance=.28f;
  const auto valid=[&](Vec2 a,Vec2 b){return map_.CanTravel(a,b,clearance);};
  if(!dog.visible || H::Distance(dog.position,player_)>19.f) {
    dog={};dog.visible=true;dog.yaw=facing_;dog.position=player_;
    for(float a:{2.42f,-2.42f,1.4f,-1.4f,0.f}) {
      const auto p=H::Along(player_,facing_+a,1.66f);
      if(valid(player_,p)){dog.position=p;break;}
    }
    wolfStep_=0;wolfPath_.clear();wolfRepath_=wolfSearch_=0;
  }
  const bool search=!care_.Threatened() && !Attacking() && !Dashing() && !CastingRecovery();
  if(!search){dog.scent=0;wolfSearch_=0;}
  wolfSearch_-=dt;
  const bool scan=search && wolfSearch_<=0;
  if(scan)wolfSearch_=.32f;
  Vec2 goal=player_;
  if(scan || dog.scent) {
    unsigned scent=0;
    float best=10.f;
    for(const auto& e:Combatants()) {
      if(e.health>0 || e.looted || (!scan && e.id!=dog.scent))continue;
      const float d=H::Distance(player_,e.position);
      if(d>best || d<=2.5f || (d==best && scent && e.id>=scent) ||
         !HasLineOfSight(player_,e.position) || !valid(player_,e.position))continue;
      goal=e.position;best=d;scent=e.id;
    }
    dog.scent=scent && FreeToFetch(*this)?scent:0;
    if(!dog.scent)goal=player_;
  }
  // Stay at the hero's flank on open ground and reuse a short route around
  // obstacles. Navigation data never enters world snapshots or the save.
  if(!dog.scent) {
    const auto heel=H::Along(player_,facing_+2.42f,1.68f);
    if(valid(player_,heel))goal=heel;
  }
  wolfRepath_-=dt;
  if(valid(dog.position,goal)) {
    wolfPath_.clear();wolfStep_=0;wolfRepath_=0;
  } else {
    if(wolfRepath_<=0) {
      wolfPath_=map_.FindPath(dog.position,goal,clearance);
      wolfStep_=0;wolfRepath_=.6f;
    }
    while(wolfStep_<wolfPath_.size() && H::Distance(dog.position,wolfPath_[wolfStep_])<.08f)++wolfStep_;
    goal=wolfStep_<wolfPath_.size()?wolfPath_[wolfStep_]:dog.position;
  }
  const bool routing=wolfStep_<wolfPath_.size();
  const float distance=H::Distance(dog.position,goal);
  const float left=std::max(0.f,distance-(routing?0.f:dog.scent?.78f:.35f));
  const float yaw=left>.03f?Bearing(dog.position,goal):dog.scent?Bearing(dog.position,goal):facing_;
  dog.yaw=motion::Turn(dog.yaw,yaw,8.5f,dt);
  const float speed=std::min(8.6f,4.3f*left)*std::max(.0f,std::cos(yaw-dog.yaw));
  const float step=std::min(left,motion::Travel(dog.speed,speed,14.f,dt));
  const auto before=dog.position;
  if(step>0)Move(dog.position,{std::sin(yaw)*step,std::cos(yaw)*step},clearance);
  const float moved=H::Distance(before,dog.position);
  dog.travel=motion::Ease(dog.travel,dt>0?std::min(1.f,moved/(dt*3.6f)):0.f,14.f,dt);
  dog.stride=std::fmod(dog.stride+moved*3.76f,6.2831853f);
  dog.pointing=dog.scent && !routing && distance<=1.05f;
}
}
