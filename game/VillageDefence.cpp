#include "game/Simulation.h"
#include <cmath>
#include <istream>
#include <ostream>

namespace rpg {
namespace {
using D=VillageDefence;
using P=D::Phase;
using K=CombatVisualKind;
float Distance(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
}

void Simulation::DescribeDefence(GateWatch& view) const {
  auto& d=view.defence;
  d.atScout=view.raid.nearScout;
  d.atGate=Distance(player_,D::rally)<3.75f && HasLineOfSight(player_,D::rally);
  if(d.Report() || d.Secured())d.goal=BrokenSeal::scout;
  if(d.Assault()) {
    for(unsigned i=0;i<2;++i)
      if(Distance(player_,D::winch[i])<=2.4f && HasLineOfSight(player_,D::winch[i]))d.station=int(i);
    d.liveRam=watchActors_[0].health>0;
    for(unsigned i=0;i<d.Count();++i)if(watchActors_[i].health>0){d.goal=watchActors_[i].position;break;}
  }
  d.range=Distance(player_,d.goal);
}

void Simulation::OrderDefence(WatchOrder order) {
  auto& d=watch_.defence;
  const auto& raid=watch_.raid;
  if(!raid.Paid() || !d.Dormant() || !Watch().atVillage || !CanTakeCoach())return;
  const unsigned divert=order==WatchOrder::DivertBow?2:order==WatchOrder::DivertBlade?3:0;
  if((divert!=0)!=raid.Seal() || (!divert && order!=WatchOrder::Muster))return;
  d.phase=P::Rally;
  d.diverted=divert;
  d.stock=d.reserve=D::Powder(raid);
  watch_.tracking=true;trackedHunt_=-1;
  message_="Defend Dawnwatch. Sound the horn at the south barricade.";
}

void Simulation::PlaceBesieger(unsigned slot) {
  const auto& d=watch_.defence;
  auto& a=watchActors_[slot];
  a=Enemy{};
  a.position=a.home=D::Origin(slot);
  a.id=d.Id(slot);
  if(slot==0) {
    a.kind=EnemyKind::Raider;
    a.state=EnemyState::Pursuing;
  } else if(slot==1) {
    a.kind=d.wave==2?EnemyKind::Captain:d.wave==1?EnemyKind::Reaver:EnemyKind::Raider;
    a.rank=1;
  } else a.kind=d.wave==1?EnemyKind::Wraith:EnemyKind::Raider;
  a.health=a.MaxHealth();
}

bool Simulation::DefenceInteraction() {
  const auto v=Watch().defence;
  auto& d=watch_.defence;
  if(d.Ready() && v.atGate) {
    if(!CanTakeCoach()){message_="Wait for combat to end before sounding the horn.";return true;}
    const bool retry=d.Breach();
    d.phase=P::Assault;
    d.stock=d.reserve;
    d.wall=d.checkpoint;
    d.charge=d.recoil=d.bolt=d.cooldown=d.impact=d.burst=d.fall=0;
    d.incendiary=false;
    if(!retry && d.wave) {
      const auto heal=std::min(MaxHealth()-health_,35.f);
      health_+=heal;
      if(heal>0)Emit(FeedbackKind::Heal,player_,int(heal));
    }
    for(unsigned i=0;i<d.Count();++i)PlaceBesieger(i);
    target_=friendlyTarget_=-1;
    watch_.tracking=true;trackedHunt_=-1;
    EmitVisual(K::MusterHorn,D::rally,1.8f,0);
    message_=d.diverted==d.wave+1?"The false order worked. One less escort.":"The ram is rolling. Destroy it before the gate falls!";
    return true;
  }
  if(d.Assault() && v.station>=0 && v.liveRam) {
    if(!v.CanFire() || !Grounded() || Dashing() || Attacking() || CastingRecovery() || Channeling()) {
      message_="Fire between attacks when the winch is ready.";
      return true;
    }
    d.incendiary=v.station==1 && d.stock>0;
    if(d.incendiary)--d.stock;
    d.bolt=D::flight;d.cooldown=D::reload;
    d.right=v.station==1;
    EmitVisual(K::BallistaShot,D::winch[v.station],1.25f,3.14f);
    message_=d.incendiary?"Powder shot away!":"Chain bolt away!";
    return true;
  }
  if(d.Report() && v.atScout) {
    if(!CanTakeCoach()){message_="Return to the scout when the road is safe.";return true;}
    const auto before=Level();
    d.phase=P::Secured;
    watch_.tracking=false;
    gold_+=d.Reward();
    Emit(FeedbackKind::Experience,player_,D::xp);
    EmitVisual(K::WatchPaid,BrokenSeal::scout,1.4f,0);
    RestoreForLevel(before);
    message_="Dawnwatch stands. The south road is open again.";
    return true;
  }
  return false;
}

// Called on the same substeps as spells and crowd control. A root, stun
// or snare delays the blow only for the portion of time it actually covers.
void Simulation::AdvanceRam(Enemy& ram,float dt,float frameTail) {
  auto& d=watch_.defence;
  ram.movementSpeed=0;
  if(!d.Assault() || !d.wall || ram.stunned>0 || ram.rooted>0)return;
  if(ram.snared>0)dt*=.45f;
  if(ram.position.z<D::contactZ) {
    const float speed=.94f+.14f*d.wave;
    const float step=std::min(dt,(D::contactZ-ram.position.z)/speed);
    ram.position.z=std::min(D::contactZ,ram.position.z+step*speed);
    ram.movementSpeed=speed;
    ram.movementDistance+=speed*step;
    dt-=step;
  }
  if(dt<=0)return;
  if(d.recoil>0) {
    const float spent=std::min(dt,d.recoil);
    dt-=spent;d.recoil-=spent;
  }
  if(dt>0 && !d.charge)EmitVisual(K::RamBrace,ram.position,1.2f,0,ram.id,frameTail+dt);
  d.charge+=dt;
  if(d.charge<D::brace)return;
  const float tail=d.charge-D::brace;
  d.recoil=D::rearm-tail;
  d.charge=0;d.impact=1;
  d.wall=std::max(0,d.wall-d.Loss());
  EmitVisual(K::GateImpact,D::gate,1.2f,0,ram.id,frameTail+tail);
  if(Distance(player_,D::rally)<=D::shockRadius)
    DamagePlayer(18,0,frameTail+tail,ram.id,nullptr);
  if(d.wall && health_>0)message_="The ram struck the gate. Get clear of the next blow!";
}

void Simulation::AdvanceBolt(float dt) {
  auto& d=watch_.defence;
  d.bolt=std::max(0.f,d.bolt-dt);
  auto& ram=watchActors_[0];
  if(d.bolt || ram.health<=0)return;
  const float damage=std::min(ram.health,d.incendiary?145.f:52.f);
  ram.health-=damage;ram.hitFlash=.25f;
  ram.stunned=std::max(ram.stunned,d.incendiary?.7f:2.2f);
  d.charge=0;
  d.burst=1;
  Emit(FeedbackKind::Damage,ram.position,int(damage));
  EmitVisual(d.incendiary?K::ConvoyHit:K::ConvoyBlock,ram.position,1.1f,0);
  if(!ram.health) {
    if(TargetActor() && TargetActor()->id==ram.id)target_=-1;
    ram.state=EnemyState::Dead;ram.looted=true;ram.ForgetHunt();d.fall=1;
  }
}

void Simulation::AdvanceDefence(float dt) {
  auto& d=watch_.defence;
  for(float* time:{&d.impact,&d.burst,&d.fall,&d.cooldown})*time=std::max(0.f,*time-dt);
  if(!d.Assault())return;
  auto& ram=watchActors_[0];
  if(health_<=0 || !d.wall || Distance(player_,{0,-26})>16.f) {
    // The checkpoint is taken once per wave. A failed attempt cannot
    // farm repairs, plot rewards or powder by repeatedly ringing the horn.
    d.phase=P::Breach;
    d.charge=d.recoil=d.cooldown=d.bolt=d.burst=d.fall=0;
    d.stock=d.reserve;
    target_=friendlyTarget_=-1;
    if(health_>0)message_="The line broke. Sound the horn to retry this wave.";
    return;
  }
  if(ram.health<=0){d.wreck=ram.position;d.charge=d.recoil=d.bolt=0;}
  for(unsigned i=0;i<d.Count();++i)if(watchActors_[i].health>0)return;
  d.cooldown=0;d.stock=std::max(0,d.stock);d.reserve=d.stock;
  target_=friendlyTarget_=-1;
  if(d.wave+1==D::waves) {
    d.phase=P::Report;
    message_="The siege is over. Return to the scout for your pay.";
  } else {
    ++d.wave;
    d.phase=P::Rally;
    d.wall=d.checkpoint=std::min(100,d.wall+20);
    message_="The watch repaired the gate. Return to the horn for the next wave.";
  }
  EmitVisual(K::ReserveReady,D::rally,1.55f,0);
}

void Simulation::SaveDefence(std::ostream& out) const {
  const auto& d=watch_.defence;
  out<<"WALL "<<int(d.phase)<<' '<<d.diverted<<' '<<d.wave<<' '<<d.wall<<' '<<d.stock<<' '
     <<d.checkpoint<<' '<<d.reserve<<' '<<d.charge<<' '<<d.recoil<<' '<<d.cooldown<<' '
     <<d.bolt<<' '<<d.incendiary<<' '<<d.right<<'\n';
}
bool Simulation::LoadDefence(std::istream& in) {
  auto& d=watch_.defence;
  int phase=0;std::string tag;
  if(!(in>>tag>>phase>>d.diverted>>d.wave>>d.wall>>d.stock>>d.checkpoint>>d.reserve>>
       d.charge>>d.recoil>>d.cooldown>>d.bolt>>d.incendiary>>d.right) ||
       tag!="WALL" || phase<1 || phase>int(P::Secured))return false;
  d.phase=P(phase);
  const auto& r=watch_.raid;
  if(d.diverted>3 || d.diverted==1 || (d.diverted!=0)!=r.Seal() || d.wave>=D::waves ||
     d.checkpoint<=0 || d.checkpoint>100 || d.wall<0 || d.wall>d.checkpoint ||
     (!d.Breach() && !d.wall) || d.reserve<0 || d.reserve>D::Powder(r) || d.stock<0 || d.stock>d.reserve ||
     (d.wave==0 && (d.checkpoint!=100 || (!d.Report() && d.reserve!=D::Powder(r)))) ||
     ((d.Report() || d.Secured()) && d.wave+1!=D::waves) || (d.Rally() && d.wall!=d.checkpoint))return false;
  // A checkpoint is a real surviving wall plus one repair per wave.
  // Reject fabricated health, even if it fits inside the nominal 0..100.
  const auto repaired=[](int start,int loss,int result) {
    for(int h=start;h>0;h-=loss)if(std::min(100,h+20)==result)return true;
    return false;
  };
  if(d.wave==1 && !repaired(100,22,d.checkpoint))return false;
  if(d.wave==2) {
    bool reachable=false;
    for(int h=100;h>0;h-=22)reachable|=repaired(std::min(100,h+20),29,d.checkpoint);
    if(!reachable)return false;
  }
  if(d.wall && (d.checkpoint-d.wall)%d.Loss()!=0)return false;
  if(!(d.charge>=0 && d.charge<D::brace && d.recoil>=0 && d.recoil<=D::rearm &&
       d.cooldown>=0 && d.cooldown<=D::reload && d.bolt>=0 && d.bolt<=D::flight) ||
       (d.charge && d.recoil) || (d.incendiary && !d.right) || (d.bolt && (std::abs(d.cooldown-d.bolt-(D::reload-D::flight))>.001f ||
       (d.incendiary && (!d.right || d.stock>=d.reserve)))))return false;
  if(!d.Assault() && (d.bolt || d.charge || d.recoil || d.cooldown || d.stock!=d.reserve))return false;
  return true;
}
}
