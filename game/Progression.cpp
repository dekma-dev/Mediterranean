#include "game/Simulation.h"
#include "game/BuildRead.h"
#include <algorithm>
#include <cmath>

namespace rpg {
namespace {
float Distance(Vec2 a,Vec2 b) { return std::hypot(a.x-b.x,a.z-b.z); }
}

int Simulation::DefeatedCount() const {
  return static_cast<int>(std::count_if(enemies_.begin(),enemies_.end(),[](const Enemy& e) { return e.health<=0; }));
}

int Simulation::Experience() const {
  if(campaign_)return campaign_->Experience();
  // Each persistent objective contributes once. Loading or respawning cannot farm XP.
  return WildernessExperience()+40*((frontierCompleted_ || frontierActive_)?3:DefeatedCount())+250*frontierCompleted_+(quest_==Quest::Complete?60:0)+(HasWardArmor()?120:0);
}

int Simulation::Level() const {
  const int xp=Experience();
  int level=1;while(level<levelCap && xp>=levelExperience[level]) ++level;return level;
}

int Simulation::TalentPoints() const { return EarnedPoints()-TalentCount(build_); }

BuildStats Simulation::PreviewBuild(unsigned mask) const { return ReadBuildPreview(*this,mask); }
const char* Simulation::LoadoutStatus(const BuildCommand& command) const { return ReadLoadoutStatus(*this,command); }

void Simulation::ChangeBuild(const BuildCommand& command) {
 const auto status=LoadoutStatus(command);
 if (command.action==BuildAction::Store && std::string(status)=="Ready to store") {
  loadouts_[command.slot]=command.mask;
  message_="Build saved in loadout "+std::to_string(command.slot+1)+". Use F5 to save your expedition to disk.";
 } else if (command.action==BuildAction::Apply && std::string(status)=="Ready to apply") {
  build_=unsigned(command.mask);
  health_=std::min(health_,MaxHealth());
  message_="Build applied. Health and active cooldowns retained; unused points refunded.";
 } else message_=status;
}

const char* Simulation::TalentStatus(Talent talent) const {
 if (!ValidTalent(talent)) return "Unknown talent";
 if (HasTalent(talent)) return "Learned";
 const auto info=TalentDefinition(int(talent));
 if (Level()<info.level) return "Requires a higher level";
 if (info.prerequisite!=Talent::Count && !HasTalent(info.prerequisite)) return "Learn the previous talent first";
 if (TalentPoints()==0) return "No talent points available";
 const auto blocked=BuildChangeStatus();
 if (*blocked) return blocked;
 return "Ready to learn";
}

const char* Simulation::BuildChangeStatus() const {
 if (gate_.pair.Active()) return "Finish combat before changing talents";
 if (health_<=0) return "Recover before changing talents";
 if (!Grounded() || Dashing() || Channeling() || Attacking() || CastingRecovery()) return "Finish your current action";
 for(const auto& enemy:beasts_)if(enemy.health>0 && enemy.state==EnemyState::Pursuing)return "Finish combat before changing talents";
 if (sparring_ || attackFlash_>0 || hurtFlash_>0 ||
   std::any_of(enemies_.begin(),enemies_.end(),[](const Enemy& e) { return e.health>0 && e.state==EnemyState::Pursuing; }))
  return "Finish combat before changing talents";
 return "";
}

const char* Simulation::TalentResetStatus() const {
 if (!build_) return "No learned talents to reset";
 const auto blocked=BuildChangeStatus();
 return *blocked?blocked:"Ready to reset";
}

void Simulation::ResetTalents() {
 const auto status=TalentResetStatus();
 if (std::string(status)!="Ready to reset") { message_=status; return; }
 build_=0;
 health_=std::min(health_,MaxHealth());
 message_="Talents reset. Points refunded; health and cooldowns are not restored.";
}

void Simulation::LearnTalent(int index) {
 const auto talent=Talent(index);
 const auto status=TalentStatus(talent);
 if (std::string(status)!="Ready to learn") { message_=status; return; }
 build_|=1u<<unsigned(talent);
 // Point allocation changes future stats, never health or active cooldowns.
 message_=std::string("Learned ")+TalentDefinition(index).name+".";
}

void Simulation::Emit(FeedbackKind kind,Vec2 position,int amount,bool incoming) {
  if (feedback_.size()==24) feedback_.erase(feedback_.begin());
  feedback_.push_back({position,kind,amount,0,++feedbackSequence_,incoming});
}

void Simulation::EmitVisual(CombatVisualKind kind,Vec2 position,float height,float facing,EntityId actor,float elapsed) {
  if(visualEventCount_==visualEvents_.size()){++visualEventsDropped_;return;}
  if (visualEventCount_<visualEvents_.size()) {
    auto& event=visualEvents_[visualEventCount_++];event={kind,position,map_.Height(position)+height,facing,actor,elapsed};event.school=class_;
    event.source=player_;event.sourceHeight=WorldHeight();
    if(class_==ClassId::Scout && (kind==CombatVisualKind::DashStart || kind==CombatVisualKind::DashStop ||
        kind==CombatVisualKind::DashImpact))event.facing=std::atan2(-retreatDirection_.x,-retreatDirection_.z);
    const bool attack=kind==CombatVisualKind::SpellCast || kind==CombatVisualKind::Strike ||
      kind==CombatVisualKind::HeavyStrike || kind==CombatVisualKind::Hit || kind==CombatVisualKind::HeavyHit;
    event.ability=attack?attackAbility_:-1;
    if(attack)event.target=attackTarget_;
    if(kind==CombatVisualKind::CastStart) {
      event.ability=Attacking()?attackAbility_:CastingRecovery()?3:-1;
      if(Attacking())event.target=attackTarget_;
    }
    event.opening=attack && OpeningAttack();event.signature=attack && SignatureAttack();event.technique=attack && TechniqueAttack();event.heavy=attack && HeavyAttack();event.empowered=attack && attackEmpowered_;
    event.discipline=attack && attackConfluence_;
    if(kind==CombatVisualKind::Hit || kind==CombatVisualKind::HeavyHit) {
      event.primary=actor==attackTarget_;
      if(projectileReleased_){event.source=releaseOrigin_;event.sourceHeight=releaseHeight_;}
    }
    if(kind==CombatVisualKind::SpellCast) {
      if(projectileReleased_) {event.source=releaseOrigin_;event.sourceHeight=releaseHeight_;}
      for(const auto& enemy:Combatants()) if(enemy.id==attackTarget_) {event.destination=enemy.position;event.destinationHeight=enemy.ContactHeight();}
      if(sparring_ && trainer_.id==attackTarget_) event.destination=trainer_.position;
      for(const auto& dummy:dummies_) if(dummy.id==attackTarget_) event.destination=dummy.position;
      event.flight=(combat::Contact(HeavyAttack())-combat::StrokeStart(HeavyAttack()))/AttackRate();
    }
  }
}

void Simulation::RestoreForLevel(int previousLevel) {
  if (Level()<=previousLevel) return;
  health_=MaxHealth();
  Emit(FeedbackKind::LevelUp,player_,Level());
}

void Simulation::DamagePlayer(float damage,float incomingFacing,float visualElapsed,EntityId attacker,CombatVisualEvent* beastStrike) {
  if (health_<=0) return;
  if(class_==ClassId::Scout && evasion_>0) {
    if(beastStrike)beastStrike->beastOutcome=BeastOutcome::Evaded;
    evasion_=0;Emit(FeedbackKind::Miss,player_,0,true);
    const auto before=visualEventCount_;
    EmitVisual(CombatVisualKind::BarrierHit,player_,height_+1.2f,incomingFacing,0,visualElapsed);
    if(visualEventCount_>before)visualEvents_[before].evaded=true;
    message_="Evaded the incoming attack.";return;
  }
  const float incoming=std::max(1.f,damage-DamageReduction());
  if(gate_.pair.Active())gate_.pair.runs[gate_.pair.side].armour+=std::max(0.f,damage-incoming);
  const float caught=std::min(prayer_.strength,incoming);
  const bool answered=caught>0 && !prayer_.answered;
  prayer_.strength-=caught;
  const bool shattered=caught>0 && prayer_.strength<=0;
  if(answered) {
    prayer_.answered=true;
    discipline_.Prime(6,visualElapsed);
    EmitVisual(CombatVisualKind::DisciplineReady,player_,height_+1.f,facing_,0,visualElapsed);
  }
  if(shattered)prayer_={};
  // Prayer answers first. Consume the timed inscription before permanent armour.
  const float guardedByRune=rune_.Catch(incoming-caught,player_);
  const float permanent=std::min(barrier_,std::max(0.f,incoming-caught-guardedByRune));
  barrier_-=permanent;
  const float absorbed=caught+guardedByRune+permanent;
  const bool guarded=class_==ClassId::Warrior && absorbed>0 && discipline_.guard+visualElapsed>0 &&
    -std::cos(incomingFacing-facing_)>=.25f;
  if(guarded) {
    discipline_.guard=-1;discipline_.Prime(5,visualElapsed);
    const auto before=visualEventCount_;
    EmitVisual(CombatVisualKind::DisciplineReady,player_,height_+1.f,facing_,0,visualElapsed);
    // Bind the rebound to the attacker even if another foe is selected.
    if(visualEventCount_>before)visualEvents_[before].target=attacker;
  }
  if(absorbed>0 && class_==ClassId::Warrior) classResource_=std::min(CombatStyleInfo().capacity,classResource_+1);
  const float applied=std::min(sparring_?std::max(0.f,health_-1):health_,std::max(0.f,incoming-absorbed));
  if(beastStrike)beastStrike->beastOutcome=absorbed<=0?BeastOutcome::Hit:
    applied>0?BeastOutcome::Partial:BeastOutcome::Absorbed;
  health_-=applied;
  if(gate_.Active()){gate_.taken+=applied;gate_.absorbed+=absorbed;}
  if(ReplayActive()) {replayReport_.taken+=applied;replayReport_.absorbed+=absorbed;}
  if(applied>0) hurtFlash_=std::max(0.f,.25f-visualElapsed);
  damagedThisUpdate_=damagedThisUpdate_ || applied>0;
  if (sparring_) sparringTaken_+=int(applied);
  if(applied>0) Emit(FeedbackKind::Hurt,player_,static_cast<int>(applied));
  if(absorbed>0) Emit(FeedbackKind::Absorb,player_,static_cast<int>(absorbed));
  if(absorbed>0) {
    const auto before=visualEventCount_;
    EmitVisual(CombatVisualKind::BarrierHit,player_,height_+1.2f,incomingFacing,0,visualElapsed);
    if(visualEventCount_>before) {
      auto& e=visualEvents_[before];e.absorbed=absorbed;
      if(guarded || class_==ClassId::Priest)e.target=attacker;
      e.prayerContact=caught>0;e.prayerBroken=shattered;
    }
  }
  if (applied>0) {
    InterruptRecovery(CastFailure::Damage,visualElapsed);
    const auto before=visualEventCount_;
    EmitVisual(CombatVisualKind::Hurt,player_,height_+1.2f,incomingFacing,0,visualElapsed);
    if(beastStrike && visualEventCount_>before)visualEvents_[before].beastOutcome=beastStrike->beastOutcome;
  }
  if (Channeling()) { channelRemaining_=0; message_="Damage interrupted stabilization."; }
  if (health_==0) {
    chain_.Clear();discipline_.Clear();rune_.EndEncounter();retreatThreat_=0;
    frostSeconds_=0;
    classResource_=0;prayer_={};barrier_=0;evasion_=0;
    target_=-1; height_=0; velocityY_=0; attackFlash_=0; StopMovement();
    // Defeat suspends combat. Cancel every pending warning, including actors
    // already processed this update, before the remaining actors can advance.
    for (auto& enemy : CombatantsMutable()) {
      enemy.windup=enemy.movementSpeed=enemy.movementDistance=0;
    }
  }
  if (sparring_ && health_<=1) EndSparring("Yielded");
}
bool Simulation::CanEnterTrial() const {
    if(Hunting())return false;
    return !campaign_ && !watch_.lanterns.Busy() && !watch_.bread.Busy() && !watch_.camp.Busy() && !rune_.call.pending && !(health_<=0 || !Grounded() || ReplayActive() || sparring_ || questDialogue_!=QuestId::None ||
       care_.Threatened() || care_.active || care_.wait>0 || Attacking() || CastingRecovery() ||
       Dashing() || Channeling() || supplySite_>=0 || courtChannelSite_>=0 || watch_.work>0 || watch_.arrival>0 || watch_.north.Busy() || watch_.convoy.work || watch_.convoy.Defending() || watch_.night.Active() || watch_.raid.Fighting() || watch_.defence.Assault() || watch_.after.Busy() || watch_.vigil.InField() || watch_.wagon.Busy() || watch_.fever.Fighting() || watch_.quay.Fighting() || watch_.mill.Fighting() || watch_.inquest.Fighting() || watch_.cutters.Busy() || watch_.light.Busy() || watch_.harbour.Busy() || watch_.toll.Busy());
}
void Simulation::FitTrialPair(TrialPair pair) {
  const auto kit=pair.kits[pair.side];
  pair.runs[pair.side]={};
  gate_.pair=pair;
  inventory_=campaign_->inventory_.TrialOutfit(kit.temper);
  rune_.kind=kit.rune;
}
bool Simulation::BeginTrialPair(int tier,TrialPair::Kits kits) {
  if(campaign_ || tier>=BellRecords::peal || !trials_.Open(tier) || !kits[0].Valid() || !kits[1].Valid())return false;
  if((kits[0].temper!=Temper::None || kits[1].temper!=Temper::None) &&
      inventory_.TrialPieces().back()==Item::None)return false;
  if(!EnterGateDrill(tier))return false;
  FitTrialPair({kits,0});
  return true;
}
bool Simulation::SwapTrialKit() {
  if(gate_.practice || !gate_.pair.Active() || !gate_.Finished())return false;
  gate_.pair.side=1-gate_.pair.side;
  return EnterGateDrill();
}
bool Simulation::EnterGateDrill(int tier,IronBell::Lesson lesson) {
  if(gate_.practice)return false;
  // Retrying must never convert a rehearsal (including its loaned rune)
  // into a scored attempt, or skip the campaign unlock.
  using Lesson=IronBell::Lesson;
  const auto pair=gate_.pair;
  if(campaign_){tier=gate_.bell.tier;lesson=gate_.bell.lesson;}
  if(lesson!=Lesson::None) {
    if(lesson==Lesson::Storm) {
      if(tier!=BellRecords::storm)return false;
    } else if(lesson==Lesson::Cadence || lesson==Lesson::Crossfire) {
      if(tier!=BellRecords::peal)return false;
    } else if(tier!=BellRecords::choir || lesson<Lesson::Duet || lesson>Lesson::Echo)return false;
  } else if(tier && !trials_.Open(tier))return false;
  if(!campaign_) {
    if(!CanEnterTrial()) {
      message_="Leave combat and stand on safe ground to train.";
      return false;
    }
    campaign_=std::make_shared<const Simulation>(*this);
  } else {
    auto initial=campaign_;
    *this=*initial;
    campaign_=std::move(initial);
  }
  Respawn(false);
  // Existing passage between the old gatehouse and the watch hall.
  // Use the normal progression, equipment, spell and collision rules.
  bellStrikes_={};
  gate_={};gate_.phase=GateDrill::Phase::Approach;
  health_=std::ceil(MaxHealth()*.75f);
  player_=GateDrill::start;friendlyTarget_=-1;target_=0;
  visualEventCount_=visualEventsDropped_=0;
  lootReport_={};sparringReportTime_=replayReportTime_=0;
  frontierActive_=false;trackedHunt_=-1;
  if(tier) {
    gate_.bell.tier=tier;
    gate_.bell.lesson=lesson;
    if(pair.Active())FitTrialPair(pair);
    if(lesson==Lesson::Duet)rune_.kind=Rune::Storm;
    health_=MaxHealth();
    player_={IronBell::centre.x,IronBell::centre.z-3.5f};
    beasts_.clear();
    BeginBellWave(lesson==Lesson::Prisms || lesson==Lesson::Echo || gate_.bell.Cadence() || gate_.bell.Crossfire()?3:1);
    return true;
  }
  enemies_.assign(2,Enemy{});
  for(unsigned i=0;i<2;++i) {
    auto& e=enemies_[i];
    e.id=100+i;e.kind=i?EnemyKind::Reaver:EnemyKind::Wraith;
    e.position=e.home=i?Vec2{21.63f,-59.62f}:Vec2{20.35f,-56.72f};
    e.rank=std::max(1,Level()-1);
    e.health=e.MaxHealth();
    e.facing=std::atan2(player_.x-e.position.x,player_.z-e.position.z);
    e.attackCooldown=i?0:.55f;
  }
  message_="Gate drill. Break the lance and defeat both sentries.";
  return true;
}
bool Simulation::BindTrialPractice(const Simulation& result) {
  if(!campaign_ || !result.campaign_ || !gate_.bell.Active() || gate_.Finished() ||
     !result.gate_.Finished() || result.gate_.practice || gate_.bell.tier!=result.gate_.bell.tier ||
     gate_.bell.lesson!=result.gate_.bell.lesson || class_!=result.class_ || nickname_!=result.nickname_)return false;
  // A scored win may have unlocked the next bell since this checkpoint.
  // Autosaves and a direct return must see the real post-fight campaign.
  campaign_=result.campaign_;
  trials_=result.trials_;
  gate_.practice=true;
  return true;
}
bool Simulation::LeaveGateDrill() {
  if(!campaign_)return false;
  auto initial=campaign_;
  *this=*initial;
  visualEventCount_=visualEventsDropped_=0;
  message_="Training over. Campaign restored.";
  return true;
}
void Simulation::AdvanceGateDrill(float dt) {
  if(gate_.bell.Active()){AdvanceBell(dt);return;}
  using Phase=GateDrill::Phase;
  gate_.time+=dt;
  if(gate_.phase==Phase::Approach && gate_.time+.00002f>=GateDrill::ready) {
    gate_.time=std::max(gate_.time,GateDrill::ready);
    gate_.phase=Phase::Battle;
  }
  if(health_<=0)gate_.phase=Phase::Defeat;
  else if(enemies_[0].health<=0 && enemies_[1].health<=0)gate_.phase=Phase::Victory;
  else if(std::hypot(player_.x-GateDrill::start.x,player_.z-GateDrill::start.z)>11.f)gate_.phase=Phase::Boundary;
  else if(gate_.time>=GateDrill::limit+GateDrill::ready)gate_.phase=Phase::Timeout;
  if(!gate_.Finished())return;
  for(auto& e:enemies_) {e.windup=e.movementSpeed=0;e.path.clear();}
  StopMovement();
  care_={};
}

void Simulation::StartSparring() {
  rune_.Reset();
  friendlyTarget_=-1; CancelAttack();
  trainer_=Enemy{}; trainer_.kind=EnemyKind::Trainer; trainer_.id=200;
  trainer_.position=trainer_.home=WorldMap::trainingPost; trainer_.health=trainer_.MaxHealth();
  trainer_.state=EnemyState::Pursuing; sparring_=true; sparringRemaining_=30; sparringReportTime_=0;
  sparringDealt_=sparringTaken_=0; sparringResult_.clear(); target_=int(Combatants().size());
  message_="Sparring: 30 seconds. E stops. Nonlethal; no XP or loot. Potions are consumed normally.";
}
void Simulation::EndSparring(const char* result) {
  rune_.Reset();
  if (attackTarget_==trainer_.id) CancelAttack();
  sparring_=false; trainer_.windup=0; trainer_.path.clear(); target_=-1;
  sparringResult_=result; sparringReportTime_=8;
  message_=std::string("Sparring: ")+result+". Dealt "+std::to_string(sparringDealt_)+", taken "+std::to_string(sparringTaken_)+". No rewards or resource refunds.";
}

void Simulation::Respawn(bool atCamp) {
  rune_.Reset();
  watch_.lanterns.aid=watch_.lanterns.charge=0;
  watch_.bread.warmth=0;
  watch_.camp.Stop();
  if(watch_.bread.Busy()) {
    watch_.bread.caught&=~watch_.bread.Bit();
    watch_.bread.phase=BreadRun::Phase::Fallen;watch_.bread.elapsed=0;
  }
  watch_.alarm=watch_.work=watch_.delay=watch_.north.raising=watch_.convoy.work=0;
  chain_.Clear();discipline_.Clear();retreatThreat_=0;
  if(ReplayActive()) EndReplay(false);
  frostSeconds_=0;
  courtChannel_=0;courtChannelSite_=-1;
  classResource_=0;prayer_={};barrier_=0;evasion_=0;
  player_=WorldMap::spawn; height_=velocityY_=facing_=0; health_=MaxHealth();
  StopMovement();care_={};
  target_=-1; attackFlash_=hurtFlash_=channelRemaining_=0;
  cooldowns_.fill(0); potionCooldown_=0; feedback_.clear();
  for (auto& enemy : CombatantsMutable()) {
    if (enemy.health<=0) continue;
    enemy.position=enemy.home; enemy.health=enemy.MaxHealth(); enemy.state=EnemyState::Idle;
    enemy.windup=enemy.attackCooldown=enemy.hitFlash=enemy.repathTimer=0;
    enemy.snared=enemy.rooted=enemy.stunned=enemy.exposed=0;
    enemy.bossAttack=enemy.nextBossAttack=0;enemy.ForgetHunt();
    enemy.movementSpeed=enemy.movementDistance=0;
    enemy.path.clear(); enemy.waypoint=0;
  }
  if(atCamp) {
    player_=TrailCamp::ReturnPoint(watch_.camp.home);
    facing_=TrailCamp::ShelterSide(watch_.camp.home)<0?3.14159265f:0.f;
    --watch_.camp.loaves;
    message_="Recovered by your campfire. One loaf used.";
  } else message_="Returned to Dawnwatch. Quests, XP, equipment, gold, and loot retained.";
}

std::string Simulation::Objective() const {
  if(WatchVisible() && watch_.tracking) {
    const auto w=Watch();
    if(w.inquest.Active())return w.inquest.Order();
    if(w.cutters.Active()) {
      const auto& c=w.cutters;
      using Step=SaltCutters::Stage;
      if(!c.nearby)return "SALT CUTTERS\nTake the boat";
      if(c.stage==Step::Rig)return "SALT CUTTERS\nRig the boom";
      if(c.stage==Step::Ready)return "SALT CUTTERS\nSignal the pilot";
      if(c.Running())return c.Snare()?"SALT CUTTERS\nWatch the boom":c.Side()?"SALT CUTTERS\nEast gun":"SALT CUTTERS\nWest gun";
      if(c.stage==Step::Board)return "SALT CUTTERS\nRing the bell";
      if(c.Fighting())return c.Shield()?"SALT CUTTERS\nJump the chain":"SALT CUTTERS\nDefeat Korda";
      return "SALT CUTTERS\nMeet the pilot";
    }
    if(w.light.Active()) {
      const auto& l=w.light;
      using S=Lighthouse::Stage;
      if(!l.nearby)return "THE GLASS LIGHT\nTake the boat";
      if(l.stage==S::Search)return l.witness?"THE GLASS LIGHT\nFind the keeper":"THE GLASS LIGHT\nOpen the store";
      if(l.stage==S::Repair)return "THE GLASS LIGHT\nFit the lens";
      if(l.stage==S::Ready || l.Guiding())return "THE GLASS LIGHT\nGuide the ship";
      if(l.stage==S::Landing)return "THE GLASS LIGHT\nRing the bell";
      if(l.Fighting())return l.Shield()?"THE GLASS LIGHT\nBreak the mirrors":"THE GLASS LIGHT\nDefeat Veyr";
      return "THE GLASS LIGHT\nChoose the signal";
    }
    if(w.harbour.Active()) {
      const auto& a=w.harbour;
      using S=Anchorage::Stage;
      if(a.stage==S::Board)return a.inside?"BLACK SAIL\nGive the password":"BLACK SAIL\nRead the inventory";
      if(a.stage==S::Holds)return "BLACK SAIL\nFind the holds";
      if(a.Timed())return "BLACK SAIL\nCut both ropes";
      if(a.stage==S::Rally)return "BLACK SAIL\nRing the bell";
      if(a.Fighting())return a.Shield()?"BLACK SAIL\nBreak the chains":"BLACK SAIL\nDefeat Runa";
      return "BLACK SAIL\nLaunch the skiff";
    }
    if(w.toll.Active()) {
      const auto& t=w.toll;
      using Stage=Tollhouse::Stage;
      if(t.stage==Stage::Evidence)return t.proof==Tollhouse::Proof::Warrant?"BLACK TOLLHOUSE\nServe the warrant":
        t.proof==Tollhouse::Proof::Witness?"BLACK TOLLHOUSE\nFind the keeper":"BLACK TOLLHOUSE\nCopy the ledger";
      if(t.stage==Stage::Ready)return "BLACK TOLLHOUSE\nStart the lift";
      if(t.Racing())return "BLACK TOLLHOUSE\nStop the carriage";
      if(t.stage==Stage::Sealed)return "BLACK TOLLHOUSE\nConfront Orsen";
      if(t.Fighting())return "BLACK TOLLHOUSE\nDefeat the provost";
      return "BLACK TOLLHOUSE\nQuestion Orsen";
    }
    if(w.mill.Active()) {
      const auto& m=w.mill;
      using P=SaltMill::Stage;
      if(m.Search())return m.signals?"SALT MILL\nAnswer the bells":"SALT MILL\nFind the marked cargo";
      if(m.stage==P::Primed)return "SALT MILL\nOpen the sluice";
      if(m.Fighting())return m.Shield()?"SALT MILL\nReverse two jets":"SALT MILL\nDefeat Radek";
      if(m.stage==P::Vault)return "SALT MILL\nRead the receipt";
      if(m.stage==P::Choice)return "SALT MILL\nChoose the cargo in F8";
      return "SALT MILL\nReturn to Lea";
    }
    if(w.quay.Active()) {
      const auto& q=w.quay;
      using P=DrownedQuay::Stage;
      if(q.stage==P::Survey)return "DROWNED QUAY\nRead the wreck";
      if(q.stage==P::Chart)return "DROWNED QUAY\nChoose a route in F8";
      if(q.Crossing())return q.beacon?"DROWNED QUAY\nLight the mirrors":"DROWNED QUAY\nCut the chains";
      if(q.stage==P::Ready)return "DROWNED QUAY\nTurn the capstan";
      if(q.Fighting())return "DROWNED QUAY\nDefeat the guards";
      if(q.stage==P::Rescue)return "DROWNED QUAY\nFree the keeper";
      return "DROWNED QUAY\nReturn to Lea";
    }
    if(w.fever.Active()) {
      const auto& f=w.fever;
      using P=FeverWard::Phase;
      if(f.phase==P::Witness)return "FALSE CALL\nQuestion the driver";
      if(f.phase==P::Patient)return "FALSE CALL\nReach the field infirmary";
      if(f.phase==P::Counsel)return "FALSE CALL\nTune the fork in F8";
      if(f.phase==P::Armed)return "FALSE CALL\nSound the west bell";
      if(f.Tether())return "FALSE CALL\nBreak the three bells";
      if(f.Duel())return "FALSE CALL\nDefeat Miron";
      return "FALSE CALL\nReturn to Lea";
    }
    if(w.wagon.Active()) {
      const auto& d=w.wagon;
      if(d.Searching())return d.mirrors?"DAWN TRAIL\nAlign the gate mirrors":"DAWN TRAIL\nRead the wheel tracks";
      if(d.phase==DawnTrail::Phase::Found)return "DAWN TRAIL\nReach the missing wagon";
      if(d.Fighting())return "DAWN TRAIL\nDefeat the pillagers";
      if(d.Escort())return d.Armed()?"DAWN TRAIL\nHold the spring down":"DAWN TRAIL\nGuide the driver home";
      return d.Report()?"DAWN TRAIL\nReport to the scout":"DAWN TRAIL\nFree the driver";
    }
    if(w.vigil.Active()) {
      const auto& v=w.vigil;
      if(v.Report())return "LAST VIGIL\nReport to the scout";
      if(v.Ready())return "LAST VIGIL\nLight the gate brazier";
      if(v.Incoming())return v.Lane()?"LAST VIGIL\nDefend the east lamp":"LAST VIGIL\nDefend the west lamp";
      return v.Fighting()?"LAST VIGIL\nDefeat the night raiders":"LAST VIGIL\nRegroup at the gate";
    }
    if(w.after.Active()) {
      const auto& b=w.after;
      if(b.cargo.Road())return b.cargo.pulling?"THE FIRST LOAD\nTow the cart through the gate":"THE FIRST LOAD\nReturn to the cart";
      if(b.Report())return b.wood?"AFTER THE BELL\nReturn to the carpenter":"AFTER THE BELL\nReport to the scout";
      if(b.wood)return b.water?"AFTER THE BELL\nExtinguish the post":b.Hauling()?"AFTER THE BELL\nTow the timber":
        b.wet==3?"AFTER THE BELL\nRecover a beam":"AFTER THE BELL\nFetch water";
      return b.lit==3?"AFTER THE BELL\nOpen the lockbox":b.aiming?"AFTER THE BELL\nHold the beam steady":"AFTER THE BELL\nAlign the lamps";
    }
    if(w.defence.Active()) {
      const auto& d=w.defence;
      if(d.Report())return "DAWNWATCH UNDER SIEGE\nReport to the scout";
      if(d.Ready())return "DAWNWATCH UNDER SIEGE\nSound the horn";
      return d.liveRam?"DAWNWATCH UNDER SIEGE\nBreak the ram":"DAWNWATCH UNDER SIEGE\nDefeat the escort";
    }
    if(w.raid.Active()) {
      const auto& r=w.raid;
      if(r.Report())return "THE BROKEN SEAL\nReport to the scout";
      if(r.Searching())return r.Both()?"THE BROKEN SEAL\nChoose a plan in F8":r.trail?"THE BROKEN SEAL\nFollow the soot":"THE BROKEN SEAL\nExamine the press";
      return r.west?"THE BROKEN SEAL\nWestern road":"THE BROKEN SEAL\nEastern yard";
    }
    if(w.night.Active())return w.night.Escaped()?"NIGHT CROSSING\nBoard the coach":"NIGHT CROSSING\nGuide the wounded";
    if(w.convoy.Active()) {
      if(w.convoy.Defending())return "RELIEF CONVOY\nDefend the cart";
      if(w.convoy.Stopped())return "RELIEF CONVOY\nPress E by the cart";
      return "RELIEF CONVOY\nFollow the wagon";
    }
    if(w.north.Active()) {
      if(w.north.Clear())return "NORTHERN ORDERS\nRaise the signal by the hall";
      if(w.north.Fight())return "NORTHERN ORDERS\nSecure the outpost";
      return "NORTHERN ORDERS\nIntercept or follow the courier";
    }
    return w.Clear()?"THE SILENT BELL\nTake the ledger by the hall":
      w.CanRing()?"THE SILENT BELL\nCut the rope or stop the lookout":
      w.arrival>0?"THE SILENT BELL\nReinforcements approaching":"THE SILENT BELL\nClear the remaining guards";
  }
  if(trackedHunt_>=0 && !ReplayActive())return std::string(DescribeQuest(QuestId(int(QuestId::Hunt1)+trackedHunt_)).title)+"\n"+HuntSummary(trackedHunt_);
  return CampaignObjective();
}

std::string Simulation::CampaignObjective() const {
  if(anchorQuest_==AnchorQuest::Complete) {
    if(frontierCompleted_==frontierQuestCount && !ReplayActive()) return "THE FRONTIER RECONNECTED\nRevisit Radan, Ilar or Vesna for veteran rehearsals";
    const auto& quest=DescribeQuest(CurrentQuest());
    const int bearings=int(bool(surveyMask_&1))+int(bool(surveyMask_&2))+int(bool(surveyMask_&4));
    return std::string(quest.title)+"\n"+(!FrontierActive()?std::string("Speak to ")+quest.speaker:FrontierReady()?std::string("Report to ")+quest.speaker:
      CourtActive() && courtSeals_!=7?std::string("Court seals broken ")+std::to_string(3-CourtWardCount())+" / 3\nDefeat sentries / E at each seal":
      RitualActive()?(ritualStage_==0?"Press E beside the ridge beacon":std::string("Ritual wave ")+std::to_string(ritualStage_)+" / 3\n"+(DefeatedCount()==6?"Remain within the beacon circle":"Defeat both attackers")):
      SurveyActive()?"Bearings recorded "+std::to_string(bearings)+" / 3":ExpeditionActive()?"Sites secured "+std::to_string(int(bool(expeditionMask_&1))+int(bool(expeditionMask_&2))+int(bool(expeditionMask_&4)))+" / 3":"Enemies defeated "+std::to_string(DefeatedCount())+" / "+std::to_string(enemies_.size()));
  }
  if (quest_==Quest::Available) return "PATROL THE FRONTIER\nSpeak to the gold beacon keeper";
  if (quest_==Quest::Active) return "PATROL THE FRONTIER\nDefeat one raider north of the village";
  if (quest_==Quest::Return) return "PATROL THE FRONTIER\nReturn to the beacon keeper";
  if (anchorQuest_==AnchorQuest::Available) return "SECURE THE ASTRAL ANCHOR\nAccept the next quest at the beacon";
  if (anchorQuest_==AnchorQuest::Active) {
    if (DefeatedCount()<3) return "SECURE THE ASTRAL ANCHOR\nRaiders defeated "+std::to_string(DefeatedCount())+" OF 3";
    return "SECURE THE ASTRAL ANCHOR\nPress E at the northern crystal";
  }
  if (anchorQuest_==AnchorQuest::Return) return "SECURE THE ASTRAL ANCHOR\nReturn to the beacon for your reward";
  return "DAWNWATCH SECURED\nOptional: spar at the eastern training post";
}

Vec2 Simulation::ObjectivePosition() const {
  if(WatchVisible() && watch_.tracking)return WatchObjective();
  if(trackedHunt_>=0 && !ReplayActive())return HuntObjective(trackedHunt_);
  if(CourtActive() && courtSeals_!=7) {
    Vec2 nearest{};float best=10000;
    for(int i=0;i<3;++i) if(!(courtSeals_&(1u<<i))) {
      const auto p=WorldMap::courtSeals[i];const float d=Distance(player_,p);if(d<best){best=d;nearest=p;}
    }
    return nearest;
  }
  if(RitualActive() && ritualStage_<4) return WorldMap::ritualSite;
  if(ExpeditionActive() && expeditionMask_!=7) {
    Vec2 nearest{};float best=10000;
    for(int i=0;i<3;++i) if(!(expeditionMask_&(1u<<i))) {
      const auto p=ExpeditionSite(i);const float d=Distance(player_,p);if(d<best){best=d;nearest=p;}
    }
    return nearest;
  }
  if(SurveyActive() && surveyMask_!=7) {
    Vec2 nearest=WorldMap::surveySites[0];float best=1000;
    for(unsigned i=0;i<WorldMap::surveySites.size();++i) if(!(surveyMask_&(1u<<i))) {
      const auto p=WorldMap::surveySites[i];const float d=Distance(player_,p);
      if(d<best) {nearest=p;best=d;}
    }
    return nearest;
  }
  if ((FrontierActive() && !SurveyActive() && !ExpeditionActive() && DefeatedCount()<int(enemies_.size())) || quest_==Quest::Active || (anchorQuest_==AnchorQuest::Active && DefeatedCount()<3)) {
    Vec2 nearest=WorldMap::astralAnchor; float best=1000;
    for (const auto& enemy : enemies_) if (enemy.health>0 && Distance(player_,enemy.position)<best) {
      nearest=enemy.position; best=Distance(player_,nearest);
    }
    return nearest;
  }
  return frontierCompleted_==frontierQuestCount && !ReplayActive()?WorldMap::residents.back().position:anchorQuest_==AnchorQuest::Active?WorldMap::astralAnchor:QuestLocation(CurrentQuest());
}

bool Simulation::ReplayAvailable(QuestId id) const {
  const int chapter=int(id)-int(QuestId::Watch1);
  return !Hunting() && !ReplayActive() && !frontierActive_ && anchorQuest_==AnchorQuest::Complete &&
    (chapter==12 || chapter==14 || chapter==15) && frontierCompleted_>chapter;
}
void Simulation::BeginReplay() {
  if(!ReplayAvailable(questDialogue_)) return;
  replayChapter_=int(questDialogue_)-int(QuestId::Watch1);
  campaignEnemies_=enemies_;replayReport_={};replayReportTime_=0;
  expeditionMask_=courtSeals_=0;ritualStage_=0;ritualCharge_=courtChannel_=0;courtChannelSite_=-1;
  frostSeconds_=0;classResource_=0;prayer_={};barrier_=evasion_=0;
  rune_.Reset();
  PrepareFrontierEnemies(replayChapter_+1);CloseQuestDialogue();
  message_="Veteran rehearsal started. No XP or loot; health, potions and cooldowns are not refunded. Loading leaves the rehearsal.";
}
void Simulation::RestoreCampaignEncounter() {
  chain_.Clear();discipline_.Clear();retreatThreat_=0;
  enemies_=std::move(campaignEnemies_);replayChapter_=-1;
  expeditionMask_=courtSeals_=0;ritualStage_=0;ritualCharge_=courtChannel_=0;courtChannelSite_=-1;
  frostSeconds_=0;target_=-1;friendlyTarget_=-1;StopMovement();CancelAttack();CloseQuestDialogue();
}
void Simulation::EndReplay(bool victory) {
  if(!ReplayActive()) return;
  replayReport_.victory=victory;replayReportTime_=20;
  RestoreCampaignEncounter();classResource_=0;prayer_={};barrier_=evasion_=recoveryCast_=0;
  rune_.Reset();
  message_=victory?"Rehearsal complete. Campaign progress retained; no rewards granted.":
    "Rehearsal ended. Campaign progress retained; health and consumables are not refunded.";
}

std::string Simulation::InteractionPrompt() const {
  if(health_>0 && WatchVisible() && !sparring_ && watch_.hunt.Won() && !watch_.rescue.Saved() &&
     !Hunting() && WolfRescue::Near(player_))return watch_.rescue.Cue();
  if(health_>0 && WatchVisible() && !sparring_ && !Hunting() && TuskHunt::NearHorn(player_))
    return watch_.hunt.Won()?"E   Challenge the storm":"E   Sound the hunting horn";
  if(health_>0 && WatchVisible() && !sparring_ && watch_.bread.Delivered()) {
    const auto& c=watch_.camp;
    if(c.kindling>=0)return "LIGHTING THE FIRE / STAND STILL";
    if(c.Baking())return {};
    if(watch_.bread.ByHeat(player_))return c.loaves<TrailCamp::capacity?"E   BAKE TRAIL BREAD":"F8   FIND A CAMP";
    const int i=TrailCamp::Nearby(player_);
    if(i>=0 && !TrailCamp::AtFire(i,player_))return "Walk around the canvas to the fire.";
    if(i>=0)return i==c.home?"YOUR RETURN FIRE":c.loaves?"E   LIGHT THE RETURN FIRE":"BAKE BREAD FIRST";
  }
  if(health_>0 && WatchVisible() && !sparring_ && watch_.bread.Reachable(player_)) {
    if(watch_.bread.Dropped())return "E   RECOVER THE SACK";
    if(watch_.bread.Carrying())return "E   LOAD THE SACK";
    return "E   CALL FOR A SACK";
  }
  if(health_>0 && WatchVisible() && !sparring_ && watch_.lanterns.Near(player_)) {
    const auto& l=watch_.lanterns;
    if(l.Offered() && CanTakeCoach())return "E   ESCORT IVA";
    if(l.Down())return l.aid>0?"DRESSING THE WOUND / STAND STILL":"E   HELP IVA UP";
    if(l.phase==LanternRun::Phase::Report)return "E   TAKE THE LANTERN PAY";
  }
  if(health_>0 && WatchVisible() && watch_.defence.Secured()) {
    const auto w=Watch();
    const auto& b=w.after;
    const auto& v=w.vigil;
    const auto& d=w.wagon;
    const auto& f=w.fever;
    using P=FeverWard::Phase;
    if(w.cutters.Paid() && w.inquest.here)return w.inquest.Prompt();
    if(w.cutters.nearby && !w.cutters.Paid()) {
      const auto& c=w.cutters;
      using Step=SaltCutters::Stage;
      if(c.JumpNow())return "SPACE   JUMP THE CHAIN";
      if(c.here) {
        if(c.Offer())return c.ambush?"E   SET AN AMBUSH":"E   START THE PURSUIT";
        if(c.stage==Step::Rig)return "E   FASTEN THE BOOM";
        if(c.stage==Step::Ready)return "E   SIGNAL THE PILOT";
        if(c.CanFire() && c.Aligned())return "E   FIRE CHAIN SHOT";
        if(c.stage==Step::Board)return "E   RING THE BELL";
        if(c.stage==Step::Report)return "E   CLAIM THE BOUNTY";
      }
    }
    if(w.light.nearby && w.light.Active()) {
      using S=Lighthouse::Stage;
      const auto& l=w.light;
      if(l.here) {
        if(l.stage==S::Search)return l.witness?"E   ASK THE KEEPER":"E   USE COURT SEAL";
        if(l.stage==S::Repair)return "E   FIT THE LENS";
        if(l.stage==S::Ready)return "E   TURN THE WHEEL";
        if(l.stage==S::Landing)return "E   RING THE BELL";
        if(l.stage==S::Papers)return "E   READ THE CHARTS";
      }
    }
    if(w.toll.Paid() && !w.harbour.Paid()) {
      using S=Anchorage::Stage;
      const auto& a=w.harbour;
      if(a.Offer() && (w.toll.nearby || w.atVillage || w.convoy.atCart || w.mill.atLea))return "F8   BOARD THE BLACK SAIL";
      if(a.stage==S::Holds && Anchorage::Dist(player_,Anchorage::doors[a.Closest(player_)])<=Anchorage::reach)return "E   OPEN THE HOLD";
      if(a.here) {
        if(a.stage==S::Board)return a.inside?"E   GIVE THE PASSWORD":"E   READ THE INVENTORY";
        if(a.Timed())return "E   CUT THE ROPE";
        if(a.stage==S::Rally)return "E   RING THE SHIP BELL";
        if(a.stage==S::Rescued)return "E   LAUNCH THE SKIFF";
      }
      if(a.Busy())return {};
    }
    if(w.mill.Paid() && !w.toll.Paid()) {
      const auto& t=w.toll;
      using Stage=Tollhouse::Stage;
      if(t.Offer() && (w.mill.atLea || w.atVillage || w.convoy.atCart))return "F8   PURSUE ORSEN";
      if(t.here) {
        if(t.stage==Stage::Evidence)return t.Lit()?"WAIT FOR DARKNESS":t.proof==Tollhouse::Proof::Warrant?"E   SHOW THE WARRANT":
          t.proof==Tollhouse::Proof::Witness?"E   ASK THE KEEPER":"E   COPY THE LEDGER";
        if(t.stage==Stage::Ready)return "E   RELEASE THE LIFT";
        if(t.Racing() && t.catches<2)return "E   PULL THE BRAKE";
        if(t.stage==Stage::Sealed)return "E   CHALLENGE ORSEN";
        if(t.stage==Stage::Arrest)return "E   QUESTION ORSEN";
        if(t.stage==Stage::Terms)return "F8   PASS SENTENCE";
      }
      if(t.Busy())return {};
    }
    if(w.quay.Paid()) {
      const auto& m=w.mill;
      using Stage=SaltMill::Stage;
      if(m.Offer() && (m.atLea || w.atVillage || w.convoy.atCart))return "F8   FOLLOW THE EVIDENCE";
      if(m.Search() && m.bay>=0)return m.signals?"E   RING THIS BELL":"E   OPEN THIS CASE";
      if(m.stage==Stage::Primed && m.atWheel)return "E   OPEN THE SLUICE";
      if(m.Fighting())return {};
      if(m.atDesk && m.stage==Stage::Vault)return "E   READ THE RECEIPT";
      if(m.atDesk && m.stage==Stage::Choice)return "F8   CHOOSE THE CARGO";
      if(m.Report() && m.atLea)return "E   REPORT TO LEA";
      if(m.Report() && m.nearby)return "F8   RETURN TO THE INFIRMARY";
    }
    if(f.Paid() && !w.quay.Paid()) {
      const auto& q=w.quay;
      using Stage=DrownedQuay::Stage;
      if(q.Offer() && (q.atLea || w.atVillage || w.convoy.atCart))return "F8   OPEN LEA'S CHART";
      if(q.atWreck && q.stage==Stage::Survey)return "E   READ THE TIDE MARKS";
      if(q.atWreck && q.stage==Stage::Chart)return "F8   CHOOSE AN APPROACH";
      if(q.Crossing() && q.beacon && q.atTower)return q.Aligned()?"E   FLASH THE MIRROR":"WAIT FOR THE LIGHT";
      if(q.Crossing() && !q.beacon && q.stake==int(q.links))return q.Low()?"E   CUT THE CHAIN":"WAIT FOR LOW TIDE";
      if(q.stage==Stage::Ready && q.atWheel)return "E   TURN THE CAPSTAN";
      if(q.Fighting())return {};
      if(q.stage==Stage::Rescue && q.atCage)return "E   FREE THE KEEPER";
      if(q.Report() && q.atLea)return "E   GIVE LEA THE EVIDENCE";
      if(q.Report() && q.atShore)return "F8   RETURN TO THE INFIRMARY";
    }
    if(d.Paid() && !f.Paid()) {
      if(f.Offer() && w.atVillage)return "F8   READ THE WAGON MANIFEST";
      if(f.phase==P::Witness && f.atDriver)return "E   QUESTION THE DRIVER";
      if(f.phase==P::Patient && f.atCot)return "E   SPEAK TO LEA";
      if(f.phase==P::Counsel && f.atCot)return "F8   TUNE THE FORK";
      if(f.phase==P::Armed && f.atGate)return "E   SOUND THE WEST BELL";
      if(f.Report() && f.atCot)return "E   RETURN THE TUNING FORK";
      if(f.Fighting())return {};
    }
    if(d.atDispensary)return "E   TAKE A HEALING DRAUGHT";
    if(v.Paid() && !d.Paid()) {
      if(d.Offer() && w.atVillage)return "F8   FIND THE MISSING WAGON";
      if(d.lens>=0)return "E   ALIGN THE MIRROR";
      if(d.Searching() && !d.mirrors && d.atGoal)return "E   EXAMINE THE TRAIL";
      if(d.atNet)return "E   PULL THE SNARE";
      if(d.phase==DawnTrail::Phase::Rescue && d.atGoal)return "E   HELP THE DRIVER";
      if(d.Choosing() && d.pad>=0)return d.NeedBrake(d.leg,d.pad)?"E   CALL AND HOLD THE PLATE":"E   CALL THE DRIVER";
      if(d.Armed())return d.Holding()?"STAY ON THE PLATE":"RETURN TO THE PLATE";
      if(d.Report() && d.atScout)return "E   REPORT TO THE SCOUT";
    }
    if(b.cargo.Done()) {
      if(v.Offer() && (w.atVillage || v.atHearth))return "F8   PREPARE THE LAST VIGIL";
      if(v.Ready() && v.atHearth)return "E   LIGHT THE BRAZIER";
      if(v.Report() && v.atScout)return "E   REPORT TO THE SCOUT";
      if(v.CanCounter())return "E   REFLECT THE SHELL";
      if(v.CanRepair())return "E   REBUILD THE LAMP";
    }
    if(b.atBoss && b.Offer())return b.wood?"E   SPEAK TO THE CARPENTER":"E   HEAR THE SCOUT";
    if(b.atBoss && b.Report())return b.wood?"E   REPORT TO THE CARPENTER":"E   REPORT TO THE SCOUT";
    if(b.Working() && b.wood) {
      if(b.water && b.nearPier>=0 && !b.Cold(b.nearPier))return "E   DOUSE THE FIRE";
      if(b.atWater && b.wet!=3 && !b.water)return "E   FILL THE BUCKET";
      if(b.Hauling() && b.nearPier==int(b.tow))return "E   SECURE THE BRACE";
      if(!b.Hauling() && b.wet==3 && b.nearWreck>=0 && !b.Tied(b.nearWreck))return "E   HITCH THE BEAM";
    }
    if(b.Working() && !b.wood) {
      if(b.aiming)return b.aligned?"HOLD STILL":"STAND ON THE GOLD MARK";
      if(b.atLens)return b.lit==3?"E   OPEN THE LOCKBOX":"E   TAKE THE LAMP";
    }
    if(b.Paid() && !b.cargo.Done()) {
      if(b.cargo.pulling)return b.cargo.nearDock?"E   UNLOAD THE CART":b.cargo.pickup>=0?"E   LOAD THE CRATE":"E   PARK THE CART";
      if(b.cargo.nearCart)return "E   TAKE THE CART";
    }
    if(b.Paid() && b.atMill)return "F8   Return to Dawnwatch";
  }
  if(health_>0 && WatchVisible() && watch_.defence.Active()) {
    const auto d=Watch().defence;
    if(d.atGate && d.Ready())return d.Breach()?"E   RETRY WAVE":"E   SOUND THE HORN";
    if(d.CanFire())return d.station==1 && d.stock?"E   FIRE POWDER":"E   FIRE CHAIN";
    if(d.atScout && d.Report())return "E   REPORT TO THE SCOUT";
  }
  if(health_>0 && WatchVisible() && watch_.night.Home()) {
    const auto r=Watch().raid;
    if(r.Waiting() && r.nearScout)return "E   HEAR THE SCOUT";
    if(r.Report() && r.nearScout)return "E   REPORT TO THE SCOUT";
    if(r.nearPress)return "E   EXAMINE SEAL";
    if(r.nearCache)return "E   TAKE THE FUSE";
    if(r.nearFuse>=0)return "E   CUT FUSE";
  }
  if(health_>0 && WatchVisible() && watch_.night.Active()) {
    const auto n=Watch().night;
    if(n.Escaped() && n.distance<=3)return "E   BOARD THE COACH";
    if(!n.Escaped() && n.distance<=NightCrossing::leadRange)return n.lit?"E   COVER LANTERN":"E   OPEN LANTERN";
  }
  if(!watch_.night.Active() && health_>0 && health_<MaxHealth() && WatchVisible() && watch_.convoy.Paid() && Watch().convoy.atCart)
    return watch_.convoy.work?"TREATMENT / STAND STILL":"E   RECEIVE TREATMENT";
  if(health_>0 && WatchVisible() && watch_.convoy.Stopped()) {
    const auto c=Watch().convoy;
    if(c.atCart)return c.work>0?"STAND STILL BY THE CART":
      c.phase==ReliefConvoy::Phase::Arrival?"E   DELIVER MEDICINE":c.damage?"E   REPAIR AND DEPART":"E   RESUME THE MARCH";
  }
  if(health_>0 && WatchVisible() && watch_.north.Active()) {
    const auto n=Watch().north;
    if(n.nearSignal && n.Clear())return n.raising>0?"SIGNALLING / STAND STILL":"E   LIGHT THE SIGNAL";
  }
  if(health_>0 && watch_.Posted() && WatchVisible()) {
    const auto w=Watch();
    if(w.Clear() && w.nearLedger)return "E   TAKE THE LEDGER";
    if(w.CanRing() && w.nearBell)return w.work>0?"CUTTING ROPE / STAND STILL":"E   CUT THE BELL ROPE";
  }
  if(health_>0 && !ReplayActive()) for(int d:{2,5})if(hunts_[d]==1)for(int i=0;i<3;++i)
    if(!(huntMarks_[d]&(1u<<i)) && CanReadSurvey(population::Cache(d,i)))return "E RECOVER COMMISSION CACHE";
  if(CourtActive()) for(int i=0;i<3;++i) if(CanReadSurvey(WorldMap::courtSeals[i]))
    return courtSeals_&(1u<<i)?"SEAL BROKEN":CourtGuarded(i)?"DEFEAT THE SEAL SENTRIES":courtChannelSite_==i?"BREAKING SEAL / REMAIN STILL":"E BREAK COURT SEAL";
  if (health_<=0) return "ENTER RETURN TO DAWNWATCH";
  if (sparring_) return "E END SPARRING ROUND";
  if (Channeling()) return "STABILIZING - STAND STILL";
  if(RitualActive() && CanReadSurvey(WorldMap::ritualSite)) return ritualStage_==0?"E KINDLE RIDGE BEACON":ritualStage_==4?"BEACON SECURE / RETURN TO ILAR":"HOLD THE BEACON CIRCLE AFTER EACH WAVE";
  if(SurveyActive()) for(unsigned i=0;i<WorldMap::surveySites.size();++i)
    if(CanReadSurvey(WorldMap::surveySites[i]))
      return surveyMask_&(1u<<i)?"SURVEY BEARING ALREADY RECORDED":"E RECORD SURVEY BEARING";
  if(ExpeditionActive()) for(int i=0;i<3;++i) if(CanReadSurvey(ExpeditionSite(i)))
    return SuppliesActive()?(expeditionMask_&(1u<<i)?"CACHE ALREADY RECOVERED":"E RECOVER SUPPLY CACHE"):
      expeditionMask_&(1u<<i)?"SITE ALREADY RECORDED":"E INSPECT EXPEDITION STONE";
  for(const auto& npc:WorldMap::residents)
    if(Distance(player_,npc.position)<=3 && HasLineOfSight(player_,npc.position)) return std::string("E SPEAK TO ")+npc.name;
  if (Distance(player_,questGiver)<=3) {
    if (quest_==Quest::Available) return "E READ FRONTIER PATROL";
    if (quest_==Quest::Return || anchorQuest_==AnchorQuest::Return) return "E DISCUSS QUEST REWARD";
    if (anchorQuest_==AnchorQuest::Available) return "E READ ASTRAL ANCHOR QUEST";
    return "E SPEAK TO BEACON KEEPER";
  }
  if (anchorQuest_==AnchorQuest::Active && DefeatedCount()==3 &&
    Distance(player_,WorldMap::astralAnchor)<=2.5f && HasLineOfSight(player_,WorldMap::astralAnchor))
    return "E STABILIZE ASTRAL ANCHOR";
  if(const auto loot=NearbyLoot();loot.bodies>0) {
    if(watch_.rescue.wolf.pointing)for(const auto& enemy:Combatants())
      if(WolfFetch(enemy) && LootAccessible(enemy))return "E   Take the loot Iskra found";
    return "E COLLECT NEARBY SPOILS / "+std::to_string(loot.bodies);
  }
  if (NearQuartermaster()) return "E BROWSE QUARTERMASTER SUPPLIES";
  if (Distance(player_,WorldMap::trainingPost)<=2.5f && HasLineOfSight(player_,WorldMap::trainingPost))
    return anchorQuest_==AnchorQuest::Complete?"E START SPARRING - NO XP OR LOOT":"TRAINING UNLOCKS AFTER BOTH QUESTS";
  return "";
}
}
