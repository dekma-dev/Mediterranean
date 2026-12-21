#include "game/Simulation.h"
#include "game/Motion.h"
#include <algorithm>
#include <cmath>
#include <istream>
#include <ostream>

namespace rpg {
namespace {
using N=NorthRoad;
using P=N::Phase;
constexpr float duration=12.f;
float Distance(Vec2 a,Vec2 b) {return std::hypot(a.x-b.x,a.z-b.z);}
float Ease(float u) {u=std::clamp(u,0.f,1.f);return u*u*(3.f-2.f*u);}
Vec2 Blend(Vec2 a,Vec2 b,float u) {return {a.x+(b.x-a.x)*u,a.z+(b.z-a.z)*u};}
float TurnBack(float t) {
  const auto glance=[](float u){return Ease(u/.40f)-Ease((u-1.10f)/.40f);};
  return glance(t-2.7f)+glance(t-7.2f);
}
// The courier stops twice on the same road the player walks. Derive the
// spatial anchor from the saved clock, also after the fight switches to AI.
Vec2 Anchor(const N& n,unsigned i) {
  const float u=n.clock;
  const float stride=.31f*Ease(u/2.8f)+.34f*Ease((u-4.1f)/3.2f)+.35f*Ease((u-8.6f)/3.4f);
  const auto post=i?N::captain:Blend(N::start,N::meeting,stride);
  return Blend(post,i?Vec2{-8.4f,68}:Vec2{-5.5f,69},Ease(n.withdraw/6.f));
}
void Walk(Enemy& e,Vec2 goal,float facing,float dt) {
  const float d=Distance(e.position,goal);
  e.movementSpeed=d/dt;e.movementDistance+=d;
  e.position=e.home=goal;
  e.facing=motion::Turn(e.facing,facing,9.f,dt);
}
}

void Simulation::DescribeNorth(GateWatch& view) const {
  auto& n=view.north;
  n.atRoad=n.paid?Distance(player_,N::signal)<=6.f:
    n.Started() && (Distance(player_,N::start)<13 || Distance(player_,N::meeting)<16);
  n.nearSignal=Distance(player_,N::signal)<=2.15f && HasLineOfSight(player_,N::signal);
  if(!n.Active())return;
  for(unsigned i=0;i<2;++i)if(watchActors_[i].health<=0)n.fallen|=1u<<i;
  n.mark=watchActors_[0].position;
  n.range=Distance(player_,n.mark);
  n.looking=n.phase==P::Shadow && TurnBack(n.clock)>.45f;
  n.radius=(n.phase==P::Exchange?4.f:3.f)+(view.rung?1.f:0.f)+(n.looking?2.75f:0.f);
  n.seen=n.range<12.f && HasLineOfSight(player_,n.mark);
}

void Simulation::StartNorthActor(unsigned i) {
  auto& e=watchActors_[i];e=Enemy{};
  e.id=i?N::officer:N::messenger;
  e.kind=i?EnemyKind::Captain:EnemyKind::Raider;
  e.rank=1;e.health=e.MaxHealth();
  e.position=e.home=Anchor(watch_.north,i);
  e.facing=i?1.77f:-.675f;
}
void Simulation::OrderNorth(WatchOrder order) {
  const auto v=Watch();
  auto& n=watch_.north;
  if(!v.Paid() || n.paid)return;
  const bool coach=order==WatchOrder::North;
  if(coach && (!(v.atVillage || v.atPass) || !CanTakeCoach())) {
    message_="Leave from Dawnwatch or the south gate after combat.";return;
  }
  if(!n.Started()) {
    if(!CanTakeCoach() || (!coach && (Distance(player_,N::start)<10 || Distance(player_,N::meeting)<9))) {
      message_="Read the orders on safe ground outside the north road.";return;
    }
    n.phase=P::Waiting;
    StartNorthActor(0);StartNorthActor(1);
    target_=friendlyTarget_=-1;
  }
  watch_.tracking=true;trackedHunt_=-1;
  if(coach) {
    player_=N::drop;facing_=-.675f;
    StopMovement();frostSeconds_=0;target_=friendlyTarget_=-1;
    feedback_.clear();lootReport_={};
  }
  message_=n.phase==P::Waiting?"Follow the lantern or attack the courier.":"Return to the northern signal post.";
}
Vec2 Simulation::NorthObjective() const {
  const auto n=Watch().north;
  if(n.Clear())return N::signal;
  if(n.fallen&1)return watchActors_[1].position;
  return n.mark;
}
void Simulation::EngageNorth(unsigned id) {
  auto& n=watch_.north;
  if(!n.Active() || n.Fight())return;
  // A hit before the exchange pins the runner where the blow landed.
  const bool isolated=id==N::messenger && n.phase!=P::Exchange && n.phase!=P::Password;
  n.phase=isolated?P::Intercept:P::Exposed;
  n.raising=n.suspicion=0;
  if(!isolated) {
    for(unsigned i=0;i<2;++i) {
      auto& e=watchActors_[i];
      if(Distance(e.position,player_)<=12 && HasLineOfSight(e.position,player_))e.state=EnemyState::Pursuing;
    }
    EmitVisual(CombatVisualKind::WatchAlarm,N::signal,2.4f,0);
    message_="The post is alerted. Both guards are armed!";
  } else message_="Courier intercepted. The captain is isolated.";
}

bool Simulation::SignalInteraction() {
  const auto v=Watch().north;
  if(!v.nearSignal)return false;
  if(!v.Clear()) {message_="Learn the password or defeat the guards first.";return true;}
  if(!Grounded() || Dashing() || Attacking() || CastingRecovery() || care_.Threatened()) {
    message_="Break pursuit before lighting the signal.";return true;
  }
  if(v.raising<=0) {
    care_.Stop();StopMovement();watch_.north.raising=N::signalTime;
    message_="Changing the signal. Stay by the brazier.";
  }
  return true;
}
void Simulation::AdvanceNorth(float dt,const Command& c) {
  auto& n=watch_.north;
  if(dt<=0 || health_<=0) {if(health_<=0)n.raising=0;return;}
  auto& courier=watchActors_[0];
  auto& officer=watchActors_[1];
  if(n.raising>0) {
    if(!Grounded() || Dashing() || Attacking() || CastingRecovery() || damagedThisUpdate_ ||
       c.cancelCast || c.haltMovement || c.jump || c.ability>=0 || c.usePotion ||
       std::hypot(c.movement.x,c.movement.z)>.001f || !Watch().north.nearSignal) {
      n.raising=0;message_="Signal interrupted. Press E to retry.";
    } else if((n.raising-=dt)<=.00002f) {
      const int before=Level();
      n.raising=0;n.paid=true;watch_.tracking=false;
      target_=friendlyTarget_=-1;
      gold_+=n.Reward();
      Emit(FeedbackKind::Experience,player_,N::xp);
      EmitVisual(CombatVisualKind::WatchPaid,N::signal,2.5f,0);
      RestoreForLevel(before);
      message_=n.phase==P::Password?"Password accepted. The garrison has withdrawn.":
        n.phase==P::Intercept?"The courier never delivered his orders. The road is safe.":"The warning fire is out. The road is safe.";
      return;
    }
  }
  if(n.Fight())return;
  const auto v=Watch().north;
  if(n.phase==P::Waiting) {
    if(v.range>6 || !v.seen)return;
    n.phase=P::Shadow;
    message_="Keep the lantern in sight. Step back when he looks around.";
  }
  if(n.phase==P::Password) {
    n.withdraw=std::min(6.f,n.withdraw+dt);
    Walk(courier,Anchor(n,0),0,dt);
    Walk(officer,Anchor(n,1),-.08f,dt);
    return;
  }
  const bool exposed=v.seen && v.range<v.radius;
  if(n.phase!=P::Running) {
    n.suspicion=std::clamp(n.suspicion+(exposed?dt:-1.6f*dt),0.f,N::warning);
    if(n.suspicion>=N::warning-.00001f) {
      if(n.phase==P::Exchange) {EngageNorth(N::officer);return;}
      n.phase=P::Running;
      message_="Spotted! Hit the runner before he reaches the captain.";
    }
  }
  if(n.Moving()) {
    const bool running=n.phase==P::Running;
    if(v.seen && !running && !exposed)n.observed=std::min(N::recall,n.observed+dt);
    n.clock=std::min(duration,n.clock+dt*(running?1.55f:1.f));
    // A fleeing runner skips the stops without jumping along the road.
    if(running) {
      if(n.clock>2.8f && n.clock<4.1f)n.clock=4.1f;
      if(n.clock>7.3f && n.clock<8.6f)n.clock=8.6f;
    }
    const float turn=running?0.f:TurnBack(n.clock);
    Walk(courier,Anchor(n,0),-.675f+turn*3.06f,dt);
    if(n.clock<duration)return;
    if(running){EngageNorth(N::officer);return;}
    n.phase=P::Exchange;
    message_="Stay within earshot and listen for the password.";
    return;
  }
  Walk(courier,N::meeting,-1.36f,dt);
  n.exchange=std::min(N::window,n.exchange+dt);
  const bool listening=v.seen && !exposed && v.range<=10 && n.observed>=N::recall-.0001f;
  if(listening)n.heard=std::min(N::listen,n.heard+dt);
  if(n.heard>=N::listen-.0001f) {
    n.heard=N::listen;n.phase=P::Password;n.suspicion=0;
    message_="Password heard. Light the brazier by the hall.";
    EmitVisual(CombatVisualKind::ReserveReady,N::signal,1.9f,0);
  } else if(n.exchange>=N::window-.0001f)EngageNorth(N::officer);
}

void Simulation::SaveNorth(std::ostream& out) const {
  const auto& n=watch_.north;
  out<<"NORTH "<<int(n.phase)<<' '<<n.paid<<' '<<n.clock<<' '<<n.suspicion<<' '
     <<n.observed<<' '<<n.heard<<' '<<n.exchange<<' '<<n.withdraw<<'\n';
}
bool Simulation::LoadNorth(std::istream& in) {
  auto& n=watch_.north;
  std::string tag;int phase=0;
  if(!(in>>tag>>phase>>n.paid>>n.clock>>n.suspicion>>n.observed>>n.heard>>n.exchange>>n.withdraw) ||
     tag!="NORTH" || phase<=0 || phase>int(P::Password))return false;
  n.phase=P(phase);
  const auto valid=[](float x,float top){return std::isfinite(x) && x>=0 && x<=top;};
  if(!valid(n.clock,duration) || !valid(n.suspicion,N::warning) || !valid(n.observed,N::recall) ||
     !valid(n.heard,N::listen) || !valid(n.exchange,N::window) || !valid(n.withdraw,6.f))return false;
  if(n.paid && !(n.Fight() || n.phase==P::Password))return false;
  if(n.phase==P::Waiting && (n.clock || n.observed || n.suspicion))return false;
  if(n.Moving() && n.clock>=duration)return false;
  if((n.phase==P::Running && n.suspicion<N::warning-.00001f) ||
     (n.phase==P::Shadow && n.suspicion>=N::warning) ||
     (n.phase==P::Intercept && n.clock>=duration) || (n.Fight() && n.suspicion))return false;
  if((n.phase==P::Exchange || n.phase==P::Password) && n.clock!=duration)return false;
  if(n.clock<duration && (n.heard || n.exchange || n.withdraw))return false;
  if(n.observed>n.clock+.001f || n.heard>n.exchange+.001f || (n.heard && n.observed<N::recall-.0001f))return false;
  if(n.phase==P::Password && (n.heard<N::listen || n.suspicion))return false;
  if(n.phase==P::Exchange && (n.heard>=N::listen || n.exchange>=N::window))return false;
  if(n.withdraw>0 && n.phase!=P::Password && n.phase!=P::Exposed)return false;
  return true;
}
}
