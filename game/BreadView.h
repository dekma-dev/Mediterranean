#pragma once
#include "game/LanternView.h"
#include "game/AfterBellView.h"

namespace breadview {
using namespace northview;
using B=rpg::BreadRun;
using L=rpg::LanternRun;
using Q=rpg::Vec2;
using A=authored::Asset;
using E=Renderer::EffectArt;
using bellview::Local;
using ironview::At;
using ironview::Band;
using convoyview::Shift;
inline constexpr C amber{1,.67f,.18f,.94f},sage{.27f,1,.71f,.96f},russet{.62f,.16f,.045f,1};
inline constexpr float pi=3.14159265f;

inline void Sack(Renderer& r,V p,float a,float spin,bool split,float size=1.f) {
  const C cloth=split?C{.58f,.39f,.22f,1}:C{.84f,.69f,.44f,1};
  const auto at=[&](float h) {
    const float d=h*std::sin(spin)*size;
    return Offset(p,d*std::sin(a),h*std::cos(spin)*size,d*std::cos(a));
  };
  r.DrawMesh(M::Sphere,p,{.47f*size,.58f*size,.42f*size},cloth,S::WornCloth,a,spin);
  r.DrawSegment(at(.19f),at(.30f),.28f*size,.09f*size,cloth,S::WornCloth);
  r.DrawSegment(at(.28f),at(.36f),.08f*size,.21f*size,cloth,S::WornCloth);
  r.DrawSegment(at(.235f),at(.29f),.16f*size,.14f*size,split?russet:oak,S::WornLeather);
  r.DrawSegment(at(-.082f),at(-.02f),.472f*size,.479f*size,split?russet:C{.16f,.36f,.37f,1},S::WornCloth);
}

// Position the cloth in the same solved wrist frame as the character. The
// live pose remains intact when the sack is delivered or dropped.
inline V Receive(Renderer& r,const B& b,const L& lamps,Q p,float base,float yaw,
                 const CharacterOutfit& outfit,const PreparedCharacter& hero,C tint) {
  auto pose=hero;pose.showHeldItems=false;
  const float close=b.Flying()?std::clamp(1-(b.Window(lamps)-b.elapsed)/.52f,0.f,1.f):1.f;
  pose.pose.upperPitch+=.03f+.09f*close;
  V grip{};
  for(unsigned side=0;side<2;++side) {
    auto& arm=pose.pose.arms[side];
    pose.pose.RestArm(side,{arm.root.x*.84f,arm.root.y-.17f-.14f*close,arm.root.z+.44f-.10f*close});
    grip=Offset(grip,arm.end.x*.5f,arm.end.y*.5f,arm.end.z*.5f);
  }
  DrawPreparedCharacter(r,p,base,yaw,tint,outfit,pose,1);
  const V centre=Local(p,yaw,base,Offset(grip,0,.055f,-.017f));
  if(b.Carrying())Sack(r,centre,yaw,-.34f,!(b.caught&b.Bit()),.92f);
  return centre;
}

inline float Bearing(const B& b) {
  const auto angle=[](unsigned i){
    const auto p=B::stops[i],q=B::stops[i+1];return std::atan2(q.x-p.x,q.z-p.z);
  };
  const float a=angle(std::min(2u,b.stop));
  if(!b.Moving() || b.stop>=2)return a;
  const float u=std::clamp((b.Fraction()-.72f)/.28f,0.f,1.f);
  return a+std::remainder(angle(b.stop+1)-a,2*pi)*u*u*(3-2*u);
}

inline void Cart(Renderer& r,const B& b,Q hero,float t) {
  const Q p=b.Cart();
  const float a=Bearing(b),travel=b.Mileage();
  const auto height=[&](float x,float z){return rpg::WorldMap::Height(Shift(p,a,x,z));};
  const float pitch=std::atan((height(0,.7f)-height(0,-.7f))/1.4f);
  const float roll=std::atan((height(-.5f,0)-height(.5f,0)));
  const auto base=At(p,.018f+.009f*std::sin(travel*9));
  const auto on=[&](float x,float y,float z){return Local(p,a,base.y,{x,y+z*pitch-x*roll,z});};
  r.DrawRollingCart(base,a+pi,pitch,roll,.68f,travel);
  for(unsigned n=0;n<b.Loaded();++n) {
    const float x=n==2?0.f:n==0?-.21f:.21f;
    Sack(r,on(x,.85f,n==2?.25f:-.19f),a,.13f*(int(n)-1),!(b.caught&(4u>>n)),.83f);
  }
  r.DrawSegment(on(.46f,.46f,-.55f),on(.46f,1.73f,-.55f),.046f,.051f,oak,S::Wood);
  r.DrawSegment(on(.46f,1.69f,-.55f),on(.74f,1.69f,-.55f),.055f,.055f,bronze,S::WornMetal);
  Lantern(r,on(.72f,1.67f,-.55f),.17f*std::sin(6*travel)+.05f*std::sin(3*t),t,false);
  const float gait=b.Moving() && !b.Waiting(hero)?std::min(1.f,6*std::min(b.elapsed,b.Duration()-b.elapsed)):0.f;
  const float phase=std::fmod(travel/1.38f,1.f);
  auto motion=animation::Idle(t,.9f);
  motion.lean=.09f+.12f*gait;motion.authoredGait=true;motion.authoredPhase=phase;
  motion.gaitWeights[0]=motion.travel=gait;
  motion.authoredMotion=playerclips::Sample(playerclips::Clip::WalkForward,phase);
  CharacterOutfit coat{};coat.weapon=coat.helm=false;coat.face=HumanFace::Broad;
  auto man=PrepareCharacter(0,gait*std::sin(phase*2*pi),coat,motion);man.showHeldItems=false;
  const auto q=Shift(p,a,0,1.56f);
  const float h=rpg::WorldMap::Height(q);
  for(unsigned side=0;side<2;++side) {
    auto& arm=man.pose.arms[side];
    const float sign=side?1.f:-1.f;
    man.pose.RestArm(side,{sign*.31f,arm.root.y-.47f,arm.root.z-.19f});
    r.DrawSegment(on(sign*.34f,.48f,.25f),Local(q,a,h,arm.end),.064f,.054f,oak,S::Wood);
  }
  DrawPreparedCharacter(r,q,h,a,{.52f,.29f,.13f,1},coat,man,490);
  if(b.phase==B::Phase::Ready || b.Carrying() || b.Choosing())
    Band(r,p,B::reach,.082f,b.Carrying()?sage:amber,.2f);
  if(gait>0)for(int k=0;k<4;++k) {
    const float f=std::fmod(travel*.69f+k*.25f,1.f);
    r.DrawEffectSprite(E::Dust,on(k%2?.48f:-.48f,.14f+f*.28f,-f),f*.65f,f*.43f,k+t,{.69f,.55f,.36f,.38f*(1-f)});
  }
}

inline constexpr float release=.39f;
inline V Miller(Renderer& r,const B& b,float t) {
  const auto p=b.Chute(),q=b.Landing();
  const float yaw=std::atan2(q.x-p.x,q.z-p.z);
  const bool ready=b.phase==B::Phase::Ready;
  const float time=b.Flying()?b.elapsed:ready?0.f:2.f;
  const float dip=std::sin(pi*std::min(1.f,time/release));
  const float push=std::clamp((time-.19f)/.20f,0.f,1.f);
  const float rest=std::clamp((time-.52f)/.43f,0.f,1.f);
  auto motion=animation::Idle(t,1.1f);
  motion.lean=.035f+dip*.22f-.083f*push*(1-rest);
  CharacterOutfit wear{};wear.weapon=false;wear.gloves=true;
  if(b.stop==1)wear.model=visual::BodyModel::Female;
  auto worker=PrepareCharacter(0,0,wear,motion);worker.showHeldItems=false;
  const float base=rpg::WorldMap::Height(p)-.056f*dip;
  V centre{};
  for(unsigned k=0;k<2;++k) {
    auto& arm=worker.pose.arms[k];
    const float sign=k?1.f:-1.f;
    worker.pose.RestArm(k,{sign*(.18f+.16f*rest),arm.root.y-.28f-.115f*dip+.49f*push-.66f*rest,
      .36f+.083f*push-.32f*rest});
    centre=Offset(centre,arm.end.x*.5f,arm.end.y*.5f,arm.end.z*.5f);
  }
  DrawPreparedCharacter(r,p,base,yaw,b.stop==1?C{.18f,.43f,.31f,1}:C{.55f,.28f,.14f,1},wear,worker,491+b.stop);
  r.DrawAuthoredAsset(A::Crate,Ground(Shift(p,yaw,.96f,-.22f)),{.83f,.83f,.83f},yaw);
  return Local(p,yaw,base,Offset(centre,0,.067f,.018f));
}

inline void Throw(Renderer& r,const B& b,const L& l,float t,V hands) {
  const auto p=b.Landing(),chute=b.Chute();
  const auto grip=Miller(r,b,t);
  const float radius=b.Radius(l),span=b.Window(l);
  const bool inside=b.canCatch;
  const auto shade=b.Dropped()?amber:inside?sage:b.Torn(l)?C{1,.35f,.095f,1}:amber;
  if(b.Dropped()) {
    Sack(r,At(p,.22f),1.02f,1.46f,true);
    for(int j=0;j<19;++j) {
      const auto q=ironview::Radial(p,2.4f*j,.07f+.032f*j);
      r.DrawMesh(M::SphereLow,At(q,.023f),{.10f,.033f,.077f},{.85f,.76f,.57f,1},S::WornCloth);
    }
    Band(r,p,1.54f,.1f,amber,.17f);return;
  }
  if(!b.Flying() && b.phase!=B::Phase::Ready)return;
  const float u=b.Flying()?std::clamp((b.elapsed-release)/(span-release),0.f,1.f):0.f;
  const float yaw=std::atan2(p.x-chute.x,p.z-chute.z);
  const V start=Local(chute,yaw,Ground(chute).y,{0,1.71f,.46f}),end=At(p,1.12f);
  const V contact=inside?hands:At(p,.22f);
  // Retain the launch arc. Settle the last half second into the actual
  // wrist frame or the spilled sack on the ground, including the dust wake.
  const auto settle=[&](float f) {
    const float v=std::clamp(1-(1-f)*(span-release)/.52f,0.f,1.f);
    return v*v*(3-2*v);
  };
  auto arc=[&](float f) {
    const float lift=f*(1-f),k=settle(f);
    return Offset(start,(end.x-start.x)*f+lift*(b.stop==1?-2.f:1.3f)+(contact.x-end.x)*k,
      (end.y-start.y)*f+7.55f*lift+(contact.y-end.y)*k,(end.z-start.z)*f+(contact.z-end.z)*k);
  };
  Band(r,p,radius,.106f,shade,b.Flying()?.36f:.15f,0,true);
  if(b.elapsed<release){Sack(r,grip,yaw,.16f,false);return;}
  Band(r,p,radius*(1-b.elapsed/span),.073f,shade,.25f);
  const auto point=arc(u);
  Sack(r,point,yaw+u,.16f+2*pi*u+(inside?-.50f:1.30f)*settle(u),false,inside?1-.08f*settle(u):1);
  r.DrawEffectGlow(point,.89f,{1,.71f,.26f,.48f});
  r.AddCombatLight(point,2.55f,{1,.64f,.22f},2.1f);
  for(int k=1;k<=14;++k) {
    const float j=k/14.f;
    const auto dust=arc(std::max(0.f,u-.19f*j));
    r.DrawEffectSprite(E::Dust,Offset(dust,.14f*std::sin(4*k+t),-.25f*j,.07f*std::cos(3*k+t)),
      .23f*j,.24f*j,t+k,{.93f,.83f,.56f,.55f*(1-j)});
    if(k%2)r.DrawEffectStreak(arc(u+(1-u)*(j-.07f)),arc(u+(1-u)*j),.035f,shade);
  }
}

inline void Oven(Renderer& r,const B& b,float t) {
  const auto p=b.Oven();
  const float a=b.phase==B::Phase::Pass?1.65f:1.21f;
  const float base=rpg::WorldMap::Height(p);
  const auto at=[&](float x,float y,float z){return Local(p,a,base,{x,y,z});};
  const C ash{.31f,.28f,.245f,1},brick{.55f,.32f,.21f,1};
  r.DrawMesh(M::Box,at(0,.32f,0),{1.43f,.8f,1.23f},ash,S::Stone,a);
  r.DrawMesh(M::Sphere,at(0,.88f,-.12f),{1.52f,1.32f,1.37f},brick,S::Stone,a);
  r.DrawMesh(M::Box,at(0,1.56f,-.32f),{.49f,1.23f,.54f},ash,S::Stone,a);
  for(float h:{1.78f,2.1f})r.DrawMesh(M::Box,at(0,h,-.32f),{.62f,.14f,.66f},brick,S::Stone,a);
  r.DrawMesh(M::Box,at(0,.69f,.49f),{1.48f,.1f,.79f},ash,S::Stone,a);
  r.DrawMesh(M::Sphere,at(0,.82f,.57f),{.86f,.8f,.21f},{.038f,.018f,.014f,1},S::Stone,a);
  for(int j=0;j<=10;++j) {
    const float f=j*pi/10;
    r.DrawMesh(M::Box,at(.49f*std::cos(f),.83f+.49f*std::sin(f),.545f),
      {.21f,.146f,.31f},j%2?brick:ash,S::Stone,a,0,visual::ShadowMode::Cast,f);
  }
  for(int i=0;i<6;++i) {
    const float u=std::fmod(t*.37f+i/6.f,1.f);
    r.DrawEffectSprite(E::Smoke,at(u*.42f,2.22f+u*1.55f,-.32f),.26f+u*.63f,.54f+u*.4f,t*.35f+i,{.69f,.62f,.56f,.36f*(1-u)});
    const float flicker=std::sin(t*11+i*7);
    r.DrawEffectSprite(E::Flame,at((i-2.5f)*.097f,.875f,.696f),.26f,.32f+.13f*flicker,.09f*flicker,{1,.62f,.17f,.95f});
  }
  r.AddCombatLight(at(0,.98f,1),4.3f,{1,.48f,.15f},3.1f+.25f*std::sin(t*11));
  r.DrawAuthoredAsset(A::Crate,Ground(Shift(p,a,1.23f,.18f)),{.92f,.9f,.92f},a);
  r.DrawMesh(M::Box,at(1.23f,.86f,.18f),{1.02f,.083f,.94f},oak,S::Wood,a);
  for(unsigned k=0;k<=b.Intact();++k) {
    const float x=1.02f+(k%2)*.42f,z=.36f-(k/2)*.38f;
    r.DrawMesh(M::Sphere,at(x,.973f,z),{.35f,.163f,.247f},{.84f,.48f,.17f,1},S::WornCloth,a);
    for(float d:{-.063f,.063f})r.DrawSegment(at(x+d-.021f,1.04f,z-.05f),at(x+d+.021f,1.04f,z+.05f),.022f,.017f,amber,S::Wood);
  }
}

// Green cords mark intact panes. Repaired lamps keep their rust-red ties.
inline void Register(Renderer& r,const rpg::GateWatch& w,Q p,float yaw,float t) {
  const auto at=[&](float x,float y,float z){return Local(p,yaw,rpg::WorldMap::Height(p),{x,y,z});};
  for(float x:{-.92f,.92f})r.DrawSegment(at(x,-.1f,0),at(x,2.23f,0),.115f,.115f,oak,S::Wood);
  r.DrawMesh(M::Box,at(0,2,0),{2.23f,.14f,.34f},oak,S::Wood,yaw);
  r.DrawMesh(M::Box,at(0,.92f,0),{1.92f,.78f,.12f},oak,S::Wood,yaw);
  for(unsigned k=0;k<3;++k) {
    const float x=(int(k)-1)*.53f;
    const bool damaged=(w.lanterns.wounds&(1u<<k))!=0;
    if(w.lanterns.Lit(k)) {
      Lantern(r,at(x,1.97f,.07f),.05f*std::sin(t*2+k),t,false);
      r.DrawMesh(M::Box,at(x,1.02f,.072f),{.35f,.63f,.026f},damaged?russet:C{.11f,.42f,.36f,1},S::WornCloth,yaw);
      for(float z:{-.098f,.098f})r.DrawSegment(at(x-.11f,.89f,z),at(x+.11f,damaged?1.18f:.89f,z),.033f,.034f,bronze,S::Metal);
    }
  }
  if(w.Paid() || w.cut || w.rung || w.lanterns.diversionUsed) {
    r.DrawMesh(M::WatchBell,at(.94f,2.37f,0),{.46f,.46f,.46f},w.rung?russet:bronze,S::WornMetal,yaw);
    if(w.cut)r.DrawSegment(at(.85f,2.33f,0),at(1.22f,2.19f,0),.038f,.024f,oak,S::Cloth);
    if(w.lanterns.diversionUsed)r.DrawEffectGlow(at(.94f,2.41f,0),.77f,sage);
  }
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& s,float t,V hands) {
  const auto& w=s.World().watch;
  const auto& b=w.bread;
  const auto hero=s.Player().position;
  if(!w.lanterns.Paid() && !w.Paid())return;
  if(L::Distance(hero,{-4.46f,-13.16f})<23)Register(r,w,{-4.46f,-13.16f},1.22f,t);
  if(L::Distance(hero,{-18.8f,-21.37f})<23)Register(r,w,{-18.8f,-21.37f},1.86f,t);
  if(b.Delivered()) {
    if(L::Distance(hero,b.Oven())<27)Oven(r,b,t);
    if(b.ByHeat(hero))Band(r,b.Oven(),2.85f,.054f,amber,.12f);
  }
  if(!w.lanterns.Paid() || b.Delivered() || L::Distance(hero,b.Cart())>30)return;
  Cart(r,b,hero,t);
  if(!b.Started() || b.Choosing() || b.Moving())return;
  Throw(r,b,w.lanterns,t,hands);
}
}
