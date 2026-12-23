#pragma once
#include "game/TollhouseView.h"

namespace harbourview {
using namespace northview;
using H=rpg::Anchorage;
using P=H::Stage;
using Q=rpg::Vec2;
using E=Renderer::EffectArt;
using dawnview::Up;
using sealview::tau;
using quayview::Rope;
constexpr C pine{.282f,.177f,.112f,1},tar{.097f,.096f,.109f,1},sail{.086f,.125f,.168f,1};
constexpr C trim{.53f,.337f,.124f,1},golden{1,.69f,.17f,.98f},ember{1,.15f,.043f,.97f};
constexpr C surf{.19f,.89f,1,.96f},blue{.052f,.169f,.215f,1},chalk{.71f,.65f,.49f,1};

inline V Polar(Q centre,float radius,float phase,float h) {
  return Up({centre.x+radius*std::cos(phase),centre.z+radius*std::sin(phase)},h);
}
inline void Rim(Renderer& r,Q centre,float radius,float height,float width,C tint) {
  const int steps=radius>4.f?68:32;
  auto last=Polar(centre,radius,0,height);
  for(int i=1;i<=steps;++i) {
    auto p=Polar(centre,radius,tau*i/steps,height);
    r.DrawEffectStreak(last,p,width,tint);
    last=p;
  }
}

// Transform the triangular end of a thin prism onto each sail facet. Shared
// edge positions keep the curved canvas closed as its hem flutters.
inline void SailFacet(Renderer& r,V a,V b,V tip,C cloth) {
  using namespace DirectX;
  const auto x=XMLoadFloat3(&b)-XMLoadFloat3(&a);
  const auto mid=(XMLoadFloat3(&a)+XMLoadFloat3(&b))*.5f;
  const auto y=XMLoadFloat3(&tip)-mid;
  const auto cross=XMVector3Cross(x,y);
  if(XMVectorGetX(XMVector3LengthSq(cross))<1.e-10f)return;
  const auto normal=XMVector3Normalize(cross);
  const XMMATRIX shape(x*1.016f,y*1.016f,normal*.018f,XMVectorSetW(mid+y*.5f,1.f));
  r.DrawMeshTransformed(M::Roof,shape,cloth,S::WornCloth);
}

// The main yard is clear of the chase camera. Both sails hang outside the
// playable circle, with individual cloth seams, bowed spars and running stays.
inline void Rig(Renderer& r,V root,float side,float t,float scale=1,float yaw=0) {
  const float sn=std::sin(yaw),cs=std::cos(yaw);
  auto at=[&](float x,float y,float z){
    return Offset(root,(x*side*cs+z*sn)*scale,y*scale,(z*cs-x*side*sn)*scale);
  };
  r.DrawSegment(at(0,-.6f,0),at(0,12.67f,0),.48f*scale,.21f*scale,pine,S::Wood);
  for(float h:{.51f,2.21f,6.37f,10.95f,12.18f})
    r.DrawSegment(at(0,h,0),at(0,h+.154f,0),(.56f-.02f*h)*scale,(.56f-.02f*h)*scale,trim,S::Metal);
  for(float s:{-1.f,1.f}){
    Rope(r,at(0,11.6f,0),at(.13f,.64f,8.54f*s),.67f,.042f);
    Rope(r,at(0,12.45f,0),at(1.86f*s,10.89f,3.7f*s),.24f,.037f);
    for(int i=0;i<10;++i){
      float y=1.1f+i*.5f;
      r.DrawSegment(at(.03f,y,0),at(.03f,y,s*(1.47f-y*.14f)),.044f,.044f,pine,S::Wood);
    }
  }
  r.DrawSegment(at(-1.96f,10.9f,-3.92f),at(1.96f,10.9f,3.92f),.188f*scale,.188f*scale,pine,S::Wood);
  auto seam=[&](float v,float w) {
    const float u=v*3.6f,flap=.18f*std::sin(2*t+v*2.7f);
    const float hem=3.32f+1.56f*v*v+flap;
    return at(u*.5f+.92f*std::sin(w*3.14f)*(1-.55f*v*v)+flap*w,10.8f+(hem-10.8f)*w,u-.27f*w);
  };
  for(int i=-10;i<10;++i)for(int j=0;j<7;++j) {
    const float u=i*.1f,v=j/7.f;
    const auto a=seam(u,v),b=seam(u+.1f,v),c=seam(u+.1f,v+1.f/7),d=seam(u,v+1.f/7);
    const bool stripe=i==-10 || i==9 || (j==3 && i>=-4 && i<4) || (i>=-1 && i<1 && j>0 && j<6);
    const C cloth=stripe?trim:sail;
    SailFacet(r,a,b,c,cloth);SailFacet(r,c,d,a,cloth);
    if(i%4==0)r.DrawSegment(a,d,.033f*scale,.033f*scale,tar,S::WornCloth);
    if(j==6)r.DrawSegment(c,d,.072f*scale,.072f*scale,trim,S::WornCloth);
  }
  for(int i=0;i<5;++i) {
    float dx=i*.33f,h=.189f*std::sin(t*4-i);
    r.DrawMesh(M::Box,at(dx+.3f,12.15f+h,0),{.38f*scale,(.78f-.087f*i)*scale,.073f*scale},tollview::wine,S::WornCloth);
  }
  r.DrawSegment(at(0,2.36f,0),at(-.49f,2.36f,-.29f),.086f,.086f,tar,S::Metal);
  Lantern(r,at(-.49f,2.36f,-.29f),.14f*std::sin(t),t,false);
}

inline void Deck(Renderer& r,float time) {
  // A narrow stern with a broad gun deck and a tapering bow.
  const auto span=[](float z){return 11.98f-.097f*std::pow(std::max(0.f,102.f-z),2.f)
                                               -.087f*std::pow(std::max(0.f,z-117.f),2.f);};
  for(int i=0;i<77;++i) {
    float z=94.f+.42f*i,w=span(z);
    const float split=54+3.6f*std::sin(6.31f*i+i*.73f);
    for(float s:{-1.f,1.f}) {
      const float end=54+s*w;
      r.DrawMesh(M::Box,{(split+end)*.5f,.869f,z},{std::abs(split-end)-.014f,.092f,.408f},
        i%9==0?C{.21f,.126f,.089f,1}:i%3==0?C{.34f,.23f,.156f,1}:pine,S::Wood);
    }
  }
  for(float s:{-1.f,1.f}) {
    for(int i=0;i<16;++i) {
      float z=94.f+2*i;
      auto p=[&](float u,float y){return V{54+s*span(u),.88f+y,u};};
      r.DrawSegment(p(z,-.36f),p(z,1.04f),.18f,.155f,oak,S::Wood);
      r.DrawSegment(p(z,1.04f),p(z,1.19f),.212f,.214f,trim,S::Metal);
      for(float y:{.105f,.85f})r.DrawSegment(p(z,y),p(z+2,y),.16f,.16f,tar,S::Wood);
      Rope(r,p(z,.65f),p(z+2,.65f),.18f,.048f);
      if(i%3==0){
        r.DrawSegment(p(z,1.1f),p(z,1.98f),.098f,.093f,tar,S::Metal);
        Lantern(r,Offset(p(z,1.91f),-.122f*s,0,0),s*.095f,time,false);
      }
    }
    Rig(r,Up({54+s*10.9f,109},.03f),s,time+s);
    for(int i=0;i<5;++i) {
      const float z=88.87f+i*1.66f;
      auto p=Up({54+s*(7.1f+.67f*std::sin(i*3.52f)),z},0);
      r.DrawSegment(Offset(p,0,-.6f,0),Offset(p,0,1.12f,0),.28f,.241f,oak,S::Wood);
      if(i%2)r.DrawAuthoredAsset(authored::Asset::Barrel,Offset(p,-s*.89f,0,0),{.82f,.87f,.82f},s);
      else {
        r.DrawMesh(M::Box,Offset(p,0,1.46f,0),{.115f,.89f,.115f},tar,S::ForgedSteel);
        r.DrawMesh(M::Box,Offset(p,-.175f*s,1.89f,0),{.48f,.095f,.12f},tar,S::ForgedSteel);
        Lantern(r,Offset(p,-.32f*s,1.87f,0),s*.11f,time,false);
      }
    }
  }
  for(int i=0;i<13;++i) {
    auto q=Up({54,88.55f+i*.43f},-.014f);
    r.DrawMesh(M::Box,q,{5.43f,.102f,.426f},i%2?oak:pine,S::Wood,0,.027f);
  }
}

inline void Coast(Renderer& r,float time,const rpg::Lighthouse& lamp) {
  // Water under the bows. Highlights follow the swell and the lantern.
  r.DrawTidalBasin({51,.914f,202},120,75);
  for(int i=0;i<96;++i) {
    const float u=float(i);
    const float z=126.7f+std::fmod(3.62f*u,31.f);
    const float wave=std::sin(3.8f*u+time*1.16f);
    const V p{54+24*std::sin(u*5.8f)+.46f*wave,.944f+.028f*wave,z};
    r.DrawEffectStreak(p,Offset(p,1.66f+.69f*std::cos(u+time),0,.12f),.108f,{.44f,.72f,.89f,.42f+.31f*wave});
    if(i%4==0) {
      const V glint{50+wave*1.76f,.987f,126.8f+float(i)*.206f};
      r.DrawEffectStreak(glint,Offset(glint,1.35f+.85f*wave,0,0),.17f,{1,.55f,.18f,.47f+.25f*wave});
    }
  }
  for(float s:{-1.f,1.f}) {
    auto base=V{54+s*14.f,.98f+.098f*std::sin(time+s),138+3*s};
    for(int j=0;j<4;++j) {
      const float w=8.5f+1.04f*j;
      r.DrawMesh(M::Box,Offset(base,0,.18f+j*.443f,0),{w,.461f,2.53f+j*.281f},j==2?trim:tar,S::Wood);
    }
    for(int k=-5;k<=5;++k) {
      auto rib=Offset(base,float(k),1.62f,-1.74f);
      r.DrawMesh(M::Box,rib,{.162f,1.16f,.191f},pine,S::Wood);
      if(k%2==0)Lantern(r,Offset(rib,0,.16f,-.29f),.069f,time,false);
    }
    Rig(r,Offset(base,1,1.57f,0),s,time*.82f,.87f);
  }
  // Octagonal lighthouse with overlapping sides and continuous stone core.
  const V light{51,.52f,149};
  for(int j=0;j<12;++j) {
    const float radius=3.28f-.125f*j;
    const bool band=j==0 || j==3 || j==8 || j==11;
    for(int k=0;k<4;++k) {
      auto p=Offset(light,0,j*1.13f+.525f,0);
      r.DrawMesh(M::Box,p,{radius*(band?1.01f:.86f),1.154f,radius*(band?2.24f:2.02f)},
         band?tar:j>4 && j<8?tollview::wine:chalk,S::Stone,k*tau/8);
    }
    if(j%3==1)r.DrawMesh(M::Box,Offset(light,0,j*1.13f+.39f,-radius*1.04f),
      {.55f,1.15f,.18f},tar,S::ForgedSteel);
  }
  auto flame=Offset(light,0,15.09f,0);
  for(int i=0;i<8;++i) {
    float theta=tau*i/8;
    V rail=Offset(flame,1.63f*std::cos(theta),0,1.63f*std::sin(theta));
    r.DrawMesh(M::Box,rail,{.238f,3.39f,.24f},iron,S::Metal,theta);
    r.DrawMesh(M::Box,Offset(flame,0,1.66f,0),{1.93f,.45f,4.72f},tar,S::ForgedSteel,theta);
    r.DrawMesh(M::Box,Offset(flame,0,2.04f+i*.19f,0),{3.14f-i*.39f,.29f,3.14f-i*.39f},tollview::wine,S::WornMetal,.158f*i);
  }
  if(lamp.stage==rpg::Lighthouse::Stage::Search || lamp.stage==rpg::Lighthouse::Stage::Repair)return;
  r.DrawMesh(M::Sphere,flame,{1.28f,2.42f,1.28f},golden,S::Glow);
  r.DrawEffectGlow(flame,5.f,golden);
  r.DrawEffectSprite(E::Flame,flame,2.85f,3.f,time,golden);
  if(lamp.Guiding() || lamp.Fighting())return;
  float a=time*.76f;
  const V edge{30*std::sin(a),-.75f,30*std::cos(a)};
  auto end=Offset(flame,edge.x,edge.y,edge.z);
  r.DrawEffectRibbon(Offset(flame,0,.23f,0),Offset(flame,0,-.23f,0),Offset(end,0,3,0),Offset(end,0,-3,0),{1,.77f,.29f,.19f});
}

inline void Station(Renderer& r,const H& a,float time) {
  auto desk=Ground(H::registerDesk);
  r.DrawAuthoredAsset(authored::Asset::Crate,desk,{1.22f,.87f,.83f},.13f);
  r.DrawMesh(M::Box,Offset(desk,0,.96f,0),{1.44f,.097f,.95f},oak,S::Wood);
  for(int i=0;i<4;++i)
    r.DrawMesh(M::Box,Offset(desk,-.14f,1.02f+.01f*i,.022f*i),{.68f,.014f,.48f},chalk,S::WornCloth,.08f*i);
  r.DrawMesh(M::Sphere,Offset(desk,.081f,1.07f,-.13f),{.142f,.065f,.14f},tollview::wine,S::Metal);
  r.DrawSegment(Offset(desk,.65f,1,.03f),Offset(desk,.65f,1.59f,.03f),.076f,.085f,iron,S::Metal);
  Lantern(r,Offset(desk,.54f,1.59f,.03f),0,time,false);
  if(!a.Timed() && a.stage<=P::Holds)tollview::Attendant(r,H::sentry,-2.69f,time,501,true,false);
  if(a.stage==P::Board)Rim(r,a.goal,H::reach,.155f,.093f,golden);
  for(unsigned i=0;i<3;++i) {
    const Q q=H::doors[i];
    const auto at=[&](float x,float y,float z){return Offset(Ground(q),x,y,z);};
    const bool gone=a.inside?(i!=1 && (a.freed&(i==0?1:2))):
      ((i==a.manifest && a.freed) || (i==(a.manifest+2)%3 && a.freed==3));
    const bool active=(a.stage==P::Holds && i==a.Hold()) || (a.Timed() && i!=1 && !gone);
    r.DrawMesh(M::Box,at(0,.052f,0),{2.92f,.046f,2.62f},tar,S::ForgedSteel);
    for(float s:{-1.f,1.f}) {
      r.DrawMesh(M::Box,at(1.47f*s,.12f,0),{.16f,.19f,2.87f},trim,S::Metal);
      r.DrawMesh(M::Box,at(0,.12f,1.33f*s),{2.84f,.16f,.14f},pine,S::Wood);
      for(int j=0;j<5;++j){
        const auto p=at(s*(gone?1.36f:.16f+.281f*j),gone?.29f+.27f*(4-j):.139f,0);
        r.DrawSegment(Offset(p,0,0,-1.28f),Offset(p,0,0,1.28f),.135f,.134f,iron,S::ForgedSteel);
      }
      if(!gone && a.inside && i!=1)Rope(r,at(-1.45f,.32f,s*.72f),at(1.45f,.32f,s*.72f),.031f,.094f);
    }
    if(!gone) {
      r.DrawMesh(M::Box,at(0,.35f,0),{1.36f,.07f,.97f},tar,S::ForgedSteel);
      for(unsigned k=0;k<=i;++k)
        r.DrawMesh(M::Box,at(.26f*k-.13f*i,.4f,0),{.113f,.091f,.66f},golden,S::Glow);
    }
    if(active){
      Rim(r,q,1.98f,.22f,.098f,golden);
      r.DrawEffectGlow(at(0,.78f,0),.75f+.22f*std::sin(time*5),golden);
      r.AddCombatLight(at(0,1,0),3.8f,{1,.6f,.18f},2.4f);
    }
  }
  if(a.stage<=P::Rally){
    const auto mount=Up(H::wheel,1.09f);
    r.DrawSegment(Offset(mount,0,-1.11f,0),Offset(mount,0,.32f,0),.22f,.18f,pine,S::Wood);
    for(int i=0;i<12;++i) {
      const float x=.83f*std::cos(tau*i/12),y=.83f*std::sin(tau*i/12);
      r.DrawSegment(mount,Offset(mount,x,y,0),.093f,.079f,trim,S::Metal);
      r.DrawSegment(Offset(mount,.78f*x,.78f*y,0),
        Offset(mount,.648f*std::cos(tau*(i+1)/12),.648f*std::sin(tau*(i+1)/12),0),.12f,.12f,oak,S::Wood);
    }
    r.DrawSegment(Offset(mount,0,.15f,-.23f),Offset(mount,0,-.28f,-.23f),.21f,.53f,trim,S::Metal);
    if(a.stage==P::Rally)Rim(r,H::wheel,H::reach,.146f,.089f,golden);
  }
}

inline void Gunner(Renderer& r,Q from,Q to,float time,float remaining,float yaw,unsigned id,float lift=0) {
  CharacterOutfit gear{};
  gear.weapon=false;gear.helm=false;gear.shoulders=false;
  gear.cloak=id==505;
  const float u=1-remaining,pace=std::min(1.f,remaining*9);
  const float phase=std::fmod(H::Dist(from,to)*u/1.73f,1.f);
  const Q p{from.x+u*(to.x-from.x),from.z+u*(to.z-from.z)};
  auto pose=animation::Idle(time,id*.17f);
  if(remaining>0){
    yaw=std::atan2(to.x-from.x,to.z-from.z);
    pose.authoredGait=true;pose.authoredPhase=phase;pose.gaitWeights[0]=pace;
    pose.authoredMotion=playerclips::Sample(playerclips::Clip::WalkForward,phase);
    pose.travel=pace;pose.lean=.16f*pace;
  }
  auto actor=PrepareCharacter(0,std::sin(phase*tau)*pace,gear,pose);
  actor.showHeldItems=false;
  DrawPreparedCharacter(r,p,lift>0?lift:rpg::WorldMap::Height(p)+.03f,yaw,
    id==505?C{.48f,.225f,.122f,1}:C{.129f,.354f,.379f,1},gear,actor,id);
}

inline V Gun(unsigned i) {return Up({i?64.18f:43.82f,118.1f},.86f);}
inline void Crew(Renderer& r,const H& a,float time) {
  for(unsigned i=0;i<2;++i) {
    float s=i?1.f:-1.f;
    auto g=Gun(i);
    const bool firing=a.flash>0 && (a.hit&(1<<i));
    auto at=[&](float x,float y,float z){return Offset(g,s*x,y,z);};
    r.DrawMesh(M::Box,at(0,-.48f,0),{1.71f,.59f,1.09f},pine,S::Wood);
    for(float j:{-1.f,1.f})for(float k:{-1.f,1.f})
      r.DrawSegment(at(j*.54f,-.54f,.57f*k),at(j*.54f,-.54f,.78f*k),.61f,.61f,tar,S::Wood);
    auto muzzle=at(-1.88f,.19f,-.83f);
    r.DrawSegment(at(.55f,-.03f,.28f),muzzle,.63f,.37f,iron,S::ForgedSteel);
    r.DrawSegment(Offset(muzzle,.17f*s,0,.08f),muzzle,.49f,.48f,trim,S::WornMetal);
    if(firing) {
      r.DrawEffectGlow(muzzle,2.6f*a.flash,golden);
      r.DrawEffectSprite(E::Smoke,Offset(muzzle,0,1.8f*(1-a.flash),0),2.36f,1.76f,time,{.78f,.82f,.87f,a.flash*.84f});
      // The mortar lands at the chain. The return shot goes to the captain's
      // recorded contact position, even if the captain has moved since then.
      const auto end=Up(a.gunTarget,1.14f);
      r.DrawEffectStreak(muzzle,end,.18f*a.flash,{1,.65f,.17f,a.flash});
      r.DrawEffectGlow(end,1.45f*a.flash,golden);
      r.DrawEffectSprite(E::Sparks,end,1.82f,2.06f,time*2,{1,.84f,.52f,a.flash});
    }
    if((a.freed&(1<<i)) && a.stage<P::Rescued){
      const Q gunner{g.x+s*.65f,116.75f};
      const Q hatch=a.inside?H::Hatch(i):H::doors[(a.manifest+2*i)%3];
      Gunner(r,hatch,gunner,time,a.run[i],-1.86f*s,505+i);
    }
    if(a.Fighting()) {
      auto q=H::anchors[i];
      const bool broken=(a.broken&(1<<i))!=0;
      const bool ready=!broken && a.locked && H::InsideBlast(q,a.aim);
      auto b=Up(q,.129f);
      Rim(r,q,1.24f,.139f,broken?.041f:.119f,broken?surf:ready?ember:golden);
      for(int j=0;j<12;++j){
        if(broken && j%3==1)continue;
        auto p=Polar(q,.74f,tau*j/12,.163f);
        auto n=Polar(q,.74f,tau*(j+1)/12,.163f);
        r.DrawSegment(p,n,.148f,.148f,broken?iron:trim,S::Metal);
      }
      if(!broken){
        for(int j=0;j<17;++j){
          const auto p=Offset(b,s*(.78f+.329f*j),.049f,0);
          const float twist=(j&1)?.076f:.014f;
          for(float k:{-1.f,1.f})
            r.DrawSegment(Offset(p,-.24f,k*twist,.078f*k),Offset(p,.24f,k*twist,.078f*k),.102f,.104f,iron,S::Metal);
        }
        r.DrawEffectGlow(Offset(b,0,.52f,0),.86f,golden);
      }
    }
  }
  // Run the lifeboat down its cradle, then leave a widening double wake.
  const float launched=a.Paid()?rpg::terrain::Smooth(1-a.launch):0.f;
  const float bob=.045f*std::sin(time*2);
  const float bow=a.stage==P::Rescued?123.65f:a.Paid()?123.65f+launched*17.f:128.7f;
  const auto hull=[&](float x,float y,float z){return V{54+x,.93f+y+bob,bow+z};};
  const auto gunwale=[&](float x,float s,int j) {
    const float h=x*x*.083f,beam=(1.06f-x*x*.134f)*(.66f+.15f*j);
    return hull(x,h+.064f+.198f*j,s*beam);
  };
  for(int j=0;j<16;++j){
    const float x=-2.56f+.32f*j;
    r.DrawMesh(M::Box,hull(x+.16f,.123f+x*x*.075f,0),{.36f,.185f,1.54f-.21f*x*x},pine,S::Wood);
    for(float s:{-1.f,1.f}) {
      for(int k=0;k<4;++k)r.DrawMeshBetween(M::Box,gunwale(x,s,k),gunwale(x+.32f,s,k),
        .136f,.238f,k==3?trim:k%2?pine:oak,S::Wood,{0,1,0});
      if(j%3==1)r.DrawSegment(gunwale(x,s,0),gunwale(x,s,3),.122f,.156f,tar,S::Wood);
    }
  }
  for(float s:{-1.f,1.f}) {
    r.DrawMesh(M::Box,hull(s*.88f,.33f,0),{.33f,.113f,1.72f},oak,S::Wood);
    const float angle=std::sin(time*3.6f);
    auto handle=hull(.25f*s,1.09f,-.18f),blade=hull(2.86f*s,.05f+.24f*std::cos(time*3.6f),angle);
    r.DrawSegment(handle,blade,.079f,.08f,oak,S::Wood);
    r.DrawSegment(blade,Offset(blade,.42f*s,-.11f,.19f*angle),.215f,.195f,tar,S::Wood);
    if(a.Paid() && launched<.96f){
      Gunner(r,{},{54.f+.86f*s,bow},time,0,0,s<0?505:506,1.22f+bob);
      if(bow>127)r.DrawEffectStreak(hull(s*1.66f,.04f,0),hull(s*3.57f,.056f,-4),.426f,{.66f,.91f,1,.73f});
    }
  }
  if(a.stage==P::Rescued) {
    for(unsigned i=0;i<2;++i){
      const float s=i?1.f:-1.f;
      Gunner(r,{54+10.83f*s,116.75f},{54+1.54f*s,122},time,a.embark,-s*2.18f,505+i);
    }
    Rim(r,H::skiff,H::reach,.155f,.09f,golden);
  }
}

inline void Target(Renderer& r,Q q,float progress,float fall,bool locked,bool aimed,float side) {
  const C color=locked?ember:aimed?surf:golden;
  Rim(r,q,H::blast,.17f,.113f,color);
  Rim(r,q,std::max(.16f,(1-progress)*H::blast),.19f,.067f,color);
  for(int k=0;k<8;++k) {
    float u=tau*k/8+progress*1.65f;
    r.DrawEffectStreak(Polar(q,H::blast+.3f,u,.15f),Polar(q,H::blast-.26f,u,.15f),.117f,color);
  }
  if(!locked)return;
  for(int k=0;k<24;++k){
    const float a=tau*k/24,b=tau*(k+1)/24;
    r.DrawEffectRibbon(Polar(q,.08f,a,.118f),Polar(q,H::blast,a,.118f),
      Polar(q,.08f,b,.118f),Polar(q,H::blast,b,.118f),{1,.09f,.037f,.18f+fall*.24f});
  }
  const auto point=[&](float t){
    const float back=1-t;
    return Offset(Up(q,.22f),back*side*9.3f,back*13.7f+6.4f*std::sin(t*2.96f)*back,back*6.75f);
  };
  const V centre=point(fall);
  r.DrawMesh(M::Sphere,centre,{.52f,.52f,.52f},tar,S::ForgedSteel);
  r.DrawEffectGlow(centre,1.55f,ember);
  r.DrawEffectStreak(centre,point(fall-.12f),.42f,golden);
  for(int k=0;k<6;++k)r.DrawEffectSprite(E::Smoke,point(fall-k*.029f),.39f+k*.22f,.58f+k*.19f,progress*4+k,{.32f,.29f,.34f,.63f-k*.085f});
  r.AddCombatLight(centre,5.4f,{1,.28f,.043f},3.87f);
}

inline void Blast(Renderer& r,Q p,float strength) {
  float age=1-strength;
  auto centre=Up(p,.23f);
  r.DrawEffectGlow(centre,5.71f*strength,{1,.43f,.1f,strength});
  r.AddCombatLight(Offset(centre,0,.77f,0),6.5f,{1,.36f,.08f},6.12f*strength);
  Rim(r,p,.13f+age*5.72f,.25f,.34f*strength,{1,.6f,.17f,strength});
  for(int i=0;i<19;++i) {
    const float u=i*2.4f,rad=.97f+.82f*std::cos(i*4.3f);
    auto spark=[&](float x){return Polar(p,.2f+x*3.1f*rad,u,.22f+7*x*(1.11f-x)*rad);};
    r.DrawEffectStreak(spark(age*.83f),spark(age),.108f*strength,{1,.64f,.146f,strength});
    if(i%3==0)r.DrawEffectSprite(E::Flame,Polar(p,rad*.62f,u,.43f+.88f*age),1.58f,3.09f*strength,u+age,{1,.67f,.27f,strength});
    if(i%4==0)r.DrawEffectSprite(E::Smoke,Polar(p,rad,u,.67f+age*2.57f),1.5f+age*2,2.4f+age,u+age,{.36f,.28f,.21f,strength});
  }
}
inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,float time) {
  const Q player=scene.Player().position;
  if(H::Dist(player,{54,106})>48 && !rpg::WorldMap::Offshore(player))return;
  Coast(r,time,scene.World().watch.light);
  if(rpg::WorldMap::Offshore(player))return;
  const auto& a=scene.World().watch.harbour;
  Deck(r,time);Station(r,a,time);Crew(r,a,time);
  if(!a.Fighting())return;
  const float progress=a.clock/a.Interval();
  const float fall=a.locked?(a.clock-a.Track())/(a.Interval()-a.Track()):0;
  const auto mark=a.Mark(player);
  Rim(r,H::centre,H::radius,.129f,.069f,{1,.34f,.11f,.59f});
  Target(r,mark,progress,fall,a.locked,a.OnChain(mark),1);
  if(!a.Shield())Target(r,H::Mirror(mark),progress,fall,a.locked,false,-1);
  if(a.flash>0){
    Blast(r,a.scorch,a.flash);
    if(a.paired)Blast(r,H::Mirror(a.scorch),a.flash);
  }
}
}
