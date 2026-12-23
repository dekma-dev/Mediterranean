#pragma once
#include "game/AnchorageView.h"

namespace lightview {
using namespace harbourview;
using L=rpg::Lighthouse;
using Step=L::Stage;
constexpr C slate{.218f,.24f,.27f,1},brick{.364f,.304f,.26f,1},foam{.55f,.83f,.96f,.47f};
constexpr float base=rpg::WorldMap::quayFloor;
inline void Platform(Renderer& r,float time) {
  // The top of the coping coincides with the walk mesh. Keep the sightline
  // from the wheel free of rigging, parapets and flying pennants.
  r.DrawMesh(M::Box,{51,base-.67f,158},{34,1.21f,32},tar,S::Stone);
  for(int i=0;i<32;++i) {
    const float z=142.5f+i;
    for(int j=0;j<17;++j) {
      const float x=35.f+j*2;
      const int k=(i*31+j*59)%13;
      const C stone=k==3 || k==10?brick:k<5?C{.27f,.27f,.27f,1}:slate;
      r.DrawMesh(M::Box,{x,base-.076f,z},{1.981f,.152f,.986f},stone,S::Stone);
    }
  }
  for(float side:{-1.f,1.f}) {
    for(int i=0;i<16;++i){
      const float z=143+2.f*i;
      const V p{51+side*16.84f,base+.08f,z};
      r.DrawMesh(M::Box,p,{.65f,.64f,1.96f},brick,S::Stone);
      if(i%3==0) {
        r.DrawMesh(M::Box,Offset(p,0,.42f,0),{.74f,.89f,.74f},slate,S::Stone);
        r.DrawMesh(M::Box,Offset(p,0,.86f,0),{.84f,.12f,.84f},tar,S::ForgedSteel);
        Lantern(r,Offset(p,0,1.15f,0),.17f*std::sin(time+i),time,false);
        if(i<13)Rope(r,Offset(p,0,.72f,0),Offset(p,0,.72f,6),.35f,.05f);
      }
    }
    for(int i=0;i<8;++i) {
      V p{51+side*(5.5f+1.5f*i),base+.09f,173.82f};
      r.DrawMesh(M::Box,p,{1.48f,.49f,.43f},brick,S::Stone);
      if(i%3==0)r.DrawMesh(M::Box,Offset(p,0,.39f,0),{.48f,.68f,.5f},pine,S::Wood);
    }
    for(int j=0;j<20;++j) {
      V p{51+side*(18.5f+2.1f*std::cos(j*4.f)),.81f,141+j*1.86f};
      const float h=1.4f+.91f*std::cos(j*1.78f+side);
      r.DrawMesh(M::Rock,p,{3.1f,h*1.44f,2.61f},slate,S::Stone,j*1.6f,.24f);
    }
  }
  for(int i=0;i<9;++i) {
    auto p=Ground({36.1f+i*.86f,144.35f+float(i%2)});
    r.DrawAuthoredAsset(authored::Asset::Crate,p,{.84f,.81f,.8f},.13f*i);
    if(i%3==0)r.DrawAuthoredAsset(authored::Asset::Crate,Offset(p,0,.82f,0),{.79f,.75f,.72f},-.19f);
  }
  // A compass rose set into the stone, with four bronze mirror sockets.
  for(int i=0;i<64;++i) {
    float a=tau*i/64;
    for(float rad:{5.f,9.83f,10.3f}) {
      auto p=Polar(L::centre,rad,a,.004f);
      r.DrawMesh(M::Box,p,{.14f,.022f,rad*.1f},rad==9.83f?tar:trim,S::Metal,-a);
    }
    if(i%4==0) {
      auto p=Polar(L::centre,1.05f,a,.03f);
      r.DrawSegment(p,Polar(L::centre,i%16==0?4.8f:i%8==0?3.5f:2.2f,a,.038f),.18f,.019f,trim,S::Metal);
    }
  }
}

inline void Outpost(Renderer& r,const L& l,float time) {
  auto at=[](float x,float h,float z){return V{40+x,base+h,151+z};};
  r.DrawMesh(M::Box,at(0,1.45f,0),{4.2f,2.9f,3.44f},brick,S::Stone);
  for(float s:{-1.f,1.f}) {
    r.DrawMesh(M::Box,at(0,3.32f,s*.99f),{4.87f,.22f,2.44f},tar,S::ForgedSteel,0,s*.48f);
    r.DrawMesh(M::Box,at(s*1.97f,1.5f,-1.72f),{.24f,3.2f,.28f},oak,S::Wood);
    r.DrawMesh(M::Box,at(.36f*s,1.12f,-1.79f),{.69f,2.22f,.15f},pine,S::Wood);
    for(int j=0;j<3;++j)r.DrawMesh(M::Box,at(s*.37f,.4f+j*.72f,-1.89f),{.62f,.093f,.11f},iron,S::Metal);
    Lantern(r,at(1.26f*s,2.1f,-2),0,time,false);
  }
  r.DrawMesh(M::Sphere,at(0,1.28f,-2),{.32f,.37f,.084f},tollview::wine,S::WornMetal);
  if(!l.witness && l.stage==Step::Search)Rim(r,L::store,L::reach,.09f,.1f,golden);
  for(unsigned i=0;i<3;++i) {
    const auto post=L::crew[i];
    tollview::Attendant(r,post,-2.43f,time,510+i,i==2,false);
    auto p=Up(post,2.84f);
    r.DrawSegment(Offset(p,.98f,-2.92f,.48f),Offset(p,.98f,.27f,.48f),.19f,.14f,pine,S::Wood);
    r.DrawSegment(Offset(p,-1.f,.14f,.48f),Offset(p,1.32f,.14f,.48f),.12f,.14f,trim,S::WornMetal);
    for(unsigned n=0;n<=i;++n) {
      auto top=Offset(p,(float(n)-.5f*i)*.71f,.14f,.48f);
      r.DrawSegment(top,Offset(top,0,-.46f,0),.026f,.026f,iron,S::Metal);
      Lantern(r,Offset(top,0,-.46f,0),.07f*std::sin(time*3+i+n),time,false);
    }
    if(l.witness && l.stage==Step::Search)Rim(r,post,1.24f,.05f,.068f,golden);
  }
  if(l.stage>=Step::Repair) {
    const auto q=l.Socket();
    V p=Up(q,1.42f);
    r.DrawMesh(M::Box,Offset(p,0,-.74f,0),{.71f,1.45f,.67f},tar,S::ForgedSteel);
    r.DrawMesh(M::Sphere,p,{.86f,.86f,.86f},trim,S::Metal);
    r.DrawMesh(M::Sphere,p,{.7f,.7f,.96f},l.stage==Step::Repair?tar:surf,S::Glow);
    if(l.stage==Step::Repair)Rim(r,q,L::reach,.11f,.11f,golden);
    else r.DrawEffectGlow(p,2.4f,{.07f,.74f,1,.61f});
  }
  auto deck=Ground(L::table);
  r.DrawAuthoredAsset(authored::Asset::Crate,deck,{1.6f,.95f,.83f},0);
  r.DrawMesh(M::Box,Offset(deck,0,1.02f,0),{2.04f,.14f,1.18f},oak,S::Wood);
  for(float s:{-1.f,1.f}) {
    auto page=Offset(deck,.41f*s,1.12f,0);
    r.DrawMesh(M::Box,page,{.71f,.043f,.98f},chalk,S::WornCloth,s*.16f);
    for(int i=0;i<5;++i)r.DrawMesh(M::Box,Offset(page,0,.024f,.135f*i-.34f),{.47f-.04f*i,.009f,.035f},brick,S::Wood,.15f*s);
    r.DrawMesh(M::Sphere,Offset(page,0,.047f,.29f),{.13f,.034f,.13f},tollview::wine,S::Metal);
  }
  Lantern(r,Offset(deck,.89f,1.37f,0),0,time,false);
  if(l.stage==Step::Papers)Rim(r,L::book,L::reach,.09f,.12f,golden);
  if(l.stage>=Step::Landing)tollview::Attendant(r,{60.36f,168.2f},-1.87f,time,521,true,true);
  const auto wheel=Up(L::wheel,1.22f);
  r.DrawMesh(M::Box,Offset(wheel,0,-.79f,.18f),{.63f,1.35f,.45f},pine,S::Wood);
  auto spoke=[&](int i,float radius){
    float a=tau*i/16+2*l.Beam();
    return Offset(wheel,radius*std::cos(a),radius*std::sin(a),0);
  };
  for(int i=0;i<16;++i) {
    r.DrawSegment(spoke(i,.65f),spoke(i+1,.65f),.085f,.085f,trim,S::Metal);
    if(i%2==0)r.DrawSegment(wheel,spoke(i,.88f),.063f,.088f,oak,S::Wood);
  }
  r.DrawMesh(M::Sphere,wheel,{.27f,.27f,.29f},l.Aligned()?surf:trim,S::Metal);
  if(l.stage==Step::Ready || l.stage==Step::Landing)Rim(r,L::console,L::reach,.074f,.09f,golden);
}

inline void Ray(Renderer& r,V source,V tip,float width,C colour) {
  auto axis=[&](V p,float radius,float theta){return Offset(p,radius*std::cos(theta),0,radius*std::sin(theta));};
  for(int i=0;i<10;++i) {
    const float a=tau*i/10,b=tau*(i+1)/10;
    r.DrawEffectRibbon(axis(source,.19f,a),axis(source,.19f,b),axis(tip,width,a),axis(tip,width,b),
      {colour.x,colour.y,colour.z,.112f});
  }
  r.DrawEffectStreak(source,tip,.19f,{colour.x,colour.y,colour.z,.66f});
  r.DrawEffectGlow(tip,width*1.65f,colour);
}

inline void Passage(Renderer& r,const L& l,float time,bool clearChannel) {
  const auto ship=l.Ship();
  // Starboard turn into the roadstead. Match the pilot's smoothstep,
  // including zero angular velocity at a held buoy and on reload.
  constexpr float heading[]{.54f,.73f,1.91f,3.11f};
  const float t=l.voyage/L::transit,blend=t*t*(3-2*t);
  const float yaw=heading[l.moored]+(heading[std::min(l.moored+1,3u)]-heading[l.moored])*blend;
  const float sn=std::sin(yaw),cs=std::cos(yaw);
  const float heel=.019f*std::cos(time*1.69f)+.053f*std::sin(t*L::pi);
  const V hull{ship.x,1.04f+.093f*std::sin(1.45f*time),ship.z};
  const auto at=[&](float x,float y,float z){return Offset(hull,x*cs+z*sn,y+z*heel,z*cs-x*sn);};
  const auto width=[](float x){return 2.17f-.011f*x*x-.033f*std::max(x,0.f)*std::max(x,0.f);};
  const auto rise=[](float x){return .017f*x*x+.19f*std::max(0.f,-x-3.9f);};
  const C umber{.146f,.065f,.028f,1};
  // Parallel strakes follow a rising sheer line and narrow to a keel.
  for(int j=-16;j<=16;++j) {
    const float dx=j*.425f,breadth=width(dx),lift=rise(dx);
    for(int k=0;k<6;++k) {
      const float f=k*.2f;
      r.DrawMesh(M::Box,at(dx,-.16f+f*(1.66f+lift),0),
        {.451f,.39f+lift*.22f,2*breadth*(.61f+.39f*std::sqrt(f))},
        k==4?umber:k%2==0?oak:pine,S::Wood,yaw);
    }
    r.DrawMesh(M::Box,at(dx,1.66f+lift,0),{.445f,.121f,breadth*2.03f},tar,S::Wood,yaw);
    for(float s:{-1.f,1.f}) {
      const float z=breadth*s;
      auto bulwark=at(dx,1.79f+lift,z);
      r.DrawMesh(M::Box,bulwark,{.462f,.51f,.19f},tollview::wine,S::Wood,yaw);
      if(j<16) {
        auto next=at(dx+.425f,1.79f+rise(dx+.425f),width(dx+.425f)*s);
        for(float h:{-.29f,.27f})r.DrawSegment(Offset(bulwark,0,h,0),Offset(next,0,h,0),.091f,.091f,trim,S::Metal);
      }
      if(j%3==0) {
        r.DrawSegment(at(dx,.42f,z*.9f),at(dx,2.11f+lift,z),.115f,.089f,tar,S::Wood);
        r.DrawMesh(M::Box,at(dx,1.13f+lift*.74f,z*.987f),{.41f,.29f,.14f},tar,S::ForgedSteel,yaw);
        r.DrawMesh(M::Box,at(dx,1.13f+lift*.74f,z*1.02f),{.19f,.135f,.14f},golden,S::Glow,yaw);
      }
      if(j%9==0)Lantern(r,at(dx,2.57f+lift,z),heel,time,false);
    }
  }
  // Raised stern gallery, mullioned windows, bowsprit and jib stays.
  r.DrawMesh(M::Box,at(-5.34f,2.78f,0),{2.79f,1.69f,3.27f},umber,S::Wood,yaw);
  for(float s:{-1.f,1.f}) {
    for(int i=0;i<6;++i) {
      auto p=at(-6.41f+i*.428f,3.09f,s*1.647f);
      r.DrawMesh(M::Box,p,{.32f,.494f,.089f},golden,S::Glow,yaw);
      r.DrawMesh(M::Box,Offset(p,0,.027f,0),{.39f,.064f,.13f},tar,S::Wood,yaw);
    }
    r.DrawMesh(M::Box,at(-5.3f,3.51f,s*1.63f),{3.02f,.22f,.21f},trim,S::Metal,yaw);
    r.DrawSegment(at(6.54f,2,0),at(8.67f,3.85f,0),.24f,.08f,oak,S::Wood);
    Rope(r,at(8.67f,3.85f,0),at(2.74f,9.92f,.27f*s),.28f,.034f);
    Rope(r,at(-6.52f,3.74f,s*1.48f),at(-1.62f,11.69f,0),.58f,.034f);
    Rope(r,at(s*5.86f,2.34f,-.54f),at(s*1.9f,9.1f,0),.43f,.05f);
    for(int i=0;i<15;++i) {
      float u=std::fmod(i/15.f+time*.39f,1.f);
      auto p=at(6.4f-16*u,0,s*(1.04f+3*u)+.24f*std::sin(25*u));
      p.y=.98f;
      r.DrawEffectStreak(p,Offset(p,-cs*.91f,.03f,sn*.91f),l.voyage>0?.39f:.094f,foam);
    }
  }
  r.DrawMesh(M::Box,at(-5.3f,3.77f,0),{3.13f,.31f,3.68f},tar,S::Wood,yaw);
  Rig(r,at(-1.62f,1.73f,0),1,time,.81f,yaw+.61f);
  Rig(r,at(2.74f,1.87f,0),-1,time+.69f,.625f,yaw-.53f);
  // Outer reefs leave a navigable gap all along the course.
  for(float s:{-1.f,1.f})for(int i=0;i<13;++i) {
    const float scale=1.14f+.68f*std::cos(i*2.42f+s);
    const V p{51+s*((clearChannel?21.6f:16.6f)+2.28f*i),.72f,179+1.95f*i+std::sin(i*2.6f)*3.46f};
    r.DrawMesh(M::Rock,p,{3.9f,3.28f*scale,4.6f},slate,S::Stone,i*.61f,.45f);
    r.DrawMesh(M::Rock,Offset(p,-1.6f,.03f,-1.42f),{2.65f,2.39f*scale,2.91f},tar,S::Stone,i*.41f,.51f);
    r.DrawEffectStreak(Offset(p,-1.74f,.29f,-2.51f),Offset(p,1.72f,.29f,-2.61f),.26f,foam);
  }
  for(int i=0;i<22;++i) {
    float x=51+(i-10)*10.f;
    if(x>30 && x<69)continue;
    V p{x,-4.6f,248+std::sin(i*1.73f)*14};
    float h=7.5f+3.8f*std::sin(i*4.36f);
    r.DrawMesh(M::Ridge,p,{20,h,13},tar,S::Stone,i*.38f);
    for(int j=0;j<5;++j) {
      float a=3.73f*i+.86f*j;
      auto q=Offset(p,6.7f*std::sin(a),2.86f+std::sin(5*a),-5.88f+6.4f*std::cos(a));
      r.DrawMesh(M::Rock,q,{5.67f,4.3f+1.84f*std::cos(3*a),5.62f},slate,S::Stone,a);
    }
  }
  for(int j=0;j<150;++j) {
    const float phase=j*3.71f,wave=std::sin(phase+time*1.78f);
    const V p{51+45*std::cos(phase)+wave,.97f+.037f*wave,175+std::fmod(j*4.77f,42.f)};
    r.DrawEffectStreak(p,Offset(p,1.5f+.71f*wave,0,.097f),.138f,{.46f,.74f,.93f,.4f+.26f*wave});
  }
  for(unsigned j=1;j<=(clearChannel?1u:3u);++j) {
    auto q=L::beacons[j-1];
    const bool next=l.Guiding() && l.moored+1==j;
    const C tint=j<=l.moored?surf:next?golden:ember;
    V p{q.x,.99f+.1f*std::sin(2*time+j),q.z};
    r.DrawMesh(M::Sphere,p,{1.66f,.85f,1.66f},tar,S::Wood);
    r.DrawMesh(M::Sphere,Offset(p,0,.19f,0),{1.65f,.24f,1.65f},trim,S::Metal);
    for(int k=0;k<4;++k) {
      auto strut=Offset(p,.32f*std::cos(k*L::pi*.5f),0,.32f*std::sin(k*L::pi*.5f));
      r.DrawSegment(strut,Offset(strut,0,2.44f,0),.055f,.044f,iron,S::ForgedSteel);
    }
    r.DrawMesh(M::Sphere,Offset(p,0,2.4f,0),{.83f,.29f,.83f},trim,S::Metal);
    r.DrawSegment(p,Offset(p,0,2,0),.47f,.19f,trim,S::Metal);
    r.DrawMesh(M::Sphere,Offset(p,0,2,0),{.66f,.83f,.66f},tint,S::Glow);
    r.DrawEffectGlow(Offset(p,0,2,0),next?2.41f:1.22f,tint);
    if(next) {
      for(int i=0;i<3;++i) {
        float h=3.1f+i*.49f+.19f*std::sin(5*time);
        for(float s:{-1.f,1.f})r.DrawEffectStreak(Offset(p,s*.95f,h+.52f,0),Offset(p,0,h,0),.25f,golden);
      }
    }
  }
  if(!l.Guiding())return;
  const auto z=l.Buoy().z;
  const V spot{L::tower.x+std::tan(l.Beam())*(z-L::tower.z),1.16f,z};
  const C tint=l.Aligned() || l.voyage>0?surf:golden;
  Ray(r,{51,15.61f,149},spot,2.12f,tint);
  for(int k=0;k<12;++k) {
    const float f=std::fmod(k*.08333f+time*.84f,1.f);
    r.DrawEffectStreak(Offset(spot,-1.75f*f,0,-8*f),Offset(spot,1.75f*f,0,-8*f),.26f,
      {tint.x,tint.y,tint.z,.75f*(1-f)});
  }
}

inline void Refraction(Renderer& r,const L& l,Q player,float time) {
  const auto safe=l.Safe(),sweep=L::Focus(l.Angle());
  const bool caught=L::Dist(player,safe)<=L::rune;
  const auto tint=caught?surf:golden;
  const auto mirror=Up(L::centre,4.85f);
  Ray(r,{51,15.61f,149},mirror,.46f,golden);
  Ray(r,mirror,Up(sweep,.18f),1.24f,surf);
  const float frac=l.clock/l.Period();
  Rim(r,L::centre,L::radius,.074f,.139f,{1,.14f,.14f,.75f});
  Rim(r,safe,L::rune,.106f,.26f,tint);
  Rim(r,safe,L::rune*(1-frac),.085f,.134f,{1,.92f,.58f,.97f});
  for(int i=0;i<36;++i) {
    float a=i*tau/36;
    auto p=Polar(safe,L::rune,a,.082f);
    r.DrawEffectStreak(p,Offset(p,0,.27f+frac*frac*(.53f+.28f*std::sin(a*4+time*6)),0),.113f,tint);
    auto danger=Polar(L::centre,10.39f,a+time*.07f,.13f);
    const float h=1+1.5f*frac*frac;
    r.DrawEffectSprite(E::Smoke,danger,2.17f,h*1.38f,a+time*.3f,{.71f,.052f,.06f,.26f+.24f*frac});
  }
  for(int i=0;i<4;++i) {
    auto p=L::Focus(i*L::pi*.5f);
    Rim(r,p,L::rune,.059f,.052f,{1,.67f,.28f,.32f});
    if(L::Dist(p,safe)>1 && l.Remaining()<1.24f) {
      Rim(r,p,L::rune*frac,.11f,.167f,ember);
      r.DrawEffectGlow(Up(p,.13f),2.75f,{1,.062f,.04f,.65f});
    }
  }
  for(unsigned i=l.shards;i<2;++i) {
    float angle=time*1.93f+L::pi*i;
    auto p=Offset(mirror,1.58f*std::sin(angle),.23f*std::sin(2*angle),1.58f*std::cos(angle));
    r.DrawMesh(M::Box,p,{.98f,1.55f,.19f},trim,S::ForgedSteel,angle);
    r.DrawMesh(M::Box,p,{.82f,1.36f,.21f},surf,S::Glow,angle);
    r.DrawEffectGlow(p,1.7f,surf);
  }
  if(l.flash<=0)return;
  const auto last=L::Focus(l.Finish()-L::pi*.5f);
  const auto pulse=l.deflected?surf:ember;
  Rim(r,last,.45f+6.13f*(1-l.flash),.17f,.39f*l.flash,pulse);
  for(int j=0;j<22;++j) {
    float t=1-l.flash,a=tau*j/22;
    const float speed=1.6f+1.15f*std::sin(j*5.f);
    auto p=Polar(last,speed*t,a,.25f+t*(1.2f-t)*speed*4);
    r.DrawEffectStreak(p,Offset(p,0,1.35f*l.flash,0),.18f*l.flash,pulse);
  }
}

// The choice remains legible on return. Only a fresh order fires the
// three flares. The flag, deck lights and responding launch persist.
inline void Reply(Renderer& r,const L& l,float time) {
  const bool decoy=l.orders==L::Orders::Decoy;
  const C fire=decoy?ember:surf;
  const V post{61.82f,base,170.5f};
  r.DrawSegment(post,Offset(post,0,5.28f,0),.176f,.088f,oak,S::Wood);
  for(int j=0;j<9;++j) {
    float dx=j*.21f,z=.135f*std::sin(j*.92f-time*3.8f);
    r.DrawMesh(M::Box,Offset(post,dx,4.57f+.042f*std::sin(j*.76f+time*4),z),
      {.248f,1.05f-.062f*j,.127f},j==3 || j==4?chalk:decoy?tollview::wine:blue,S::WornCloth);
  }
  r.DrawEffectGlow(Offset(post,0,5.31f,0),1.63f,fire);
  r.DrawMesh(M::Sphere,Offset(post,0,5.31f,0),{.28f,.35f,.28f},fire,S::Glow);

  auto launch=V{decoy?72.f:41.f,1.11f+.088f*std::sin(time*1.66f),decoy?198.f:189.f};
  for(int i=-6;i<=6;++i) {
    const float width=1.74f-.034f*i*i;
    auto p=Offset(launch,.53f*i,.21f+.012f*i*i,0);
    r.DrawMesh(M::Box,p,{.54f,.98f,width},tar,S::Wood);
    r.DrawMesh(M::Box,Offset(p,0,.52f,0),{.54f,.09f,width+.08f},trim,S::WornMetal);
  }
  Rig(r,Offset(launch,0,.96f,0),1,time,.45f,.94f);
  auto reply=Offset(launch,1.86f,1.41f,0);
  r.DrawEffectGlow(reply,1.41f+.67f*std::sin(time*4.6f),fire);
  r.DrawMesh(M::Sphere,reply,{.29f,.36f,.28f},fire,S::Glow);
  if(l.flash<=0)return;
  for(int j=0;j<3;++j) {
    float age=(1-l.flash)*5-.72f*j;
    if(age<0 || age>=2.52f)continue;
    const float side=(j-1)*2.92f;
    auto flare=[&](float u){return V{61.8f+side*u,base+1.22f+u*(9.5f-5.24f*u),172+7.33f*u};};
    if(age<1) {
      r.DrawEffectStreak(flare(std::max(0.f,age-.24f)),flare(age),.148f,fire);
      r.DrawEffectGlow(flare(age),1.43f,fire);
      continue;
    }
    float t=age-1,alpha=1-t/1.52f;
    const auto peak=flare(1);
    r.DrawEffectGlow(peak,2.67f*alpha,{fire.x,fire.y,fire.z,alpha*.58f});
    for(int k=0;k<21;++k) {
      float a=tau*k/21,v=1.58f+.77f*std::cos(k*4.16f);
      const auto spark=[&](float u){
        return Offset(peak,std::cos(a)*v*u,(std::sin(a)*v-1.65f*u)*u,.47f*u*std::cos(3*a));
      };
      r.DrawEffectStreak(spark(std::max(0.f,t-.145f)),spark(t),.079f*alpha,{fire.x,fire.y,fire.z,alpha});
    }
  }
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,float time) {
  const auto player=scene.Player().position;
  const auto& l=scene.World().watch.light;
  if(!rpg::WorldMap::Offshore(player) && L::Dist(player,L::tower)>49)return;
  Platform(r,time);
  if(!rpg::WorldMap::Offshore(player))return;
  Outpost(r,l,time);
  Passage(r,l,time,!scene.World().watch.cutters.Offer());
  if(l.Fighting())Refraction(r,l,player,time);
  if(l.Paid() && scene.World().watch.cutters.Offer())Reply(r,l,time);
}
}
