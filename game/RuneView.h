#pragma once
#include "engine/Renderer.h"
#include "game/Runes.h"
#include "game/SceneSnapshot.h"

namespace runeview {
using V=DirectX::XMFLOAT3;
using C=DirectX::XMFLOAT4;
using Art=Renderer::EffectArt;
using Flash=rpg::RuneState::Flash;
constexpr float circle=6.28318530718f;
inline V At(rpg::Vec2 p,float h){return {p.x,rpg::WorldMap::Height(p)+h,p.z};}
inline V Orbit(V p,float a,float d,float h) {return {p.x+d*std::cos(a),p.y+h,p.z+d*std::sin(a)};}
inline V Floor(V p,float a,float d) {
  auto v=Orbit(p,a,d,0);
  v.y=rpg::WorldMap::Height({v.x,v.z})+.093f;
  return v;
}
inline void Filament(Renderer& r,V p,V q,float width,C c) {
  r.DrawEffectStreak(p,q,width,c);
  r.DrawEffectStreak(p,q,width*.27f,{1,.94f,.8f,c.w});
}

// A short molten fracture followed by separate jets and ballistic cinders.
// Keep the bright material below the target plate.
inline void Ember(Renderer& r,V p,float t) {
  const float f=1-t,d=1-f*f*f*f;
  const C lava{1,.16f,.025f,.73f*f},brass{1,.49f,.095f,.58f*f};
  if(t<.36f)r.DrawEffectGlow(Orbit(p,0,0,.73f),2.24f,{1,.27f,.06f,.43f*(1-t/.36f)});
  for(int i=0;i<9;++i) {
    const float a=circle*i/9.f+.13f*std::sin(i*13.f),reach=d*(2.08f+.48f*std::sin(i*71.f));
    const auto mid=Floor(p,a+.17f,reach*.52f),end=Floor(p,a,reach);
    Filament(r,Floor(p,a,reach*.13f),mid,.126f,lava);
    Filament(r,mid,end,.076f,lava);
    const float rise=std::sin(3.14159265f*t);
    const auto jet=Orbit(end,a,-.22f*t,.15f+rise*.33f);
    r.DrawEffectSprite(Art::Flame,jet,.40f*f+.16f,.86f*rise+.47f,-.33f*std::cos(a),brass);
    r.DrawEffectSprite(Art::Sparks,Orbit(end,a,t*.6f,t*f*(4.f+3.f*std::cos(i*36.f))),
                       .48f,.73f,a+4*t,brass);
  }
}

// Draw one main channel, then two shorter forks. The fork positions stay
// fixed between strikes so an uncapped frame rate cannot change their shape.
inline void Arc(Renderer& r,V a,V b,float seed,float width,float alpha,float lift) {
  auto last=a;
  for(int i=1;i<=15;++i) {
    const float u=i/15.f,env=u*(1-u)*4,phase=i*19.f+seed;
    const V p{a.x+(b.x-a.x)*u+env*.25f*std::sin(phase*1.71f),
      a.y+(b.y-a.y)*u+env*(lift+.19f*std::cos(phase*2.77f)),
      a.z+(b.z-a.z)*u+env*.29f*std::sin(phase*3.14f)};
    Filament(r,last,p,width,{.16f,.63f,1,alpha});
    if(i==6 || i==10) {
      const auto fork=Orbit(p,phase,.47f,-.26f);
      r.DrawEffectStreak(p,fork,width*.41f,{.55f,.85f,1,alpha});
      r.DrawEffectStreak(fork,Orbit(fork,phase-.81f,.31f,-.54f),width*.21f,{.55f,.85f,1,alpha});
    }
    last=p;
  }
}
inline void Storm(Renderer& r,V start,V p,float t) {
  const float f=1-t;
  const V strike=Orbit(p,0,0,.86f);
  const float second=t>.23f?1.f:0.f;
  if(t<.63f) {
    Arc(r,Orbit(start,0,0,.4f),strike,2+second,.119f,f,1.14f);
    Arc(r,Orbit(p,1.7f,.96f,5.9f),strike,9+second,.218f,f,0);
    r.DrawEffectGlow(strike,2.23f,{.16f,.49f,1,.69f*f});
  }
  for(int i=0;i<10;++i) {
    const float a=circle*i/10;
    const auto tip=Orbit(p,a,.38f+1.5f*t,4.5f*f*t);
    r.DrawEffectStreak(Orbit(tip,a,-.41f,.44f*t),tip,.081f,{.48f,.83f,1,f});
    r.DrawEffectSprite(Art::Ice,tip,.31f,.55f,a+3*t,{.54f,.88f,1,.78f*f});
  }
}

inline void Ward(Renderer& r,V p,float time,float force) {
  for(int i=0;i<8;++i) {
    const float a=circle*i/8.f+.84f*time;
    const float radius=.78f+.19f*force;
    const auto left=Orbit(p,a-.33f,radius,1.18f),right=Orbit(p,a+.33f,radius,1.18f);
    const auto top=Orbit(p,a,radius,1.44f),low=Orbit(p,a,radius,.46f-.29f*force);
    r.DrawEffectRibbon(left,top,right,low,{1,.54f,.16f,.056f+.15f*force});
    const C edge{1,.73f,.28f,.29f+.62f*force};
    r.DrawEffectStreak(left,top,.042f,edge);
    r.DrawEffectStreak(top,right,.042f,edge);
    r.DrawEffectStreak(low,left,.027f,edge);
    r.DrawEffectStreak(low,right,.027f,edge);
    if(force>.07f)r.DrawEffectSprite(Art::Sparks,top,.36f,.84f,a,edge);
  }
}
inline void Reprisal(Renderer& r,V from,V to,float t) {
  const float f=1-t;
  for(int j=0;j<3;++j) {
    auto last=Orbit(from,0,0,.94f);
    for(int i=1;i<=15;++i) {
      const float u=i/15.f,env=4*u*(1-u);
      V centre{from.x+(to.x-from.x)*u,from.y+(to.y-from.y)*u+1+env*.45f,from.z+(to.z-from.z)*u};
      const auto p=Orbit(centre,2.094395f*j+u*7+t*4,env*.45f,env*.49f*std::sin(j*2.094395f+7*u+4*t));
      r.DrawEffectStreak(last,p,.07f,{1,.67f,.13f,f*f});
      last=p;
    }
  }
  r.DrawEffectGlow(Orbit(to,0,0,1.1f),2.4f,{1,.73f,.19f,.53f*f});
  for(int i=0;i<8;++i) {
    const float a=circle*i/8.f;
    Filament(r,Orbit(to,a,t,.22f),Orbit(to,a,1.45f*t+.22f,2.55f*f),.1f,{1,.61f,.18f,f});
  }
}

using I=rpg::Invocation;
// Each segment follows ground height. The outer ring always marks the true
// radius, including while an inner wave or countdown moves through it.
inline void Seal(Renderer& r,V p,float radius,float angle,C colour,float width,bool broken) {
  for(int i=0;i<48;++i) {
    if(broken && i%6==5)continue;
    const float a=angle+circle*i/48;
    r.DrawEffectStreak(Floor(p,a,radius),Floor(p,a+circle/48,radius),width,colour);
  }
}

// Preview the current footprint without a damaging flash. Only the next
// Storm link is predicted. The next pulse checks cover and range again.
inline void Preview(Renderer& r,rpg::Vec2 hero,rpg::Rune key,const rpg::RuneAim& aim,float time) {
  const C tint=key==rpg::Rune::Ember?C{1,.49f,.14f,.78f}:
    key==rpg::Rune::Storm?C{.22f,.79f,1,.83f}:C{1,.85f,.32f,.78f};
  const auto p=At(aim.centre,.08f);
  if(key!=rpg::Rune::Storm) {
    const float radius=key==rpg::Rune::Ember?I::blast:I::halo;
    Seal(r,p,radius,time*.24f,tint,.049f,true);
    for(int i=0;i<6;++i) {
      const float a=i*circle/6.f+.24f*time;
      for(float side:{-1.f,1.f})
        r.DrawEffectStreak(Floor(p,a+side*.069f,radius-.12f),Floor(p,a,radius-.45f),.047f,tint);
    }
  }
  V previous=At(hero,1);
  for(int i=0;i<std::min(aim.targets,int(aim.marks.size()));++i) {
    const auto mark=At(aim.marks[i],.88f);
    Seal(r,mark,.62f,-time*.74f,tint,.06f,true);
    if(key!=rpg::Rune::Storm)continue;
    const auto along=[&](float u){return V{previous.x+(mark.x-previous.x)*u,
      previous.y+(mark.y-previous.y)*u+2.4f*u*(1-u),previous.z+(mark.z-previous.z)*u};};
    for(int j=0;j<12;++j) {
      const float t=(j+std::fmod(time*6,1.f))/12;
      r.DrawEffectStreak(along(t),along(std::min(1.f,t+.039f)),.058f,tint);
    }
    previous=mark;
  }
}

inline void Skyfall(Renderer& r,const I& call) {
  const auto p=At(call.centre,.06f);
  if(call.pending) {
    const float u=1-call.next/I::fall;
    const float drop=1-u*u;
    const V core=Orbit(p,.64f,drop*3.8f,.32f+drop*8.8f);
    Seal(r,p,I::blast,u,{1,.49f,.095f,.83f},.082f,true);
    Seal(r,p,I::blast*(1-u),0,{1,.29f,.06f,.68f},.065f,false);
    for(int i=0;i<8;++i) {
      const float a=circle*i/8.f+u;
      const auto tip=Floor(p,a,I::blast-.52f);
      for(float sign:{-1.f,1.f})Filament(r,tip,Floor(p,a+sign*.081f,I::blast),.071f,{1,.46f,.1f,.85f});
      // Bent streaks wrap a moving core and thin toward the upper end.
      auto last=core;
      for(int j=1;j<=9;++j) {
        const float v=j/9.f;
        const auto axis=Orbit(core,.64f,v*1.85f,v*4.4f);
        const auto end=Orbit(axis,a+2.9f*v-6*u,.37f+.59f*v,0);
        r.DrawEffectStreak(last,end,.27f*(1-v)+.032f,{1,.19f+.52f*(1-v),.04f,(1-v)*.86f});
        last=end;
      }
    }
    r.DrawEffectGlow(core,2.53f,{1,.32f,.027f,.93f});
    r.DrawEffectSprite(Art::Flame,core,1.5f,1.83f,-.32f+u*.23f,{1,.86f,.45f,.99f});
    r.AddCombatLight(core,6.2f,{1,.35f,.05f},5.6f);
    return;
  }
  const float t=call.hits[0].age/I::linger,f=1-t;
  const float front=I::blast*(1-f*f*f*f);
  r.AddCombatLight(Orbit(p,0,0,.97f),6.8f,{1,.27f,.034f},6*f*f);
  r.DrawEffectGlow(Orbit(p,0,0,.72f),2.7f,{1,.42f,.09f,.41f*f*f});
  Seal(r,p,front,0,{1,.35f,.035f,f},.16f*f+.03f,false);
  for(int j=0;j<16;++j) {
    const float a=j*circle/16+.06f*std::sin(j*42.f);
    const float reach=front*(.84f+.16f*std::cos(j*12.5f+j));
    const auto foot=Floor(p,a,reach);
    const auto crack=Floor(p,a+.19f,reach*.53f);
    Filament(r,Floor(p,a,.15f),crack,.123f,{1,.28f,.05f,f*.85f});
    Filament(r,crack,foot,.064f,{1,.11f,.024f,f*.88f});
    const float height=(.39f+1.75f*f)*(.73f+.27f*std::sin(8.73f*j));
    const auto top=Orbit(foot,a,.32f*t,height*.49f);
    r.DrawEffectSprite(Art::Flame,top,.46f+.28f*f,height,-.27f*std::cos(a),{1,.34f,.07f,f*.7f});
    const float launch=8.f+3.f*std::sin(j*33.f);
    auto spark=[&](float u){return Orbit(p,a,3.9f*u,.18f+launch*u*(1-u));};
    Filament(r,spark(std::max(0.f,t-.069f)),spark(t),.045f,{1,.57f,.12f,f});
    if(j%2==0)r.DrawEffectSprite(Art::Smoke,Orbit(foot,a,.4f*t,.42f+t),1.43f+t,1.55f+t,a+.46f*t,{.37f,.23f,.17f,t*f*.66f});
  }
}

inline void Current(Renderer& r,const I& call) {
  for(int i=0;i<call.count;++i) {
    const auto& hit=call.hits[i];
    const float t=hit.age/.54f;
    if(t>=1)continue;
    const float f=1-t;
    const V p=At(hit.to,.92f);
    auto src=At(hit.from,1.08f);
    if(i && call.hits[i-1].actor==hit.actor)src=Orbit(p,2.4f*i,1.54f,4.63f);
    if(t<.72f) {
      const float fork=i*3.f+(t<.23f?0.f:1.f);
      Arc(r,src,p,fork,.174f,f,1.4f);
      Arc(r,Orbit(p,i*1.7f+.9f,1.96f,6.41f),p,11+fork,.208f,f,0);
    }
    r.AddCombatLight(p,4.9f,{.078f,.46f,1},5.9f*f*f);
    r.DrawEffectGlow(p,2.4f,{.11f,.56f,1,.72f*f});
    for(int k=0;k<12;++k) {
      const float a=circle*k/12.f+t*1.25f;
      const auto joint=Orbit(p,a,f*.43f+t,.69f*std::cos(3*a));
      const auto tip=Floor(p,a+.3f,.7f+1.6f*t);
      Filament(r,p,joint,.082f,{.34f,.91f,1,f});
      Filament(r,joint,tip,.064f,{.14f,.52f,1,f*.79f});
    }
  }
}

inline void Vigil(Renderer& r,const I& call,float time) {
  const auto p=At(call.centre,.05f);
  const float t=call.count?call.hits[call.count-1].age/I::linger:1.f;
  const float tail=1-t,fade=call.pending?1.f:tail;
  const float phase=.32f*time;
  const C edge{1,.76f,.28f,fade*.76f};
  Seal(r,p,I::halo,0,edge,.067f,false);
  Seal(r,p,I::halo-.21f,phase,edge,.043f,true);
  if(call.pending && call.count) {
    const float charged=1-call.next/I::beat;
    for(int k=0;k<8;++k) {
      const float a=k*circle/8+phase;
      const auto tip=Floor(p,a,.29f+2.66f*charged);
      const auto start=Floor(p,a,.12f+2.45f*charged);
      Filament(r,start,tip,.081f,{1,.94f,.56f,.9f});
      r.DrawEffectGlow(tip,.28f,{1,.79f,.23f,.51f});
    }
  }
  if(tail>0)Seal(r,p,.19f+3.f*(1-tail*tail),0,{1,.93f,.54f,tail},.19f*tail+.044f,false);
  r.AddCombatLight(Orbit(p,0,0,1.32f),4.52f,{1,.71f,.23f},fade*(.73f+3.94f*tail));
  // Eight lancet arches: open centre and translucent ribs leave hostile
  // telegraphs visible through the sanctuary.
  for(int i=0;i<8;++i) {
    const float a=i*circle/8+phase;
    const float rise=.51f+tail*1.32f;
    auto crown=Floor(p,a,I::halo-.14f);crown.y+=rise;
    for(float sign:{-1.f,1.f}) {
      const auto foot=Floor(p,a+.34f*sign,I::halo-.19f);
      auto curve=Floor(p,a+.25f*sign,I::halo-.16f);curve.y+=rise*.67f;
      r.DrawEffectRibbon(foot,curve,crown,Floor(p,a,I::halo-.14f),{1,.63f,.13f,.057f*fade+.064f*tail});
      r.DrawEffectStreak(foot,curve,.049f,edge);
      r.DrawEffectStreak(curve,crown,.054f,edge);
    }
    r.DrawEffectGlow(crown,.57f,{1,.82f,.33f,fade*.52f});
    if(tail>0) {
      const auto start=Floor(p,a,2.42f*tail+.34f);
      const auto end=Orbit(start,a,0,2.8f*t);
      Filament(r,end,Orbit(end,a,0,.41f*tail),.054f,{1,.85f,.38f,tail});
      r.DrawEffectSprite(Art::Sparks,end,.44f,.69f,a,{1,.87f,.39f,tail*.66f});
    }
  }
}

inline void Draw(Renderer& r,const presentation::PlayerFrame& player,const rpg::RuneState& rune,float time) {
  if(rune.kind==rpg::Rune::None || player.health<=0)return;
  const V p{player.position.x,player.worldHeight,player.position.z};
  if(rune.call.Visible()) {
    if(rune.kind==rpg::Rune::Ember)Skyfall(r,rune.call);
    else if(rune.kind==rpg::Rune::Storm)Current(r,rune.call);
    else Vigil(r,rune.call,time);
  }
  const float strength=rune.glow/rpg::RuneState::lifetime;
  if(rune.ward || (strength>0 && (rune.flash==Flash::Raised || rune.flash==Flash::Caught)))
    Ward(r,p,time,strength);
  if(rune.kind==rpg::Rune::Storm && rune.charges) {
    const auto origin=At(rune.start,0);
    const bool primed=rune.Distance(player.position)>=rpg::RuneState::stride;
    for(int i=0;i<12;++i) {
      const float a=i*circle/12;
      const float d=primed?.49f:rpg::RuneState::stride;
      const auto base=primed?p:origin;
      r.DrawEffectStreak(Floor(base,a,d),Floor(base,a+.17f,d),.066f,{.17f,.72f,1,primed?.89f:.44f});
    }
  }
  if(rune.kind==rpg::Rune::Ember && rune.charges)for(int i=0;i<rune.charges;++i) {
    const auto ember=Orbit(p,time*3.4f+i*3.14159f,.62f,.76f+.11f*std::sin(6*time));
    r.DrawEffectGlow(ember,.45f,{1,.28f,.02f,.54f});
    r.DrawEffectSprite(Art::Flame,ember,.25f,.38f,.2f,{1,.57f,.21f,.94f});
  }
  if(!strength)return;
  const float t=1-strength;
  const auto to=At(rune.impact,.055f);
  if(rune.flash==Flash::Ember)Ember(r,to,t);
  if(rune.flash==Flash::Storm)Storm(r,At(rune.source,0),to,t);
  if(rune.flash==Flash::Return)Reprisal(r,At(rune.source,0),to,t);
}
}
