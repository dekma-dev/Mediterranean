#pragma once
#include "game/FeverWardView.h"

namespace quayview {
using namespace northview;
using Q=rpg::DrownedQuay;
using Point=rpg::Vec2;
using A=authored::Asset;
using E=Renderer::EffectArt;
using dawnview::Up;
using convoyview::Shift;
using sealview::tau;
constexpr C tar{.16f,.109f,.082f,1},salt{.64f,.57f,.41f,1},copper{.49f,.278f,.127f,1};
constexpr C cyan{.17f,.85f,.99f,.86f},amber{1,.59f,.094f,.96f},pearl{.73f,.98f,1,.87f};

inline float Sea(const Q& q){return .112f+.51f*q.Flood();}
inline V Surface(const Q& q,Point p,float y) {
  auto v=Ground(p);
  if(Q::InBasin(p))v.y=std::max(v.y,Sea(q));
  v.y+=y;return v;
}
inline void Ring(Renderer& r,const Q& q,Point p,float radius,C color,float width) {
  const int n=radius>3?70:32;
  auto a=Surface(q,{p.x+radius,p.z},.065f);
  for(int i=1;i<=n;++i) {
    const float angle=tau*i/n;
    const auto b=Surface(q,{p.x+radius*std::cos(angle),p.z+radius*std::sin(angle)},.065f);
    r.DrawEffectStreak(a,b,width,color);
    a=b;
  }
}
inline void Rope(Renderer& r,V a,V b,float sag,float size,C tone=salt) {
  V last=a;
  for(int j=1;j<=6;++j) {
    const float u=j/6.f;
    const V p{a.x+(b.x-a.x)*u,a.y+(b.y-a.y)*u-4*sag*u*(1-u),a.z+(b.z-a.z)*u};
    r.DrawSegment(last,p,size,size,tone,S::WornCloth);
    last=p;
  }
}
inline void Wreck(Renderer& r,const Q& q,float t) {
  // Broken ribs, overlapping strakes and a leaning mast, offset to keep
  // the readable marks on the near face of the hull.
  const auto root=Up(Q::wreck,.08f);
  const auto local=[&](float x,float y,float z){return Offset(root,x-.97f,y+.16f*x+.15f*z,z+.78f-.22f*x);};
  const auto rib=[&](int i,int j,float side) {
    const float u=i/5.f;
    return local(2.64f*u,.158f*j+.38f*u*u,(.34f+.109f*j)*(1-.89f*u*u)*side);
  };
  for(float side:{-1.f,1.f}) {
    for(int i=-5;i<5;++i) {
      for(int j=0;j<5;++j) {
        if(i==-2 && j>2 && side>0)continue;
        r.DrawSegment(rib(i,j,side),rib(i+1,j,side),.128f,.17f,j==3?tar:j==4?copper:oak,S::Wood);
      }
      if(i%2==0)r.DrawSegment(rib(i,0,side),rib(i,5,side),.119f,.106f,tar,S::Wood);
    }
  }
  for(int i=0;i<3;++i) {
    auto p=local(.72f+i*.17f,.53f,-.74f);
    r.DrawSegment(p,Offset(p,.081f,.225f,-.067f),.047f,.051f,salt,S::Glow);
  }
  const auto top=local(-.64f,4.08f,0);
  r.DrawSegment(local(-.16f,0,0),top,.193f,.182f,tar,S::Wood);
  r.DrawSegment(local(-1.97f,3.3f,0),local(.97f,3.3f,0),.106f,.125f,oak,S::Wood);
  Rope(r,top,local(2.64f,1.09f,0),.29f,.032f);
  Rope(r,top,local(-2.64f,1.04f,0),.47f,.03f);
  for(int j=0;j<17;++j) {
    const float x=-1.87f+j*.165f;
    const float drop=1.14f+.64f*std::sin(j*.24f)+.35f*std::cos(j*2.6f);
    r.DrawMesh(M::Box,local(x-.07f,3.31f-drop*.5f,.12f+.08f*std::sin(t*1.57f+j*.31f)),
       {.194f,drop,.048f},j==2 || j==14?tar:salt,S::WornCloth,.21f,-.16f,visual::ShadowMode::Cast,-.067f);
  }
  Lantern(r,local(1.76f,1.42f,-.4f),.17f*std::sin(t*1.61f),t,false);
  if(q.stage==Q::Stage::Survey || q.stage==Q::Stage::Chart) {
    Ring(r,q,Q::wreck,2.16f,amber,.09f);
    r.DrawEffectGlow(local(1,.69f,-.86f),.59f,amber);
  }
}
inline void Beacon(Renderer& r,const Q& q,float t) {
  const auto site=Point{Q::tower.x+2.57f,Q::tower.z+1.16f};
  r.DrawAuthoredAsset(A::Tower,Ground(site),{1.53f,1.9f,1.53f},-.38f);
  const auto foot=Up(Q::tower,.015f);
  const auto lamp=Offset(foot,.76f,3.68f,.34f);
  for(float side:{-1.f,1.f}) {
    r.DrawSegment(Offset(foot,side*.42f+.79f,-.3f,.27f),Offset(lamp,side*.23f,0,0),.178f,.19f,tar,S::Wood);
    r.DrawMesh(M::Box,Offset(lamp,0,.37f*side,0),{1.06f,.121f,1.07f},copper,S::WornMetal);
  }
  r.DrawMesh(M::Sphere,lamp,{.65f,.64f,.65f},salt,S::Glow);
  for(float k:{-.32f,.32f})for(float j:{-.32f,.32f})
    r.DrawSegment(Offset(lamp,k,-.36f,j),Offset(lamp,k,.36f,j),.062f,.06f,iron,S::WornMetal);
  r.DrawAuthoredAsset(A::Crate,Up({-11.6f,111.8f},.04f),{.86f,.91f,.83f},-.38f);
  r.DrawAuthoredAsset(A::Barrel,Ground({-11.18f,112.69f}),{.93f,.97f,.93f},.21f);
  if(!q.beacon || q.Report() || q.Paid())return;
  r.DrawEffectGlow(lamp,1.41f,amber);
  if(!q.Crossing())return;
  Ring(r,q,Q::tower,2.17f,q.Aligned()?cyan:amber,.114f);
  const C tint=q.Aligned()?cyan:amber;
  const auto target=Q::stakes[q.links];
  const auto end=Surface(q,Shift(Q::tower,q.Sweep(),0,Q::Distance(Q::tower,target)),1.64f);
  // Keep the projected bearing readable from close orbit as the lantern
  // itself goes above the camera. Project the same ray onto the tidal bed.
  for(int j=1;j<19;++j) {
    const auto a=Surface(q,Shift(Q::tower,q.Sweep(),0,float(j)),.083f);
    const auto b=Surface(q,Shift(Q::tower,q.Sweep(),0,j+.94f),.083f);
    r.DrawEffectStreak(a,b,.092f,{tint.x,tint.y,tint.z,.54f});
  }
  r.DrawEffectStreak(lamp,end,.115f,tint);
  for(int j=0;j<9;++j) {
    const auto arc=[&](int k){return Offset(end,.14f*std::cos(k*tau/9),.72f*std::sin(k*tau/9),.79f*std::cos(k*tau/9));};
    r.DrawEffectRibbon(lamp,arc(j),lamp,arc(j+1),{tint.x,tint.y,tint.z,.066f});
  }
  r.DrawEffectGlow(end,.95f,tint);
  r.AddCombatLight(end,3.71f,{tint.x,tint.y,tint.z},3.56f);
  if(q.pulse>0 && q.links>0)
    r.DrawEffectStreak(lamp,Up(Q::stakes[q.links-1],1.66f),.54f*q.pulse,pearl);
  Lantern(r,Offset(foot,.67f,2,.17f),.13f*std::sin(1.45f*t),t,false);
}
inline void Moorings(Renderer& r,const Q& q,float t) {
  for(unsigned i=0;i<3;++i) {
    const auto p=Q::stakes[i];
    const auto base=Ground(p);
    const bool active=q.Crossing() && i==q.links,done=i<q.links;
    const auto tone=active?amber:done?cyan:C{.58f,.63f,.54f,.67f};
    const auto head=Offset(base,0,1.66f,0);
    r.DrawSegment(Offset(base,0,-.35f,0),Offset(head,0,.24f,0),.24f,.236f,tar,S::Wood);
    for(float y:{.6f,.76f,1.28f,1.92f})
      r.DrawMesh(M::Box,Offset(base,0,y,0),{.31f,.063f,.31f},copper,S::WornMetal);
    r.DrawMesh(M::Box,head,{.14f,.59f,.55f},copper,S::Metal,-.19f);
    r.DrawMesh(M::Box,Offset(head,.055f,0,0),{.093f,.49f,.44f},tone,done || active?S::Glow:S::Metal,-.19f);
    if(!done || q.beacon) {
      const auto bollard=Offset(base,-1.43f,1.02f,.31f);
      r.DrawSegment(Offset(bollard,0,-1.41f,0),bollard,.187f,.191f,oak,S::Wood);
      Rope(r,Offset(base,0,.85f,0),bollard,.25f,.067f,iron);
    }
    if(q.Crossing()) {
      Ring(r,q,p,Q::reach,tone,active?.132f:.052f);
      if(active || done)r.DrawEffectGlow(head,active?.78f+.12f*std::sin(5*t):.42f,tone);
      for(unsigned j=0;j<=i;++j) {
        const auto tick=Offset(head,0,.58f+j*.23f,0);
        r.DrawEffectStreak(tick,Offset(tick,0,.15f,0),.13f,tone);
      }
    }
    if(q.links==i+1 && q.pulse>0) {
      Ring(r,q,p,2.31f-2.2f*q.pulse,{1,.85f,.54f,q.pulse},.17f);
      r.DrawEffectSprite(E::Sparks,head,2,2,t,{1,.77f,.36f,q.pulse});
    }
  }
}
inline void Capstan(Renderer& r,const Q& q,float t) {
  const auto base=Ground(Q::wheel);
  r.DrawMesh(M::Box,Offset(base,0,.29f,0),{.45f,.84f,.46f},tar,S::Wood);
  for(int j=0;j<8;++j) {
    const auto p=[&](int k,float d){return Offset(base,d*std::sin(k*tau/8),.87f+d*std::cos(k*tau/8),-.24f);};
    r.DrawSegment(p(j,0),p(j,.71f),.067f,.066f,copper,S::WornMetal);
    r.DrawSegment(p(j,.51f),p(j+1,.51f),.102f,.103f,oak,S::Wood);
    r.DrawMesh(M::Sphere,p(j,.69f),{.11f,.11f,.11f},bronze,S::Metal);
  }
  if(q.stage==Q::Stage::Ready) {
    Ring(r,q,Q::wheel,2.18f,amber,.118f);
    r.DrawEffectGlow(Offset(base,0,.87f,-.39f),.65f+.18f*std::sin(4*t),amber);
  }
}
inline void Pier(Renderer& r,const Q& q,float t) {
  const bool free=q.Report() || q.Paid();
  const auto at=[](float x,float y,float z){return V{Q::cage.x+x,.24f+y,Q::cage.z+z};};
  for(int j=0;j<14;++j)
    r.DrawMesh(M::Box,at(0,-.08f,-.45f+.286f*j),{3.57f+.09f*std::cos(j*7.3f),.163f,.274f},j%3?oak:tar,S::Wood);
  for(float side:{-1.f,1.f}) {
    for(int j=0;j<3;++j) {
      const auto peg=at(side*1.71f,1.21f,j*1.78f-.41f);
      r.DrawSegment(Offset(peg,0,-1.98f,0),peg,.237f,.224f,tar,S::Wood);
      if(j<2)Rope(r,peg,Offset(peg,0,0,1.78f),.24f,.047f);
      if(j==0)Lantern(r,peg,.13f*std::sin(t*2.1f),t,false);
    }
    for(float y:{.08f,2.11f}) {
      r.DrawSegment(at(side*1.1f,y,0),at(side*1.1f,y,2.2f),.141f,.14f,tar,S::Wood);
      r.DrawSegment(at(-1.1f,y,1.1f+side*1.1f),at(1.1f,y,1.1f+side*1.1f),.141f,.14f,tar,S::Wood);
    }
    for(int j=0;j<=8;++j) {
      const float u=.275f*j;
      r.DrawSegment(at(side*1.1f,0,u),at(side*1.1f,2.16f,u),.055f,.056f,iron,S::WornMetal);
      if(j==0 || j==8 || (free && side<0 && j>1 && j<7))continue;
      r.DrawSegment(at(u-1.1f,0,1.1f+side*1.1f),at(u-1.1f,2.16f,1.1f+side*1.1f),.051f,.054f,iron,S::WornMetal);
    }
  }
  if(!free) {
    r.DrawAuthoredAsset(A::Chest,at(.69f,.04f,1.62f),{.54f,.58f,.56f},-.51f);
    r.DrawMesh(M::Box,at(0,.95f,-.058f),{.27f,.36f,.19f},bronze,S::Metal);
  }
  if(!q.Paid()) {
    CharacterOutfit gear{};gear.weapon=false;
    auto man=PrepareCharacter(0,0,gear,animation::Idle(t,4.f));
    man.showHeldItems=false;
    if(!free)man.pose.upperPitch=.23f+.05f*std::sin(2*t);
    DrawPreparedCharacter(r,{Q::cage.x+(free?-1.31f:0),Q::cage.z+(free?-.21f:.81f)},.24f,
      free?2.37f:3.14f,{.24f,.39f,.53f,1},gear,man,443);
  }
  if(q.stage==Q::Stage::Rescue) {
    Ring(r,q,Q::cage,2.2f,amber,.113f);
    r.DrawEffectGlow(at(0,.95f,-.21f),.68f,amber);
    r.AddCombatLight(at(0,1.86f,-.48f),4.76f,{1,.65f,.27f},2.68f);
  }
}

// A moving front in the same space as the contact test. The lip curls
// back from the leading edge. The opening stays clear even during spray.
inline void Breaker(Renderer& r,const Q& q,float t) {
  Ring(r,q,Q::centre,9.8f,{1,.61f,.23f,.49f},.08f);
  const float z=q.Front();
  const float launch=std::clamp(q.clock/Q::warning,0.f,1.f);
  const float fall=std::clamp((Q::warning+Q::travel-q.clock)*2.2f,0.f,1.f);
  const float rise=(.27f+.73f*launch*launch)*fall;
  if(fall<=0)return;
  const auto bed=[&](float x,float dz,float h){return Surface(q,{x,z+dz},h);};
  for(float side:{-1.f,1.f}) {
    const float x=q.Gap()+side*Q::halfGap;
    const float end=Q::centre.x+side*10;
    for(int j=0;j<20;++j) {
      const float start=106.f+j;
      if(start>z)break;
      const auto a=Surface(q,{x,start},.092f),b=Surface(q,{x,start+.99f},.092f);
      r.DrawEffectStreak(a,b,.11f,cyan);
      r.DrawEffectRibbon(a,Offset(a,-.42f*side,0,0),b,Offset(b,-.42f*side,0,0),{.08f,.61f,.86f,.115f});
    }
    const int n=std::max(8,int(std::abs(end-x)*3));
    const auto point=[&](int k,int j) {
      const float u=float(k)/n,xx=x+(end-x)*u;
      const float wave=.22f*std::sin(xx*2.35f+t*4)+.108f*std::cos(xx*4.31f-t*2);
      const float h=(1.45f+wave)*rise;
      switch(j) {
        case 0:return bed(xx,.06f,.03f);
        case 1:return bed(xx,.36f,h*.68f);
        case 2:return bed(xx,.13f+wave*.29f,h);
        default:return bed(xx,1.72f+wave,.07f);
      }
    };
    for(int j=0;j<n;++j) {
      for(int k=0;k<3;++k) {
        const C tint=k==0?C{.048f,.29f,.53f,.45f*fall}:k==1?C{.36f,.81f,.93f,.48f*fall}:C{.06f,.26f,.36f,.16f*fall};
        r.DrawEffectRibbon(point(j,k),point(j,k+1),point(j+1,k),point(j+1,k+1),tint);
      }
      const auto lip=point(j,2);
      r.DrawEffectStreak(lip,point(j+1,2),(.18f+.116f*std::cos(j*5+t*7))*rise,pearl);
      if(j%2==0) {
        r.DrawEffectSprite(E::Smoke,lip,1.15f*rise,.78f*rise,t+j,{.64f,.95f,1,.47f*fall});
        const float u=std::fmod(.17f*j+1.55f*t,1.f);
        const auto drop=Offset(lip,0,u*(1.41f-1.91f*u)*rise,.48f*u);
        r.DrawEffectStreak(drop,Offset(drop,.042f*side,.145f*(1-2*u),-.058f),.055f,pearl);
      }
    }
    r.DrawEffectGlow(bed(x,.24f,.71f),.82f*rise,cyan);
    r.AddCombatLight(bed(x+side*2,.4f,1.2f),5.18f,{.12f,.68f,1},3.54f*rise);
  }
}

inline void Breakwater(Renderer& r,float t) {
  // Keep tall silhouettes beyond the island's navigable edge. Two
  // staggered reefs frame a channel opposite the captive's landing.
  for(float s:{-1.f,1.f})for(int j=0;j<13;++j) {
    const float h=2.2f+.98f*std::sin(2.35f*j+s)+.36f*j;
    const float x=Q::centre.x+s*(6.8f+j*2.49f);
    const float z=134.5f+3.14f*std::cos(j*1.51f);
    r.DrawMesh(M::Rock,{x,-.52f,z},{5.43f,h*1.68f,4.92f},{.34f,.337f,.31f,1},S::Stone,j*.9f,.23f);
    r.DrawMesh(M::Rock,{x+1.9f,-.24f,z-1.82f},{3.6f,h*.84f,2.78f},{.47f,.44f,.392f,1},S::Stone,j*.51f,.12f);
    if(j>1 && j%2)r.DrawAuthoredAsset(A::Pine,{x,.37f*h,z},{1.05f,1.14f,1.05f},j*.78f);
    if(j%3==1)r.DrawEffectSprite(E::Smoke,{x,.41f,z-2.2f},3.74f,1.13f,.24f*std::cos(t),
      {.73f,.86f,.89f,.26f+.111f*std::sin(t*1.4f+j)});
  }
  // Tide pools, beach grass and thin driftwood follow the wet perimeter.
  // These low pieces deliberately leave the whole approach walkable.
  for(int i=0;i<87;++i) {
    const float a=-1.91f+i*.045f;
    const float u=.51f+.48f*std::sin(i*8.18f),v=.5f+.5f*std::cos(i*2.61f);
    const auto shore=[&](float radius) {
      return Point{Q::basin.x+Q::radii.x*radius*std::sin(a),Q::basin.z-Q::radii.z*radius*std::cos(a)};
    };
    const Point p=shore(.978f+.071f*u);
    const C tint{.289f+.153f*v,.28f+.167f*v,.235f+.158f*v,1};
    r.DrawMesh(M::Rock,Up(p,.024f),{.68f+.72f*v,.18f+.32f*u,.52f+.43f*u},tint,S::Stone,-a+.43f*v,.17f);
    const Point b=shore(1.084f+.19f*v);
    if(i%3==0)r.DrawMesh(M::Rock,Ground(b),{.67f+.81f*u,.34f+.32f*v,.68f},tint,S::Stone,-a,.14f);
    if(i%5==2) {
      const auto k=Shift(b,-a+.39f,1.2f+v,0);
      r.DrawSegment(Up(b,.11f),Up(k,.14f),.152f,.161f,salt,S::Wood);
    }
    if(u<.23f)continue;
    for(int j=0;j<3;++j) {
      const auto grass=Shift(b,-a,.43f*j-.39f,.42f*std::cos(i*2.f+j));
      r.DrawMesh(M::Grass,Ground(grass),{1.49f,.65f+.89f*v,1.36f},
        {.45f,.39f+.086f*u,.227f,1},S::Leaves,2.12f*j+a,0,visual::ShadowMode::None);
    }
  }
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,float t) {
  const auto& q=scene.World().watch.quay;
  if(q.Offer())return;
  const auto hero=scene.Player().position;
  if(q.Report() && Q::Distance(hero,rpg::FeverWard::cot)<27)
    Ring(r,q,rpg::FeverWard::cot,2.16f,amber,.094f);
  if(Q::Distance(hero,Q::centre)>43)return;
  r.DrawTidalBasin({Q::basin.x,Sea(q),Q::basin.z},Q::radii.x,Q::radii.z);
  Breakwater(r,t);
  Wreck(r,q,t);Beacon(r,q,t);Moorings(r,q,t);Capstan(r,q,t);Pier(r,q,t);
  r.DrawAuthoredAsset(A::DeadTree,Ground({-32,104}),{1.15f,1.28f,1.15f},-.6f);
  r.DrawAuthoredAsset(A::Barrel,Ground({-24.84f,103.2f}),{.73f,.76f,.74f},.41f);
  r.DrawAuthoredAsset(A::Crate,Ground({-25.62f,104.11f}),{1.02f,.96f,.84f},-.39f);
  for(float side:{-1.f,1.f})for(int j=0;j<8;++j) {
    const Point p{Q::centre.x+side*(11.23f+.34f*std::sin(6.7f*j)),108+2.57f*j};
    const auto peg=Up(p,1.34f+.58f*std::cos(j*9.2f));
    r.DrawSegment(Up(p,-.31f),peg,.31f,.32f,tar,S::Wood);
    r.DrawMesh(M::Box,Offset(peg,0,-.17f,0),{.341f,.17f,.35f},copper,S::WornMetal);
    if(j%3==1)Lantern(r,peg,.19f*std::cos(t+j),t,false);
    if(j>0 && j!=2 && j!=5) {
      const Point prev{Q::centre.x+side*(11.23f+.34f*std::sin(6.7f*(j-1))),108+2.57f*(j-1)};
      Rope(r,Offset(peg,0,-.24f,0),Up(prev,1.10f+.58f*std::cos((j-1)*9.2f)),.26f,.061f);
    }
  }
  if(q.Fighting())Breaker(r,q,t);
  if(q.submerged && q.Crossing() && q.Flood()>.28f) {
    const float u=std::fmod(t*1.24f,1.f);
    Ring(r,q,hero,.27f+.68f*u,{.69f,.89f,1,(1-u)*.6f},.062f);
  }
  if(q.hitFlash>0) {
    const auto p=Up(hero,1.05f);
    r.DrawEffectSprite(E::Smoke,p,2.93f,2.37f,t,{.49f,.79f,1,.48f*q.hitFlash});
    r.DrawEffectSprite(E::Sparks,p,2.88f,2.65f,-t,{.71f,.9f,1,.71f*q.hitFlash});
  }
}
}
