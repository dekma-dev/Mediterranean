#include "game/Game.h"
#include "game/Localization.h"
#include "game/CombatHud.h"
#include "game/CombatText.h"
#include "game/ClassEffects.h"
#include "engine/Renderer.h"
#include "platform/Win32Window.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
void Check(bool value,const char* message) { if(!value) throw std::runtime_error(message); }
void DensityChecks(Renderer& renderer) {
 for(auto size:{std::pair<int,int>{960,600},{1280,720},{1920,1080},{2560,1080},{2560,1440},{3840,2160}}) for(int percent:{80,100,120}) {
  Check(renderer.Resize(size.first,size.second),"Density resize");
  const ui::Layout layout(float(size.first),float(size.second));
  const auto geometry=ui::ActionHudLayout::At(float(size.first),float(size.second),percent);
  const auto bars=geometry.bars;
  const float pixels=54*bars.scale*layout.scale;
  Check(pixels>=32 && pixels<=130,"Action buttons became unreadable or unbounded");
  if(size.second==1080 && percent==100) Check(pixels>=80 && pixels<=82,"Full HD defaults must provide visibly larger 81-pixel controls");
  Check(std::abs(bars.X(640)-640)<.001f && std::abs(bars.Y(710)-710)<.001f,"Bottom-center action anchor drifted");
  Check(bars.X(328)>220 && bars.X(952)<1034 && bars.Y(592)>565 && bars.Y(710)<=710,"Dock escaped its reserved space");
  Check(geometry.casts.Y(590)<bars.Y(592) && geometry.casts.X(805)<786,"Cast stack overlaps dock or target cast");
  rpg::Simulation state;ui::Interface hud;const auto save=state.Save();
  hud.SetActionBarPercent(percent);
  for(int slot=0;slot<20;++slot)hud.AssignHotbar(0,slot,state.Class());
  const auto render=[&]{renderer.BeginFrame();hud.Render(renderer,state,0,false);Check(renderer.EndFrame(false),"Density frame");};
  const auto pointer=[&](int slot,bool press,bool held,bool release,bool right=false) {
   const float x=bars.X(377+(slot%10)*58.f),y=bars.Y(slot<10?678.f:622.f);
   return hud.Pointer(layout.x+x*layout.scale,layout.y+y*layout.scale,float(size.first),float(size.second),press,right,held,release);
  };
  render();
  for(int slot=0;slot<20;++slot) {
   pointer(slot,false,false,false,true);
   Check(hud.HotbarSpell(slot,state.Class())==-1,"Compact hotbar hit missed its own slot");
   if(slot<19)Check(hud.HotbarSpell(slot+1,state.Class())==0,"Compact picking cleared a neighbour");
  }
  hud.AssignHotbar(0,0,state.Class());render();
  pointer(0,true,true,false);pointer(19,false,true,false);pointer(19,false,false,true);
  Check(hud.HotbarSpell(0,state.Class())==-1 && hud.HotbarSpell(19,state.Class())==0,"Compact cross-row drag missed");
  render();pointer(19,true,true,false);
  hud.Pointer(layout.x+640*layout.scale,layout.y+350*layout.scale,float(size.first),float(size.second),false,false,true,false);
  hud.Pointer(layout.x+640*layout.scale,layout.y+350*layout.scale,float(size.first),float(size.second),false,false,false,true);
  Check(hud.HotbarSpell(19,state.Class())==-1,"Compact drag into the world did not unbind");
  hud.AssignHotbar(0,0,state.Class());render();pointer(0,true,true,false);
  for(bool release:{false,true})hud.Pointer(layout.x+bars.X(406)*layout.scale,layout.y+bars.Y(678)*layout.scale,
    float(size.first),float(size.second),false,false,!release,release);
  Check(hud.HotbarSpell(0,state.Class())==0 && hud.PointerOverUi(),"Dropping between slots removed an ability or exposed world input");
  const auto map=ui::HudTransform::At(float(size.first),float(size.second),1280,0);
  const auto event=hud.Pointer(layout.x+map.X(1170)*layout.scale,layout.y+map.Y(94)*layout.scale,float(size.first),float(size.second),true,false);
  Check(event.action==ui::Action::Map,"Compact minimap hit is detached from the artwork");
  hud.AssignHotbar(0,0,state.Class());render();pointer(0,true,true,false);
  hud.Pointer(600,650,float(size.first+1),float(size.second),false,false,false,true);
  Check(!hud.Dragging() && hud.HotbarSpell(0,state.Class())==0,"Resize removed a spell using stale density bounds");
  render();pointer(0,true,true,false);pointer(19,false,true,false);
  Check(hud.Dragging(),"Scale-change fixture must begin a real drag");
  hud.SetActionBarPercent(percent==120?80:120);
  pointer(19,false,false,true);
  Check(!hud.Dragging() && hud.HotbarSpell(0,state.Class())==0 && hud.HotbarSpell(19,state.Class())==-1,"Changing dock size completed a stale drag");
  Check(state.Save()==save,"Layout or binding edits changed gameplay");
 }
 Check(renderer.Resize(1920,1080),"Restore density renderer");
}
void ActionSettingsChecks(Renderer& renderer,const std::filesystem::path& output) {
 const auto folder=output/("action-settings-"+std::to_string(GetTickCount64()));
 std::filesystem::create_directories(folder);
 const auto file=folder/"patrol.save",settings=folder/"patrol.save.hotbars";
 const auto write=[](const auto& path,const std::string& text){std::ofstream stream(path,std::ios::binary);stream<<text;stream.close();Check(bool(stream),"Settings fixture write");};
 const auto read=[](const auto& path){std::ifstream stream(path,std::ios::binary);return std::string(std::istreambuf_iterator<char>(stream),{});};
 rpg::Simulation hero;const auto original=hero.Save();write(file,original);
 ui::Interface bindings;bindings.SetActionBarPercent(80);bindings.MoveHotbar(0,19,hero.Class());write(settings,bindings.SaveHotbars());
 const auto enter=[&](Game& game,Input& input,Input::Frame& frame) {
   game.Initialize();game.ChooseCharacter(file);frame.focused=true;frame.width=1920;frame.height=1080;
   input.Update(frame);game.Update(.01,input,0);
   frame.down[VK_RETURN]=true;input.Update(frame);game.Update(.01,input,0);
   frame.down[VK_RETURN]=false;input.Update(frame);game.Update(.01,input,0);
   input.Update(frame);game.Update(.01,input,0);Check(!game.ChoosingCharacter(),"Settings fixture did not enter the saved hero");
   game.OpenPanel(ui::Panel::Menu);
 };
 const auto render=[&](Game& game){renderer.BeginFrame();game.Render(renderer);Check(renderer.EndFrame(false),"Settings menu render");};
 const auto plus=[&](Game& game,Input& input,Input::Frame& frame) {
   render(game);frame.client=frame.screen={1150,815}; // 767,543 on the 1280x720 canvas.
   frame.down[VK_LBUTTON]=true;input.Update(frame);game.Update(.01,input,0);
   frame.down[VK_LBUTTON]=false;input.Update(frame);game.Update(.01,input,0);
 };
 Game first;Input input;Input::Frame frame;enter(first,input,frame);plus(first,input,frame);
 ui::Interface loaded;Check(loaded.LoadHotbars(read(settings)) && loaded.ActionBarPercent()==90 && loaded.HotbarSpell(19,hero.Class())==0,"Menu resize did not persist immediately with the existing bindings");
 Game restarted;Input next;Input::Frame nextFrame;enter(restarted,next,nextFrame);plus(restarted,next,nextFrame);
 Check(loaded.LoadHotbars(read(settings)) && loaded.ActionBarPercent()==100,"Restart did not restore action size");
 loaded.SetActionBarPercent(120);const auto external=loaded.SaveHotbars();write(settings,external);
 plus(first,input,frame);Check(read(settings)==external,"A stale settings writer replaced an external change");
 Check(read(file)==original,"Changing HUD size wrote character progress");
 renderer.BeginFrame();first.Render(renderer);
 Check(renderer.Capture((output/"settings-conflict.png").wstring()) && renderer.EndFrame(false),"Settings conflict capture");
 // Render the same world at the endpoints, including Russian settings and
 // a tooltip over the enlarged modifier row. Only bounded PNGs are produced.
 restarted.OpenPanel(ui::Panel::None);
 for(int percent:{80,100,120}) {
   ui::Interface hud;hud.SetActionBarPercent(percent);
   renderer.BeginFrame();restarted.Render(renderer,false);hud.Render(renderer,restarted.State(),0,false);
   Check(renderer.Capture((output/("action-size-"+std::to_string(percent)+".png")).wstring()) && renderer.EndFrame(false),"Action size world capture");
   if(percent==120) {
     const auto bars=ui::ActionHudLayout::At(1920,1080,percent).bars;
     hud.Pointer(bars.X(377)*1.5f,bars.Y(622)*1.5f,1920,1080,false,false);
     for(int n=1;n<=10;++n){renderer.BeginFrame();restarted.Render(renderer,false);hud.Render(renderer,restarted.State(),n*.05f,false);
       if(n==10)Check(renderer.Capture((output/"action-tooltip-120.png").wstring()),"Enlarged tooltip capture");Check(renderer.EndFrame(false),"Tooltip frame");}
   }
 }
}
void CombatTextChecks() {
  ui::WorldPlates plates;
  plates.Add({42,744,303,144,32,1,4});plates.Arrange();
  const auto original=plates.rows[0];
  ui::CombatTextLayout numbers;
  const auto healingBox=numbers.Place({679,290,43,23},plates);
  const auto block=numbers.Place({600,320,154,21},plates);
  const auto clear=numbers.Place({435,280,38,19},plates);
  Check(healingBox.y>=original.y+original.height && block.y>=healingBox.y+healingBox.h &&
    clear.x==435 && clear.y==280,"Combat text overlapped a health plate or another result");
  Check(original.x==plates.rows[0].x && original.y==plates.rows[0].y,"Combat results moved a clickable nameplate");
  plates.Reserve(470,500,310,50);
  const auto low=numbers.Place({620,492,60,21},plates);
  Check(low.y+low.h<=500,"Combat result overlapped a cast");
  for(int n=0;n<40;++n) numbers.Place({700,300,65,21},plates);
  Check(numbers.count==numbers.labels.size(),"Dense combat exceeded its label budget");
  rpg::CombatFeedback feedback{{1,2},rpg::FeedbackKind::Damage,72,.3f,9};
  const auto before=ui::ReadCombatText(feedback);
  std::vector<rpg::CombatFeedback> rows{feedback,feedback};rows[0].sequence=8;
  rows.erase(rows.begin());const auto after=ui::ReadCombatText(rows[0]);
  Check(before.x==after.x && before.y==after.y && before.opacity==after.opacity,"Expiring a neighbour moved an existing combat number");
  Check(before.text=="72" && before.opacity==1,"Combat text changed accepted damage or lost its readable hold");
  feedback.age=0;Check(ui::ReadCombatText(feedback).opacity==0,"Combat number must start without an opaque pop");
  feedback.age=1.49f;Check(ui::ReadCombatText(feedback).opacity<.01f,"Combat number vanished without a tail fade");
  feedback.age=1.5f;Check(ui::ReadCombatText(feedback).opacity==0,"Expired combat number remained visible");
  for(float hz:{30.f,60.f,144.f}) {
    feedback.age=0;for(int i=0;i<int(hz);++i)feedback.age+=1/hz;
    const auto view=ui::ReadCombatText(feedback);
    Check(std::abs(view.y-(-14-72*(1-std::exp(-1.3f))))<.001f,"Combat number motion depends on frame rate");
  }
  feedback.age=.3f;feedback.kind=rpg::FeedbackKind::Hurt;const auto hurt=ui::ReadCombatText(feedback);
  feedback.kind=rpg::FeedbackKind::Heal;const auto heal=ui::ReadCombatText(feedback);
  Check(hurt.text=="-72" && heal.text=="+72" && hurt.x<before.x && heal.x>before.x,"Incoming damage and healing share the outgoing number channel");
  rpg::Simulation state;state.CreateCharacter(rpg::ClassId::Mage,"Feedback");
  for(auto& actor:const_cast<std::vector<rpg::Enemy>&>(state.Enemies())){actor.position=actor.home={state.Player().x,state.Player().z+1.8f};actor.attackCooldown=100;}
  rpg::Command command;command.selectActor=100;command.ability=0;
  state.Update(.01f,command);bool hit=false;
  for(int n=0;n<300 && !hit;++n){state.Update(.01f,{});for(const auto& entry:state.Feedback())if(entry.kind==rpg::FeedbackKind::Damage){hit=true;Check(entry.sequence>0,"Actual accepted hit did not receive stable presentation identity");}}
  Check(hit,"Combat number integration fixture never hit its target");
}
void AbilityFeedbackChecks(Renderer* renderer=nullptr,const std::filesystem::path& output={}) {
 for(auto id:{rpg::ClassId::Warrior,rpg::ClassId::Mage,rpg::ClassId::Scout,rpg::ClassId::Priest})for(int hz:{30,60,144}) {
  rpg::Simulation state;state.CreateCharacter(id,"Spell feedback");ui::Interface hud;
  auto& enemy=const_cast<rpg::Enemy&>(state.Enemies()[0]);enemy.position=enemy.home={state.Player().x,state.Player().z+1.8f};
  enemy.attackCooldown=100;enemy.health=1000;
  hud.UpdateCombatFeedback(.001f,state);Check(hud.AbilitySignals().Ready(0)==0,"Loading a ready ability flashes every icon");
  rpg::Command cast;cast.selectActor=enemy.id;cast.ability=0;state.Update(.001f,cast);hud.UpdateCombatFeedback(.001f,state);
  Check(state.Attacking() && hud.AbilitySignals().Used(0)>0,"Accepted cast has no icon receipt");
  bool returned=false;
  for(int n=0;n<hz*6 && !returned;++n){state.Update(1.f/hz,{});hud.UpdateCombatFeedback(1.f/hz,state);returned=hud.AbilitySignals().Ready(0)>0;}
  Check(returned && state.Cooldown(0)==0 && hud.AbilitySignals().Ready(1)==0,"Cooldown return missing or attached to another ability");
  for(int n=0;n<int(.14f*hz);++n){state.Update(1.f/hz,{});hud.UpdateCombatFeedback(1.f/hz,state);}
  const float pulse=hud.AbilitySignals().Ready(0);hud.MoveHotbar(0,9,id);
  Check(hud.HotbarSpell(9,id)==0 && hud.AbilitySignals().Ready(hud.HotbarSpell(9,id))==pulse,"Moving a spell detached its feedback");
  if(renderer && hz==60) {
    const auto save=state.Save();renderer->BeginFrame();hud.Render(*renderer,state,3,false);
    Check(renderer->Capture((output/("cooldown-return-"+std::to_string(int(id))+".png")).wstring()) && renderer->EndFrame(false),"Cooldown receipt capture");
    renderer->BeginFrame();hud.Render(*renderer,state,3,false);Check(renderer->EndFrame(false) && pulse==hud.AbilitySignals().Ready(0) && save==state.Save(),"Rendering advanced ability feedback or gameplay");
  }
  for(int n=0;n<hz;++n){state.Update(1.f/hz,{});hud.UpdateCombatFeedback(1.f/hz,state);}
  Check(hud.AbilitySignals().Ready(0)==0 && hud.AbilitySignals().Used(0)==0,"Ability receipt did not expire");
  hud.ResetCombatFeedback();hud.UpdateCombatFeedback(.001f,state);Check(hud.AbilitySignals().Ready(0)==0,"Reset replayed a cooldown return");
 }
 rpg::Simulation rejected;rejected.CreateCharacter(rpg::ClassId::Mage,"Rejected");ui::AbilityFeedback view;
 rejected.Update(.01f,{});view.Update(.01f,rejected);rpg::Command miss;miss.ability=0;
 rejected.Update(.01f,miss);view.Update(.01f,rejected);Check(view.Used(0)==0,"Rejected cast illuminated its icon");
 view.Update(NAN,rejected);Check(view.Ready(0)==0 && view.Used(0)==0,"Invalid clock retained receipts");
}
void PlateChecks() {
 ui::WorldPlates plates;
 // A dense pull, deliberately submitted in reverse importance/order.
 for(unsigned id=40;id>0;--id) plates.Add({id,640,300,144,53,float(id),id==40?4:2});
 plates.Arrange();
 Check(plates.count==24 && plates.rows[0].id==40 && plates.rows[0].visible,"Selection must survive the bounded crowd budget");
 unsigned visible=0;
 for(std::size_t i=0;i<plates.count;++i) if(plates.rows[i].visible) {
  ++visible;const auto& row=plates.rows[i];
  Check(std::abs(row.y+row.height-row.anchorY)<=64,"Labels must remain attached to their actor");
  for(std::size_t j=0;j<i;++j) if(plates.rows[j].visible)
   Check(!ui::WorldPlates::Overlaps(row,plates.rows[j]),"Crowded labels must not obscure each other's health/casts");
 }
 Check(visible>=2 && visible<plates.count,"Crowded labels must make bounded room, then cull rather than overlap");
 ui::WorldPlates reordered;
 for(unsigned id=1;id<=40;++id) reordered.Add({id,640,300,144,53,float(id),id==40?4:2});
 reordered.Arrange();
 for(std::size_t i=0;i<plates.count;++i)
  Check(reordered.rows[i].id==plates.rows[i].id && reordered.rows[i].y==plates.rows[i].y && reordered.rows[i].visible==plates.rows[i].visible,
    "Roster order must not change nameplate identity or layout");
 ui::WorldPlates edges;
 edges.Add({1,2,15,144,32,1,4});edges.Add({2,1279,550,144,53,2,2});edges.Arrange();
 for(std::size_t i=0;i<edges.count;++i) {
  const auto& row=edges.rows[i];Check(row.visible && row.x>=4 && row.x+row.width<=1276 && row.y>=8 && row.y+row.height<=578,"Screen-edge labels must remain readable");
 }
 ui::WorldPlates warnings;
 warnings.Reserve(438,24,340,132);warnings.Add({1,640,174,144,53,2,4});warnings.Arrange();
 Check(warnings.rows[0].visible && !ui::WorldPlates::Overlaps(warnings.rows[0],warnings.reserved[0]),"World casts must not show through the incoming-attack board");
}
void CastChecks() {
 for(auto id:{rpg::ClassId::Warrior,rpg::ClassId::Mage,rpg::ClassId::Scout}) for(float hz:{30.f,60.f,144.f}) {
  rpg::Simulation state;Check(state.CreateCharacter(id,"Dawnwatch"),"Cast review character");
  for(auto& actor:const_cast<std::vector<rpg::Enemy>&>(state.Enemies())) {
   actor.position=actor.home={state.Player().x,state.Player().z+1.8f};actor.attackCooldown=10;
  }
  rpg::Command command;command.selectActor=100;command.ability=1;state.Update(.001f,command);
  Check(state.Attacking(),"Accepted class heavy attack fixture");
  const auto first=ui::ReadPlayerCast(state);
  Check((first.ability==1)==(id!=rpg::ClassId::Warrior),"Melee swings must not masquerade as spell casts");
  float previous=-1;bool sawRelease=false;
  for(int i=0;i<int(hz*3);++i) {
   const auto cast=ui::ReadPlayerCast(state);
   if(cast.ability>=0) {
    Check(cast.remaining>0 && cast.progress>=previous && cast.progress<1,"Preparation must advance monotonically on the accepted clock");
    previous=cast.progress;
   }
   if(state.Attacking() && state.AttackSeconds()>=combat::StrokeStart(state.HeavyAttack())) {
    sawRelease=true;Check(cast.ability==-1,"Released projectiles and recovery must not keep showing a false cast");
   }
   state.Update(1/hz,{});
  }
  Check(sawRelease && ui::ReadPlayerCast(state).ability==-1,"Cast must finish at every tested refresh rate");
  command.ability=1;state.Update(.001f,command);state.StopMovement();
  Check(ui::ReadPlayerCast(state).ability==-1,"Cancelled attacks must leave no stale cast meter");
 }
 rpg::Simulation engineer;Check(engineer.CreateCharacter(rpg::ClassId::Engineer,"Dawnwatch"),"Ward cast fixture");
 rpg::Command ward;ward.ability=3;engineer.Update(.01f,ward);
 Check(engineer.CastingRecovery() && ui::ReadPlayerCast(engineer).ability==3,"Real defensive casts must retain their own clock");
 engineer.StopMovement();Check(ui::ReadPlayerCast(engineer).ability==-1,"Cancelled recovery must disappear");
 rpg::Simulation mage;Check(mage.CreateCharacter(rpg::ClassId::Mage,"Dawnwatch"),"Instant ward fixture");
 mage.Update(.01f,ward);
 Check(mage.Barrier()>0 && ui::ReadPlayerCast(mage).ability==-1,"An instant mage ward must not acquire a fabricated preparation time");
}
void CastReceiptChecks() {
 for(auto id:{rpg::ClassId::Mage,rpg::ClassId::Scout,rpg::ClassId::Priest})for(float hz:{30.f,60.f,144.f}) {
  rpg::Simulation state;state.CreateCharacter(id,"Tester");
  for(auto& actor:const_cast<std::vector<rpg::Enemy>&>(state.Enemies())) {
   actor.position=actor.home={state.Player().x,state.Player().z+1.8f};actor.attackCooldown=100;
  }
  ui::CastReceipt receipt;rpg::Command attack;attack.selectActor=100;attack.ability=1;
  state.Update(.001f,attack);receipt.Update(.001f,state);
  Check(receipt.pending==1 && receipt.Opacity()==0,"Preparation must not show a release receipt");
  bool emitted=false;
  for(int n=0;n<int(hz*4) && !emitted;++n){state.Update(1/hz,{});receipt.Update(1/hz,state);emitted=receipt.ability==1;}
  Check(emitted && !receipt.interrupted && receipt.Opacity()>0,"Real projectile release lost its receipt");
  // Cancelling follow-through cannot retroactively label a successful cast interrupted.
  state.StopMovement();receipt.Update(.001f,state);
  Check(!receipt.interrupted,"Post-release movement changed a successful cast into an interruption");
  for(int n=0;n<int(hz*5);++n){state.Update(1/hz,{});receipt.Update(1/hz,state);}
  Check(receipt.Opacity()==0 && receipt.ability<0,"Release receipt never expired");
  state.Update(.001f,attack);receipt.Update(.001f,state);Check(receipt.pending==1,"Interruption fixture failed");
  state.StopMovement();receipt.Update(.001f,state);
  Check(receipt.interrupted && receipt.ability==1 && receipt.Opacity()>0,"Interrupted preparation vanished without feedback");
  state.Update(1/hz,{});receipt.Update(1/hz,state);
  Check(receipt.interrupted,"Subsequent quiet frame rewrote interruption");
  receipt.Reset();Check(receipt.Opacity()==0 && receipt.pending<0,"Load/reset retained a cast receipt");
 }
 rpg::Simulation mage;mage.CreateCharacter(rpg::ClassId::Mage,"Tester");ui::CastReceipt receipt;
 rpg::Command ward;ward.ability=3;mage.Update(.01f,ward);receipt.Update(.01f,mage);
 Check(receipt.Opacity()==0,"Instant protection pretended to finish a cast");
}
void TargetReceiptChecks(Renderer& renderer,const std::filesystem::path& output) {
 using R=ui::TargetCastReceipt::Result;
 for(int mode=0;mode<5;++mode)for(float hz:{30.f,60.f,144.f}) {
  auto game=std::make_unique<Game>();game->Initialize();
  auto& state=const_cast<rpg::Simulation&>(game->State());
  auto& actors=const_cast<std::vector<rpg::Enemy>&>(state.Enemies());
  for(auto& actor:actors){actor.health=0;actor.windup=0;}
  auto& target=actors[0];target.health=target.MaxHealth();target.position=target.home={state.Player().x,state.Player().z+1.8f};
  target.state=rpg::EnemyState::Pursuing;target.attackCooldown=100;
  rpg::Command select;select.selectActor=target.id;game->ExecuteCommand(select,.001f);
  if(mode==4){target.kind=rpg::EnemyKind::Captain;target.rank=2;target.bossAttack=1;target.health=target.MaxHealth();}
  target.windup=target.WindupDuration();target.facing=0; // A normal swing will miss the player behind it.
  ui::Interface hud;hud.UpdateCombatFeedback(.001f,state);
  Check(hud.TargetCastSignal().pending && hud.TargetCastSignal().Opacity()==0,"A live enemy windup fabricated a result");
  const float health=state.Health();
  if(mode==2){target.windup=0;hud.UpdateCombatFeedback(.001f,state);}
  else if(mode==3){target.position.x+=20;hud.UpdateCombatFeedback(.001f,state);}
  else {
   if(mode==0 || mode==4){rpg::Command attack;attack.ability=1;game->ExecuteCommand(attack,.001f);hud.UpdateCombatFeedback(.001f,state);}
   for(int n=0;n<int(hz*3) && hud.TargetCastSignal().Opacity()==0;++n){
    game->ExecuteCommand({},1/hz);hud.UpdateCombatFeedback(1/hz,state);
   }
  }
  const auto expected=mode==0?R::Interrupted:mode==2?R::Stopped:mode==3?R::None:R::Released;
  Check(hud.TargetCastSignal().result==expected,"Enemy receipt disagrees with accepted interrupt/release/visibility state");
  if(mode==1)Check(state.Health()==health,"Missed-release fixture accidentally hit the player");
  if(mode==0)Check(target.stunned==0 && target.windup==0,"Interrupt test did not end the committed windup");
  if(hz==60 && mode<3) {
   // Stable debuff columns retain their identity while earlier effects expire.
   target.rooted=2.4f;target.snared=1.3f;target.exposed=.65f;
   for(auto size:{std::pair<int,int>{1920,1080},{960,600}}) {
    Check(renderer.Resize(size.first,size.second),"Receipt resize");
    const auto save=state.Save();const float age=hud.TargetCastSignal().age;
    game->SetCameraOrbit(.12f,.5f,7);renderer.BeginFrame();game->Render(renderer,false);hud.Render(renderer,state,0,false);
    Check(renderer.Capture((output/("target-receipt-"+std::to_string(mode)+"-"+std::to_string(size.first)+".png")).wstring()) && renderer.EndFrame(false),"Target result native capture");
    Check(age==hud.TargetCastSignal().age && save==state.Save(),"Rendering advanced the enemy result or simulation");
   }
  }
  target.windup=0;target.attackCooldown=100;
  for(int n=0;n<int(hz);++n){game->ExecuteCommand({},1/hz);hud.UpdateCombatFeedback(1/hz,state);}
  Check(hud.TargetCastSignal().Opacity()==0,"Enemy result did not expire after one second");
  target.position=target.home={state.Player().x,state.Player().z+1.8f};target.state=rpg::EnemyState::Pursuing;target.windup=.4f;
  hud.UpdateCombatFeedback(.001f,state);Check(hud.TargetCastSignal().pending,"New windup did not replace the old result");
  hud.ResetCombatFeedback();Check(!hud.TargetCastSignal().pending && hud.TargetCastSignal().actor==0,"Load/reset retained target feedback");
  hud.UpdateCombatFeedback(.001f,state);target.health=0;hud.UpdateCombatFeedback(.001f,state);
  Check(hud.TargetCastSignal().actor==0,"Dead target retained a cast result");
 }
 {
  rpg::Simulation state;ui::TargetCastReceipt receipt;
  auto& actors=const_cast<std::vector<rpg::Enemy>&>(state.Enemies());
  for(auto& actor:actors){actor.position=actor.home={state.Player().x,state.Player().z+1.8f};actor.attackCooldown=100;}
  rpg::Command select;select.selectActor=actors[0].id;state.Update(.001f,select);
  actors[0].state=rpg::EnemyState::Pursuing;actors[0].windup=.4f;receipt.Update(.001f,state);
  actors[0].windup=0;receipt.Update(.001f,state);Check(receipt.result==R::Stopped,"Switch fixture has no receipt");
  select.selectActor=actors[1].id;state.Update(.001f,select);receipt.Update(.001f,state);
  Check(receipt.actor==actors[1].id && receipt.result==R::None && !receipt.pending,"Switching targets carried another actor's cast result");
  receipt.Update(.5f,state);Check(receipt.actor==0 && receipt.Opacity()==0,"Discontinuous simulation retained enemy feedback");
  actors[1].kind=rpg::EnemyKind::Dummy;receipt.Update(.001f,state);Check(receipt.actor==0,"A practice dummy showed enemy cast feedback");
 }
 rpg::Enemy enemy;enemy.health=100;enemy.stunned=2;enemy.rooted=3;enemy.snared=4;enemy.exposed=5;
 const auto before=ui::TargetStatusEffects(enemy);enemy.stunned=enemy.snared=0;const auto after=ui::TargetStatusEffects(enemy);
 Check(before.size()==4 && after.size()==2 && before[1].slot==after[0].slot && before[3].slot==after[1].slot,"Expiring effects moved unrelated target status slots");
 enemy.health=0;Check(ui::TargetStatusEffects(enemy).empty(),"A corpse kept status icons");
 Check(renderer.Resize(1920,1080),"Restore HUD size");
}
void WorldPickChecks(Renderer& renderer) {
 rpg::Simulation state;
 auto& actors=const_cast<std::vector<rpg::Enemy>&>(state.Enemies());actors.resize(2);
 actors[0].position=actors[0].home={0,-6};actors[1].position=actors[1].home={0,-4};
 for(auto& actor:actors) {actor.state=rpg::EnemyState::Idle;actor.windup=0;}
 for(int reverse=0;reverse<2;++reverse) {
  ui::Interface hud;renderer.BeginFrame();
  renderer.SetCamera(reverse?DirectX::XMFLOAT3{0,3,4}:DirectX::XMFLOAT3{0,3,-18},reverse?DirectX::XMFLOAT3{0,1,-6}:DirectX::XMFLOAT3{0,1,-4});
  hud.Render(renderer,state,0,false);
  DirectX::XMFLOAT2 point;const auto& frontActor=actors[reverse?1:0];
  Check(renderer.Project({frontActor.position.x,1,frontActor.position.z},point),"Overlapping body projection");
  const auto hit=hud.Pointer(point.x*renderer.Width(),point.y*renderer.Height(),float(renderer.Width()),float(renderer.Height()),true,false);
  Check(hit.action==ui::Action::SelectActor && hit.value==int(frontActor.id),"Overlapping body picks must follow camera depth, including a reversed camera");
  Check(!hud.PointerOverUi(),"World actor selection must retain RMB camera input");
  Check(renderer.EndFrame(false),"World picking frame");
 }
}
void PreparationChecks(Renderer& renderer) {
 unsigned fire=0,frost=0;
 for(auto id:{rpg::ClassId::Warrior,rpg::ClassId::Mage,rpg::ClassId::Scout}) for(int ability:{1,5}) {
  rpg::Simulation state;Check(state.CreateCharacter(id,"Dawnwatch"),"Preparation fixture");
  for(auto& actor:const_cast<std::vector<rpg::Enemy>&>(state.Enemies())) {
   actor.position=actor.home={state.Player().x,state.Player().z+1.8f};actor.attackCooldown=10;
  }
  rpg::Command cast;cast.ability=ability;cast.selectActor=100;state.Update(.01f,cast);state.Update(.04f,{});
  Check(state.Attacking(),"Preparation effect must belong to an accepted attack");
  const auto save=state.Save();renderer.BeginFrame();renderer.SetCamera({0,1,-3},{0,1,0});
  classfx::Prepare(renderer,state,{0,1,0},state.Facing());const auto vertices=renderer.EffectVertices();
  Check((vertices>0)==(id!=rpg::ClassId::Warrior) && vertices<=512,"Class preparation must be bounded; melee must not gain a fake casting halo");
  if(id==rpg::ClassId::Mage) {if(ability==1)fire=vertices;else frost=vertices;}
  Check(renderer.EndFrame(false) && state.Save()==save,"Preparation rendering must not advance gameplay");
  state.StopMovement();renderer.BeginFrame();classfx::Prepare(renderer,state,{0,1,0},state.Facing());
  Check(renderer.EffectVertices()==0 && renderer.EndFrame(false),"Cancelled preparation must not leave floating weapon effects");
 }
 Check(fire!=frost,"Fire and frost preparations must have different silhouettes");
}
void CastFadeCaptures(Renderer& renderer,const std::filesystem::path& output) {
 for(auto school:{rpg::ClassId::Mage,rpg::ClassId::Scout,rpg::ClassId::Priest}) {
  auto game=std::make_unique<Game>();game->Initialize();
  auto& state=const_cast<rpg::Simulation&>(game->State());state.CreateCharacter(school,"Cast finish");
  for(auto& enemy:const_cast<std::vector<rpg::Enemy>&>(state.Enemies())){
   enemy.position=enemy.home={state.Player().x,state.Player().z+2};enemy.attackCooldown=100;
  }
  ui::Interface hud;ui::CastReceipt receipt;
  rpg::Command command;command.selectActor=100;command.ability=1;
  game->ExecuteCommand(command,.01f);hud.UpdateCombatFeedback(.01f,state);receipt.Update(.01f,state);
  for(int tick=0;tick<200 && receipt.Opacity()==0;++tick){
   game->ExecuteCommand({},.01f);hud.UpdateCombatFeedback(.01f,state);receipt.Update(.01f,state);
  }
  Check(receipt.Opacity()>0 && !receipt.interrupted,"Cast fade fixture never released");
  game->SetCameraOrbit(.12f,.50f,9);
  for(int phase=0;phase<4;++phase) {
   const auto save=state.Save();renderer.BeginFrame();game->Render(renderer,false);hud.Render(renderer,state,float(phase),false);
   Check(renderer.Capture((output/("cast-fade-"+std::to_string(int(school))+"-"+std::to_string(phase)+".png")).wstring()) && renderer.EndFrame(false),"Cast fade native capture");
   Check(save==state.Save(),"Cast fade render changed gameplay");
   for(int tick=0;tick<10;++tick){game->ExecuteCommand({},.01f);hud.UpdateCombatFeedback(.01f,state);receipt.Update(.01f,state);}
  }
  Check(receipt.Opacity()==0,"Finished cast receipt did not drain");
 }
}
}

int main(int argc,char** argv) {
 try {
  const std::string mode=argc>2?argv[2]:"--all";
  Check(argc<=3 && (mode=="--all" || mode=="--controls" || mode=="--world"),"Unknown combat HUD review mode");
  if(mode!="--world") {
   CombatTextChecks();
   PlateChecks();CastChecks();CastReceiptChecks();
  }
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  CoInitializeEx(nullptr,COINIT_MULTITHREADED);
  const auto output=std::filesystem::path(argc>1?argv[1]:"combat-hud-review");
  std::filesystem::create_directories(output);
  Win32Window window;Renderer renderer;
  Check(window.Create(GetModuleHandleW(nullptr),1920,1080,L"Combat HUD review",false),"Hidden review window");
  Check(renderer.Initialize(window.GetHandle(),1920,1080),"Native review renderer");
  // Keep all checks in the default standalone review. CTest separates the
  // control captures from full encounters under the original per-run limit.
  if(mode!="--world") {
   DensityChecks(renderer);
   ActionSettingsChecks(renderer,output);
   TargetReceiptChecks(renderer,output);
   AbilityFeedbackChecks(&renderer,output);
   WorldPickChecks(renderer);
   PreparationChecks(renderer);
   CastFadeCaptures(renderer,output);
   std::cout<<"HUD controls, picking and cast receipts complete\n"<<std::flush;
  }
  if(mode!="--controls")for(auto id:{rpg::ClassId::Warrior,rpg::ClassId::Mage,rpg::ClassId::Scout}) {
   std::cout<<"HUD world case "<<int(id)<<'\n'<<std::flush;
   Game game;game.Initialize();
   auto& state=const_cast<rpg::Simulation&>(game.State());
   Check(state.CreateCharacter(id,"Dawnwatch"),"Review character");
   auto& actors=const_cast<std::vector<rpg::Enemy>&>(state.Enemies());
   for(unsigned i=0;i<actors.size();++i) {
    auto& actor=actors[i];actor.position=actor.home={state.Player().x+(float(i)-1)*1.7f,state.Player().z+2.2f+float(i)*.35f};
    actor.state=rpg::EnemyState::Pursuing;actor.facing=3.14159265f;
    actor.health=actor.MaxHealth()*.75f;actor.windup=actor.WindupDuration()*.8f;
   }
   Check(game.RestoreSnapshot(state.Save()),"Isolated combat snapshot must load");
   game.SetCameraOrbit(.12f,.50f,9);
   rpg::Command select;select.selectActor=100;game.ExecuteCommand(select,.01f);
   for(auto& actor:const_cast<std::vector<rpg::Enemy>&>(state.Enemies())) {
    actor.state=rpg::EnemyState::Pursuing;actor.windup=actor.WindupDuration()*.8f;
   }
   game.ExecuteCommand({},.01f);
   for(const auto size:{std::pair<int,int>{1920,1080},{960,600}}) {
    Check(renderer.Resize(size.first,size.second),"HUD review resize");
    const auto snapshot=state.Save();
    renderer.BeginFrame();game.Render(renderer);
    const auto path=output/(std::to_string(int(id))+"-"+std::to_string(size.first)+".png");
    Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"World and HUD capture");
    Check(state.Save()==snapshot,"Rendering must not advance combat or mutate the save");
    ui::Interface hud;
    renderer.BeginFrame();hud.Render(renderer,state,0,false);Check(renderer.EndFrame(false),"Pointer review frame");
    const ui::Layout layout(float(size.first),float(size.second));
    const auto click=[&](float x,float y){return hud.Pointer(layout.x+x*layout.scale,layout.y+y*layout.scale,float(size.first),float(size.second),true,false);};
    click(640,440);Check(!hud.PointerOverUi(),"The space between combat frames must remain available to world input");
    click(600,570);Check(!hud.PointerOverUi(),"Old utility row still blocks the space above the hotbars");
    const ui::Action actions[]={ui::Action::Character,ui::Action::Inventory,ui::Action::Build,ui::Action::Map,ui::Action::Journal,ui::Action::Menu};
    for(int i=0;i<6;++i)Check(click(1052+i*39.f,694).action==actions[i],"Lower-edge utility shortcut did not dispatch its real panel action");
    Check(click(1140,244).action==ui::Action::Journal,"The objective entry must open the real journal");
    const auto anchor=ui::CombatHudAnchors(false).player;
    click(anchor.x+100,anchor.y+49);Check(hud.PointerOverUi(),"Reserve inspection must protect underlying world clicks");
   }
   // Loading intentionally cancels old windups and restores campaign homes.
   // Start a new local pull to capture live preparation, not a stale save cast.
   const_cast<std::vector<rpg::Enemy>&>(state.Enemies()).front().position={state.Player().x-.8f,state.Player().z+1.6f};
   for(auto& actor:const_cast<std::vector<rpg::Enemy>&>(state.Enemies())) {
    actor.home=actor.position;actor.state=rpg::EnemyState::Pursuing;actor.windup=actor.WindupDuration()*.9f;
   }
   rpg::Command heavy;heavy.ability=1;game.ExecuteCommand(heavy,.01f);
   Check(state.Attacking(),"Native heavy preparation must be accepted");
   Check(renderer.Resize(1920,1080),"Cast review resize");
   renderer.BeginFrame();game.Render(renderer);
   Check(renderer.Capture((output/("casting-"+std::to_string(int(id))+".png")).wstring()) && renderer.EndFrame(false),"Live cast screenshot");
   for(int frame=0;frame<3;++frame) game.ExecuteCommand({},.04f);
   renderer.BeginFrame();game.Render(renderer);
   Check(renderer.Capture((output/("preparation-"+std::to_string(int(id))+".png")).wstring()) && renderer.EndFrame(false),"Class preparation screenshot");
   for(int tick=0;tick<500 && state.Feedback().empty();++tick)game.ExecuteCommand({},.01f);
   for(int tick=0;tick<14;++tick)game.ExecuteCommand({},.01f);
   Check(!state.Feedback().empty(),"Live combat-number capture has no accepted contact");
   const auto unchanged=state.Save();
   renderer.BeginFrame();game.Render(renderer);
   Check(renderer.Capture((output/("contact-text-"+std::to_string(int(id))+".png")).wstring()) && renderer.EndFrame(false),"Live contact number screenshot");
   Check(state.Save()==unchanged,"Combat numbers advanced simulation during rendering");
  }
  Check(renderer.ValidateDebugMessages(),"HUD DirectX debug messages");
  std::cout<<"PASS: native combat HUD review "<<mode<<"; input, layout and read-only rendering checks.\n";
  return 0;
 } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
