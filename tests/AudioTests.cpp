#include "engine/Audio.h"
#include "engine/RecordedAudio.h"
#include "game/CommandExecution.h"
#include "tests/DashFixture.h"
#include "tests/HuntFixture.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>

void Require(bool condition,const char* message) { if(!condition) { std::cerr<<message<<'\n'; std::exit(1); } }
void RunAcousticsTests();
bool Has(const sound::Events& events,sound::Cue cue) {
  return std::find(events.cues.begin(),events.cues.begin()+events.count,cue)!=events.cues.begin()+events.count;
}
void WriteWave(const char* path,const std::vector<std::int16_t>& samples,unsigned channels=1,unsigned rate=sound::sampleRate) {
  std::ofstream out(path,std::ios::binary);
  const auto word=[&](unsigned value,int bytes) { for(int i=0;i<bytes;++i) out.put(char((value>>(8*i))&255)); };
  out.write("RIFF",4); word(36+unsigned(samples.size()*2),4); out.write("WAVEfmt ",8);
  word(16,4); word(1,2); word(channels,2); word(rate,4); word(rate*2*channels,4); word(2*channels,2); word(16,2);
  out.write("data",4); word(unsigned(samples.size()*2),4);
  out.write(reinterpret_cast<const char*>(samples.data()),std::streamsize(samples.size()*2));
  Require(bool(out),"Audio preview write failed");
}
void FocusedCombatAudio(){
 using C=rpg::ClassId;using Q=sound::Cue;
 struct Case{C id;int ability;Q prepare,release,contact;const char* file;};
 const Case cases[]={{C::Warrior,1,Q::Count,Q::Heavy,Q::HeavyHit,"warrior-heavy.wav"},
  {C::Scout,1,Q::BowDraw,Q::BowHeavy,Q::ArrowImpact,"scout-aimed.wav"},
  {C::Mage,1,Q::FireGather,Q::FireHeavy,Q::FireImpact,"mage-fire.wav"},
  {C::Mage,12,Q::FrostGather,Q::FrostRelease,Q::FrostImpact,"mage-frost.wav"},
  {C::Mage,13,Q::ArcaneGather,Q::ArcaneSurge,Q::ArcaneImpact,"mage-arcane.wav"},
  {C::Scout,12,Q::BowDraw,Q::BowTwin,Q::ArrowImpact,"scout-twin.wav"},
  {C::Scout,8,Q::BowDraw,Q::BowVolley,Q::ArrowImpact,"scout-fan.wav"},
  {C::Scout,9,Q::BowDraw,Q::BowDeadeye,Q::ArrowPierce,"scout-piercing.wav"},
  {C::Mage,9,Q::FireGather,Q::MeteorFall,Q::MeteorImpact,"mage-meteor.wav"},
  {C::Mage,11,Q::FireGather,Q::FireHeavy,Q::FirestormImpact,"mage-firestorm.wav"},
  {C::Mage,8,Q::FrostGather,Q::FrostShatter,Q::FrostImpact,"mage-bloom.wav"},
  {C::Priest,1,Q::HolyGather,Q::HolyJudgment,Q::HolyImpact,"priest-rebuke.wav"},
  {C::Priest,6,Q::HolyGather,Q::HolyJudgment,Q::HolySanctuary,"priest-sanctuary.wav"},
  {C::Warrior,14,Q::Count,Q::WarriorFinisher,Q::HeavyHit,"warrior-crosscut.wav"}};
 for(const auto& test:cases)for(int hz:{30,60,144}){
  rpg::Simulation s;Require(s.Load("MEDITERRANEAN 3\n12 -3.8 50 0 3 90\n5 1 1 0\n4\n0 0 0 0\n"
   "100 -4 7 0 0 1 3 0 0\n101 4 9 0 0 1 3 0 0\n102 0 12 0 0 1 3 0 0\n"),"Focused audio fixture");
  auto save=s.Save();const auto at=save.find("PROFILE ");save.replace(at,save.find('\n',at)-at,"PROFILE "+std::to_string(int(test.id))+" \"Tester\" 7 1 3");Require(s.Load(save),"Focused audio class");
  if(test.ability==6 || test.ability==11){
   for(int attempt=0;attempt<8 && !s.EmpoweredReady();++attempt){rpg::Command prime;prime.selectActor=210;prime.ability=0;s.Update(.001f,prime);for(int n=0;n<240;++n)s.Update(.01f,{});}
   Require(s.EmpoweredReady(),"Focused audio reserve fixture");
  }
  struct Event{Q cue;float time;};std::vector<Event> heard;sound::Events events;
  rpg::Command input;input.selectActor=210;input.ability=test.ability;
  s.Update(.001f,input);events.Update(s);Require(s.Attacking() && s.AttackAbility()==test.ability,"Focused sound attack rejected");
  for(unsigned n=0;n<events.count;++n)heard.push_back({events.cues[n],0});
  float time=0,released=-1;int prepares=Has(events,test.prepare),releases=0,contacts=0,efforts=0;
  while(s.Attacking()){
   time+=1.f/hz;s.Update(1.f/hz,{});events.Update(s);
   prepares+=Has(events,test.prepare);releases+=Has(events,test.release);contacts+=Has(events,test.contact);efforts+=Has(events,Q::WarriorEffort);
   if(Has(events,test.release)){released=time;Require(!sound::Preparing(s),"Release retained preparation state");}
   for(unsigned n=0;n<events.count;++n){heard.push_back({events.cues[n],time});if(events.cues[n]==test.contact)Require(events.spatial[n],"Focused hit lost target position");}
  }
  if(prepares!=(test.id==C::Warrior?0:1) || releases!=1 || contacts!=1)std::cerr<<"Audio "<<int(test.id)<<'/'<<test.ability<<" hz "<<hz<<" phases "<<prepares<<'/'<<releases<<'/'<<contacts<<'\n';
  Require(prepares==(test.id==C::Warrior?0:1) && releases==1 && contacts==1,"Class attack must emit each phase exactly once");
  Require(efforts==(test.id==C::Warrior && test.release!=Q::WarriorFinisher?1:0),"Warrior effort duplicated a finisher or leaked into another class");
  if(hz==60){
   std::vector<float> mix(sound::sampleRate*5);float peak=0;
   for(const auto& event:heard){const auto pcm=sound::Generate(event.cue);const auto start=std::size_t(event.time*sound::sampleRate);
    for(std::size_t n=0;n<pcm.size() && n+start<mix.size();++n){const float now=float(n+start)/sound::sampleRate;
     const float fade=sound::IsPreparation(event.cue) && released>=0 && now>released?std::exp(-(now-released)/.035f):1;
     mix[n+start]+=pcm[n]*sound::CueLevel(event.cue)*fade;}}
   for(float x:mix)peak=std::max(peak,std::abs(x));const float gain=std::min(.85f,22000/std::max(peak,1.f));
   std::vector<std::int16_t> pcm(mix.size());for(std::size_t n=0;n<mix.size();++n)pcm[n]=std::int16_t(mix[n]*gain);
   WriteWave(test.file,pcm);
  }
 }
}
int main() {
  RunAcousticsTests();
  {
    rpg::Simulation s;
    rpg::StepEvents hits;hits.count=2;
    sound::Events sounds;
    using C=sound::Cue;
    for(auto cue:{C::Quench,C::ArcaneSurge,C::HammerBrace}) {
      for(int i=0;i<2;++i) {
        auto& hit=hits.values[i];
        hit.kind=rpg::CombatVisualKind::Hit;hit.position=s.Player();hit.ability=0;
        hit.primary=i==0;
        hit.discharge=cue==C::Quench?rpg::Rune::Ember:cue==C::ArcaneSurge?rpg::Rune::Storm:rpg::Rune::Bastion;
      }
      sounds.Update(s,nullptr,&hits);
      Require(std::count(sounds.cues.begin(),sounds.cues.begin()+sounds.count,cue)==1,"One rune cue per primary impact");
      Require(sound::CuePriority(cue)<sound::CuePriority(C::BossPrepare),"Rune mask on boss warning");
      sounds.Update(s);Require(!Has(sounds,cue),"Rune audio played again without a hit");
    }
  }
  {
    using Q=sound::Cue;
    rpg::Simulation s;
    Require(s.Load(huntreview::Start(rpg::ClassId::Warrior)),"Pursuit sound fixture");
    sound::Events sounds;
    int leaps=0,sweeps=0,wraps=0;
    for(int n=0;n<15*60;++n) {
      s.Update(1.f/60,huntreview::Input(s,n,60));
      sounds.Update(s);
      for(unsigned j=0;j<sounds.count;++j) {
        const auto cue=sounds.cues[j];
        if(cue==Q::Pounce || cue==Q::TuskSweep)Require(sounds.spatial[j],"Missing animal contact source");
        leaps+=cue==Q::Pounce;sweeps+=cue==Q::TuskSweep;wraps+=cue==Q::Bandage;
      }
    }
    Require(leaps==1 && sweeps==1 && wraps==3,"Missing or repeated beast contact / field aid rustle");
  }
  {
    sound::Audition audition;sound::Events events;
    audition.Reset();audition.preparing=true;audition.Add(sound::Cue::FireGather);
    Require(events.Preview(audition) && events.count==1 && events.cues[0]==sound::Cue::FireGather,"New stage generation must reset old voices and accept preparation");
    Require(!events.environmental[0]&&!events.spatial[0],"Character-stage previews must stay independent of world acoustics");
    Require(!events.Preview(audition) && events.count==0,"Stage frame replay duplicated a cue");
    audition.ClearFrame();audition.preparing=false;audition.Add(sound::Cue::FireHeavy);
    Require(!events.Preview(audition) && events.count==1 && events.cues[0]==sound::Cue::FireHeavy,"Stage release missing");
    audition.Reset();Require(events.Preview(audition) && events.count==0,"Stage cancellation retained an effect");
    for(int n=0;n<99;++n)audition.Add(sound::Cue::UiClick);
    events.Preview(audition);Require(events.count==4,"Stage queue is not bounded");
    audition.ClearFrame();events.Preview(audition);Require(events.count==0,"Cleared audition replayed stale clicks");
    // Muted playback still consumes the event stream; unmuting cannot replay it.
    audition.Add(sound::Cue::HolyJudgment);events.Preview(audition);events.Preview(audition);
    Require(events.count==0,"Consumed muted audition replayed on later sampling");
  }
  {
    const auto energy=[](const std::vector<std::int16_t>& pcm,float begin,float end) {
      double sum=0;const auto first=std::size_t(begin*sound::sampleRate),last=std::min(pcm.size(),std::size_t(end*sound::sampleRate));
      for(auto n=first;n<last;++n)sum+=double(pcm[n])*pcm[n];
      return sum/std::max(std::size_t(1),last-first);
    };
    const auto draw=sound::Generate(sound::Cue::BowDraw),arrow=sound::Generate(sound::Cue::ArrowImpact);
    Require(energy(draw,.15f,.45f)>energy(draw,0,.04f)*4 && energy(draw,.61f,.64f)<energy(draw,.15f,.45f)*.01,
      "Bow tension needs a growing body and a clean release edge");
    Require(energy(arrow,0,.08f)>energy(arrow,.2f,.5f)*12,"Arrow contact lost its short physical onset");
    for(const auto pair:{std::pair{sound::Cue::FrostGather,sound::Cue::FrostImpact},std::pair{sound::Cue::ArcaneGather,sound::Cue::ArcaneImpact}}) {
      const auto gather=sound::Generate(pair.first),impact=sound::Generate(pair.second);
      Require(energy(impact,0,.04f)>energy(gather,0,.04f)*4,"Magic impact and preparation have the same onset");
      Require(energy(impact,.10f,.30f)>100,"Elemental contact lost its audible body");
    }
  }
  {
    size_t envelopeBytes=0;
    for(unsigned cue=0;cue<unsigned(sound::Cue::Count);++cue)for(unsigned v=0;v<sound::EffectVariants(sound::Cue(cue));++v){
      const auto pcm=sound::Generate(sound::Cue(cue),v);sound::EffectEnvelope envelope;envelope.Build(pcm);
      envelopeBytes+=envelope.remaining.size()*sizeof(float);
      float future=0;
      for(size_t n=pcm.size();n>0;--n){future=std::max(future,std::abs(int(pcm[n-1]))/32767.f);
        Require(envelope.Peak(n-1)+.000001f>=future,"Tail bound lost a later transient");}
      float prior=envelope.Peak(0);
      for(size_t n=0;n<pcm.size()+1024;n+=113){const auto peak=envelope.Peak(n);
        Require(peak<=prior+.000001f,"Tail peak increased after a stall");prior=peak;}
      Require(envelope.Peak(pcm.size()+1024)==0,"Finished effect retained peak pressure");
    }
    Require(envelopeBytes<64*1024,"Tail metadata exceeded 64 KiB");
    std::cout<<"Suffix envelope bytes: "<<envelopeBytes<<'\n';
    // A loud onset followed by a quiet tail must no longer suppress the next
    // contact as though that onset were still playing. Keep the peak ceiling.
    std::vector<std::int16_t> tail(sound::sampleRate,600);tail[10]=26000;
    sound::EffectEnvelope e;e.Build(tail);
    const float oldLoad=e.Peak(0)*6+.7f,newLoad=e.Peak(sound::sampleRate/2)*6+.7f;
    const float before=sound::MixGain(.85f,oldLoad,1.f/60),after=sound::MixGain(.85f,newLoad,1.f/60);
    Require(after>before*3 && after*newLoad<=.701f,"Quiet tails still bury the next impact");
    std::array<unsigned,12> tails;tails.fill(sound::TailPriority(4,e.Peak(sound::sampleRate/2)));
    Require(sound::SelectVoice(tails,3)>=0 && sound::SelectVoice(tails,1)<0,"Quiet tail blocks attacks or yields to footsteps");
    Require(sound::TailPriority(5,.5f)==5 && sound::TailPriority(5,NAN)==5,"Loud or invalid warning lost priority");
  }
  {
    using Q=sound::Cue;std::array<unsigned,12> pool{};
    Require(sound::SelectVoice(pool,sound::CuePriority(Q::Bow))==0,"Idle voice selection");
    pool.fill(sound::CuePriority(Q::HeavyHit));pool[4]=sound::CuePriority(Q::StepGrass);pool[9]=sound::CuePriority(Q::FireGather);
    Require(sound::SelectVoice(pool,sound::CuePriority(Q::HolyJudgment))==4,"Spell release lost behind footsteps");
    pool[4]=sound::CuePriority(Q::HolyJudgment);
    Require(sound::SelectVoice(pool,sound::CuePriority(Q::ArrowImpact))==9,"Impact lost behind cast preparation");
    pool.fill(sound::CuePriority(Q::HeavyHit));
    Require(sound::SelectVoice(pool,sound::CuePriority(Q::StepGrass))==-1,"Footstep interrupted a hit");
    Require(sound::SelectVoice(pool,sound::CuePriority(Q::HeavyHit))==-1,"Equal-priority sound restarted a hit");
    Require(sound::SelectVoice(pool,sound::CuePriority(Q::BossPrepare))>=0,"Boss warning lost in dense combat");
  }
  FocusedCombatAudio();
  for(auto id:{rpg::ClassId::Warrior,rpg::ClassId::Mage,rpg::ClassId::Scout}){
    rpg::Simulation guard;Require(guard.CreateCharacter(id,"Guard"),"Guard audio character");
    rpg::Command protect;protect.ability=3;guard.Update(.001f,protect);
    auto& enemy=const_cast<rpg::Enemy&>(guard.Enemies()[0]);enemy.health=enemy.MaxHealth();enemy.state=rpg::EnemyState::Pursuing;
    enemy.position=enemy.home={guard.Player().x,guard.Player().z+1.6f};enemy.facing=3.14159265f;enemy.windup=.01f;enemy.attackCooldown=0;
    guard.Update(.02f,{});sound::Events blocked;blocked.Update(guard);
    const auto expected=id==rpg::ClassId::Warrior?sound::Cue::ShieldBlock:id==rpg::ClassId::Mage?sound::Cue::FrostImpact:sound::Cue::ScoutEvasion;
    Require(Has(blocked,expected),"Absorption lost its class-specific contact sound");
    for(unsigned n=0;n<blocked.count;++n)if(blocked.cues[n]==expected)Require(blocked.spatial[n],"Guard contact lost its world origin");
    guard.Update(.01f,{});blocked.Update(guard);Require(!Has(blocked,expected),"Guard contact replayed without another hit");
  }
  for(int hz:{30,60,144,1000}) for(bool boss:{false,true}) {
    rpg::Simulation fight;
    auto& enemies=const_cast<std::vector<rpg::Enemy>&>(fight.Enemies());
    for(auto& enemy:enemies) {enemy.health=0;enemy.state=rpg::EnemyState::Dead;}
    auto& enemy=enemies[0];enemy.kind=boss?rpg::EnemyKind::Captain:rpg::EnemyKind::Raider;
    enemy.rank=boss?1:0;enemy.health=enemy.MaxHealth();enemy.state=rpg::EnemyState::Pursuing;
    enemy.position=enemy.home={fight.Player().x,fight.Player().z+1.8f};enemy.facing=3.14159265f;
    sound::Events cues;const auto expected=boss?sound::Cue::BossPrepare:sound::Cue::EnemyPrepare;
    int preparations=0;
    for(int frame=0;frame<hz/5;++frame) {
      fight.Update(1.f/hz,{});cues.Update(fight);
      for(unsigned i=0;i<cues.count;++i) if(cues.cues[i]==expected) {
        ++preparations;
        Require(cues.spatial[i] && std::hypot(cues.origins[i].x-enemy.position.x,cues.origins[i].z-enemy.position.z)<.01f,
          "Enemy preparation must originate at the committed caster");
        Require(cues.environmental[i]&&cues.attachedActors[i]==enemy.id&&std::isfinite(cues.heights[i]),
          "Enemy warning must retain its stable emitter and environmental routing");
      }
    }
    Require(preparations==1 && enemy.windup>0,"Preparation must sound once at commitment, not every windup frame");
    // Use a campaign-valid pending cast for persistence: the synthetic boss
    // above deliberately overrides rank/health without earning its campaign.
    rpg::Simulation pending;
    Require(pending.Load("MEDITERRANEAN 3\n-4 5.2 100 0 1 0\n2 0 0 0\n0\n0 0 0 0\n"
      "100 -4 7 80 0 0 1 0.5 3.14159\n101 4 9 80 0 0 0 0 0\n102 0 12 120 0 0 0 0 0\n"),"Pending cast fixture");
    const auto save=pending.Save();Require(fight.Load(save),"Preparation save must reload");
    cues.Reset();cues.Update(fight);Require(!Has(cues,expected),"Loading a pending cast must not replay its preparation");
    fight.Update(0,{});cues.Update(fight);Require(!Has(cues,expected),"Invalid updates must not create preparation cues");
  }
  Require(sound::Generate(sound::Cue::EnemyPrepare)!=sound::Generate(sound::Cue::BossPrepare),
    "Boss and ordinary preparation must have distinct sound signatures");
  float volumeReference=-1;
  for(int hz:{30,60,144,1000}) {
    float level=0;
    for(int i=0;i<hz;++i) level=sound::MusicGain(level,.7f,1.f/hz);
    Require(level>.699f && level<=.7f,"Music gain must settle without overshooting");
    for(int i=0;i<hz/2;++i) level=sound::MusicGain(level,0,1.f/hz);
    Require(level<.002f,"Music mute must settle promptly");
    if(volumeReference>=0) Require(std::abs(level-volumeReference)<.00001f,"Music slider smoothing depends on frame rate");
    volumeReference=level;
  }
  Require(sound::MusicGain(.5f,1,0)==.5f && std::isfinite(sound::MusicGain(NAN,NAN,NAN)),"Invalid audio timing must not poison music gain");
  {
    rpg::WorldMap map;
    // The timber settlement now has a dirt approach at the old grass fixture.
    const rpg::Vec2 positions[]={{0,-10},{25,-20},rpg::WorldMap::trainingPost,{-11.5f,-1}};
    const sound::Cue steps[]={sound::Cue::Step,sound::Cue::StepGrass,sound::Cue::StepDirt,sound::Cue::StepWood};
    const sound::Cue lands[]={sound::Cue::Land,sound::Cue::LandGrass,sound::Cue::LandDirt,sound::Cue::LandWood};
    std::vector<std::int16_t> surfacePreview;
    for(int surface=0;surface<4;++surface) {
      const auto p=positions[surface];
      Require(map.CanStand(p,.45f),"Surface fixture must be walkable");
      Require(sound::GroundCue(map,p)==steps[surface] && sound::GroundCue(map,p,true)==lands[surface],"Surface sound disagrees with terrain/dock");
      for(auto cue:{steps[surface],lands[surface]}) {
        const auto pcm=sound::Generate(cue);
        surfacePreview.insert(surfacePreview.end(),pcm.begin(),pcm.end());
        surfacePreview.insert(surfacePreview.end(),sound::sampleRate/3,0);
        Require(sound::CueLevel(cue)<sound::CueLevel(sound::Cue::HeavyHit),"Ground contacts must not mask combat");
      }
      for(int other=0;other<surface;++other)
        Require(sound::Generate(steps[surface])!=sound::Generate(steps[other]) && sound::Generate(lands[surface])!=sound::Generate(lands[other]),"Ground materials sound identical");
      for(int rate:{30,60,144}) {
        rpg::Simulation walker;auto snapshot=walker.Save();auto begin=snapshot.find('\n')+1;
        if(snapshot.compare(begin,8,"PROFILE ")==0) begin=snapshot.find('\n',begin)+1;
        const auto end=snapshot.find('\n',begin);std::ostringstream line;line<<p.x<<' '<<p.z<<" 100 0 0 0";
        snapshot.replace(begin,end-begin,line.str());Require(walker.Load(snapshot),"Surface fixture load failed");
        sound::Events contacts;int footsteps=0,landings=0;
        for(int frame=0;frame<rate;++frame) {
          rpg::Command move;move.movement={0,1};walker.Update(1.f/rate,move);contacts.Update(walker);
          for(unsigned i=0;i<contacts.count;++i) if(sound::IsStep(contacts.cues[i])) {
            ++footsteps;Require(contacts.cues[i]==sound::GroundCue(map,walker.Player()),"Footstep used stale surface");
          }
        }
        Require(footsteps==2,"Material selection changed distance-based cadence");
        for(int frame=0;frame<rate*2;++frame) {
          rpg::Command jump;jump.jump=frame==0;walker.Update(1.f/rate,jump);contacts.Update(walker);
          for(unsigned i=0;i<contacts.count;++i) {
            Require(!sound::IsStep(contacts.cues[i]),"Jump or idle produced false steps");
            if(sound::IsLanding(contacts.cues[i])) {
              ++landings;Require(contacts.cues[i]==sound::GroundCue(map,walker.Player(),true),"Landing used stale surface");
            }
          }
        }
        Require(landings==1,"Material jump must have one landing");
      }
    }
    WriteWave("ground-contacts-preview.wav",surfacePreview);
  }
  const auto village=sound::AmbientWeights({0,-10}),meadow=sound::AmbientWeights({0,-24}),astral=sound::AmbientWeights(rpg::WorldMap::astralAnchor);
  Require(village[1]>.99f && meadow[0]>.99f && astral[2]>.99f,"Regional ambience is assigned to the wrong place");
  for(int x=-29;x<=29;++x) for(int z=-31;z<=31;++z) {
    const auto weights=sound::AmbientWeights({float(x),float(z)});
    Require(weights[0]>=0 && weights[1]>=0 && weights[2]>=0 && std::abs(weights[0]+weights[1]+weights[2]-1)<.00001f,"Ambient regions must share a bounded mix");
  }
  float ambientReference=-1;
  for(int hz:{30,60,144,1000}) {
    sound::AmbientMix mix;
    for(int n=0;n<hz*3;++n) mix.Update({0,-10},0,1.f/hz);
    for(int n=0;n<hz*3;++n) mix.Update({0,-24},1,1.f/hz);
    Require(mix.levels[0]>0 && mix.levels[1]>0 && mix.levels[0]+mix.levels[1]<.6f,"Ambient region change must crossfade and duck during combat");
    if(ambientReference>=0) Require(std::abs(mix.levels[0]-ambientReference)<.0001f,"Ambient transition depends on frame rate");
    ambientReference=mix.levels[0];mix.Reset();Require(mix.levels==std::array<float,3>{},"Ambient gain survived reset");
  }
  float intensityReference=-1;
  for(int hz:{30,60,144,1000}) {
    sound::MusicIntensity intensity;
    for(int n=0;n<hz*2;++n) intensity.Update(true,1.f/hz);
    Require(intensity.value>.8f && intensity.value<.9f,"Combat music must fade in gradually");
    for(int n=0;n<hz*2;++n) intensity.Update(false,1.f/hz);
    Require(intensity.value>.9f,"Brief combat gaps must not pump the music");
    for(int n=0;n<hz*5;++n) intensity.Update(false,1.f/hz);
    if(intensityReference>=0) Require(std::abs(intensity.value-intensityReference)<.0001f,"Music fade depends on frame rate");
    intensityReference=intensity.value;
    intensity.Update(true,NAN);Require(std::isfinite(intensity.value),"Invalid time poisoned music gain");
    intensity.Reset();Require(intensity.value==0 && intensity.hold==0,"Music state survived reset");
  }
  Require(!sound::CombatThreat(rpg::Simulation{}),"Idle exploration must not start combat music");
  const auto center=sound::Place({0,0},0),left=sound::Place({-5,0},0),right=sound::Place({5,0},0);
  Require(center.gain==1 && std::abs(center.left-center.right)<.00001f,"Local sounds must remain centered");
  Require(left.left>.999f && left.right<.001f && right.right>.999f && right.left<.001f,"Stereo placement reversed left/right");
  const auto turned=sound::Place({5,0},3.14159265f);
  Require(turned.left>.999f,"Camera orbit must rotate the sound field");
  float previous=1;
  for(float distance=0;distance<=20;distance+=.125f) {
    const auto p=sound::Place({distance,0},.7f);
    Require(p.gain<=previous && p.gain>=0,"Distance attenuation must be monotone and bounded");previous=p.gain;
    Require(std::abs(p.left*p.left+p.right*p.right-1)<.00001f,"Panning must preserve constant power");
  }
  Require(sound::Place({18,0},0).gain==0 && sound::Place({0,0},NAN).gain==0,"Spatial range/invalid input must be silent");
  Require(sound::CueLevel(sound::Cue::Step)<sound::CueLevel(sound::Cue::HeavyHit),"Footsteps must sit behind combat impacts");
  for(unsigned cue=0;cue<unsigned(sound::Cue::Count);++cue) {
    for(unsigned n=0;n<21;++n) {
      const float pitch=sound::CuePitch(sound::Cue(cue),n);
      Require(pitch>.9f && pitch<1.1f,"Playback variation must remain subtle");
      Require(pitch==sound::CuePitch(sound::Cue(cue),n+7),"Variation must repeat deterministically without gameplay RNG");
    }
  }
  Require(sound::CuePitch(sound::Cue::Step,0)!=sound::CuePitch(sound::Cue::Step,1),"Consecutive footsteps must differ");
  Require(sound::MixGain(.85f,.5f,.016f)>.8f,"Sparse effects must not pay the twelve-voice attenuation penalty");
  for(int count=1;count<=12;++count) {
    const float load=count*.9f,gain=sound::MixGain(.85f,load,.016f);
    Require(load*gain<=.70001f,"Simultaneous voices must preserve bus headroom before playback");
  }
  float recovery=0;
  for(int hz : {30,60,144}) {
    float gain=.1f;
    for(int n=0;n<hz;++n) gain=sound::MixGain(gain,.2f,1.f/hz);
    if(recovery) Require(std::abs(recovery-gain)<.00001f,"Gain recovery must be frame-rate independent");
    recovery=gain;
  }
  size_t bytes=0; std::vector<std::int16_t> preview;
  for(int region=0;region<3;++region) {
    const auto pcm=sound::GenerateAmbience(sound::Ambience(region));bytes+=pcm.size()*2;
    Require(pcm.size()==sound::ambienceRate*6 && pcm.front()==0 && pcm.back()==0 &&
      pcm==sound::GenerateAmbience(sound::Ambience(region)),"Ambient loop length, endpoints or determinism failed");
    int peak=0;double energy=0;for(auto sample:pcm) {peak=std::max(peak,std::abs(int(sample)));energy+=double(sample)*sample;}
    Require(peak>100 && peak<6000 && energy/pcm.size()>100,"Ambience must be audible with room for combat");
    const auto path="ambience-"+std::to_string(region)+".wav";WriteWave(path.c_str(),pcm,1,sound::ambienceRate);
  }
  for(unsigned i=0;i<unsigned(sound::Cue::Count);++i) {
    const auto samples=sound::Generate(sound::Cue(i)); bytes+=samples.size()*2;
    Require(samples==sound::Generate(sound::Cue(i)),"Procedural effects must be deterministic");
    Require(samples.front()==0 && samples.back()==0,"Effects must fade at buffer boundaries");
    double energy=0; int peak=0;
    for(auto s:samples) { peak=std::max(peak,std::abs(int(s))); energy+=double(s)*s; }
    Require(peak>100 && peak<30000 && energy/samples.size()>100,"Effects must be audible PCM without clipping");
    // Start/end windows must be quiet even for noisy transients and long spell tails.
    for(size_t edge=0;edge<8;++edge)
      Require(std::abs(int(samples[edge]))<2500 && std::abs(int(samples[samples.size()-1-edge]))<2500,
        "Effect edges must not introduce a full-scale click");
    preview.insert(preview.end(),samples.begin(),samples.end()); preview.insert(preview.end(),sound::sampleRate/4,0);
  }
  Require(sound::Generate(sound::Cue::Bow)!=sound::Generate(sound::Cue::Pistol) &&
    sound::Generate(sound::Cue::Bow)!=sound::Generate(sound::Cue::Cast),"Physical weapons must have distinct release sounds");
  Require(sound::Generate(sound::Cue::MusterHorn).size()>sound::sampleRate &&
          sound::CuePriority(sound::Cue::RamBrace)>sound::CuePriority(sound::Cue::Ballista) &&
          sound::Generate(sound::Cue::Ballista)!=sound::Generate(sound::Cue::GateImpact),"Siege warning and release");
  {
    Require(sound::CueLevel(sound::Cue::Axle)<sound::CueLevel(sound::Cue::Step) &&
            sound::CueLevel(sound::Cue::HammerBrace)>sound::CueLevel(sound::Cue::Axle),"Cart bed should sit behind the hero");
    std::vector<std::int16_t> workshop;
    for(auto cue:{sound::Cue::FillPail,sound::Cue::Quench,sound::Cue::Axle,sound::Cue::HammerBrace,sound::Cue::FocusingGlass}) {
      auto pcm=sound::Generate(cue);
      Require(pcm.size()>sound::sampleRate/8 && pcm!=sound::Generate(sound::Cue::GateImpact),"Work contact");
      for(auto sample:pcm)workshop.push_back(std::int16_t(sample*sound::CueLevel(cue)));workshop.resize(workshop.size()+sound::sampleRate/3);
    }
    WriteWave("after-bell.wav",workshop);
  }
  {
    using C=sound::Cue;
    Require(sound::Generate(C::ForkAccord)!=sound::Generate(C::ForkClash) &&
            sound::Generate(C::EchoWarning).size()>sound::Generate(C::ForkClash).size() &&
            sound::Generate(C::BellFracture)!=sound::Generate(C::ShieldBlock),"Bellkeeper cues must be distinct");
    for(auto cue:{C::ForkAccord,C::ForkClash,C::EchoWarning})
      Require(sound::CuePriority(cue)>sound::CuePriority(C::HeavyHit),"Keep lock warnings audible during attacks");
  }
  for(int i=0;i<3;++i) {
    const auto p=rpg::SaltMill::bays[i];
    const auto rate=sound::EmitterPitch(sound::Cue::WatchBell,0,p);
    Require(rate==sound::EmitterPitch(sound::Cue::WatchBell,3,p),"A repeated bell drifted in pitch");
    if(i>0)Require(rate<sound::EmitterPitch(sound::Cue::WatchBell,1,rpg::SaltMill::bays[i-1]),"Larger bells must ring lower");
    Require(sound::EmitterPitch(sound::Cue::Hit,2,p)==sound::CuePitch(sound::Cue::Hit,2),"Bell tuning leaked into impacts");
  }
  const auto bell=sound::Generate(sound::Cue::WatchBell);
  const auto rope=sound::Generate(sound::Cue::RopeSnap);
  Require(bell.size()>2*sound::sampleRate && rope.size()<sound::sampleRate,"Gate sounds lost their distinct lengths");
  const auto bellEnergy=[&](float t){
    double sum=0;
    for(size_t i=0;i<sound::sampleRate/20;++i){
      const double sample=bell[size_t(t*sound::sampleRate)+i];
      sum+=sample*sample;
    }
    return sum;
  };
  Require(bellEnergy(.01f)>bellEnergy(.51f) && bellEnergy(.62f)>bellEnergy(.51f),"Bell needs two distinct clapper strikes");
  WriteWave("watch-bell.wav",bell);
  WriteWave("watch-rope.wav",rope);
  WriteWave("handbow-release.wav",sound::Generate(sound::Cue::Bow));
  WriteWave("pistol-release.wav",sound::Generate(sound::Cue::Pistol));
  for(int i=int(rpg::ClassId::Scout);i<=int(rpg::ClassId::Engineer);++i) {
    const auto cue=sound::ClassReleaseCue(rpg::ClassId(i));
    Require(cue!=sound::Cue::Cast,"A ranged class still uses the generic cast cue");
    for(int j=i+1;j<=int(rpg::ClassId::Engineer);++j)
      Require(sound::Generate(cue)!=sound::Generate(sound::ClassReleaseCue(rpg::ClassId(j))),"Ranged class sound identities collapsed");
  }
  const auto music=sound::GenerateMusic(); bytes+=music.size()*2;
  const auto menuMusic=sound::GenerateMenuMusic();bytes+=menuMusic.size()*2;
  Require(menuMusic!=music && menuMusic.size()==music.size(),"Menu and world need separate scores");
  WriteWave("character-menu-music.wav",menuMusic);
  const auto combatMusic=sound::GenerateCombatLayer();bytes+=combatMusic.size()*2;
  Require(combatMusic.size()==sound::sampleRate*6 && combatMusic.front()==0 && combatMusic.back()==0 &&
    combatMusic==sound::GenerateCombatLayer(),"Combat layer duration, edges or determinism failed");
  int combatPeak=0;for(auto sample:combatMusic) combatPeak=std::max(combatPeak,std::abs(int(sample)));
  Require(combatPeak>1000 && combatPeak<10000,"Combat percussion lacks headroom or is silent");
  WriteWave("combat-music-layer.wav",combatMusic);
  std::vector<std::int16_t> adaptive(sound::sampleRate*20);sound::MusicIntensity audition;
  for(size_t n=0;n<adaptive.size();++n) {
    const float t=float(n)/sound::sampleRate;audition.Update(t>=4 && t<10,1.f/sound::sampleRate);
    const float value=music[n]+combatMusic[n%combatMusic.size()]*audition.value;
    Require(std::abs(value)<30000,"Adaptive music sum clips");
    adaptive[n]=std::int16_t(value);
  }
  // Audition ends partway through the composition, so soften its file boundary.
  for(size_t n=0;n<sound::sampleRate;++n) adaptive[adaptive.size()-1-n]=std::int16_t(adaptive[adaptive.size()-1-n]*float(n)/sound::sampleRate);
  WriteWave("adaptive-score-preview.wav",adaptive);
  const auto mend=sound::Generate(sound::Cue::Mend);
  double tailEnergy=0;
  for(size_t i=sound::sampleRate/2;i<mend.size();++i) tailEnergy+=double(mend[i])*mend[i];
  Require(tailEnergy/(mend.size()-sound::sampleRate/2)>100,"Healing reflections must retain an audible tail");
  Require(mend!=sound::Generate(sound::Cue::Potion),"Potion and healing spell must have distinct sounds");
  Require(sound::Generate(sound::Cue::Strike)!=sound::Generate(sound::Cue::Enemy),"Enemy windup must differ from player swing");
  Require(music.size()==sound::sampleRate*sound::musicSeconds && music.front()==0 && music.back()==0,"Music loop must have bounded duration and seamless silent endpoints");
  Require(music==sound::GenerateMusic(),"The original score must render deterministically");
  for(unsigned bar=0;bar<8;++bar) {
    double phraseEnergy=0;
    for(size_t i=bar*6*sound::sampleRate;i<(bar+1)*6*sound::sampleRate;++i)
      phraseEnergy+=double(music[i])*music[i];
    Require(phraseEnergy/(6*sound::sampleRate)>10000,"A score phrase unexpectedly became silent");
  }
  for(const auto cue:{sound::Cue::Holy,sound::Cue::Soul,sound::Cue::Ward,sound::Cue::Song}) {
    const auto pcm=sound::Generate(cue);double resonance=0;
    for(size_t i=sound::sampleRate*7/10;i<pcm.size();++i) resonance+=double(pcm[i])*pcm[i];
    Require(resonance/(pcm.size()-sound::sampleRate*7/10)>10,"Mystical resonance was cut off early");
  }
  int peak=0; double energy=0;
  for(auto s:music) { peak=std::max(peak,std::abs(int(s))); energy+=double(s)*s; }
  Require(peak>1000 && peak<16000 && energy/music.size()>10000,"Music mix needs headroom and non-silent content");
  // Twelve short creature cues add at most 112 KiB; preserve the existing score.
  size_t creatureBytes=0;
  for(unsigned i=unsigned(sound::Cue::PawGrass);i<=unsigned(sound::Cue::BoarRush);++i) {
    const auto pcm=sound::Generate(sound::Cue(i));creatureBytes+=pcm.size()*2;
    for(unsigned j=i+1;j<=unsigned(sound::Cue::BoarRush);++j)
      Require(pcm!=sound::Generate(sound::Cue(j)),"Creature species/surface cues must differ");
  }
  Require(creatureBytes<=112*1024,"Creature cues exceeded their incremental PCM budget");
  std::cout<<"Resident PCM bytes including the gate alarm: "<<bytes<<'\n';
  Require(bytes<8*1024*1024,"Resident PCM exceeded the two-score/four-class 8 MiB budget");
  size_t variationBytes=0;
  for(unsigned i=0;i<unsigned(sound::Cue::Count);++i){
    const auto cue=sound::Cue(i);const auto count=sound::EffectVariants(cue);
    Require(count>=1 && count<=3,"Runtime variation cache bounds");
    for(unsigned variant=1;variant<count;++variant){const auto pcm=sound::Generate(cue,variant);variationBytes+=pcm.size()*2;
      Require(!pcm.empty() && pcm.front()==0 && std::abs(int(pcm.back()))<32,"Variation has an edge click");
      for(unsigned earlier=0;earlier<variant;++earlier)Require(pcm!=sound::Generate(cue,earlier),"Composite repeats the same recording");
    }
  }
  const auto recordedRuntimeBytes=bytes-(music.size()+menuMusic.size()+combatMusic.size())*2+variationBytes;
  Require(recordedRuntimeBytes<6*1024*1024,"Recorded runtime PCM exceeded 6 MiB (music remains compressed)");
  std::cout<<"Recorded runtime PCM bytes: "<<recordedRuntimeBytes<<"; extra variation bytes: "<<variationBytes<<'\n';
  {
    // Short repeated-attack audition using the same take cycling, cue level
    // and pitch sequence as playback, with two seconds between cues.
    const sound::Cue cues[]={sound::Cue::WarriorFinisher,sound::Cue::BowDeadeye,sound::Cue::MeteorImpact,sound::Cue::HolyJudgment};
    std::vector<std::int16_t> audition(sound::sampleRate*24);
    for(unsigned block=0;block<4;++block)for(unsigned repeat=0;repeat<3;++repeat){const auto cue=cues[block];
      const auto pcm=sound::Generate(cue,repeat%sound::EffectVariants(cue));const float pitch=sound::CuePitch(cue,repeat);
      const size_t start=(block*6+repeat*2)*sound::sampleRate;
      for(size_t n=0;float(n)*pitch<pcm.size()-1 && n<sound::sampleRate*2;++n){const float at=float(n)*pitch;const auto k=size_t(at);
        audition[start+n]=std::int16_t((pcm[k]+(pcm[k+1]-pcm[k])*(at-float(k)))*sound::CueLevel(cue)*.72f);}
    }
    WriteWave("four-class-repeated-attacks.wav",audition);
  }
  WriteWave("dawnwatch-music.wav",music); WriteWave("effects-preview.wav",preview);
  const auto impact=sound::Generate(sound::Cue::HeavyHit);
  std::vector<std::int16_t> stereo(sound::sampleRate*7*2);
  for(unsigned hit=0;hit<7;++hit) {
    const auto placement=sound::Place({-6.f+hit*2.f,2},0);
    for(size_t n=0;n<impact.size();++n) {
      const size_t at=(hit*sound::sampleRate+n)*2;
      stereo[at]=std::int16_t(impact[n]*placement.gain*placement.left);
      stereo[at+1]=std::int16_t(impact[n]*placement.gain*placement.right);
    }
  }
  WriteWave("spatial-combat-preview.wav",stereo,2);
  // Offline audition of repeated steps, combat and recovery using the same
  // cue levels, pitch choices and peak-budget gain as runtime (without music).
  struct PreviewCue { sound::Cue cue; float start; unsigned variant; };
  const PreviewCue sequence[]={{sound::Cue::Step,0,0},{sound::Cue::Step,.3f,1},
    {sound::Cue::Step,.6f,2},{sound::Cue::Strike,1,0},{sound::Cue::Hit,1.08f,0},
    {sound::Cue::Strike,1.6f,1},{sound::Cue::Hit,1.68f,1},{sound::Cue::Heavy,2.2f,0},
    {sound::Cue::HeavyHit,2.3f,0},{sound::Cue::Interrupt,2.3f,0},
    {sound::Cue::Mend,3.2f,0},{sound::Cue::Potion,4.9f,0}};
  std::array<std::vector<std::int16_t>,size_t(sound::Cue::Count)> bank;
  std::array<float,size_t(sound::Cue::Count)> peaks{};
  for(size_t c=0;c<bank.size();++c) {
    bank[c]=sound::Generate(sound::Cue(c));
    for(auto value:bank[c]) peaks[c]=std::max(peaks[c],std::abs(int(value))/32767.f);
  }
  std::vector<std::int16_t> mixed(sound::sampleRate*7); float gain=.85f;
  for(size_t frame=0;frame<mixed.size();++frame) {
    float signal=0,load=0;
    for(const auto& event:sequence) {
      const size_t c=size_t(event.cue); const auto& pcm=bank[c];
      const float position=(float(frame)-event.start*sound::sampleRate)*sound::CuePitch(event.cue,event.variant);
      if(position<0 || position>=float(pcm.size()-1)) continue;
      const size_t index=size_t(position); const float blend=position-float(index),level=sound::CueLevel(event.cue);
      signal+=(pcm[index]*(1-blend)+pcm[index+1]*blend)/32767.f*level;
      load+=peaks[c]*level;
    }
    gain=sound::MixGain(gain,load,1.f/sound::sampleRate);
    Require(std::abs(signal*gain)<.701f,"Audition mix exceeded its peak budget");
    mixed[frame]=std::int16_t(signal*gain*32767);
  }
  WriteWave("combat-mix-preview.wav",mixed);
  {
    // Four class groups, each with the old peak mix for four seconds followed
    // by the same overlapping PCM through the tail-aware mix for four seconds.
    const sound::Cue cues[]={sound::Cue::WarriorFinisher,sound::Cue::BowDeadeye,sound::Cue::MeteorImpact,sound::Cue::HolyJudgment};
    std::vector<std::int16_t> comparison(sound::sampleRate*32);
    for(unsigned group=0;group<4;++group){const auto pcm=sound::Generate(cues[group]);sound::EffectEnvelope e;e.Build(pcm);
      for(unsigned pass=0;pass<2;++pass){float gain=.85f;double energy=0;
        for(size_t n=0;n<sound::sampleRate*4;++n){float sum=0,load=0;
          for(unsigned hit=0;hit<6;++hit){const auto start=size_t((.2f+hit*.31f)*sound::sampleRate);if(n<start || n-start>=pcm.size())continue;
            const auto cursor=n-start;sum+=pcm[cursor]/32767.f;load+=e.Peak(pass?cursor:0);}
          gain=sound::MixGain(gain,load,1.f/sound::sampleRate);
          Require(std::abs(sum*gain)<.701f,"Tail-aware repeated mix clips");energy+=sum*gain*sum*gain;
          comparison[(group*8+pass*4)*sound::sampleRate+n]=std::int16_t(sum*gain*32767);}
        std::cout<<"Class tail audition "<<group<<" pass "<<pass<<" energy "<<energy<<'\n';
      }
    }
    WriteWave("four-class-tail-mix.wav",comparison);
  }

  rpg::Simulation simulation; sound::Events events; rpg::Command command;
  {
    rpg::Simulation chain; sound::Events chainEvents; int jumps=0,lands=0,steps=0;
    for(int frame=0;frame<13;++frame) {
      rpg::Command input; input.jump=frame==0 || frame==10;
      chain.Update(.05f,input); chainEvents.Update(chain);
      jumps+=Has(chainEvents,sound::Cue::Jump); lands+=Has(chainEvents,sound::Cue::Land);
      steps+=Has(chainEvents,sound::Cue::Step);
    }
    Require(jumps==2 && lands==1 && steps==0,"Buffered landing/takeoff must emit both physical cues once without footsteps");
  }
  command.ability=3; simulation.Update(.01f,command); events.Update(simulation);
  Require(events.count==1,"Full-health defensive guard must emit its sound");
  simulation.CreateCharacter(rpg::ClassId::Warrior,"Tester");
  auto injured=simulation.Save(); const auto health=injured.find(" 100 ");
  Require(health!=std::string::npos,"Healing fixture missing"); injured.replace(health,5," 20 ");
  Require(simulation.Load(injured),"Injured audio fixture rejected");
  simulation.Update(.01f,command); events.Update(simulation);
  Require(events.count==1 && Has(events,sound::Cue::ShieldReady),"Accepted defensive recovery must emit one physical shield sound");
  simulation.Update(.01f,command); events.Update(simulation);
  Require(events.count==0,"Cooldown rejection must not replay healing");
  {
    rpg::Simulation focus;focus.CreateCharacter(rpg::ClassId::Psionic,"Tester");
    rpg::Command cast;cast.ability=3;focus.Update(.01f,cast);sound::Events cues;cues.Update(focus);
    Require(Has(cues,sound::Cue::ReserveReady),"Filling a reserve must announce readiness");
    focus.Update(.01f,{});cues.Update(focus);Require(!Has(cues,sound::Cue::ReserveReady),"Ready reserve must not repeat its cue");
    focus.CreateCharacter(rpg::ClassId::Priest,"Tester");auto wounded=focus.Save();const auto hp=wounded.find(" 95 ");
    Require(hp!=std::string::npos,"Priest recovery fixture");wounded.replace(hp,4," 40 ");Require(focus.Load(wounded),"Priest fixture load");
    focus.Update(.01f,cast);cues.Update(focus);Require(Has(cues,sound::Cue::HolyGather),"Priest preparation cue missing");
    rpg::Command move;move.movement={1,0};focus.Update(.01f,move);cues.Update(focus);
    Require(Has(cues,sound::Cue::CastCancelled) && !Has(cues,sound::Cue::Holy),"Interrupted cast must fizzle without completion audio");
    focus.Update(.01f,{});cues.Update(focus);Require(!Has(cues,sound::Cue::CastCancelled),"Cancelled cast replayed its cue");
  }
  const char* duel="MEDITERRANEAN 3\n-4 5.2 100 0 1 0\n2 0 0 0\n0\n0 0 0 0\n"
    "100 -4 7 80 0 0 1 0.5 3.14159\n101 4 9 80 0 0 0 0 0\n102 0 12 120 0 0 0 0 0\n";
  Require(simulation.Load(duel),"Combat audio fixture rejected"); events.Reset();
  Require(sound::CombatThreat(simulation),"Pursuing enemy must raise musical tension");
  command={}; command.nextTarget=true; command.ability=1;
  simulation.Update(.01f,command); events.Update(simulation);
  Require(events.count==0,"Wind-up must not play a premature impact or swing");
  bool swing=false;
  for(int i=0;i<30;++i) {
    simulation.Update(.01f,{}); events.Update(simulation);
    if (Has(events,sound::Cue::Heavy)) {
      Require(!Has(events,sound::Cue::HeavyHit),"Swing sound must precede the contact sound"); swing=true;
    }
  }
  const auto save=simulation.Save();
  Require(swing && Has(events,sound::Cue::HeavyHit) && Has(events,sound::Cue::Interrupt),"Contact and interruption need distinct cues after the swing");
  for(unsigned i=0;i<events.count;++i) if(events.cues[i]==sound::Cue::HeavyHit)
    Require(events.spatial[i] && std::hypot(events.origins[i].x-simulation.Player().x,events.origins[i].z-simulation.Player().z)>1,
      "Impact sound must retain its target location");
  Require(simulation.Save()==save,"Audio must not change gameplay/save state");
  simulation=rpg::Simulation{}; events.Reset(); command={}; command.jump=true;
  simulation.Update(1.f/60,command); events.Update(simulation); Require(Has(events,sound::Cue::Jump),"Jump cue missing");
  for(unsigned i=0;i<events.count;++i) if(events.cues[i]==sound::Cue::Jump) Require(!events.spatial[i],"Player jump must follow the listener");
  events.Reset(); events.Update(simulation);
  Require(Has(events,sound::Cue::Jump),"Resetting audio on an accepted jump frame must retain the cue");
  simulation.Update(1.f/60,{}); events.Reset(); events.Update(simulation);
  Require(!Has(events,sound::Cue::Jump),"Resetting audio during ascent must not invent another jump");
  int landings=0;
  for(int i=0;i<70;++i) { simulation.Update(1.f/60,{}); events.Update(simulation); landings+=Has(events,sound::Cue::Land); }
  Require(landings==1,"A jump must produce exactly one landing cue");
  Require(simulation.Load(test::dashFixture),"Target dash audio fixture"); events.Reset();
  command={}; command.ability=2; command.nextTarget=true; simulation.Update(.01f,command); events.Update(simulation);
  Require(Has(events,sound::Cue::Dash) && !Has(events,sound::Cue::Step),"Dash must sound once without false footsteps");
  command.nextTarget=false; simulation.Update(.01f,command); events.Update(simulation); Require(events.count==0,"Rejected dash must not repeat");
  for(int rate : {30,60,144}) {
    Require(simulation.Load(test::dashFixture),"Dash expiry fixture"); events.Reset(); command={}; command.ability=2; command.nextTarget=true;
    simulation.Update(1.f/rate,command); events.Update(simulation);
    while(simulation.Cooldown(2)>1.f/rate) {
      simulation.Update(1.f/rate,{}); events.Update(simulation);
    }
    Require(simulation.Cooldown(2)>0,"Dash fixture must reach the last cooldown frame");
    // The actor moves during the five-second cooldown. Restore a valid distance
    // from its current position, not its spawn (which can now be out of range).
    const auto targetPosition=simulation.Enemies()[0].position;
    auto expiry=simulation.Save(); auto begin=expiry.find('\n')+1;
    if(expiry.compare(begin,8,"PROFILE ")==0) begin=expiry.find('\n',begin)+1;
    const auto end=expiry.find('\n',begin);
    std::ostringstream playerLine;
    playerLine<<targetPosition.x<<' '<<targetPosition.z-4.f<<" 100 3.14159 0 0";
    expiry.replace(begin,end-begin,playerLine.str());
    Require(simulation.Load(expiry),"Repositioned cooldown fixture must load");
    simulation.Update(1.f/rate,command); events.Update(simulation);
    Require(simulation.DashedThisUpdate(),"Expiry fixture must accept a valid targeted dash before testing its sound");
    Require(Has(events,sound::Cue::Dash),"Dash accepted on the cooldown expiry frame must sound");
    events.Reset(); events.Update(simulation);
    Require(Has(events,sound::Cue::Dash),"Resetting audio on an accepted dash frame must retain the cue");
    simulation.Update(0,command); events.Update(simulation);
    Require(events.count==0,"Invalid update must clear an accepted dash cue");
    const auto coolingSave=simulation.Save();
    Require(simulation.Load(coolingSave),"Cooling dash save must load"); events.Reset(); events.Update(simulation);
    Require(!Has(events,sound::Cue::Dash),"Loading a cooldown must not invent a dash cue");
    simulation.Update(0,command); events.Update(simulation);
    Require(events.count==0,"Invalid update must clear transient movement cues");
  }
  for(int rate : {30,60,144}) {
    simulation=rpg::Simulation{}; events.Reset(); command={}; command.movement={0,1}; int steps=0;
    for(int i=0;i<rate;++i) { simulation.Update(1.f/rate,command); events.Update(simulation); steps+=Has(events,sound::Cue::Step); }
    Require(steps==2,"Footsteps must follow distance consistently across rates");
  }
  {
    Audio device;
    if(device.Initialize(true)) {
      Require(device.RoomAvailable(),"Native muted runtime must create the room bus on this endpoint");
      simulation=rpg::Simulation{};
      device.Update(simulation,0,0,1);
      Require(device.ActiveSpatialVoices()==0,"Idle effects must not submit twelve silent spatial voices");
      for(int frame=0;frame<13;++frame) {
        command={}; command.jump=frame==0 || frame==10;
        simulation.Update(.05f,command); device.Update(simulation,0,1,1,.05f);
      }
      {
        rpg::Simulation fight;auto& actors=const_cast<std::vector<rpg::Enemy>&>(fight.Enemies());
        for(auto& actor:actors){actor.health=0;actor.state=rpg::EnemyState::Dead;}
        auto& actor=actors.front();actor.kind=rpg::EnemyKind::Raider;actor.health=actor.MaxHealth();
        actor.state=rpg::EnemyState::Pursuing;actor.position=actor.home={fight.Player().x,fight.Player().z+1.8f};
        actor.facing=3.14159265f;fight.Update(1.f/60,{});
        sound::Events accepted;accepted.Update(fight);Require(Has(accepted,sound::Cue::EnemyPrepare),"Native wall test needs a real accepted warning");
        device.Update(fight,6,0,1,1.f/60);
        sound::AcousticWorld world(fight.Map());bool blocked=false;
        for(const auto& wall:fight.Map().Obstacles()){
          if(wall.kind!=rpg::PropKind::Building)continue;
          const float dx=wall.center.x-fight.Player().x,dz=wall.center.z-fight.Player().z,d=std::hypot(dx,dz);
          if(d<.1f)continue;const float extra=std::hypot(wall.halfX,wall.halfZ)+1;
          const rpg::Vec2 point{wall.center.x+dx/d*extra,wall.center.z+dz/d*extra};
          if(std::hypot(point.x-fight.Player().x,point.z-fight.Player().z)>=17)continue;
          if(world.Obstruction({point.x,fight.Map().Height(point)+1.25f,point.z},
              {fight.Player().x,fight.WorldHeight()+1.55f,fight.Player().z})<.8f)continue;
          actor.position=point;blocked=true;break;
        }
        Require(blocked,"Native wall test must use an actually obstructed world source");
        for(int frame=0;frame<14;++frame){fight.Update(0,{});device.Update(fight,6,0,1,.05f);}
        actor.position={fight.Player().x,fight.Player().z+1.8f};
        for(int frame=0;frame<14;++frame){fight.Update(0,{});device.Update(fight,6,0,.5f,.05f);}
        Require(device.SpatialUpdateErrors()==0,"Moving live emitters behind/from real architecture must update native filters and sends");
      }
      device.Update(simulation,1,0,0); device.Suspend(true); device.Suspend(true);
      device.Suspend(false); device.Update(simulation,2,0,0);
      for(int frame=0;frame<90;++frame)device.Update(simulation,3,0,0,1.f/60,0,nullptr,true);
      sound::Audition audition;audition.Reset();audition.preparing=true;audition.Add(sound::Cue::HolyGather);
      device.Update(simulation,3,.35f,.7f,.05f,0,nullptr,true,&audition);
      Require(device.ActiveSpatialVoices()>0,"A reused idle voice must regain spatial processing on its first cast frame");
      audition.ClearFrame();audition.preparing=false;audition.Add(sound::Cue::HolyJudgment);
      device.Update(simulation,3,.35f,.7f,.05f,0,nullptr,true,&audition);
      for(int frame=0;frame<20;++frame){audition.ClearFrame();device.Update(simulation,3,.35f,.7f,.05f,0,nullptr,true,&audition);}
      audition.Reset();device.Update(simulation,3,.35f,.7f,.05f,0,nullptr,true,&audition);
      for(int frame=0;frame<90;++frame)device.Update(simulation,4,0,0,1.f/60,0,nullptr,false);
      Require(device.SpatialUpdateErrors()==0,"Runtime source filters, dry/wet sends and atomic commits must succeed");
      std::cout<<"Muted XAudio2 device startup, stage preparation/release/cancel, suspend/resume and cleanup exercised.\n";
    } else std::cout<<"No audio endpoint available; silent initialization fallback exercised.\n";
  }
  std::cout<<"PASS: deterministic PCM, headroom, bounded memory, accepted event cues, landing/dash/footsteps; resident bytes "<<bytes<<". Tests remain muted.\n";
}
