#include "game/Simulation.h"

namespace rpg {
void RuneState::ClearChain() {
  charges=0;previous=-1;foe=0;start={};left=ward=retort=0;practice=false;
}
void RuneState::Reset() {
  const Rune equipped=kind;
  *this={};kind=equipped;
}
void RuneState::Advance(float dt) {
  if(kind!=Rune::None)call.Advance(dt);
  if(glow>0) {
    glow=std::max(0.f,glow-dt);
    if(!glow)flash=Flash::None;
  }
  if(left>0 && (left-=dt)<=.00001f)ClearChain();
}
void RuneState::Light(Flash mode,Vec2 from,Vec2 to) {
  flash=mode;source=from;impact=to;glow=lifetime;
}

float RuneState::Hit(int ability,EntityId target,Vec2 player,Vec2 position,bool dummy,int power) {
  if(kind==Rune::None || !target || power<=0)return 0;
  if(practice!=dummy)ClearChain();
  practice=dummy;
  switch(kind) {
    case Rune::Ember:
      // A B A works. Repeating a spell neither advances nor renews its window.
      if(previous==ability)return 0;
      if(++charges<3){left=window;previous=ability;return 0;}
      Light(Flash::Ember,player,position);
      break;
    case Rune::Storm:
      if(!charges){charges=1;left=window;start=player;foe=target;return 0;}
      if(!Moved(player,target))return 0;
      Light(Flash::Storm,start,position);
      break;
    case Rune::Bastion:
      if(retort>0) {
        const float counter=retort;
        retort=0;++bursts;Light(Flash::Return,player,position);
        if(!ward)ClearChain();
        return counter;
      }
      if(!ward) {
        if(++charges==2) {
          // A dummy cannot be used to take a free shield into the field.
          if(!dummy)ward=float(power);
          Light(Flash::Raised,player,player);
          charges=0;
        }
        left=window;
      }
      return 0;
    default:return 0;
  }
  ++bursts;ClearChain();return float(power);
}

float RuneState::Catch(float incoming,Vec2 player) {
  if(ward<=0 || incoming<=0)return 0;
  const float caught=std::min(ward,incoming);
  ward-=caught;blocked+=caught;retort+=2*caught;
  Light(Flash::Caught,player,player);
  return caught;
}

// Select from the same live actor set as ordinary contact resolution. Practice
// props, returning enemies and off-stage wildlife can never be secondary hits.
bool Simulation::RuneVictim(const Enemy& e)const {
  return e.health>0 && e.kind!=EnemyKind::Dummy && e.state!=EnemyState::Returning &&
    !((gate_.Active() || ReplayActive()) && e.Beast()) && !WardProtected(e);
}

const char* Simulation::InvocationStatus()const {
  using I=Invocation;
  const auto& call=rune_.call;
  const auto key=rune_.kind;
  if(key==Rune::None || health_<=0 || sparring_ || Channeling() || care_.active ||
     questDialogue_!=QuestId::None || gate_.Finished())return "Unavailable";
  if(!call.Ready()) {
    return call.cooldown>0?"The rune is cooling down.":
      "Complete the rune sequence against an enemy first.";
  }
  const auto* e=TargetActor();
  if(key!=Rune::Bastion) {
    if(!e || !RuneVictim(*e) || e->Searching()) {
      return "Choose a visible enemy without a ward.";
    }
    if(IronBell::Distance(player_,e->position)>I::reach) {
      return "Move within 16 m to invoke the rune.";
    }
    if(!HasLineOfSight(player_,e->position))return "The target is behind an obstacle.";
  }
  return "";
}

bool Simulation::InRuneCircle(Vec2 centre,Vec2 point,float radius)const {
  return IronBell::Distance(point,centre)<=radius && HasLineOfSight(centre,point);
}

const Enemy* Simulation::NextConductor(Vec2 from,EntityId previous)const {
  const Enemy* next=nullptr;
  const Enemy* repeat=nullptr;
  float nearest=Invocation::jump;
  for(const auto& e:Combatants()) {
    if(!RuneVictim(e) || !InRuneCircle(from,e.position,nearest))continue;
    if(e.id==previous){repeat=&e;continue;}
    const float d=IronBell::Distance(from,e.position);
    if(!next || d<nearest || e.id<next->id){nearest=d;next=&e;}
  }
  return next?next:repeat;
}

RuneAim Simulation::InvocationAim()const {
  RuneAim aim;
  if(!rune_.call.Ready() || *InvocationStatus())return aim;
  aim.valid=true;
  const auto* primary=TargetActor();
  aim.centre=rune_.kind==Rune::Bastion?player_:primary->position;
  if(rune_.kind==Rune::Storm) {
    aim.Add(aim.centre);
    const auto* other=NextConductor(aim.centre,primary->id);
    if(other && other->id!=primary->id)aim.Add(other->position);
  } else {
    const float radius=rune_.kind==Rune::Ember?Invocation::blast:Invocation::halo;
    for(const auto& e:Combatants())
      if(RuneVictim(e) && InRuneCircle(aim.centre,e.position,radius))aim.Add(e.position);
  }
  return aim;
}

void Simulation::InvokeRune() {
  using I=Invocation;
  auto& call=rune_.call;
  const auto key=rune_.kind;
  if(key==Rune::None)return;
  if(const char* reason=InvocationStatus();*reason){message_=reason;return;}
  const auto* e=TargetActor();
  // This is an independent instant action. It never changes the weapon's
  // locked actor, the queued attack or the time of a projectile in flight.
  auto& trial=gate_.bell;
  if(trial.Choir() && trial.wave==1 && !trial.duet) {
    trial.forecastPair=InvocationAim().targets==2;
    trial.outcome=IronBell::InvocationResult::Flying;
  }
  call={};++rune_.uses;
  gate_.bell.touched=0;
  call.cooldown=I::lock;
  call.origin=player_;
  call.centre=key==Rune::Bastion?player_:e->position;
  call.target=key==Rune::Bastion?0:e->id;
  call.power=I::Power(key,HeavyDamage());
  call.mend=I::Mend(MaxHealth());
  call.next=key==Rune::Ember?I::fall:key==Rune::Storm?.12f:.08f;
  call.pending=key==Rune::Ember?1:3;
  const auto before=visualEventCount_;
  EmitVisual(CombatVisualKind::RuneCast,player_,height_+1.f,facing_);
  if(visualEventCount_>before)visualEvents_[before].discharge=key;
  message_=I::Name(key);
}

void Simulation::ApplyRuneHit(Enemy& e,float power,float elapsed) {
  if(ContactProtected(e,elapsed))return;
  const int previous=Level();
  const float damage=std::min(gate_.bell.AvailableDamage(e.id,e.health,e.MaxHealth()),power);
  DealContact(e,damage,elapsed);
  auto& trial=gate_.bell;
  if(trial.Choir() && trial.wave==1 && damage>0 && e.id>=IronBell::cantor && e.id<IronBell::regent) {
    trial.touched|=1<<(e.id-IronBell::cantor);
    if(trial.touched==3 && !trial.duet) {
      trial.duet=true;trial.flash=1.f;trial.outcome=IronBell::InvocationResult::Both;
      // A shared interruption lets a melee character finish a combo, or
      // a ranged character get clear. One cast can break the song only once.
      for(auto& singer:enemies_)if(singer.health>0) {
        singer.stunned=std::max(singer.stunned,2.25f);
        singer.windup=singer.movementSpeed=0;
        singer.exposed=std::max(singer.exposed,3.5f);
      }
      EmitVisual(CombatVisualKind::WatchPaid,player_,1.f,facing_);
      message_=trial.Rehearsing() || gate_.pair.Active()?"One invocation struck both cantors.":"Duet! Defeat Kair to seal the reward.";
    }
  }
  ++rune_.contacts;rune_.invoked+=damage;
  if(e.health<=0)ResolveDefeat(e,previous,false);
  else if(rune_.kind==Rune::Storm)e.snared=std::max(e.snared,2.f);
  else if(rune_.kind==Rune::Ember)e.exposed=std::max(e.exposed,4.f);
}

void Simulation::PulseRune(Vec2 hero,float elapsed) {
  using I=Invocation;
  const auto key=rune_.kind;
  auto& call=rune_.call;
  auto& hit=call.hits[call.count];
  const auto finish=[&] {
    auto& trial=gate_.bell;
    if(trial.outcome!=IronBell::InvocationResult::Flying)return;
    trial.outcome=!trial.touched?IronBell::InvocationResult::Empty:
      trial.forecastPair?IronBell::InvocationResult::Moved:IronBell::InvocationResult::Single;
    message_=trial.DuetReport();
  };
  hit.from=call.origin;hit.to=call.centre;
  if(key==Rune::Storm) {
    // Prefer a new neighbour each beat. A lone foe can take all three
    // smaller hits. The preceding impact stays put even if its victim dies.
    const bool first=!call.count;
    if(!first)hit.from=call.hits[call.count-1].to;
    const auto previous=first?0:call.hits[call.count-1].actor;
    const auto* link=first?nullptr:NextConductor(hit.from,previous);
    Enemy* next=nullptr;
    for(auto& e:CombatantsMutable())
      if(first?(e.id==call.target && RuneVictim(e) && InRuneCircle(hit.from,e.position,I::reach)):&e==link) {
        next=&e;break;
      }
    if(!next){call.pending=0;call.next=0;finish();return;}
    const bool bounce=!first && next->id!=previous;
    hit.actor=next->id;hit.to=next->position;
    ApplyRuneHit(*next,call.power*(bounce?1.5f:1.f),elapsed);
    call.next=I::bolt;
  } else {
    const bool fire=key==Rune::Ember;
    const float radius=fire?I::blast:I::halo;
    auto inside=[&](Vec2 p){return InRuneCircle(call.centre,p,radius);};
    for(auto& e:CombatantsMutable())if(RuneVictim(e) && inside(e.position))
      ApplyRuneHit(e,float(call.power),elapsed);
    if(!fire && inside(hero)) {
      const float health=std::clamp(MaxHealth()-health_,0.f,float(call.mend));
      health_+=health;rune_.restored+=health;
      if(health>0)Emit(FeedbackKind::Heal,hero,int(health));
    }
    call.next=I::beat;
  }
  ++call.count;
  if(!--call.pending){call.next=0;finish();}
  const auto before=visualEventCount_;
  EmitVisual(CombatVisualKind::RunePulse,hit.to,.8f,facing_,hit.actor,elapsed);
  if(visualEventCount_>before)visualEvents_[before].discharge=key;
}

void Simulation::Inscribe(Inscription request) {
  if(!RuneState::Valid(request.to) || request.from!=rune_.kind || request.to==request.from)return;
  const auto budget=ForgeResources();
  if(!CanEnterTrial() || !budget.safe || budget.earned<2)return;
  rune_={};rune_.kind=request.to;
  message_=request.to==Rune::None?"Engraving removed.":
    request.to==Rune::Ember?"Emberbrand attuned.":
    request.to==Rune::Storm?"Stormstep attuned.":
    "Bastion attuned.";
}
}
