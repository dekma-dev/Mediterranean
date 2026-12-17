#include "game/Game.h"
#include "game/CharacterView.h"
#include "engine/CreatorArt.h"
#include "engine/Renderer.h"
#include "platform/Win32Window.h"
#include "tests/AppearanceFixture.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <chrono>
#include <vector>

namespace {
void Check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::string Bytes(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
void Persistence() {
  for(int mask=0;mask<4;++mask) {
    rpg::Simulation hero,copy;auto a=hero.Look();
    a.hideHelm=mask&1;a.hideCloak=(mask&2)!=0;
    Check(hero.SetAppearance(a),"Visibility edit");
    const auto saved=hero.Save();
    Check(copy.Load(saved) && copy.Look()==a && copy.Save()==saved,"Gear visibility round trip");
    const auto end=saved.find('\n',saved.find("IDENTITY "));
    auto invalid=saved;invalid.replace(end-1,1,"4");
    Check(!copy.Load(invalid) && copy.Save()==saved,"Unknown visibility bits committed");
    auto legacy=saved;legacy.erase(end-2,2);legacy.replace(14,2,"26");
    Check(copy.Load(legacy) && !copy.Look().hideHelm && !copy.Look().hideCloak,"v26 must show equipped items");
  }
  for(auto sex:{rpg::Sex::Male,rpg::Sex::Female})for(int style=0;style<4;++style) {
    rpg::Appearance look;look.sex=sex;look.hairstyle=style;look.iris=style%3;look.eyeColor=style;
    look.age=style*33;look.scar=style;look.scarAmount=style*30;look.scarSite=style%2;look.scarBrowAmount=100-style*25;
    for(unsigned i=0;i<look.face.size();++i)look.face[i]=i%2?-100:100;
    rpg::Simulation s,copy;Check(s.CreateCharacter(rpg::ClassId::Mage,"Creator",look),"Authored appearance creation");
    const auto saved=s.Save();Check(copy.Load(saved) && copy.Look()==look && copy.Save()==saved,"Complete appearance round trip");
    rpg::Command reset;reset.restart=true;copy.Update(.01f,reset);Check(copy.Look()==look,"Restart lost appearance");
    auto legacy=saved;auto start=legacy.find("IDENTITY ");legacy.erase(start,legacy.find('\n',start)-start+1);legacy.replace(14,2,"25");
    Check(copy.Load(legacy) && copy.Look().sex==sex && copy.Look().age==45 && copy.Look().hairstyle==0,"v25 defaults");
    legacy=saved;legacy.replace(14,2,"24");LegacyAppearance(legacy);Check(copy.Load(legacy) && copy.Look().sex==rpg::Sex::Male,"v24 defaults");
    for(int field=0;field<9;++field) {
      auto bad=look;int* fields[]={&bad.hairstyle,&bad.iris,&bad.eyeColor,&bad.age,&bad.scar,&bad.scarAmount,&bad.scarSite,&bad.scarBrowAmount,&bad.face[0]};
      *fields[field]=101;Check(!bad.Valid() && !s.CreateCharacter(rpg::ClassId::Mage,"Creator",bad) && s.Save()==saved,"Invalid cosmetics modified character");
    }
    for(const auto invalid:{"IDENTITY -1","IDENTITY 0 0 0 999","IDENTITY 0 0 0 45 0 0 0 nan"}) {
      auto bad=saved;auto at=bad.find("IDENTITY ");bad.replace(at,bad.find('\n',at)-at,invalid);
      Check(!s.Load(bad) && s.Save()==saved,"Invalid identity load was not transactional");
    }
  }
  rpg::Appearance young,old;young.age=0;old.age=100;
  Check(young.MorphWeights()[12]==1 && young.MorphWeights()[13]==0 && old.MorphWeights()[12]==0 && old.MorphWeights()[13]==1,"Age driver endpoints");
  const auto& archive=creator::Embedded();Check(archive.deltas.size()<24*1024*1024,"Morph storage budget");
  for(unsigned sex=0;sex<2;++sex)for(unsigned style=0;style<4;++style) {
    const auto mesh=creator::Hair(sex!=0,style);const auto detailed=visual::BuildMesh(mesh),reduced=visual::BuildMesh(visual::AttachmentMesh(mesh,2));
    Check(reduced.indices.size()<detailed.indices.size() && !detailed.vertices.empty(),"Hair LOD does not reduce geometry");
  }
  bool rejected=false;try{creator::Decode(archive.bytes.substr(0,archive.bytes.size()-1));}catch(const std::exception&){rejected=true;}Check(rejected,"Truncated morph archive accepted");
}
struct Driver {
 Input input;Input::Frame frame;
 Driver(){frame.focused=true;frame.width=1280;frame.height=720;}
 void Step(Game& g,float wheel=0){input.Update(frame);g.Update(1./60,input,wheel);}
 void Point(ui::CharacterSelection::Control c,float fraction=.5f){
   const auto r=ui::CharacterSelection::Bounds(c);const ui::Layout layout(float(frame.width),float(frame.height));
   frame.client={LONG(std::lround(layout.x+(r.x+r.w*fraction)*layout.scale)),LONG(std::lround(layout.y+(r.y+r.h/2)*layout.scale))};
 }
 void Click(Game& g,ui::CharacterSelection::Control c){Point(c);frame.down[VK_LBUTTON]=true;Step(g);frame.down[VK_LBUTTON]=false;Step(g);}
 void Key(Game& g,int key){frame.down[key]=true;Step(g);frame.down[key]=false;Step(g);}
};
// Opt-in diagnostic. Attribute delayed GPU queries to the submitted frame,
// exclude warmup and capture work, and never wait for timing queries.
void CharacterProfile(Renderer& renderer,const std::filesystem::path& root,int samples) {
 using C=ui::CharacterSelection::Control;
 using Clock=std::chrono::steady_clock;
 const auto percentile=[](std::vector<double>& v,int pct){
   if(v.empty())return -1.;
   std::sort(v.begin(),v.end());return v[(v.size()-1)*pct/100];
 };
 for(int scene=0;scene<3;++scene) {
  auto owner=std::make_unique<Game>();auto& g=*owner;g.Initialize();
  Driver d;d.frame.client={630,350};
  if(scene==0) {
   g.ChooseCharacter(root/"profile-only"/"patrol.save");d.Step(g);d.Click(g,C::Create);d.Click(g,C::Next);
   d.Click(g,C::Female);d.Click(g,C::Features);d.Click(g,C::Detail0Plus);d.Click(g,C::Detail0Plus);
   d.frame.down[VK_RIGHT]=true;d.frame.client={630,350};
  } else {
   rpg::Appearance look;look.sex=rpg::Sex::Female;look.hairstyle=2;
   rpg::Simulation hero;Check(hero.CreateCharacter(rpg::ClassId::Warrior,"Iris",look) && g.RestoreSnapshot(hero.Save()),"Profile hero");
   if(scene==2)g.OpenPanel(ui::Panel::Character);
  }
  constexpr int warm=45;
  std::vector<double> gpu,cpu;
  gpu.reserve(samples);cpu.reserve(samples);
  std::uint64_t first=0;double calls=0;
  for(int i=-warm;i<samples+5;++i) {
   if(scene)g.SetCameraOrbit(.004f*i,.23f,4.2f);
   const auto start=Clock::now();d.Step(g);
   Check(renderer.BeginFrame(),"Profile begin");g.Render(renderer);
   Check(renderer.EndFrame(false),"Profile end");
   const auto end=Clock::now();
   if(i==0)first=renderer.GpuFrame();
   if(i<0)continue;
   if(i<samples) {
    cpu.push_back(std::chrono::duration<double,std::milli>(end-start).count());
    calls+=renderer.LastDrawCalls();
   }
   for(size_t j=0;j<renderer.GpuReadyCount();++j){
    const auto& q=renderer.GpuReady()[j];
    if(q.frame>=first && q.frame<first+samples)gpu.push_back(q.milliseconds);
   }
  }
  std::cout<<(scene==0?"selection":scene==1?"world":"equipment")<<" frames="<<cpu.size()<<" draws="<<calls/samples
   <<" wall_ms_p50="<<percentile(cpu,50)<<" wall_ms_p95="<<percentile(cpu,95)
   <<" gpu_samples="<<gpu.size()<<" gpu_ms_p50="<<percentile(gpu,50)<<" gpu_ms_p95="<<percentile(gpu,95)<<std::endl;
 }
}
void Wardrobe(Renderer& renderer,const std::filesystem::path& root) {
 using namespace rpg;
 auto owner=std::make_unique<Game>();auto& g=*owner;g.Initialize();
 Simulation hero;Appearance look;look.sex=Sex::Female;look.hairstyle=2;look.hair=3;
 Check(hero.CreateCharacter(ClassId::Mage,"Веда",look) && g.RestoreSnapshot(hero.Save()),"Wardrobe hero");
 g.SetCameraOrbit(0,.17f,3.3f);Driver d;d.Step(g);
 const auto capture=[&](const char* name){
   Check(renderer.BeginFrame(),"Wardrobe begin");g.Render(renderer);
   Check(renderer.Capture((root/(std::string("wardrobe-")+name+".png")).wstring()) && renderer.EndFrame(false),"Wardrobe capture");
 };
 const auto click=[&](int x,int y){
   d.frame.client={x,y};d.frame.down[VK_LBUTTON]=true;d.Step(g);d.frame.down[VK_LBUTTON]=false;d.Step(g);
 };
 const auto& ui=g.HudInterface();
 d.Key(g,'C');capture("equipped");
 Check(ui.characterOpen && g.Scene().Player().outfit.cloak,"Missing worn cloak");
 Check(renderer.StageDraws().color>0 && renderer.StageDraws().strands==2 && !renderer.StageDraws().shadow,
   "Equipment view lost strand edges or submitted another shadow pass");
 const float armor=g.State().DamageReduction();g.BeginCommandTrace();
 click(219,558);click(95,558);
 Check(g.State().Look().hideHelm && g.State().Look().hideCloak && !g.Scene().Player().outfit.cloak &&
   g.State().Items().Worn(GearSlot::Back)==Item::Cloak && g.State().DamageReduction()==armor,"Visibility changed real gear");
 Check(g.VerifyCommandTrace().matched,"Visibility bypassed command replay");
 const auto oldRange=g.CameraRange(),oldYaw=g.CameraYaw();
 d.frame.client={150,355};d.Step(g,5);
 for(int i=0;i<36;++i)d.Step(g);
 Check(ui.fitting.Zoom()>.99f && std::abs(g.CameraRange()-oldRange)<.01f,"Portrait zoom moved world camera");
 d.frame.down[VK_LBUTTON]=true;d.Step(g);d.frame.client={210,355};d.Step(g);
 Check(ui.Dragging() && ui.previewYaw>.9f,"No portrait drag");
 d.frame.down[VK_RBUTTON]=true;d.Step(g);
 Check(!ui.Dragging() && ui.previewYaw==0,"Secondary click did not roll back portrait turn");
 d.frame.down[VK_RBUTTON]=d.frame.down[VK_LBUTTON]=false;d.Step(g);
 d.frame.down[VK_LBUTTON]=true;d.Step(g);d.frame.client={174,355};d.Step(g);
 d.frame.down[VK_LBUTTON]=false;d.Step(g);d.frame.client={718,370};d.Step(g);
 Check(ui.previewYaw<-.5f && std::abs(g.CameraYaw()-oldYaw)<.01f,"Portrait turn leaked into world");
 capture("detail");
 click(94,594);click(219,558);
 for(int i=0;i<35;++i)d.Step(g);
 Check(ui.fitting.Zoom()<.01f && ui.previewYaw==0,"Front did not restore framing");
 for(auto item:{Item::Cloak,Item::Shoulders}) {
   Command cmd;cmd.inventory={InventoryAction::Unequip,int(DescribeItem(item).slot),-1,item};
   g.ExecuteFrame(cmd,.016f);Check(g.State().Items().Find(item)>=0,"Wardrobe fixture unequip");
 }
 d.Key(g,'I');capture("bag");
 const auto worn=g.State().Items();const float unarmored=g.State().DamageReduction();
 const auto slotX=[&](Item item){return 1026+40*worn.Find(item);};
 click(slotX(Item::Cloak),270);capture("selected");
 click(1115,588);Check(ui.fitting.Trying(Item::Cloak),"Try on button");
 d.frame.client={slotX(Item::Shoulders),270};d.frame.down[VK_LBUTTON]=true;d.Step(g);
 d.frame.client={147,305};d.Step(g);d.frame.down[VK_LBUTTON]=false;d.Step(g);
 auto copy=g.State().Items();
 Check(ui.fitting.ApplyToCopy(copy)==2 && copy.Worn(GearSlot::Back)==Item::Cloak &&
       copy.Worn(GearSlot::Shoulders)==Item::Shoulders && g.State().Items().Find(Item::Cloak)==worn.Find(Item::Cloak) &&
       !g.Scene().Player().outfit.shoulders && !g.Scene().Player().outfit.cloak && g.State().DamageReduction()==unarmored,"Fitting modified hero");
 d.frame.client={640,350};d.Step(g);capture("fitting");
 click(252,526);
 for(int i=0;i<22;++i)d.Step(g);
 Check(ui.fitting.Demonstrating() && ui.fitting.Pose(.2f,ClassId::Mage,true).authoredStrikeHeavy &&
   !g.State().Channeling() && !g.Scene().Player().outfit.shoulders && !g.Scene().Player().outfit.cloak,
   "Fitting demonstration leaked into gameplay");
 capture("attack");
 for(int i=0;i<90;++i)d.Step(g);
 Check(!ui.fitting.Demonstrating(),"Fitting pose did not release");
 click(153,526);Check(!ui.fitting.Trying(Item::Cloak) && !ui.fitting.Trying(Item::Shoulders),"Clear fitting");
 d.frame.client={160,315};d.frame.down[VK_LBUTTON]=true;d.Step(g);d.frame.client={587,340};d.Step(g);
 d.frame.focused=false;d.Step(g);
 Check(!ui.Dragging() && ui.previewYaw==0,"Interrupted orbit left preview rotated");
 d.frame.down[VK_LBUTTON]=false;d.frame.focused=true;d.Step(g);
 d.Key(g,'I');d.Key(g,'C');d.frame.down['W']=true;
 for(int i=0;i<40;++i)d.Step(g);
 Check(g.PlayerAnimation().hair.tipBack>.01f,"Moving world hero has no hair response");
 capture("running");
 Check(!renderer.StageDraws().color && !renderer.StageDraws().strands,"Equipment lighting leaked into world");
}
void GearPoses(Renderer& renderer,const std::filesystem::path& root) {
 using namespace rpg;
 Inventory actual;Check(actual.Add(Item::Watchguard) && actual.Add(Item::Helm),"Equipment fixture");
 ui::FittingRoom room;
 Check(room.Toggle(actual,Item::Helm) && room.Toggle(actual,Item::Watchguard) &&
   !room.Toggle(actual,Item::Potion),"Invalid fitting selection");
 actual.Sort();room.Update(.016f,actual,0,ClassId::Warrior);
 auto fitted=actual;
 Check(room.ApplyToCopy(fitted)==2,"Lost fitting after bag sort");
 const auto diff=ui::FittingRoom::Compare(actual,fitted);
 Check(diff.strike==7 && diff.heavy==10 && diff.armor==DescribeItem(Item::Helm).armor,"Incorrect projected stats");
 Check(actual.Remove(actual.Find(Item::Helm),Item::Helm),"Remove previewed item");
 room.Update(0,actual,0,ClassId::Warrior);
 Check(!room.Trying(Item::Helm) && room.Trying(Item::Watchguard),"Stale preview after sale");
 const visual::StageLighting daylight{.65f,0};
 for(const auto id:{ClassId::Warrior,ClassId::Mage,ClassId::Scout,ClassId::Priest})for(bool female:{false,true}) {
   Appearance a;a.sex=female?Sex::Female:Sex::Male;a.hairstyle=2;a.hair=2;
   auto outfit=CharacterOutfit::From(fitted,id,a);
   Check(outfit.helm && outfit.shoulders && outfit.cloak,"Missing pose test gear");
   ui::FittingRoom preview;preview.Demonstrate(true);
   for(int i=0;i<28;++i)preview.Update(1.f/60,actual,.36f,id);
   const auto pose=preview.Pose(.45f,id,true);
   Check(preview.Demonstrating() && pose.authoredStrikeHeavy && pose.authoredStrikeWeight>.01f,"Missing heavy pose");
   const char* name=id==ClassId::Warrior?"warrior":id==ClassId::Mage?"mage":id==ClassId::Scout?"scout":"priest";
   const auto file=root/(std::string("gear-")+name+(female?"-female.png":"-male.png"));
   Check(renderer.BeginFrame() && renderer.BeginPortrait(.12f,0,.76f,1,.72f,false,visual::ModelScale(outfit.model),&daylight),"Gear pose begin");
   DrawCharacter(renderer,{0,0},0,.36f,{.4f,.45f,.5f,1},0,0,outfit,pose,1);
   Check(renderer.EndPortrait() && renderer.Capture(file.wstring()) && renderer.EndFrame(false),"Gear pose capture");
   const bool hood=id==ClassId::Mage || id==ClassId::Scout;
   Check(renderer.StageDraws().strands==(hood?2u:1u),"Hair coverage does not match headgear");
   if(hood) {
     const auto rear=root/(std::string("cowl-")+name+(female?"-female.png":"-male.png"));
     outfit.appearance.hairstyle=female?1:3;
     Check(renderer.BeginFrame() && renderer.BeginPortrait(.12f,0,.76f,1,.72f,false,visual::ModelScale(outfit.model),&daylight),"Cowl rear begin");
     DrawCharacter(renderer,{0,0},0,2.1f,{.4f,.45f,.5f,1},0,0,outfit,pose,1);
     Check(renderer.EndPortrait() && renderer.Capture(rear.wstring()) && renderer.EndFrame(false),"Cowl rear capture");
   }
 }
}
void HairResponse(Renderer& renderer,const std::filesystem::path& root) {
 using namespace rpg;
 float reference=0;
 for(int hz:{30,60,144,240}) {
   animation::HairMotion m;m.Update(1.f/hz,0);
   for(int i=1;i<=hz/2;++i)m.Update(1.f/hz,3.f*i/hz,6,0,-4);
   auto h=m.Pose();
   Check(h.tipLift>0 && h.tipSide>.02f && h.tipBack>.03f && h.tipBack<.06f,"Hair bend bounds");
   if(reference)Check(std::abs(reference-h.tipSide)<.0002f,"Frame-rate dependent hair");
   reference=h.tipSide;
   for(int i=0;i<hz;++i)m.Update(1.f/hz,1.5f);
   Check(std::abs(m.Pose().tipSide)+std::abs(m.Pose().tipBack)<.0001f,"Hair did not settle");
 }
 const visual::StageLighting daylight{1,0};
 const auto draw=[&](bool female,int style,bool moving,const char* suffix) {
   Appearance a;a.sex=female?Sex::Female:Sex::Male;a.hairstyle=style;a.hair=2;
   auto o=CharacterOutfit::From(Inventory{},ClassId::Mage,a);animation::Sample motion;
   if(moving)motion.hair={.04f,.05f,.018f,.06f,.065f,.03f};
   const auto file=root/((female?"locks-":"tie-")+std::to_string(style)+suffix+".png");
   Check(renderer.BeginFrame() && renderer.BeginPortrait(.12f,0,.76f,1,1,false,visual::ModelScale(o.model),&daylight),"Hair begin");
   DrawCharacter(renderer,{0,0},0,2.15f,{.4f,.45f,.5f,1},0,0,o,motion,1);
   Check(renderer.EndPortrait() && renderer.Capture(file.wstring()) && renderer.EndFrame(false),"Hair capture");
   return Bytes(file);
 };
 for(bool female:{false,true})for(int style=0;style<4;++style) {
   const bool freeEnds=female?style<3:style==3;
   Check((draw(female,style,false,"-rest")!=draw(female,style,true,"-motion"))==freeEnds,"Wrong hair attachment motion");
 }
}
void Inspection(Renderer& renderer,const std::filesystem::path& root) {
 using C=ui::CharacterSelection::Control;
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 game.ChooseCharacter(root/"inspection"/std::to_string(GetTickCount64())/"patrol.save");
 const auto& s=game.Selection();Driver d;d.Step(game);d.Click(game,C::Create);d.Click(game,C::Next);d.Click(game,C::Nose);
 const auto initial=s.Hero().Look();
 d.Point(C::Slider0,0);d.frame.down[VK_LBUTTON]=true;d.Step(game);
 Check(s.Hero().Look().face[0]==-100 && !s.Enabled(C::UndoAppearance),"Live drag committed early");
 for(int i=0;i<=50;++i){d.Point(C::Slider0,i/50.f);d.Step(game);}
 d.frame.down[VK_LBUTTON]=false;d.Step(game);
 Check(s.Hero().Look().face[0]==100,"Missing right endpoint");
 d.frame.down[VK_CONTROL]=true;d.Key(game,'Z');
 Check(s.Hero().Look()==initial && !s.Enabled(C::UndoAppearance),"One drag must undo in one step");
 d.Key(game,'Y');d.frame.down[VK_CONTROL]=false;
 Check(s.Hero().Look().face[0]==100,"Redo failed");
 d.Click(game,C::UndoAppearance);d.Point(C::Slider0);d.Step(game,-1);
 Check(s.Hero().Look().face[0]==-1 && !s.Enabled(C::RedoAppearance),"Fine change did not branch history");
 d.Point(C::Slider2,.98f);d.frame.down[VK_LBUTTON]=true;d.Step(game);
 Check(s.Hero().Look().face[2]==100,"Slider did not capture near its right edge");d.Key(game,VK_ESCAPE);
 Check(s.Hero().Look().face[2]==0 && s.Screen()==ui::CharacterSelection::Page::Customize && s.AppearancePage()==2,"Escape kept transient sample or exited editor");
 d.frame.down[VK_LBUTTON]=false;d.Step(game);
 for(const auto size:{std::pair{960,600},std::pair{1920,1080},std::pair{2560,1080},std::pair{1280,720}}) {
   d.frame.width=size.first;d.frame.height=size.second;d.Step(game);
   d.Click(game,C::Features);Check(s.AppearancePage()==1 && !s.Enabled(C::Slider0),"Hidden feature slider");
   d.Point(C::Slider3,.02f);d.frame.down[VK_LBUTTON]=true;d.Step(game);
   Check(s.Hero().Look().age==0,"Scaled slider hit missed");
   d.frame.focused=false;d.Step(game);d.frame.focused=true;d.frame.down[VK_LBUTTON]=false;d.Step(game);
   Check(s.Hero().Look().age==45,"Focus change committed an interrupted gesture");
   d.Point(C::Slider5,.98f);d.frame.down[VK_LBUTTON]=true;d.Step(game);
   Check(s.Hero().Look().scarAmount==100,"Scar drag did not start");d.frame.width+=2;d.Step(game);
   d.frame.down[VK_LBUTTON]=false;d.Step(game);d.frame.width-=2;d.Step(game);
   Check(s.Hero().Look().scarAmount==0,"Resize committed stale pointer");
 }
 d.Click(game,C::Detail6Plus);d.Point(C::Slider5,.85f);d.frame.down[VK_LBUTTON]=true;d.Step(game);
 d.frame.down[VK_LBUTTON]=false;d.Step(game);
 Check(s.Hero().Look().scarBrowAmount>80 && s.Hero().Look().scarAmount==0,"Wrong scar location");
 d.Click(game,C::Detail0Plus);d.Click(game,C::Detail0Plus);d.Click(game,C::Right);
 const auto draft=s.Hero().Save();
 const auto capture=[&](const std::string& name) {
   Check(renderer.BeginFrame(),"Light frame");game.Render(renderer);
   Check(renderer.Capture((root/(name+".png")).wstring()) && renderer.EndFrame(false),"Light capture");
 };
 for(int i=0;i<3;++i) {
   d.Click(game,C(int(C::LightHall)+i));const auto first=s.PreviewStage().lighting;
   if(i==1)Check(first.sky<.1f,"Light changed in one frame");
   for(int j=0;j<48;++j)d.Step(game);
   const auto light=s.PreviewStage().lighting;
   Check(light.Valid() && std::abs(light.sky-(i==1))<.002f && std::abs(light.fire-(i==2))<.002f,"Incorrect lighting transition");
   capture("inspection-"+std::to_string(i));Check(s.Hero().Save()==draft,"Lighting edited the character");
 }
 d.frame.down[VK_SPACE]=true;d.Step(game);Check(s.Comparing() && s.PreviewOutfit().appearance==initial,"Space comparison");
 d.frame.down[VK_SPACE]=false;d.Step(game);Check(!s.Comparing() && s.Hero().Save()==draft,"Comparison changed identity");
 d.Click(game,C::LightHall);d.Click(game,C::Colors);d.Click(game,C::Female);
 for(int j=0;j<48;++j)d.Step(game);capture("inspection-colors");
 d.Click(game,C::Jaw);d.Click(game,C::ResetView);d.frame.client={640,330};
 for(int j=0;j<48;++j)d.Step(game);capture("inspection-full");
}
void Wizard(Renderer& renderer,const std::filesystem::path& root) {
 using C=ui::CharacterSelection::Control;auto owner=std::make_unique<Game>();auto& g=*owner;g.Initialize();g.ChooseCharacter(root/"profiles"/std::to_string(GetTickCount64())/"patrol.save");Driver d;d.Step(g);
 d.Click(g,C::Create);d.Click(g,C::Next);d.Click(g,C::Female);d.Click(g,C::AppearanceNext);
 Check(g.Selection().AppearancePage()==1 && !g.Selection().Enabled(C::SkinRight),"Appearance page input isolation");
 d.Click(g,C::Detail0Plus);d.Click(g,C::Detail1Plus);d.Click(g,C::Detail2Plus);d.Click(g,C::Detail3Plus);d.Click(g,C::Detail4Plus);d.Click(g,C::Detail5Plus);d.Click(g,C::Detail6Plus);
 const auto look=g.Selection().Hero().Look();Check(look.hairstyle==1 && look.iris==1 && look.eyeColor==1 && look.age==50 && look.scar==1 && look.scarAmount==5 && look.scarSite==1,"Detail controls did not update preview");
 for(int page=1;page<=3;++page) {
   if(page>1){d.Click(g,C::AppearanceNext);for(int row=0;row<6;++row)d.Click(g,C(int(C::Detail0Plus)+row*2));}
   for(int i=0;i<30;++i)d.Step(g);
   Check(renderer.BeginFrame(),"Wizard frame");g.Render(renderer);
   Check(renderer.Capture((root/("editor-"+std::to_string(page)+".png")).wstring()) && renderer.EndFrame(false),"Wizard capture");
 }
 for(int v:g.Selection().Hero().Look().face)Check(v==10,"Face control range/index mismatch");
 d.Click(g,C::UndoAppearance);Check(g.Selection().Hero().Look().face[11]==0,"Morph undo lost history");
 d.Click(g,C::Male);Check(g.Selection().Hero().Look().face[0]==10 && g.Selection().Hero().Look().hairstyle==1,"Sex change erased customization");
 const auto expected=g.Selection().Hero().Look();
 d.Click(g,C::Name);d.frame.nativeText=true;d.frame.text="Мирослав";d.Step(g);d.frame.text.clear();
 d.Click(g,C::Confirm);Check(g.Selection().State()==ui::CharacterSelection::Status::Saved && g.Selection().Hero().Look()==expected,"Wizard confirmation lost identity");
 const auto file=g.Selection().SaveFile();rpg::Simulation loaded;Check(loaded.Load(Bytes(file)) && loaded.Look()==expected,"Wizard did not persist full identity");
 const auto original=Bytes(file);
 d.Click(g,C::Restyle);d.Click(g,C::Nose);d.Click(g,C::Detail1Plus);d.Click(g,C::LightSky);
 d.frame.client={640,330};for(int i=0;i<48;++i)d.Step(g);
 Check(g.Selection().Hero().Look()!=expected && renderer.BeginFrame(),"Restyle preview");g.Render(renderer);
 Check(renderer.Capture((root/"restyle.png").wstring()) && renderer.EndFrame(false),"Restyle capture");
 d.Click(g,C::Cancel);Check(Bytes(file)==original && g.Selection().Hero().Look()==expected,"Cancel changed the original");
 d.Click(g,C::Enter);Check(!g.ChoosingCharacter() && g.State().Look()==expected,"World entry lost identity");
}
void Portraits(Renderer& renderer,const std::filesystem::path& root) {
 using namespace DirectX;
 for(unsigned sex=0;sex<2;++sex)for(unsigned view=0;view<12;++view) {
   rpg::Appearance look;look.sex=sex?rpg::Sex::Female:rpg::Sex::Male;look.hairstyle=view%4;look.iris=view%3;look.eyeColor=view%5;
   if(view>=4){look.hairstyle=0;look.age=view==4?0:100;look.scar=view%4;look.scarAmount=view>=6?100:0;look.scarSite=view%2;}
   if(view==10)for(unsigned k=0;k<look.face.size();++k)look.face[k]=k%2?100:-100;
   auto outfit=CharacterOutfit::From(rpg::Inventory{},rpg::ClassId::Warrior,look);outfit.helm=false;animation::Sample motion;
   if(view==11)motion.face.blink=1;
   Check(renderer.BeginFrame(),"Portrait frame");
   const float scale=visual::ModelScale(outfit.model);
   renderer.SetCamera({.10f*scale,1.79f*scale,.70f*scale},{0,1.75f*scale,0});
   DrawCharacter(renderer,{0,0},0,0,{.40f,.45f,.50f,1},0,0,outfit,motion,1);
   Check(renderer.Capture((root/((sex?"female-":"male-")+std::to_string(view)+".png")).wstring()) && renderer.EndFrame(false),"Native morph/material capture");
 }
 Check(renderer.ValidateDebugMessages(),"D3D11 creator validation messages");
}
void Backdrop(Renderer& renderer,const std::filesystem::path& root) {
 const auto capture=[&](const char* name,float width,float alpha,bool gradient,unsigned calls) {
  const DirectX::XMFLOAT4 fill{.017f,.016f,.014f,alpha};
  Check(renderer.BeginFrame(),"Backdrop begin");
  if(gradient)renderer.DrawHudGradient(0,0,width,1,fill,fill);
  else renderer.DrawHudRect(0,0,width,1,fill);
  const auto path=root/(std::string("backdrop-")+name+".png");
  Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Backdrop capture");
  Check(renderer.LastDrawCalls()==calls,"Hidden sky or missing sky draw");return Bytes(path);
 };
 const auto opaque=capture("opaque",1,1,false,1);
 Check(opaque==capture("control",1,1,true,2),"Opaque plate changed after skipping sky");
 Check(opaque!=capture("transparent",1,.75f,false,2),"Missing sky below a translucent menu");
 Check(opaque!=capture("partial",.9f,1,false,2),"Missing sky outside a partial menu");
}
void IsolatedChannels(Renderer& renderer,const std::filesystem::path& root) {
 for(unsigned sex=0;sex<2;++sex) {
  rpg::Appearance neutral;neutral.sex=sex?rpg::Sex::Female:rpg::Sex::Male;
  unsigned portraitCalls=0;
  const auto draw=[&](rpg::Appearance look,const std::string& name,bool helmet=false,bool blink=false,const visual::StageLighting* light=nullptr) {
   auto outfit=CharacterOutfit::From(rpg::Inventory{},rpg::ClassId::Warrior,look);outfit.helm=helmet;
   animation::Sample motion;if(blink)motion.face.blink=1;
   Check(renderer.BeginFrame() && renderer.BeginPortrait(.15f,0,.7f,1,1,false,visual::ModelScale(outfit.model),light),"Isolated portrait begin");
   const auto previous=renderer.DrawCalls(); // excludes the preceding world sky
   DrawCharacter(renderer,{0,0},0,0,{.4f,.45f,.5f,1},0,0,outfit,motion,1);
   const auto file=root/(std::string(sex?"female-":"male-")+name+".png");
   Check(renderer.EndPortrait() && renderer.Capture(file.wstring()) && renderer.EndFrame(false),"Isolated portrait capture");
   portraitCalls=renderer.LastDrawCalls()-previous;return Bytes(file);
  };
  const auto baseline=draw(neutral,"neutral");
  const auto plain=portraitCalls;
  const visual::StageLighting hall{},sky{1,0},fire{0,1};
  const auto warm=draw(neutral,"hall",false,false,&hall);
  const auto lit=portraitCalls;
  const auto stats=renderer.StageDraws();
  std::cout<<(sex?"Female":"Male")<<" portrait draws, ordinary "<<plain<<", lit "<<lit
           <<" (color "<<stats.color<<", shadow "<<stats.shadow<<", strands "<<stats.strands<<")\n";
  // The lamp sees off-camera casters, and the two cameras have different framing.
  Check(stats.shadow>0 && stats.color>0 && stats.strands==2 && lit==stats.shadow+stats.color+stats.strands,
        "Missing or redundant hero stage submission");
  const auto daylight=draw(neutral,"daylight",false,false,&sky);
  const auto hearth=draw(neutral,"hearth",false,false,&fire);
  Check(warm!=daylight && warm!=hearth && daylight!=hearth && warm!=baseline,"Identical lighting on isolated subject");
  Check(draw(neutral,"hall-repeat",false,false,&hall)==warm,"Stage inherited the previous light");
  auto dyed=neutral;dyed.hair=(dyed.hair+2)%rpg::Appearance::count;
  Check(draw(neutral,"helm-daylight",true,false,&sky)!=draw(dyed,"helm-dyed",true,false,&sky),"Brows missing under headgear");
  Check(renderer.StageDraws().strands==1,"Headgear must hide the scalp only");
  for(unsigned k=0;k<16;++k) {
   auto look=neutral;if(k<12)look.face[k]=100;else if(k==12)look.age=0;else if(k==13)look.age=100;
   else if(k==14)look.scarAmount=100;else look.scarBrowAmount=100;
   Check(draw(look,"channel-"+std::to_string(k))!=baseline,"Authored morph channel has no rendered effect");
  }
  for(int k=1;k<3;++k){auto look=neutral;look.iris=k;Check(draw(look,"iris-"+std::to_string(k))!=baseline,"Iris selection has no rendered effect");}
  auto changed=neutral;changed.face[0]=100;changed.age=100;changed.scarAmount=100;changed.scarBrowAmount=100;
  Check(draw(changed,"blink",false,true)!=draw(changed,"open"),"Morphed face lost eyelid animation");
  draw(changed,"helmet",true);Check(draw(neutral,"restored")==baseline,"Appearance leaked into the next portrait");
  const auto restored=renderer.StageDraws();
  Check(restored.shadow+restored.color+restored.strands==0,"Standard portraits inherited stage work");
 }
}
}
int main(int argc,char** argv){try {
  Persistence();const auto root=std::filesystem::current_path()/"creator-review";std::filesystem::create_directories(root);
  CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);Win32Window window;Check(window.Create(GetModuleHandleW(nullptr),1280,720,L"Character creator verification",false),"Hidden verification window");
  Renderer renderer;if(!renderer.Initialize(window.GetHandle(),1280,720)){std::wcerr<<renderer.Error()<<'\n';return 1;}
  if(argc==2 && (std::string(argv[1])=="--character-profile" || std::string(argv[1])=="--character-profile-long")){
    CharacterProfile(renderer,root,std::string(argv[1])=="--character-profile"?360:3600);
    CoUninitialize();return 0;
  }
  Backdrop(renderer,root);Wardrobe(renderer,root);GearPoses(renderer,root);HairResponse(renderer,root);
  Wizard(renderer,root);Inspection(renderer,root);Portraits(renderer,root);IsolatedChannels(renderer,root);Check(renderer.ValidateDebugMessages(),"Final creator debug validation");CoUninitialize();
  std::cout<<"PASS: creator archive, 16 individually rendered channels per sex, hair LODs, iris patterns, blink/helmet/portrait isolation, save migration/rejection, wizard/undo\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
