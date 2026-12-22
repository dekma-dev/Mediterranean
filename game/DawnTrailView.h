#pragma once
#include "game/LastVigilView.h"
#include "game/CharacterView.h"
#include "game/DawnTrail.h"

namespace dawnview {
using namespace northview;
using sealview::Circle;
using sealview::tau;
using convoyview::Shift;
using A=authored::Asset;
using E=Renderer::EffectArt;
using D=rpg::DawnTrail;
using Q=rpg::Vec2;
inline constexpr C honey{1,.635f,.185f,.95f},ice{.18f,.88f,1,.93f},red{1,.19f,.064f,.94f};
inline constexpr C rope{.53f,.36f,.18f,1},wine{.46f,.06f,.029f,1},canvas{.37f,.275f,.112f,1};
inline V Up(Q p,float h){return Offset(Ground(p),0,h,0);}
inline float Range(Q a,Q b){return std::hypot(a.x-b.x,a.z-b.z);}

// Stitched, sagging fly, open front, pegged side walls. Keep the central
// approach clear from either direction, including the injured man's exit.
inline void Shelter(Renderer& r,Q q,float yaw,float t) {
  const V p=Ground(q);
  auto at=[&](float x,float h,float z){
    const auto a=Shift(q,yaw,x,z);
    return V{a.x,p.y+h,a.z};
  };
  auto board=[&](V pos,V scale,C color,float angle=0.f){
    r.DrawMesh(M::Box,pos,scale,color,S::WornCloth,yaw,0,visual::ShadowMode::Cast,angle);
  };
  const C tent{.198f,.221f,.123f,1},edge{.55f,.388f,.156f,1};
  for(float side:{-1.f,1.f}) {
    const auto height=[](float u){return 3.07f-1.09f*u-.2f*std::sin(u*3.141593f);};
    for(int j=0;j<7;++j) {
      const float u=j/7.f,v=(j+1)/7.f,y=height(u),z=height(v);
      board(at(side*(u+v)*.98f,(y+z)*.5f,0),{std::hypot(.28f,z-y)+.016f,.052f,3.72f},
        j==6?edge:canvas,side*std::atan2(z-y,.28f));
      for(float seam:{-1.84f,.42f,1.84f})
        r.DrawSegment(at(1.96f*u*side,y+.03f,seam),at(1.96f*v*side,z+.03f,seam),.04f,.038f,edge,S::WornCloth);
    }
    board(at(side*1.89f,1.89f,0),{.055f,.22f,3.76f},edge);
    board(at(side*1.795f,.94f,0),{.055f,2.11f,3.44f},tent,.105f*side);
    board(at(side*1.18f,.96f,1.695f),{1.17f,2.28f,.059f},tent,.21f*side);
    board(at(side*.6f,1.02f,1.738f),{.09f,2.15f,.067f},edge,.21f*side);
    const V end=at(0,3.16f,1.79f*side);
    r.DrawSegment(at(0,-.24f,1.79f*side),end,.089f,.091f,oak,S::Wood);
    r.DrawMesh(M::Sphere,end,{.19f,.25f,.19f},bronze,S::WornMetal);
    for(float dir:{-1.f,1.f}) {
      const V rim=at(1.85f*side,2,dir*1.71f);
      const auto stake=Ground(Shift(q,yaw,side*2.59f,dir*2.1f));
      const V knot=Offset(stake,side*.04f,.23f,0);
      r.DrawSegment(at(1.86f*side,-.18f,dir*1.71f),rim,.085f,.079f,oak,S::Wood);
      r.DrawSegment(rim,knot,.023f,.024f,rope,S::WornCloth);
      r.DrawSegment(stake,knot,.057f,.064f,oak,S::Wood);
    }
  }
  board(at(0,1.16f,-1.68f),{3.58f,2.6f,.06f},tent);
  r.DrawSegment(at(0,3.05f,-1.88f),at(0,3.05f,1.88f),.092f,.092f,oak,S::Wood);
  r.DrawAuthoredAsset(A::SackStack,Ground(Shift(q,yaw,-.82f,0)),{.82f,.84f,.8f},yaw);
  Lantern(r,at(.13f,2.4f,1.88f),.08f*std::sin(t*1.69f),t,false);
}

inline void Verge(Renderer& r) {
  // Keep a clean fighting lane through the hollow. The approach is framed by
  // the same bracken, exposed stone and windblown grass as the outer meadow.
  constexpr Q beds[]{{-16,-47.7f},{-13.72f,-45.6f},{-14.4f,-41.7f},{-12,-38.2f},
    {-8.7f,-36.6f},{-6.1f,-31.88f},{-2.44f,-50.6f},{-3.3f,-45.3f},{-2.28f,-41.6f},
    {.3f,-38.9f},{1.82f,-35.66f},{-9.42f,-52.49f},{-11.31f,-45.78f},{-5.27f,-46.12f}};
  int i=0;
  for(Q site:beds) {
    const float angle=i*2.341f;
    const float s=(i>=11?.57f:1.07f)+.21f*std::sin(angle*3);
    r.DrawAuthoredAsset(i%3?A::Fern:A::Shrub,Ground(site),{s,s*.97f,s},angle);
    for(int k=0;k<5;++k) {
      const float a=angle+2.413f*k;
      const auto q=Shift(site,a,0,s*(.41f+.23f*k));
      const float v=s*(.85f+.22f*std::sin(11*a));
      r.DrawMesh(M::Grass,Ground(q),{1.37f*v,.64f*v,1.4f*v},
        k%2?C{.42f,.354f,.197f,1}:C{.24f,.31f,.145f,1},S::Leaves,a,0,visual::ShadowMode::None);
      if(k<2)r.DrawMesh(M::Rock,Up(q,-.042f),{v*.68f,v*.39f,v*.45f},{.38f,.34f,.276f,1},S::Stone,a);
    }
    ++i;
  }
}

inline void Camp(Renderer& r,const D& d,float t) {
  Verge(r);
  Shelter(r,{-13.75f,-53.1f},.63f,t);
  Shelter(r,{-4.85f,-53.48f},-.58f,t+2);
  for(int i=0;i<39;++i) {
    const float x=-16.68f+i*.406f,z=-56.74f+.043f*(x+9)*(x+9);
    const auto foot=Ground({x,z});
    const auto crown=Offset(foot,.095f*std::sin(5.f*i),2.75f+.2f*std::sin(i*7.93f),-.16f);
    r.DrawSegment(Offset(foot,0,-.17f,0),crown,.62f,.49f,oak,S::Wood);
    r.DrawMesh(M::Crystal,crown,{.6f,1.09f,.54f},rope,S::Wood);
    if(i%4==0 && i<36)for(float h:{.61f,1.74f})
      r.DrawSegment(Offset(foot,0,h,.29f),Up({x+1.66f,-56.45f+.043f*(x+10.66f)*(x+10.66f)},h),
        .144f,.17f,rope,S::Wood);
  }
  r.DrawRollingCart(Up(D::cart,-.085f),.79f,-.11f,.37f,.93f,1.14f);
  r.DrawAuthoredAsset(A::Barrel,Ground({-12.23f,-49.3f}),{.88f,.86f,.88f},.62f);
  r.DrawAuthoredAsset(A::Bench,Ground({-6.19f,-51.58f}),{1.12f,1,1},.36f);
  r.DrawAuthoredAsset(A::Crate,Ground({-5.12f,-50.93f}),{.91f,.98f,.91f},-.54f);
  r.DrawAuthoredAsset(A::SackStack,Ground({-4.85f,-50.22f}),{.74f,.84f,.71f},.6f);
  if(d.phase<=D::Phase::Rescue)r.DrawAuthoredAsset(A::Chest,Ground({-9.8f,-47.94f}),{.72f,.78f,.72f},1.17f);
  Standard(r,Ground({-13.43f,-48.92f}),t,wine,true);
  for(const Q stake:{Q{-12.98f,-47.23f},Q{-4.26f,-46.59f}}) {
    const auto head=Up(stake,1.79f);
    r.DrawSegment(Ground(stake),head,.106f,.104f,oak,S::Wood);
    r.DrawSegment(Offset(head,0,-.3f,0),head,.159f,.152f,iron,S::ForgedSteel);
    vigilview::Fire(r,head,.53f,t-.5f*stake.x,false);
  }
  const Q fire{-7.53f,-50.65f};
  for(int i=0;i<11;++i) {
    const float a=i*tau/11;
    r.DrawMesh(M::Rock,Up(Shift(fire,a,0,.64f),.1f),{.41f,.32f,.35f},iron,S::Stone,a);
    if(i%2)r.DrawSegment(Up(Shift(fire,a,0,.51f),.07f),Up(Shift(fire,a,0,.075f),.58f),.18f,.18f,oak,S::Wood);
  }
  const auto blaze=Up(fire,.33f);
  vigilview::Fire(r,blaze,1.34f,t,false);
  for(int j=0;j<4;++j) {
    const float u=std::fmod(.36f*t+.25f*j,1.f);
    r.DrawEffectSprite(E::Smoke,Offset(blaze,.64f*u*u,.68f+u*2.67f,.2f*u),.75f+u,1.42f+u,.47f*u,
      {.25f,.23f,.2f,.37f*(1-u)});
  }
}

// Wear follows the bends in the track. Sample both sides of every rut to
// keep them on the terrain. Only the next piece of evidence catches the light.
inline void Ruts(Renderer& r,const D& d,float t) {
  constexpr Q points[]{{0,-27.9f},D::clues[0],D::clues[1],D::clues[2],D::cart};
  for(int k=0;k<4;++k) {
    const auto a=points[k],b=points[k+1];
    const float yaw=std::atan2(b.x-a.x,b.z-a.z);
    const auto mark=[&](float u,float side){
      const Q m{a.x+u*(b.x-a.x),a.z+u*(b.z-a.z)};
      return Up(Shift(m,yaw,side,0),.037f);
    };
    for(float side:{-.58f,.58f})for(int i=0;i<12;++i) {
      const float u=i/12.f,v=(i+.94f)/12.f,w=.082f+.023f*std::sin(i*7.12f);
      r.DrawGroundMark(mark(u,side-w),mark(u,side+w),mark(v,side+w),mark(v,side-w),{.109f,.061f,.026f,.69f});
    }
  }
  for(unsigned i=0;i<3;++i) {
    const auto q=D::clues[i];
    const auto base=Ground(q);
    r.DrawSegment(base,Offset(base,.23f,.82f,0),.061f,.066f,oak,S::Wood);
    for(int j=0;j<5;++j) {
      const float f=.23f+t*3+j*.45f;
      r.DrawMesh(M::Box,Offset(base,.22f+j*.123f,.68f-.024f*j,.043f*std::sin(f)),{.144f,.177f,.029f},
        wine,S::WornCloth,-.16f*std::cos(f));
    }
    if(i==1) {
      const auto center=Offset(base,-.29f,.38f,-.14f);
      const auto rim=[&](int n){return Offset(center,.48f*std::sin(tau*n/20),.46f*std::cos(tau*n/20),.13f*std::cos(tau*n/20));};
      for(int j=3;j<20;++j) {
        r.DrawSegment(rim(j),rim(j+1),.093f,.11f,oak,S::Wood);
        if(j%3==0)r.DrawSegment(center,rim(j),.042f,.045f,rope,S::Wood);
      }
    } else if(i==2)r.DrawAuthoredAsset(A::Chest,Offset(base,-.27f,0,0),{.5f,.45f,.53f},-.53f);
    if(d.Searching() && i==d.reads) {
      Circle(r,q,D::reach,honey,.07f);
      r.DrawEffectGlow(Up(q,.8f),.42f+.11f*std::sin(5*t),honey);
    }
  }
}

inline void Bearings(Renderer& r,const D& d,float t) {
  const auto end=Up(D::cart,2.32f);
  for(int i=0;i<2;++i) {
    const auto site=rpg::LastVigil::post[i];
    const V from=Up(site,2.52f);
    if(!(d.reads&(1u<<i))) {Circle(r,site,rpg::LastVigil::reach,ice,.072f);continue;}
    const auto beam=[&](float u){return V{from.x+(end.x-from.x)*u,from.y+(end.y-from.y)*u,from.z+(end.z-from.z)*u};};
    const C tone=i?honey:ice;
    const V last=beam(d.Searching()?.56f:1.f);
    r.DrawEffectStreak(from,last,.051f,tone);
    r.DrawEffectGlow(from,.91f,tone);
    for(int j=0;j<9;++j) {
      const float u=std::fmod(t*.43f+j/9.f,1.f)*(d.Searching()?.54f:.97f);
      r.DrawEffectStreak(beam(u),beam(u+.018f),.136f,tone);
    }
  }
  if(d.Searching())return;
  const float burst=d.Fighting()?d.flash:0.f;
  r.DrawEffectGlow(end,1.07f+burst*2.1f,honey);
  r.AddCombatLight(end,6.f,{1,.78f,.36f},2.4f+burst*8);
  if(burst>0) {
    Circle(r,D::camp,.6f+6.f*(1-burst),{1,.82f,.43f,burst},.22f*burst);
    for(auto pos:D::sentries)r.DrawEffectStreak(end,Up(pos,1.37f),.18f*burst,honey);
    for(int i=0;i<17;++i) {
      const float angle=i*2.4f,radius=(1-burst)*(2.8f+.55f*(i%5));
      const V start=vigilview::Radial(end,angle,radius*.81f,burst*(i%4)*.32f);
      const V tip=vigilview::Radial(end,angle,radius,(i%4)*.39f*burst-.35f);
      r.DrawEffectStreak(start,tip,.066f*burst,i%2?ice:honey);
    }
  }
}

inline void Spring(Renderer& r,Q q,bool armed,bool active,float pressure,float t) {
  const float u=pressure/D::brakeTime;
  const auto p=Ground(q);
  const auto tone=armed?(u>=1?honey:red):ice;
  for(int j=0;j<6;++j) {
    const float x=(j-2.5f)*.225f;
    r.DrawMesh(M::Box,Offset(p,x,.094f-.055f*u,0),{.219f,.064f,1.34f},oak,S::Wood);
  }
  for(float side:{-1.f,1.f}) {
    r.DrawMesh(M::Box,Offset(p,side*.68f,.094f,0),{.095f,.16f,1.47f},iron,S::ForgedSteel);
    const V pin=Offset(p,.98f*side,.61f-.38f*u,0);
    r.DrawSegment(Offset(p,.68f*side,.14f,0),pin,.109f,.108f,bronze,S::Metal);
    r.DrawMesh(M::Sphere,pin,{.19f,.18f,.19f},active?tone:iron,active?S::Glow:S::WornMetal);
    if(armed)
      r.DrawSegment(Offset(p,.57f*side,.16f,.38f),Offset(p,-.57f*side,.16f,-.38f),.058f,.04f,wine,S::WornCloth);
  }
  if(!active)return;
  Circle(r,q,D::reach,tone,.085f);
  if(u>0)Circle(r,q,D::reach-.27f,honey,.135f,u);
  r.AddCombatLight(Offset(p,0,.57f,0),2.73f,{tone.x,tone.y,tone.z},1.89f+.29f*std::sin(t*4));
  if(!armed)for(float sign:{-1.f,1.f})
    r.DrawEffectStreak(Offset(p,sign*.43f,.19f,-.25f),Offset(p,0,.19f,.31f),.091f,ice);
}

// Fit the medicine pannier to the solved spine. Each surviving compartment
// holds a corked phial with a metal collar. Empty loops stay on the harness.
inline void Pannier(Renderer& r,const D& d,const CharacterPose& pose,Q q,float yaw,float t) {
  const auto at=[&](float x,float y,float z) {
    const auto joint=pose.UpperPoint({x,y,z});
    const auto pt=Shift(q,yaw,joint.x,joint.z);
    return V{pt.x,rpg::WorldMap::Height(q)+joint.y,pt.z};
  };
  constexpr C hide{.225f,.109f,.048f,1},strap{.39f,.195f,.071f,1};
  for(float s:{-1.f,1.f}) {
    r.DrawSegment(at(s*.144f,1.17f,-.245f),at(s*.151f,1.46f,-.066f),.055f,.041f,strap,S::WornLeather);
    r.DrawSegment(at(s*.151f,1.46f,-.066f),at(s*.144f,1.39f,.128f),.051f,.042f,strap,S::WornLeather);
  }
  r.DrawMesh(M::Box,at(0,1.17f,-.223f),{.492f,.46f,.14f},hide,S::WornLeather,yaw);
  for(int i=0;i<3;++i) {
    const float x=(i-1)*.149f;
    if(!(d.broken&(1u<<i))) {
      r.DrawMesh(M::Sphere,at(x,1.196f,-.326f),{.127f,.252f,.114f},{.096f,.51f,.41f,1},S::Metal,yaw);
      r.DrawMesh(M::Sphere,at(x,1.199f,-.363f),{.077f,.16f,.076f},{.22f,.91f,.75f,1},S::Glow,yaw);
      r.DrawSegment(at(x,1.294f,-.323f),at(x,1.342f,-.323f),.088f,.084f,bronze,S::Metal);
      r.DrawSegment(at(x,1.337f,-.323f),at(x,1.385f,-.323f),.065f,.06f,rope,S::Wood);
    }
    r.DrawMesh(M::Box,at(x,1.073f,-.337f),{.142f,.148f,.152f},strap,S::WornLeather,yaw);
    r.DrawMesh(M::Sphere,at(x,1.091f,-.412f),{.044f,.044f,.03f},bronze,S::WornMetal,yaw);
  }
  r.DrawSegment(at(-.23f,1.05f,-.18f),at(-.31f,1.08f,-.23f),.048f,.042f,bronze,S::Metal);
  Lantern(r,at(-.31f,1.08f,-.23f),.13f*std::sin(8.72f*d.elapsed),t,false);
}

inline void Driver(Renderer& r,const D& d,float t) {
  const bool hurt=!d.Report() && !d.Paid(),moving=d.Walking(),down=d.phase<=D::Phase::Rescue;
  const Q q=d.Driver();
  const float look=hurt?.32f:-.83f;
  const float yaw=look+std::remainder(d.Facing()-look,tau)*(moving?
    std::clamp(std::min(d.elapsed,d.Duration()-d.elapsed)*4,0.f,1.f):0.f);
  const float phase=std::fmod(d.elapsed*1.39f,1.f);
  const float weight=moving?std::clamp(std::min(d.elapsed,d.Duration()-d.elapsed)*7,0.f,1.f):0.f;
  const float stride=weight*std::sin(phase*tau);
  CharacterOutfit wear{};
  wear.weapon=wear.armor=wear.helm=false;wear.appearance={1,1,0};wear.face=HumanFace::Broad;
  auto a=animation::Idle(t,1.7f);
  a.authoredGait=true;a.authoredPhase=phase;a.gaitWeights[0]=weight;
  a.authoredMotion=playerclips::Sample(playerclips::Clip::WalkForward,phase);
  a.travel=weight;a.lean=down?.46f:hurt?.197f+.06f*stride:.024f;
  a.bank=hurt?-.108f-.032f*stride:0;
  auto actor=PrepareCharacter(0,stride,wear,a);
  actor.showHeldItems=false;
  for(auto& arm:actor.pose.arms) {
    const float side=arm.root.x>0?1.f:-1.f;
    const auto root=arm.root;
    arm.joint={root.x+.063f*side,root.y-.235f,root.z+.108f};
    arm.end={arm.joint.x-.254f*side,arm.joint.y+.045f,arm.joint.z+.113f};
    if(side>0 && hurt) {
      arm.end={arm.joint.x-.036f,arm.joint.y+.07f,arm.joint.z+.24f};
      const Q hand=Shift(q,yaw,arm.end.x,arm.end.z);
      const V grip{hand.x,rpg::WorldMap::Height(q)+arm.end.y,hand.z};
      const V toe=Ground(Shift(q,yaw,.43f,.25f-.28f*stride));
      r.DrawSegment(toe,Offset(grip,0,.13f,0),.047f,.051f,oak,S::Wood);
      r.DrawMesh(M::Sphere,Offset(grip,0,.145f,0),{.082f,.097f,.092f},bronze,S::Metal);
    }
  }
  DrawPreparedCharacter(r,q,rpg::WorldMap::Height(q),yaw,{.26f,.45f,.39f,1},wear,actor,437);
  if(d.phase==D::Phase::Rescue)Circle(r,q,D::reach,honey,.079f);
  if(d.Escort()) {
    Pannier(r,d,actor.pose,q,yaw,t);
    Circle(r,q,.63f,{1,.72f,.22f,.89f},.063f);
  }
}

inline void Net(Renderer& r,float flash) {
  const auto knot=[&](int spoke,int ring) {
    const float u=ring/5.f;
    const float h=(.13f+2.31f*(1-flash)*(.3f+.7f*(1-u*u)))*flash*1.91f;
    return Up(Shift(D::snare,tau*(spoke+.5f*(ring%2))/16,0,u*5.4f),h);
  };
  for(int i=0;i<16;++i)for(int band=1;band<=5;++band) {
    const auto a=knot(i,band-1),b=knot(i,band),c=knot(i+1,band);
    r.DrawSegment(a,b,.029f,.031f,rope,S::WornCloth);
    r.DrawSegment(b,c,.028f,.036f,rope,S::WornCloth);
    if(band==5 || i%4==0)r.DrawEffectStreak(a,b,.047f*flash,honey);
  }
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,float t) {
  const auto& d=scene.World().watch.wagon;
  if(d.Offer())return;
  const Q p=scene.Player().position;
  if(Range(p,D::camp)<37.f) {
    Camp(r,d,t);
    if(d.phase<=D::Phase::Fight && (!d.mirrors || !d.Searching()))Ruts(r,d,t);
    if(d.CanSpring() || (d.Fighting() && d.net && d.flash>0)) {
      const auto pole=Up(D::snare,1.29f);
      r.DrawSegment(Ground(D::snare),pole,.12f,.134f,oak,S::Wood);
      r.DrawSegment(pole,Offset(pole,.31f,-.12f,0),.17f,.099f,wine,S::WornCloth);
      if(d.CanSpring()) {
        Circle(r,D::snare,5.4f,{1,.63f,.18f,.69f},.07f);
        Circle(r,D::snare,D::reach,honey,.11f);
      } else Net(r,d.flash);
    }
  }
  if(d.mirrors && d.phase<=D::Phase::Fight && Range(p,D::camp)<46.f)Bearings(r,d,t);
  if(d.Fighting())for(const auto& e:scene.Combatants()) {
    if(!D::Member(e.id) || e.health<=0 || e.stunned<=0 || e.exposed<=0)continue;
    const V base=Ground(e.position);
    const auto helix=[&](int i) {
      const float f=i/32.f;
      return vigilview::Radial(base,f*tau*2.65f+t*(d.mirrors?6.f:1.6f),.48f+.072f*std::sin(f*tau),.15f+1.47f*f);
    };
    for(int i=0;i<32;++i) {
      const auto a=helix(i),b=helix(i+1);
      if(!d.mirrors)r.DrawSegment(a,b,.039f,.04f,rope,S::WornCloth);
      if(d.mirrors || i%4==0)r.DrawEffectStreak(a,b,.042f,d.mirrors?ice:honey);
    }
    r.DrawEffectGlow(Offset(base,0,1.62f,0),.47f+.14f*std::sin(9*t),d.mirrors?ice:honey);
  }
  if(Range(p,d.Driver())<32.f)Driver(r,d,t);
  if(d.Report() || d.Paid()) {
    if(Range(p,D::shelter)<32)for(int i=0;i<int(d.Stock())-d.issued;++i) {
      const auto box=Ground({-1.49f-.72f*i,-23.93f});
      r.DrawAuthoredAsset(A::Chest,box,{.64f,.63f,.64f},-.16f+i*.29f);
      if(d.Paid())r.DrawEffectGlow(Offset(box,0,.56f,0),.26f+.058f*std::sin(t*3+i),ice);
    }
    if(d.Supplies())Circle(r,D::shelter,2.2f,{.23f,.92f,.7f,.77f},.063f);
    return;
  }
  if(!d.Escort())return;
  for(unsigned i=d.leg;i<D::forks;++i)for(int k=0;k<2;++k)
    Spring(r,D::Pad(i,k),d.NeedBrake(i,k),d.leg==i && (d.Choosing() || d.lane==k),
      i==d.leg && k==d.lane?d.pressure:0,t);
  if(d.Walking()) {
    const auto dest=d.Destination(),from=d.Driver();
    for(int j=0;j<6;++j) {
      const float u=std::fmod(.58f*t+j/6.f,1.f);
      r.DrawEffectGlow(Up({from.x+u*(dest.x-from.x),from.z+u*(dest.z-from.z)},.25f),.117f,honey);
    }
  }
  if(d.flash>0 && d.leg) {
    const bool hit=(d.broken&(1u<<(d.leg-1)))!=0;
    if(hit)defenceview::Shatter(r,Up(d.Origin(),.77f),d.flash,true,.87f);
    else Circle(r,d.Origin(),.31f+2.36f*(1-d.flash),{.3f,.93f,.89f,d.flash},.16f*d.flash);
  }
}
}
