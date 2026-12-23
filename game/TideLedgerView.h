#pragma once
#include "game/DrownedQuayView.h"
#include "game/TideLedger.h"

namespace ledgerview {
using namespace quayview;
using T=rpg::TideLedger;
using Stage=T::Stage;
using Beat=T::Beat;
constexpr C flame{1,.235f,.052f,.96f},mint{.12f,.94f,.78f,.91f};

// Trace the actual ground, including the lip where the water plane ends.
// Each band has its own interior opacity and thin, persistent contact edge.
inline void Band(Renderer& r,const Q& water,Point p,float inner,float outer,C tint,float opacity,float time) {
  auto at=[&](float a,float radius,float h=.092f){
    return Surface(water,{p.x+radius*std::cos(a),p.z+radius*std::sin(a)},h);
  };
  const int count=outer>3?60:36;
  for(int i=0;i<count;++i) {
    const float a=tau*i/count,b=tau*(i+1)/count;
    C fill=tint;fill.w=opacity*(.93f+.07f*std::sin(9*a-3*time));
    r.DrawEffectRibbon(at(a,inner),at(a,outer),at(b,outer),at(b,inner),fill);
    const float edge=inner>.2f?inner:outer;
    r.DrawEffectStreak(at(a,edge),at(b,edge),.101f,tint);
    if(i%3==0) {
      const float k=a+time*.22f,side=inner>.2f?1.f:-1.f;
      auto v=at(k,edge+.24f*side,.111f);
      r.DrawEffectStreak(at(k-.049f,edge),v,.045f,tint);
      r.DrawEffectStreak(v,at(k+.049f,edge),.045f,tint);
    }
  }
}
inline void Arc(Renderer& r,V from,V to,float time,float progress,C tone) {
  V prev=from;
  for(int i=1;i<=20;++i) {
    const float u=i*.05f,envelope=std::sin(u*3.14159f);
    const V v{from.x+(to.x-from.x)*u+envelope*.13f*std::cos(29*u+time*12),
      from.y+(to.y-from.y)*u+envelope*(1.4f+.14f*std::sin(35*u-time*15)),from.z+(to.z-from.z)*u};
    r.DrawEffectStreak(prev,v,.108f,tone);
    if(u<=progress)r.DrawEffectStreak(prev,v,.052f,pearl);
    if(std::abs(u-progress)<.026f) {
      r.DrawEffectGlow(v,.98f,tone);
      r.DrawEffectSprite(E::Sparks,v,1.4f,1.2f,time,pearl);
    }
    prev=v;
  }
}
inline void Trial(Renderer& r,const presentation::SceneSnapshot& scene,const T& t,const Q& water,float time) {
  const float progress=t.elapsed/t.Duration();
  const V centre=Surface(water,T::court,.2f);
  auto hand=centre;
  for(const auto& e:scene.Combatants())if(e.id==T::buyer)hand=Surface(water,e.position,1.57f);
  if(t.Shield()) {
    const auto pad=t.Pad();
    const auto mark=Surface(water,pad,.12f);
    const C ready=t.beat==Beat::Catch && t.safe?mint:amber;
    Band(r,water,pad,0,T::pad,ready,.13f,time);
    Ring(r,water,pad,1.21f,pearl,.04f);
    for(int i=0;i<6;++i) {
      const float a=time*.81f+i*tau/6;
      auto v=Offset(mark,1.32f*std::cos(a),0,1.32f*std::sin(a));
      r.DrawEffectStreak(v,Offset(v,.05f,.68f+.38f*std::sin(a*3+time*5),.04f),.077f,ready);
    }
    r.AddCombatLight(Offset(mark,0,1.15f,0),3.8f,{1,.63f,.12f},2.3f);
    Band(r,water,t.stain,0,T::pool,flame,t.HasStain()?.24f:.13f,-time);
    const auto hot=Surface(water,t.stain,.15f);
    if(t.beat==Beat::Bait) {
      Ring(r,water,t.stain,T::pool*(1-progress),flame,.053f);
      Arc(r,hand,Offset(hot,0,1,0),time,progress,flame);
    } else {
      r.AddCombatLight(Offset(hot,0,1,0),4.7f,{1,.18f,.025f},2.6f);
      for(int k=0;k<10;++k) {
        const float a=k*tau/10+.25f*time,u=1.68f+.36f*std::cos(3*a+time);
        r.DrawEffectSprite(E::Flame,Offset(hot,u*std::sin(a),.41f,u*std::cos(a)),.88f,
          .93f+.44f*std::cos(time*6+k),.1f*std::sin(a),{1,.42f,.08f,.76f});
      }
      if(t.beat==Beat::Locked) {
        const V head=Offset(hot,0,5.4f*(1-progress*progress),0);
        r.DrawEffectSprite(E::Flame,head,1.8f,2.25f,time*.5f,amber);
        r.DrawEffectStreak(head,Offset(head,0,2,0),.19f,flame);
      } else Arc(r,hand,mark,time,progress,ready);
    }
  } else if(t.beat==Beat::Shelter || t.beat==Beat::Scatter) {
    const bool inward=t.beat==Beat::Shelter;
    const float radius=inward?T::eye:T::outer;
    const float lip=inward?T::radius+(T::eye-T::radius)*progress:T::outer*progress;
    Band(r,water,T::court,inward?radius:0,inward?T::radius:radius,flame,.14f,time);
    Ring(r,water,T::court,lip,pearl,.145f);
    if(inward)Ring(r,water,T::court,T::eye-.16f,mint,.09f);
    for(int i=0;i<28;++i) {
      const float a=tau*i/28+time*.15f;
      const auto p=Surface(water,{T::court.x+std::cos(a)*lip,T::court.z+std::sin(a)*lip},.48f);
      r.DrawEffectSprite(E::Smoke,p,1.75f,1.3f,a+time*.62f,{.36f,.85f,1,.48f});
      if(i%4==0)r.DrawEffectSprite(E::Sparks,p,2.2f,2.1f,-a,cyan);
    }
    r.AddCombatLight(Offset(centre,0,1.8f,0),8,{.08f,.51f,1},1.65f);
  } else {
    r.DrawEffectGlow(hand,1.85f,mint);
    r.DrawEffectSprite(E::Seal,Offset(hand,0,1.1f,0),1,1,-time*.46f,pearl);
  }
  if(t.flash>0 && t.broken && (t.beat==Beat::Bait || t.beat==Beat::Shelter)) {
    const auto old=Surface(water,T::moons[(t.broken-1+unsigned(t.hold))%2],.2f);
    Arc(r,old,hand,time,1-t.flash/.43f,cyan);
  }
}

inline void Person(Renderer& r,Point p,Point player,C cloth,float time,unsigned key,bool watch=false) {
  CharacterOutfit gear{};
  gear.weapon=false;gear.armor=watch;gear.helm=watch;gear.cloak=true;
  auto person=PrepareCharacter(0,0,gear,animation::Idle(time,.7f*key));
  person.showHeldItems=false;
  const float yaw=T::Dist(p,player)<5?std::atan2(player.x-p.x,player.z-p.z):3.14159f;
  DrawPreparedCharacter(r,p,rpg::WorldMap::Height(p),yaw,cloth,gear,person,key);
}
inline void Stall(Renderer& r,const Q& water,int i,bool dismissed,float time) {
  const auto p=T::stalls[i];
  const auto base=Surface(water,p,0);
  auto at=[&](float x,float y,float z){return Offset(base,x,y,z);};
  const C pennant=dismissed?tar:i>=2?C{.051f,.39f,.81f,1}:C{.98f,.46f,.044f,1};
  for(float side:{-1.f,1.f}) {
    r.DrawSegment(at(side,-.16f,.41f),at(side,2.88f,.41f),.095f,.11f,oak,S::Wood);
    r.DrawSegment(at(side,1.86f,.41f),at(side*.41f,2.63f,.41f),.068f,.065f,oak,S::Wood);
    r.DrawSegment(at(side*.79f,0,.1f),at(side*.79f,.83f,.1f),.14f,.16f,oak,S::Wood);
  }
  r.DrawMesh(M::Box,at(0,2.71f,.41f),{2.43f,.13f,.155f},oak,S::Wood);
  r.DrawMesh(M::Box,at(0,.86f,.05f),{2.12f,.097f,.75f},oak,S::Wood);
  r.DrawAuthoredAsset(A::Crate,at(-.62f,0,.1f),{.65f,.72f,.58f},.06f);
  for(int j=0;j<5;++j) {
    const float x=(j-2)*.165f,h=.87f+.14f*std::abs(j-2);
    const float z=-.37f+.061f*std::sin(2.6f*time+.72f*j+i);
    r.DrawMesh(M::Box,at(x,.9f-h*.5f,z),{.172f,h,.038f},pennant,S::WornCloth);
    r.DrawMesh(M::Box,at(x,.98f-h,z-.022f),{.175f,.051f,.04f},bronze,S::Metal);
  }
  if(!dismissed)for(int k=0;k<=i%2;++k) {
    const auto hook=at((i%2?k-.5f:0.f)*.71f,2.65f,.31f);
    Lantern(r,hook,.13f*std::sin(time*1.6f+i+k),time,false);
    r.DrawEffectGlow(Offset(hook,0,-.29f,0),.59f,amber);
  }
}
inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,float time) {
  const auto& w=scene.World().watch;
  const auto& t=w.inquest;
  if(!w.cutters.Paid() || !t.nearby)return;
  const auto hero=scene.Player().position;
  const auto& water=w.quay;
  if(t.Fighting()){Trial(r,scene,t,water,time);return;}
  const C blue{.15f,.285f,.46f,1},russet{.56f,.19f,.08f,1};
  const auto cue=[&](Point p,bool ready) {
    const auto top=Surface(water,p,2.55f+.13f*std::sin(3*time));
    Ring(r,water,p,.89f,ready?mint:amber,.075f);
    r.DrawEffectSprite(E::Seal,top,.53f,.53f,time*.28f,ready?mint:amber);
  };
  if(t.Offer()) {
    Person(r,{-21,101.65f},hero,blue,time,461,true);cue(T::pilot,false);
  }
  if(t.stage==Stage::Evidence || t.stage==Stage::Identify) {
    for(int i=0;i<2;++i) {
      const auto p=T::evidence[i];
      if(t.hold) {
        r.DrawAuthoredAsset(A::Chest,Ground(p),{1.06f,1.04f,1.03f},.21f);
        if(!(t.clues&(1u<<i)))r.DrawEffectGlow(Up(p,.6f),.87f,amber);
      } else Person(r,{p.x,p.z+.52f},hero,i?blue:russet,time,462+i);
      if(!(t.clues&(1u<<i)))cue(p,false);
    }
    for(int i=0;i<4;++i)Stall(r,water,i,t.ruledOut&(1u<<i),time);
  }
  if(t.stage==Stage::Ready) {
    cue(T::bell,false);
    for(float x:{-1.f,1.f})r.DrawSegment(Up(T::bell,.03f),Offset(Up(T::bell,2.7f),x*.64f,0,0),.085f,.089f,oak,S::Wood);
    const auto yoke=Up(T::bell,2.71f);
    r.DrawSegment(Offset(yoke,-.82f,0,0),Offset(yoke,.82f,0,0),.16f,.16f,oak,S::Wood);
    r.DrawMesh(M::Sphere,Offset(yoke,0,-.51f,0),{.78f,.93f,.78f},bronze,S::WornMetal);
    r.DrawMesh(M::Box,Offset(yoke,0,-.82f,0),{.81f,.09f,.81f},bronze,S::Metal);
  }
  if(t.stage==Stage::Verdict || t.Paid()) {
    for(int i=0;i<2;++i) {
      if(t.Paid() && i!=int(t.ending==T::Ending::Fleet))continue;
      const auto p=T::verdict[i];
      Person(r,{p.x,p.z+.62f},hero,i?blue:russet,time,471+i,!i);
      if(!t.Paid())cue(p,true);
    }
  }
}
}
