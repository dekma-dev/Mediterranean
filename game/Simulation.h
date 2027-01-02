#pragma once
#include "game/CombatChain.h"
#include "game/ClassDiscipline.h"
#include <array>
#include <string>
#include <vector>
#include <memory>
#include "game/WorldMap.h"
#include "game/Inventory.h"
#include "game/Trade.h"
#include "game/Talents.h"
#include "game/Classes.h"
#include "game/Appearance.h"
#include "game/ClassEquipment.h"
#include "game/Quests.h"
#include "game/Motion.h"
#include "game/AttackMotion.h"
#include "game/Population.h"
#include "game/GateWatch.h"
#include "game/IronBell.h"
#include "game/Runes.h"

namespace rpg {
enum class EnemyState { Idle, Pursuing, Returning, Dead };
enum class EnemyKind { Raider, Captain,Trainer,Reaver,Wraith,Dummy,Wolf,Boar };
struct Enemy {
  Vec2 position, home;
  int rank=0;
  float health = 80, attackCooldown = 0, hitFlash = 0;
  bool damagedThisUpdate = false; // transient event, independent of the fading tint
  EntityId id = 0;
  EnemyState state = EnemyState::Idle;
  bool looted = false;
  float repathTimer = 0;
  // Successful navigation travel in the latest update; transient, never saved.
  float movementDistance = 0;
  float movementSpeed = 0; // transient acceleration state
  std::vector<Vec2> path;
  std::size_t waypoint = 0;
  EnemyKind kind = EnemyKind::Raider;
  float windup = 0, facing = 0;
  unsigned bossAttack=0,nextBossAttack=0; // committed warning and next rotation slot
  float snared=0,rooted=0,stunned=0,exposed=0; // transient combat effects
  float respawn=0,roamTime=0;
  float assistance=0; // transient awareness; never persisted
  Vec2 patrolEnd{};
  float patrolWait=0;
  bool patrolReady=false,patrolReturning=false; // transient route, home remains the leash anchor
  Vec2 lastSeenPlayer{};
  float lostSightTime=0,searchFacing=0;
  bool hasSeenPlayer=false; // transient perception; never reconstruct a hidden player from a save
  bool elite=false;
  // Transient contact latch. One obstruction cue per rush, regardless of
  // how many substeps the collider subsequently spends against the wall.
  bool rushing=false,braced=false;
  bool followUp=false; // Current or next stroke in an uninterrupted hunt.
  Vec2 seenStride{}; // Last observed direction, never sampled behind cover.
  bool Pouncing() const { return followUp && kind==EnemyKind::Wolf; }
  bool Sweeping() const { return followUp && kind==EnemyKind::Boar; }
  bool Advances() const { return Pouncing() || (kind==EnemyKind::Boar && !followUp); }
  static constexpr float memorySeconds=5.f,leapSeconds=.34f;
  bool Searching() const {return state==EnemyState::Pursuing && lostSightTime>0;}
  void ForgetHunt() {
    followUp=rushing=braced=hasSeenPlayer=false;lastSeenPlayer=seenStride={};
    lostSightTime=searchFacing=assistance=0;
  }
  bool Beast() const {return kind==EnemyKind::Wolf || kind==EnemyKind::Boar;}
  float ContactHeight() const {return kind==EnemyKind::Wolf?.72f:kind==EnemyKind::Boar?.85f:1.25f;}
  bool Boss() const { return kind==EnemyKind::Captain && rank>0; }
  bool Enraged() const { return Boss() && health>0 && health<=MaxHealth()*.4f; }
  float MaxHealth() const { if(VillageDefence::Ram(id))return VillageDefence::Hull(id); return Beast()?(kind==EnemyKind::Boar?95.f:80.f)+rank*16.f+(elite?90.f:0):kind==EnemyKind::Dummy?200.f:Boss()?240.f+rank*32.f:(kind==EnemyKind::Trainer?180.f:kind==EnemyKind::Captain?120.f:kind==EnemyKind::Reaver?105.f:80.f)+rank*18.f; }
  float WindupDuration() const { return Pouncing()?1.10f:Sweeping()?1.05f:kind==EnemyKind::Boar?1.45f:kind==EnemyKind::Wolf?.8f:Boss()?1.5f:kind==EnemyKind::Trainer?.9f:kind==EnemyKind::Captain?1.f:kind==EnemyKind::Reaver?1.15f:kind==EnemyKind::Wraith?1.1f:.7f; }
  float AttackInterval() const { return kind==EnemyKind::Boar?3.4f:kind==EnemyKind::Wolf?1.8f:kind==EnemyKind::Captain?2.4f:kind==EnemyKind::Reaver?2.7f:kind==EnemyKind::Wraith?1.2f:1.4f; }
  float Damage() const { return (kind==EnemyKind::Boar?16.f:kind==EnemyKind::Wolf?9.f:Boss()?28.f:kind==EnemyKind::Captain?16.f:kind==EnemyKind::Reaver?20.f:kind==EnemyKind::Wraith?15.f:8.f)+rank*2.f+(elite?6.f:0)+(Enraged()?10.f:0.f); }
  bool Interruptible() const { return !Boss() || bossAttack!=1; }
  float CastRange() const { return Pouncing()?4.4f:Sweeping()?2.65f:kind==EnemyKind::Boar?4.8f:Boss()?6.5f:kind==EnemyKind::Wraith?6.5f:kind==EnemyKind::Reaver?2.7f:2.f; }
  float Reach() const { return Pouncing()?1.95f:Sweeping()?2.9f:Boss() && bossAttack==1?3.8f:Boss() && bossAttack==2?8.f:kind==EnemyKind::Wraith?7.f:kind==EnemyKind::Reaver?3.2f:attackReach; }
  float HalfAngle() const { return Pouncing()?.67f:Sweeping()?1.63f:kind==EnemyKind::Boar?.38f:Boss() && bossAttack==1?3.14159265f:Boss() && bossAttack==2?.22f:kind==EnemyKind::Wraith?.16f:kind==EnemyKind::Reaver?1.65f:attackHalfAngle; }
  static constexpr float shockInner=2.8f,shockOuter=5.8f;
  bool Hits(float distance,float dot) const {
    return (distance<=Reach() && dot>=std::cos(HalfAngle())) ||
      (Boss() && bossAttack==0 && distance>=shockInner && distance<=shockOuter);
  }
  const char* AttackName() const { return Pouncing()?"Wolf pounce":Sweeping()?"Tusk sweep":kind==EnemyKind::Boar?"Tusk charge":kind==EnemyKind::Wolf?"Rending bite":Boss()?(bossAttack==1?"Iron tempest":bossAttack==2?"Execution line":"Doomquake"):kind==EnemyKind::Wraith?"Veil lance":kind==EnemyKind::Reaver?"Reaping cleave":"Incoming strike"; }
  const char* Counterplay() const { return Pouncing()?"SIDESTEP THE POUNCE":Sweeping()?"BEHIND THE BOAR OR BACK AWAY":kind==EnemyKind::Boar?"STEP OFF THE CHARGE LINE":kind==EnemyKind::Wolf?"LEAVE THE BITE ARC":Boss()?(bossAttack==1?"UNINTERRUPTIBLE - MOVE OUT":bossAttack==2?"SIDESTEP / INTERRUPT":"INNER FLANK / OR OUTSIDE RING"):kind==EnemyKind::Wraith?"SIDESTEP / INTERRUPT":kind==EnemyKind::Reaver?"GET BEHIND / INTERRUPT":"DODGE / INTERRUPT"; }
  const char* Name() const {
    if(id==TuskHunt::id)return "Iron Tusker";
    if(id==WolfRescue::hunter)return "The Trapper";
    if(id==IronBell::cantor)return "Sable cantor";
    if(id==IronBell::cantor+1)return "Ash cantor";
    if(id==IronBell::regent)return "Choirmaster Kair";
    if(id==IronBell::warden)return IronBell::Wave(3);
    if(id==IronBell::first)return "ILVAR THE YOUNGER";
    if(id==IronBell::first+1)return "ROAN THE ELDER";
    if(id==IronBell::first+2)return "CINDER GUARD";
    if(id==IronBell::first+3)return "SLAG GUARD";
    if(id==TideLedger::buyer)return "SEVRAN THE TALLYMAN";
    if(id==SaltCutters::skipper)return "KORDA THE SALT RUNNER";
    if(id==Lighthouse::clerk)return "VEYR THE CARTOGRAPHER";
    if(id==Anchorage::captain)return "CAPTAIN RUNA";
    if(id==Tollhouse::orsen)return "PROVOST ORSEN";
    if(id==SaltMill::radek)return "RADEK THE MILLER";
    if(id==DrownedQuay::first)return "VELES THE TIDEKEEPER";
    if(id==DrownedQuay::first+1)return "REEF SINGER";
    if(id==FeverWard::miron)return "MIRON THE FALSE BELL";
    if(DawnTrail::Member(id))return kind==EnemyKind::Wraith?"RIDGE BOW":"CHAIN WARDEN";
    if(LastVigil::Member(id))return Boss()?"THE LAMPLIGHTER":kind==EnemyKind::Wraith?"ASH BOW":"NIGHT AXE";
    if(VillageDefence::Member(id)) {
      if(VillageDefence::Ram(id))return "BATTERING RAM";
      if(VillageDefence::Commander(id))return "SIEGE MARSHAL";
      return kind==EnemyKind::Wraith?"SIEGE ARCHER":kind==EnemyKind::Reaver?"BREACHER":"VANGUARD";
    }
    if(BrokenSeal::Member(id))return id==BrokenSeal::captain?"SEALBREAKER":id==BrokenSeal::torch?"FIRE RAISER":"CUTTHROAT";if(NightCrossing::Member(id))return kind==EnemyKind::Reaver?"NIGHT REAVER":"NIGHT WATCHMAN";if(ReliefConvoy::Member(id))return kind==EnemyKind::Wraith?"FIRE SLINGER":"ROAD CUTTER";if(id==NorthRoad::messenger)return "ROAD COURIER";if(id==NorthRoad::officer)return "SIGNAL CAPTAIN";if(kind==EnemyKind::Wolf) return elite?"PACK LEADER":"GREY WOLF";if(kind==EnemyKind::Boar) return elite?"BRISTLE MATRIARCH":"WILD BOAR";if(kind==EnemyKind::Dummy) return "TRAINING DUMMY"; if(Boss() && rank==16)return "BOSS: IRON REGENT";if(Boss() && rank==15)return "BOSS: MIST WARDEN";if(Boss()) return rank>=8?"BOSS: ASHEN OVERLORD":"BOSS: OATHBREAKER";if(kind==EnemyKind::Reaver) return "ASH REAVER";if(kind==EnemyKind::Wraith) return "VEIL HUNTER";return kind==EnemyKind::Trainer?"SPARRING GUARD":kind==EnemyKind::Captain?"RAIDER CAPTAIN":"RAIDER"; }
  static constexpr float attackReach = 2.4f, attackHalfAngle = 1.f;
};
// Non-owning view: campaign slots remain stable and preserve old save semantics.
template<class T> struct EnemyRange {
  T* first;std::size_t count;T* second;std::size_t extra;
  T* watch=nullptr;std::size_t guards=0;
  T* hunter=nullptr;
  std::size_t size() const {return count+extra+guards+(hunter?1:0);}
  T& operator[](std::size_t i) const {
    if(i<count)return first[i];
    i-=count;
    if(i<extra)return second[i];
    i-=extra;
    return i<guards?watch[i]:*hunter;
  }
  struct Iterator {const EnemyRange* range;std::size_t i;T& operator*() const{return (*range)[i];}Iterator& operator++(){++i;return *this;}bool operator!=(const Iterator& b)const{return i!=b.i;}};
  Iterator begin() const{return {this,0};}Iterator end() const{return {this,size()};}
};
struct FieldCare {
  static constexpr float interval=.9f, respite=1.5f;
  static constexpr int wraps=4;
  int hunting=0,searching=0,returning=0;
  float searchLeft=0,wait=0,elapsed=0;
  int ticks=0;
  bool active=false;
  bool Threatened() const { return hunting+searching>0; }
  void Stop() {active=false;ticks=0;elapsed=0;}
};
struct Command {
  Vec2 movement;
  bool sprint = false, jump = false, nextTarget = false, interact = false, restart = false;
  EntityId selectThreat=0; // Explicit caster identity from the incoming-attack HUD.
  EntityId selectActor=0; // World click: hostile, practice target or friendly resident.
  int ability = -1;
  bool queueAttack = false; // Physical/UI input may buffer one near-ready attack.
  int learnTalent = -1;
  bool resetTalents = false;
  BuildCommand build;
  QuestAction questAction=QuestAction::None;
  bool usePotion = false, equipWeapon = false;
  int potionSource=-1;
  bool respawn = false;
  bool endReplay = false;
  WatchOrder watchOrder=WatchOrder::None;
  bool uiClick=false;
  bool haltMovement = false; // Explicit UI control capture, not ordinary key release.
  InventoryCommand inventory;
  int purchase=-1;
  TradeCommand trade;
  bool steerFacing=false;
  float facingYaw=0;
  bool collectLoot=false; // Explicit loot-card request; never opens NPC dialogue.
  GearSlot toggleVisibility=GearSlot::None;
  Inscription inscription;
  bool invoke=false;
  bool cancelCast=false; // Lower a drawn bow or abandon a prepared spell.
  bool firstAid=false;
  int dodgeSide=0; // Signed strafe input on the Disengage press, relative to the bow.
  bool returnToCamp=false; // Only meaningful with a recovery request after death.
  WolfRescue::Guide wolfGuide;
};
enum class Quest { Available, Active, Return, Complete };
struct LootSummary { int bodies=0,gold=0,potions=0,blocked=0; float remaining=0;
  Item best=Item::None;int equipment=0,pending=0,ore=0; };
enum class AnchorQuest { Locked, Available, Active, Return, Complete };
enum class FeedbackKind { Damage, Hurt, Heal, Experience, LevelUp, Miss, Interrupt, Absorb };
struct CombatFeedback {
  Vec2 position;
  FeedbackKind kind;
  int amount = 0;
  float age = 0;
  // Presentation identity survives older feedback expiring; never persisted.
  std::uint64_t sequence=0;
  bool incoming=false; // A hostile miss is a successful dodge for the player.
};

// An encounter rehearsal never contributes to campaign rewards or save progress.
struct ExpeditionReport {
  float seconds=0,damage=0,taken=0,absorbed=0;
  int interrupts=0;
  bool victory=false;
};

// One-update presentation events. Never serialized or used to resolve combat.
enum class CombatVisualKind { Strike, HeavyStrike, EnemySwing, Hit, HeavyHit, Hurt, Interrupt, Mend, Potion, DashStart, DashStop, DashImpact,SpellCast,BarrierHit,CastStart,UiClick,ReserveReady,CastCancelled,EnemyLance,EnemyQuake,EnemyTempest,EnemyExecution,EnemyPrepare,BossPrepare,BeastBite,BeastCharge,DisciplineReady,DisciplineSpent,BeastCollision,SpellMiss,PrayerWard,WrapStart,WrapTick,WatchAlarm,WatchCut,WatchArrival,WatchPaid,ConvoyShot,ConvoyHit,ConvoyBlock,MusterHorn,BallistaShot,RamBrace,GateImpact,FillPail,Quench,Axle,HammerBrace,FocusingGlass,RuneCast,RunePulse,TollCue };
enum class CastFailure : unsigned char { None, Manual, Movement, Cover, Range, Lost, Damage };
// Outcome of this specific animal's committed contact. The owning event
// survives retargets and simultaneous hits without reading the player's HP.
enum class BeastOutcome : unsigned char { None, Hit, Absorbed, Evaded, Miss, Partial, Obstructed };
struct CombatVisualEvent {
  CombatVisualKind kind = CombatVisualKind::Hit;
  Vec2 position;
  float height = 0, facing = 0;
  EntityId actor = 0; // zero is the player; enemies retain their stable IDs
  float elapsed = 0; // time from emission to the end of this update
  Vec2 destination{};
  ClassId school=ClassId::Warrior;
  int ability=-1;
  float flight=.1f;
  // Snapshot the accepted action: presentation can outlive recovery/selection.
  Vec2 source{};
  float sourceHeight=0;
  bool heavy=false,empowered=false,technique=false,signature=false,opening=false;
  int chain=0; // successful contact payoff, never speculative input
  float destinationHeight=1.25f; // relative to ground, captured from the committed target
  bool discipline=false; // accepted class opportunity, not speculative input
  bool primary=true; // One main spectacle/sound per action; secondary victims retain local hits.
  bool pinned=false; // A living victim actually received the arrow's root.
  bool evaded=false; // Confirmed evasion, distinct from an absorbed defensive hit.
  EntityId target=0; // Committed victim; later UI selection cannot redirect flight.
  BeastOutcome beastOutcome=BeastOutcome::None;
  CastFailure castFailure=CastFailure::None;
  // Resolved amounts survive a second contact in the same update.
  float restored=0,absorbed=0,wardGain=0;
  bool prayerContact=false,prayerBroken=false,followUp=false;
  float lanceLength=0; // Actual distance to cover along the locked discharge.
  bool intercepted=false;
  Rune discharge=Rune::None; // A successful primary impact, including its sound.
};

// Preview only. The next shot always revalidates the current victim on landing.
struct RetreatPreview {
  Vec2 end{};
  bool visible=false,obstructed=false;
  CastFailure aim=CastFailure::None;
};
struct TrialKit {
  Temper temper=Temper::None;
  Rune rune=Rune::None;
  bool Valid()const{return temper<Temper::Count && RuneState::Valid(rune);}
};
// One step of presentation evidence. Boss attacks may resolve before the
// separation pass moves either body. Record the tested geometry at release.
struct BellStrike {
  EntityId id=0;
  Vec2 origin{},player{};
  float facing=0,reach=0,halfAngle=0,taken=0,blocked=0;
  bool ring=false,connected=false;
};
struct TrialPair {
  using Kits=std::array<TrialKit,2>;
  Kits kits{{{Temper::Guard,Rune::Bastion},{Temper::Force,Rune::Bastion}}};
  int side=-1;
  bool Active()const{return side>=0;}
  struct Result {
    // Cumulative crossings. Zero means this checkpoint was never reached.
    std::array<float,3> splits{};
    float elapsed=0,taken=0,absorbed=0,armour=0,damage=0,runeDamage=0,runeBlocked=0,restored=0;
    int errors=0,wardHits=0,potions=0;
    bool duet=false;
    bool Complete()const{return splits[2]>0;}
    // Round shared boundaries only once. Stage times must add up to the
    // same displayed finish, including runs that differ by a single tick.
    static int Hundredths(float time){return int(std::round(100*time));}
    int StageTime(int i)const {
      return splits[i]?Hundredths(splits[i])-(i?Hundredths(splits[i-1]):0):0;
    }
  };
  std::array<Result,2> runs{};
};
// A live practice round temporarily owns the combat slots. The suspended
// campaign is immutable and shared by value copies used in command replay.
struct GateDrill {
  enum class Phase { Away, Approach, Battle, Victory, Defeat, Boundary, Timeout };
  Phase phase=Phase::Away;
  static constexpr Vec2 start{19.56f,-62.38f};
  static constexpr float ready=2.f,limit=60.f;
  float time=0,taken=0,absorbed=0,dealt=0;
  unsigned dodges=0,interrupts=0,cover=0;
  IronBell bell{};
  TrialPair pair{};
  bool practice=false;
  bool Active()const{return phase!=Phase::Away;}
  bool Finished()const{return phase>=Phase::Victory;}
};
class Simulation {
public:
  static constexpr int saveVersion=29; // Independent authored pigment sources.
  Simulation();
  bool CreateCharacter(ClassId id,const std::string& nickname,Appearance look={});
  const Appearance& Look() const { return appearance_; }
  // Cosmetic transactions must preserve the campaign, inventory and build.
  bool SetAppearance(const Appearance& look) {
    if(!look.Valid())return false;
    appearance_=look;
    return true;
  }
  ClassId Class() const { return class_; }
  const ClassInfo& ClassInfo() const { return DescribeClass(class_); }
  TalentInfo TalentDefinition(int index) const { return ClassTalent(class_,index); }
  SpellInfo Spell(int index) const { auto spell=ClassSpell(class_,index);
    if(index==3) {spell.contact=RecoveryCastDuration();spell.recovery=spell.contact+.3f;} return spell; }
  const CombatStyle& CombatStyleInfo() const { return ClassCombat(class_); }
  int ClassResource() const { return classResource_; }
  bool EmpoweredReady() const { return classResource_>=CombatStyleInfo().capacity; }
  bool EmpoweredAttack() const { return Attacking() && attackEmpowered_; }
  const FieldCare& Care() const {return care_;}
  float EvasionSeconds() const { return evasion_; }
  float Barrier() const { return barrier_+prayer_.strength+rune_.ward; }
  static constexpr float prayerDuration=1.25f,prayerThreshold=.25f;
  float PrayerWard() const { return prayer_.strength; }
  float PrayerSeconds() const { return prayer_.remaining; }
  bool PrayerAnswered() const {return prayer_.answered;}
  bool CanFoldPrayer() const {
    return class_==ClassId::Priest && CastingRecovery() && RecoveryProgress()+1e-6f>=prayerThreshold;
  }
  float PrayerCapacity() const {
    if(!CanFoldPrayer())return 0;
    return RecoveryProgress()+1e-6f>=.75f?40.f:RecoveryProgress()+1e-6f>=.50f?32.f:24.f;
  }
  bool RetreatMobility() const { return CombatStyleInfo().retreatDistance>0; }
  float MobilityDuration() const { return CombatStyleInfo().retreatDuration; }
  float AttackRate() const { if(attackAbility_>=8) return AdvancedRate(class_,attackAbility_); return ClassAttackRate(class_,HeavyAttack())*(attackAbility_==7?.85f:attackAbility_==6?.7f:attackAbility_==5?.8f:1.f); }
  float BuildBonus(unsigned mask,float TalentInfo::*stat) const;
  int FrontierCompleted() const { return frontierCompleted_; }
  bool FrontierActive() const { return frontierActive_ || ReplayActive(); }
  int EncounterChapter() const { return ReplayActive()?replayChapter_:frontierCompleted_; }
  bool ReplayActive() const { return replayChapter_>=0; }
  bool ReplayAvailable(QuestId id) const;
  const ExpeditionReport& ReplayReport() const { return replayReport_; }
  float ReplayReportTime() const { return replayReportTime_; }
  Vec2 FrostFieldPosition() const { return frostField_; }
  static constexpr float frostFieldRadius=3.f;
  float FrostFieldSeconds() const { return frostSeconds_; }
  int EarnedPoints() const { return EarnedTalentPoints(Level()); }
  void Update(float seconds, const Command& command);
  bool CanStand(Vec2 position, float radius = .4f) const;
  float CameraDistance(Vec2 origin, float originY, Vec2 direction, float slope, float desired) const;
  const WorldMap& Map() const { return map_; }
  const std::vector<Obstacle>& Obstacles() const { return map_.Obstacles(); }
  const std::vector<Enemy>& Enemies() const { return enemies_; }
  const std::vector<Enemy>& Beasts() const {return beasts_;}
  EnemyRange<const Enemy> Combatants() const {return {enemies_.data(),enemies_.size(),beasts_.data(),beasts_.size(),watchActors_.data(),WatchCount(),Hunting()?&fieldEnemy_:nullptr};}
  int HuntState(int i) const {return i>=0 && i<6?hunts_[i]:0;}
  unsigned HuntMarks(int i) const {return i>=0 && i<6?huntMarks_[i]:0;}
  int HuntProgress(int i) const;
  bool HuntReady(int i) const;
  int TrackedHunt() const {return trackedHunt_;}
  void TrackHunt(int i) {if(i>=0 && i<6 && hunts_[i]==1)watch_.tracking=false;trackedHunt_=i>=0 && i<6 && hunts_[i]==1?i:-1;}
  Vec2 HuntObjective(int i) const;
  std::string HuntSummary(int i) const;
  Vec2 Player() const { return player_; }
  float Height() const { return height_; }
  float WorldHeight() const {return map_.Height(player_)+height_;}
  float VerticalSpeed() const { return velocityY_; }
  bool Grounded() const { return height_==0 && velocityY_<=0; }
  // Impact speed and time since contact within the latest update; zero otherwise.
  float LandingSpeed() const { return landingSpeed_; }
  float LandingElapsed() const { return landingElapsed_; }
  bool JumpedThisUpdate() const { return jumpedThisUpdate_; }
  bool DashedThisUpdate() const { return dashedThisUpdate_; }
  bool Dashing() const { return dashRemaining_>0; }
  float DashPhase() const { return Dashing()?1-dashRemaining_/MobilityDuration():0; }
  float Facing() const { return facing_; }
  float MovementDistance() const { return movementDistance_; } // excludes dash/respawn
  Vec2 MovementVelocity() const { return movementVelocity_; }
  float GroundMovementDistance() const { return groundMovementDistance_; }
  void StopMovement(bool preserveFlight=false) { care_.Stop(); supplySite_=-1;supplyCharge_=0;courtChannel_=0;courtChannelSite_=-1;queuedAttack_=-1; queueRemaining_=0; recoveryCast_=0; movementVelocity_={}; movementDistance_=groundMovementDistance_=0; jumpBuffer_=0; dashRemaining_=dashTravelLeft_=0; dashTarget_=retreatThreat_=0; if(!preserveFlight || !ProjectileInFlight())CancelAttack(); }
  int QueuedAttack() const { return queuedAttack_; }
  // Iron guard occupies the shield arm after contact. The weapon stays
  // committed to its target and cannot start another stroke any earlier.
  bool ShieldTransfer() const {return guardTransfer_;}
  EntityId ShieldThreat() const {return guardFoe_;}
  bool ShieldEquippedForStroke() const {
    return class_==ClassId::Warrior && Attacking() && !guardTransfer_ &&
      inventory_.Worn(GearSlot::Offhand)!=Item::None && inventory_.Worn(GearSlot::Weapon)!=Item::None;
  }
  bool CanRaiseDuringRecovery() const {
    return ShieldEquippedForStroke() && attackAge_>=combat::Contact(HeavyAttack());
  }
  float BufferWindow(int index) const {
    return guardTransfer_ && DisciplineSeconds()>0 && (index==0 || index==12)?.46f:.22f;
  }
  bool CanBufferAttack(int index) const {
    if(index==2) {
      if(class_==ClassId::Priest || !PreparingProjectile() || health_<=0 || Dashing() || cooldowns_[2]>0)return false;
      const float until=(combat::StrokeStart(HeavyAttack())-attackAge_)/AttackRate();
      return until>0 && until<=BufferWindow(2);
    }
    if(index==3) {
      if(!ShieldEquippedForStroke() || health_<=0 || cooldowns_[3]>0 || Dashing() || CastingRecovery())return false;
      const float until=(combat::Contact(HeavyAttack())-attackAge_)/AttackRate();
      return until>0 && until<=.22f;
    }
    if(class_==ClassId::Priest && CastingRecovery() && (index==0 || index==1)) {
      const auto* victim=TargetActor();
      return health_>0 && !Dashing() && recoveryCast_<=BufferWindow(index) &&
        cooldowns_[index]<=recoveryCast_ && victim && victim->health>0 && victim->state!=EnemyState::Returning;
    }
    if(LandingShot(index)) {
      const auto* enemy=TargetActor();
      return health_>0 && enemy && enemy->health>0 && enemy->state!=EnemyState::Returning;
    }
    const bool focused=class_==ClassId::Warrior || class_==ClassId::Scout || class_==ClassId::Mage || class_==ClassId::Priest;
    if(!ValidSpell(index) || (index!=0 && index!=1 && !(focused && index>=5)) ||
       (index>=8 && (!AdvancedClass(class_) || Level()<SpellLevel(index))) ||
       ((index==6 || index==11) && !EmpoweredReady()) || health_<=0 || Dashing() || CastingRecovery() ||
       !TargetActor() || TargetActor()->health<=0 || TargetActor()->state==EnemyState::Returning) return false;
    const float remaining=Attacking()?(combat::Duration(HeavyAttack())-attackAge_)/AttackRate():0;
    const float wait=std::max(remaining,cooldowns_[index]);return wait>0 && wait<=BufferWindow(index);
  }
  bool CastingRecovery() const { return recoveryCast_>0; }
  float RecoveryCastDuration() const { return ClassRecoveryCast(class_)/(1+BuildBonus(build_,&TalentInfo::castSpeed)); }
  float RecoveryProgress() const { return CastingRecovery()?1-recoveryCast_/RecoveryCastDuration():0; }
  bool PreparingProjectile() const {
    return (class_==ClassId::Mage || class_==ClassId::Scout || class_==ClassId::Priest) && Attacking() && !projectileReleased_;
  }
  RetreatPreview ScoutExit() const;
  int DodgeSide() const { return Dashing()?dodgeSide_:queuedAttack_==2?queuedSide_:0; }
  float ReleaseYaw() const { return releaseYaw_; }
  bool LandingShot(int index) const {
    if(class_!=ClassId::Scout || !Dashing() || !retreatThreat_ || (index!=0 && index!=12))return false;
    const float flight=ProjectileInFlight()?(combat::Contact(HeavyAttack())-attackAge_)/AttackRate():0;
    return dashRemaining_<=BufferWindow(index) && flight<=dashRemaining_ && cooldowns_[index]<=dashRemaining_;
  }
  bool ProjectileInFlight() const {return projectileReleased_ && attackAge_<combat::Contact(HeavyAttack());}
  bool CanEvadeAfterRelease() const {return class_!=ClassId::Priest && projectileReleased_ && !Dashing() && health_>0 && cooldowns_[2]<=0;}
  Vec2 ReleaseOrigin() const {return releaseOrigin_;}
  float ReleaseHeight() const {return releaseHeight_;}
  CastFailure ProjectileAim() const;
  bool Attacking() const { return attackAbility_>=0; }
  int AttackAbility() const { return attackAbility_; }
  EntityId AttackTargetId() const { return attackTarget_; }
  bool OpeningAttack() const { return attackAbility_==7; }
  bool SignatureAttack() const { return attackAbility_==6; }
  bool TechniqueAttack() const { return attackAbility_==5; }
  bool HeavyAttack() const { return attackAbility_==1 || attackAbility_==5 || attackAbility_==6 || (attackAbility_>=8 && attackAbility_!=12); }
  bool NormallySteadyAttack(int index) const {
    return CombatStyleInfo().steadyHeavy && (index==1 || index==5 || index==6 || index==9 || index==11 ||
      ((index==8 || index==14) && class_==ClassId::Mage) || (index==8 && class_==ClassId::Priest));
  }
  bool SteadyAttack(int index) const {return NormallySteadyAttack(index) &&
    !(class_==ClassId::Mage && (discipline_.ready>0 || (Attacking() && attackAbility_==index && attackConfluence_)));}
  float DisciplineSeconds() const {return std::max(0.f,discipline_.ready);}
  float GuardWindow() const {return std::max(0.f,discipline_.guard);}
  unsigned ElementMask() const {return class_==ClassId::Mage && discipline_.elements>0 && TargetActor() &&
    TargetActor()->id==discipline_.target && TargetActor()->health>0 && TargetActor()->state!=EnemyState::Returning?discipline_.mask:0;}
  float ElementSeconds() const {return ElementMask()?std::max(0.f,discipline_.elements):0;}
  bool ConfluenceCast() const {return Attacking() && attackConfluence_;}
  bool DisciplineReady(int ability) const {return DisciplineSeconds()>0 && (class_==ClassId::Mage?NormallySteadyAttack(ability):class_==ClassId::Priest?ability==0 || ability==1:ability==0 || ability==12);}
  int ChainSteps() const {const auto* target=TargetActor();return target && target->health>0 && target->state!=EnemyState::Returning?chain_.Steps(target->id):0;}
  float ChainSeconds() const {return ChainSteps()>0?chain_.remaining:0;}
  bool ChainReady(int ability) const {return ChainSteps()>=2 && CombatChain::Finisher(ability);}
  float AttackSeconds() const { return Attacking()?attackAge_:-1.f; }
  float AttackProgress() const { return Attacking()?attackAge_/combat::Duration(HeavyAttack()):0; }
  float Health() const { return health_; }
  int Experience() const;
  int Level() const;
  // Identity of the current single-character campaign, shared by all UI views.
  const char* Nickname() const { return nickname_.c_str(); }
  const char* ClassName() const { return class_==ClassId::Warrior?"Dawnwatch guard":ClassInfo().name; }
  int LevelStartExperience() const { return levelExperience[Level()-1]; }
  int NextLevelExperience() const { return levelExperience[std::min(Level(),levelCap-1)]; }
  float MaxHealth() const { return ClassInfo().health+20.f*(Level()-1)+BuildBonus(build_,&TalentInfo::health); }
  bool HasTalent(Talent talent) const { return rpg::HasTalent(build_,talent); }
  int TalentPoints() const;
  const char* TalentStatus(Talent talent) const;
  const char* BuildChangeStatus() const;
  const char* TalentResetStatus() const;
  unsigned BuildMask() const { return build_; }
  int Loadout(int slot) const { return slot>=0 && slot<int(loadouts_.size())?loadouts_[slot]:-1; }
  BuildStats PreviewBuild(unsigned mask) const;
  const char* LoadoutStatus(const BuildCommand& command) const;
  float StrikeBonus() const { return 3.f*(Level()-1)+BuildBonus(build_,&TalentInfo::strike); }
  float HeavyBonus() const { return 5.f*(Level()-1)+BuildBonus(build_,&TalentInfo::heavy); }
  float MendHealing() const { return ClassInfo().healing+BuildBonus(build_,&TalentInfo::mend); }
  float RecoveryWard() const { return ClassRecoveryBarrier(class_)+(ClassHealer(class_)?0:BuildBonus(build_,&TalentInfo::mend)*.5f+(HasTalent(Talent::Mercy) && health_<=MaxHealth()*.35f?10.f:0.f)+(HasTalent(Talent::Overflow)?12.f:0.f)); }
  float MendHealingNow() const { return MendHealing()+(ClassHealer(class_) && HasTalent(Talent::Mercy) && health_<=MaxHealth()*.35f?20.f:0.f); }
  float HeavyMultiplier(float health,float maximum) const {
    return HasTalent(Talent::Executioner) && maximum>0 && health>0 && health<=maximum*.5f?1.25f:1.f;
  }
  float HeavyDamageAgainst(float health,float maximum) const { return HeavyDamage()*HeavyMultiplier(health,maximum); }
  float AbilityCooldown(int index) const { return index==12?spells[index].cooldown-BuildBonus(build_,&TalentInfo::basicCooldown):index>=5 && ValidSpell(index)?spells[index].cooldown:ValidSpell(index)?abilityCooldowns[index]-
    (index==3?BuildBonus(build_,&TalentInfo::mendCooldown):index==2?BuildBonus(build_,&TalentInfo::dashCooldown):
    index==1?BuildBonus(build_,&TalentInfo::heavyCooldown):BuildBonus(build_,&TalentInfo::basicCooldown)):0; }
  int DefeatedCount() const;
  bool HasWardArmor() const { return anchorQuest_==AnchorQuest::Complete; }
  bool WardArmorEquipped() const { return inventory_.Worn(GearSlot::Chest)==Item::Ward; }
  TrophyBook Trophies() const;
  ForgeBudget ForgeResources() const;
  const Inventory& Items() const { return inventory_; }
  ItemInfo ItemDefinition(Item item) const { return inventory_.Rated(DescribeClassItem(item,class_)); }
  float DamageReduction() const;
  const std::vector<CombatFeedback>& Feedback() const { return feedback_; }
  float HurtFlash() const { return hurtFlash_; }
  bool DamagedThisUpdate() const { return damagedThisUpdate_; }
  float AttackFlash() const { return attackFlash_; }
  const auto& VisualEvents() const { return visualEvents_; }
  std::size_t VisualEventCount() const { return visualEventCount_; }
  unsigned VisualEventsDropped() const { return visualEventsDropped_; }
  static constexpr unsigned visualEventCapacity=64;
  int Target() const { return target_; }
  const Enemy* TargetActor() const;
  const std::array<Enemy,3>& Dummies() const { return dummies_; }
  static constexpr EntityId friendlyBase=300;
  static constexpr int friendlyCount=int(WorldMap::residents.size())+2;
  static Vec2 FriendlyPosition(int index) { return index>=5?WorldMap::residents[index-2].position:index<3?WorldMap::residents[index].position:index==3?WorldMap::questGiver:WorldMap::quartermaster; }
  static const char* FriendlyName(int index) { return index>=5?WorldMap::residents[index-2].name:index<3?WorldMap::residents[index].name:index==3?"Beacon keeper":"Quartermaster"; }
  int FriendlyTarget() const { return friendlyTarget_; }
  // Project a committed rush with the current positions held fixed.
  float ForecastCharge(const Enemy&) const;
  float LanceLength(const Enemy&,float heading) const;
  bool InStrike(const Enemy&,float advance) const;
  bool VisibleEnemyCast(const Enemy& enemy) const {
    return enemy.health>0 && enemy.windup>0 && enemy.state==EnemyState::Pursuing &&
      std::hypot(player_.x-enemy.position.x,player_.z-enemy.position.z)<=12.f &&
      HasLineOfSight(enemy.position,player_);
  }
  bool EnterGateDrill(int tier=0,IronBell::Lesson lesson=IronBell::Lesson::None);
  bool BeginTrialPair(int tier,TrialPair::Kits kits);
  bool SwapTrialKit();
  const RuneState& Engraving()const{return rune_;}
  const char* InvocationStatus()const;
  RuneAim InvocationAim()const;
  int RuneRank()const{return trials_.best[2]?3:trials_.best[1]?2:1;}
  const BellRecords& Trials()const{return trials_;}
  bool CanEnterTrial() const;
  bool LeaveGateDrill();
  bool BindTrialPractice(const Simulation& result);
  const GateDrill& Gate()const{return gate_;}
  const auto& BellStrikes()const{return bellStrikes_;}
  GateWatch Watch() const;
  bool WatchVisible() const {return !gate_.Active() && !ReplayActive();}
  bool CanTakeCoach() const;
  Vec2 WatchObjective() const;
  bool Sparring() const { return sparring_; }
  const Enemy& SparringOpponent() const { return trainer_; }
  float SparringSeconds() const { return sparringRemaining_; }
  int SparringDamageDealt() const { return sparringDealt_; }
  int SparringDamageTaken() const { return sparringTaken_; }
  float SparringReportTime() const { return sparringReportTime_; }
  const std::string& SparringResult() const { return sparringResult_; }
  int Gold() const { return gold_; }
  bool NearQuartermaster() const;
  bool CanTrade() const;
  bool TradeRequested() const { return tradeRequested_; }
  int ShopStock(int offer) const;
  const char* PurchaseStatus(int offer) const;
  int BuybackCount(Item item) const { return ValidItem(item)?buyback_[int(item)]:0; }
  const char* TradeStatus(const TradeCommand& command) const;
  int FieldDoses() const {return int(watch_.mill.doses+watch_.inquest.doses);}
  int Potions() const { return inventory_.Count(Item::Potion); }
  bool HasRewardWeapon() const { return inventory_.Count(Item::Watchguard)>0; }
  bool RewardWeaponEquipped() const { return inventory_.Worn(GearSlot::Weapon)==Item::Watchguard; }
  float StrikeDamage() const { return inventory_.Stats().strike+StrikeBonus()+ClassInfo().strike; }
  float HeavyDamage() const { return inventory_.Stats().heavy+HeavyBonus()+ClassInfo().heavy; }
  float PotionCooldown() const { return potionCooldown_; }
  const char* AbilityStatus(int index) const;
  QuestId QuestDialogue() const { return questDialogue_; }
  QuestId CurrentQuest() const;
  Vec2 DialoguePosition() const { return QuestLocation(questDialogue_); }
  bool SurveyActive() const { return frontierActive_ && frontierCompleted_==8; }
  unsigned SurveyMask() const { return surveyMask_; }
  bool ExpeditionActive() const { return frontierActive_ && (frontierCompleted_==10 || frontierCompleted_==11 || frontierCompleted_==13); }
  unsigned ExpeditionMask() const { return expeditionMask_; }
  Vec2 ExpeditionSite(int index) const { return WorldMap::expeditionSites[index+(frontierCompleted_==13?6:frontierCompleted_==11?3:0)]; }
  bool RitualActive() const {return FrontierActive() && EncounterChapter()==14;}
  bool SuppliesActive() const {return frontierActive_ && frontierCompleted_==13;}
  int SupplyChannelSite() const {return supplySite_;}
  float SupplyChannelProgress() const {return supplyCharge_/3.f;}
  int RitualStage() const {return ritualStage_;}
  float RitualCharge() const {return ritualCharge_/4.f;}
  bool CourtActive() const {return FrontierActive() && EncounterChapter()==15;}
  unsigned CourtSeals() const {return courtSeals_;}
  float CourtChannelProgress() const {return courtChannel_/2.5f;}
  int CourtChannelSite() const {return courtChannelSite_;}
  int CourtWardCount() const {return CourtActive()?3-int(bool(courtSeals_&1))-int(bool(courtSeals_&2))-int(bool(courtSeals_&4)):0;}
  bool CourtGuarded(int site) const;
  bool CourtProtected(const Enemy& enemy) const {return CourtWardCount()>0 && enemy.id==105;}
  bool WardProtected(const Enemy& enemy) const {
    if(enemy.id==WolfRescue::hunter)return watch_.rescue.Guarded();
    if(enemy.id==TuskHunt::id)return watch_.hunt.Armoured();
    return gate_.bell.Protected(enemy.id) || CourtProtected(enemy) || (enemy.id==TideLedger::buyer && watch_.inquest.Shield()) || (enemy.id==SaltCutters::skipper && watch_.cutters.Shield()) || (enemy.id==Lighthouse::clerk && watch_.light.Shield()) || (enemy.id==Anchorage::captain && watch_.harbour.Shield()) ||
      (enemy.id==SaltMill::radek && watch_.mill.Shield()) || (enemy.id==FeverWard::miron && watch_.fever.Tether());
  }
  bool FinisherSetup(const Enemy& enemy) const {return AdvancedClass(class_) && class_!=ClassId::Priest && enemy.health>0 && !WardProtected(enemy) &&
    (class_==ClassId::Mage?(enemy.snared>0 || enemy.rooted>0):enemy.exposed>0);}
  bool FrontierReady() const { return RitualActive()?ritualStage_==4:SurveyActive()?surveyMask_==7:ExpeditionActive()?expeditionMask_==7:(!CourtActive() || courtSeals_==7) && DefeatedCount()==int(enemies_.size()); }
  QuestStage DialogueStage() const;
  QuestAction QuestPrimaryAction() const;
  const char* QuestConfirmStatus() const;
  void CloseQuestDialogue() { questDialogue_=QuestId::None; }
  Quest QuestState() const { return quest_; }
  AnchorQuest AnchorState() const { return anchorQuest_; }
  float ChannelProgress() const { return channelRemaining_>0?1-channelRemaining_/channelDuration:0; }
  bool Channeling() const { return channelRemaining_>0; }
  std::string Objective() const;
  std::string CampaignObjective() const;
  std::string InteractionPrompt() const;
  Vec2 ObjectivePosition() const;
  float Cooldown(int index) const { return ValidSpell(index)?cooldowns_[index]:0; }
  const std::string& Message() const { return message_; }
  LootSummary NearbyLoot() const;
  const LootSummary& LastLoot() const { return lootReport_; }
  std::string Save() const;
  bool Load(const std::string& data);
  void Notify(const std::string& message) { message_ = message; }
  static constexpr Vec2 questGiver = WorldMap::questGiver;
  static constexpr std::array<float,4> abilityCooldowns{spells[0].cooldown,spells[1].cooldown,spells[2].cooldown,spells[3].cooldown};
  static constexpr float channelDuration = 3.f;
private:
  GateDrill gate_;
  std::array<BellStrike,2> bellStrikes_{};
  float combatStep_=0;
  bool ContactProtected(const Enemy& e,float tail)const {
    return WardProtected(e) || gate_.bell.LateContact(e.id,combatStep_,tail);
  }
  BellRecords trials_;
  RuneState rune_;
  void Inscribe(Inscription);
  void InvokeRune();
  void PulseRune(Vec2 hero,float elapsed);
  bool RuneVictim(const Enemy&)const;
  bool InRuneCircle(Vec2 centre,Vec2 point,float radius)const;
  const Enemy* NextConductor(Vec2 from,EntityId previous)const;
  void DealContact(Enemy&,float damage,float elapsed);
  void ApplyRuneHit(Enemy&,float power,float elapsed);
  void ResolveDefeat(Enemy&,int previousLevel,bool trainingTarget);
  GateWatch watch_;
  std::array<Enemy,3> watchActors_{};
  Enemy fieldEnemy_{};
  bool Hunting()const{return WatchVisible() && (watch_.hunt.Active() || watch_.rescue.Active());}
  void OrderWolf(WatchOrder order);
  void BeginRescue(float hp=0);
  void AdvanceRescue(float dt,float tail,Vec2 to,float height);
  void ResolveSnare(bool defended,float tail);
  void EndRescue(bool won);
  bool ReadRescue(std::istream& in);
  void UpdateCompanion(float dt,WolfRescue::Guide guide={});
  bool WolfFetch(const Enemy& enemy)const;
  std::vector<Vec2> wolfPath_;
  std::size_t wolfStep_=0;
  float wolfRepath_=0,wolfSearch_=0;
  void CallTusker(float hp=0);
  void AdvanceHunt(float dt,float tail,Vec2 from,Vec2 to,float h0,float h1);
  void EndHunt(bool won);
  bool ReadHunt(std::istream& in);
  void HuntCoach(bool storm);
  unsigned WatchCount() const {
    if(!WatchVisible())return 0;
    if(watch_.inquest.Fighting() || watch_.cutters.Fighting() || watch_.light.Fighting() || watch_.harbour.Fighting() || watch_.toll.Fighting() || watch_.mill.Fighting())return 1;
    if(watch_.quay.Fighting())return watch_.quay.Crew();
    if(watch_.fever.Fighting())return 1;
    if(watch_.wagon.Fighting())return 2;
    if(watch_.vigil.Fighting())return watch_.vigil.Count();
    if(watch_.defence.Assault())return watch_.defence.Count();
    if(watch_.raid.Fighting())return watch_.raid.Count();
    if(watch_.night.Active())return 2;
    if(watch_.convoy.Defending())return watch_.Ambushers();
    if(watch_.north.Active())return 2;
    return watch_.Posted()?(watch_.Called()?3u:2u):0u;
  }
  void DescribeDefence(GateWatch& view) const;
  void DescribeLedger(GateWatch& view) const;
  void SailToLedger();
  bool LedgerInteraction();
  void PlaceBuyer();
  void AdvanceLedger(float dt);
  void ResolveLedger(float dt,float tail,Vec2 contact);
  void SaveLedger(std::ostream& out)const;
  bool LoadLedger(std::istream& in);
  void DescribeCutters(GateWatch& view) const;
  bool CutterInteraction();
  void PlaceSkipper();
  void AdvanceCutters(float dt);
  void AdvanceCable(float dt,float tail,Vec2 before,Vec2 after,float startY,float endY);
  void SaveCutters(std::ostream& out) const;
  bool LoadCutters(std::istream& in);
  void DescribeLight(GateWatch& view) const;
  void OrderLight(WatchOrder order);
  bool LightInteraction();
  void PlaceClerk();
  void AdvanceLight(float dt);
  void AdvanceLens(float step,float tail,Vec2 player);
  void SaveLight(std::ostream& out) const;
  bool LoadLight(std::istream& in);
  void DescribeHarbour(GateWatch& view) const;
  void SailToAnchorage();
  bool HarbourInteraction();
  void PlaceCorsair();
  void AdvanceHarbour(float dt);
  void AdvanceMortar(float step,float tail,Vec2 player);
  void SaveHarbour(std::ostream& out) const;
  bool LoadHarbour(std::istream& in);
  void DescribeToll(GateWatch& view) const;
  void OrderToll(WatchOrder order);
  bool TollInteraction();
  void PlaceProvost();
  void AdvanceToll(float dt);
  void AdvanceVolley(float step,float tail,Vec2 player);
  void SaveToll(std::ostream& out) const;
  bool LoadToll(std::istream& in);
  void DescribeMill(GateWatch& view) const;
  void OrderMill(WatchOrder order);
  bool MillInteraction();
  void PlaceMiller();
  void AdvanceMill(float dt);
  void AdvancePressure(float step,float tail,Vec2 from,Vec2 to);
  void SaveMill(std::ostream& out) const;
  bool LoadMill(std::istream& in);
  void DescribeQuay(GateWatch& view) const;
  void OrderQuay(WatchOrder order);
  bool QuayInteraction();
  void PlaceQuayEnemy(unsigned i);
  void AdvanceQuay(float dt);
  void AdvanceBreaker(float step,float tail,Vec2 from,Vec2 to,const Vec2* guards);
  void SaveQuay(std::ostream& out) const;
  bool LoadQuay(std::istream& in);
  void DescribeFever(GateWatch& view) const;
  void OrderFever(WatchOrder order);
  void PlaceBellkeeper();
  bool FeverInteraction();
  void AdvanceSignal(float step,float tail,Vec2 position);
  void AdvanceFever(float dt);
  void SaveFever(std::ostream& out) const;
  bool LoadFever(std::istream& input);
  void DescribeWagon(GateWatch& view) const;
  void OrderWagon(WatchOrder order);
  void PlacePillager(unsigned i);
  bool WagonInteraction();
  void AdvanceWagon(float dt);
  void SaveWagon(std::ostream& out) const;
  bool LoadWagon(std::istream& input);
  void DescribeVigil(GateWatch& view) const;
  void OrderVigil(WatchOrder order);
  bool VigilInteraction();
  void PlaceNightRaider(unsigned slot);
  void BeginVigilWave(bool second);
  void AdvanceSalvo(float dt,float tail);
  void AdvanceVigil(float dt);
  void SaveVigil(std::ostream& out) const;
  bool LoadVigil(std::istream& in);
  void OrderDefence(WatchOrder order);
  void PlaceBesieger(unsigned slot);
  bool DefenceInteraction();
  void DescribeAfterBell(GateWatch& view) const;
  void OrderAfterBell(WatchOrder order);
  bool AfterBellInteraction();
  void DescribeTimber(TimberRun& view) const;
  bool TimberInteraction(const TimberRun& view);
  void PullTimber();
  void AdvanceAfterBell(float dt);
  void SaveAfterBell(std::ostream& out) const;
  bool LoadAfterBell(std::istream& in);
  void AdvanceDefence(float dt);
  void AdvanceRam(Enemy& ram,float dt,float frameTail);
  void AdvanceBolt(float dt);
  void SaveDefence(std::ostream& out) const;
  bool LoadDefence(std::istream& in);
  void DescribeRaid(GateWatch& view) const;
  void OrderRaid(WatchOrder order);
  void PlaceRaider(unsigned slot);
  bool RaidInteraction();
  void AdvanceRaid(float dt);
  void SaveRaid(std::ostream& out) const;
  bool LoadRaid(std::istream& in);
  void DescribeCrossing(GateWatch& view) const;
  void OrderCrossing(WatchOrder order);
  void PlaceLookout(unsigned slot);
  void RaiseAlarm(unsigned slot);
  bool CrossingInteraction();
  void AdvanceCrossing(float dt);
  void SaveCrossing(std::ostream& out) const;
  bool LoadCrossing(std::istream& in);
  void DescribeConvoy(GateWatch& view) const;
  void OrderConvoy(WatchOrder order);
  void SpawnAmbusher(unsigned slot);
  void AdvanceConvoy(float dt,const Command& command);
  bool ConvoyInteraction();
  void SaveConvoy(std::ostream& out) const;
  bool LoadConvoy(std::istream& in);
  void DescribeNorth(GateWatch& view) const;
  void OrderNorth(WatchOrder order);
  void AdvanceNorth(float dt,const Command& command);
  void EngageNorth(unsigned id);
  void StartNorthActor(unsigned i);
  bool SignalInteraction();
  Vec2 NorthObjective() const;
  bool LoadNorth(std::istream& in);
  void SaveNorth(std::ostream& out) const;
  void SetWatchActor(unsigned index);
  void OrderWatch(WatchOrder order);
  void StartLanterns();
  bool LanternInteraction();
  void AdvanceLanterns(float dt,const Command& command,Vec2 from);
  void OrderBread(WatchOrder order);
  bool BreadInteraction();
  bool TrailInteraction();
  bool CampSafe() const;
  bool CampReturnSafe() const;
  void AdvanceCamp(float dt,const Command& c,Vec2 from);
  bool CanCatchGrain() const;
  void AdvanceBread(float dt,const Command& command,Vec2 from);
  void AdvanceWatch(float dt,const Command& command);
  bool WatchInteraction();
  void DisruptWatch();
  std::string SaveWatch() const;
  bool LoadWatch(std::istream& input);
  std::shared_ptr<const Simulation> campaign_;
  void AdvanceGateDrill(float dt);
  void FitTrialPair(TrialPair pair);
  void BeginBellWave(int wave);
  void AdvanceChoir();
  void AdvancePeal(float dt);
  void AdvanceBell(float dt);
  void FinishBell(GateDrill::Phase result);
  LootSummary lootReport_;
  bool LootAccessible(const Enemy& enemy) const;
  void CollectNearbyLoot();
  bool ValidTrophies()const;
  void ClaimTrophy(Item item);
  void AwardDrops(const TrophyBook& previous,LootSummary& result);
  std::vector<Enemy> beasts_;
  EnemyRange<Enemy> CombatantsMutable() {return {enemies_.data(),enemies_.size(),beasts_.data(),beasts_.size(),watchActors_.data(),WatchCount(),Hunting()?&fieldEnemy_:nullptr};}
  std::array<int,6> hunts_{};
  std::array<unsigned,6> huntMarks_{};
  std::uint64_t beastKills_=0,beastLoot_=0;
  int trackedHunt_=-1;
  void PopulateBeasts();
  void UpdateBeasts(float dt);
  void BeastDefeated(Enemy& enemy,int oldLevel);
  void ConfirmHunt(QuestAction action);
  int WildernessGold() const;
  int WildernessExperience() const;
  std::string SaveWilderness() const;
  bool LoadWilderness(const std::string& data,int savedVersion);
  int replayChapter_=-1;
  std::vector<Enemy> campaignEnemies_;
  ExpeditionReport replayReport_;
  float replayReportTime_=0;
  void BeginReplay();
  void EndReplay(bool victory);
  void RestoreCampaignEncounter();
  Vec2 frostField_{};
  float frostSeconds_=0;
  void UpdateFrostField(float dt);
  int frontierCompleted_=0,legacyLoot_=0;
  bool frontierActive_=false;
  unsigned surveyMask_=0,expeditionMask_=0;
  int ritualStage_=0;
  float ritualCharge_=0;
  unsigned courtSeals_=0;
  float courtChannel_=0;
  int courtChannelSite_=-1;
  void UpdateCourt(float dt,const Command& command);
  void UpdateSupplies(float dt,const Command& command);
  int supplySite_=-1;
  float supplyCharge_=0;
  void AdvanceRitual();
  void UpdateRitual(float dt);
  void PrepareFrontierEnemies(int rank);
  ClassId class_=ClassId::Warrior;
  std::string nickname_="Frontier guard";
  Appearance appearance_;
  void Move(Vec2& position, Vec2 displacement, float radius);
  void SelectTarget();
  enum class DashCheck { Ready, NoTarget, Returning, TooClose, TooFar, Blocked };
  DashCheck CheckDashTarget() const;
  const Enemy* DashTargetActor() const;
  void UseAbility(int index,float visualElapsed=0,int side=0);
  Enemy* AttackVictim();
  const Enemy* CommittedActor() const;
  CastFailure CheckProjectileAim(const Enemy* target,Vec2 from,float height) const;
  void BreakProjectile(CastFailure reason,float elapsed);
  void ResolveAttack(float elapsed);
  void ResolveContact(Enemy& enemy,float elapsed);
  void UpdateCombat(float dt,bool advanceAttack,Vec2 from,float fromHeight,bool advanceHeal=false);
  void RaiseDuringRecovery(float elapsed);
  void TurnShield(float dt,float frameTail);
  void CancelAttack() {
    guardTransfer_=false;guardFoe_=0;
    projectileReleased_=false;releaseOrigin_={};releaseHeight_=releaseYaw_=0;
    if(queuedAttack_==2 || queuedAttack_==3){queuedAttack_=-1;queueRemaining_=0;}
    attackAbility_=-1; attackAge_=attackDamage_=attackFlash_=0; attackTarget_=0; attackEmpowered_=attackConfluence_=false; }
  void LearnTalent(int index);
  void ResetTalents();
  void ChangeBuild(const BuildCommand& command);
  void Interact();
  bool CanTalkToKeeper() const;
  bool CanReadSurvey(Vec2 site) const;
  void ConfirmQuest(QuestAction action);
  bool HasLineOfSight(Vec2 from, Vec2 to) const;
  void UpdateEnemy(Enemy& enemy, float dt,float frameTail);
  void AdvanceEnemy(Enemy& enemy,float dt,float frameTail);
  void AdvanceSupplyPatrol(Enemy& enemy,float dt);
  bool ClearEnemyStep(const Enemy&,Vec2) const;
  float SweepFraction(const Enemy&,Vec2) const;
  float ChargeBudget(const Enemy&,float seconds) const;
  void MoveEnemy(Enemy& enemy,Vec2 displacement,bool steer=true);
  void SeparateEnemies(float dt);
  void Emit(FeedbackKind kind,Vec2 position,int amount=0,bool incoming=false);
  void RestoreForLevel(int previousLevel);
  void Respawn(bool atCamp);
  void DamagePlayer(float damage,float incomingFacing,float visualElapsed,EntityId attacker,CombatVisualEvent* beastStrike);
  void EmitVisual(CombatVisualKind kind,Vec2 position,float height,float facing,EntityId actor=0,float elapsed=0);
  void StartSparring();
  void EndSparring(const char* result);
  void Buy(int offer);
  int GoldSpent() const;
  int BuybackValue() const;
  void Trade(const TradeCommand& command);
  WorldMap map_;
  std::vector<Enemy> enemies_;
  Vec2 player_{0,-10};
  float height_ = 0, velocityY_ = 0, facing_ = 0, health_ = 100, attackFlash_ = 0;
  Vec2 movementVelocity_{};
  float airSpeedLimit_=4;
  float jumpBuffer_=0;
  float dashRemaining_=0,dashTravelLeft_=0;
  Vec2 retreatDirection_{};
  EntityId dashTarget_=0; // accepted target identity; selection may change during travel
  int attackAbility_=-1;
  bool projectileReleased_=false;
  float releaseYaw_=0;
  int queuedSide_=0,dodgeSide_=0;
  Vec2 releaseOrigin_{};
  float releaseHeight_=0;
  EntityId attackTarget_=0;
  float attackAge_=0,attackDamage_=0;
  int classResource_=0;
  bool attackEmpowered_=false;
  struct Prayer {
    float strength=0,remaining=0;
    bool answered=false;
  } prayer_;
  FieldCare care_;
  void UpdateCare(float dt,const Command& command);
  void FoldPrayer();
  void InterruptRecovery(CastFailure reason,float elapsed=0);
  float barrier_=0,recoveryCast_=0,evasion_=0;
  void CompleteRecovery(float visualElapsed=0);
  float movementDistance_ = 0;
  float groundMovementDistance_ = 0;
  float landingSpeed_ = 0, landingElapsed_ = 0;
  bool damagedThisUpdate_ = false;
  bool jumpedThisUpdate_ = false, dashedThisUpdate_ = false;
  std::array<float,spells.size()> cooldowns_{};
  CombatChain chain_;
  ClassDiscipline discipline_;
  bool attackConfluence_=false;
  EntityId retreatThreat_=0;
  Vec2 retreatOrigin_{},retreatThreatPosition_{};
  int target_ = -1, gold_ = 0;
  int friendlyTarget_=-1;
  std::array<Enemy,3> dummies_{};
  int queuedAttack_=-1;
  EntityId queuedTarget_=0,guardFoe_=0;
  bool guardTransfer_=false;
  float queueRemaining_=0;
  unsigned build_=0;
  std::array<int,3> loadouts_{{-1,-1,-1}};
  Inventory inventory_;
  std::array<int,shopOffers.size()> purchases_{};
  std::array<int,int(Item::Count)> buyback_{};
  bool tradeRequested_=false;
  Enemy trainer_;
  bool sparring_=false;
  float sparringRemaining_=0,sparringReportTime_=0;
  int sparringDealt_=0,sparringTaken_=0;
  std::string sparringResult_;
  float potionCooldown_ = 0;
  QuestId questDialogue_=QuestId::None; // reading state is transient and never saved
  Quest quest_ = Quest::Available;
  AnchorQuest anchorQuest_ = AnchorQuest::Locked;
  float channelRemaining_ = 0, hurtFlash_ = 0;
  std::vector<CombatFeedback> feedback_;
  std::uint64_t feedbackSequence_=0;
  std::array<CombatVisualEvent,visualEventCapacity> visualEvents_{};
  std::size_t visualEventCount_ = 0;
  unsigned visualEventsDropped_=0;
  std::string message_ = "Approach the gold beacon and press E to accept the patrol.";
};
}
