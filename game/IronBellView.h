#pragma once
#include "game/LastVigilView.h"
#include "game/IronBell.h"

namespace ironview {
using namespace northview;
using B=rpg::IronBell;
using Beat=B::Beat;
using E=Renderer::EffectArt;
using P=rpg::Vec2;
constexpr float circle=6.2831853f;
constexpr C copper{1,.57f,.19f,.83f},white{1,.88f,.63f,.89f},red{1,.105f,.025f,.98f},
  aqua{.12f,.97f,.81f,.96f},violet{.76f,.37f,1,.93f};
inline P Radial(P p,float a,float d) {return {p.x+d*std::cos(a),p.z+d*std::sin(a)};}
inline V At(P p,float h=.087f){return Offset(Ground(p),0,h,0);}

// Ground geometry, rather than a camera-facing disc. Use the gameplay
// radius for the outer edge even over the sloping side of the hearth.
inline void Band(Renderer& r,P p,float radius,float width,C color,float fill,float spin=0,bool teeth=false) {
  if(radius<.035f)return;
  const float inner=std::max(.006f,radius-width);
  const int n=radius>4.f?80:40;
  const C wash{color.x,color.y,color.z,fill};
  for(int i=0;i<n;++i) {
    const float a=spin+circle*i/n,b=spin+circle*(i+1)/n;
    const auto x=At(Radial(p,a,radius)),y=At(Radial(p,b,radius));
    r.DrawEffectRibbon(At(Radial(p,a,inner)),x,y,At(Radial(p,b,inner)),wash);
    r.DrawEffectStreak(x,y,.087f,color);
    if(teeth && i%4==0) {
      const auto tip=At(Radial(p,a,radius-.33f),.115f);
      for(float sign:{-1.f,1.f})r.DrawEffectStreak(At(Radial(p,a+sign*.17f/radius,radius-.05f)),tip,.061f,color);
    }
  }
}

inline void Towers(Renderer& r,const B& b,float time) {
  // Three bells outside the playable disc. Each sounds as its wave begins.
  for(int i=0;i<3;++i) {
    const float yaw=(i-1)*.88f;
    const auto foot=Ground(Radial(B::centre,circle*.25f-yaw,11.45f));
    auto at=[&](float x,float h,float z=0.f){return Offset(foot,std::cos(yaw)*x+std::sin(yaw)*z,h,z*std::cos(yaw)-std::sin(yaw)*x);};
    const auto tone=i+1<b.wave?aqua:i+1==b.wave?copper:C{.26f,.21f,.17f,.6f};
    const float age=b.beat==Beat::Waiting?b.elapsed:6.f;
    const float swing=b.wave==i+1?.48f*std::exp(-1.5f*age)*std::sin(7.f*age):0.f;
    for(float d:{-1.f,1.f}) {
      r.DrawMesh(M::Box,at(d*1.41f,2),{.31f,4.6f,.32f},oak,S::Wood,yaw);
      r.DrawSegment(at(d*1.41f,2.9f),at(d*.52f,4),.18f,.18f,oak,S::Wood);
      for(float h:{.45f,2.95f,4.12f})r.DrawMesh(M::Box,at(d*1.41f,h),{.38f,.17f,.39f},bronze,S::ForgedSteel,yaw);
      r.DrawSegment(at(d*1.41f,-.45f),at(d*1.41f,1),.74f,.51f,iron,S::WornMetal);
      Lantern(r,at(d*1.41f,2.71f,-.32f),.1f*std::sin(time*2+i),time,i+1==b.wave);
    }
    r.DrawMesh(M::Box,at(0,4),{3.55f,.26f,.36f},oak,S::Wood,yaw);
    const auto bell=at(1.2f*std::sin(swing),4-1.2f*std::cos(swing));
    r.DrawMesh(M::WatchBell,bell,{2.1f,2.1f,2.1f},bronze,S::WornMetal,yaw,0,visual::ShadowMode::Cast,swing);
    const auto clapper=at(2.53f*std::sin(.84f*swing),4-2.53f*std::cos(.84f*swing));
    r.DrawSegment(bell,clapper,.066f,.06f,iron,S::Metal);
    r.DrawMesh(M::Sphere,clapper,{.24f,.24f,.24f},tone,S::Glow);
    r.DrawEffectGlow(clapper,1.34f,tone);
  }
  for(int j=0;j<8;++j) {
    const float a=circle*(j+.5f)/8.f;
    const auto base=Ground(Radial(B::centre,a,10.3f));
    vigilview::Brazier(r,base,3,time+j*.41f,b.wave==3,.83f);
  }
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,const rpg::GateDrill& gate,float time) {
  const auto& b=gate.bell;
  if(!b.Active())return;
  const auto player=scene.Player().position;
  Towers(r,b,time);
  Band(r,B::centre,B::boundary,.16f,B::Distance(player,B::centre)>8.35f?red:copper,.22f,0,true);
  Band(r,B::centre,.82f,.15f,copper,.12f,time*.21f);
  const auto first=scene.FindActor(B::first+2*(b.wave-1));
  const auto second=scene.FindActor(B::first+2*(b.wave-1)+1);
  if(!first || gate.Finished())return;
  if(b.wave==1 && second) {
    const auto from=At(first->position,first->health>0?1.4f:.28f);
    const auto to=At(second->position,second->health>0?1.4f:.28f);
    const bool link=b.beat==Beat::Linked;
    const auto color=link?red:violet;
    for(int k=0;k<2;++k) {
      auto last=from;
      for(int j=1;j<=24;++j) {
        const float u=j/24.f,f=std::sin(3.14159f*u);
        const V now{from.x+(to.x-from.x)*u,from.y+(to.y-from.y)*u+f*(.65f+.11f*std::sin(u*19-5*time+k*3)),
          from.z+(to.z-from.z)*u+f*.12f*std::cos(u*21-5*time+k*3)};
        r.DrawEffectStreak(last,now,k?.091f:.044f,k?color:white);
        if((j+int(time*12))%8==0)r.DrawEffectGlow(now,.36f,color);
        last=now;
      }
    }
    if(link) {
      const auto p=first->health>0?second->position:first->position;
      Band(r,p,1.4f,.22f,red,.19f,time,true);
      r.DrawEffectSprite(E::Seal,At(p,.7f),1.7f,1.7f,-time,red);
    }
  }
  for(const auto* actor:{first,second})if(actor && actor->health>0 && b.Protected(actor->id)){
    const auto p=actor->position;
    Band(r,p,.83f,.17f,copper,.27f,-time*.8f);
    for(int j=0;j<5;++j) {
      const float a=circle*j/5+time*1.4f;
      r.DrawEffectStreak(At(Radial(p,a,.81f)),At(Radial(p,a+.31f,.65f),1.8f),.058f,copper);
    }
    r.DrawEffectSprite(E::Seal,At(p,2.2f),.53f,.53f,time*.42f,{1,.74f,.38f,.64f});
  }
  if(b.beat==Beat::Track || b.beat==Beat::Locked) {
    const bool lock=b.beat==Beat::Locked;
    Band(r,b.mark,B::blast,B::blast,lock?red:copper,lock?.19f:.093f,-time*.23f,true);
    Band(r,b.mark,B::blast*(1-b.Fraction()),.12f,white,.24f);
    for(int j=0;j<8;++j) {
      const auto v=At(Radial(b.mark,circle*(j+.5f)/8,B::blast));
      if(lock)r.DrawEffectSprite(E::Sparks,Offset(v,0,.35f,0),.54f,.84f,j*.12f,{1,.42f,.15f,.71f});
      r.DrawEffectStreak(v,Offset(v,0,lock?1.05f:.43f,0),.068f,lock?red:copper);
    }
  }
  if(b.beat==Beat::Gather || b.beat==Beat::Surge) {
    const bool moving=b.beat==Beat::Surge;
    const float radius=moving?b.Radius():.93f+.17f*std::sin(8*time);
    Band(r,B::centre,radius,.56f,red,.52f,time*.07f,true);
    if(moving)Band(r,B::centre,radius-.29f,.16f,white,.31f);
    for(int j=0;j<36;++j) {
      const auto p=At(Radial(B::centre,circle*j/36+.11f*time,radius),.2f);
      r.DrawEffectSprite(j%3?E::Flame:E::Sparks,p,.88f,.59f+.34f*std::sin(time*7+j),j+.2f*time,copper);
    }
    if(!moving)r.DrawEffectStreak(At(B::centre),At(B::centre,3.75f*b.Fraction()),.21f,copper);
  } else if(b.beat==Beat::Refuge) {
    Band(r,b.mark,B::sanctuary,B::sanctuary,aqua,.19f,time*.58f,true);
    Band(r,b.mark,B::sanctuary*.73f,.12f,white,.16f,-time);
    const auto pos=At(b.mark,1.42f);
    r.DrawEffectGlow(pos,1.24f,{.12f,.75f,.62f,.48f});
    r.DrawEffectSprite(E::Seal,pos,.92f,.92f,time*.2f,{.35f,.98f,.88f,.72f});
    for(int i=0;i<12;++i) {
      const auto p=At(Radial(b.mark,circle*i/12,B::sanctuary));
      r.DrawEffectStreak(p,Offset(p,0,1.18f+.46f*std::sin(time*4+i),0),.061f,aqua);
    }
    Band(r,B::centre,B::boundary,.61f,red,.27f,time*.04f);
  }
  if(b.flash>0) {
    const float u=1-b.flash/.55f;
    const auto p=b.wave==2?b.mark:b.success?first->position:player;
    const auto color=b.success?aqua:copper;
    r.DrawEffectGlow(At(p,.62f),3.4f*(1-u),color);
    for(int j=0;j<12;++j) {
      const auto v=At(Radial(p,circle*j/12,u*3),.33f+u*(1-u)*5);
      r.DrawEffectSprite(E::Sparks,v,.9f,1.35f,j+u,color);
    }
  }
}
}
