#pragma once
#include "game/ConvoyView.h"

namespace crossingview {
using N=rpg::NightCrossing;
using namespace northview;
using convoyview::Shift;

// One gait clock keeps both walkers at the same speed. The scout leans
// on the bearer and puts weight on his good leg on alternate steps.
inline void Walkers(Renderer& r,const N& n,float t,bool home) {
  const auto p=home?rpg::Vec2{1.84f,-7.25f}:n.Position();
  const float yaw=home?-2.55f:n.Heading(),speed=home?0:n.step;
  const float phase=std::fmod(n.u*19.8f,1.f),stride=std::sin(phase*6.2831853f);
  const float weight=std::min(1.f,speed/.96f);
  for(int i=0;i<2;++i) {
    const bool hurt=i==0;
    const float side=hurt?-1.f:1.f;
    auto wear=CharacterOutfit{};
    wear.weapon=false;wear.helm=hurt;wear.face=HumanFace::Broad;
    wear.appearance={2,1,0};wear.gloves=!hurt;wear.armor=hurt;
    auto a=animation::Idle(t,i+1.f);
    a.authoredGait=true;a.authoredPhase=phase;
    a.gaitWeights[0]=weight;
    a.authoredMotion=playerclips::Sample(playerclips::Clip::WalkForward,phase);
    a.travel=weight;a.lean=hurt?.24f+.11f*(1-n.breath):.057f;
    a.bank=hurt?-.12f-.05f*weight*stride:.06f;
    auto actor=PrepareCharacter(0,stride*weight,wear,a);
    actor.showHeldItems=false;
    const auto q=Shift(p,yaw,.324f*side,hurt?-.075f:.025f);
    const float ground=rpg::WorldMap::Height(q);
    for(auto& arm:actor.pose.arms) {
      const auto root=arm.root;
      if(root.x*side<0) {
        // The inside arms cross behind the partner's shoulders and waist.
        arm.joint={root.x-side*.18f,root.y+(hurt?.08f:-.235f),root.z-.175f};
        arm.end={arm.joint.x-side*.215f,arm.joint.y-.052f,arm.joint.z+.135f};
      } else if(!hurt) {
        arm.joint={root.x+.115f,root.y-.23f,root.z+.07f};
        arm.end={arm.joint.x+.11f,arm.joint.y+.015f,arm.joint.z+.226f};
        const auto hand=Shift(q,yaw,arm.end.x,arm.end.z);
        const V hook{hand.x,ground+arm.end.y-.046f,hand.z};
        if(n.lit || home)Lantern(r,hook,.12f*weight*stride,t,false);
        else {
          r.DrawSegment(hook,Offset(hook,0,-.22f,0),.013f,.013f,bronze,S::Metal);
          r.DrawMesh(M::Box,Offset(hook,0,-.29f,0),{.17f,.22f,.17f},iron,S::WornMetal,yaw);
        }
        r.AddCombatLight(Offset(hook,0,-.29f,0),5.4f,{1,.55f,.17f},(home?1:n.light)*(4.4f+.17f*std::sin(t*11)));
      }
    }
    DrawPreparedCharacter(r,q,ground,yaw,hurt?C{.48f,.19f,.11f,1}:C{.28f,.48f,.49f,1},wear,actor,425+i);
  }
}

inline void Sector(Renderer& r,const N& n,unsigned i,float t) {
  const auto p=N::posts[i];
  const float yaw=n.Facing(i);
  const float alert=n.exposure[i]/N::notice;
  const auto lamp=Offset(Ground(Shift(p,yaw,0,.49f)),0,1.79f,0);
  Lantern(r,lamp,.06f*std::sin(t*3),t,alert>.24f);
  r.SetSearchBeam(i,Offset(Ground(p),0,1.5f,0),N::reach,yaw,N::halfArc,alert);
  r.AddCombatLight(Offset(lamp,0,-.25f,0),2.35f,{1,.37f,.14f},2.2f);
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,float t) {
  const auto& n=scene.World().watch.night;
  const auto hero=scene.Player().position;
  if(n.Home()) {
    if(std::hypot(hero.x,hero.z+8)<30) {
      Walkers(r,n,t,true);
      Standard(r,Ground({2.9f,-7.1f}),t,n.alarm?C{.48f,.17f,.07f,1}:C{.1f,.41f,.32f,1},true);
      r.DrawAuthoredAsset(authored::Asset::Chest,Ground({2.6f,-6.65f}),{.66f,.66f,.66f},.7f);
    }
    return;
  }
  if(!n.Active() || n.distance>37)return;
  Walkers(r,n,t,false);
  for(unsigned i=0;i<2;++i)if(!(n.alarm&(1u<<i)))Sector(r,n,i,t);
  for(int k=1;k<=14;++k) {
    const float u=n.u+.021f*k;
    if(u>=1)break;
    const float beat=.65f+.25f*std::sin(k-t*4);
    r.DrawEffectStreak(Offset(Ground(N::Path(u)),0,.07f,0),Offset(Ground(N::Path(u+.009f)),0,.07f,0),
                       .055f,{.45f,.88f,1,beat});
  }
  const auto stop=Ground(N::exit);
  r.DrawAuthoredAsset(authored::Asset::Handcart,Ground({N::exit.x+1.8f,N::exit.z}),{.8f,.8f,.8f},-.44f);
  r.DrawSegment(Offset(stop,-1.5f,0,0),Offset(stop,-1.5f,2.65f,0),.095f,.082f,oak,S::Wood);
  r.DrawSegment(Offset(stop,-1.6f,2.5f,0),Offset(stop,-.8f,2.5f,0),.08f,.06f,oak,S::Wood);
  const auto lamp=Offset(stop,-.85f,2.48f,0);
  Lantern(r,lamp,.13f*std::sin(t*2),t,false);
  r.AddCombatLight(Offset(lamp,0,-.31f,0),5.8f,{1,.65f,.25f},5.2f);
  for(int i=0;i<32;++i) {
    const auto point=[&](int k){return Offset(Ground(Shift(N::exit,k*.19634954f,0,1.42f)),0,.08f,0);};
    r.DrawEffectStreak(point(i),point(i+1),.069f,{.38f,.95f,.8f,.69f});
  }
}
}
