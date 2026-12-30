#pragma once
#include "game/IronBellView.h"
#include "game/CharacterView.h"

namespace lanternview {
using namespace northview;
using L=rpg::LanternRun;
using Q=rpg::Vec2;
using E=Renderer::EffectArt;
using ironview::At;
using ironview::Band;
using ironview::Radial;
inline constexpr C honey{1,.71f,.18f,.95f},mint{.17f,1,.83f,.97f},scarlet{1,.09f,.014f,.94f};
inline constexpr float tau=6.2831853f;

inline void Post(Renderer& r,Q p,float t,bool lit) {
  // Mount the lamp beside the post, leaving Iva and the approach unobstructed.
  const V foot=Ground({p.x+.79f,p.z+.43f});
  auto at=[&](float x,float y){return Offset(foot,x,y,0);};
  r.DrawSegment(at(0,-.18f),at(0,2.62f),.143f,.134f,oak,S::Wood);
  r.DrawSegment(at(-.13f,2.4f),at(.83f,2.4f),.105f,.128f,oak,S::Wood);
  r.DrawSegment(at(0,1.95f),at(.4f,2.4f),.066f,.074f,iron,S::ForgedSteel);
  for(float y:{.29f,.87f,2.31f,2.51f})r.DrawMesh(M::Box,at(0,y),{.163f,.071f,.16f},bronze,S::WornMetal);
  r.DrawMesh(M::Crystal,at(0,2.67f),{.19f,.28f,.19f},bronze,S::WornMetal);
  const V hook=at(.64f,2.35f);
  if(!lit) {
    r.DrawSegment(hook,at(.64f,2.14f),.018f,.018f,iron,S::Metal);
    r.DrawMesh(M::Box,at(.64f,2.06f),{.175f,.24f,.175f},iron,S::WornMetal);
    return;
  }
  Lantern(r,hook,.12f*std::sin(2.1f*t),t,false);
  r.AddCombatLight(at(.64f,2.02f),4.1f,{1,.49f,.12f},2.4f+.21f*std::sin(t*17));
  for(int j=0;j<7;++j) {
    const float f=std::fmod(j*.163f+t*.41f,1.f);
    r.DrawEffectSprite(E::Sparks,Offset(hook,.16f*std::sin(j+f*6),f-.34f,.12f*std::cos(j*3.f)),
      .074f,.13f,j+t,{1,.59f,.19f,1-f});
  }
}

inline void Bearer(Renderer& r,const L& l,Q hero,float t) {
  const Q p=l.Position(),aim=l.phase==L::Phase::Walk && !l.Waiting(hero)?l.Beacon():l.Incoming()?l.Ward():hero;
  const float yaw=std::atan2(aim.x-p.x,aim.z-p.z);
  const float gait=l.phase==L::Phase::Walk && !l.Waiting(hero)?
    std::clamp(std::min(l.elapsed,l.WalkTime()-l.elapsed)*5.f,0.f,1.f):0.f;
  const float phase=std::fmod(l.elapsed*1.52f,1.f),stride=gait*std::sin(phase*tau);
  CharacterOutfit wear{};
  wear.weapon=wear.helm=false;wear.model=visual::BodyModel::Female;
  auto a=animation::Idle(t,1.82f);
  a.authoredGait=true;a.authoredPhase=phase;a.gaitWeights[0]=gait;
  a.authoredMotion=playerclips::Sample(playerclips::Clip::WalkForward,phase);
  a.travel=gait;a.lean=.07f*gait;
  auto body=PrepareCharacter(0,stride,wear,a);
  body.showHeldItems=false;
  const float crouch=l.Down()?1.f:l.Incoming()?std::max(0.f,1-l.elapsed*4):0.f;
  const float base=rpg::WorldMap::Height(p)-crouch*.37f;
  if(crouch>0) {
    body.pose.upperPitch+=crouch*(.34f+.04f*std::sin(3*t));
    for(auto& leg:body.pose.legs) {
      leg.joint.y+=.25f*crouch;leg.joint.z+=.31f*crouch;
      leg.end.y+=.37f*crouch;leg.end.z+=leg.root.x>0?.2f*crouch:-.18f*crouch;
    }
  }
  for(auto& arm:body.pose.arms) {
    const auto root=arm.root;
    if(root.x>0) {
      arm.joint={root.x+.09f,root.y-.25f,root.z+.14f};
      arm.end={root.x+.21f,root.y-.17f+.04f*stride,root.z+.37f};
      const auto h=arm.end;
      const V grip{p.x+std::cos(yaw)*h.x+std::sin(yaw)*h.z,base+h.y,
        p.z+std::cos(yaw)*h.z-std::sin(yaw)*h.x};
      Lantern(r,grip,.24f*stride+.064f*std::sin(t*3),t,l.Down());
    } else if(crouch>0 || l.Incoming()) {
      arm.joint={root.x-.1f,root.y-.25f,root.z+.1f};
      arm.end={-.07f,root.y+.13f-.42f*crouch,root.z+.32f};
    }
  }
  DrawPreparedCharacter(r,p,base,yaw,{.13f,.46f,.49f,1},wear,body,489);
  if(l.Offered() || l.Down() || l.phase==L::Phase::Report || l.Waiting(hero)) {
    const auto tint=l.Down()?scarlet:l.phase==L::Phase::Report?mint:honey;
    const V top=At(p,2.21f+.07f*std::sin(t*3)-.53f*crouch);
    for(float side:{-1.f,1.f})r.DrawEffectStreak(Offset(top,side*.15f,.18f,0),top,.061f,tint);
    r.DrawEffectGlow(top,.22f,tint);
    Band(r,p,.66f,.092f,tint,.22f);
    if(l.aid>0)Band(r,p,L::reach*(1-l.aid/L::bandage),.13f,mint,.32f);
  }
}

inline void Seal(Renderer& r,const L& l,float t) {
  const auto p=l.Ward();
  const auto lit=l.Ready() || l.Reflected();
  const C light=lit?mint:honey;
  const float inner=l.post==1?L::core:0.f;
  Band(r,p,L::radius,L::radius-inner,light,.14f,0,false,64);
  if(l.Incoming() && l.post==1)Band(r,p,L::core,L::core,scarlet,.54f);
  if(l.Incoming() && l.post==2) {
    for(int i=0;i<2;++i) {
      auto at=[&](float x,float z){return At({p.x+(i?z:x),p.z+(i?x:z)},.106f);};
      const float w=L::strip,end=std::sqrt(L::radius*L::radius-w*w);
      for(float sign:{-1.f,1.f}) {
        r.DrawEffectRibbon(at(-w,0),at(w,0),at(w,end*sign),at(-w,end*sign),{1,.044f,.01f,.56f});
        r.DrawEffectStreak(at(w*sign,-end),at(w*sign,end),.072f,scarlet);
      }
    }
  }
  for(int j=0;j<32;++j) {
    const float a=j*tau/32.f;
    const auto tip=At(Radial(p,a,L::radius+.055f));
    const C color=j<32*l.charge/L::hold?mint:light;
    r.DrawEffectStreak(tip,At(Radial(p,a,L::radius+(j%4?.16f:.34f))),.052f,color);
    if(l.Ready() && j%2==0) {
      const float u=std::fmod(j*.373f+t,1.f);
      r.DrawEffectStreak(Offset(tip,0,u,0),Offset(tip,0,u+.17f,0),.036f,{.17f,1,.86f,1-u});
    }
  }
  if(lit) {
    // A curved lattice opens towards the firing spire, above the conducting
    // floor. Leave the near side clear when the camera looks over the hero.
    const auto source=l.Spire();
    const float yaw=std::atan2(source.z-p.z,source.x-p.x);
    const float power=l.Reflected()?std::max(0.f,1.f-l.elapsed/.57f):1.f;
    if(power<=0)return;
    const auto glass=[&](float column,float row) {
      const float phi=.13f+row*.36f;
      const auto q=Radial(p,yaw+column*.205f,L::radius*std::cos(phi));
      return At(q,.11f+power*(1.f+.86f*std::sin(phi)));
    };
    for(int i=-6;i<6;++i)for(int j=-2;j<3;++j) {
      const float x=float(i),y=float(j);
      const auto a=glass(x,y),b=glass(x+1,y),c=glass(x+1,y+1),d=glass(x,y+1);
      const float pulse=.65f+.29f*std::sin(3*y+7*t+x);
      r.DrawEffectRibbon(a,b,c,d,{.06f,.75f,1,.13f*pulse*power});
      r.DrawEffectStreak((i+j)%2?a:b,(i+j)%2?c:d,.028f,{.13f,1,.85f,pulse*.7f*power});
      if(j==2)r.DrawEffectStreak(c,d,.057f,{.5f,1,1,power});
    }
  } else {
    const auto safe=l.Guide();
    Band(r,safe,.31f,.08f,mint,.29f);
    for(float side:{-1.f,1.f})r.DrawEffectStreak(Offset(At(safe),.16f*side,.49f,0),At(safe,.31f),.06f,mint);
  }
}

inline void Volley(Renderer& r,const L& l,float t) {
  const auto p=l.Spire();
  const V muzzle=At(p,2.73f),shield=At(l.Ward(),1.14f);
  const bool back=l.Reflected();
  const float u=back?std::min(1.f,l.elapsed/.54f):std::clamp(1-l.Remaining()/L::flight,0.f,1.f);
  const float burst=back?std::clamp((l.elapsed-.54f)/(L::recoil-.54f),0.f,1.f):0.f;
  const C tint=back?mint:scarlet;
  Seal(r,l,t);
  for(int i=0;i<6;++i) {
    const float a=t*1.72f+i*tau/6,spread=.58f+burst*2;
    const V stone=Offset(muzzle,spread*std::sin(a),.23f*std::sin(t*4+i)-burst*burst*2,spread*std::cos(a));
    r.DrawMesh(M::Crystal,stone,{.26f,.75f,.26f},{.32f,.097f,.23f,1},S::WornMetal,a,t+burst*4);
    r.DrawEffectStreak(muzzle,stone,.055f,tint);
    r.DrawEffectGlow(stone,.25f,tint);
  }
  r.DrawEffectGlow(muzzle,.84f,tint);
  r.DrawEffectSprite(E::Arcane,muzzle,2.25f,2.25f,-t,tint);
  const auto path=[&](float f) {
    const float v=back?1-f:f;
    return V{muzzle.x+(shield.x-muzzle.x)*v,muzzle.y+(shield.y-muzzle.y)*v+2.9f*v*(1-v),
      muzzle.z+(shield.z-muzzle.z)*v};
  };
  const auto head=path(u);
  if(!back)r.DrawEffectStreak(shield,At(l.Position(),1.f),.046f,l.Ready()?mint:scarlet);
  for(int j=0;j<16;++j) {
    const float f=j/16.f;
    if(!back)r.DrawEffectStreak(path(f),path(f+.0625f),.042f,{1,.34f,.18f,.41f});
    const auto trail=path(std::max(0.f,u-.025f*j));
    if(u>0 && j)r.DrawEffectStreak(trail,path(std::max(0.f,u-.025f*(j-1))),.27f*(1-f),tint);
  }
  r.DrawEffectGlow(head,1.08f,tint);
  r.DrawEffectSprite(back?E::Ice:E::Flame,head,.87f,1.24f,t*6,back?mint:C{1,.92f,.63f,.94f});
  r.AddCombatLight(head,4.4f,{tint.x,tint.y,tint.z},3.25f);
  if(!back)return;
  const V pivot=burst>0?muzzle:shield;
  const float age=burst>0?burst:u;
  for(int i=0;i<26;++i) {
    const float a=i*2.4f,k=age*(1.2f+i%5*.38f);
    auto point=[&](float v){return Offset(pivot,v*std::cos(a),v*(.34f+.27f*(i%4)-age),v*std::sin(a));};
    r.DrawEffectStreak(point(k*.7f),point(k),.104f*(1-age),i%2?mint:honey);
  }
}

// Use a copy of the current pose. The wrists feed both the character rig
// and the linen, so orbiting the camera cannot detach the dressing.
inline void Tend(Renderer& r,const L& l,Q p,float base,float yaw,const CharacterOutfit& outfit,
                 const PreparedCharacter& player,C tint) {
  auto actor=player;
  auto& pose=actor.pose;
  const float u=1-l.aid/L::bandage;
  const float weight=std::clamp(5*std::min(u,1-u),0.f,1.f);
  const float blend=weight*weight*(3-2*weight);
  const auto patient=l.Position();
  yaw+=std::remainder(std::atan2(patient.x-p.x,patient.z-p.z)-yaw,tau)*blend;
  pose.upperPitch+=.38f*blend;
  pose.headPitch+=.12f*blend;
  actor.showHeldItems=false;
  const float winding=tau*u*2;
  V hands[2];
  for(unsigned side=0;side<2;++side) {
    const float sign=side?1.f:-1.f;
    auto& arm=pose.arms[side];
    const V goal{sign*(.106f+.033f*std::sin(winding)),arm.root.y-.238f+.067f*sign*std::cos(winding),
      arm.root.z+.386f+.051f*sign*std::sin(winding)};
    pose.RestArm(side,Offset(arm.end,blend*(goal.x-arm.end.x),blend*(goal.y-arm.end.y),blend*(goal.z-arm.end.z)));
    hands[side]=bellview::Local(p,yaw,base,arm.end);
  }
  DrawPreparedCharacter(r,p,base,yaw,tint,outfit,actor,1);
  if(blend<.22f)return;
  r.DrawSegment(hands[0],hands[1],.067f,.034f,{.86f,.77f,.57f,1},S::WornCloth);
  const V destination=At(patient,.83f);
  for(int i=0;i<8;++i) {
    const auto& h=hands[i%2];
    const float f=std::fmod(2.8f*u+.125f*i,1.f);
    const auto mote=Offset(h,(destination.x-h.x)*f,(destination.y-h.y)*f+.66f*f*(1-f),(destination.z-h.z)*f);
    r.DrawEffectSprite(E::Sparks,mote,.094f,.18f,f*5,{.69f,1,.71f,blend});
  }
  r.AddCombatLight(destination,2.25f,{.27f,.97f,.64f},blend*2);
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& s,float t) {
  const auto& l=s.World().watch.lanterns;
  const auto p=s.Player().position;
  if(L::Distance(p,{-10,-21})>39)return;
  for(unsigned i=0;i<3;++i)Post(r,L::posts[i],t+i,l.Lit(i));
  Bearer(r,l,p,t);
  if(l.Incoming() || l.Reflected())Volley(r,l,t);
}
}
