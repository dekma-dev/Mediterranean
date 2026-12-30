#pragma once
#include "game/TrialReview.h"
#include <chrono>
#include <cstring>
#include <deque>
#include <type_traits>

namespace trainer {
using Tape=ui::TrialTape;
using Drill=ui::TrialReview::Practice;
using Sim=rpg::Simulation;

// Record admitted simulation steps, not Windows frames. Continuous movement
// and camera steering change often. Keep the other inputs only on change.
// A log belongs to one attempt and is never copied into a render frame.
struct TrialLog {
  struct Tick {float dt;rpg::Vec2 move;float yaw;std::size_t command;};
  using View=std::array<float,3>;
  static constexpr std::size_t limit=65536;
  std::deque<Tick> steps;
  std::deque<rpg::Command> inputs;
  std::vector<View> views;
  std::unique_ptr<const Sim> initial;
  void Begin(const Sim& s,View start={}) {
    steps.clear();inputs.clear();
    views.clear();views.reserve(Tape::capacity);views.push_back(start);
    initial=std::make_unique<const Sim>(s);
  }
  // One orbit per sampled frame. Preserve the direction the player saw
  // at the warning, even if the finishing blow was viewed from behind.
  void Capture(const Sim& s,Tape& tape,View view={}) {
    tape.Observe(s);
    if(tape.frames.size()>views.size())views.push_back(view);
    else if(tape.frames.size()==Tape::capacity && tape.frames.back().time==s.Gate().time)views.back()=view;
  }
  void Record(float dt,rpg::Command c,float time,Tape& tape) {
    if(!initial || dt<=0 || steps.size()>=limit)return;
    const auto move=c.movement;const auto yaw=c.facingYaw;
    c.movement={};c.facingYaw=0;
    // A different padding byte can only cost a redundant entry. Both
    // streams have a hard limit even with constantly changing controls.
    static_assert(std::is_trivially_copyable_v<rpg::Command>);
    if(inputs.empty() || std::memcmp(&inputs.back(),&c,sizeof c))inputs.push_back(c);
    steps.push_back({dt,move,yaw,inputs.size()-1});
    tape.recordedUntil=time;
  }
  void Suspend() {
    if(initial && steps.size()<limit && !steps.empty() && steps.back().dt>0)steps.push_back({});
  }
  void Apply(std::size_t i,Sim& s)const {
    const auto& t=steps[i];
    if(!t.dt){s.StopMovement(true);s.CloseQuestDialogue();return;}
    auto c=inputs[t.command];c.movement=t.move;c.facingYaw=t.yaw;
    s.Update(t.dt,c);
  }
};

struct PracticeSession {
  using Phase=Drill::Phase;
  using Result=Drill::Verdict;
  using Hint=Drill::Hint;
  using M=Tape::Moment;
  using Beat=Tape::Beat;
  std::array<TrialLog,2> logs;
  std::unique_ptr<Sim> checkpoint,result;
  TrialLog::View resultView{};
  std::size_t next=0;
  unsigned resolved=0;
  bool connected=false,interrupted=false,airborne=false;
  Hint impact=Hint::None;
  float strikeLoss=0,strikeBlock=0;

  bool Request(ui::TrialReview& review) {
    if(!review.Current())return false;
    const auto& tape=*review.Current();
    const auto event=tape.Index(review.cursor);
    const auto start=tape.Anchor(event);
    const auto& log=logs[review.side];
    if(start<0 || std::size_t(start)>=log.views.size() || !log.initial || review.practice.Active())return false;
    review.Seek(tape.frames[event].time);
    review.unavailable=false;
    auto& d=review.practice;
    d={};d.phase=Phase::Loading;d.event=event;d.start=std::size_t(start);
    for(auto i=d.start+1;i<=event;++i)d.originalLoss+=tape.frames[i].lost;
    checkpoint=std::make_unique<Sim>(*log.initial);next=0;
    return true;
  }
  // Advance a private copy in small slices. No render/audio receipts,
  // real-time player controls or campaign writes enter reconstruction.
  bool Rebuild(ui::TrialReview& review,const Sim& original) {
    auto& d=review.practice;
    const auto& log=logs[review.side];
    const auto& start=review.Current()->frames[d.start];
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(2);
    const auto& g=checkpoint->Gate();
    while(next<log.steps.size() && g.time<start.time && !g.Finished()) {
      log.Apply(next++,*checkpoint);
      d.progress=std::min(1.f,g.time/std::max(.001f,start.time));
      if(next%32==0 && std::chrono::steady_clock::now()>=deadline)return false;
    }
    // Refuse a divergent checkpoint rather than placing the hero in a
    // similar-looking but incorrect warning.
    bool match=g.time==start.time && checkpoint->Health()==start.hp &&
      checkpoint->Player().x==start.player.x && checkpoint->Player().z==start.player.z &&
      checkpoint->Height()==start.height && g.bell.beat==start.after &&
      g.bell.plates==start.remaining && Tape::SectionOf(g.bell)==start.stage;
    for(std::size_t i=0;i<checkpoint->Enemies().size() && i<2;++i) {
      const auto& e=checkpoint->Enemies()[i];
      match&=e.position.x==start.enemy[i].x && e.position.z==start.enemy[i].z &&
        (e.health<=0 || e.windup==start.windups[i].seconds);
    }
    if(!match || !checkpoint->BindTrialPractice(original)) {
      checkpoint.reset();d={};review.unavailable=true;return false;
    }
    return true;
  }
  void Begin(Drill& d) {
    if(!d.attempt || d.phase==Phase::Result)++d.attempt;
    d.phase=Phase::Ready;d.verdict=Result::None;
    d.loss=d.blocked=d.elapsed=d.shortfall=0;
    d.usedTrail=false;impact=d.hint=Hint::None;
    airborne=checkpoint->Height()>0;
    resolved=0;connected=interrupted=false;strikeLoss=strikeBlock=0;
  }
  Result Strike(const Sim& s,const Tape::Frame& event) {
    bool waiting=false;
    for(int i=0;i<2;++i) {
      const auto id=event.strikes[i].id;
      if(!id || (resolved&(1u<<i)))continue;
      for(const auto& hit:s.BellStrikes())if(hit.id==id) {
        resolved|=1u<<i;connected|=hit.connected;
        strikeLoss+=hit.taken;strikeBlock+=hit.blocked;
        if(hit.connected) {
          const float dist=Tape::Bell::Distance(hit.player,hit.origin);
          if(hit.ring && dist>=rpg::Enemy::shockInner && dist<=rpg::Enemy::shockOuter)impact=Hint::Ring;
          else if(impact==Hint::None)impact=Hint::Cone;
        }
      }
      if(resolved&(1u<<i))continue;
      const auto& foes=s.Enemies();
      if(std::any_of(foes.begin(),foes.end(),[&](const auto& e){return e.id==id && e.health>0 && e.windup>0;})) {
        waiting=true;continue;
      }
      interrupted=true;resolved|=1u<<i;
    }
    if(waiting)return Result::None;
    if(strikeLoss>0)return Result::Hit;
    if(connected)return strikeBlock>0?Result::Shielded:Result::Hit;
    return interrupted?Result::Interrupted:Result::Evaded;
  }
  Result Resolve(const Sim& s,const Tape::Frame& event) {
    const auto& g=s.Gate();
    const auto& b=g.bell;
    const auto& start=checkpoint->Gate().bell;
    if(g.phase==Tape::Phase::Boundary)return Result::Boundary;
    if(g.phase==Tape::Phase::Timeout)return Result::Timeout;
    if(s.Health()<=0)return Result::Defeat;
    bool complete=false;
    switch(event.moment) {
      case M::Strike:return Strike(s,event);
      case M::Return:complete=b.wave!=start.wave || b.revivals!=start.revivals;break;
      case M::Blast:complete=b.beat==Beat::Break || b.wave!=start.wave;break;
      case M::Prism:case M::Echo:complete=b.cycle!=start.cycle;break;
      case M::Counter:
        if(b.tolls[start.round].Returned())return Result::Clean;
        if(b.round!=start.round || (start.Crossfire() && b.plates) || g.Finished())return Result::Missed;
        return Result::None;
      case M::Wave:complete=b.Peal()?b.cycle!=start.cycle:
        (b.beat==Beat::Surge && b.crossed) || b.beat==Beat::Refuge;break;
      case M::Seal:complete=b.beat!=Beat::Refuge;break;
      default:return Result::Timeout;
    }
    if(!complete && !g.Finished())return Result::None;
    return b.errors>start.errors?Result::Missed:Result::Clean;
  }
  // Measure the failed check on the resolving tick. A shield can hide
  // all the damage, and the next arena phase may move the marker.
  void Explain(Drill& d,const Sim& s,M moment)const {
    using B=Tape::Bell;
    const auto& b=s.Gate().bell;
    const auto p=s.Player();
    if(d.verdict==Result::Hit || d.verdict==Result::Shielded){d.hint=impact;return;}
    if(d.verdict!=Result::Missed)return;
    switch(moment) {
      case M::Wave:
        d.hint=!airborne?Hint::NoJump:s.VerticalSpeed()>0?Hint::JumpEarlier:Hint::JumpLater;
        d.shortfall=B::jumpClearance-s.Height();break;
      case M::Seal:
        d.hint=Hint::OutsideSeal;
        d.shortfall=B::Distance(p,b.mark)-B::sanctuary;break;
      case M::Blast:
        if(b.shields==checkpoint->Gate().bell.shields){d.hint=Hint::MissedShell;break;}
        d.hint=Hint::InsideBlast;d.shortfall=B::blast-B::Distance(p,b.mark);break;
      case M::Prism:case M::Echo:
        if(b.Storm() && !b.OnSafeFloor(p)) {
          d.hint=b.round==1?Hint::TooFar:Hint::TooClose;
          d.shortfall=-B::RingMargin(p,b.round);
          break;
        }
        if(b.Peal() && b.last==B::Test::Both){d.hint=Hint::DoubleFault;break;}
        if(b.Peal() && b.last==B::Test::Grounded) {
          d.hint=!airborne?Hint::NoJump:s.VerticalSpeed()>0?Hint::JumpEarlier:Hint::JumpLater;
          d.shortfall=B::jumpClearance-s.Height();break;
        }
        if(!b.echo && !b.broken){d.hint=Hint::MissedCrystal;break;}
        d.hint=Hint::InBeam;
        d.shortfall=b.Crossfire()?B::Distance(p,B::DodgePoint(p,b.axis,b.Lanes(),0.f)):-b.Edge(p);
        break;
      default:break;
    }
  }
  void Observe(const Sim& s,ui::TrialReview& review) {
    auto& d=review.practice;
    d.usedTrail|=d.path;
    airborne|=s.Height()>0;
    const auto& g=s.Gate();
    const auto& origin=checkpoint->Gate();
    d.loss=g.taken-origin.taken;d.blocked=g.absorbed-origin.absorbed;d.elapsed=g.time-origin.time;
    const auto& event=review.Current()->frames[d.event];
    d.verdict=Resolve(s,event);
    const float extra=event.moment==M::Counter && origin.bell.Crossfire()?
      Tape::Bell::breaches[origin.bell.round]:4.f;
    if(d.verdict==Result::None && g.time>event.time+extra)d.verdict=Result::Timeout;
    if(d.verdict==Result::None)return;
    d.phase=Phase::Result;
    Explain(d,s,event.moment);
    if(checkpoint->Gate().bell.plates && (d.verdict==Result::Clean || d.verdict==Result::Evaded))
      review.transfer.Rehearse(g.bell,d.usedTrail);
    if(d.Passed())++d.clears;
  }
};
}
