#pragma once
#include "game/BreadView.h"

namespace tuskview {
using namespace breadview;
using Hunt=rpg::TuskHunt;
using Phase=Hunt::Phase;
inline constexpr C fire{1,.29f,.045f,.97f},signal{1,.82f,.34f,.93f},danger{1,.067f,.02f,.96f},
  linen{.78f,.58f,.31f,1},bone{.89f,.77f,.54f,1},charcoal{.115f,.081f,.061f,1};
inline constexpr C frost{.14f,.74f,1,.97f},ice{.71f,.96f,1,.98f},violetArc{.76f,.42f,1,.94f};

inline void Rack(Renderer& r,const Hunt& h,float t) {
  const Q p{Hunt::horn.x-1.18f,Hunt::horn.z+.1f};
  const auto at=[&](float x,float y){return Offset(At(p,0),x,y,0);};
  for(float s:{-1.f,1.f}) {
    r.DrawSegment(at(.43f*s,-.14f),at(.4f*s,1.55f),.119f,.11f,oak,S::Bark);
    r.DrawSegment(at(.4f*s,1.43f),at(.28f*s,1.04f),.033f,.03f,linen,S::Cloth);
    for(float y:{.28f,1.36f,1.45f})
      r.DrawMesh(M::Box,at(.41f*s,y),{.143f,.053f,.14f},bronze,S::WornMetal);
  }
  r.DrawSegment(at(-.58f,1.4f),at(.58f,1.4f),.11f,.124f,oak,S::Wood);
  r.DrawMesh(M::Box,at(0,.78f),{.74f,.82f,.072f},russet,S::WornCloth);
  for(float s:{-.3f,.3f})r.DrawSegment(at(s,.41f),at(s,1.32f),.025f,.094f,linen,S::Cloth);
  // A tapering hunting horn on a sling. The returned trophy is a matched pair.
  for(int side=0;side<=(h.Won()?1:0);++side) {
    const auto arc=[&](float f){
      return Offset(at(h.Won()?(side?-1.f:1.f)*(.055f+.31f*f):.34f-.68f*f,
        h.Won()?.57f+.52f*f*f:.8f+.29f*f*f+.093f*std::cos(f*pi)),0,0,.13f);
    };
    for(int k=0;k<9;++k) {
      const float u=k/9.f,w=h.Won()?.14f*(1-u):.045f+.19f*u*u;
      const bool trim=!h.Won() && (k==1 || k==6 || k==8);
      r.DrawSegment(arc(u),arc(u+.13f),w,w,trim?bronze:bone,trim?S::Metal:S::Stone);
    }
  }
  if(h.Won())for(int i=0;i<3;++i) {
    const V gem=Offset(at(.222f*(i-1),1.4f),0,0,.094f);
    const bool set=h.storm.best.seals&(1u<<i);
    r.DrawMesh(M::Crystal,gem,{.113f,.19f,.103f},set?frost:bronze,set?S::Glow:S::Metal,.6f*i);
    if(set)r.DrawEffectGlow(gem,.39f,ice);
  }
  const C light=h.Won()?frost:signal;
  const V top=at(0,1.71f+.07f*std::sin(t*2));
  r.DrawMesh(M::Crystal,top,{.16f,.37f,.16f},light,S::Glow,t);
  r.DrawEffectGlow(top,.65f,light);
}

inline void Barricade(Renderer& r,const Hunt& h,int i,float t) {
  const Q p=Hunt::Stake(i);
  const float a=Hunt::bearings[i];
  const bool down=h.Broken(i),lit=!down && !h.Won();
  const bool lined=h.Aiming() && lit && h.HitStake()==i;
  const C light=lined?sage:signal;
  const auto at=[&](float x,float y,float z){
    return At(Hunt::Along(Hunt::Along(p,a,z),a+pi*.5f,x),y);
  };
  for(int k=-3;k<=3;++k) {
    const float x=.395f*k,l=.9f+.089f*std::cos(4.f*k);
    const float height=down?.18f+.1f*std::sin(5.f*k):l;
    const auto tip=at(x,height,down?.1f:-.32f);
    r.DrawSegment(at(x,-.13f,.21f),tip,.195f,.185f,oak,S::Bark);
    if(down) {
      const float z=.36f+.31f*std::sin(7.f*k);
      r.DrawSegment(at(x,.075f,z),at(x+.38f,.095f,z+.61f),.14f,.117f,oak,S::Wood);
    } else {
      r.DrawSegment(at(x,.74f*l,-.17f),at(x,.86f*l,-.23f),.207f,.2f,bronze,S::WornMetal);
      r.DrawSegment(tip,at(x,l+.22f,-.43f),.095f,.091f,linen,S::Wood);
    }
  }
  if(down) {
    if(((h.phase==Phase::Stagger && !h.Challenge()) || h.storm.crash) && h.HitStake()==i && h.time<1) {
      const float f=h.time;
      for(int k=0;k<23;++k) {
        const float x=std::sin(15.1f*k),z=std::cos(17.f*k);
        const auto tip=at(x*(.42f+1.8f*f),.12f+(4.8f+z*2)*f*(1-f),f*(1+z));
        r.DrawSegment(tip,Offset(tip,x*.15f,.13f-.22f*f,z*.19f),.034f,.051f,k%2?linen:oak,S::Wood);
        if(k%3==0)r.DrawEffectSprite(E::Smoke,tip,.38f+f,.31f+f,k+f,{.87f,.71f,.53f,.37f*(1-f)});
      }
    }
    return;
  }
  for(float y:{.21f,.52f})r.DrawSegment(at(-1.41f,y,.17f),at(1.41f,y,.17f),.115f,.134f,oak,S::Bark);
  for(float s:{-1.f,1.f}) {
    const float x=s*1.41f;
    r.DrawSegment(at(x,-.14f,0),at(x,1.77f,0),.112f,.11f,oak,S::Wood);
    r.DrawSegment(at(x,1.57f,0),at(x-s*.31f,1.57f,0),.055f,.063f,bronze,S::Metal);
    r.DrawSegment(at(x-s*.18f,1.55f,0),at(x-s*.18f,1.04f,.096f*std::sin(3*t+i)),.283f,.045f,lined?sage:russet,S::WornCloth);
    if(!lit)continue;
    const auto top=at(x,1.87f,0);
    r.DrawMesh(M::Crystal,top,{.169f,.349f,.169f},light,S::Glow,t+a);
    r.DrawEffectGlow(top,lined?.98f:.52f,light);
  }
  if(lit && h.Active()) {
    for(int k=0;k<2;++k)r.DrawEffectStreak(at(-1.45f,.28f+k*.4f,-.36f),at(1.45f,.28f+k*.4f,-.36f),lined?.09f:.038f,light);
    if(h.Armoured() && !lined && !h.Pulse()) {
      const auto pad=Hunt::Pad(i);
      Band(r,pad,.71f,.083f,signal,.29f,t,false,24);
      // Draw paired arrowheads ON the soil so the next bait position is
      // legible from above even if the barricade itself is off camera.
      for(int j=0;j<2;++j) {
        const float d=.71f+j*.56f+.24f*std::sin(4*t);
        for(float side:{-1.f,1.f}) {
          const Q start=Hunt::Along(Hunt::Along(Hunt::centre,a,d),a+.5f*pi,.24f*side);
          r.DrawEffectStreak(At(start),At(Hunt::Along(Hunt::centre,a,d+.28f)),.083f,signal);
        }
      }
    }
  }
}

inline void Lane(Renderer& r,const Hunt& h,float t) {
  const bool lock=h.phase!=Phase::Sight;
  const C warning=lock?danger:h.Aligned()?sage:fire;
  const auto lane=[&](float d,float side){
    return At(Hunt::Along(Hunt::Along(Hunt::centre,h.yaw,d),h.yaw+pi*.5f,side),.095f);
  };
  constexpr float half=Hunt::hitWidth;
  for(int j=0;j<12;++j) {
    const float a=Hunt::radius*j/12.f,b=Hunt::radius*(j+1)/12.f;
    r.DrawEffectRibbon(lane(a,-half),lane(a,half),lane(b,half),lane(b,-half),
      {warning.x,warning.y,warning.z,lock?.24f:.105f});
    for(float s:{-half,half})r.DrawEffectStreak(lane(a,s),lane(b,s),lock?.11f:.066f,warning);
  }
  for(int k=0;k<4;++k) {
    const float d=.5f+std::fmod(t*(lock?6.f:2.7f)+k*1.35f,5.4f);
    for(float s:{-1.f,1.f})r.DrawEffectStreak(lane(d,0),lane(d-.45f,s*.57f),.091f,warning);
  }
  if(h.phase==Phase::Charge) {
    for(float s:{-1.f,1.f})for(int i=0;i<8;++i) {
      const float f=i/8.f;
      const auto trail=lane(Hunt::radius*h.Fraction()*(1-.54f*f),s*(.3f+.38f*f));
      r.DrawEffectSprite(E::Smoke,Offset(trail,0,.11f+.33f*f,0),.32f+.73f*f,.52f+.46f*f,s*f+t,{.81f,.61f,.39f,.52f*(1-f)});
    }
  }
}

inline void Verge(Renderer& r,float distance) {
  // Torn stretches of fence leave clear entrances between the traps.
  // All remaining timber lies below the player's knees.
  for(int i=0;i<3;++i) {
    const float a=Hunt::bearings[i];
    for(float side:{-1.f,1.f}) {
      auto at=[&](float x,float y,float z) {
        return At(Hunt::Along(Hunt::Along(Hunt::Stake(i),a,z),a+pi*.5f,side*x),y);
      };
      r.DrawMesh(M::Rock,at(1.83f,.066f,.13f),{.74f,.38f,.47f},{.38f,.326f,.251f,1},S::Stone,a,.12f);
      r.DrawSegment(at(1.79f,.08f,.24f),at(3.91f,.095f,-.42f),.15f,.15f,oak,S::Bark);
      r.DrawSegment(at(2.29f,.104f,.38f),at(3.19f,.228f,-.78f),.106f,.13f,linen,S::Wood);
      r.DrawSegment(at(3.71f,-.16f,-.57f),at(3.84f,.44f,-.58f),.169f,.164f,oak,S::Wood);
      if(distance>18)continue;
      for(int j=0;j<7;++j) {
        const float p=i*4.71f+j*2.39f+side;
        const float scale=.56f+.24f*std::cos(p);
        const float x=1.64f+j*.445f,z=std::sin(p)*.77f-.14f*j;
        r.DrawMesh(M::Grass,at(x,0,z),{scale,scale*.59f,scale},{.46f,.38f,.19f,1},S::Leaves,p,0,visual::ShadowMode::None);
        if(j%3==0)r.DrawMesh(M::Rock,at(x,.04f,z+.33f),{scale*.48f,.172f,scale*.35f},{.43f,.36f,.31f,1},S::Stone,p);
      }
      if((i==0 && side<0) || (i==1 && side>0))continue;
      r.DrawAuthoredAsset(A::Fern,at(2.21f,0,.214f),{.72f,.48f,.75f},a*3.1f);
    }
  }
}

// One travelling crest. The contact line samples terrain at the simulation
// radius. Only the trailing spray jitters. Keep the exterior of the pen dark.
inline void Thunder(Renderer& r,const Hunt& h,Q player,float t) {
  const auto origin=h.End();
  const float age=h.time-Hunt::warn;
  const float radius=h.Front();
  for(int i=0;i<3;++i)if(!h.Broken(i)) {
    const Q pad=Hunt::Pad(i);
    const bool here=Hunt::Distance(pad,player)<=Hunt::refuge;
    const C colour=here?sage:frost;
    Band(r,pad,Hunt::refuge,.19f,colour,.46f,t,false,24);
    for(int k=0;k<12;++k) {
      const float a=pi*k/6+t*.58f;
      const auto p=At(Hunt::Along(pad,a,1.05f));
      const float rise=.65f+.42f*std::sin(2*a+t*3);
      r.DrawEffectStreak(p,Offset(p,0,rise,0),.035f,{colour.x,colour.y,colour.z,.57f});
      if(k%3==0)r.DrawEffectGlow(Offset(p,0,rise,0),.34f,colour);
    }
    r.AddCombatLight(At(pad,1),2.2f,{.06f,.54f,1},here?3.3f:1.45f);
  }
  if(age<0) {
    const float f=h.time/Hunt::warn;
    const auto core=At(origin,1.05f+f);
    // Converging streamers wind up towards the actual launch point.
    for(int i=0;i<7;++i) {
      auto point=[&](float k) {
        const float a=2*pi*i/7+2*f+3.1f*k;
        const float d=(1-k)*(2.47f-1.28f*f);
        return Offset(core,d*std::sin(a),-k*k+(k-1)*f+1.08f*k-1,d*std::cos(a));
      };
      for(int j=0;j<10;++j) {
        const auto p=point(j*.1f),q=point((j+1)*.1f);
        r.DrawEffectStreak(p,q,.046f+.035f*f,violetArc);
        if(j==int(f*10))r.DrawEffectGlow(q,.38f,ice);
      }
    }
    Band(r,origin,2.1f*(1-f)+.14f,.095f,violetArc,.21f);
    r.AddCombatLight(core,4.f,{.59f,.18f,1},1.4f+3.5f*f);
  }
  if(age>-.16f && age<.42f) {
    const float flash=std::clamp(1.f-std::abs(age)*2.5f,0.f,1.f);
    const auto ground=At(origin,.15f);
    for(int j=0;j<3;++j) {
      V p=ground;
      const float seed=4.7f*j+std::floor(h.time*17)*.87f;
      for(int k=1;k<=17;++k) {
        const float size=.24f+.022f*k;
        const V q=Offset(ground,size*std::sin(seed+k*4.32f)+.058f*k*(j-1),.58f*k,size*std::cos(seed+k*3.7f));
        r.DrawEffectStreak(p,q,.26f,{.44f,.2f,1,.47f*flash});
        r.DrawEffectStreak(p,q,.068f,{.92f,.8f,1,flash});
        if((k+j)%5==0)r.DrawEffectStreak(q,Offset(q,.74f*std::cos(seed+k),-.82f,.67f*std::sin(seed+k)),.038f,violetArc);
        p=q;
      }
    }
    r.DrawEffectGlow(Offset(ground,0,.92f,0),2.84f*flash,violetArc);
    r.AddCombatLight(Offset(ground,0,1.51f,0),6.2f,{.58f,.37f,1},6.f*flash);
  }
  if(radius<.025f)return;
  // Compute the intersection of two circles instead of tessellating the
  // whole wave behind the fence. Small crests need far fewer segments.
  const float d=Hunt::radius;
  const float cosine=(d*d+radius*radius-Hunt::rim*Hunt::rim)/(2*d*radius);
  if(cosine>=1)return;
  const float half=std::acos(std::max(-1.f,cosine));
  const float start=h.yaw+pi-half;
  const int n=std::clamp(int(std::ceil(half*radius*5)),18,64);
  const float back=std::max(.01f,radius-.86f);
  const auto crest=[&](float a) {
    return At(Hunt::Along(origin,a,radius),.26f+.117f*std::sin(a*25+t*9)+.075f*std::sin(a*41-15*t));
  };
  for(int i=0;i<n;++i) {
    const float a=start+2*half*i/n,b=start+2*half*(i+1)/n;
    const auto pa=Hunt::Along(origin,a,radius),pb=Hunt::Along(origin,b,radius);
    const auto p=At(pa),q=At(pb),ca=crest(a),cb=crest(b);
    r.DrawEffectRibbon(At(Hunt::Along(origin,a,back)),p,q,At(Hunt::Along(origin,b,back)),{.47f,.15f,1,.41f});
    r.DrawFilamentRibbon(p,ca,cb,q,a*radius,b*radius,t,{1,.33f,.11f,.85f},1,1);
    r.DrawEffectStreak(p,q,.136f,danger);
    r.DrawEffectStreak(ca,cb,.078f,{1,.76f,.58f,.99f});
    if(i%4==0) {
      r.DrawEffectSprite(E::Sparks,Offset(ca,0,.23f,0),.51f,.75f,t+a,signal);
      r.DrawEffectGlow(ca,.58f,{.97f,.17f,.041f,.67f});
    }
    if(i%16==0)r.AddCombatLight(Offset(ca,0,.46f,0),2.6f,{1,.18f,.028f},1.56f);
  }
}

inline void Draw(Renderer& r,const Hunt& h,Q player,float t) {
  const float distance=Hunt::Distance(player,Hunt::centre);
  if(distance>30)return;
  Verge(r,distance);
  if(h.fallRemaining>0) {
    const float age=Hunt::fallDuration-h.fallRemaining;
    authored::Gesture pose{};
    const float f=std::min(1.f,age/.87f);
    pose.collapse=f*f*(3-2*f);
    const float sink=std::max(0.f,1.f-h.fallRemaining);
    r.DrawAnimatedAsset(A::Boar,At(h.fallPoint,-1.48f*sink*sink),h.fallYaw,age,0,0,0,3,
      {.85f,.80f,.72f,1},pose,atlas::Frontier::Matriarch);
  }
  if(!h.Active())Rack(r,h,t);
  for(int i=0;i<3;++i)Barricade(r,h,i,t);
  if(!h.Active())return;
  if(distance>6.45f)Band(r,Hunt::centre,Hunt::rim,.14f,danger,.14f,0,false,44);
  else if(h.Challenge())Band(r,Hunt::centre,Hunt::rim,.075f,{.54f,.27f,1,.65f},.14f,0,false,44);
  if(h.Aiming() || h.phase==Phase::Charge)Lane(r,h,t);
  const Q p=h.Position();
  const float u=h.Fraction();
  if(h.Armoured()) {
    for(int j=h.Cracks()-int(h.LastPulse());j<h.Plates();++j)for(int k=0;k<14;++k) {
      const float a=t*1.7f+2*pi*j/h.Plates()+k*.126f;
      const auto arc=[&](float x){return At(Hunt::Along(p,x,.93f),.75f+.16f*std::sin(2*x+t));};
      r.DrawEffectRibbon(arc(a),arc(a+.13f),Offset(arc(a+.13f),0,.31f,0),Offset(arc(a),0,.31f,0),{.97f,.57f,.11f,.134f});
      r.DrawEffectStreak(arc(a),arc(a+.13f),.045f,signal);
    }
  }
  if(h.phase==Phase::Stagger) {
    Band(r,p,1.26f,.077f,sage,.18f,t);
    for(int i=0;i<4;++i) {
      const float a=pi*i*.5f+3*t;
      const auto q=At(Hunt::Along(p,a,.47f),1.52f+.09f*std::sin(a*2));
      r.DrawMesh(M::Crystal,q,{.105f,.195f,.105f},sage,S::Glow,a);
      r.DrawEffectGlow(q,.24f,sage);
    }
    r.AddCombatLight(At(p,.58f),3.2f,{.24f,.88f,.66f},2.6f);
  }
  if(h.Pulse())Thunder(r,h,player,t);
  else if(h.phase==Phase::Stamp) {
    Band(r,p,Hunt::stomp,.13f,danger,.31f,t,true);
    Band(r,p,.35f+(Hunt::stomp-.35f)*u,.21f,signal,.48f);
    r.AddCombatLight(At(p,.7f),4.f,{1,.17f,.03f},.35f+u*u*4);
  }
}
}
