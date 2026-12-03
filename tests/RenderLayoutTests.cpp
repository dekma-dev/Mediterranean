#include "game/Game.h"
#include "game/RenderFrame.h"
#include "engine/Renderer.h"
#include "platform/Win32Window.h"
#include <cstdlib>
#include <malloc.h>
#include <new>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <functional>
#include <limits>
#include <utility>
#include <iterator>

// Count C++ allocations only in the warmed publication loop, not DX11/COM,
// test image I/O or simulation updates. Capacity checks alone miss strings.
namespace probe {thread_local bool enabled=false;thread_local std::size_t allocations=0;
void Count(){if(enabled)++allocations;}}
void* operator new(std::size_t n){probe::Count();if(auto p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p) noexcept{std::free(p);}
void operator delete[](void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);}
void operator delete[](void* p,std::size_t) noexcept{std::free(p);}
void* operator new(std::size_t n,std::align_val_t a){probe::Count();if(auto p=_aligned_malloc(n?n:1,std::size_t(a)))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n,std::align_val_t a){return ::operator new(n,a);}
void operator delete(void* p,std::align_val_t) noexcept{_aligned_free(p);}
void operator delete[](void* p,std::align_val_t) noexcept{_aligned_free(p);}
void operator delete(void* p,std::size_t,std::align_val_t) noexcept{_aligned_free(p);}
void operator delete[](void* p,std::size_t,std::align_val_t) noexcept{_aligned_free(p);}

namespace {
using Frame=presentation::RenderFrame;
void Check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct Driver {
  Input input;Input::Frame frame;
  Driver(){frame.focused=true;frame.client={700,350};input.Update(frame);}
  void Step(Game& game){input.Update(frame);game.Update(.016,input,0);}
  void Point(const ui::Region& region){const ui::Layout layout(float(frame.width),float(frame.height));
    frame.client={LONG(layout.x+(region.rect.x+region.rect.w/2)*layout.scale),LONG(layout.y+(region.rect.y+region.rect.h/2)*layout.scale)};}
};
const ui::Region& Find(const ui::HudLayout& layout,ui::Action action,int value){
  for(const auto& row:layout.regions)if(row.event.action==action && row.event.value==value)return row;
  throw std::runtime_error("Expected interactive region missing");
}
void Draw(const Frame& frame,Renderer& renderer,WorldView& resources,ui::HudLayout& result){
  Check(renderer.BeginFrame(),"Begin frame");Check(frame.Draw(renderer,resources,result),"Draw owned layout");Check(renderer.EndFrame(false),"End frame");
  Check(result.valid && result.width==renderer.Width() && result.height==renderer.Height(),"Invalid viewport output");
}
void Fresh(Game& game,Frame& frame,Renderer& renderer,WorldView& resources,ui::HudLayout& result,bool visible=true){
  game.SetRenderViewport(renderer.Width(),renderer.Height());Check(game.CaptureRenderFrame(frame,visible),"Publish world frame");Draw(frame,renderer,resources,result);
}
void Lifecycles(Renderer& renderer,WorldView& resources){
  auto game=std::make_unique<Game>();game->Initialize();game->OpenPanel(ui::Panel::Inventory);
  Frame frame;ui::HudLayout layout;Fresh(*game,frame,renderer,resources,layout);
  Check(game->ApplyRenderLayout(layout) && game->HudInterface().HitRegionCount()>0,"Fresh layout rejected");
  Check(!game->ApplyRenderLayout(layout),"Duplicate layout accepted");
  Fresh(*game,frame,renderer,resources,layout);
  auto bad=layout;bad.source+=1;Check(!game->ApplyRenderLayout(bad),"Another owner accepted");
  bad=layout;++bad.revision;Check(!game->ApplyRenderLayout(bad),"Another revision accepted");
  bad=layout;++bad.publication;Check(!game->ApplyRenderLayout(bad),"Unpublished output accepted");
  bad=layout;bad.width+=1;Check(!game->ApplyRenderLayout(bad),"Wrong output dimensions accepted");
  bad=layout;bad.height=std::numeric_limits<float>::quiet_NaN();Check(!game->ApplyRenderLayout(bad),"Invalid dimensions accepted");
  bad=layout;bad.state^=1;Check(!game->ApplyRenderLayout(bad),"Wrong UI state accepted");
  Check(game->ApplyRenderLayout(layout),"Rejected output poisoned current layout");
  Fresh(*game,frame,renderer,resources,layout);const auto older=layout;Frame newer;Check(game->CaptureRenderFrame(newer),"New publication");
  Check(!game->ApplyRenderLayout(older),"Reordered feedback accepted");Draw(newer,renderer,resources,layout);Check(game->ApplyRenderLayout(layout),"Latest feedback rejected");
  const auto save=game->State().Save();
  const std::pair<const char*,std::function<void()>> boundaries[]={
    {"panel change",[&]{game->OpenPanel(ui::Panel::Map);}},
    {"panel round trip",[&]{game->OpenPanel(ui::Panel::Map);game->OpenPanel(ui::Panel::Inventory);}},
    {"overlay change",[&]{game->ShowPanel(ui::Panel::Character);}},
    {"camera change",[&]{game->SetCameraOrbit(.7f,.45f,10);}},
    {"simulation command",[&]{game->ExecuteCommand({});}},
    {"zero-time frame",[&]{game->ExecuteFrame({},0);}},
    {"gesture cancellation",[&]{game->CancelUiGesture();}},
    {"input suspension",[&]{game->SuspendInput();}},
    {"display state",[&]{game->SetFullscreenState(false);}},
    {"audio availability",[&]{game->SetAudioAvailable(true);}},
    {"session restore",[&]{Check(game->RestoreSnapshot(save),"Restore fixture");}},
    {"session reset",[&]{game->Initialize();}},
    {"viewport round trip",[&]{game->SetRenderViewport(960,600);game->SetRenderViewport(1280,720);}},
    {"minimized viewport",[&]{game->SetRenderViewport(0,0);}},
    {"roster transition",[&]{game->ChooseCharacter(std::filesystem::current_path()/"render-layout-review"/"unused.save");}}
  };
  for(const auto& boundary:boundaries){
    game->Initialize();game->OpenPanel(ui::Panel::Inventory);Fresh(*game,frame,renderer,resources,layout);
    boundary.second();const auto panel=game->HudInterface().panel;const auto bars=game->HudInterface().SaveHotbars();const auto state=game->State().Save();
    if(game->ApplyRenderLayout(layout))throw std::runtime_error(std::string("Stale feedback accepted after ")+boundary.first);
    Check(game->HudInterface().panel==panel && game->HudInterface().SaveHotbars()==bars && game->State().Save()==state,"Rejected output mutated authority");
  }
  game->Initialize();game->OpenPanel(ui::Panel::Inventory);Fresh(*game,frame,renderer,resources,layout);game.reset();
  auto replacement=std::make_unique<Game>();replacement->Initialize();replacement->OpenPanel(ui::Panel::Inventory);replacement->SetRenderViewport(1280,720);
  Frame replacementFrame;Check(replacement->CaptureRenderFrame(replacementFrame),"Replacement publication");Check(!replacement->ApplyRenderLayout(layout),"Destroyed owner output reached replacement session");
  Draw(frame,renderer,resources,layout);Check(layout.valid,"Retained frame cannot return owned layout after source destruction");
  Frame empty;layout.valid=true;Check(!empty.Draw(renderer,resources,layout) && !layout.valid && layout.regions.empty(),"Empty/inactive draw left actionable output");
}
void DragAndVisibility(Renderer& renderer,WorldView& resources){
  auto game=std::make_unique<Game>();Check(game->RestoreSnapshot(rpg::Simulation{}.Save()),"Default binding fixture");Driver d;d.Step(*game);
  Frame frame;ui::HudLayout layout;Fresh(*game,frame,renderer,resources,layout);Check(game->ApplyRenderLayout(layout),"Initial controls");
  const auto old=layout;const auto from=Find(layout,ui::Action::Hotbar,0),to=Find(layout,ui::Action::Hotbar,19);
  d.Point(from);d.frame.down[VK_LBUTTON]=true;d.Step(*game);Check(!game->ApplyRenderLayout(old),"Press accepted pre-gesture output");
  d.Point(to);d.Step(*game);Check(game->HudInterface().Dragging(),"Hotbar drag not active");
  Fresh(*game,frame,renderer,resources,layout);Check(game->ApplyRenderLayout(layout) && game->HudInterface().Dragging(),"Layout installation interrupted live drag");
  const auto dragging=layout;
  d.frame.down[VK_LBUTTON]=false;d.Step(*game);const auto cls=game->State().Class();
  Check(game->HudInterface().HotbarSpell(19,cls)==0 && game->HudInterface().HotbarSpell(0,cls)==-1 && !game->HudInterface().Dragging(),"Live hotbar move failed");
  Check(!game->ApplyRenderLayout(dragging) && game->HudInterface().HotbarSpell(19,cls)==0 && !game->HudInterface().Dragging(),"Delayed output restored old bindings/gesture");
  const auto bars=game->HudInterface().SaveHotbars();
  Fresh(*game,frame,renderer,resources,layout,false);Check(layout.regions.empty() && !layout.reconcile && game->ApplyRenderLayout(layout),"Hidden frame did not clear hit areas");
  Check(game->HudInterface().HitRegionCount()==0 && game->HudInterface().SaveHotbars()==bars,"Hidden layout lost bindings or kept invisible targets");
  d.frame.down[VK_F2]=true;d.Step(*game);d.frame.down[VK_F2]=false;d.Step(*game);
  Fresh(*game,frame,renderer,resources,layout);Check(layout.regions.empty() && game->ApplyRenderLayout(layout),"F2 hidden HUD still publishes targets");
  game->OpenPanel(ui::Panel::Inventory);Fresh(*game,frame,renderer,resources,layout);Check(!layout.regions.empty() && game->ApplyRenderLayout(layout),"Panel should restore visible controls despite F2");
  game->SetRenderViewport(960,600);Check(game->HudInterface().HitRegionCount()==0 && !game->ApplyRenderLayout(layout),"Resize left old hit geometry active");
  Check(renderer.Resize(960,600),"Resize renderer");Fresh(*game,frame,renderer,resources,layout);Check(game->ApplyRenderLayout(layout),"New viewport layout rejected");
  Check(renderer.Resize(1280,720),"Restore renderer");
  Fresh(*game,frame,renderer,resources,layout);Check(game->ApplyRenderLayout(layout),"Warm retained UI storage");
  Check(game->CaptureRenderFrame(frame),"Warm capture");const auto state=game->State().Save();
  probe::allocations=0;probe::enabled=true;bool captured=true;
  for(int i=0;i<10000;++i)captured=game->CaptureRenderFrame(frame) && captured;
  probe::enabled=false;Check(captured && probe::allocations==0 && game->State().Save()==state,"Warmed world publication with installed regions allocates or changes gameplay");
  std::cout<<"World captures with installed UI=10000 allocations="<<probe::allocations<<'\n';
}
void QuestLayout(Renderer& renderer,WorldView& resources){
  auto game=std::make_unique<Game>();Check(game->RestoreSnapshot(rpg::Simulation{}.Save()),"Quest fixture");
  rpg::Command interact;interact.interact=true;game->ExecuteFrame(interact,.016f);
  Check(game->Hud().QuestDialogue()==rpg::QuestId::Patrol,"Real quest offer missing");
  ui::Interface source;source.SetOnly(ui::Panel::Quest);source.questPage=999;
  ui::HudLayout layout;
  const auto draw=[&]{Check(renderer.BeginFrame(),"Begin quest layout");Check(std::as_const(source).Draw(renderer,game->Hud(),0,false,0,layout),"Quest layout");Check(renderer.EndFrame(false),"End quest layout");};
  draw();Check(layout.questPage==0 && source.questPage==999,"Quest transition mutated source or failed to resolve first page");
  Check(source.ApplyLayout(layout) && source.questPage==0,"Quest page feedback missing");
  source.questPage=999;draw();Check(layout.questPage>=0 && layout.questPage<999 && source.questPage==999,"Page bounds must be resolved only in the output");
  Frame frame;Fresh(*game,frame,renderer,resources,layout);
  rpg::Command accept;accept.questAction=rpg::QuestAction::AcceptPatrol;game->ExecuteFrame(accept,.016f);
  Check(game->Hud().DialogueStage()==rpg::QuestStage::Progress && !game->ApplyRenderLayout(layout),"Old quest offer feedback overwrote accepted progress");
  Fresh(*game,frame,renderer,resources,layout);Check(game->ApplyRenderLayout(layout),"New quest stage layout rejected");
}
void PurePainter(Renderer& renderer){
  rpg::Simulation state;ui::HudSnapshot hud;hud.Capture(state,0);ui::Interface source;
  source.SetOnly(ui::Panel::Inventory);source.selectedBag=999;source.selected=ui::Item::Starter;
  source.menuNotice="Owned notice";source.questPage=400;source.previewYaw=1.2f;
  const auto bars=source.SaveHotbars();ui::HudLayout output;
  Check(renderer.BeginFrame(),"Begin const HUD");Check(std::as_const(source).Draw(renderer,hud,0,false,0,output),"Const HUD draw");Check(renderer.EndFrame(false),"End const HUD");
  Check(source.selectedBag==999 && source.questPage==400 && source.menuNotice=="Owned notice" && source.previewYaw==1.2f && source.SaveHotbars()==bars && source.HitRegionCount()==0,"Const painter changed its input");
  Check(output.reconcile && output.selectedBag!=999 && !output.regions.empty(),"Missing reconciled inventory display");
  Check(source.ApplyLayout(output) && source.selectedBag==output.selectedBag && source.menuNotice=="Owned notice" && source.previewYaw==1.2f && source.SaveHotbars()==bars,"Feedback overwrote unrelated state");
  probe::allocations=0;probe::enabled=true;bool accepted=true;for(int i=0;i<10000;++i)accepted=source.ApplyLayout(output) && accepted;probe::enabled=false;
  Check(accepted && probe::allocations==0,"Warmed hit-layout installation allocates");
  std::cout<<"HudLayout bytes="<<sizeof(ui::HudLayout)<<" regions="<<output.regions.size()<<" warmed installs=10000 allocations="<<probe::allocations<<'\n';
  source.SetOnly(ui::Panel::None);
  Check(renderer.BeginFrame(),"Begin standalone HUD");source.Render(renderer,hud,0,false);Check(renderer.EndFrame(false),"End standalone HUD");
  const ui::Layout oldSize(1280,720),newSize(960,600);const auto r=Find(output,ui::Action::Hotbar,0).rect;
  const float x=r.x+r.w/2,y=r.y+r.h/2;
  source.Pointer(oldSize.x+x*oldSize.scale,oldSize.y+y*oldSize.scale,1280,720,false,false);Check(source.PointerOverUi(),"Resize regression must start over a hit area");
  source.Pointer(newSize.x+x*newSize.scale,newSize.y+y*newSize.scale,960,600,false,false);
  Check(source.HitRegionCount()==0 && !source.PointerOverUi(),"Stale scaled regions still block pointer input");
  for(auto panel:{ui::Panel::Map,ui::Panel::Journal,ui::Panel::Build,ui::Panel::Quest,ui::Panel::Merchant}) {
    source.SetOnly(panel);const auto window=ui::Interface::WindowBounds(panel);
    const float px=window.x+window.w/2,py=window.y+window.h/2;
    const auto event=source.Pointer(newSize.x+px*newSize.scale,newSize.y+py*newSize.scale,960,600,true,false);
    Check(event.action==ui::Action::None && source.PointerOverUi(),"Unrendered visible window permits click-through or stale actions");
    source.Pointer(newSize.x+3*newSize.scale,newSize.y+3*newSize.scale,960,600,false,false);
    Check(!source.PointerOverUi(),"Pending window blocks world input outside its bounds");
  }
  source.SetOnly(ui::Panel::None);
  Check(renderer.BeginFrame(),"Begin drag fixture");source.Render(renderer,hud,0,false);Check(renderer.EndFrame(false),"End drag fixture");
  const auto point=[&](int slot,bool press){const auto box=Find(output,ui::Action::Hotbar,slot).rect;
    source.Pointer(oldSize.x+(box.x+box.w/2)*oldSize.scale,oldSize.y+(box.y+box.h/2)*oldSize.scale,1280,720,press,false,true,false);};
  point(0,true);point(19,false);Check(source.Dragging(),"Drag hint fixture");
  const auto folder=std::filesystem::current_path()/"render-layout-review";std::filesystem::create_directories(folder);
  const auto capture=[&](const char* name){
    const auto path=folder/name;Check(renderer.BeginFrame(),"Begin drag hint");
    Check(std::as_const(source).Draw(renderer,hud,0,false,0,output),"Draw drag hint");
    Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Capture drag hint");
    std::ifstream input(path,std::ios::binary);return std::vector<char>{std::istreambuf_iterator<char>(input),{}};
  };
  const auto before=capture("drag-current-regions.png");source.InvalidateHitRegions();
  Check(source.Dragging() && before==capture("drag-without-input-cache.png"),"Drag hint reads stale input regions instead of this frame's geometry");
}
}
int main(){try{
  Check(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)),"COM");Win32Window window;Renderer renderer;WorldView resources;
  Check(window.Create(GetModuleHandleW(nullptr),1280,720,L"World render layout ownership",false) && renderer.Initialize(window.GetHandle(),1280,720),"Native renderer");
  Lifecycles(renderer,resources);DragAndVisibility(renderer,resources);PurePainter(renderer);QuestLayout(renderer,resources);
  Check(renderer.ValidateDebugMessages(),"DX11 diagnostics");
  std::cout<<"PASS: const HUD painter, owned layout, stale/reordered/foreign result rejection, drag preservation, hidden HUD and resize input safety.\n";
}catch(const std::exception& e){probe::enabled=false;std::cerr<<e.what()<<'\n';return 1;}}
