#include "game/Game.h"
#include "game/ClassEffects.h"
#include "game/SpellVfx.h"
#include "game/CastEffects.h"
#include "game/ActorPresentation.h"
#include "engine/Renderer.h"
#include "platform/Win32Window.h"
#include <wincodec.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <limits>
#include <cstring>

namespace {
using namespace rpg;using namespace DirectX;using K=CombatVisualKind;
void Check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
using Pixels=std::vector<unsigned char>;
Pixels Capture(Renderer& r,const std::filesystem::path& path){
 Check(r.Capture(path.wstring())&&r.EndFrame(false),"Release capture");
 Microsoft::WRL::ComPtr<IWICImagingFactory> f;Microsoft::WRL::ComPtr<IWICBitmapDecoder> d;
 Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;Microsoft::WRL::ComPtr<IWICFormatConverter> c;
 Check(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&f))),"WIC");
 Check(SUCCEEDED(f->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&d))&&
  SUCCEEDED(d->GetFrame(0,&frame))&&SUCCEEDED(f->CreateFormatConverter(&c))&&SUCCEEDED(c->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)),"Read capture");
 Pixels p(std::size_t(r.Width())*r.Height()*4);Check(SUCCEEDED(c->CopyPixels(nullptr,r.Width()*4,UINT(p.size()),p.data())),"Pixels");return p;
}
double Difference(const Pixels& a,const Pixels& b){Check(a.size()==b.size(),"Dimensions");double sum=0;for(std::size_t i=0;i<a.size();++i)sum+=std::abs(int(a[i])-int(b[i]));return sum/a.size();}
void Tick(CombatEffects& fx,float time,int hz){while(time>1e-6f){const float dt=std::min(time,1.f/hz);fx.Advance(dt);time-=dt;}}
Simulation Hero(ClassId id){
 Simulation s;Check(s.Load("MEDITERRANEAN 3\n-4 5.2 50 0 3 90\n5 1 1 0\n4\n0 0 0 0\n"
 "100 -4 7 0 0 1 3 0 0\n101 4 9 0 0 1 3 0 0\n102 0 12 0 0 1 3 0 0\n"),"Hero");
 auto save=s.Save();const auto p=save.find("PROFILE ");save.replace(p,save.find('\n',p)-p,"PROFILE "+std::to_string(int(id))+" \"Tester\" 4 1 3");
 Check(s.Load(save),"Class");auto& e=const_cast<Enemy&>(s.Enemies()[0]);e.health=e.MaxHealth();e.looted=false;e.state=EnemyState::Idle;return s;
}
void TargetHeights(){
 for(auto kind:{EnemyKind::Raider,EnemyKind::Wolf,EnemyKind::Boar}){
  auto s=Hero(ClassId::Mage);auto& victim=const_cast<Enemy&>(s.Enemies()[0]);victim.kind=kind;victim.health=500;victim.attackCooldown=100;
  victim.position={-4,9.5f};victim.home=victim.position;const float expected=WorldMap::Height(victim.position)+victim.ContactHeight();
  Command c;c.selectActor=victim.id;c.ability=0;s.Update(.001f,c);
  bool release=false,hit=false;
  for(int n=0;n<600 && !hit;++n){s.Update(1.f/120,{});for(std::size_t i=0;i<s.VisualEventCount();++i){const auto& e=s.VisualEvents()[i];
    if(e.kind==K::SpellCast){release=true;Check(e.destinationHeight==victim.ContactHeight(),"Release did not snapshot target height");
     const auto end=CombatEffects::SpellTracePoint({-4,3,5.2f},e.destination,1,.28f,e.destinationHeight);
     Check(std::abs(end.y-expected)<.0001f,"Projectile endpoint missed target surface");}
    if(e.kind==K::Hit){hit=true;Check(std::abs(e.height-expected)<.0001f,"Hit does not match target surface");}
   }}
  Check(release && hit,"Height regression did not exercise an actual spell/contact");
 }
}
void Lighting(Renderer& r,const std::filesystem::path& out){
 visual::TransientLights a,b;
 for(int n=0;n<16;++n)a.Add({float(n%4),1,float(n/4)},2,{1,.4f,.1f},float(n%5+1),{});
 for(int n=15;n>=0;--n)b.Add({float(n%4),1,float(n/4)},2,{1,.4f,.1f},float(n%5+1),{});
 const auto ba=a.Block(),bb=b.Block();Check(a.Count()==4 && std::memcmp(&ba,&bb,sizeof(ba))==0,"Dense lights depend on order or exceed cap");
 a.Reset();a.Add({NAN,0,0},2,{1,1,1},1,{});a.Add({},-1,{1,1,1},1,{});a.Add({},1,{0,0,0},1,{});
 Check(a.Count()==0,"Invalid light entered pool");
 const auto frame=[&](visual::Material material,bool enabled,bool portrait=false,bool distant=false){
  r.SetCombatLightingEnabled(enabled);r.BeginFrame();Check(r.CombatLightCount()==0,"Light survived frame reset");r.SetCamera({3,2,-5},{0,1,0});
  r.AddCombatLight(distant?XMFLOAT3{30,2,-2}:XMFLOAT3{0,2,-2},4,{1,.25f,.055f},7);
  if(portrait)Check(r.BeginPortrait(0,0,1,1),"Light portrait");
  r.DrawMesh(visual::Mesh::Box,{0,1,0},{1,1,1},{.55f,.48f,.38f,1},material);
  if(portrait)Check(r.EndPortrait(),"End light portrait");
  r.DrawHudRect(.02f,.02f,.18f,.08f,{.3f,.4f,.5f,1});
 };
 for(auto material:{visual::Material::Stone,visual::Material::Metal,visual::Material::Cloth,visual::Material::Skin,visual::Material::Hair,visual::Material::Plain}){
  frame(material,false);Check(r.EndFrame(false),"Warm cloud/shadow caches");
  // Warm the readback path as well as the material. The very first
  // unlit capture can differ by one sky code even from a second unlit one.
  const auto tag=std::to_string(int(material));
  frame(material,false);Capture(r,out/("light-warm-"+tag+".png"));
  frame(material,false);const auto unlit=Capture(r,out/("light-off-"+tag+".png"));const auto draws=r.LastDrawCalls();
  frame(material,true);const auto lit=Capture(r,out/("light-on-"+tag+".png"));
  Check(r.LastDrawCalls()==draws,"Local lighting added draw calls");
  const bool frozen=material==visual::Material::Skin || material==visual::Material::Hair || material==visual::Material::Plain;
  Check(frozen?unlit==lit:Difference(unlit,lit)>.1,"Light invisible on receiver or changed frozen face material");
  for(unsigned y=15;y<45;++y)for(unsigned x=25;x<150;++x){const auto i=(y*r.Width()+x)*4;for(unsigned c=0;c<4;++c)Check(unlit[i+c]==lit[i+c],"Spell light tinted HUD");}
  frame(material,true,false,true);Check(Capture(r,out/("light-far-"+tag+".png"))==unlit,"Light escaped radius");
 }
 frame(visual::Material::Metal,false,true);const auto portrait=Capture(r,out/"portrait-unlit.png");
 frame(visual::Material::Metal,true,true);Check(Capture(r,out/"portrait-lit.png")==portrait,"World light leaked into portrait");
 r.SetCombatLightingEnabled(true);
 for(auto id:{ClassId::Mage,ClassId::Priest}){
  auto state=Hero(id);auto caster=castfx::Preview({},{0,1,0},0);
  CombatVisualEvent e;e.kind=K::HeavyHit;e.school=id;e.heavy=true;e.position={0,0};e.height=1;
  CombatEffects fx;fx.Emit(e);fx.Advance(.04f);
  r.BeginFrame();fx.Illuminate(r,state,caster);Check(r.CombatLightCount()==1 && r.EndFrame(false),"Contact light missing");
  caster.alive=false;r.BeginFrame();fx.Illuminate(r,state,caster);Check(r.CombatLightCount()==0 && r.EndFrame(false),"Dead caster retained light");
  caster.alive=true;Tick(fx,1,60);r.BeginFrame();fx.Illuminate(r,state,caster);Check(r.CombatLightCount()==0 && r.EndFrame(false),"Expired burst retained light");
 }
}
void EnemyPreparation(Renderer& r,const std::filesystem::path& out){
 const auto distance=[](XMFLOAT3 a,XMFLOAT3 b){return std::sqrt((a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y)+(a.z-b.z)*(a.z-b.z));};
 for(auto kind:{EnemyKind::Wraith,EnemyKind::Captain})for(unsigned mode:{0u,1u,2u}) {
  auto state=Hero(ClassId::Warrior);auto& enemy=const_cast<Enemy&>(state.Enemies()[0]);
  enemy.kind=kind;enemy.rank=1;enemy.health=enemy.MaxHealth();enemy.state=EnemyState::Pursuing;
  enemy.position={0,0};enemy.home=enemy.position;enemy.facing=.4f;enemy.bossAttack=mode;enemy.windup=enemy.WindupDuration()*.35f;
  presentation::Actor actor;actor.Reset(enemy);actor.motion.attack=.7f;
  actor.animation.pose.action.right={-.07f,.21f,.32f};actor.animation.pose.action.left={-.06f,.15f,.16f};
  // Reset the authoritative wind-up as well as the procedural overlay.
  // Copying the Frontier performance into the control would leave both
  // actors at the same authored key even with a zero legacy attack.
  auto relaxed=enemy;relaxed.windup=0;
  presentation::Actor still;still.Reset(relaxed);
  const auto socket=castfx::FromEnemy(enemy,actor);
  const float travel=distance(socket.right,castfx::FromEnemy(relaxed,still).right);
  std::cout<<"Charge "<<unsigned(kind)<<"/"<<mode<<" palm displacement "<<travel<<std::endl;
  Check(travel>.1f,"Hostile charge ignores animated arm");
  auto fallback=actor;fallback.frontier={};still.frontier={};still.animation.pose={};
  Check(distance(castfx::FromEnemy(enemy,fallback).right,castfx::FromEnemy(relaxed,still).right)>.1f,
        "Fallback hostile charge ignores animated arm");
  auto moved=enemy;moved.position={8,4};auto shifted=castfx::FromEnemy(moved,actor);
  Check(std::abs(shifted.focus.x-socket.focus.x-8)<1e-5f && std::abs(shifted.focus.z-socket.focus.z-4)<1e-5f &&
    std::abs(shifted.focus.y-socket.focus.y-(WorldMap::Height(moved.position)-WorldMap::Height(enemy.position)))<1e-5f,"Hostile socket ignores world translation/terrain");
  auto rotated=actor;rotated.motion.facing+=3.14159265f;const auto turn=castfx::FromEnemy(enemy,rotated);
  Check(std::abs(turn.focus.x+socket.focus.x)<1e-4f && std::abs(turn.focus.z+socket.focus.z)<1e-4f,"Hostile socket ignores actor facing");
  const auto begin=[&]{r.BeginFrame();r.SetCamera({3,2,-5},{0,1,0});};
  const auto tag=std::to_string(int(kind))+"-"+std::to_string(mode);
  begin();castfx::PrepareEnemy(r,enemy,socket);Check(r.EffectVertices()>100 && r.EffectVertices()<=360,"Hostile charge invisible or over its budget");
  const auto pixels=Capture(r,out/("enemy-charge-"+tag+".png"));
  begin();castfx::PrepareEnemy(r,enemy,socket);Check(Capture(r,out/("enemy-charge-repeat-"+tag+".png"))==pixels,"Rendering advances enemy preparation");
  for(float windup:{0.f,-1.f,enemy.WindupDuration()+.1f,std::numeric_limits<float>::quiet_NaN()}){auto cancelled=enemy;cancelled.windup=windup;begin();castfx::PrepareEnemy(r,cancelled,socket);
    Check(r.EffectVertices()==0 && r.EndFrame(false),"Interrupted/invalid cast retained preparation");}
  auto dead=socket;dead.alive=false;begin();castfx::PrepareEnemy(r,enemy,dead);Check(r.EffectVertices()==0 && r.EndFrame(false),"Dead enemy retained charge");
  CombatVisualEvent e;e.kind=kind==EnemyKind::Wraith?K::EnemyLance:K::EnemyExecution;e.position=enemy.position;e.facing=enemy.facing;
  auto origin=socket.focus;CombatEffects fx;fx.Emit(e,&origin);fx.Advance(.05f);
  // After the first empty cancellation frames the sky can still settle
  // on the third readback. Prime that first draw without ticking the
  // effect. The measured pair must stay bit-exact, including the sky.
  const int warmups=kind==EnemyKind::Wraith && mode==0?4:1;
  for(int n=0;n<warmups;++n) {
    begin();fx.Render(r);Capture(r,out/"enemy-socket-warm.png");
  }
  begin();fx.Render(r);const auto beam=Capture(r,out/("enemy-socket-release-"+tag+".png"));origin={30,40,50};
  begin();fx.Render(r);Check(Capture(r,out/("enemy-socket-frozen-"+tag+".png"))==beam,"Resolved beam follows a later socket change");
  // The same test must catch a real change of the launch point. Otherwise
  // a missing beam or an ignored socket would also pass the frozen pair.
  if(kind==EnemyKind::Wraith && mode==0) {
    auto control=std::make_unique<CombatEffects>();
    origin=socket.focus;origin.x+=1.f;
    control->Emit(e,&origin);control->Advance(.05f);
    begin();control->Render(r);
    Check(Difference(beam,Capture(r,out/"enemy-socket-offset.png"))>.01,"Moving the launch socket did not move the beam");
  }
 }
 // Exercise the real bind/update/render path at different frame rates and both
 // sides of contact, not only standalone particles with synthetic origins.
 for(int hz:{30,60,144}) {
  auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();Check(game.RestoreSnapshot(Hero(ClassId::Warrior).Save()),"Wraith fixture");
  auto& enemy=const_cast<Enemy&>(game.State().Enemies()[0]);enemy.kind=EnemyKind::Wraith;enemy.health=enemy.MaxHealth();
  enemy.position=enemy.home={-4,9};enemy.state=EnemyState::Pursuing;enemy.windup=.65f;enemy.attackCooldown=0;enemy.facing=3.14159265f;
  game.SetCameraOrbit(.85f,.5f,7);
  for(int n=0;n<int(.3f*hz);++n)game.ExecuteCommand({},1.f/hz);
  r.BeginFrame();game.Render(r);Capture(r,out/("world-wraith-charge-"+std::to_string(hz)+".png"));
  bool release=false;
  for(int n=0;n<hz && !release;++n){game.ExecuteCommand({},1.f/hz);for(std::size_t i=0;i<game.State().VisualEventCount();++i)release|=game.State().VisualEvents()[i].kind==K::EnemyLance;}
  Check(release && game.Effects().BurstCount()>0,"Authoritative wraith contact lost its beam");
  game.ExecuteCommand({},.035f);
  r.BeginFrame();game.Render(r);Capture(r,out/("world-wraith-release-"+std::to_string(hz)+".png"));
  const auto save=game.State().Save();r.BeginFrame();game.Render(r);Check(r.EndFrame(false) && save==game.State().Save(),"Hostile rendering mutates gameplay");
  Check(game.RestoreSnapshot(Hero(ClassId::Warrior).Save()) && game.Effects().BurstCount()==0,"Load retained hostile socket emission");
 }
}
void Native(Renderer& r,const std::filesystem::path& out){
 const auto begin=[&]{r.BeginFrame();r.SetCamera({6,6,-8},{0,.8f,1});
  r.DrawMesh(visual::Mesh::Terrain,{0,0,0},{1,1,1},{.23f,.25f,.22f,1},visual::Material::Stone);};
 for(K kind:{K::EnemyQuake,K::EnemyTempest,K::EnemyExecution,K::EnemyLance}){
  CombatVisualEvent e;e.kind=kind;e.position={0,0};e.facing=.3f;e.actor=200;
  for(float age:{.025f,.12f,.30f,.56f}){
   Pixels first;
   for(int hz:{30,60,144}){CombatEffects fx;fx.Emit(e);Tick(fx,age,hz);begin();fx.Render(r);
    Check(r.EffectVertices()<=1800,"One hostile release over budget");
    const auto image=Capture(r,out/("enemy-"+std::to_string(int(kind))+"-"+std::to_string(int(age*1000))+"-"+std::to_string(hz)+".png"));
    if(hz==30)first=image;else Check(Difference(first,image)<.03,"Release depends on refresh rate");
    Tick(fx,1.1f,hz);begin();fx.Render(r);Check(fx.BurstCount()==0 && r.EffectVertices()==0 && r.EndFrame(false),"Release failed to expire");
   }
  }
 }
 for(auto id:{ClassId::Mage,ClassId::Scout,ClassId::Priest})for(int ability:{0,1,5,12,13,14})for(float age:{.02f,.10f,.22f,.29f}){
  if(id==ClassId::Priest && ability>=8)continue;
  CombatVisualEvent e;e.kind=K::SpellCast;e.school=id;e.ability=ability;e.heavy=ability!=0 && ability!=12;
  e.position={-2,0};e.destination={2,2};e.flight=.24f;e.facing=.78f;const XMFLOAT3 origin{-2,1.35f,0};
  CombatEffects fx;fx.Emit(e,&origin);Tick(fx,age,60);begin();fx.Render(r);Check(r.EffectVertices()<1200,"Projectile over budget");
  Capture(r,out/("flight-"+std::to_string(int(id))+"-"+std::to_string(ability)+"-"+std::to_string(int(age*1000))+".png"));
 }
 for(auto id:{ClassId::Mage,ClassId::Scout,ClassId::Priest}){
  CombatVisualEvent e;e.kind=K::SpellCast;e.school=id;e.ability=id==ClassId::Priest?1:14;e.flight=.24f;e.destination={2,2};
  const XMFLOAT3 origin{-2,1.35f,0};Pixels first;
  for(int hz:{30,60,144}){CombatEffects fx;fx.Emit(e,&origin);Tick(fx,.13f,hz);begin();fx.Render(r);
   auto p=Capture(r,out/("flight-equal-"+std::to_string(int(id))+"-"+std::to_string(hz)+".png"));
   if(hz==30)first=p;else Check(Difference(first,p)<.03,"Projectile depends on refresh rate");}
  begin();for(float age:{-1.f,std::numeric_limits<float>::quiet_NaN(),.45f})classfx::Projectile(r,e,origin,age);
  Check(r.EffectVertices()==0 && r.EndFrame(false),"Invalid or expired projectile renders");
 }
 Pixels crowd;
 for(bool reverse:{false,true}){
  CombatEffects fx;for(int n=0;n<8;++n){const int id=reverse?7-n:n;CombatVisualEvent e;e.kind=K::EnemyTempest;e.actor=200+id;e.position={float(id%3)*.4f,float(id/3)*.4f};fx.Emit(e);}
  Tick(fx,.06f,60);begin();fx.Render(r);Check(r.EffectVertices()>=2800 && r.EffectVertices()<=3300,"Eight releases escaped crowd budget");
  const auto p=Capture(r,out/(reverse?"crowd-reversed.png":"crowd.png"));if(!reverse)crowd=p;else Check(crowd==p,"Release order changed compositing");
 }
}
void ScheduledWorld(Renderer& r,const std::filesystem::path& out){
 Check(r.Resize(1280,720),"Scheduled world size");
 for(auto school:{ClassId::Warrior,ClassId::Mage,ClassId::Scout,ClassId::Priest}){
  auto game=std::make_unique<Game>();game->Initialize();Check(game->RestoreSnapshot(Hero(school).Save()),"Scheduled world hero");
  auto& target=const_cast<Enemy&>(game->State().Enemies()[0]);
  target.position={-4,school==ClassId::Warrior?7.f:10.5f};target.home=target.position;target.health=500;target.attackCooldown=100;
  game->SetCameraOrbit(0,.95f,12);unsigned releases=0,contacts=0;
  for(unsigned frame=0;frame<40;++frame){
   Command command;if(frame==0){command.selectActor=100;command.ability=1;command.queueAttack=true;}
   const auto receipt=game->ExecuteFrame(command,.05f);game->TakeSoundEvents();
   Check(receipt.steps==6 && !receipt.boundary && !receipt.droppedEvents,"World frame escaped its six-step contract");
   const bool release=receipt.Has(K::SpellCast)||receipt.Has(K::HeavyStrike);
   const bool hit=receipt.Has(K::HeavyHit)||receipt.Has(K::Hit);releases+=release;contacts+=hit;
   if(!release && !hit)continue;
   const auto name="scheduled-"+std::to_string(int(school))+(hit?"-contact":"-release");
   const auto state=game->State().Save();const auto sequence=game->Scene().Sequence();
   Check(r.BeginFrame(),"Scheduled begin");game->Render(r);const auto first=Capture(r,out/(name+".png"));
   Check(r.BeginFrame(),"Scheduled repeat begin");game->Render(r);const auto second=Capture(r,out/(name+"-repeat.png"));
   Check(first==second && game->State().Save()==state && game->Scene().Sequence()==sequence,
     "Rendering advanced a multi-step frame or changed its receipts");
  }
  Check(releases==1 && contacts==1,"World frame lost an early release/contact or repeated a one-shot cast");
 }
}
void World(Renderer& r,const std::filesystem::path& out){
 Check(r.Resize(1600,900),"World size");
 for(unsigned mode:{0u,1u,2u}){
  auto storage=std::make_unique<Game>();auto& game=*storage;game.Initialize();Check(game.RestoreSnapshot(Hero(ClassId::Warrior).Save()),"Boss fixture");
  auto& boss=const_cast<Enemy&>(game.State().Enemies()[0]);boss.kind=EnemyKind::Captain;boss.rank=1;boss.health=boss.MaxHealth();boss.state=EnemyState::Pursuing;
  boss.windup=.01f;boss.bossAttack=mode;boss.facing=3.14159265f;game.SetCameraOrbit(.4f,.85f,11);
  game.ExecuteCommand({},.01f);bool released=false;for(std::size_t i=0;i<game.State().VisualEventCount();++i){auto k=game.State().VisualEvents()[i].kind;released|=k==K::EnemyQuake || k==K::EnemyTempest || k==K::EnemyExecution;}
  Check(released,"Boss did not actually release");
  for(int n=0;n<12;++n)game.ExecuteCommand({},.01f);
  const auto saved=game.State().Save();r.BeginFrame();game.Render(r);const auto a=Capture(r,out/("world-boss-release-"+std::to_string(mode)+".png"));
  r.BeginFrame();game.Render(r);const auto b=Capture(r,out/("world-boss-repeat-"+std::to_string(mode)+".png"));
  Check(a==b && saved==game.State().Save(),"Rendering mutates release/gameplay");
  Check(game.RestoreSnapshot(Hero(ClassId::Warrior).Save()) && game.Effects().BurstCount()==0,"Load retained release");
 }
 for(auto id:{ClassId::Mage,ClassId::Scout,ClassId::Priest})for(int ability:{0,1,5,13,14}){
  if(id==ClassId::Priest && ability>=8)continue;
  auto storage=std::make_unique<Game>();auto& game=*storage;game.Initialize();Check(game.RestoreSnapshot(Hero(id).Save()),"Player release fixture");
  auto& enemy=const_cast<Enemy&>(game.State().Enemies()[0]);enemy.position={-4,10.5f};enemy.home=enemy.position;enemy.attackCooldown=100;enemy.health=500;
  // The camera intentionally no longer collapses through roofs. The old low
  // eastern view hides this encounter behind one, so it cannot test receivers.
  game.SetCameraOrbit(0,.95f,12);Command cast;cast.selectActor=100;cast.ability=ability;game.ExecuteFrame(cast,.001f);
  bool released=false;for(int n=0;n<600 && !released;++n){game.ExecuteCommand({},1.f/120);for(std::size_t i=0;i<game.State().VisualEventCount();++i)released|=game.State().VisualEvents()[i].kind==K::SpellCast;}
  Check(released,"Actual player release missing");game.ExecuteCommand({},.025f);
  r.BeginFrame();game.Render(r);Capture(r,out/("world-player-release-"+std::to_string(int(id))+"-"+std::to_string(ability)+".png"));
  bool contact=false;for(int n=0;n<200 && !contact;++n){game.ExecuteCommand({},.01f);for(std::size_t i=0;i<game.State().VisualEventCount();++i){const auto k=game.State().VisualEvents()[i].kind;contact|=k==K::Hit || k==K::HeavyHit;}}
  Check(contact,"Released spell never reached target");game.ExecuteCommand({},.08f);
  r.BeginFrame();game.Render(r);Capture(r,out/("world-player-contact-"+std::to_string(int(id))+"-"+std::to_string(ability)+".png"));
  if(id!=ClassId::Scout){Check(r.CombatLightCount()>0,"Real world contact failed to submit lighting");
   r.SetCombatLightingEnabled(false);r.BeginFrame();game.Render(r);const auto unlit=Capture(r,out/("world-contact-unlit-"+std::to_string(int(id))+"-"+std::to_string(ability)+".png"));
   r.SetCombatLightingEnabled(true);r.BeginFrame();game.Render(r);const auto lit=Capture(r,out/("world-contact-lit-"+std::to_string(int(id))+"-"+std::to_string(ability)+".png"));
   Check(Difference(unlit,lit)>.001,"World spell light had no visible receivers");}
  for(int n=0;n<100;++n)game.ExecuteCommand({},.01f);
  Check(game.RestoreSnapshot(Hero(id).Save()),"Cancel fixture");cast={};cast.selectActor=100;cast.ability=1;game.ExecuteCommand(cast,.001f);
  cast={};cast.haltMovement=true;game.ExecuteCommand(cast,.001f);Check(game.Effects().BurstCount()==0,"Cancelled preparation emitted release");
 }
}
}
int main(int argc,char** argv){try{
 Check(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)),"COM");TargetHeights();
 const auto out=argc>1?std::filesystem::path(argv[1]):std::filesystem::path("combat-release-review");std::filesystem::create_directories(out);
 Win32Window window;Check(window.Create(GetModuleHandleW(nullptr),960,600,L"Combat release checks",false),"Window");
 Renderer r;Check(r.Initialize(window.GetHandle(),960,600),"Renderer");EnemyPreparation(r,out);Lighting(r,out);Native(r,out);World(r,out);ScheduledWorld(r,out);
 Check(r.ValidateDebugMessages(),"DirectX release warnings");std::cout<<"PASS: native release sequence, equal-time geometry, bounded lifetime, actual boss contacts and render/load isolation.\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
