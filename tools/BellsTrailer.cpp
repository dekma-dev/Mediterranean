// Mediterranean — False Call. An in-engine short with an offline lighting
// pass. The entire timeline runs without loading or updating a player profile.
#include "tools/BellsFinish.h"
#include "engine/Renderer.h"
#include "game/Game.h"
#include "game/RenderFrame.h"
#include "game/MapArtwork.h"
#include "platform/Win32Window.h"
#include "tests/DrownedQuayFixture.h"
#include "tests/CounterFixture.h"
#include "tests/ArrowFixture.h"
#include "tests/PrayerFixture.h"
#include "tests/EmberFixture.h"
#include <cmath>
namespace bells {
using V=DirectX::XMFLOAT3;
using P=rpg::Vec2;
using Q=rpg::DrownedQuay;
using F=rpg::FeverWard;
using Camera=presentation::RenderFrame::Camera;
using C=ui::CharacterSelection::Control;
using O=rpg::WatchOrder;
enum Mode { World,Interface,Bronze,Map,Title };
enum Scene { First,Second,Village,Atlas,Order,Road,Cart,Lea,Roster,Sculpt,Eyes,
             March,Belfry,Miron,Ray,Bow,Counter,Fire,Prayer,Shatter,Silence,Shore,
             Watchtower,Warden,Wave,Storm,Keeper,Seal };
struct Cut {
 Scene scene;const char* name;float end;
 Mode mode=World;float speed=1,skip=0,night=.28f,ash=.25f;
};
constexpr Cut reel[]{
 {First,"bronze",2.5f,Bronze,1,0,0,1.25f},
 {Second,"summons",5,Bronze,1,0,0,1.25f},
 {Village,"dawnwatch",9.5f,World,1,0,.23f,.21f},
 {Atlas,"survey",11.5f,Map},
 {Order,"south",14,Map},
 {Road,"chase",15.75f,World,.65f,0,.53f,.68f},
 {Cart,"ambush",17.5f,World,.67f,0,.65f,.94f},
 {Lea,"infirmary",21,World,.84f,0,.78f,.51f},
 {Roster,"calling",23,Interface},
 {Sculpt,"portraits",25.5f,Interface},
 {Eyes,"eyes",27.5f,Interface},
 {March,"oath",29.5f,World,.54f,.04f,.37f,.64f},
 {Belfry,"belfry",31.5f,World,.75f,.25f,.67f,.84f},
 {Miron,"false-bell",33.5f,World,.5f,.86f,.7f,.87f},
 {Ray,"lock",35.5f,World,.71f,3.54f,.65f,.43f},
 {Bow,"arrow",37,World,.68f,.04f,.22f,.39f},
 {Counter,"riposte",38.75f,World,.72f,.77f,.41f,.47f},
 {Fire,"fire",40.5f,World,.72f,.28f,.35f,.65f},
 {Prayer,"prayer",42.25f,World,.69f,.93f,.41f,.47f},
 {Shatter,"fracture",44.5f,World,.54f,4.84f,.66f,.67f},
 {Silence,"echo",47.5f,Bronze,1,0,0,.17f},
 {Shore,"shore",50,World,.82f,.25f,.54f,.17f},
 {Watchtower,"beacon",51.5f,World,.74f,0,.56f,.44f},
 {Warden,"veles",53,World,.73f,.16f,.55f,.57f},
 {Wave,"breaker",55,World,.86f,3.1f,.6f,.45f},
 {Storm,"tidal-hit",57,World,.58f,4.3f,.65f,.48f},
 {Keeper,"survivor",60,World,.57f,0,.74f,.54f},
 {Seal,"title",66,Title,1,0,0,1.37f}
};
struct Driver {
 Input input;Input::Frame state{};
 Driver(){state.focused=true;state.width=width;state.height=height;}
 void Tick(Game& g){input.Update(state);g.Update(1./120,input,0);}
 void Click(Game& g,C c) {
   const auto b=ui::CharacterSelection::Bounds(c);const ui::Layout layout{float(width),float(height)};
   state.client={LONG(layout.x+(b.x+b.w*.5f)*layout.scale),LONG(layout.y+(b.y+b.h*.5f)*layout.scale)};
   state.down[VK_LBUTTON]=true;Tick(g);state.down[VK_LBUTTON]=false;Tick(g);
 }
};
inline V Place(P p,float h){return {p.x,rpg::WorldMap::Height(p)+h,p.z};}
inline V Add(V p,float x,float y,float z){return {p.x+x,p.y+y,p.z+z};}
inline V Lerp(V a,V b,float u){return Add(a,(b.x-a.x)*u,(b.y-a.y)*u,(b.z-a.z)*u);}
inline Camera Orbit(V target,float angle,float distance,float rise) {
 return {Add(target,std::sin(angle)*distance,rise,std::cos(angle)*distance),target,angle+3.141593f};
}
// Prepare the story states with real chapter inputs. Later cuts can jump
// to an exact phase without touching the user's saved roster.
struct Story {
 std::string cart,lea,court,quay,tower,battle,keeper;
 Story() {
   rpg::Simulation s;
   Check(s.Load(dawntest::Dawn()),"Dawn trail");
   s.Update(.01f,quaytest::Order(O::Bearings));
   for(int n=0;n<6000 && !s.Watch().wagon.Fighting();++n)s.Update(1.f/120,dawntest::Lead(s));
   Check(s.Watch().wagon.Fighting(),"Cart encounter");cart=s.Save();
   Check(s.Load(fevertest::Manifest()),"Lea");
   for(int n=0;n<7000 && !s.Watch().fever.Fighting();++n) {
     if(lea.empty() && s.Watch().fever.atCot && s.Watch().fever.phase==F::Phase::Counsel)lea=s.Save();
     s.Update(1.f/120,fevertest::Approach(s,true));
   }
   Check(!lea.empty() && s.Watch().fever.Fighting(),"Belfry");court=s.Save();
   Check(s.Load(quaytest::Chart(true)),"Drowned Quay");
   for(int n=0;n<12000 && !s.Watch().quay.Report();++n) {
     const auto q=s.Watch().quay;
     if(quay.empty() && q.stage==Q::Stage::Survey)quay=s.Save();
     if(tower.empty() && q.atTower && q.tide>6.04f)tower=s.Save();
     if(battle.empty() && q.Fighting())battle=s.Save();
     if(q.stage==Q::Stage::Rescue){keeper=s.Save();break;}
     s.Update(1.f/120,q.Fighting()?quaytest::Breakers(s,true):quaytest::Sail(s,true));
   }
   Check(!battle.empty() && !keeper.empty() && !tower.empty(),"Pier");
 }
};
struct Take {
 Game game;
 Driver driver;
 WorldView view;
 presentation::RenderFrame frame;
 ui::HudLayout layout;
 Cut cut;
 int tick=0;
 float yaw=0;
 Take(const Cut& c,const Story& story,const fs::path& out):cut(c) {
   game.Initialize();
   auto restore=[&](const std::string& data){Check(game.RestoreSnapshot(data),"Restore scene");};
   switch(c.scene) {
     case Road:case Counter:case March:restore(countertest::Start(1));yaw=-1.54f;break;
     case Cart:restore(story.cart);break;
     case Lea:restore(story.lea);break;
     case Roster:case Sculpt:case Eyes:
       game.ChooseCharacter(out/"studio"/"cast.save");driver.Tick(game);driver.Click(game,C::Create);
       driver.Click(game,c.scene==Roster?C::Class0:C::Class5);
       if(c.scene!=Roster) {
         driver.Click(game,C::Next);driver.Click(game,C::Female);
         if(c.scene==Eyes){driver.Click(game,C::Eyes);driver.Click(game,C::IrisDetail);}
       }
       for(int i=0;i<80;++i)driver.Tick(game);
       break;
     case Miron:case Belfry:case Ray:case Shatter:restore(story.court);break;
     case Bow:restore(arrowtest::Start(0));yaw=-1.54f;break;
     case Fire:restore(embertest::Start(0));yaw=-1.54f;break;
     case Prayer:restore(prayertest::Start(2));yaw=-1.54f;break;
     case Shore:restore(story.quay);break;
     case Watchtower:restore(story.tower);break;
     case Warden:case Wave:case Storm:restore(story.battle);break;
     case Keeper:restore(story.keeper);break;
     default:break;
   }
   game.TakeSoundEvents();
 }
 void Advance(float t,Movie* audio) {
   const int end=int(std::round((cut.skip+t*cut.speed)*120));
   for(;tick<end;++tick) {
     rpg::Command cmd;const auto& s=game.State();
     switch(cut.scene) {
       case Roster:case Sculpt:case Eyes:
         if(cut.scene==Roster && tick==80)driver.Click(game,C::Class5);
         if(cut.scene==Sculpt && tick==63)driver.Click(game,C::Preset1);
         if(cut.scene==Sculpt && tick==177)driver.Click(game,C::Preset3);
         if(cut.scene==Eyes && tick==80)driver.Click(game,C::Detail0Plus);
         driver.Tick(game);game.TakeSoundEvents();continue;
       case Bow:cmd=arrowtest::Input(0,tick,120);break;
       case Prayer:cmd=prayertest::Input(2,tick,120);break;
       case Fire:cmd=embertest::Input(0,tick,120);break;
       case Counter:cmd=countertest::Input(s,1,tick,120);break;
       case Road:cmd.movement={-.94f,.035f};cmd.sprint=true;break;
       case March:cmd.movement={-.72f,.24f};break;
       case Cart:cmd=dawntest::Lead(s);break;
       case Ray:case Miron:case Belfry:case Shatter:cmd=fevertest::Fight(s);break;
       case Wave:case Storm:case Warden:cmd=quaytest::Breakers(s,true);break;
       case Watchtower:cmd=quaytest::Sail(s,true);break;
       default:break;
     }
     game.ExecuteCommand(cmd,1.f/120);
     const auto events=game.TakeSoundEvents();
     if(audio && cut.mode==World && tick>=int(cut.skip*120))
       for(unsigned i=0;i<events.count;++i)audio->Effect(events.cues[i],cut.scene==Keeper?.085f:.19f);
   }
 }
 Camera Position(float u)const {
   const auto& p=game.Scene().Player();const V actor=Place(p.position,1.07f);
   const auto focus=[&](unsigned id,float lift){const auto* unit=game.Scene().FindActor(id);return unit?Place(unit->position,lift):actor;};
   switch(cut.scene) {
     case Village:return {Lerp({-20,14.5f,-25},{-6,7.8f,-17},u),Lerp({-1,2,-4},{4,1.2f,2},u)};
     case March:return Orbit(Add(actor,0,.33f,0),yaw+.76f-u*.43f,2.45f-u*.33f,-.47f+u*.21f);
     case Road:return Orbit(actor,yaw+1.8f+u*.55f,4.13f+u*.48f,-.36f+u*.26f);
     case Cart:return Orbit(Place(rpg::DawnTrail::cart,1.18f),-.97f+u*.69f,6.24f-u*1.86f,3.1f-u*1.71f);
     case Lea:return Orbit(Place(F::cot,1.14f),-2.81f+u*.87f,4.22f-u*1.38f,.89f-u*.29f);
     case Belfry:return Orbit(Place(F::bell[0],1.47f),-2.64f+u*.69f,2.16f+u*1.71f,-.31f+.22f*u);
     case Miron:return Orbit(focus(F::miron,1.53f),-1.19f-.81f*u,4.15f-1.21f*u,-.48f+.27f*u);
     case Ray:return Orbit(Place({38,66},1),2.42f+u*.46f,6.7f+1.15f*u,2.27f+u*1.61f);
     case Shatter:return Orbit(Place(F::bell[0],1.3f),-2.8f+.72f*u,3.81f+u*1.93f,.86f-u*.62f);
     case Bow:return Orbit(Add(actor,0,.25f,0),yaw+.53f+u*.73f,2.77f+u*.3f,.06f);
     case Counter:return Orbit(Lerp(actor,focus(413,.78f),.46f),yaw-1.14f-u*.93f,4.84f-.55f*u,.57f-u*.38f);
     case Fire:return Orbit(Lerp(actor,focus(413,.94f),.22f),yaw+2.11f+u*.62f,4.13f+u*.51f,.51f+u*.61f);
     case Prayer:return Orbit(Add(actor,0,.17f,0),yaw-1.04f+.81f*u,4.97f-1.84f*u,.85f-.96f*u);
     case Shore:return {Lerp({-34,7.2f,102},{-29,4.7f,107},u),{-18,1.06f,117}};
     case Watchtower:return Orbit(Place({-16,110},1.84f),1.94f+u*.41f,10.83f-u,3.47f-u*.71f);
     case Warden:return Orbit(focus(Q::first,1.53f),-2.2f-.74f*u,3.96f-u*.76f,-.53f+u*.16f);
     case Wave:return Orbit(Place({-21,115},.92f),2.64f+u*.43f,11.87f-u*1.45f,6.77f-u*2.46f);
     case Storm:return Orbit(Place({-21,111.9f},1.03f),1.56f+.96f*u,6.9f-u*1.79f,1.03f-u*.74f);
     case Keeper:return Orbit(Place({-21,123.31f},1.62f),3.96f-.43f*u,3.76f-u*2.23f,.28f-u*.19f);
     default:return {};
   }
 }
 void Paint(Renderer& r,float u,Pixels& pixels) {
   Check(r.BeginFrame(),"Frame");
   if(cut.mode==Interface)game.Render(r,true);
   else {
     auto cam=Position(u);
     cam.yaw=std::atan2(cam.target.x-cam.eye.x,cam.target.z-cam.eye.z);
     Check(game.CaptureRenderFrame(frame,false) && frame.Draw(r,view,layout,&cam),"Review camera");
     r.SetNight(cut.night);
     const auto& p=game.Scene().Player();
     r.AddCombatLight(Place(p.position,1.95f),4.2f,{1,.57f,.25f},2.35f);
     if(cut.scene==Keeper || cut.scene==Miron || cut.scene==Warden || cut.scene==Lea || cut.scene==Belfry) {
       r.AddCombatLight(Add(cam.target,-1.21f,.69f,-1.06f),4.6f,{1,.49f,.17f},cut.scene==Lea?1.12f:3.f);
       r.AddCombatLight(Add(cam.target,1.1f,1,.8f),4.3f,{.21f,.52f,.99f},cut.scene==Lea?1.53f:3.68f);
     }
   }
   Check(r.CapturePixels(pixels) && r.EndFrame(false),"Readback");
 }
};

int Run(const fs::path& out,const fs::path& shader,bool proof,int only) {
 fs::create_directories(out);
 auto story=std::make_unique<Story>();
 auto window=std::make_unique<Win32Window>();auto renderer=std::make_unique<Renderer>();
 Check(window->Create(GetModuleHandleW(nullptr),width,height,L"Mediterranean / False Call",false),"Window");
 Check(renderer->Initialize(window->GetHandle(),width,height),"Renderer");
 Finish finish(shader,BuildMapArtwork(rpg::WorldMap{}));
 std::unique_ptr<Movie> movie;
 if(!proof)movie=std::make_unique<Movie>(out/"Mediterranean-False-Call-RU.mp4");
 Pixels pixels;
 float start=0;
 for(const auto& cut:reel) {
   if(only>=0 && only!=cut.scene){start=cut.end;continue;}
   std::cout<<cut.name<<" "<<start<<" - "<<cut.end<<std::endl;
   std::unique_ptr<Take> take;
   if(cut.mode<=Interface)take=std::make_unique<Take>(cut,*story,out);
   const int count=int((cut.end-start)*fps);
   for(int n=0;n<count;++n) {
     const float local=n/float(fps),t=start+local,u=n/float(count);
     const bool key=n==count/2;
     if(proof && !key && n!=count*4/5 && n!=count/6)continue;
     if(take){take->Advance(local,movie.get());take->Paint(*renderer,u,pixels);}
     const float pulse=cut.scene==Shatter?std::exp(-std::abs(local-1.05f)*6):
       cut.scene==Storm?std::exp(-std::abs(local-1.44f)*12)*.53f:0;
     finish.Apply(pixels,{t,local,u,float(cut.mode),cut.end-start,cut.night,cut.ash,pulse,float(cut.scene),0,0,0});
     if(proof || key) {
       auto name=std::to_string(100+cut.scene)+"-"+cut.name;
       Still(out/(name+(key?"":n<count/2?"-a":"-b")+".png"),pixels,proof?3:1);
     }
     if(movie)movie->Write(pixels);
   }
   start=cut.end;
 }
 if(movie)movie->Finish();
 Check(renderer->ValidateDebugMessages(),"Renderer diagnostics");
 std::cout<<"PASS / "<<start<<" seconds"<<std::endl;
 return 0;
}
}
int wmain(int argc,wchar_t** argv)try {
 trailer::Check(argc>=3 && argc<=5,"BellsTrailer <output> <shader> [--proof [scene]]");
 const bool proof=argc>=4 && std::wstring(argv[3])==L"--proof";
 trailer::Check(argc==3 || proof,"Invalid capture arguments");
 trailer::Hr(CoInitializeEx(nullptr,COINIT_MULTITHREADED));trailer::Hr(MFStartup(MF_VERSION));
 const int rc=bells::Run(std::filesystem::absolute(argv[1]),argv[2],proof,argc==5?_wtoi(argv[4]):-1);
 MFShutdown();CoUninitialize();return rc;
} catch(const std::exception& e) {std::cerr<<e.what()<<std::endl;return 1;}
