#pragma once
#include "engine/Renderer.h"
#include "game/SceneSnapshot.h"

namespace watchview {
inline void Draw(Renderer& r,const presentation::SceneSnapshot& s,float time) {
  using W=rpg::GateWatch;using M=visual::Mesh;using S=visual::Material;
  using DirectX::XMFLOAT3;using DirectX::XMFLOAT4;
  const auto& w=s.World().watch;
  if(!w.Posted() && !w.Paid())return;
  if(std::hypot(s.Player().position.x-W::bell.x,s.Player().position.z-W::bell.z)>48)return;
  constexpr XMFLOAT4 bronze{.64f,.42f,.17f,1},brass{.92f,.70f,.30f,1},iron{.22f,.24f,.26f,1};
  constexpr XMFLOAT4 oak{.34f,.19f,.085f,1},rope{.73f,.54f,.3f,1};
  const auto floor=rpg::WorldMap::Height(W::bell);
  const auto b=[&](float x,float y,float z=0.f){return XMFLOAT3{W::bell.x+x,floor+y,W::bell.z+z};};
  // Cantilever with an iron-banded oak yoke, mounted on existing masonry.
  r.DrawMesh(M::Box,b(0,2.58f,.30f),{1.49f,.16f,.38f},oak,S::Wood);
  for(float side:{-1.f,1.f}) {
    r.DrawMesh(M::Box,b(side*.60f,2.22f,.49f),{.11f,.87f,.13f},oak,S::Wood);
    r.DrawMesh(M::Box,b(side*.60f,2.58f,.30f),{.145f,.18f,.42f},iron,S::ForgedSteel);
    r.DrawSegment(b(side*.60f,1.94f,.45f),b(side*.60f,2.55f,-.1f),.078f,.078f,iron,S::ForgedSteel);
    r.DrawMesh(M::Sphere,b(side*.60f,2.57f,.07f),{.066f,.066f,.055f},brass,S::WornMetal);
  }
  const float age=W::arrivalTime-w.arrival;
  const float swing=w.arrival>0?.43f*std::exp(-age*1.44f)*std::sin(age*10.3f):
    w.work>0?.085f*std::sin(time*20):.012f*std::sin(1.65f*time);
  const auto pendulum=[&](float depth){return b(std::sin(swing)*depth,2.56f-depth*std::cos(swing),-.045f);};
  r.DrawSegment(b(-.67f,2.56f,-.045f),b(.67f,2.56f,-.045f),.094f,.094f,iron,S::Metal);
  r.DrawMesh(M::WatchBell,pendulum(.48f),{.86f,.86f,.86f},bronze,S::WornMetal,0,0,visual::ShadowMode::Cast,swing);
  const auto tongue=b(.52f*std::sin(swing*1.2f),1.60f,-.045f);
  r.DrawSegment(pendulum(.46f),tongue,.042f,.042f,iron,S::Metal);
  r.DrawMesh(M::Sphere,tongue,{.145f,.15f,.145f},iron,S::ForgedSteel);
  const auto tail=b(-.5f+.022f*std::sin(3*time),w.cut?2.16f:.75f,-.12f);
  r.DrawSegment(b(-.5f,2.53f,-.056f),tail,.042f,.042f,rope,S::Cloth);
  if(!w.cut) {
    r.DrawMesh(M::Sphere,tail,{.11f,.15f,.11f},rope,S::WornCloth);
    if(w.CanRing()) {
      const float f=.55f+.20f*std::sin(time*3);
      r.DrawEffectStreak(b(-.5f,1.35f,-.13f),tail,.053f,{1,.72f,.27f,f});
      r.DrawEffectRing(b(0,.065f),.75f,{1,.74f,.29f,f*.65f});
    }
  } else {
    for(int n=0;n<4;++n)r.DrawSegment(tail,b(-.5f+(n-1.5f)*.028f,2.05f,-.095f-n*.02f),.012f,.01f,rope,S::Cloth);
  }
  if(w.arrival>0 || w.alarm>0) {
    const float k=w.rung?1.f:w.alarm/W::soundTime;
    const float pulsing=.53f+.27f*std::sin(time*13.f);
    r.DrawEffectSprite(Renderer::EffectArt::Flame,b(0,2.08f,-.34f),.25f+.40f*k,.56f+.44f*k,0,{1,.42f,.09f,pulsing});
    if(w.alarm && w.lanterns.Paid() && !w.lanterns.diversionUsed) {
      // The farm signal converges on the bell at exactly the lookout deadline.
      const float angle=time*3.5f;
      const auto spark=[&](float u,float a) {
        return b(std::cos(a)*1.6f*(1-u),2.15f+3.8f*(1-u),std::sin(a)*1.6f*(1-u));
      };
      for(float sign:{-1.f,1.f})for(int i=0;i<10;++i) {
        const float f=i*.1f;
        const auto point=spark(k,sign*(angle-f));
        if(!i)r.DrawEffectGlow(point,.47f,{.22f,1,.8f,.83f});
        r.DrawEffectStreak(point,spark(k,sign*(angle-f-.1f)),.115f*(1-f),{.29f,1,.91f,.84f});
      }
    }
    if(w.rung) {
      const float rise=std::min(1.f,age*2);
      r.DrawEffectStreak(b(0,2.38f),b(0,2.38f+rise*4),.085f,{1,.38f,.074f,.7f});
      for(unsigned i=0;i<14;++i) {
        const float u=std::fmod(.64f*age+i*.0714f,1.f);
        const auto p=b(.42f*std::sin(i*53.f+u*4),2.57f+u*rise*4,.3f*std::cos(i*36.f));
        r.DrawEffectSprite(Renderer::EffectArt::Sparks,p,.18f,.23f,time+i,{1,.62f,.23f,.8f*(1-u)});
      }
    }
  }
  const auto tableHeight=rpg::WorldMap::Height(W::ledger);
  const auto t=[&](float x,float y,float z=0.f){return XMFLOAT3{W::ledger.x+x,tableHeight+y,W::ledger.z+z};};
  // Desk at the corner of the hall. The ledger disappears on collection.
  r.DrawMesh(M::Box,t(0,.8f),{1.08f,.09f,.7f},oak,S::Wood);
  for(float side:{-1.f,1.f}) {
    for(float end:{-1.f,1.f})r.DrawMesh(M::Box,t(.42f*side,.35f,.235f*end),{.083f,.93f,.083f},oak,S::Wood);
    r.DrawMesh(M::Box,t(.43f*side,.806f),{.073f,.104f,.71f},iron,S::Metal);
  }
  if(w.Posted()) {
    r.DrawMesh(M::Box,t(0,.9f),{.52f,.10f,.4f},{.42f,.105f,.055f,1},S::WornLeather,.2f);
    for(float side:{-1.f,1.f})
      r.DrawMesh(M::Box,t(.113f*side,.96f,-.023f*side),{.216f,.024f,.362f},{.9f,.8f,.57f,1},S::Cloth,.2f);
    r.DrawMesh(M::Sphere,t(.1f,.982f,-.085f),{.071f,.018f,.075f},{.64f,.08f,.025f,1},S::WornCloth);
    if(w.Clear()) {
      r.DrawEffectRing(t(0,.08f),.86f,{1,.75f,.24f,.6f});
      for(int n=0;n<8;++n) {
        const float y=std::fmod(time*.6f+.125f*n,1.f);
        r.DrawEffectSprite(Renderer::EffectArt::Sparks,t(.18f*std::sin(n*14.f+y),1+y,.12f*std::cos(float(n))),
                           .095f,.13f,n+time,{1,.8f,.31f,1-y});
      }
    }
  }
}
}
