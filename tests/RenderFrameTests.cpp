#include "game/Game.h"
#include "game/RenderFrame.h"
#include "engine/Renderer.h"
#include "platform/Win32Window.h"
#include "tests/DashFixture.h"
#include <cstdlib>
#include <malloc.h>
#include <new>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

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
using namespace rpg;
using presentation::RenderFrame;
void Check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::string Record(std::string data,const std::string& key,const std::string& row){
  const auto at=data.find(key);Check(at!=data.npos,"Missing fixture record");
  data.replace(at,data.find('\n',at)-at,row);return data;
}
std::string Hero(ClassId id,Sex sex=Sex::Male){
  Simulation state;Check(state.Load("MEDITERRANEAN 3\n12 -3.8 50 0 3 90\n5 1 1 0\n4\n0 0 0 0\n"
    "100 -4 7 0 0 1 3 0 0\n101 4 9 0 0 1 3 0 0\n102 0 12 0 0 1 3 0 0\n"),"Hero fixture");
  auto save=Record(state.Save(),"PROFILE ","PROFILE "+std::to_string(int(id))+" \"Retained hero\" 7 1 3");
  save=Record(save,"APPEARANCE ","APPEARANCE 0 1 0 "+std::to_string(int(sex)));
  Check(state.Load(save),"Hero profile");return state.Save();
}
using Image=std::vector<char>;
Image Capture(const RenderFrame& frame,Renderer& renderer,WorldView& resources,ui::HudLayout& result,const std::filesystem::path& path){
  // Match consumer conditions: body LOD intentionally has hysteresis, which
  // belongs to the renderer rather than the published game state.
  renderer.SetBodyLodEnabled(true);
  Check(renderer.BeginFrame(),"Begin retained frame");Check(frame.Draw(renderer,resources,result),"Draw retained frame");
  Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Capture retained frame");
  std::ifstream input(path,std::ios::binary);Image bytes{std::istreambuf_iterator<char>(input),{}};
  Check(bytes.size()>1000,"Empty capture");return bytes;
}
void Storage(){
  auto game=std::make_unique<Game>();auto packet=std::make_unique<RenderFrame>();
  Check(!game->CaptureRenderFrame(*packet) && !packet->Ready(),"Uninitialized publication accepted");
  game->Initialize();game->OpenPanel(ui::Panel::Map);
  Check(game->CaptureRenderFrame(*packet),"Initial publication");
  const auto* actors=packet->Actors().data();const auto capacity=packet->ActorCapacity();
  const auto source=game->State().Save();const auto sceneRevision=game->Scene().Revision();
  const auto navigation=game->HudInterface().Navigation().Searches();
  bool valid=true;probe::allocations=0;probe::enabled=true;
  for(unsigned i=0;i<10000;++i)valid=game->CaptureRenderFrame(*packet) && valid;
  probe::enabled=false;
  Check(valid && probe::allocations==0,"Warmed publications allocate or fail");
  Check(actors==packet->Actors().data() && capacity==packet->ActorCapacity() && game->RenderStats().actorGrowths==1,
    "Stable publication grew actor storage");
  Check(source==game->State().Save() && sceneRevision==game->Scene().Revision() && navigation==game->HudInterface().Navigation().Searches(),
    "Publication advanced gameplay/navigation");
  const auto held=*packet;game->ChooseCharacter(std::filesystem::current_path()/"render-frame-review"/"unused.save");
  Check(!game->CaptureRenderFrame(*packet) && !packet->Ready() && held.Ready(),"Selection reused stale world packet");
  std::cout<<"10000 warmed publications: "<<probe::allocations<<" C++ allocations; actor record/controller "
    <<sizeof(RenderFrame::ActorVisual)<<'/'<<sizeof(presentation::Actor)<<" bytes; packet object "<<sizeof(RenderFrame)
    <<" bytes; actor capacity "<<capacity<<"; peak capture us "<<game->RenderStats().peakMicroseconds<<'\n';
}
void Retain(Renderer& renderer,const std::filesystem::path& out,ClassId cls,Sex sex,bool moving){
  auto game=std::make_unique<Game>();game->Initialize();Check(game->RestoreSnapshot(Hero(cls,sex)),"Restore capture hero");
  game->SetCameraOrbit(.25f,.5f,7);
  Command c;c.selectActor=210;c.ability=1;game->ExecuteFrame(c,.02f);
  Check(game->Scene().Target() && game->Scene().Target()->id==210,"Cast target missing");
  for(int i=0;i<16;++i){c={};if(moving)c.movement={1,0};game->ExecuteFrame(c,.01f);}
  if(moving){c={};c.jump=true;game->ExecuteFrame(c,.04f);}
  game->OpenPanel(moving?ui::Panel::Character:ui::Panel::Menu);
  auto frame=std::make_unique<RenderFrame>();Check(game->CaptureRenderFrame(*frame),"Capture world frame");
  const auto name=std::to_string(int(cls))+"-"+std::to_string(int(sex))+(moving?"-jump":"-cast");
  WorldView resources;ui::HudLayout output;
  const auto before=Capture(*frame,renderer,resources,output,out/(name+"-before.png"));
  Check(output.valid && output.state==game->HudInterface().StateKey() && !output.regions.empty(),"Captured UI output missing");
  const auto retained=*frame;const auto sequence=retained.Sequence();
  game->SetCameraOrbit(2,1.1f,15);game->OpenPanel(ui::Panel::Inventory);
  for(int i=0;i<60;++i){c={};c.movement={0,-1};game->ExecuteFrame(c,.025f);}
  Check(game->RestoreSnapshot(Hero(ClassId::Warrior)),"Replace source session");
  Check(game->CaptureRenderFrame(*frame) && frame->Sequence()>sequence,"Republish into reused packet");
  Check(before!=Capture(*frame,renderer,resources,output,out/(name+"-new.png")),"New frame failed to change");
  game.reset();frame.reset();
  // Deliberately corrupt the consumer's unrelated dynamic state. Submission
  // must use captured NPC/wildlife values, never the cache owner's controller.
  resources.ResetResidents();resources.UpdateWildlife(.25f,retained.Hud().Map(),{18,-18},true);
  resources.UpdateResidents(.2f,{0,0},true,true,{0,0});
  localization::language=localization::Language::English;
  output.state=~std::uint64_t(0);output.regions.clear();output.width=1;output.valid=false;
  Check(before==Capture(retained,renderer,resources,output,out/(name+"-destroyed.png")),
    "Retained frame borrowed destroyed session, newer language/camera/animation/effects/UI or NPC state");
  Check(localization::language==localization::Language::English && localization::Current()==localization::Language::English,
    "Retained draw changed current language preference");
  Check(before==Capture(retained,renderer,resources,output,out/(name+"-repeat.png")),"Repeated draw advances captured data");
  localization::language=localization::Language::Russian;
  Check(retained.Sequence()==sequence && retained.Hud().Map().CanStand({0,-10},.4f),"Destroyed world map/publication");
  std::cout<<"Retained class "<<int(cls)<<" sex "<<int(sex)<<" moving "<<moving<<": exact image after session destruction\n";
}
void EffectsLifetime(Renderer& renderer,const std::filesystem::path& out){
  for(auto cls:{ClassId::Warrior,ClassId::Mage,ClassId::Scout,ClassId::Priest}) {
    auto game=std::make_unique<Game>();game->Initialize();Check(game->RestoreSnapshot(Hero(cls)),"Effect hero");
    Command c;c.selectActor=210;c.ability=1;
    std::array<std::unique_ptr<RenderFrame>,2> frames;
    for(unsigned step=0;step<500 && !frames[1];++step) {
      const auto result=game->ExecuteFrame(step?Command{}:c,.005f);
      const bool release=result.Has(CombatVisualKind::SpellCast) || result.Has(CombatVisualKind::HeavyStrike);
      const bool contact=result.Has(CombatVisualKind::Hit) || result.Has(CombatVisualKind::HeavyHit);
      for(unsigned phase=0;phase<2;++phase)if(!frames[phase] && (phase?contact:release)) {
        Check(game->Effects().BurstCount()+game->Effects().TrailCount()>0,"Accepted combat event missing effect state");
        frames[phase]=std::make_unique<RenderFrame>();Check(game->CaptureRenderFrame(*frames[phase],false),"Combat phase publication");
      }
    }
    Check(frames[0] && frames[1],"Did not exercise actual release and damage contact");
    WorldView resources;ui::HudLayout result;std::array<Image,2> first;
    for(unsigned phase=0;phase<2;++phase)first[phase]=Capture(*frames[phase],renderer,resources,result,
      out/("effects-"+std::to_string(int(cls))+"-"+std::to_string(phase)+"-before.png"));
    for(unsigned i=0;i<100;++i)game->ExecuteFrame({},.05f);
    game->Initialize();game.reset();
    for(unsigned phase=0;phase<2;++phase)Check(first[phase]==Capture(*frames[phase],renderer,resources,result,
      out/("effects-"+std::to_string(int(cls))+"-"+std::to_string(phase)+"-retained.png")),
      "Released flight/blade/contact particles lost their owned state after effect expiry/reset");
    std::cout<<"Class "<<int(cls)<<": actual release/contact effects retained after expiry and destruction\n";
  }
}
void Lifecycle(Renderer& renderer,const std::filesystem::path& out){
  auto game=std::make_unique<Game>();game->Initialize();Check(game->RestoreSnapshot(test::dashFixture),"Telegraph fixture");
  // Include an attached enemy caster warning, not just static ground geometry.
  auto& enemy=const_cast<Enemy&>(game->State().Enemies()[0]);enemy.kind=EnemyKind::Wraith;
  enemy.windup=.7f;enemy.state=EnemyState::Pursuing;
  game->ExecuteFrame({},.01f);game->SetCameraOrbit(0,.65f,9);
  RenderFrame frame;Check(game->CaptureRenderFrame(frame),"Warning publication");
  Check(frame.Scene().Warnings().count>0,"Missing telegraph");
  WorldView resources;ui::HudLayout output;
  const auto first=Capture(frame,renderer,resources,output,out/"warning-before.png");
  game->SuspendInput();game->Initialize();game.reset();
  Check(renderer.Resize(800,500),"Resize retained consumer");
  Capture(frame,renderer,resources,output,out/"warning-resized.png");
  Check(renderer.Resize(960,600),"Restore retained consumer size");
  Check(first==Capture(frame,renderer,resources,output,out/"warning-restored.png"),"Resize mutated retained pose/FX");
  RenderFrame empty;Check(!empty.Draw(renderer,resources,output),"Empty frame accepted outside BeginFrame");
  Check(renderer.BeginFrame(),"Begin invalid frame");output.valid=true;
  Check(!empty.Draw(renderer,resources,output) && !output.valid && output.regions.empty(),"Invalid packet retained actionable output");
  Check(renderer.EndFrame(false),"End invalid frame");
  // Reset the static cache too; captured data must not own renderer resources.
  resources.Reset();Check(first==Capture(frame,renderer,resources,output,out/"warning-cache-reset.png"),"Static cache reset changed retained frame");
  // A new device has neither terrain texture nor static scene/GPU resources.
  // Reconstruct them from the retained packet after the session is gone.
  Win32Window replacementWindow;Renderer replacement;WorldView replacementResources;ui::HudLayout replacementUi;
  Check(replacementWindow.Create(GetModuleHandleW(nullptr),960,600,L"Retained frame replacement device",false),"Replacement window");
  Check(replacement.Initialize(replacementWindow.GetHandle(),960,600),"Replacement renderer");
  Check(first==Capture(frame,replacement,replacementResources,replacementUi,out/"warning-new-device.png"),
    "Retained frame borrowed old device/map resources");
  Check(replacement.ValidateDebugMessages(),"Replacement device diagnostics");
}
}
int main(){try{
  Check(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)),"COM");
  const auto out=std::filesystem::current_path()/"render-frame-review";std::filesystem::create_directories(out);
  Storage();Win32Window window;Renderer renderer;
  Check(window.Create(GetModuleHandleW(nullptr),960,600,L"Owned render frame tests",false),"Window");
  Check(renderer.Initialize(window.GetHandle(),960,600),"Renderer");
  for(auto cls:{ClassId::Warrior,ClassId::Mage,ClassId::Scout,ClassId::Priest})
    for(auto sex:{Sex::Male,Sex::Female})Retain(renderer,out,cls,sex,sex==Sex::Female);
  EffectsLifetime(renderer,out);Lifecycle(renderer,out);Check(renderer.ValidateDebugMessages(),"Native rendering diagnostics");
  std::cout<<"PASS: independently owned render frames, exact retained pixels, captured language, reusable allocation-free publication and resize lifetime.\n";
}catch(const std::exception& e){probe::enabled=false;std::cerr<<e.what()<<'\n';return 1;}}
