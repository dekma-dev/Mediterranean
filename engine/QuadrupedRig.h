#pragma once
#include "engine/AuthoredAssets.h"
#include <cmath>

namespace authored::quadruped {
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
inline void Apply(visual::BodyPalette& palette,Asset asset,const Gesture& gesture) {
 using namespace DirectX;
 if(asset!=Asset::Wolf && asset!=Asset::Boar)return;
 // A corpse keeps its captured corrections while collapse fades them away.
 const float alive=1-std::clamp(std::isfinite(gesture.collapse)?gesture.collapse:0.f,0.f,1.f);
 // During suspension the metacarpus follows the reaching forearm. At
 // the back, open the hock before the paw can fold against the calf.
 // Retain the authored pad pitch and solve terrain contact last.
 if(asset==Asset::Wolf && gesture.beast.Active() && gesture.beast.moving>0.f) {
   const float run=alive*std::clamp(gesture.beast.moving*gesture.beast.bound,0.f,1.f);
   for(unsigned i=0;i<4 && run>0;++i) {
     const auto leg=Limb(asset,i);
     const auto paw=Point(palette,leg.toe,leg.paw);
     const float clearance=std::clamp((paw.y-.074f)/(i<2?.084f:.204f),0.f,1.f);
     if(clearance<=0)continue;
     const auto knee=Point(palette,leg.lower,leg.knee),wrist=Point(palette,leg.ankle,leg.wrist);
     const auto pivot=XMLoadFloat3(&wrist);
     const auto proximal=XMVector3Normalize(pivot-XMLoadFloat3(&knee));
     const auto distal=XMVector3Normalize(XMLoadFloat3(&paw)-pivot);
     const float cosine=XMVectorGetX(XMVector3Dot(proximal,distal));
     const float fold=i<2?std::clamp((.85f-cosine)*1.4f,0.f,1.f):
                           std::clamp((-.43f-cosine)*1.92f,0.f,1.f);
     if(fold<=0)continue;
     const float follow=run*clearance*clearance*(3-2*clearance)*fold;
     // At maximum tuck the tibia and metatarsus almost oppose each other.
     // Aim down between them to avoid switching sides on a near-zero sum.
     const auto guide=i<2?proximal:XMVectorSet(0,-1,0,0);
     const auto swing=Align(distal,XMVectorLerp(distal,guide,(i<2?.64f:.58f)*follow));
     const auto rotate=XMMatrixTranslationFromVector(-pivot)*swing*XMMatrixTranslationFromVector(pivot);
     XMStoreFloat4x4(&palette.joints[leg.ankle],XMLoadFloat4x4(&palette.joints[leg.ankle])*rotate);
     XMStoreFloat4x4(&palette.normals[leg.ankle],XMLoadFloat4x4(&palette.normals[leg.ankle])*swing);
     // Leave the digital pad at the pitch of the clip. Carrying the whole
     // wrist rotation into the toes makes the claws point up in midair.
     const auto toe=XMLoadFloat3(&paw);
     const auto carry=XMMatrixTranslationFromVector(XMVector3TransformCoord(toe,rotate)-toe);
     XMStoreFloat4x4(&palette.joints[leg.toe],XMLoadFloat4x4(&palette.joints[leg.toe])*carry);
   }
   // In a gathered gallop the advancing hind foot passes OUTSIDE the
   // foreleg. Roll the unloaded chains from the hip and shoulder instead
   // of moving a paw independently of the ankle. Ground IK still runs last.
   const auto ramp=[](float x) {
     x=std::clamp(x,0.f,1.f);
     return x*x*(3.f-2.f*x);
   };
   for(unsigned side=0;side<2 && run>0;++side) {
     // A forefoot leaving the ground folds forward under the elbow
     // before the trailing leg overtakes it. Roll the unloaded radius
     // through its swing, holding the pad pitch from the captured clip.
     const auto front=Limb(asset,side);
     const auto pad=Paw(palette,asset,side);
     const float release=ramp((pad.y-.084f)/.113f)*ramp((.35f-pad.z)/.28f);
     if(release>0) {
       const auto elbow=Point(palette,front.lower,front.knee);
       const auto pivot=XMLoadFloat3(&elbow);
       const auto pitch=XMMatrixRotationX(-.357f*release*run);
       const auto swing=XMMatrixTranslationFromVector(-pivot)*pitch*XMMatrixTranslationFromVector(pivot);
       for(unsigned joint=front.lower;joint<=front.ankle;++joint) {
         XMStoreFloat4x4(&palette.joints[joint],XMLoadFloat4x4(&palette.joints[joint])*swing);
         XMStoreFloat4x4(&palette.normals[joint],XMLoadFloat4x4(&palette.normals[joint])*pitch);
       }
       const auto toe=XMLoadFloat3(&pad);
       const auto shift=XMMatrixTranslationFromVector(XMVector3TransformCoord(toe,swing)-toe);
       XMStoreFloat4x4(&palette.joints[front.toe],XMLoadFloat4x4(&palette.joints[front.toe])*shift);
     }
     const auto fore=Paw(palette,asset,side),hind=Paw(palette,asset,side+2);
     const float approach=ramp((.36f-std::abs(fore.z-hind.z))/.23f)*
                          ramp((.31f-std::abs(fore.y-hind.y))/.16f);
     if(approach<=0)continue;
     const float liftFront=ramp((fore.y-.074f)/.065f);
     const float liftRear=ramp((hind.y-.074f)/.065f);
     const float share=run*approach*(side?-1.f:1.f)/std::max(1.f,liftFront+liftRear);
     for(unsigned rear=0;rear<2;++rear) {
       const float roll=share*(rear?.214f*liftRear:-.210f*liftFront);
       if(std::abs(roll)<1.e-5f)continue;
       const auto chain=Limb(asset,side+2*rear);
       const auto socket=Point(palette,chain.upper,chain.hip);
       const auto centre=XMLoadFloat3(&socket);
       const auto swing=XMMatrixRotationZ(roll);
       const auto move=XMMatrixTranslationFromVector(-centre)*swing*XMMatrixTranslationFromVector(centre);
       for(unsigned bone=chain.upper;bone<=chain.toe;++bone) {
         XMStoreFloat4x4(&palette.joints[bone],XMLoadFloat4x4(&palette.joints[bone])*move);
         XMStoreFloat4x4(&palette.normals[bone],XMLoadFloat4x4(&palette.normals[bone])*swing);
       }
     }
   }
 }
 // At full compression the stifle in the bite and flinch clips drops
 // below the hock. Share the load between the two hips. Lift the trunk
 // once and solve back to the original paw positions on both sides.
 float support=0;
 if(asset==Asset::Wolf && gesture.beast.Active()) {
   const auto& b=gesture.beast;
   const float load=alive*std::clamp(std::max(b.attack.weight,b.reaction.weight),0.f,1.f)*
                    (1-std::clamp(b.moving,0.f,1.f));
   if(load>0.f) {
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
   if(weight<=0 && support<=0)continue;
   const auto leg=Limb(asset,i);
   const auto point=[&](unsigned bone,XMFLOAT3 p){auto value=Point(palette,bone,p);return XMLoadFloat3(&value);};
   const auto hip=point(leg.upper,leg.hip),paw=point(leg.toe,leg.paw);
   auto delta=XMVectorSet(0,-support,0,0);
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
}
