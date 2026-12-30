#pragma once
#include "game/LastVigilView.h"
#include "game/IronBell.h"
#include "game/TrialReview.h"

namespace ironview {
using namespace northview;
using B=rpg::IronBell;
using Beat=B::Beat;
using E=Renderer::EffectArt;
using P=rpg::Vec2;
constexpr float circle=6.2831853f;
constexpr C copper{1,.57f,.19f,.83f},white{1,.88f,.63f,.89f},red{1,.105f,.025f,.98f},
  aqua{.12f,.97f,.81f,.96f},violet{.76f,.37f,1,.93f};
inline P Radial(P p,float a,float d) {return {p.x+d*std::cos(a),p.z+d*std::sin(a)};}
inline V At(P p,float h=.087f){return Offset(Ground(p),0,h,0);}

// Ground geometry, rather than a camera-facing disc. Use the gameplay
// radius for the outer edge even over the sloping side of the hearth.
inline void Band(Renderer& r,P p,float radius,float width,C color,float fill,float spin=0,bool teeth=false,int segments=0) {
  if(radius<.035f)return;
  const float inner=std::max(.006f,radius-width);
  const int n=segments?segments:radius>4.f?80:40;
  const C wash{color.x,color.y,color.z,fill};
  for(int i=0;i<n;++i) {
    const float a=spin+circle*i/n,b=spin+circle*(i+1)/n;
    const auto x=At(Radial(p,a,radius)),y=At(Radial(p,b,radius));
    r.DrawEffectRibbon(At(Radial(p,a,inner)),x,y,At(Radial(p,b,inner)),wash);
    r.DrawEffectStreak(x,y,.087f,color);
    if(teeth && i%4==0) {
      const auto tip=At(Radial(p,a,radius-.33f),.115f);
      for(float sign:{-1.f,1.f})r.DrawEffectStreak(At(Radial(p,a+sign*.17f/radius,radius-.05f)),tip,.061f,color);
    }
  }
}

inline void Towers(Renderer& r,const B& b,float time) {
  // Three bells outside the playable disc. Each sounds as its wave begins.
  for(int i=0;i<3;++i) {
    const float yaw=(i-1)*.88f;
    const auto foot=Ground(Radial(B::centre,circle*.25f-yaw,11.45f));
    auto at=[&](float x,float h,float z=0.f){return Offset(foot,std::cos(yaw)*x+std::sin(yaw)*z,h,z*std::cos(yaw)-std::sin(yaw)*x);};
    const auto tone=i+1<b.wave?aqua:i+1==b.wave?copper:C{.26f,.21f,.17f,.6f};
    const float age=b.beat==Beat::Waiting?b.elapsed:6.f;
    const float swing=b.wave==i+1?.48f*std::exp(-1.5f*age)*std::sin(7.f*age):0.f;
    for(float d:{-1.f,1.f}) {
      r.DrawMesh(M::Box,at(d*1.41f,2),{.31f,4.6f,.32f},oak,S::Wood,yaw);
      r.DrawSegment(at(d*1.41f,2.9f),at(d*.52f,4),.18f,.18f,oak,S::Wood);
      for(float h:{.45f,2.95f,4.12f})r.DrawMesh(M::Box,at(d*1.41f,h),{.38f,.17f,.39f},bronze,S::ForgedSteel,yaw);
      r.DrawSegment(at(d*1.41f,-.45f),at(d*1.41f,1),.74f,.51f,iron,S::WornMetal);
      Lantern(r,at(d*1.41f,2.71f,-.32f),.1f*std::sin(time*2+i),time,i+1==b.wave);
    }
    r.DrawMesh(M::Box,at(0,4),{3.55f,.26f,.36f},oak,S::Wood,yaw);
    const auto bell=at(1.2f*std::sin(swing),4-1.2f*std::cos(swing));
    r.DrawMesh(M::WatchBell,bell,{2.1f,2.1f,2.1f},bronze,S::WornMetal,yaw,0,visual::ShadowMode::Cast,swing);
    const auto clapper=at(2.53f*std::sin(.84f*swing),4-2.53f*std::cos(.84f*swing));
    r.DrawSegment(bell,clapper,.066f,.06f,iron,S::Metal);
    r.DrawMesh(M::Sphere,clapper,{.24f,.24f,.24f},tone,S::Glow);
    r.DrawEffectGlow(clapper,1.34f,tone);
  }
  for(int j=0;j<8;++j) {
    const float a=circle*(j+.5f)/8.f;
    const auto base=Ground(Radial(B::centre,a,10.3f));
    vigilview::Brazier(r,base,3,time+j*.41f,b.wave==3,.83f);
  }
}

inline void Lane(Renderer& r,const B& b,float time) {
  const bool burst=b.beat==Beat::Aftershock;
  const float fade=burst?std::max(0.f,1.f-b.Fraction()):0.f;
  const bool tracing=b.beat==Beat::Aim;
  const int aligned=b.Peal()?0:b.Aligned();
  if(!b.Warning() && !burst)return;
  if(burst)for(int i=b.echo?-1:0;i<=1;++i)
    r.AddCombatLight(At(b.BeamAt(i*5.f),1.16f),4.7f,{.88f,.19f,.52f},3.3f*fade*fade);
  const float from=b.echo?-B::boundary:0.f;
  const float length=B::boundary-from;
  const auto tone=tracing?(aligned?aqua:copper):burst?violet:red;
  const auto at=[&](float d,float s,float h=.112f){return At(b.BeamAt(d,s),h);};
  const float opacity=burst?fade:1.f;
  const C rail{tone.x,tone.y,tone.z,opacity};
  const C fill{tone.x,tone.y,tone.z,opacity*(tracing?.14f:.34f)};
  const int steps=b.Peal()?16:b.echo?24:12;
  for(int i=0;i<steps;++i) {
    const float a=from+length*i/steps,z=from+length*(i+1)/steps;
    r.DrawEffectRibbon(at(a,-B::lane),at(a,B::lane),at(z,B::lane),at(z,-B::lane),fill);
    for(float side:{-B::lane,B::lane})
      r.DrawEffectStreak(at(a,side),at(z,side),.089f,rail);
    if(i%4==2 && !burst)for(float side:{-1.f,1.f})
      r.DrawEffectStreak(at(a,side*.49f),at(z,0),.083f,rail);
    if(burst) {
      const float h=1.26f+.14f*std::sin(17*time+3*i);
      const float fork=.28f*std::sin(2.37f*i+time*19.f);
      const float next=.28f*std::sin(2.37f*(i+1)+time*19.f);
      r.DrawEffectStreak(at(a,fork,h),at(z,next,h),.19f*fade,{.88f,.18f,.79f,.81f*fade});
      r.DrawEffectStreak(at(a,0,1.25f),at(z,0,1.25f),.12f*fade,{.56f,.82f,1.f,fade});
      if(i%4==0)r.DrawEffectGlow(at(a,0,1.25f),.87f*fade,{.5f,.29f,.91f,.71f*fade});
    }
  }
  if(!burst) {
    const float edge=from+length*b.Fraction();
    r.DrawEffectStreak(at(edge,-B::lane),at(edge,B::lane),.12f,white);
    r.DrawEffectStreak(at(from,0,1.27f),at(B::boundary,0,1.27f),tracing?.042f:.083f,rail);
  }
}

// Additional lanes share the first lane's lock and the same floor impact.
// Use ground-following strips to leave the player silhouette readable.
inline void Crossfire(Renderer& r,const B& b) {
  if(!b.Crossfire())return;
  if(b.Breached() && !b.phaseBroken) {
    const float life=std::clamp(1-b.AnswerAge()/B::breaches[b.round],0.f,1.f);
    const auto tip=[](float f){return At(Radial(B::centre,circle*(f-.25f),1.75f),.14f);};
    for(int j=0;j<32 && j<32*life;++j)
      r.DrawEffectStreak(tip(j/32.f),tip(std::min(life,(j+1)/32.f)),.125f,aqua);
    r.DrawEffectGlow(tip(life),.58f,white);
  }
  const bool burst=b.beat==Beat::Aftershock;
  if(!b.Warning() && !burst)return;
  const float fade=burst?1-b.Fraction():1;
  const auto hue=b.beat==Beat::Aim?copper:burst?violet:red;
  for(int j=1;j<b.Lanes();++j) {
    const auto at=[&](float d,float w,float h=.12f){return At(b.BeamAt(d,w,j),h);};
    const C edge{hue.x,hue.y,hue.z,fade};
    const C body{hue.x,hue.y,hue.z,(b.beat==Beat::Aim?.13f:.33f)*fade};
    for(int k=0;k<12;++k) {
      const float d=B::boundary*(k/6.f-1),end=B::boundary*((k+1)/6.f-1);
      r.DrawEffectRibbon(at(d,-B::lane),at(d,B::lane),at(end,B::lane),at(end,-B::lane),body);
      for(float side:{-B::lane,B::lane})r.DrawEffectStreak(at(d,side),at(end,side),.094f,edge);
      if(burst) {
        const float h=.25f+1.5f*std::sin(3.14159f*b.Fraction());
        r.DrawEffectStreak(at(d,0,h),at(end,0,h),.17f*fade,edge);
        if(k%3==0)r.DrawEffectGlow(at(d,0,h),.87f*fade,edge);
      }
    }
    if(!burst) {
      for(float sign:{-1.f,1.f}) {
        const float d=B::boundary*sign;
        const float h=.4f+1.6f*b.Fraction();
        r.DrawEffectStreak(at(d,0),at(d,0,h),.14f,edge);
        r.DrawEffectGlow(at(d,0,h),.71f,edge);
        r.DrawEffectStreak(at(d,0,1.05f),at(0,0,1.05f),.055f,edge);
      }
    }
  }
}

inline void Inlays(Renderer& r) {
  // Dull metal inlays catch the light between the three crystal mounts.
  // Their spokes stop short of the centre, leaving enemy casts unobstructed.
  r.AddCombatLight(At(B::centre,3.7f),10.7f,{.54f,.72f,1.f},2.f);
  for(int j=0;j<60;++j) {
    const float a=j*circle/60-circle*.25f;
    const auto floor=[&](float angle,float radius){return At(Radial(B::centre,angle,radius),.028f);};
    // Permanent inlays use solid instances. The transient effect buffer
    // must remain available for hostile lanes and player abilities.
    for(float radius:{2.09f,4.28f,6.57f}) {
      const auto mid=At(Radial(B::centre,a+circle/120,radius),.018f);
      r.DrawMesh(M::Box,mid,{.049f,.023f,radius*.101f},
        j%5?C{.14f,.099f,.052f,1}:C{.29f,.19f,.088f,1},S::Glow,-a-circle/120,0,visual::ShadowMode::None);
    }
    if(j%5)continue;
    const float reach=j%20?5.54f:4.69f;
    for(float sign:{-1.f,1.f}) {
      const auto knee=floor(a+.11f*sign,5.5f);
      r.DrawSegment(floor(a,4.34f),knee,.056f,.039f,bronze,S::ForgedSteel);
      r.DrawSegment(knee,floor(a,6.48f),.039f,.056f,bronze,S::ForgedSteel);
      r.DrawSegment(floor(a+.06f*sign,4.34f),floor(a,reach),.037f,.016f,bronze,S::WornMetal);
    }
  }
}

// The tuning fork below each floating crystal remains after it shatters.
// Its two prongs mark the socket that will sound again in the finale.
inline void Choir(Renderer& r,const B& b,float time) {
  const bool show=b.wave==3;
  const bool burst=b.beat==Beat::Aftershock;
  const float fade=burst?std::max(0.f,1.f-b.Fraction()):0.f;
  const int aligned=b.Aligned();
  Inlays(r);
  for(int i=0;i<3;++i) {
    const auto p=B::Prism(i);
    const bool live=(b.plates&(1<<i))!=0;
    const bool ready=live && (aligned&(1<<i)) && b.Warning();
    const bool sounding=b.beat==Beat::Echo && i==b.cycle%3;
    const auto tone=sounding?red:ready?aqua:live?violet:copper;
    const float yaw=i*circle/3;
    const auto base=At(p,.02f);
    // Recessed sockets are passable. No invisible colliders in the lane.
    r.DrawSegment(Offset(base,0,-.28f,0),Offset(base,0,.04f,0),.85f,.7f,iron,S::WornMetal);
    if(!b.Rehearsing() || live || sounding)
      Band(r,p,ready?.98f:.71f,.12f,tone,ready?.33f:.1f,yaw,ready,24);
    if(!show)continue;
    for(float sign:{-1.f,1.f}) {
      const auto a=At(Radial(p,yaw,.33f*sign),.11f);
      const auto m=At(Radial(p,yaw,.58f*sign),.54f);
      const auto tip=At(Radial(p,yaw,.51f*sign),.96f);
      r.DrawSegment(a,m,.145f,.098f,bronze,S::ForgedSteel);
      r.DrawSegment(m,tip,.098f,.024f,bronze,S::ForgedSteel);
      if(live || sounding)r.DrawEffectStreak(m,tip,.067f,tone);
    }
    if(b.broken&(1<<i)) {
      r.AddCombatLight(At(p,1.3f),4.25f,{.15f,.64f,1.f},4.15f*fade*fade);
      const float u=1.f-fade;
      for(int j=0;j<18;++j) {
        const float a=j*2.4f;
        const auto chip=At(Radial(p,a,u*(1.f+j%5*.37f)),.11f+fade*(1.34f+u*(j%7+1)));
        r.DrawEffectStreak(chip,Offset(chip,.32f*std::cos(a)*fade,.33f*fade,.32f*std::sin(a)*fade),.11f*fade,j%2?white:aqua);
      }
      Band(r,p,.75f+2.f*u,.27f,{.33f,1,1,fade},fade*.21f,0,false,28);
    }
    if(sounding)r.DrawEffectGlow(At(p,1.2f),2.1f,red);
    if(!live)continue;
    const float h=1.43f+.12f*std::sin(time*2.9f+i);
    const auto top=At(p,h+.88f),point=At(p,h-.81f);
    const C glass{tone.x,tone.y,tone.z,.36f};
    for(int j=0;j<6;++j) {
      const float a=j*circle/6+time*.84f;
      const auto left=At(Radial(p,a,.34f),h),right=At(Radial(p,a+circle/6,.34f),h);
      r.DrawEffectRibbon(point,left,top,right,glass);
      r.DrawEffectStreak(point,left,.054f,tone);
      r.DrawEffectStreak(left,top,.057f,j%2?tone:white);
    }
    r.DrawEffectGlow(At(p,h),ready?1.21f:.96f,{tone.x,tone.y,tone.z,.65f});
    if(ready) {
      r.AddCombatLight(At(p,h),3.65f,{.08f,.95f,.77f},1.5f+.28f*std::sin(6*time));
      r.DrawEffectStreak(top,At(p,h+2.38f),.09f,{.12f,.92f,.82f,.72f});
      for(float d:{-1.f,1.f})r.DrawEffectStreak(At(Radial(p,yaw,.37f*d),h+1.73f),At(p,h+1.29f),.1f,white);
    }
  }
  if(!show)return;
  if(b.plates) {
    for(int j=0;j<3;++j) {
      const float a=j*circle/3+time*1.8f;
      const auto p=At(Radial(B::centre,a,.97f),1.f+.3f*std::sin(time*3+j));
      r.DrawEffectStreak(p,At(B::centre,2.63f),.05f,violet);
      r.DrawEffectGlow(p,.42f,violet);
    }
    Band(r,B::centre,1.24f,.22f,violet,.23f,-time,true,28);
  }
  Lane(r,b,time);
}

// Armour is tethered to the actual duellist. On a clean response the
// bronze vanes shear off, exposing the enemy's silhouette during the stun.
inline void Vanes(Renderer& r,const B& b,P p,float time) {
  if(!b.plates && b.flash<=0)return;
  const float u=b.plates?0.f:1.f-b.flash/.85f;
  const float d=.91f+2.1f*u;
  const C base=b.success?aqua:b.wave==3?violet:copper;
  const C line{base.x,base.y,base.z,.87f*(1-u)};
  const C glass{base.x,base.y,base.z,.19f*(1-u)};
  for(int i=0;i<6;++i) {
    const float a=i*circle/6+.75f*time;
    const float h=1.12f+.16f*std::sin(time*3+i)+u*(3.5f-4.5f*u);
    const auto left=At(Radial(p,a-.37f,d),h),right=At(Radial(p,a+.37f,d),h);
    const auto top=At(Radial(p,a,d),h+.66f),tip=At(Radial(p,a,d+.12f),h-.81f);
    r.DrawEffectRibbon(left,top,right,tip,glass);
    r.DrawEffectStreak(left,top,.064f,line);
    r.DrawEffectStreak(top,right,.064f,line);
    r.DrawEffectStreak(tip,At(Radial(p,a,d+.1f),h-.15f),.05f,line);
    r.DrawEffectGlow(top,.32f,line);
  }
  if(!b.plates) {
    Band(r,p,d,.24f,line,.24f*(1-u),time,false,32);
    r.AddCombatLight(At(p,1.4f),4.8f,{.2f,1.f,.74f},3.f*(1-u));
  }
}

// Personal coaching uses the same locked normal, release clock and hit
// window as the encounter. The centre of each floor mark remains open.
inline void Cadence(Renderer& r,const B& b,P hero,P foe) {
  if(b.Answering()) {
    const float remaining=b.AnswerLeft()/B::replies[b.round];
    const auto ring=[&](float t){return At(Radial(foe,-circle*(.25f+t),1.47f),.19f);};
    for(int i=0;i<36 && i<36*remaining;++i)
      r.DrawEffectStreak(ring(i/36.f),ring(std::min(remaining,(i+1)/36.f)),.116f,aqua);
    r.DrawEffectGlow(ring(remaining),.52f,white);
    return;
  }
  if(b.beat!=Beat::Echo)return;
  if(b.InBeam(hero)) {
    // The first round teaches both exits. In the next two the player
    // reads the beam itself. Pull tips inwards at the edge of the arena.
    if(b.round)return;
    const float d=(hero.x-B::centre.x)*b.axis.x+(hero.z-B::centre.z)*b.axis.z;
    const float along=std::clamp(d,1.f-B::boundary,B::boundary-1.f);
    for(float sign:{-1.f,1.f})for(int i=0;i<2;++i) {
      const float width=B::lane+.72f-.48f*i+.13f*std::sin(10*b.elapsed);
      const auto tip=At(b.BeamAt(along,width*sign),.25f);
      for(float end:{-1.f,1.f})
        r.DrawEffectStreak(At(b.BeamAt(along+end*.37f,(width-.34f)*sign),.25f),tip,.12f,aqua);
    }
    return;
  }
  const float until=b.Remaining()-B::cueLead;
  const float progress=std::clamp(-until/B::cueLead,0.f,1.f);
  const float radius=.58f+.67f*std::max(0.f,until)/(b.duration-B::cueLead);
  const auto color=until>0?aqua:white;
  for(int i=0;i<8;++i) {
    const float a=circle*i/8+.42f*b.elapsed;
    const auto p=Radial(hero,a,radius);
    r.DrawEffectStreak(At(Radial(hero,a-.23f,radius),.14f),At(p,.14f),.095f,color);
    if(until<=0) {
      const float h=.16f+.72f*progress;
      const auto tip=At(p,h);
      r.DrawEffectStreak(At(p,std::max(.14f,h-.28f)),tip,.083f,color);
      r.DrawEffectGlow(tip,.23f,color);
    }
  }
}

// Pale stakes mark the impact axes throughout the sweep. The copper
// perimeter stays visible even when the outer floor is burning.
inline void Storm(Renderer& r,const B& b,float time) {
  const bool release=b.beat==Beat::Aftershock;
  if(!b.Warning() && !release)return;
  const float fade=release?std::clamp(1-b.Fraction(),0.f,1.f):1.f;
  const float turn=b.beat==Beat::Echo?std::max(0.f,1-b.elapsed/B::turnTime):0.f;
  if(b.round) {
    const bool inside=b.round==1;
    const float radius=inside?B::innerLimit:B::outerLimit;
    const float farSide=inside?B::boundary:.35f;
    const int slices=release?28:44;
    const float pulse=.5f+.5f*std::sin(time*6.f);
    const C fire{1.f,.20f,.052f,(.20f+.055f*pulse)*fade};
    const C rim{1,.77f,.23f,fade};
    for(int i=0;i<slices;++i) {
      const float u=circle*i/slices,v=circle*(i+1)/slices;
      const auto p=At(Radial(B::centre,u,radius),.135f),q=At(Radial(B::centre,v,radius),.135f);
      r.DrawEffectRibbon(p,q,At(Radial(B::centre,v,farSide)),At(Radial(B::centre,u,farSide)),fire);
      r.DrawEffectStreak(p,q,.115f,rim);
      if(!release && !(i%4)) {
        // Small chevrons on the safe side point across the border.
        const float sign=inside?-1.f:1.f;
        const auto point=At(Radial(B::centre,u,radius+sign*(.64f+.17f*pulse)),.16f);
        for(float side:{-.056f,.056f})
          r.DrawEffectStreak(point,At(Radial(B::centre,u+side,radius+.19f*sign),.16f),.104f,aqua);
      }
    }
  }
  if(b.beat==Beat::Aim)return;
  const auto movingAxis=b.MovingAxis();
  for(int i=0;i<b.Lanes();++i)for(float side:{-1.f,1.f}) {
    const auto tip=b.BeamAt(side*(B::boundary-.23f),0,i);
    if(turn>0) {
      const C preview{.76f,.49f,1,1};
      const auto dir=B::LaneAxis(movingAxis,b.Lanes(),i);
      const auto at=[&](float d,float h){return At({B::centre.x+side*dir.x*d,B::centre.z+side*dir.z*d},h);};
      const C blade{1,.73f,.24f,.94f};
      r.DrawEffectStreak(at(.9f,.22f),at(9.1f,.22f),.086f,blade);
      r.DrawEffectStreak(at(9.1f,.22f),at(9.1f,1.55f),.138f,blade);
      r.DrawEffectGlow(at(9.1f,1.55f),.62f,white);
      r.DrawEffectGlow(At(tip,.32f),1.f,preview);
      r.DrawEffectStreak(At(tip),At(tip,2.4f),.16f,preview);
    }
    if(release && b.elapsed>.32f)continue;
    // A forked lightning channel grounded at each final impact point.
    auto p=At(tip,.12f);
    const int seed=i*11+(side>0?9:1);
    const float strength=release?std::max(0.f,1-b.elapsed/.32f):.75f;
    const C arc{.51f,.79f,1,strength};
    for(int j=1;j<=5;++j) {
      const float a=j*2.71f+seed+std::floor(time*18.f)*1.17f;
      const auto q=At(Radial(tip,a,.16f*j),j*(release?1.44f:.56f));
      r.DrawEffectStreak(p,q,release?.16f:.065f,arc);p=q;
    }
  }
}

inline void Peal(Renderer& r,const B& b,P foe,P hero,float time) {
  if(b.Storm())Storm(r,b,time);
  Crossfire(r,b);
  if(b.wave==2 && (b.beat==Beat::Gather || b.beat==Beat::Surge)) {
    const bool moving=b.beat==Beat::Surge;
    const float radius=moving?b.Radius():.6f+.66f*b.Fraction();
    const C rim=moving?(b.crossed?copper:red):white;
    Band(r,B::centre,radius,.46f,rim,.36f,time*.32f,true,64);
    if(moving)Band(r,B::centre,radius-.37f,.11f,white,.2f,time,false,48);
    for(int i=0;i<32;++i) {
      const float a=circle*i/32;
      const auto p=Radial(B::centre,a,radius);
      const float h=moving?B::jumpClearance:.22f+1.55f*b.Fraction();
      r.DrawEffectStreak(At(p),At(p,h),.081f,rim);
      if(i%4==0)r.DrawEffectGlow(At(p,h),.42f,rim);
    }
  }
  if(b.wave==3 && (b.Warning() || b.beat==Beat::Aftershock)) {
    Lane(r,b,time);
    // The entire floor fires at once. A descending cage and a shadow
    // on the floor show the time to contact, never a false moving edge.
    const bool hit=b.beat==Beat::Aftershock;
    const float u=b.Fraction(),charge=b.beat==Beat::Aim?0.f:hit?1.f:u;
    const float fade=hit?1-u:1;
    const float h=B::jumpClearance+3.2f*(1-charge);
    const C glow{1,.49f+.38f*charge,.09f+.42f*charge,fade*(.32f+.61f*charge)};
    const int columns=b.Storm()?16:24;
    for(int i=0;i<columns;++i) {
      const float a=circle*i/columns;
      const auto rim=Radial(B::centre,a,B::boundary);
      const auto inside=Radial(B::centre,a,1.12f);
      r.DrawEffectStreak(At(rim),At(rim,h),.059f,glow);
      r.DrawEffectStreak(At(rim,h),At(Radial(B::centre,a+circle/columns,B::boundary),h),.102f,glow);
      if(i%3==0)r.DrawEffectGlow(At(rim,h),.77f,glow);
      if(!hit && charge<.01f)continue;
      if(!hit && i%2==0)r.DrawEffectStreak(At(inside,.08f),At(rim,.08f),.045f,glow);
      if(hit) {
        // Sheets of incandescent scale skim the stone. Their leading
        // edges scatter fragments with different velocities and lifetimes.
        const float seed=.5f+.5f*std::sin(42.6f*i+1.7f*b.cycle);
        const float twist=(seed-.5f)*.34f+.13f*u;
        const float end=6.65f+seed*1.53f+u*1.32f;
        const auto sheet=[&](float angle,float radius){return At(Radial(B::centre,angle,radius),h);};
        r.DrawEffectSurface(E::Flame,sheet(a-.19f,1.1f),sheet(a+twist-.16f,end),
          sheet(a+twist+.16f,end),sheet(a+.19f,1.1f),{1,.50f,.12f,.88f*fade*fade});
        const float release=1.35f+5.9f*seed;
        const auto ember=[&](float t) {
          const float rise=t*(1.6f+3.3f*seed)-4.9f*t*t;
          return At(Radial(B::centre,a+twist,release+t*(2.3f+.91f*std::cos(i*11.f))),.15f+rise);
        };
        if(u<(1.6f+3.3f*seed)/9.8f) {
          const auto p=ember(u);
          r.DrawEffectStreak(ember(std::max(0.f,u-.038f)),p,.052f,glow);
          r.DrawEffectGlow(p,.24f,glow);
        }
        if(i%2==0)r.DrawEffectSprite(E::Sparks,At(Radial(B::centre,a,release),.35f+.8f*u),
          1.29f+u,1.43f+u,6.28f*seed,{1,.63f,.27f,fade*fade});
      }
    }
    if(charge>0) {
      Band(r,B::centre,1.65f,.17f,glow,.25f*fade,time,false,28);
      r.AddCombatLight(At(B::centre,1.25f),8.5f,{1,.37f,.085f},charge*fade*(hit?4.1f:1.8f));
    }
  }
  Vanes(r,b,foe,time);
  if(b.Cadence())Cadence(r,b,hero,foe);
}

// Optional reference path is submitted after real attacks. Never take
// effect capacity away from a live warning or the player's cast.
inline void PracticeTrail(Renderer& r,const ui::TrialReview& review) {
  const auto& d=review.practice;
  const auto* tape=review.Current();
  if(!d.path || !tape || d.event>=tape->frames.size() || r.EffectVertices()+420>Renderer::maxEffectVertices)return;
  const auto& frames=tape->frames;
  const auto& target=frames[d.event];
  const float begin=frames[d.start].time,end=target.time;
  const auto point=[&](float at) {
    const auto i=tape->Index(at);
    const auto& a=frames[i];
    const auto& b=frames[std::min(i+1,d.event)];
    const float u=std::clamp((at-a.time)/std::max(.00001f,b.time-a.time),0.f,1.f);
    return P{a.player.x+u*(b.player.x-a.player.x),a.player.z+u*(b.player.z-a.player.z)};
  };
  const float now=std::min(end,begin+d.elapsed);
  constexpr C trail{.085f,.68f,1,.83f};
  for(int j=0;j<24;++j) {
    const float t=begin+(end-begin)*j/24;
    const auto a=point(t),b=point(begin+(end-begin)*(j+.79f)/24);
    if(B::Distance(a,b)>.012f)r.DrawEffectStreak(At(a,.145f),At(b,.145f),.105f,
      t<now?C{.04f,.34f,.84f,.48f}:trail);
  }
  const auto spot=target.player;
  for(int j=0;j<20;++j) {
    const float angle=circle*j/20;
    r.DrawEffectStreak(At(Radial(spot,angle,.50f),.13f),At(Radial(spot,angle+circle/20,.50f),.13f),.086f,copper);
    if(j%5==0)r.DrawEffectStreak(At(Radial(spot,angle,.67f),.13f),At(Radial(spot,angle,.36f),.13f),.078f,white);
  }
  const auto ghost=point(now);
  r.DrawEffectGlow(At(ghost,.22f),.72f,trail);
  r.DrawEffectStreak(At(ghost,.12f),At(ghost,.61f),.15f,trail);
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,const rpg::GateDrill& gate,float time) {
  const auto& b=gate.bell;
  if(!b.Active())return;
  const auto player=scene.Player().position;
  if(b.Choir() && !gate.Finished())Choir(r,b,time);
  if(b.Peal()) {
    Inlays(r);
    r.AddCombatLight(At(player,2.8f),5.8f,{1,.77f,.54f},2.3f);
  }
  if(!b.Choir())Towers(r,b,time);
  Band(r,B::centre,B::boundary,.16f,B::Distance(player,B::centre)>8.35f?red:copper,.22f,0,true,(b.Choir() || b.Peal())?56:80);
  if(b.Peal()) {
    if(!gate.Finished())if(const auto* enemy=scene.FindActor(b.FirstActor()))Peal(r,b,enemy->position,player,time);
    return;
  }
  if(b.Choir()) {
    Towers(r,b,time);
    if(gate.Finished())return;
    P destination;
    if(b.Guide(player,destination)) {
      const bool setup=b.beat==Beat::Aim || b.beat==Beat::Exposed;
      const auto tone=setup?copper:aqua;
      const float angle=std::atan2(destination.z-player.z,destination.x-player.x);
      // The seal height follows the floor. Its steady rim matches the
      // trigger radius, with the pulse carried by the inner light instead.
      Band(r,destination,.60f,.115f,tone,.19f,time,false,24);
      const float pulse=.5f+.5f*std::sin(6*time);
      const auto tipHeight=.36f+.16f*pulse;
      const auto tip=At(destination,tipHeight);
      r.AddCombatLight(At(destination,.68f),2.6f,{tone.x,tone.y,tone.z},1.2f+.45f*pulse);
      r.DrawEffectGlow(tip,.63f+.21f*pulse,tone);
      for(int k=0;k<4;++k) {
        const auto corner=At(Radial(destination,k*circle*.25f+time,.21f),tipHeight+.33f);
        r.DrawEffectStreak(corner,tip,.078f,tone);
        r.DrawEffectStreak(corner,At(destination,tipHeight+.61f),.048f,white);
      }
      const float d=B::Distance(player,destination);
      const float u=std::fmod(time*1.3f,1.f);
      if(d>1.15f) {
        const P arrow=Radial(player,angle,.55f+u*(d-1.1f));
        for(float sign:{-1.f,1.f})
          r.DrawEffectStreak(At(arrow,.16f),At(Radial(arrow,angle+sign*2.44f,.38f),.16f),.082f,tone);
      }
    }
    if(b.wave==1) {
      const auto a=scene.FindActor(B::cantor),d=scene.FindActor(B::cantor+1);
      if(!a || !d || !(a->health>0 && d->health>0))return;
      if(b.duet) {
        if(b.flash>0)for(const auto* singer:{a,d}) {
          const float u=1-b.flash;
          Band(r,singer->position,.45f+1.65f*u,.15f,{.38f,.95f,1,b.flash},.28f*b.flash);
          r.DrawEffectGlow(At(singer->position,1.4f),1.72f*b.flash,aqua);
        }
      } else {
        // The broken exchange of notes between the voices disappears
        // as soon as either falls. It is not a damage or immunity tether.
        for(int i=0;i<8;++i) {
          const float u=std::fmod(time*.45f+i*.125f,1.f);
          const P p{a->position.x+(d->position.x-a->position.x)*u,
                    a->position.z+(d->position.z-a->position.z)*u};
          r.DrawEffectGlow(At(p,1.4f+.89f*std::sin(3.14159f*u)),.31f,i%2?violet:copper);
        }
      }
    }
    return;
  }
  Band(r,B::centre,.82f,.15f,copper,.12f,time*.21f);
  const auto first=scene.FindActor(B::first+2*(b.wave-1));
  const auto second=scene.FindActor(B::first+2*(b.wave-1)+1);
  if(!first || gate.Finished())return;
  if(b.wave==1 && second) {
    const auto from=At(first->position,first->health>0?1.4f:.28f);
    const auto to=At(second->position,second->health>0?1.4f:.28f);
    const bool link=b.beat==Beat::Linked;
    const auto color=link?red:violet;
    for(int k=0;k<2;++k) {
      auto last=from;
      for(int j=1;j<=24;++j) {
        const float u=j/24.f,f=std::sin(3.14159f*u);
        const V now{from.x+(to.x-from.x)*u,from.y+(to.y-from.y)*u+f*(.65f+.11f*std::sin(u*19-5*time+k*3)),
          from.z+(to.z-from.z)*u+f*.12f*std::cos(u*21-5*time+k*3)};
        r.DrawEffectStreak(last,now,k?.091f:.044f,k?color:white);
        if((j+int(time*12))%8==0)r.DrawEffectGlow(now,.36f,color);
        last=now;
      }
    }
    if(link) {
      const auto p=first->health>0?second->position:first->position;
      Band(r,p,1.4f,.22f,red,.19f,time,true);
      r.DrawEffectSprite(E::Seal,At(p,.7f),1.7f,1.7f,-time,red);
    }
  }
  for(const auto* actor:{first,second})if(actor && actor->health>0 && b.Protected(actor->id)){
    const auto p=actor->position;
    Band(r,p,.83f,.17f,copper,.27f,-time*.8f);
    for(int j=0;j<5;++j) {
      const float a=circle*j/5+time*1.4f;
      r.DrawEffectStreak(At(Radial(p,a,.81f)),At(Radial(p,a+.31f,.65f),1.8f),.058f,copper);
    }
    r.DrawEffectSprite(E::Seal,At(p,2.2f),.53f,.53f,time*.42f,{1,.74f,.38f,.64f});
  }
  if(b.beat==Beat::Track || b.beat==Beat::Locked) {
    const bool lock=b.beat==Beat::Locked;
    Band(r,b.mark,B::blast,B::blast,lock?red:copper,lock?.19f:.093f,-time*.23f,true);
    Band(r,b.mark,B::blast*(1-b.Fraction()),.12f,white,.24f);
    for(int j=0;j<8;++j) {
      const auto v=At(Radial(b.mark,circle*(j+.5f)/8,B::blast));
      if(lock)r.DrawEffectSprite(E::Sparks,Offset(v,0,.35f,0),.54f,.84f,j*.12f,{1,.42f,.15f,.71f});
      r.DrawEffectStreak(v,Offset(v,0,lock?1.05f:.43f,0),.068f,lock?red:copper);
    }
  }
  if(b.beat==Beat::Gather || b.beat==Beat::Surge) {
    const bool moving=b.beat==Beat::Surge;
    const float radius=moving?b.Radius():.93f+.17f*std::sin(8*time);
    Band(r,B::centre,radius,.56f,red,.52f,time*.07f,true);
    if(moving)Band(r,B::centre,radius-.29f,.16f,white,.31f);
    for(int j=0;j<36;++j) {
      const auto p=At(Radial(B::centre,circle*j/36+.11f*time,radius),.2f);
      r.DrawEffectSprite(j%3?E::Flame:E::Sparks,p,.88f,.59f+.34f*std::sin(time*7+j),j+.2f*time,copper);
    }
    if(!moving)r.DrawEffectStreak(At(B::centre),At(B::centre,3.75f*b.Fraction()),.21f,copper);
  } else if(b.beat==Beat::Refuge) {
    Band(r,b.mark,B::sanctuary,B::sanctuary,aqua,.19f,time*.58f,true);
    Band(r,b.mark,B::sanctuary*.73f,.12f,white,.16f,-time);
    const auto pos=At(b.mark,1.42f);
    r.DrawEffectGlow(pos,1.24f,{.12f,.75f,.62f,.48f});
    r.DrawEffectSprite(E::Seal,pos,.92f,.92f,time*.2f,{.35f,.98f,.88f,.72f});
    for(int i=0;i<12;++i) {
      const auto p=At(Radial(b.mark,circle*i/12,B::sanctuary));
      r.DrawEffectStreak(p,Offset(p,0,1.18f+.46f*std::sin(time*4+i),0),.061f,aqua);
    }
    Band(r,B::centre,B::boundary,.61f,red,.27f,time*.04f);
  }
  if(b.flash>0) {
    const float u=1-b.flash/.55f;
    const auto p=b.wave==2?b.mark:b.success?first->position:player;
    const auto color=b.success?aqua:copper;
    r.DrawEffectGlow(At(p,.62f),3.4f*(1-u),color);
    for(int j=0;j<12;++j) {
      const auto v=At(Radial(p,circle*j/12,u*3),.33f+u*(1-u)*5);
      r.DrawEffectSprite(E::Sparks,v,.9f,1.35f,j+u,color);
    }
  }
}
}
