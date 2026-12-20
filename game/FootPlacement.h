#pragma once
#include "game/Animation.h"
#include "game/WorldMap.h"
#include "game/GaitTiming.h"
#include "game/CharacterPose.h"
#include "game/FootSurface.h"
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
    hip_=hipVelocity_=0;hasHip_=false;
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
              visual::BodyModel model=visual::BodyModel::Male,bool boots=true) {
    std::optional<rpg::Vec2> footfall;
    sample.feetActive=false;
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
    sample.grade=relocated?grade:motion::Ease(Signed(sample.grade),grade,13,dt);
    sample.crossfall=relocated?crossfall:motion::Ease(Signed(sample.crossfall),crossfall,13,dt);
    if(!grounded){
      // Release support immediately, but retain the departing gait phase while
      // the airborne layer blends in. Resetting it changed the arms by almost
      // half a cycle on the very first airborne frame.
      if(sample.authoredGait&&phaseReady_){phase_=shownPhase_;pending_=0;Retime(sample,phase_,landingOffset_,SmoothStep(landingAge_/.18f));}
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
    const bool swinging[]={feet_[0].stepping,feet_[1].stepping};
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
    const float approach=.12f+.16f*std::abs(Hill(sample));
    for(int i=0;i<2;++i){
      auto step=feet_[i];
      if(step.stepping&&pending_>0)AdvanceSwing(step,i,pending_,position,yaw,velocity,sample);
      visible[i]=step.point;
      const float recovery=step.stepping?Unit(step.age/std::max(.001f,step.duration)):0;
      sample.soles[i]=surface::Fit<levelFloor>(visible[i],step.from,step.goal,recovery,model,boots);
      mobility[i]=step.stepping?SmoothStep(recovery/.4f)*(1-SmoothStep(recovery)):0;
      reachWeight[i]=!sample.authoredGait||!step.stepping?1.f:SmoothStep((recovery-1+approach)/approach);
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
      if constexpr(!levelFloor)if(swinging[i] && !feet_[i].stepping && !footfall) {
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
      const float speed=std::hypot(velocity.x,velocity.z);
      if(phaseReady_){
        const float next=phase_+(speed>.1f?pending_/CyclePeriod(sample,speed):0);
        shownPhase_+=std::max(0.f,std::remainder(next-shownPhase_,1.f));
        shownPhase_-=std::floor(shownPhase_);Retime(sample,shownPhase_,landingOffset_,SmoothStep(landingAge_/.18f));
      }
      const auto form=sample.authoredEquipment==playerclips::Equipment::Staff?rpg::WeaponForm::AstralStaff:
        sample.authoredEquipment==playerclips::Equipment::Bow?rpg::WeaponForm::Handbow:rpg::WeaponForm::Blade;
      const auto solved=BuildCharacterPose(0,0,false,sample,form,model);
      // Filter only the correction imposed by reach. Filtering the entire
      // authored pelvis curve erased its rise during the running flight phase.
      const float limit=solved.bodyLift-solved.unconstrainedLift;
      if(!hasHip_){hip_=limit;hipVelocity_=0;hasHip_=true;}
      else {
        motion::Spring(hip_,hipVelocity_,limit,35,dt);
        // Reach is a hard constraint; rising back from compression has mass.
        // A swing goal changing at a stop must not instantly lift the torso.
        if(hip_>limit){hip_=limit;hipVelocity_=std::min(0.f,hipVelocity_);}
      }
      sample.pelvisLimit=solved.unconstrainedLift+hip_;sample.pelvisStabilized=true;
    }
    return footfall;
  }
  bool Planted(int side) const { return ready_ && !feet_[side].stepping; }
private:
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
    float age=0,duration=.16f,lift=.1f;
    float sourcePhase=0;
    bool stepping=false;
  };
  std::array<Step,2> feet_{};
  rpg::Vec2 previous_{};
  float heading_=0,pending_=0;
  float support_=0,supportVelocity_=0;
  float hip_=0,hipVelocity_=0;
  bool hasHip_=false;
  float phase_=0,shownPhase_=0;
  float landingOffset_=0,landingAge_=1;
  bool phaseReady_=false;
  float brakeAge_=0,recentSpeed_=0,settled_=1;
  int leadFoot_=-1;
  int next_=0;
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
    const float forward=i==leadFoot_?(sample.authoredStrikeHeavy?.235f:.165f):-.055f;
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
    return TravelGait(speed).period*(1-(.23f-.12f*Unit(sample.runBlend))*std::abs(Hill(sample)));
  }
  static float LandingTime(const Sample& sample,float speed,float period,float duty) {
    const float hill=Hill(sample);
    const float lead=.35f-.04f*Unit(sample.runBlend)*Unit(sample.gaitWeights[0])+hill*(hill>0?.14f:.09f);
    // A blended jog can combine the long stride of a run with the long
    // stance of a walk. Limit the forward plant in body metres or the heel
    // lands beyond release reach and immediately starts a second swing.
    const float reach=.33f+hill*(hill>0?.025f:.10f);
    return std::min(period*duty*lead,reach/std::max(.1f,speed));
  }
  void AdvanceSwing(Step& foot,int i,float dt,rpg::Vec2 position,float yaw,rpg::Vec2 velocity,const Sample& sample) {
    foot.age=std::min(foot.duration,foot.age+dt);
    const float width=TravelWidth(sample);
    const float trackYaw=yaw+(sample.authoredGait?TravelHeading(sample.gaitWeights,sample.runBlend):0);
    auto desired=Stance(position,trackYaw,i,width,sample);
    // Carry the landing prediction through abrupt input changes. A raw zero
    // velocity removed the entire lead inside one render extrapolation and
    // could move a recovering ankle several centimetres in a millisecond.
    foot.velocity.x=motion::Ease(foot.velocity.x,velocity.x,18,dt);
    foot.velocity.z=motion::Ease(foot.velocity.z,velocity.z,18,dt);
    const float speed=std::hypot(foot.velocity.x,foot.velocity.z);
    const float lead=sample.authoredGait?LandingTime(sample,speed,CyclePeriod(sample,speed),AuthoredDuty(sample)):
      ContactLead(sample)*TravelGait(speed).reach/std::max(speed,.7f);
    desired.x+=foot.velocity.x*lead;
    desired.z+=foot.velocity.z*lead;
    auto goalVelocity=velocity;
    const auto& other=feet_[1-i];
    const float supportWeight=other.stepping?1-SmoothStep(other.age/.12f):1;
    if(sample.authoredGait&&supportWeight>0){
      const auto& support=other.stepping?other.from:other.point;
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
    foot.goal.yaw=motion::FollowAngle(foot.goal.yaw,trackYaw,24,dt);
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
    const float running=fullStride?Unit(sample.runBlend)*Unit(sample.gaitWeights[0])*
      SmoothStep((speed-1.6f)/3.4f):0.f;
    const float arch=16*t*t*(1-t)*(1-t);
    const float fold=running*arch*std::exp(-18.f*(t-.19f)*(t-.19f));
    // Endpoint velocity compensation belongs near release and touchdown.
    // Applying a stride-long tangent throughout recovery swept the ankle far
    // behind its reach sphere and drove the pelvis into a permanent crouch.
    const float tangent=foot.duration*t*(1-t)*
      (-std::exp(-t/.075f)+std::exp(-(1-t)/.075f));
    float height=foot.lift*16*t*t*(1-t)*(1-t);
    if(fullStride) {
      float amount=0;for(float w:sample.gaitWeights)amount+=Unit(w);
      // Sample the imported recovery shape inside the accepted step interval.
      height=height*(1-Unit(amount))+playerclips::SwingHeight(sample.gaitWeights,sample.runBlend,i,t);
      const float carry=running*arch*SmoothStep((t-.32f)/.37f);
      height=std::max(0.f,height+.062f*fold-.043f*carry);
    }
    foot.point={foot.from.x+(position.x-foot.root.x)*(1-u)+(foot.goal.x-foot.from.x)*u+foot.velocity.x*tangent,
      foot.from.y+(foot.goal.y-foot.from.y)*u+height,
      foot.from.z+(position.z-foot.root.z)*(1-u)+(foot.goal.z-foot.from.z)*u+foot.velocity.z*tangent,
      foot.from.yaw+motion::AngleDelta(foot.from.yaw,foot.goal.yaw)*u};
    const float tuck=running*.086f*arch*SmoothStep((t-.24f)/.28f);
    foot.point.x-=std::sin(trackYaw)*tuck;
    foot.point.z-=std::cos(trackYaw)*tuck;
    // Toe clearance through recovery, followed by a restrained heel approach.
    // The outgoing pitch blends into the next heel approach below.
    foot.point.pitch=fullStride?playerclips::SwingPitch(sample.gaitWeights,sample.runBlend,i,t,foot.from.pitch):
      foot.from.pitch*(1-u)+(sample.authoredGait?.09f:.24f)*std::sin(t*motion::tau)*std::sin(t*motion::tau*.5f);
    foot.point.pitch+=.21f*fold;
    // Prepare heel contact before touchdown. The flat anchor remains fixed;
    // the ankle arrives on the same heel pivot used while accepting weight.
    const float approach=SmoothStep((t-.70f)/.30f),landPitch=foot.goal.pitch;
    foot.point.pitch+=landPitch*approach;
    const float landingZ=-.115f*(1-std::cos(landPitch))+.17f*std::sin(landPitch);
    foot.point.x+=std::sin(foot.goal.yaw)*landingZ*approach;
    foot.point.z+=std::cos(foot.goal.yaw)*landingZ*approach;
    foot.point.y+=(-.115f*std::sin(landPitch)-.17f*(1-std::cos(landPitch)))*approach;
    // The ankle must also clear the rotated sole's front and heel corners.
    foot.point.y=std::max(foot.point.y,SoleHeight(foot.point.pitch));
    if(foot.age>=foot.duration){PivotSole(foot,foot.goal.pitch);foot.stepping=false;}
  }
  static void RollSupport(Step& foot,float dt,rpg::Vec2 position,rpg::Vec2 velocity,float heel=0,float uphill=0) {
    // The toe remains fixed in world space while the heel rises. Storing the
    // flat contact separately also lets a stopped or interrupted step settle
    // without either sliding the sole or snapping the ankle to its flat pose.
    const float forward=velocity.x*std::sin(foot.goal.yaw)+velocity.z*std::cos(foot.goal.yaw);
    const float behind=(position.x-foot.goal.x)*std::sin(foot.goal.yaw)+(position.z-foot.goal.z)*std::cos(foot.goal.yaw);
    // On an ascent the heel must start to rise before the hip passes
    // the ankle, or the low, trailing shin pulls the pelvis down.
    const float roll=SmoothStep((behind-.08f+.14f*uphill)/(.34f-.086f*uphill));
    const float target=heel+.62f*roll*Unit(forward/.8f)*(1-Unit(-heel/.08f));
    PivotSole(foot,motion::Ease(foot.point.pitch,target,24,dt));
  }
  void Tick(float dt,rpg::Vec2 position,float yaw,rpg::Vec2 velocity,const Sample& sample) {
    const float speed=std::hypot(velocity.x,velocity.z);
    const bool recovering=(feet_[0].stepping&&feet_[0].sourcePhase>=0)||(feet_[1].stepping&&feet_[1].sourcePhase>=0);
    brakeAge_=speed<=.1f&&recovering?brakeAge_+dt:0.f;
    recentSpeed_=motion::Ease(recentSpeed_,speed,15.f,dt);
    const bool cut=sample.authoredGait && sample.heroStyle==0 && sample.authoredStrikeWeight>.015f &&
      sample.heroTechnique<.5f && sample.clash.counter<0;
    if(!cut||speed>1.35f)leadFoot_=-1;
    else if(leadFoot_<0&&speed<.92f) {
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
    for(auto& foot:feet_)if(!foot.stepping)RollSupport(foot,dt,position,velocity);
    // Alternate ordinary steps. A supporting foot may release early during a
    // fast run/reversal to keep the leg reachable instead of sliding its contact.
    for (int order=0;order<2;++order) {
      const int i=(next_+order)%2;
      auto& foot=feet_[i];
      if (foot.stepping) continue;
      const float width=TravelWidth(sample);
      const auto neutral=Stance(position,yaw+(sample.authoredGait?TravelHeading(sample.gaitWeights,sample.runBlend):0),i,width,sample);
      const float error=std::hypot(foot.goal.x-neutral.x,foot.goal.z-neutral.z);
      const float angle=std::abs(motion::AngleDelta(foot.point.yaw,yaw));
      const auto timing=TravelGait(speed);
      const float behind=speed>.1f?((neutral.x-foot.goal.x)*velocity.x+(neutral.z-foot.goal.z)*velocity.z)/speed:error;
      const float release=firstStep_&&i==next_?.065f:timing.reach;
      if ((behind>(speed>.1f?release:.065f) || (speed<=.1f&&error>.065f) || angle>.48f) &&
          (!feet_[1-i].stepping || behind>timing.reach+.015f || angle>.95f)) {
        foot.stepping=true; foot.from=foot.point; foot.age=0;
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
        next_=1-i;
        firstStep_=false;
        break;
      }
    }
    for (int i=0;i<2;++i) {
      auto& foot=feet_[i];
      if (!foot.stepping) continue;
      AdvanceSwing(foot,i,dt,position,yaw,velocity,sample);
    }
    // Shift weight toward the planted leg, using actual swing height rather
    // than an unrelated sine cycle. The spring avoids a snap at foot exchange.
    const float support=std::clamp((feet_[0].point.y-feet_[1].point.y)/.10f,-1.f,1.f);
    motion::Spring(support_,supportVelocity_,support,20.f,dt);
    if(speed<.05f&&!feet_[0].stepping&&!feet_[1].stepping) {
      bool settled=true;
      for(int i=0;i<2;++i) {
        const auto neutral=Neutral(position,yaw,i);
        settled&=std::hypot(feet_[i].point.x-neutral.x,feet_[i].point.z-neutral.z)<.065f&&
          std::abs(motion::AngleDelta(feet_[i].point.yaw,yaw))<.48f;
      }
      if(settled)firstStep_=true;
    }
  }
  void TickAuthored(float dt,rpg::Vec2 position,float yaw,rpg::Vec2 velocity,const Sample& sample,float speed) {
    float period=CyclePeriod(sample,speed);const float duty=AuthoredDuty(sample);
    // During a deceleration the travel clock slows before the actor stops.
    // Carry momentum through the open recovery even at very low root speed.
    const float braking=SmoothStep((recentSpeed_-speed)/.82f)*SmoothStep((2.25f-speed)/1.9f);
    period+=(std::min(.43f,period)-period)*braking;
    if(speed<=.1f)for(const auto& foot:feet_)if(foot.stepping&&foot.sourcePhase>=0){
      // Finish the open swing under the pelvis when braking. Slowing the
      // gait to a walking period here left the rear foot up through impact.
      const float releasePeriod=foot.duration/std::max(.001f,1-foot.sourcePhase);
      const float approach=std::min(releasePeriod,period);
      period=approach+(std::min(.275f,approach)-approach)*SmoothStep(brakeAge_/.066f);
      break;
    }
    if(!phaseReady_){phase_=0;phaseReady_=true;}
    const float previousPhase=phase_;
    phase_+=dt/period;phase_-=std::floor(phase_);
    for(int i=0;i<2;++i) {
      auto& foot=feet_[i];const float q=phase_+i*.5f-std::floor(phase_+i*.5f);
      const float previousQ=previousPhase+i*.5f-std::floor(previousPhase+i*.5f);
      const bool completing=foot.stepping&&foot.sourcePhase>=0&&q<previousQ;
      if(foot.stepping&&foot.sourcePhase<0){
        foot.from=foot.point;foot.root=position;foot.velocity=velocity;foot.sourcePhase=q;
        foot.duration=std::max(.04f,(1-q)*period);foot.age=0;
      }
      if(completing) {
          // Compare consecutive clock samples, not the original release phase.
          // A release just after zero can be skipped by the next wrapped tick;
          // resetting its progress then teleported the foot to its old origin.
          // Finish at the live landing anchor; subsequent support never moves
          // that anchor. Both legs use the same cycle rather than each waiting
          // for an unrelated reach threshold to fire.
          AdvanceSwing(foot,i,std::max(dt,foot.duration-foot.age),position,yaw,velocity,sample);
          foot.stepping=false;
      }
      const float width=TravelWidth(sample);
      const auto neutral=Neutral(position,yaw+TravelHeading(sample.gaitWeights,sample.runBlend),i,width);
      const float supportReach=std::hypot(foot.goal.x-neutral.x,foot.goal.z-neutral.z);
      // An abrupt start or reversal can exhaust the support leg before the
      // blended walk/run duty catches up. Release that foot into the current
      // cycle rather than dragging its planted anchor past anatomical reach.
      const float releaseReach=.48f-.14f*std::max(0.f,Hill(sample))+.12f*Unit(sample.runBlend)*Unit(sample.gaitWeights[0]);
      if(!foot.stepping&&((q<duty&&supportReach<releaseReach)||speed<=.1f)){
        const float heel=speed>.1f?foot.goal.pitch*(1-SmoothStep(q/std::max(.01f,duty*.30f))):0;
        RollSupport(foot,dt,position,velocity,heel,std::max(0.f,Hill(sample)));
        continue;
      }
      if(!foot.stepping) {
        foot.stepping=true;foot.from=foot.point;foot.root=position;foot.velocity=velocity;
        foot.sourcePhase=q;foot.age=0;foot.duration=std::max(.04f,(1-q)*period);foot.lift=.1f;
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
