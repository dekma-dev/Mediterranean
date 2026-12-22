#pragma once
#include "game/SaltMillView.h"

namespace tollview {
using namespace northview;
using T=rpg::Tollhouse;
using Stage=T::Stage;
using Q=rpg::Vec2;
using A=authored::Asset;
using E=Renderer::EffectArt;
using dawnview::Up;
using sealview::tau;
using sealview::Circle;
using quayview::Rope;
constexpr C slate{.29f,.315f,.342f,1},wine{.39f,.049f,.03f,1},wood{.165f,.093f,.065f,1};
constexpr C honey{1,.68f,.167f,.95f},sea{.255f,.95f,1,.97f},hot{1,.21f,.049f,.94f};

inline void Attendant(Renderer& r,Q pos,float yaw,float time,unsigned id,bool guard,bool captive) {
  CharacterOutfit wear{};
  wear.weapon=wear.helm=wear.armor=wear.shoulders=guard;
  wear.cloak=captive || guard;
  auto pose=animation::Idle(time,id*.017f);
  if(captive)pose.lean=.24f;
  auto actor=PrepareCharacter(0,0,wear,pose);
  if(!guard)actor.showHeldItems=false;
  DrawPreparedCharacter(r,pos,rpg::WorldMap::Height(pos),yaw,guard?slate:captive?wine:C{.15f,.34f,.284f,1},wear,actor,id);
}

// Suspended cloth, split hem, stitched gold chevron and iron suspension rod.
inline void Standard(Renderer& r,V pole,float time,float phase) {
  r.DrawSegment(Offset(pole,-.85f,0,0),Offset(pole,.85f,0,0),.069f,.069f,bronze,S::WornMetal);
  for(int i=0;i<9;++i) {
    const float u=(i-4)*.15f,length=2.64f-std::abs(u)*.98f;
    const float flap=.15f*std::sin(time*2+phase+u*4);
    r.DrawMesh(M::Box,Offset(pole,u,-length*.5f,-.081f+flap*.53f),{.155f,length,.062f},
      std::abs(i-4)==4?bronze:wine,S::WornCloth,0,-flap/length);
    r.DrawMesh(M::Box,Offset(pole,u,.23f-length,-.15f+flap),{.156f,.16f,.061f},bronze,S::WornCloth);
  }
  r.DrawSegment(Offset(pole,0,-.33f,-.23f),Offset(pole,0,-1.64f,-.23f),.084f,.112f,bronze,S::Metal);
  for(float s:{-1.f,1.f})r.DrawSegment(Offset(pole,0,-1.47f,-.23f),Offset(pole,.34f*s,-.81f,-.23f),.123f,.048f,bronze,S::Metal);
}

inline void CustomsHouse(Renderer& r,const T& t,float time) {
  const auto lamp=Up({-52,85},4.62f);
  for(float side:{-1.f,1.f}) {
    const Q station{-52+side*9.45f,82.4f};
    const auto base=Ground(station);
    const auto at=[&](float x,float y,float z){return Offset(base,x*side,y,z);};
    r.DrawMesh(M::Box,at(0,1.08f,0),{3.59f,5.1f,4.75f},slate,S::Stone);
    for(int n=0;n<6;++n) {
      r.DrawMesh(M::Box,at(0,3.67f+.246f*n,0),{3.54f-.49f*n,.26f,4.68f},wood,S::Wood);
      r.DrawMesh(M::Box,at(1.86f,1.73f,n*.73f-1.79f),{.14f,3.92f,.16f},wood,S::Wood);
    }
    for(float a:{-1.f,1.f}) {
      r.DrawMesh(M::Box,at(a*1.68f,1.96f,-2.47f),{.26f,4.46f,.38f},wood,S::Wood);
      for(int n=0;n<5;++n)r.DrawMesh(M::Box,at(a*(.24f+.48f*n),5.15f-.36f*n,0),
        {.7f,.23f,5.74f},slate,S::WornMetal,0,0,visual::ShadowMode::Cast,-a*side*.645f);
    }
    for(int n=-3;n<=3;++n) {
      r.DrawMesh(M::Box,at(n*.24f,2,-2.41f),{.208f,1.25f,.09f},{.9f,.435f,.112f,1},S::Glow);
      r.DrawMesh(M::Box,at(n*.24f+.11f,2,-2.45f),{.06f,1.5f,.13f},iron,S::ForgedSteel);
    }
    for(float y:{1.33f,2.7f,3.53f})r.DrawMesh(M::Box,at(0,y,-2.5f),{3.87f,.19f,.2f},wood,S::Wood);
    Standard(r,at(-1.53f,3.86f,-2.73f),time,side);
    Lantern(r,at(1.36f,2.83f,-2.68f),.08f*std::sin(time),time,false);
    for(int j=0;j<6;++j) {
      const Q p{-52+side*7.38f,86.f+2.34f*j};
      const auto hinge=Up(p,1.2f);
      r.DrawSegment(Up(p,-.17f),hinge,.18f,.18f,oak,S::Wood);
      if(j) {
        const auto to=Up({p.x,p.z-2.34f},1.2f);
        Rope(r,hinge,to,.27f,.048f);
        r.DrawSegment(Offset(hinge,0,-.84f,0),Offset(to,0,-.84f,0),.16f,.16f,wood,S::Wood);
      }
      if(j%2==1)Lantern(r,hinge,.067f*std::sin(j+time),time,false);
    }
    const auto post=Up({-52+side*3.1f,85},5.24f);
    r.DrawSegment(Offset(post,0,-5.63f,0),post,.31f,.33f,oak,S::Wood);
    r.DrawSegment(Offset(post,0,-1.6f,0),Offset(lamp,side*1.7f,.25f,0),.22f,.185f,oak,S::Wood);
    r.DrawSegment(post,Offset(lamp,0,.47f,0),.27f,.29f,wood,S::Wood);
    for(int i=0;i<4;++i) {
      const Q p{-52+side*(7.52f+.71f*(i%2)),88.45f+i*3.1f};
      r.DrawAuthoredAsset(i%2?A::Crate:A::Barrel,Ground(p),{1.2f,1.17f,1.15f},i*.7f);
      r.DrawAuthoredAsset(A::Pine,Ground({p.x+side*(4.31f+std::sin(i*7.f)),p.z+.41f}),{1.76f,2.35f,1.68f},i*1.43f);
    }
  }
  Lantern(r,Offset(lamp,0,.32f,0),.095f*std::sin(4*time),time,false);
  const auto desk=Ground(T::archive);
  r.DrawAuthoredAsset(A::Crate,desk,{1.24f,1,1},.11f);
  for(float s:{-1.f,1.f})r.DrawMesh(M::Box,Offset(desk,s*.21f,1.05f,-.11f),
    {.42f,.077f,.53f},{.83f,.721f,.46f,1},S::WornCloth,.16f,.21f,visual::ShadowMode::Cast,s*.21f);
  Attendant(r,{-53.15f,81.51f},2.61f,time,491,true,false);
  if(t.proof==T::Proof::Witness)Attendant(r,T::keeper,2.36f,time,492,false,false);
  if(t.stage!=Stage::Evidence)return;
  const auto evidence=t.Source();
  Circle(r,evidence,T::reach,t.Lit()?hot:honey,.116f);
  r.DrawEffectGlow(Up(evidence,2.28f),.66f,t.Lit()?hot:honey);
  if(t.proof==T::Proof::Warrant)return;
  const Q focus{t.Beam(),83};
  const auto spot=Up(focus,.078f);
  Circle(r,focus,2.22f,hot,.077f);
  for(int i=0;i<12;++i) {
    const auto edge=[&](int j){return Up({focus.x+2.22f*std::cos(tau*j/12),83+2.22f*std::sin(tau*j/12)},.09f);};
    r.DrawEffectRibbon(lamp,lamp,edge(i),edge(i+1),{1,.51f,.135f,.071f});
  }
  r.AddCombatLight(Offset(spot,0,1.01f,0),3.6f,{1,.46f,.1f},3.4f);
}

inline void CableLift(Renderer& r,const T& t,float time) {
  const Q cab=t.Coach();
  // At the end of the run the loaded carriage descends into the customs
  // vault. The two sliding grates meet flush with the court.
  const float lower=t.stage<Stage::Duel?0.f:t.Fighting() && !t.round?
    rpg::terrain::Smooth(t.clock/.93f):1.f;
  const auto base=Up(cab,-4.26f*lower);
  for(float s:{-1.f,1.f}) {
    for(int n=0;n<6;++n) {
      const float x=-52+s*(.14f+.242f*n+1.45f*(1-lower));
      for(int j=0;j<4;++j) {
        const Q slab{x,102.45f+j*1.01f};
        r.DrawMesh(M::Box,Up(slab,.039f),{.217f,.099f,1.031f},n%3?iron:bronze,S::WornMetal);
      }
    }
    const Q socket{-52+s*1.61f,104};
    if(lower>0 && lower<1)r.DrawEffectSprite(E::Smoke,Up(socket,.86f),2.4f,2.1f,time,{.78f,.59f,.35f,.46f});
  }
  const float lean=std::atan2(rpg::WorldMap::Height({cab.x,cab.z+1})-rpg::WorldMap::Height({cab.x,cab.z-1}),2.f);
  const auto at=[&](float x,float y,float z){return Offset(base,x,y*std::cos(lean)+z*std::sin(lean),z*std::cos(lean)-y*std::sin(lean));};
  for(int j=0;j<=24;++j) {
    const float z=85+.86f*j;
    r.DrawSegment(Up({-53.27f,z},.025f),Up({-50.73f,z},.025f),.178f,.178f,wood,S::Wood);
    if(j==24)break;
    for(float dx:{-.86f,0.f,.86f}) {
      const float h=dx?.11f:.19f;
      r.DrawSegment(Up({-52+dx,z},h),Up({-52+dx,z+.86f},h),dx?.125f:.067f,dx?.125f:.067f,dx?iron:bronze,S::ForgedSteel);
    }
  }
  if(lower<1)for(float s:{-1.f,1.f}) {
    for(float d:{-1.f,1.f}) {
      const auto wheel=[&](int n,float rad) {
        float a=n*tau/12-t.Escape()*48.f;
        return at(s*.86f,.505f+rad*std::sin(a),d*1.143f+rad*std::cos(a));
      };
      for(int n=0;n<12;++n) {
        r.DrawSegment(wheel(n,.38f),wheel(n+1,.38f),.13f,.131f,iron,S::ForgedSteel);
        if(!(n%3))r.DrawSegment(wheel(n,0),wheel(n,.38f),.073f,.075f,bronze,S::Metal);
      }
      r.DrawSegment(at(s*1.06f,.72f,d*1.48f),at(s*1.06f,2.91f,d*1.48f),.14f,.14f,bronze,S::Metal);
    }
    for(int i=-3;i<=3;++i)
      r.DrawMesh(M::Box,at(s,1.31f,i*.44f),{.19f,1.13f,.426f},wood,S::Wood,0,-lean);
    for(float z:{-1.56f,1.56f})r.DrawMesh(M::Box,at(0,1.32f,z),{2.15f,1.23f,.18f},wine,S::WornCloth,0,-lean);
    Lantern(r,at(s*.92f,2.74f,-1.72f),t.Racing()?.14f*std::sin(time*7):0,time,false);
    for(int n=-4;n<=4;++n)r.DrawSegment(at(s*1.04f,1.86f,.335f*n),at(s*1.04f,2.83f,.335f*n),.054f,.054f,iron,S::Metal);
  }
  if(lower<1) {
  r.DrawMesh(M::Box,at(0,.752f,0),{2.41f,.205f,3.42f},oak,S::Wood,0,-lean);
  r.DrawMesh(M::Box,at(0,2.9f,0),{2.55f,.23f,3.71f},iron,S::ForgedSteel,0,-lean);
  r.DrawMesh(M::Box,at(0,3.07f,0),{2.21f,.15f,3.34f},wine,S::WornCloth,0,-lean);
  r.DrawAuthoredAsset(A::Chest,at(0,.86f,0),{1.58f,1.33f,1.42f},0);
  for(int n=-2;n<=2;++n) {
    r.DrawSegment(at(n*.4f,.91f,-1.688f),at(n*.4f,1.94f,-1.688f),.059f,.059f,bronze,S::WornMetal);
    r.DrawMesh(M::Sphere,at(n*.4f,1.834f,-1.712f),{.076f,.076f,.076f},bronze,S::Metal);
  }
  }
  if(t.Racing()) {
    for(float s:{-1.f,1.f})for(int j=0;j<8;++j) {
      float v=std::fmod(time*2.38f+.217f*j,1.f);
      const auto spark=at(s*(.89f+.2f*v),.21f+.41f*v*(1-v),-.91f-v*1.74f);
      r.DrawEffectStreak(spark,Offset(spark,0,.043f,.19f),.042f,{1,.49f,.067f,1-v});
    }
  }
  for(int i=0;i<3;++i) {
    const Q p=i?T::brakes[i-1]:T::lever;
    const auto foot=Up(p,.66f);
    const bool down=i?unsigned(i)<=t.catches:t.stage>Stage::Ready;
    const bool lit=i?t.Racing() && t.catches==unsigned(i-1):t.stage==Stage::Ready;
    r.DrawMesh(M::Box,Offset(foot,0,-.31f,0),{.62f,.83f,.67f},iron,S::WornMetal);
    for(float y:{-.48f,.082f})r.DrawMesh(M::Box,Offset(foot,0,y,0),{.693f,.073f,.728f},bronze,S::WornMetal);
    r.DrawMesh(M::Sphere,Offset(foot,0,.138f,0),{.36f,.27f,.34f},oak,S::Wood);
    const auto tip=Offset(foot,0,.72f,down?.51f:-.51f);
    r.DrawSegment(foot,tip,.086f,.111f,bronze,S::Metal);
    r.DrawSegment(Offset(tip,-.31f,0,0),Offset(tip,.31f,0,0),.167f,.168f,down?sea:lit?honey:wine,lit || down?S::Glow:S::Wood);
    if(lit) {
      Circle(r,t.goal,T::reach,honey,.136f);
      r.AddCombatLight(tip,3.2f,{1,.625f,.14f},2.6f);
      r.DrawEffectGlow(tip,1.12f,honey);
    }
    if(i) {
      const auto post=Up({p.x+(i==1?-1.41f:1.41f),p.z},3.6f);
      r.DrawSegment(Offset(post,0,-4.12f,0),post,.24f,.26f,wood,S::Wood);
      Standard(r,post,time,float(i));
    }
  }
}

// The outline and shadow sample the same expanding half-width used by
// the simulation. Stop each span at the court rim, even on sloped ground.
inline void ShieldCourt(Renderer& r,const T& t,float time) {
  for(int n=0;n<32;++n) {
    const auto ring=[&](int i,float rad) {
      const float a=i*tau/32;
      return Up({T::centre.x+rad*std::sin(a),T::centre.z+rad*std::cos(a)},.055f);
    };
    for(float rad:{12.28f,6.2f,1.51f})r.DrawSegment(ring(n,rad),ring(n+1,rad),.11f,.103f,n%4?iron:bronze,S::Metal);
    if(n%4==0)r.DrawSegment(ring(n,1.51f),ring(n,6.2f),.078f,.087f,bronze,S::Metal);
  }
  for(int side=0;side<4;++side) {
    const auto q=T::Local(side,T::tower,T::offset);
    const auto ground=Ground(q);
    const auto muzzle=Offset(ground,0,4.91f,0);
    const float yaw=side*tau/4;
    const bool armed=t.Fighting() && int(t.round%4)==side;
    r.DrawAuthoredAsset(A::Tower,ground,{1.31f,1.34f,1.31f},yaw);
    const auto pos=[&](float u,float h,float v) {
      const auto p=T::Local(side,u,T::offset+v);
      return V{p.x,muzzle.y+h,p.z};
    };
    r.DrawSegment(pos(14,0,0),pos(11.61f,-.41f,0),.28f,.165f,oak,S::Wood);
    for(float s:{-1.f,1.f}) {
      r.DrawSegment(pos(12.17f,-.295f,0),pos(13.05f,-.23f,1.23f*s),.156f,.065f,bronze,S::Metal);
      r.DrawSegment(pos(13.05f,-.23f,1.23f*s),pos(13.8f,0,0),.022f,.022f,wood,S::Wood);
      Lantern(r,pos(12.95f,-.41f,1.23f*s),.06f*std::cos(time*2),time,armed);
    }
    if(armed)r.DrawEffectGlow(pos(11.61f,-.41f,0),2.f,hot);
    const float lift=armed?std::min(1.f,t.clock*3.f):0;
    const auto shield=[&](float v,float h) {return Up(T::Local(side,T::wall,T::offset+v),.078f+lift*h);};
    r.DrawSegment(shield(-T::half,0),shield(T::half,0),.16f,.16f,iron,S::ForgedSteel);
    if(!armed)continue;
    for(int i=-4;i<=4;++i) {
      float v=i*.3f,y=1.78f-.23f*std::abs(v);
      r.DrawSegment(shield(v,0),shield(v,y),.32f,.32f,i%2?wood:oak,S::Wood);
      r.DrawSegment(shield(v,y),shield(v,y+.157f),.355f,.28f,bronze,S::WornMetal);
    }
    for(float y:{.39f,1.29f})r.DrawSegment(shield(-T::half,y),shield(T::half,y),.175f,.174f,bronze,S::Metal);
    r.DrawEffectGlow(shield(0,1.21f),1.19f,sea);
    r.AddCombatLight(shield(0,1.5f),4.5f,{.067f,.68f,.97f},3.2f);
    const float power=1-t.Remaining()/t.Interval();
    const auto p=[&](float u,float s,float h) {
      return Up(T::Local(side,u,T::offset+s*T::Width(u)),h);
    };
    for(int i=-10;i<6;++i) {
      const float u=float(i);
      r.DrawEffectRibbon(p(u,-1,.119f),p(u,1,.119f),p(u+1,-1,.119f),p(u+1,1,.119f),{.06f,.87f,1,.215f});
      for(float s:{-1.f,1.f})r.DrawEffectStreak(p(u,s,.14f),p(u+1,s,.14f),.096f,sea);
    }
    for(int j=-6;j<=6;++j) {
      if(j>=0 && j<=3)continue;
      const auto a=T::Local(side,-7,float(j)*1.51f);
      const auto b=T::Local(side,7,float(j)*1.51f);
      r.DrawEffectStreak(Up(a,.21f),Up(b,.21f),.103f,{1,.16f,.05f,.12f+power*.56f});
    }
    const auto danger=hot;
    Circle(r,T::centre,T::radius,danger,.09f+power*.13f);
    Circle(r,T::centre,11.97f,honey,.091f,power);
    if(t.Remaining()<1.55f)for(int j=0;j<11;++j) {
      const auto target=T::Local(side,3.f,j*1.5f-7.5f);
      r.DrawEffectStreak(pos(11.55f,-.44f,0),Up(target,.16f),.038f,{1,.23f,.045f,.47f});
    }
  }
  if(t.flash>0 && t.Fighting()) {
    const auto launch=Up(T::Local(t.previous,T::tower,T::offset),4.91f);
    for(int i=0;i<44;++i) {
      const float v=10.79f*std::sin(i*2.399f),u=std::sqrt(124.f-v*v)*std::cos(i*1.37f);
      auto dest=T::Local(t.previous,u,v);
      const bool stopped=T::Sheltered(dest,t.previous);
      if(stopped)dest=T::Local(t.previous,T::wall,T::offset+(v-T::offset)*(T::tower-T::wall)/(T::tower-u));
      const auto end=Up(dest,stopped?.96f:.09f);
      const float age=1-t.flash;
      const auto bolt=[&](float a){
        float f=std::clamp(a*2.7f-i%5*.057f,0.f,1.f);
        return Offset(launch,(end.x-launch.x)*f,(end.y-launch.y)*f+2.42f*f*(1-f),(end.z-launch.z)*f);
      };
      const C light=stopped?sea:honey;
      r.DrawEffectStreak(bolt(age-.16f),bolt(age),.113f,light);
      if(age>.47f)r.DrawEffectSprite(E::Smoke,end,.92f,1.47f,.27f*i,{light.x,light.y,light.z,t.flash*.75f});
    }
    defenceview::Shatter(r,Up(T::Local(t.previous,T::wall,T::offset),.49f),t.flash,!t.blocked,1.17f);
  }
}

inline void Draw(Renderer& r,const presentation::SceneSnapshot& scene,float time) {
  const auto& t=scene.World().watch.toll;
  const auto hero=scene.Player().position;
  if(T::Dist(hero,{-52,98})>47.f)return;
  CustomsHouse(r,t,time);
  CableLift(r,t,time);
  if(T::Dist(hero,T::centre)>37)return;
  ShieldCourt(r,t,time);
  // A split barrier pulls apart at the start of the duel. No overhead beam
  // across the camera's sightline when the combatants enter the yard.
  for(float s:{-1.f,1.f}) {
    const Q q{-52+s*6.16f,100.6f};
    const auto foot=Ground(q);
    for(int n=0;n<7;++n)
      r.DrawMesh(M::Box,Offset(foot,0,n*.65f-.24f,0),{1.29f+(n%3==0?.23f:0.f),.636f,1.38f},slate,S::Stone);
    Standard(r,Offset(foot,0,4.14f,-.79f),time,s);
    const float opening=t.stage<Stage::Duel?0:t.Fighting() && !t.round?rpg::terrain::Smooth(t.clock/.82f):1;
    const float zGate=105.88f;
    const float nearX=-52+s*(1.14f+4.6f*opening);
    if(opening<1)for(int n=0;n<10;++n) {
      const Q p{nearX+s*n*.405f,zGate};
      const float top=(1-opening)*(t.stage==Stage::Sealed?1.86f:1.06f);
      r.DrawSegment(Up(p,-.17f),Up(p,top),.169f,.164f,iron,S::ForgedSteel);
      r.DrawSegment(Up(p,top),Up(p,top+.27f),.25f,.01f,bronze,S::Metal);
      if(n>0)r.DrawSegment(Up(p,top*.65f),Up({p.x-.41f*s,p.z},top*.65f),.221f,.19f,oak,S::Wood);
    }
    for(int j=0;j<6;++j) {
      const Q p{-52+s*(1.03f+2.04f*j),125.76f};
      const auto foundation=Ground(p);
      const float height=3.36f+.3f*std::sin(j*3.82f);
      r.DrawMesh(M::Box,Offset(foundation,0,height*.5f-.61f,0),{2.07f,height+1.18f,2.36f},slate,S::Stone);
      r.DrawMesh(M::Box,Offset(foundation,0,height-.04f,0),{2.16f,.32f,2.6f},iron,S::Stone);
      r.DrawMesh(M::Box,Offset(foundation,0,height+.62f,0),{1.23f,1.24f,2.36f},slate,S::Stone);
      if(j%3==0)Standard(r,Offset(foundation,0,height+.96f,-1.41f),time,s*j);
      else if(j%3==2)Lantern(r,Offset(foundation,0,height-.13f,-1.43f),.07f,time,false);
    }
    Lantern(r,Offset(foot,0,2.52f,-.91f),.06f*std::cos(time),time,false);
    for(int i=0;i<5;++i) {
      const Q rock{-52+s*(14.7f+.82f*std::sin(i*7.f)),101+5.1f*i};
      r.DrawMesh(M::Rock,Up(rock,-1),{4.5f,5.05f+std::sin(i*8.f),6.7f},slate,S::Stone,i*.339f);
      r.DrawAuthoredAsset(A::Pine,Up(rock,1.6f),{2,2.48f,2.13f},i*.71f);
    }
  }
  if(t.stage==Stage::Sealed)Circle(r,T::gate,T::reach,honey,.109f);
  if(t.stage==Stage::Arrest || t.stage==Stage::Terms) {
    const float facing=std::atan2(hero.x-T::dock.x,hero.z-T::dock.z);
    Attendant(r,T::dock,facing,time,493,false,true);
    r.AddCombatLight(Up({-49.8f,104.43f},2.4f),4.1f,{1,.68f,.31f},1.62f);
    Attendant(r,{-48.79f,104.82f},-1.76f,time,494,true,false);
    Circle(r,T::dock,T::reach,honey,.09f);
  }
}
}
