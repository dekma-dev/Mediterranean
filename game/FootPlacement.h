#pragma once
#include "game/Animation.h"
#include "game/WorldMap.h"
#include "game/GaitTiming.h"
#include "game/CharacterPose.h"
#include "game/ArmorPose.h"
#include "game/FootSurface.h"
#include <cstdint>
#include <optional>

namespace animation {
// Heightfield presentation controller. Contacts are stored in world space and
// only change during a step; turning the body does not rotate a planted boot.
// No raycasts, simulation writes, allocations or render-time updates.
// The editor follows the same support, heel-roll and recovery logic as
// the terrain solver, with a level floor and a virtual path under the feet.
template<bool levelFloor>
class FootSolver {
  void ResetLocal(rpg::Vec2 position,float yaw) {
    previous_=position; heading_=yaw; pending_=0; ready_=true;
    for (int i=0;i<2;++i) {
      feet_[i]={}; feet_[i].point=Neutral(position,yaw,i); feet_[i].point.yaw=yaw;
      feet_[i].goal=feet_[i].point;
    }
    next_=0;firstStep_=true;
    support_=supportVelocity_=0;
    pelvis_={};
    phaseReady_=false;shownPhase_=0;landingOffset_=0;landingAge_=1;
    brakeAge_=recentSpeed_=0;settled_=1;leadFoot_=-1;
  }
public:
  void Reset(rpg::Vec2 position,float yaw,visual::BodyModel model=visual::BodyModel::Male) {
    small_=model==visual::BodyModel::Female;
    const float scale=visual::ModelScale(model);
    ResetLocal({position.x/scale,position.z/scale},yaw);
  }
  std::optional<rpg::Vec2> Update(float dt,rpg::Vec2 position,float yaw,bool grounded,bool alive,Sample& sample,
              visual::BodyModel model=visual::BodyModel::Male,bool boots=true,bool shield=false) {
    std::optional<rpg::Vec2> footfall;
    sample.feetActive=false;
    sample.bootSweep={};sample.yoke={};
    if(!grounded || !alive || !ready_)sample.tassetSwing={};
    sample.pelvisStabilized=false;
    sample.support=0;
    if (!std::isfinite(dt) || dt<=0 || !std::isfinite(position.x) || !std::isfinite(position.z) || !std::isfinite(yaw)) return {};
    // Root travel, leg length, sole and height samples must share units.
    // The renderer scales the complete character around the world root.
    const float scale=visual::ModelScale(model);
    const float ground=levelFloor?0.f:rpg::WorldMap::Height(position)/scale;
    if(small_!=(model==visual::BodyModel::Female))Reset(position,yaw,model);
    position={position.x/scale,position.z/scale};
    dt=std::min(dt,.05f);
    landingAge_=std::min(1.f,landingAge_+dt);
    if(!alive){ResetLocal(position,yaw);ready_=false;sample.grade=sample.crossfall=0;return {};}
    // Average over the stance rather than polling a triangle normal at the
    // ankle. This keeps the shoulders quiet at a crest and during flight.
    float grade=0,crossfall=0;
    if constexpr(!levelFloor)if(grounded) {
      const auto slope=[&](float x,float z){
        const float a=rpg::WorldMap::Height({scale*position.x+x,scale*position.z+z});
        const float b=rpg::WorldMap::Height({scale*position.x-x,scale*position.z-z});
        return std::atan((a-b)/.84f);
      };
      const float x=.42f*std::sin(yaw),z=.42f*std::cos(yaw);
      grade=slope(x,z);crossfall=slope(z,-x);
    }
    const bool relocated=std::hypot(position.x-previous_.x,position.z-previous_.z)>.85f/scale;
    if(relocated)sample.tassetSwing={};
    sample.grade=relocated?grade:motion::Ease(Signed(sample.grade),grade,13,dt);
    sample.crossfall=relocated?crossfall:motion::Ease(Signed(sample.crossfall),crossfall,13,dt);
    const auto form=sample.authoredEquipment==playerclips::Equipment::Staff?rpg::WeaponForm::AstralStaff:
        sample.authoredEquipment==playerclips::Equipment::Bow?rpg::WeaponForm::Handbow:rpg::WeaponForm::Blade;
    if(!grounded){
      // Release support immediately, but retain the departing gait phase while
      // the airborne layer blends in. Resetting it changed the arms by almost
      // half a cycle on the very first airborne frame.
      if(sample.authoredGait&&phaseReady_){phase_=shownPhase_;pending_=0;Retime(sample,phase_,landingOffset_,SmoothStep(landingAge_/.18f));}
      // Ground contacts are gone, but the yoke still rides the shoulders.
      // Retain pin velocity through take-off, flight and the first landing.
      if(!relocated && sample.authoredGait)
        FitYoke(sample,BuildCharacterPose(0,0,shield,sample,form,model));
      previous_=position;heading_=yaw;ready_=false;return {};
    }
    if(!ready_){
      const bool retained=phaseReady_;const float phase=phase_;
      ResetLocal(position,yaw);
      phaseReady_=retained;phase_=shownPhase_=phase;
      if(retained&&sample.authoredGait){
        // Resume on a contact, not in the middle of two recovering legs. The
        // upper body crossfades between the two phases instead of reversing
        // or snapping its arms when the feet establish the landing support.
        const float contact=std::ceil(phase*2-1e-6f)*.5f;
        landingOffset_=std::max(0.f,contact-phase);landingAge_=0;
        phase_=shownPhase_=contact-std::floor(contact);
      }
    } else if(relocated)ResetLocal(position,yaw);
    const rpg::Vec2 start=previous_,velocity{(position.x-start.x)/dt,(position.z-start.z)/dt};
    const float startYaw=heading_,turn=motion::AngleDelta(startYaw,yaw);
    // Fixed contact decisions avoid different left/right step ordering at
    // different frame rates. Interpolate the actor path at each 240 Hz tick;
    // Contact decisions stay fixed; swing poses below extrapolate the remainder
    // so high-refresh rendering does not staircase at this decision frequency.
    constexpr float interval=1.f/240;
    const int steps=int((pending_+dt+1e-7f)/interval);
    // Only committed changes of support may produce audio. Drawing a
    // predicted pose between two ticks must never consume the next strike.
    const bool swinging[]={feet_[0].Stepping(),feet_[1].Stepping()};
    for (int step=0;step<steps;++step) {
      const float t=std::clamp((interval-pending_+step*interval)/dt,0.f,1.f);
      Tick(interval,{start.x+(position.x-start.x)*t,start.z+(position.z-start.z)*t},startYaw+turn*t,velocity,sample);
    }
    pending_=std::max(0.f,pending_+dt-steps*interval);
    previous_=position; heading_=yaw;
    sample.feetActive=true;
    sample.baseSettled=SmoothStep(settled_);
    const float c=std::cos(yaw),s=std::sin(yaw);
    std::array<Foot,2> visible{};
    std::array<float,2> mobility{};
    std::array<float,2> reachWeight{};
    IncomingPlants landing{};
    // Let the pelvis accept a running step progressively from the
    // beginning of shin extension. Keep the final point fixed.
    const float approach=.12f+.102f*Unit(sample.gaitWeights[0])*Unit(sample.runBlend)+.16f*std::abs(Hill(sample));
    const float speed=std::hypot(velocity.x,velocity.z);
    const float displayPeriod=sample.authoredGait && pending_>0 && (speed>.1f || Recovering())?
      SupportPeriod(sample,speed,speed<=.1f?brakeAge_+pending_:0.f):0.f;
    for(int i=0;i<2;++i){
      auto step=feet_[i];
      if(step.Stepping()&&pending_>0) {
        // A display sample may already be past touchdown even though the
        // next support decision has not yet been committed.
        // The step duration is in source time. During a sudden stop its
        // clock may run much faster than real time. Extrapolate the same
        // phase as TickAuthored, or every fourth millisecond the pelvis
        // catches up to an ankle that has barely moved on screen.
        const float rate=displayPeriod>0 && step.sourcePhase>=0?
          step.duration/(displayPeriod*std::max(.001f,1-step.sourcePhase)):1.f;
        const float moving=std::clamp((step.duration-step.age)/rate,0.f,pending_);
        step.age+=moving*(rate-1);
        const float held=pending_-moving;
        AdvanceSwing(step,i,moving,{position.x-held*velocity.x,position.z-held*velocity.z},
                     yaw-held*turn/dt,velocity,sample);
      }
      visible[i]=step.point;
      const float recovery=step.Stepping()?Unit(step.age/std::max(.001f,step.duration)):0;
      sample.soles[i]=surface::Fit<levelFloor>(visible[i],step.from,step.goal,recovery,model,boots);
      mobility[i]=step.Stepping()?SmoothStep(recovery/.4f)*(1-SmoothStep(recovery)):0;
      // A short lunge/recovery may only last eight display frames. Plan
      // the weight shift against its final support plane while this ankle
      // is still in the air, especially when stepping down a bank.
      const bool settling=step.sourcePhase<0;
      if(sample.authoredGait&&step.Stepping()&&settling&&speed<.5f) {
        auto plant=step;
        PivotSole(plant,plant.goal.pitch);
        surface::Fit<levelFloor>(plant.point,step.from,step.goal,1,model,boots);
        const float dx=plant.point.x-position.x,dz=plant.point.z-position.z;
        landing[i].ankle={c*dx-s*dz,plant.point.y-ground,s*dx+c*dz};
        landing[i].load=SmoothStep((recovery-.08f)/.85f)*(1-SmoothStep(speed/.5f));
      }
      const float turnAway=Unit(sample.gaitWeights[1]+sample.gaitWeights[2]+sample.gaitWeights[3]);
      const float accept=settling?.56f:approach+.184f*turnAway;
      // A pad has finite width. Transfer its last support over the roll
      // instead of switching the entire leg to free IK at one instant.
      const float release=SmoothStep(step.age/.074f);
      const float catchLoad=SmoothStep((recovery-1+accept)/accept);
      reachWeight[i]=!sample.authoredGait||!step.Stepping()?1.f:1-release*(1-catchLoad);
    }
    if(sample.authoredGait){
      // The lateral recovery path must pass beside the supporting leg. At
      // full strafe speed, independent endpoint interpolation sent the legs
      // through each other. Move only recovering feet; support stays anchored.
      const float track=yaw+TravelHeading(sample.gaitWeights,sample.runBlend);
      const float tc=std::cos(track),ts=std::sin(track);
      const float gap=tc*(visible[1].x-visible[0].x)-ts*(visible[1].z-visible[0].z);
      const float overlap=std::max(0.f,.14f-gap);
      const float correction=overlap*overlap/(overlap+.025f);
      const float free=mobility[0]+mobility[1];
      if(free>.000001f)for(int i=0;i<2;++i)if(mobility[i]>0){
        const float shift=(i?1.f:-1.f)*correction*mobility[i]/free;
        visible[i].x+=tc*shift;visible[i].z-=ts*shift;
        // Keep the same clearance when lateral separation moves a free
        // foot up a bank. A planted foot never enters this branch.
        if constexpr(!levelFloor) {
          const auto at=[&](float x,float z){return rpg::WorldMap::Height({x*scale,z*scale})/scale;};
          const auto& p=visible[i];
          visible[i].y+=at(p.x,p.z)-at(p.x-tc*shift,p.z+ts*shift);
        }
      }
    }
    for (int i=0;i<2;++i) {
      const auto& p=visible[i];
      const float dx=p.x-position.x,dz=p.z-position.z;
      sample.feet[i]={c*dx-s*dz,p.y-ground,s*dx+c*dz,motion::AngleDelta(yaw,p.yaw)};
      sample.feet[i].pitch=p.pitch;
      sample.feetReachWeight[i]=reachWeight[i];
      if constexpr(!levelFloor)if(swinging[i] && !feet_[i].Stepping() && !footfall) {
        using namespace DirectX;
        // A walking heel reaches the ground first. Faster, flat landings
        // meet the ground at the ball of the foot. Sample the loaded pad.
        const float z=p.pitch<0?(small_?-.107f:-.115f):.09f;
        const auto pad=sample.soles[i].Bend({0,-visual::Sole::ankle,z});
        const auto v=XMVector3TransformNormal(XMLoadFloat3(&pad),sample.soles[i].Frame(p.pitch,p.yaw));
        footfall=rpg::Vec2{scale*(p.x+XMVectorGetX(v)),scale*(p.z+XMVectorGetZ(v))};
      }
    }
    auto support=support_,supportVelocity=supportVelocity_;
    motion::Spring(support,supportVelocity,std::clamp((visible[0].y-visible[1].y)/.10f,-1.f,1.f),20.f,pending_);
    sample.support=support;
    if(sample.authoredGait) {
      // The authored controller advances one clock for both legs and the
      // torso. Recovering phase from only the left contact made the clock
      // accelerate through stance and even run backwards after landing.
      if(phaseReady_){
        const float next=phase_+(displayPeriod>0?pending_/displayPeriod:0);
        shownPhase_+=std::max(0.f,std::remainder(next-shownPhase_,1.f));
        shownPhase_-=std::floor(shownPhase_);Retime(sample,shownPhase_,landingOffset_,SmoothStep(landingAge_/.18f));
      }
      const auto solved=pelvis_.Advance(sample,shield,form,model,dt,landing);
      for(int side=0;side<2;++side) {
        sample.tassetSwing[side].Advance(armor::ThighLift(solved,side),dt);
        // Sample the rear welt, which sweeps behind the boot shaft
        // as the toes point down. The ground pivot uses the same heel.
        const auto heel=solved.FootPoint(side,{0,-visual::Sole::ankle,small_?-.107f:-.115f});
        // Only the lifted heel can feed the lower fold, never a planted toe.
        const float lift=SmoothStep((heel.y-solved.bodyLift-.135f)/.21f);
        const float offset=std::abs(heel.x-solved.bodyShift-(side?.15f:-.15f));
        const float track=1-SmoothStep((offset-.06f)/.19f);
        sample.bootSweep[side]=lift*track*std::clamp(solved.bodyForward-heel.z-.285f,0.f,.355f);
      }
      if(!relocated)FitYoke(sample,solved);
    }
    return footfall;
  }
  bool Planted(int side) const { return ready_ && !feet_[side].Stepping(); }
private:
  void FitYoke(Sample& sample,const CharacterPose& solved) const {
    const auto pin=solved.UpperPoint({0,1.49f,small_?-.105f:-.117f});
    sample.yoke={{pin.x,pin.y,pin.z},
                 solved.upperPitch,solved.upperYaw,solved.upperRoll,true};
    // Use the same boot pivot, radius and collar rotation as the
    // per-vertex clearance pass. Momentum survives the instant the
    // boot leaves the cloth, even if it crossed the centre seam.
    using namespace DirectX;
    const auto local=XMMatrixTranspose(XMMatrixRotationRollPitchYaw(
      solved.upperPitch+.068f,solved.upperYaw,solved.upperRoll));
    for(int side=0;side<2;++side) {
      const auto heel=solved.FootPoint(side,{0,-.102f,-.060f});
      const auto relative=[&](const XMFLOAT3& point) {
        XMFLOAT3 p;
        XMStoreFloat3(&p,XMVector3TransformNormal(XMVectorSubtract(XMLoadFloat3(&point),XMLoadFloat3(&pin)),local));
        return ClothPoint{p.x,p.y,p.z};
      };
      sample.yoke.heels[side]=relative(heel);
      sample.yoke.hips[side]=relative(solved.legs[side].root);
      sample.yoke.knees[side]=relative(solved.legs[side].joint);
      sample.yoke.ankles[side]=relative(solved.legs[side].end);
      sample.yoke.shoulders[side]=relative(solved.arms[side].root);
      sample.yoke.elbows[side]=relative(solved.arms[side].joint);
      sample.yoke.wrists[side]=relative(solved.arms[side].end);
    }
    sample.yoke.heelTrack=true;
    sample.yoke.thighTrack=true;
    sample.yoke.shinTrack=true;
    sample.yoke.armTrack=true;
    sample.yoke.forearmTrack=true;
  }
  static void Retime(Sample& sample,float phase,float offset=0,float landingBlend=1){
    const auto old=playerclips::Locomotion(sample.gaitWeights,sample.runBlend,sample.authoredPhase,sample.authoredEquipment);
    auto corrected=playerclips::Locomotion(sample.gaitWeights,sample.runBlend,phase,sample.authoredEquipment);
    if(landingBlend<1)corrected=playerclips::Blend(
      playerclips::Locomotion(sample.gaitWeights,sample.runBlend,phase-offset,sample.authoredEquipment),corrected,landingBlend);
    // Keep the additive start/stop deviation; replace only the looping layer.
    corrected.hip+=sample.authoredMotion.hip-old.hip;
    corrected.torso.x+=sample.authoredMotion.torso.x-old.torso.x;
    corrected.torso.z+=sample.authoredMotion.torso.z-old.torso.z;
    for(unsigned i=0;i<2;++i){
      corrected.hands[i].x+=sample.authoredMotion.hands[i].x-old.hands[i].x;
      corrected.hands[i].y+=sample.authoredMotion.hands[i].y-old.hands[i].y;
      corrected.hands[i].z+=sample.authoredMotion.hands[i].z-old.hands[i].z;
    }
    sample.authoredPhase=phase;sample.authoredMotion=corrected;
  }
  struct Step {
    Foot point,from,goal;
    rpg::Vec2 root{},velocity{};
    // A positive duration is the entire swing lifetime. A planted foot has no swing.
    float age=0,duration=0;
    // The authored arc derives its lift from the speed at toe release.
    // A placement step (negative sourcePhase) stores its height instead.
    union { float takeoffSpeed=0; float lift; };
    float sourcePhase=0;
    bool Stepping() const { return duration>0; }
  };
  std::array<Step,2> feet_{};
  rpg::Vec2 previous_{};
  float heading_=0,pending_=0;
  float support_=0,supportVelocity_=0;
  PelvisSpring pelvis_{};
  float phase_=0,shownPhase_=0;
  float landingOffset_=0,landingAge_=1;
  float brakeAge_=0,recentSpeed_=0,settled_=1;
  std::int8_t leadFoot_=-1,next_=0;
  bool phaseReady_=false;
  bool ready_=false;
  bool firstStep_=true,small_=false;
  static Foot Neutral(rpg::Vec2 position,float yaw,int side,float width=CharacterPose::standingHalfWidth) {
    const float offset=side==0?-width:width;
    const float x=position.x+std::cos(yaw)*offset,z=position.z-std::sin(yaw)*offset;
    return {x,.17f,z,yaw};
  }
  static float TravelWidth(const Sample& sample) {
    // Keep separate boot lanes while reducing the wide standing stance.
    // Strafing retains its existing lateral clearance.
    return .145f-(.040f+.020f*Unit(sample.runBlend))*Unit(sample.gaitWeights[0]);
  }
  // An authored lunge is a landing request, never a translation of a
  // supporting boot. Keep whichever leg already leads a braking stride.
  // At rest the sword side steps into the line of the cut.
  Foot Stance(rpg::Vec2 position,float yaw,int i,float width,const Sample& sample)const {
    auto target=Neutral(position,yaw,i,width);
    if(leadFoot_<0)return target;
    const float forward=i==leadFoot_?(sample.authoredStrikeHeavy?.235f:.165f):
      (sample.authoredStrikeHeavy?-.148f:-.104f);
    // An open rear toe braces the hip. Turn it only while airborne, about
    // the ankle, and let the contact own that angle until release.
    if(i!=leadFoot_)target.yaw+=(i?1.f:-1.f)*(sample.authoredStrikeHeavy?.38f:.26f);
    const float outside=(i?1.f:-1.f)*.022f;
    target.x+=std::sin(yaw)*forward+std::cos(yaw)*outside;
    target.z+=std::cos(yaw)*forward-std::sin(yaw)*outside;
    return target;
  }
  static float ContactLead(const Sample& sample) {
    // Fast forward travel lands close to the centre of mass. Extending the
    // recovery to the walking lead held the pelvis below its authored height.
    return .58f-.16f*Unit(sample.runBlend)*Unit(sample.gaitWeights[0]);
  }
  static float SoleHeight(float pitch) {
    return .17f*std::cos(pitch)+(pitch<0?.115f:.185f)*std::abs(std::sin(pitch));
  }
  static float HeelLanding(const Sample& sample) {
    if(!sample.authoredGait)return 0;
    float amount=0;for(float w:sample.gaitWeights)amount+=Unit(w);
    return -.15f*(1-Unit(sample.runBlend))*Unit(sample.gaitWeights[0])/
      std::max(.001f,amount)*Unit(amount/.3f);
  }
  static void PivotSole(Step& foot,float pitch) {
    const float pivot=pitch<0?-.115f:.185f,s=std::sin(pitch),c=std::cos(pitch);
    const float dz=pivot*(1-c)+.17f*s;
    foot.point=foot.goal;foot.point.pitch=pitch;
    foot.point.x+=std::sin(foot.goal.yaw)*dz;foot.point.z+=std::cos(foot.goal.yaw)*dz;
    foot.point.y+=pivot*s-.17f*(1-c);
  }
  static float AuthoredDuty(const Sample& sample) {
    const auto& tracks=playerclips::Collection();
    float duty=0,total=0;const float run=Unit(sample.runBlend);
    for(unsigned d=0;d<4;++d){
      const float w=Unit(sample.gaitWeights[d]);
      const float walkDuty=tracks[unsigned(playerclips::Clip::WalkForward)+d].stance;
      const float runDuty=tracks[unsigned(playerclips::Clip::RunForward)+d].stance;
      duty+=w*(walkDuty+(runDuty-walkDuty)*run);total+=w;
    }
    return total>.0001f?duty/total:tracks[unsigned(playerclips::Clip::WalkForward)].stance;
  }
  // Grade along travel, even when strafing with the chest facing a target.
  // Shorter steps and an earlier rear-foot release reduce the drop needed
  // to reach the downhill foot. Simulation displacement stays unchanged.
  static float Hill(const Sample& sample) {
    if(!sample.authoredGait)return 0;
    const auto& w=sample.gaitWeights;
    return std::clamp((sample.grade*(w[0]-w[1])+sample.crossfall*(w[3]-w[2]))/.445f,-1.f,1.f);
  }
  static float CyclePeriod(const Sample& sample,float speed) {
    // When shuffling in guard the trailing hip cannot cross the planted
    // ankle by half a walking stride. Shorten both the catch prediction
    // and the cycle, including the first lead step out of a stationary cut.
    const float period=TravelGait(speed).period;
    const auto& w=sample.gaitWeights;
    const float lateral=std::abs(w[3]-w[2])/std::max(.0001f,w[0]+w[1]+w[2]+w[3]);
    const float shuffle=SmoothStep((lateral-.36f)/.53f)*(1-SmoothStep((speed-1.15f)/1.05f));
    const float cadence=period-shuffle*std::max(0.f,period-.768f);
    return cadence*(1-(.23f-.12f*Unit(sample.runBlend))*std::abs(Hill(sample)));
  }
  static float LandingTime(const Sample& sample,float speed,float period,float duty) {
    const float hill=Hill(sample);
    const float lead=.35f-.017f*Unit(sample.runBlend)*Unit(sample.gaitWeights[0])+hill*(hill>0?.14f:.09f);
    // A blended jog can combine the long stride of a run with the long
    // stance of a walk. Limit the forward plant in body metres or the heel
    // lands beyond release reach and immediately starts a second swing.
    // At running speed the shin retracts underneath the athlete.
    // Planting at walking reach forced full extension before contact
    // and a dip through both shoulder sockets on every second step.
    const float run=Unit(sample.gaitWeights[0])*SmoothStep((speed-2.35f)/1.65f);
    const float reach=.33f-(.098f-.058f*SmoothStep((speed-4.f)/1.2f))*run+hill*(hill>0?.025f:.10f);
    const float across=Unit(sample.gaitWeights[2]+sample.gaitWeights[3]);
    const float centre=across*SmoothStep((speed-1.45f)/1.20f)*(1-SmoothStep((speed-4.75f)/1.10f));
    return std::min(period*duty*lead,(reach-.154f*centre)/std::max(.1f,speed));
  }
  void AdvanceSwing(Step& foot,int i,float dt,rpg::Vec2 position,float yaw,rpg::Vec2 velocity,const Sample& sample) {
    foot.age=std::min(foot.duration,foot.age+dt);
    const float width=TravelWidth(sample);
    const float trackYaw=yaw+(sample.authoredGait?TravelHeading(sample.gaitWeights,sample.runBlend):0);
    auto desired=Stance(position,trackYaw,i,width,sample);
    // A travelling lead leg already has the forward landing prediction.
    // The full lunge offset is for a fresh step out of a standing guard.
    if(leadFoot_==i && foot.sourcePhase>=0)
      desired=Neutral(position,trackYaw,i,width+.022f);
    // Carry the landing prediction through abrupt input changes. A raw zero
    // velocity removed the entire lead inside one render extrapolation and
    // could move a recovering ankle several centimetres in a millisecond.
    foot.velocity.x=motion::Ease(foot.velocity.x,velocity.x,18,dt);
    foot.velocity.z=motion::Ease(foot.velocity.z,velocity.z,18,dt);
    const float speed=std::hypot(foot.velocity.x,foot.velocity.z);
    const float lead=sample.authoredGait?LandingTime(sample,speed,CyclePeriod(sample,speed),AuthoredDuty(sample)):
      ContactLead(sample)*TravelGait(speed).reach/std::max(speed,.7f);
    // With the front foot already taking the cut, the trailing foot lands
    // behind the pelvis. A coast prediction carries it through that support.
    const bool brace=leadFoot_>=0 && leadFoot_!=i;
    const float prediction=brace?lead*SmoothStep((speed-.38f)/2.65f):lead;
    desired.x+=foot.velocity.x*prediction;
    desired.z+=foot.velocity.z*prediction;
    auto goalVelocity=velocity;
    const auto& other=feet_[1-i];
    const float supportWeight=other.Stepping()?1-SmoothStep(other.age/.12f):1;
    if(sample.authoredGait&&supportWeight>0){
      const auto& support=other.Stepping()?other.from:other.point;
      const float c=std::cos(trackYaw),s=std::sin(trackYaw),side=i?1.f:-1.f;
      const float separation=side*(c*(desired.x-support.x)-s*(desired.z-support.z));
      if(separation<.14f){
        const float shift=side*(.14f-separation)*supportWeight;
        desired.x+=c*shift;desired.z-=s*shift;
        // This bound belongs to a stationary support anchor. Feeding actor
        // velocity into it would push the landing goal through the other foot.
        const float across=c*goalVelocity.x-s*goalVelocity.z;
        goalVelocity.x-=c*across*supportWeight;goalVelocity.z+=s*across*supportWeight;
      }
    }
    // Feed forward actor travel; otherwise a 24 Hz position filter lands the
    // foot almost 30 cm behind its intended contact at sprint speed.
    foot.goal.x=motion::Ease(foot.goal.x+goalVelocity.x*dt,desired.x,24,dt);
    foot.goal.z=motion::Ease(foot.goal.z+goalVelocity.z*dt,desired.z,24,dt);
    foot.goal.y=.17f;
    foot.goal.yaw=motion::FollowAngle(foot.goal.yaw,desired.yaw,24,dt);
    foot.goal.pitch=motion::Ease(foot.goal.pitch,HeelLanding(sample),16,dt);
    const float t=foot.age/foot.duration;
    // Recover relative to the moving pelvis. World-space interpolation between
    // a fixed takeoff and a moving goal left the foot far behind the body.
    // Matching -actor velocity at both relative endpoints gives stationary
    // world-space takeoff/contact, with retraction before the landing.
    const bool fullStride=sample.authoredGait&&foot.sourcePhase>=0;
    const float u=fullStride?playerclips::SwingProgress(sample.gaitWeights,sample.runBlend,i,t):t*t*(3-2*t);
    // On a forward run the heel folds up behind the thigh and stays under
    // the knee until late recovery. Keep both value and slope at touchdown.
    // Braking changes the landing goal, but the heel must finish the
    // arc launched at toe-off. Transfer back to live speed on extension.
    const float carried=fullStride?std::max(speed,foot.takeoffSpeed*(1-SmoothStep((t-.44f)/.45f))):speed;
    const float running=fullStride?SmoothStep(sample.runBlend/.80f)*Unit(sample.gaitWeights[0])*
      SmoothStep((carried-1.85f)/2.05f):0.f;
    const float arch=16*t*t*(1-t)*(1-t);
    // Draw the heel towards the seat while the thigh comes through.
    // Use a bell with a flat slope at each end so neither pad pivot nor
    // heel approach is displaced. A quick jog needs less lift than a sprint.
    const float pace=SmoothStep((carried-3.25f)/3.25f);
    const float recovery=running*arch*std::exp(-11.f*(t-.324f)*(t-.324f));
    // The feet pass in depth during a strafe. Pick the free heel up
    // as it passes the supporting calf. The squared arch has no velocity
    // or acceleration at either end, including a release on a reversal.
    const float lateralPass=fullStride?SmoothStep((foot.takeoffSpeed-1.42f)/1.92f)*
      Unit(sample.gaitWeights[2]+sample.gaitWeights[3])*arch*arch:0.f;
    const float fold=running*arch*std::exp(-18.f*(t-.19f)*(t-.19f));
    // Endpoint velocity compensation belongs near release and touchdown.
    // Applying a stride-long tangent throughout recovery swept the ankle far
    // behind its reach sphere and drove the pelvis into a permanent crouch.
    // Keep the walk and side steps on their recorded approach.
    const float remaining=1-t;
    const float landing=t*std::exp(-remaining/.075f);
    const float tangent=foot.duration*remaining*
      (-t*std::exp(-t/(.075f+.023f*running))+landing);
    float height=(foot.sourcePhase<0?foot.lift:.10f)*arch;
    if(fullStride) {
      float amount=0;for(float w:sample.gaitWeights)amount+=Unit(w);
      // Sample the imported recovery shape inside the accepted step interval.
      height=height*(1-Unit(amount))+playerclips::SwingHeight(sample.gaitWeights,sample.runBlend,i,t);
      if(running>0) {
        // The calf folds once after toe release. Keep the foot falling
        // as the shin comes forward. Piecewise maxima of the toe rocker
        // and the imported ankle lift produced a second upward kick.
        const auto ease=[](float q) {
          q=Unit(q);return q*q*q*(10+q*(6*q-15));
        };
        const float foldTime=t/.131f;
        const float rise=1-std::exp(-foldTime*foldTime);
        const float fall=.445f*ease((t-.145f)/.625f)+.555f*ease((t-.636f)/.364f);
        const float level=foot.from.y+(foot.goal.y-foot.from.y)*u;
        // Fit clearance to the measured pivot height, including a slope.
        const float apex=.365f+.056f*Unit(sample.runBlend)+.25f*std::clamp(foot.from.y-.214f,-.04f,.04f);
        const float freeHeight=std::max(0.f,apex-level)*rise*(1-fall);
        const float drive=SmoothStep((carried-5.94f)/1.06f);
        height+=(freeHeight-height)*running+(.009f+.176f*drive)*recovery;
      }
    }
    foot.point={foot.from.x+(position.x-foot.root.x)*(1-u)+(foot.goal.x-foot.from.x)*u+foot.velocity.x*tangent,
      foot.from.y+(foot.goal.y-foot.from.y)*u+height+.082f*lateralPass,
      foot.from.z+(position.z-foot.root.z)*(1-u)+(foot.goal.z-foot.from.z)*u+foot.velocity.z*tangent,
      foot.from.yaw+motion::AngleDelta(foot.from.yaw,foot.goal.yaw)*u};
    // Let the knee pass first. Unfold the shin as the foot approaches
    // the next landing, with zero displacement and velocity at contact.
    // Let the trailing thigh finish its extension behind the pelvis.
    // The foot rolls up while the knee is still travelling back. Ease
    // out as the recovering foot folds underneath the advancing thigh.
    const float trail=running*(.104f+.041f*SmoothStep((speed-4.f)/2.f))*
      SmoothStep(t/.246f)*(1-SmoothStep((t-.196f)/.315f));
    const float tuck=trail+running*arch*SmoothStep((t-.24f)/.28f)*
      (.086f+.053f*SmoothStep((t-.34f)/.23f))*(1-.58f*SmoothStep((t-.47f)/.34f));
    foot.point.x-=std::sin(trackYaw)*tuck;
    foot.point.z-=std::cos(trackYaw)*tuck;
    if(running>0) {
      // Unfold from the knee in one sweep. Match the moving target's
      // speed at contact so the planted sole arrives at rest in world
      // space. Only replace travel along the track, preserving lateral
      // clearance and the actual landing goal on turns and slopes.
      const float fx=std::sin(trackYaw),fz=std::cos(trackYaw);
      const float ahead=fx*foot.velocity.x+fz*foot.velocity.z;
      const float toGoal=fx*(foot.goal.x-foot.point.x)+fz*(foot.goal.z-foot.point.z);
      const float blend=running*SmoothStep((t-.29f)/.27f)*SmoothStep(ahead/3.5f);
      const float sweep=std::min(3.55f,ahead*foot.duration);
      const float easeOut=remaining/.158f;
      // Begin pulling the shin back earlier. The pad meets the ground
      // with the negative of root velocity, without reaching the knee
      // limit before the heel has come down.
      const float check=remaining/.086f;
      const float extend=sweep*remaining*std::exp(-easeOut)*(1+easeOut)/
        (1+(.54f+.12f*SmoothStep((speed-4.f)/1.2f))*check*check);
      const float lag=.153f*sweep*SmoothStep(remaining/.82f);
      // The hamstrings brake the shin before the leg reaches full
      // extension. Leave position, velocity and acceleration unchanged
      // at touchdown. A long reach otherwise yanks the hip and sword
      // hand down together just as the weight transfers to the heel.
      const float catchTime=remaining/.108f;
      const float retract=.008f*sweep*catchTime*catchTime*catchTime*std::exp(3*(1-catchTime));
      // Carry the heel high enough to keep a little flexion while the
      // knee brakes. Ease the sole down without another horizontal tug
      // just before the plant. Height and slope vanish at touchdown.
      const float brakeTime=remaining/.070f;
      const float absorb=brakeTime*brakeTime*std::exp(2*(1-brakeTime))*
        SmoothStep((speed-3.45f)/2.45f);
      foot.point.y+=blend*.043f*absorb;
      // Let the knee carry the ankle forward, rather than parking it
      // under the pelvis halfway through the swing. Join the recorded
      // takeoff and the braked approach at their original velocities.
      const float through=SmoothStep((t-.105f)/.235f)*(1-SmoothStep((t-.61f)/.225f));
      const float path=(.41f+.055f*pace)*std::sin(3.44f*(t-.608f));
      const float along=fx*(foot.point.x-position.x)+fz*(foot.point.z-position.z);
      const float stride=blend*(toGoal+extend-lag-retract);
      const float glide=(path-along-stride)*through*running*SmoothStep(carried/3.5f);
      foot.point.x+=fx*(stride+glide);
      foot.point.z+=fz*(stride+glide);
    }
    // Toe clearance through recovery, followed by a restrained heel approach.
    // The outgoing pitch blends into the next heel approach below.
    foot.point.pitch=fullStride?playerclips::SwingPitch(sample.gaitWeights,sample.runBlend,i,t,foot.from.pitch):
      foot.from.pitch*(1-u)+(sample.authoredGait?.09f:.24f)*std::sin(t*motion::tau)*std::sin(t*motion::tau*.5f);
    // Dorsiflex as the shank unfolds. The captured pitch returned to
    // neutral while the heel was still rising behind the knee.
    const float follow=SmoothStep((t-.195f)/.24f)*(1-SmoothStep((t-.416f)/.31f));
    foot.point.pitch+=running*.264f*follow+(.108f+.157f*pace)*recovery+.218f*lateralPass;
    foot.point.pitch+=(.205f-.125f*SmoothStep((foot.from.pitch-.90f)/.18f))*fold;
    // The toe has zero world velocity at push-off, but the ankle is
    // rotating around it. Carry that tangent through the first part of
    // swing. Previously the ankle stopped with the toe for one frame
    // and the knee had to reverse abruptly to catch up.
    const float liftTime=t*foot.duration;
    const float release=1-SmoothStep(liftTime/.128f);
    const float heelRate=std::clamp((1.08f+.15f*SmoothStep((speed-4.f)/1.75f)-foot.from.pitch)*29.f,0.f,6.f);
    const float turn=running*SmoothStep((foot.from.pitch-.42f)/.33f)*
      heelRate*liftTime*release*release;
    if(turn>0) {
      const float start=foot.from.pitch;
      const float ds=std::sin(start+turn)-std::sin(start);
      const float dc=std::cos(start+turn)-std::cos(start);
      const float forward=.17f*ds-.185f*dc;
      foot.point.x+=std::sin(foot.from.yaw)*forward;
      foot.point.z+=std::cos(foot.from.yaw)*forward;
      foot.point.y+=.185f*ds+.17f*dc;
      foot.point.pitch+=turn;
    }
    // Prepare heel contact before touchdown. The flat anchor remains fixed;
    // the ankle arrives on the same heel pivot used while accepting weight.
    const float approach=SmoothStep((t-.70f)/.30f),landPitch=foot.goal.pitch;
    foot.point.pitch+=landPitch*approach;
    const float landingZ=-.115f*(1-std::cos(landPitch))+.17f*std::sin(landPitch);
    foot.point.x+=std::sin(foot.goal.yaw)*landingZ*approach;
    foot.point.z+=std::cos(foot.goal.yaw)*landingZ*approach;
    foot.point.y+=(-.115f*std::sin(landPitch)-.17f*(1-std::cos(landPitch)))*approach;
    // A downward toe can touch in mid-swing even with a raised ankle.
    // Measure clearance at the lower boot corner. Blend into the source
    // curve at both ends so only the real landing takes weight.
    const float rocker=SoleHeight(foot.point.pitch);
    const float clearance=running*(.116f-.059f*t)*SmoothStep((t-.22f)/.27f)*
      (1-SmoothStep((t-.78f)/.22f));
    const float gap=foot.point.y-rocker-clearance;
    const float ease=std::max(0.f,std::min(.016f,clearance)-std::abs(gap));
    foot.point.y=std::max(foot.point.y,rocker+clearance)+ease*ease*(.25f/.016f);
    if(foot.age>=foot.duration){PivotSole(foot,foot.goal.pitch);foot.duration=0;}
  }
  static void RollSupport(Step& foot,float dt,rpg::Vec2 position,rpg::Vec2 velocity,float heel=0,float uphill=0,
                          float pushOff=0) {
    // The toe remains fixed in world space while the heel rises. Storing the
    // flat contact separately also lets a stopped or interrupted step settle
    // without either sliding the sole or snapping the ankle to its flat pose.
    const float forward=velocity.x*std::sin(foot.goal.yaw)+velocity.z*std::cos(foot.goal.yaw);
    const float behind=(position.x-foot.goal.x)*std::sin(foot.goal.yaw)+(position.z-foot.goal.z)*std::cos(foot.goal.yaw);
    // On an ascent the heel must start to rise before the hip passes
    // the ankle, or the low, trailing shin pulls the pelvis down.
    const float push=SmoothStep((forward-2.4f)/1.95f)*(1-uphill);
    const float roll=SmoothStep((behind-.08f+.14f*uphill+.199f*push)/(.34f+.07f*push-.086f*uphill));
    // The toe pad flexes through the first .60 rad. Continue the ankle
    // rotation past that bend on a run so the heel can leave the ground
    // before the trailing leg runs out of extension.
    // The heel is still rotating when the toe breaks contact.
    // Let the spring approach the extra roll instead of snapping the
    // trailing knee to full extension at sprint speeds.
    const float finish=1.08f+.15f*SmoothStep((forward-4.f)/1.75f);
    const float target=heel+std::max(pushOff,(.62f+(finish-.62f)*push)*roll*Unit(forward/.8f))*(1-Unit(-heel/.08f));
    PivotSole(foot,motion::Ease(foot.point.pitch,target,24+5*push,dt));
  }
  bool Recovering() const {
    for(const auto& foot:feet_)if(foot.Stepping() && foot.sourcePhase>=0)return true;
    return false;
  }
  void Tick(float dt,rpg::Vec2 position,float yaw,rpg::Vec2 velocity,const Sample& sample) {
    const float speed=std::hypot(velocity.x,velocity.z);
    const bool recovering=Recovering();
    brakeAge_=speed<=.1f&&recovering?brakeAge_+dt:0.f;
    recentSpeed_=motion::Ease(recentSpeed_,speed,15.f,dt);
    const bool cut=sample.authoredGait && sample.heroStyle==0 && sample.authoredStrikeWeight>.015f &&
      sample.heroTechnique<.5f && sample.clash.counter<0;
    const bool braking=recentSpeed_-speed>.36f && sample.gaitWeights[0]>.5f;
    if(!cut||speed>(braking?2.65f:1.35f))leadFoot_=-1;
    else if(leadFoot_<0&&speed<(braking?2.40f:.92f)) {
      const auto& l=feet_[0].point;const auto& r=feet_[1].point;
      const float lead=std::cos(yaw)*(l.z-r.z)+std::sin(yaw)*(l.x-r.x);
      leadFoot_=lead>.08f?0:1;
      next_=leadFoot_;
    }
    // Wait for the last travelling step, then ease into the lunge. A short
    // stance correction should never toggle the whole attack on and off.
    settled_=Unit(settled_+dt*(speed>.1f||recovering?-10.f:6.f));
    if(sample.authoredGait&&(speed>.1f||recovering)) {
      TickAuthored(dt,position,yaw,velocity,sample,speed);return;
    }
    for(int i=0;i<2;++i)if(!feet_[i].Stepping()) {
      float pushOff=0;
      if(leadFoot_==1-i && !feet_[1-i].Stepping()) {
        // Wait for the leading foot to catch the lunge. Roll around
        // the rear pad, never translate its flat world-space anchor.
        const auto& a=feet_[i].goal;const auto& b=feet_[1-i].goal;
        const float reach=(b.x-a.x)*std::sin(yaw)+(b.z-a.z)*std::cos(yaw);
        pushOff=sample.swordDrive*(sample.authoredStrikeHeavy?.245f:.166f)*
          SmoothStep((reach-.08f)/.17f);
      }
      RollSupport(feet_[i],dt,position,velocity,0,0,pushOff);
    }
    // Alternate ordinary steps. A supporting foot may release early during a
    // fast run/reversal to keep the leg reachable instead of sliding its contact.
    for (int order=0;order<2;++order) {
      const int i=(next_+order)%2;
      auto& foot=feet_[i];
      if (foot.Stepping()) continue;
      const float width=TravelWidth(sample);
      const auto neutral=Stance(position,yaw+(sample.authoredGait?TravelHeading(sample.gaitWeights,sample.runBlend):0),i,width,sample);
      const float error=std::hypot(foot.goal.x-neutral.x,foot.goal.z-neutral.z);
      const float angle=std::abs(motion::AngleDelta(foot.point.yaw,neutral.yaw));
      // Keep a good catch through impact. A small difference between the
      // sprint lane and the wider guard must not trigger another short step.
      if(leadFoot_>=0 && speed<=.1f && error<.115f && angle<.46f)continue;
      const auto timing=TravelGait(speed);
      const float behind=speed>.1f?((neutral.x-foot.goal.x)*velocity.x+(neutral.z-foot.goal.z)*velocity.z)/speed:error;
      const float release=firstStep_&&i==next_?.065f:timing.reach;
      if ((behind>(speed>.1f?release:.065f) || (speed<=.1f&&error>.065f) || angle>.48f) &&
          (!feet_[1-i].Stepping() || behind>timing.reach+.015f || angle>.95f)) {
        foot.from=foot.point; foot.age=0;
        foot.sourcePhase=-1;
        foot.root={position.x-velocity.x*dt,position.z-velocity.z*dt};foot.velocity=velocity;
        foot.duration=speed>.1f?timing.swing:leadFoot_==i?(sample.authoredStrikeHeavy?.212f:.142f):.28f;
        if(firstStep_&&speed>.1f)
          foot.duration=std::max(.12f,timing.period*(.5f-timing.stance*.5f)-.065f/speed);
        foot.lift=speed>.1f?.10f:sample.authoredGait?std::clamp(error*.17f,.019f,.043f):.055f;
        foot.goal=neutral;
        // Land closer to the centre of mass; heel rise supplies the longer
        // rear part of support instead of overstriding and squatting at contact.
        const float lead=ContactLead(sample)*timing.reach/std::max(speed,.7f);
        foot.goal.x+=velocity.x*lead; foot.goal.z+=velocity.z*lead;
        next_=static_cast<std::int8_t>(1-i);
        firstStep_=false;
        break;
      }
    }
    for (int i=0;i<2;++i) {
      auto& foot=feet_[i];
      if (!foot.Stepping()) continue;
      AdvanceSwing(foot,i,dt,position,yaw,velocity,sample);
    }
    // Shift weight toward the planted leg, using actual swing height rather
    // than an unrelated sine cycle. The spring avoids a snap at foot exchange.
    const float support=std::clamp((feet_[0].point.y-feet_[1].point.y)/.10f,-1.f,1.f);
    motion::Spring(support_,supportVelocity_,support,20.f,dt);
    if(speed<.05f&&!feet_[0].Stepping()&&!feet_[1].Stepping()) {
      bool settled=true;
      for(int i=0;i<2;++i) {
        const auto neutral=Neutral(position,yaw,i);
        settled&=std::hypot(feet_[i].point.x-neutral.x,feet_[i].point.z-neutral.z)<.065f&&
          std::abs(motion::AngleDelta(feet_[i].point.yaw,yaw))<.48f;
      }
      if(settled)firstStep_=true;
    }
  }
  float SupportPeriod(const Sample& sample,float speed,float brakeAge) const {
    float period=CyclePeriod(sample,speed);
    // During a deceleration the travel clock slows before the actor stops.
    // Carry momentum through the open recovery even at very low root speed.
    const float braking=SmoothStep((recentSpeed_-speed)/.82f)*SmoothStep((2.25f-speed)/1.9f);
    // Let the open step finish before the sword arrives. In particular,
    // a short cut can reach contact while the travel clock is still slowing.
    const float recoveryPeriod=leadFoot_>=0?.275f:.43f;
    period+=(std::min(recoveryPeriod,period)-period)*braking;
    if(speed<=.1f)for(const auto& foot:feet_)if(foot.Stepping()&&foot.sourcePhase>=0){
      // Finish the open swing under the pelvis when braking. Slowing the
      // gait to a walking period here left the rear foot up through impact.
      const float releasePeriod=foot.duration/std::max(.001f,1-foot.sourcePhase);
      const float approach=std::min(releasePeriod,period);
      const float catchPeriod=leadFoot_>=0?.215f:.275f;
      period=approach+(std::min(catchPeriod,approach)-approach)*SmoothStep(brakeAge/.066f);
      break;
    }
    return period;
  }
  void TickAuthored(float dt,rpg::Vec2 position,float yaw,rpg::Vec2 velocity,const Sample& sample,float speed) {
    const float period=SupportPeriod(sample,speed,brakeAge_),duty=AuthoredDuty(sample);
    if(!phaseReady_) {
      // Start with the foot on the travel side. Swinging the other foot
      // first traps both boots on the same side of the body until release.
      const float lateral=velocity.x*std::cos(yaw)-velocity.z*std::sin(yaw);
      const float start=SmoothStep((std::abs(lateral)/std::max(.1f,speed)-.6f)/.35f);
      const float release=start*(.148f+.07f*SmoothStep((speed-1.4f)/1.7f));
      phase_=shownPhase_=(lateral<-.60f*speed?.5f:0.f)+release;
      phaseReady_=true;
    }
    const float previousPhase=phase_;
    phase_+=dt/period;phase_-=std::floor(phase_);
    for(int i=0;i<2;++i) {
      auto& foot=feet_[i];const float q=phase_+i*.5f-std::floor(phase_+i*.5f);
      const float previousQ=previousPhase+i*.5f-std::floor(previousPhase+i*.5f);
      const bool completing=foot.Stepping()&&foot.sourcePhase>=0&&q<previousQ;
      if(foot.Stepping()&&foot.sourcePhase<0){
        foot.from=foot.point;foot.root=position;foot.velocity=velocity;foot.sourcePhase=q;
        foot.takeoffSpeed=speed;
        foot.duration=std::max(.04f,(1-q)*period);foot.age=0;
      }
      if(completing) {
          // Compare consecutive clock samples, not the original release phase.
          // A release just after zero can be skipped by the next wrapped tick;
          // resetting its progress then teleported the foot to its old origin.
          // Only advance the goal up to contact. If the phase wraps just
          // after a tick boundary, feeding it a full tick of root travel
          // moves an already grounded heel by up to 23 mm at 5.6 m/s.
          const float moving=std::clamp((1-previousQ)*period,0.f,dt);
          const float held=dt-moving;
          foot.age=foot.duration;
          AdvanceSwing(foot,i,moving,{position.x-held*velocity.x,position.z-held*velocity.z},
                       yaw,velocity,sample);
      }
      const float width=TravelWidth(sample);
      const auto neutral=Neutral(position,yaw+TravelHeading(sample.gaitWeights,sample.runBlend),i,width);
      const float supportReach=std::hypot(foot.goal.x-neutral.x,foot.goal.z-neutral.z);
      // An abrupt start or reversal can exhaust the support leg before the
      // blended walk/run duty catches up. Release that foot into the current
      // cycle rather than dragging its planted anchor past anatomical reach.
      // A mixed walk/run can keep the pad down long after the hip
      // has passed the toes. Limit trailing reach in metres. At the
      // ordinary 4 m/s gait this releases the rear boot before its
      // straight knee can pull the entire torso down for a second time.
      const float forward=Unit(sample.gaitWeights[0])*SmoothStep((speed-2.2f)/1.5f);
      // The sprint needs a longer support interval than the jog.
      // Reserve the load-bearing part of the cycle before releasing.
      const float reach=.48f-.14f*std::max(0.f,Hill(sample))+
        .12f*Unit(sample.runBlend)*Unit(sample.gaitWeights[0]);
      // At 6 m/s the authored stance still carries the push. Beyond
      // that pace the hip travels farther than the leg in one stance,
      // so roll off sooner instead of snapping through full extension.
      const float pushReach=.416f+.065f*SmoothStep((speed-4.f)/1.2f)-.053f*SmoothStep(speed-6.f);
      // In a shuffle or backpedal the ankle cannot roll over the toe
      // in the direction of travel. Measure the trailing distance from
      // the hip, not the rotating boot lane. Let the leading foot take
      // load through reversals and release the trailing one earlier.
      const float velocityForward=velocity.x*std::sin(yaw)+velocity.z*std::cos(yaw);
      const float side=1-SmoothStep(velocityForward/std::max(speed,.1f));
      const float transverse=side*SmoothStep((speed-1.25f)/1.55f)*(1-SmoothStep((speed-4.75f)/1.1f));
      const auto hip=Neutral(position,yaw,i,CharacterPose::hipHalfWidth);
      const float lag=((hip.x-foot.goal.x)*velocity.x+(hip.z-foot.goal.z)*velocity.z)/std::max(speed,.1f);
      const float starting=forward*(1-SmoothStep(sample.travel/.85f));
      const float releaseReach=reach+forward*(pushReach-reach)-starting*.20f-
        transverse*std::clamp(supportReach-lag+.212f,0.f,.30f)*SmoothStep(lag/.206f);
      const float shuffle=side*(1-SmoothStep((speed-1.15f)/1.05f));
      const float trailing=.255f+.08f*SmoothStep((speed-1.1f)/.9f);
      const float supportLimit=releaseReach-shuffle*std::max(0.f,releaseReach-trailing);
      if(!foot.Stepping()&&((q<duty&&supportReach<supportLimit)||speed<=.1f)){
        const float heel=speed>.1f?foot.goal.pitch*(1-SmoothStep(q/std::max(.01f,duty*.30f))):0;
        RollSupport(foot,dt,position,velocity,heel,std::max(0.f,Hill(sample)));
        continue;
      }
      if(!foot.Stepping()) {
        // Finish the last supported interval at the live toe pivot.
        // Reusing the previous tick's ankle here lost one interval of
        // heel rotation just as the foot began its recovery.
        if(sample.gaitWeights[0]>.5f && sample.runBlend>.5f && speed>2.8f)
          RollSupport(foot,dt,position,velocity,0,std::max(0.f,Hill(sample)));
        foot.from=foot.point;foot.root=position;foot.velocity=velocity;
        foot.sourcePhase=q;foot.age=0;foot.duration=std::max(.04f,(1-q)*period);
        foot.takeoffSpeed=speed;
        foot.goal=neutral;
        const float lead=LandingTime(sample,speed,period,duty);
        foot.goal.x+=velocity.x*lead;
        foot.goal.z+=velocity.z*lead;
      }
      const float progress=Unit((q-foot.sourcePhase)/std::max(.001f,1-foot.sourcePhase));
      // AdvanceSwing adds dt. Permit the pre-increment age to be negative so
      // a newly released foot starts at its exact contact instead of skipping
      // the first 240 Hz interval (visible as a jump on high-refresh frames).
      foot.age=progress*foot.duration-dt;
      AdvanceSwing(foot,i,dt,position,yaw,velocity,sample);
    }
    const float support=std::clamp((feet_[0].point.y-feet_[1].point.y)/.10f,-1.f,1.f);
    motion::Spring(support_,supportVelocity_,support,20.f,dt);
    firstStep_=false;
  }
};
using FootPlacement=FootSolver<false>;
using StageFootPlacement=FootSolver<true>;
}
