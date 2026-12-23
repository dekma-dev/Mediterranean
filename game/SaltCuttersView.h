#pragma once
#include "game/LighthouseView.h"

namespace reefview {
using namespace lightview;
using R=rpg::SaltCutters;
using Phase=R::Stage;
constexpr C jade{.22f,1,.62f,.92f},red{.44f,.071f,.049f,1};

// The mast is the hit reference. Bow, stern and wake reverse around it
// as the pilot drives successive boats across the two batteries.
inline void Cutter(Renderer& r,Q p,float dir,float time,float fall,bool towing,bool civilian=false,bool flagship=false,float foreFall=0) {
  const float length=flagship?1.48f:1.f;
  const float heel=.10f*std::sin(time*1.52f+p.x);
  auto at=[&](float x,float y,float z) {
    return V{p.x+x*dir*length,1.04f+y+heel*(1+z),p.z+z};
  };
  const C paint=civilian?blue:red;
  for(int i=-9;i<=9;++i) {
    float x=i*.37f,u=x/3.4f,w=1.07f-.84f*u*u,h=.83f+.47f*u*u;
    for(int j=0;j<4;++j) {
      const float a=(j+1)*.25f;
      r.DrawMesh(M::Box,at(x,a*(h+.27f)-.26f,0),{.39f*length,.32f+.12f*u*u,w*(1.18f+.64f*a)},
        j==3?paint:j==2?pine:tar,S::Wood);
    }
    r.DrawMesh(M::Box,at(x,h+.15f,0),{.39f*length,.094f,w*1.94f},trim,S::WornMetal);
    // Long clinker strakes follow both the keel and the rising gunwale.
    // Overlap adjacent ends even on the longer two-masted hull.
    if(i<9)for(float side:{-1.f,1.f}) {
      auto strake=[&](float t,float f) {
        const float dx=t/3.4f;
        return at(t,f*(.98f+.47f*dx*dx),side*(1.07f-.84f*dx*dx)*(.73f+.27f*f));
      };
      for(int k=0;k<6;++k) {
        const float f=.06f+.18f*k;
        const auto color=k==5?trim:k==4?paint:k%2?pine:tar;
        r.DrawMeshBetween(M::Box,strake(x-.017f,f),strake(x+.387f,f),k==5?.107f:.211f+.09f*u*u,
          .117f,color,k==5?S::WornMetal:S::Wood);
      }
    }
    if(i%4==0)r.DrawSegment(at(x,h+.15f,-w),at(x,h+.15f,w),.14f,.12f,oak,S::Wood);
    if(i%3==0)r.DrawSegment(at(x,.22f,-w*.76f),at(x,h+.34f,-w),.1f,.08f,tar,S::Wood);
  }
  for(int i=-2;i<=2;i+=2)
    r.DrawMesh(M::Box,at(i*.91f,1.3f,0),{.86f,.58f,1.24f},pine,S::Wood);
  r.DrawSegment(at(2.7f,1.18f,0),at(4.47f,1.87f,0),.18f,.09f,oak,S::Wood);
  const auto rig=[&](float origin,float lowered,float size) {
    const auto foot=at(origin,.97f,0);
    const float tilt=lowered*1.32f;
    auto mast=[&](float x,float y,float z) {
      return at(origin+x*size,.97f+(y*std::cos(tilt)+z*std::sin(tilt))*(flagship?.89f:1.f),z*std::cos(tilt)-y*std::sin(tilt));
    };
    r.DrawSegment(foot,mast(0,5.83f,0),.19f,.1f,pine,S::Wood);
    Rope(r,at(4.47f,1.87f,0),mast(0,5.31f,0),.13f,.032f);
    Rope(r,at(-3.2f,1.6f,-.32f),mast(0,5.4f,0),.12f,.038f);
    // A reefed lateen sail folds down the spar as the chain takes the mast.
    const float full=1-.92f*lowered;
    const auto clothPoint=[&](int i,int j) {
      float u=i/18.f,v=j/18.f,w=1-u-v;
      const float x=-2.9f+5.45f*u,h=5.03f-4.2f*u-full*4.2f*v;
      const float swell=full*(12*u*v*w+.055f*v*std::sin(i*.55f+time*3.2f));
      return mast(x,h,-swell);
    };
    for(int i=0;i<18;++i)for(int j=0;j<18-i;++j) {
      const auto a=clothPoint(i,j),b=clothPoint(i+1,j),c=clothPoint(i,j+1);
      const C cloth=i==0 || i+j>=17 || i==5?trim:civilian?chalk:i%5==0?tollview::wine:red;
      SailFacet(r,a,b,c,cloth);
      if(i+j<17)SailFacet(r,b,clothPoint(i+1,j+1),c,cloth);
      else r.DrawSegment(b,c,.058f,.058f,trim,S::WornCloth);
      if(i%5==0)r.DrawSegment(a,c,.029f,.029f,tar,S::WornCloth);
    }
    r.DrawSegment(clothPoint(0,0),clothPoint(18,0),.121f,.093f,oak,S::Wood);
    for(int i=0;i<10;++i) {
      float x=i*.164f;
      r.DrawMesh(M::Box,mast(-x,5.58f+.05f*std::sin(4*x+time*5),.087f*std::sin(time*5+x*3)),
        {.19f,.51f-.024f*i,.055f},i==4?golden:paint,S::WornCloth);
    }
  };
  if(flagship) {
    rig(-R::spacing/length,fall,.50f);
    rig(R::spacing/length,foreFall,.47f);
  } else rig(0,fall,1.f);
  Lantern(r,at(-2.74f,1.94f,-.32f),heel,time,false);
  if(towing)return;
  for(float side:{1.f,-1.f})for(int i=0;i<22;++i) {
    const float u=std::fmod(i/22.f+time*.37f,1.f);
    const float w=side*(.51f+2.82f*u+.13f*std::cos(i*7.53f));
    auto q=at(3-10*u,.04f,w);q.y=1.01f+.046f*std::sin(i+time*5);
    r.DrawEffectStreak(q,Offset(q,-dir*.81f,.04f,.21f*side),.17f,{foam.x,foam.y,foam.z,.77f*(1-u)});
  }
}

inline void Battery(Renderer& r,const R& a,unsigned i,float time) {
  const bool hot=a.Running() && i==a.Side();
  const auto station=R::guns[i];
  const auto root=Up({station.x,173.36f},.87f);
  const float side=i?1.f:-1.f;
  const float age=hot && a.ball>0?R::flight-a.ball:1.f;
  const float kick=.32f*std::max(0.f,1-age*2);
  auto at=[&](float x,float y,float z){return Offset(root,x,y,z-kick);};
  for(float k:{1.f,-1.f}) {
    r.DrawMesh(M::Box,at(k*.4f,-.31f,0),{.23f,.54f,1.91f},pine,S::Wood);
    for(float z:{-.64f,.61f}) {
      r.DrawSegment(at(.44f*k,-.54f,z),at(.67f*k,-.54f,z),.69f,.69f,tar,S::Wood);
      r.DrawSegment(at(.67f*k,-.54f,z),at(.72f*k,-.54f,z),.47f,.47f,trim,S::Metal);
    }
  }
  auto mouth=at(0,.38f,1.92f);
  r.DrawSegment(at(0,-.1f,-.86f),mouth,.71f,.47f,iron,S::ForgedSteel);
  for(float z:{-.81f,-.51f,.68f,1.69f,1.85f})
    r.DrawSegment(at(0,.046f+z*.172f,z),at(0,.063f+z*.172f,z+.094f),.73f-.068f*z,.73f-.068f*z,trim,S::WornMetal);
  r.DrawMesh(M::Sphere,at(0,-.1f,-.86f),{.72f,.72f,.72f},iron,S::ForgedSteel);
  tollview::Attendant(r,{station.x+side*1.48f,172.81f},-.92f*side,time,536+i,true,false);
  const bool mark=hot || (a.stage==Phase::Rig && !(a.rig&(1u<<i)));
  const C lamp=hot && a.Aligned() && a.CanFire()?jade:mark?golden:surf;
  auto hook=Offset(root,side*1.97f,1.48f,0);
  r.DrawSegment(Offset(hook,0,-2.2f,0),hook,.16f,.13f,oak,S::Wood);
  r.DrawMesh(M::Sphere,hook,{.24f,.36f,.24f},lamp,S::Glow);
  r.DrawEffectGlow(hook,mark?1.14f:.69f,lamp);
  if(mark)Rim(r,station,R::reach,.08f,.115f,lamp);
  if(!hot || a.Snare())return;
  if(age<1) {
    // A linked pair of iron balls follows the actual ballistic countdown.
    const float t=age/R::flight;
    auto trace=[&](float f,float k) {
      return V{mouth.x+k*.53f*std::cos(15*f),mouth.y+.19f*f+3.92f*f*(1-f)+k*.53f*std::sin(15*f),
        mouth.z+f*(R::impactZ-mouth.z)};
    };
    r.DrawSegment(trace(t,-1),trace(t,1),.067f,.067f,tar,S::ForgedSteel);
    for(float k:{-1.f,1.f}) {
      r.DrawMesh(M::Sphere,trace(t,k),{.28f,.28f,.28f},iron,S::ForgedSteel);
      for(int j=0;j<5;++j)
        r.DrawEffectStreak(trace(std::max(0.f,t-j*.04f),k),trace(std::max(0.f,t-(j+1)*.04f),k),.088f,golden);
    }
    r.DrawEffectGlow(mouth,2.91f*std::max(.01f,1-age*4.5f),golden);
    for(int j=-1;j<2;++j)
      r.DrawEffectSprite(E::Smoke,Offset(mouth,j*age,age*1.64f,age*3.2f),1.52f+age*2,1.48f+age,time+j,
        {.78f,.74f,.69f,.58f*(1-t)});
  }
  const float spray=a.settle?1-a.settle/R::recoil:a.cooldown? (R::reload-R::flight-a.cooldown)*1.6f:1;
  if(spray<1 && !a.ball) {
    for(int j=0;j<26;++j) {
      float s=std::sin(j*5.14f),d=std::cos(j*5.14f),h=6+3*std::cos(j*3.3f);
      const auto sprayAt=[&](float u){return V{root.x+3*s*u,1.18f+(h-7*u)*u,R::impactZ+2*d*u};};
      r.DrawEffectStreak(sprayAt(std::max(0.f,spray-.135f)),sprayAt(spray),.18f*(1-spray),a.settle && j%2?golden:foam);
    }
  }
}

inline void Sweep(Renderer& r,const R& a,float time) {
  const bool resolved=a.crossing!=R::Crossing::Waiting;
  const auto tint=resolved?surf:a.JumpNow()?jade:ember;
  Rim(r,L::centre,L::radius,.07f,.13f,{.86f,.47f,.16f,.83f});
  const float z=a.Line();
  const auto link=[&](float x,float y){return V{x,base+R::clearance+y,z};};
  r.DrawSegment(link(37,0),link(65,0),.092f,.092f,iron,S::ForgedSteel);
  r.DrawEffectStreak(link(37,-.34f),link(65,-.34f),.41f,tint);
  r.DrawEffectStreak(link(37,0),link(65,0),.138f,tint);
  for(int i=0;i<70;++i) {
    float x=37.18f+i*.4f;
    r.DrawMesh(M::Sphere,link(x,0),{.41f,i%2?.104f:.205f,i%2?.205f:.1f},trim,S::WornMetal);
    if(a.clock<a.Rest() || i%3)continue;
    const float len=.8f+.69f*std::sin(x*2+time*11);
    r.DrawEffectStreak(link(x,0),Offset(link(x,0),.03f,.08f,len),.109f,tint);
  }
  for(float x:{37.f,65.f}) {
    r.DrawMesh(M::Box,link(x,-.052f),{.6f,.59f,1.09f},tar,S::ForgedSteel);
    r.DrawSegment(link(x,.16f),link(x,.99f),.22f,.19f,trim,S::WornMetal);
    r.DrawEffectGlow(link(x,.93f),1.87f,tint);
    r.DrawEffectStreak(link(x,0),{x,base+.05f,R::sweepEnd},.069f,ember);
  }
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,float time) {
  const auto& w=scene.World().watch;
  if(!w.light.Paid() || !rpg::WorldMap::Offshore(scene.Player().position))return;
  const auto& a=w.cutters;
  if(a.Offer() || a.stage==Phase::Ready)Rim(r,L::console,R::reach,.081f,.099f,golden);
  if(a.Offer())return;
  for(unsigned i=0;i<2;++i)Battery(r,a,i,time);
  if(a.ambush && a.rig && !a.taken) {
    // Booms float across the eastern gap with the two winch ropes rising
    // separately. Both have to be paid out before the pilot can turn.
    for(unsigned i=0;i<2;++i)if(a.rig&(1u<<i))
      Rope(r,Up(R::guns[i],.87f),{65,1.34f,176.f+7*i},.42f,.068f);
    for(int i=0;i<14;++i) {
      float z=176+.51f*i;
      V p{65,1.22f+.11f*std::sin(time*2+i*.54f),z};
      r.DrawMesh(M::Sphere,p,{.46f,.49f,.68f},i%3?oak:trim,S::Wood);
      if(i%3==0)r.DrawEffectGlow(p,.96f,golden);
    }
  }
  if(a.Running()) {
    r.AddCombatLight({a.Hull().x,4.2f,R::impactZ-2.2f},7.4f,{1,.58f,.29f},a.settle?2.67f:.84f);
    Cutter(r,a.Hull(),a.Side()?1.f:-1.f,time,a.settle?1-a.settle/R::recoil:0,false,false,a.Flagship(),a.foremast?1-a.snap/R::recoil:0.f);
    const auto aim=V{a.Hull().x+a.MastOffset(),a.Flagship()?6.95f:7.59f,a.Hull().z};
    if(!a.settle) {
      const auto hue=a.Aligned() && a.CanFire()?jade:golden;
      for(float d:{-1.f,1.f})r.DrawEffectStreak(Offset(aim,d*.54f,.46f,0),aim,.172f,hue);
      r.DrawEffectGlow(aim,.71f,hue);
    }
    if(!a.ambush && a.taken==0) {
      // The warned fleet clears the outer channel ahead of the first pass.
      for(int i=0;i<2;++i)Cutter(r,{35+i*9+1.57f*a.clock,198+i*6.f},1,time+i,0,false,true);
    }
  }
  for(unsigned i=0;i<a.taken;++i) {
    const float dir=(i+unsigned(a.ambush))%2?1.f:-1.f;
    Q berth{51+dir*11.6f,184.f+4.8f*i};
    if(a.Running() && i+1==a.taken) {
      const float t=std::min(1.f,a.clock/3.7f),u=t*t*(3-2*t);
      const auto src=R::guns[dir>0];
      berth={src.x+(berth.x-src.x)*u,R::impactZ+(berth.z-R::impactZ)*u};
    }
    Cutter(r,berth,dir,time+i,1,true,false,i==2,1);
    Rope(r,{berth.x,1.96f,berth.z},{51+dir*5.7f,3.f,187},.47f,.06f);
  }
  if(a.stage==Phase::Board) {
    const V p=Up({51,167.96f},1.85f);
    for(float x:{-.7f,.7f})r.DrawSegment(Offset(p,x,-1.91f,0),Offset(p,x,.24f,0),.16f,.14f,pine,S::Wood);
    r.DrawSegment(Offset(p,-.87f,.17f,0),Offset(p,.87f,.17f,0),.17f,.17f,oak,S::Wood);
    r.DrawSegment(p,Offset(p,0,-.75f,0),.37f,.81f,trim,S::WornMetal);
    r.DrawMesh(M::Sphere,Offset(p,0,-.78f,0),{.99f,.15f,.99f},trim,S::Metal);
    r.DrawEffectGlow(p,1.63f,golden);
    Rim(r,R::bell,R::reach,.079f,.154f,golden);
  }
  if(a.Fighting()) {
    Sweep(r,a,time);
    if(const auto enemy=scene.FindActor(R::skipper)) {
      const auto p=enemy->position;
      const auto body=Up(p,1.21f);
      r.AddCombatLight(Offset(body,-.5f,1.1f,-1.2f),4.5f,{1,.45f,.19f},1.06f);
      if(a.Shield())for(unsigned i=a.plates;i<2;++i) {
        const float spin=time*1.9f+i*3.14f;
        const auto lock=Offset(body,.63f*std::cos(spin),i*.41f-.34f,.63f*std::sin(spin));
        r.DrawMesh(M::Box,lock,{.25f,.25f,.12f},trim,S::Metal,-spin,.3f,visual::ShadowMode::Cast,.785f);
        r.DrawEffectGlow(lock,.58f,golden);
        for(int j=0;j<22;++j) {
          float u=j*tau/22;
          const auto link=Offset(body,.63f*std::cos(u),i*.41f-.34f,.63f*std::sin(u));
          r.DrawMesh(M::Sphere,link,{.127f,.11f,.21f},trim,S::WornMetal,-u);
        }
      }
    }
  }
  if(a.stage==Phase::Report)Rim(r,L::book,R::reach,.11f,.1f,golden);
}
}
