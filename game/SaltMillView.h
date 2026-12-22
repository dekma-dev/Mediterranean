#pragma once
#include "game/DrownedQuayView.h"

namespace millview {
using namespace northview;
using Mill=rpg::SaltMill;
using Step=Mill::Stage;
using Point=rpg::Vec2;
using A=authored::Asset;
using E=Renderer::EffectArt;
using dawnview::Up;
using sealview::tau;
using sealview::Circle;
using quayview::Rope;
constexpr C pitch{.128f,.085f,.058f,1},brine{.177f,.346f,.347f,1},stone{.357f,.354f,.337f,1};
constexpr C gold{1,.62f,.121f,.97f},ice{.245f,.91f,1,.93f},ember{1,.153f,.036f,.93f};

// The mill race is beyond the walkable north bank. The two rims, paddles,
// braces and pins rotate around the same axle as the falling sheet of water.
inline void Race(Renderer& r,const Mill& m,float t) {
  const auto root=Ground({22,127.4f});
  const auto at=[&](float x,float y,float z){return Offset(root,x,y,z);};
  const bool wet=m.stage>=Step::Battle;
  const float open=wet?1-m.opening:0;
  const float angle=wet?t*.45f:0;
  for(float side:{-1.f,1.f}) {
    const float x=side*7.64f;
    for(int i=0;i<9;++i) {
      const float y=.92f*i-.36f;
      for(int j=-2;j<=2;++j) {
        const auto p=at(x+1.56f*j+.18f*(i%2),y,4.f);
        const float c=.86f+.17f*std::cos(i*2.61f+j*3.31f);
        r.DrawMesh(M::Box,p,{1.54f,.905f,5.21f},{stone.x*c,stone.y*c,stone.z*c,1},S::Stone);
      }
    }
    for(int j=-1;j<=1;++j) {
      auto p=at(x+j*2.19f,4.53f,1.18f);
      r.DrawMesh(M::Box,p,{.34f,10.36f,.43f},pitch,S::Wood);
      if(j==0)continue;
      r.DrawMesh(M::Box,Offset(p,j*.82f,1.48f,0),{1.18f,1.95f,.28f},bronze,S::WornMetal);
      for(int n=-2;n<=2;n++)r.DrawMesh(M::Box,Offset(p,j*.82f+n*.19f,1.48f,-.16f),
         {.093f,1.68f,.06f},{.88f,.367f,.094f,1},S::Glow);
      Lantern(r,Offset(p,0,-.48f,-.51f),.08f*std::sin(t*1.6f),t,false);
    }
    for(float y:{1.19f,4.53f,7.81f})r.DrawMesh(M::Box,at(x,y,1.04f),{8.54f,.4f,.5f},oak,S::Wood);
    for(float flank:{-1.f,1.f}) {
      r.DrawSegment(at(x,10.62f,.87f),at(x+4.47f*flank,7.62f,.87f),.35f,.32f,pitch,S::Wood);
      for(int row=0;row<6;++row)
        r.DrawMesh(M::Box,at(x+flank*(.4f+row*.74f),10.54f-.49f*row,3.97f),
          {1.09f,.18f,7.26f},row%2?iron:brine,S::WornMetal,0,0,visual::ShadowMode::Cast,-flank*.574f);
    }
    const auto anchor=at(x*1.94f,4.83f,-6.2f);
    r.DrawSegment(Offset(anchor,0,-6,0),Offset(anchor,0,.4f,0),.41f,.42f,oak,S::Wood);
    Rope(r,at(x,8,1),anchor,1.51f,.066f);
    r.DrawMesh(M::Box,at(x,8.67f,2),{5.24f,1.77f,1.44f},pitch,S::Wood);
    for(int k=0;k<8;++k) {
      auto foot=Ground({22+side*(14.7f+1.6f*std::sin(k*5.7f)),99+3.89f*k});
      r.DrawMesh(M::Rock,Offset(foot,0,-.8f,0),{4.51f,3.8f+1.6f*std::cos(k*3.1f),4.75f},stone,S::Stone,k*.321f,.218f);
      if(k%2==1)r.DrawAuthoredAsset(A::Pine,Offset(foot,side*1.17f,1.11f,0),{1.66f,1.91f,1.6f},.84f*k);
    }
  }
  r.DrawMesh(M::Box,at(0,4.4f,4.46f),{8.1f,10.6f,.73f},pitch,S::Wood);
  r.DrawMesh(M::Box,at(0,8.48f,2.4f),{9.71f,.51f,3.84f},oak,S::Wood);
  for(int j=-7;j<=7;++j)
    r.DrawMesh(M::Box,at(.48f*j,2.15f+4*open,3.54f),{.46f,5.14f,.38f},oak,S::Wood);
  for(int j=0;j<24;++j) {
    const auto hub=[&](int i,float radius,float z) {
      float a=tau*i/24+angle;
      return at(std::sin(a)*radius,4.18f+std::cos(a)*radius,z);
    };
    for(float depth:{.37f,2.08f}) {
      r.DrawSegment(hub(j,3.83f,depth),hub(j+1,3.83f,depth),.29f,.29f,pitch,S::Wood);
      r.DrawSegment(hub(j,3.42f,depth),hub(j+1,3.42f,depth),.19f,.215f,bronze,S::WornMetal);
      if(j%3==0)r.DrawSegment(hub(j,0,depth),hub(j,3.81f,depth),.245f,.246f,oak,S::Wood);
    }
    r.DrawSegment(hub(j,3.67f,.26f),hub(j,3.67f,2.21f),.61f,.152f,oak,S::Wood);
    r.DrawMesh(M::Sphere,hub(j,3.81f,.205f),{.135f,.135f,.16f},bronze,S::Metal);
  }
  r.DrawSegment(at(0,4.18f,-.14f),at(0,4.18f,3.9f),.83f,.83f,iron,S::ForgedSteel);
  r.DrawMesh(M::Sphere,at(0,4.18f,-.22f),{.57f,.57f,.27f},bronze,S::Metal);
  if(!wet)return;
  for(int j=0;j<17;++j) {
    const float u=std::fmod(t*1.58f+j*.397f,1.f),x=-3.58f+.148f*j;
    const auto p=[&](float f){return at(x-1.53f*f,8.36f-8.65f*f*f,1.25f+.18f*std::sin(8*f+t*2+j));};
    r.DrawEffectStreak(p(0),p(.98f),.24f,{.38f,.67f,.73f,.15f*open});
    r.DrawEffectStreak(p(.89f*u),p(.89f*u+.106f),.123f,{.6f,.89f,.93f,.67f*open});
    if(j%2==0)r.DrawEffectSprite(E::Smoke,p(.954f),2.4f,1.72f,t*.42f+j,{.56f,.82f,.91f,.45f*open});
  }
}
inline void Bays(Renderer& r,const Mill& m,float t) {
  for(int i=0;i<3;++i) {
    const auto p=Mill::bays[i];
    const auto base=Ground(p);
    const auto at=[&](float x,float y,float z){return Offset(base,x,y,z);};
    const auto& hit=m.strikes[i];
    const float energy=hit.remaining/1.65f,age=1.65f-hit.remaining;
    if(m.signals) {
      for(float s:{-1.f,1.f}) {
        r.DrawSegment(at(s*.81f,-.16f,.45f),at(s*.81f,2.74f,.45f),.193f,.196f,pitch,S::Wood);
        r.DrawSegment(at(s*.81f,2,.45f),at(s*.3f,2.58f,.45f),.135f,.123f,oak,S::Wood);
      }
      r.DrawSegment(at(-1,2.57f,.45f),at(1,2.57f,.45f),.21f,.21f,oak,S::Wood);
      r.DrawSegment(at(0,2.57f,.45f),at(0,2,.45f),.072f,.074f,iron,S::Metal);
      const float sway=.33f*energy*energy*std::sin((10.4f-i*1.6f)*age)+.019f*std::sin(2*t+i);
      const float size=.79f+i*.15f;
      r.DrawMesh(M::WatchBell,at(-.5f*sway,1.91f-.42f*size,.45f),{size,size,size},
        bronze,S::WornMetal,0,0,visual::ShadowMode::Cast,sway);
      r.DrawMesh(M::Sphere,at(-sway*.93f,1.9f-size,.45f),{.19f,.22f,.19f},iron,S::Metal);
    } else {
      r.DrawAuthoredAsset(A::Crate,base,{1.19f,1.13f,1.11f},.04f);
      r.DrawAuthoredAsset(A::Barrel,at(.94f,0,.54f),{.85f,.91f,.85f},-.49f);
      r.DrawSegment(at(-.86f,0,.67f),at(-.86f,2.39f,.67f),.15f,.17f,pitch,S::Wood);
      r.DrawSegment(at(-.94f,2.32f,.67f),at(.26f,2.32f,.67f),.13f,.17f,oak,S::Wood);
      Rope(r,at(0,2.32f,.67f),at(0,1.88f,-.25f),.077f,.035f);
    }
    const float y=m.signals?2.58f:1.73f,z=m.signals?.31f:-.31f;
    r.DrawMesh(M::Box,at(0,y,z),{1.05f,.57f,.093f},iron,S::WornMetal);
    for(float side:{-1.f,1.f})r.DrawMesh(M::Box,at(0,y+.274f*side,z-.053f),{1.07f,.047f,.093f},bronze,S::Metal);
    const auto light=energy>0?(hit.accepted?ice:ember):gold;
    for(int n=0;n<=i;++n) {
      const float x=.23f*(n-i*.5f);
      r.DrawSegment(at(x,y-.179f,z-.07f),at(x,y+.179f,z-.07f),.086f,.068f,light,S::Glow);
    }
    if(m.Search()) {
      Circle(r,p,2.15f,light,i==m.bay?.084f:.041f);
    }
    if(energy>0) {
      C flash=light;flash.w*=energy*energy;
      const auto centre=at(0,m.signals?1.42f:1.04f,0);
      r.DrawEffectGlow(centre,1.32f,flash);
      r.AddCombatLight(centre,2.4f,{flash.x,flash.y,flash.z},1.95f*flash.w);
    }
  }
}

// A strip follows the same terrain and analytic half-width used for damage.
// After discharge its foam remains visible as the next floor line arms.
inline void Jet(Renderer& r,unsigned pad,bool transverse,float power,bool spray,bool reversed,float t) {
  const auto axis=Mill::Axis(pad);
  const Point d=transverse?Point{axis.z,-axis.x}:axis;
  const auto at=[&](float u,float side,float y) {
    return Up({Mill::centre.x+u*d.x+side*d.z,Mill::centre.z+u*d.z-side*d.x},y);
  };
  const C col=reversed?ice:ember;
  constexpr float width=Mill::halfWidth;
  for(int i=0;i<20;++i) {
    const float a=i-10.f,b=a+1;
    if(!spray) {
      r.DrawEffectRibbon(at(a,-width,.065f),at(a,width,.065f),at(b,-width,.065f),at(b,width,.065f),
          {col.x,col.y,col.z,.058f+.133f*power});
      for(float side:{-width,width})r.DrawEffectStreak(at(a,side,.104f),at(b,side,.104f),.052f+.068f*power,col);
      const float mark=std::fmod(t*2.41f,1.f);
      const float k=(a<0?b-mark:a+mark);
      for(float s:{-1.f,1.f})r.DrawEffectStreak(at(k,s*.5f,.089f),at(k+(k>0?-.24f:.24f),0,.089f),.057f,col);
    } else {
      const float h=power*(.91f+.38f*std::cos(t*9+i*4));
      r.DrawEffectSprite(E::Smoke,at(a,0,h),2.35f,h+1.2f,.32f*i+t,{.54f,.79f,.93f,.46f*power});
      for(int n=0;n<5;++n) {
        const float s=std::sin(n*4.7f+i*6.8f);
        r.DrawEffectStreak(at(a,s,.08f),at(a+.5f,s*.7f,h*(1.3f+.56f*s)),.095f*power,{.46f,.96f,1,.81f*power});
      }
    }
  }
}
inline void Floor(Renderer& r,const Mill& m,float t) {
  const float progress=m.clock/m.Period();
  if(m.Fighting())Circle(r,Mill::centre,Mill::court,{.97f,.48f,.19f,.69f},.069f);
  // Flush bronze channels let the player trace each valve to the hub.
  const auto hub=[&](float a,float radius,float y) {
    return Up({Mill::centre.x+radius*std::sin(a),Mill::centre.z+radius*std::cos(a)},y);
  };
  for(int j=0;j<64;++j) {
    const float a=j*tau/64,b=(j+1)*tau/64;
    for(float radius:{1.86f,7.53f,9.78f}) {
      r.DrawSegment(hub(a,radius,.021f),hub(b,radius,.021f),.075f,.098f,j%8?iron:bronze,S::WornMetal);
    }
    if(j%2==0)r.DrawSegment(hub(a,7.58f,.028f),hub(a,j%8==0?8.23f:7.91f,.028f),.093f,.088f,bronze,S::ForgedSteel);
  }
  for(unsigned j=0;j<3;++j) {
    const auto d=Mill::Axis(j);
    for(float side:{-.146f,.146f}) {
      const auto rail=[&](float f){return Up({22+d.x*f+side*d.z,114+d.z*f-side*d.x},.029f);};
      for(int k=-10;k<10;++k)if(k<3 || k>6)
        r.DrawSegment(rail(float(k)),rail(float(k+1)),.085f,.081f,brine,S::ForgedSteel);
    }
  }
  for(int j=0;j<3;++j) {
    const Point pad=Mill::valves[j];
    const auto base=Ground(pad);
    for(int i=0;i<16;++i) {
      const auto rim=[&](int n){return Up({pad.x+1.42f*std::sin(tau*n/16),pad.z+1.42f*std::cos(tau*n/16)},.079f);};
      r.DrawSegment(rim(i),rim(i+1),.133f,.12f,i%2?bronze:iron,S::ForgedSteel);
      if(!(i%4))r.DrawSegment(rim(i),Offset(base,0,.055f,0),.079f,.09f,brine,S::WornMetal);
    }
    r.DrawMesh(M::Sphere,Offset(base,0,.04f,0),{.65f,.114f,.65f},bronze,S::WornMetal);
  }
  if(!m.Fighting())return;
  Jet(r,m.Pad(),false,progress,false,m.Latched(),t);
  if(!m.Shield())Jet(r,m.Pad(),true,progress,false,m.Latched(),t);
  const Point pad=Mill::valves[m.Pad()];
  const auto left=m.Latched()?ice:gold;
  Circle(r,pad,Mill::radius,left,.16f);
  Circle(r,pad,Mill::radius+.15f,left,.061f);
  if(m.hold>0)Circle(r,pad,1.16f,ice,.2f,m.hold/Mill::holdTime);
  r.AddCombatLight(Up(pad,.8f),4.15f,{left.x,left.y,left.z},2.4f);
  for(int n=0;n<12;++n) {
    float u=std::fmod(t*.75f+n*.281f,1.f);
    float a=tau*n/12+.14f*t;
    auto p=Offset(Up(pad,.15f),std::sin(a)*1.45f,u*1.31f,std::cos(a)*1.45f);
    r.DrawEffectStreak(p,Offset(p,0,.195f,0),.068f,{left.x,left.y,left.z,1-u});
  }
  if(m.spray>0) {
    Jet(r,m.outlet,false,m.spray,true,m.reversed,t);
    if(m.crossed)Jet(r,m.outlet,true,m.spray,true,m.reversed,t);
  }
}
inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,float t) {
  const auto& m=scene.World().watch.mill;
  if(m.Offer() && Mill::Distance(scene.Player().position,Mill::centre)>44)return;
  const auto hero=scene.Player().position;
  if(m.Report() && Mill::Distance(hero,rpg::FeverWard::cot)<25.f)
    Circle(r,rpg::FeverWard::cot,2.2f,gold,.083f);
  if(Mill::Distance(hero,Mill::centre)>44)return;
  Race(r,m,t);
  if(!m.Offer())Bays(r,m,t);
  Floor(r,m,t);
  // Pier timbers, feed pipes, brine barrels and a chest of seized orders.
  for(float side:{-1.f,1.f}) {
    const float x=22+side*11;
    for(int j=0;j<=6;++j) {
      const Point p{x,101.5f+3.75f*j};
      auto top=Up(p,2.31f);
      r.DrawSegment(Up(p,-.25f),top,.291f,.293f,pitch,S::Wood);
      r.DrawMesh(M::Box,Offset(top,0,-.12f,0),{.358f,.184f,.346f},bronze,S::WornMetal);
      if(j%2==0)Lantern(r,Offset(top,-side*.29f,0,0),.095f*std::sin(j+t),t,false);
      if(j) {
        const auto prev=Up({p.x,p.z-3.75f},2.31f);
        Rope(r,top,prev,.47f,.055f);
        r.DrawSegment(Offset(top,0,-1.84f,0),Offset(prev,0,-1.84f,0),.42f,.43f,brine,S::WornMetal);
      }
      if(j%3==1) {
        r.DrawAuthoredAsset(A::Barrel,Ground({x+side*.87f,p.z}),{1.02f,1.17f,1.02f},.29f);
        r.DrawAuthoredAsset(A::Crate,Ground({x+side*1.25f,p.z+1.11f}),{1.14f,.93f,.97f},-.22f);
      }
    }
    r.DrawAuthoredAsset(A::Pine,Ground({x+side*4,115}),{1.19f,1.46f,1.21f},.32f);
    r.DrawAuthoredAsset(A::DeadTree,Ground({x+side*2.5f,104}),{1.24f,1.42f,1.06f},.81f);
  }
  auto wheel=Up(Mill::capstan,.92f);
  // The winch is only raised for a delivery.
  if(!m.Offer() && m.stage<Step::Battle) {
    r.DrawSegment(Offset(wheel,0,-1.2f,0),wheel,.37f,.37f,pitch,S::Wood);
    for(int j=0;j<12;++j) {
      const auto rim=[&](int n,float a){return Offset(wheel,a*std::cos(tau*n/12),a*std::sin(tau*n/12),-.26f);};
      if(!(j%2))r.DrawSegment(rim(j,0),rim(j,.77f),.066f,.073f,bronze,S::Metal);
      r.DrawSegment(rim(j,.59f),rim(j+1,.59f),.122f,.114f,oak,S::Wood);
    }
    if(m.stage==Step::Primed) {
      Circle(r,Mill::capstan,2.15f,gold,.105f);
      r.DrawEffectGlow(wheel,1.12f,gold);
    }
  }
  r.DrawAuthoredAsset(A::Chest,Ground(Mill::desk),{1.04f,1.07f,1.08f},0);
  if(m.stage==Step::Vault || m.stage==Step::Choice) {
    Circle(r,Mill::desk,2.15f,gold,.107f);
    const auto doc=Up(Mill::desk,1.19f+.067f*std::sin(2.47f*t));
    r.DrawMesh(M::Box,doc,{.55f,.37f,.033f},{.89f,.74f,.45f,1},S::WornCloth,.11f,.56f);
    r.DrawMesh(M::Sphere,Offset(doc,0,-.063f,-.089f),{.116f,.11f,.053f},{.62f,.032f,.017f,1},S::Metal);
    r.DrawEffectGlow(doc,.85f,gold);
  }
}
}
