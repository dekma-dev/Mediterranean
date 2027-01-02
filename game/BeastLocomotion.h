#pragma once
#include "engine/WolfAnimation.h"
#include "game/Simulation.h"
#include "game/AuthoredActorMotion.h"
#include "game/QuadrupedContacts.h"
#include "game/BeastPerformance.h"

namespace presentation {
// Presentation only: observes successful navigation, never moves the collider.
struct BeastLocomotion {
 float phase=0,travel=0,speed=0,jaw=0,jawVelocity=0,strideBlend=0;
 float pitchVelocity=0,rollVelocity=0,liftVelocity=0;
 float departureAge=0;
 double clock=0;
 float idleBlend=0,idleVelocity=0;
 float lunge=0,guardRise=0,interruptedLift=0,interruptedReach=0;
 float returnPhase=0,exitPhase=0;
 bool chargeLead=false;
 BeastPerformance performance;
 QuadrupedContacts feet;
 authored::Gesture gesture{};
 void Reset(unsigned id=0) { *this={};clock=double(id%31)*.137; }

 template<class Height> static authored::Gesture Support(rpg::Vec2 p,float facing,bool wolf,Height height) {
   const float length=wolf?.55f:.46f,width=wolf?.20f:.27f,c=std::cos(facing),s=std::sin(facing);
   const auto at=[&](float x,float z){return height(rpg::Vec2{p.x+c*x+s*z,p.z-s*x+c*z});};
   const float fl=at(-width,length),fr=at(width,length),bl=at(-width,-length),br=at(width,-length);
   authored::Gesture result;
   result.supportPitch=std::clamp(-std::atan2((fl+fr-bl-br)*.5f,2*length),-.38f,.38f);
   result.supportRoll=std::clamp(std::atan2((fr+br-fl-bl)*.5f,2*width),-.30f,.30f);
   result.supportLift=std::clamp((fl+fr+bl+br)*.25f-height(p),-.18f,.18f);
   return result;
 }
 // A companion or a non-combat animal has no enemy controller. Use its
 // existing distance clock with the same support plane and poses as the hunt.
 static authored::Gesture Roam(rpg::Vec2 p,float yaw,bool wolf,float radians,float speed,float travel) {
   auto g=Support(p,yaw,wolf,rpg::WorldMap::Height);
   g.beast.role=BeastPerformance::Select(wolf,false);
   g.beast.cycle=radians/6.2831853f;
   g.beast.bound=BeastPerformance::Bound(speed,wolf);
   g.beast.moving=std::clamp(travel/(wolf?1.05f:.75f),0.f,1.f);
   return g;
 }
 static bool Elite(const rpg::Enemy& e){return e.elite;}
 template<class Enemy> static bool Elite(const Enemy& e){return e.Elite();}
 template<class Enemy> void Place(const Enemy& enemy) {
   departureAge=0;chargeLead=false;
   performance.Load(gesture.beast,enemy.kind==rpg::EnemyKind::Wolf,Elite(enemy),
     enemy.health>0?enemy.windup:0.f,enemy.WindupDuration());
   const auto ground=Support(enemy.position,enemy.facing,enemy.kind==rpg::EnemyKind::Wolf,rpg::WorldMap::Height);
   gesture.supportPitch=ground.supportPitch;gesture.supportRoll=ground.supportRoll;gesture.supportLift=ground.supportLift;
 }
 DirectX::XMFLOAT3 Mouth(rpg::Vec2 position,float yaw,bool wolf,float time,float attack) const {
   const auto asset=wolf?authored::Asset::Wolf:authored::Asset::Boar;
   const auto rig=authored::Pose(asset,time,phase,attack,travel,gesture);
   // The snout moves outside the defender. Anchor the impact to the
   // inside cutting edge, mirrored for the matriarch's opposite lead.
   const DirectX::XMFLOAT3 tusk=gesture.beast.role==bestiary::Role::Matriarch?
       DirectX::XMFLOAT3{.196f,.671f,1.171f}:DirectX::XMFLOAT3{-.178f,.661f,1.148f};
   const auto p=wolf?authored::quadruped::Point(rig,6,{0,.79f,.956f}):
                       authored::quadruped::Point(rig,1,tusk);
   const float c=std::cos(yaw),s=std::sin(yaw);
   return {position.x+c*p.x+s*p.z,rpg::WorldMap::Height(position)+p.y,position.z-s*p.x+c*p.z};
 }
 template<class Enemy> void Update(float dt,const Enemy& enemy,const motion::MovementSample& movement,
             const animation::Sample& animation,float releaseAge,bool active,bool detailed=true,
             rpg::BeastOutcome outcome=rpg::BeastOutcome::None,bool struck=false,const rpg::Vec2* defender=nullptr,float obstruction=-1,
             float highGuard=0) {
   feet.count=0;
   if(!std::isfinite(dt)||dt<=0||enemy.health<=0)return;
   dt=std::min(dt,.05f);clock+=dt;
   const bool wolf=enemy.kind==rpg::EnemyKind::Wolf;
   if(gesture.beast.role!=BeastPerformance::Select(wolf,Elite(enemy)))Place(enemy);
   const float measured=std::isfinite(enemy.movementDistance)?std::clamp(enemy.movementDistance,0.f,.85f):0;
   // Below half the moving-stance threshold a contact correction can
   // restart the braking clip even though the hoof has not taken a step.
   const bool settling=performance.outcome==rpg::BeastOutcome::Hit && performance.recovery<.716f;
   constexpr float grace=.04f,transfer=.10f;
   const float request=settling && measured<.05f*dt?0.f:measured;
   if(outcome==rpg::BeastOutcome::Hit)departureAge=0;
   else if(request>0 || departureAge>=grace)
     departureAge=std::min(grace+transfer,departureAge+dt);
   else departureAge=0;
   // Confirm a slow restart before changing the braking pose. A run
   // must take over immediately, even at high refresh rates.
   const bool pending=settling && performance.stopAge>0 && departureAge<grace &&
                      request<=std::min(.04f,1.5f*dt);
   const float distance=pending?0.f:request;
   const float targetSpeed=distance/dt;
   // Small integration steps keep the phase matched to the changing clip blend
   // at different frame rates. A stationary collider never advances the stride.
   for(float elapsed=0;elapsed<dt;) {
     const float h=std::min(distance>0?1.f/720:1.f/240,dt-elapsed);
     const float middle=motion::Ease(speed,targetSpeed,14.f,h*.5f);
     const bool back=movement.forward<-.1f;
     const float reverse=motion::Ease(performance.reverse,back?1.f:0.f,16.f,h*.5f);
     // Changing gait moves four different touchdown markers. Limit that
     // motion independently of acceleration so a foot cannot reverse in air.
     const float desired=BeastPerformance::Bound(middle,wolf),previous=strideBlend;
     if(distance>0)strideBlend=std::clamp(desired,previous-3.2f*h,previous+3.2f*h);
     const float blend=.5f*(previous+strideBlend);
     const float stride=BeastPerformance::Stride(gesture.beast.role,blend,reverse);
     const float step=(distance>0?.22f*targetSpeed+.78f*middle:0.f)*h/stride;
     // Retreat has a forward-running clock and its own reversed footwork.
     // Keep the signed phase for the legacy presentation interface.
     phase=std::remainder(phase+step*motion::tau*(back?-1.f:1.f),motion::tau);
     performance.cycle=std::fmod(performance.cycle+step,1.f);
     performance.reverse=motion::Ease(performance.reverse,back?1.f:0.f,16.f,h);
     speed=motion::Ease(speed,targetSpeed,14.f,h);elapsed+=h;
   }
   travel=wolf?authored::wolf::TravelAtSpeed(speed):std::clamp(speed/3.2f,0.f,1.f);
   // Commit the wolf to the warning direction before take-off. A sidestep
   // cannot steer the jump. A boar already covers most of the gap in simulation.
   const bool pounce=wolf && enemy.followUp && enemy.windup>0;
   const float advance=wolf?(Elite(enemy)?.30f:.263f):.19f;
   if(wolf && enemy.windup>0 && (pounce || enemy.rooted>0)) {
     // A follow-up leap has its own simulated translation. Never stack a
     // cosmetic lunge on it, including after followUp flips at release.
     lunge=guardRise=0;
   } else if(defender && enemy.windup>0 && (!performance.preparing || enemy.windup>(wolf?advance:.4f))) {
     const auto p=enemy.position;
     const float gap=(defender->x-p.x)*std::sin(enemy.facing)+(defender->z-p.z)*std::cos(enemy.facing);
     const float pitch=gesture.supportPitch;
     const float extension=(Elite(enemy)?1.265f:1.17f)*std::cos(pitch)+(Elite(enemy)?.86f:.67f)*std::sin(pitch);
     // Commit to the shield height at push-off, just like the distance.
     // A late dodge or lowering the arm must not steer the flying wolf.
     guardRise=wolf && Elite(enemy)?std::clamp(highGuard,0.f,1.f):0.f;
     // The raised buckler meets the nose, not the open lower jaw.
     // Leave room for the last extension of the neck and the forward
     // roll of the plate as the forepaws take the landing load.
     const float chin=.074f+.071f*guardRise;
     // The matriarch's charge already carries the shoulder to the
     // defender. Only the shorter boar has to reach with the forequarters.
     const float rush=Elite(enemy)?.032f:.294f;
     lunge=wolf?std::clamp((gap-extension-chin)/std::cos(pitch),0.f,1.19f):
       std::clamp(gap-1.22f,0.f,rush);
   }
   if(performance.preparing) {
     interruptedLift=gesture.beast.lift;interruptedReach=gesture.beast.reach;
   }
   performance.Update(gesture.beast,dt,enemy.stunned>0?0.f:enemy.windup,enemy.WindupDuration(),
     releaseAge,speed,active,struck,outcome,distance>0,obstruction);
   auto& body=gesture.beast;
   if(distance>0)body.bound=strideBlend;
   if(wolf && outcome!=rpg::BeastOutcome::None) {
     // Start out on the unloaded diagonal. Cache the nearest unwrapped
     // phase just once: changing paths half-way through a step pops a paw.
     returnPhase=Elite(enemy)?.10f:.60f;
     // For a running contact, keep the lead that was actually in the
     // air. The default unloaded diagonal is for a standing bite.
     returnPhase+=std::remainder(body.cycle-returnPhase,1.f)*BeastPerformance::Smooth(body.moving/.62f);
     const float end=returnPhase+lunge/bestiary::Get(body.role,bestiary::Action::Retreat).stride;
     exitPhase=end+std::remainder(body.cycle-end,1.f);
   }
   const float retreat=wolf?(Elite(enemy)?.56f:.585f):.46f;
   const bool blocked=performance.outcome==rpg::BeastOutcome::Absorbed;
   const float catchTime=blocked?.015f:.06f;
   const auto smooth=BeastPerformance::Smooth;
   float returnSpeed=0.f;
   // The recovery steps follow the committed lunge, independently of
   // the retreat clip clock. A block, miss or new stride owns its feet.
   // A counter-hit is a one-tick event on the upper body. Interrupting
   // the swing here would plant an airborne foot for that one tick.
   // Commit the incoming diagonal once. Ignore brief navigation jitter,
   // then hand the feet back to the gait without restarting the arc.
   if(outcome==rpg::BeastOutcome::Hit)
     chargeLead=!wolf && performance.stopFrom>.5f && performance.stopAge-performance.recovery<.06f;
   const float supportWeight=1-smooth((departureAge-grace)/transfer);
   const bool stepBack=!performance.preparing && !performance.cancelled &&
     performance.outcome==rpg::BeastOutcome::Hit && enemy.stunned<=0 &&
     supportWeight>0 && (!wolf || lunge>.025f) && performance.recovery<(wolf?.66f:.716f);
   if(pounce && enemy.stunned<=0) {
     const float u=std::clamp(1-enemy.windup/rpg::Enemy::leapSeconds,0.f,1.f);
     body.reach=0;
     body.lift=enemy.rooted>0?0.f:.67f*u*(1-u);
     body.moving*=1-smooth(u/.16f);
   } else if(performance.cancelled) {
     const float fade=1-smooth(performance.recovery/.19f);
     body.lift=interruptedLift*fade;body.reach=interruptedReach*fade;
   } else {
     const float takeoff=performance.preparing?smooth(1-enemy.windup/advance):1;
     const float landing=performance.preparing?0:smooth((performance.recovery-catchTime)/retreat);
     const float brace=performance.wallAge<1.1f?smooth(performance.wallAge/.09f):0.f;
     body.reach=lunge*takeoff*(1-landing)*(1-brace);
     // A single arc from hind-foot push to forefoot catch. The return
     // is a grounded step back. Only the visual root crosses the gap.
     const float flight=performance.preparing?advance-enemy.windup:advance+performance.recovery;
     const float u=std::clamp(flight/(advance+.045f),0.f,1.f);
     body.lift=wolf?std::min(lunge*1.35f,1.f)*(.113f*4*u*(1-u))*smooth(u/.21f)*smooth((1-u)/.16f):0.f;
     if(guardRise>0 && flight>0 && flight<advance+.204f) {
       const float flightTime=flight/(advance+.204f);
       const float arc=std::sin(flightTime*motion::tau*.5f);
       body.lift+=.137f*guardRise*arc*arc*(1-brace);
     }
     if(wolf && !performance.preparing && lunge>0 && landing<1.f && performance.recovery>catchTime) {
       // Step back on alternating pads. Only a moving actor needs to
       // join the navigation clock. A stationary one finishes the step
       // and lets its weight decay, without pulling the foot backwards.
       const float t=(performance.recovery-catchTime)/retreat;
       returnSpeed=6*t*(1-t)*lunge/retreat;
       const float fade=smooth((1-t)/.36f);
       const float blend=smooth(t/.33f)*fade*smooth(lunge/.28f);
       const float step=(lunge-body.reach)/bestiary::Get(body.role,bestiary::Action::Retreat).stride;
       const float resume=exitPhase+std::remainder(body.cycle-exitPhase,1.f);
       const float join=smooth((t-.21f)/.79f)*body.moving;
       const float clockPhase=returnPhase+step+(resume-returnPhase-step)*join;
       // If contact follows a sprint, the outgoing gallop is still
       // visible during the first part of the return. Cross the shortest
       // phase arc as it unloads instead of snapping to the retreat lead.
       const float hold=smooth(body.moving/.54f)*(1-smooth(t/.39f));
       body.cycle=clockPhase-std::floor(clockPhase);
       // When stationary the incoming clip is idle. Fade directly to
       // retreat, without traversing a forward stride on the way.
       body.reverse=performance.reverse+(1-performance.reverse)*(1-body.moving*(1-blend))*(1-hold);
       body.moving+=(1-body.moving)*blend;
     }
   }
   const float opening=active && wolf && enemy.stunned<=0?(enemy.windup>0?combat::Smooth(1-enemy.windup/enemy.WindupDuration()):
     1-combat::Smooth(releaseAge/.09f)):0;
   motion::Spring(jaw,jawVelocity,opening,opening>jaw?32.f:48.f,dt);
   const auto ground=Support(enemy.position,enemy.facing,wolf,rpg::WorldMap::Height);
   motion::Spring(gesture.supportPitch,pitchVelocity,ground.supportPitch,18.f,dt);
   motion::Spring(gesture.supportRoll,rollVelocity,ground.supportRoll,18.f,dt);
   motion::Spring(gesture.supportLift,liftVelocity,ground.supportLift,18.f,dt);
   gesture.pitch=std::clamp(-::animation::ForwardRecoil(animation)*.13f+animation.lean*.06f,-.20f,.20f);
   gesture.yaw=animation.hitSide*.065f;
   gesture.roll=std::clamp(animation.bank*.08f-animation.hitSide*.10f,-.16f,.16f);
   gesture.hip=-animation.hit*.022f;
   gesture.jaw=std::clamp(jaw,0.f,1.f);
   // Deterministic, per-actor idle beats yield immediately to accepted combat.
   const bool quiet=enemy.state==rpg::EnemyState::Idle && enemy.windup<=0 && speed<.12f && enemy.stunned<=0;
   motion::Spring(idleBlend,idleVelocity,quiet?1.f:0.f,12.f,dt);
   // A held fixation, two short samples of the scent and a slower
   // release. Each window closes before the clock wraps. Vary the
   // side and tempo within a pack without changing the stride clock.
   const float side=(enemy.id&1u)?1.f:-1.f;
   const float t=float(std::fmod(clock*(.94+.016*(enemy.id%9)),12.6));
   const auto beat=[&](float a,float b,float c,float d) {
     return smooth((t-a)/(b-a))*(1-smooth((t-c)/(d-c)));
   };
   const float attend=beat(1.92f,2.38f,3.55f,4.46f);
   const float sample=beat(2.50f,2.66f,2.69f,2.87f)+.74f*beat(2.93f,3.07f,3.11f,3.34f);
   const float seek=beat(5.53f,6.45f,8.20f,9.34f);
   const float glance=beat(9.92f,10.21f,10.74f,11.58f);
   const float twitch=beat(1.76f,1.87f,1.90f,2.21f)+.53f*beat(3.43f,3.56f,3.60f,3.77f)
                     +.81f*beat(9.81f,9.92f,9.96f,10.19f);
   const float breath=std::sin(t*(motion::tau*4/12.6f));
   const float scan=beat(2.43f,3.39f,3.48f,4.27f)+beat(6.55f,7.89f,8.34f,9.05f);
   gesture.headPitch=idleBlend*(.009f*breath+(wolf?
     -.098f*attend+.044f*sample+.20f*seek-.046f*glance:
     .504f*attend-.078f*sample+.397f*seek-.081f*glance));
   gesture.headYaw=idleBlend*side*(wolf?
     .36f*attend-.072f*scan+.137f*seek-.26f*glance:
     .13f*attend-.268f*scan+.127f*seek-.14f*glance);
   gesture.ears=.145f*twitch*idleBlend;
   gesture.tail=(.045f*breath+.114f*(attend-glance)-.088f*scan)*idleBlend;
   if(guardRise>0) {
     const float aim=performance.preparing?smooth(1-enemy.windup/advance):1-smooth(performance.recovery/.165f);
     gesture.headPitch-=.17f*guardRise*aim;
   }
   if(!wolf && enemy.followUp && enemy.windup>0 && enemy.stunned<=0 && enemy.rooted<=0) {
     // Sweep the tusks across the locked cone before sampling contact.
     // Turning the instance after IK also turned the planted hooves.
     const float u=std::clamp(1-enemy.windup/enemy.WindupDuration(),0.f,1.f);
     const float sweep=std::sin(u*motion::tau)*std::sin(u*motion::tau*.5f);
     gesture.yaw+=.15f*sweep;
     gesture.headYaw+=.24f*sweep;
   }
   const float load=active && enemy.windup>0?combat::Smooth(1-enemy.windup/enemy.WindupDuration()):0;
   // The archive already contains a crouch, skull rotation and lunge.
   // Let a boar dig its forelegs into the ground as the rush decelerates.
   if(!wolf && performance.recovery<.32f && !performance.cancelled)
     gesture.pitch+=.085f*std::sin(performance.recovery/.32f*motion::tau*.5f);
   if(!detailed) {feet.Reset();gesture.paws={};return;}
   gesture.paws={};
   const auto asset=wolf?authored::Asset::Wolf:authored::Asset::Boar;
   const float strike=active?(enemy.windup>0?load:1-combat::Smooth(releaseAge/.4f)):0;
   const auto base=authored::Pose(asset,float(clock),phase,strike,travel,gesture);
   feet.Update(dt,asset,enemy.id,enemy.position,enemy.facing,phase,travel,std::max(speed,returnSpeed),
               base,gesture,rpg::WorldMap::Height,stepBack?performance.recovery:-1.f,chargeLead,supportWeight);
 }
};
}
