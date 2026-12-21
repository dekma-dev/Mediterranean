#include "game/SustainedEffects.h"
#include "game/ClassEffects.h"
#include "game/CastEffects.h"
#include "game/ActorPresentation.h"
#include "game/AttackWarning.h"
#include "game/AttackSurface.h"
#include "game/SpellVfx.h"
#include "game/AttackMotion.h"
#include "engine/Renderer.h"
#include <algorithm>
#include <cmath>

namespace {
using namespace DirectX;using C=rpg::ClassId;using Art=Renderer::EffectArt;
constexpr float pi=3.14159265f,tau=2*pi;
float Unit(float x){return std::clamp(x,0.f,1.f);}
XMFLOAT3 Add(XMFLOAT3 a,XMFLOAT3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
XMFLOAT3 Ground(rpg::Vec2 p,float lift=.07f){return {p.x,rpg::WorldMap::Height(p)+lift,p.z};}
void Seal(Renderer& r,rpg::Vec2 p,float radius,float angle,XMFLOAT4 c){
  const auto at=[&](float x,float z){return Ground({p.x+(std::cos(angle)*x-std::sin(angle)*z)*radius,p.z+(std::sin(angle)*x+std::cos(angle)*z)*radius},.055f);};
  r.DrawEffectSurface(Art::Seal,at(-1,-1),at(-1,1),at(1,1),at(1,-1),c);
}
// The same three apertures grow during the prayer and close into a shell
// when the player releases early. Keep the centre clear at combat distance.
void LightWard(Renderer& r,const presentation::PlayerFrame& s,float facing) {
  const bool raised=s.prayerSeconds>0 && s.prayerWard>0;
  if(s.classId!=C::Priest || (!raised && !s.recovery))return;
  const float age=raised?rpg::Simulation::prayerDuration-s.prayerSeconds:s.recoveryProgress*1.5f;
  const float open=raised?combat::Smooth(age/.15f):0.f;
  const float fade=raised?combat::Smooth(s.prayerSeconds/.18f):combat::Smooth(s.recoveryProgress/.16f);
  const float radius=raised?.72f+.47f*open+.12f*std::sin(open*pi):.91f+.08f*s.recoveryProgress;
  const auto point=[&](float a,float radial,float y){
    const float x=s.position.x+std::sin(a)*radial,z=s.position.z+std::cos(a)*radial;
    const float foot=std::max(s.worldHeight-.21f,rpg::WorldMap::Height({x,z}));
    return XMFLOAT3{x,foot+(s.worldHeight-foot)*Unit(y*1.7f)+y,z};
  };
  const XMFLOAT4 light=raised?XMFLOAT4{.54f,.91f,1,fade}:XMFLOAT4{1,.78f,.36f,fade};
  Seal(r,s.position,1.34f*radius,age*.11f,{light.x,light.y,light.z,.60f*fade});
  // Each pair of ribs corresponds to one charge threshold. When raised the
  // tips converge over the head and the glass trails behind the leading edge.
  for(int n=0;n<6;++n){
    const float angle=facing+n*tau/6+age*(raised?.55f:.22f);
    const float charge=raised?1.f:combat::Smooth((s.recoveryProgress-.25f*(1+n%3)+.075f)/.075f);
    const float scale=raised?.24f+open*.76f:.10f+charge*.31f;
    const auto at=[&](float u,float side) {
      const float curve=std::sin(u*pi);
      const float width=(.42f+.08f*curve)*(1-u*u*u);
      const float dome=raised?1-.84f*u*u:.81f+.25f*curve;
      return point(angle+side*width,radius*(dome+.08f*curve),.085f+scale*u*2.35f);
    };
    for(int k=0;k<6;++k){
      const float u=k/6.f,v=(k+1)/6.f;
      const float a=fade*(.15f+.85f*charge);
      if(raised && k<5)r.DrawEffectRibbon(at(u,-1),at(u,1),at(v,1),at(v,-1),
        {.13f,.47f,.84f,a*.13f},1-u,1-v);
      for(int side:{-1,1})r.DrawEffectStreak(at(u,float(side)),at(v,float(side)),raised?.016f:.012f,
        {light.x,light.y,light.z,a*(raised?.74f:.91f)});
    }
    const auto jewel=at(raised?.58f:1.f,0);
    r.DrawEffectSprite(Art::Arcane,jewel,.115f,.135f,angle,{.95f,1,1,charge*fade*.91f});
    if(!raised)continue;
    for(int side:{-1,1}) {
      r.DrawEffectStreak(at(.36f,0),at(.56f,side*.54f),.012f,{.99f,.79f,.42f,fade*.9f});
      r.DrawEffectStreak(at(.56f,side*.54f),at(.76f,0),.012f,{1,.94f,.65f,fade*.76f});
    }
  }
  if(raised) {
    auto cap=point(0,0,.085f+2.35f*(.24f+.76f*open));
    r.DrawEffectSprite(Art::Arcane,cap,.28f,.22f,age,{.68f,.9f,1,.75f*fade});
    r.DrawEffectStreak(Add(cap,{0,-.2f,0}),Add(cap,{0,.3f,0}),.023f,{1,.96f,.72f,.95f*fade});
  }
}
void Barrier(Renderer& r,const presentation::PlayerFrame& s,float weight,float age,float facing){
  if(weight<=0)return;
  const auto p=s.position;const XMFLOAT3 root{p.x,s.worldHeight,p.z};
  const bool physical=s.classId==C::Warrior || s.classId==C::Engineer;
  const bool frost=s.classId==C::Mage;
  const float pulse=.85f+.15f*std::sin(age*2.3f),strength=Unit(s.barrier/12.f);
  auto color=frost?XMFLOAT4{.45f,.78f,1,weight*.66f*pulse}:classfx::Color(s.classId,weight*.44f*pulse);
  const int panels=physical?3:5;
  for(int n=0;n<panels;++n){
    const float a=facing+(physical?(n-1)*.37f:n*tau/panels+age*.16f),radius=physical?.55f:.66f;
    const XMFLOAT3 center=Add(root,{std::sin(a)*radius,physical?1.03f:.86f+std::sin(age*1.4f+n)*.04f,std::cos(a)*radius});
    const auto at=[&](float side,float up){return Add(center,{std::cos(a)*side,up,-std::sin(a)*side});};
    // Actual angled panels rather than camera-facing circles around the body.
    const float half=physical?.14f:.21f,h=physical?.29f:.43f;
    auto surface=color;surface.w*=frost?.65f+.30f*strength:.32f+.30f*strength;
    r.DrawEffectSurface(physical?Art::Slash:frost?Art::Ice:Art::Seal,at(-half,-h),at(-half,h),at(half,h),at(half,-h),surface);
    for(float side:{-1.f,1.f}){
      r.DrawEffectStreak(at(0,h),at(side*half,0),.012f,color);
      r.DrawEffectStreak(at(side*half,0),at(0,-h),.012f,color);
    }
  }
  if(!physical){auto c=color;c.w*=.62f;Seal(r,p,.85f,-age*.08f,c);}
  if(frost)for(int n=0;n<3;++n){const float a=age*.35f+n*tau/3;
    r.DrawEffectSprite(Art::Smoke,Add(root,{std::sin(a)*.45f,.22f,std::cos(a)*.45f}),.36f,.22f,a,
      {.43f,.63f,.78f,weight*.18f},true);
  }
}
void Evasion(Renderer& r,const presentation::PlayerFrame& s,float weight,float age,float facing){
  if(weight<=0)return;
  const auto p=s.position;const float y=s.worldHeight;
  for(int band=0;band<3;++band)for(int n=0;n<10;++n){
    const auto at=[&](float u){const float a=facing+pi+u*1.5f+band*.6f;
      const float radius=.46f+.06f*std::sin(age*3+band);
      return XMFLOAT3{p.x+std::sin(a)*radius,y+.24f+band*.29f+u*.08f,p.z+std::cos(a)*radius};};
    r.DrawEffectStreak(at(n/10.f),at((n+1)/10.f),.018f,{.58f,.77f,.68f,weight*.27f*std::sin((n+.5f)*pi/10)});
  }
}
void Landing(Renderer& r,const presentation::PlayerFrame& s) {
  const auto& preview=s.scoutExit;
  if(!preview.visible)return;
  const float dx=preview.end.x-s.position.x,dz=preview.end.z-s.position.z;
  const float length=std::hypot(dx,dz);
  if(length<.18f)return;
  const float sn=dx/length,cs=dz/length;
  const auto at=[&](float x,float z){
    return Ground({preview.end.x+cs*x+sn*z,preview.end.z-sn*x+cs*z},.105f);
  };
  const bool risky=preview.obstructed || preview.aim==rpg::CastFailure::Range || preview.aim==rpg::CastFailure::Cover;
  const XMFLOAT4 light=risky?XMFLOAT4{1,.32f,.12f,.92f}:XMFLOAT4{.62f,1,.49f,.9f};
  const auto trail=XMFLOAT4{light.x,light.y,light.z,.48f};
  // Low broken fletching on the slope, distinct from the continuous
  // hostile sector. The crossbar marks a physical stop.
  for(float side:{-1.f,1.f}) {
    for(int i=0;i<2;++i)r.DrawEffectStreak(at(.30f*side,-.25f-i*.19f),at(0,.02f-i*.19f),.062f,light);
    for(float d=.62f;d<length-.32f;d+=.46f)
      r.DrawEffectStreak(at(side*.16f,-d),at(side*.16f,-d-.25f),.036f,trail);
  }
  if(preview.obstructed)r.DrawEffectStreak(at(-.42f,.06f),at(.42f,.06f),.075f,light);
}
void Field(Renderer& r,const presentation::PlayerFrame& s){
  if(s.frostSeconds<=0 || s.health<=0)return;
  spellvfx::FrostField(r,s.frostPosition,5-s.frostSeconds,s.frostSeconds);
}
}

void SustainedEffects::Channel::Step(float remaining,float dt){
  const bool now=std::isfinite(remaining) && remaining>0;
  if(now && !active)age=0;
  age+=dt;active=now;
  const float target=now?Unit(remaining/.16f):0.f,step=dt/(now?.12f:.18f);
  weight+=std::clamp(target-weight,-step,step);
}
bool SustainedEffects::Actor::Matches(const presentation::ActorFrame& e) const {
  return id==e.id && kind==e.kind && rank==e.rank && home.x==e.home.x && home.z==e.home.z;
}
void SustainedEffects::Reset(){actors_={};player_={};school_=C::Count;}
std::size_t SustainedEffects::ActorCount() const {return std::count_if(actors_.begin(),actors_.end(),[](const Actor& a){return a.id!=0;});}
float SustainedEffects::Weight(rpg::EntityId id,int channel) const {
  if(channel<0 || channel>=4)return 0;
  if(id==0)return channel<2?player_[channel].weight:0;
  for(const auto& a:actors_)if(a.id==id)return a.channels[channel].weight;return 0;
}
void SustainedEffects::Update(const rpg::Simulation& s,float dt){presentation::SceneSnapshot scene;scene.Capture(s,0);Update(scene,dt);}
void SustainedEffects::Update(const presentation::SceneSnapshot& s,float dt){
  if(!std::isfinite(dt) || dt<=0)return;dt=std::min(dt,.05f);
  if(s.Player().classId!=school_){Reset();school_=s.Player().classId;}
  if(s.Player().health<=0){Reset();return;}
  player_[0].Step(s.Player().barrier>s.Player().prayerWard?1.f:0.f,dt);player_[1].Step(s.Player().evasionSeconds,dt);
  struct Candidate{const presentation::ActorFrame* enemy=nullptr;float distance=0;bool target=false;};
  std::array<Candidate,maxActors> selected{};std::size_t count=0;
  const auto before=[](const Candidate& a,const Candidate& b){return a.target!=b.target?a.target:a.distance!=b.distance?a.distance<b.distance:a.enemy->id<b.enemy->id;};
  const auto add=[&](const presentation::ActorFrame& e){
    if(e.health<=0 || e.state==rpg::EnemyState::Returning)return;
    const float distance=std::hypot(e.position.x-s.Player().position.x,e.position.z-s.Player().position.z);if(distance>30)return;
    bool old=false;for(const auto& a:actors_)if(a.Matches(e))for(const auto& c:a.channels)old|=c.weight>0;
    if(!old && e.snared<=0 && e.rooted<=0 && e.stunned<=0 && e.exposed<=0)return;
    Candidate c{&e,distance,s.Target() && s.Target()->id==e.id};std::size_t slot=0;
    while(slot<count && before(selected[slot],c))++slot;if(slot>=maxActors)return;
    for(auto i=std::min(count,maxActors-1);i>slot;--i)selected[i]=selected[i-1];selected[slot]=c;count=std::min(count+1,maxActors);
  };
  for(const auto& e:s.Combatants())add(e);
  for(const auto& e:s.Dummies())if(s.ShowsDummy(e))add(e);
  if(s.Sparring())add(s.Trainer());
  std::array<Actor,maxActors> next{};
  for(std::size_t i=0;i<count;++i){const auto& e=*selected[i].enemy;auto& a=next[i];
    for(const auto& old:actors_)if(old.Matches(e) && std::hypot(e.position.x-old.position.x,e.position.z-old.position.z)<1.f){a=old;break;}
    a.id=e.id;a.kind=e.kind;a.rank=e.rank;a.home=e.home;a.position=e.position;a.facing=e.facing;
    const float timers[]={e.rooted,e.snared,e.stunned,e.exposed};bool visible=false;
    for(int c=0;c<4;++c){a.channels[c].Step(timers[c],dt);visible|=a.channels[c].weight>0;}
    if(!visible)a={};
  }
  actors_=next;
}
void SustainedEffects::Render(Renderer& r,const rpg::Simulation& s,float time,float facing) const {Render(r,presentation::CapturePlayer(s),time,facing);}
void SustainedEffects::Render(Renderer& r,const presentation::PlayerFrame& s,float /*time*/,float facing) const {
  if(s.health<=0 || s.classId!=school_)return;
  const auto start=r.EffectVertices();
  LightWard(r,s,facing);
  if(s.prayerWard<=0 && !(s.classId==C::Priest && s.recovery))
    Barrier(r,s,player_[0].weight,player_[0].age,facing);
  Evasion(r,s,player_[1].weight,player_[1].age,facing);Field(r,s);Landing(r,s);
  for(const auto& a:actors_){
    if(!a.id || r.EffectVertices()-start>1700)continue;
    const bool beast=a.kind==rpg::EnemyKind::Boar || a.kind==rpg::EnemyKind::Wolf;
    const auto p=Ground(a.position);const float height=beast?1.05f:2.15f;
    const float root=a.channels[0].weight,snare=a.channels[1].weight,stun=a.channels[2].weight,exposed=a.channels[3].weight;
    if(root>0 || snare>0){
      const float weight=std::max(root,snare*.55f),age=root>0?a.channels[0].age:a.channels[1].age;
      if(s.classId==C::Scout && root>0) {
        // Three stakes lock onto the terrain and draw a crossed cord taut
        // around the legs. Unlike the mobile slow, this has a fixed footprint.
        const float pull=combat::Smooth(age/.19f);
        const float shock=std::sin(std::min(1.f,age/.28f)*pi);
        for(int n=0;n<3;++n) {
          const float theta=n*tau/3+a.id*.83f,sn=std::sin(theta),cs=std::cos(theta);
          const float radius=(beast?.74f:.56f)+.12f*(1-pull);
          const auto peg=Ground({p.x+sn*radius,p.z+cs*radius},.035f);
          const auto shaft=Add(peg,{sn*.16f,.43f*root,cs*.16f});
          r.DrawEffectStreak(peg,shaft,.032f,{.90f,.58f,.21f,.86f*root});
          for(float side:{-1.f,1.f}) {
            r.DrawEffectStreak(shaft,Add(shaft,{cs*.08f*side,-.12f*root,-sn*.08f*side}),
              .025f,{.86f,1,.48f,.85f*root});
            const auto knot=Add(p,{side*cs*.29f,.19f+pull*.16f,-side*sn*.29f});
            const auto mid=Add(peg,{(knot.x-peg.x)*.5f,(knot.y-peg.y)*.5f+.22f*(1-pull),(knot.z-peg.z)*.5f});
            const XMFLOAT4 cord{.68f,.97f,.33f,root*(.63f+.29f*shock)};
            r.DrawEffectStreak(peg,mid,.023f,cord);r.DrawEffectStreak(mid,knot,.023f,cord);
          }
          if(shock>0)r.DrawEffectSprite(Art::Sparks,peg,.39f*shock,.35f*shock,theta,{1,.95f,.38f,.86f*shock});
        }
      }else if(s.classId==C::Mage){
        for(int n=0;n<6;++n){const float angle=n*tau/6+a.id*.17f;
          const auto at=Add(p,{std::sin(angle)*.38f,.19f+root*.12f,std::cos(angle)*.38f});
          r.DrawEffectSprite(Art::Ice,at,.065f+root*.018f,.18f+root*.17f,std::sin(angle)*.25f,{.46f,.75f,1,weight*.63f});
        }
        const float cycle=std::fmod(age*.45f,1.f);r.DrawEffectSprite(Art::Smoke,Add(p,{0,.16f+cycle*.12f,0}),.52f,.20f,age*.12f,
          {.48f,.69f,.83f,weight*.18f*std::sin(cycle*pi)},true);
      }else{
        const auto color=s.classId==C::Scout?XMFLOAT4{.64f,.57f,.32f,weight*.55f}:classfx::Color(s.classId,weight*.43f);
        // Scout snares cross around the ankles; nature roots climb in a spiral.
        for(int strand=0;strand<3;++strand)for(int n=0;n<8;++n){
          const auto at=[&](float u){const float angle=strand*tau/3+u*(s.classId==C::Scout?4.f:2.4f);
            const float radius=.43f-u*.12f;return Add(p,{std::sin(angle)*radius,u*(root>0?.67f:.23f),std::cos(angle)*radius});};
          r.DrawEffectStreak(at(n/8.f),at((n+1)/8.f),.018f,color);
        }
      }
    }
    if(stun>0)for(int n=0;n<3;++n){const float angle=a.channels[2].age*2.2f+n*tau/3;
      r.DrawEffectSprite(Art::Sparks,Add(p,{std::sin(angle)*.27f,height,std::cos(angle)*.27f}),.08f,.075f,angle,
        {1,.72f,.27f,stun*.57f});}
    if(exposed>0){const float pulse=.8f+.2f*std::sin(a.channels[3].age*4);
      for(int n=0;n<4;++n){const float angle=n*pi*.5f+.35f;
        const auto at=Add(p,{std::cos(angle)*.35f,height*.53f+std::sin(angle)*.35f,0});
        r.DrawEffectSprite(Art::Slash,at,.13f,.045f,-angle,{1,.45f,.19f,exposed*.35f*pulse});}
    }
  }
}
void SustainedEffects::Warnings(Renderer& r,const rpg::Simulation& s,const std::vector<presentation::Actor>* actors){
  Warnings(r,presentation::CaptureWarnings(s),actors);
}
void SustainedEffects::Warnings(Renderer& r,const presentation::WarningBatch& chosen,const std::vector<presentation::Actor>* actors){
  static_assert(maxWarnings==presentation::WarningBatch::capacity);
  // One material describes the complete cone/annulus union and its safe holes.
  // Terrain grid cells and their diagonals exactly match the rendered floor.
  for(unsigned i=0;i<chosen.count;++i){const auto& row=chosen.rows[i];const auto& e=row.actor;
    const Renderer::AttackField field{row.reach,row.halfAngle,e.facing,row.inner,row.outer,
      Unit(1-e.windup/e.WindupDuration()),row.interruptible,row.threatens,row.advance,
      e.kind==rpg::EnemyKind::Boar && !e.followUp?Renderer::AttackTrace::Charge:
      e.kind==rpg::EnemyKind::Wolf?Renderer::AttackTrace::Bite:
      e.kind==rpg::EnemyKind::Wraith?Renderer::AttackTrace::Lance:Renderer::AttackTrace::Standard,row.cover};
    r.DrawAttackField({e.position.x,e.position.z},field,presentation::AttackSurface(e.position,field.Extent()));
  }
  for(unsigned i=0;i<chosen.count;++i){const auto& e=chosen.rows[i].actor;
    if(actors && (e.kind==rpg::EnemyKind::Wraith || e.Boss())){
      const auto actor=std::find_if(actors->begin(),actors->end(),[&](const presentation::Actor& a){return a.id==e.id;});
      if(actor!=actors->end())castfx::PrepareEnemy(r,e,castfx::FromEnemy(e,*actor));
    }
  }
}
