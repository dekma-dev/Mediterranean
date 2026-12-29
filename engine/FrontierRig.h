#pragma once
#include "engine/Polearm.h"

// Retarget Frontier limb directions to the collection's original bind
// lengths. The action never translates an enemy in the simulation.
namespace authored::frontierRig {
using namespace DirectX;
using V=XMVECTOR;
using M=XMMATRIX;
inline float Length(FXMVECTOR v){return XMVectorGetX(XMVector3Length(v));}
inline V Direction(FXMVECTOR v,FXMVECTOR fallback) {
 return Length(v)>.0001f?XMVector3Normalize(v):fallback;
}
inline V Point(float x,float y,float z){return XMVectorSet(x,y,z,0);}
inline M Align(FXMVECTOR from,FXMVECTOR to) {
 const auto a=XMVector3Normalize(from),b=Direction(to,a);
 const auto q=XMVectorSetW(XMVector3Cross(a,b),1+XMVectorGetX(XMVector3Dot(a,b)));
 if(XMVectorGetW(q)<.0001f)return XMMatrixRotationAxis(XMVector3Orthogonal(a),XM_PI);
 return XMMatrixRotationQuaternion(XMQuaternionNormalize(q));
}
inline void Store(visual::BodyPalette& out,unsigned i,FXMVECTOR bind,FXMVECTOR dst,FXMMATRIX rot) {
 XMStoreFloat4x4(&out.normals[i],rot);
 XMStoreFloat4x4(&out.joints[i],XMMatrixTranslationFromVector(-bind)*rot*XMMatrixTranslationFromVector(dst));
}
// The same two-link solve is used for knees, the primary grip and the
// support hand. A pole direction selects the bend without scaling bones.
struct Chain {
 V base,joint,end;
 float Reach() const {return Length(joint-base)+Length(end-joint);}
 void Fit(visual::BodyPalette& out,unsigned index,FXMVECTOR start,FXMVECTOR goal,FXMVECTOR pole) const {
   const float a=Length(joint-base),b=Length(end-joint);
   const auto axis=Direction(goal-start,Point(0,-1,0));
   const float distance=std::clamp(Length(goal-start),std::abs(a-b)+.001f,a+b-.0001f);
   const float along=(distance*distance+a*a-b*b)/(2*distance);
   const auto normal=Direction(pole-axis*XMVector3Dot(axis,pole),XMVector3Normalize(XMVector3Orthogonal(axis)));
   const auto pivot=start+axis*along+normal*std::sqrt(std::max(0.f,a*a-along*along));
   Store(out,index,base,start,Align(joint-base,pivot-start));
   Store(out,index+1,joint,pivot,Align(end-joint,start+axis*distance-pivot));
 }
};
inline V ArmOffset(const frontier::Limb& limb,const Chain& arm) {
 return XMLoadFloat3(&limb.upper)*Length(arm.joint-arm.base)+XMLoadFloat3(&limb.lower)*Length(arm.end-arm.joint);
}
inline V Inside(FXMVECTOR point,FXMVECTOR centre,float radius) {
 const auto delta=point-centre;
 return centre+delta*(radius/std::max(radius,Length(delta)));
}
// Find a grip inside both arm-reach spheres. Project onto their common
// circle if correcting either arm alone would dislodge the other one.
inline V SharedGrip(FXMVECTOR desired,FXMVECTOR a,FXMVECTOR b,float ar,float br) {
 const auto first=Inside(desired,a,ar);
 if(Length(first-b)<=br)return first;
 const auto second=Inside(desired,b,br);
 if(Length(second-a)<=ar)return second;
 const float d=Length(b-a);
 if(d<.001f || d>=ar+br)return first;
 const auto axis=(b-a)/d;
 const float along=(ar*ar-br*br+d*d)/(2*d);
 const auto centre=a+axis*along;
 const auto normal=Direction(desired-centre-axis*XMVector3Dot(desired-centre,axis),g_XMIdentityR2);
 return centre+normal*std::sqrt(std::max(0.f,ar*ar-along*along));
}
// Pick a point on the cutting-radius sphere inside the arm's reach.
// The desired wrist selects the bend plane even at very short range.
inline V AtGuard(FXMVECTOR wrist,FXMVECTOR root,FXMVECTOR plate,float reach,float radius) {
 const auto ray=root-plate;
 const float distance=Length(ray);
 const auto axis=Direction(ray,Point(0,0,-1));
 const auto desired=wrist-plate;
 const auto onBlade=plate+Direction(desired,axis)*radius;
 if(Length(onBlade-root)<=reach)return onBlade;
 // When the two spheres stop intersecting their common circle shrinks
 // to the tangent on the centre line. A projected wrist off that line
 // flips to the opposite side of the torso during a short spear recoil.
 if(distance<.001f)return Inside(onBlade,root,reach);
 if(distance>=reach+radius)return root-axis*reach;
 if(distance+reach<=radius)return root+axis*reach;
 const float along=(distance*distance+radius*radius-reach*reach)/(2*distance);
 const auto down=Direction(desired-axis*XMVector3Dot(axis,desired),XMVector3Normalize(XMVector3Orthogonal(axis)));
 return plate+axis*along+down*std::sqrt(std::max(0.f,radius*radius-along*along));
}
inline M Weapon(const frontier::Performance& p,bool axe) {
 const auto& a=p.pose.shaft;
 const float sweep=p.sweep,wind=p.wind,hit=p.impact,kick=p.rebound;
 const bool two=p.grip>0;
 // Carry a two-handed axe low and across the body, a spear ahead
 // of the leading shoulder. Moving the haft moves both wrists.
 const float ready=std::clamp(1.f-wind-hit-.45f*kick,0.f,1.f);
 float x=(two?-.53f:-.13f)+.34f*a.x+(.48f+.44f*sweep)*wind-(.31f+.47f*sweep)*hit;
 x+=ready*(two?(axe?-.42f:-.22f):.21f);
 if(two)x=std::min(x,-.22f);
 const float y=.62f+.49f*a.y+.58f*wind-(.38f+.24f*p.thrust)*hit+.25f*kick+.28f*p.overhead*wind
               -(two?(axe?.61f:.46f):.18f)*ready;
 const float z=.45f+.45f*a.z-.74f*wind+(.69f+.21f*p.thrust)*hit-.25f*kick+.24f*ready;
 const auto shaft=Direction(Point(x,y,z),g_XMIdentityR1);
 const auto transverse=Direction(XMVector3Cross(g_XMIdentityR0,shaft),g_XMIdentityR2);
 // Turn the cutting edge across the stroke. Keep the staff's local Y
 // exactly on the grip axis, even when twisting the blade.
 const auto basis=M(transverse,shaft,XMVector3Cross(transverse,shaft),g_XMIdentityR3);
 return XMMatrixRotationY(axe?.28f-.52f*hit+.36f*sweep:0.f)*basis;
}
inline void Apply(visual::BodyPalette& out,Asset asset,const Gesture& g,float breath,
                  FXMMATRIX fall, CXMMATRIX fallRotation) {
 const auto& p=g.frontier;
 if(!(p.weight>0) || (!polearm::Armed(asset) && asset!=Asset::Revenant))return;
 const bool axe=asset==Asset::Orc;
 const auto& key=p.pose;
 const float width=axe?1.22f:1.f;
 const float wind=p.wind,hit=p.impact;
 const float brace=std::isfinite(g.braceWeight)?std::clamp(g.braceWeight,0.f,1.f):0.f;
 visual::BodyPalette body{};
 const float lift=.56f*key.shift.y+.35f*g.hip+std::min(0.f,std::min(p.ground[0],p.ground[1]))*.65f;
 const auto offset=Point(.67f*key.shift.x,std::clamp(lift,-.21f,.045f),.57f*key.shift.z*(1-brace)-.045f*brace);
 const auto pitch=std::clamp(.70f*key.turn.x+.37f*g.pitch+breath+.062f*hit-p.overhead*wind*.15f,-.44f,.52f);
 const auto yaw=std::clamp(.44f*key.turn.y+.30f*g.yaw+p.sweep*(wind*.44f-hit*.55f),-.80f,.80f);
 const auto roll=std::clamp(.58f*key.turn.z+.36f*g.roll,-.32f,.32f);
 // Step into a long block from the hips. Lean back to leave space
 // for a full spear when the shield closes inside its cutting radius.
 const float lean=p.grip>0 && brace>0?std::clamp((g.braceTarget.z-1.18f)*.61f+
   (axe?.22f*std::clamp((g.braceTarget.y-1.57f)*2.5f,0.f,1.f):0.f),-.16f,.29f)*brace:0;
 const auto turn=XMMatrixRotationRollPitchYaw(pitch*(1-.92f*brace)+lean,yaw*(1-brace)+.12f*brace,roll);
 const auto hip=Point(0,.96f,0);
 Store(body,0,hip,hip+offset,XMMatrixIdentity());
 Store(body,1,hip,hip+offset,turn);
 for(unsigned i=0;i<2;++i) {
   const float x=i?.20f:-.20f;
   const auto& foot=key.limb[i].foot;
   const Chain leg{Point(x,.96f,0),Point(x,.57f,0),Point(x,.105f,0)};
   const float y=p.ground[i]+std::max(0.f,foot.y-.012f)*.86f;
   const auto planted=leg.end+Point(foot.x*.85f,y,foot.z*.86f);
   leg.Fit(body,2+2*i,leg.base+offset,planted,Point(x*.61f,0,1));
 }
 const auto& weapon=axe?polearm::axe:polearm::spear;
 // The raider's bare humerus reaches a lower elbow than the sleeves
 // of either armoured model. Keep the same two authored grip points.
 const bool raider=asset==Asset::Skeleton;
 const float sx=raider?.28f:.4f*width,sy=raider?1.63f:1.69f;
 const float ex=raider?.38f:.47f*width,ey=raider?1.29f:1.43f;
 const Chain main{Point(sx,sy,0),Point(ex,ey,0),XMLoadFloat3(&weapon.grip)};
 const Chain support{Point(-sx,sy,0),Point(-ex,ey,0),Point(axe?-.598f:-.47f,1.073f,.062f)};
 const auto shoulder=[&](const Chain& arm){return hip+offset+XMVector3TransformNormal(arm.base-hip,turn);};
 const auto r=shoulder(main),l=shoulder(support);
 const auto& lead=key.limb[1];const auto& off=key.limb[0];
 const auto rotation=Weapon(p,axe);
 const auto span=rotation.r[1]*p.grip;
 auto hand=r+ArmOffset(lead,main);
 // Bring a short-armed target rig into its attack plane without
 // inheriting the long source's forward root translation a second time.
 const float carry=std::clamp(1-wind-hit-.6f*p.rebound-.52f*p.flinch,0.f,1.f);
 const float extension=.12f+.48f*hit+.18f*p.thrust*hit;
 const auto aim=Point(.20f+.13f*wind-.13f*hit,1.19f+.72f*wind+.17f*hit,.32f+.43f*hit);
 hand=XMVectorLerp(hand,aim,extension);
 if(p.grip>0) {
   const auto guide=l+ArmOffset(off,support)-span;
   hand=XMVectorLerp(hand,guide,.43f);
   const auto low=(l+r)*.5f+Point(.158f,axe?-.401f:-.345f,.426f);
   hand=XMVectorLerp(hand,low,(axe?.82f:.66f)*carry);
   // Stay ahead of the breastplate on the loaded key. The shared
   // reach projection below still takes precedence at full extension.
   const auto centre=(l+r)*.5f;
   hand=XMVectorLerp(hand,centre+Point(.105f,-.264f,.43f)-span*.38f,.36f*hit);
   hand=XMVectorSetZ(hand,std::max(.25f+.091f*hit+.048f*wind,XMVectorGetZ(hand)));
   hand=SharedGrip(hand,r,l-span,main.Reach()-.001f,support.Reach()-.004f);
 } else {
   hand=XMVectorLerp(hand,r+Point(.062f,axe?-.599f:-.525f,axe?.235f:.312f),(axe?.61f:.40f)*carry);
 }
 V guided=hand;
 if(brace>0) {
   const auto target=XMLoadFloat3(&g.braceTarget);
   if(!XMVector3IsNaN(target) && !XMVector3IsInfinite(target)) {
     // Centre the shaft between the shoulders before turning the blade
     // into the guard. A one-handed axe may swing beside the body.
     const auto ready=p.grip>0?(l+r)*.5f+Point(.04f,-.19f,.035f):r+Point(0,-.5f,.16f);
     guided=AtGuard(ready,r,target,main.Reach()-.001f,
       Length(XMLoadFloat3(&weapon.edge)-main.end));
     hand=XMVectorLerp(hand,guided,brace);
   }
 }
 const auto pole=Point(axe?.65f:.86f,axe?-.59f:-.36f,-.38f)+XMLoadFloat3(&lead.upper)*.32f;
 main.Fit(body,8,r,hand,pole);
 if(polearm::Armed(asset))
   polearm::Articulate(body,asset,0,g,turn,&rotation,p.grip>0?&guided:nullptr);
 if(brace>0 && p.grip>0) {
   // The guard swivel changes the shaft axis. Solve both hand positions
   // together again in that final basis, without stretching either elbow.
   const auto socket=XMLoadFloat4x4(&body.normals[polearm::socket]);
   const auto adjusted=SharedGrip(hand,r,l-socket.r[1]*p.grip,main.Reach()-.001f,support.Reach()-.001f);
   main.Fit(body,8,r,adjusted,pole);
   Store(body,polearm::socket,main.end,adjusted,socket);
 }
 // The free arm returns toward the ribs after the blow. With a
 // shield, keep the elbow down and bring the plate ahead of the body.
 const bool shield=asset==Asset::Revenant;
 const auto rest=shield?Point(-.04f,-.377f,.318f):
   axe?Point(-.085f,-.629f,.073f):Point(-.101f,-.589f,.143f);
 const auto reserve=XMVectorLerp(ArmOffset(off,support),rest,shield?.74f:.31f+(axe?.67f:.58f)*carry);
 const auto other=p.grip>0?
   XMVector3TransformCoord(main.end+Point(0,p.grip,0),XMLoadFloat4x4(&body.joints[polearm::socket])):
   l+reserve;
 support.Fit(body,6,l,other,Point(axe?-.67f:-.85f,axe?-.58f:-.45f,-.28f)+XMLoadFloat3(&off.upper)*.28f);

 // Fade through joint rotations on death. A matrix lerp would shorten the
 // limbs and visibly fold the blade before the body reaches the ground.
 for(unsigned i:{0u,1u,2u,3u,4u,5u,6u,7u,8u,9u,polearm::socket}) {
   if(i==polearm::socket && !polearm::Armed(asset))continue;
   auto t=XMLoadFloat4x4(&body.joints[i])*fall;
   auto rot=XMLoadFloat4x4(&body.normals[i])*fallRotation;
   if(p.weight<1) {
     const auto old=XMLoadFloat4x4(&out.joints[i]);
     rot=XMMatrixRotationQuaternion(XMQuaternionSlerp(XMQuaternionRotationMatrix(old),XMQuaternionRotationMatrix(rot),p.weight));
     // Interpolate around each joint's anatomical pivot. When the hand
     // rotates, its weapon must still follow the exact same point.
     const auto anchor=i==polearm::socket?main.end:i==8?main.base:i==9?main.joint:
       i==6?support.base:i==7?support.joint:i<2?hip:Point(i<4?-.20f:.20f,i%2?.57f:.96f,0);
     const auto pos=i==polearm::socket?XMVector3TransformCoord(main.end,XMLoadFloat4x4(&out.joints[9])):
       XMVectorLerp(XMVector3TransformCoord(anchor,old),XMVector3TransformCoord(anchor,t),p.weight);
     t=XMMatrixTranslationFromVector(-anchor)*rot*XMMatrixTranslationFromVector(pos);
   }
   XMStoreFloat4x4(&out.joints[i],t);XMStoreFloat4x4(&out.normals[i],rot);
 }
}
}
