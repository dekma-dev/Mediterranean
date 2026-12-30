#pragma once
#include "game/BreadView.h"

namespace campview {
using namespace breadview;
using Camp=rpg::TrailCamp;
constexpr C soot{.11f,.084f,.069f,1},iron{.22f,.19f,.17f,1},rope{.64f,.46f,.25f,1};

inline void Fire(Renderer& r,Q p,float time,int id,float strength) {
  const auto at=[&](float h){return At(p,h);};
  const float wind=.5f*std::sin(time*.72f+id);
  for(int i=0;i<8;++i) {
    const auto q=ironview::Radial(p,i*pi*.25f,.17f);
    const float pulse=.5f+.5f*std::sin(i*4.f+time*(7+.4f*i));
    r.DrawMesh(M::SphereLow,At(q,.154f),{.19f,.092f,.15f},{1,.16f+.28f*pulse,.04f,1},S::Glow);
    r.DrawEffectSprite(E::Flame,At(q,.23f+strength*.064f*pulse),(.21f+.085f*pulse)*strength,
      (.37f+.31f*pulse)*strength,wind*.4f,{1,.54f+.29f*pulse,.17f,.9f*strength});
  }
  for(int i=0;i<12;++i) {
    const float f=std::fmod(time*(.43f+.024f*i)+i*.267f,1.f);
    const auto puff=Offset(at(.63f+f*1.83f),f*wind+.07f*std::sin(time+5*i),0,.12f*std::sin(time*.8f+i)*f);
    r.DrawEffectSprite(E::Smoke,puff,.13f+.63f*f,.16f+.74f*f,f+i,{.78f,.74f,.68f,.21f*(1-f)*strength});
    const auto spark=Offset(at(.29f+f*1.07f),wind*f+.21f*std::sin(i*1.71f+f),0,.18f*std::sin(i+f*3));
    r.DrawEffectStreak(spark,Offset(spark,wind*.013f,.04f,0),.013f,{1,.55f,.08f,strength*(1-f)});
  }
  r.AddCombatLight(at(.59f),4.25f,{1,.43f,.11f},strength*(3.27f+.31f*std::sin(11*time)));
}

inline void Pitch(Renderer& r,int i,const Camp& camp,float t,float range) {
  const Q p=Camp::sites[i].point;
  const bool bound=camp.home==i;
  const float side=Camp::ShelterSide(i);
  const auto at=[&](float x,float h,float z){return At({p.x+x,p.z+z*side},h);};
  const float base=rpg::WorldMap::Height(p);
  const auto frame=[&](float x,float y,float z){return V{p.x+x,base+y,p.z+z*side};};
  // The clear side faces the road and the recovery point.
  r.DrawAuthoredAsset(A::LogPile,at(-1.51f,0,.31f),{.72f,.74f,.72f},.43f);
  r.DrawAuthoredAsset(A::Bench,at(1.63f,0,.17f),{.8f,.8f,.8f},-1.41f);
  const C canvas=i%2?C{.5f,.235f,.128f,1}:C{.14f,.32f,.31f,1};
  // Waxed canvas lean-to. Each strip rests between the same two rafters.
  for(float sign:{-1.f,1.f}) {
    r.DrawSegment(at(sign*.93f,-.17f,1.04f),frame(sign*.93f,1.71f,1.04f),.081f,.067f,oak,S::Bark);
    r.DrawSegment(frame(sign*.93f,1.62f,1.04f),at(sign*1.3f,.01f,1.94f),.031f,.028f,rope,S::Cloth);
    r.DrawSegment(at(sign*1.3f,-.06f,1.94f),at(sign*1.29f,.2f,1.94f),.055f,.064f,oak,S::Wood);
  }
  r.DrawSegment(frame(-1.1f,1.61f,1.04f),frame(1.1f,1.61f,1.04f),.091f,.093f,oak,S::Bark);
  for(int k=0;k<7;++k) {
    const float x=(k-3)*.295f;
    const float h=1.58f-.08f*std::cos(x*pi*.5f);
    const auto a=frame(x,h,1.03f),b=at(x,.12f,2.04f);
    const float dy=a.y-b.y,dz=b.z-a.z;
    r.DrawMesh(M::Box,frame(x,h-dy*.5f,1.535f),{.316f,.055f,std::hypot(dy,dz)},canvas,S::WornCloth,0,std::atan2(dy,dz));
    r.DrawSegment(a,Offset(a,0,-.11f-.036f*std::sin(t*2+k),-.057f*side),.301f,.036f,k==3?rope:canvas,S::WornCloth);
  }
  if(range>21)return;
  r.DrawAuthoredAsset(A::Crate,at(-.53f,0,1.23f),{.57f,.57f,.57f},-.13f);
  if(bound)Lantern(r,frame(.8f,1.47f,1),.08f*std::sin(t*1.31f),t,false);
  const float light=bound?1.f:camp.kindling==i?camp.tending/Camp::lighting:0;
  r.DrawMesh(M::Sphere,at(0,.018f,0),{1.05f,.088f,.96f},soot,S::Stone);
  for(int k=0;k<13;++k) {
    const float a=2*pi*k/13;
    r.DrawMesh(M::Rock,At(ironview::Radial(p,a,.49f),.08f),{.29f,.21f+.053f*std::sin(7.f*k),.255f},
      k%2?C{.42f,.39f,.33f,1}:C{.32f,.295f,.27f,1},S::Stone,a,.16f*std::sin(3.f*k));
  }
  for(int k=0;k<5;++k) {
    const auto a=ironview::Radial(p,k*2.4f,.38f);
    r.DrawSegment(At(a,.093f),at(0,.25f+.014f*k,0),.104f,.095f,soot,S::Bark);
  }
  for(float sign:{-1.f,1.f}) {
    r.DrawSegment(at(.67f*sign,.01f,0),frame(.63f*sign,1.2f,0),.07f,.061f,oak,S::Wood);
    r.DrawSegment(frame(0,1.07f,0),frame(.21f*sign,.78f,0),.023f,.026f,iron,S::WornMetal);
  }
  r.DrawSegment(frame(-.78f,1.09f,0),frame(.78f,1.09f,0),.073f,.066f,oak,S::Bark);
  r.DrawMesh(M::Sphere,frame(0,.66f,0),{.485f,.38f,.485f},iron,S::WornMetal);
  r.DrawMesh(M::Sphere,frame(0,.79f,0),{.49f,.073f,.49f},bronze,S::Metal);
  if(light>.02f)Fire(r,p,t,i,light);
  if(range<8)Band(r,p,Camp::reach,.049f,bound?amber:sage,.12f);
}

inline void Work(Renderer& r,const rpg::GateWatch& w,Q p,float base,float yaw,
                 const CharacterOutfit& outfit,const PreparedCharacter& player,C tint) {
  const auto& camp=w.camp;
  const bool oven=camp.Baking();
  const auto aim=oven?w.bread.Oven():Camp::sites[camp.kindling].point;
  const float u=oven?camp.elapsed/camp.Interval():camp.tending/Camp::lighting;
  const float stroke=std::sin(u*pi);
  const float reach=std::min(1.f,oven?camp.stroke+u:u)*6.f;
  const float fade=std::min({1.f,reach,(oven?3-camp.stroke-u:1-u)*6.f});
  const float angle=std::atan2(aim.x-p.x,aim.z-p.z);
  yaw+=std::remainder(angle-yaw,2*pi)*fade;
  auto actor=player;
  auto& pose=actor.pose;
  actor.showHeldItems=false;
  pose.upperPitch+=fade*(oven?.12f+.13f*stroke:.36f+.09f*stroke);
  pose.headPitch+=.18f*fade;
  V hands[2]{};
  for(int side=0;side<2;++side) {
    auto& arm=pose.arms[side];
    const float x=side?.115f:-.115f;
    const float z=.26f+.15f*stroke+(side?.096f:0);
    const V goal{x,arm.root.y-(oven?.34f:.48f)+.035f*std::sin(u*4*pi+side),arm.root.z+z};
    pose.RestArm(side,Offset(arm.end,fade*(goal.x-arm.end.x),fade*(goal.y-arm.end.y),fade*(goal.z-arm.end.z)));
    hands[side]=Local(p,yaw,base,arm.end);
  }
  DrawPreparedCharacter(r,p,base,yaw,tint,outfit,actor,1);
  const auto start=hands[0];
  const auto mid=hands[1];
  if(!oven) {
    r.DrawSegment(start,Offset(mid,0,-.23f,0),.032f,.039f,oak,S::Wood);
    r.DrawEffectGlow(mid,.31f,{1,.47f,.11f,.74f});return;
  }
  const float depth=.68f-.5f*stroke;
  const auto tip=Offset(At(aim,.91f),-depth*std::sin(angle),0,-depth*std::cos(angle));
  r.DrawSegment(start,mid,.044f,.051f,oak,S::Wood);
  r.DrawSegment(mid,tip,.052f,.052f,oak,S::Wood);
  r.DrawMesh(M::Box,tip,{.37f,.036f,.46f},oak,S::Wood,angle);
  if(camp.stroke)r.DrawMesh(M::Sphere,Offset(tip,0,.093f,0),{.298f,.154f,.34f},
     camp.pressed && !camp.Hit()?soot:camp.stroke==1?rope:C{.88f,.47f,.15f,1},S::WornCloth,angle);
  if(camp.InTime(w.bread) || camp.Hit())r.DrawEffectGlow(tip,.62f,{1,.67f,.19f,.44f});
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& s,float t) {
  const auto& w=s.World().watch;
  if(!w.bread.Delivered())return;
  for(int i=0;i<Camp::count;++i) {
    const float range=L::Distance(s.Player().position,Camp::sites[i].point);
    if(range<36)Pitch(r,i,w.camp,t,range);
  }
}
}
