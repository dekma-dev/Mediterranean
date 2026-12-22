#pragma once
#include "game/DawnTrailView.h"
#include "game/FeverWard.h"

namespace feverview {
using namespace northview;
using F=rpg::FeverWard;
using Stage=F::Phase;
using Q=rpg::Vec2;
using A=authored::Asset;
using E=Renderer::EffectArt;
using dawnview::Up;
using convoyview::Shift;
using sealview::tau;
using sealview::Circle;
using vigilview::Radial;
inline constexpr C brass{.63f,.36f,.129f,1},dark{.115f,.084f,.069f,1},pale{.86f,.78f,.56f,1};
inline constexpr C spark{1,.66f,.17f,.91f},danger{1,.127f,.054f,.94f},cool{.21f,.88f,1,.95f},lilac{.65f,.32f,1,.89f};
inline constexpr C green{.28f,.94f,.59f,1};

inline void Fork(Renderer& r,V p,float yaw,float scale,C tone) {
  auto tip=[&](float x,float y){return Offset(p,x*scale*std::cos(yaw),y*scale,-x*scale*std::sin(yaw));};
  r.DrawSegment(tip(0,0),tip(0,.36f),.044f*scale,.047f*scale,brass,S::WornMetal);
  for(float k:{-1.f,1.f}) {
    r.DrawSegment(tip(0,.36f),tip(k*.106f,.46f),.039f*scale,.038f*scale,brass,S::Metal);
    r.DrawSegment(tip(k*.106f,.46f),tip(k*.106f,.82f),.035f*scale,.042f*scale,tone,S::Glow);
  }
}

inline void Hospital(Renderer& r,const F& f,float t) {
  const bool recovered=f.Report() || f.Paid();
  const auto p=Ground(F::cot);
  const auto at=[&](float x,float y,float z){return Offset(p,x,y,z);};
  const C cloth{.42f,.49f,.41f,1},stripe{.13f,.33f,.32f,1};
  // Keep the path to the cot open from both the wagon and the arena.
  for(float side:{-1.f,1.f}) {
    for(float k:{-.42f,.42f})
      r.DrawSegment(at(k+.29f,-.16f,1.03f*side),at(k+.29f,.61f,1.03f*side),.071f,.072f,oak,S::Wood);
    r.DrawSegment(at(.29f+.41f*side,.42f,-1.19f),at(.29f+.41f*side,.42f,1.19f),.078f,.078f,oak,S::Wood);
    const auto peg=at(1.41f*side,2.29f,1.35f);
    r.DrawSegment(at(1.41f*side,-.22f,1.35f),peg,.09f,.089f,oak,S::Wood);
    r.DrawSegment(peg,at(1.76f*side,-.09f,2.23f),.022f,.022f,pale,S::WornCloth);
    Lantern(r,at(1.41f*side,2.04f,1.22f),.11f*std::sin(t*1.67f+side),t,false);
  }
  for(int j=0;j<12;++j) {
    const float x=-1.32f+j*.24f;
    const float z=1.35f+.039f*std::sin(j*2.41f+.48f*t);
    r.DrawMesh(M::Box,at(x,1.07f,z),{.25f,1.97f,.068f},j==0 || j==11?stripe:cloth,S::WornCloth);
    r.DrawMesh(M::Box,at(x,.34f,z),{.25f,.094f,.079f},stripe,S::Cloth);
  }
  r.DrawSegment(at(-1.53f,2.09f,1.35f),at(1.53f,2.09f,1.35f),.083f,.081f,oak,S::Wood);
  r.DrawMesh(M::Box,at(0,1.53f,1.26f),{.64f,1.07f,.044f},stripe,S::Cloth);
  Fork(r,at(0,1.15f,1.2f),0,.89f,pale);
  r.DrawMesh(M::Box,at(.29f,.446f,0),{.82f,.119f,2.09f},pale,S::WornCloth);
  r.DrawMesh(M::Sphere,at(.29f,.57f,.24f),{.716f,.184f,.394f},cloth,S::WornCloth);
  r.DrawMesh(M::Box,at(.27f,.519f,.69f),{.89f,.075f,.66f},stripe,S::WornCloth);
  r.DrawAuthoredAsset(A::Chest,Ground({25.68f,61.2f}),{.71f,.67f,.72f},-.44f);
  r.DrawAuthoredAsset(A::Barrel,Ground({27.13f,60.56f}),{.83f,.87f,.83f},.48f);
  if(f.phase==Stage::Patient || f.phase==Stage::Counsel)Fork(r,at(.15f,.57f,.67f),1.05f,.78f,cool);
  CharacterOutfit wear{};
  wear.model=visual::BodyModel::Female;
  wear.face=HumanFace::Broad;wear.appearance={1,2,0};wear.weapon=false;
  auto rest=animation::Idle(t,2.f);
  auto body=PrepareCharacter(0,0,wear,rest);
  body.showHeldItems=false;
  auto& pose=body.pose;
  const float breath=std::sin(t*2.71f);
  if(!recovered) {
    pose.upperPitch=.224f+.041f*breath;
    for(auto& leg:pose.legs) {
      leg.joint={leg.root.x,leg.root.y-.064f,leg.root.z+.385f};
      leg.end={leg.joint.x,leg.joint.y-.356f,leg.joint.z+.057f};
    }
    for(auto& arm:pose.arms) {
      arm.joint={arm.root.x,arm.root.y-.19f,arm.root.z+.18f};
      arm.end={arm.root.x*.31f,arm.joint.y-.18f,arm.joint.z+.095f};
    }
  }
  const Q location=recovered?Q{p.x+.86f,p.z+.81f}:Q{p.x,p.z-.53f};
  DrawPreparedCharacter(r,location,rpg::WorldMap::Height(location)-(recovered?0.f:.356f),recovered?2.13f:-1.9f,
    {.28f,.53f,.49f,1},wear,body,442);
  r.AddCombatLight(at(.25f,1.56f,-.74f),3.31f,{1.f,.66f,.33f},1.77f+.056f*breath);
  if(!f.Paid()) {
    const C col=f.Report()?green:cool;
    r.AddCombatLight(at(-1.05f,1.48f,0),3.7f,{.38f,.79f,.89f},2.61f+.2f*breath);
    if(f.phase==Stage::Patient || f.phase==Stage::Counsel || f.Report()) {
      Circle(r,F::cot,2.2f,col,.057f);
      const V gem=Up(location,(recovered?2.16f:1.85f)+.04f*breath);
      r.DrawMesh(M::Crystal,gem,{.138f,.33f,.138f},col,S::Glow,t*.58f);
      r.DrawEffectGlow(gem,.45f,col);
    }
  }
}

inline Q Polar(float angle,float radius){return Shift(F::heart,angle,0,radius);}
inline void Court(Renderer& r,bool broken,float time) {
  const C basalt{.174f,.174f,.201f,1},rim{.338f,.279f,.217f,1};
  // Follow the slope along every engraved band and radial inlay.
  for(int i=0;i<48;++i) {
    const float a=tau*i/48,b=tau*(i+1)/48;
    for(float radius:{3.3f,8.75f,F::radius}) {
      const bool outer=radius>9;
      const auto q=Polar(a,radius),v=Polar(b,radius);
      r.DrawSegment(Up(q,.016f),Up(v,.016f),outer?.31f:.16f,.079f,outer?basalt:rim,S::Stone);
      if(outer || i%2==0)r.DrawSegment(Up(q,.075f),Up(v,.075f),.04f,.04f,brass,S::WornMetal);
    }
    if(i%2==0) {
      const Q q=Polar(a,9.64f);
      for(float k:{-1.f,1.f}) {
        const auto corner=Polar(a+k*.079f,9.64f);
        r.DrawSegment(Up(Polar(a,8.78f),.063f),Up(corner,.064f),.089f,.061f,rim,S::Stone);
        r.DrawSegment(Up(corner,.064f),Up(Polar(a,10.46f),.063f),.088f,.06f,rim,S::Stone);
      }
      r.DrawMesh(M::Box,Up(q,.059f),{.34f,.097f,.34f},broken?iron:bronze,S::WornMetal,a+.7854f);
    }
    if(i%4==0) {
      const auto point=Polar(a,3.3f);
      const Q inner=Polar(a+.26f,1.61f);
      r.DrawSegment(Up(point,.055f),Up(inner,.055f),.12f,.066f,brass,S::Metal);
      r.DrawSegment(Up(inner,.055f),Up(Polar(a+.524f,3.3f),.055f),.12f,.066f,brass,S::Metal);
    }
  }
  for(int j=0;j<8;++j) {
    const float angle=.17f+j*tau/8;
    const auto site=Polar(angle,11.3f);
    const V top=Up(site,1.75f);
    r.DrawSegment(Up(site,-.15f),top,.33f,.33f,basalt,S::Stone);
    for(float h:{.26f,1.59f,1.77f})r.DrawMesh(M::Box,Up(site,h),{.48f,.091f,.48f},brass,S::WornMetal,angle);
    if(!broken) {
      r.DrawMesh(M::Crystal,Offset(top,0,.39f,0),{.31f,.74f,.31f},lilac,S::Glow,angle+.31f*time);
      r.DrawEffectGlow(Offset(top,0,.39f,0),.53f,lilac);
    }
  }
}

inline void Bell(Renderer& r,int i,const F& f,float t) {
  const Q q=F::bell[i],guide=F::Guide(i);
  const float yaw=std::atan2(q.x-F::heart.x,q.z-F::heart.z);
  const bool broken=f.Broken(i),chosen=f.aligned==i;
  const C light=chosen?cool:spark;
  const auto base=Ground(q);
  const auto at=[&](float side,float y,float z) {
    auto p=Shift(q,yaw,side,z);
    return V{p.x,base.y+y,p.z};
  };
  for(float s:{-1.f,1.f}) {
    r.DrawSegment(at(.66f*s,-.21f,0),at(.66f*s,2.63f,0),.164f,.153f,dark,S::Wood);
    for(float y:{.23f,1.91f,2.39f})
      r.DrawMesh(M::Box,at(.66f*s,y,0),{.211f,.102f,.209f},bronze,S::WornMetal,yaw);
    r.DrawSegment(at(.66f*s,1.86f,0),at(.19f*s,2.47f,0),.112f,.111f,oak,S::Wood);
    for(float k:{-1.f,1.f})
      r.DrawSegment(at(.66f*s,1.f,0),at(.66f*s,-.075f,k*.53f),.094f,.086f,oak,S::Wood);
  }
  r.DrawSegment(at(-.89f,2.5f,0),at(.89f,2.5f,0),.194f,.17f,oak,S::Wood);
  r.DrawSegment(at(0,2.41f,0),at(0,1.94f,0),.046f,.041f,brass,S::ForgedSteel);
  // Flared cast bronze, rim bands and a free clapper suspended in the frame.
  const float swing=chosen?.15f*std::sin(t*8):.025f*std::sin(t*2+i);
  const auto shell=[&](float a,float radius,float h){
    return at(radius*std::cos(a),broken?h-.98f:h,radius*std::sin(a)+(2.f-h)*swing);
  };
  if(!broken) {
    r.DrawMesh(M::WatchBell,at(-std::sin(swing)*.47f,1.58f,0),{.948f,.985f,.948f},
      bronze,S::WornMetal,yaw,0,visual::ShadowMode::Cast,swing);
    for(float y:{1.33f,1.74f}) {
      const float rad=y>1.5f?.268f:.35f;
      for(int n=0;n<20;++n) {
        const auto edge=[&](float a){return at(std::cos(a)*rad-(2.05f-y)*std::sin(swing),
          y-std::cos(a)*rad*std::sin(swing),std::sin(a)*rad);};
        r.DrawSegment(edge(n*tau/20),edge((n+1)*tau/20),.025f,.023f,chosen?cool:pale,chosen?S::Glow:S::Metal);
      }
    }
  } else for(int n=0;n<14;++n) {
    if(n%4==0)continue;
    const float a=n*tau/14,b=(n+1)*tau/14;
    const auto lip=shell(a,.441f,1.15f);
    r.DrawSegment(lip,shell(b,.441f,1.15f),.116f,.116f,iron,S::Metal);
    r.DrawSegment(lip,shell(a,.325f,1.37f),.178f,.16f,brass,S::WornMetal);
    r.DrawSegment(shell(a,.325f,1.37f),shell(a,.244f,1.86f),.154f,.14f,brass,S::WornMetal);
    r.DrawSegment(shell(a,.244f,1.86f),shell(a,.04f,2.05f),.128f,.116f,bronze,S::Metal);
  }
  if(!broken) {
    r.DrawSegment(at(0,1.42f,0),at(0,1.f,swing*1.6f),.061f,.064f,iron,S::ForgedSteel);
    r.DrawMesh(M::Sphere,at(0,.98f,swing*1.6f),{.196f,.24f,.196f},light,S::Glow);
    r.DrawEffectGlow(at(0,1.15f,0),chosen?1.36f:.6f,light);
    if(f.Tether() || (i==0 && f.phase==Stage::Armed)) {
      if(!f.locked || !chosen)Circle(r,guide,1.25f,light,.099f);
      for(int side:{-1,1}) {
        const auto start=Shift(guide,yaw,.49f*side,.27f);
        r.DrawEffectStreak(Up(start,.12f),Up(Shift(guide,yaw,0,-.28f),.12f),.084f,light);
      }
      r.AddCombatLight(Up(guide,.57f),2.37f,{light.x,light.y,light.z},chosen?3.1f:1.68f);
    }
  }
}

inline void Lane(Renderer& r,Q to,C tone,bool impact,float t,float strength) {
  const auto src=Up(F::heart,1.97f),dst=Up(to,1.05f);
  const float yaw=std::atan2(to.x-F::heart.x,to.z-F::heart.z);
  const float length=F::Distance(to,F::heart);
  auto rim=[&](float u,float side){return Up(Shift(F::heart,yaw,side*F::width,length*u),.107f);};
  if(!impact) {
    const C tint{tone.x,tone.y,tone.z,.206f};
    for(int i=0;i<12;++i) {
      const float a=i/12.f,b=(i+1)/12.f;
      r.DrawEffectRibbon(rim(a,-1),rim(a,1),rim(b,-1),rim(b,1),tint);
      for(float side:{-1.f,1.f})r.DrawEffectStreak(rim(a,side),rim(b,side),.069f,tone);
    }
    for(int end=0;end<2;++end) {
      const auto point=[&](int i){return Up(Shift(end?to:F::heart,yaw+tau*(i/24.f-.25f+.5f*(1-end)),0,F::width),.1f);};
      for(int j=0;j<12;++j) {
        r.DrawEffectStreak(point(j),point(j+1),.071f,tone);
        const auto pivot=Up(end?to:F::heart,.108f);
        r.DrawEffectRibbon(pivot,point(j),pivot,point(j+1),tint);
      }
    }
  }
  const auto along=[&](float u){
    return V{src.x+(dst.x-src.x)*u,src.y+(dst.y-src.y)*u,src.z+(dst.z-src.z)*u};
  };
  r.DrawEffectStreak(src,dst,(impact?.37f:.046f)*strength,tone);
  r.DrawEffectGlow(dst,(impact?1.72f:.58f)*strength,tone);
  for(int j=0;j<2;++j) {
    auto coil=[&](float u){
      const auto a=along(u);
      const float spin=u*14.f-t*7.5f+j*3.141593f;
      const float w=(impact?.47f:.12f)*std::sin(u*3.141593f);
      return Offset(a,w*std::cos(yaw)*std::sin(spin),w*std::cos(spin),-w*std::sin(yaw)*std::sin(spin));
    };
    for(int i=0;i<21;++i)
      r.DrawEffectStreak(coil(i/21.f),coil((i+1)/21.f),(impact?.126f:.032f)*strength,tone);
  }
}

inline void Echo(Renderer& r,const F& f,float t) {
  const Q p=f.aim;
  const float u=1-f.timer/F::echoWarning;
  Circle(r,p,F::blast,danger,.104f);
  Circle(r,p,F::blast*(1-u),spark,.088f);
  const V apex=Up(p,.41f+4*(1-u));
  for(int i=0;i<16;++i) {
    const float yaw=t+i*tau/16;
    const auto a=Up(Shift(p,yaw,0,F::blast),.079f);
    const auto b=Up(Shift(p,yaw+tau/16,0,F::blast),.079f);
    r.DrawEffectRibbon(Up(p,.084f),a,Up(p,.084f),b,{1,.12f,.06f,.196f});
    r.DrawEffectStreak(Radial(apex,yaw,.71f,.17f),Radial(apex,yaw+.81f,.56f,-.28f),.088f,lilac);
  }
  r.DrawEffectGlow(apex,1.24f,lilac);
  r.DrawEffectStreak(Offset(apex,0,3.f,0),apex,.114f,cool);
  r.AddCombatLight(apex,5.f,{.54f,.22f,1},3.41f);
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,float t) {
  const auto& f=scene.World().watch.fever;
  if(f.Offer())return;
  const auto hero=scene.Player().position;
  if(f.phase==Stage::Witness) {
    if(F::Distance(hero,rpg::DawnTrail::shelter)<29) {
      const auto q=rpg::DawnTrail::shelter;
      Circle(r,q,2.2f,spark,.083f);
      Fork(r,Up(q,2.08f),.6f+t,1.f,spark);
    }
    return;
  }
  if(F::Distance(hero,F::cot)<30.f)Hospital(r,f,t);
  if(F::Distance(hero,F::heart)>36.f)return;
  Court(r,f.Report() || f.Paid(),t);
  for(int i=0;i<3;++i)Bell(r,i,f,t);
  if(!f.Fighting())return;
  const auto core=Up(F::heart,1.99f);
  if(F::Distance(hero,F::heart)>7.f)Circle(r,F::heart,F::radius,danger,.092f);
  if(f.Tether()) {
    for(int i=0;i<3;++i)if(!f.Broken(i)) {
      const auto hook=Up(F::bell[i],2.53f);
      r.DrawEffectStreak(core,hook,.047f,lilac);
      for(int j=0;j<4;++j) {
        const float u=std::fmod(t*.56f+j*.25f,1.f);
        r.DrawEffectGlow({hook.x+(core.x-hook.x)*u,hook.y+(core.y-hook.y)*u,hook.z+(core.z-hook.z)*u},.226f,lilac);
      }
    }
    for(int band=0;band<2;++band) {
      const auto edge=[&](int i){const float a=tau*i/28;
        return Radial(core,a,1.19f,.64f*std::sin(a+t+band*3.14f)-.54f);};
      for(int i=0;i<28;++i)r.DrawEffectStreak(edge(i),edge(i+1),.058f,lilac);
    }
    const auto tone=f.locked?danger:f.aligned>=0?cool:spark;
    Lane(r,f.aim,tone,false,t,1);
    r.DrawEffectGlow(core,.86f+.27f*std::sin(8*t),tone);
    r.AddCombatLight(core,6.f,{.34f,.48f,1},4.1f);
  } else if(f.locked)Echo(r,f,t);
  if(f.flash<=0)return;
  const C color=f.echoFlash?lilac:f.shattered<0?danger:f.thunder?spark:green;
  const auto epicentre=f.shattered<0?f.previous:F::bell[f.shattered];
  const auto burst=Up(epicentre,.96f);
  const float u=1-f.flash;
  if(!f.echoFlash)Lane(r,f.previous,color,true,t,f.flash);
  Circle(r,epicentre,.24f+u*3.24f,{color.x,color.y,color.z,f.flash},.186f*f.flash);
  r.AddCombatLight(burst,6.86f,{color.x,color.y,color.z},9.5f*f.flash);
  r.DrawEffectGlow(burst,2.6f*f.flash,color);
  r.DrawEffectSprite(E::Sparks,burst,2.14f+u*3,2.14f+u*3,t*.4f,{color.x,color.y,color.z,.91f*f.flash});
  for(int i=0;i<19;++i) {
    const float a=i*2.4f,rad=.45f+(2.f+i%4*.61f)*u;
    const float dy=(i%5*.51f+1.13f)*u*3.f-6.f*u*u;
    r.DrawEffectStreak(Radial(burst,a,rad-.46f,dy-.11f),Radial(burst,a,rad,dy),.096f*f.flash,color);
  }
}
}
