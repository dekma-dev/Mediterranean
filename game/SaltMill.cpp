#include "game/Simulation.h"
#include <istream>
#include <ostream>

namespace rpg {
namespace {
using M=SaltMill;
using S=M::Stage;
using O=WatchOrder;
using K=CombatVisualKind;
}
void Simulation::DescribeMill(GateWatch& view)const {
  auto& m=view.mill;
  m.signals=view.quay.beacon;
  m.alternate=view.fever.thunder;
  auto near=[&](Vec2 p){return M::Distance(player_,p)<=2.15f && HasLineOfSight(player_,p);};
  m.atWheel=near(M::capstan);m.atDesk=near(M::desk);m.atLea=view.quay.atLea; // Same handoff radius as the preceding receipt.
  m.nearby=M::Distance(player_,M::centre)<25.f;
  for(int i=0;i<3;++i)if(near(M::bays[i]))m.bay=i;
  m.onPad=M::OnValve(player_,m.Pad()) && Grounded();
  m.inBlast=m.Fighting() && !m.Latched() && M::Hit(player_,m.Pad(),!m.Shield());
  if(m.Search())m.goal=M::bays[1]; // The atlas shows all three bays, not the answer.
  if(m.stage==S::Primed)m.goal=M::capstan;
  if(m.Fighting())m.goal=m.Latched()?watchActors_[0].position:M::valves[m.Pad()];
  if(m.stage==S::Vault || m.stage==S::Choice)m.goal=M::desk;
  if(m.Report() || m.Paid())m.goal=FeverWard::cot;
  m.range=M::Distance(m.goal,player_);
}

void Simulation::OrderMill(WatchOrder order) {
  auto& m=watch_.mill;
  if(!watch_.quay.Paid() || m.Paid() || !CanTakeCoach())return;
  const auto w=Watch();
  if(order==O::SaltRoad) {
    if(m.Report() || !(w.atVillage || w.convoy.atCart || w.mill.atLea))return;
    if(m.Offer())m.stage=S::Search;
    player_=M::landing;facing_=0;StopMovement();frostSeconds_=0;
    target_=friendlyTarget_=-1;feedback_.clear();lootReport_={};
    message_=m.Search()?(w.mill.signals?"Echo the keeper's call on the three hanging bells.":"Find the shipment with the same notches as the seal."):
      m.stage==S::Primed?"The sluice is unlocked. Turn the wheel.":"Read the buyer's receipt at the north desk.";
  } else if((order==O::Warrant || order==O::Medicine) && m.stage==S::Choice && w.mill.atDesk) {
    m.cargo=order==O::Medicine?M::Cargo::Medicine:M::Cargo::Warrant;
    m.stage=S::Report;
    EmitVisual(K::WatchCut,M::desk,1.2f,0);
    message_=m.HasMedicine()?"Two doses saved. Take the broken seal to Lea.":"The case is still sealed. Bring Lea the warrant.";
  } else return;
  watch_.tracking=true;trackedHunt_=-1;
}

void Simulation::PlaceMiller() {
  auto& e=watchActors_[0];e=Enemy{};
  e.id=M::radek;e.kind=EnemyKind::Captain;e.rank=4;
  e.position=e.home={22,115.4f};e.health=e.MaxHealth();
  e.facing=3.14f;e.state=EnemyState::Pursuing;
}

bool Simulation::MillInteraction() {
  auto& m=watch_.mill;
  if(m.Fighting())return true;
  const auto v=Watch().mill;
  if(!((m.Search() && v.bay>=0) || (m.stage==S::Primed && v.atWheel) ||
       (m.stage==S::Vault && v.atDesk) || (m.Report() && v.atLea)))return false;
  if(!CanTakeCoach()){message_="Finish your action and leave combat first.";return true;}
  if(m.Search()) {
    const auto pos=M::bays[v.bay];
    const bool match=unsigned(v.bay)==v.Correct();
    m.strikes[v.bay]={1.65f,match};
    if(v.signals)EmitVisual(K::WatchAlarm,pos,1.52f,0);
    if(!match) {
      m.sequence=0;m.faults=std::min(3u,m.faults+1);
      EmitVisual(K::BarrierHit,pos,1.3f,0);
      message_=v.signals?"Wrong chime. Start the reply from the first note.":"A decoy full of salt. Check the notches again.";
      return true;
    }
    if(!v.signals)EmitVisual(K::WatchCut,pos,1.04f,0);
    if(v.signals && ++m.sequence<3) {
      message_="The miller answers. Ring the next bell.";return true;
    }
    m.stage=S::Primed;m.sequence=0;
    message_="The sluice is unlocked. Turn the wheel.";
  } else if(m.stage==S::Primed) {
    m.stage=S::Battle;m.opening=1;m.sector=watch_.quay.beacon?2:0;
    PlaceMiller();target_=friendlyTarget_=-1;
    watch_.tracking=true;trackedHunt_=-1;
    EmitVisual(K::MusterHorn,M::capstan,1.4f,0);
    message_="Stand on the lit valve until it locks. Reverse two jets to break his armour.";
  } else if(m.stage==S::Vault) {
    m.stage=S::Choice;
    EmitVisual(K::FocusingGlass,M::desk,1.15f,0);
    message_="Buyer: Provost Orsen. Choose what to save in F8.";
  } else if(m.Report()) {
    const int level=Level();
    m.stage=S::Paid;m.doses=m.HasMedicine()?2:0;
    watch_.tracking=false;gold_+=m.Reward();
    Emit(FeedbackKind::Experience,player_,M::xp);RestoreForLevel(level);
    EmitVisual(K::WatchPaid,FeverWard::cot,1.32f,0);
    message_=m.HasMedicine()?"Lea prepared two strong doses. Use Q when wounded.":"Lea has Orsen's seal. The watch can arrest him now.";
  }
  return true;
}

// Called at combat substep boundaries. Count only the fraction of a
// moving foot's segment inside the valve. Merely crossing the rim, jumping,
// or leaving before the latch engages must not bank a partial charge.
void Simulation::AdvancePressure(float step,float tail,Vec2 from,Vec2 to) {
  auto& m=watch_.mill;
  const auto socket=M::valves[m.Pad()];
  if(!m.Latched()) {
    const float dx=to.x-from.x,dz=to.z-from.z;
    const float x=from.x-socket.x,z=from.z-socket.z;
    const float a=dx*dx+dz*dz,b=x*dx+z*dz,c=x*x+z*z-M::radius*M::radius;
    const float disc=b*b-a*c;
    if(!Grounded() || Dashing() || (a<=1e-10f && c>0) || disc<0)m.hold=0;
    else {
      const float root=std::sqrt(std::max(0.f,disc));
      const float enter=a>1e-10f?std::clamp((-b-root)/a,0.f,1.f):0;
      const float leave=a>1e-10f?std::clamp((-b+root)/a,0.f,1.f):1;
      if(enter>0)m.hold=0;
      m.hold=std::min(M::holdTime,m.hold+step*(leave-enter));
      if(m.Latched())EmitVisual(K::HammerBrace,socket,1.16f,0,0,tail);
      else if(leave<1)m.hold=0;
    }
  }
  m.clock+=step;
  if(m.Remaining()>.000001f)return;
  auto& boss=watchActors_[0];
  m.spray=1;m.outlet=m.Pad();m.reversed=m.Latched();m.crossed=!m.Shield();
  if(m.reversed) {
    m.broken=std::min(2u,m.broken+1);
    boss.windup=0;boss.stunned=2.24f;boss.exposed=4.2f;
    EmitVisual(K::Quench,boss.position,1.78f,0,boss.id,tail);
    message_=m.Shield()?"One clamp broken. Hold the next valve.":"Pressure reversed. Strike Radek while he is exposed!";
  } else {
    EmitVisual(K::RamBrace,M::centre,1.38f,0,0,tail);
    EmitVisual(K::Quench,socket,.4f,0,0,tail);
    if(M::Hit(to,m.Pad(),m.crossed)) {
      m.faults=std::min(3u,m.faults+1);
      DamagePlayer(34,0,tail,M::radek,nullptr);
      message_="Scalded by the jet. Clear the red line or lock the valve.";
    }
  }
  m.clock=m.hold=0;
  m.sector=(m.sector+(watch_.quay.beacon?2:1))%3;
}
void Simulation::AdvanceMill(float dt) {
  auto& m=watch_.mill;
  for(auto& hit:m.strikes)hit.remaining=std::max(0.f,hit.remaining-dt);
  m.spray=std::max(0.f,m.spray-1.56f*dt);
  m.opening=std::max(0.f,m.opening-.68f*dt);
  if(!m.Fighting())return;
  const bool won=watchActors_[0].health<=0 && health_>0;
  if(!won && health_>0 && M::Distance(player_,M::centre)<=M::court)return;
  if(attackTarget_==M::radek)CancelAttack();
  target_=friendlyTarget_=-1;
  m.clock=m.hold=m.spray=0;m.broken=m.sector=0;
  m.stage=won?S::Vault:S::Primed;
  if(won) {
    EmitVisual(K::WatchArrival,M::desk,1.5f,0);
    message_="Read the buyer's receipt at the north desk.";
  } else if(health_>0)message_="The sluice is unlocked. Turn the wheel.";
}
void Simulation::SaveMill(std::ostream& out)const {
  const auto& m=watch_.mill;
  out<<"SALT "<<int(m.stage)<<' '<<int(m.cargo)<<' '<<m.sequence<<' '<<m.faults<<' '<<m.doses
     <<' '<<m.broken<<' '<<m.sector<<' '<<m.clock<<' '<<m.hold<<'\n';
}
bool Simulation::LoadMill(std::istream& in) {
  auto& m=watch_.mill;
  std::string tag;int stage=0,cargo=0;
  if(!(in>>tag>>stage>>cargo>>m.sequence>>m.faults>>m.doses>>m.broken>>m.sector>>m.clock>>m.hold) ||
     tag!="SALT" || stage<1 || stage>int(S::Paid) || cargo<0 || cargo>int(M::Cargo::Medicine) ||
     m.sequence>2 || m.faults>3 || m.doses>2 || m.broken>2 || m.sector>2)return false;
  m.stage=S(stage);m.cargo=M::Cargo(cargo);
  if((stage>=int(S::Report))!=(m.cargo!=M::Cargo::None) ||
     (m.sequence && !(m.Search() && watch_.quay.beacon)) ||
     (m.doses && !(m.Paid() && m.HasMedicine())))return false;
  if(!m.Fighting())return !m.broken && !m.sector && !m.clock && !m.hold;
  return health_>0 && M::Distance(player_,M::centre)<=M::court &&
    m.clock>=0 && m.clock<m.Period() && m.hold>=0 && m.hold<=std::min(m.clock,M::holdTime) &&
    (!m.hold || m.Latched() || M::OnValve(player_,m.Pad()));
}
}
