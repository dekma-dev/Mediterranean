#include "game/Simulation.h"
#include <istream>
#include <ostream>

namespace rpg {
namespace {
using T=TideLedger;
using P=T::Stage;
using B=T::Beat;
using E=T::Ending;
using K=CombatVisualKind;
bool Hold(const GateWatch& w){return w.light.orders==Lighthouse::Orders::Decoy;}
unsigned Suspect(const GateWatch& w) {
  // The original cover story and the state of the first hold name
  // different buyers. Never randomise between the two interviews or on load.
  return unsigned(Hold(w))*2+unsigned(w.toll.Deal());
}
void ClearDuel(T& t) {
  t.broken=0;t.beat=B::Bait;t.elapsed=0;t.stain={};t.flash=0;
}
}

const char* T::Clue(unsigned i)const {
  if(i==0)return suspect&1?"Two lamps above the scales.":"One lamp above the scales.";
  return suspect&2?"A blue pennant on the stall.":"An amber pennant on the stall.";
}
const char* T::Order()const {
  if(Offer())return "Meet the pilot at the drowned quay. The ledger names four buyers.";
  if(stage==P::Evidence)return hold?"Search both crates from the captured hold.":
    "Hear both fishers saved by the warning.";
  if(stage==P::Identify)return "Match both clues. An innocent accusation costs 15 gold.";
  if(stage==P::Ready)return "Ring the bell. Lure the fire away, then catch the bolt on the gold seal.";
  if(stage==P::Verdict)return "Take the ledger west for the bounty or east for the fishing fleet.";
  if(Paid())return ending==E::Fleet?"The fishers own their boats again. Their surgeon sent three field doses.":
    "The court seized the fleet and paid the full bounty.";
  switch(beat) {
    case B::Bait:return "Draw the fire away from the gold seal";
    case B::Locked:return "Leave the red circle. Run to gold!";
    case B::Catch:return safe?"Hold the seal!":
      "Catch the bolt on gold, outside the fire";
    case B::Shelter:return "Get inside the blue eye!";
    case B::Scatter:return "Leave the burning centre!";
    default:return "Sevran is exposed. Strike now!";
  }
}
const char* T::Prompt()const {
  if(!here || Fighting() || Paid())return "";
  switch(stage) {
    case P::Offer:return "E   SHOW THE LEDGER";
    case P::Evidence:return hold?"E   SEARCH THE CRATE":"E   HEAR THE WITNESS";
    case P::Identify:return "E   NAME THE BUYER";
    case P::Ready:return "E   SUMMON SEVRAN";
    case P::Verdict:return contact?"E   GIVE TO THE FISHERS":"E   HAND TO THE COURT";
    default:return "";
  }
}
void Simulation::DescribeLedger(GateWatch& w)const {
  auto& t=w.inquest;t.hold=Hold(w);t.suspect=Suspect(w);
  t.nearby=w.quay.atShore;
  float closest=10000;
  const auto offer=[&](Vec2 p,int i=0) {
    const float d=T::Dist(p,player_);
    if(d<closest){closest=d;t.goal=p;}
    if(d<=T::reach && HasLineOfSight(player_,p))t.contact=i;
  };
  switch(t.stage) {
    case P::Evidence:for(int i=0;i<2;++i)if(!(t.clues&(1u<<i)))offer(T::evidence[i],i);break;
    case P::Identify:for(int i=0;i<4;++i)if(!(t.ruledOut&(1u<<i)))offer(T::stalls[i],i);break;
    case P::Ready:offer(T::bell);break;
    case P::Duel:
      t.goal=t.Shield()?t.Pad():T::court;
      t.safe=t.Safe(player_);
      if(t.beat==B::Bait)t.stain=player_;
      break;
    case P::Verdict:for(int i=0;i<2;++i)offer(T::verdict[i],i);break;
    case P::Offer:offer(T::pilot);break;
    default:break;
  }
  t.here=t.contact>=0;t.distance=T::Dist(t.goal,player_);
}
void Simulation::SailToLedger() {
  const auto w=Watch();
  if(!w.cutters.Paid() || w.inquest.Paid() || !CanTakeCoach() || w.inquest.nearby ||
     !(w.light.nearby || w.atVillage || w.harbour.nearby || w.convoy.atCart || w.toll.nearby || w.mill.atLea))return;
  player_=DrownedQuay::landing;facing_=0;StopMovement();frostSeconds_=0;
  target_=friendlyTarget_=-1;feedback_.clear();lootReport_={};
  if(w.inquest.Active()){watch_.tracking=true;trackedHunt_=-1;}
  message_=w.inquest.Order();
}
void Simulation::PlaceBuyer() {
  auto& e=watchActors_[0];e=Enemy{};
  e.id=T::buyer;e.kind=EnemyKind::Captain;e.rank=9;
  e.home=e.position={-21,119};e.state=EnemyState::Pursuing;e.health=e.MaxHealth();
}
bool Simulation::LedgerInteraction() {
  auto& t=watch_.inquest;
  if(t.Paid() || t.Fighting())return t.Fighting();
  const auto v=Watch().inquest;
  if(!v.here)return false;
  if(!CanTakeCoach()){message_="Finish your action and leave combat first.";return true;}
  const auto bit=1u<<v.contact;
  if(t.Offer()) {
    t.stage=P::Evidence;
    message_=v.hold?"Pilot: The decoy kept the cargo dry. Check both seals on the stolen crates.":
      "Pilot: Your warning saved two crews. Ask them who collected the debt.";
  } else if(t.stage==P::Evidence) {
    t.clues|=bit;message_=v.Clue(v.contact);
    if(t.clues==3)t.stage=P::Identify;
  } else if(t.stage==P::Identify) {
    if(unsigned(v.contact)!=v.suspect) {
      t.ruledOut|=bit;
      message_="Wrong stall. The watch owes compensation.";
      EmitVisual(K::BarrierHit,v.goal,1,0);return true;
    }
    t.stage=P::Ready;
    message_="Sevran bought the debts. The quay bell calls him to account.";
  } else if(t.stage==P::Ready) {
    t.stage=P::Duel;t.hold=v.hold;ClearDuel(t);target_=friendlyTarget_=-1;
    PlaceBuyer();EmitVisual(K::WatchAlarm,T::court,1,0);message_=t.Order();
  } else {
    const int level=Level();
    t.ending=v.contact?E::Fleet:E::Treasury;t.stage=P::Paid;
    t.doses=v.contact?3u:0u;
    watch_.tracking=false;gold_+=t.Reward();
    Emit(FeedbackKind::Experience,player_,T::xp);RestoreForLevel(level);
    EmitVisual(K::WatchPaid,v.goal,1.3f,0);message_=t.Order();return true;
  }
  if(!t.Fighting())EmitVisual(K::WatchArrival,v.goal,1,0);
  watch_.tracking=true;trackedHunt_=-1;return true;
}

// The combat scheduler splits at the next tell. Contact is the interpolated
// player position on that exact boundary, including during a dash.
void Simulation::ResolveLedger(float dt,float tail,Vec2 contact) {
  auto& t=watch_.inquest;
  t.elapsed+=dt;
  if(t.elapsed<t.Duration()-.000001f)return;
  t.elapsed=0;t.flash=.43f;
  auto& e=watchActors_[0];
  const auto burst=[&](Vec2 p,bool caught,int damage) {
    EmitVisual(K::GateImpact,p,1,0,0,tail);
    if(caught)DamagePlayer(damage,0,tail,T::buyer,nullptr);
  };
  switch(t.beat) {
    case B::Bait:
      t.stain=contact;t.beat=B::Locked;
      EmitVisual(K::MusterHorn,t.stain,.55f,0,0,tail);
      break;
    case B::Locked:
      burst(t.stain,!t.Safe(contact),31);t.beat=B::Catch;
      break;
    case B::Catch: {
      const auto pad=t.Pad();
      if(t.Safe(contact)) {
        ++t.broken;e.health-=T::breach;e.windup=0;e.stunned=2.4f;
        Emit(FeedbackKind::Damage,e.position,T::breach);
        EmitVisual(K::BallistaShot,pad,1.5f,0,0,tail);
        EmitVisual(K::GateImpact,e.position,1.2f,0,0,tail);
        message_=t.broken==1?"One bond broken. The other seal is waking.":
          "The debt shield has fallen. Close in before the tide!";
      } else {
        burst(pad,true,32);
        if(health_>0)message_="The bolt escaped. Reach the seal before the flash.";
      }
      t.stain={};t.beat=t.Shield()?B::Bait:B::Shelter;
      break;
    }
    case B::Shelter:burst(T::court,!t.Safe(contact),42);t.beat=B::Scatter;break;
    case B::Scatter:
      burst(T::court,!t.Safe(contact),44);t.beat=B::Open;
      e.windup=0;e.stunned=3.2f;e.exposed=t.Duration();break;
    case B::Open:t.beat=B::Shelter;EmitVisual(K::WatchAlarm,T::court,1,0,0,tail);break;
  }
}
void Simulation::AdvanceLedger(float dt) {
  auto& t=watch_.inquest;
  if(!t.Fighting())return;
  t.flash=std::max(0.f,t.flash-dt);
  const bool won=health_>0 && watchActors_[0].health<=0;
  if(!won && health_>0 && T::Dist(player_,T::court)<=T::radius)return;
  if(attackTarget_==T::buyer)CancelAttack();
  target_=friendlyTarget_=-1;ClearDuel(t);
  t.stage=won?P::Verdict:P::Ready;
  if(won) {
    message_="Sevran has fallen. Who should own the fishing fleet?";
    EmitVisual(K::WatchArrival,T::bell,1.4f,0);
  } else if(health_>0)message_="The evidence is safe. Ring the bell for another hearing.";
}
void Simulation::SaveLedger(std::ostream& out)const {
  const auto& t=watch_.inquest;
  out<<"TIDES "<<int(t.stage)<<' '<<t.clues<<' '<<t.ruledOut<<' '<<int(t.ending)<<' '<<t.doses<<' '
     <<int(t.beat)<<' '<<t.broken<<' '<<t.elapsed<<' '<<t.stain.x<<' '<<t.stain.z<<'\n';
}
bool Simulation::LoadLedger(std::istream& in) {
  auto& t=watch_.inquest;
  std::string tag;int p=0,b=0,e=0;
  if(!(in>>tag>>p>>t.clues>>t.ruledOut>>e>>t.doses>>b>>t.broken>>t.elapsed>>t.stain.x>>t.stain.z) ||
     tag!="TIDES" || p<1 || p>int(P::Paid) || b<0 || b>int(B::Open) || e<0 || e>int(E::Fleet) ||
     t.clues>3 || t.ruledOut>15 || t.doses>3 || t.broken>2 ||
     !std::isfinite(t.elapsed) || !std::isfinite(t.stain.x) || !std::isfinite(t.stain.z))return false;
  t.stage=P(p);t.beat=B(b);t.ending=E(e);t.hold=Hold(watch_);
  if((t.stage==P::Evidence)!=(t.clues!=3) || (t.stage==P::Evidence && t.ruledOut) ||
     (t.ruledOut&(1u<<Suspect(watch_))) || t.Paid()!=(t.ending!=E::None) ||
     (t.doses && t.ending!=E::Fleet) || t.elapsed<0 || t.elapsed>=t.Duration())return false;
  if(!t.HasStain() && (t.stain.x || t.stain.z))return false;
  if(!t.Fighting())return !t.elapsed && !t.broken && t.beat==B::Bait;
  return health_>0 && T::Dist(player_,T::court)<=T::radius &&
    (t.Shield()==(t.beat<=B::Catch)) && (!t.HasStain() || T::Dist(t.stain,T::court)<=T::radius+.01f);
}
}
