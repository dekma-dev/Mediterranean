#pragma once
#include "game/AuthoredLocomotion.h"
#include "game/FootPlacement.h"
#include "game/PreviewMotion.h"
#include "game/ComboTimeline.h"
#include "game/HandPose.h"

namespace ui {
// A short, reproducible dressing-room take. Seeking rebuilds the cloth,
// hair and locomotion springs from the same starting conditions as playback.
// The camera orbits the subject, so inspection yaw is not a physical turn.
class StageMotion {
public:
  enum class Mode { Rest, Run, Dodge, Jump, Attack, Expression, Quick, Ward, Stagger, Chain };
  struct View {
    Mode mode=Mode::Rest;
    bool held=false;
    float phase=0,height=0,side=0;
    bool slow=false;
    float moment=0,reply=0;
    ComboTimeline sequence{};
    int MarkerCount()const{return mode==Mode::Chain?3:reply>0?2:1;}
    float Marker(int index)const{return mode==Mode::Chain?sequence.Marker(index):index==1?reply:moment;}
  };
  struct Trace {
    struct Point {DirectX::XMFLOAT3 root,tip;};
    std::array<Point,18> blade{};
    DirectX::XMFLOAT3 focus{};
  };
  const Trace& Release(unsigned beat)const{return release_.at(beat);}
  void Reset(){*this=StageMotion{};}
  bool Active()const{return view_.mode!=Mode::Rest;}
  View Snapshot()const{return view_;}
  const animation::Sample& Pose()const{return state_.pose;}
  void Start(Mode mode,rpg::ClassId id,bool armed,visual::BodyModel model=visual::BodyModel::Male,bool boots=true,bool shield=false) {
    Reset();view_.mode=mode;model_=model;boots_=boots;shield_=shield;
    if(Active()) {
      state_.authoredAge=.18f;
      if(mode==Mode::Chain) {
        view_.sequence.Start(id);
        view_.moment=view_.sequence.Marker(0);
      } else view_.moment=std::round(Moment(mode,id)*hz)/(Length()-1);
      if(mode==Mode::Ward && id==rpg::ClassId::Warrior && armed)
        view_.reply=std::round((answerStart+combat::Contact(false)/answerRate)*hz)/(Length()-1);
      Advance(id,armed);
    }
  }
  void Refit(rpg::ClassId id,bool armed,bool boots,bool shield) {
    if(!Active() || (boots==boots_ && shield==shield_))return;
    const auto saved=view_;
    const auto remainder=remainder_;
    Start(saved.mode,id,armed,model_,boots,shield);
    Seek(saved.phase,id,armed);
    view_.held=saved.held;view_.slow=saved.slow;remainder_=remainder;
  }
  void Slow(){if(Active())view_.slow=!view_.slow;}
  void Hold(){if(Active())view_.held=!view_.held;}
  void Seek(float phase,rpg::ClassId id,bool armed) {
    if(!Active() || !std::isfinite(phase))return;
    const int target=1+int(std::round((Length()-1)*std::clamp(phase,0.f,1.f)));
    if(target<tick_)Restart(id,armed);
    while(tick_<target)Advance(id,armed);
    remainder_=0;view_.held=true;
  }
  void Step(int direction,rpg::ClassId id,bool armed){Seek(view_.phase+float(direction)/(Length()-1),id,armed);}
  void Update(float dt,rpg::ClassId id,bool armed) {
    if(!Active() || view_.held || dt<=0 || !std::isfinite(dt))return;
    // Sample at the nearest tick. Float deltas at 144 Hz land just
    // below some boundaries even when elapsed time is an exact multiple.
    remainder_+=double(std::min(dt,.05f))*hz*(view_.slow?.25:1.);
    while(remainder_>=.5) {
      remainder_-=1;
      if(tick_==Length()) {
        const double left=remainder_;
        Restart(id,armed);remainder_=left;
      } else Advance(id,armed);
    }
  }
private:
  static constexpr int hz=ComboTimeline::frequency;
  int Length()const{return view_.mode==Mode::Chain?view_.sequence.length:288;}
  static constexpr float step=1.f/hz;
  int tick_=0;
  double remainder_=0;
  float previousForward_=0,previousSideSpeed_=0;
  View view_{};
  animation::State state_{};
  animation::HairMotion hair_{};
  facial::State face_{};
  animation::StageFootPlacement feet_{};
  float distance_=0;
  visual::BodyModel model_=visual::BodyModel::Male;
  bool boots_=true,shield_=false;
  std::array<Trace,3> release_{};

  static constexpr float answerStart=1.2f,answerRate=.5f;
  static constexpr float strikeStart=.28f,rate=.8f,reactStart=.35f;
  static float Moment(Mode mode,rpg::ClassId id) {
    const bool heavy=mode==Mode::Attack;
    switch(mode) {
    case Mode::Attack:case Mode::Quick:
      return strikeStart+(animation::RangedClass(id)?combat::StrokeStart(heavy):combat::Contact(heavy))/rate;
    case Mode::Jump:return .40f+motion::jumpSpeed/motion::gravity;
    case Mode::Dodge:return .49f;
    case Mode::Expression:return 1.62f;
    case Mode::Ward:case Mode::Stagger: {
      const int style=PreviewWeapon(id).style;
      if(style>=0) {
        const auto& clip=hero::Get(style,mode==Mode::Ward?hero::Action::Ward:hero::Action::Stagger);
        return reactStart+clip.Seconds()*clip.Marker(1);
      }
      break;
    }
    default:break;
    }
    return .9f;
  }
  void Restart(rpg::ClassId id,bool armed) {
    const bool slow=view_.slow;
    Start(view_.mode,id,armed,model_,boots_,shield_);
    view_.slow=slow;
  }
  void Advance(rpg::ClassId id,bool armed) {
    const float t=tick_*step;
    view_.phase=float(tick_)/(Length()-1);
    view_.sequence.tick=tick_++;
    float forward=0,lateral=0,vertical=0,impact=0,strike=-1;
    const auto smooth=animation::SmoothStep;
    bool heavy=view_.mode==Mode::Attack;
    int ability=heavy?1:0;
    float playbackRate=rate;
    auto& body=state_.pose;
    switch(view_.mode) {
    case Mode::Chain: {
      const auto& sequence=view_.sequence;
      const auto& beat=sequence.beats[sequence.Index()];
      heavy=beat.Heavy();ability=beat.ability;playbackRate=beat.rate;
      if(armed && sequence.tick>=beat.begin && sequence.tick<beat.end) {
        strike=beat.Time(sequence.tick);
        if(sequence.tick==beat.release)strike=combat::StrokeStart(heavy);
        if(sequence.tick==beat.hit)strike=combat::Contact(heavy);
      }
      break;
    }
    case Mode::Run:
      forward=6.2f*smooth((t-.12f)/.33f)*(1-smooth((t-1.53f)/.36f));
      break;
    case Mode::Dodge: {
      // Cut right, transfer weight to the outside leg, cross back and settle.
      const float side=.55f*(smooth((t-.14f)/.36f)-2*smooth((t-.67f)/.46f)+smooth((t-1.37f)/.36f));
      lateral=(side-view_.side)/step;
      view_.side=side;
      body.reaction=t<.77f?hero::Action::EvadeRight:hero::Action::EvadeLeft;
      body.reactionAge=(t<.77f?t-.055f:t-.77f)*1.31f;
      break;
    }
    case Mode::Jump: {
      constexpr float flight=2*motion::jumpSpeed/motion::gravity;
      const float age=t-.40f;
      if(age>=0 && age<flight) {
        vertical=motion::jumpSpeed-motion::gravity*age;
        view_.height=age*(motion::jumpSpeed-.5f*motion::gravity*age);
      } else {
        if(view_.height>0)impact=motion::jumpSpeed;
        view_.height=0;
      }
      break;
    }
    case Mode::Ward:case Mode::Stagger:
      body.reaction=view_.mode==Mode::Ward?hero::Action::Ward:hero::Action::Stagger;
      body.reactionAge=t-reactStart;
      if(view_.reply>0) {
        // A rehearsal has no simulation events. Derive its two decisions
        // from the scrub clock and feed the same pose graph as combat.
        const float age=t-view_.moment*(Length()-1)*step;
        body.clash.guard=smooth((age+.55f)/.39f)*(1-smooth(age/.24f));
        body.clash.blockAge=age>=0?std::min(1.f,age):1.f;
        const float swing=(t-answerStart)*answerRate;
        if(swing>=0 && swing<combat::Duration(false)) {
          strike=swing;
          playbackRate=answerRate;
        }
        body.clash.counter=strike;
      }
      break;
    case Mode::Quick:case Mode::Attack: {
      const float attack=(t-strikeStart)*rate;
      if(armed && attack>=0 && attack<combat::Duration(heavy))strike=attack;
      break;
    }
    default:break;
    }
    const float acceleration=(forward-previousForward_)/step;
    const float bank=std::clamp((lateral-previousSideSpeed_)/(step*52),-1.f,1.f);
    previousForward_=forward;previousSideSpeed_=lateral;
    const float speed=std::hypot(forward,lateral);
    const bool grounded=vertical<=0 && view_.height<=0;
    state_.Update(step,view_.height,vertical,speed*step,true,strike>=0?1.f:0.f,impact,0,acceleration);
    motion::Spring(body.bank,state_.bankVelocity,bank,18.f,step);
    state_.locomotion.Update(step,speed*step,speed>0?forward/speed:0,speed>0?lateral/speed:0,
                             0,grounded,vertical,view_.height,true,0);
    const PreviewWeapon rig(id);
    state_.actions.Update(step,id,strike,heavy,-1,true,false,false,false,-1,ability);
    body.action=state_.actions.pose;
    body.attackSeconds=animation::RangedClass(id)?-1:strike;body.heavyAttack=heavy;
    state_.SettleWeapon(step,true);
    rig.Advance(state_.authoredWeapon,step,strike,heavy,armed,playbackRate,ability);
    rig.Apply(body,state_.authoredWeapon,t,armed);
    animation::ApplyAuthoredLocomotion(state_,step,body.authoredEquipment);
    // Meet the same neutral carry on both sides of the replay seam.
    body.authoredClock=view_.phase*motion::tau/1.8f;
    body.authoredReady*=smooth(((Length()-1)*step-t)/.46f);
    if(view_.mode==Mode::Jump && t<.4f)
      body.landing=.56f*smooth((t-.11f)/.18f)*(1-smooth((t-.29f)/.11f));
    if(view_.mode==Mode::Expression) {
      // Eyes acquire first. The neck trails the gaze, followed by the mouth.
      const auto pulse=[&](float a,float b,float c,float d) {
        return smooth((t-a)/(b-a))*(1-smooth((t-c)/(d-c)));
      };
      const float attention=pulse(.02f,.21f,.65f,.93f)-pulse(1.16f,1.43f,1.72f,2.03f);
      face_.Update(step,{attention*.42f,-attention*.065f,attention*.20f,attention*.055f},
                   pulse(1.21f,1.45f,1.86f,2.09f),0,pulse(.18f,.42f,.83f,1.16f));
    } else face_.Update(step,{.07f*lateral,-.013f*vertical},strike>=0?1.f:speed*.08f,0,0);
    body.face=face_.pose;
    // Explicit expression inspection owns the eyes, including scrubbed poses.
    body.expressionMix=view_.mode==Mode::Expression?0.f:1.f;
    hair_.Update(step,body.action.yaw*.6f+body.strikeYaw*.45f,
                 speed,acceleration,vertical,body.landing,body.bank);
    body.hair=hair_.Pose();
    distance_+=forward*step;
    feet_.Update(step,{view_.side,distance_},0,grounded,true,body,model_,boots_);
    if(view_.mode==Mode::Chain && armed) {
      // Keep model-space sockets. A camera orbit must rotate the whole
      // trace, even while scrubbing backward with the take on hold.
      const auto& seq=view_.sequence;
      auto& record=release_[seq.Index()];
      const int age=seq.tick-seq.beats[seq.Index()].release;
      if(age==0 || (!seq.ranged && age>0 && age%2==0 && age/2<int(record.blade.size()))) {
        const auto pose=BuildCharacterPose(0,0,shield_,body,rig.form,model_);
        if(seq.ranged)record.focus=rig.bow?WeaponReleasePoint(pose,rig.form):SpellReleasePoint(pose,shield_);
        else record.blade[age/2]={pose.WeaponPoint(rpg::weaponTraceRoot),pose.WeaponPoint(rpg::WeaponTraceTip(rig.form))};
      }
    }
  }
};
}
