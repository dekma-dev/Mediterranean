#pragma once
#include "game/ConvoyView.h"
#include "game/BrokenSeal.h"

namespace sealview {
using namespace northview;
using R=rpg::BrokenSeal;
using E=Renderer::EffectArt;
using A=authored::Asset;
using convoyview::Shift;
inline constexpr C blue{.3f,.84f,1,.91f},ember{1,.32f,.067f,.94f},jade{.35f,1,.68f,.83f};
inline constexpr float tau=6.28318531f;

// Sample the terrain itself, including the full damage boundary on slopes.
inline void Circle(Renderer& r,rpg::Vec2 p,float radius,C col,float width,float part=1) {
  const auto q=[&](int i) {
    return Offset(Ground(Shift(p,i*tau*part/44,0,radius)),0,.075f,0);
  };
  for(int i=0;i<44;++i)r.DrawEffectStreak(q(i),q(i+1),width,col);
}

inline void Press(Renderer& r,const R& s,float t) {
  const auto base=Ground(R::press);
  const auto pos=[&](float x,float y,float z){return Offset(base,x,y,z);};
  r.DrawAuthoredAsset(A::Crate,base,{1.03f,1.08f,1.03f},.05f);
  r.DrawMesh(M::Box,pos(0,.77f,0),{.98f,.073f,.79f},oak,S::Wood,.05f);
  for(float sign:{1.f,-1.f}){
    r.DrawSegment(pos(.37f*sign,.75f,-.22f),pos(.37f*sign,1.62f,-.22f),.055f,.047f,iron,S::WornMetal);
    r.DrawSegment(pos(.37f*sign,1.52f,-.22f),pos(.37f*sign,1.6f,-.22f),.078f,.078f,bronze,S::Metal);
  }
  r.DrawSegment(pos(-.46f,1.57f,-.22f),pos(.46f,1.57f,-.22f),.072f,.072f,bronze,S::Metal);
  r.DrawSegment(pos(0,.96f,-.22f),pos(0,1.76f,-.22f),.044f,.044f,iron,S::ForgedSteel);
  r.DrawSegment(pos(-.39f,1.7f,-.22f),pos(.39f,1.8f,-.22f),.037f,.037f,oak,S::Wood);
  const auto face=pos(0,1.21f,-.1f);
  r.DrawSegment(pos(0,1.21f,-.18f),face,.336f,.33f,iron,S::ForgedSteel);
  for(int i=0;i<3;++i) {
    const auto point=[&](float a,float bias){
      const auto radius=.276f-.089f*i+bias;
      return Offset(face,radius*std::sin(a),radius*std::cos(a),.02f);
    };
    for(int k=0;k<18;++k)r.DrawSegment(point(k*tau/18,0),point((k+1)*tau/18,0),.025f,.025f,bronze,S::Metal);
    const float a=s.ring[i]*tau/6;
    r.DrawEffectStreak(point(a,-.04f),point(a,.04f),.047f,s.ring[i]?ember:jade);
  }
  if(!s.Seal()) {
    r.DrawEffectGlow(pos(0,1.2f,.1f),.64f+.09f*std::sin(t*5),{1,.72f,.32f,.68f});
    Circle(r,R::press,.82f,{1,.65f,.25f,.83f},.042f);
  }
}

inline void Soot(Renderer& r,const R& s,float t) {
  r.DrawAuthoredAsset(A::Chest,Ground(R::cache),{.94f,.92f,.87f},-.57f);
  if(s.wick)return;
  const auto start=R::prints[0];
  for(unsigned i=0;i<=s.tracks;++i) {
    const auto a=i?R::prints[i-1]:rpg::Vec2{start.x-.96f,start.z+1.65f};
    const auto b=i==3?R::cache:R::prints[i];
    const float yaw=std::atan2(b.x-a.x,b.z-a.z);
    const float distance=std::hypot(b.x-a.x,b.z-a.z);
    const int count=int(std::ceil(distance/.59f));
    for(int j=0;j<count;++j) {
      const float sign=j%2?1.f:-1.f;
      const auto step=Shift(a,yaw,sign*.115f,(.4f+j)*distance/count);
      const float angle=yaw+sign*.18f;
      const auto q=Offset(Ground(step),0,.039f,0);
      const C soot{.052f,.043f,.038f,1};
      r.DrawMesh(M::Box,Offset(Ground(Shift(step,angle,0,-.13f)),0,.038f,0),{.15f,.033f,.12f},soot,S::WornLeather,angle);
      r.DrawMesh(M::Box,q,{.17f,.035f,.192f},soot,S::WornLeather,angle);
      if(i==s.tracks) {
        const auto heel=Offset(Ground(Shift(step,angle,0,-.18f)),0,.072f,0);
        r.DrawEffectStreak(heel,Offset(q,0,.033f,0),.144f,{.31f,.8f,1,.56f+.38f*std::sin(t*6-j)});
      }
    }
  }
  const auto mark=Offset(Ground(s.TrailGoal()),0,s.tracks==3?.98f:.22f,0);
  r.DrawEffectGlow(mark,.62f+.17f*std::sin(t*4),blue);
  for(int i=0;i<4;++i) {
    const float u=std::fmod(t*.66f+.25f*i,1.f);
    r.DrawEffectSprite(E::Sparks,Offset(mark,.23f*std::sin(i*4+u),u,.24f*std::cos(i*4+u)),.16f,.25f,u,{.5f,.86f,1,1-u});
  }
  Circle(r,s.TrailGoal(),.63f,blue,.036f);
}

inline void Snare(Renderer& r,const R& s,unsigned i,float t) {
  if(i && !s.wick)return;
  const auto p=s.Device(i);
  const bool armed=s.Armed(i);
  const float flash=s.pulse[i],rise=4*flash*(1-flash);
  const float k=armed?1.f:.22f+.78f*flash*flash;
  if(flash>0) {
    const auto anchor=Offset(Ground(p),0,.15f+rise,0);
    r.DrawEffectGlow(anchor,2.1f*flash,blue);
    r.AddCombatLight(anchor,3.5f,{.28f,.73f,1},5*flash);
    for(int j=0;j<12;++j) {
      const auto tip=Offset(Ground(Shift(p,j*tau/12,0,.37f+.9f*flash)),0,.14f+rise*1.85f,0);
      r.DrawEffectStreak(Offset(Ground(Shift(p,j*tau/12,0,R::snare)),0,.08f,0),tip,.043f*flash,blue);
    }
  }
  for(int j=0;j<24;++j) {
    const auto pos=[&](int h){return Offset(Ground(Shift(p,h*tau/24,0,R::snare*k)),0,.048f+rise*1.53f,0);};
    r.DrawSegment(pos(j),pos(j+1),.033f,.033f,bronze,S::WornLeather);
    if(armed && j%6==0) {
      r.DrawSegment(pos(j),Offset(pos(j),0,.26f,0),.053f,.032f,oak,S::Wood);
      if(armed)r.DrawEffectGlow(Offset(pos(j),0,.26f,0),.32f,blue);
    }
  }
  if(!armed)return;
  Circle(r,p,R::snare,blue,.056f);
  const float blink=.58f+.38f*std::sin(t*5);
  for(int j=0;j<4;++j) {
    const auto pos=[&](float x,float z){return Offset(Ground(Shift(p,j*tau/4,x,z)),0,.09f,0);};
    for(float side:{-1.f,1.f})r.DrawEffectStreak(pos(side*.25f,1.26f),pos(0,.94f),.05f,{.46f,.94f,1,blink});
  }
}

inline void Powder(Renderer& r,const R& s,unsigned i,float t) {
  const auto p=s.Device(i);
  const auto q=Ground(p);
  const auto at=[&](float x,float y,float z){return Offset(q,x,y,z);};
  if(s.pulse[i]>0) {
    const float k=s.pulse[i],age=1-k;
    const bool blast=s.spent&(1u<<i);
    const auto tint=blast?ember:jade;
    const auto origin=at(0,.7f,0);
    r.AddCombatLight(origin,blast?6.6f:3.1f,{tint.x,tint.y,tint.z},k*k*11);
    r.DrawEffectGlow(origin,k*(blast?4.7f:1.54f),tint);
    Circle(r,p,.28f+(blast?R::blast:1.6f)*(1-k*k),{tint.x,tint.y,tint.z,k},k*.19f);
    for(int j=0;j<(blast?27:10);++j) {
      const float a=j*2.4f;
      const auto debris=[&](float u) {
        const float d=(blast?3.1f:1.1f)*u*(.57f+.11f*(j%6));
        return at(d*std::sin(a),.67f+u*((blast?4.4f:2.1f)+.48f*(j%8)-u*7.4f),d*std::cos(a));
      };
      const auto tip=debris(age);
      if(tip.y<q.y)continue;
      r.DrawEffectStreak(tip,debris(std::max(0.f,age-.07f)),.056f*k,tint);
      if(blast && j%3==0) {
        r.DrawEffectSprite(E::Flame,tip,1.22f*k,1.89f*k,a,{1,.7f,.28f,k});
        r.DrawMesh(M::Box,tip,{.08f,.089f,.32f},oak,S::Wood,a,age*8,visual::ShadowMode::Cast,a*age);
      }
    }
  }
  if(s.spent&(1u<<i)) {
    for(int j=0;j<8;++j) {
      const float a=j*2.4f,u=std::fmod(t*.65f+j*.125f,1.f);
      r.DrawMesh(M::Box,at(.64f*std::sin(a),.06f,.64f*std::cos(a)),{.17f,.08f,.65f},iron,S::Wood,a+.5f);
      if(s.Paid())continue;
      r.DrawEffectSprite(E::Smoke,at(.24f*std::cos(a)+u*.6f,u*2.4f,.34f*std::sin(a)),
                         .6f+u,.64f+u*.9f,u,{.24f,.17f,.14f,.59f*(1-u)});
      if(j<3)r.DrawEffectSprite(E::Flame,at(.39f*std::cos(a),.27f,.35f*std::sin(a)),.35f,.59f+.1f*std::sin(t*8+j),a,{1,.46f,.17f,.81f});
    }
    if(!s.Paid())r.AddCombatLight(at(0,.68f,0),2.2f,{1,.3f,.06f},2.5f);
    return;
  }
  if(s.Paid()) {
    r.DrawAuthoredAsset(A::Barrel,Ground({3.52f,-6.61f+.91f*i}),{1,1,1},i*1.4f);
    return;
  }
  r.DrawAuthoredAsset(A::Barrel,q,{1,1,1},i*1.4f);
  r.DrawAuthoredAsset(A::SackStack,at(.52f,0,-.45f),{.73f,.83f,.73f},-.74f);
  if(!s.Armed(i)) {
    if(s.Fighting())Circle(r,p,.87f,jade,.035f);
    return;
  }
  // The glowing end travels down a physical fuse towards the lid.
  const float left=1-s.clock/R::Fuse(i);
  const auto point=[&](float a){return at(a*(i?1.f:-1.f),1.03f+.42f*std::sin(a*2.9f),.42f*a);};
  for(int j=0;j<12;++j)r.DrawSegment(point(left*j/12),point(left*(j+1)/12),.028f,.028f,bronze,S::Cloth);
  if(!s.Fighting())return;
  const auto spark=point(left);
  const float flash=.65f+.34f*std::sin(t*(6+13*(1-left)));
  r.AddCombatLight(spark,3.9f,{1,.32f,.05f},3.f+flash);
  r.DrawEffectGlow(spark,.85f+.4f*flash,ember);
  r.DrawEffectSprite(E::Flame,Offset(spark,0,.13f,0),.24f,.53f,.14f,{1,.65f,.28f,1});
  for(int j=0;j<9;++j) {
    const float u=std::fmod(t*2.3f+j*.11f,1.f),a=j*2.4f;
    const auto trail=[&](float k){return Offset(spark,k*.52f*std::cos(a),k*(1.83f-1.9f*k),k*.4f*std::sin(a));};
    r.DrawEffectStreak(trail(u),trail(u+.09f),.033f,{1,.78f,.29f,1-u});
  }
  Circle(r,p,R::blast,{1,.17f,.044f,.52f+.33f*flash},.066f);
  Circle(r,p,R::blast-.15f,{1,.76f,.22f,.86f},.071f,left);
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,float t) {
  const auto& w=scene.World().watch;
  if(!w.night.Home())return;
  const auto& s=w.raid;
  const auto hero=scene.Player().position;
  if(std::hypot(hero.x,hero.z+16)>44)return;
  if(s.Searching()) {
    Press(r,s,t);Soot(r,s,t);
    return;
  }
  if(s.Waiting())return;
  if(s.Report() || s.Paid()) {
    Standard(r,Ground(s.Site()),t,s.west?C{.25f,.46f,.77f,1}:C{.52f,.17f,.09f,1},true);
    if(s.west)r.DrawAuthoredAsset(A::Chest,Ground({-8.91f,-26.03f}),{.78f,.87f,.89f},.62f);
  }
  for(unsigned i=0;i<2;++i) {
    if(!s.west && (w.defence.Dormant() || (s.spent&(1u<<i))))Powder(r,s,i,t);
    else if(s.Fighting() || s.Marching())Snare(r,s,i,t);
  }
}
}
