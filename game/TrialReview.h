#pragma once
#include "game/Simulation.h"
#include <algorithm>
#include <array>
#include <memory>
#include <vector>

namespace ui {
// Local review of a completed encounter. Never drive the simulation from
// playback, and never retain Enemy paths, effects, campaign state or assets.
struct TrialTape {
  using Bell=rpg::IronBell;
  using Beat=Bell::Beat;
  using Phase=rpg::GateDrill::Phase;
  enum class Moment { None, Start, Strike, Return, Blast, Wave, Seal, Prism, Echo, Duet, Potion, Stage, Finish, Counter };
  struct Frame {
    float time=0,hp=0,height=0,radius=0;
    rpg::Vec2 player{},mark{},axis{},moving{};
    bool lateShot=false;
    std::array<rpg::Vec2,2> enemy{};
    unsigned alive=0,wards=0;
    std::array<rpg::BellStrike,2> strikes{};
    // A forecast records a living enemy's committed facing, never a
    // prediction that an attack will connect or even finish.
    struct Windup { float seconds=0,facing=0,reach=0,half=0;bool ring=false;rpg::EntityId id=0; };
    std::array<Windup,2> windups{};
    float lost=0,blocked=0,rune=0;
    int stage=0,crystals=0,errors=0,lanes=1;
    // Contact overlays keep the outgoing telegraph. A simultaneous new
    // windup must rewind to the state *after* that contact instead.
    Beat beat=Beat::Waiting,after=Beat::Waiting;
    int remaining=0;
    Moment moment=Moment::None;
    bool Bad()const{return errors || lost>0;}
    // Angular correction to the closest intact prism at lock. A prism
    // behind the caster can be collinear yet require a full half-turn.
    struct Correction { int socket=-1; float degrees=0; };
    Correction AimCorrection()const {
      Correction fix;
      if(moment!=Moment::Prism || !crystals || crystals!=remaining)return fix;
      float nearest=4.f;
      for(int i=0;i<3;++i)if(crystals&(1<<i)) {
        const auto dir=Bell::chords[i];
        const float angle=std::abs(std::atan2(axis.x*dir.z-axis.z*dir.x,axis.x*dir.x+axis.z*dir.z));
        if(angle<nearest){fix.socket=i;nearest=angle;}
      }
      fix.degrees=std::max(0.f,nearest-std::asin(Bell::lane/Bell::orbit))*57.29578f;
      return fix;
    }
    bool Important()const{return moment!=Moment::None || Bad() || blocked>0;}
    float Warning()const {
      const float a=windups[0].seconds,b=windups[1].seconds;
      return a && b?std::min(a,b):a+b;
    }
  };
  struct Stage {
    float start=-1,end=0,enemy=0,arena=0,blocked=0,rune=0;
    float opening=-1,reply=-1,lockAt=-1,cueAt=-1;
    Bell::Toll timing{};
    int attacks=0,contacts=0,errors=0,potions=0,pulses=0,breaches=0,counters=0;
    float dealt=0;
    bool duet=false;
  };
  std::array<Stage,3> stages{};
  std::vector<Frame> frames;
  int tier=0;
  bool cadence=false,crossfire=false;
  float maximum=0;
  Phase result=Phase::Away;
  float recordedUntil=-1;
  static constexpr std::size_t capacity=2400;
  bool Choir()const{return tier==rpg::BellRecords::choir;}
  bool Storm()const{return tier==rpg::BellRecords::storm;}
  bool Peal()const{return tier==rpg::BellRecords::peal || Storm();}
  float Duration()const{return frames.back().time;}
  std::size_t Index(float t)const {
    const auto upper=std::upper_bound(frames.begin(),frames.end(),t,[](float at,const Frame& f){return at<f.time;});
    return upper==frames.begin()?0:std::size_t(upper-frames.begin()-1);
  }
  // Locate the actual commitment, not a fixed time before the impact.
  // An earlier swing from the same actor must never become the checkpoint.
  int Anchor(std::size_t event)const {
    if(event>=frames.size() || frames[event].time>recordedUntil || !event)return -1;
    const auto& hit=frames[event];
    const auto wasPreparing=[&](const Frame& f) {
      for(const auto& h:hit.strikes)if(h.id && f.windups[0].id!=h.id && f.windups[1].id!=h.id)return false;
      return hit.strikes[0].id!=0;
    };
    const auto same=[&](const Frame& f) {
      if(f.stage!=hit.stage)return false;
      switch(hit.moment) {
      case Moment::Strike:return wasPreparing(f);
      case Moment::Prism:return f.after==Beat::Aim || f.after==Beat::Chant;
      case Moment::Echo:return f.after==Beat::Echo;
      case Moment::Counter:return f.after==Beat::Aftershock || f.after==Beat::Exposed;
      case Moment::Blast:return f.after==Beat::Track || f.after==Beat::Locked;
      case Moment::Wave:return (f.after==Beat::Gather || f.after==Beat::Surge) && f.moment!=Moment::Wave;
      case Moment::Seal:return f.after==Beat::Refuge;
      case Moment::Return:return f.after==Beat::Linked;
      default:return false;
      }
    };
    auto i=event;
    while(i && same(frames[i-1]))--i;
    return i<event?int(i):-1;
  }
  const char* Section(int stage)const {
    if(Storm())return Bell::StormPhase(stage);
    if(crossfire)return Bell::Pattern(stage);
    if(cadence)return Bell::Tempo(stage);
    if(Peal())return Bell::Soloist(stage+1);
    if(!Choir())return Bell::Wave(stage+1);
    return stage==0?"The two cantors":stage==1?"Crystals":"Choirmaster Kair";
  }
  static int SectionOf(const Bell& b) {
    if(b.Cadence() || b.Crossfire())return b.round;
    if(!b.Choir())return b.wave-1;
    if(b.wave==1)return 0;
    return b.plates || b.lesson==Bell::Lesson::Prisms?1:2;
  }
  explicit TrialTape(const rpg::Simulation& s):tier(s.Gate().bell.tier),maximum(s.MaxHealth()) {
    cadence=s.Gate().bell.Cadence();
    crossfire=s.Gate().bell.Crossfire();
    frames.reserve(capacity);
    potions=s.Potions();
    before=s.Gate().bell;
    Observe(s);
  }
  void Observe(const rpg::Simulation& s) {
    const auto& g=s.Gate();
    const auto& b=g.bell;
    if(!frames.empty() && (g.time<=lastTime || result>=Phase::Victory))return;
    const bool start=frames.empty();
    const int prior=SectionOf(before);
    const int stage=g.Finished()?prior:SectionOf(b);
    Frame f;
    f.time=g.time;f.stage=stage;f.player=s.Player();f.height=s.Height();f.hp=s.Health();
    f.beat=b.beat;f.mark=b.mark;f.axis=b.axis;f.radius=b.Radius();f.crystals=b.plates;
    f.lanes=b.Lanes();
    if(Storm())f.moving=b.MovingAxis();
    f.after=b.beat;f.remaining=b.plates;
    f.strikes=s.BellStrikes();
    f.errors=b.errors-before.errors;
    f.lost=g.taken-taken;f.blocked=g.absorbed-absorbed;
    f.rune=s.Engraving().blocked-rune;
    const int used=std::max(0,potions-s.Potions());
    if(start)f.moment=Moment::Start;
    else if(b.revivals>before.revivals)f.moment=Moment::Return;
    else if(before.beat==Beat::Locked && b.beat==Beat::Break) {
      f.moment=Moment::Blast;f.beat=Beat::Locked;
    } else if(before.beat==Beat::Surge && !before.crossed && b.crossed) {
      f.moment=Moment::Wave;f.beat=Beat::Surge;
      f.radius=Bell::boundary*(before.elapsed+g.time-lastTime)/before.duration;
    } else if(before.beat==Beat::Refuge && (b.beat==Beat::Exposed || f.errors)) {
      f.moment=Moment::Seal;f.beat=Beat::Refuge;
    } else if(b.beat==Beat::Aftershock && before.beat!=Beat::Aftershock) {
      f.moment=b.echo?Moment::Echo:Moment::Prism;
      f.beat=before.beat;f.crystals=before.plates;f.stage=prior;
    } else if((before.Answering() || (before.Breached() && !before.CurrentToll().Returned())) &&
              (b.tolls[prior].Returned() || b.round!=prior || (crossfire && b.plates) ||
              (g.Finished() && f.errors))) {
      f.moment=Moment::Counter;f.stage=prior;f.beat=Beat::Exposed;f.lanes=before.Lanes();
    } else if(b.duet && !before.duet)f.moment=Moment::Duet;
    else if(f.strikes[0].id)f.moment=Moment::Strike;
    else if(used)f.moment=Moment::Potion;
    else if(g.Finished())f.moment=Moment::Finish;
    else if(frames.back().stage!=stage)f.moment=Moment::Stage;

    // Resolve all contacts against the outgoing stage, including the
    // final crystal. A later intermission can heal on that very same tick.
    auto& a=stages[prior];
    if(crossfire) {
      f.lateShot=f.moment==Moment::Counter && f.errors && b.tolls[prior].lateShot;
      a.dealt+=g.dealt-dealt;
      if(f.moment==Moment::Echo) {
        ++a.pulses;
        if(b.CurrentToll().Clean())++a.breaches;
      }
      if(f.moment==Moment::Counter && b.tolls[prior].Returned())++a.counters;
    }
    if(Peal() && before.wave==3) {
      const auto& timing=b.tolls[before.round];
      if(a.opening<0) {
        a.timing=timing;
        if(b.beat==Beat::Echo && before.beat!=Beat::Echo)a.lockAt=f.time;
        if(timing.sounded && !before.CurrentToll().sounded)a.cueAt=f.time;
        if(f.moment==Moment::Echo)a.opening=f.time;
      } else if(a.timing.Clean() && a.reply<0 && (f.moment==Moment::Counter || timing.Returned())) {
        a.timing.counter=timing.counter;
        a.timing.lateShot=timing.lateShot;
        a.reply=f.time;
      }
    }
    if(Peal() && a.opening<0 && ((prior==0 && f.moment==Moment::Strike) ||
       (prior==1 && f.moment==Moment::Wave) || (prior==2 && f.moment==Moment::Echo)))
      a.opening=f.time;
    if(a.start<0)a.start=g.time;
    a.end=g.time;a.blocked+=f.blocked;a.rune+=f.rune;
    a.errors+=f.errors;a.potions+=used;a.duet|=b.duet && !before.duet;
    float weapon=0;
    for(const auto& hit:f.strikes)if(hit.id) {
      ++a.attacks;a.contacts+=hit.taken+hit.blocked>0;weapon+=hit.taken;
    }
    a.enemy+=weapon;a.arena+=std::max(0.f,f.lost-weapon);
    if(prior!=stage)stages[stage].start=stages[stage].end=g.time;
    unsigned preparing=0;
    for(std::size_t i=0;i<s.Enemies().size() && i<2;++i)
      if(s.Enemies()[i].windup>0 && s.Enemies()[i].health>0)preparing|=1u<<i;
    const bool change=b.beat!=before.beat || b.wave!=before.wave || b.shields!=before.shields ||
      preparing!=winding;
    winding=preparing;
    lastTime=g.time;taken=g.taken;dealt=g.dealt;absorbed=g.absorbed;rune=s.Engraving().blocked;
    before=b;potions=s.Potions();result=g.phase;
    // A regular 10 Hz clock plus exact release, mechanic and phase edges.
    // Sample the lesson jump more densely than the health trace, and
    // retain the actual chime, takeoff and lane crossings between samples.
    const bool edge=(cadence || crossfire) && !start && (a.cueAt==g.time || s.JumpedThisUpdate() ||
      (b.Storm() && b.beat==Beat::Echo && b.OnSafeFloor(f.player)!=b.OnSafeFloor(frames.back().player)) ||
      (b.beat==Beat::Echo && b.InBeam(f.player)!=b.InBeam(frames.back().player)) ||
      (f.height>=Bell::jumpClearance)!=(frames.back().height>=Bell::jumpClearance));
    if(!f.Important() && !edge && !change && !g.Finished() && g.time<nextSample)return;
    const float hz=cadence?30.f:crossfire && b.beat==Beat::Echo?20.f:10.f;
    if(g.time>=nextSample)nextSample=(std::floor(g.time*hz)+1.f)/hz;
    for(std::size_t i=0;i<s.Enemies().size() && i<2;++i) {
      const auto& e=s.Enemies()[i];
      f.enemy[i]=e.position;
      if(preparing&(1u<<i))f.windups[i]={e.windup,e.facing,e.Reach(),e.HalfAngle(),e.Boss() && e.bossAttack==0,e.id};
      if(e.health>0)f.alive|=1u<<i;
      if(b.Protected(e.id))f.wards|=1u<<i;
    }
    if(f.moment==Moment::Strike)f.player=f.strikes[0].player;
    if(frames.size()<capacity)frames.push_back(f);
    else frames.back()=f;
  }
private:
  Bell before{};
  unsigned winding=0;
  int potions=0;
  float lastTime=0,nextSample=0,taken=0,dealt=0,absorbed=0,rune=0;
};

// Keep only the first comparable exchange per mode, never a route, a
// Simulation or a save. TrialTape freezes the first release even if the
// player subsequently has to dodge the same pattern several more times.
struct KairStudy {
  using B=rpg::IronBell;
  B::Toll guided{},crossed{},scored{};
  bool recording=false;
  static bool Seen(const B::Toll& v){return v.verdict!=B::Test::Pending;}
  void Begin(const B& b) {
    recording=b.Peal() && !b.Storm() && (b.Cadence()?!Seen(guided):
      Seen(guided) && !Seen(b.Crossfire()?crossed:scored));
  }
  void Capture(const TrialTape& t) {
    if(!recording || !t.Peal())return;
    const auto& first=t.stages[t.cadence?1:t.crossfire?0:2].timing;
    if(!Seen(first))return;
    auto& sample=t.cadence?guided:t.crossfire?crossed:scored;
    sample=first;
  }
};

struct TrialReview {
  // Local to a chain of F7 retries. Store verdicts only, never a second
  // simulation or a past route. Skipping a duel leaves its comparison open.
  struct Transfer {
    using Test=TrialTape::Bell::Test;
    struct Row {Test first{},next{};bool unaided=false;};
    std::array<Row,3> rows{};
    void Score(const TrialTape::Bell& b) {
      if(!b.Peal() || b.Storm() || b.Rehearsing())return;
      for(int i=0;i<3;++i) {
        auto& row=rows[i];
        if(row.first==Test::Pending)row.first=b.openings[i];
        else if(row.unaided && row.next==Test::Pending)row.next=b.openings[i];
      }
    }
    void Rehearse(const TrialTape::Bell& b,bool trail) {
      if(!b.Peal() || b.Storm() || b.Rehearsing() || trail || b.plates || b.last!=Test::Clean)return;
      auto& row=rows[b.wave-1];
      if(row.first==Test::Pending)return;
      if(row.next!=Test::Pending){row.first=row.next;row.next=Test::Pending;}
      row.unaided=true;
    }
  } transfer;
  // The render frame only sees this readout and the immutable source tape.
  // The command log, original result and playable checkpoint stay in Game.
  struct Practice {
    enum class Phase { Off,Loading,Ready,Live,Result };
    enum class Verdict { None,Evaded,Interrupted,Shielded,Hit,Clean,Missed,Defeat,Boundary,Timeout };
    enum class Hint { None,JumpEarlier,JumpLater,NoJump,OutsideSeal,MissedShell,InsideBlast,
                      MissedCrystal,InBeam,Ring,Cone,DoubleFault,TooClose,TooFar };
    Phase phase=Phase::Off;
    Verdict verdict=Verdict::None;
    Hint hint=Hint::None;
    std::size_t start=0,event=0;
    float elapsed=0,progress=0,originalLoss=0,loss=0,blocked=0,shortfall=0;
    int attempt=0,clears=0;
    bool path=true,usedTrail=false;
    bool Active()const{return phase!=Phase::Off;}
    bool Passed()const{return verdict==Verdict::Evaded || verdict==Verdict::Interrupted || verdict==Verdict::Clean;}
  } practice;
  bool unavailable=false;
  std::array<std::shared_ptr<const TrialTape>,2> runs{};
  int side=0;
  float cursor=0,hold=0,stopAt=-1;
  bool playing=false;
  const TrialTape* Current()const{return runs[side].get();}
  int NextMistake()const {
    const auto* t=Current();
    if(!t)return -1;
    for(auto i=practice.event+1;i<t->frames.size();++i)
      if(t->frames[i].Bad() && t->Anchor(i)>=0)return int(i);
    return -1;
  }
  void Start(int leg) {
    unavailable=false;
    side=leg;cursor=hold=0;playing=false;stopAt=-1;
    const auto* t=Current();
    if(!t)return;
    // First missed mechanic, otherwise the costliest contact.
    float worst=0;
    for(const auto& f:t->frames) {
      if(f.errors){cursor=f.time;return;}
      if(f.lost>worst){cursor=f.time;worst=f.lost;}
    }
    if(!worst) {
      cursor=t->Duration();
      for(std::size_t i=1;i<t->frames.size();++i)
        if(t->Anchor(i)>=0){cursor=t->frames[i].time;break;}
    }
  }
  void Seek(float t) {
    unavailable=false;
    playing=false;hold=0;stopAt=-1;
    cursor=std::clamp(t,0.f,Current()->Duration());
  }
  void Scrub(float fraction,float width) {
    const auto& t=*Current();
    const float time=fraction*t.Duration();
    float target=time,nearest=6.f*t.Duration()/width;
    for(const auto& f:t.frames) {
      if(f.time<time-nearest)continue;
      if(f.time>time+nearest)break;
      if(!f.Important())continue;
      nearest=std::abs(f.time-time);target=f.time;
    }
    Seek(target);
  }
  void Switch() {
    if(!runs[1-side])return;
    const auto* t=Current();
    const int stage=t->frames[t->Index(cursor)].stage;
    const float offset=cursor-t->stages[stage].start;
    side=1-side;
    SelectStage(stage,offset);
  }
  void SelectStage(int stage,float offset=0) {
    // A last prism both resolves a hit and starts Kair's timer. Keep that
    // hit in Crystals and jump to the first post-break pose for Kair.
    const auto& t=*Current();
    const auto first=std::lower_bound(t.frames.begin(),t.frames.end(),stage,
      [](const TrialTape::Frame& f,int n){return f.stage<n;});
    if(first==t.frames.end() || first->stage!=stage){Seek(t.Duration());return;}
    const auto end=std::upper_bound(first,t.frames.end(),stage,
      [](int n,const TrialTape::Frame& f){return n<f.stage;});
    Seek(std::clamp(t.stages[stage].start+offset,first->time,(end-1)->time));
  }
  void Step(int direction,bool mistakesOnly=false) {
    const auto& frames=Current()->frames;
    int i=int(Current()->Index(cursor));
    if(direction>0 || frames[i].time==cursor)i+=direction;
    for(;i>=0 && i<int(frames.size());i+=direction) {
      if(mistakesOnly?!frames[i].Bad():!frames[i].Important())continue;
      Seek(frames[i].time);return;
    }
    Seek(direction>0?Current()->Duration():0);
  }
  void Play() {
    if(cursor>=Current()->Duration())Seek(0);
    playing=!playing;
  }
  void LeadIn() {
    // Replay only the approach to the selected moment. Slow the final
    // second and land on the original sample even at low frame rates.
    if(stopAt>=0){Seek(stopAt);return;}
    if(cursor<=0)return;
    stopAt=cursor;cursor=std::max(0.f,stopAt-3.f);
    playing=true;hold=0;
  }
  void Tick(float dt) {
    if(!playing)return;
    if(stopAt>=0) {
      cursor+=dt*(stopAt-cursor<=1?.5f:1.f);
      if(cursor>=stopAt)Seek(stopAt);
      return;
    }
    if(hold>0){hold=std::max(0.f,hold-dt);return;}
    const auto& t=*Current();
    const float next=std::min(t.Duration(),cursor+dt);
    for(auto i=t.Index(cursor)+1;i<t.frames.size() && t.frames[i].time<=next;++i) {
      const auto& f=t.frames[i];
      if(!f.Important())continue;
      cursor=f.time;hold=f.Bad()?.85f:.40f;
      if(cursor>=t.Duration())playing=false;
      return;
    }
    cursor=next;
    if(cursor>=t.Duration())playing=false;
  }
};
}
