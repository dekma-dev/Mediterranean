#include "game/Simulation.h"
#include "game/Motion.h"
#include <istream>
#include <ostream>

namespace rpg {
namespace {
using C=SaltCutters;
using P=C::Stage;
using X=C::Crossing;
using K=CombatVisualKind;
using L=Lighthouse;
bool Decoy(const GateWatch& w){return w.light.orders==L::Orders::Decoy;}
void ResetPass(C& c) {
  c.clock=c.ball=c.cooldown=c.settle=c.snap=0;
}
void Fault(C& c){c.faults=std::min(4u,c.faults+1);}
}

void Simulation::DescribeCutters(GateWatch& w)const {
  auto& c=w.cutters;
  c.ambush=Decoy(w);
  c.nearby=w.light.nearby;
  if(c.stage==P::Rig) {
    // Either end of the boom can be fastened first.
    const bool east=c.rig==1 || (!c.rig && L::Dist(player_,C::guns[1])<L::Dist(player_,C::guns[0]));
    c.goal=C::guns[east];
  } else if(c.Running())c.goal=C::guns[c.Side()];
  else if(c.stage==P::Board)c.goal=C::bell;
  else if(c.Fighting()) {c.goal=L::centre;c.eta=c.Arrival(player_.z);}
  else if(c.stage==P::Report || c.Paid())c.goal=L::book;
  c.distance=L::Dist(player_,c.goal);
  c.here=c.nearby && c.distance<=C::reach && HasLineOfSight(player_,c.goal);
}

void Simulation::PlaceSkipper() {
  auto& e=watchActors_[0];e=Enemy{};
  e.id=C::skipper;e.kind=EnemyKind::Captain;e.rank=8;
  e.home=e.position={54.3f,169.2f};e.state=EnemyState::Pursuing;e.health=e.MaxHealth();
}

bool Simulation::CutterInteraction() {
  auto& c=watch_.cutters;
  if(c.Paid() || !WorldMap::Offshore(player_))return false;
  const auto v=Watch().cutters;
  if(c.Fighting())return true;
  if(!v.here) {
    if(c.Running() && !c.Snare() && L::Dist(player_,C::guns[1-c.Side()])<=C::reach)
      message_="Wrong battery. Follow the pilot's lantern.";
    return true;
  }
  if(c.Running()) {
    if(!c.CanFire() || !Grounded() || Dashing() || Attacking() || Channeling() || health_<=0)return true;
    c.ball=C::flight;c.cooldown=C::reload;
    EmitVisual(K::BallistaShot,v.goal,1.25f,0);
    message_="Chain shot away!";
    return true;
  }
  if(!CanTakeCoach()){message_="Finish your action and leave combat first.";return true;}
  c.ambush=Decoy(watch_);
  if(c.Offer() && c.ambush) {
    c.stage=P::Rig;
    EmitVisual(K::MusterHorn,L::console,1.2f,0);
    message_="The false light bought us time. Fasten the boom at both guns.";
  } else if(c.stage==P::Rig) {
    c.rig|=v.goal.x==C::guns[0].x?1u:2u;
    EmitVisual(K::HammerBrace,v.goal,1,0);
    if(c.rig==3)c.stage=P::Ready;
    message_=c.rig==3?"Boom secured. Signal the pilot from the wheel.":"One end fast. Cross to the other gun.";
  } else if(c.Offer() || c.stage==P::Ready) {
    c.stage=P::Run;
    EmitVisual(K::MusterHorn,L::console,1.4f,0);
    message_=c.Snare()?"Here they come. The boom will catch the first boat.":"The pilot drives them across the guns. Fire when the sight turns green.";
  } else if(c.stage==P::Board) {
    c.stage=P::Duel;target_=friendlyTarget_=-1;PlaceSkipper();
    EmitVisual(K::WatchAlarm,L::centre,1.5f,0);
    message_="Jump the chain twice to tear off Korda's armour.";
  } else if(c.stage==P::Report) {
    const auto level=Level();
    c.stage=P::Paid;watch_.tracking=false;gold_+=c.Reward();
    Emit(FeedbackKind::Experience,player_,C::xp);RestoreForLevel(level);
    EmitVisual(K::WatchPaid,L::book,1.5f,0);
    message_="The pilots have the channel back. The last hold carried a sealed tide ledger.";
    return true;
  }
  watch_.tracking=true;trackedHunt_=-1;return true;
}

void Simulation::AdvanceCutters(float dt) {
  auto& c=watch_.cutters;
  if(c.Running()) {
    if(health_<=0 || !WorldMap::Offshore(player_) || player_.z<159) {
      ResetPass(c);c.stage=P::Ready;
      if(health_>0)message_="The pilot is holding them offshore. Return to the wheel.";
      return;
    }
    c.snap=std::max(0.f,c.snap-dt);
    if(c.settle>0) {
      c.settle-=dt;
      if(c.settle>0)return;
      dt=-c.settle;ResetPass(c);
      if(++c.taken==3) {
        c.stage=P::Board;c.foremast=false;
        EmitVisual(K::WatchArrival,C::bell,1.3f,0);
        message_="Korda is coming ashore. Ring the boarding bell.";
        return;
      }
      message_=c.Flagship()?"Korda flies two sails. Cut the foremast, then fire again at the mainmast.":c.Side()?"East gun! The pilot has turned another runner.":"West gun! The pilot has turned another runner.";
    }
    // Stop on contact, including at a frame boundary. The sight and the
    // simulation both use the hull position at the end of the shell flight.
    const float slice=c.Snare()?std::min(dt,c.Window()-c.clock):c.ball?std::min(dt,c.ball):dt;
    c.clock+=slice;c.cooldown=std::max(0.f,c.cooldown-dt);
    const bool hitTest=c.ball>0 && slice>=c.ball;
    c.ball=std::max(0.f,c.ball-slice);
    if((c.Snare() && c.clock>=c.Window()) || (hitTest && std::abs(c.OffsetAt(c.clock)+c.MastOffset())<=c.AimWidth())) {
      if(c.Flagship() && !c.foremast) {
        c.foremast=true;c.snap=C::recoil-(dt-slice);
        c.clock+=dt-slice;
        EmitVisual(K::GateImpact,{C::guns[c.Side()].x,C::impactZ},1.51f,0);
        message_="Foremast down! Reload and lead the second mast.";
        return;
      }
      c.settle=C::recoil-(dt-slice);c.cooldown=0;
      EmitVisual(K::GateImpact,c.Hull(),1.2f,0);
      message_=c.Snare()?"The boom held! The crew is hauling her in.":"Mast down! The pilot takes the line.";
      return;
    }
    c.clock+=dt-slice;
    if(c.clock>=c.PassEnd()) {
      Fault(c);ResetPass(c);
      EmitVisual(K::MusterHorn,C::guns[c.Side()],1.3f,0);
      message_="Runner slipped through. The pilot is bringing her round again.";
    } else if(hitTest)message_="Short of the mast. Wait for the next firing window.";
    return;
  }
  if(!c.Fighting())return;
  const bool win=watchActors_[0].health<=0 && health_>0;
  if(!win && health_>0 && L::Dist(player_,L::centre)<=L::radius)return;
  if(attackTarget_==C::skipper)CancelAttack();
  target_=friendlyTarget_=-1;c.clock=0;c.plates=0;c.crossing=X::Waiting;
  c.stage=win?P::Report:P::Board;
  if(win) {
    EmitVisual(K::WatchArrival,L::book,1.5f,0);
    message_="Korda has fallen. Meet the pilot at the chart table.";
  } else if(health_>0)message_="The cutters are still ours. Ring the bell to challenge Korda again.";
}

// A single crossing per sweep, using the character's actual jump and the
// interpolated point of contact even when a dash moves across the cable.
void Simulation::AdvanceCable(float dt,float tail,Vec2 before,Vec2 after,float startY,float endY) {
  auto& c=watch_.cutters;
  const float initial=c.Line()-before.z;
  const bool start=c.clock<c.Rest();
  c.clock+=dt;
  if(start && c.clock>=c.Rest())EmitVisual(K::MusterHorn,C::bell,1,0,0,tail);
  const float final=c.Line()-after.z;
  if(c.crossing==X::Waiting && initial>=0 && final<=0) {
    const float u=initial>final?initial/(initial-final):0;
    const float when=tail+(1-u)*dt;
    const Vec2 contact{before.x+(after.x-before.x)*u,before.z+(after.z-before.z)*u};
    if(startY+(endY-startY)*u>=C::clearance) {
      c.crossing=X::Cleared;
      auto& e=watchActors_[0];
      e.windup=0;e.stunned=2.55f;e.exposed=3.2f;
      if(c.Shield()) {
        ++c.plates;e.health-=C::breach;
        Emit(FeedbackKind::Damage,e.position,C::breach);
        message_=c.Shield()?"One clasp left. Jump the next chain!":"Armour torn away! Strike Korda!";
      } else Emit(FeedbackKind::Interrupt,e.position);
      EmitVisual(K::BallistaShot,e.position,1.4f,0,0,when);
    } else {
      c.crossing=X::Tripped;Fault(c);
      EmitVisual(K::GateImpact,contact,.42f,0,0,when);
      DamagePlayer(39,0,when,C::skipper,nullptr);
      if(health_>0)message_="The chain caught your feet. Jump just before it reaches you.";
    }
  }
  if(c.clock>=c.Period()-.000001f){c.clock=0;c.crossing=X::Waiting;}
}

void Simulation::SaveCutters(std::ostream& out)const {
  const auto& c=watch_.cutters;
  out<<"REEF "<<int(c.stage)<<' '<<c.rig<<' '<<c.taken<<' '<<c.faults<<' '<<c.clock<<' '
     <<c.ball<<' '<<c.cooldown<<' '<<c.settle<<' '<<c.plates<<' '<<int(c.crossing)<<' '<<c.foremast;
  // The jump is gameplay state here. A quickload over a live cable must not
  // place the player on the ground. Other chapters retain their save format.
  if(c.Fighting())out<<' '<<height_<<' '<<velocityY_<<' '<<airSpeedLimit_;
  out<<'\n';
}

bool Simulation::LoadCutters(std::istream& in) {
  auto& c=watch_.cutters;std::string tag;int stage=0,x=0;
  const auto valid=[](float f,float max){return std::isfinite(f) && f>=0 && f<=max;};
  if(!(in>>tag>>stage>>c.rig>>c.taken>>c.faults>>c.clock>>c.ball>>c.cooldown>>c.settle>>c.plates>>x>>c.foremast) ||
     tag!="REEF" || stage<1 || stage>int(P::Paid) || c.rig>3 || c.taken>3 || c.faults>4 ||
     c.plates>2 || x<0 || x>2 || !valid(c.clock,20) || !valid(c.ball,C::flight) ||
     !valid(c.cooldown,C::reload) || !valid(c.settle,C::recoil))return false;
  c.stage=P(stage);c.crossing=X(x);c.ambush=Decoy(watch_);
  if((c.stage==P::Rig?(!c.ambush || c.rig==3 || c.taken || c.faults):c.rig!=(c.ambush?3u:0u)) ||
     ((c.stage>=P::Board)!=(c.taken==3)) || (c.Snare() && c.faults) ||
     (c.foremast && !c.Flagship()) || (c.Flagship() && c.settle && !c.foremast) ||
     (!c.Running() && (c.ball || c.cooldown || c.settle)) ||
     (!c.Fighting() && (x || c.plates)) ||
     (c.Busy() && (!WorldMap::Offshore(player_) || health_<=0)))return false;
  if(c.Running()) {
    if(player_.z<159 || c.clock>=c.PassEnd())return false;
    if(c.Snare())return !c.ball && !c.cooldown && c.clock<=c.Window() && (bool(c.settle)==(c.clock==c.Window()));
    if(c.settle)return !c.ball && !c.cooldown && std::abs(c.OffsetAt(c.clock)+c.MastOffset())<=c.AimWidth()+.0001f;
    if(c.ball && (c.clock+c.ball<C::flight-.0001f || c.clock+c.ball>c.PassEnd()+.0001f ||
        std::abs(c.cooldown-c.ball-(C::reload-C::flight))>.0002f))return false;
    return c.ball || !c.cooldown || (c.cooldown<=C::reload-C::flight+.0001f && c.clock+c.cooldown>=C::reload-.0002f);
  }
  if(!c.Fighting())return c.clock==0;
  if(!(in>>height_>>velocityY_>>airSpeedLimit_) || !valid(height_,1.081f) ||
     !valid(std::abs(velocityY_),motion::jumpSpeed+.001f) || !valid(airSpeedLimit_,7.001f) ||
     (!height_ && velocityY_!=0) || (height_ && std::abs(velocityY_*velocityY_+2*motion::gravity*height_-
        motion::jumpSpeed*motion::jumpSpeed)>.02f))return false;
  return L::Dist(player_,L::centre)<=L::radius && c.clock<c.Period() &&
    (x?c.clock>=c.Rest():c.Line()>=player_.z-.001f) &&
    (c.crossing!=X::Cleared || c.plates>0) && (c.crossing!=X::Tripped || c.faults>0);
}
}
