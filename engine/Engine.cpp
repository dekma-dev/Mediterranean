#include "platform/LocalizedText.h"
#include "engine/Engine.h"
#include "platform/FrameWait.h"
#include "engine/BenchmarkStats.h"
#include "engine/ThreadCosts.h"

#include <Windows.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <psapi.h>
#include <vector>
#include <sstream>
#include <utility>

#include "engine/Renderer.h"
#include "engine/Audio.h"
#include "game/Game.h"
#include "game/MapArtwork.h"
#include "game/CharacterView.h"
#include "platform/Win32Window.h"
#include "platform/MessagePump.h"

namespace {
struct Reading {long long ticks=-1,faults=-1,bytes=-1;};
Reading ReadCosts(){
  Reading value;
  FILETIME start{},end{},kernel{},user{};
  if(GetThreadTimes(GetCurrentThread(),&start,&end,&kernel,&user)) {
    const auto ticks=[](FILETIME t){return (static_cast<long long>(t.dwHighDateTime)<<32)+t.dwLowDateTime;};
    value.ticks=ticks(kernel)+ticks(user);
  }
  PROCESS_MEMORY_COUNTERS memory{};
  if(GetProcessMemoryInfo(GetCurrentProcess(),&memory,sizeof(memory)))value.faults=memory.PageFaultCount;
  IO_COUNTERS io{};
  if(GetProcessIoCounters(GetCurrentProcess(),&io))value.bytes=static_cast<long long>(io.ReadTransferCount);
  return value;
}
template<class Costs>
void RecordCosts(Costs& cost,const Reading& before,const Reading& after){
  if(before.ticks>=0 && after.ticks>=before.ticks)cost.threadMs=double(after.ticks-before.ticks)*.0001;
  if(before.faults>=0 && after.faults>=before.faults)cost.faults=after.faults-before.faults;
  if(before.bytes>=0 && after.bytes>=before.bytes)cost.readBytes=after.bytes-before.bytes;
}
}

Engine::Engine() = default;

Engine::~Engine() = default;

bool Engine::PumpLoadingMessages() {
  const auto result=platform::PumpMessages();
  if(result.quit || !IsWindow(window_->GetHandle())) {
    loadingCancelled_=true;running_=false;exitCode_=result.quit?result.exitCode:0;return false;
  }
  return true;
}

void Engine::DrawChronicles(){
  // Exercise the actual terrain, skin and shadow pipelines while the roster
  // is being read. The opaque loading art is last in the same back buffer.
  // The normal scenery/projection keys decide if this depth map can be used
  // for the selected save. Never advance the game to warm a different view.
  game_->Render(*renderer_,false);
  ui::RenderLoading(*renderer_,ui::LoadingStage::Chronicles);
}

bool Engine::Initialize(HINSTANCE instance, int width, int height, bool visible, bool fullscreen,const std::string& snapshot,
                        const std::filesystem::path& roster,bool driverDefault) {
  // Profile mode can be enabled after Initialize. Keep only startup
  // boundaries here, with no writes or per-frame sampling during play.
  startup_={};
  auto previous=std::chrono::steady_clock::now();
  auto reading=ReadCosts();
  const auto mark=[&](unsigned slot,const char* phase){
    const auto now=std::chrono::steady_clock::now();
    const auto current=ReadCosts();
    auto& row=startup_.at(slot);row.name=phase;
    row.elapsed=std::chrono::duration<double,std::milli>(now-previous).count();
    RecordCosts(row,reading,current);
    reading=current;previous=now;
  };
  driverDefault_=driverDefault;
  window_ = std::make_unique<Win32Window>();
  if (!window_->Create(instance, width, height, localization::Wide(L"Mediterranean").c_str(), visible,fullscreen)) {
    error_ = L"Could not create the application window.";
    return false;
  }

  mark(0,"Window");
  renderer_ = std::make_unique<Renderer>();
  if(visible) window_->SetLoading(true);
  RECT client{}; GetClientRect(window_->GetHandle(),&client);
  width=client.right; height=client.bottom;
  const std::function<bool()> loadingPump=visible?std::function<bool()>([this]{return PumpLoadingMessages();}):std::function<bool()>{};
  if (!renderer_->Initialize(window_->GetHandle(), width, height,nullptr,loadingPump,driverDefault_)) {
    error_ = renderer_->Error();
    return false;
  }

  mark(1,"Graphics device, geometry and textures");
  window_->SetLoading(false);
  const auto loading=[&](ui::LoadingStage stage) {
    if(!visible) return true;
    if(!renderer_->BeginFrame()) {error_=renderer_->Error();return false;}
    if(stage==ui::LoadingStage::Chronicles)DrawChronicles();
    else ui::RenderLoading(*renderer_,stage);
    if(!renderer_->EndFrame(false)) {error_=renderer_->Error();return false;}
    return true;
  };
  if(!loading(ui::LoadingStage::World)) return false;
  game_ = std::make_unique<Game>();
  game_->Initialize();
  mark(2,"World loading image and simulation");
  // Surveying the province samples every terrain texel. Finish it while the
  // world loading screen is visible, before the first interactive frame.
  if(!PrepareWorldArtwork(*renderer_,game_->State().Map(),loadingPump)) {
    if(!loadingCancelled_)error_=renderer_->Error();
    return false;
  }
  mark(3,"Terrain and map artwork");
  if(!snapshot.empty() && !game_->RestoreSnapshot(snapshot)) {
    error_=L"Saved progress could not be loaded. The save has been kept. Restore a valid save and try again.";
    return false;
  }
  game_->PreloadWorld(*renderer_);
  mark(4,"Restore and scenery");
  if(visible) {
    if(!loading(ui::LoadingStage::Chronicles)) return false;
    mark(5,"Chronicles and shadow preparation");
    game_->ChooseCharacter(roster.empty()?std::filesystem::path(RPG_SAVE_DIRECTORY)/"patrol.save":roster);
    mark(6,"Roster");
    if(!loading(ui::LoadingStage::Sound)) return false;
    audio_=std::make_unique<Audio>();
    if(!audio_->Initialize()) audio_.reset();
    mark(7,"Sound loading image and audio");
  }
  game_->SetAudioAvailable(bool(audio_));
  game_->SetFullscreenState(window_->Fullscreen());
  SetWindowTextW(window_->GetHandle(), localization::Wide(game_->WindowTitle()).c_str());

  mark(8,"Ready");
  running_ = true;
  return true;
}

bool Engine::StartupTest(bool fullscreen,int width,int height,const std::string& snapshot,const std::wstring& capturePath) {
  RECT client{};GetClientRect(window_->GetHandle(),&client);
  MONITORINFO monitor{sizeof(monitor)};
  if(!GetMonitorInfoW(MonitorFromWindow(window_->GetHandle(),MONITOR_DEFAULTTONEAREST),&monitor)) return false;
  if(fullscreen) {
    width=monitor.rcMonitor.right-monitor.rcMonitor.left;height=monitor.rcMonitor.bottom-monitor.rcMonitor.top;
  } else {
    RECT outer{};GetWindowRect(window_->GetHandle(),&outer);
    const bool clamped=client.right!=width || client.bottom!=height;
    const bool fillsWidth=std::abs((outer.right-outer.left)-(monitor.rcWork.right-monitor.rcWork.left))<=2;
    const bool fillsHeight=std::abs((outer.bottom-outer.top)-(monitor.rcWork.bottom-monitor.rcWork.top))<=2;
    if(client.right>width || client.bottom>height || client.right<=0 || client.bottom<=0 ||
      std::abs(double(client.right)/client.bottom-double(width)/height)>.003 ||
      outer.left<monitor.rcWork.left || outer.top<monitor.rcWork.top || outer.right>monitor.rcWork.right || outer.bottom>monitor.rcWork.bottom ||
      (clamped && !fillsWidth && !fillsHeight)) {error_=L"Windowed startup did not preserve requested size/aspect or fit the desktop.";return false;}
    width=client.right;height=client.bottom;
  }
  rpg::Simulation expected;
  if(!snapshot.empty() && !expected.Load(snapshot)) return false;
  if(IsWindowVisible(window_->GetHandle()) || window_->Fullscreen()!=fullscreen || client.right!=width || client.bottom!=height ||
    renderer_->Width()!=width || renderer_->Height()!=height) {
    error_=L"Startup window mismatch: client "+std::to_wstring(client.right)+L"x"+std::to_wstring(client.bottom)+L", expected "+std::to_wstring(width)+L"x"+std::to_wstring(height);
    return false;
  }
  if(game_->State().Save()!=expected.Save()) {error_=L"Startup saved state mismatch.";return false;}
  if(!renderer_->BeginFrame()) {error_=renderer_->Error();return false;}game_->Render(*renderer_);
  return renderer_->Capture(capturePath) && renderer_->EndFrame(false) && renderer_->ValidateDebugMessages();
}

bool Engine::SmokeTest(const std::wstring& capturePath,const std::string& snapshot) {
  RECT before{},full{},restored{}; GetClientRect(window_->GetHandle(),&before);
  MONITORINFO monitor{sizeof(MONITORINFO)};
  if (!GetMonitorInfo(MonitorFromWindow(window_->GetHandle(),MONITOR_DEFAULTTONEAREST),&monitor) || !window_->SetFullscreen(true)) {
    error_=L"Hidden fullscreen transition failed."; return false;
  }
  GetClientRect(window_->GetHandle(),&full);
  if (full.right!=monitor.rcMonitor.right-monitor.rcMonitor.left || full.bottom!=monitor.rcMonitor.bottom-monitor.rcMonitor.top ||
    IsWindowVisible(window_->GetHandle()) || !window_->SetFullscreen(false)) {
    error_=L"Fullscreen size, visibility or restoration failed."; return false;
  }
  GetClientRect(window_->GetHandle(),&restored);
  if (restored.right!=before.right || restored.bottom!=before.bottom || IsWindowVisible(window_->GetHandle())) {
    error_=L"Windowed client size was not preserved."; return false;
  }
  if (!snapshot.empty() && !game_->RestoreSnapshot(snapshot)) {
    error_=L"Smoke-test snapshot failed save validation."; return false;
  }
  // Exercise real device/shader creation, resized targets, rendering and GPU readback.
  // This does not synthesize input or claim to replace interactive playtesting.
  for (const auto dimensions : {std::pair<int,int>{960,600},{1600,900},{1280,720}}) {
    if (!renderer_->Resize(dimensions.first,dimensions.second)) { error_=renderer_->Error(); return false; }
    game_->Update(1.0/60.0,input_,0);
    (void)game_->TakeAudioFrame(1.f/60); // Same one-shot drain as Tick, without a device.
    if(!renderer_->BeginFrame()) {error_=renderer_->Error();return false;} game_->Render(*renderer_);
    const auto base=std::filesystem::path(capturePath);
    const auto output=dimensions.first==1280?base:base.parent_path() /
      (base.stem().wstring()+L"-"+std::to_wstring(dimensions.first)+L"x"+std::to_wstring(dimensions.second)+base.extension().wstring());
    if (!renderer_->Capture(output.wstring())) { error_=renderer_->Error(); return false; }
    if (!renderer_->EndFrame()) { error_=renderer_->Error(); return false; }
  }
  // Inspect silhouette, back faces, roofs and tree crowns from two additional
  // real orbit-camera views. These renders deliberately omit the HUD.
  for (int view=0;view<2;++view) {
    game_->SetCameraOrbit(view==0?2.6f:3.14159265f,view==0?.85f:.2f,view==0?18.f:4.f);
    if(!renderer_->BeginFrame()) {error_=renderer_->Error();return false;} game_->Render(*renderer_,false);
    const auto base=std::filesystem::path(capturePath);
    const auto output=base.parent_path()/(base.stem().wstring()+(view==0?L"-overview":L"-character")+base.extension().wstring());
    if (!renderer_->Capture(output.wstring()) || !renderer_->EndFrame()) { error_=renderer_->Error(); return false; }
  }
  game_->SetCameraOrbit(0,.45f,10);
  for (const auto dimensions : {std::pair<int,int>{960,600},{1600,900},{1280,720}}) {
    if (!renderer_->Resize(dimensions.first,dimensions.second)) { error_=renderer_->Error(); return false; }
    const std::pair<ui::Panel,const wchar_t*> panels[]={
      {ui::Panel::Menu,L"menu"},{ui::Panel::Inventory,L"inventory"},{ui::Panel::Character,L"equipment"},
      {ui::Panel::Map,L"atlas"},{ui::Panel::Journal,L"journal"},{ui::Panel::Build,L"champion-build"},{ui::Panel::Character,L"equipment-bag"}};
    for (const auto& panel : panels) {
      game_->OpenPanel(panel.first);
      if (std::wstring(panel.second)==L"equipment-bag") game_->ShowPanel(ui::Panel::Inventory);
      if(!renderer_->BeginFrame()) {error_=renderer_->Error();return false;} game_->Render(*renderer_);
      const auto base=std::filesystem::path(capturePath);
      const auto suffix=dimensions.first==1280?L"":L"-"+std::to_wstring(dimensions.first)+L"x"+std::to_wstring(dimensions.second);
      const auto output=base.parent_path()/(base.stem().wstring()+L"-"+panel.second+suffix+base.extension().wstring());
      if (!renderer_->Capture(output.wstring()) || !renderer_->EndFrame()) { error_=renderer_->Error(); return false; }
    }
  }
  game_->OpenPanel(ui::Panel::None);
  if (game_->State().HasWardArmor()) {
    const auto original=game_->State().Save();
    const auto capture=[&](const wchar_t* suffix,bool showInterface=true) {
      const auto base=std::filesystem::path(capturePath);
      const auto path=base.parent_path()/(base.stem().wstring()+suffix+base.extension().wstring());
      if(!renderer_->BeginFrame()) {error_=renderer_->Error();return false;} game_->Render(*renderer_,showInterface);
      return renderer_->Capture(path.wstring()) && renderer_->EndFrame();
    };
    rpg::Command friendly; friendly.selectActor=303; game_->ExecuteCommand(friendly);
    if (!capture(L"-friendly-target")) { error_=renderer_->Error(); return false; }
    if (!game_->RestoreSnapshot(original)) return false;
    for (int i=0;i<rpg::Inventory::gearCount;++i) {
      rpg::Command c; c.inventory={rpg::InventoryAction::Unequip,i,-1,game_->State().Items().Worn(rpg::GearSlot(i))}; game_->ExecuteCommand(c);
    }
    game_->OpenPanel(ui::Panel::Character); game_->ShowPanel(ui::Panel::Inventory);
    if (!capture(L"-base-outfit")) { error_=renderer_->Error(); return false; }
    if (!game_->RestoreSnapshot(original)) return false;
    rpg::Command c; c.inventory={rpg::InventoryAction::Equip,game_->State().Items().Find(rpg::Item::Tunic),int(rpg::GearSlot::Chest),rpg::Item::Tunic}; game_->ExecuteCommand(c);
    game_->OpenPanel(ui::Panel::Character); game_->ShowPanel(ui::Panel::Inventory);
    if (!capture(L"-travel-outfit")) { error_=renderer_->Error(); return false; }
    if (!game_->RestoreSnapshot(original)) return false;
    const rpg::Vec2 destination{12,-3.8f};
    const auto path=game_->State().Map().FindPath(game_->State().Player(),destination);
    for (auto waypoint : path) for (int step=0;step<500;++step) {
      const auto p=game_->State().Player(); if (std::hypot(p.x-waypoint.x,p.z-waypoint.z)<.15f) break;
      c={}; c.sprint=true; c.movement={waypoint.x-p.x,waypoint.z-p.z}; game_->ExecuteCommand(c,.05f);
    }
    c={}; c.interact=true; game_->ExecuteCommand(c);
    if (!game_->State().Sparring()) { error_=L"Sparring render scenario could not start."; return false; }
    for (int step=0;step<8;++step) game_->ExecuteCommand({},.05f);
    game_->SetCameraOrbit(0,.45f,7);
    if (!capture(L"-sparring")) { error_=renderer_->Error(); return false; }
    game_->OpenPanel(ui::Panel::Character); game_->ShowPanel(ui::Panel::Inventory);
    if (!capture(L"-sparring-interface")) { error_=renderer_->Error(); return false; }
    if (!game_->RestoreSnapshot(original)) return false;
    const auto walkTo=[&](rpg::Vec2 destination) {
      for (auto waypoint : game_->State().Map().FindPath(game_->State().Player(),destination)) {
        for (int step=0;step<500;++step) {
          const auto p=game_->State().Player(); if (std::hypot(p.x-waypoint.x,p.z-waypoint.z)<.15f) break;
          rpg::Command move; move.sprint=true; move.movement={waypoint.x-p.x,waypoint.z-p.z}; game_->ExecuteCommand(move,.05f);
        }
      }
      const auto p=game_->State().Player(); return std::hypot(p.x-destination.x,p.z-destination.z)<.2f;
    };
    if (!walkTo({3,-10}) || !game_->State().CanTrade()) { error_=L"Quartermaster render scenario could not reach the shop."; return false; }
    game_->SetCameraOrbit(0,.45f,10);
    std::string equippedSnapshot;
    for (int stage=0;stage<3;++stage) {
      if (stage==0) { game_->OpenPanel(ui::Panel::Merchant); game_->ShowPanel(ui::Panel::Character); }
      else if (stage==1) {
        c={}; c.purchase=1; game_->ExecuteCommand(c); c.purchase=2; game_->ExecuteCommand(c);
        for (const auto item : {rpg::Item::Helm,rpg::Item::Shield}) {
          c={}; c.inventory={rpg::InventoryAction::Equip,game_->State().Items().Find(item),int(rpg::DescribeItem(item).slot),item}; game_->ExecuteCommand(c);
        }
        if (game_->State().DamageReduction()!=5) { error_=L"Purchased equipment render scenario failed."; return false; }
        game_->OpenPanel(ui::Panel::Character); game_->ShowPanel(ui::Panel::Inventory);
        equippedSnapshot=game_->State().Save();
      } else {
        c={}; c.inventory={rpg::InventoryAction::Unequip,int(rpg::GearSlot::Offhand),-1,rpg::Item::Shield}; game_->ExecuteCommand(c);
        for (auto item : {rpg::Item::Starter,rpg::Item::Tunic,rpg::Item::Shield,rpg::Item::Potion}) {
          c={}; c.trade={rpg::TradeAction::Sell,item,game_->State().Items().Find(item)}; game_->ExecuteCommand(c);
        }
        c={}; c.inventory={rpg::InventoryAction::Split,game_->State().Items().Find(rpg::Item::Potion),-1,rpg::Item::Potion,2}; game_->ExecuteCommand(c);
        if (game_->State().BuybackCount(rpg::Item::Shield)!=1 || game_->State().Potions()!=4) { error_=L"Buyback render scenario failed."; return false; }
        game_->OpenPanel(ui::Panel::Merchant); game_->ShowPanel(ui::Panel::Character);
        if(!renderer_->BeginFrame()) {error_=renderer_->Error();return false;} game_->Render(*renderer_); if (!renderer_->EndFrame(false)) return false;
        const int cell=game_->State().Items().Find(rpg::Item::Potion);
        Input sample; Input::Frame frame; frame.focused=true; frame.client={1028+(cell%6)*40,274+(cell/6)*42};
        frame.screen=frame.client; sample.Update(frame);
        frame.down[VK_LBUTTON]=true; sample.Update(frame); game_->Update(.01,sample,0);
        frame.down[VK_LBUTTON]=false; frame.client={720,585}; frame.screen=frame.client; sample.Update(frame); game_->Update(.01,sample,0);
      }
      for (const auto dimensions : {std::pair<int,int>{960,600},{1600,900},{1280,720}}) {
        if (!renderer_->Resize(dimensions.first,dimensions.second)) { error_=renderer_->Error(); return false; }
        std::wstring suffix=stage==0?L"-quartermaster":stage==1?L"-purchased-equipment":L"-buyback";
        if (dimensions.first!=1280) suffix+=L"-"+std::to_wstring(dimensions.first)+L"x"+std::to_wstring(dimensions.second);
        if (!capture(suffix.c_str())) { error_=renderer_->Error(); return false; }
      }
    }
    if (!game_->RestoreSnapshot(equippedSnapshot)) return false;
    game_->OpenPanel(ui::Panel::Character); game_->ShowPanel(ui::Panel::Inventory);
    if (!walkTo({0,-8})) { error_=L"Equipped character inspection could not reach clear ground."; return false; }
    game_->SetCameraOrbit(game_->State().Facing()+3.14159265f,.2f,4);
    if (!capture(L"-watchman-character",false)) { error_=renderer_->Error(); return false; }
    if (!walkTo({12,-3.8f})) { error_=L"Equipped sparring scenario could not reach the guard."; return false; }
    c={}; c.selectActor=210; game_->ExecuteCommand(c);
    game_->SetCameraOrbit(0,.45f,7);
    if (!capture(L"-dummy-target")) { error_=renderer_->Error(); return false; }
    c={}; c.interact=true; game_->ExecuteCommand(c);
    if (!game_->State().Sparring()) { error_=L"Equipped sparring render scenario could not start."; return false; }
    game_->SetCameraOrbit(0,.45f,7);
    if (!capture(L"-equipped-sparring")) { error_=renderer_->Error(); return false; }
    if (!game_->RestoreSnapshot(original)) return false;
  }
  if (game_->State().HasWardArmor()) {
    struct EnvironmentView { const wchar_t* name; DirectX::XMFLOAT3 eye,target; };
    const EnvironmentView views[]={
      {L"overview",{28,42,-36},{0,0,0}}, {L"canopy",{18,4,-7},{14,2.2f,-2}},
      {L"training",{16,8,-7},{12,0,-2}}, {L"dock",{-17,5,-7},{-12,0,0}},
      {L"village",{0,8,-25},{0,2.7f,-8}}, {L"stall",{-.6f,3.3f,-17},{3,1.4f,-12.8f}},
      {L"ruin",{5,4,8},{0,1.6f,15}}};
    for (const auto& view : views) {
      if(!renderer_->BeginFrame()) {error_=renderer_->Error();return false;} game_->Render(*renderer_,false);
      renderer_->SetCamera(view.eye,view.target);
      const auto base=std::filesystem::path(capturePath);
      const auto path=base.parent_path()/(base.stem().wstring()+L"-environment-"+view.name+base.extension().wstring());
      if (!renderer_->Capture(path.wstring()) || !renderer_->EndFrame()) { error_=renderer_->Error(); return false; }
    }
    const wchar_t* poses[]={L"front",L"profile",L"back",L"walk-left",L"walk-right",L"strike-start",L"strike-mid",L"strike-end"};
    for (int pose=0;pose<8;++pose) {
      if(!renderer_->BeginFrame()) {error_=renderer_->Error();return false;}
      if (!renderer_->BeginPortrait(0,0,1,1)) { error_=renderer_->Error(); return false; }
      renderer_->SetCamera({0,1.3f,3.8f},{0,1.3f,0});
      CharacterOutfit outfit; outfit.armor=pose>=2; outfit.helm=pose>=2; outfit.shield=pose>=2; outfit.rewardWeapon=pose>=2;
      const float yaw=pose==1?1.5707963f:pose==2?3.14159265f:pose>=3?.4f:0;
      DrawCharacter(*renderer_,{0,0},0,yaw,{.22f,.37f,.54f,1},pose>=5?float(7-pose)*.5f:0,pose==3?-1.f:pose==4?1.f:0,outfit);
      if (!renderer_->EndPortrait()) { error_=renderer_->Error(); return false; }
      renderer_->DrawText(.03f,.04f,"Procedural outfit / pose inspection",{.94f,.89f,.69f,1},2);
      const auto base=std::filesystem::path(capturePath);
      const auto path=base.parent_path()/(base.stem().wstring()+L"-pose-"+poses[pose]+base.extension().wstring());
      if (!renderer_->Capture(path.wstring()) || !renderer_->EndFrame()) { error_=renderer_->Error(); return false; }
    }
  }
  if (game_->State().HasWardArmor()) {
    struct AnimationView { const wchar_t* name; const char* label; animation::Sample sample; };
    const AnimationView views[]={
      {L"idle-inhale","Idle / inhale",{1,.7f}}, {L"idle-exhale","Idle / exhale",{-1,-.7f}},
      {L"jump-rise","Jump / rising",{0,0,1,1}}, {L"jump-fall","Jump / falling",{0,0,1,-1}},
      {L"landing","Landing / knee compression",{0,0,0,0,1}}, {L"recoil","Hit / upper-body recoil",{0,0,0,0,0,1}}};
    const auto base=std::filesystem::path(capturePath);
    for (const auto& view : views) {
      if(!renderer_->BeginFrame()) {error_=renderer_->Error();return false;}
      if (!renderer_->BeginPortrait(0,0,1,1)) { error_=renderer_->Error(); return false; }
      renderer_->SetCamera({0,1.2f,4},{0,1.2f,0});
      CharacterOutfit outfit; outfit.armor=outfit.helm=outfit.shield=outfit.rewardWeapon=true;
      DrawCharacter(*renderer_,{0,0},0,.55f,{.22f,.37f,.54f,1},0,0,outfit,view.sample);
      if (!renderer_->EndPortrait()) { error_=renderer_->Error(); return false; }
      renderer_->DrawText(.03f,.04f,view.label,{.94f,.89f,.69f,1},2);
      const auto path=base.parent_path()/(base.stem().wstring()+L"-animation-"+view.name+base.extension().wstring());
      if (!renderer_->Capture(path.wstring()) || !renderer_->EndFrame()) { error_=renderer_->Error(); return false; }
    }
    // Exercise the actual simulation-to-animation path, not just authored poses.
    const auto beforeJump=game_->State().Save();
    if (!game_->RestoreSnapshot(beforeJump)) return false;
    game_->SetCameraOrbit(3.14159265f,.2f,5);
    const wchar_t* stages[]={L"rise",L"apex",L"fall",L"landing"};
    const int captureSteps[]={3,6,10,14}; // .15/.30/.50/.70 seconds, matching the current ballistic arc.
    int stage=0;
    for (int step=1;step<=14;++step) {
      rpg::Command command; command.jump=step==1; game_->ExecuteCommand(command,.05f);
      if (step!=captureSteps[stage]) continue;
      if(!renderer_->BeginFrame()) {error_=renderer_->Error();return false;} game_->Render(*renderer_,false);
      const auto path=base.parent_path()/(base.stem().wstring()+L"-jump-"+stages[stage++]+base.extension().wstring());
      if (!renderer_->Capture(path.wstring()) || !renderer_->EndFrame()) { error_=renderer_->Error(); return false; }
    }
    if (!game_->RestoreSnapshot(beforeJump)) return false;
  }
  if (!renderer_->ValidateDebugMessages()) { error_=renderer_->Error(); return false; }
  return true;
}

bool Engine::Benchmark(const std::wstring& reportPath,bool verifyCommands) {
  if(verifyCommands)game_->BeginCommandTrace(90);
  LARGE_INTEGER frequency{},start{},finish{}; QueryPerformanceFrequency(&frequency);
  std::vector<double> cpu,gpu;
  std::uint64_t firstMeasuredGpuFrame=0;
  // Same stationary spawn camera, 90 warmup + 240 measured frames, no captures.
  for (int frame=0;frame<330;++frame) {
    QueryPerformanceCounter(&start);
    if(frame==90) firstMeasuredGpuFrame=renderer_->GpuFrame()+1;
    game_->Update(1.0/60.0,input_,0);
    (void)game_->TakeAudioFrame(1.f/60);
    if(!renderer_->BeginFrame()) {error_=renderer_->Error();return false;} game_->Render(*renderer_);
    if (!renderer_->EndFrame(false)) { error_=renderer_->Error(); return false; }
    QueryPerformanceCounter(&finish);
    if (frame>=90) {
      cpu.push_back(1000.0*double(finish.QuadPart-start.QuadPart)/double(frequency.QuadPart));
      AppendGpuObservations(gpu,renderer_->GpuReady(),renderer_->GpuReadyCount(),firstMeasuredGpuFrame);
    }
  }
  PROCESS_MEMORY_COUNTERS_EX memory{}; memory.cb=sizeof(memory);
  const auto replay=verifyCommands?game_->VerifyCommandTrace():rpg::ReplayResult{};
  const bool memoryAvailable=GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory),sizeof(memory))!=FALSE;
  std::ofstream report{std::filesystem::path(reportPath)};
  report << std::fixed << std::setprecision(3)
    <<renderer_->AdapterDiagnostics()
    <<game_->StepDiagnostics()
    << "Scene: stationary spawn, "<<renderer_->Width()<<'x'<<renderer_->Height()<<", hidden window, present interval 0\n"
    << "Warmup frames: 90; CPU includes submission/present. GPU observations are asynchronous.\n";
  if(verifyCommands)report<<"Warmup command replay: "<<(replay.available && replay.valid && replay.matched?"PASS":"FAIL")
    <<"; steps "<<replay.steps<<"; sealed "<<replay.sealed<<"; first mismatch "<<replay.mismatch
    <<"\nReplay verification enabled; process memory includes its diagnostic allocations.\n";
  diagnostics::WriteDistribution(report,"CPU frame",cpu);
  diagnostics::WriteDistribution(report,"GPU observation",gpu);
  report << "\nDraw submissions including HUD: " << renderer_->DrawCalls()
    << "\nSubmitted triangles including HUD: " << renderer_->Triangles()
    << "\nImmutable mesh bytes: " << renderer_->MeshBytes()
    << "\nMaterial and shadow texture bytes: " << renderer_->MaterialBytes();
  report << "\nInterface font, map and artwork texture bytes: " << renderer_->InterfaceBytes();
  const auto& bindings=renderer_->BindingStats();
  report<<"\nLast-frame resource binding requests / driver calls / skipped / alias unbinds: "
    <<bindings.requests<<" / "<<bindings.calls<<" / "<<bindings.skipped<<" / "<<bindings.hazardUnbinds;
  if (memoryAvailable) report << "\nProcess working set MiB: " << memory.WorkingSetSize/1048576.0
    << "\nProcess private bytes MiB: " << memory.PrivateUsage/1048576.0;
  report << "\nNot an interactive FPS guarantee. Driver, visibility and workload affect results.\n";
  if (!report) { error_=L"Could not write benchmark report."; return false; }
  if(verifyCommands && (!replay.available || !replay.valid || !replay.matched || !replay.sealed)) {error_=L"Command replay verification failed; inspect the diagnostic report.";return false;}
  return true;
}

bool Engine::BenchmarkSuite(const std::wstring& reportPath,bool fullHd,bool shadowCache,bool optimizedScenery) {
  renderer_->SetStaticShadowCacheEnabled(shadowCache);
  renderer_->SetSceneryFilteringEnabled(optimizedScenery);
  renderer_->SetRigidShadersEnabled(optimizedScenery);
  renderer_->MeasureWorldPreparation(true);
  // Explicit render-buffer size: a hidden window may be fitted to a smaller
  // desktop work area. Diagnostic resolution must not depend on that fitting.
  if(fullHd && !renderer_->Resize(1920,1080)) { error_=renderer_->Error(); return false; }
  // Authored in-memory scenarios. No player save or desktop input is touched.
  const std::string combat="MEDITERRANEAN 3\n-4 5.2 100 0 1 0\n2 0 0 0\n0\n0 0 0 0\n"
    "100 -4 7 80 0 0 1 0.5 3.14159\n101 4 9 80 0 0 0 0 0\n102 0 12 120 0 0 0 0 0\n";
  const std::string veteran="MEDITERRANEAN 3\n3 -10 140 0 3 90\n5 1 1 0\n4\n0 0 0 0\n"
    "100 -4 7 0 0 1 3 0 0\n101 4 9 0 0 1 3 0 0\n102 0 12 0 0 1 3 0 0\n";
  const auto original=game_->State().Save();
  const char* names[]={"Stationary spawn HUD","Village walking and orbit","Repeated combat and orbit","Merchant, character and bag"};
  LARGE_INTEGER frequency{},start{},updated{},rendered{},finish{}; QueryPerformanceFrequency(&frequency);
  std::ofstream report{std::filesystem::path(reportPath)};
  report<<std::fixed<<std::setprecision(3)
    <<"Workload report version: 3\nBuild stamp: "<<__DATE__<<' '<<__TIME__
#ifdef NDEBUG
    <<"\nConfiguration: Release-like (NDEBUG)\n"
#else
    <<"\nConfiguration: Debug-like\n"
#endif
    <<renderer_->AdapterDiagnostics()
    <<"Hidden "<<renderer_->Width()<<'x'<<renderer_->Height()<<" workload suite; present interval 0; benchmark frame interval 1/60 s\n"
    <<"Resolution describes render buffers, not desktop/window dimensions.\n"
    <<"Static far shadow cache: "<<(shadowCache?"enabled":"disabled reference")<<'\n'
    <<"Scenery filtering and rigid shaders: "<<(optimizedScenery?"enabled":"disabled reference")<<'\n'
    <<"Frames use bounded simulation steps <= 1/120 s; interactive admission is capped at 50 ms, with no accumulator debt.\n"
    <<"Each workload: 90 warmup + 600 measured frames. Setup/save loads excluded.\n"
    <<"1080p mode captures each final workload frame after measurement; PNG readback/encoding excluded.\n"
    <<"Combat replays a 3-second window; GPU observations retain every ready sample from measured frames.\n"
    <<"GPU warmup samples excluded by origin frame; outstanding queries at workload end are not waited on.\n"
    <<"CPU phases: simulation/camera; scene/HUD preparation (may flush portraits); final submission/present.\n"
    <<"CPU phase distributions are wall time, including waits; process CPU is summed user/kernel time across threads.\n"
    <<"GPU completion queue: "<<(renderer_->GpuQueueAvailable()?"two event-backed in-flight frames":"driver fallback")<<'\n'
    <<"Queue waits are included in frame/prepare wall time, not additive CPU work or presentation latency.\n"
    <<"Not interactive FPS, a long-session test or a GPU trace. No player saves written.\n";
  for (int scene=0;scene<4;++scene) {
    game_->Initialize(); game_->OpenPanel(ui::Panel::None); game_->SetCameraOrbit(0,.45f,10);
    if ((scene==2 && !game_->RestoreSnapshot(combat)) || (scene==3 && !game_->RestoreSnapshot(veteran))) {
      error_=L"Benchmark scenario failed save validation."; return false;
    }
    if (scene==3) {
      for (int offer : {1,2}) {
        rpg::Command c; c.purchase=offer; game_->ExecuteCommand(c);
        const auto item=rpg::shopOffers[offer].item;
        c={}; c.inventory={rpg::InventoryAction::Equip,game_->State().Items().Find(item),int(rpg::DescribeItem(item).slot),item}; game_->ExecuteCommand(c);
      }
      game_->OpenPanel(ui::Panel::Merchant); game_->ShowPanel(ui::Panel::Character);
    }
    std::vector<double> cpu,gpu,updateCpu,renderCpu,submitCpu,worldCpu;
    for (auto* values : {&cpu,&gpu,&updateCpu,&renderCpu,&submitCpu,&worldCpu}) values->reserve(600);
    double distance=0; unsigned drawPeak=0,trianglePeak=0,windups=0,hits=0,effectPeak=0,effectFrames=0;
    std::array<unsigned,visual::bodyLodCount> bodyPeak{};
    std::array<unsigned,2> attachmentPeak{};
    const rpg::Vec2 route[]={{3,-10},{3,-6},{0,-6},{0,-10}}; unsigned waypoint=0;
    std::uint64_t firstMeasuredGpuFrame=0;
    double firstProcessCpu=0,firstMainCpu=0,firstQueueWait=0;
    std::uint64_t replayHits=0,reusedViews=0,filteredRecords=0;
    std::uint64_t bindingRequests=0,bindingCalls=0,bindingSkipped=0,bindingHazards=0;
    std::uint64_t shadowHits=0,shadowRebuilds=0,shadowAvoided=0,submittedTriangles=0;
    std::uint64_t culledColor=0,culledShadow=0,detailOnly=0;
    diagnostics::ThreadCosts workers;
    double firstFrameMs=0,warmupPeakMs=0;
    for (int frame=0;frame<690;++frame) {
      if(frame>=90 && (frame-90)%60==0)workers.Capture(frame-90);
      if (scene==2 && frame%180==0 && !game_->RestoreSnapshot(combat)) return false;
      rpg::Command command;
      const auto before=game_->State().Player(); const float health=game_->State().Health();
      if (scene==1) {
        if (std::hypot(before.x-route[waypoint].x,before.z-route[waypoint].z)<.15f) waypoint=(waypoint+1)%4;
        command.movement={route[waypoint].x-before.x,route[waypoint].z-before.z};
      }
      if (scene==2) { command.nextTarget=frame%180==0; if (frame%180==80) command.ability=0; }
      QueryPerformanceCounter(&start);
      if(frame==90) {
        firstMeasuredGpuFrame=renderer_->GpuFrame()+1;
        firstProcessCpu=diagnostics::CpuSeconds(false);firstMainCpu=diagnostics::CpuSeconds(true);
        firstQueueWait=renderer_->GpuQueueWaitMilliseconds();
      }
      game_->ExecuteFrame(command,1.f/60);
      (void)game_->TakeAudioFrame(1.f/60);
      if (scene==1 || scene==2) game_->SetCameraOrbit(frame*.012f,.4f+.18f*std::sin(frame*.021f),7.5f+1.5f*std::sin(frame*.017f));
      QueryPerformanceCounter(&updated);
      if(!renderer_->BeginFrame()) {error_=renderer_->Error();return false;} game_->Render(*renderer_);
      QueryPerformanceCounter(&rendered);
      if (!renderer_->EndFrame(false)) { error_=renderer_->Error(); return false; }
      QueryPerformanceCounter(&finish);
      if(frame<90) {
        const double elapsed=1000.0*double(finish.QuadPart-start.QuadPart)/double(frequency.QuadPart);
        if(!frame)firstFrameMs=elapsed;
        warmupPeakMs=std::max(warmupPeakMs,elapsed);
        continue;
      }
      const auto& bindings=renderer_->BindingStats();
      bindingRequests+=bindings.requests;bindingCalls+=bindings.calls;bindingSkipped+=bindings.skipped;bindingHazards+=bindings.hazardUnbinds;
      const auto& shadow=renderer_->ShadowCacheStats();shadowHits+=shadow.hits;shadowRebuilds+=shadow.rebuilds;
      replayHits+=shadow.replayHits;reusedViews+=shadow.reusedViews;filteredRecords+=shadow.filteredRecords;
      worldCpu.push_back(shadow.prepareMs);
      shadowAvoided+=shadow.avoidedTriangles;submittedTriangles+=renderer_->Triangles();
      culledColor+=shadow.culledColorTriangles;
      culledShadow+=shadow.culledTriangles;
      detailOnly+=shadow.detailOnlyTriangles;
      cpu.push_back(1000.0*double(finish.QuadPart-start.QuadPart)/double(frequency.QuadPart));
      updateCpu.push_back(1000.0*double(updated.QuadPart-start.QuadPart)/double(frequency.QuadPart));
      renderCpu.push_back(1000.0*double(rendered.QuadPart-updated.QuadPart)/double(frequency.QuadPart));
      submitCpu.push_back(1000.0*double(finish.QuadPart-rendered.QuadPart)/double(frequency.QuadPart));
      AppendGpuObservations(gpu,renderer_->GpuReady(),renderer_->GpuReadyCount(),firstMeasuredGpuFrame);
      drawPeak=std::max(drawPeak,renderer_->DrawCalls()); trianglePeak=std::max(trianglePeak,renderer_->Triangles());
      for(unsigned level=0;level<visual::bodyLodCount;++level) bodyPeak[level]=std::max(bodyPeak[level],renderer_->BodyLodCounts()[level]);
      for(unsigned i=0;i<2;++i) attachmentPeak[i]=std::max(attachmentPeak[i],renderer_->AttachmentLodCounts()[i]);
      effectPeak=std::max(effectPeak,renderer_->EffectVertices());
      if (renderer_->EffectVertices()>0) ++effectFrames;
      const auto after=game_->State().Player(); distance+=std::hypot(after.x-before.x,after.z-before.z);
      if (game_->State().Health()<health) ++hits;
      for (const auto& enemy : game_->State().Enemies()) if (enemy.windup>0) { ++windups; break; }
    }
    // Roaming creature footsteps and ambient presentation now use the same
    // bounded effect stream outside combat. They are legitimate work here.
    if ((scene==1 && distance<10) || (scene==2 && (windups==0 || hits==0 || effectFrames==0))) {
      error_=L"Benchmark workload did not exercise movement or combat."; return false;
    }
    const double mainCpu=diagnostics::CpuSeconds(true),processCpu=diagnostics::CpuSeconds(false);
    workers.Capture(600);
    report<<"\n"<<names[scene]<<"\nFirst frame / warmup peak ms: "<<firstFrameMs<<" / "<<warmupPeakMs;
    workers.Write(report);
    if(firstProcessCpu>=0 && processCpu>=firstProcessCpu) {
      const double total=(processCpu-firstProcessCpu)*1000/600;
      report<<"\nProcess CPU time per measured frame ms: "<<total;
      if(firstMainCpu>=0 && mainCpu>=firstMainCpu) {
        const double main=(mainCpu-firstMainCpu)*1000/600;
        report<<"\nMain thread / other threads CPU ms per measured frame: "<<main<<" / "<<std::max(0.,total-main);
      }
    }
    report<<"\nGPU queue event wait per measured frame ms: "<<(renderer_->GpuQueueWaitMilliseconds()-firstQueueWait)/600;
    report<<"\nResource bindings per frame, requested / driver calls / skipped / alias unbinds: "
      <<bindingRequests/600.0<<" / "<<bindingCalls/600.0<<" / "<<bindingSkipped/600.0<<" / "<<bindingHazards/600.0;
    diagnostics::WriteDistribution(report,"CPU frame",cpu);
    diagnostics::WriteDistribution(report,"CPU update",updateCpu);
    diagnostics::WriteDistribution(report,"CPU prepare",renderCpu);
    diagnostics::WriteDistribution(report,"CPU submit/present",submitCpu);
    diagnostics::WriteDistribution(report,"World queue preparation",worldCpu);
    diagnostics::WriteDistribution(report,"GPU observation",gpu);
    report<<"\nPeak submissions / triangles: "<<drawPeak<<" / "<<trianglePeak
      <<"\nFar shadow cache hits / rebuilds: "<<shadowHits<<" / "<<shadowRebuilds
      <<"\nScenery filtered passes / unchanged views / mean records omitted / mask bytes: "
      <<replayHits<<" / "<<reusedViews<<" / "<<filteredRecords/600.0<<" / "<<renderer_->SceneryVisibilityBytes()
      <<"\nMean submitted / avoided static shadow triangles: "<<submittedTriangles/600.0<<" / "<<shadowAvoided/600.0
      <<"\nMean triangles saved by scenery bounds / shadow culling / cascade overlap: "
      <<culledColor/600.0<<" / "<<culledShadow/600.0<<" / "<<detailOnly/600.0
      <<"\nPeak queued bodies near / mid / far: "<<bodyPeak[0]<<" / "<<bodyPeak[1]<<" / "<<bodyPeak[2]
      <<"\nPeak simplified / omitted attachments: "<<attachmentPeak[0]<<" / "<<attachmentPeak[1]
      <<"\nCombat effect frames / peak vertices: "<<effectFrames<<" / "<<effectPeak
      <<"\nWalked distance / windup frames / received hits: "<<distance<<" / "<<windups<<" / "<<hits<<'\n';
    report<<"Warmup + measured execution (setup commands included):\n"<<game_->StepDiagnostics();
    report<<renderer_->MemoryDiagnostics();
    PROCESS_MEMORY_COUNTERS_EX sceneMemory{};sceneMemory.cb=sizeof(sceneMemory);
    if(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&sceneMemory),sizeof(sceneMemory)))
      report<<"Working set / private MiB: "<<sceneMemory.WorkingSetSize/1048576.0<<" / "<<sceneMemory.PrivateUsage/1048576.0<<'\n';
    if(fullHd) {
      const auto capture=reportPath+L".scene-"+std::to_wstring(scene)+L".png";
      // Flip presentation rotates back buffers. Redraw the same final state
      // outside the measurement window and read it before it is presented.
      if(!renderer_->BeginFrame()) {error_=renderer_->Error();return false;}
      game_->Render(*renderer_);
      if(!renderer_->Capture(capture) || !renderer_->EndFrame(false)) { error_=renderer_->Error(); return false; }
      report<<"Capture suffix: .scene-"<<scene<<".png\n";
    }
  }
  report<<"\nImmutable mesh bytes: "<<renderer_->MeshBytes()<<"\nMaterial/shadow bytes: "<<renderer_->MaterialBytes()
    <<"\nInterface bytes: "<<renderer_->InterfaceBytes()
    <<"\nFar shadow CPU key capacity bytes: "<<renderer_->ShadowCacheKeyBytes()
    <<"\nCached static instances / CPU bytes: "<<game_->StaticSceneInstances()<<" / "<<game_->StaticSceneBytes()<<'\n';
  PROCESS_MEMORY_COUNTERS_EX memory{}; memory.cb=sizeof(memory);
  if (GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory),sizeof(memory)))
    report<<"Working set / private MiB at end: "<<memory.WorkingSetSize/1048576.0<<" / "<<memory.PrivateUsage/1048576.0<<'\n'
          <<"Peak working set / commit MiB including startup: "<<memory.PeakWorkingSetSize/1048576.0<<" / "<<memory.PeakPagefileUsage/1048576.0<<'\n';
  if (!game_->RestoreSnapshot(original)) return false;
  if (!report) { error_=L"Could not write workload report."; return false; }
  if (!renderer_->ValidateDebugMessages()) { error_=renderer_->Error(); return false; }
  return true;
}

int Engine::Run(unsigned gameplayHz) {
  gameplayLimit_=std::clamp(gameplayHz,30u,240u);
  return RunLoop({});
}

int Engine::RunLoop(const Playback& playback) {
  if(playback && IsWindowVisible(window_->GetHandle()))return 1;
  LARGE_INTEGER frequency = {};
  if(!QueryPerformanceFrequency(&frequency) || frequency.QuadPart<=0){error_=L"High-resolution frame clock is unavailable.";return 1;}
  frameClock_=execution::FrameClock(frequency.QuadPart);
  execution::FramePacing pacing(frequency.QuadPart);
  platform::FrameWait frameWait;
  LARGE_INTEGER started{};QueryPerformanceCounter(&started);frameClock_.Sample(started.QuadPart,false);
  pumpedMessages_=pumpBudgetYields_=0;pumpSeconds_=0;
  pacingWaits_=pacedFrames_=0;pacingWaitSeconds_=0;
  capacityWaits_=capacityMessageWakes_=pendingCapacityFrame_=0;capacityWaitSeconds_=pendingCapacityMilliseconds_=0;
  inputSampleTime_={};inputDeadlineLateness_=0;
  bool suspended=false;
  diagnostics::SessionWorkers workers;
  // Direct sessions use the same first-image barrier as an Enter action.
  // Keep initialization and the raw renderer benchmarks free of hidden draws.
  if(!game_->ChoosingCharacter())StartWorldEntry();
  while (running_) {
    const auto pump=platform::PumpMessages();
    pumpedMessages_+=pump.messages;pumpBudgetYields_+=pump.budgetReached;pumpSeconds_+=pump.seconds;
    if(pump.quit){running_=false;exitCode_=pump.exitCode;break;}
    if(!IsWindow(window_->GetHandle())){running_=false;break;}

    if (window_->ConsumeInputCancellation()) {
      game_->CancelUiGesture();
      input_.CancelGestures();
    }
    const bool active=playback || (!IsIconic(window_->GetHandle()) && GetForegroundWindow()==window_->GetHandle());
    const bool interrupted=window_->ConsumeClockInterruption() || resetFrameClock_;
    resetFrameClock_=false;
    LARGE_INTEGER now{};QueryPerformanceCounter(&now);
    if (!active) {
      workers.Interrupt();
      pendingCapacityMilliseconds_=0;pendingCapacityFrame_=0;inputSampleTime_={};
      renderer_->WorldTiming().Interrupt();
      if(profile_)profile_->Interrupt();
      frameClock_.Sample(now.QuadPart,false);pacing.Reset();
      if(!suspended){
        if(audio_) audio_->Suspend(true);
        game_->SuspendInput();input_.CancelGestures();window_->SetMouseLook(false);
        suspended=true;
      }
      window_->ConsumeWheel();window_->ConsumeKeys();window_->ConsumeText();window_->ConsumeMouseMotion();
      if(platform::WaitForMessages()==WAIT_FAILED){error_=L"Waiting for window messages failed.";exitCode_=1;running_=false;}
      continue;
    }
    const bool resumed=suspended;suspended=false;
    if(entry_.pending){
      // Every stage returns through the pump, including a successful wait.
      // Never sample a command, run the mixer or update actors under the banner.
      workers.Interrupt();
      AdvanceWorldEntry();
      continue;
    }
    const auto hz=game_->ChoosingCharacter()?execution::FramePacing::selectionHz:gameplayLimit_;
    if(interrupted || resumed){
      workers.Interrupt();
      pendingCapacityMilliseconds_=0;pendingCapacityFrame_=0;inputSampleTime_={};
      renderer_->WorldTiming().Interrupt();
      if(profile_)profile_->Interrupt();
      frameClock_.Sample(now.QuadPart,true,true);pacing.Reset();
      game_->CancelUiGesture();input_.CancelGestures();window_->SetMouseLook(false);
      window_->ConsumeWheel();window_->ConsumeKeys();window_->ConsumeText();window_->ConsumeMouseMotion();
      if(playback)input_.Update(Input::Frame{});
      else input_.Update(window_->GetHandle());
      pacing.Remaining(now.QuadPart,hz);pacing.Admit(now.QuadPart);continue;
    }
    const double remaining=pacing.Remaining(now.QuadPart,hz);
    if(remaining>0){
      const auto result=frameWait.Wait(remaining);LARGE_INTEGER woke{};QueryPerformanceCounter(&woke);
      ++pacingWaits_;pacingWaitSeconds_+=double(woke.QuadPart-now.QuadPart)/double(frequency.QuadPart);
      if(result==WAIT_FAILED){error_=L"Waiting for frame deadline failed.";exitCode_=1;running_=false;}
      continue;
    }
    // Capacity and resize waits happen before input sampling. Every blocking
    // capacity wait returns to the pump, even on completion, so close/focus/
    // modal changes cannot fall through into an outgoing session's update.
    if(!PrepareFrame())continue;
    QueryPerformanceCounter(&now);
    const auto step=frameClock_.Sample(now.QuadPart,true);
    if(step.resynchronized){
      workers.Interrupt();
      pendingCapacityMilliseconds_=0;pendingCapacityFrame_=0;inputSampleTime_={};
      renderer_->WorldTiming().Interrupt();
      if(profile_)profile_->Interrupt();
      game_->CancelUiGesture();input_.CancelGestures();window_->SetMouseLook(false);
      window_->ConsumeWheel();window_->ConsumeKeys();window_->ConsumeText();window_->ConsumeMouseMotion();
      if(playback)input_.Update(Input::Frame{});
      else input_.Update(window_->GetHandle()); // Baseline held state; no synthetic presses.
      pacing.Admit(now.QuadPart);
      continue;
    }
    if(step.seconds<=0)continue; // Do not consume an edge on a zero-time update.
    if(profile_){
      // Close the previous interval before sampling input or performing a
      // scripted route reset. The two reports now share the same frame IDs.
      profile_->Begin(step.wallSeconds*1000,pendingCapacityMilliseconds_,pendingCapacityFrame_);
      workers.Observe(double(now.QuadPart)/frequency.QuadPart,game_->ChoosingCharacter(),bool(audio_),
        {profile_->Frames(),step.wallSeconds*1000,pendingCapacityMilliseconds_},
        [this]{return audio_?audio_->TakePerformanceData():XAUDIO2_PERFORMANCE_DATA{};});
    }
    inputSampleTime_=profile_?std::chrono::steady_clock::now():std::chrono::steady_clock::time_point{};
    inputDeadlineLateness_=pacing.Lateness(now.QuadPart)*1000;
    renderer_->WorldTiming().Admit(step.wallSeconds*1000,pendingCapacityMilliseconds_,pendingCapacityFrame_);
    if(playback) {
      Input::Frame frame;
      if(!playback(*game_,frame,step.seconds))break;
      input_.Update(frame);
    } else {
      const auto mouse=window_->ConsumeMouseMotion();
      input_.Update(window_->GetHandle(),window_->MouseLook(),mouse.x,mouse.y,window_->ConsumeText(),window_->ConsumeKeys());
    }
    Tick(step.seconds);
    pendingCapacityMilliseconds_=0;pendingCapacityFrame_=0;inputSampleTime_={};
    pacing.Admit(now.QuadPart);++pacedFrames_;
  }

  LARGE_INTEGER stopped{};QueryPerformanceCounter(&stopped);frameClock_.Sample(stopped.QuadPart,false);
  window_->SetMouseLook(false);
  OutputDebugStringA(ExecutionDiagnostics().c_str());
  if(profile_){
    std::ofstream report{std::filesystem::path(profilePath_)};
    if(report){
      report<<renderer_->AdapterDiagnostics()<<ExecutionDiagnostics()<<'\n';profile_->Write(report);
      workers.Write(report);
      PROCESS_MEMORY_COUNTERS_EX memory{};memory.cb=sizeof(memory);
      if(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory),sizeof(memory)))
        report<<"\nFinal private / resident MiB: "<<memory.PrivateUsage/1048576.0<<" / "<<memory.WorkingSetSize/1048576.0<<'\n';
    }else OutputDebugStringW(L"Could not write the requested session performance report.\n");
  }
  return exitCode_;
}

std::string Engine::ExecutionDiagnostics()const {
  const auto& s=frameClock_.Stats();std::ostringstream out;out<<std::fixed<<std::setprecision(6);
  out<<"Startup from Initialize: stage / wall ms / thread ms / process faults / process read bytes\n";
  for(const auto& row:startup_)if(row.name)
    out<<row.name<<" / "<<row.elapsed<<" / "<<row.threadMs<<" / "<<row.faults<<" / "<<row.readBytes<<'\n';
  out<<"Engine execution: frame admission capped at "<<execution::FrameClock::maximumStep<<" s; simulation steps <= 1/120 s\n"
     <<"Admitted frames / clock resets / capped frames / invalid samples: "<<s.frames<<" / "<<s.resynchronizations<<" / "<<s.clampedFrames<<" / "<<s.invalidSamples<<'\n'
     <<"Wall / admitted / excluded / capped seconds: "<<s.wallSeconds<<" / "<<s.gameSeconds<<" / "<<s.excludedSeconds<<" / "<<s.clampedSeconds<<'\n'
     <<"Dispatched messages / pump budget yields / pump seconds: "<<pumpedMessages_<<" / "<<pumpBudgetYields_<<" / "<<pumpSeconds_<<'\n';
  out<<"Presentation limits gameplay / character selection Hz: "<<gameplayLimit_<<" / "<<execution::FramePacing::selectionHz
     <<"\nPaced frames / waits / waited seconds: "<<pacedFrames_<<" / "<<pacingWaits_<<" / "<<pacingWaitSeconds_<<'\n';
  out<<"Pre-input GPU capacity waits / message wakes / seconds: "<<capacityWaits_<<" / "<<capacityMessageWakes_<<" / "<<capacityWaitSeconds_<<'\n';
  out<<"Completed world entries: "<<completedEntries_<<'\n';
  if(entry_.started!=std::chrono::steady_clock::time_point{}){
    out<<"Last world entry pending / elapsed / submit / GPU wait / present ms / wakes / resizes: "
       <<entry_.pending<<" / "<<entry_.elapsedMs<<" / "<<entry_.submissionMs<<" / "<<entry_.waitMs<<" / "
       <<entry_.presentMs<<" / "<<entry_.wakes<<" / "<<entry_.resizes<<'\n';
    out<<"Entry far shadow hits / rebuilds: "<<entry_.shadowHits<<" / "<<entry_.shadowRebuilds<<'\n';
    if(entry_.gpu.detailed){
      out<<"Entry GPU frame / total / setup / far / near / opaque / sky / overlay ms: "<<entry_.gpu.frame<<" / "<<entry_.gpu.milliseconds;
      for(double ms:entry_.gpu.passes)out<<" / "<<ms;
      out<<'\n';
    }
  }
  if(game_)out<<game_->StepDiagnostics();
  if(audio_){const auto& a=audio_->Stats();
    out<<"Audio device frames / rejected / submitted cues: "<<a.frames<<" / "<<a.rejected<<" / "<<a.submitted<<'\n';}
  return out.str();
}

bool Engine::TryRecoverGraphics() {
  error_=renderer_->Error();
  window_->SetMouseLook(false);
  game_->CancelUiGesture(); input_.CancelGestures();
  window_->ConsumeWheel(); window_->ConsumeMouseMotion(); window_->ConsumeText();window_->ConsumeKeys();
  if(audio_)audio_->Suspend(true);
  if(!graphics::Recoverable(renderer_->FailureCode(),renderer_->DeviceRemovedReason()))return false;
  if(!graphicsRecovery_.Request(GetTickCount64())) {
    error_+=L" Graphics recovery limit reached (two attempts per minute).";return false;
  }
  OutputDebugStringW((L"Recreating graphics after: "+error_+L"\n").c_str());
  RECT client{};GetClientRect(window_->GetHandle(),&client);
  // Game, CPU scene caches, camera, quests and audio remain owned by Engine.
  // Destroy the entire device resource graph, including lazily uploaded art.
  renderer_.reset();
  renderer_=std::make_unique<Renderer>();
  const std::function<bool()> loadingPump=IsWindowVisible(window_->GetHandle())?std::function<bool()>([this]{return PumpLoadingMessages();}):std::function<bool()>{};
  if(!renderer_->Initialize(window_->GetHandle(),std::max(1L,client.right),std::max(1L,client.bottom),nullptr,loadingPump,driverDefault_)) {
    error_+=L"\nGraphics reconstruction failed: "+renderer_->Error();return false;
  }
  if(!PrepareWorldArtwork(*renderer_,game_->State().Map(),loadingPump)) {
    if(!loadingCancelled_)error_+=L"\nMap reconstruction failed: "+renderer_->Error();
    return false;
  }
  ++graphicsRecoveries_;resetFrameClock_=true;error_.clear();
  if(!game_->ChoosingCharacter())StartWorldEntry();
  else entry_={}; // Device-local timestamps restart on the replacement device.
  OutputDebugStringW(L"Graphics restored; existing game session retained.\n");
  return true;
}
void Engine::HandleGraphicsFailure() {
  if(TryRecoverGraphics())return;
  if(loadingCancelled_)return;
  exitCode_=1;running_=false;
  localization::Message(window_->GetHandle(),error_.c_str(),L"Renderer error",MB_OK|MB_ICONERROR);
}
bool Engine::PrepareFrame() {
  const auto capacity=renderer_->PollFrameCapacity();
  if(capacity==Renderer::FrameCapacity::Failed){HandleGraphicsFailure();return false;}
  if(capacity==Renderer::FrameCapacity::Deferred) {
    pendingCapacityFrame_=renderer_->CapacityFrame();
    const auto begin=std::chrono::steady_clock::now();
    const auto result=renderer_->WaitFrameCapacity();
    const double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();
    ++capacityWaits_;capacityWaitSeconds_+=seconds;pendingCapacityMilliseconds_+=seconds*1000;
    capacityMessageWakes_+=result==Renderer::FrameCapacity::Deferred;
    if(result==Renderer::FrameCapacity::Failed)HandleGraphicsFailure();
    return false;
  }
  RECT client{};GetClientRect(window_->GetHandle(),&client);
  if(renderer_->Width()!=client.right || renderer_->Height()!=client.bottom) {
    game_->CancelUiGesture();
    if(!renderer_->Resize(client.right,client.bottom)){HandleGraphicsFailure();return false;}
  }
  return true;
}
void Engine::StartWorldEntry(){
  entry_={};
  entry_.pending=true;
  entry_.started=std::chrono::steady_clock::now();
  renderer_->WorldTiming().Interrupt();
  if(profile_)profile_->Interrupt();
}

void Engine::AdvanceWorldEntry(){
  using Clock=std::chrono::steady_clock;
  const auto begin=Clock::now();
  const auto elapsed=[](Clock::time_point start){return std::chrono::duration<double,std::milli>(Clock::now()-start).count();};
  switch(renderer_->WorldEntryImage()){
    case Renderer::EntryImage::None:
      if(!PrepareFrame())return;
      renderer_->MeasureGpuPasses(profile_ || game_->ShowingMetrics());
      if(!renderer_->BeginFrame()){HandleGraphicsFailure();return;}
      game_->Render(*renderer_);
      if(!renderer_->SubmitWorldEntry()){HandleGraphicsFailure();return;}
      entry_.frame=renderer_->GpuFrame();
      entry_.shadowHits+=renderer_->ShadowCacheStats().hits;
      entry_.shadowRebuilds+=renderer_->ShadowCacheStats().rebuilds;
      entry_.submissionMs+=elapsed(begin);
      return;
    case Renderer::EntryImage::Submitted:{
      const auto result=renderer_->WaitForWorldEntry();
      entry_.waitMs+=elapsed(begin);
      if(result==Renderer::FrameCapacity::Failed){HandleGraphicsFailure();return;}
      entry_.wakes+=result==Renderer::FrameCapacity::Deferred;
      return;
    }
    case Renderer::EntryImage::Ready:{
      RECT client{};
      if(!GetClientRect(window_->GetHandle(),&client)){running_=false;return;}
      if(client.right>0 && client.bottom>0 &&
         (renderer_->Width()!=client.right || renderer_->Height()!=client.bottom)){
        game_->CancelUiGesture();
        if(!renderer_->Resize(client.right,client.bottom)){HandleGraphicsFailure();return;}
        ++entry_.resizes;
        return; // The new back buffer needs a fresh image and matching HUD.
      }
      if(!renderer_->PresentWorldEntry()){HandleGraphicsFailure();return;}
      entry_.presentMs=elapsed(begin);
      entry_.elapsedMs=elapsed(entry_.started);
      ++completedEntries_;
      entry_.pending=false;
      resetFrameClock_=true;
      return;
    }
  }
}

void Engine::Tick(double deltaSeconds) {
  if (!renderer_) return;
  using Clock=std::chrono::steady_clock;
  auto stamp=Clock::now();
  diagnostics::SessionPerformance::Phases phases{};
  const auto mark=[&](unsigned index) {
    const auto now=Clock::now();
    phases[index]=std::chrono::duration<double,std::milli>(now-stamp).count();
    stamp=now;
  };

  RECT client{};
  GetClientRect(window_->GetHandle(), &client);
  if (renderer_->Width()!=client.right || renderer_->Height()!=client.bottom) game_->CancelUiGesture();
  if (!renderer_->Resize(client.right, client.bottom)) {
    HandleGraphicsFailure();
    return;
  }
  const bool wasChoosing=game_->ChoosingCharacter();
  const auto beforeSearches=profile_?game_->HudInterface().Navigation().Searches():0u;
  game_->Update(deltaSeconds, input_, window_->ConsumeWheel());
  const auto& audioFrame=game_->TakeAudioFrame(float(deltaSeconds));
  mark(0);
  if(audio_) {
    audio_->Suspend(false);
    audio_->Update(audioFrame);
  }
  mark(1);
  const bool fullscreenRequest=game_->TakeFullscreenRequest();
  if (input_.Pressed(VK_F11) || fullscreenRequest) {
    game_->CancelUiGesture();
    if (!window_->SetFullscreen(!window_->Fullscreen())) {
      error_=L"Could not change the game window display mode."; exitCode_=1; running_=false; return;
    }
    GetClientRect(window_->GetHandle(),&client);
    if (!renderer_->Resize(client.right,client.bottom)) {HandleGraphicsFailure();return;}
  }
  game_->SetFullscreenState(window_->Fullscreen());
  if (game_->QuitRequested()) { window_->SetMouseLook(false); running_=false; return; }
  if (!window_->SetMouseLook(game_->MouseLookButtons())) game_->CancelUiGesture();

  renderer_->MeasureGpuPasses((profile_ || game_->ShowingMetrics()) && !game_->ChoosingCharacter());
  if(!renderer_->BeginFrame()) {HandleGraphicsFailure();return;}
  mark(2);
  for(std::size_t i=0;i<renderer_->GpuReadyCount();++i) {
    const auto& sample=renderer_->GpuReady()[i];
    if(sample.frame==entry_.frame)entry_.gpu=sample;
    renderer_->WorldTiming().Resolve(sample);
    if(profile_)profile_->RecordGpu(sample);
  }
  if(wasChoosing && !game_->ChoosingCharacter()) {
    ui::RenderLoading(*renderer_,ui::LoadingStage::Entering);
    if(!renderer_->EndFrame(false)) {HandleGraphicsFailure();return;}
    StartWorldEntry();
    return;
  }
  diagnostics::SceneCost sceneCost;
  if(profile_ && !game_->ChoosingCharacter()) {
    // Only sample OS counters during explicit session profiling. Per-thread
    // CPU distinguishes a long computation from time blocked or descheduled.
    const auto before=ReadCosts();
    {
      diagnostics::SceneTrace trace(sceneCost);
      game_->Render(*renderer_);
    }
    RecordCosts(sceneCost,before,ReadCosts());
  } else game_->Render(*renderer_);
  const double sampleToRender=profile_ && inputSampleTime_!=Clock::time_point{}?
    std::chrono::duration<double,std::milli>(Clock::now()-inputSampleTime_).count():0;
  mark(3);
  if (!renderer_->EndFrame()) {
    HandleGraphicsFailure();
    return;
  }
  mark(4);
  if(game_->ChoosingCharacter())renderer_->WorldTiming().Interrupt();
  else {
    const auto p=game_->State().Player();
    renderer_->WorldTiming().Submitted(p.x,p.z,phases,renderer_->GpuFrame());
  }
  if(profile_) {
    if(game_->ChoosingCharacter())profile_->Finish(phases,true);
    else {
      const auto p=game_->State().Player();
      const auto searches=game_->HudInterface().Navigation().Searches();
      profile_->FinishWorld(phases,game_->State().Map().AreaName(p),p.x,p.z,
        searches>=beforeSearches?searches-beforeSearches:searches,renderer_->DrawCalls(),sceneCost);
      profile_->TagWorldGpu(renderer_->GpuFrame());
    }
  }
  if(profile_ && inputSampleTime_!=Clock::time_point{})profile_->RecordPresentation({pendingCapacityMilliseconds_,sampleToRender,
    std::chrono::duration<double,std::milli>(Clock::now()-inputSampleTime_).count(),inputDeadlineLateness_},game_->ChoosingCharacter());
}
