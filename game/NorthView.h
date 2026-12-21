#pragma once
#include "engine/Renderer.h"
#include "game/SceneSnapshot.h"
#include <algorithm>
#include <cmath>

namespace northview {
using N=rpg::NorthRoad;
using P=N::Phase;
using M=visual::Mesh;
using S=visual::Material;
using V=DirectX::XMFLOAT3;
using C=DirectX::XMFLOAT4;
inline constexpr C iron{.18f,.18f,.20f,1},oak{.35f,.2f,.12f,1},bronze{.74f,.51f,.21f,1};
inline V Ground(rpg::Vec2 p) {return {p.x,rpg::WorldMap::Height(p),p.z};}
inline V Offset(V p,float x,float y,float z) {return {p.x+x,p.y+y,p.z+z};}

inline void Lantern(Renderer& r,V hook,float swing,float t,bool danger) {
  const V lamp=Offset(hook,.27f*std::sin(swing),-.29f*std::cos(swing),.05f*std::sin(2*swing));
  const C flame=danger?C{1,.19f,.04f,1}:C{1,.66f,.18f,1};
  r.DrawSegment(hook,Offset(lamp,0,.1f,0),.017f,.017f,bronze,S::WornMetal);
  for(float sign:{-1.f,1.f}) {
    r.DrawMesh(M::Box,Offset(lamp,0,.114f*sign,0),{.175f,.03f,.175f},bronze,S::WornMetal);
    for(float side:{-1.f,1.f})
      r.DrawMesh(M::Box,Offset(lamp,sign*.074f,0,side*.074f),{.018f,.235f,.018f},iron,S::ForgedSteel);
  }
  r.DrawMesh(M::Sphere,lamp,{.121f,.21f,.121f},flame,S::Glow);
  r.DrawEffectGlow(lamp,.41f+.032f*std::sin(t*16),{flame.x,flame.y,flame.z,.76f});
  r.DrawEffectSprite(Renderer::EffectArt::Flame,lamp,.125f,.23f,swing,{1,.84f,.47f,.92f});
}

inline void Runner(Renderer& r,const presentation::ActorFrame& a,const N& n,float t) {
  if(a.health<=0)return;
  const auto base=Ground(a.position);
  const float si=std::sin(a.facing),co=std::cos(a.facing);
  const float step=std::hypot(a.position.x-N::start.x,a.position.z-N::start.z)*4.25f;
  const auto local=[&](float x,float y,float z){
    return Offset(base,x*co+z*si,y+.025f*std::sin(step*2),z*co-x*si);
  };
  r.DrawMesh(M::Box,local(0,1.1f,-.235f),{.36f,.32f,.16f},{.4f,.19f,.09f,1},S::SaddleLeather,a.facing);
  for(float x:{-.115f,.115f})
    r.DrawMesh(M::Box,local(x,1.10f,-.325f),{.03f,.31f,.02f},bronze,S::WornLeather,a.facing);
  r.DrawSegment(local(-.155f,1.02f,-.295f),local(-.31f,1.95f,-.24f),.032f,.032f,oak,S::Wood);
  const auto hook=local(-.56f,1.95f,-.24f);
  r.DrawSegment(local(-.31f,1.95f,-.24f),hook,.035f,.04f,bronze,S::WornMetal);
  Lantern(r,hook,.22f*std::sin(step)+.08f*std::sin(3*t),t,n.phase==P::Running || n.suspicion>.25f);
  if(!n.Fight() && !n.Clear()) {
    const bool alarm=n.looking || n.phase==P::Running || n.suspicion>0;
    const auto c=alarm?C{1,.29f,.08f,.83f}:C{1,.74f,.31f,.72f};
    const auto p=Offset(base,0,2.4f+.05f*std::sin(t*3),0);
    for(float side:{-1.f,1.f})r.DrawEffectStreak(Offset(p,side*.12f,.15f,0),p,.042f,c);
    r.DrawEffectGlow(p,.19f,c);
    r.DrawEffectRing(Offset(base,0,.045f,0),.54f,c);
  }
}

// Articulated cloth strips share an edge and follow the same wind wave.
inline void Standard(Renderer& r,V foot,float t,C cloth,bool raised) {
  const float height=raised?4.25f:3.64f;
  r.DrawSegment(foot,Offset(foot,0,4.37f,0),.098f,.098f,oak,S::Wood);
  for(float y:{.16f,.50f,3.54f,4.25f})
    r.DrawMesh(M::Box,Offset(foot,0,y,0),{.15f,.085f,.15f},bronze,S::WornMetal);
  r.DrawMesh(M::Crystal,Offset(foot,0,4.46f,0),{.15f,.31f,.15f},bronze,S::WornMetal);
  const auto at=[&](float u,float v) {
    const float ripple=std::sin(u*8.3f-4.1f*t)+.36f*std::sin(13*u+2.7f*t);
    return Offset(foot,u*1.6f,height-v-.08f*u+.04f*u*ripple,.13f*u*ripple-.25f*u);
  };
  for(int i=0;i<14;++i) {
    const float a=i/14.f,b=(i+1)/14.f;
    const float len=i>=11?.82f-.11f*(i-10):.82f;
    const auto strip=[&](float y,float h,C dye,S material) {
      const auto x=at(a,y),z=at(b,y);
      const float yaw=-std::atan2(z.z-x.z,z.x-x.x);
      r.DrawMesh(M::Box,at((a+b)*.5f,y),{std::hypot(z.x-x.x,z.z-x.z)+.008f,h,.021f},dye,material,yaw);
    };
    strip(.41f,len,cloth,S::WornCloth);
    for(float side:{-1.f,1.f})strip(.41f+side*(len*.5f-.026f),.045f,bronze,S::Cloth);
    if(i>2 && i<10) {
      const float inset=(3.5f-std::abs(i-6.f))*.063f;
      const auto p=at((a+b)*.5f,.41f);
      r.DrawMesh(M::Box,p,{.123f,2*inset,.039f},bronze,S::Cloth);
    }
  }
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,float t) {
  const auto& n=scene.World().watch.north;
  const auto player=scene.Player().position;
  if(!n.Started() || std::hypot(player.x,player.z-45)>49)return;
  const auto north=Ground(N::signal);
  const bool danger=n.phase==P::Exposed || n.phase==P::Running;
  const bool hidden=n.phase==P::Password;
  const auto flag=n.paid?(hidden?C{.09f,.33f,.51f,1}:danger?C{.29f,.16f,.35f,1}:C{.10f,.37f,.29f,1}):
    danger?C{.6f,.06f,.025f,1}:C{.27f,.10f,.07f,1};
  if(n.Active())for(const auto& actor:scene.Combatants())if(actor.id==N::messenger)Runner(r,actor,n,t);
  // A road lantern remains as the visible starting point for the walking route.
  const auto post=Ground({9.6f,36.4f});
  r.DrawSegment(post,Offset(post,0,2.73f,0),.15f,.15f,oak,S::Wood);
  r.DrawMesh(M::Box,Offset(post,-.30f,2.6f,0),{.92f,.12f,.13f},oak,S::Wood);
  r.DrawSegment(Offset(post,0,1.98f,0),Offset(post,-.55f,2.58f,0),.07f,.07f,bronze,S::Metal);
  Lantern(r,Offset(post,-.63f,2.54f,0),.08f*std::sin(t*2),t,false);
  Standard(r,Ground({-8.75f,54.2f}),t,flag,n.paid);
  const auto centre=Offset(north,0,1.03f,0);
  for(int i=0;i<8;++i) {
    const float a=i*.78539816f,x=std::cos(a),z=std::sin(a);
    const auto ledge=Offset(centre,x*.39f,.04f,z*.39f);
    r.DrawSegment(Offset(centre,x*.20f,-.46f,z*.20f),ledge,.085f,.085f,iron,S::ForgedSteel);
    r.DrawMesh(M::Box,ledge,{.08f,.115f,.334f},bronze,S::WornMetal,-a);
    if(i%2==0)r.DrawSegment(Offset(north,x*.36f,-.05f,z*.36f),Offset(centre,-x*.09f,-.12f,-z*.09f),.085f,.085f,iron,S::Metal);
  }
  r.DrawMesh(M::Sphere,Offset(centre,0,-.17f,0),{.73f,.4f,.73f},iron,S::ForgedSteel);
  const auto c=n.paid?(hidden?C{.23f,.69f,1,1}:danger?C{.98f,.54f,.17f,1}:C{.24f,1,.65f,1}):
    n.Clear()?C{1,.8f,.3f,1}:C{1,.22f,.03f,1};
  const float scale=n.paid?1.36f:n.raising>0?.6f+1-n.raising/N::signalTime:danger?.94f:.48f;
  r.DrawEffectGlow(Offset(centre,0,.14f,0),.84f*scale,{c.x,c.y,c.z,.57f});
  for(unsigned i=0;i<5;++i) {
    const float u=t*6+5.4f*i;
    const float h=(.96f+.2f*std::sin(u))*scale;
    r.DrawEffectSprite(Renderer::EffectArt::Flame,Offset(centre,.14f*std::sin(i*4.2f),.32f*h,.12f*std::cos(i*4.2f)),
                       .27f+.21f*scale,h,.12f*std::sin(u*.32f),{c.x,c.y,c.z,.81f});
  }
  for(unsigned i=0;i<18;++i) {
    const float life=std::fmod(t*.52f+i*.133f,1.f);
    auto p=Offset(centre,.23f*std::sin(7*i+life*3)+.49f*life,life*scale*2.52f,.18f*std::cos(i+life));
    r.DrawEffectSprite(Renderer::EffectArt::Sparks,p,.085f,.13f,t+i,{c.x,c.y,c.z,1-life});
  }
  if(n.Clear() && !n.paid)r.DrawEffectRing(Offset(north,0,.07f,0),.79f,{1,.75f,.21f,.8f});
}
}
