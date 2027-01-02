#include "game/Game.h"
#include "engine/Engine.h"
#include "engine/Audio.h"
#include "game/MapArtwork.h"
#include "game/Localization.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <vector>
#include "tests/EmberFixture.h"
#include "tests/PealFixture.h"
#include "tests/LanternFixture.h"
#include "tests/BreadFixture.h"
#include "tests/TrailCampFixture.h"
#include "tests/TuskFixture.h"
#include "tests/WolfFixture.h"
#include "tests/WatchFixture.h"
#include "tests/ArrowFixture.h"
#include "tests/PrayerFixture.h"
#include "tests/SaltCuttersFixture.h"
#include "tests/TideLedgerFixture.h"
#include <fstream>
#include <iterator>
#include "engine/Renderer.h"
#include "platform/Win32Window.h"
#include <cmath>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <limits>

struct ExecutionTestAccess {
 static int Session(Engine& e,const Engine::Playback& playback) {
   e.audio_=std::make_unique<Audio>();
   if(!e.audio_->Initialize(true))throw std::runtime_error("Muted XAudio2 mixer unavailable");
   e.game_->SetAudioAvailable(true);
   const auto result=e.RunLoop(playback);
   if(!e.audio_->Stats().submitted || e.audio_->Stats().rejected || e.audio_->SpatialUpdateErrors())
     throw std::runtime_error("Audio delivery during travel");
   if(!e.renderer_->ValidateDebugMessages())throw std::runtime_error("Travel graphics validation");
   return result;
 }
};
namespace {
void Check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
struct Driver {
 std::unique_ptr<Game> game=std::make_unique<Game>();Input input;Input::Frame frame;
 Driver(){game->Initialize();frame.focused=true;frame.client={630,300};frame.screen=frame.client;frame.relativeMouse=true;Step();}
 void Step(float dt=1.f/60,float wheel=0){input.Update(frame);game->Update(dt,input,wheel);}
 void Settle(){frame.mouseX=frame.mouseY=0;for(int n=0;n<60;++n)Step();}
 void Button(int key,bool held){frame.down[key]=held;Step();}
 void Point(LONG x,LONG y){frame.client={x,y};frame.screen=frame.client;}
};
constexpr std::array<rpg::Vec2,4> destinations{{{-68,74},{53,100},{73,-91},{-111,111}}};

// Wall-clock counterpart to the fixed-tick trip below. No foreground window,
// user input, live save or audible output. Keep engine pacing, message
// dispatch, render admission, audio mixing and the regular session report.
void ProvinceSession(bool repeatMarsh=false) {
 Engine e;
 Check(e.Initialize(GetModuleHandleW(nullptr),1920,1080,false,false),"Session startup");
 e.ProfileSession(repeatMarsh?L"mirestead-session.txt":L"province-session.txt");
 std::string initial;
 size_t leg=0,next=0;
 std::vector<rpg::Vec2> route;
 double elapsed=0,arrived=-1;
 int frames=0;
 // The playback callback is inside input-to-present timing. Even a single
 // flushed line can block on a redirected console or a busy volume.
 struct Setup {
   double restoreMs=0,pathMs=0,arrival=0;
   rpg::Vec2 reached{};
   int frames=0;
 };
 std::array<Setup,destinations.size()> setup{};
 const auto play=[&](Game& game,Input::Frame& frame,double dt) {
   const auto& s=game.State();
   if(arrived>=0 && elapsed-arrived>=3) {
     auto& done=setup[leg];
     done.reached=s.Player();done.arrival=arrived;done.frames=frames;
     if(++leg==destinations.size())return false;
     route.clear();elapsed=0;arrived=-1;frames=0;next=0;
   }
   if(route.empty()) {
     if(initial.empty())initial=s.Save();
     using Clock=std::chrono::steady_clock;
     const auto begin=Clock::now();
     Check(game.RestoreSnapshot(initial),"Session reset");
     const auto restored=Clock::now();
     route=s.Map().FindPath(s.Player(),repeatMarsh?destinations.back():destinations[leg],.45f);
     setup[leg]={std::chrono::duration<double,std::milli>(restored-begin).count(),
                 std::chrono::duration<double,std::milli>(Clock::now()-restored).count()};
     Check(!route.empty(),"Missing session route");
   }
   Check(elapsed<45 && ++frames<6000,"Trip did not reach the destination");
   const auto p=s.Player();
   while(next<route.size() && std::hypot(p.x-route[next].x,p.z-route[next].z)<.60f)++next;
   if(next<route.size()) {
     const auto goal=route[next];
     game.SetCameraOrbit(std::atan2(goal.x-p.x,goal.z-p.z),.38f+std::sin(float(elapsed)*.54f)*.14f,10);
   } else {
     if(arrived<0)arrived=elapsed;
     game.SetCameraOrbit(float(elapsed)*1.32f,.36f,10);
   }
   frame.focused=frame.relativeMouse=true;
   frame.width=1920;frame.height=1080;frame.client=frame.screen={945,450};
   auto& keys=frame.down;
   keys['W']=elapsed>.4 && next<route.size();keys[VK_SHIFT]=true;
   const auto tick=[&](double at,double period=60.) {
     return elapsed+dt>=at && (elapsed<at || int((elapsed+dt-at)/period)>int((elapsed-at)/period));
   };
   keys[VK_TAB]=tick(.55,2);keys['1']=tick(.8,.62);keys[VK_SPACE]=tick(1.3,2.4);
   keys['Q']=s.Health()<65 && tick(.7,.5);keys['N']=tick(5) || tick(8);
   elapsed+=dt;
   return true;
 };
 Check(ExecutionTestAccess::Session(e,play)==0 && leg==destinations.size(),"Incomplete engine playback");
 for(size_t i=0;i<setup.size();++i){
   const auto& done=setup[i];
   std::cout<<"Reached "<<done.reached.x<<","<<done.reached.z<<" at "<<done.arrival<<" s, "<<done.frames<<" frames total\n"
            <<"Leg "<<i+1<<" snapshot / route ms "<<done.restoreMs<<" / "<<done.pathMs<<'\n';
 }
}
// Opt-in hardware run. Use real input, simulation, map guidance and both
// action rows. Measure DX11 Present separately from Game::Update. Never
// assert a machine-specific frame rate or generate captures during timing.
void ProvinceWalk() {
 using Clock=std::chrono::steady_clock;
 const auto elapsed=[](auto start) {return std::chrono::duration<double,std::milli>(Clock::now()-start).count();};
 Win32Window window;Renderer renderer;Driver d;
 Check(window.Create(GetModuleHandleW(nullptr),1920,1080,L"Province route",false) &&
   renderer.Initialize(window.GetHandle(),1920,1080),"Route renderer");
 const auto& s=d.game->State();
 Check(PrepareMapArtwork(renderer,s.Map()),"Prepare province map");
 const auto startState=s.Save();
 std::cout<<renderer.AdapterDiagnostics()<<"1920 x 1080, VSync on, 60 Hz simulation\n";
 constexpr int frames=1500;
 for(auto goal:destinations) {
   Check(d.game->RestoreSnapshot(startState),"Reset test character");
   d.game->OpenPanel(ui::Panel::None);
   const auto route=s.Map().FindPath(s.Player(),goal,.45f);
   Check(!route.empty(),"No route to province");
   std::size_t next=0;int arrived=-1,slow=0,stalled=0;
   std::array<std::vector<double>,5> columns;
   for(auto& samples:columns)samples.reserve(frames);
   rpg::Vec2 worstAt{};double peak=0;
   for(int i=-15;i<frames;++i) {
     const auto start=Clock::now();
     const auto p=s.Player();
     if(next<route.size() && std::hypot(p.x-route[next].x,p.z-route[next].z)<.60f)++next;
     if(next<route.size()) {
       const auto target=route[next];
       d.game->SetCameraOrbit(std::atan2(target.x-p.x,target.z-p.z),.38f+std::sin(i*.009f)*.14f,10);
     } else {
       if(arrived<0)arrived=i;
       d.game->SetCameraOrbit(i*.022f,.36f,10);
     }
     auto& keys=d.frame.down;
     keys['W']=i>=0 && next<route.size();keys[VK_SHIFT]=true;keys[VK_SPACE]=i%140==32;
     keys[VK_TAB]=i%120==1;keys['1']=i%35==17;keys['Q']=s.Health()<65 && i%30==3;
     keys['N']=i==350 || i==550;
     d.Step();(void)d.game->TakeAudioFrame(1.f/60);
     const double update=elapsed(start);
     Check(renderer.BeginFrame(),"Begin route frame");
     const double begin=elapsed(start);
     d.game->Render(renderer);
     const double draw=elapsed(start);
     Check(renderer.EndFrame(true),"Present route frame");
     const double total=elapsed(start);
     if(i<0)continue;
     const double times[]{update,begin-update,draw-begin,total-draw,total};
     for(std::size_t j=0;j<columns.size();++j)columns[j].push_back(times[j]);
     if(total>peak){peak=total;worstAt=p;}
     slow+=total>1000./30;stalled+=total>=100;
   }
   std::cout<<"Goal "<<goal.x<<","<<goal.z<<" reached at frame "<<arrived
     <<", median/p95/p99 ms (update, begin, draw, present, total)";
   for(auto& samples:columns) {
     std::sort(samples.begin(),samples.end());
     std::cout<<"  "<<samples[frames/2]<<"/"<<samples[frames*95/100]<<"/"<<samples[frames*99/100];
   }
   std::cout<<"  max "<<peak<<" at "<<worstAt.x<<","<<worstAt.z
     <<", over 33.33 ms "<<slow<<", at least 100 ms "<<stalled<<std::endl;
   Check(arrived>=0,"Travel stopped before destination");
 }
 Check(renderer.ValidateDebugMessages(),"Route render validation");
}
void BookInput(Renderer& renderer,const std::filesystem::path& output) {
 Driver d;
 const auto& uiState=d.game->HudInterface();
 const auto& player=d.game->State();
 const unsigned learned=player.BuildMask();
 const auto render=[&](const wchar_t* capture=nullptr) {
   Check(renderer.BeginFrame(),"Book frame");
   d.game->Render(renderer);
   if(capture)Check(renderer.Capture((output/capture).wstring()),"Book capture");
   Check(renderer.EndFrame(false),"Book presentation");
 };
 const auto click=[&](int x,int y) {
   d.Point(x,y);render();
   d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);
   Check(!d.game->WantsMouseLook(),"Book click acquired camera");
 };
 d.Button('N',true);d.Button('N',false);
 Check(uiState.EditingSpells(),"N must open the book");
 const float distance=d.game->CameraRange();
 d.Point(188,311);render();d.Step(1.f/60,-1);
 Check(uiState.selectedSpell==13 && std::abs(distance-d.game->CameraRange())<.01f,"Book wheel zoomed camera or skipped unlock");
 click(117,391);
 Check(uiState.selectedSpell==11,"Locked spell inspection");
 render(L"book-future.png");
 click(462,500);
 Check(uiState.spellDetails && uiState.selectedSpell==11,"Locked spell notes");
 render(L"book-future-notes.png");click(462,500);
 click(61,510);Check(uiState.selectedSpell==0,"First book page");
 click(286,510);Check(uiState.selectedSpell==13,"Second book page");
 click(117,155);
 Check(uiState.spellFilter==ui::SpellFilter::Learned && uiState.selectedSpell==0,"Book filter did not replace a hidden selection");
 click(60,155);click(480,503);
 Check(uiState.spellDetails,"Failed to open spell mechanics");
 render(L"book-mechanics.png");
 click(258,430);
 Check(uiState.selectedSpell==1 && uiState.spellDetails,"Inspect heavy attack reserve");
 render(L"book-heavy.png");
 click(174,433);
 Check(uiState.selectedSpell==12 && uiState.spellDetails && player.Cooldown(12)==0 && !player.Attacking(),
       "Inspecting a sequence step must not cast or close the page");
 click(90,430);
 Check(uiState.selectedSpell==0 && uiState.spellDetails,"Return to opener from the chain");
 click(465,336);
 Check(uiState.selectedSpell<0 && uiState.selectedTalent==0,"Spell to talent navigation");
 click(514,606);click(208,525);
 Check(uiState.planningBuild && uiState.selectedTalent==int(rpg::Talent::Overwhelming),"Draft final talent");
 render(L"book-path.png");click(995,562);
 Check(uiState.previewBuild==int(rpg::PreviewTalentPath(learned,rpg::Talent::Overwhelming).mask) &&
       player.BuildMask()==learned,"Draft path spent a live talent or omitted an ancestor");
 click(208,210);click(995,562);
 Check(uiState.previewBuild==0 && player.BuildMask()==learned,"Removing root left descendants");
 click(514,606);click(219,115);click(465,504);
 Check(!uiState.spellDetails && uiState.EditingSpells(),"Book return lost selection");
 d.Point(750,404);d.Step();render(L"book-world.png");
 d.Button(VK_TAB,true);d.Button(VK_TAB,false);render(L"book-target.png");
 d.Button(VK_F3,true);d.Button(VK_F3,false);
 Check(d.game->ShowingMetrics() && uiState.EditingSpells(),"Metrics with active spellbook");
 render(L"book-metrics.png");
 d.Button(VK_F3,true);d.Button(VK_F3,false);
 // Remove two starter spells and reassign in a single pass through Missing.
 // The third slot may already be missing from the local bar settings.
 const int beforeHp=player.Health();
 const auto school=player.Class();
 const auto clearSpell=[&](int spell,int row) {
   click(135,row);
   for(int i=0;i<ui::Interface::hotbarSlots && uiState.IsBound(spell,school);++i)click(483,459);
   Check(!uiState.IsBound(spell,school),"Remove did not free a binding");
 };
 clearSpell(0,194);clearSpell(1,235);
 click(209,155);
 Check(uiState.spellFilter==ui::SpellFilter::Missing,"Missing page");
 d.Point(293,193);d.Step();render(L"book-assign.png");click(293,193);
 Check(uiState.IsBound(0,school) && uiState.selectedSpell==1 && uiState.spellFilter==ui::SpellFilter::Missing,
   "Quick assignment hid the next unbound spell");
 click(483,459);
 Check(uiState.IsBound(1,school) && uiState.spellFilter==ui::SpellFilter::Missing && player.Health()==beforeHp &&
       player.Cooldown(0)==0 && player.Cooldown(1)==0,"Book cast while binding");
 click(60,155);
 const auto start=player.Player();
 d.Button('W',true);for(int i=0;i<16;++i)d.Step();d.Button('W',false);
 Check(std::hypot(player.Player().x-start.x,player.Player().z-start.z)>.1f,"Book stopped world movement");
 Check(renderer.ValidateDebugMessages(),"Book render validation");
}
void NorthInput(Renderer& renderer,const std::filesystem::path& output) {
 using N=rpg::NorthRoad;
 Driver d;
 const auto& s=d.game->State();
 Check(d.game->RestoreSnapshot(northtest::Ledger(false)),"Recover gate orders");
 d.Settle();
 const auto click=[&](int x,int y,const wchar_t* capture=nullptr) {
   d.Point(x,y);
   Check(renderer.BeginFrame(),"Northern HUD begin");
   d.game->Render(renderer);
   if(capture)Check(renderer.Capture((output/capture).wstring()),"Watch route capture");
   Check(renderer.EndFrame(false),"Northern HUD render");
   d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);
   Check(!d.game->WantsMouseLook(),"Northern HUD clicked through to world");
 };
 d.Button(VK_F8,true);d.Button(VK_F8,false);
 click(126,397);
 Check(s.Watch().north.phase==N::Phase::Waiting &&
       std::abs(d.game->CameraPitch()-.13f)<.005f && std::abs(d.game->CameraYaw()-s.Facing())<.005f,
       "Northern arrival did not frame the lantern");
 click(1110,363);
 Check(s.TargetActor() && s.TargetActor()->id==N::messenger,"Select road courier from tracker");
 d.Button('W',true);
 for(int i=0;i<60 && s.Watch().north.phase==N::Phase::Waiting;++i)d.Step();
 d.Button('W',false);
 Check(s.Watch().north.phase==N::Phase::Shadow,"Moving forward did not start pursuit");
 presentation::Actor actor;
 actor.Reset(presentation::ActorFrame(*watchtest::Find(s,N::messenger)));
 const auto from=s.Watch().north.mark;
 d.Settle();
 const auto* runner=watchtest::Find(s,N::messenger);
 Check(runner!=nullptr,"Courier vanished on first leg");
 const presentation::ActorFrame now(*runner);
 Check(actor.Matches(now) && northtest::Range(from,now.position)>.8f && now.movementDistance>0,
       "Walking patrol must retain the same animation binding");
 rpg::Simulation post;
 Check(post.Load(s.Save()),"Continue from manual pursuit");
 for(int i=0;i<24*120 && !post.Watch().north.paid;++i)post.Update(1.f/120,northtest::Play(post,0));
 Check(post.Watch().north.paid && d.game->RestoreSnapshot(post.Save()),"Restore captured signal post");
 d.Settle();
 const auto coach=[&](int y,const wchar_t* file=nullptr) {
   d.Button(VK_F8,true);d.Button(VK_F8,false);
   click(200,y,file);
 };
 coach(397,L"north-travel.png");Check(s.Watch().atPass,"North to south");
 coach(449);Check(s.Watch().atVillage,"South to village");
 coach(397,L"watch-road.png");Check(s.Watch().north.atRoad && s.Watch().north.paid,"Village to secured outpost");
 Check(!s.TargetActor() && s.Experience()==post.Experience() && s.Gold()==post.Gold(),"Visit replayed the encounter");
 d.Settle();
 Check(renderer.BeginFrame(),"Revisit begin");d.game->Render(renderer);
 Check(renderer.Capture((output/"north-revisit.png").wstring()) && renderer.EndFrame(false),"Revisit capture");
 const auto signal=s.Save();
 d.Button(VK_F8,true);d.Button(VK_F8,false);
 click(330,397,L"convoy-routes.png");
 Check(s.Watch().convoy.Active() && s.Watch().convoy.ridge &&
       std::abs(d.game->CameraYaw()-s.Facing())<.005f,"Ridge route failed to frame the cart");
 Check(d.game->RestoreSnapshot(signal),"Return to the northern post");
 d.Settle();d.Button(VK_F8,true);d.Button(VK_F8,false);
 click(330,447);
 Check(s.Watch().convoy.Active() && !s.Watch().convoy.ridge,"Woodland route not selected");
 rpg::Simulation trap;
 Check(trap.Load(s.Save()),"Continue from road choice");
 for(int i=0;i<1200 && !trap.Watch().convoy.Defending();++i)
   trap.Update(1.f/120,convoytest::Play(trap,0));
 Check(trap.Watch().convoy.Defending() && d.game->RestoreSnapshot(trap.Save()),"Resume an ambush");
 d.Point(630,302);d.Step();
 click(1110,296,L"convoy-threat.png");
 Check(s.TargetActor() && s.TargetActor()->id==rpg::ReliefConvoy::first,"Select the slinger from the escort tracker");
 for(int i=0;i<60*120 && !trap.Watch().convoy.Paid();++i)
   trap.Update(1.f/120,convoytest::Play(trap,0));
 Check(trap.Watch().convoy.Paid() && d.game->RestoreSnapshot(trap.Save()),"Resume after delivery");
 d.Settle();coach(397);
 Check(s.Watch().atVillage,"Infirmary to village");
 d.Button(VK_F8,true);d.Button(VK_F8,false);
 click(330,448,L"convoy-station.png");
 Check(s.Watch().convoy.atCart && s.Experience()==trap.Experience() && s.Gold()==trap.Gold(),"No permanent infirmary stop");
 d.Button(VK_F8,true);d.Button(VK_F8,false);
 click(332,397,L"crossing-brief.png");
 Check(s.Watch().night.Active() && s.Watch().night.lit &&
       std::abs(d.game->CameraYaw()-s.Facing())<.005f,"Night departure");
 d.Settle();
 d.Button('E',true);
 for(int i=0;i<20;++i)d.Step();
 Check(!s.Watch().night.lit,"Held E toggled lantern repeatedly");
 d.Button('E',false);
 d.Button('E',true);d.Button('E',false);
 Check(s.Watch().night.lit,"Failed to reopen lamp");
 click(1100,301,L"crossing-guard.png");
 Check(s.TargetActor() && s.TargetActor()->id==rpg::NightCrossing::first && !s.Watch().night.alarm,"Looking at the guard raised the alarm");
 using R=rpg::BrokenSeal;
 rpg::Simulation field;
 Check(field.Load(sealtest::Village()),"Bring the scout home");
 sealtest::Play player(true,false);
 for(int i=0;i<300 && !field.Watch().raid.nearScout;++i)field.Update(1.f/120,player.Step(field,120));
 Check(field.Watch().raid.nearScout && d.game->RestoreSnapshot(field.Save()),"Approach the wounded scout");
 d.Settle();d.Button('E',true);d.Button('E',false);
 Check(s.Watch().raid.Searching(),"Scout interaction did not start the investigation");
 click(136,385,L"seal-brief.png");
 Check(s.Watch().tracking && !s.Watch().raid.trail && field.Load(s.Save()),"Track the press");
 for(int i=0;i<900 && !field.Watch().raid.nearPress;++i)field.Update(1.f/120,player.Step(field,120));
 Check(field.Watch().raid.nearPress && d.game->RestoreSnapshot(field.Save()),"Restore at the cart");
 d.Settle();d.Button('E',true);d.Button('E',false);
 click(327,244,L"seal-lock.png");
 Check(s.Watch().raid.ring[0]==0 && s.Watch().raid.ring[1]==4,"Wrong press ring");
 click(137,283);
 Check(s.Watch().raid.ring[2]==3,"Pressed through the centre of the seal");
 click(183,283);
 Check(s.Watch().raid.ring[1]==5,"Middle brass band is not clickable");
 click(327,292);
 click(137,260);click(137,306);click(327,340);
 Check(s.Watch().raid.Seal() && !s.Watch().raid.wick,"Incomplete seal");
 click(136,424,L"seal-choice.png");
 Check(s.Watch().raid.west && s.Watch().raid.Marching() && field.Load(s.Save()),"West road dispatch");
 for(int i=0;i<1500 && !field.Watch().raid.Fighting();++i)field.Update(1.f/120,player.Step(field,120));
 Check(field.Watch().raid.Fighting() && d.game->RestoreSnapshot(field.Save()),"Reach the raider camp");
 d.Point(630,302);d.Step();
 click(1096,302,L"seal-west.png");
 Check(s.TargetActor() && s.TargetActor()->id==R::captain,"Failed to select captain");
 using D=rpg::VillageDefence;
 Check(d.game->RestoreSnapshot(defencetest::AfterRaid(false,true,3)),"Recover siege orders");
 d.Settle();d.Button(VK_F8,true);d.Button(VK_F8,false);
 click(132,456,L"siege-order.png");
 Check(s.Watch().defence.Rally() && s.Watch().defence.diverted==2 && field.Load(s.Save()),"Seal did not divert marksman");
 for(int i=0;i<900 && !field.Watch().defence.Assault();++i)
   field.Update(1.f/120,defencetest::Play(field,rpg::WatchOrder::DivertBow));
 Check(field.Watch().defence.Assault() && field.Watch().defence.station==0 && d.game->RestoreSnapshot(field.Save()),"Restore at the west winch");
 d.Settle();d.Button('E',true);
 for(int k=0;k<18;++k)d.Step();
 Check(s.Watch().defence.bolt>0 && s.Watch().defence.stock==2,"Winch shot lost or powder spent on chain");
 d.Button('E',false);
 click(1096,293,L"siege-ram.png");
 Check(s.TargetActor() && D::Ram(s.TargetActor()->id),"Siege ram selection");
 click(1096,322);
 Check(s.TargetActor() && s.TargetActor()->id==D::first+1,"Siege escort selection");
 Check(d.game->RestoreSnapshot(belltest::EndSiege(true)),"Recover carpenter work order");
 Check(std::cos(d.game->CameraYaw())<-.8f && d.game->CameraRange()<8,"Lost the south gate on entry");
 Check(d.game->RestoreSnapshot(belltest::EndSiege(false)),"Recover scout work order");
 d.Settle();d.Button(VK_F8,true);d.Button(VK_F8,false);
 click(141,456,L"bell-orders.png");
 Check(s.Watch().after.Working() && field.Load(s.Save()),"Scout did not assign the lamps");
 for(int n=0;n<6000 && !(field.Watch().after.Report() && field.Watch().after.atBoss);++n)
   field.Update(1.f/120,belltest::Play(field));
 Check(field.Watch().after.Report() && field.Watch().after.atBoss && d.game->RestoreSnapshot(field.Save()),"Return the pass");
 d.Settle();d.Button('E',true);d.Button('E',false);
 Check(s.Watch().after.Paid(),"E did not hand in the pass");
 click(143,456,L"bell-paid.png");
 Check(s.Watch().after.atMill,"Cannot take sawmill coach");
 d.Settle();d.Button(VK_F8,true);d.Button(VK_F8,false);
 click(144,456,L"bell-return.png");
 Check(s.Watch().atVillage && !s.Watch().after.atMill,"Cannot return from sawmill");
 Check(d.game->RestoreSnapshot(vigiltest::Delivery(3)),"Restore night stores");
 d.Settle();d.Button(VK_F8,true);d.Button(VK_F8,false);
 click(214,395,L"vigil-stores.png");
 Check(s.Watch().vigil.Ready() && s.Watch().vigil.oil==1 && s.Watch().vigil.repairs==1,"Supply split");
 Check(field.Load(s.Save()),"Restore supplies");
 for(int n=0;n<600 && !field.Watch().vigil.atHearth;++n)field.Update(1.f/120,vigiltest::Step(field));
 Check(field.Watch().vigil.atHearth && d.game->RestoreSnapshot(field.Save()),"Gate brazier");
 d.Settle();d.Button('E',true);d.Button('E',false);
 Check(s.Watch().vigil.Fighting(),"E did not start the vigil");
 click(1090,322,L"vigil-target.png");
 Check(s.TargetActor() && s.TargetActor()->id==rpg::LastVigil::first,"Vigil tracker selection");
 Check(field.Load(s.Save()),"Vigil targeting save");
 for(int n=0;n<700 && !field.Watch().vigil.CanCounter();++n)field.Update(1.f/120,vigiltest::Step(field));
 Check(field.Watch().vigil.CanCounter() && d.game->RestoreSnapshot(field.Save()),"Mirror position");
 d.Button('E',true);d.Button('E',false);
 Check(s.Watch().vigil.armed,"E did not arm mirror");
 Check(d.game->RestoreSnapshot(dawntest::Dawn(21)),"Lost lamp");
 d.Settle();d.Button(VK_F8,true);d.Button(VK_F8,false);
 click(120,355,L"wagon-disabled.png");
 Check(s.Watch().wagon.Offer(),"Mirrors without two lights");
 click(331,356,L"wagon-ruts.png");
 Check(s.Watch().wagon.Searching() && !s.Watch().wagon.mirrors,"Track choice");
 Check(d.game->RestoreSnapshot(dawntest::Dawn()),"Both lamps");
 d.Settle();d.Button(VK_F8,true);d.Button(VK_F8,false);
 click(114,354,L"wagon-mirrors.png");
 Check(s.Watch().wagon.mirrors && field.Load(s.Save()),"Mirror choice");
 for(int n=0;n<3600 && !field.Watch().wagon.Fighting();++n)field.Update(1.f/120,dawntest::Lead(field));
 Check(field.Watch().wagon.Fighting() && d.game->RestoreSnapshot(field.Save()),"Wreck approach");
 d.Settle();click(1090,264,L"wagon-target.png");
 Check(s.TargetActor() && s.TargetActor()->id==rpg::DawnTrail::first,"Pillager targeting");
 for(int n=0;n<4800 && field.Watch().wagon.pad<0;++n)field.Update(1.f/120,dawntest::Lead(field));
 Check(field.Watch().wagon.Choosing() && d.game->RestoreSnapshot(field.Save()),"Plate position");
 d.Button('E',true);d.Button('E',false);
 Check(s.Watch().wagon.Walking(),"E did not call driver");
 Check(d.game->RestoreSnapshot(fevertest::Manifest(7)),"Empty wagon");
 d.Settle();d.Button(VK_F8,true);d.Button(VK_F8,false);
 click(284,418,L"ward-manifest.png");
 Check(s.Watch().fever.phase==fevertest::Stage::Witness,"Manifest button");
 const auto approach=[&](bool rpg::FeverWard::*where) {
   Check(field.Load(s.Save()),"Load ward approach");
   for(int n=0;n<1400 && !(field.Watch().fever.*where);++n)
     field.Update(1.f/120,fevertest::Approach(field,true));
   Check((field.Watch().fever.*where) && d.game->RestoreSnapshot(field.Save()),"Ward contact");
   d.Settle();d.Button('E',true);d.Button('E',false);
 };
 approach(&rpg::FeverWard::atDriver);
 click(170,465,L"ward-depart.png");
 Check(s.Watch().convoy.atCart && s.Watch().fever.phase==fevertest::Stage::Patient,"Coach to Lea");
 approach(&rpg::FeverWard::atCot);
 click(340,354,L"ward-tune.png");
 Check(s.Watch().fever.thunder && s.Watch().fever.phase==fevertest::Stage::Armed,"Tune fork");
 approach(&rpg::FeverWard::atGate);
 Check(s.Watch().fever.Tether(),"Start fight");
 click(1093,238,L"ward-boss.png");
 Check(s.TargetActor() && s.TargetActor()->id==rpg::FeverWard::miron,"Bellkeeper targeting");
 Check(d.game->RestoreSnapshot(quaytest::Chart(true)),"Lea's chart");
 d.Settle();d.Button(VK_F8,true);d.Button(VK_F8,false);
 click(180,426,L"quay-chart.png");
 Check(s.Watch().quay.stage==quaytest::Leg::Survey && field.Load(s.Save()),"Chart departure");
 for(int n=0;n<600 && !field.Watch().quay.atWreck;++n)field.Update(1.f/120,quaytest::Sail(field,true));
 Check(field.Watch().quay.atWreck && d.game->RestoreSnapshot(field.Save()),"Keel");
 d.Settle();d.Button('E',true);d.Button('E',false);
 click(320,354,L"quay-route.png");
 Check(s.Watch().quay.Crossing() && s.Watch().quay.beacon && field.Load(s.Save()),"Tower choice");
 for(int n=0;n<3600 && !field.Watch().quay.Fighting();++n)field.Update(1.f/120,quaytest::Sail(field,true));
 Check(field.Watch().quay.Fighting() && d.game->RestoreSnapshot(field.Save()),"Quay defence");
 d.Settle();click(1090,266,L"quay-singer.png");
 Check(s.TargetActor() && s.TargetActor()->id==rpg::DrownedQuay::first+1,"Select second guard");
 Check(d.game->RestoreSnapshot(milltest::Evidence(true,true)),"Mill offer");
 d.Settle();d.Button(VK_F8,true);d.Button(VK_F8,false);
 click(181,426,L"mill-depart.png");
 Check(s.Watch().mill.Search() && s.Watch().mill.signals && field.Load(s.Save()),"Salt road");
 for(int n=0;n<3600 && !field.Watch().mill.Fighting();++n)field.Update(1.f/120,milltest::ApproachMill(field,true));
 Check(field.Watch().mill.Fighting() && d.game->RestoreSnapshot(field.Save()),"Sluice");
 d.Settle();click(1090,236,L"mill-target.png");
 Check(s.TargetActor() && s.TargetActor()->id==rpg::SaltMill::radek,"Miller targeting");
 for(int n=0;n<9600 && !(field.Watch().mill.stage==milltest::Step::Vault && field.Watch().mill.atDesk);++n)
   field.Update(1.f/120,field.Watch().mill.Fighting()?milltest::Pressure(field):milltest::ApproachMill(field,true));
 Check(field.Watch().mill.atDesk && field.Watch().mill.stage==milltest::Step::Vault && d.game->RestoreSnapshot(field.Save()),"Mill desk");
 d.Settle();d.Button('E',true);d.Button('E',false);
 click(327,351,L"mill-medicine.png");
 Check(s.Watch().mill.Report() && s.Watch().mill.HasMedicine(),"Rescue cargo");
 Check(d.game->RestoreSnapshot(tolltest::Papers(false,true)),"Paid mill profile");
 d.Settle();d.Button(VK_F8,true);d.Button(VK_F8,false);
 click(194,426,L"toll-orders.png");
 Check(s.Watch().toll.stage==tolltest::LegT::Evidence && field.Load(s.Save()),"Departure for tollhouse");
 for(int n=0;n<4000 && !field.Watch().toll.Fighting();++n)field.Update(1.f/120,tolltest::Intercept(field));
 Check(field.Watch().toll.Fighting() && d.game->RestoreSnapshot(field.Save()),"Enter customs duel");
 d.Settle();click(1097,238,L"toll-target.png");
 Check(s.TargetActor() && s.TargetActor()->id==rpg::Tollhouse::orsen,"Select Orsen");
 d.game->SetCameraOrbit(.69f,.61f,9.3f);d.Settle();
 Check(std::abs(d.game->CameraYaw()-.69f)<.04f,"Duel stole the orbit on a movement frame");
 for(int n=0;n<9600 && !(field.Watch().toll.stage==tolltest::LegT::Arrest && field.Watch().toll.here);++n)
   field.Update(1.f/120,field.Watch().toll.Fighting()?tolltest::ShelteredDuel(field):tolltest::Intercept(field));
 Check(field.Watch().toll.stage==tolltest::LegT::Arrest && d.game->RestoreSnapshot(field.Save()),"Prisoner");
 d.Settle();d.Button('E',true);d.Button('E',false);
 click(337,352,L"toll-terms.png");
 Check(s.Watch().toll.Paid() && s.Watch().toll.Deal(),"Recruit Orsen");
 d.Settle();click(194,426,L"ship-orders.png");
 Check(s.Watch().harbour.stage==anchortest::LegA::Board && s.Watch().harbour.inside && field.Load(s.Save()),"Follow password");
 for(int i=0;i<3600 && !field.Watch().harbour.Fighting();++i)field.Update(1.f/120,anchortest::Board(field));
 Check(field.Watch().harbour.Fighting() && d.game->RestoreSnapshot(field.Save()),"Board the ship");
 d.Settle();click(1097,237,L"ship-target.png");
 Check(s.TargetActor() && s.TargetActor()->id==rpg::Anchorage::captain,"Select Runa");
 d.game->SetCameraOrbit(-.46f,.64f,9.4f);d.Settle();
 Check(std::abs(d.game->CameraYaw()+.46f)<.04f,"Ship camera reset");
 for(int i=0;i<12000 && !(field.Watch().harbour.stage==anchortest::LegA::Rescued && field.Watch().harbour.here);++i)
   field.Update(1.f/120,field.Watch().harbour.Fighting()?anchortest::Duel(field):anchortest::Board(field));
 Check(field.Watch().harbour.stage==anchortest::LegA::Rescued && d.game->RestoreSnapshot(field.Save()),"Skiff ready");
 d.Settle();d.Button('E',true);d.Button('E',false);
 Check(s.Watch().harbour.Paid(),"Launch rescue boat");
 d.Settle();click(194,426,L"lighthouse-passage.png");
 using Stage=rpg::Lighthouse::Stage;
 Check(s.Watch().light.nearby && s.Watch().light.stage==Stage::Search && field.Load(s.Save()),"No boat to light");
 for(int i=0;i<3600 && !(field.Watch().light.stage==Stage::Ready && field.Watch().light.here);++i)
   field.Update(1.f/120,lighttest::Island(field));
 Check(field.Watch().light.here && d.game->RestoreSnapshot(field.Save()),"Lens checkpoint");
 d.Settle();d.Button('E',true);d.Button('E',false);
 Check(s.Watch().light.Guiding(),"E at wheel");
 d.game->SetCameraOrbit(.18f,.33f,8.4f);d.Settle();
 Check(std::abs(d.game->CameraYaw()-.18f)<.04f,"Wheel stole the orbit");
 for(int i=0;i<450 && !s.Watch().light.Aligned();++i)d.Step();
 Check(s.Watch().light.Aligned(),"Sweep missed");
 d.Button('E',true);d.Button('E',false);
 Check(s.Watch().light.voyage>0 && !s.Watch().light.faults && field.Load(s.Save()),"Flash dropped");
 for(int i=0;i<4200 && !field.Watch().light.Fighting();++i)field.Update(1.f/120,lighttest::Island(field));
 Check(field.Watch().light.Fighting() && d.game->RestoreSnapshot(field.Save()),"Veyr arrival");
 d.Settle();click(1097,237,L"light-target.png");
 Check(s.TargetActor() && s.TargetActor()->id==rpg::Lighthouse::clerk,"Select Veyr");
 for(int i=0;i<9600 && !(field.Watch().light.stage==Stage::Papers && field.Watch().light.here);++i)
   field.Update(1.f/120,field.Watch().light.Fighting()?lighttest::MirrorFight(field):lighttest::Island(field));
 Check(field.Watch().light.stage==Stage::Papers && d.game->RestoreSnapshot(field.Save()),"Charts");
 d.Settle();d.Button('E',true);d.Button('E',false);
 click(194,465,L"light-decoy.png");
 Check(s.Watch().light.Paid() && s.Watch().light.orders==rpg::Lighthouse::Orders::Decoy,"Decoy click");
 d.Settle();click(194,503,L"light-home.png");
 Check(s.Watch().atVillage && s.Watch().light.Paid(),"Return from lighthouse");
}
void LedgerInput(Renderer& renderer,const std::filesystem::path& output) {
 using namespace ledgertest;
 Driver d;
 Simulation s;
 const auto& live=d.game->State();
 const auto shot=[&](const wchar_t* name) {
   Check(renderer.BeginFrame(),"Ledger frame");
   d.game->Render(renderer);
   Check(renderer.Capture((output/name).wstring()) && renderer.EndFrame(false),"Ledger capture");
 };
 const auto next=[&](auto condition) {
   for(int i=0;i<12000 && !condition(s.Watch().inquest);++i)s.Update(1.f/120,Act(s));
   Check(condition(s.Watch().inquest) && d.game->RestoreSnapshot(s.Save()),"Hearing checkpoint");
 };
 Check(d.game->RestoreSnapshot(Sealed(false)),"No seized cargo");
 d.Button(VK_F8,true);d.Button(VK_F8,false);d.Point(210,462);d.Step();
 shot(L"ledger-dispatch.png");
 d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);
 Check(live.Watch().inquest.nearby && !live.Watch().inquest.Paid(),"Passage from the lighthouse");
 shot(L"ledger-shore.png");
 Check(s.Load(live.Save()),"Ledger expedition transfer");
 next([](const Debt& t){return t.stage==Debt::Stage::Evidence;});
 shot(L"ledger-fishers.png");
 next([](const Debt& t){return t.stage==Debt::Stage::Identify;});
 shot(L"ledger-stalls.png");
 next([](const Debt& t){return t.Fighting() && t.beat==Beat::Bait && t.elapsed>1;});
 d.Point(1100,237);shot(L"ledger-bait.png");
 d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);
 Check(live.TargetActor() && live.TargetActor()->id==Debt::buyer,"Ledger boss target");
 next([](const Debt& t){return t.beat==Beat::Locked && t.elapsed>.75f;});shot(L"ledger-fire.png");
 next([](const Debt& t){return t.beat==Beat::Catch && t.safe;});shot(L"ledger-catch.png");
 next([](const Debt& t){return t.beat==Beat::Shelter && t.elapsed>2;});shot(L"ledger-eye.png");
 next([](const Debt& t){return t.beat==Beat::Scatter && t.elapsed>1;});shot(L"ledger-surge.png");
 next([](const Debt& t){return t.stage==Debt::Stage::Verdict;});shot(L"ledger-verdict.png");
 next([](const Debt& t){return t.Paid();});
 d.Settle();d.Button('C',true);d.Button('C',false);d.Button('I',true);d.Button('I',false);
 const auto select=[&](int x,int y,const wchar_t* capture=nullptr) {
   d.Point(x,y);d.Step();
   Check(renderer.BeginFrame(),"Trophy UI frame");
   d.game->Render(renderer);
   if(capture)Check(renderer.Capture((output/capture).wstring()),"Trophy UI capture");
   Check(renderer.EndFrame(false),"Trophy UI present");
   d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);
 };
 select(1070,235);
 for(auto item:{rpg::Item::FirstLight,rpg::Item::HighTide}) {
   const int i=int(item)-rpg::originalItems;
   select(525+77*(i%6),216+66*(i/6));
   select(726,606,item==rpg::Item::HighTide?L"ledger-rewards.png":nullptr);
   Check(live.Items().Find(item)>=0,"Claim earned trophy through bag");
   select(1121,618);
   Check(live.Items().Worn(rpg::DescribeItem(item).slot)==item,"Equip trophy from bag");
 }
 d.Point(640,50);d.Step();shot(L"ledger-crown.png");
 Check(live.Items().SetPieces(rpg::GearSet::Tide)==2 && s.Load(live.Save()),"Equipped set save");
 for(int i=0;i<210;++i)d.Step();
 const int ore=live.ForgeResources().earned;
 const auto heavy=live.HeavyDamage();
 select(1136,235);
 select(556,208);
 select(704,375);
 d.Point(640,50);d.Step();shot(L"forge.png");
 select(831,605);
 Check(live.Items().Tempering(rpg::Item::HighTide).temper==rpg::Temper::Force && live.HeavyDamage()==heavy+2 &&
   live.Items().TotalInvested()==6 && s.Load(live.Save()) && s.HeavyDamage()==live.HeavyDamage(),"Forge equipped legendary through bag");
 d.Point(640,50);d.Step();shot(L"forge-tempered.png");
 select(555,370);
 select(831,605);
 Check(live.Items().Tempering(rpg::Item::HighTide).temper==rpg::Temper::Edge && live.HeavyDamage()==heavy &&
   live.Items().TotalInvested()==6,"Reforge changed grade or charged twice");
 select(570,606,L"forge-restore.png");
 Check(live.HeavyDamage()==heavy && live.Items().TotalInvested()==0 && live.ForgeResources().earned==ore &&
   live.Items().SetPieces(rpg::GearSet::Tide)==2,"Forge refund changed set or lost ore");
 select(613,208);
 select(879,371);
 d.Point(640,50);d.Step();shot(L"forge-grade.png");
 select(831,605);
 Check(live.Items().Tempering(rpg::Item::Trousers).temper==rpg::Temper::Guard && live.Items().TotalInvested()==2,"Guard from worn row");
 select(840,310);
 d.Point(640,50);d.Step();shot(L"forge-epic.png");
 select(831,605);
 Check(live.Items().TotalInvested()==16 && live.ItemDefinition(rpg::Item::Trousers).quality==rpg::Quality::Epic,"Tier selection failed");
 select(840,310);
 select(554,370);
 select(831,605);
 Check(live.Items().TotalInvested()==16 && live.Items().Tempering(rpg::Item::Trousers).temper==rpg::Temper::Edge &&
   s.Load(live.Save()) && s.StrikeDamage()==live.StrikeDamage(),"Retemper an epic piece without promotion");
 Check(renderer.ValidateDebugMessages(),"Ledger D3D diagnostics");
}
void ReefInput(Renderer& renderer,const std::filesystem::path& output) {
 using namespace salttest;
 Driver d;
 const auto& live=d.game->State();
 Simulation s;
 const auto shot=[&](const wchar_t* file) {
   Check(renderer.BeginFrame(),"Reef frame");
   d.game->Render(renderer);
   Check(renderer.Capture((output/file).wstring()) && renderer.EndFrame(false),"Reef capture");
 };
 const auto next=[&](auto ready) {
   for(int i=0;i<7800 && !ready(s.Watch().cutters);++i)s.Update(1.f/120,ActionAtReef(s));
   Check(ready(s.Watch().cutters) && d.game->RestoreSnapshot(s.Save()),"Reef checkpoint");
   d.Step();
 };
 Check(s.Load(Charts(false)),"No published chart");
 next([](const Reef& a){return a.Offer() && a.here;});
 d.Button('E',true);d.Button('E',false);
 Check(live.Watch().cutters.Running() && s.Load(live.Save()),"Pursuit input");
 next([](const Reef& a){return a.CanFire() && a.here && a.Aligned() && std::abs(a.Lead())<1.3f;});
 shot(L"reef-sight.png");
 d.Button('E',true);d.Button('E',false);
 Check(live.Watch().cutters.ball>0,"No chain shot");
 for(int i=0;i<12;++i)d.Step();
 shot(L"reef-shot.png");
 for(int i=0;i<33;++i)d.Step();
 Check(live.Watch().cutters.settle>0 && s.Load(live.Save()),"Missed led shot");
 shot(L"reef-capture.png");
 next([](const Reef& a){return a.Running() && a.Flagship() && a.here && !a.foremast && a.Aligned();});
 shot(L"reef-flagship.png");
 next([](const Reef& a){return a.Running() && a.foremast && a.clock>0 && !a.cooldown;});
 shot(L"reef-mainmast.png");
 next([](const Reef& a){return a.Fighting() && a.eta<.42f;});
 d.Point(1104,237);shot(L"reef-chain.png");
 d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);
 Check(live.TargetActor() && live.TargetActor()->id==Reef::skipper,"Skipper tracker target");
 d.Button(VK_SPACE,true);d.Button(VK_SPACE,false);
 for(int i=0;i<13;++i)d.Step();
 shot(L"reef-jump.png");
 for(int i=0;i<14;++i)d.Step();
 Check(live.Watch().cutters.plates==1,"Native jump over cable");
 Check(s.Load(Charts(true)),"No decoy");
 next([](const Reef& a){return a.Running() && a.Snare() && a.clock>3.4f;});
 shot(L"reef-boom.png");
 d.Button(VK_F8,true);d.Button(VK_F8,false);shot(L"reef-orders.png");
 Check(renderer.ValidateDebugMessages(),"Reef render validation");
}
void WatchInput(Renderer& renderer) {
 Driver d;
 const auto& s=d.game->State();
 const auto orders=[&](int x) {
   d.Button(VK_F8,true);d.Button(VK_F8,false);
   d.Point(x,398);
   Check(renderer.BeginFrame(),"Order HUD begin");
   d.game->Render(renderer);Check(renderer.EndFrame(false),"Order HUD render");
   d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);
   Check(!d.game->WantsMouseLook(),"Order clicked through to world");
 };
 orders(333);
 Check(s.Watch().Posted() && s.Player().x==rpg::GateWatch::trail.x,"Western departure");
 Check(std::abs(d.game->CameraYaw()-s.Facing())<.001f,"Camera heading on western arrival");
 d.Button('W',true);
 for(int i=0;i<72 && !s.Watch().nearBell;++i)d.Step();
 d.Button('W',false);
 Check(s.Watch().nearBell,"Travel camera failed to face the rope");
 d.Button('E',true);d.Button('E',false);
 Check(s.Watch().work>0,"No work from E");
 d.Settle();d.Settle();
 Check(s.Watch().cut && !s.Watch().rung,"E cut failed");
 orders(220);Check(s.Watch().atVillage,"Coach did not return home");
 orders(110);Check(s.Player().x==rpg::GateWatch::road.x && s.Watch().cut,"Road forgot prior work");
 d.Point(1100,313);
 Check(renderer.BeginFrame(),"Watch tracker begin");
 d.game->Render(renderer);Check(renderer.EndFrame(false),"Watch tracker render");
 d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);
 Check(!d.game->WantsMouseLook() && s.TargetActor() && s.TargetActor()->id==rpg::GateWatch::first,
       "Watch tracker did not select the lookout on the road");
}
void CadenceInput(Renderer& renderer,const std::filesystem::path& output,bool compactView=false) {
 using namespace irontest;
 using Practice=ui::TrialReview::Practice;
 using Status=Practice::Phase;
 using Moment=ui::TrialTape::Moment;
 Driver d;const auto& s=d.game->State();
 const auto& b=s.Gate().bell;
 const auto& hud=d.game->HudInterface();
 const auto& review=hud.review;
 const auto& drill=review.practice;
 const auto initial=s.Save();
 const auto shot=[&](const wchar_t* file) {
   Check(renderer.BeginFrame(),"Cadence frame");
   d.game->Render(renderer);
   std::cout<<"Cadence frame "<<int(b.beat)<<" round "<<b.round<<" effects "<<renderer.EffectVertices()<<"\n";
   Check(renderer.EffectVertices()+6<=Renderer::maxEffectVertices,"Cadence effect overflow");
   Check(renderer.Capture((output/file).wstring()) && renderer.EndFrame(false),"Cadence capture");
 };
 const auto press=[&](int key){d.Button(key,true);d.Button(key,false);};
 const auto click=[&](int x,int y,const wchar_t* file){d.Point(x,y);d.Step();shot(file);press(VK_LBUTTON);};
 press(VK_F7);
 if(compactView){press(VK_TAB);press('6');}
 else click(621,620,L"cadence-board.png");
 Check(b.Cadence() && !s.Trials().Open(5),"Cadence must work before unlocking the peal");
 d.Point(864,320);d.Step();
 d.game->SetCameraOrbit(.8f,.18f,5.8f);
 bool low=false,jump=false,answer=false;
 int chimes=0;
 for(int tick=0;tick<2600 && !s.Gate().Finished();++tick) {
   auto c=CadenceAct(s,b.round!=1,b.round==0?.87f:.27f);
   if(compactView && b.beat==Beat::Aim) {
     c={};
     const auto p=s.Player();
     const rpg::Vec2 goal{B::centre.x,B::centre.z-1.8f};
     if(B::Distance(goal,p)>.24f){c.movement={goal.x-p.x,goal.z-p.z};c.sprint=true;}
   }
   if(compactView && b.beat==Beat::Echo){c={};c.ability=1;}
   d.game->ExecuteCommand(c,1.f/60);
   const auto& audio=d.game->TakeAudioFrame(1.f/60).events;
   for(unsigned i=0;i<audio.count;++i)if(audio.cues[i]==sound::Cue::EchoWarning) {
     Check(b.round==chimes && b.beat==Beat::Echo && b.Remaining()<=B::cueLead &&
       b.Remaining()>B::cueLead-1.f/60-.001f,"Out-of-sync or duplicate jump sound");
     ++chimes;
   }
   if(compactView) {
     if(b.wardHits && b.beat==Beat::Echo) {
       Check(b.round==0 && !b.Replies() && !s.Gate().dealt,"Shielded swing counted as a counter");
       for(int j=0;j<5;++j)d.game->ExecuteCommand({},1.f/60);
       shot(L"cadence-small.png");return;
     }
     continue;
   }
   if(!low && b.beat==Beat::Echo && b.elapsed>.85f) {
     low=true;shot(L"cadence-low.png");
     d.game->SetCameraOrbit(.3f,.69f,11.f);
   }
   if(!jump && b.round==1 && b.beat==Beat::Echo && b.Remaining()<.38f) {
     jump=true;shot(L"cadence-jump.png");
   }
   if(!answer && b.Answering() && b.beat==Beat::Exposed) {
     answer=true;shot(L"cadence-answer.png");
   }
 }
 Check(chimes==3,"Missing jump sound in client audio frame");
 Check(low && jump && answer && s.Gate().phase==Phase::Defeat && b.errors==2 && b.Replies()==1 &&
       s.Save()==initial,"Mixed cadence scoring");
 click(853,435,L"cadence-results.png");
 const auto event=[&](int stage,Moment expected) {
   const auto* tape=review.Current();
   Check(hud.panel==ui::Panel::Review && tape && tape->cadence==b.Cadence() &&
     tape->crossfire==b.Crossfire() && (tape->cadence || tape->crossfire),"Wrong Kair encounter tape");
   const auto& f=tape->frames[tape->Index(review.cursor)];
   Check(f.stage==stage && f.moment==expected,"Wrong cadence checkpoint");
 };
 event(1,Moment::Counter);
 shot(L"cadence-review.png");
 press('E');
 for(int i=0;i<400 && drill.phase==Status::Loading;++i)d.Step();
 Check(drill.phase==Status::Ready && b.Answering(),"Counter replay failed to rebuild");
 press('Y');press(VK_RETURN);
 for(int i=0;i<400 && drill.phase==Status::Live;++i)d.game->ExecuteCommand(CadenceAct(s),1.f/60);
 Check(drill.verdict==Practice::Verdict::Clean && s.Save()==initial,"Counter retake");
 press(VK_ESCAPE);press(VK_ESCAPE);
 Check(b.Replies()==1 && b.errors==2 && s.Gate().Finished(),"Retake overwrote result");
 click(390,400,L"cadence-return.png");
 event(0,Moment::Echo);
 shot(L"cadence-early.png");
 press(VK_F7);
 Check(b.Cadence() && !b.round && !b.errors && !s.Gate().Finished(),"Restart the full lesson");
 for(int i=0;i<2400 && !s.Gate().Finished();++i)d.game->ExecuteCommand(CadenceAct(s),1.f/60);
 Check(s.Gate().phase==Phase::Victory && b.Replies()==3 && s.Save()==initial,"Cadence pass");
 press('5');
 Check(b.Cadence() && s.Gate().Finished() && !s.Trials().Open(5),"Scored shortcut bypassed the unlock");
 click(642,568,L"cadence-victory.png");
 Check(b.Crossfire() && !b.cycle && s.Save()==initial && !s.Trials().Open(5),"Lesson shortcut altered campaign");
 press(VK_F6);
 Check(!s.Gate().Active() && s.Save()==initial,"Crossfire shortcut lost campaign");
 Check(hud.kair.guided.Clean() && !hud.kair.guided.Returned(),"Retry erased the first measured response");
 press(VK_F7);click(859,619,L"crossfire-board.png");
 Check(b.Crossfire() && !s.Trials().Open(5),"Fresh hero crossfire entry");
 d.Point(850,299);d.Step();
 bool cross=false,spokes=false,impact=false,exposed=false;
 for(int i=0;i<7200 && !s.Gate().Finished();++i) {
   auto c=CrossfireAct(s);
   if(b.round==1 && !b.pulses[1] && b.beat==Beat::Echo) {
     const auto q=b.BeamAt(0,4.f);
     const auto p=s.Player();
     c.movement=B::Distance(q,p)>.22f?rpg::Vec2{q.x-p.x,q.z-p.z}:rpg::Vec2{};
     c.sprint=true;
   }
   d.game->ExecuteCommand(c,1.f/60);
   if(!cross && b.round==1 && b.beat==Beat::Echo && b.Remaining()<.43f) {
     Check(b.InBeam(s.Player()) && B::Clearance(s.Player(),b.axis,1)>0,"Secondary beam missing");
     cross=true;shot(L"crossfire-double.png");
   }
   if(!spokes && b.round==2 && b.beat==Beat::Echo && b.Remaining()<.64f) {
     spokes=true;shot(L"crossfire-six.png");
   }
   if(!impact && b.round==2 && b.beat==Beat::Aftershock && b.elapsed>.11f) {
     impact=true;shot(L"crossfire-impact.png");
   }
   if(!exposed && b.round==2 && b.beat==Beat::Exposed) {
     exposed=true;shot(L"crossfire-exposed.png");
   }
 }
 Check(cross && spokes && impact && exposed && b.errors==1 && b.openings[1]==B::Test::Beam &&
       s.Gate().phase==Phase::Victory && s.Save()==initial,"Crossfire phases or damage");
 Check(hud.kair.crossed.Returned() && !hud.kair.guided.Returned() && !review.transfer.rows[1].unaided,
       "Practice, scored and crossfire contacts mixed");
 click(418,433,L"crossfire-result.png");event(1,Moment::Echo);
 Check(review.Current()->frames[review.Current()->Index(review.cursor)].lanes==2,"Secondary beam lost on replay");
 shot(L"crossfire-review.png");
 press('E');
 for(int i=0;i<400 && drill.phase==Status::Loading;++i)d.Step();
 Check(drill.phase==Status::Ready && b.Lanes()==2,"Wrong crossfire checkpoint");
 press('Y');press(VK_RETURN);
 for(int i=0;i<220 && drill.phase==Status::Live;++i)d.game->ExecuteCommand(CrossfireAct(s),1.f/60);
 Check(drill.Passed() && !review.transfer.rows[2].unaided,"Crossfire correction");
 press(VK_ESCAPE);press(VK_ESCAPE);
 click(843,396,L"crossfire-recovered.png");event(0,Moment::Counter);
 press(VK_F6);
 Check(!s.Gate().Active() && s.Save()==initial && !s.Trials().seals,"Crossfire changed campaign");
 press(VK_F7);press(VK_TAB);press('7');
 Check(b.Crossfire() && !b.round && !b.pulses[0],"Crossfire keyboard entry");
 press(VK_F6);
 press(VK_F7);press('6');
 Check(b.Cadence() && !ui::KairStudy::Seen(hud.kair.guided) && !ui::KairStudy::Seen(hud.kair.crossed),
   "Re-entering training retained old measurements");
 for(int i=0;i<2400 && !s.Gate().Finished();++i)d.game->ExecuteCommand(CadenceAct(s),1.f/60);
 press('7');
 Check(b.Crossfire() && hud.kair.guided.Returned(),"Keyboard duel lost the new sample");
 press(VK_F6);
 Check(d.game->RestoreSnapshot(initial) && !ui::KairStudy::Seen(hud.kair.guided) &&
   !ui::KairStudy::Seen(hud.kair.crossed),"Kair notes leaked through load");
}
// A low orbit hides the opposite rim. Carry a real mage projectile
// across the six-spoke warning and check the full render submission.
void CrossfireCast(Renderer& renderer,const std::filesystem::path& output) {
 using namespace irontest;
 auto mage=std::make_unique<rpg::Simulation>();
 Check(mage->CreateCharacter(rpg::ClassId::Mage,"Vesta"),"Crossfire mage");
 Driver d;
 d.frame.width=960;d.frame.height=540;
 Check(d.game->RestoreSnapshot(mage->Save()),"Load crossfire mage");
 for(int key:{int(VK_F7),int('7')}){d.Button(key,true);d.Button(key,false);}
 const auto& s=d.game->State();
 const auto& b=s.Gate().bell;
 Check(b.Crossfire() && s.Class()==rpg::ClassId::Mage,"Enter mage challenge");
 d.game->SetCameraOrbit(-.48f,.18f,6.9f);
 int flight=0;
 for(int i=0;i<7200 && !s.Gate().Finished();++i) {
   auto c=CrossfireAct(s);
   if(b.Lanes()==3 && b.beat==B::Beat::Echo && b.elapsed>.62f && !s.Attacking() && !flight &&
      !b.InBeam(s.Player()))c.ability=s.Cooldown(1)>0?0:1;
   d.game->ExecuteCommand(c,1.f/60);
   if(b.Lanes()==3 && b.beat==B::Beat::Echo && s.ProjectileInFlight() && ++flight==3) {
     Check(b.plates && b.Edge(s.Player())>0,"Spell crossed the wrong warning");
     Check(renderer.BeginFrame(),"Low-orbit crossfire");
     d.game->Render(renderer);
     std::cout<<"Six spokes with mage projectile: "<<renderer.EffectVertices()<<" vertices\n";
     Check(renderer.EffectVertices()+6<=Renderer::maxEffectVertices,"Mage crowded out the warning");
     Check(renderer.Capture((output/L"crossfire-mage-low.png").wstring()) && renderer.EndFrame(false),
       "Low-orbit projectile capture");
     return;
   }
 }
 Check(false,"Missing projectile during six-spoke warning");
}
void TrailInput(Driver& d,Renderer& renderer,const std::filesystem::path& output,bool compact) {
 using namespace camptest;
 const auto& s=d.game->State();
 const auto shot=[&](const char* name) {
   Check(renderer.BeginFrame(),"Camp frame");d.game->Render(renderer);
   Check(renderer.EffectVertices()+6<=Renderer::maxEffectVertices,"Camp effect budget");
   const auto path=output/(std::string("camp-")+name+(compact?"-small.png":".png"));
   Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Camp frame capture");
 };
 const auto key=[&](int code){d.Button(code,true);d.Button(code,false);};
 const auto click=[&](int x,int y) {
   d.Point(compact?3*x/4:x,compact?3*y/4:y);d.Step();key(VK_LBUTTON);d.Point(481,320);
 };
 const auto order=s.Watch();
 if(compact) {
   key(VK_F8);shot("stove-route");click(829,467);d.Settle();
 }
 Check(order.bread.ByHeat(s.Player()),"Cannot reach stove");
 key('E');
 Check(s.Watch().camp.Baking(),"E did not start baking");
 bool loaded=false;
 for(int n=0;n<700 && s.Watch().camp.Baking();++n) {
   const auto w=s.Watch();
   if(Bake(w).interact) {
     if(w.camp.stroke==1) {
       Check(d.game->RestoreSnapshot(s.Save()),"Oven reload");
       d.game->SetCameraOrbit(compact?-.88f:-1.89f,.28f,5.6f);
       shot("oven");loaded=true;
     }
     key('E');
   } else d.Step();
 }
 Check(loaded && s.Watch().camp.loaves==3 && !s.Watch().camp.Busy(),"No finished bread");
 d.Settle();key(VK_F8);shot("directory");click(713,391);
 Check(d.game->HudInterface().hasWaypoint &&
       LanternRun::Distance(d.game->HudInterface().waypoint,order.bread.Oven())<.01f,"Oven pin");
 key(VK_F8);shot("pin");click(1102,269);
 key(VK_F8);shot("departure");click(716,467);d.Settle();
 if(compact){key(VK_F8);shot("farm-route");click(612,467);d.Settle();}
 Check(BreadRun::AtFarm(s.Player()),"Farm coach after baking");
 Check(d.game->HudInterface().hasWaypoint &&
       LanternRun::Distance(d.game->HudInterface().waypoint,C::sites[0].point)<.01f,"Camp pin after coach");
 for(int n=0;n<400 && C::Nearby(s.Player())<0;++n)
   d.game->ExecuteCommand(lanterntest::Approach(s.Player(),C::sites[0].point),1.f/60);
 d.Settle();
 Check(C::Nearby(s.Player())==0 && !d.game->HudInterface().hasWaypoint,"Camp pin did not clear on arrival");
 d.game->SetCameraOrbit(-2.53f,.39f,7.4f);shot("cold");
 key('E');d.Settle();shot("light");d.Settle();
 Check(s.Watch().camp.home==0 && s.Watch().camp.loaves==3,"E did not bind camp");
 const auto dead=At(s,WorldMap::spawn,0);
 Check(d.game->RestoreSnapshot(dead),"Fallen hero");d.Settle();shot("return");
 key(VK_RETURN);
 Check(s.Watch().atVillage && s.Watch().camp.loaves==3,"Free village recovery");
 Check(d.game->RestoreSnapshot(dead),"Fallen hero again");d.Settle();
 d.Button(VK_SHIFT,true);key(VK_RETURN);d.Button(VK_SHIFT,false);d.Settle();
 Check(s.Health()>0 && s.Watch().camp.loaves==2 && C::Nearby(s.Player())==0,"Shift recovery");
 shot("home");
}
void HuntInput(Driver& d,Renderer& renderer,const std::filesystem::path& output,bool compact) {
 using namespace rpg;
 using P=TuskHunt::Phase;
 const auto& s=d.game->State();
 auto hero=std::make_unique<Simulation>();
 if(compact)d.frame.width=960,d.frame.height=540;
 Check(hero->CreateCharacter(compact?ClassId::Mage:ClassId::Warrior,"Marsh") &&
       d.game->RestoreSnapshot(hero->Save()),"Hunter setup");
 unsigned peak=0,frames=0;
 const auto shot=[&](const wchar_t* name){
   Check(renderer.BeginFrame(),"Hunt frame");d.game->Render(renderer);
   peak=std::max(peak,renderer.EffectVertices());++frames;
   if(renderer.EffectVertices()+6>Renderer::maxEffectVertices)
     std::cerr<<"Hunt overload at "<<int(s.Watch().hunt.phase)<<" / "<<s.Watch().hunt.time<<"s\n";
   Check(renderer.EffectVertices()+6<=Renderer::maxEffectVertices,"Hunt effect budget");
   if(!name){Check(renderer.EndFrame(false),"Wave frame");return;}
   const std::wstring file=std::wstring(L"tusk-")+name+(compact?L"-small.png":L".png");
   Check(renderer.Capture((output/file).wstring()) && renderer.EndFrame(false),"Hunt capture");
 };
 const auto f8=[&](){d.Button(VK_F8,true);d.Button(VK_F8,false);};
 const auto ride=[&](){
   d.Point(compact?537:716,compact?351:468);d.Step();
   d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);d.Point(460,300);
 };
 d.Settle();f8();shot(L"board");ride();
 Check(TuskHunt::NearHorn(s.Player()) && !s.Watch().hunt.Active(),"F8 hunt ride");
 d.Settle();shot(L"horn");
 d.Button('E',true);d.Button('E',false);
 Check(s.Watch().hunt.Active() && s.TargetActor() && s.TargetActor()->id==TuskHunt::id,"Horn did not call tusker");
 unsigned seen=0;
 for(int n=0;n<60*35 && s.Watch().hunt.Active();++n) {
   d.game->ExecuteCommand(watchtest::Lure(s),1.f/60);
   const auto h=s.Watch().hunt;
   if(h.phase==P::Sight && h.time>1.65f && !(seen&1)) {shot(L"aim");seen|=1;}
   if(h.phase==P::Lock && h.time>.53f && !(seen&2)) {shot(L"lock");seen|=2;}
   if(h.phase==P::Charge && h.time>.26f && !(seen&4)) {shot(L"charge");seen|=4;}
   if(h.phase==P::Stagger && h.time>.18f && !(seen&8)) {shot(L"crash");seen|=8;}
   if(h.phase==P::Stamp && h.time>.67f && !(seen&16)) {shot(L"stamp");seen|=16;}
   if(h.phase==P::Stagger && !h.Armoured() && h.time>1.5f && !(seen&32)) {shot(L"strike");seen|=32;}
 }
 Check(seen==63 && s.Watch().hunt.Won() && s.Gold()==TuskHunt::gold,"Hunt victory");
 for(int n=0;n<300 && !s.CanTakeCoach();++n)d.Step();
 Check(s.CanTakeCoach(),"Post-hunt combat did not clear");
 shot(L"clear");f8();shot(L"return");ride();
 if(!s.Watch().atVillage)shot(L"return-missed");
 Check(s.Watch().atVillage && s.Watch().hunt.Won(),"F8 return after hunt");
 const auto paid=s.Gold();
 const auto wolfButton=[&](){
   d.Point(compact?627:836,compact?54:72);d.Step();
   d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);d.Point(460,300);
 };
 using Rescue=WolfRescue;
 using Stage=Rescue::Phase;
 d.Settle();f8();shot(L"wolf-contract");wolfButton();
 Check(Rescue::Near(s.Player()) && !s.Watch().rescue.Active() && !s.Watch().hunt.fallRemaining,"Missing snare after quick return");
 d.Settle();shot(L"snare");
 d.Button('E',true);d.Button('E',false);
 Check(s.Watch().rescue.Active() && s.TargetActor() && s.TargetActor()->id==Rescue::hunter,"Missing rescue target");
 unsigned wolfSeen=0;
 for(int n=0;n<60*55 && s.Watch().rescue.Active();++n) {
   const auto w=s.Watch().rescue;
   if(w.phase==Stage::Draw && w.lane==1)d.game->SetCameraOrbit(2.6f,.27f,8.5f);
   else if(w.phase==Stage::Flank)d.game->SetCameraOrbit(.58f,.72f,12.7f);
   d.game->ExecuteCommand(watchtest::SaveWolf(s,compact),1.f/60);
   const auto& v=s.Watch().rescue;
   if(n%12==0)shot(nullptr);
   if(v.phase==Stage::Draw && v.time>.14f && !(wolfSeen&1)){shot(L"wolf-draw");wolfSeen|=1;}
   if(v.phase==Stage::Turn && v.time>.22f && !(wolfSeen&2)){shot(L"wolf-cut");wolfSeen|=2;}
   if(v.phase==Stage::Blast && v.time>.58f && !(wolfSeen&4)){shot(L"wolf-lock");wolfSeen|=4;}
   if(v.phase==Stage::Flank && v.time>.72f && !(wolfSeen&8)){shot(L"wolf-flank");wolfSeen|=8;}
   if(v.phase==Stage::Bolt && v.time>.31f && !(wolfSeen&16)){shot(L"wolf-guard");wolfSeen|=16;}
   if(v.phase==Stage::Turn && v.broken==3 && v.time>.38f && !(wolfSeen&32)){shot(L"wolf-finish");wolfSeen|=32;}
   if(v.phase==Stage::Draw && v.lane==1 && v.time>.2f && !(wolfSeen&64)){shot(L"wolf-low");wolfSeen|=64;}
 }
 Check(wolfSeen==(compact?111u:127u) && s.Watch().rescue.Saved() && s.Health()==s.MaxHealth() &&
   s.Gold()==paid && !s.Watch().rescue.wounds,"Native snare, bolt or exposed hunter");
 for(int n=0;n<300 && !s.CanTakeCoach();++n)d.Step();
 d.game->SetCameraOrbit(-1.2f,.28f,4.6f);d.Settle();shot(L"wolf-freed");
 f8();shot(L"wolf-send");wolfButton();
 Check(s.Watch().rescue.phase==Stage::Rest,"Rest control missed");
 d.Settle();f8();shot(L"wolf-recall");wolfButton();
 Check(s.Watch().rescue.phase==Stage::Follow && s.Watch().rescue.wolf.visible,"Call control missed");
 d.Settle();f8();shot(L"wolf-return");ride();
 Check(s.Watch().atVillage && s.Watch().rescue.wolf.visible,"Companion lost after coach");
 d.game->SetCameraOrbit(.45f,.21f,5.8f);d.Settle();shot(L"wolf-home");
 // Mark the open village street through the actual atlas, then recall the
 // wolf with a right click. Movement input remains untouched throughout.
 const auto from=s.Player();
 const float scale=compact?.75f:1.f;
 d.Button('M',true);d.Button('M',false);
 d.Point(LONG(std::round(scale*(477.5f+1.85f*480/WorldMap::atlasDepth))),
         LONG(std::round(scale*(366+3.f*480/WorldMap::atlasDepth))));
 d.Step();shot(nullptr);d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);
 Check(d.game->HudInterface().hasWaypoint,"Wolf map marker");
 shot(L"wolf-map");
 d.Button('M',true);d.Button('M',false);
 d.game->SetCameraOrbit(.22f,.61f,8.3f);
 for(int i=0;i<54;++i)d.Step();
 Check(s.Watch().rescue.wolf.guiding,"Wolf did not pick up atlas route");
 shot(L"wolf-tracks");
 d.Settle();d.Settle();shot(L"wolf-wait");
 Check(s.Watch().rescue.wolf.waiting && TuskHunt::Distance(from,s.Player())==0,"Scout moved player or failed to wait");
 d.Button('M',true);d.Button('M',false);d.Step();shot(nullptr);
 d.Button(VK_RBUTTON,true);d.Button(VK_RBUTTON,false);
 d.Button('M',true);d.Button('M',false);d.Settle();d.Settle();
 Check(!d.game->HudInterface().hasWaypoint && !s.Watch().rescue.wolf.guiding &&
   TuskHunt::Distance(from,s.Watch().rescue.wolf.position)<2.2f,"Map recall did not restore heel");
 d.Settle();f8();shot(L"storm-board");ride();
 Check(TuskHunt::NearHorn(s.Player()) && !s.Watch().hunt.Active(),"F8 storm ride");
 d.Settle();shot(L"trophy");
 d.Button('E',true);d.Button('E',false);
 Check(s.Watch().hunt.Challenge() && s.Watch().hunt.broken==0,"Trophy did not start rematch");
 unsigned stormSeen=0;
 for(int n=0;n<60*60 && s.Watch().hunt.Active();++n) {
   d.game->ExecuteCommand(watchtest::Lure(s),1.f/60);
   const auto h=s.Watch().hunt;
   if(h.phase==P::Lock && h.time>.33f && !(stormSeen&1)){shot(L"storm-lock");stormSeen|=1;}
   if(!h.Pulse())continue;
   // Sample the build-up, discharge and the widest visible arc, including
   // repeated waves after the initial armour break.
   if(n%10==0)shot(nullptr);
   if(h.time>.97f && !(stormSeen&2)){shot(L"lightning");stormSeen|=2;}
   if(h.Sheltered(s.Player()) && h.Front()>4.f && !h.Passed() && !(stormSeen&4)){shot(L"shelter");stormSeen|=4;}
   if(h.storm.crossing==TuskHunt::Crossing::Shelter && !(stormSeen&8)){shot(L"safe");stormSeen|=8;}
   if(h.broken==7 && h.Arrival(s.Player())<.35f && !h.Passed() && !(stormSeen&16)){shot(L"leap");stormSeen|=16;}
   if(h.storm.crossing==TuskHunt::Crossing::Jump && !(stormSeen&32)){shot(L"crest");stormSeen|=32;}
 }
 Check(stormSeen==63 && s.Watch().hunt.Won() && s.Watch().hunt.storm.best.seals==7 && s.Gold()==paid,
   "Native storm crossing, clean win or bounty replay");
 for(int n=0;n<300 && !s.CanTakeCoach();++n)d.Step();
 shot(L"storm-clear");f8();shot(L"storm-result");ride();
 Check(s.Watch().atVillage && s.Gold()==paid && s.Watch().hunt.storm.best.seals==7,"Return with marks");
 // With the grain receipt the hunt moves underneath the other contract.
 // Exercise that separate layout and verify that an unused ride is free.
 if(compact)Check(hero->Load(s.Save()),"Carry storm records into the grain route");
 hero->Update(1.f/60,lanterntest::Begin());
 for(int n=0;n<3600 && !hero->Watch().lanterns.Paid();++n)
   hero->Update(1.f/60,lanterntest::Cover(*hero,0));
 hero->Update(1.f/60,breadtest::Order(WatchOrder::Bread));
 for(int n=0;n<2700 && !hero->Watch().bread.Choosing();++n)
   hero->Update(1.f/60,breadtest::Drive(*hero));
 hero->Update(1.f/60,breadtest::Order(WatchOrder::VillageOven));
 Check(hero->Watch().bread.Delivered() && d.game->RestoreSnapshot(hero->Save()),"Hunt after delivery");
 const auto gold=s.Gold();
 for(bool back:{false,true}) {
   d.Settle();f8();shot(back?L"orchard-home":L"orchard");
   d.Point(compact?615:820,compact?426:568);d.Step();
   d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);
   Check((back?s.Watch().atVillage:TuskHunt::NearHorn(s.Player())) && s.Gold()==gold && !s.Watch().hunt.Active() &&
         s.Watch().bread.Delivered(),"Hunt strip covered another action or changed the delivery");
   Check(s.Watch().hunt.storm.best.seals==(compact?7u:0u),"Farm route changed the storm record");
 }
 std::cout<<"Hunt "<<(compact?960:1280)<<" / "<<frames<<" samples / peak "<<peak<<"/"<<Renderer::maxEffectVertices<<" effect vertices\n";
}
void GrainInput(Driver& d,Renderer& renderer,const std::filesystem::path& output,bool compact,bool camp=false) {
 using namespace breadtest;
 const auto& s=d.game->State();
 const auto shot=[&](const wchar_t* name){
   Check(renderer.BeginFrame(),"Grain frame");d.game->Render(renderer);
   Check(renderer.EffectVertices()+6<=Renderer::maxEffectVertices,"Grain effect budget");
   Check(renderer.Capture((output/name).wstring()) && renderer.EndFrame(false),"Grain capture");
 };
 const auto open=[&](){d.Button(VK_F8,true);d.Button(VK_F8,false);};
 const auto click=[&](int x) {
   d.Point(compact?3*x/4:x,compact?351:468);d.Step();
   d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);d.Point(462,288);
 };
 auto fresh=std::make_unique<Simulation>();
 if(compact) {
   d.frame.width=960;d.frame.height=540;
   Check(fresh->CreateCharacter(ClassId::Mage,"Mira"),"Grain mage");
   fresh->Update(1.f/60,watchtest::Start(true));
   for(int n=0;n<1800 && !fresh->Watch().Paid();++n)fresh->Update(1.f/60,watchtest::Play(*fresh,n,60,1));
   for(int n=0;n<180;++n)fresh->Update(1.f/60,{});
   fresh->Update(1.f/60,Order(WatchOrder::Home));
   Check(fresh->Watch().Paid() && fresh->Watch().cut && fresh->Watch().atVillage,"Grain gate history");
 }
 fresh->Update(1.f/60,lanterntest::Begin());
 for(int n=0;n<3600 && !fresh->Watch().lanterns.Paid();++n)
   fresh->Update(1.f/60,lanterntest::Cover(*fresh,compact?0:2));
 Check(fresh->Watch().lanterns.Paid() && d.game->RestoreSnapshot(fresh->Save()),"Grain campaign");
 const int gold=s.Gold();
 d.Settle();open();
 shot(compact?L"grain-contract-small.png":L"grain-contract.png");
 click(714);
 Check(s.Watch().bread.phase==B::Phase::Ready,"Grain board action");
 unsigned seen=0;
 for(int i=0;i<2700 && !s.Watch().bread.Choosing();++i) {
   const auto command=Drive(s,compact?0:2);
   if(command.interact) {d.Button('E',true);d.Button('E',false);}
   else d.game->ExecuteCommand(command,1.f/60);
   const auto b=s.Watch().bread;
   if(b.Flying() && b.elapsed>.59f && !(seen&1)) {
     d.game->SetCameraOrbit(-2.36f,.58f,10.8f);
     shot(compact?L"grain-throw-small.png":L"grain-throw.png");seen|=1;
   }
   if(!compact && b.canCatch && b.Window(s.Watch().lanterns)-b.elapsed<.12f && !(seen&16)) {
     d.game->SetCameraOrbit(-.25f,.26f,5.7f);shot(L"grain-receive.png");seen|=16;
   }
   if(!compact && b.Carrying() && !(seen&2)) {
     d.game->SetCameraOrbit(2.32f,.29f,5.75f);shot(L"grain-carry.png");seen|=2;
   }
   if(!compact && b.Dropped() && !(seen&4)) {
     d.game->SetCameraOrbit(3.1f,.69f,10.f);shot(L"grain-spill.png");seen|=4;
   }
   if(!compact && b.Moving() && b.stop==2 && b.elapsed>.93f && !(seen&8)) {
     d.game->SetCameraOrbit(1.16f,.45f,8.6f);shot(L"grain-road.png");seen|=8;
     Check(d.game->RestoreSnapshot(s.Save()),"Moving cart restore");
   }
 }
 Check(seen==(compact?1u:31u) && s.Watch().bread.Choosing() && s.Watch().bread.caught==(compact?7u:5u),"Grain delivery");
 d.Settle();open();
 shot(compact?L"grain-choice-small.png":L"grain-choice.png");
 click(compact?829:612);
 const auto b=s.Watch().bread;
 Check(b.Delivered() && (b.phase==B::Phase::Pass)==compact && d.game->RestoreSnapshot(s.Save()),"Grain handover");
 d.Settle();open();shot(compact?L"grain-service-small.png":L"grain-service.png");
 click(compact?612:722);Check(B::AtFarm(s.Player()),"Coach to farm");d.Settle();open();
 shot(compact?L"grain-return-small.png":L"grain-return.png");click(722);
 Check(s.Watch().atVillage && s.Gold()==gold,"Return home");
 if(!compact) {
   for(int i=0;i<220 && !b.ByHeat(s.Player());++i)d.game->ExecuteCommand(lanterntest::Approach(s.Player(),b.Oven()),1.f/60);
   Check(b.ByHeat(s.Player()),"Village oven out of reach");
   d.Settle();d.game->SetCameraOrbit(-1.89f,.32f,6.2f);shot(L"grain-oven.png");
 } else {
   d.Settle();open();shot(L"grain-pass-route.png");click(829);
   Check(s.Watch().atPass && s.Watch().Paid() && b.ByHeat(s.Player()),"Coach to the watch oven");
   d.Settle();shot(L"grain-pass-oven.png");
   open();shot(L"grain-pass-return.png");click(722);
   Check(s.Watch().atVillage && s.Watch().cut && s.Gold()==gold,"Coach from watch oven");
 }
 if(camp)TrailInput(d,renderer,output,compact);
}

void LanternInput(Driver& d,Renderer& renderer,const std::filesystem::path& output,bool compact) {
 using namespace lanterntest;
 const auto& s=d.game->State();
 const auto shot=[&](const wchar_t* name){
   Check(renderer.BeginFrame(),"Lantern frame");d.game->Render(renderer);
   Check(renderer.EffectVertices()+6<=Renderer::maxEffectVertices,"Lantern effect budget");
   Check(renderer.Capture((output/name).wstring()) && renderer.EndFrame(false),"Lantern capture");
 };
 if(compact) {
   d.frame.width=960;d.frame.height=540;
   auto fresh=std::make_unique<Simulation>();
   Check(fresh->CreateCharacter(ClassId::Priest,"Alma") && d.game->RestoreSnapshot(fresh->Save()),"Lantern priest");
 }
 const int gold=s.Gold();
 d.Settle();d.Button(VK_F8,true);d.Button(VK_F8,false);
 d.Point(compact?261:348,compact?426:568);d.Step();
 shot(compact?L"lantern-board-small.png":L"lantern-board.png");
 d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);
 Check(s.Watch().lanterns.Active() && !s.Watch().Posted(),"Lantern dispatch click");
 d.Point(615,301);
 unsigned shots=0;
 for(int i=0;i<2400 && !s.Watch().lanterns.Paid();++i) {
   d.game->ExecuteCommand(Cover(s,compact?0:2),1.f/60);
   const auto l=s.Watch().lanterns;
   if(!compact && i==84)shot(L"lantern-walk.png");
   if(l.Incoming() && l.charge>0 && !l.Ready() && l.post==0 && !(shots&1)) {
     shots|=1;
     if(!compact)shot(L"lantern-seal.png");
   }
   if(!compact && l.Incoming() && l.post==1 && !l.wounds && l.Remaining()<.43f && !(shots&2)) {
     shots|=2;d.game->SetCameraOrbit(-2.39f,.71f,11.f);shot(L"lantern-rim.png");
   }
   if(!compact && l.Down() && l.aid>.34f && l.aid<.7f && !(shots&4)) {
     shots|=4;d.game->SetCameraOrbit(.28f,.36f,6.3f);shot(L"lantern-aid.png");
   }
   if(l.post==2 && l.Incoming() && l.Ready() && l.Remaining()<.31f && !(shots&8)) {
     shots|=8;d.game->SetCameraOrbit(-1.4f,compact?.43f:.57f,compact?8.5f:11.8f);
     shot(compact?L"lantern-cross-small.png":L"lantern-cross.png");
   }
   if(l.post==2 && l.Reflected() && l.elapsed>.18f && !(shots&16)) {
     shots|=16;
     if(!compact)shot(L"lantern-reflect.png");
   }
 }
 Check(shots==(compact?25u:31u) && s.Gold()==gold+(compact?30:26) && s.Watch().lanterns.Paid(),
       "Lantern recovery or reward");
 const auto save=s.Save();
 Check(d.game->RestoreSnapshot(save) && s.Watch().lanterns.Paid(),"Lantern reload");
 if(!compact) {
   d.game->SetCameraOrbit(1.3f,.8f,11.f);shot(L"lantern-return.png");
   for(int i=0;i<550 && !s.Watch().atVillage;++i)
     d.game->ExecuteCommand(Approach(s.Player(),WorldMap::spawn),1.f/60);
   Command road;road.watchOrder=WatchOrder::Road;
   d.game->ExecuteCommand(road,1.f/60);
   Check(s.Watch().Posted(),"Gate after lanterns");
   for(int j=0;j<300 && !s.Watch().lanterns.diversionUsed;++j) {
     Command c;if(j<48)c.movement={0,1};
     d.game->ExecuteCommand(c,1.f/60);
     if(s.Watch().alarm>2.2f && shots==31) {
       d.game->SetCameraOrbit(-.28f,.33f,9.7f);
       shot(L"lantern-signal.png");shots|=32;
     }
   }
   Check(shots==63 && s.Watch().lanterns.diversionUsed && s.Watch().delay>3.9f && !s.Watch().rung,
     "Gate signal after native reload");
 }
}
void StormInput(Driver& d,Renderer& renderer,const std::filesystem::path& output,bool scored,bool compact=false) {
 using namespace irontest;
 using Drill=ui::TrialReview::Practice;
 const auto& s=d.game->State();
 const auto& b=s.Gate().bell;
 const auto& review=d.game->HudInterface().review;
 const auto press=[&](int key){d.Button(key,true);d.Button(key,false);};
 if(compact) {
   d.frame.width=960;d.frame.height=540;
   auto mage=std::make_unique<rpg::Simulation>();
   Check(mage->CreateCharacter(rpg::ClassId::Mage,"Vesta") && d.game->RestoreSnapshot(mage->Save()),"Storm mage");
 }
 const auto save=s.Save();
 const auto shot=[&](const wchar_t* file) {
   Check(renderer.BeginFrame(),"Storm frame");
   d.game->Render(renderer);
   std::cout<<"Storm round "<<b.round<<" beat "<<int(b.beat)<<" effects "<<renderer.EffectVertices()<<"\n";
   Check(renderer.EffectVertices()+6<=Renderer::maxEffectVertices,"Storm overflow");
   Check(renderer.Capture((output/file).wstring()) && renderer.EndFrame(false),"Storm capture");
 };
 if(!scored)press(VK_F7);
 if(compact){press(VK_TAB);press('8');}
 else {
   d.Point(scored?1136:929,scored?485:619);d.Step();
   shot(scored?L"storm-unlock.png":L"storm-board.png");
   press(VK_LBUTTON);
 }
 Check(b.Storm() && b.Rehearsing()!=scored && b.wave==3,"Wrong Storm entry or lock");
 d.Point(865,328);d.Step();
 d.game->SetCameraOrbit(compact?0.f:.24f,compact?.17f:.83f,compact?7.6f:12.4f);
 unsigned views=0;
 int shots=0;
 bool late=false;
 for(int j=0;j<7200 && !s.Gate().Finished();++j) {
   auto c=CrossfireAct(s);
   if(compact && !b.round && b.Breached() && b.pulses[0]==1) {
     c={};
     const float until=B::breaches[0]-b.AnswerAge();
     if(!s.Attacking() && until<=combat::Contact(true)/rpg::ClassAttackRate(s.Class(),true)-.14f)c.ability=1;
   }
   if(!scored && !compact && b.round==1 && !b.pulses[1] && b.beat==B::Beat::Echo) {
     const auto p=s.Player(),q=b.BeamAt(5.1f,5.1f);
     c.movement=B::Distance(p,q)>.25f?rpg::Vec2{q.x-p.x,q.z-p.z}:rpg::Vec2{};
     c.sprint=true;
   }
   if(compact && b.round==2 && b.beat==B::Beat::Echo && b.elapsed>.52f && !s.Attacking() && !shots)
     c.ability=s.Cooldown(1)>0?0:1;
   d.game->ExecuteCommand(c,1.f/60);
   if(compact) {
     if(!late && b.Breached() && s.ProjectileInFlight() && b.pulses[0]==1) {
       const float delay=(combat::Contact(s.HeavyAttack())-s.AttackSeconds())/s.AttackRate();
       Check(b.LateContact(B::regent,delay,0),"Late shot predicted as on time");
       shot(L"storm-late.png");late=true;
     }
     if(!b.round && b.beat==B::Beat::Aim && b.pulses[0]==1)
       Check(b.CurrentToll().lateShot && b.errors==1 && !s.Gate().dealt,"Shot credited after shield");
     if(b.round==2 && b.beat==B::Beat::Echo && s.ProjectileInFlight() && ++shots==3) {
       Check(late && b.wardHits && b.errors==1,"Late replay shot did not connect with ward");
       shot(L"storm-mage-low.png");return;
     }
     continue;
   }
   if(b.beat==B::Beat::Echo && b.elapsed>.36f && !(views&(1u<<b.round))) {
     views|=1u<<b.round;
     if(!scored)shot(!b.round?L"storm-turn.png":b.round==1?L"storm-eye.png":L"storm-six.png");
   }
   if(b.round==2 && b.beat==B::Beat::Echo && b.Remaining()<.32f && !(views&8)) {
     views|=8;if(!scored)shot(L"storm-locked.png");
   }
   if(b.round==2 && b.beat==B::Beat::Aftershock && b.elapsed>.105f && !(views&16)) {
     views|=16;if(!scored)shot(L"storm-impact.png");
   }
 }
 Check(views==31 && s.Gate().phase==Phase::Victory && b.errors==int(!scored),"Storm native playthrough");
 if(scored) {
   Check(s.Trials().best[5] && s.Trials().clean&32 && s.Trials().seals==7 && s.Trials().Ore()==11,"Storm rewards");
   shot(L"storm-victory.png");press(VK_F7);
   Check(!b.Rehearsing() && b.Storm() && s.Trials().best[5] && !b.cycle,"Storm retry");
 } else {
   Check(!s.Trials().best[5] && s.Save()==save && b.openings[1]==B::Test::Outer,"Invalid practice reward");
   d.Point(425,434);d.Step();shot(L"storm-result.png");press(VK_LBUTTON);
   Check(review.Current() && review.Current()->Storm() && d.game->HudInterface().panel==ui::Panel::Review,
      "Storm review");
   shot(L"storm-review.png");press('E');
   for(int k=0;k<450 && review.practice.phase==Drill::Phase::Loading;++k)d.Step();
   Check(review.practice.phase==Drill::Phase::Ready && b.round==1,"Storm rebuild");
   press('Y');press(VK_RETURN);
   for(int k=0;k<200 && review.practice.phase==Drill::Phase::Live;++k)
     d.game->ExecuteCommand(CrossfireAct(s),1.f/60);
   Check(review.practice.Passed() && !review.transfer.rows[2].unaided,"Storm correction");
   press(VK_ESCAPE);press(VK_ESCAPE);
   Check(b.errors==1 && s.Save()==save,"Storm retake leaked");
 }
 press(VK_F6);
 Check(!s.Gate().Active() && (scored?s.Trials().best[5]!=0:s.Save()==save),"Storm return");
}
void BellInput(Renderer& renderer,const std::filesystem::path& output) {
 CadenceInput(renderer,output);
 using namespace irontest;
 Driver d;const auto& s=d.game->State();
 const auto shot=[&](const wchar_t* file) {
   Check(renderer.BeginFrame(),"Bell frame");
   d.game->Render(renderer);
   if(s.Gate().bell.Peal() && !s.Gate().Finished()) {
     std::cout<<"Peal frame "<<int(s.Gate().bell.beat)<<" effects "<<renderer.EffectVertices()<<"\n";
     Check(renderer.EffectVertices()+6<=Renderer::maxEffectVertices,"Peal clipped an effect");
   }
   if(s.Gate().bell.Choir() && !s.Gate().Finished()) {
     std::cout<<"Choir frame "<<int(s.Gate().bell.beat)<<" effects "<<renderer.EffectVertices()<<"\n";
     Check(renderer.EffectVertices()+6<=Renderer::maxEffectVertices,"Choir clipped a combat effect");
   }
   Check(renderer.Capture((output/file).wstring()) && renderer.EndFrame(false),"Bell capture");
 };
 const auto press=[&](int key){d.Button(key,true);d.Button(key,false);};
 const auto click=[&](int x,int y,const wchar_t* file){d.Point(x,y);d.Step();shot(file);press(VK_LBUTTON);};
 const auto& hud=d.game->HudInterface();
 const auto& review=hud.review;
 using Practice=ui::TrialReview::Practice;
 using Status=Practice::Phase;
 using Verdict=Practice::Verdict;
 const auto& drill=review.practice;
 const auto ready=[&] {
   for(int i=0;i<400 && drill.phase==Status::Loading;++i)d.Step();
   Check(drill.phase==Status::Ready && s.Gate().practice && !s.Gate().Finished(),"Missing restored practice checkpoint");
   Check(s.Gate().time==review.Current()->frames[drill.start].time,"Practice clock drifted before Enter");
 };
 const auto toMoment=[&](ui::TrialTape::Moment moment) {
   press(VK_HOME);
   for(int i=0;i<220;++i) {
     const auto& tape=*review.Current();
     if(tape.frames[tape.Index(review.cursor)].moment==moment)return;
     if(review.cursor>=tape.Duration())break;
     press(VK_RIGHT);
   }
   Check(false,"Missing review event");
 };
 d.Button(VK_F7,true);d.Button(VK_F7,false);
 d.Point(414,480);d.Step();shot(L"bells.png");
 d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);
 Check(s.Gate().bell.tier==1 && s.Gate().Active(),"Trial board entry");
 d.Point(1130,300);
 bool bond=false,blast=false,surge=false,seal=false;
 for(int i=0;i<11000 && !s.Gate().Finished();++i) {
   d.game->ExecuteCommand(Act(s),1.f/60);
   const auto& t=s.Gate().bell;
   if(!bond && t.wave==1 && s.Gate().phase==Phase::Battle) {
     bond=true;shot(L"bells-bond.png");
     d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);
     Check(s.TargetActor() && s.TargetActor()->id==B::first+1,"Trial tracker did not pick the second brother");
     d.Point(1127,265);shot(L"bells-target.png");
     d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);
     Check(s.TargetActor() && s.TargetActor()->id==B::first,"Trial tracker did not pick the first brother");
     d.Point(830,95);
   }
   if(!blast && t.beat==Beat::Locked && t.elapsed>.47f){blast=true;shot(L"bells-blast.png");}
   if(!surge && t.beat==Beat::Surge && t.Fraction()>.36f){surge=true;shot(L"bells-wave.png");}
   if(!seal && t.beat==Beat::Refuge && t.elapsed>.6f){seal=true;shot(L"bells-seal.png");}
 }
 shot(L"bells-result.png");
 Check(bond && blast && surge && seal && s.Gate().phase==Phase::Victory,"Trial run incomplete");
 d.game->SetCameraOrbit(1.34f,.53f,8.f);
 const auto save=s.Save();
 click(1090,443,L"review-open.png");
 Check(hud.panel==ui::Panel::Review && review.Current() && !review.playing,"Review entry");
 toMoment(ui::TrialTape::Moment::Strike);shot(L"review-roan.png");
 const float contact=review.cursor;
 press('V');
 bool forecast=false;
 for(int tick=0;tick<300 && review.playing;++tick) {
   const auto& tape=*review.Current();
   if(!forecast && tape.frames[tape.Index(review.cursor)].Warning()>0) {
     forecast=true;shot(L"review-warning.png");
   }
   d.Step();
 }
 Check(forecast && !review.playing && review.cursor==contact && review.stopAt<0,"Lead-in missed the impact");
 const auto copperTime=s.Gate().time;
 const auto copperTape=review.runs[0];
 click(300,76,L"practice-button.png");ready();
 Check(std::abs(d.game->CameraYaw())<.001f && std::abs(d.game->CameraPitch()-.67f)<.001f &&
       std::abs(d.game->CameraRange()-10.f)<.001f,"Restored the finishing orbit at the attack");
 Check(s.Save()==save && s.Trials().Ore()==2 && drill.attempt==1,"Rewind lost Copper reward");
 click(1060,480,L"practice-roan.png");
 Check(drill.phase==Status::Live,"Mouse start failed");
 for(int i=0;i<100 && drill.phase==Status::Live;++i)d.Step();
 Check(drill.phase==Status::Result && drill.verdict==Verdict::Hit && drill.loss>0,"Unanswered swing scored as a dodge");
 shot(L"practice-hit.png");
 const auto stopped=s.Gate().time;d.Settle();
 Check(stopped==s.Gate().time,"Practice result kept ticking");
 press(VK_F7);ready();press('Y');
 Check(drill.attempt==2 && !drill.path,"Practice retry or trail toggle");
 press(VK_RETURN);
 d.Button('A',true);
 for(int i=0;i<100 && drill.phase==Status::Live;++i)d.Step();
 d.Button('A',false);
 Check(drill.phase==Status::Result && drill.verdict==Verdict::Evaded && drill.clears==1,"Strafe did not evade Roan");
 shot(L"practice-evaded.png");
 click(1140,522,L"practice-back.png");
 Check(std::abs(d.game->CameraYaw()-1.34f)<.001f && std::abs(d.game->CameraPitch()-.53f)<.001f &&
       std::abs(d.game->CameraRange()-8.f)<.001f,"Review lost its own orbit");
 Check(hud.panel==ui::Panel::Review && !drill.Active() && review.cursor==contact && s.Gate().time==copperTime &&
    review.runs[0]==copperTape && s.Save()==save,"Review return changed result");
 press('E');ready();press(VK_RETURN);
 for(int i=0;i<100 && drill.phase==Status::Live;++i)d.Step();
 const int nextError=review.NextMistake();
 Check(nextError>=0 && drill.phase==Status::Result,"No second mistake");
 click(1070,564,L"practice-next.png");ready();
 Check(drill.event==std::size_t(nextError) && review.Current()->frames[drill.event].Bad() &&
       drill.attempt==1 && !drill.clears && s.Save()==save,"Next mistake lost the original run");
 press(VK_ESCAPE);
 toMoment(ui::TrialTape::Moment::Blast);shot(L"review-crucible.png");
 press('E');ready();shot(L"practice-crucible.png");press(VK_ESCAPE);
 toMoment(ui::TrialTape::Moment::Wave);shot(L"review-wave.png");
 press('E');ready();press(VK_RETURN);
 for(int i=0;i<450 && drill.phase==Status::Live;++i) {
   auto action=Act(s);action.jump=false;
   d.game->ExecuteCommand(action,1.f/60);
 }
 Check(drill.verdict==Verdict::Missed && drill.hint==Practice::Hint::NoJump &&
   drill.shortfall==B::jumpClearance,"Grounded wave did not teach jump height");
 shot(L"practice-wave-miss.png");
 press(VK_F7);ready();press(VK_RETURN);
 for(int i=0;i<450 && drill.phase==Status::Live;++i)d.game->ExecuteCommand(Act(s),1.f/60);
 Check(drill.phase==Status::Result && drill.Passed(),"Original jump could not clear the wave");
 press('R');
 toMoment(ui::TrialTape::Moment::Seal);shot(L"review-seal.png");
 press('E');ready();press(VK_ESCAPE);
 press(VK_HOME);press(VK_SPACE);d.Settle();
 Check(review.playing && review.cursor>0 && review.cursor<2,"Review clock");
 d.frame.focused=false;d.Step();d.frame.focused=true;d.Step();
 Check(!review.playing && !d.game->WantsMouseLook(),"Review focus loss");
 d.Point(232,539);d.Step();shot(L"review-home.png");d.Button(VK_LBUTTON,true);
 d.Point(860,531);d.Step();d.Button(VK_LBUTTON,false);
 Check(std::abs(review.cursor/review.Current()->Duration()-.76f)<.02f && !d.game->WantsMouseLook(),
       "Graph drag missed or became mouse look");
 click(822,114,L"review-seek.png");
 Check(review.cursor==review.Current()->stages[1].start && s.Save()==save,"Stage selection or reward");
 press(VK_ESCAPE);
 Check(hud.panel==ui::Panel::None,"Review escaped into the system menu");
 d.Button(VK_F7,true);d.Button(VK_F7,false);
 Check(!review.Current() && s.Gate().bell.tier==1 && s.Gate().bell.wave==1 && s.Save()==save,"Trial restart");
 d.Button(VK_F6,true);d.Button(VK_F6,false);
 Check(!s.Gate().Active() && s.Trials().Ore()==2 && s.ForgeResources().earned==2,"Lost trial award");
 d.Button(VK_F7,true);d.Button(VK_F7,false);shot(L"bells-record.png");
 // Use the real Copper reward, without altering a save or granting test ore.
 for(int i=1;i<=3;++i) {
   const Rune key=Rune(i);
   if(i==1)click(861,568,L"runes-open.png");
   else press(VK_F4);
   click(377+261*(i-1),456,L"runes-pick.png");
   Check(s.Engraving().kind==key,"Did not equip the selected rune");
   d.Point(14,217);shot(i==1?L"runes.png":i==2?L"runes-storm-page.png":L"runes-guard-page.png");
   press(VK_F7);click(412,483,L"runes-entry.png");
   Check(s.Gate().bell.tier==1 && s.Engraving().kind==key,"Runes trial entry");
   d.Point(24,260);
   bool seen=false,cast=false,impact=false,falling=false,decay=false;
   const auto ranges=[&](const wchar_t* nearFile,const wchar_t* farFile){
     const float yaw=d.game->CameraYaw(),pitch=d.game->CameraPitch(),range=d.game->CameraRange();
     // Same simulation tick, including the precise enemy windup and call age.
     d.game->SetCameraOrbit(yaw,pitch,6.5f);shot(nearFile);
     d.game->SetCameraOrbit(yaw,pitch,12.f);shot(farFile);
     d.game->SetCameraOrbit(yaw,pitch,range);
   };
   for(int tick=0;tick<10000 && !s.Gate().Finished();++tick) {
     const auto& r=s.Engraving();
     auto c=Act(s);
     if(cast && !impact)c.ability=-1;
     d.game->ExecuteCommand(c,1.f/60);
     const auto phase=i==1?RuneState::Flash::Ember:i==2?RuneState::Flash::Storm:RuneState::Flash::Raised;
     if(!seen && r.flash==phase && r.glow>0 && r.glow<.56f) {
       seen=true;
       shot(i==1?L"runes-ember.png":i==2?L"runes-storm.png":L"runes-guard.png");
     }
     if(seen && !cast && !*s.InvocationStatus()) {
       d.Point(976,621);d.Step();
       Check(s.InvocationAim().valid,"No world preview for a ready invocation");
       shot(i==1?L"invoke-aim.png":i==2?L"invoke-link.png":L"invoke-ready.png");
       press(i==2?VK_LBUTTON:'T');
       Check(r.uses==1 && r.call.pending,"Rune key or action button did not spend a charge");
       cast=true;d.Point(24,260);d.Step();
     }
     if(i==1 && !falling && r.call.pending && r.call.next<.112f) {
       falling=true;shot(L"invoke-skyfall.png");
       ranges(L"fall-near.png",L"fall-far.png");
     }
     if(!impact && r.call.count && r.call.hits[0].age>(i==2?.27f:.16f)) {
       impact=true;
       shot(i==1?L"invoke-fire.png":i==2?L"invoke-current.png":L"invoke-vigil.png");
       if(i==1)ranges(L"fire-near.png",L"fire-far.png");
       if(i==3)ranges(L"vigil-near.png",L"vigil-far.png");
     }
     if(i==1 && impact && !decay && r.call.count && r.call.hits[0].age>.52f){
       decay=true; ranges(L"embers-near.png",L"embers-far.png");
     }
   }
   Check(impact && rpg::Rune(i)==s.Engraving().kind && (i!=1 || (falling && decay)),"Missing invocation presentation");
   Check(seen && s.Gate().phase==Phase::Victory && !s.Gate().bell.payout,"Missing discharge or trial reward leakage");
   if(i==3)shot(L"runes-result.png");
   press(VK_F6);
   Check(s.Engraving().kind==key && !s.Engraving().left && !s.Engraving().bursts,"Trial rune state leaked");
 }
 press(VK_F4);click(899,456,L"runes-remove.png");
 Check(s.Engraving().kind==Rune::None && s.ForgeResources().earned==2,"Removing the rune cost ore");
 click(638,456,L"choir-rune.png");
 Check(s.Engraving().kind==Rune::Storm,"Storm inscription");
 press(VK_F7);click(870,151,L"choir-tab.png");
 click(870,481,L"choir-board.png");
 Check(s.Gate().bell.Choir(),"Choir trial entry");
 d.Point(23,290);d.Step();
 bool aimed=false,lock=false,shards=false,echo=false,dual=false,secondLock=false,impactSeen=false,echoStrike=false;
 for(int i=0;i<10000 && !s.Gate().Finished();++i) {
   auto c=ChoirAct(s);
   const auto& b=s.Gate().bell;
   if(!dual && c.invoke) {
     d.Button('V',true);shot(L"choir-preview.png");d.Button('V',false);
     Check(!s.Engraving().uses && s.InvocationAim().targets==2,"Preview spent a charge or lost a cantor");
     press('T');dual=true;c.invoke=false;
   }
   // Give the last echo enough time to reach the camera even with early crits.
   if(!b.plates && b.wave==3 && !echo)c.ability=-1;
   d.game->ExecuteCommand(c,1.f/60);
   if(!aimed && b.beat==Beat::Aim && b.Aligned() && b.elapsed>1.f){aimed=true;shot(L"choir-aim.png");}
   if(!lock && b.beat==Beat::Chant && b.elapsed>.47f){lock=true;shot(L"choir-lock.png");}
   if(!shards && b.broken && b.elapsed>.19f){shards=true;shot(L"choir-shards.png");}
   if(!secondLock && b.cycle==1 && b.beat==Beat::Chant && b.elapsed>.43f) {
     secondLock=true;shot(L"choir-far.png");
   }
   if(!impactSeen && b.cycle==2 && b.broken && b.elapsed>.18f) {
     impactSeen=true;shot(L"choir-impact.png");
   }
   if(!echo && b.beat==Beat::Echo && b.elapsed>.39f){echo=true;shot(L"choir-echo.png");}
   if(!echoStrike && b.echo && b.beat==Beat::Aftershock && b.elapsed>.08f) {
     echoStrike=true;shot(L"choir-echo-impact.png");
   }
 }
 Check(dual && aimed && lock && shards && echo && secondLock && impactSeen && echoStrike,"Missing choir presentation");
 Check(s.Gate().phase==Phase::Victory && s.Gate().bell.payout==9,"Failed choir challenge");
 shot(L"choir-victory.png");press(VK_F6);
 Check(s.Trials().duet && s.Trials().Ore()==11 && !s.Gate().Active(),"Choir campaign return");
 press(VK_F7);click(870,151,L"choir-reopen.png");shot(L"choir-record.png");
 for(int part=1;part<=3;++part) {
   if(part>1) {
     press(VK_F7);
     click(870,151,L"choir-return.png");
   }
   click(544+(part-1)*167,535,L"choir-lessons.png");
   Check(s.Gate().bell.lesson==B::Lesson(part),"Wrong rehearsal entry");
   for(int step=0;step<133;++step)d.game->ExecuteCommand({},1.f/60);
   shot(part==1?L"rehearsal-duet.png":part==2?L"rehearsal-prism.png":L"rehearsal-echo.png");
   if(part==1) {
     for(int i=0;i<900 && !s.Gate().Finished();++i)d.game->ExecuteCommand(ChoirAct(s),1.f/60);
     Check(s.Gate().phase==Phase::Victory && !s.Gate().bell.payout,"Duet lesson result");
     shot(L"rehearsal-complete.png");
   }
   press(VK_F7);
   Check(s.Gate().bell.lesson==B::Lesson(part) && s.Gate().time<.2f,"F7 lost rehearsal");
   press(VK_F6);
   Check(!s.Gate().Active() && s.Trials().duet && s.Trials().Ore()==11,"F6 lost record");
 }
 press(VK_F7);press(VK_TAB);press('3');
 Check(s.Gate().bell.lesson==B::Lesson::Echo,"Keyboard rehearsal entry");
 for(int i=0;i<360;++i)d.game->ExecuteCommand({},1.f/60);
 Check(s.Gate().bell.cycle==1 && s.Gate().bell.beat==Beat::Exposed,"Echo did not wait for a second start");
 shot(L"rehearsal-seal.png");
 for(int i=0;i<3100 && !s.Gate().Finished();++i)d.game->ExecuteCommand({},.05f);
 press('R');
 Check(hud.panel==ui::Panel::Review && review.Current() && s.Gate().phase==Phase::Timeout &&
   review.Current()->frames[review.Current()->Index(review.cursor)].moment==ui::TrialTape::Moment::Echo,
   "Echo review did not focus the first mistake");
 shot(L"review-echo.png");
 press(VK_HOME);d.Button(VK_SHIFT,true);press(VK_RIGHT);d.Button(VK_SHIFT,false);
 Check(review.Current()->frames[review.Current()->Index(review.cursor)].errors==1,"Damage navigation");
 press('E');ready();shot(L"practice-echo.png");
 press(VK_RETURN);d.Settle();d.frame.focused=false;d.Step();d.frame.focused=true;d.Step();
 Check(drill.phase==Status::Ready && drill.elapsed>0,"Focus loss did not hold the drill");
 press(VK_RETURN);
 for(int i=0;i<150 && drill.phase==Status::Live;++i)d.Step();
 Check(drill.verdict==Verdict::Missed && drill.loss==drill.originalLoss,"Echo miss not reproduced");
 Check(drill.hint==Practice::Hint::InBeam && drill.shortfall>.01f,"Echo gave no sidestep feedback");
 shot(L"practice-echo-miss.png");
 press(VK_RETURN);ready();press(VK_RETURN);
 d.Button('D',true);for(int i=0;i<29;++i)d.Step();d.Button('D',false);
 for(int i=0;i<150 && drill.phase==Status::Live;++i)d.Step();
 Check(drill.verdict==Verdict::Clean && !drill.loss && drill.clears==1 && drill.attempt==2,"Echo second chance failed");
 shot(L"practice-echo-clear.png");
 press(VK_F6);
 Check(!drill.Active() && !s.Gate().Active() && !review.Current() && s.Trials().Ore()==11,"F6 leaked practice");
 const auto campaign=s.Save();
 press(VK_F7);press(VK_TAB);
 click(719,572,L"pair-entry.png");
 shot(L"pair-setup.png");
 press('3'); // Iron is still locked. Choir must stay selected.
 press('8'); // No engraving
 click(821,324,L"pair-no-rune.png"); // Ember
 press('8'); // Storm
 press(VK_RETURN);
 const auto& pair=s.Gate().pair;
 Check(pair.Active() && pair.side==0 && s.Gate().bell.Choir() && s.Engraving().kind==Rune::Bastion &&
       s.Items().GuardCount()==3 && pair.kits[1].rune==Rune::Storm,"Keyboard comparison setup");
 for(int leg=0;leg<2;++leg) {
   bool split=false;
   for(int i=0;i<9200 && !s.Gate().Finished();++i) {
     d.game->ExecuteCommand(ChoirAct(s),1.f/60);
     if(!split && leg && pair.runs[1].splits[0] && s.Gate().bell.beat==Beat::Chant) {
       split=true;shot(L"pair-pace.png");
     }
   }
   Check(pair.runs[leg].Complete() && (!leg || split) && s.Save()==campaign,"Comparison result");
   if(!leg) {
     click(774,533,L"pair-first.png");
     Check(pair.side==1 && s.Engraving().kind==Rune::Storm && !s.Items().GuardCount(),"Mouse comparison swap");
     press(VK_F7);
     Check(pair.side==1 && pair.runs[0].Complete() && !pair.runs[1].elapsed,"Lost A on retry");
   }
 }
 shot(L"pair-result.png");
 press('R');
 Check(hud.panel==ui::Panel::Review && review.side==1 && review.runs[0] && review.runs[1],"Missing paired review");
 click(982,115,L"review-boss-tab.png");
 Check(review.Current()->frames[review.Current()->Index(review.cursor)].stage==2,"Boss tab landed in Crystals");
 press(VK_LEFT);
 Check(review.Current()->frames[review.Current()->Index(review.cursor)].moment==ui::TrialTape::Moment::Prism &&
   review.Current()->frames[review.Current()->Index(review.cursor)].stage==1,"Last beam left the wrong stage");
 toMoment(ui::TrialTape::Moment::Prism);shot(L"review-prism.png");
 toMoment(ui::TrialTape::Moment::Strike);shot(L"review-compare.png");
 {
   localization::DisplayScope english(localization::Language::English);
   shot(L"review-english.png");
 }
 toMoment(ui::TrialTape::Moment::Prism);
 const auto position=review.cursor-review.Current()->stages[1].start;
 const auto retained=review;
 press(VK_TAB);
 Check(review.side==0 && pair.side==1 && std::abs(review.cursor-review.Current()->stages[1].start-position)<.001f,
       "Review swapped gear or lost stage time");
 toMoment(ui::TrialTape::Moment::Prism);
 press('E');ready();
 Check(s.Items().GuardCount()==3 && s.Engraving().kind==Rune::Bastion && s.Save()==campaign,"Rewound the wrong kit");
 press(VK_RETURN);
 for(int i=0;i<400 && drill.phase==Status::Live;++i) {
   d.game->ExecuteCommand(ChoirAct(s),1.f/60);
   if(i==95)shot(L"practice-aim.png");
 }
 Check(drill.verdict==Verdict::Clean && s.Save()==campaign,"Practice crystal check");
 press(VK_ESCAPE);
 Check(pair.side==1 && pair.runs[0].Complete() && pair.runs[1].Complete() && review.side==0 &&
   s.Engraving().kind==Rune::Storm && s.Save()==campaign,"Practice result replaced the active pair");
 press(VK_RETURN);
 Check(pair.side==1 && s.Gate().Finished(),"Review replayed campaign input");
 click(800,595,L"review-swap.png");
 Check(review.side==1 && s.Save()==campaign,"Review mouse swap");
 click(960,600,L"review-close.png");
 Check(hud.panel==ui::Panel::None,"Mouse could not close review");
 press(VK_RETURN);
 Check(pair.side==0 && !pair.runs[0].elapsed && pair.runs[1].Complete() &&
       !review.runs[0] && review.runs[1]==retained.runs[1],"Keyboard comparison swap");
 press(VK_F6);
 Check(!review.runs[0] && !review.runs[1] && retained.runs[0]->Duration()>0,"Review retention after return");
 Check(!pair.Active() && s.Save()==campaign && s.Engraving().kind==Rune::Storm,"F6 kept loan");
 press(VK_F7);press('4');press('5');press('6');press('7');press('8');
 click(840,550,L"pair-buttons.png");
 Check(pair.Active() && pair.kits[0].temper==Temper::None && pair.kits[0].rune==Rune::None &&
   pair.kits[1].temper==Temper::Guard && pair.kits[1].rune==Rune::Bastion,"Kit hotkeys");
 press(VK_F6);
 press(VK_F7);press('4');press(VK_TAB);press('1');
 Check(s.Gate().bell.tier==1 && !pair.Active(),"Keyboard Copper");
 for(int i=0;i<3000 && !s.Gate().Finished();++i)d.game->ExecuteCommand({},1.f/60);
 press('R');
 Check(hud.panel==ui::Panel::Review && s.Gate().phase==Phase::Defeat && review.cursor>0,"Defeat review");
 shot(L"review-defeat.png");press(VK_END);
 Check(review.cursor==s.Gate().time && s.Save()==campaign,"Review changed the campaign");
 press(VK_F6);
 press(VK_F7);press(VK_TAB);press(VK_RETURN);
 Check(s.Gate().bell.Choir() && !s.Gate().bell.Rehearsing() && !pair.Active(),"Keyboard Choir");
 press(VK_F6);
 press(VK_F7);press(VK_TAB);press('2');
 const auto& crystal=s.Gate().bell;
 Check(crystal.lesson==B::Lesson::Prisms,"Prism exercise");
 for(int i=0;i<60*40 && !s.Gate().Finished();++i) {
   auto c=ChoirAct(s,false);
   if(!crystal.cycle && crystal.beat==Beat::Aim) {
     c={};
     const Vec2 point{B::centre.x+4.f,B::centre.z};
     if(B::Distance(s.Player(),point)>.25f) {
       c.movement={point.x-s.Player().x,point.z-s.Player().z};c.sprint=true;
     }
   }
   d.game->ExecuteCommand(c,1.f/60);
 }
 Check(s.Gate().Finished() && crystal.errors==1 && s.Save()==campaign,"Missed crystal exercise");
 press('R');toMoment(ui::TrialTape::Moment::Prism);
 const auto& miss=review.Current()->frames[review.Current()->Index(review.cursor)];
 Check(miss.AimCorrection().socket==1 && !miss.lost,"No recovery guide for a harmless miss");
 shot(L"choir-aim-correction.png");press('E');ready();press('Y');press(VK_RETURN);
 for(int i=0;i<500 && drill.phase==Status::Live;++i)d.game->ExecuteCommand(ChoirAct(s,false),1.f/60);
 Check(drill.verdict==Verdict::Clean && !drill.usedTrail && s.Save()==campaign,"Unaided prism correction");
 press(VK_F6);
 press(VK_F7);click(415,630,L"peal-entry.png");
 Check(s.Gate().bell.Peal(),"Peal footer did not start the trial");
 press(VK_F6);
 press(VK_F7);press('6');
 for(int i=0;i<2400 && !s.Gate().Finished();++i)d.game->ExecuteCommand(CadenceAct(s),1.f/60);
 Check(hud.kair.guided.Returned() && !ui::KairStudy::Seen(hud.kair.scored),"Missing guided comparison");
 click(457,566,L"peal-shortcut.png");
 Check(s.Gate().bell.Peal() && !s.Gate().bell.Rehearsing() && s.Gate().bell.wave==1 &&
   hud.kair.guided.Returned(),"Scored shortcut skipped Roan or lost the sample");
 press(VK_F6);
 press(VK_F7);press(VK_TAB);press('5');
 const auto& peal=s.Gate().bell;
 Check(peal.Peal(),"Missing Peal keyboard binding");
 d.Point(862,330);d.Step();
 bool roan=false,varg=false,locked=false,pulse=false;
 for(int i=0;i<7300 && !s.Gate().Finished();++i) {
   auto c=PealAct(s);
   if(peal.beat==Beat::Echo && !peal.cycle)c.jump=false;
   d.game->ExecuteCommand(c,1.f/60);
   if(!roan && peal.wave==1 && s.Enemies()[0].windup>.05f) {shot(L"peal-roan.png");roan=true;}
   if(!varg && peal.beat==Beat::Surge && peal.Fraction()>.32f) {shot(L"peal-varg.png");varg=true;}
   if(!locked && peal.beat==Beat::Echo && peal.elapsed>.82f) {shot(L"peal-kair.png");locked=true;}
   if(!pulse && peal.beat==Beat::Aftershock && peal.success && peal.elapsed>.095f) {shot(L"peal-impact.png");pulse=true;}
 }
 Check(roan && varg && locked && pulse && s.Gate().phase==Phase::Victory &&
       peal.errors==1 && s.Trials().seals==3 && s.Trials().Ore()==11,"Partial seal victory");
 const auto partial=s.Save();
 click(482,450,L"peal-result.png");
 Check(review.Current() && review.Current()->Peal() && hud.panel==ui::Panel::Review &&
   review.Current()->frames[review.Current()->Index(review.cursor)].moment==ui::TrialTape::Moment::Echo &&
   review.Current()->frames[review.Current()->Index(review.cursor)].errors==1,"Wrong opening in Peal review");
 shot(L"peal-review.png");
 press('E');ready();press(VK_RETURN);
 for(int i=0;i<150 && drill.phase==Status::Live;++i)d.game->ExecuteCommand({},1.f/60);
 Check(drill.hint==Practice::Hint::DoubleFault && !review.transfer.rows[2].unaided,"Lost double fault");
 press(VK_RETURN);ready();press('Y');press(VK_RETURN);
 for(int i=0;i<150 && drill.phase==Status::Live;++i)d.game->ExecuteCommand(PealAct(s),1.f/60);
 Check(drill.verdict==Verdict::Clean && review.transfer.rows[2].unaided && s.Save()==partial,"Unaided practice");
 press(VK_ESCAPE);press(VK_F7);
 for(int i=0;i<7300 && !s.Gate().Finished();++i)d.game->ExecuteCommand(PealAct(s),1.f/60);
 const auto& record=review.transfer.rows[2];
 Check(hud.kair.guided.Returned() && hud.kair.scored.verdict==B::Test::Grounded &&
   !hud.kair.scored.Returned(),"A later clean scored attempt erased the first miss");
 Check(s.Gate().phase==Phase::Victory && record.first==B::Test::Grounded && record.unaided &&
       record.next==B::Test::Clean && s.Trials().seals==7 && (s.Trials().clean&16),"Lost practice comparison");
 shot(L"peal-transfer.png");
 StormInput(d,renderer,output,true);
 Check(!review.Current() && review.transfer.rows[2].first==B::Test::Pending &&
    s.Trials().seals==7 && s.Trials().Ore()==11,"Stale session or Peal reward leak");
 press(VK_F7);shot(L"peal-record.png");press(VK_ESCAPE);
 Check(renderer.ValidateDebugMessages(),"Bell D3D validation");
}
void GateInput(Renderer& renderer) {
 Driver d;
 const auto& s=d.game->State();
 d.game->SetCameraOrbit(.8f,.53f,7.5f);
 const auto yaw=d.game->CameraYaw(),pitch=d.game->CameraPitch(),range=d.game->CameraRange();
 const auto home=s.Save();
 d.Button(VK_F6,true);d.Settle();
 Check(s.Gate().Active() && s.Gate().time>.9f && s.Gate().time<1.2f,"Held F6 repeated the drill toggle");
 d.Button(VK_F6,false);d.Settle();
 Check(s.Gate().phase==rpg::GateDrill::Phase::Battle && s.TargetActor() && s.TargetActor()->id==100,"Starting gate target");
 d.Point(1100,280);
 Check(renderer.BeginFrame(),"Gate HUD begin");
 d.game->Render(renderer);Check(renderer.EndFrame(false),"Gate HUD render");
 d.Button(VK_LBUTTON,true);
 Check(!d.game->WantsMouseLook() && s.TargetActor() && s.TargetActor()->id==101,"Clicking reaver row captured the world");
 d.Button(VK_LBUTTON,false);
 d.Button(VK_F7,true);d.Button(VK_F7,false);
 Check(s.Gate().time<.1f && s.TargetActor() && s.TargetActor()->id==100,"Retry kept prior clock or target");
 d.Button(VK_F6,true);
 Check(!s.Gate().Active() && s.Save()==home && std::abs(d.game->CameraYaw()-yaw)<.001f &&
       std::abs(d.game->CameraPitch()-pitch)<.001f && std::abs(d.game->CameraRange()-range)<.001f,
       "F6 did not restore campaign and camera");
 d.Button(VK_F6,false);d.Button(VK_F7,true);
 Check(!s.Gate().Active(),"F7 entered an inactive drill");
}
void DressingInput(Renderer& renderer) {
 Driver d;
 auto snap=d.game->State().Save();
 const auto start=snap.find('\n',snap.find("PROFILE "))+1;
 const auto hp=snap.find(' ',snap.find(' ',start)+1)+1;
 snap.replace(hp,snap.find(' ',hp)-hp,"40");
 Check(d.game->RestoreSnapshot(snap),"Dressing input setup");
 const auto& s=d.game->State();
 d.Button('H',true);
 for(int n=0;n<26;++n)d.Step();
 Check(s.Care().active && s.Health()==40,"Held H toggled aid or healed early");
 Check(std::abs(presentation::CapturePlayer(s).wrapPhase-.5f)<.03f,"Missing hand cycle");
 d.Button('H',false);
 d.Button('X',true);d.Button('X',false);d.Settle();
 Check(!s.Care().active && s.Health()==40,"X should cancel without healing");
 d.Button('H',true);d.Button('H',false);d.Settle();
 Check(s.Care().active && s.Health()==65,"One pulse from a single H tap");
 d.Button('W',true);d.Button('W',false);d.Settle();
 Check(!s.Care().active && s.Health()==65,"Movement must keep only completed healing");
 const auto render=[&]{
   Check(renderer.BeginFrame(),"Dressing frame");
   d.game->Render(renderer);Check(renderer.EndFrame(false),"Dressing render");
 };
 d.Point(608,46);render();
 const auto click=[&]{d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);};
 click();
 Check(s.Care().active && !d.game->WantsMouseLook(),"Click dressing board to start");
 click();
 Check(s.Care().active,"Stale start turned into a cancellation");
 render();click();
 Check(!s.Care().active,"Click active dressing board to cancel");
 click();
 Check(!s.Care().active,"Stale stop started a new dressing");
}
void FreeLook(){
 for(float dt:{1.f/30,1.f/60,1.f/144}){
  Driver d;const float facing=d.game->State().Facing();const auto standing=d.game->State().Player();
  d.Button(VK_LBUTTON,true);Check(d.game->MouseLookButtons()==MK_LBUTTON,"LMB world press did not own camera capture");
  d.frame.mouseX=100;d.frame.mouseY=20;d.Step(dt);d.Settle();
  Check(d.game->CameraYaw()>.59f && d.game->CameraPitch()>.52f,"LMB did not rotate both view axes");
  Check(d.game->State().Facing()==facing && d.game->State().Player().x==standing.x && d.game->State().Player().z==standing.z,
    "Free look turned or moved the planted champion");
  d.frame.down['W']=true;for(int n=0;n<12;++n)d.Step(dt);
  Check(std::abs(d.game->State().Player().x-standing.x)<.0001f,"Free look redirected forward travel");
  d.Button(VK_LBUTTON,false);for(int n=0;n<6;++n)d.Step(dt);
  Check(!d.game->WantsMouseLook() && std::abs(d.game->State().Player().x-standing.x)<.0001f,
    "Releasing LMB snapped travel toward the free camera heading");
  d.frame.down['W']=false;d.Button(VK_RBUTTON,true);d.Settle();
  Check(std::abs(motion::AngleDelta(d.game->State().Facing(),d.game->CameraYaw()))<.001f,"RMB did not restore body steering");
 }
}
void ButtonHandoffs(){
 for(int first:{VK_LBUTTON,VK_RBUTTON}){
  Driver d;const int second=first==VK_LBUTTON?VK_RBUTTON:VK_LBUTTON;
  d.Button(first,true);d.Button(second,true);
  Check(d.game->MouseLookButtons()==(MK_LBUTTON|MK_RBUTTON),"Two world buttons must share one capture");
  d.Button(first,false);Check(d.game->MouseLookButtons()==unsigned(second==VK_LBUTTON?MK_LBUTTON:MK_RBUTTON),"First release cancelled the still-held button");
  const float facing=d.game->State().Facing();d.frame.mouseX=80;d.Step();d.Settle();
  if(second==VK_LBUTTON)Check(d.game->State().Facing()==facing,"RMB-to-LMB handoff kept steering the body");
  else Check(d.game->State().Facing()>.4f,"LMB-to-RMB handoff lost steering");
  d.Button(second,false);Check(!d.game->WantsMouseLook(),"Last release kept capture alive");
 }
 // A button held before the fresh gesture cannot silently become its owner.
 for(int blocked:{VK_LBUTTON,VK_RBUTTON}){
  Driver d;d.game->OpenPanel(ui::Panel::Menu);d.Button(blocked,true);
  d.game->OpenPanel(ui::Panel::None);d.Step();const float yaw=d.game->CameraYaw();d.frame.mouseX=200;
  const int fresh=blocked==VK_LBUTTON?VK_RBUTTON:VK_LBUTTON;d.Button(fresh,true);
  Check(d.game->CameraYaw()==yaw,"Fresh world gesture inherited movement from a held UI button");
  d.frame.mouseX=0;d.Button(fresh,false);
  Check(!d.game->WantsMouseLook(),"An old blocked press inherited camera capture");
 }
}
void Cancellations(){
 for(int key:{VK_LBUTTON,VK_RBUTTON})for(int cancel=0;cancel<5;++cancel){
  Driver d;d.Button(key,true);d.frame.mouseX=30;d.Step();d.frame.mouseX=0;
  if(cancel==0)d.frame.focused=false;
  if(cancel==1)d.frame.down[VK_ESCAPE]=true;
  if(cancel==2)d.frame.down[VK_F11]=true;
  if(cancel==3){d.game->CancelUiGesture();d.input.CancelGestures();}
  if(cancel==4)Check(d.game->RestoreSnapshot(d.game->State().Save()),"Camera load fixture");
  d.Step();Check(!d.game->WantsMouseLook(),"Interruption retained camera ownership");
  const float yaw=d.game->CameraYaw();d.frame.focused=true;d.frame.down[VK_ESCAPE]=d.frame.down[VK_F11]=false;
  if(cancel==1)d.game->OpenPanel(ui::Panel::None);
  d.frame.mouseX=200;d.Step();d.Step();
  Check(!d.game->WantsMouseLook() && d.game->CameraYaw()==yaw,"Held input resumed a cancelled camera gesture");
  d.frame.mouseX=0;d.Button(key,false);d.Button(key,true);Check(d.game->WantsMouseLook(),"Fresh gesture failed after cancellation");
 }
 Driver d;d.Button(VK_LBUTTON,true);d.frame.mouseX=std::numeric_limits<float>::quiet_NaN();d.Step();
 Check(std::isfinite(d.game->CameraYaw()),"Invalid mouse motion poisoned the camera");
}
void ObstructedTravel(){
 Driver d;
 const std::string fixture="MEDITERRANEAN 3\n-10 -14 100 0 0 0\n2 0 0 0\n0\n0 0 0 0\n"
  "100 -4 7 80 0 0 0 0 0\n101 4 9 80 0 0 0 0 0\n102 0 12 120 0 0 0 0 0\n";
 Check(d.game->RestoreSnapshot(fixture),"Tree route fixture");
 d.game->SetCameraOrbit(1.5707963f,.1f,6);
 Check(d.game->CameraRange()==6,"Tree occlusion changed explicit camera distance");
 d.frame.down['D']=true;
 for(int n=0;n<35;++n){d.Step();Check(std::abs(d.game->CameraRange()-6)<.001f,"Passing a tree changed camera distance");}
 d.frame.down['D']=false;d.Step(1.f/60,1);d.Settle();
 Check(std::abs(d.game->CameraRange()-5)<.001f,"Manual wheel zoom stopped working beside an obstacle");
}
void PrayerInput(){
 using Failure=rpg::CastFailure;
 for(int route:{1,2,3,4}) {
  Driver d;
  Check(d.game->RestoreSnapshot(prayertest::Start(route)),"Keyboard prayer");
  const auto& s=d.game->State();
  auto& bar=const_cast<ui::Interface&>(d.game->HudInterface());
  bar.AssignHotbar(3,8,s.Class());bar.AssignHotbar(0,0,s.Class());
  const auto a=prayertest::Approach(route);
  rpg::Command select;select.selectActor=a.boar;d.game->ExecuteCommand(select,1.f/120);
  d.Button('9',true);
  for(int n=0;n<65;++n)d.Step();
  Check(s.CastingRecovery() && s.CanFoldPrayer() && !s.PrayerWard(),"Holding a remapped key spent the healing cast");
  d.Button('9',false);
  if(route==1) {
   d.Button('9',true);d.Button('9',false);
   Check(!s.CastingRecovery() && s.PrayerWard()==32 && bar.PrayerSignal().initial==32,"Repeat press did not restore a HUD ward");
   for(int n=0;n<12 && s.PrayerWard()==32;++n)d.Step();
   Check(bar.PrayerSignal().attacker==a.wolf && bar.PrayerSignal().absorbed==16 && s.PrayerWard()==16 &&
     !bar.PrayerSignal().restored && !bar.PrayerSignal().broken,"Wrong first ward contact");
   for(int n=0;n<40 && s.PrayerWard()>0;++n)d.Step();
   Check(bar.PrayerSignal().attacker==a.boar && bar.PrayerSignal().absorbed==32 &&
     bar.PrayerSignal().broken && s.Health()==45,"Boar did not break remaining protection");
  } else {
   for(int n=0;n<20 && !s.CanBufferAttack(0);++n)d.Step();
   d.Button('1',true);d.Button('1',false);
   Check(s.QueuedAttack()==0,"No offensive input during the final syllable");
   if(route!=2) {
    d.Button(route==3?'A':'X',true);
    Check(!s.CastingRecovery() && s.QueuedAttack()<0 && bar.PrayerSignal().interrupted==
      (route==3?Failure::Movement:Failure::Manual),"Interrupted keyboard prayer left an attack or incorrect HUD");
   } else {
    for(int n=0;n<18 && !s.Attacking();++n)d.Step();
    Check(s.PreparingProjectile() && bar.PrayerSignal().restored==43 &&
      bar.ReleaseSignal().target==a.boar,"Queued spell lost the actual healing result");
    select.selectActor=a.wolf;d.game->ExecuteCommand(select,1.f/120);
    for(int n=0;n<30 && !s.ProjectileInFlight();++n)d.Step();
    Check(s.ProjectileInFlight() && s.TargetActor() && s.TargetActor()->id==a.wolf &&
      bar.ReleaseSignal().target==a.boar,"Selection redirected the priest's shot");
    d.Button('X',true);
    Check(s.ProjectileInFlight() && s.AttackTargetId()==a.boar,"X incorrectly recalled a released spell");
   }
  }
  Check(d.game->RestoreSnapshot(prayertest::Start(route)) && !bar.PrayerSignal().Visible() &&
    !bar.ReleaseSignal().Opacity(),"Previous prayer displayed after restore");
 }
}
void ScoutInput(){
 for(int side:{-1,1}) {
  Driver d;
  Check(d.game->RestoreSnapshot(arrowtest::Start(2)),"Keyboard scout");
  const auto& s=d.game->State();
  auto& ui=const_cast<ui::Interface&>(d.game->HudInterface());
  const int slot=side<0?2:3,strafe=side<0?'A':'D';
  ui.AssignHotbar(5,side<0?5:10,s.Class());ui.AssignHotbar(2,slot,s.Class());ui.AssignHotbar(0,0,s.Class());
  rpg::Command c;c.selectActor=434;d.game->ExecuteCommand(c,1.f/120);
  const int pin=side<0?'6':'1';
  d.frame.down[VK_CONTROL]=side>0;d.Button(pin,true);d.Button(pin,false);d.frame.down[VK_CONTROL]=false;
  Check(s.PreparingProjectile() && s.AttackTargetId()==434,"Keyboard pin");
  c.selectActor=433;d.game->ExecuteCommand(c,1.f/120);
  for(int n=0;n<60 && !s.CanBufferAttack(2);++n)d.Step();
  d.frame.down[strafe]=true;d.Button('1'+slot,true);d.Button('1'+slot,false);
  Check(s.QueuedAttack()==2 && s.DodgeSide()==side && !s.Dashing(),"Strafe chord broke stationary shot");
  d.Button(strafe,false);
  for(int n=0;n<50 && !s.CanBufferAttack(0);++n)d.Step();
  Check(s.Dashing() && s.DodgeSide()==side && s.CanBufferAttack(0),"No landing input window");
  d.Button('1',true);d.Button('1',false);
  Check(s.QueuedAttack()==0,"Keyboard landing follow-up lost");
  for(int n=0;n<20 && s.Dashing();++n)d.Step();
  Check(!s.Dashing() && s.AttackAbility()==0 && s.AttackTargetId()==433,"Landing fired at old target");
 }
}
void MageInput(){
 Driver d;
 for(int cancel=0;cancel<2;++cancel){
  Check(d.game->RestoreSnapshot(embertest::Start(1)),"Input mage");
  const auto& s=d.game->State();
  // Isolate the keyboard fixture from saved player bindings. Exercise
  // both the default cell and a remap without saving the test layout.
  auto& bindings=const_cast<ui::Interface&>(d.game->HudInterface());
  bindings.AssignHotbar(1,1,s.Class());
  bindings.AssignHotbar(cancel?2:7,2,s.Class());
  bindings.AssignHotbar(cancel?7:2,3,s.Class());
  const int blink=cancel?'3':'4';
  rpg::Command select;select.selectActor=413;d.game->ExecuteCommand(select,1.f/120);
  d.Button('2',true);d.Button('2',false);
  Check(s.PreparingProjectile() && s.AttackTargetId()==413,"Keyboard flare");
  for(int n=0;n<52 && !s.CanBufferAttack(2);++n)d.Step();
  d.Button(blink,true);d.Button(blink,false);
  Check(s.QueuedAttack()==2 && !s.Dashing(),"Keyboard blink buffer");
  if(!cancel)for(int n=0;n<20 && s.PreparingProjectile();++n)d.Step();
  d.Button('X',true);d.Button('X',false);
  Check(s.QueuedAttack()<0 && (cancel?(!s.Attacking() && !s.Dashing() && !s.Cooldown(2)):
      (s.ProjectileInFlight() && s.Dashing())),"Cancel key did not respect release");
 }
}
void Canopy(Renderer& r,const std::filesystem::path& out){
 using namespace DirectX;
 r.SetCombatLightingEnabled(false);
 // This isolated sightline fixture does not submit a Game frame. Pin the
 // cloud drift instead of inheriting the clock of the last gameplay capture.
 r.SetAtmosphereTime(0);
 const auto draw=[&](const char* name,int mode){
   Check(r.BeginFrame(),"Canopy begin");
   if(mode==3)r.SetCamera({9,2,0},{0,1,0});
   else r.SetCamera({0,2,-9},{0,1,0});
   if(mode==1)r.SetCanopySubjects({0,1,0,1.55f});
   if(mode==2)r.SetCanopySubjects({0,1,-7,1.55f});
   if(mode!=4)r.DrawAuthoredAsset(authored::Asset::Pine,{0,0,-4},{1,1,1},0);
   XMFLOAT2 screen{};
   Check(r.Project({0,1,0},screen) && std::abs(screen.x-.5f)<.001f &&
     std::abs(screen.y-.5f)<.001f,"Tree moved the camera");
   const auto file=out/name;
   std::vector<std::uint8_t> pixels;
   Check(r.CapturePixels(pixels) && (!*name || r.Capture(file.wstring())) && r.EndFrame(false),"Canopy draw");
   Check(pixels.size()==size_t(r.Width())*r.Height()*4,"Incomplete canopy capture");
   return pixels;
 };
 // Render the same view without a tree. Pixels outside the opening can
 // still belong to the tree, so the opening by itself is not a sky mask.
 const auto sky=draw("sky.png",4);
 const auto original=draw("whole.png",0);
 const auto cut=draw("window.png",1);
 const auto isSky=[&](const auto& frame,size_t p) {
   for(int k=0;k<3;++k)if(std::abs(int(frame[p+k])-sky[p+k])>1)return false;
   return true;
 };
 size_t opened=0,remaining=0;
 const size_t pixels=sky.size()/4;
 for(size_t p=0;p<cut.size();p+=4) {
   if(!isSky(cut,p))++remaining;
   else if(!isSky(original,p))++opened;
 }
 Check(opened>pixels/100,"Foreground tree never opened");
 Check(remaining>pixels/100,"Opening erased the entire tree");
 struct Delta {
   size_t silhouette=0,alpha=0,tree=0,sky=0,opening=0;
   int peak=0;
   bool Stable(size_t pixels)const {
     return !alpha && !silhouette && !opening && peak<=1 && tree<=1 && sky<=pixels/10000;
   }
 };
 const auto compare=[&](const auto& current,const auto& expected) {
   // Exact coverage and alpha everywhere. Keep the original one-channel
   // rounding allowance on the unchanged tree. Count sky separately only
   // when both samples match the independently rendered sky.
   Delta delta;
   for(size_t p=0;p<current.size();p+=4) {
     if(current[p+3]!=expected[p+3])++delta.alpha;
     if(current[p]==expected[p] && current[p+1]==expected[p+1] && current[p+2]==expected[p+2])continue;
     const bool background=isSky(expected,p);
     if(background!=isSky(current,p))++delta.silhouette;
     else if(background)++delta.sky;
     else if(isSky(cut,p)!=isSky(original,p))++delta.opening;
     for(int k=0;k<3;++k)if(current[p+k]!=expected[p+k]) {
       if(!background)++delta.tree;
       delta.peak=std::max(delta.peak,std::abs(int(current[p+k])-expected[p+k]));
     }
   }
   return delta;
 };
 // Exercise the rejection paths with the real buffers before testing repeats.
 Check(!compare(original,cut).Stable(pixels),"Missing canopy opening went undetected");
 {
   auto changed=cut;
   size_t p=0;
   while(p<cut.size() && isSky(cut,p))p+=4;
   Check(p<cut.size(),"No branch for canopy control");
   changed[p+3]^=1;
   Check(!compare(changed,cut).Stable(pixels),"Canopy alpha drift went undetected");
   changed[p+3]=cut[p+3];changed[p]^=2;
   Check(!compare(changed,cut).Stable(pixels),"Canopy colour drift went undetected");
   for(int k=0;k<3;++k)changed[p+k]=sky[p+k];
   Check(compare(changed,cut).silhouette==1,"Single missing tree pixel went undetected");
 }
 size_t comparisons=0,rounded=0,tree=0;
 int peak=0;
 const auto stable=[&](const auto& current,const auto& expected) {
   const Delta delta=compare(current,expected);
   ++comparisons;rounded+=delta.sky;tree+=delta.tree;peak=std::max(peak,delta.peak);
   const bool ok=delta.Stable(pixels);
   if(!ok)std::cerr<<"Canopy comparison "<<comparisons<<" silhouette="<<delta.silhouette<<" tree="<<delta.tree
     <<" opening="<<delta.opening<<" alpha="<<delta.alpha<<" background="<<delta.sky<<" peak="<<delta.peak<<"\n";
   return ok;
 };
 Check(stable(draw("repeat.png",1),cut),"Canopy shimmered at rest");
 Check(stable(draw("behind.png",2),original),"Tree behind the player lost coverage");
 Check(stable(draw("reset.png",0),original),"Sightline leaked to the next camera");
 for(int cycle=0;cycle<4;++cycle) {
   Check(stable(draw("",1),cut),"Foreground failed to reopen");
   Check(stable(draw("",1),cut),"Canopy changed during a stationary hold");
   draw("",3); // move off the line of sight, then return without a subject
   Check(stable(draw("",0),original),"Tree did not recover after camera orbit");
 }
 Check(stable(draw("",4),sky),"Fixed sky changed without any tree");
 std::cout<<"Canopy comparisons="<<comparisons<<" opened="<<opened<<" rounded tree channels="<<tree
   <<" background="<<rounded<<" peak="<<peak<<"\n";
 r.SetCombatLightingEnabled(true);
}
void MarketWalk(Renderer& r,const std::filesystem::path& output) {
 Driver d;
 const auto& s=d.game->State();
 const auto shot=[&](const wchar_t* file,bool hud=false){
   Check(r.BeginFrame(),"Market frame");d.game->Render(r,hud);
   Check(r.Capture((output/file).wstring()) && r.EndFrame(false),"Market capture");
 };
 d.game->SetCameraOrbit(0,.42f,15);shot(L"square-gables.png");
 d.game->SetCameraOrbit(3.141593f,.18f,8);shot(L"square-reverse.png");
 d.game->SetCameraOrbit(0,.45f,10);shot(L"square-approach.png",true);
 // Use an accessible point on the road beyond the starting cluster.
 d.Button('M',true);d.Button('M',false);
 const rpg::Vec2 pin{1.85f,-3};
 Check(s.CanStand(pin),"Market waypoint blocked");
 d.Point(LONG(std::round(477.5f+pin.x*480/rpg::WorldMap::atlasDepth)),LONG(std::round(366-pin.z*480/rpg::WorldMap::atlasDepth)));d.Step();
 shot(L"square-survey.png",true);
 d.Button(VK_LBUTTON,true);d.Button(VK_LBUTTON,false);
 const auto& ui=d.game->HudInterface();
 Check(ui.hasWaypoint && std::hypot(ui.waypoint.x-pin.x,ui.waypoint.z-pin.z)<.55f,"Market map click drifted");
 const auto waypoint=ui.waypoint;
 shot(L"square-marked.png",true);
 d.Button('M',true);d.Button('M',false);
 shot(L"square-guide.png",true);
 DirectX::XMFLOAT2 worldPin;
 Check(r.Project({waypoint.x,rpg::WorldMap::Height(waypoint),waypoint.z},worldPin) &&
   worldPin.x>.5f && worldPin.x<1 && worldPin.y>0 && worldPin.y<.5f,"Route marker projection");
 Check(!ui.HasPanels() && ui.hasWaypoint && ui.waypoint.x==waypoint.x && ui.waypoint.z==waypoint.z,
    "Leaving atlas displaced the route");
 d.game->SetCameraOrbit(0,.45f,10);
 d.Button('D',true);
 for(int i=0;i<100 && s.Player().x<2.2f;++i)d.Step();
 d.Button('D',false);d.Settle();
 Check(s.CanTrade(),"Merchant not reachable from the square");
 d.game->SetCameraOrbit(2.8f,.28f,7.5f);shot(L"square-counter.png",true);
 d.Button('E',true);d.Button('E',false);
 Check(ui.IsOpen(ui::Panel::Merchant),"E did not open trade");
 shot(L"square-trade.png",true);
}
void NativePicking(Renderer& renderer,const std::filesystem::path& output){
 Driver d;
 const std::string fixture="MEDITERRANEAN 3\n12 -6 100 0 0 0\n2 0 0 0\n0\n0 0 0 0\n"
  "100 10 -2 80 0 0 0 0 0\n101 18 9 80 0 0 0 0 0\n102 0 12 120 0 0 0 0 0\n";
 Check(d.game->RestoreSnapshot(fixture),"Native target fixture");
 const auto render=[&]{renderer.BeginFrame();d.game->Render(renderer);Check(renderer.EndFrame(false),"Camera input native render");};
 render();
 // Existing dummy, projected through the same native camera used by HUD picking.
 const auto& dummy=d.game->State().Dummies()[0];
 DirectX::XMFLOAT2 point;Check(renderer.Project({dummy.position.x,rpg::WorldMap::Height(dummy.position)+1.1f,dummy.position.z},point),"Dummy projection");
 d.Point(LONG(point.x*1280),LONG(point.y*720));d.Button(VK_LBUTTON,true);
 Check(!d.game->State().TargetActor(),"Target press committed before click/drag disambiguation");
 d.Button(VK_LBUTTON,false);
 Check(d.game->State().TargetActor() && d.game->State().TargetActor()->id==dummy.id,"Stationary world click lost target selection");
 rpg::Command target;target.selectActor=100;d.game->ExecuteCommand(target,.001f);render();
 Check(d.game->State().TargetActor() && d.game->State().TargetActor()->id==100,"Alternate target fixture");
 d.Button(VK_LBUTTON,true);d.frame.mouseX=60;d.Step();d.frame.mouseX=0;d.Button(VK_LBUTTON,false);
 Check(d.game->State().TargetActor() && d.game->State().TargetActor()->id==100,"Orbiting from a body changed the combat target");
 // UI-origin gestures never turn into free look or native cursor capture.
 d.game->OpenPanel(ui::Panel::Inventory);render();d.Point(1030,275);d.Button(VK_LBUTTON,true);
 Check(!d.game->WantsMouseLook(),"Inventory click acquired world capture");
 d.Point(630,300);d.Step();Check(!d.game->WantsMouseLook(),"UI drag became a camera gesture after leaving its panel");
 d.Button(VK_LBUTTON,false);d.game->OpenPanel(ui::Panel::None);render();
 d.Point(630,300);d.Button(VK_LBUTTON,true);d.frame.mouseX=60;d.Step();d.frame.mouseX=0;
 renderer.BeginFrame();d.game->Render(renderer);Check(renderer.Capture((output/"left-orbit.png").wstring()) && renderer.EndFrame(false),"LMB camera capture");
 Check(renderer.ValidateDebugMessages(),"Native camera validation warnings");
}
}
int main(int argc,char** argv){try{
 if(argc==2 && std::string(argv[1])=="--tusk") {
   Win32Window window;Renderer renderer;
   Check(window.Create(GetModuleHandleW(nullptr),1280,720,L"Greyfield",false) &&
         renderer.Initialize(window.GetHandle(),1280,720),"Hunt renderer");
   const auto output=std::filesystem::absolute("camera-controls-review");std::filesystem::create_directories(output);
   {Driver d;HuntInput(d,renderer,output,false);}
   Check(renderer.Resize(960,540),"Hunt compact viewport");
   {Driver d;HuntInput(d,renderer,output,true);}
   Check(renderer.ValidateDebugMessages(),"Hunt graphics validation");
   std::cout<<"PASS: F8 bounty, wolf rescue, block, interrupt, companion, storm hunt, shelter, jump, all marks and return for warrior and mage\n";
   return 0;
 }
 if(argc==2 && (std::string(argv[1])=="--grain" || std::string(argv[1])=="--camp")) {
   const bool camp=std::string(argv[1])=="--camp";
   Win32Window window;Renderer renderer;
   Check(window.Create(GetModuleHandleW(nullptr),1280,720,L"Grain cart",false) &&
         renderer.Initialize(window.GetHandle(),1280,720),"Grain renderer");
   const auto output=std::filesystem::absolute("camera-controls-review");std::filesystem::create_directories(output);
   {Driver d;GrainInput(d,renderer,output,false,camp);}
   Check(renderer.Resize(960,540),"Grain compact viewport");
   {Driver d;GrainInput(d,renderer,output,true,camp);}
   Check(renderer.ValidateDebugMessages(),"Grain graphics validation");
   std::cout<<"PASS: grain delivery, both ovens and return coach\n";
   if(camp)std::cout<<"PASS: baking, camp map, fire lighting and both recovery keys\n";
   return 0;
 }
 if(argc==2 && std::string(argv[1])=="--lanterns") {
   Win32Window window;Renderer renderer;
   Check(window.Create(GetModuleHandleW(nullptr),1280,720,L"Lantern road",false) &&
         renderer.Initialize(window.GetHandle(),1280,720),"Lantern renderer");
   const auto output=std::filesystem::absolute("camera-controls-review");std::filesystem::create_directories(output);
   {Driver d;LanternInput(d,renderer,output,false);}
   Check(renderer.Resize(960,540),"Lantern compact viewport");
   {Driver d;LanternInput(d,renderer,output,true);}
   Check(renderer.ValidateDebugMessages(),"Lantern graphics validation");
   std::cout<<"PASS: lantern escort, aid, post deflection and campaign reload\n";return 0;
 }
 if(argc==2 && std::string(argv[1])=="--storm") {
   Win32Window window;Renderer renderer;
   Check(window.Create(GetModuleHandleW(nullptr),1280,720,L"Storm bell",false) &&
         renderer.Initialize(window.GetHandle(),1280,720),"Storm renderer");
   const auto output=std::filesystem::absolute("camera-controls-review");std::filesystem::create_directories(output);
   {Driver d;StormInput(d,renderer,output,false);}
   Check(renderer.Resize(960,540),"Storm compact viewport");
   {Driver d;StormInput(d,renderer,output,false,true);}
   Check(renderer.ValidateDebugMessages(),"Storm rendering warnings");return 0;
 }
 if(argc==2 && std::string(argv[1])=="--cadence") {
   Win32Window window;Renderer renderer;
   Check(window.Create(GetModuleHandleW(nullptr),1280,720,L"Cadence review",false) &&
         renderer.Initialize(window.GetHandle(),1280,720),"Cadence renderer");
   const auto output=std::filesystem::absolute("camera-controls-review");std::filesystem::create_directories(output);
   CadenceInput(renderer,output);
   Check(renderer.Resize(960,540),"Small cadence viewport");
   CadenceInput(renderer,output,true);
   CrossfireCast(renderer,output);return 0;
 }
 if(argc==2 && std::string(argv[1])=="--bell-review") {
   Win32Window window;Renderer renderer;
   Check(window.Create(GetModuleHandleW(nullptr),1280,720,L"Trial review",false) &&
         renderer.Initialize(window.GetHandle(),1280,720),"Trial renderer");
   const auto output=std::filesystem::absolute("camera-controls-review");std::filesystem::create_directories(output);
   BellInput(renderer,output);std::cout<<"PASS: interactive trial practice and result isolation\n";return 0;
 }
 if(argc==2 && std::string(argv[1])=="--canopy-series") {
   Win32Window window;Renderer renderer;
   Check(window.Create(GetModuleHandleW(nullptr),1280,720,L"Canopy review",false) &&
     renderer.Initialize(window.GetHandle(),1280,720),"Native canopy startup");
   const auto output=std::filesystem::absolute("canopy-review");std::filesystem::create_directories(output);
   for(int n=0;n<5;++n)Canopy(renderer,output);
   return 0;
 }
 if(argc==2 && std::string(argv[1])=="--mirestead-session"){ProvinceSession(true);return 0;}
 if(argc==2 && std::string(argv[1])=="--province-session"){ProvinceSession();return 0;}
 if(argc==2 && std::string(argv[1])=="--province-walk"){ProvinceWalk();return 0;}
 MageInput();ScoutInput();PrayerInput();FreeLook();ButtonHandoffs();Cancellations();ObstructedTravel();
 const auto output=std::filesystem::absolute(argc>1?argv[1]:"camera-controls-review");std::filesystem::create_directories(output);
 Win32Window window;Renderer renderer;
 Check(window.Create(GetModuleHandleW(nullptr),1280,720,L"Camera controls review",false) && renderer.Initialize(window.GetHandle(),1280,720),"Native camera test startup");
 MarketWalk(renderer,output);BellInput(renderer,output);LedgerInput(renderer,output);BookInput(renderer,output);NorthInput(renderer,output);ReefInput(renderer,output);WatchInput(renderer);GateInput(renderer);DressingInput(renderer);Canopy(renderer,output);NativePicking(renderer,output);
 std::cout<<"PASS: fixed prop distance, free look, independent movement, button handoffs, cancellation and UI/target ownership\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
