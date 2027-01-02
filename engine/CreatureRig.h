#pragma once
#include "engine/QuadrupedRig.h"
#include "engine/SkinBlend.h"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <vector>

// Bind-space corrections for the collection actors. Keep the source animation
// channels intact. Only otherwise unused palette entries drive the distal joints.
namespace authored::articulation {
using namespace DirectX;
using Skin=visual::SkinInfluence;
constexpr unsigned ankle=11,cape=13; // humanoid weapon socket is 10
constexpr unsigned shoulder=6,shank=10,hoof=14; // boar, after the six clip tracks
constexpr unsigned pinna=18,switchRoot=20,switchTip=21;
constexpr unsigned girdle=22; // two scapulae and two haunches under the boar hide
constexpr unsigned brisket=26;
constexpr unsigned elbowPad=30; // wolf only, beyond the 30 authored channels
static_assert(brisket<visual::paletteBones && elbowPad+1<visual::paletteBones);
// The ankle targets are above the ground, and the front hooves sit
// behind them. Follow the bearing surface of each toe through its roll.
inline DirectX::XMFLOAT3 Sole(const visual::BodyPalette& palette,Asset asset,unsigned leg,bool frontEdge) {
 const bool fore=leg<2,wolf=asset==Asset::Wolf;
 const float x=wolf?(fore?.153f:.166f):.239f;
 const float centre=wolf?(fore?.370f:-.341f):(fore?.442f:-.435f);
 const float halfLength=wolf?.074f:.06f;
 return quadruped::Point(palette,wolf?quadruped::Limb(asset,leg).toe:hoof+leg,
              {leg%2?-x:x,.007f,centre+(frontEdge?halfLength:-halfLength)});
}
inline float Ease(float a,float b,float t) {
  t=std::clamp((t-a)/(b-a),0.f,1.f);return t*t*(3-2*t);
}
inline Skin Pair(unsigned a,unsigned b,float blend) {
  return {{a,b,0,0},{1-blend,blend,0,0}};
}
// Hind leg envelope in the Frostfang bind frame. Carry the outer thigh
// with the femur when it folds against the abdomen. The inner seam goes
// back to the pelvis, never to a tail joint or the opposite knee.
inline Skin WolfHind(XMFLOAT3 p) {
  const auto leg=quadruped::Limb(Asset::Wolf,p.x>0?2:3);
  // Carry the skin over the patella with the femur. A horizontal band
  // folds its leading edge into a point when the tibia swings forward.
  const float patella=Ease(-.396f,-.205f,p.z);
  const float thigh=Ease(leg.knee.y-.099f,leg.knee.y+.147f,p.y+.046f*patella);
  // Leave a rigid metatarsal shaft between the hock and the pads. The
  // back of the heel follows the ankle before the toes roll off the ground.
  const float hock=Ease(leg.wrist.y-.042f,leg.wrist.y+.056f,p.y);
  const float heel=p.y-.28f*std::clamp(p.z-leg.paw.z+.033f,-.109f,.105f);
  const float toe=1-Ease(leg.paw.y-.019f,leg.paw.y+.063f,heel);
  const auto chain=p.y<.325f?Skin{{leg.lower,leg.ankle,leg.toe,0},
    {hock,(1-hock)*(1-toe),toe,0}}:Pair(leg.lower,leg.upper,thigh);
  const float width=.103f+.042f*Ease(.329f,.55f,p.y);
  const float side=Ease(.012f,width,std::abs(p.x));
  const float femur=Ease(-.66f,-.521f,p.z)*(1-Ease(-.254f,-.067f,p.z));
  const float tail=(1-Ease(-.723f,-.53f,p.z))*Ease(.391f,.554f,p.y);
  // Keep the patella fully on its own two links. Only the forward
  // edge of the fold transitions early into the abdominal wall.
  const float flank=Ease(-.264f,-.148f,p.z);
  const float limb=(1-Ease(.49f-.06f*flank,.824f,p.y))*side*
                   (1-Ease(.361f,.63f,p.y)*(1-femur))*(1-tail);
  const float spine=Ease(-.294f,-.039f,p.z);
  const Skin trunk={{1,2,19,0},{(1-tail)*(1-spine),(1-tail)*spine,tail,0}};
  if(limb>=1)return chain;
  if(limb<=0)return trunk;
  return visual::MixSkin(trunk,chain,limb);
}
inline Skin BoarSkin(XMFLOAT3 p) {
  const float side=std::abs(p.x);
  if(p.z<-.948f) {
    const float root=Ease(.948f,1.061f,-p.z);
    const float tip=Ease(.607f,.843f,p.y);
    return {{0,switchRoot,switchTip,0},{1-root,root*tip,root*(1-tip),0}};
  }
  if(p.y>1.055f && p.z>.499f && p.z<.897f && side>.153f) {
    const float ear=Ease(1.055f,1.268f,p.y)*Ease(.153f,.244f,side)*
                    Ease(.499f,.578f,p.z)*(1-Ease(.829f,.897f,p.z));
    const float neck=Ease(.412f,.735f,p.z);
    return {{0,1,pinna+unsigned(p.x<0),0},{(1-neck)*(1-ear),neck*(1-ear),ear,0}};
  }
  const unsigned i=(p.z<0?2u:0u)+(p.x<0?1u:0u);
  // Restrict the thigh field to the limbs. The old height test also
  // carried the belly, beard and lower muzzle along with the hocks.
  // Below the carpal joint the two claws of a split hoof, including
  // the medial one, must rotate together. A fraction of trunk weight
  // here used to fan the sole open in the folded part of a gallop.
  const float width=.133f+.069f*Ease(.252f,.472f,p.y);
  const float limb=(1-Ease(.42f,.795f,p.y))*Ease(.068f,width,side)*
    Ease(.059f,.228f,std::abs(p.z))*(1-Ease(.52f,.693f,p.z)*Ease(.26f,.51f,p.y));
  const float head=Ease(.412f,.735f,p.z);
  const float low=1-Ease(.265f,.479f,p.y);
  const float foot=1-Ease(.117f,.219f,p.y);
  if(p.y>.479f && p.z>-.91f && p.z<.70f) {
    // At the top of the leg the shank has completely faded. Reuse its
    // weight for a sliding shoulder / haunch. Fade before the spine,
    // rib centre, throat and tail so there is no left/right midline seam.
    const float panel=Ease(.036f,.234f,side)*Ease(.479f,.744f,p.y)*
       (1-Ease(1.045f,1.32f,p.y))*Ease(.014f,.292f,std::abs(p.z))*
       Ease(-.91f,-.545f,p.z)*(1-Ease(.426f,.70f,p.z));
    const float body=(1-head)*(1-limb);
    // A separate fold rises between the forelegs under the beard.
    const float fold=(1-Ease(.056f,.203f,side))*Ease(.15f,.455f,p.z)*
      (1-Ease(.543f,.697f,p.z))*Ease(.479f,.54f,p.y)*(1-Ease(.554f,.821f,p.y));
    const Skin hide={{0,1,shoulder+i,girdle+i},{body*(1-panel),head*(1-limb),limb,body*panel}};
    if(fold<=0)return hide;
    const Skin chest={{brisket,1,shoulder+i,0},{body,head*(1-limb),limb,0}};
    return visual::MixSkin(hide,chest,fold);
  }
  if(p.y>.26f)return {{0,1,shoulder+i,shank+i},
     {(1-head)*(1-limb),head*(1-limb),limb*(1-low),limb*low}};
  return {{0,1,shank+i,hoof+i},{(1-head)*(1-limb),head*(1-limb),limb*(1-foot),limb*foot}};
}
inline void Rigid(visual::BodyPalette& out,unsigned slot,FXMVECTOR bind,FXMVECTOR posed,FXMMATRIX rotation) {
  XMStoreFloat4x4(&out.joints[slot],XMMatrixTranslationFromVector(-bind)*rotation*XMMatrixTranslationFromVector(posed));
  XMStoreFloat4x4(&out.normals[slot],rotation);
}
// The outside of the elbow follows the halfway rotation about the
// solved pivot. A linear blend alone collapses the tip in deep flexion.
inline void WolfElbows(visual::BodyPalette& out) {
  for(unsigned i=0;i<2;++i) {
    const auto leg=quadruped::Limb(Asset::Wolf,i);
    const auto fulcrum=XMLoadFloat3(&leg.knee);
    const auto a=XMQuaternionRotationMatrix(XMLoadFloat4x4(&out.normals[leg.upper]));
    const auto b=XMQuaternionRotationMatrix(XMLoadFloat4x4(&out.normals[leg.lower]));
    const auto bend=XMMatrixRotationQuaternion(XMQuaternionSlerp(a,b,.5f));
    Rigid(out,elbowPad+i,fulcrum,XMVector3TransformCoord(fulcrum,XMLoadFloat4x4(&out.joints[leg.lower])),bend);
  }
}
inline void BoarLegs(visual::BodyPalette& out,const Gesture& g) {
  const auto safe=[](float v){return std::isfinite(v)?v:0.f;};
  const auto trunk=XMLoadFloat4x4(&out.joints[0]);
  const bool driven=g.beast.Active() && g.beast.role>=bestiary::Role::Boar;
  const auto slope=XMMatrixRotationRollPitchYaw(safe(g.supportPitch),0,safe(g.supportRoll));
  const auto up=XMVector3TransformNormal(g_XMIdentityR1,slope);
  // The cartilage follows the head through the hook and settles behind
  // it. The flexible end of the tail swings about its moving attachment.
  const auto& gait=g.beast;
  const float alive=1-std::clamp(safe(g.collapse),0.f,1.f);
  const float phase=safe(gait.cycle)*XM_2PI;
  const float stride=driven?alive*std::clamp(safe(gait.moving),0.f,1.f):0.f;
  const float run=stride*std::clamp(safe(gait.bound),0.f,1.f);
  const float load=alive*std::clamp(safe(gait.attack.weight)+safe(gait.reaction.weight),0.f,1.f);
  const float gather=run*(1-load)*(.5f+.5f*std::cos(phase-1.675f));
  const auto breast=XMVectorSet(0,.554f,.478f,0);
  Rigid(out,brisket,breast,XMVector3TransformCoord(breast+XMVectorSet(0,.052f,-.032f,0)*gather*gather,trunk),
        XMLoadFloat4x4(&out.normals[0]));
  const auto hinge=[&](unsigned slot,unsigned parent,FXMVECTOR anchor,FXMMATRIX tilt) {
    const auto t=XMLoadFloat4x4(&out.joints[parent]);
    Rigid(out,slot,anchor,XMVector3TransformCoord(anchor,t),tilt*XMLoadFloat4x4(&out.normals[parent]));
  };
  // At the start of the upward cut the ear tips lag towards the
  // muzzle, then fall back as the head brakes. Sample the clip clock
  // directly so the motion also survives seeks and distant LODs.
  float lag=0;
  if(driven && gait.attack.weight>0 &&
     (gait.attack.action==bestiary::Action::Snap || gait.attack.action==bestiary::Action::Maul)) {
    const auto& marks=bestiary::Get(gait.role,gait.attack.action).marks;
    const float t=safe(gait.attack.frame)/marks[1];
    lag=alive*std::clamp(safe(gait.attack.weight),0.f,1.f)*
        (.23f*Ease(.82f,.987f,t)-.44f*Ease(.987f,1.19f,t)+.21f*Ease(1.19f,1.49f,t));
  }
  for(unsigned i=0;i<2;++i) {
    const float s=i?-1.f:1.f;
    const float flick=alive*safe(g.ears)*(i?-.62f:1.f);
    const float trail=(.064f*stride+.172f*run)*std::cos(phase-1.33f+s*.19f)-.27f*load-.16f*run+
                      lag*(1+s*.12f);
    hinge(pinna+i,1,XMVectorSet(s*.222f,1.107f,.599f,0),
         XMMatrixRotationX(trail+flick)*XMMatrixRotationZ(-s*(flick+.079f*load)));
  }
  const float sway=alive*safe(g.tail)+.135f*stride*std::sin(phase-.73f);
  hinge(switchRoot,0,XMVectorSet(.0564f,.9506f,-.988f,0),
       XMMatrixRotationX(.28f*run+.21f*load+(.072f*stride+0.15f*run)*std::sin(phase-1.2f))*XMMatrixRotationZ(sway));
  hinge(switchTip,switchRoot,XMVectorSet(.1355f,.733f,-1.1011f,0),
       XMMatrixRotationX((.18f*stride+0.2f*run)*std::sin(phase-2.4f))*XMMatrixRotationZ(.16f*stride*std::sin(phase-1.84f)));
  for(unsigned i=0;i<4;++i) {
    const bool front=i<2;
    const float x=(i&1)?-.274f:.274f;
    // The scapula slides back as the hoof takes weight. The fascia
    // over the pelvis has a shorter excursion and follows the push.
    // Keep the hide in the same banked frame as the ribs, even at rest.
    const float beat=XM_2PI*safe(gait.StepPhase(i));
    const float effort=(stride*.47f+run*.53f)*(1-load);
    const float drift=effort*std::cos(beat+(front?.91f:.75f));
    const float press=effort*std::cos(beat-(front?.71f:1.02f));
    const auto centre=XMVectorSet(x,.876f,front?.39f:-.46f,0);
    const auto shift=XMVectorSet(x*.052f*press,(front?.039f:.023f)*press,
                                  (front?.073f:.043f)*drift,0);
    Rigid(out,girdle+i,centre,XMVector3TransformCoord(centre+shift,trunk),
          XMMatrixRotationX((front?-.126f:-.064f)*drift)*XMLoadFloat4x4(&out.normals[0]));
    const auto hip=XMVectorSet(x,.762f,front?.458f:-.406f,0);
    const auto hock=XMVectorSet(x,.369f,front?.342f:-.567f,0);
    // The skin narrows at the fetlock, above the coronary band. The
    // old rear pivot lay almost 10 cm in front of this narrow section,
    // where the front of a lifted hoof could pull out of the shank.
    const auto fetlock=XMVectorSet((i&1)?-.241f:.241f,.155f,front?.418f:-.489f,0);
    // Each legacy leg is now a target driver, including contact, the
    // stopped pose, terrain roll and interrupted attacks.
    const auto limb=quadruped::Limb(Asset::Boar,i);
    const auto driver=limb.upper;
    const auto track=XMLoadFloat4x4(&out.joints[driver]);
    const auto socket=XMVector3TransformCoord(hip,trunk);
    auto start=XMVectorLerp(XMVector3TransformCoord(hip,track),socket,.46f);
    if(driven) {
      // Slide the shoulder blade under the mane. The pelvis is much
      // less mobile. The old hip followed over half the hoof's swing.
      const auto forward=XMVector3TransformNormal(g_XMIdentityR2,slope);
      const float extension=XMVectorGetX(XMVector3Dot(XMVector3TransformCoord(fetlock,track)-socket,forward));
      const float slide=front?.25f+.065f*run:.095f;
      const float travel=.089f+(front?.035f:.008f)*run;
      start=socket+forward*std::clamp(extension*slide,-travel,travel);
      // Lift a loaded scapula under the bristles before the rising
      // ground can drive a hock through its parent in a tight gather.
      const float space=XMVectorGetX(XMVector3Dot(start-XMVector3TransformCoord(fetlock,track),up));
      float yield=.16f*Ease(.43f,.17f,space);
      // A bank can lift the hoof above the folded carpus. In the
      // slope frame, the upper link length bounds the drop from
      // shoulder to hock. Ease into this stop before the links fold
      // level, without moving the anchored end of the leg.
      if(run>0) {
        const float upper=XMVectorGetX(XMVector3Length(hock-hip));
        const float deficit=upper+.009f-(space+yield);
        constexpr float band=.032f;
        const float ramp=std::clamp(deficit+band,0.f,2*band);
        yield+=run*(std::max(0.f,deficit-band)+ramp*ramp/(4*band));
      }
      start+=up*yield;
    }
    // Paw targets are supplied even in flight. Measure clearance in
    // the slope frame to free the toe as soon as the leg actually lifts.
    const auto marker=XMLoadFloat3(&limb.paw);
    const auto contact=XMVector3TransformCoord(marker,track);
    const float height=XMVectorGetX(XMVector3Dot(up,contact-XMVectorSet(0,safe(g.supportLift),0,0)));
    const float lift=Ease(.016f,.158f,height-limb.paw.y);
    const float planted=driven?0.f:std::clamp(safe(g.paws[i].weight),0.f,1.f)*(1-lift);
    const auto goal=XMVectorLerp(XMVector3TransformCoord(fetlock,track),
      contact+XMVector3TransformNormal(fetlock-marker,slope),planted);
    const auto len=[](FXMVECTOR v){return XMVectorGetX(XMVector3Length(v));};
    const float a=len(hock-hip),b=len(fetlock-hock);
    const auto delta=goal-start;
    const float d=len(delta);
    const auto ray=d>.0001f?delta/d:XMVectorSet(0,-1,0,0);
    // Let the shoulder yield before the leg locks straight. The
    // quadratic shoulder of the clamp is C1 at both ends of its band.
    const float limit=a+b-.0008f-.004f*run;
    float reach=std::clamp(d,std::abs(a-b)+.001f,limit);
    const float band=.052f*run;
    const float excess=band-std::abs(d-limit);
    if(excess>0)reach-=excess*excess/(4*band);
    // Move the shoulder pad within the trunk at full extension instead
    // of stretching the lower leg or lifting an already planted hoof.
    const auto root=goal-ray*reach;
    const float u=(a*a-b*b+reach*reach)/(2*reach);
    const auto back=XMVector3TransformNormal(XMVectorSet(0,0,-1,0),driven?slope:track);
    const auto bend=back-ray*XMVector3Dot(ray,back);
    const auto pole=len(bend)>.001f?XMVector3Normalize(bend):XMVector3Normalize(XMVector3Orthogonal(ray));
    const auto joint=root+ray*u+pole*std::sqrt(std::max(0.f,a*a-u*u));
    Rigid(out,shoulder+i,hip,root,quadruped::Align(hock-hip,joint-root));
    Rigid(out,shank+i,hock,joint,quadruped::Align(fetlock-hock,goal-joint));
    if(driven) {
      out.joints[hoof+i]=out.joints[driver];
      out.normals[hoof+i]=out.normals[driver];
    } else {
      const auto q=XMQuaternionSlerp(XMQuaternionRotationMatrix(slope),
        XMQuaternionRotationMatrix(XMLoadFloat4x4(&out.normals[driver])),(.24f+.66f*lift)*(1-planted));
      Rigid(out,hoof+i,fetlock,goal,XMMatrixRotationQuaternion(q));
    }
  }
}

// The palms of the original static figures were below the pole's grip.
// Ease the last section of the forearm to the socket in bind space.
// This affects only the upload copy and leaves the head and staff intact.
inline void AlignHands(Asset asset,visual::Geometry& mesh) {
  if(asset!=Asset::Skeleton && asset!=Asset::Orc)return;
  for(auto& v:mesh.vertices) {
    auto& p=v.position;
    if(p.y>1.32f || p.y<.81f || std::abs(p.x)<.32f)continue;
    if(asset==Asset::Skeleton && v.color.w==float(visual::Material::Plain)) {
      const float hand=1-Ease(1.019f,1.293f,p.y);
      p.x+=(p.x>0?.119f:-.023f)*hand;
      p.z+=(p.x>0?-.033f:.029f)*hand;
      p.y+=.109f*hand;
    } else if(asset==Asset::Orc && p.x>.5f && v.color.w==float(visual::Material::Leather)) {
      p.x+=.056f*(1-Ease(1.06f,1.145f,p.y));
    }
  }
}
// A sword needs a different roll from the arm that holds a shield. The
// original hilt was almost 18 cm above the palm and the blade folded
// toward the elbow whenever the forearm rose into guard.
inline void Sword(visual::BodyPalette& out,const Gesture& g) {
  const auto palm=XMVectorSet(.489f,1.08f,.109f,0);
  const auto origin=XMVectorSet(.535f,1.257f,.119f,0);
  const auto point=XMVector3TransformCoord(palm,XMLoadFloat4x4(&out.joints[9]));
  const auto& q=g.frontier;
  const auto wind=q.wind,hit=q.impact,kick=q.rebound;
  const auto rotation=XMMatrixRotationRollPitchYaw(.41f+.27f*q.pose.shaft.z-.48f*wind+1.19f*hit-.23f*kick,
    .11f+.24f*wind-.36f*hit,-.31f-.38f*wind+.27f*hit+.11f*q.pose.shaft.x);
  const auto target=rotation*XMMatrixRotationX(std::clamp(g.collapse,0.f,1.f)*XM_PIDIV2);
  const auto turn=XMQuaternionSlerp(XMQuaternionRotationMatrix(XMLoadFloat4x4(&out.normals[9])),
      XMQuaternionRotationMatrix(target),std::clamp(q.weight,0.f,1.f));
  Rigid(out,10,origin,point,XMMatrixRotationQuaternion(turn));
}
// Two hinged cloth sections follow the chest, then trail the rotation
// into recovery. Sample only the published pose, never a render clock.
inline void Mantle(visual::BodyPalette& out,const Gesture& g) {
  const auto& f=g.frontier;
  const float k=std::clamp(f.weight,0.f,1.f)*(1-std::clamp(g.collapse,0.f,1.f));
  const float step=std::clamp((std::max(f.pose.limb[0].foot.y,f.pose.limb[1].foot.y)-.01f)*4.5f,0.f,1.f);
  const float turn=std::clamp(f.pose.turn.y,-.75f,.75f);
  const float drive=.145f*step+.14f*f.wind+.28f*f.impact+.205f*f.rebound;
  for(unsigned i=0;i<2;++i) {
    const auto joint=i?cape:1;
    const auto bind=XMVectorSet(0,i?1.17f:1.63f,i?-.281f:-.226f,0);
    const auto pivot=XMVector3TransformCoord(bind,XMLoadFloat4x4(&out.joints[joint]));
    const float swing=i?.476f*drive+.106f*f.rebound:drive;
    const auto rotation=XMMatrixRotationRollPitchYaw(k*swing,k*turn*(i?-.29f:-.43f),
       k*(.077f*f.sweep*(f.wind-f.impact)-.35f*f.pose.turn.z));
    Rigid(out,cape+i,bind,pivot,rotation*XMLoadFloat4x4(&out.normals[joint]));
  }
}
inline void Feet(visual::BodyPalette& out,const Gesture& g) {
  for(unsigned i=0;i<2;++i) {
    const auto calf=3+2*i;
    const auto bind=XMVectorSet(i?.2f:-.2f,.105f,0,0);
    const auto goal=XMVector3TransformCoord(bind,XMLoadFloat4x4(&out.joints[calf]));
    const auto& key=g.frontier.pose.limb[i].foot;
    const float lift=Ease(.01f,.134f,key.y);
    const float tip=lift*std::clamp(.14f-key.z*.86f,-.22f,.55f);
    const auto step=XMMatrixRotationRollPitchYaw(tip,(i?.074f:-.074f)*lift,0);
    const auto target=step*XMMatrixRotationX(std::clamp(g.collapse,0.f,1.f)*XM_PIDIV2);
    const auto q=XMQuaternionSlerp(XMQuaternionRotationMatrix(XMLoadFloat4x4(&out.normals[calf])),
       XMQuaternionRotationMatrix(target),std::clamp(g.frontier.weight,0.f,1.f));
    Rigid(out,ankle+i,bind,goal,XMMatrixRotationQuaternion(q));
  }
}
inline void Fit(Asset asset,const visual::Geometry& mesh,Skin* weights,bool overlay) {
  // The original right hock also picked up the tip of the curled brush. Its new
  // bind-space path clears both hocks. Match the root of every fur lock to it.
  if(asset==Asset::Wolf) {
    for(unsigned j=0;j<mesh.vertices.size();++j) {
      auto p=mesh.vertices[j].position;
      // At the left scapular seam a wide root can straddle the neck and
      // upper arm. MapLocks copies the first edge across the entire lock.
      // Sample its centre there so a head turn cannot detach the shoulder.
      if(overlay && (mesh.vertices.size()-j)%2==0 && p.z>.24f && p.z<.38f &&
         mesh.vertices[j].color.w==float(visual::Material::Fur)) {
        const auto q=mesh.vertices[j+1].position;
        const XMFLOAT3 mid{(p.x+q.x)*.5f,(p.y+q.y)*.5f,(p.z+q.z)*.5f};
        const float x=p.x-q.x,y=p.y-q.y,z=p.z-q.z;
        if(mid.x>-.200f && mid.x<-.194f && mid.y>.935f && mid.y<.978f &&
           mid.z>.264f && mid.z<.352f && x*x+y*y+z*z>.0124f*.0124f)p=mid;
      }
      // In the soft belly between the two leg pairs a nearest-limb
      // assignment drags the ventral midline with a passing hind paw.
      // Blend into two adjacent vertebrae, retaining the two strongest
      // original influences at the edge of the rib cage and haunches.
      const float belly=Ease(-.376f,-.185f,p.z)*(1-Ease(.042f,.251f,p.z))*
                          Ease(.343f,.464f,p.y)*(1-Ease(.742f,.95f,p.y));
      // Across the breastbone, never blend the two opposing forelegs.
      const float chest=p.z>=-.653f?(1-Ease(.031f,.15f,std::abs(p.x)))*Ease(.289f,.422f,p.y)*
                        (1-Ease(.731f,.904f,p.y))*(1-Ease(.493f,.626f,p.z)):0.f;
      const float support=std::max(belly,chest);
      if(support>0.f) {
        const auto src=weights[j];
        const unsigned spine=p.z<-.039f?1u:2u;
        const float u=spine==1?Ease(-.294f,-.039f,p.z):Ease(-.039f,.213f,p.z);
        const float w[]={src.weights.x,src.weights.y,src.weights.z,src.weights.w};
        unsigned first=0,second=1;
        if(w[first]<w[second])std::swap(first,second);
        for(unsigned m=2;m<4;++m) {
          if(w[m]>w[first]) {second=first;first=m;}
          else if(w[m]>w[second])second=m;
        }
        const float keep=(1-support)/std::max(.00001f,w[first]+w[second]);
        weights[j]={{spine,spine+1,src.bones[first],src.bones[second]},
                    {support*(1-u),support*u,keep*w[first],keep*w[second]}};
      } else if(p.z<-.653f && p.y<=.62f) {
        const float curve=-p.z+.53f*(.53f-p.y);
        weights[j]=curve<.86f?Pair(19,20,Ease(.61f,.86f,curve)):Pair(20,21,Ease(.86f,1.152f,curve));
      }
      // Use the same envelope on the hide and the coat. Fade across
      // the sacrum, where the old spatial field also picked up the tail.
      const float start=-.72f-.07f*Ease(.49f,.554f,p.y);
      const float hind=Ease(start,-.661f,p.z)*(1-Ease(-.166f,-.034f,p.z));
      if(hind>0) {
        const auto adjusted=WolfHind(p);
        weights[j]=hind>=1?adjusted:visual::MixSkin(weights[j],adjusted,hind);
      }
      // Bind the carpal pad and its hair to the same short distal lever.
      // The original field blended the radius directly into the toes,
      // pinching the wrist as soon as the foreleg reached forwards.
      if(p.z>.08f && p.z<.56f && p.y<.59f) {
        const auto leg=quadruped::Limb(Asset::Wolf,p.x>0?0:1);
        const float carpus=Ease(.108f,.201f,p.y);
        const float pad=1-Ease(.056f,.122f,p.y-.24f*(p.z-.34f));
        const float elbow=Ease(.357f,.564f,p.y);
        const float padWeight=Ease(.346f,.468f,p.y)*(1-Ease(.468f,.581f,p.y))*
           (1-Ease(.206f,.31f,p.z))*.88f;
        const float arm=(1-Ease(.48f,.59f,p.y))*Ease(.08f,.149f,p.z)*
                        (1-Ease(.43f,.56f,p.z))*Ease(.022f,.094f,std::abs(p.x));
        const Skin adjusted=p.y>.30f?Skin{{leg.lower,leg.upper,elbowPad+unsigned(p.x<=0),0},
          {(1-elbow)*(1-padWeight),elbow*(1-padWeight),padWeight,0}}:
          Skin{{leg.lower,leg.ankle,leg.toe,0},{carpus*(1-pad),(1-carpus)*(1-pad),pad,0}};
        if(arm>=1)weights[j]=adjusted;
        else if(arm>0)weights[j]=visual::MixSkin(weights[j],adjusted,arm);
      }
      // The throat and leading edge of the scapula share one continuous
      // surface. A switch from the nearest front leg to a neck joint pulls
      // the coat away from the chest when the stride reaches forward.
      const float collar=Ease(.30f,.67f,p.y)*(1-Ease(.846f,1.055f,p.y))*
                         Ease(.19f,.43f,p.z)*(1-Ease(.54f,.672f,p.z));
      if(collar>0) {
        const float arm=Ease(.045f,.178f,std::abs(p.x))*(1-Ease(.544f,.921f,p.y))*
                        (1-Ease(.282f,.601f,p.z));
        const float blade=Ease(.629f,.902f,p.y);
        const float neck=Ease(.26f,.587f,p.z+.43f*(p.y-.635f));
        const auto upper=quadruped::Limb(Asset::Wolf,p.x>0?0:1).upper;
        const Skin bridge={{3,4,upper-1,upper},{(1-neck)*(1-arm),neck*(1-arm),arm*blade,arm*(1-blade)}};
        weights[j]=collar>=1?bridge:visual::MixSkin(weights[j],bridge,collar);
      }
      // Fading out the carpal weights must not reintroduce radius
      // influences above the elbow. Follow the humerus into the chest.
      if(p.y>.46f && p.z>.06f) {
        auto arm=weights[j];
        bool adjust=false;
        for(auto& bone:arm.bones)if(bone==11 || bone==16) {--bone;adjust=true;}
        if(adjust)weights[j]=visual::MixSkin(weights[j],arm,Ease(.46f,.548f,p.y)*Ease(.06f,.107f,p.z));
      }
      // Above the shoulder blades the old proximity weights carried the
      // midline with the forelegs, then abruptly handed it to the ears.
      // Lay the nuchal crest along the spine through to the occiput.
      // Leave the ear cups themselves and the moving scapular edges free.
      if(p.y>.79f && p.z>-.156f && p.z<.56f) {
        const float ridge=Ease(.79f,1.066f,p.y)*Ease(-.156f,.066f,p.z)*
                          (1-Ease(.405f,.56f,p.z))*(1-Ease(.108f,.236f,std::abs(p.x)));
        if(ridge>0) {
          const float along=p.z+.14f*(p.y-1.10f);
          const float back=1-Ease(-.134f,.169f,along);
          const float skull=Ease(.094f,.512f,along);
          const float neck=Ease(.041f,.338f,along);
          const float trunk=(1-back)*(1-skull);
          const Skin bridge={{2,3,4,5},{back,trunk*(1-neck),trunk*neck,(1-back)*skull}};
          weights[j]=ridge>=1?bridge:visual::MixSkin(weights[j],bridge,ridge);
        }
      }
      // The upper sacrum belongs to the pelvis. Carry the lumbar arch
      // into the ribs without borrowing the swinging brush or a scapula
      // at either end. Let the flanks follow the thighs below the crest.
      if(p.y>.665f && p.z>-.988f && p.z<.249f) {
        // Tilt the boundary along the rib cage. Longitudinal shear is
        // greatest on the gathered frame, with the hind pads forward.
        const float arch=Ease(.665f,.886f,p.y)*Ease(-.988f,-.790f,p.z)*(1-Ease(.036f,.249f,p.z));
        const float lumbar=Ease(-.689f,-.048f,p.z);
        const float ribs=Ease(-.323f,.226f,p.z+.31f*(p.y-1.10f));
        const Skin bridge={{1,2,3,0},{1-lumbar,lumbar*(1-ribs),lumbar*ribs,0}};
        weights[j]=arch>=1?bridge:visual::MixSkin(weights[j],bridge,arch);
      }
      // The lower root of the brush lies above the old tail envelope.
      // Carry it with the sacral hinge instead of pinning it between
      // the moving tail and the underside of the pelvis.
      if(p.z<-.56f && p.z>-1.f && p.y>.49f && p.y<.926f) {
        const float root=Ease(-1.f,-.875f,p.z)*(1-Ease(-.696f,-.56f,p.z))*
           Ease(.49f,.612f,p.y)*(1-Ease(.757f,.926f,p.y))*(1-Ease(.081f,.166f,std::abs(p.x)));
        const float tip=Ease(.725f,.952f,-p.z+.57f*(.628f-p.y));
        const float base=Ease(.555f,.756f,-p.z+.42f*(.706f-p.y));
        const Skin brush={{1,19,20,0},{1-base,base*(1-tip),base*tip,0}};
        if(root>0.f)weights[j]=visual::MixSkin(weights[j],brush,root);
      }
    }
    return;
  }
  if(asset==Asset::Boar) {
    for(unsigned j=0;j<mesh.vertices.size();++j)weights[j]=BoarSkin(mesh.vertices[j].position);
    return;
  }
  if(asset!=Asset::Orc && asset!=Asset::Skeleton && asset!=Asset::Revenant)return;
  for(unsigned j=0;j<mesh.vertices.size();++j) {
    const auto& v=mesh.vertices[j];const auto p=v.position;
    if(p.y>=.3f || std::abs(p.x)>.376f || std::abs(p.z)>.37f)continue;
    const auto material=visual::Material(unsigned(v.color.w));
    if((asset==Asset::Revenant && overlay) || material==visual::Material::WornCloth ||
       material==visual::Material::ArmingCloth)continue;
    const unsigned k=p.x>0?1:0;
    // Gilded edges on long tabards also enter the boot volume. Only
    // skinned shin fittings should acquire the ankle correction.
    if(overlay && weights[j].bones[0]!=3+2*k)continue;
    weights[j]=Pair(ankle+k,3+2*k,Ease(.123f,.28f,p.y));
  }
  if(overlay)return;
  // Separate the coat and shield from the original positional arm field.
  // Use whole connected pieces, also on the two decimated meshes.
  using Mat=visual::Material;
  std::vector<unsigned> parent(mesh.vertices.size());
  std::iota(parent.begin(),parent.end(),0u);
  const auto root=[&](unsigned a){
    while(parent[a]!=a){parent[a]=parent[parent[a]];a=parent[a];}return a;
  };
  for(std::size_t i=0;i<mesh.indices.size();i+=3) {
    unsigned r=root(mesh.indices[i]);
    parent[root(mesh.indices[i+1])]=r;parent[root(mesh.indices[i+2])]=r;
  }
  struct Span {float x0=4,x1=-4,y0=4,y1=-4,z0=4,z1=-4;};
  std::vector<Span> box(parent.size());
  for(unsigned j=0;j<parent.size();++j) {
    const auto p=mesh.vertices[j].position;auto& s=box[root(j)];
    s.x0=std::min(s.x0,p.x);s.x1=std::max(s.x1,p.x);s.y0=std::min(s.y0,p.y);
    s.y1=std::max(s.y1,p.y);s.z0=std::min(s.z0,p.z);s.z1=std::max(s.z1,p.z);
  }
  for(unsigned j=0;j<parent.size();++j) {
    const auto& v=mesh.vertices[j];const auto p=v.position;const auto& s=box[root(j)];
    const auto m=Mat(unsigned(v.color.w));
    const bool fabric=m==Mat::WornCloth;
    const bool shade=asset==Asset::Revenant;
    const bool bones=asset==Asset::Skeleton;
    const bool left=s.x0+s.x1<0;
    const unsigned arm=left?6u:8u;
    const float outside=std::abs(s.x0+s.x1)*.5f;
    const bool isolated=s.x1<-.154f || s.x0>.154f;
    // Assign a rigid island before considering any anatomical fields.
    // A shoulder plate includes corners on both sides of the armpit.
    if(shade && s.x1<-.296f && s.y1<1.71f && s.z0>.071f) {
      weights[j]=Pair(7,7,0);
    } else if(shade && s.x0>.318f && s.z0>.076f && s.z1<.173f && s.y0>1.09f) {
      weights[j]=Pair(10,10,0);
    } else if(shade && s.y0<.36f && s.y1>1.06f) {
      // A leading knee lifts its own half of the robe. Taper back to
      // the pelvis at the waist and leave the long rear train free.
      const float chest=Ease(.92f,1.37f,p.y);
      const float follow=.78f*Ease(-.05f,.18f,p.z)*(1-Ease(.56f,1.01f,p.y));
      const float right=Ease(-.11f,.11f,p.x);
      weights[j]={{0,1,2,4},{1-chest-follow,chest,follow*(1-right),follow*right}};
    } else if(fabric && s.z1<-.123f && s.y1>1.62f && s.y0<.92f) {
      if(p.y>1.167f)weights[j]=Pair(cape,1,Ease(1.167f,1.66f,p.y));
      else weights[j]=Pair(cape+1,cape,Ease(.73f,1.167f,p.y));
    } else if(fabric && (s.z1<-.123f || (s.x0<0 && s.x1>0))) {
      weights[j]=Pair(0,1,Ease(.865f,1.525f,p.y));
    } else if(bones && isolated && s.y0>.79f && s.y1<1.70f) {
      weights[j]=Pair(arm,arm+1,1-Ease(1.265f,1.355f,p.y));
    } else if(isolated && s.y0>1.425f && s.y1<2.06f && outside>.247f) {
      weights[j]=Pair(1,arm,.62f*Ease(.241f,.54f,outside));
    } else if(isolated && s.y0>.88f && s.y1<1.615f && outside>.342f) {
      weights[j]=Pair(arm,arm+1,1-Ease(1.322f,1.49f,p.y));
    } else if(!bones && p.y>1.12f && p.y<1.936f && s.y0<1.86f) {
      // In the old field the parent changed from chest to pelvis at
      // the sleeve seam. Shares now converge to the same parent.
      const float width=shade?1.f:1.22f;
      const float side=Ease(.233f,.428f,std::abs(p.x)/width);
      const float low=1-Ease(1.32f,1.49f,p.y);
      const float upper=Ease(.972f,1.336f,p.y);
      const unsigned b=p.x<0?6:8;
      weights[j]={{0,1,b,b+1},{(1-side)*(1-upper),(1-side)*upper,side*(1-low),side*low}};
    }
  }
}
}
