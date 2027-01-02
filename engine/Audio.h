#pragma once
#include "game/Simulation.h"
#include "game/CommandExecution.h"
#include "game/CreatureContacts.h"
#include "game/SceneSnapshot.h"
#include "engine/EffectEnvelope.h"
#include "engine/WorldAcoustics.h"
#include "engine/RoomReverb.h"
#include <xaudio2.h>
#include <array>
#include <cstdint>
#include <vector>
#include <memory>
#include <optional>

namespace sound {
constexpr unsigned sampleRate=22050;
// The highest designed partial in the three wind beds is 4.68 kHz.
// Keep the full-rate mixer and combat sounds independent of this source.
constexpr unsigned ambienceRate=16000;
constexpr unsigned musicSeconds=48;
enum class Cue { Strike,Heavy,Enemy,Hit,HeavyHit,Hurt,Interrupt,Mend,Potion,Step,Jump,Land,Dash,Cast,Bow,Pistol,
  Holy,Fire,Thorn,Soul,Mind,Song,Rend,Ward,SpellHit,StepGrass,StepDirt,StepWood,LandGrass,LandDirt,LandWood,UiClick,ReserveReady,CastCancelled,EnemyPrepare,BossPrepare,
  PawGrass,PawDirt,PawStone,PawWood,HoofGrass,HoofDirt,HoofStone,HoofWood,WolfThreat,BoarThreat,WolfBite,BoarRush,
  BowDraw,BowHeavy,ArrowImpact,FireGather,FireHeavy,FireImpact,FrostGather,FrostRelease,FrostImpact,ArcaneGather,ArcaneRelease,ArcaneImpact,HolyGather,HolyImpact,HolyMend,WarriorEffort,BowTwin,BowVolley,ArrowPierce,FrostShatter,ArcaneSurge,HolyJudgment,MeteorFall,MeteorImpact,FirestormImpact,HolySanctuary,BowDeadeye,WarriorFinisher,ShieldReady,ShieldBlock,ScoutEvasion,ArrowPin,BowLetDown,Pounce,TuskSweep,Bandage,WatchBell,RopeSnap,MusterHorn,Ballista,RamBrace,GateImpact,FillPail,Quench,Axle,HammerBrace,FocusingGlass,
  ForkAccord,ForkClash,EchoWarning,BellFracture,Count };
bool IsStep(Cue cue);
bool IsLanding(Cue cue);
Cue GroundCue(const rpg::WorldMap& map,rpg::Vec2 position,bool landing=false);
Cue CreatureGroundCue(const rpg::WorldMap& map,rpg::Vec2 position,bool hoof);
Cue ClassReleaseCue(rpg::ClassId school);
Cue ClassRecoveryCue(rpg::ClassId school);
Cue PreparationCue(rpg::ClassId school,int ability);
Cue ReleaseCue(rpg::ClassId school,int ability,bool heavy);
Cue ContactCue(rpg::ClassId school,int ability,bool heavy);
bool IsPreparation(Cue cue);
bool Preparing(const rpg::Simulation& state);
bool Preparing(const presentation::PlayerFrame& player);
std::vector<std::int16_t> Generate(Cue cue,unsigned variant=0);
unsigned EffectVariants(Cue cue);
std::vector<std::int16_t> GenerateMusic();
std::vector<std::int16_t> GenerateMenuMusic();
std::vector<std::int16_t> GenerateCombatLayer();
enum class Ambience { Wind,Village,Astral,Count };
std::vector<std::int16_t> GenerateAmbience(Ambience kind);
std::array<float,3> AmbientWeights(rpg::Vec2 position);
struct AmbientMix {
  std::array<float,3> levels{};
  void Update(rpg::Vec2 position,float combat,float seconds);
  void Reset() {levels.fill(0);}
};
bool CombatThreat(const rpg::Simulation& state);
bool CombatThreat(const presentation::SceneSnapshot& scene);
struct MusicIntensity {
  float value=0,hold=0;
  void Update(bool threat,float seconds);
  void Reset() {value=hold=0;}
};
float CueLevel(Cue cue);
unsigned CuePriority(Cue cue);
int SelectVoice(const std::array<unsigned,12>& priorities,unsigned incoming);
float CuePitch(Cue cue,unsigned sequence);
float EmitterPitch(Cue cue,unsigned sequence,rpg::Vec2 source);
float MixGain(float previous,float peakLoad,float seconds);
float MusicGain(float previous,float target,float seconds);
struct Placement { float gain=1,left=.70710678f,right=.70710678f; };
Placement Place(rpg::Vec2 offset,float cameraYaw);
Placement Place3D(AcousticPoint offset,float cameraYaw);
// Presentation-only cues from the character stage. Never writes world events.
struct Audition {
  std::array<Cue,4> cues{};
  unsigned count=0,revision=0,sequence=0;
  bool preparing=false;
  void ClearFrame() { count=0; }
  void Reset() { ++revision;count=0;preparing=false; }
  void Add(Cue cue) { if(count<cues.size()) {cues[count++]=cue;++sequence;} }
};
struct EmitterIdentity {
  rpg::EnemyKind kind=rpg::EnemyKind::Raider;
  int rank=0;
  rpg::Vec2 home{};
  bool valid=false;
};
// Pure event collection, independent of the audio device and playback.
struct Events {
  std::array<Cue,24> cues{}; unsigned count=0;
  std::array<rpg::Vec2,24> origins{};
  std::array<bool,24> spatial{};
  std::array<bool,24> environmental{};
  std::array<float,24> heights{};
  std::array<rpg::EntityId,24> attachedActors{}; // ~0u: fixed accepted contact
  std::array<std::uint64_t,24> preparationTokens{};
  std::array<EmitterIdentity,24> emitterIdentities{};
  std::uint64_t preparationSerial=0;
  float stepDistance=0;
  unsigned warriorSwings=0;
  unsigned auditionRevision=~0u,auditionSequence=~0u;
  unsigned dropped=0;
  void Reset() { *this={}; }
  void Update(const rpg::Simulation& state,const presentation::CreatureContacts* contacts=nullptr,const rpg::StepEvents* accepted=nullptr);
  void Update(const presentation::SceneSnapshot&,const rpg::WorldMap&,const presentation::CreatureContacts*,const rpg::StepEvents&,
              std::optional<rpg::Vec2> footfall);
  bool Preview(const Audition& audition);
};
// Bounded bridge from simulation/presentation steps to the device update.
// Entries retain accepted positions; subsequent target selection cannot move them.
class DeliveryQueue {
public:
  static constexpr unsigned capacity=96;
  static constexpr float maximumAge=.25f;
  struct Statistics {std::uint64_t accepted=0,delivered=0,expired=0,dropped=0,resets=0;unsigned peak=0;};
  void Advance(float seconds);
  void Append(const Events& events);
  Events Take();
  void Reset(){count_=0;++stats_.resets;}
  unsigned Pending()const{return count_;}
  const Statistics& Stats()const{return stats_;}
private:
  struct Entry {Cue cue{};rpg::Vec2 origin{};float height=0,age=0;bool spatial=false,environmental=false;rpg::EntityId actor=0;std::uint64_t preparationToken=0;EmitterIdentity identity;};
  std::array<Entry,capacity> pending_{};
  unsigned count_=0;
  Statistics stats_;
};

struct Emitter {
  rpg::EntityId id=0;
  rpg::EnemyKind kind=rpg::EnemyKind::Raider;
  int rank=0;
  rpg::Vec2 home{};
  AcousticPoint position{};
};
// Owned device input. Reuse its emitter capacity when publishing; copy the frame
// if it must outlive the next publication. No Simulation/actor/audition pointers.
struct Frame {
  std::uint64_t sequence=0,preparationToken=0;
  unsigned generation=0;
  rpg::Vec2 player{};
  float worldHeight=0,cameraYaw=0,seconds=0,musicVolume=0,effectsVolume=0;
  bool alive=false,preparing=false,threat=false,menu=false,hasAudition=false;
  Events events;
  Audition audition;
  std::vector<Emitter> emitters;
  void Capture(const presentation::SceneSnapshot&);
  const Emitter* Find(rpg::EntityId) const;
  bool Valid() const;
  std::size_t Bytes()const{return sizeof(*this)+emitters.capacity()*sizeof(Emitter);}
};
// Once an attached actor disappears or changes spawn identity, its existing
// sound tail stays at its last accepted point. Reused IDs cannot recapture it.
struct Attachment {
  rpg::EntityId id=~0u;
  Emitter identity;
  bool bound=false,orphaned=false;
  void Bind(rpg::EntityId actor,const Frame&,const EmitterIdentity& accepted={});
  bool Resolve(const Frame&,AcousticPoint& point);
};
}
class Audio {
public:
  ~Audio();
  bool Initialize(bool muteOutput=false);
  bool RoomAvailable() const {return room_.Voice()!=nullptr;}
  unsigned SpatialUpdateErrors() const {return spatialUpdateErrors_;}
  unsigned ActiveSpatialVoices() const {return activeSpatialVoices_;}
  // Consumes the XAudio2 counters for one reporting interval. Only explicit
  // profiling sessions and muted native tests should read them.
  XAUDIO2_PERFORMANCE_DATA TakePerformanceData() const;
  struct Statistics {
    std::uint64_t frames=0,rejected=0,submitted=0;
    std::uint64_t loopStarts=0,loopStops=0,loopCommits=0,effectFlushes=0,mutedFrames=0;
  };
  const Statistics& Stats()const{return stats_;}
  struct VoiceView {rpg::EntityId actor=~0u;sound::AcousticPoint position{};bool orphaned=false,preparation=false;float preparationGain=0;std::uint64_t token=0;};
  std::array<VoiceView,12> Voices()const;
  void Suspend(bool value);
  void Update(const rpg::Simulation& state,unsigned generation,float musicVolume,float effectsVolume,float seconds=1.f/60,float cameraYaw=0,const presentation::CreatureContacts* contacts=nullptr,bool menu=false,const sound::Audition* audition=nullptr,const sound::Events* accepted=nullptr);
  void Update(const sound::Frame& frame);
private:
  friend struct AudioDeviceTestAccess;
  bool initializationAttempted_=false;
  IXAudio2* engine_=nullptr;
  IXAudio2MasteringVoice* master_=nullptr;
  sound::RoomReverb room_;
  std::unique_ptr<sound::AcousticWorld> acousticWorld_;
  std::array<sound::AcousticResponse,12> acousticResponses_{};
  std::array<float,12> obstructionTargets_{},heights_{};
  std::array<bool,12> environmental_{};
  std::array<rpg::EntityId,12> attachedActors_{};
  std::array<sound::Attachment,12> attachments_{};
  std::array<std::uint64_t,12> preparationTokens_{};
  std::uint64_t lastFrame_=0;
  Statistics stats_;
  sound::Frame legacyFrame_;
  sound::Events legacyEvents_;
  unsigned legacyGeneration_=~0u;
  float acousticClock_=0,enclosureTarget_=0;
  bool roomDirty_=false;
  unsigned spatialUpdateErrors_=0;
  unsigned activeSpatialVoices_=0;
  IXAudio2SourceVoice* music_=nullptr;
  IXAudio2SourceVoice* menuMusic_=nullptr;
  IXAudio2SourceVoice* combatMusic_=nullptr;
  std::array<IXAudio2SourceVoice*,3> ambience_{};
  // World, menu, combat, followed by the three ambient beds.
  struct Loop {float gain=0;bool playing=false;};
  std::array<Loop,6> loops_{};
  void UpdateLoops(float effectsVolume,bool menu);
  std::array<std::vector<std::int16_t>,3> ambienceSamples_;
  sound::AmbientMix ambientMix_;
  std::array<IXAudio2SourceVoice*,12> voices_{};
  struct NativeMix {
    float filter=-1,volume=-1;
    std::array<float,2> dry{-1,-1},wet{-1,-1};
  };
  std::array<NativeMix,12> nativeMix_{};
  std::array<float,12> voiceLevels_{},voicePeaks_{};
  std::array<float,12> preparationGain_{};
  std::array<unsigned,12> voicePriorities_{};
  std::array<bool,12> preparation_{};
  std::array<rpg::Vec2,12> origins_{};
  std::array<bool,12> spatial_{};
  std::array<const sound::EffectEnvelope*,12> voiceEnvelopes_{};
  unsigned outputChannels_=0;
  std::array<float,size_t(sound::Cue::Count)> peaks_{};
  std::array<unsigned,size_t(sound::Cue::Count)> variations_{};
  std::array<std::vector<std::int16_t>,size_t(sound::Cue::Count)> samples_;
  std::array<std::array<std::vector<std::int16_t>,2>,size_t(sound::Cue::Count)> effectVariants_;
  std::array<std::array<sound::EffectEnvelope,3>,size_t(sound::Cue::Count)> envelopes_;
  bool recordedMusic_=false;
  std::vector<std::int16_t> score_;
  std::vector<std::int16_t> menuScore_;
  float menuBlend_=0;
  bool wasMenu_=false;
  std::vector<std::int16_t> combatScore_;
  sound::MusicIntensity intensity_;
  sound::Events events_;
  unsigned generation_=~0u;
  bool suspended_=false,muted_=false,effectsDirty_=false;
  float roomGain_=1;
  bool ownsCom_=false;
  float effectGain_=.85f;
  float musicGain_=0;
  void ClearEffects();
};
