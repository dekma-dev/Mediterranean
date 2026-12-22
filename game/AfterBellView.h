#pragma once
#include "game/DefenceView.h"
#include "game/AfterBell.h"

namespace bellview {
using namespace northview;
using B=rpg::AfterBell;
using A=authored::Asset;
using E=Renderer::EffectArt;
using convoyview::Shift;
using sealview::Circle;
using sealview::tau;
inline constexpr C brass{1,.73f,.23f,.94f},water{.21f,.69f,.89f,.91f},beam{.36f,.91f,.8f,.94f};
inline V Local(rpg::Vec2 p,float yaw,float base,V point) {
  const auto q=Shift(p,yaw,point.x,point.z);
  return {q.x,base+point.y,q.z};
}
inline void Container(Renderer& r,V floor,float radius,float height,bool full) {
  const auto at=[&](float a,float y,float k){
    return Offset(floor,radius*k*std::sin(a),height*y,radius*k*std::cos(a));
  };
  for(int j=0;j<14;++j) {
    const float a=j*tau/14,b=(j+1)*tau/14;
    r.DrawMesh(M::Box,at(a,.5f,.98f),{.445f*radius,height,.15f*radius},oak,S::Wood,a);
    for(float h:{.18f,.89f})
      r.DrawSegment(at(a,h,1.08f),at(b,h,1.08f),radius*.16f,radius*.14f,iron,S::ForgedSteel);
  }
  if(full)r.DrawMesh(M::Sphere,Offset(floor,0,height*.85f,0),{radius*1.95f,.046f,radius*1.95f},water,S::Metal);
}

inline void Beam(Renderer& r,rpg::Vec2 q,float yaw,bool moving) {
  const auto at=[&](float x,float h,float z) {
    const auto p=Shift(q,yaw,x,z);
    return Offset(Ground(p),0,h,0);
  };
  const auto log=[&](float d){return at(0,.27f,d);};
  r.DrawSegment(log(-1.38f),log(1.05f),.31f,.29f,oak,S::Wood);
  for(float z:{-1.09f,-.89f,.52f,.83f})
    r.DrawSegment(log(z),log(z+.1f),.367f,.363f,moving?bronze:iron,S::WornMetal);
  for(float side:{-1.f,1.f}) {
    r.DrawSegment(at(side*.24f,.105f,-1.34f),at(side*.24f,.105f,1.06f),.083f,.147f,iron,S::Wood);
    r.DrawSegment(at(side*.24f,.105f,1.06f),at(side*.24f,.3f,1.36f),.084f,.12f,iron,S::WornMetal);
  }
  for(float z:{-.55f,.34f})r.DrawSegment(at(-.34f,.158f,z),at(.34f,.158f,z),.1f,.1f,oak,S::Wood);
}

// Only the temporary drawing pose changes. Keep locomotion, clothing and
// the solved head from the captured actor, including during camera orbit.
inline void Hero(Renderer& r,const B& b,rpg::Vec2 p,float base,float yaw,float t,
                 const CharacterOutfit& outfit,const PreparedCharacter& player,C color) {
  if(!(b.water || b.Hauling() || b.cargo.pulling)) {
    DrawPreparedCharacter(r,p,base,yaw,color,outfit,player,1);
    return;
  }
  auto pose=player;
  pose.showHeldItems=false;
  auto& arm=pose.pose.arms[1];
  const float swing=.04f*std::sin(t*6)*std::min(1.f,pose.dynamics.travel);
  arm.joint=Offset(arm.root,.099f,-.27f,b.water?.072f:-.106f);
  arm.end=Offset(arm.joint,.09f,-.17f,b.water?.224f+swing:-.198f+swing);
  const auto grip=Local(p,yaw,base,arm.end);
  if(b.cargo.pulling) {
    auto& left=pose.pose.arms[0];
    left.joint=Offset(left.root,-.078f,-.245f,-.092f);
    left.end=Offset(left.joint,-.083f,-.185f,-.189f+swing);
  }
  DrawPreparedCharacter(r,p,base,yaw,color,outfit,pose,1);
  if(b.cargo.pulling) {
    for(int j=0;j<2;++j) {
      const auto shaft=Shift(b.cargo.cart,b.cargo.yaw,j?.393f:-.393f,1.11f);
      const auto hand=Local(p,yaw,base,pose.pose.arms[j].end);
      const auto end=Offset(Ground(shaft),0,.52f,0);
      r.DrawSegment(end,hand,.055f,.061f,oak,S::Wood);
      r.DrawSegment(hand,{hand.x*.85f+end.x*.15f,hand.y*.85f+end.y*.15f,hand.z*.85f+end.z*.15f},.069f,.069f,iron,S::WornLeather);
    }
  } else if(b.water) {
    const auto bottom=Offset(grip,swing,-.52f,swing*1.5f);
    Container(r,bottom,.158f,.336f,true);
    for(float k:{-1.f,1.f})r.DrawSegment(grip,Offset(bottom,k*.147f,.31f,0),.023f,.021f,bronze,S::Metal);
  } else {
    const float heading=std::atan2(p.x-b.sled.x,p.z-b.sled.z);
    Beam(r,b.sled,heading,true);
    for(float side:{-1.f,1.f}) {
      const auto end=Offset(Ground(Shift(b.sled,heading,.165f*side,.92f)),0,.36f,0);
      const auto rope=[&](float u){
        return V{grip.x+u*(end.x-grip.x),grip.y+u*(end.y-grip.y)-.49f*u*(1-u),grip.z+u*(end.z-grip.z)};
      };
      for(int k=0;k<8;++k)r.DrawSegment(rope(k*.125f),rope((k+1)*.125f),.029f,.029f,bronze,S::WornLeather);
    }
  }
}

inline void Workshop(Renderer& r,const B& b,float t) {
  const auto p=B::carpenter;
  const auto q=Ground(p);
  const auto at=[&](float x,float y,float z){return Offset(q,x,y,z);};
  const float phase=t*3.86f;
  const float lift=std::pow(.5f+.5f*std::cos(phase),.62f);
  const float yaw=.42f;
  auto wear=CharacterOutfit{};
  wear.weapon=false;wear.gloves=true;wear.face=HumanFace::Broad;wear.appearance={2,1,0};
  auto motion=animation::Idle(t,.8f);
  motion.lean=.16f+.15f*(1-lift);
  auto worker=PrepareCharacter(0,0,wear,motion);
  auto& hammer=worker.pose.arms[1];
  hammer.joint=Offset(hammer.root,.068f,-.259f+.12f*lift,.07f);
  hammer.end=Offset(hammer.joint,-.115f,-.103f+.294f*lift,.235f-.063f*lift);
  auto& brace=worker.pose.arms[0];
  brace.joint=Offset(brace.root,-.038f,-.26f,.1f);
  brace.end=Offset(brace.joint,.149f,-.154f,.239f);
  const auto hand=Local(p,yaw,q.y,hammer.end);
  const auto mallet=Offset(hand,.108f,.31f*lift-.11f,.214f-.06f*lift);
  r.DrawSegment(hand,mallet,.039f,.045f,oak,S::Wood);
  r.DrawMesh(M::Box,mallet,{.235f,.12f,.135f},iron,S::ForgedSteel,yaw,-lift);
  DrawPreparedCharacter(r,p,q.y,yaw,{.53f,.31f,.15f,1},wear,worker,429);
  r.DrawMesh(M::Box,at(.32f,.79f,.57f),{1.76f,.123f,.54f},oak,S::Wood,yaw);
  for(float s:{-1.f,1.f})for(float z:{-.16f,.16f}) {
    const auto foot=Shift(p,yaw,.12f+.65f*s,.65f+z);
    r.DrawSegment(Ground(foot),Offset(Ground(foot),0,.8f,0),.1f,.1f,oak,S::Wood);
  }
  r.DrawMesh(M::Box,at(.29f,.902f,.55f),{1.56f,.127f,.18f},bronze,S::Wood,yaw);
  r.DrawAuthoredAsset(A::Crate,Ground({-4.64f,-14.55f}),{.82f,.86f,.86f},.39f);
  if(lift<.32f) {
    const float u=lift/.32f;
    for(int k=0;k<6;++k)r.DrawEffectStreak(mallet,Offset(mallet,.28f*std::cos(float(k))*u,.13f*u,.26f*std::sin(float(k))*u),.025f,brass);
  }
  if(!b.Working())return;
  if(b.wet!=3) {
    const V well=Ground(B::cistern);
    Container(r,well,.56f,.86f,true);
    r.DrawEffectGlow(Offset(well,0,.92f,0),.75f,water);
    if(!b.water)Circle(r,B::cistern,.77f,water,.05f);
  }
  for(unsigned i=0;i<2;++i) {
    const auto wreck=B::wreck[i];
    if(!b.Tied(i) && b.tow!=i) {
      Beam(r,wreck,i?.28f:-.25f,false);
      for(int j=0;j<7;++j) {
        const float k=2.4f*j;
        r.DrawMesh(M::Box,Offset(Ground(wreck),1.04f*std::sin(k),.095f,std::cos(k)),{.17f,.17f,1.18f},
                   j%3?oak:iron,j%3?S::Wood:S::WornMetal,k+.4f,.12f);
      }
      if(b.wet==3 && !b.Hauling())Circle(r,wreck,1.24f,brass,.044f);
    }
    if((b.water && !b.Cold(i)) || b.tow==i)Circle(r,B::pier[i],1.27f,brass,.061f);
  }
}

inline void Signals(Renderer& r,const B& b,float t,bool shuttered) {
  const auto eye=[&](unsigned i){return Offset(Ground(B::lamps[i]),0,i==3?.94f:1.75f,0);};
  for(unsigned i=0;i<3;++i) {
    const auto p=B::lamps[i];
    const auto foot=Ground(p),lens=eye(i);
    const bool lit=i<b.lit && !shuttered,current=i==b.lit;
    const float angle=lit?B::Heading(i):current?b.yaw:B::Heading(i)+1.2f;
    const C tint=lit?beam:current?brass:iron;
    r.DrawSegment(foot,lens,.15f,.15f,oak,S::Wood);
    for(float side:{-1.f,1.f})for(float front:{-1.f,1.f})
      r.DrawSegment(Offset(foot,side*.33f,0,front*.33f),Offset(foot,0,1.1f,0),.087f,.08f,iron,S::ForgedSteel);
    for(float h:{.27f,1.22f,1.41f})
      r.DrawMesh(M::Box,Offset(foot,0,h,0),{.27f,.119f,.27f},bronze,S::WornMetal,angle);
    const auto rim=[&](float a,float z) {
      const auto q=Shift(p,angle,.398f*std::cos(a),z);
      return V{q.x,lens.y+.398f*std::sin(a),q.z};
    };
    for(int j=0;j<20;++j) {
      const float a=j*tau/20;
      r.DrawSegment(rim(a,0),rim(a+tau/20,0),.071f,.063f,bronze,S::Metal);
      if(j%5==0)r.DrawSegment(rim(a,0),lens,.035f,.055f,iron,S::WornMetal);
    }
    r.DrawMesh(M::Crystal,lens,{.36f,.51f,.36f},tint,current || lit?S::Glow:S::Metal,angle);
    if(!(lit || current))continue;
    r.DrawEffectGlow(lens,.87f+.07f*std::sin(5*t+i),tint);
    r.AddCombatLight(lens,3.8f,{tint.x,tint.y,tint.z},2.4f);
    if(lit || b.aiming) {
      auto target=eye(i+1);
      const bool locked=lit || b.aligned;
      if(!locked) {
        const auto free=Shift(p,angle,0,6.8f);
        target=Offset(Ground(free),0,.28f,0);
      }
      const C light=locked?beam:brass;
      r.DrawEffectStreak(lens,target,.045f,light);
      r.DrawEffectStreak(lens,target,.22f,{light.x,light.y,light.z,.22f});
      for(int k=0;k<6;++k) {
        const float u=std::fmod(t*.64f+k/6.f,1.f);
        r.DrawEffectGlow({lens.x+u*(target.x-lens.x),lens.y+u*(target.y-lens.y),lens.z+u*(target.z-lens.z)},.21f,light);
      }
    }
    if(!current)continue;
    Circle(r,p,b.aiming?B::focusRadius:.91f,{.4f,.79f,.99f,.64f},.047f);
    if(!b.aiming)continue;
    const auto seat=B::Seat(i);
    Circle(r,seat,.54f,brass,.079f);
    Circle(r,seat,.7f,beam,.075f,b.focus/B::focusTime);
    for(int k=0;k<6;++k) {
      const auto start=Offset(Ground(Shift(p,B::Heading(i),0,1.02f+k*.52f)),0,.098f,0);
      r.DrawEffectStreak(start,Offset(start,.33f*std::sin(B::Heading(i)),0,.33f*std::cos(B::Heading(i))),.047f,brass);
    }
  }
  if(b.lit==3 && !b.Working()) {
    const auto mark=Ground(B::lamps[3]);
    r.DrawSegment(mark,Offset(mark,0,.88f,0),.139f,.139f,oak,S::Wood);
    r.DrawMesh(M::Crystal,eye(3),{.26f,.39f,.26f},beam,S::Glow);
  }
  if(b.lit==3 && b.Working()) {
    r.DrawAuthoredAsset(A::Chest,Ground(B::lamps[3]),{1.14f,1.14f,1.14f},.28f);
    Circle(r,B::lamps[3],1.22f,beam,.062f);
    r.DrawEffectGlow(eye(3),1.41f,brass);
    r.AddCombatLight(eye(3),3.7f,{1,.62f,.22f},3.5f);
  }
}

inline void Freight(Renderer& r,const rpg::TimberRun& c,float t,rpg::Vec2 hero,bool issued) {
  using T=rpg::TimberRun;
  if(!c.Done() && c.Road()) {
    Circle(r,T::dock,1.76f,brass,.075f);
    for(int i=0;i<2;++i)if(!c.Loaded(i)) {
      const auto p=T::crate[i];
      const auto base=Ground(p);
      r.DrawAuthoredAsset(A::Crate,base,{.85f,.85f,.85f},.23f+i);
      Circle(r,p,1.07f,beam,.06f);
      const auto hook=Offset(base,.34f,1.32f,-.21f);
      r.DrawSegment(Offset(base,.34f,0,-.21f),hook,.04f,.045f,oak,S::Wood);
      r.DrawEffectGlow(hook,.43f+.12f*std::sin(t*3),beam);
    }
  }
  const auto p=c.Done()?rpg::Vec2{2.69f,-16.32f}:c.cart;
  if(std::hypot(p.x-hero.x,p.z-hero.z)>42)return;
  const float a=c.Done()?.22f:c.yaw;
  const float pitch=std::atan((rpg::WorldMap::Height(Shift(p,a,0,.8f))-rpg::WorldMap::Height(Shift(p,a,0,-.8f)))/1.6f);
  const float roll=std::atan((rpg::WorldMap::Height(Shift(p,a,-.65f,0))-rpg::WorldMap::Height(Shift(p,a,.65f,0)))/1.3f);
  const auto base=Offset(Ground(p),0,.035f+.01f*std::sin(c.odometer*8),0);
  const auto on=[&](float x,float y,float z){return Local(p,a,base.y,{x,y+z*pitch-x*roll,z});};
  r.DrawRollingCart(base,a+3.14159265f,pitch,roll,.8f,c.odometer);
  if(!c.Done()) {
    for(int i=0;i<5;++i) {
      const float x=-.42f+.208f*i;
      r.DrawSegment(on(x,.743f,-1.23f),on(x,.743f,.87f),.2f,.2f,i%2?oak:bronze,S::Wood);
    }
    for(float z:{-.72f,.55f})
      r.DrawSegment(on(-.54f,.858f,z),on(.54f,.858f,z),.054f,.056f,iron,S::WornLeather);
    for(int i=0;i<2;++i)if(c.Loaded(i))
      r.DrawAuthoredAsset(A::Crate,on(0,.866f,-.49f+.75f*i),{.64f,.64f,.64f},a,3,pitch,roll);
    if(!c.pulling)Circle(r,p,1.43f,brass,.058f);
  } else if(!issued) {
    for(int i=0;i<2;++i)if(c.Loaded(i))
      r.DrawAuthoredAsset(A::Crate,Ground({3.89f,-16.16f-i*.89f}),{.72f,.72f,.72f},.3f+i);
  }
  const auto hook=on(-.51f,1.74f,-.72f);
  r.DrawSegment(on(-.51f,.52f,-.72f),hook,.044f,.058f,oak,S::Wood);
  r.DrawSegment(hook,on(-.76f,1.74f,-.72f),.041f,.038f,iron,S::ForgedSteel);
  Lantern(r,on(-.75f,1.73f,-.72f),.12f*std::sin(c.odometer*2.7f)+.05f*std::sin(t),t,false);
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,float t) {
  const auto& w=scene.World().watch;
  if(!w.defence.Secured())return;
  const auto& b=w.after;
  const auto hero=scene.Player().position;
  if(b.Paid())Freight(r,b.cargo,t,hero,!w.vigil.Offer());
  if(b.Paid() && std::hypot(hero.x-B::mill.x,hero.z-B::mill.z)<32) {
    const auto post=Ground({27.36f,-27.65f});
    Standard(r,post,t,{.11f,.41f,.36f,1},true);
    Lantern(r,Offset(post,0,2.25f,0),std::sin(t)*.12f,t,false);
    r.DrawAuthoredAsset(A::Crate,Offset(post,-.55f,0,.25f),{.84f,.85f,.85f},.4f);
  }
  if(std::hypot(hero.x,hero.z+23.f)>41)return;
  if(b.wood)Workshop(r,b,t);
  else Signals(r,b,t,w.vigil.InField() || w.vigil.Ready() || w.wagon.Active());
  if(b.Paid()) {
    // The new route has a visible laden timber rack at the village end.
    const V stand=Ground({-3.68f,-17.29f});
    for(int i=0;i<6;++i) {
      const float z=(i%3-1)*.274f,h=.17f+.29f*(i/3);
      r.DrawSegment(Offset(stand,-.89f,h,z),Offset(stand,.91f,h,z),.24f,.253f,oak,S::Wood);
    }
    for(float side:{-1.f,1.f})for(float sign:{-1.f,1.f})
      r.DrawSegment(Offset(stand,sign*.67f,0,side*.46f),Offset(stand,sign*.67f,.83f,side*.46f),.084f,.09f,bronze,S::Metal);
  }
  if(b.pulse>0) {
    const V origin=Offset(Ground(b.splash),0,1.2f,0);
    const float u=1-b.pulse;
    const bool steam=b.wood && !b.braced;
    for(int j=0;j<18;++j) {
      const float a=j*2.39f;
      const auto point=Offset(origin,1.27f*u*std::sin(a),u*(3.74f-4.9f*u),1.34f*u*std::cos(a));
      if(steam && j%4==0 && u>.025f)
        r.DrawEffectSprite(E::Smoke,Offset(point,0,1.37f*u,0),.41f+u,.59f+u,a,{.35f,.48f,.56f,.39f*b.pulse*std::min(1.f,u*5)});
      if(u>.02f)r.DrawEffectStreak(point,Offset(point,.036f,-.21f*b.pulse,.042f),.044f*b.pulse,steam?water:brass);
    }
  }
}
}
