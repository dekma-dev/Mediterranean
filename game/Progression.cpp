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
  const float permanent=std::min(barrier_,incoming-caught);
  barrier_-=permanent;
  const float absorbed=caught+permanent;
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
    chain_.Clear();discipline_.Clear();retreatThreat_=0;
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
void Simulation::StartSparring() {
  friendlyTarget_=-1; CancelAttack();
  trainer_=Enemy{}; trainer_.kind=EnemyKind::Trainer; trainer_.id=200;
  trainer_.position=trainer_.home=WorldMap::trainingPost; trainer_.health=trainer_.MaxHealth();
  trainer_.state=EnemyState::Pursuing; sparring_=true; sparringRemaining_=30; sparringReportTime_=0;
  sparringDealt_=sparringTaken_=0; sparringResult_.clear(); target_=int(Combatants().size());
  message_="Sparring: 30 seconds. E stops. Nonlethal; no XP or loot. Potions are consumed normally.";
}
void Simulation::EndSparring(const char* result) {
  if (attackTarget_==trainer_.id) CancelAttack();
  sparring_=false; trainer_.windup=0; trainer_.path.clear(); target_=-1;
  sparringResult_=result; sparringReportTime_=8;
  message_=std::string("Sparring: ")+result+". Dealt "+std::to_string(sparringDealt_)+", taken "+std::to_string(sparringTaken_)+". No rewards or resource refunds.";
}

void Simulation::Respawn() {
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
  message_="Returned to Dawnwatch. Quests, XP, equipment, gold, and loot retained.";
}

std::string Simulation::Objective() const {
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
  return !ReplayActive() && !frontierActive_ && anchorQuest_==AnchorQuest::Complete &&
    (chapter==12 || chapter==14 || chapter==15) && frontierCompleted_>chapter;
}
void Simulation::BeginReplay() {
  if(!ReplayAvailable(questDialogue_)) return;
  replayChapter_=int(questDialogue_)-int(QuestId::Watch1);
  campaignEnemies_=enemies_;replayReport_={};replayReportTime_=0;
  expeditionMask_=courtSeals_=0;ritualStage_=0;ritualCharge_=courtChannel_=0;courtChannelSite_=-1;
  frostSeconds_=0;classResource_=0;prayer_={};barrier_=evasion_=0;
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
  message_=victory?"Rehearsal complete. Campaign progress retained; no rewards granted.":
    "Rehearsal ended. Campaign progress retained; health and consumables are not refunded.";
}

std::string Simulation::InteractionPrompt() const {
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
  if(const auto loot=NearbyLoot();loot.bodies>0)
    return "E COLLECT NEARBY SPOILS / "+std::to_string(loot.bodies);
  if (NearQuartermaster()) return "E BROWSE QUARTERMASTER SUPPLIES";
  if (Distance(player_,WorldMap::trainingPost)<=2.5f && HasLineOfSight(player_,WorldMap::trainingPost))
    return anchorQuest_==AnchorQuest::Complete?"E START SPARRING - NO XP OR LOOT":"TRAINING UNLOCKS AFTER BOTH QUESTS";
  return "";
}
}
