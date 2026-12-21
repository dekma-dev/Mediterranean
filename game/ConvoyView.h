#pragma once
#include "game/CharacterView.h"
#include "game/NorthView.h"
#include <cmath>

namespace convoyview {
using C=rpg::ReliefConvoy;
using P=C::Phase;
using M=visual::Mesh;
using S=visual::Material;
using A=authored::Asset;
using V=DirectX::XMFLOAT3;
using Dye=DirectX::XMFLOAT4;
using E=Renderer::EffectArt;
using northview::Offset;
using northview::Ground;
constexpr Dye oak{.31f,.16f,.075f,1},iron{.17f,.17f,.18f,1},cloth{.56f,.48f,.33f,1},wine{.45f,.08f,.055f,1};
inline rpg::Vec2 Shift(rpg::Vec2 p,float yaw,float side,float forward) {
  return {p.x+side*std::cos(yaw)+forward*std::sin(yaw),p.z+forward*std::cos(yaw)-side*std::sin(yaw)};
}

// A permanent field station beyond the fork. The doorside light and the
// delivered supplies change with the expedition on the same saved character.
inline void Infirmary(Renderer& r,bool delivered,float time) {
  const auto pad=Ground({24,65.6f});
  for(float x:{-2.f,2.f})for(float z:{-1.6f,1.6f}) {
    const auto foot=Ground({pad.x+x,pad.z+z});
    const auto top=Offset(pad,x,2.38f,z);
    r.DrawSegment(Offset(foot,0,-.08f,0),top,.105f,.088f,oak,S::Wood);
    const auto stake=Ground({foot.x+x*.26f,foot.z+z*.44f});
    r.DrawSegment(top,stake,.022f,.022f,cloth,S::WornCloth);
    r.DrawSegment(stake,Offset(stake,0,.26f,0),.06f,.06f,oak,S::Wood);
  }
  for(float side:{-1.f,1.f}) {
    r.DrawMesh(M::Box,Offset(pad,0,2.66f,side*.95f),{4.65f,.067f,2.12f},cloth,S::WornCloth,0,side*.39f);
    r.DrawMesh(M::Box,Offset(pad,0,2.27f,side*1.92f),{4.65f,.27f,.045f},wine,S::WornCloth);
    r.DrawMesh(M::Box,Offset(pad,.55f,1.1f,side*1.65f),{2.96f,2.25f,.046f},cloth,S::WornCloth);
    r.DrawMesh(M::Box,Offset(pad,.55f,.34f,side*1.68f),{2.96f,.18f,.045f},wine,S::WornCloth);
    r.DrawSegment(Offset(pad,2*side,0,0),Offset(pad,2*side,3.18f,0),.085f,.08f,oak,S::Wood);
  }
  r.DrawSegment(Offset(pad,-2.36f,3.06f,0),Offset(pad,2.36f,3.06f,0),.11f,.11f,oak,S::Wood);
  r.DrawAuthoredAsset(A::Bench,Offset(pad,0,0,-.6f),{.82f,.9f,.9f});
  r.DrawAuthoredAsset(A::SackStack,Offset(pad,1,0,.74f),{.85f,.85f,.85f});
  r.DrawAuthoredAsset(A::Barrel,Ground({23.6f,63.12f}),{.84f,.84f,.84f});
  if(delivered) {
    r.DrawAuthoredAsset(A::Chest,Ground({24.7f,63.4f}),{.78f,.78f,.78f});
    northview::Standard(r,Ground({23,67.9f}),time,{.16f,.42f,.34f,1},true);
    northview::Lantern(r,Offset(pad,-2.2f,2.45f,-1.62f),.08f*std::sin(time*2),time,false);
  }
  // Twin stitched stripes on the gable mark the drop from both approaches.
  for(float x:{-.14f,.14f})
    r.DrawMesh(M::Box,Offset(pad,-2.15f,2.59f,x),{.044f,.82f,.17f},wine,S::WornCloth);
}

inline void Drover(Renderer& r,const C& c,float t,float yaw,V bed,float scale) {
  const auto q=Shift(c.Position(),yaw,0,1.52f);
  const float h=rpg::WorldMap::Height(q);
  CharacterOutfit suit;suit.weapon=false;suit.face=HumanFace::Broad;suit.appearance={2,1,0};
  suit.helm=true;suit.gloves=true;suit.classId=rpg::ClassId::Warrior;
  auto walk=animation::Idle(t,2.1f);
  if(c.Paid()) {
    DrawPreparedCharacter(r,q,h,yaw+2.55f,{.26f,.39f,.39f,1},suit,PrepareCharacter(0,0,suit,walk),410);
    return;
  }
  const float phase=std::fmod(c.odometer/1.49f,1.f);
  const float weight=std::clamp(c.pace/2.f,0.f,1.f);
  walk.authoredGait=true;walk.authoredPhase=phase;walk.gaitWeights[0]=weight;
  walk.authoredMotion=playerclips::Sample(playerclips::Clip::WalkForward,phase);
  walk.travel=weight;walk.lean=.14f*weight;walk.hit=c.jolt;
  auto driver=PrepareCharacter(0,std::sin(phase*6.283185f)*weight,suit,walk);
  // Solve the elbow back from the two fixed shaft grips. A short flexible
  // coupling takes the height difference between the wheels and the walker.
  for(auto& arm:driver.pose.arms) {
    using namespace DirectX;
    const float sign=arm.root.x<0?-1.f:1.f;
    const V goal{sign*.337f,1.015f,-.135f};
    const auto root=XMLoadFloat3(&arm.root),delta=XMVectorSubtract(XMLoadFloat3(&goal),root);
    const auto axis=XMVector3Normalize(delta);
    const float d=std::clamp(XMVectorGetX(XMVector3Length(delta)),.16f,.548f);
    const float along=(d*d+.28f*.28f-.27f*.27f)/(2*d);
    const auto pole=XMVectorSet(sign*.34f,0,-1,0);
    const auto normal=XMVector3Normalize(XMVector3Cross(axis,XMVector3Cross(pole,axis)));
    XMStoreFloat3(&arm.joint,root+axis*along+normal*std::sqrt(std::max(0.f,.28f*.28f-along*along)));
    XMStoreFloat3(&arm.end,root+axis*d);
    const auto hand=Shift(q,yaw,arm.end.x,arm.end.z);
    const auto mount=Shift(c.Position(),yaw,sign*.40f,1.15f);
    r.DrawSegment({mount.x,bed.y+.59f*scale,mount.z},{hand.x,h+arm.end.y-.056f,hand.z},.048f,.045f,oak,S::Wood);
  }
  driver.pose.freeHandCurl=.94f;
  DrawPreparedCharacter(r,q,h,yaw,{.26f,.39f,.39f,1},suit,driver,410);
}

inline void Warning(Renderer& r,const C& c,float t) {
  const Dye heat{1,.32f,.06f,.94f},ward{.28f,1,.71f,.9f};
  const auto tint=c.inLane?ward:heat;
  if(c.aim>0 || c.bolt>0) {
    const float u=c.bolt>0?1-c.bolt/C::flight:0;
    const auto at=[&](float f){
      const auto p=c.At(f);
      return Offset(Ground(p),0,1.32f-.42f*f+.36f*std::sin(f*3.14159f),0);
    };
    // Sweep the actual ground. The terrain drops over two metres at the cut.
    for(int i=0;i<20;++i) {
      const auto a=c.At(i*.05f),b=c.At((i+1)*.05f);
      r.DrawEffectStreak(Offset(Ground(a),0,.085f,0),Offset(Ground(b),0,.085f,0),.078f,tint);
      if(i%3==0)r.DrawEffectStreak(at(i*.05f),at((i+1)*.05f),.022f,tint);
    }
    const auto orb=at(u);
    const float pulse=c.bolt>0?1.f:.32f+.68f*std::clamp(1-c.aim/4.f,0.f,1.f);
    r.DrawEffectGlow(orb,.76f*pulse,heat);
    r.DrawSpellVolume(Renderer::SpellMedium::Fire,orb,{0,1,0},{.27f*pulse,.4f*pulse,.27f*pulse},std::fmod(t,1.f),{1,.79f,.46f,.92f},291);
    r.DrawEffectSprite(E::Flame,orb,.36f*pulse,.7f*pulse,t*.4f,{1,.8f,.3f,1});
    if(c.bolt>0)for(int j=0;j<7;++j) {
      const auto a=at(std::max(0.f,u-.034f*j)),b=at(std::max(0.f,u-.034f*(j+1)));
      r.DrawEffectStreak(a,b,.19f-.023f*j,heat);
    }
    r.DrawEffectRing(Offset(Ground(c.At(.55f)),0,.068f,0),.69f,tint);
  }
  if(c.guard>0 || c.jolt>0) {
    const bool saved=c.guard>0;
    const auto p=Offset(Ground(saved?c.catchPoint:c.Position()),0,1,0);
    const float k=saved?c.guard*2:c.jolt/.55f;
    const auto color=saved?ward:heat;
    r.DrawEffectGlow(p,k*1.6f,color);
    if(saved)r.DrawEffectSprite(E::Seal,p,1.7f*k,1.7f*k,.4f*k,color);
    for(int i=0;i<18;++i) {
      const float a=i*2.4f,dx=std::cos(a),dz=std::sin(a);
      auto spark=Offset(p,dx*(1-k)*1.8f,std::sin(k*3.14f)*(.23f+.29f*(i%4)),dz*(1-k)*1.8f);
      r.DrawEffectStreak(spark,Offset(spark,dx*.32f*k,k*.1f,dz*.32f*k),.036f*k,color);
    }
  }
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,float t) {
  const auto& c=scene.World().watch.convoy;
  if(!c.Started())return;
  const auto player=scene.Player().position;
  const auto p=c.Position();
  if(std::hypot(player.x-C::depot.x,player.z-C::depot.z)<46)Infirmary(r,c.Paid(),t);
  if(std::hypot(player.x-p.x,player.z-p.z)>44)return;
  constexpr float scale=.79f;
  const float heading=c.Heading(),yaw=heading+3.14159265f;
  const auto height=[&](float side,float z){return rpg::WorldMap::Height(Shift(p,heading,side,z));};
  const float pitch=std::atan((height(0,.84f)-height(0,-.84f))/1.68f);
  const float roll=std::atan((height(-.66f,0)-height(.66f,0))/1.32f)+c.jolt*.15f*std::sin(t*22);
  const auto base=Offset(Ground(p),0,.03f+(c.damage==3?-.104f:.013f*std::sin(c.odometer*8)),0);
  r.DrawRollingCart(base,yaw,pitch,roll,scale,c.odometer);
  const auto point=[&](float x,float y,float z){
    using namespace DirectX;
    V v;
    XMStoreFloat3(&v,XMVector3TransformCoord(XMVectorSet(x,y,z,1),XMMatrixRotationX(pitch)*XMMatrixRotationZ(roll)*XMMatrixRotationY(yaw)));
    return Offset(base,v.x,v.y,v.z);
  };
  if(!c.Paid()) {
    if(c.damage<3)r.DrawAuthoredAsset(A::Crate,point(-.19f,.6f,.06f),{.64f,.65f,.7f},yaw,3,pitch,roll);
    if(c.damage<2)r.DrawAuthoredAsset(A::SackStack,point(.22f,.62f,.04f),{.41f,.59f,.45f},yaw,3,pitch,roll);
    if(!c.damage)r.DrawAuthoredAsset(A::Chest,point(0,1.04f,.04f),{.56f,.59f,.52f},yaw,3,pitch,roll);
  }
  Drover(r,c,t,heading,base,scale);
  const auto hook=point(.49f,2.1f,.45f);
  r.DrawSegment(point(.49f,.43f,.45f),hook,.049f,.035f,oak,S::Wood);
  r.DrawSegment(hook,point(.83f,2.1f,.45f),.04f,.039f,iron,S::ForgedSteel);
  northview::Lantern(r,point(.8f,2.1f,.45f),std::sin(c.odometer*3)*.17f+std::sin(t*2)*.05f,t,c.Defending());
  if(c.Active()) {
    r.DrawEffectRing(Offset(Ground(p),0,.075f,0),1.01f,c.Defending()?Dye{1,.36f,.12f,.88f}:Dye{.3f,.93f,.86f,.77f});
    if(c.Stopped())r.DrawEffectGlow(point(0,1.49f,0),.37f+.09f*std::sin(t*5),{.3f,1,.86f,.85f});
    if(c.damage) {
      for(unsigned i=0;i<7;++i) {
        const float u=std::fmod(t*.52f+i*.17f,1.f);
        r.DrawEffectSprite(E::Smoke,Offset(base,.33f*std::sin(i+t)+u*.54f,.6f+u*1.85f,.2f*std::cos(i+t)),
                           .7f+u,.82f+u,u,{.25f,.19f,.13f,(1-u)*.58f});
      }
      if(c.Defending())for(unsigned i=0;i<c.damage+1;++i)
        r.DrawEffectSprite(E::Flame,point(.43f*std::cos(i*4.4f),.87f,.27f*std::sin(i*4.4f)),
                            .52f,.94f+.2f*std::sin(i+10*t),.16f,{1,.54f,.18f,.9f});
    }
    Warning(r,c,t);
  }
}
}
