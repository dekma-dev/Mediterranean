#pragma once
#include "game/TuskView.h"
#include "game/WolfRescue.h"
#include "game/BeastLocomotion.h"

namespace wolfview {
using namespace tuskview;
using Rescue=rpg::WolfRescue;
using State=Rescue::Phase;
inline constexpr C moon{.34f,.96f,1,.94f},whiteHot{1,.96f,.78f,1};

inline V Between(V a,V b,float f) {
  return {a.x+(b.x-a.x)*f,a.y+(b.y-a.y)*f,a.z+(b.z-a.z)*f};
}
inline void Wolf(Renderer& r,Q p,float angle,float clock,float stride,float travel,bool caught,bool wounded,bool scent,float glance=0) {
  auto pose=presentation::BeastLocomotion::Roam(p,angle,true,stride,travel*3.6f,travel*3.6f);
  pose.tail=(caught?.035f:.13f)*std::sin(clock*(scent?8.f:4.8f));
  pose.ears=scent?.13f:caught?-.12f:.07f*std::sin(clock*2.3f);
  pose.headPitch=scent?.16f:caught?.11f:.043f*std::sin(2*clock);
  pose.headYaw=travel>.35f?0:.16f*std::sin(1.8f*clock);
  pose.headYaw+=glance;
  pose.ears+=.11f*std::abs(glance);
  pose.jaw=.12f+.06f*std::sin(clock*5);
  pose.collapse=caught?(wounded?.46f:.18f):0.f;
  r.DrawAnimatedAsset(A::Wolf,At(p,0),angle,clock,stride,0,travel,3,
    wounded?C{1,.65f,.57f,1}:C{.94f,1.14f,1.26f,1},pose,atlas::Frontier::Wolf);
}

inline void Snare(Renderer& r,const Rescue& w,float t) {
  for(unsigned i=0;i<3;++i) {
    const float angle=Hunt::bearings[i]+pi/3;
    const Q post=Rescue::Post(i,1.61f);
    const bool active=w.Aiming() && w.lane==i;
    const auto cap=At(post,.48f);
    r.DrawSegment(At(post,-.1f),cap,.126f,.126f,iron,S::ForgedSteel);
    r.DrawMesh(M::Box,cap,{.2f,.085f,.19f},bronze,S::WornMetal,angle);
    if(i<w.broken) {
      if(w.phase==State::Turn && i==w.lane && w.time<.64f) {
        const float f=w.time/.64f;
        for(int j=0;j<9;++j) {
          const auto point=At(Hunt::Along(post,angle+j*2.4f,f*(1+.33f*std::cos(j*7.f))),
            .12f+.46f*(1-f)+f*(1-f)*(2.5f+.22f*j));
          r.DrawMesh(M::Box,point,{.06f,.064f,.14f},iron,S::Metal,j+f*7,f*12);
          r.DrawEffectGlow(point,.42f*(1-f),moon);
        }
      }
      continue;
    }
    const C colour=active?fire:signal;
    r.DrawMesh(M::Crystal,Offset(cap,0,.14f,0),{.136f,.26f,.136f},colour,S::Glow,t);
    r.DrawEffectGlow(cap,active?.94f:.34f,colour);
    // Interlocked metal links curve to the ground between wolf and pin.
    for(int j=0;j<9;++j) {
      const float f=j/8.f;
      const Q q=Hunt::Along(Rescue::centre,angle,.32f+1.25f*f);
      const V point=At(q,.43f-.34f*std::sin(pi*f));
      r.DrawMesh(M::Box,point,{j%2?.045f:.104f,j%2?.104f:.045f,.172f},j%2?bronze:iron,S::Metal,angle,.84f*std::cos(pi*f));
      if(active)r.DrawEffectGlow(point,.22f+.12f*std::sin(t*12+j),fire);
    }
  }
}

inline void Volley(Renderer& r,const Rescue& w,Q player,float height,float t) {
  const float f=w.Fraction();
  const auto foe=w.Position();
  const V source=At(foe,1.33f);
  if(w.Guarded()) {
    for(int j=0;j<3;++j) {
      const auto a=t*2.6f+2.0944f*j;
      for(int i=0;i<9;++i) {
        const auto p=At(Hunt::Along(foe,a+i*.16f,.78f),.84f+.12f*std::sin(t*3+j));
        const auto q=At(Hunt::Along(foe,a+(i+1)*.16f,.78f),.84f+.12f*std::sin(t*3+j));
        r.DrawEffectStreak(p,q,.046f,violetArc);
        r.DrawEffectRibbon(p,q,Offset(q,0,.57f,0),Offset(p,0,.57f,0),{.45f,.16f,.93f,.12f});
      }
    }
  }
  if(w.Aiming()) {
    const auto guard=w.Guard();
    const bool blocking=w.Blocking(player,height);
    const C glow=blocking?sage:moon;
    Band(r,guard,Rescue::guardRadius,.12f,glow,.4f,t,true,32);
    const float angle=Hunt::bearings[w.lane]+pi/3;
    for(float side:{-1.f,1.f}) {
      const auto at=[&](float d){return At(Hunt::Along(Rescue::Post(w.lane,d),angle+pi*.5f,.31f*side));};
      r.DrawEffectStreak(at(4.47f),at(3.58f),.076f,fire);
      r.DrawEffectStreak(at(3.58f),At(Rescue::Post(w.lane,3.68f)),.095f,signal);
      const auto base=Hunt::Along(guard,angle+side*pi*.5f,.75f);
      r.DrawEffectStreak(At(base),At(base,blocking?1.51f:.74f),.073f,glow);
      if(blocking)r.DrawEffectRibbon(At(base),At(base,1.56f),At(guard,1.86f),At(guard),{.1f,.91f,.79f,.21f});
    }
    const auto end=At(guard,.91f);
    const float flight=w.phase==State::Bolt?f:0;
    r.DrawEffectStreak(source,end,.025f,danger);
    r.DrawEffectStreak(end,At(Rescue::centre,.46f),.023f,blocking?sage:danger);
    const V head=Between(source,end,flight);
    r.DrawEffectGlow(head,w.phase==State::Bolt?.81f:.54f+.72f*f,fire);
    if(flight>0) {
      r.DrawEffectStreak(head,Between(source,end,flight-.27f),.13f,whiteHot);
      r.AddCombatLight(head,2.6f,{1,.31f,.09f},2.61f);
    } else {
      for(int j=0;j<7;++j) {
        const float a=t*6+j*.898f;
        const V point=Offset(source,.4f*std::sin(a),.33f*std::cos(a),.27f*std::sin(a*2));
        r.DrawEffectStreak(point,Between(point,source,.61f),.071f,signal);
      }
    }
  } else if(w.phase==State::Turn && w.time<.59f) {
    const bool saved=w.broken>w.lane;
    const auto arc=saved?Rescue::Post(w.lane,1.61f):Rescue::centre;
    Band(r,arc,.15f+2.65f*w.time,.15f,saved?sage:danger,.46f,t,false,24);
    r.AddCombatLight(At(arc,.76f),3.f,saved?V{.13f,.95f,1}:V{1,.23f,.035f},3.f*(1-w.time/.59f));
  } else if(w.phase==State::Mark || w.phase==State::Blast) {
    const bool fixed=w.phase==State::Blast;
    const Q p=fixed?w.mark:player;
    const C colour=fixed?danger:signal;
    Band(r,p,Rescue::blastRadius,.13f,colour,.3f,-t,fixed,40);
    const float radius=Rescue::blastRadius*(fixed?1-f:.31f);
    Band(r,p,radius,.092f,colour,.28f,t,false,24);
    for(int j=0;j<4;++j) {
      const auto q=Hunt::Along(p,pi*j*.5f+.78f,Rescue::blastRadius);
      r.DrawEffectStreak(At(q),At(Hunt::Along(p,pi*j*.5f+.78f,.55f)),.047f,colour);
    }
    if(fixed) {
      const auto head=At(p,.12f+6.f*(1-f*f));
      r.DrawEffectStreak(head,Offset(head,0,1.81f,0),.15f,whiteHot);
      r.DrawEffectGlow(head,1.28f,danger);
      for(int j=0;j<3;++j) {
        const float a=10*t+j*2.0944f;
        r.DrawEffectStreak(head,Offset(head,.38f*std::sin(a),.96f,.38f*std::cos(a)),.094f,fire);
      }
      r.AddCombatLight(head,4.f,{1,.14f,.035f},2.81f);
    } else r.DrawEffectStreak(source,At(p,.31f),.044f,signal);
  } else if(w.phase==State::Flank && w.Guarded()) {
    Band(r,Rescue::Post(w.broken,2.46f),Rescue::guardRadius,.074f,moon,.23f,t,false,24);
  }
}

inline void Draw(Renderer& r,const rpg::GateWatch& patrol,Q player,float height,float t) {
  const auto& w=patrol.rescue;
  if(!patrol.hunt.Won())return;
  if(w.Saved()) {
    const auto& dog=w.wolf;
    const bool home=w.phase==State::Rest;
    const auto p=home?Hunt::Along(rpg::TrailCamp::sites[0].point,1.58f,1.94f):dog.position;
    if((!home && !dog.visible) || Hunt::Distance(player,p)>27)return;
    // At a turn she keeps her paws on the outward leg and looks over
    // her shoulder toward the player. Leave the scent pose independent.
    float glance=0;
    if(!home && dog.waiting){
      const float facing=std::atan2(player.x-p.x,player.z-p.z);
      const float delta=std::remainder(facing-dog.yaw,2*pi);
      const float pulse=std::max(0.f,std::sin(1.91f*t));
      glance=std::clamp(delta,-.67f,.67f)*pulse*pulse*(1-dog.travel);
    }
    Wolf(r,p,home?-1.73f:dog.yaw,t,dog.stride,home?0.f:dog.travel,false,false,dog.pointing,glance);
    if(dog.pointing) {
      const auto pin=At(p,1.47f+.08f*std::sin(t*5));
      r.DrawMesh(M::Crystal,pin,{.145f,.28f,.145f},signal,S::Glow,t);
      r.DrawEffectGlow(pin,.65f,signal);
      Band(r,p,.72f,.06f,signal,.21f,t,false,20);
    }
    return;
  }
  if(Hunt::Distance(player,Rescue::centre)>25.f)return;
  const float yaw=std::atan2(player.x-Rescue::centre.x,player.z-Rescue::centre.z);
  Wolf(r,Rescue::centre,yaw,t,0,0,w.broken<3,w.wounds>0,false);
  if(w.broken<3)Snare(r,w,t);
  if(w.Active()) {
    if(Hunt::Distance(player,Rescue::centre)>6.2f)Band(r,Rescue::centre,Hunt::rim,.092f,danger,.27f,0,false,44);
    Volley(r,w,player,height,t);
  } else {
    const auto pin=At(Rescue::centre,1.94f+.08f*std::sin(3*t));
    r.DrawMesh(M::Crystal,pin,{.16f,.34f,.16f},moon,S::Glow,t);
    r.DrawEffectGlow(pin,.42f,moon);
  }
}
}
