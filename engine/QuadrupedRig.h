#pragma once
#include "engine/AuthoredAssets.h"
#include <cmath>

namespace authored::quadruped {
struct Support {
 DirectX::XMMATRIX rotation,transform;
};
inline Support SupportFrame(const Gesture& gesture,bool performing) {
 using namespace DirectX;
 const auto bounded=[](float v,float limit){return std::isfinite(v)?std::clamp(v,-limit,limit):0.f;};
 const float alive=1-std::clamp(bounded(gesture.collapse,1.f),0.f,1.f);
 const auto rotation=XMMatrixRotationRollPitchYaw(bounded(gesture.supportPitch,.38f),0,bounded(gesture.supportRoll,.30f));
 const auto push=performing?XMMatrixTranslation(0,bounded(gesture.beast.lift,.25f)*alive,
   bounded(gesture.beast.reach,gesture.beast.role<bestiary::Role::Boar?1.19f:1.f)*alive):XMMatrixIdentity();
 return {rotation,push*rotation*XMMatrixTranslation(0,bounded(gesture.supportLift,.18f),0)};
}
// Runtime sockets match the preserved Frostfang export. They are not a new rig
// or weights: existing clip matrices remain the input to these bounded solvers.
struct Leg {
 unsigned upper,lower,ankle,toe;
 DirectX::XMFLOAT3 hip,knee,wrist,paw;
};
inline Leg Limb(Asset asset,unsigned side) {
 const float x=(side%2==0?1.f:-1.f);
 if(asset==Asset::Wolf) {
   if(side<2) {const unsigned u=side==0?10:15;return {u,u+1,u+2,u+3,
     {x*.17f,.69f,.27f},{x*.17f,.47f,.22f},{x*.165f,.15f,.30f},{x*.165f,.065f,.34f}};}
   const unsigned u=side==2?22:26;return {u,u+1,u+2,u+3,
     {x*.17f,.67f,-.40f},{x*.17f,.43f,-.24f},{x*.165f,.23f,-.51f},{x*.165f,.065f,-.33f}};
 }
 const unsigned bone=side<2?(side==0?3:2):(side==2?5:4);const float z=side<2?.5f:-.5f;
 return {bone,bone,bone,bone,{x*.26f,.8f,z},{x*.26f,.4f,z},{x*.26f,.08f,z},{x*.26f,.08f,z}};
}
inline DirectX::XMFLOAT3 Point(const visual::BodyPalette& palette,unsigned bone,DirectX::XMFLOAT3 bind) {
 DirectX::XMFLOAT3 result;DirectX::XMStoreFloat3(&result,DirectX::XMVector3TransformCoord(
   DirectX::XMLoadFloat3(&bind),DirectX::XMLoadFloat4x4(&palette.joints[bone])));return result;
}
inline DirectX::XMFLOAT3 Paw(const visual::BodyPalette& palette,Asset asset,unsigned leg) {
 const auto bind=Limb(asset,leg);return Point(palette,bind.toe,bind.paw);
}
inline DirectX::XMMATRIX Align(DirectX::FXMVECTOR from,DirectX::FXMVECTOR to) {
 using namespace DirectX;
 const auto a=XMVector3Normalize(from),b=XMVector3Normalize(to);
 const float dot=std::clamp(XMVectorGetX(XMVector3Dot(a,b)),-1.f,1.f);
 if(dot>.999999f)return XMMatrixIdentity();
 auto axis=XMVector3Cross(a,b);
 if(XMVectorGetX(XMVector3LengthSq(axis))<1e-8f) {
   axis=XMVector3Cross(a,XMVectorSet(1,0,0,0));
   if(XMVectorGetX(XMVector3LengthSq(axis))<1e-8f)axis=XMVector3Cross(a,XMVectorSet(0,0,1,0));
 }
 return XMMatrixRotationAxis(XMVector3Normalize(axis),std::acos(dot));
}
// The six imported boar tracks drive the trunk and timing. A cloven foot
// needs its own roll: the old rigid leg swung the hoof through the ground
// in mid flight. Build the four distal frames in the support plane before
// BoarLegs resolves the hocks and the muscular shoulder attachments.
inline void BoarContacts(visual::BodyPalette& palette,const Gesture& gesture,float alive) {
 using namespace DirectX;
 using A=bestiary::Action;
 const auto& p=gesture.beast;
 const auto unit=[](float x){return std::isfinite(x)?std::clamp(x,0.f,1.f):0.f;};
 const auto ramp=[&](float x){x=unit(x);return x*x*(3-2*x);};
 const float move=unit(p.moving),back=unit(p.reverse),run=unit(p.bound)*(1-back);
 const float duty=p.StanceFraction();
 const float stride=(1-back-run)*bestiary::Get(p.role,A::Prowl).stride+
                    run*bestiary::Get(p.role,A::Bound).stride-back*bestiary::Get(p.role,A::Retreat).stride;
 const bool heavy=p.role==bestiary::Role::Matriarch;
 const auto frame=SupportFrame(gesture,true);
 const float strike=p.attack.action==A::Maul || p.attack.action==A::Snap?
   unit(p.attack.weight)*(1-unit(p.reaction.weight)):0.f;
 const float time=strike>0?p.attack.frame/bestiary::Get(p.role,p.attack.action).marks[1]:0.f;
 const bool reacting=p.reaction.action==A::Break || p.reaction.action==A::Stagger;
 const float recoil=reacting?ramp(p.reaction.weight/.72f)*(1-move):0.f;
 float beat=0.f;
 if(recoil>0) {
   const auto& m=bestiary::Get(p.role,p.reaction.action).marks;
   const float relative=p.reaction.frame-m[1];
   beat=1+relative/float(relative<0?m[1]-m[0]:m[2]-m[1]);
 }
 for(unsigned i=0;i<4;++i) {
   const auto leg=Limb(Asset::Boar,i);
   const bool fore=i<2,lead=(i%2==0)==heavy;
   const float side=i%2?-1.f:1.f;
   const float phase=p.StepPhase(i);
   const float u=unit((phase-duty)/(1-duty));
   const float wave=std::sin(XM_PI*u),swing=wave*wave;
   // Both trajectory endpoints share the loaded hoof's ground speed.
   // The trailing foreleg unfolds first. Its partner still has the
   // carpus folded against the chest when the hind pair pushes off.
   const float sweep=stride*(.5f*duty-phase+ramp(u));
   const float floatTime=ramp(u/.128f)*ramp((1-u)/.148f);
   const float catchTime=lead?.524f:.42f;
   const float open=fore?ramp((u-catchTime)/.255f)*ramp((1-u)/.227f):
                         ramp(u/.201f)*ramp(((lead?.64f:.531f)-u)/.34f);
   const float pass=fore?(lead?-.236f:-.043f):(lead?-.01f:.141f);
   const float offset=(lead?.032f:-.032f)*(1-1.51f*ramp(u/.245f)*ramp((1-u)/.267f));
   float z=move*(sweep+run*(offset+(fore?.092f:-.148f)*open+pass*swing));
   // Roll off the split toe first and let the heel rise behind it.
   // The rear contact marker lies behind the claws. A centre-height
   // arc alone flattens the toe's flight when the hoof rotates.
   const float fold=ramp(u/(fore?.336f:.257f))*ramp(((fore?.799f:.715f)-u)/.475f);
   const float rollRun=fore?(.805f*fold-.058f*open):.659f*fold;
   const float rollTravel=move*(swing*(fore?.38f:.29f)*(.86f+.83f*std::cos(XM_PI*u))*(1-run)+run*rollRun);
   const float kick=fore?ramp(u/.31f)*ramp((.89f-u)/.54f):
                         ramp(u/.39f)*ramp((.862f-u)/.54f);
   const float carry=fore?.106f*floatTime+(lead?.084f:.071f)*kick+.018f*open:
                          .094f*floatTime+(lead?.053f:.046f)*kick;
   const float clearance=(fore?0.f:.125f*std::sin(rollRun))-.073f*(1-std::cos(rollRun));
   float y=move*((1-run)*swing*(fore?.074f:.073f)+run*(carry+clearance));
   // During the gather the hind cloven pair passes outside the forefeet.
   const float lane=fore?ramp(u/.16f)*ramp((.72f-u)/.36f):ramp((u-.19f)/.39f)*ramp((1-u)/.17f);
   float x=side*move*((fore?-.028f:.028f)*swing-.018f+(fore?-.055f:.063f)*lane*run);
   // Split the short hook into a leading step, a catch on the other
   // forefoot and a trailing brace. During a running charge the actual
   // ground stride has priority over this in-place weight transfer.
   const float step=fore?(lead?.49f:.758f):(lead?.89f:.211f);
   const float span=fore?(lead?.38f:.352f):.341f;
   const float brace=strike*(1-move);
   const float out=ramp((time-step)/span);
   const float reset=fore?ramp((time-(lead?1.36f:1.205f))/.41f):
                          ramp((time-(lead?1.53f:1.233f))/.293f);
   const float advance=brace*(out-reset);
   const float lift=4*brace*(out*(1-out)+.61f*reset*(1-reset));
   z+=advance*(fore?(lead?.23f:.153f):(lead?-.108f:-.075f));
   x+=side*advance*(fore?.049f:.023f);
   y+=lift*(fore?.108f:.064f);
   const float roll=rollTravel+lift*(fore?.34f:.19f);
   const auto marker=XMLoadFloat3(&leg.paw);
   if(recoil>0) {
     // Read the original, already blended reaction before replacing the
     // single-bone driver. Remove the support frame so its bank and reach
     // are not folded into the hoof displacement a second time.
     const auto source=XMVector3TransformCoord(marker,XMLoadFloat4x4(&palette.joints[leg.upper]));
     const auto delta=XMVector3TransformNormal(source-frame.transform.r[3],XMMatrixTranspose(frame.rotation))-marker;
     // A hoof in the source can dip below ground. Catch the
     // load on alternate diagonals, retaining the authored lateral check
     // and backstep only on the unloaded pair. Planted targets win below.
     const float peak=(fore==lead)?.69f:1.31f;
     const float release=ramp(1-std::abs(beat-peak)/.31f);
     const float trial=recoil*release;
     x+=trial*std::clamp(XMVectorGetX(delta),-.11f,.11f);
     z+=trial*std::clamp(XMVectorGetZ(delta),-.16f,.16f);
     y+=trial*std::clamp(XMVectorGetY(delta),.063f,.11f);
   }
   auto goal=XMVector3TransformCoord(marker+XMVectorSet(x,y,z,0)*alive,frame.transform);
   const auto& f=gesture.paws[i];
   if(f.weight>0 && std::isfinite(f.target.x+f.target.y+f.target.z))
     goal=XMVectorLerp(goal,XMLoadFloat3(&f.target),unit(f.weight)*alive);
   const auto rotation=XMMatrixRotationX(roll*alive)*frame.rotation;
   const auto transform=XMMatrixTranslationFromVector(-marker)*rotation*XMMatrixTranslationFromVector(goal);
   XMStoreFloat4x4(&palette.joints[leg.upper],transform);
   XMStoreFloat4x4(&palette.normals[leg.upper],rotation);
 }
}
inline void Solve(visual::BodyPalette& palette,Asset asset,const Gesture& gesture) {
 using namespace DirectX;
 if(asset!=Asset::Wolf && asset!=Asset::Boar)return;
 // A corpse keeps its captured corrections while collapse fades them away.
 const float alive=1-std::clamp(std::isfinite(gesture.collapse)?gesture.collapse:0.f,0.f,1.f);
 const bool canine=asset==Asset::Wolf && gesture.beast.role<bestiary::Role::Boar;
 const auto& clip=gesture.beast;
 if(asset==Asset::Boar && clip.Active() && clip.role>=bestiary::Role::Boar) {
   BoarContacts(palette,gesture,alive);
   return;
 }
 const auto smooth=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);};
 const float run=canine?alive*std::clamp(clip.moving*clip.bound*(1-clip.reverse),0.f,1.f):0.f;
 const float gait=canine?alive*std::clamp(clip.moving,0.f,1.f):0.f;
 const bool leader=clip.role==bestiary::Role::Leader;
 // Endpoint trajectories are driven by each foot's own contact marker.
 // Keep the captured scapula, pelvis and pad pitch. Do not interpolate
 // the four skin matrices as independent limbs at a gait transition.
 XMFLOAT3 pads[4],levers[4];
 float toePitch[4]{};
 if(canine)for(unsigned i=0;i<4;++i) {
   const bool fore=i<2;
   const auto leg=Limb(asset,i);
   auto& pad=pads[i];
   pad=Paw(palette,asset,i);
   // The pastern is a rigid lever. Read both ends in the same transform.
   const auto wrist=Point(palette,leg.ankle,leg.wrist);
   const auto distal=Point(palette,leg.ankle,leg.paw);
   auto& lever=levers[i];
   lever={distal.x-wrist.x,distal.y-wrist.y,distal.z-wrist.z};
   const float span=XMVectorGetX(XMVector3Length(XMLoadFloat3(&lever)));
   const auto aim=[&](float pitch,float w) {
     // Positive pitch places the pad in front of its wrist / hock.
     const float arc=std::atan2(lever.z,-lever.y);
     const float angle=arc+w*(pitch-arc);
     lever.x*=1-w;
     const float length=std::sqrt(std::max(0.f,span*span-lever.x*lever.x));
     lever.y=-length*std::cos(angle);lever.z=length*std::sin(angle);
   };
   // A travelling wolf places its pads nearer the midline than its
   // shoulders. Narrow the tracks together, leaving the swing leg room
   // to pass outside below. Keep the spread of the forward bound.
   // A stationary bite retains the resting stagger. The retreat clip
   // already places the hind feet behind the pelvis. Let it carry the
   // full load until the braking step has finished.
   const float rest=alive*(1-smooth(clip.moving))*(1-smooth(clip.reverse));
   const float stagger=((i%2==0)==leader)?.125f:.194f;
   if(!fore && rest>0) {
     // Set the rear pads behind the hip in a relaxed, staggered stance.
     // Rotate the metatarsal as well, leaving the sole flat for terrain IK.
     const bool nearSide=(i%2==0)==leader;
     pad.z-=rest*stagger;
     aim(nearSide?.514f:.373f,rest);
   }
   const float trot=std::max(0.f,gait-run)*(1-std::clamp(clip.reverse,0.f,1.f));
   if(trot>0) {
     const float u=std::clamp((clip.StepPhase(i)-.58f)/.42f,0.f,1.f);
     const float roll=std::sin(XM_PI*u);
     pad.x+=(i%2?1.f:-1.f)*trot*(fore?.041f:.033f);
     // The wrist folds while clearing the chest, then uncurls before
     // the next load. Keep both endpoints at zero angular velocity.
     toePitch[i]=trot*roll*roll*(fore?.32f:.14f);
   }
   if(run>0) {
     // In stance dz/dphase is minus the ground distance per cycle.
     // Meet it at both ends of the swing with a cubic Hermite curve.
     constexpr float duty=bestiary::Performance::wolfBoundStance;
     const float phase=clip.StepPhase(i);
     const float stride=bestiary::Get(clip.role,bestiary::Action::Bound).stride;
     const bool lead=(i%2==0)==leader;
     const float start=(fore?.604f:-.086f)+(lead?.016f:-.016f);
     const float u=std::max(0.f,(phase-duty)/(1-duty));
     const float roll=smooth(phase/duty);
     const float up=std::sin(XM_PI*u);
     const float sweep=start-stride*(phase-smooth(u));
     // Curl the carpus under the chest, reach as the other leg loads.
     // The hind pad crosses under the hip later, then reaches outside.
     const float swing=fore?.061f:-.033f;
     // The lead foreleg reaches before touchdown while the hind feet
     // still trail. Match both position and slope back to stance.
     const float stretch=fore?smooth((u-.39f)/.36f)*smooth((1-u)/.21f):
                              smooth(u/.206f)*smooth((.56f-u)/.32f);
     const float pass=fore?0.f:smooth((u-.35f)/.34f)*smooth((1-u)/.16f);
     // Keep one carpus folded through suspension as the other reaches
     // for the ground. Unfold the first hind limb under the belly.
     const float recover=fore?(lead?-.167f:.079f):(lead?-.017f:.054f);
     const float reach=fore?(lead?.111f:.181f):(lead?-.314f:-.327f);
     const float z=sweep+swing*std::sin(XM_2PI*u)*up+stretch*reach-.079f*pass+recover*up*up;
     const float height=fore?.107f+.038f*std::cos(XM_PI*u):.023f+.010f*std::cos(XM_PI*u);
     const float lane=fore?smooth(u/.146f)*smooth((.70f-u)/.41f):smooth((u-.19f)/.48f)*smooth((1-u)/.113f);
     const float center=fore?.079f:.271f;
     pad.x+=run*lane*((i%2?-center:center)-pad.x);
     pad.z+=run*(z-pad.z);
     // Roll off the pad early enough to clear the opposite lead at both
     // suspensions. A lone sinusoid leaves the soles tracing the floor.
     const float free=smooth(u/.104f)*smooth((1-u)/.110f);
     pad.y+=run*(.065f+height*up*up+stretch*(fore?.031f:.017f)+free*(fore?.071f:.058f)-pad.y);
     if(fore) {
       // Fold just after toe-off, then open the trailing wrist first.
       // The digital pads turn towards the ground before the limb
       // reaches full protraction, independently of elbow extension.
       const float fold=smooth(u/(lead?.354f:.299f))*
                        smooth(((lead?.815f:.696f)-u)/.433f);
       const float open=smooth((u-(lead?.363f:.296f))/.422f)*smooth((1-u)/.204f);
       aim(.64f-.88f*(roll-smooth(u))-.623f*fold+.26f*open,run);
       toePitch[i]+=run*(.528f*fold-.095f*open);
       pad.y+=run*(lead?.027f:-.014f)*fold;
     } else {
       // Roll over the pad through push-off, trail the toes behind
       // the heel, then bring them under the stifle before landing.
       const float extension=smooth((phase-.090f)/.277f);
       const float gather=smooth((phase-.465f)/.317f);
       const float plant=smooth((phase-.782f)/.218f);
       // Let the hock drop as the paw passes the belly. The toe
       // trajectory stays fixed and the stifle clears the hip.
       aim(.74f-1.63f*extension+2.06f*gather-.43f*plant-.21f*stretch+.125f*pass,run);
       toePitch[i]+=run*up*up*.27f;
     }
   }
   if(clip.attack.weight>0 && (clip.attack.action==bestiary::Action::Snap || clip.attack.action==bestiary::Action::Maul)) {
     const auto& marks=bestiary::Get(clip.role,clip.attack.action).marks;
     const float t=clip.attack.frame/marks[1];
     const float load=alive*(1-clip.moving)*clip.attack.weight*(1-clip.reaction.weight);
     const bool lead=(i%2==0)!=leader;
     const float push=smooth((t-.47f)/.43f)*(1-smooth((t-.96f)/.34f))*load;
     if(fore) {
       // Reach with one wrist while the other folds, then alternate
       // the catch. The leader takes the opposite lead.
       const float reach=smooth((t-(lead?.52f:.72f))/(lead?.385f:.29f))*(1-smooth((t-1)/.39f))*load;
       pad.z+=reach*(lead?.137f:-.036f);
       pad.y+=(lead?.022f:.088f)*push-(lead?.035f:.051f)*reach;
       pad.y=std::max(.065f,pad.y);
       aim(lead?.68f:-.19f,push);
       toePitch[i]=push*(lead?.06f:.31f);
     } else {
       pad.z+=push*(stagger*rest-(lead?.128f:.195f));
       pad.y+=push*(lead?.091f:.043f);
       aim(.21f,push);
       toePitch[i]=.18f*push;
     }
   }
 }
 // Pass the hind paw outside the returning forefoot, on the way
 // through the trot as well as the fully gathered bound.
 if(gait>0)for(unsigned side=0;side<2;++side) {
   auto& a=pads[side];auto& b=pads[side+2];
   const float overlap=smooth((.49f-std::abs(a.z-b.z))/.29f)*smooth((.38f-std::abs(a.y-b.y))/.21f);
   const float front=smooth((a.y-.065f)/.036f),back=smooth((b.y-.065f)/.036f);
   const float share=(side?-1.f:1.f)*overlap*gait/std::max(1.f,.64f*(front+back));
   a.x-=.089f*share*front*(1-run);
   b.x+=.119f*share*back*(1-run);
 }
 // At full compression the stifle in the bite and flinch clips drops
 // below the hock. Share the load between the two hips. Lift the trunk
 // once and solve back to the original paw positions on both sides.
 float support=0;
 float swingDrop[2]{};
 if(asset==Asset::Wolf && gesture.beast.Active()) {
   const auto& b=gesture.beast;
   const float load=alive*std::clamp(std::max(b.attack.weight,b.reaction.weight),0.f,1.f)*
                    (1-std::clamp(b.moving,0.f,1.f));
   if(load>0.f) {
     // Use socket height for the wind-up. The advancing elbow descends
     // even after the chest starts rising, so using the elbow alone
     // sees the load too late. Never add the hip and shoulder lifts.
     const auto ease=[](float x) {
       x=std::clamp(x,0.f,1.f);
       return x*x*(3.f-2.f*x);
     };
     for(unsigned i=0;i<2;++i) {
       const auto leg=Limb(asset,i);
       const float shoulder=Point(palette,leg.upper,leg.hip).y;
       const float elbow=Point(palette,leg.lower,leg.knee).y;
       const float wrist=Point(palette,leg.ankle,leg.wrist).y;
       const float pad=Paw(palette,asset,i).y;
       support=std::max(support,.074f*ease((.667f-shoulder)/.154f)*load);
       // Flatten only the raised part of a tightly folded swing. Keep
       // planted feet fixed and defer to any terrain target below.
       swingDrop[i]=.048f*load*ease((pad-.077f)/.094f)*ease((.228f-(elbow-wrist))/.155f);
     }
     for(unsigned i=2;i<4;++i) {
       const auto leg=Limb(asset,i);
       const float height=Point(palette,leg.lower,leg.knee).y;
       const float t=std::clamp((.38f-height)/.215f,0.f,1.f);
       support=std::max(support,.132f*t*t*(3-2*t)*load);
     }
     if(support>0)for(auto& joint:palette.joints)joint._42+=support;
   }
 }
 for(unsigned i=0;i<4;++i) {
   const auto& foot=gesture.paws[i];
   const float weight=std::clamp(std::isfinite(foot.weight+foot.target.x+foot.target.y+foot.target.z)?
                                 foot.weight:0.f,0.f,1.f)*alive;
   const float drop=i<2?swingDrop[i]:0.f;
   if(!canine && weight<=0 && support<=0 && drop<=0)continue;
   const auto leg=Limb(asset,i);
   const auto point=[&](unsigned bone,XMFLOAT3 p){auto value=Point(palette,bone,p);return XMLoadFloat3(&value);};
   // Both femurs stay attached to the pelvis even if the two
   // gaits disagree on the phase of one foot.
   const auto hip=point(canine && i>=2?1:leg.upper,leg.hip),paw=point(leg.toe,leg.paw);
   auto delta=XMVectorSet(0,-support-drop,0,0);
   if(weight>0)delta=XMVectorLerp(delta,XMLoadFloat3(&foot.target)-paw,weight);
   const float shift=XMVectorGetX(XMVector3Length(delta));
   const float limit=asset==Asset::Wolf?.24f:.12f;
   if(shift>limit)delta=XMVectorScale(delta,limit/shift);
   const auto target=XMVectorAdd(paw,delta);
   const auto transform=[&](unsigned bone,FXMVECTOR oldRoot,FXMVECTOR newRoot,FXMMATRIX rotation) {
     const auto correction=XMMatrixTranslationFromVector(XMVectorNegate(oldRoot))*rotation*XMMatrixTranslationFromVector(newRoot);
     XMStoreFloat4x4(&palette.joints[bone],XMLoadFloat4x4(&palette.joints[bone])*correction);
     XMStoreFloat4x4(&palette.normals[bone],XMLoadFloat4x4(&palette.normals[bone])*rotation);
   };
   if(asset==Asset::Boar) {
     // Correct the original clip driver first. BoarLegs then solves the
     // hock and hoof from its corrected target before applying collapse.
     const auto rotation=Align(XMVectorSubtract(paw,hip),XMVectorSubtract(target,hip));
     const auto rotated=XMVectorAdd(hip,XMVector3TransformNormal(XMVectorSubtract(paw,hip),rotation));
     // The pastern in a full bound flexes more than this single-bone
     // limb. Give a low hoof additional vertical clearance only when
     // the ground constraint asks for it.
     const float lift=std::clamp(XMVectorGetY(XMVectorSubtract(target,rotated)),-.055f,gesture.beast.Active()?.101f:.055f);
     transform(leg.upper,hip,XMVectorAdd(hip,XMVectorSet(0,lift,0,0)),rotation);continue;
   }
   if(canine) {
     // Rotations in the archive are skin transforms, not parent-local
     // rotations. Blending translations separately pulls a child away
     // from its joint. Solve from the bind lengths, including at idle.
     const auto h=XMLoadFloat3(&leg.hip),k=XMLoadFloat3(&leg.knee);
     const auto w=XMLoadFloat3(&leg.wrist),p=XMLoadFloat3(&leg.paw);
     const float upper=XMVectorGetX(XMVector3Length(k-h)),lower=XMVectorGetX(XMVector3Length(w-k));
     const auto lever=XMLoadFloat3(&levers[i]);
     auto goal=XMLoadFloat3(&pads[i])-XMVectorSet(0,drop,0,0);
     if(weight>0) {
       const auto offset=XMLoadFloat3(&foot.target)-goal;
       const float distance=XMVectorGetX(XMVector3Length(offset));
       goal+=offset*(weight*std::min(1.f,.24f/std::max(.001f,distance)));
     }
     const auto axis=goal-lever-hip;
     const float length=XMVectorGetX(XMVector3Length(axis));
     if(!(length>.0001f))continue;
     const auto direction=axis/length;
     // Begin sliding the scapula before the elbow reaches its stop.
     // A hard reach clamp makes the inverse solution snap straight
     // twice per stride, especially on the leading side at touchdown.
     const float limitReach=.997f*(upper+lower);
     float reach=std::clamp(length,.126f,limitReach);
     if(gait>0) {
       const float band=i<2?.045f*gait+.024f*run:.079f*run;
       const float excess=band-std::abs(length-limitReach);
       if(excess>0)reach-=excess*excess/(4*band);
     }
     // On a steep descent the short side must yield at compression
     // as well as at extension. Otherwise the 126 mm bend stop drives
     // a pinned heel through the slope. Let the loaded scapula slide
     // farther down the ribs when the forepaw reaches for lower ground.
     const float travelLimit=i<2?.066f+support+(.029f+.075f*weight)*run:.031f;
     const float travel=std::clamp(length-reach,-.045f*weight,travelLimit);
     const auto socket=hip+direction*travel;
     const auto end=socket+direction*reach;
     // A fixed, anatomical bend plane remains defined even at full
     // extension, where the sampled elbow direction tends to zero.
     const float sign=i<2?1.f:-1.f;
     auto pole=XMVectorSet((i%2?-.12f:.12f),-sign*XMVectorGetZ(direction),sign*XMVectorGetY(direction),0);
     pole=XMVector3Normalize(pole-direction*XMVector3Dot(pole,direction));
     const float along=(upper*upper-lower*lower+reach*reach)/(2*reach);
     const auto knee=socket+direction*along+pole*std::sqrt(std::max(0.f,upper*upper-along*along));
     const auto place=[&](unsigned joint,FXMVECTOR from,FXMVECTOR to,FXMMATRIX rotation) {
       XMStoreFloat4x4(&palette.joints[joint],XMMatrixTranslationFromVector(-from)*rotation*XMMatrixTranslationFromVector(to));
       XMStoreFloat4x4(&palette.normals[joint],rotation);
     };
     // Keep even sub-degree rotations. Rounding a nearly straight
     // link to identity makes its tip drift off the next pivot.
     const auto arc=[](FXMVECTOR from,FXMVECTOR to) {
       const auto a=XMVector3Normalize(from),b=XMVector3Normalize(to);
       const float real=1+XMVectorGetX(XMVector3Dot(a,b));
       if(real<.00001f)return Align(from,to);
       const auto q=XMVectorSetW(XMVector3Cross(a,b),real);
       return XMMatrixRotationQuaternion(XMQuaternionNormalize(q));
     };
     place(leg.upper,h,socket,arc(k-h,knee-socket));
     place(leg.lower,k,knee,arc(w-k,end-knee));
     place(leg.ankle,w,end,arc(p-w,lever));
     const auto toe=XMLoadFloat4x4(&palette.normals[leg.toe])*XMMatrixRotationX(toePitch[i]);
     place(leg.toe,p,end+lever,toe);
     continue;
   }
   const auto knee=point(leg.lower,leg.knee),wrist=point(leg.ankle,leg.wrist);
   const float upper=XMVectorGetX(XMVector3Length(XMVectorSubtract(knee,hip)));
   const float lower=XMVectorGetX(XMVector3Length(XMVectorSubtract(wrist,knee)));
   if(upper<.01f || lower<.01f)continue;
   auto wanted=XMVectorAdd(wrist,delta),direction=XMVectorSubtract(wanted,hip);
   const float length=XMVectorGetX(XMVector3Length(direction));if(length<1e-5f)continue;
   direction=XMVectorScale(direction,1/length);
   const float reach=std::clamp(length,std::abs(upper-lower)+.005f,(upper+lower)*.995f);
   // A foreleg near full extension cannot absorb the entire lift.
   // Let the scapula slide along the rib cage by the missing distance,
   // keeping the foot planted without stretching either segment.
   const float travel=i<2?std::clamp(length-reach,0.f,support):0.f;
   const auto socket=XMVectorAdd(hip,XMVectorScale(direction,travel));
   wanted=XMVectorAdd(socket,XMVectorScale(direction,reach));
   auto bend=XMVectorSubtract(knee,hip);
   bend=XMVectorSubtract(bend,XMVectorMultiply(direction,XMVector3Dot(bend,direction)));
   if(XMVectorGetX(XMVector3LengthSq(bend))<1e-7f) {
     bend=XMVectorSet(0,0,i<2?-1.f:1.f,0);
     bend=XMVectorSubtract(bend,XMVectorMultiply(direction,XMVector3Dot(bend,direction)));
   }
   bend=XMVector3Normalize(bend);
   const float along=(upper*upper-lower*lower+reach*reach)/(2*reach);
   const auto solved=XMVectorAdd(XMVectorAdd(socket,XMVectorScale(direction,along)),XMVectorScale(bend,std::sqrt(std::max(0.f,upper*upper-along*along))));
   const auto upperRotation=Align(XMVectorSubtract(knee,hip),XMVectorSubtract(solved,socket));
   const auto lowerRotation=Align(XMVectorSubtract(wrist,knee),XMVectorSubtract(wanted,solved));
   transform(leg.upper,hip,socket,upperRotation);
   transform(leg.lower,knee,solved,lowerRotation);
   // The distal lever and toe retain their authored orientation, following the
   // solved wrist as a unit. Skin normals use the same rotation as positions.
   transform(leg.ankle,wrist,wanted,XMMatrixIdentity());
   transform(leg.toe,wrist,wanted,XMMatrixIdentity());
 }
}
inline void Apply(visual::BodyPalette& palette,Asset asset,const Gesture& gesture) {
 using namespace DirectX;
 // The wolf's clearance, gather and crouch thresholds are measured in
 // clip space. An uphill stance or a lunge must not look like a lifted paw.
 // The boar's single-bone drivers already include support in ApplyBeastCombat.
 const bool performing=gesture.beast.role<bestiary::Role::Boar;
 if(asset!=Asset::Wolf || (gesture.supportPitch==0 && gesture.supportRoll==0 && gesture.supportLift==0 &&
    (!performing || (gesture.beast.lift==0 && gesture.beast.reach==0)))) {
   Solve(palette,asset,gesture);
   return;
 }
 const auto frame=SupportFrame(gesture,performing);
 // Terrain targets have already been placed in supported model space.
 // Bring them into the clip for IK, then place the whole pose once.
 auto local=gesture;
 const auto inverseRotation=XMMatrixTranspose(frame.rotation);
 for(auto& foot:local.paws)if(foot.weight>0)
   XMStoreFloat3(&foot.target,XMVector3TransformNormal(XMLoadFloat3(&foot.target)-frame.transform.r[3],inverseRotation));
 Solve(palette,asset,local);
 for(unsigned i=0;i<visual::paletteBones;++i) {
   XMStoreFloat4x4(&palette.joints[i],XMLoadFloat4x4(&palette.joints[i])*frame.transform);
   XMStoreFloat4x4(&palette.normals[i],XMLoadFloat4x4(&palette.normals[i])*frame.rotation);
 }
}
}
