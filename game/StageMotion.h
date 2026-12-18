#pragma once
#include "game/AuthoredLocomotion.h"
#include "game/FootPlacement.h"
#include "game/PreviewMotion.h"

namespace ui {
// A short, reproducible dressing-room take. Seeking rebuilds the cloth,
// hair and locomotion springs from the same starting conditions as playback.
// The camera orbits the subject, so inspection yaw is not a physical turn.
class StageMotion {
public:
  enum class Mode { Rest, Run, Dodge, Jump, Attack, Expression };
  struct View {
    Mode mode=Mode::Rest;
    bool held=false;
    float phase=0,height=0,side=0;
  };
  void Reset(){*this=StageMotion{};}
  bool Active()const{return view_.mode!=Mode::Rest;}
  View Snapshot()const{return view_;}
  const animation::Sample& Pose()const{return state_.pose;}
  void Start(Mode mode,rpg::ClassId id,bool armed,visual::BodyModel model=visual::BodyModel::Male,bool boots=true) {
    Reset();view_.mode=mode;model_=model;boots_=boots;
    if(Active())Advance(id,armed);
  }
  void Hold(){if(Active())view_.held=!view_.held;}
  void Seek(float phase,rpg::ClassId id,bool armed) {
    if(!Active() || !std::isfinite(phase))return;
    const int target=1+int(std::round((ticks-1)*std::clamp(phase,0.f,1.f)));
    if(target<tick_)Start(view_.mode,id,armed,model_,boots_);
    while(tick_<target)Advance(id,armed);
    remainder_=0;view_.held=true;
  }
  void Step(int direction,rpg::ClassId id,bool armed){Seek(view_.phase+float(direction)/(ticks-1),id,armed);}
  void Update(float dt,rpg::ClassId id,bool armed) {
    if(!Active() || view_.held || dt<=0 || !std::isfinite(dt))return;
    // Sample at the nearest tick. Float deltas at 144 Hz land just
    // below some boundaries even when elapsed time is an exact multiple.
    remainder_+=double(std::min(dt,.05f))*hz;
    while(remainder_>=.5) {
      remainder_-=1;
      if(tick_==ticks) {
        const double left=remainder_;
        Start(view_.mode,id,armed,model_,boots_);remainder_=left;
      } else Advance(id,armed);
    }
  }
private:
  static constexpr int hz=120,ticks=288;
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
  bool boots_=true;

  void Advance(rpg::ClassId id,bool armed) {
    const float t=tick_*step;
    view_.phase=float(tick_)/(ticks-1);++tick_;
    float forward=0,lateral=0,vertical=0,impact=0,strike=-1;
    const auto smooth=animation::SmoothStep;
    switch(view_.mode) {
    case Mode::Run:
      forward=6.2f*smooth((t-.12f)/.33f)*(1-smooth((t-1.53f)/.36f));
      break;
    case Mode::Dodge: {
      // Cut right, transfer weight to the outside leg, cross back and settle.
      const float side=.55f*(smooth((t-.14f)/.36f)-2*smooth((t-.67f)/.46f)+smooth((t-1.37f)/.36f));
      lateral=(side-view_.side)/step;
      view_.side=side;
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
    case Mode::Attack: {
      const float attack=(t-.28f)*.8f;
      if(armed && attack>=0 && attack<combat::Duration(true))strike=attack;
      break;
    }
    default:break;
    }
    const float acceleration=(forward-previousForward_)/step;
    const float bank=std::clamp((lateral-previousSideSpeed_)/(step*52),-1.f,1.f);
    previousForward_=forward;previousSideSpeed_=lateral;
    auto& body=state_.pose;
    const float speed=std::hypot(forward,lateral);
    const bool grounded=vertical<=0 && view_.height<=0;
    state_.Update(step,view_.height,vertical,speed*step,true,strike>=0?1.f:0.f,impact,0,acceleration);
    motion::Spring(body.bank,state_.bankVelocity,bank,18.f,step);
    state_.locomotion.Update(step,speed*step,speed>0?forward/speed:0,speed>0?lateral/speed:0,
                             0,grounded,vertical,view_.height,true,0);
    const PreviewWeapon rig(id);
    state_.actions.Update(step,id,strike,true,-1,true,false,false,false,-1,1);
    body.action=state_.actions.pose;
    body.attackSeconds=animation::RangedClass(id)?-1:strike;body.heavyAttack=true;
    state_.SettleWeapon(step,true);
    rig.Advance(state_.authoredWeapon,step,strike,true,armed,.8f,1);
    rig.Apply(body,state_.authoredWeapon,t,armed);
    animation::ApplyAuthoredLocomotion(state_,step,body.authoredEquipment);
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
    hair_.Update(step,body.action.yaw*.6f+body.authoredStrike.torso.y*body.authoredStrikeWeight*.45f,
                 speed,acceleration,vertical,body.landing,body.bank);
    body.hair=hair_.Pose();
    distance_+=forward*step;
    feet_.Update(step,{view_.side,distance_},0,grounded,true,body,model_,boots_);
  }
};
}
