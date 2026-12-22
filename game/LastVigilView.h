#pragma once
#include "game/DefenceView.h"
#include "game/LastVigil.h"
#include "game/SpellFlow.h"

namespace vigilview {
using namespace northview;
using sealview::Circle;
using sealview::tau;
using convoyview::Shift;
using L=rpg::LastVigil;
using E=Renderer::EffectArt;
inline constexpr C amber{1,.58f,.13f,.95f},frost{.22f,.85f,1,.95f},danger{1,.15f,.035f,.93f};
inline V Radial(V p,float a,float radius,float y) {
  return Offset(p,radius*std::sin(a),y,radius*std::cos(a));
}
inline void Fire(Renderer& r,V p,float scale,float clock,bool blue) {
  const C fire=blue?frost:amber;
  const float wave=1+.085f*std::sin(13*clock)+.046f*std::sin(27*clock+.5f);
  r.AddCombatLight(p,scale*4.8f,blue?V{.13f,.61f,1}:V{1,.35f,.043f},4*wave);
  r.DrawEffectGlow(p,.78f*scale*wave,fire);
  for(int k=0;k<3;++k) {
    const float phase=clock*(5.f+k)+k*2.39f;
    const auto core=Offset(p,.09f*std::sin(phase),scale*(.11f+.065f*k),.074f*std::cos(phase));
    r.DrawEffectSprite(E::Flame,core,scale*(.47f-.062f*k),scale*(.77f+.21f*std::sin(phase)),
      .24f*std::sin(phase*.52f),blue?C{.42f,.91f,1,.78f}:C{1,.78f,.34f,.83f});
  }
  for(int j=0;j<9;++j) {
    const float u=std::fmod(clock*.89f+j*.618f,1.f);
    const auto a=Radial(p,9*j+u*4,.22f*u,.18f+scale*1.19f*u);
    r.DrawEffectStreak(a,Offset(a,.028f,.05f+.053f*u,0),.024f*(1-u),fire);
  }
}

// A tripod with a brass fire basket. Its three independently lit recesses
// report the same integrity as the HUD, even with the interface hidden.
inline void Brazier(Renderer& r,V base,int fuel,float t,bool locked,float size) {
  const auto at=[&](float a,float radius,float h){return Radial(base,a,radius*size,h*size);};
  for(int i=0;i<3;++i) {
    const float a=i*tau/3;
    r.DrawSegment(at(a,.39f,0),at(a,.14f,1.27f),.124f*size,.122f*size,oak,S::Wood);
    r.DrawSegment(at(a,.39f,.01f),at(a,.35f,.21f),.145f*size,.144f*size,iron,S::ForgedSteel);
    r.DrawSegment(at(a,.25f,.72f),at(a,.22f,.86f),.14f*size,.14f*size,bronze,S::WornMetal);
    r.DrawSegment(at(a,.14f,1.13f),at(a,.43f,1.68f),.095f*size,.095f*size,bronze,S::WornMetal);
  }
  for(int j=0;j<12;++j) {
    const float a=tau*j/12,b=tau*(j+1)/12;
    r.DrawSegment(at(a,.39f,1.57f),at(b,.39f,1.57f),.069f*size,.072f*size,bronze,S::WornMetal);
    r.DrawSegment(at(a,.22f,1.26f),at(a,.35f,1.53f),.104f*size,.139f*size,iron,S::ForgedSteel);
  }
  for(int j=0;j<3;++j) {
    const auto gem=at((j-1)*.57f,.403f,1.58f);
    r.DrawMesh(M::Crystal,gem,{.117f*size,.205f*size,.107f*size},
      j<fuel?(locked?frost:amber):iron,j<fuel?S::Glow:S::WornMetal);
  }
  const V focus=at(0,0,1.59f);
  if(fuel)Fire(r,focus,size*(.5f+.185f*fuel),t,locked);
  else r.DrawEffectSprite(E::Smoke,Offset(focus,0,.44f,0),.62f,1.16f,.2f*std::sin(t),{.25f,.23f,.23f,.74f});
}

// The hinged glass catches the return pulse. The mount faces down the road.
inline void Mirror(Renderer& r,V base,float angle,bool armed) {
  const auto pivot=Offset(base,0,2.52f,0);
  const auto edge=[&](float a) {
    const float h=.505f*std::sin(a);
    return Offset(pivot,.505f*std::cos(a),h*std::cos(angle),h*std::sin(angle));
  };
  for(float side:{-1.f,1.f}) {
    const auto hinge=Offset(pivot,.51f*side,0,0);
    r.DrawSegment(Offset(base,.29f*side,1.48f,0),hinge,.051f,.064f,bronze,S::WornMetal);
    r.DrawMesh(M::Sphere,hinge,{.146f,.146f,.146f},bronze,S::Metal);
  }
  for(int j=0;j<16;++j) {
    const auto a=edge(j*tau/16),b=edge((j+1)*tau/16);
    r.DrawSegment(a,b,.046f,.052f,bronze,S::Metal);
    if(j%4==2)r.DrawSegment(a,pivot,.025f,.025f,iron,S::ForgedSteel);
    if(armed)r.DrawEffectStreak(a,b,.081f,frost);
  }
  r.DrawMesh(M::Sphere,pivot,{.923f,.923f,.052f},armed?C{.12f,.46f,.71f,1}:C{.21f,.32f,.38f,1},
             armed?S::Glow:S::Metal,0,angle);
}

inline void Approach(Renderer& r,const L& v,rpg::Vec2 hero,float t) {
  const auto p=L::post[v.Lane()];
  const float d=std::hypot(p.x-hero.x,p.z-hero.z);
  if(v.armed || d<L::reach+.9f)return;
  const float yaw=std::atan2(p.x-hero.x,p.z-hero.z);
  for(int j=0;j<4;++j) {
    const float z=1.f+.56f*j;
    if(z>d-L::reach)break;
    C light=v.Open()?amber:danger;
    light.w=.68f+.25f*std::sin(t*10-j*1.6f);
    const auto tip=Offset(Ground(Shift(hero,yaw,0,z)),0,.105f,0);
    for(float sign:{-1.f,1.f})
      r.DrawEffectStreak(Offset(Ground(Shift(hero,yaw,sign*.22f,z-.22f)),0,.1f,0),tip,.083f,light);
  }
}

// The falling trail is sampled analytically. Camera motion, pauses and a
// mid-flight load cannot move either end relative to the marked post.
inline void Salvo(Renderer& r,const L& v,float t) {
  const auto p=L::post[v.Lane()];
  const V end=Offset(Ground(p),0,2.52f,0);
  const C tint=v.armed?frost:v.Open()?amber:danger;
  const float progress=1-v.remaining/v.Interval();
  Circle(r,p,L::reach,tint,.077f);
  if(progress>.001f)Circle(r,p,L::reach+.19f,tint,.132f,progress);
  for(int i=0;i<8;++i) {
    const float a=i*tau/8;
    const float radius=L::reach+.29f+.22f*std::sin(7*t);
    const auto point=[&](float angle,float d){return Offset(Ground(Shift(p,angle,0,d)),0,.116f,0);};
    for(float side:{-1.f,1.f})
      r.DrawEffectStreak(point(a+side*.09f,radius+.26f),point(a,radius),.065f,tint);
  }
  if(v.Open() || v.armed) {
    for(int i=0;i<12;++i) {
      const float a=i*tau/12+t*1.7f;
      const float y=.16f*std::sin(3*a+3*t);
      const V s=Radial(end,a,.74f,y),q=Radial(end,a+.36f,.74f,y+.05f);
      r.DrawEffectStreak(s,q,.068f,tint);
      if(v.armed)r.DrawEffectStreak(s,Offset(end,0,1.4f,0),.036f,{.35f,.78f,1,.62f});
    }
  }
  if(v.remaining>L::flight)return;
  const float u=1-v.remaining/L::flight;
  const auto path=[&](float k) {
    const float back=1-k;
    return Offset(end,(v.Lane()?-1.f:1.f)*back*6.f,back*(1.25f+11.5f*k),-15.6f*back);
  };
  const auto head=path(u);
  r.AddCombatLight(head,4.9f,{1,.26f,.045f},6);
  r.DrawEffectGlow(head,1.12f,{1,.42f,.09f,.81f});
  r.DrawEffectSprite(E::Flame,head,.85f,1.12f,6*u,{1,.86f,.58f,.97f});
  const auto tail=[&](float k){return path(u-std::min(u,.27f)*(1-k));};
  if(u>.001f) {
    spellvfx::FlameStream(r,tail,{0,1,0},.52f,3.7f,u*4,{1,.36f,.083f,.82f});
    spellvfx::FlameStream(r,tail,{1,0,0},.29f,2.8f,u*5,{1,.69f,.32f,.83f});
  }
  for(int j=0;j<14;++j) {
    const float k=u-.021f*j;
    if(k<=0)break;
    const float size=1-j/14.f;
    const auto a=path(k),b=path(std::max(0.f,k-.021f));
    if(j%3==1)r.DrawEffectSprite(E::Smoke,b,1.18f-size*.41f,1.54f-size*.64f,t+j,{.31f,.23f,.19f,.53f*size});
    const float angle=j*.56f+10*t;
    r.DrawEffectStreak(Radial(a,angle,.31f,0),Radial(b,angle+.56f,.33f,.03f),.064f*size,amber);
  }
}
inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,float t) {
  const auto& w=scene.World().watch;
  const auto& v=w.vigil;
  if(!w.after.cargo.Done())return;
  const auto p=scene.Player().position;
  const float range=std::hypot(p.x-L::hearth.x,p.z-L::hearth.z);
  if(range>37)return;
  if(!v.Paid()) {
    Brazier(r,Ground(L::hearth),v.InField()?2:1,t,v.InField(),.61f);
    if(v.Ready())Circle(r,L::hearth,1.33f,amber,.065f);
  }
  // Supplies leave the delivery rack once issued. Each intervention consumes
  // its own physical barrel or tool chest, including during a resumed watch.
  if(v.Active()) {
    for(unsigned i=0;i<v.oil;++i)
      r.DrawAuthoredAsset(authored::Asset::Barrel,Ground({1.72f+i*.81f,-22.25f}),{.74f,.83f,.74f},i*.92f);
    for(unsigned i=0;i<v.repairs;++i)
      r.DrawAuthoredAsset(authored::Asset::Crate,Ground({-1.72f-i*.83f,-22.25f}),{.72f,.72f,.72f},-.19f+i);
  }
  for(int i=0;i<2;++i) {
    const auto q=L::post[i];
    const auto base=Ground(q);
    const bool target=v.Lane()==i;
    const float turn=target?std::clamp((L::window+.32f-v.remaining)/.32f,0.f,1.f):0;
    Brazier(r,base,v.Offer()?0:v.light[i],t+i*1.21f,v.armed && target,1);
    Mirror(r,base,.11f+.93f*turn*turn*(3-2*turn),v.armed && target);
    if(v.InField() && v.repairs && v.light[i]<L::full && v.Lane()!=i)Circle(r,q,L::reach,frost,.053f);
    if(v.Report() || v.Paid()) {
      Standard(r,Offset(base,i?.72f:-.72f,0,-.59f),t,v.light[i]?C{.087f,.36f,.39f,1}:iron,true);
    }
  }
  if(v.InField() && range>L::boundary-5)Circle(r,L::hearth,L::boundary,danger,.105f);
  if(v.Incoming()){Approach(r,v,p,t);Salvo(r,v,t);}
  if(v.flash<=0)return;
  const auto site=L::post[v.last];
  const auto origin=Offset(Ground(site),0,2.52f,0);
  const float u=1-v.flash;
  if(v.pulse==L::Pulse::Hit) {
    defenceview::Shatter(r,origin,v.flash,true,.84f);
    return;
  }
  const C color=v.pulse==L::Pulse::Repair?amber:frost;
  r.AddCombatLight(origin,6.1f,{color.x,color.y,color.z},6.f*v.flash);
  r.DrawEffectGlow(origin,1.62f*v.flash,color);
  r.DrawEffectSprite(E::Sparks,origin,1.46f+u*2,1.46f+u*2,u*2,{color.x,color.y,color.z,.78f*v.flash});
  Circle(r,site,.72f+u*3.24f,{color.x,color.y,color.z,v.flash},.132f*v.flash);
  if(v.pulse!=L::Pulse::Return)return;
  for(const auto& e:scene.Combatants())if(L::Member(e.id) && e.health>0 && e.exposed>4.f) {
    const V dest=Offset(Ground(e.position),0,1.2f,0);
    const auto link=[&](float k){return V{origin.x+(dest.x-origin.x)*k,
      origin.y+(dest.y-origin.y)*k+4*k*(1-k),origin.z+(dest.z-origin.z)*k};};
    spellvfx::FilamentStream(r,link,{0,1,0},.235f,5.f,u*3,{.24f,.72f,1,v.flash});
    spellvfx::FilamentStream(r,link,{1,0,0},.133f,4.f,u*3,{.84f,.93f,1,v.flash});
    r.DrawEffectGlow(dest,1.6f*v.flash,frost);
  }
}
}
