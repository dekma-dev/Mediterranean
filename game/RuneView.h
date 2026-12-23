#pragma once
#include "engine/Renderer.h"
#include "game/Runes.h"
#include "game/SceneSnapshot.h"

namespace runeview {
using V=DirectX::XMFLOAT3;
using C=DirectX::XMFLOAT4;
using Art=Renderer::EffectArt;
using Flash=rpg::RuneState::Flash;
constexpr float circle=6.28318530718f;
inline V At(rpg::Vec2 p,float h){return {p.x,rpg::WorldMap::Height(p)+h,p.z};}
inline V Orbit(V p,float a,float d,float h) {return {p.x+d*std::cos(a),p.y+h,p.z+d*std::sin(a)};}
inline V Floor(V p,float a,float d) {
  auto v=Orbit(p,a,d,0);
  v.y=rpg::WorldMap::Height({v.x,v.z})+.093f;
  return v;
}
inline void Filament(Renderer& r,V p,V q,float width,C c) {
  r.DrawEffectStreak(p,q,width,c);
  r.DrawEffectStreak(p,q,width*.27f,{1,.94f,.8f,c.w});
}

// A short molten fracture followed by separate jets and ballistic cinders.
// Keep the bright material below the target plate.
inline void Ember(Renderer& r,V p,float t) {
  const float f=1-t,d=1-f*f*f*f;
  const C lava{1,.16f,.025f,.73f*f},brass{1,.49f,.095f,.58f*f};
  if(t<.36f)r.DrawEffectGlow(Orbit(p,0,0,.73f),2.24f,{1,.27f,.06f,.43f*(1-t/.36f)});
  for(int i=0;i<9;++i) {
    const float a=circle*i/9.f+.13f*std::sin(i*13.f),reach=d*(2.08f+.48f*std::sin(i*71.f));
    const auto mid=Floor(p,a+.17f,reach*.52f),end=Floor(p,a,reach);
    Filament(r,Floor(p,a,reach*.13f),mid,.126f,lava);
    Filament(r,mid,end,.076f,lava);
    const float rise=std::sin(3.14159265f*t);
    const auto jet=Orbit(end,a,-.22f*t,.15f+rise*.33f);
    r.DrawEffectSprite(Art::Flame,jet,.40f*f+.16f,.86f*rise+.47f,-.33f*std::cos(a),brass);
    r.DrawEffectSprite(Art::Sparks,Orbit(end,a,t*.6f,t*f*(4.f+3.f*std::cos(i*36.f))),
                       .48f,.73f,a+4*t,brass);
  }
}

// Draw one main channel, then two shorter forks. The fork positions stay
// fixed between strikes so an uncapped frame rate cannot change their shape.
inline void Arc(Renderer& r,V a,V b,float seed,float width,float alpha,float lift) {
  auto last=a;
  for(int i=1;i<=15;++i) {
    const float u=i/15.f,env=u*(1-u)*4,phase=i*19.f+seed;
    const V p{a.x+(b.x-a.x)*u+env*.25f*std::sin(phase*1.71f),
      a.y+(b.y-a.y)*u+env*(lift+.19f*std::cos(phase*2.77f)),
      a.z+(b.z-a.z)*u+env*.29f*std::sin(phase*3.14f)};
    Filament(r,last,p,width,{.16f,.63f,1,alpha});
    if(i==6 || i==10) {
      const auto fork=Orbit(p,phase,.47f,-.26f);
      r.DrawEffectStreak(p,fork,width*.41f,{.55f,.85f,1,alpha});
      r.DrawEffectStreak(fork,Orbit(fork,phase-.81f,.31f,-.54f),width*.21f,{.55f,.85f,1,alpha});
    }
    last=p;
  }
}
inline void Storm(Renderer& r,V start,V p,float t) {
  const float f=1-t;
  const V strike=Orbit(p,0,0,.86f);
  const float second=t>.23f?1.f:0.f;
  if(t<.63f) {
    Arc(r,Orbit(start,0,0,.4f),strike,2+second,.119f,f,1.14f);
    Arc(r,Orbit(p,1.7f,.96f,5.9f),strike,9+second,.218f,f,0);
    r.DrawEffectGlow(strike,2.23f,{.16f,.49f,1,.69f*f});
  }
  for(int i=0;i<10;++i) {
    const float a=circle*i/10;
    const auto tip=Orbit(p,a,.38f+1.5f*t,4.5f*f*t);
    r.DrawEffectStreak(Orbit(tip,a,-.41f,.44f*t),tip,.081f,{.48f,.83f,1,f});
    r.DrawEffectSprite(Art::Ice,tip,.31f,.55f,a+3*t,{.54f,.88f,1,.78f*f});
  }
}

inline void Ward(Renderer& r,V p,float time,float force) {
  for(int i=0;i<8;++i) {
    const float a=circle*i/8.f+.84f*time;
    const float radius=.78f+.19f*force;
    const auto left=Orbit(p,a-.33f,radius,1.18f),right=Orbit(p,a+.33f,radius,1.18f);
    const auto top=Orbit(p,a,radius,1.44f),low=Orbit(p,a,radius,.46f-.29f*force);
    r.DrawEffectRibbon(left,top,right,low,{1,.54f,.16f,.056f+.15f*force});
    const C edge{1,.73f,.28f,.29f+.62f*force};
    r.DrawEffectStreak(left,top,.042f,edge);
    r.DrawEffectStreak(top,right,.042f,edge);
    r.DrawEffectStreak(low,left,.027f,edge);
    r.DrawEffectStreak(low,right,.027f,edge);
    if(force>.07f)r.DrawEffectSprite(Art::Sparks,top,.36f,.84f,a,edge);
  }
}
inline void Reprisal(Renderer& r,V from,V to,float t) {
  const float f=1-t;
  for(int j=0;j<3;++j) {
    auto last=Orbit(from,0,0,.94f);
    for(int i=1;i<=15;++i) {
      const float u=i/15.f,env=4*u*(1-u);
      V centre{from.x+(to.x-from.x)*u,from.y+(to.y-from.y)*u+1+env*.45f,from.z+(to.z-from.z)*u};
      const auto p=Orbit(centre,2.094395f*j+u*7+t*4,env*.45f,env*.49f*std::sin(j*2.094395f+7*u+4*t));
      r.DrawEffectStreak(last,p,.07f,{1,.67f,.13f,f*f});
      last=p;
    }
  }
  r.DrawEffectGlow(Orbit(to,0,0,1.1f),2.4f,{1,.73f,.19f,.53f*f});
  for(int i=0;i<8;++i) {
    const float a=circle*i/8.f;
    Filament(r,Orbit(to,a,t,.22f),Orbit(to,a,1.45f*t+.22f,2.55f*f),.1f,{1,.61f,.18f,f});
  }
}

inline void Draw(Renderer& r,const presentation::PlayerFrame& player,const rpg::RuneState& rune,float time) {
  if(rune.kind==rpg::Rune::None || player.health<=0)return;
  const V p{player.position.x,player.worldHeight,player.position.z};
  const float strength=rune.glow/rpg::RuneState::lifetime;
  if(rune.ward || (strength>0 && (rune.flash==Flash::Raised || rune.flash==Flash::Caught)))
    Ward(r,p,time,strength);
  if(rune.kind==rpg::Rune::Storm && rune.charges) {
    const auto origin=At(rune.start,0);
    const bool primed=rune.Distance(player.position)>=rpg::RuneState::stride;
    for(int i=0;i<12;++i) {
      const float a=i*circle/12;
      const float d=primed?.49f:rpg::RuneState::stride;
      const auto base=primed?p:origin;
      r.DrawEffectStreak(Floor(base,a,d),Floor(base,a+.17f,d),.066f,{.17f,.72f,1,primed?.89f:.44f});
    }
  }
  if(rune.kind==rpg::Rune::Ember && rune.charges)for(int i=0;i<rune.charges;++i) {
    const auto ember=Orbit(p,time*3.4f+i*3.14159f,.62f,.76f+.11f*std::sin(6*time));
    r.DrawEffectGlow(ember,.45f,{1,.28f,.02f,.54f});
    r.DrawEffectSprite(Art::Flame,ember,.25f,.38f,.2f,{1,.57f,.21f,.94f});
  }
  if(!strength)return;
  const float t=1-strength;
  const auto to=At(rune.impact,.055f);
  if(rune.flash==Flash::Ember)Ember(r,to,t);
  if(rune.flash==Flash::Storm)Storm(r,At(rune.source,0),to,t);
  if(rune.flash==Flash::Return)Reprisal(r,At(rune.source,0),to,t);
}
}
