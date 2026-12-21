#pragma once
#include "game/SealView.h"
#include "game/VillageDefence.h"

namespace defenceview {
using namespace northview;
using D=rpg::VillageDefence;
using E=Renderer::EffectArt;
using A=authored::Asset;
using sealview::Circle;
using sealview::tau;
inline constexpr C navy{.094f,.25f,.49f,1},blood{.52f,.075f,.045f,1},steel{.46f,.49f,.5f,1};
inline constexpr C chain{.32f,.82f,1,.92f},fire{1,.38f,.045f,.94f};

inline void Shatter(Renderer& r,V center,float left,bool burning,float scale) {
  if(left<=0)return;
  const float u=1-left;
  r.AddCombatLight(center,4*scale,burning?V{1,.34f,.035f}:V{.32f,.68f,1},left*6);
  for(int i=0;i<25;++i) {
    const float a=i*2.39996f,d=scale*(1.3f+.34f*(i%6));
    const auto debris=[&](float k) {
      return Offset(center,d*k*std::cos(a),std::max(-.94f,scale*k*(3.2f+i%4-8*k)),d*k*std::sin(a));
    };
    const auto p=debris(u);
    r.DrawEffectStreak(debris(std::max(0.f,u-.066f)),p,.064f*left,burning?fire:chain);
    if(i%3==0) {
      r.DrawMesh(M::Box,p,{.079f*left,.12f*left,.54f*left},i%2?iron:oak,i%2?S::WornMetal:S::Wood,a+6*u,9*u);
      if(burning)r.DrawEffectSprite(E::Flame,p,1.6f*left,2.2f*left,a,{1,.77f,.35f,left});
      r.DrawEffectSprite(E::Smoke,Offset(p,0,u,0),.5f+u,1+u,a,{.49f,.42f,.34f,left*.76f});
    }
  }
}

// A split barricade keeps the player and the breach in view from both sides.
inline void Battery(Renderer& r,const D& d,const rpg::AfterBell& b,int side,float t) {
  const float sign=side?1.f:-1.f;
  const V base=Ground(D::winch[side]);
  const auto at=[&](float x,float y,float z){return Offset(base,sign*x,y,z);};
  const bool powder=side && d.stock;
  const bool danger=d.Assault() && d.wall<50;
  const bool loaded=d.Assault() && d.liveRam && d.cooldown<=0;
  const C light=powder?fire:chain;
  const float kick=std::sin(26*t)*d.impact*.1f;
  const bool repairing=d.Secured() && b.wood;
  const bool restored=repairing && b.Tied(side);
  const int loss=restored?0:100-d.wall;
  for(int i=0;i<10;++i) {
    const float x=-.72f+.34f*i;
    const float h=1.8f+(i%3)*.22f+((i==0||i==6)?.6f:0)-((i*21+side*13)%100<loss?1.07f:0);
    const auto top=at(x+kick,h,1.34f);
    r.DrawSegment(at(x,-.28f,1.34f),top,.33f,.31f,oak,S::Wood);
    r.DrawMesh(M::Crystal,Offset(top,0,.12f,0),{.34f,.61f,.31f},bronze,S::WornMetal);
    r.DrawMesh(M::Box,Offset(top,0,-.17f,0),{.353f,.12f,.33f},iron,S::ForgedSteel);
  }
  for(float h:{.36f,1.23f}) {
    r.DrawMesh(M::Box,at(.81f,h,1.14f),{3.49f,.18f,.13f},oak,S::Wood);
    for(int i=0;i<5;++i)r.DrawMesh(M::Sphere,at(-.51f+.65f*i,h,1.057f),{.09f,.092f,.061f},bronze,S::Metal);
  }
  for(float x:{1.06f,1.68f,2.3f}) {
    r.DrawSegment(at(x,.17f,1.11f),at(x,1.2f,-.49f),.18f,.19f,oak,S::Wood);
    r.DrawSegment(at(x,1.2f,-.49f),at(x,1.39f,-.78f),.16f,.16f,steel,S::ForgedSteel);
  }
  Standard(r,at(sign<0?2.06f:1.22f,0,1.35f),t+sign,loss>67?blood:navy,d.Report() || d.Secured());
  r.DrawSegment(at(-.58f,.73f,1.21f),at(-.58f,2.53f,1.21f),.091f,.091f,oak,S::Wood);
  r.DrawSegment(at(-.58f,2.46f,1.22f),at(-.58f,2.46f,.95f),.072f,.072f,bronze,S::ForgedSteel);
  Lantern(r,at(-.58f,2.25f,1.04f),kick+.12f*std::sin(t*2+sign),t,danger);
  if(restored) {
    r.DrawSegment(at(-.67f,.32f,1.5f),at(2.26f,1.79f,1.5f),.27f,.24f,oak,S::Wood);
    for(float x:{-.57f,2.12f}) {
      r.DrawMesh(M::Box,at(x,x<0?.4f:1.74f,1.5f),{.28f,.42f,.29f},bronze,S::WornMetal);
      r.DrawMesh(M::Sphere,at(x,x<0?.4f:1.74f,1.66f),{.14f,.14f,.08f},iron,S::Metal);
    }
  }
  if((repairing && !b.Cold(side)) || (!d.Secured() && loss>=22)) {
    for(int i=0;i<7;++i) {
      const float age=std::fmod(t*.58f+.141f*i,1.f);
      const V p=at(.78f+.21f*i,1.32f,.93f);
      r.DrawEffectSprite(E::Smoke,Offset(p,age*.63f,age*3,0),.68f+age,1.23f+age,age*2,{.19f,.16f,.15f,.69f*(1-age)});
      if(repairing || loss>43)r.DrawEffectSprite(E::Flame,p,.54f,1.09f+.35f*std::sin(10*t+i),.08f*i,fire);
    }
  }
  // The watch strips the siege machinery for parts after payment.
  if(d.Secured()) {
    if(repairing && !b.Cold(side))r.AddCombatLight(at(1.3f,1.6f,.87f),4.4f,{1,.32f,.06f},3.1f);
    return;
  }
  // Windlass, twin recurve limbs, drawn string and a bolt visible on its track.
  const float draw=1-d.cooldown/D::reload;
  r.DrawMesh(M::Box,at(0,.53f,0),{.43f,1.16f,.48f},oak,S::Wood);
  r.DrawMesh(M::Box,at(0,1.1f,-.12f),{.32f,.2f,1.42f},iron,S::WornMetal);
  r.DrawSegment(at(-.44f,.83f,.37f),at(.44f,.83f,.37f),.21f,.21f,bronze,S::Metal);
  for(float k:{-1.f,1.f}) {
    const V a=at(.68f*k,1.17f,-.48f);
    r.DrawSegment(at(0,1.17f,-.68f),a,.083f,.092f,bronze,S::Metal);
    r.DrawSegment(a,at(0,1.17f,-.46f+.91f*draw),.025f,.028f,steel,S::Metal);
    r.DrawSegment(at(.32f*k,.27f,.34f),at(0,1,-.38f),.1f,.11f,oak,S::Wood);
    r.DrawSegment(at(.44f*k,.83f+.28f*std::cos(draw*19),.37f+.28f*std::sin(draw*19)),
                  at(.44f*k,.83f,.37f),.066f,.063f,iron,S::WornMetal);
  }
  if(loaded || d.Ready()) {
    r.DrawSegment(at(0,1.24f,.43f),at(0,1.24f,-.87f),.064f,.068f,oak,S::Wood);
    r.DrawMesh(M::Crystal,at(0,1.24f,-.9f),{.15f,.41f,.15f},light,S::Glow,0,1.57f);
    r.DrawEffectGlow(at(0,1.24f,-.9f),.61f+.12f*std::sin(t*6),light);
    if(loaded)Circle(r,D::winch[side],.87f,light,.043f);
  }
  if(side)for(int i=0;i<d.stock;++i)r.DrawAuthoredAsset(A::Barrel,at(.98f+.77f*i,0,.37f),{.9f,.91f,.9f},i*.93f);
}

inline void Bolt(Renderer& r,const D& d,V end) {
  if(d.bolt<=0)return;
  const auto start=Offset(Ground(D::winch[int(d.right)]),0,1.24f,-.85f);
  const float u=1-d.bolt/D::flight;
  const auto path=[&](float a){
    return V{start.x+a*(end.x-start.x),start.y+a*(end.y-start.y)+4.2f*a*(1-a),start.z+a*(end.z-start.z)};
  };
  const C color=d.incendiary?fire:chain;
  const auto head=path(u);
  for(int i=0;i<16;++i) {
    const float k=i/16.f;
    const auto p=path(u*(1-k));
    r.DrawEffectStreak(p,path(u*(1-k-.0625f)),.12f*(1-.77f*k),color);
    if(d.incendiary)r.DrawEffectSprite(E::Flame,p,.39f,.88f,k,{1,.74f,.32f,.94f*(1-k)});
    else r.DrawMesh(M::Box,p,{.09f,.09f,.13f},iron,S::Metal,k,i*1.57f);
  }
  r.DrawEffectGlow(head,.96f,color);
  r.AddCombatLight(head,2.7f,{color.x,color.y,color.z},3);
}

inline void Ram(Renderer& r,const D& d,rpg::Vec2 p,float hp,float flash,float stun,float t,bool targeted) {
  const auto base=Ground(p);
  const float turn=(p.z-D::startZ)/.42f;
  const float ruin=hp<=0?1-d.fall:0.f;
  const auto at=[&](float x,float y,float z){
    return Offset(base,x*(1+ruin*.61f),y*(1-ruin*.83f)+.015f*std::sin(turn*3),z);
  };
  const float brace=d.charge/D::brace;
  const float strike=d.impact*std::cos((1-d.impact)*6);
  const C frame=flash>0?C{.89f,.38f,.13f,1}:oak;
  for(float k:{-1.f,1.f}) {
    const float x=.72f*k;
    r.DrawMesh(M::Box,at(x,.56f,0),{.17f,.23f,2.8f},frame,S::Wood);
    for(float z:{-.94f,.94f}) {
      const V hub=at(1.03f*k,.43f,z);
      const auto onRim=[&](float a){return Offset(hub,0,.418f*std::cos(a),.418f*std::sin(a));};
      for(int i=0;i<12;++i) {
        const float a=turn+tau*i/12;
        r.DrawSegment(onRim(a),onRim(a+tau/12),.13f,.096f,iron,S::WornMetal);
        if(i%2==0)r.DrawSegment(hub,onRim(a),.088f,.093f,frame,S::Wood);
      }
      r.DrawSegment(at(0,.43f,z),at(1.22f*k,.43f,z),.22f,.22f,bronze,S::Metal);
      r.DrawSegment(at(x,.48f,z),at(x,1.87f,z),.17f,.16f,frame,S::Wood);
      r.DrawSegment(at(x,.53f,z),at(x,1.78f,-z),.115f,.117f,frame,S::Wood);
      r.DrawSegment(at(x,1.81f,z),at(0,2.32f,z),.172f,.16f,iron,S::WornMetal);
      r.DrawSegment(at(x,1.77f,z),at(0,1.1f,z-.4f*brace+.4f*strike),.059f,.056f,bronze,S::Metal);
    }
    for(int i=0;i<11;++i) {
      const float z=(i-5)*.274f;
      const bool band=i==1 || i==9;
      r.DrawMesh(M::Box,at(.511f*k,2.01f+(band?.064f:0),z),{1.25f,.105f,.26f},
                 band?iron:i==5?blood:frame,band?S::ForgedSteel:i==5?S::WornCloth:S::Wood,0,0,
                 visual::ShadowMode::Cast,-.59f*k+ruin*k*.68f);
    }
    r.DrawMesh(M::Box,at(.86f*k,1.42f,0),{.05f,.74f,1.41f},blood,S::WornCloth);
    for(float h:{1.08f,1.76f})r.DrawMesh(M::Box,at(.9f*k,h,0),{.05f,.044f,1.4f},bronze,S::WornMetal);
    r.DrawMesh(M::Crystal,at(.84f*k,1.38f,1.19f),{.19f,.84f,.22f},steel,S::WornMetal,0,1.16f);
  }
  r.DrawMesh(M::Box,at(0,2.39f,0),{.2f,.17f,3.03f},iron,S::WornMetal);
  const float nose=2.19f-.77f*brace+.85f*strike;
  const auto beam=[&](float z){return at(0,1.08f+.17f*brace*brace,nose+z);};
  r.DrawSegment(beam(-4.19f),beam(-.23f),.45f,.45f,frame,S::Wood);
  for(float n:{-.51f,-.92f,-2.28f,-3.99f})r.DrawSegment(beam(n-.114f),beam(n),.51f,.51f,bronze,S::Metal);
  r.DrawSegment(beam(-.47f),beam(.03f),.64f,.64f,iron,S::ForgedSteel);
  r.DrawMesh(M::Box,beam(.045f),{.54f,.56f,.077f},steel,S::WornMetal);
  const V heart=at(0,1.76f,.13f);
  if(targeted && hp>0)Circle(r,p,1.57f,{1,.74f,.18f,.93f},.064f);
  if(hp<.55f || ruin>0)for(int i=0;i<8;++i) {
    const float a=std::fmod(.61f*t+i*.125f,1.f);
    r.DrawEffectSprite(E::Smoke,Offset(heart,.49f*a+.19f*std::cos(i*t),.4f+2.68f*a,0),1+a,1+a,a,{.17f,.16f,.17f,.75f*(1-a)});
    if(i<4)r.DrawEffectSprite(E::Flame,Offset(heart,.27f*std::cos(float(i)),.43f,std::sin(i*2.f)),.59f,.83f+.19f*std::sin(t*9+i),a,fire);
  }
  if(stun>0 && hp>0) {
    for(int k=0;k<3;++k) {
      const float z=k-.95f;
      r.DrawEffectStreak(at(-1,.3f,z),at(0,2.53f,z+.24f),.053f,chain);
      r.DrawEffectStreak(at(0,2.53f,z+.24f),at(1,.3f,z+.49f),.053f,chain);
    }
  }
  if(brace>0 && hp>0) {
    Circle(r,D::rally,D::shockRadius,{1,.16f,.028f,.84f},.108f);
    Circle(r,D::rally,D::shockRadius-.17f,{1,.82f,.34f,.95f},.092f,brace);
    Circle(r,D::rally,D::shockRadius*brace,{1,.25f,.039f,.64f},.13f);
    r.DrawEffectGlow(beam(.13f),.86f+.9f*brace,fire);
    r.AddCombatLight(beam(.16f),4.6f,{1,.26f,.04f},3*brace);
  }
  Bolt(r,d,heart);
  Shatter(r,heart,d.burst,d.incendiary,1);
  Shatter(r,heart,d.fall,true,1.58f);
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,float t) {
  const auto& d=scene.World().watch.defence;
  const auto hero=scene.Player().position;
  if(d.Dormant() || std::hypot(hero.x,hero.z-D::gate.z)>46)return;
  for(int i=0;i<2;++i)Battery(r,d,scene.World().watch.after,i,t);
  if(d.Ready()) {
    const auto hub=Offset(Ground(D::rally),0,1.02f,0);
    Circle(r,D::rally,1.24f,{1,.74f,.29f,.86f},.057f);
    for(int i=0;i<11;++i){
      const float a=i*.13f;
      const V q=Offset(hub,.84f*std::sin(a)-.38f,.66f*(1-std::cos(a)),0);
      const float width=.079f+.21f*a*a;
      r.DrawSegment(q,Offset(q,.12f*std::cos(a),.1f*std::sin(a),0),width,width,i%3?bronze:iron,S::Metal);
    }
    r.DrawSegment(Offset(hub,0,-1.05f,0),hub,.11f,.11f,oak,S::Wood);
    r.DrawEffectGlow(hub,.97f+.12f*std::sin(t*5),{1,.72f,.21f,.64f});
  }
  Shatter(r,Offset(Ground(D::gate),0,1,0),d.impact,true,1.24f);
  if(d.Assault()) {
    for(const auto& a:scene.Combatants())if(D::Ram(a.id))
      Ram(r,d,a.position,a.health/D::Hull(a.id),a.hitFlash,a.stunned,t,scene.Target() && scene.Target()->id==a.id);
  } else if(d.fall>0)Ram(r,d,d.wreck,0,0,0,t,false);
}
}
