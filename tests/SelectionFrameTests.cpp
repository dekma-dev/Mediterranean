#include "game/SelectionFrame.h"
#include "game/Game.h"
#include "game/RenderFrame.h"
#include "engine/Renderer.h"
#include "platform/Win32Window.h"
#include <cstdlib>
#include <malloc.h>
#include <new>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <limits>
#include <chrono>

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
using Selection=ui::CharacterSelection;using Frame=ui::SelectionFrame;using Control=Selection::Control;
using Image=std::vector<char>;
void Check(bool value,const char* why){if(!value)throw std::runtime_error(why);}
struct Driver {
  Input input;Input::Frame frame;
  Driver(){frame.focused=true;frame.width=960;frame.height=600;frame.nativeText=true;input.Update(frame);}
  void Step(Selection& s,float dt=1.f/60){input.Update(frame);s.Update(dt,input);frame.text.clear();}
  void Point(float x,float y){const ui::Layout layout(float(frame.width),float(frame.height));frame.client={LONG(layout.x+x*layout.scale),LONG(layout.y+y*layout.scale)};}
  void Click(Selection& s,Control c){const auto r=Selection::Bounds(c);Point(r.x+r.w/2,r.y+r.h/2);frame.down[VK_LBUTTON]=true;Step(s);frame.down[VK_LBUTTON]=false;Step(s);}
  void Key(Selection& s,int key){frame.down[key]=true;Step(s);frame.down[key]=false;Step(s);}
  void Identity(Selection& s){Step(s);Click(s,Control::Create);Click(s,Control::Next);Check(s.Screen()==Selection::Page::Customize,"Identity page");frame.text=u8"Мирослав";Step(s);Check(s.DraftName()==u8"Мирослав","Unicode draft");}
};
Image Draw(const Frame& frame,Renderer& renderer,ui::SelectionLayout& result,const std::filesystem::path& file){
  renderer.SetBodyLodEnabled(true);
  Check(renderer.BeginFrame(),"Begin frame");Check(frame.Draw(renderer,result),"Draw selection packet");
  Check(renderer.Capture(file.wstring()) && renderer.EndFrame(false),"Capture selection");
  std::ifstream input(file,std::ios::binary);Image bytes{std::istreambuf_iterator<char>(input),{}};
  Check(bytes.size()>1000,"Empty image");return bytes;
}
void Values(const Selection& s,const Frame& f){
  Check(f.Ready() && f.Screen()==s.Screen() && f.Hero().Class()==s.Hero().Class() && f.DraftName()==s.DraftName(),"Wrong captured identity");
  Check(f.Hero().Nickname()==s.Hero().Nickname() && f.Hero().MaxHealth()==s.Hero().MaxHealth() && f.Hero().DamageReduction()==s.Hero().DamageReduction(),"Wrong evaluated hero");
  for(int i=0;i<int(rpg::spells.size());++i){
    Check(f.Hero().Spell(i).contact==s.Hero().Spell(i).contact && f.Hero().AbilityCooldown(i)==s.Hero().AbilityCooldown(i),"Wrong evaluated spell");
    Check(f.InspectArt(i).windup==s.InspectArt(i).windup,"Wrong art timing");
  }
  for(int i=0;i<=int(Control::None);++i){const auto c=Control(i);Check(f.Enabled(c)==s.Enabled(c) && f.Highlight(c)==s.Highlight(c) && f.Pressed(c)==s.Pressed(c),"Wrong control state");}
  Check(f.ProfileCount()==s.ProfileCount(),"Wrong roster count");
  for(int i=0;i<s.ProfileCount();++i)Check(f.SavedProfile(i).name==s.SavedProfile(i).name && f.SavedProfile(i).school==s.SavedProfile(i).school,"Wrong roster row");
}
void Feedback(Renderer& renderer,const std::filesystem::path& out){
  auto s=std::make_unique<Selection>();s->Open(out/"feedback"/"draft.save");Driver d;d.Identity(*s);
  Frame f;ui::SelectionLayout layout;
  const auto publish=[&]{f.Capture(*s);Values(*s,f);Draw(f,renderer,layout,out/"name.png");Check(layout.measured,"Name measurement absent");};
  publish();const auto first=layout;
  Check(s->ApplyLayout(layout) && !s->ApplyLayout(layout),"Layout must apply exactly once");
  // Use the actual font's measured advances, then click the Unicode boundary.
  const auto r=Selection::Bounds(Control::Name);d.Point(r.x+10+layout.advances[2],r.y+20);
  d.frame.down[VK_LBUTTON]=true;d.Step(*s);Check(s->NameSelection().caret==2,"Published Unicode glyph advances not used by picking");
  d.frame.down[VK_LBUTTON]=false;d.Step(*s);Check(!s->ApplyLayout(first),"Old update feedback accepted");
  publish();auto bad=layout;bad.width+=1;Check(!s->ApplyLayout(bad),"Wrong viewport accepted");
  bad=layout;bad.name+="x";Check(!s->ApplyLayout(bad),"Wrong name accepted");
  bad=layout;bad.advances[1]=std::numeric_limits<float>::quiet_NaN();Check(!s->ApplyLayout(bad),"NaN measurement accepted");
  bad=layout;bad.advances[2]=-1;Check(!s->ApplyLayout(bad),"Negative advances accepted");
  bad=layout;bad.advances[3]=0;Check(!s->ApplyLayout(bad),"Reversed advances accepted");
  bad=layout;for(std::size_t i=1;i<bad.advances.size();++i)bad.advances[i]=float(i)*1000;Check(!s->ApplyLayout(bad),"Unbounded advances accepted");
  Check(s->ApplyLayout(layout),"Rejected measurement poisoned the valid result");
  publish();const auto older=layout;Frame newer;newer.Capture(*s);Check(!s->ApplyLayout(older),"Out-of-order publication accepted");
  Draw(newer,renderer,layout,out/"name-newer.png");Check(s->ApplyLayout(layout),"Latest publication rejected");
  publish();Selection copy=*s;Check(!copy.ApplyLayout(layout),"Feedback crossed a copied session");
  Selection assigned;assigned=*s;Check(!assigned.ApplyLayout(layout),"Feedback crossed assigned session");
  Selection moved=std::move(copy);Check(!moved.ApplyLayout(layout),"Feedback crossed moved session");
  s->CancelGesture();Check(!s->ApplyLayout(layout),"Cancelled gesture accepted stale layout");
  publish();d.frame.text=u8"Ж";d.Step(*s);Check(!s->ApplyLayout(layout),"Edited name accepted stale layout");
  publish();d.Click(*s,Control::Back);Check(!s->ApplyLayout(layout),"Changed page accepted stale layout");
  d.Click(*s,Control::Next);publish();d.frame.width=1280;d.frame.height=720;d.Step(*s);
  Check(!s->ApplyLayout(layout),"Resized viewport accepted stale layout");
  // Until a new layout arrives, never pick with the old viewport's metrics.
  d.Point(r.x+11,r.y+20);d.frame.down[VK_LBUTTON]=true;d.Step(*s);
  Check(s->NameSelection().caret==rpg::NameLength(s->DraftName()),"Resize retained stale metrics");
  d.frame.down[VK_LBUTTON]=false;d.Step(*s);d.frame.width=960;d.frame.height=600;d.Step(*s);
  publish();s->SuspendPreview();Check(!s->ApplyLayout(layout),"Suspended preview accepted old feedback");
  publish();s->Refresh();Check(!s->ApplyLayout(layout),"Refresh accepted old feedback");
  publish();s->Open(out/"replacement"/"draft.save");Check(!s->ApplyLayout(layout),"Replacement accepted old feedback");
  ui::SelectionLayout inactive=layout;Check(!f.Draw(renderer,inactive) && !inactive.measured && !inactive.publication,"Inactive draw left reusable output valid");
}
void Storage(const std::filesystem::path& out){
  Selection s;s.Open(out/"storage"/"draft.save",rpg::ClassId::Mage);Driver d;d.Identity(s);
  Frame frame;frame.Capture(s);const auto save=s.Hero().Save(),name=s.DraftName();const auto poseTime=s.Time();
  probe::allocations=0;const auto start=std::chrono::steady_clock::now();probe::enabled=true;
  for(int i=0;i<10000;++i)frame.Capture(s);
  probe::enabled=false;const double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/10000;
  Check(probe::allocations==0,"Warmed selection capture allocates");
  Check(save==s.Hero().Save() && name==s.DraftName() && poseTime==s.Time(),"Capture mutates the hero or preview clock");
  std::cout<<"SelectionFrame bytes="<<sizeof(Frame)<<" warmed captures=10000 allocations="<<probe::allocations<<" mean_us="<<us<<'\n';
  const auto folder=out/"full-roster";std::filesystem::create_directories(folder);
  rpg::Simulation hero;hero.CreateCharacter(rpg::ClassId::Mage,"Long Character Name");
  for(int i=1;i<=Selection::maxProfiles;++i)std::ofstream(folder/("draft-character-"+std::to_string(i)+".save"),std::ios::binary)<<hero.Save();
  s.Open(folder/"draft.save");frame.Capture(s);Check(frame.ProfileCount()==Selection::maxProfiles,"Full roster fixture");
  probe::allocations=0;probe::enabled=true;for(int i=0;i<10000;++i)frame.Capture(s);probe::enabled=false;
  Check(probe::allocations==0,"Warmed full-roster publications allocate strings");
  std::cout<<"Full-roster captures=10000 rows="<<frame.ProfileCount()<<" allocations="<<probe::allocations<<'\n';
}
void Retain(Renderer& renderer,const std::filesystem::path& out,rpg::ClassId school,rpg::Sex sex){
  auto s=std::make_unique<Selection>();s->Open(out/"preview"/"draft.save",school);Driver d;d.Identity(*s);
  if(sex==rpg::Sex::Female)d.Click(*s,Control::Female);
  const auto prefix=std::to_string(int(school))+"-"+std::to_string(int(sex));
  std::array<std::unique_ptr<Frame>,5> frames;std::array<Image,5> images;ui::SelectionLayout result;
  const auto take=[&](int index){frames[index]=std::make_unique<Frame>();frames[index]->Capture(*s);Values(*s,*frames[index]);images[index]=Draw(*frames[index],renderer,result,out/(prefix+"-"+std::to_string(index)+"-before.png"));};
  localization::language=localization::Language::Russian;take(0);
  d.Click(*s,Control::Back);d.Click(*s,Control::Arts);d.Click(*s,Control::Art1);d.Step(*s,.025f);take(1);
  bool release=false,contact=false;
  for(int i=0;i<200 && !contact;++i){
    d.Step(*s,.025f);
    if(!release && s->PreviewTiming().progress>=s->PreviewTiming().release){take(2);release=true;}
    if(s->PreviewContactCount()>0){d.Step(*s,.05f);Check(s->PreviewEffectCount()>0,"Missing actual preview contact effects");take(3);contact=true;}
  }
  Check(release && contact,"Missing release/contact phase");
  // Mid-dissolve displays the outgoing hero while the incoming class is live.
  d.Click(*s,Control(int(Control::Class0)+(int(school)+1)%int(rpg::ClassId::Count)));take(4);
  for(int i=0;i<180;++i)d.Step(*s,.05f);
  s->Open(out/"another"/"replacement.save");s.reset();localization::language=localization::Language::English;
  for(int i=0;i<5;++i)Check(images[i]==Draw(*frames[i],renderer,result,out/(prefix+"-"+std::to_string(i)+"-retained.png")),"Retained creation/cast/dissolve changed after session destruction");
  Check(localization::Current()==localization::Language::English,"Retained draw changed current language");
}
void Lifecycle(Renderer& renderer,const std::filesystem::path& out){
  auto game=std::make_unique<Game>();Frame retained;presentation::RenderFrame world;
  Check(!game->CaptureSelectionFrame(retained) && !retained.Ready(),"Unopened selection published");
  game->Initialize();Check(!game->CaptureSelectionFrame(retained),"World published as selection");
  const auto file=out/"saved"/"hero.save";std::filesystem::create_directories(file.parent_path());
  rpg::Simulation hero;hero.CreateCharacter(rpg::ClassId::Warrior,u8"Хранитель");std::ofstream(file,std::ios::binary)<<hero.Save();
  game->ChooseCharacter(file);Input input;Input::Frame inputFrame;inputFrame.width=960;inputFrame.height=600;inputFrame.focused=true;input.Update(inputFrame);game->Update(.025,input,0);
  Check(game->CaptureSelectionFrame(retained) && !game->CaptureRenderFrame(world),"Wrong session publication");
  Check(retained.ProfileCount()==1 && retained.SavedProfile(0).name==u8"Хранитель","Saved roster not captured");
  ui::SelectionLayout result;const auto before=Draw(retained,renderer,result,out/"roster-before.png");
  Check(!result.measured,"Roster reused name feedback");
  game->Initialize();game.reset();Check(before==Draw(retained,renderer,result,out/"roster-destroyed.png"),"Roster borrowed session state");
  renderer.Resize(1280,720);Draw(retained,renderer,result,out/"roster-resized.png");renderer.Resize(960,600);
  Check(before==Draw(retained,renderer,result,out/"roster-restored.png"),"Retained roster failed resize round-trip");
  Win32Window replacementWindow;Renderer replacement;
  Check(replacementWindow.Create(GetModuleHandleW(nullptr),960,600,L"Selection replacement device",false) && replacement.Initialize(replacementWindow.GetHandle(),960,600),"Replacement device");
  Check(before==Draw(retained,replacement,result,out/"roster-new-device.png"),"Roster borrowed original device");
  Check(replacement.ValidateDebugMessages(),"Replacement diagnostics");
}
}
int main(){try{
  Check(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)),"COM");
  const auto out=std::filesystem::current_path()/"selection-frame-review";std::filesystem::create_directories(out);
  Storage(out);Win32Window window;Renderer renderer;
  Check(window.Create(GetModuleHandleW(nullptr),960,600,L"Owned selection frame tests",false) && renderer.Initialize(window.GetHandle(),960,600),"Native renderer");
  Feedback(renderer,out);
  for(auto school:{rpg::ClassId::Warrior,rpg::ClassId::Mage,rpg::ClassId::Scout,rpg::ClassId::Priest})
    for(auto sex:{rpg::Sex::Male,rpg::Sex::Female})Retain(renderer,out,school,sex);
  Lifecycle(renderer,out);Check(renderer.ValidateDebugMessages(),"Native diagnostics");
  std::cout<<"PASS: owned creation/roster/preview packets, retained cast and dissolve pixels, glyph feedback cancellation, source/device lifetime and allocation-free warmed capture.\n";
}catch(const std::exception& e){probe::enabled=false;std::cerr<<e.what()<<'\n';return 1;}}
