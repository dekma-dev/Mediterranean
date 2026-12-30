#include "game/Game.h"
#include "game/Portraits.h"
#include "game/HeroPerformance.h"
#include "game/HandPose.h"
#include "game/SelectionFrame.h"
#include "game/CombatChain.h"
#include "game/CharacterView.h"
#include "game/FrontierLook.h"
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
void FittedMeshes() {
  using namespace atlas;
  const auto bytes=EmbeddedBytes();
  const auto meshes=Decode(bytes);
  for(const auto& body:meshes) {
    Check(body.mesh.vertices.size()==body.influences.size(),"Unweighted VI surface");
    for(const auto& w:body.influences) {
      const auto v=w.weights;
      Check(std::abs(v.x+v.y+v.z+v.w-1)<.0001f,"Denormalized VI influence");
    }
  }
  bool rejected=false;
  try {Decode(bytes.substr(0,bytes.size()-1));}catch(const std::exception&) {rejected=true;}
  Check(rejected,"Truncated VI archive accepted");
  using K=rpg::EnemyKind;
  const auto look=[](K kind,int rank,bool elite=false) {
    rpg::Enemy e;e.kind=kind;e.rank=rank;e.elite=elite;
    return presentation::FrontierLook(presentation::ActorFrame(e));
  };
  using F=Frontier;
  Check(look(K::Boar,1)==F::Boar && look(K::Wolf,1)==F::Wolf &&
        look(K::Boar,1,true)==F::Matriarch && look(K::Wolf,1,true)==F::Leader,"Lost elite coat on capture");
  Check(look(K::Captain,0)==F::Captain && look(K::Captain,3)==F::Breaker &&
        look(K::Captain,6)==F::Warden && look(K::Captain,10)==F::Overlord && look(K::Captain,13)==F::Regent,
        "Wrong captain harness");
  Check(look(K::Raider,0)==F::Raider && look(K::Reaver,0)==F::Reaver &&
        look(K::Wraith,0)==F::Hunter && look(K::Trainer,0)==F::Count,"Wrong patrol harness");
}
// A forward-facing check alone can pass with only a fringe visible. Review the
// margins of the helmet from the player's camera side as well as in the mirror.
void HairReview(Renderer& renderer,const std::filesystem::path& root) {
  using Id=rpg::ClassId;
  struct View { Id id; float yaw; bool helm; const char* name; };
  constexpr View views[]={
    {Id::Warrior,.4f,false,"bare"},{Id::Warrior,1.55f,false,"side"},{Id::Warrior,2.85f,false,"back"},
    {Id::Warrior,.4f,true,"steel"},{Id::Warrior,1.55f,true,"ear"},{Id::Warrior,2.85f,true,"nape"},
    {Id::Scout,-.42f,true,"hood"},{Id::Mage,.65f,true,"mage"},{Id::Priest,-.62f,true,"open"},
    {Id::Scout,.68f,true,"cowl"},{Id::Warrior,-.95f,true,"temple"}
  };
  const visual::StageLighting sky{1,0};
  unsigned invisible=0;
  for(unsigned sex=0;sex<2;++sex)for(const auto& view:views) {
    std::string shaved;
    for(int style=6;style>=0;--style) {
      rpg::Appearance look;look.sex=sex?rpg::Sex::Female:rpg::Sex::Male;
      look.hairstyle=style;look.hair=sex?3:2;
      auto outfit=CharacterOutfit::From(rpg::Inventory{},view.id,look);outfit.helm=view.helm;
      Check(renderer.BeginFrame() && renderer.BeginPortrait(.15f,0,.7f,1,1,false,visual::ModelScale(outfit.model),&sky),"Hair review");
      DrawCharacter(renderer,{0,0},0,view.yaw,{.4f,.45f,.5f,1},0,0,outfit,{},1);
      const auto file=root/(std::string(view.name)+"-"+std::to_string(sex)+"-"+std::to_string(style)+".png");
      Check(renderer.EndPortrait() && renderer.Capture(file.wstring()) && renderer.EndFrame(false),"Hair review capture");
      Check(renderer.StageDraws().strands==(style==6?1u:2u),"Missing hair or unexpected strands on shaved head");
      if(style==6)shaved=Bytes(file);
      else if(shaved==Bytes(file)) {
        ++invisible;std::cerr<<"No visible hair in "<<file.filename()<<'\n';
      }
    }
  }
  // The world path replaces attachments at distance and uses a different
  // alpha pass from the portrait. Keep a shaved reference on the same row.
  for(unsigned sex=0;sex<2;++sex)for(bool reduced:{false,true}) {
    Check(renderer.BeginFrame(),"World hair review");
    renderer.SetCamera({0,reduced?3.3f:2.4f,reduced?-12.f:-4.95f},{0,1.38f,0});
    for(int style=0;style<=6;++style) {
      rpg::Appearance look;look.sex=sex?rpg::Sex::Female:rpg::Sex::Male;look.hairstyle=style;look.hair=2;
      auto outfit=CharacterOutfit::From(rpg::Inventory{},Id::Warrior,look);outfit.helm=true;
      DrawCharacter(renderer,{(style-3)*1.01f,0},0,-.18f,{.4f,.45f,.5f,1},0,0,outfit,{},style+1);
    }
    const auto file=root/("world-"+std::to_string(sex)+(reduced?"-reduced.png":"-near.png"));
    Check(renderer.Capture(file.wstring()) && renderer.EndFrame(false),"World haircut capture");
    Check(renderer.LastBodyLodCounts()[reduced?1:0]==7 && (!reduced || renderer.LastAttachmentLodCounts()[0]>=7),
          "Missing review of hair at gameplay LOD");
  }
  Check(invisible==0,"Cut disappeared under headgear");
  Check(renderer.ValidateDebugMessages(),"Hair graphics validation");
}
void AtlasReview(Renderer& renderer,const std::filesystem::path& root) {
  const auto finish=[&](const std::string& name) {
    const auto file=root/(name+".png");
    Check(renderer.Capture(file.wstring()) && renderer.EndFrame(false),"VI review capture");
    return Bytes(file);
  };
  for(unsigned i=0;i<unsigned(atlas::Frontier::Count);++i) {
    const auto model=atlas::Frontier(i);
    const bool animal=model>=atlas::Frontier::Wolf;
    std::string previous;
    for(unsigned lod=0;lod<2;++lod) {
      Check(renderer.BeginFrame(),"VI review frame");
      if(animal)renderer.SetCamera({2.34f,1.30f,1.46f},{0,.71f,0});
      else renderer.SetCamera({1.19f,1.49f,2.64f},{0,1.13f,0});
      renderer.DrawAnimatedAsset(atlas::Base(model),{},0,.8f,1.1f,.1f,.45f,lod,{1,1,1,1},{},model);
      auto pixels=finish("frontier-"+std::to_string(i)+"-"+std::to_string(lod));
      Check(!pixels.empty() && pixels!=previous,"Missing VI level of detail");previous=std::move(pixels);
    }
  }
  const visual::StageLighting sky{1,0};
  for(unsigned sex=0;sex<2;++sex)for(unsigned style=0;style<=6;++style)for(int view=0;view<3;++view) {
    rpg::Appearance look;look.sex=sex?rpg::Sex::Female:rpg::Sex::Male;look.hairstyle=style;look.hair=2;
    const auto id=view==2?rpg::ClassId::Scout:rpg::ClassId::Warrior;
    auto outfit=CharacterOutfit::From(rpg::Inventory{},id,look);outfit.helm=view!=0;
    Check(renderer.BeginFrame() && renderer.BeginPortrait(.15f,0,.7f,1,1,false,visual::ModelScale(outfit.model),&sky),"VI headgear review");
    DrawCharacter(renderer,{0,0},0,.38f,{.4f,.45f,.5f,1},0,0,outfit,{},1);
    Check(renderer.EndPortrait(),"VI headgear submission");
    finish("cut-"+std::to_string(sex)+"-"+std::to_string(style)+"-"+std::to_string(view));
    Check(renderer.StageDraws().strands==(style==6?1u:2u),"Missing haircut or shaved preset under headgear");
  }
  Check(renderer.ValidateDebugMessages(),"VI graphics validation");
}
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
    auto legacy=saved;auto cut=end-2;
    for(unsigned i=0;i<a.pigments.size();++i)cut=legacy.rfind(' ',cut-1);
    auto v28=saved;v28.erase(cut,end-2-cut);v28.replace(14,2,"28");
    Check(copy.Load(v28) && copy.Look()==a,"v28 must keep original swatches");
    auto badSource=saved;badSource.replace(cut+1,1,"6");
    Check(!copy.Load(badSource) && copy.Save()==saved,"Invalid colour source committed");
    for(unsigned i=0;i<a.sculpt.size()+a.portraitFields.size();++i)cut=legacy.rfind(' ',cut-1);
    legacy.erase(cut,end-2-cut);legacy.replace(14,2,"27");
    Check(copy.Load(legacy) && copy.Look()==a,"v27 identity or equipment changed");
    legacy.erase(cut,2);legacy.replace(14,2,"26");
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
  for(int i=0;i<10;++i) {
    rpg::Appearance a;a.sex=i<5?rpg::Sex::Male:rpg::Sex::Female;a.dye=4;a.hideHelm=true;
    a=rpg::portrait::all[i].Apply(a);
    Check(a.Valid() && a.hideHelm && a.dye==4,"Preset changed gear");
    rpg::Simulation s,copy;
    Check(s.SetAppearance(a) && copy.Load(s.Save()) && copy.Look()==a,"Portrait save round trip");
    a.mix=100;Check(a.MorphWeights()[35+a.secondPortrait]==1,"Second parent endpoint");
    a.mix=0;Check(a.MorphWeights()[35+a.portrait]==1,"First parent endpoint");
    a.secondPortrait=a.portrait;a.mix=45;
    Check(std::abs(a.MorphWeights()[35+a.portrait]-1)<.0001f,"Duplicate parent must not stack");
    for(unsigned j=0;j<a.portraitFields.size();++j) {
      auto invalid=a;invalid.*a.portraitFields[j]=a.limits[j]+1;
      Check(!s.SetAppearance(invalid),"Invalid portrait field accepted");
    }
  }
  rpg::Appearance young,old;young.age=0;old.age=100;
  Check(young.MorphWeights()[12]==1 && young.MorphWeights()[13]==0 && old.MorphWeights()[12]==0 && old.MorphWeights()[13]==1,"Age driver endpoints");
  const auto& archive=creator::Embedded();Check(archive.deltas.size()<24*1024*1024,"Morph storage budget");
  for(unsigned sex=0;sex<2;++sex)for(unsigned style=0;style<6;++style) {
    const auto mesh=creator::Hair(sex!=0,style);const auto detailed=visual::BuildMesh(mesh),reduced=visual::BuildMesh(visual::AttachmentMesh(mesh,2));
    Check(reduced.indices.size()<detailed.indices.size() && !detailed.vertices.empty(),"Hair LOD does not reduce geometry");
    for(const auto* cut:{&detailed,&reduced}) {
      // A braid alone is not coverage. Check the fitted underlayer on both
      // sides between the earlobe and collar in head-local coordinates.
      for(float side:{-1.f,1.f}) {
        const auto covered=std::any_of(cut->vertices.begin(),cut->vertices.end(),[side](const auto& v) {
          return v.color.z>.999f && v.position.y*.42f<0 && v.position.z*.26f<-.05f && side*v.position.x*.265f>.025f;
        });
        Check(covered,"Exposed strip between the scalp and nape");
      }
    }
  }
  for(unsigned index:{11u,12u,24u,25u}) {
    const auto brow=creator::Geometry(index);
    Check(std::all_of(brow.vertices.begin(),brow.vertices.end(),[](const auto& v){return v.color.w>1;}),
          "Classic eyebrow lost the facial morph binding");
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
 click(219,558+ui::Interface::sheetOffsetY);click(95,558+ui::Interface::sheetOffsetY);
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
 click(94,594+ui::Interface::sheetOffsetY);click(219,558+ui::Interface::sheetOffsetY);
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
 click(252,526+ui::Interface::sheetOffsetY);
 for(int i=0;i<22;++i)d.Step(g);
 Check(ui.fitting.Demonstrating() && ui.fitting.Pose(.2f,ClassId::Mage,true).authoredStrikeHeavy &&
   !g.State().Channeling() && !g.Scene().Player().outfit.shoulders && !g.Scene().Player().outfit.cloak,
   "Fitting demonstration leaked into gameplay");
 capture("attack");
 for(int i=0;i<90;++i)d.Step(g);
 Check(!ui.fitting.Demonstrating(),"Fitting pose did not release");
 click(153,526+ui::Interface::sheetOffsetY);Check(!ui.fitting.Trying(Item::Cloak) && !ui.fitting.Trying(Item::Shoulders),"Clear fitting");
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
   Check(renderer.StageDraws().strands==2,"Equipped headgear dropped the hair or brow pass");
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
 for(bool female:{false,true})for(int style=0;style<6;++style) {
   const bool freeEnds=female?style!=3:style==3;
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
 Check(s.Hero().Look().face[0]==initial.face[0]-1 && !s.Enabled(C::RedoAppearance),"Fine change did not branch history");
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
   Check(s.Hero().Look().age==initial.age,"Focus change committed an interrupted gesture");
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
 d.Click(game,C::Groom);
 for(int i=s.Hero().Look().hairstyle;i<6;++i)d.Click(game,C::Detail0Plus);
 const auto shaved=s.Hero().Save();
 d.Click(game,C::StudyHelm);
 for(int j=0;j<48;++j)d.Step(game);
 Check(s.PreviewOutfit().helm && s.Hero().Save()==shaved && s.PreviewOutfit().appearance.hairstyle==6,"Preview helmet mutated appearance or gear");
 capture("inspection-hair-shaved");
 for(int i=0;i<4;++i)d.Click(game,C::Detail0Minus);
 const auto waves=s.Hero().Save();
 Check(s.PreviewOutfit().helm && s.PreviewOutfit().appearance.hairstyle==2 && waves!=shaved,"Cannot change hair with helmet on");
 capture("inspection-hair-helmet");
 d.Click(game,C::StudyHelm);
 Check(!s.PreviewOutfit().helm && s.Hero().Save()==waves,"Helmet removal did not restore haircut");
 capture("inspection-hair-free");
 d.Click(game,C::Jaw);d.Click(game,C::ResetView);d.frame.client={640,330};
 for(int j=0;j<48;++j)d.Step(game);capture("inspection-full");
}
void ComboChecks() {
 using Id=rpg::ClassId;using Model=visual::BodyModel;using Motion=ui::StageMotion;
 using namespace DirectX;
 const auto distance=[](XMFLOAT3 a,XMFLOAT3 b){return XMVectorGetX(XMVector3Length(XMLoadFloat3(&a)-XMLoadFloat3(&b)));};
 for(auto id:{Id::Warrior,Id::Scout,Id::Mage,Id::Priest})for(auto model:{Model::Male,Model::Female}) {
   const bool shield=id==Id::Warrior;
   const auto form=rpg::WeaponFor(id).form;
   Motion take;take.Start(Motion::Mode::Chain,id,true,model,true,shield);
   const auto seq=take.Snapshot().sequence;
   Check(seq.length>288 && seq.length<1200,"Invalid combo clock");
   Check(seq.beats[0].ability==0 && seq.beats[1].ability==12 && seq.beats[2].ability==1,
         "Wrong skills in rehearsal");
   CharacterOutfit outfit;outfit.model=model;outfit.classId=id;outfit.shield=shield;
   CombatEffects fx;
   float wrist=0,elbow=0,tip=0,sleeve=10,plate=10;
   float looseSleeve=10;
   std::array<XMFLOAT3,3> accents{};
   int wristAt=0,elbowAt=0,tipAt=0,sleeveAt=0,plateAt=0;
   rpg::CombatChain chain;
   CharacterPose last{};
   for(int i=0;i<seq.length;++i) {
     if(i)take.Update(1.f/120,id,true);
     const auto current=take.Snapshot().sequence;
     Check(current.tick==i,"Skipped a rehearsal tick");
     const auto& beat=current.beats[current.Index()];
     if(i>beat.begin && i<beat.end) {
       const float advance=(beat.Time(i)-beat.Time(i-1))*ui::ComboTimeline::frequency/beat.rate;
       Check(advance>.65f && advance<1.35f,"Strike clock stalled or skipped near a contact marker");
     }
     chain.Advance(1.f/120);
     if(i==beat.begin && current.Index()>0) {
       Check(take.Pose().authoredStrikeWeight>.01f,"No interrupted recovery");
       if(id==Id::Mage)Check(take.Pose().heroSupport<.01f,"Mage closed support hand between casts");
     }
     if(i==beat.hit)Check(chain.Contact(11,beat.ability,0)==(beat.Heavy()?2:0),"Broken combat chain");
     const auto pose=BuildCharacterPose(0,0,shield,take.Pose(),form,model);
     if(id==Id::Warrior && i>beat.begin && i<=beat.hit)
       Check(std::abs(pose.bodyLift-last.bodyLift)<.013f,"Pelvis snapped during sword preparation");
     if(id==Id::Warrior && beat.ability==12 && i==beat.hit) {
       const auto p=pose.WeaponPoint(.90f),q=last.WeaponPoint(.90f);
       const auto velocity=XMLoadFloat3(&p)-XMLoadFloat3(&q);
       const auto edge=XMLoadFloat3(&pose.weaponRight);
       Check(XMVectorGetX(velocity)>.07f && XMVectorGetY(velocity)>.04f &&
             std::abs(XMVectorGetX(XMVector3Dot(XMVector3Normalize(velocity),edge)))>.88f,
             "Return cut lost its rising edge at contact");
     }
     if(i==(seq.ranged?beat.release:beat.hit))accents[current.Index()]=pose.WeaponPoint(.7f);
     if(i) {
       for(unsigned side=0;side<2;++side) {
         const float d=distance(last.arms[side].end,pose.arms[side].end);
         const float bend=distance(last.arms[side].joint,pose.arms[side].joint);
         if(id==Id::Warrior && side==1 && beat.ability==12 && i<beat.begin+12)
           Check(bend<.15f,"Sword elbow flipped during the transition to the return cut");
         if(d>wrist){wrist=d;wristAt=i;}
         if(bend>elbow){elbow=bend;elbowAt=i;}
       }
       const float end=distance(last.WeaponPoint(.9f),pose.WeaponPoint(.9f));
       if(end>tip){tip=end;tipAt=i;}
     }
     last=pose;
     const auto& left=pose.arms[0];
     const auto axis=XMLoadFloat3(&pose.weaponDirection);
     const auto socket=pose.WeaponPoint(0);
     const auto center=XMLoadFloat3(&socket);
     const float bottom=id==Id::Mage?-.724f:id==Id::Scout?-.57f:-.083f;
     const float top=id==Id::Mage?.918f:id==Id::Scout?.57f:id==Id::Priest?.38f:.93f;
     for(int j=0;j<=24;++j) {
       const auto point=XMVectorLerp(XMLoadFloat3(&left.joint),XMLoadFloat3(&left.end),j/24.f);
       const auto rel=point-center;
       const float along=std::clamp(XMVectorGetX(XMVector3Dot(rel,axis)),bottom,top);
       const float gap=XMVectorGetX(XMVector3Length(rel-axis*along));
       if(gap<sleeve){sleeve=gap;sleeveAt=i;}
       if(pose.staffGripWeight<=.05f)looseSleeve=std::min(gap,looseSleeve);
     }
     if(shield) {
       const auto frame=ShieldMount(pose,BuildHandPose(pose,0,true,true,0));
       const auto local=XMMatrixInverse(nullptr,frame);
       for(int j=0;j<=100;++j) {
         const auto p=XMVector3TransformCoord(center+axis*(-.08f+.0101f*j),local);
         const auto outside=XMVectorMax(XMVectorAbs(p-XMVectorSet(-.035f,-.037f,.1495f,0))-
           XMVectorSet(.276f,.377f,.0255f,0),XMVectorZero());
         const float gap=XMVectorGetX(XMVector3Length(outside));
         if(gap<plate){plate=gap;plateAt=i;}
       }
     }
   }
   Check(distance(accents[0],accents[1])>.16f,"Quick and alternate attacks look identical");
   for(int hz:{30,60,144,1000}) {
     Motion playback;playback.Start(Motion::Mode::Chain,id,true,model,true,shield);
     for(int f=0;f<hz*3/2;++f)playback.Update(1.f/hz,id,true);
     Check(playback.Snapshot().sequence.tick==180,"Combo tempo depends on display refresh");
   }
   for(unsigned j:{2u,0u,1u}) {
     take.Seek(seq.Marker(j),id,true);
     const auto snapshot=take.Snapshot();
     Check(snapshot.held && snapshot.sequence.Index()==j && snapshot.phase==seq.Marker(j),"Missed combo marker");
     const auto pose=BuildCharacterPose(0,0,shield,take.Pose(),form,model);
     Check(distance(pose.WeaponPoint(.7f),accents[j])<.0001f,"Seek changed the weapon pose");
     ui::SampleCombo(take,outfit,{},.2f,fx);
     Check(seq.ranged?fx.BurstCount()>0:fx.TrailCount()>0,"Missing release or trail");
     take.Refit(id,true,false,false);take.Refit(id,true,true,shield);
     const auto fitted=BuildCharacterPose(0,0,shield,take.Pose(),form,model);
     Check(take.Snapshot().held && distance(fitted.WeaponPoint(.7f),accents[j])<.0001f,"Outfit refit drift");
     take.Update(.05f,id,true);
     Check(take.Snapshot().phase==snapshot.phase,"Paused combo changed phase");
   }
   take.Seek(0,id,true);ui::SampleCombo(take,outfit,{},0,fx);
   Check(!fx.TrailCount() && !fx.BurstCount(),"Rewind left stale emitters");
   if(model==Model::Male)std::cout<<"ID "<<int(id)<<" frames "<<seq.length<<" wrist "<<wrist<<"@"<<wristAt
     <<" elbow "<<elbow<<"@"<<elbowAt<<" tip "<<tip<<"@"<<tipAt<<" arm "<<sleeve<<"@"<<sleeveAt<<" shield "<<plate<<"@"<<plateAt<<" free sleeve "<<looseSleeve<<std::endl;
   Check(wrist<.20f && elbow<.20f && tip<.52f,"Discontinuous combo handoff");
   if(id==Id::Warrior)
     Check(wrist<.109f && elbow<.11f && tip<.31f,"Sword combo snapped between guards");
   if(shield)Check(plate>.10f,"Blade swept across shield rim");
   if(id==Id::Mage)Check(looseSleeve>.129f,"Staff crossed released sleeve");
 }
}
void HeroAtlas() {
 using Id=rpg::ClassId;using M=ui::StageMotion::Mode;using A=hero::Action;
 const auto bytes=hero::Embedded();
 const auto rejects=[](std::string_view data) {
   try {hero::Decode(data);}catch(const std::runtime_error&){return true;}return false;
 };
 Check(rejects(bytes.substr(0,bytes.size()-1)) && rejects(bytes.substr(4)),"Accepted a corrupt hero bank");
 std::string broken(bytes);broken[24]=0;broken[25]=0;
 Check(rejects(broken),"Accepted an empty take");
 Check(bytes.substr(0,4)=="HMA5","Client still bundles the old motion atlas");
 // Damage an interior sample. The loop seam must remain intact so that
 // only per-channel validation can reject the corrupted frame.
 constexpr auto key=16+28+sizeof(hero::Pose);
 for(auto channel:{offsetof(hero::Pose,nock),offsetof(hero::Pose,guard)}) {
   broken.assign(bytes);
   const auto length=channel==offsetof(hero::Pose,nock)?sizeof(float):4*sizeof(float);
   broken.replace(key+channel,length,length,'\0');
   Check(rejects(broken),"Invalid guard or bow accepted");
 }
 broken.assign(bytes);
 const float invalid=1.6f;
 broken.replace(key+offsetof(hero::Pose,expression),sizeof(float),reinterpret_cast<const char*>(&invalid),sizeof(float));
 Check(rejects(broken),"Accepted invalid eyelid closure");
 const auto& pair=hero::Pair();
 using Cue=hero::Cue;
 Check(pair.hero.keys.size()==116 && pair.Frame(Cue::Block)==39 && pair.Frame(Cue::Counter)==77 &&
       pair.Descend(pair.Frame(Cue::Reaction))[1]<-.3f,"Lost paired clash tracks");
 const auto trailer=8*sizeof(unsigned)+pair.hero.keys.size()*(sizeof(hero::Pose)+sizeof(hero::Clash::Response));
 broken.assign(bytes);broken.replace(bytes.size()-trailer+sizeof(unsigned),sizeof(unsigned),sizeof(unsigned),'\0');
 Check(rejects(broken),"Accepted a disordered clash cue");
 broken.assign(bytes);broken.replace(bytes.size()-sizeof(float),sizeof(float),sizeof(float),'\xff');
 Check(rejects(broken),"Accepted nonfinite opponent animation");
 const auto& shot=hero::Get(animation::HeroStyle(Id::Scout),A::Attack);
 const auto& ward=hero::Get(animation::HeroStyle(Id::Warrior),A::Ward);
 Check(shot.At(shot.Marker(1)).nock-shot.At(0).nock>.36f &&
       shot.At(shot.Marker(2)).nock<.25f,"Draw or release missing from scout take");
 const auto a=ward.At(0),b=ward.At(ward.Marker(1));
 Check(std::abs(a.guard.x*b.guard.x+a.guard.y*b.guard.y+a.guard.z*b.guard.z+a.guard.w*b.guard.w)<.998f,
       "Shield does not turn during Ward");
 const auto dist=[](auto a,auto b) {return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);};
 Check(dist(a.drape[2],b.drape[2])>.03f,"Ward lost its authored mantle");
 const DirectX::XMFLOAT3 zero{};
 unsigned solved=0;
 for(auto id:{Id::Warrior,Id::Scout,Id::Mage,Id::Priest}) {
   const int style=animation::HeroStyle(id);
   for(unsigned i=0;i<unsigned(A::Count);++i) {
     const auto& clip=hero::Get(style,A(i));
     if(clip.loop) {
       Check(dist(clip.At(-.125f).side[0].reach,clip.At(.875f).side[0].reach)<1e-5f,"Loop seam");
       if(i)Check(std::abs(clip.Marker(0)-clip.Marker(1))==.5f,"Incorrect stance offset");
     } else Check(clip.Marker(0)<clip.Marker(1) && clip.Marker(1)<clip.Marker(2),"Event order");
   }
   const auto& idle=hero::Get(style,A::Idle);
   auto body=animation::Idle(0);
   ui::PreviewWeapon(id).Apply(body,animation::AuthoredWeaponController{},0,true);
   body.face={};body.authoredBlend=1;
   float blink=0,glance=0;
   for(unsigned f=0;f<idle.keys.size();++f) {
     body.authoredClock=f/idle.Frames()*motion::tau/1.8f;
     body.lookAuthority=0;
     const auto face=BuildCharacterPose(0,0,!style,body,rpg::WeaponFor(id).form).expression;
     blink=std::max(blink,face.blink);glance=std::max(glance,std::abs(face.eyeYaw));
     body.lookAuthority=1;
     const auto tracking=BuildCharacterPose(0,0,!style,body,rpg::WeaponFor(id).form).expression;
     Check(std::abs(tracking.eyeYaw)<1e-5f && tracking.blink==face.blink,"Authored eyes overrode a live target");
   }
   Check(blink>.99f && glance>.085f,"Missing idle eye performance");
   body.expressionMix=0;body.lookAuthority=0;body.face.blink=.25f;
   Check(BuildCharacterPose(0,0,!style,body,rpg::WeaponFor(id).form).expression.blink==.25f,"Expression inspector overrides lost");
   // The event frame is shared with gameplay, independent of preview speed.
   for(bool heavy:{true,false}) {
     const ui::PreviewWeapon rig(id);
     animation::AuthoredWeaponController weapon;
     const float impact=style?combat::StrokeStart(heavy):combat::Contact(heavy);
     rig.Advance(weapon,1.f/120,impact,heavy,true,1,int(heavy));
     const auto& take=hero::Get(style,heavy?A::Power:A::Attack);
     const auto expected=take.At(take.Marker(1));
     Check(dist(weapon.heroStroke.side[1].reach,expected.side[1].reach)<.0001f,"Wrong impact frame");
     rig.Advance(weapon,1.f/120,0,!heavy,true,1,int(!heavy));
     Check(dist(weapon.heroStroke.side[1].reach,expected.side[1].reach)<.002f,"Interruption lost loaded hand");
   }
   for(auto model:{visual::BodyModel::Male,visual::BodyModel::Female})
   for(auto mode:{M::Attack,M::Quick,M::Ward,M::Stagger,M::Dodge,M::Jump,M::Run}) {
     ui::StageMotion study;study.Start(mode,id,true,model);
     CharacterPose last{};
     float peak=0,turn=0,elbow=0,release=0,settle=0;
     int where=0,spin=0;
     for(int frame=0;frame<288;++frame) {
       if(frame)study.Update(1.f/120,id,true);
       const auto& s=study.Pose();
       Check(s.heroStyle==style,"Incorrect hero binding");
       const auto p=BuildCharacterPose(0,0,id==Id::Warrior,s,rpg::WeaponFor(id).form,model);
       ++solved;
       for(int k=0;k<2;++k) {
         const auto& arm=p.arms[k];const auto& leg=p.legs[k];
         Check(std::abs(dist(arm.root,arm.joint)-CharacterPose::upperArm)<.0002f &&
               std::abs(dist(arm.joint,arm.end)-CharacterPose::forearm)<.0002f,"Arm extension");
         Check(std::abs(dist(leg.root,leg.joint)-CharacterPose::thigh)<.0002f &&
               std::abs(dist(leg.joint,leg.end)-CharacterPose::shin)<.0002f,"Leg extension");
         if(frame) {
           const float speed=dist(last.arms[k].end,arm.end);
           if(speed>peak){peak=speed;where=frame;}
           if(std::abs(frame-study.Snapshot().moment*287)<=2)release=std::max(release,speed);
           elbow=std::max(elbow,dist(last.arms[k].joint,arm.joint));
         }
       }
       Check(std::abs(dist(p.weaponDirection,zero)-1)<.001f &&
         std::abs(dist(p.weaponRight,zero)-1)<.001f,"Invalid grip axes");
       if(frame) {
         const float delta=dist(last.weaponDirection,p.weaponDirection);
         if(delta>turn){turn=delta;spin=frame;}
         if(frame>=245)settle=std::max(settle,delta);
       }
       last=p;
     }
     if(model==visual::BodyModel::Male)
       std::cout<<"style "<<style<<" mode "<<int(mode)<<" wrist "<<peak<<" @"<<where<<" elbow "<<elbow<<" turn "<<turn<<" @"<<spin<<" release "<<release<<'\n';
     Check(settle<.06f,"Weapon flipped on return to idle");
     Check(peak<.20f && elbow<.23f && turn<.35f,"Hero joint discontinuity");
     if(id==Id::Scout && (mode==M::Attack || mode==M::Quick))
       Check(release<.10f,"Wrist snapped at arrow release");
     const auto view=study.Snapshot();
     const bool duel=mode==M::Ward && id==Id::Warrior;
     Check(view.MarkerCount()==(duel?2:1),"Unrelated action received a reply cue");
     if(duel) {
       Check(view.reply>view.moment && view.reply<1,"Reply cue out of order");
       study.Seek(view.reply,id,true);
       Check(animation::Perform(study.Pose(),0).counter>.95f,"Reply cue missed the swing");
     }
     study.Seek(view.moment,id,true);
     auto s=study.Pose();
     auto weight=animation::Perform(s,s.flightPhase);
     if(mode==M::Attack || mode==M::Quick || mode==M::Ward || mode==M::Stagger) {
       Check(weight.action>.95f,"Key pose missed action");
       const auto a=BuildCharacterPose(0,0,id==Id::Warrior,s,rpg::WeaponFor(id).form,model);
       s.heroStyle=-1;
       const auto b=BuildCharacterPose(0,0,id==Id::Warrior,s,rpg::WeaponFor(id).form,model);
       Check(dist(a.arms[1].end,b.arms[1].end)+dist(a.arms[0].end,b.arms[0].end)>.09f,"Hero take was invisible");
     }
   }
 }
 std::cout<<"PASS: "<<solved<<" hero frames"<<std::endl;
}
void MotionReview(Renderer& renderer,const std::filesystem::path& root) {
 using C=ui::CharacterSelection::Control;using Motion=ui::StageMotion;using Mode=Motion::Mode;
 for(auto school:{rpg::ClassId::Warrior,rpg::ClassId::Scout,rpg::ClassId::Mage,rpg::ClassId::Priest}) {
   for(auto mode:{Mode::Run,Mode::Dodge,Mode::Jump,Mode::Attack,Mode::Quick,Mode::Ward,Mode::Stagger}) {
     Motion model;model.Start(mode,school,true);
     for(int i=0;i<90;++i)model.Update(1.f/120,school,true);
     for(int hz:{30,60,144,1000}) {
       Motion playback;playback.Start(mode,school,true);
       for(int i=0;i<hz*3/4;++i)playback.Update(1.f/hz,school,true);
       // 750 ms ends halfway through the 23rd frame at 30 Hz.
       playback.Update(float(hz*3%4)/(4*hz),school,true);
       const auto same=[&]() {
         const auto& a=playback.Pose();const auto& b=model.Pose();
         return playback.Snapshot().phase==model.Snapshot().phase && a.hair.tipLift==b.hair.tipLift &&
           a.authoredStrikeWeight==b.authoredStrikeWeight && a.authoredPhase==b.authoredPhase;
       };
       Check(same(),"Take depends on display refresh");
       playback.Seek(.9f,school,true);playback.Seek(model.Snapshot().phase,school,true);
       playback.Update(.05f,school,true);
       Check(same() && playback.Snapshot().held,"Seek lost a spring or advanced while frozen");
     }
     if(mode==Mode::Jump) {
       Check(model.Snapshot().height>1 && model.Pose().air>.9f,"Missing jump apex");
       model.Seek(131.f/287,school,true);Check(model.Pose().landing>.95f && model.Snapshot().height==0,"Missing landing");
     }
     if(mode==Mode::Run) {
       Check(model.Pose().travel>.7f && model.Pose().hair.tipBack>.03f,"Run without follow-through");
       float separation=0,lift=0;
       for(int i=0;i<70;++i) {
         const auto& p=model.Pose();
         Check(p.feetActive,"Lost flat-floor contacts");
         separation=std::max(separation,std::abs(p.feet[0].z-p.feet[1].z));
         lift=std::max(lift,std::max(p.feet[0].y,p.feet[1].y));
         model.Update(1.f/120,school,true);
       }
       Check(separation>.34f && lift>.24f,"Run has no planted stride");
     }
     if(mode==Mode::Dodge)Check(model.Snapshot().side>.4f && std::abs(model.Pose().bank)>.1f,"Missing lateral transfer");
     if(mode==Mode::Attack)Check(model.Pose().authoredStrikeWeight>.25f,"Class weapon take missing");
   }
 }
 auto owner=std::make_unique<Game>();auto& g=*owner;g.Initialize();
 g.ChooseCharacter(root/"profiles"/std::to_string(GetTickCount64())/"motion.save");Driver d;d.Step(g);
 d.Click(g,C::Create);d.Click(g,C::Class5);d.Click(g,C::Next);d.Click(g,C::Female);d.Click(g,C::Preset1);
 const auto& selection=g.Selection();
 const auto before=selection.Hero().Save();
 const auto capture=[&](const char* file) {
   d.frame.client={961,443};
   for(int i=0;i<36;++i)d.Step(g);
   Check(renderer.BeginFrame(),"Motion frame");g.Render(renderer);
   Check(renderer.Capture((root/file).wstring()) && renderer.EndFrame(false),"Motion capture");
 };
 const auto seek=[&](float fraction) {
   d.Point(C::StudySeek,fraction);d.frame.down[VK_LBUTTON]=true;d.Step(g);
   d.frame.down[VK_LBUTTON]=false;d.Step(g);Check(selection.PreviewStage().motion.held,"Scrub did not hold");
 };
 d.Click(g,C::Dress2);
 for(auto c:{C::StudyQuick,C::StudyWard,C::StudyStagger}) {
   d.Click(g,c);d.Click(g,C::StudySlow);d.Click(g,C::StudyMoment);
   const auto v=selection.PreviewStage().motion;
   Check(v.slow && v.held && v.phase==v.moment,"Motion cue did not freeze");
   d.Key(g,VK_LEFT);Check(selection.PreviewStage().motion.phase<v.phase,"Accent did not focus timeline");
   d.Click(g,C::StudyHold);
   for(int i=0;i<12;++i)d.Step(g);
   const auto later=selection.PreviewStage().motion;
   Check(later.slow && !later.held && later.phase>v.phase && later.phase<v.phase+.04f,"Lost slow play");
 }
 d.Click(g,C::StudyChain);
 Check(selection.PreviewStage().motion.mode==Mode::Chain && selection.Enabled(C::Beat0),"Missing attack chain");
 const auto chain=selection.PreviewStage().motion.sequence;
 d.Click(g,C::Beat1);
 Check(selection.PreviewStage().motion.held && selection.PreviewStage().motion.phase==chain.Marker(1),"Second skill did not seek");
 d.Click(g,C::StudyMoment);Check(selection.PreviewStage().motion.phase==chain.Marker(2),"Next accent missed heavy attack");
 d.Click(g,C::StudyMoment);Check(selection.PreviewStage().motion.phase==chain.Marker(0),"Accent did not wrap");
 d.Click(g,C::StudySlow);d.Click(g,C::StudyHold);
 for(int i=0;i<8;++i)d.Step(g);
 Check(selection.PreviewStage().motion.phase>chain.Marker(0) && selection.Hero().Save()==before,"Chain changed hero");
 d.Click(g,C::StudyRun);seek(.33f);
 Check(!selection.Enabled(C::Beat2),"Inactive combo intercepted clicks");
 const auto frozen=selection.PreviewStage();
 d.Click(g,C::Right);d.Click(g,C::Right);d.Click(g,C::Right);d.Click(g,C::LightSky);capture("motion-run.png");
 Check(frozen.body.hair.tipBack==selection.PreviewStage().body.hair.tipBack && frozen.yaw!=selection.PreviewStage().yaw,"Orbit moved held pose");
 d.Click(g,C::StudyJump);seek(.29f);capture("motion-flight.png");
 Check(selection.PreviewStage().motion.height>1,"Flight seek");
 d.Key(g,VK_RIGHT);const auto after=selection.PreviewStage().motion.phase;
 d.Key(g,VK_LEFT);Check(selection.PreviewStage().motion.phase<after,"Frame backward");
 seek(.46f);capture("motion-brace.png");
 d.Click(g,C::StudyDodge);seek(.36f);capture("motion-dodge.png");
 d.Click(g,C::StudyAttack);seek(.26f);d.Click(g,C::StudyTorso);d.Click(g,C::StudyHelm);
 capture("motion-cowl.png");
 Check(selection.PreviewStage().outfit.helm && selection.PreviewStage().motion.held && !selection.PreviewStage().effects &&
       selection.Hero().Save()==before,"Stage study dirtied a draft or emitted effects");
 d.Click(g,C::StudyHold);Check(!selection.PreviewStage().motion.held,"Could not resume");
 d.frame.focused=false;d.Step(g);d.frame.focused=true;d.Step(g);
 Check(selection.PreviewStage().motion.mode==Mode::Rest && !selection.Enabled(C::StudySeek),"Suspended take survived focus loss");
 d.Click(g,C::Male);d.Click(g,C::Preset3);d.Click(g,C::StudyAttack);seek(.28f);
 d.Click(g,C::Closeup);capture("motion-beard.png");
 d.Click(g,C::ResetView);
 Check(!selection.PreviewStage().outfit.helm && selection.PreviewStage().motion.mode==Mode::Rest,"Reset left a preview helmet");
 d.Click(g,C::Preset0);d.Click(g,C::StudyExpression);seek(.26f);
 const auto smile=selection.PreviewStage();
 Check(smile.body.face.smile>.85f && smile.body.face.yaw>.25f,"Missing smile or eye pursuit");
 capture("motion-smile.png");
 seek(.68f);Check(selection.PreviewStage().body.face.focus>.8f && selection.PreviewStage().body.face.yaw<-.2f,"Missing expression transition");
 capture("motion-focus.png");
 d.Click(g,C::Colors);d.Click(g,C::Pigments);
 const auto base=selection.Hero().Look();
 Check(selection.AppearancePage()==11 && selection.Enabled(C::Detail5Plus),"Missing male pigment controls");
 for(int row=0;row<6;++row) {
   d.Click(g,C(int(C::Detail0Plus)+2*row));auto changed=base;changed.pigments[row]++;
   Check(selection.Hero().Look()==changed,"Pigment changed a different field");
   d.Click(g,C::UndoAppearance);Check(selection.Hero().Look()==base,"Pigment did not undo");
 }
 d.Click(g,C::Detail5Plus);d.Click(g,C::Detail4Minus);d.Click(g,C::LightFire);
 capture("motion-pigments.png");
 d.Click(g,C::Pigments);d.Click(g,C::Hair3);const auto recolored=selection.Hero().Look();
 Check(recolored.hair==3 && !recolored.pigments[rpg::Appearance::Hair] && recolored.pigments[rpg::Appearance::Beard]==2,"Base hair swatch erased independent tint");
 d.Click(g,C::Female);d.Click(g,C::Pigments);
 Check(!selection.Enabled(C::Detail5Plus) && selection.Enabled(C::Detail4Plus),"Inapplicable pigment controls");
 d.Click(g,C::Cancel);Check(!selection.Enabled(C::StudyHelm) && !selection.Enabled(C::Pigments),"Editor controls leaked");
}
void ShieldStudy(Renderer& renderer,const std::filesystem::path& root) {
 using C=ui::CharacterSelection::Control;
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 game.ChooseCharacter(root/"profiles"/std::to_string(GetTickCount64())/"shield.save");
 Driver d;d.Step(game);
 for(auto c:{C::Create,C::Class0,C::Next,C::Preset3,C::Dress2,C::StudyWard,C::StudyMoment})d.Click(game,c);
 const auto& selection=game.Selection();
 const auto first=selection.PreviewStage();
 Check(first.outfit.shield && first.motion.held && first.motion.phase==first.motion.moment && first.motion.reply>0,
       "Warrior editor did not hold shield contact");
 const auto profile=selection.Hero().Save();
 for(int i=0;i<2;++i) {
   d.frame.client={961,443};for(int j=0;j<36;++j)d.Step(game);
   const auto stage=selection.PreviewStage();
   Check(stage.motion.held && stage.motion.phase==first.motion.Marker(i),"Incorrect shield accent");
   Check(renderer.BeginFrame(),"Shield study frame");game.Render(renderer);
   Check(renderer.Capture((root/(i?"reply.png":"block.png")).wstring()) && renderer.EndFrame(false),"Shield study capture");
   d.Click(game,C::StudyMoment);
 }
 Check(selection.PreviewStage().motion.phase==first.motion.moment && selection.Hero().Save()==profile,
       "Shield study failed to wrap or changed profile");
}
void Wizard(Renderer& renderer,const std::filesystem::path& root) {
 using C=ui::CharacterSelection::Control;auto owner=std::make_unique<Game>();auto& g=*owner;g.Initialize();g.ChooseCharacter(root/"profiles"/std::to_string(GetTickCount64())/"patrol.save");Driver d;d.Step(g);
 d.Click(g,C::Create);d.Click(g,C::Next);
 Check(g.Selection().Hero().Look()==rpg::portrait::all[0].Apply({}),"New character did not start from Portraits II");
 d.Click(g,C::Female);
 Check(g.Selection().Hero().Look()==rpg::portrait::all[5].Apply(g.Selection().Hero().Look()),"Paired female portrait missing");
 for(int i=0;i<40;++i)d.Step(g);
 d.Click(g,C::Eyes);d.Click(g,C::IrisDetail);
 for(int i=0;i<40;++i)d.Step(g);
 Check(renderer.BeginFrame(),"Eye inspector frame");g.Render(renderer);
 Check(renderer.Capture((root/"editor-10.png").wstring()) && renderer.EndFrame(false),"Eye inspector capture");
 d.Click(g,C::Neutral);d.Click(g,C::Colors);d.Click(g,C::AppearanceNext);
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
 d.Click(g,C::Preset0);
 Check(g.Selection().Hero().Look()==rpg::portrait::all[0].Apply({}) && g.Selection().AppearancePage()==7,"Named look was not applied");
 d.Click(g,C::Detail2Plus);Check(g.Selection().Hero().Look().mix==25,"Blend step");
 d.Click(g,C::UndoAppearance);Check(g.Selection().Hero().Look().mix==20,"Blend undo");
 for(int i=4;i<=9;++i) {
   d.Click(g,C(int(C::Colors)+i));
   Check(g.Selection().AppearancePage()==i,"Portrait tab not reachable");
   for(int j=0;j<24;++j)d.Step(g);
   Check(renderer.BeginFrame(),"Portrait editor begin");g.Render(renderer);
   Check(renderer.Capture((root/("editor-"+std::to_string(i)+".png")).wstring()) && renderer.EndFrame(false),"Portrait editor capture");
 }
 d.Click(g,C::Detail4Plus);Check(g.Selection().Hero().Look().moustache==2,"Groom edit");
 d.Click(g,C::Eyes);d.Click(g,C::IrisDetail);d.Click(g,C::Detail4Plus);
 Check(g.Selection().AppearancePage()==10 && g.Selection().Hero().Look().pupil==54,"Iris detail subpage");
 d.Click(g,C::IrisDetail);d.Click(g,C::Groom);
 d.Click(g,C::Female);Check(!g.Selection().Enabled(C::Detail4Plus),"Hidden facial hair control still active");
 d.Click(g,C::Preset0);Check(g.Selection().Hero().Look().beard==0,"Preset inherited beard");
 d.Click(g,C::Male);d.Click(g,C::Preset1);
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
  const auto helmet=draw(neutral,"helm-daylight",true,false,&sky);
  auto greying=neutral;greying.silver=48;
  const auto mixed=draw(greying,"helm-salt",true,false,&sky);
  greying.silver=100;
  Check(mixed!=helmet && mixed!=draw(greying,"helm-silver",true,false,&sky),"Silver control lost its range under steel");
  Check(helmet!=draw(dyed,"helm-dyed",true,false,&sky),"Missing colour under headgear");
  Check(renderer.StageDraws().strands==2,"Helmet suppressed the chosen hair or brows");
  auto bald=neutral;bald.hairstyle=6;
  const auto bareRim=draw(bald,"helm-shaved",true,false,&sky);
  Check(renderer.StageDraws().strands==1 && bareRim!=helmet,"Helmet made the default cut indistinguishable from shaved");
  for(int style=1;style<6;++style) {
    auto cut=neutral;cut.hairstyle=style;
    Check(draw(cut,"helm-style-"+std::to_string(style),true,false,&sky)!=bareRim &&
          renderer.StageDraws().strands==2,"Helmet hid a selectable hairstyle");
  }
  std::string last;
  for(int i=0;i<5;++i) {
    auto a=rpg::portrait::Preset(neutral.sex,i).Apply(neutral);
    const auto pixels=draw(a,"portrait-"+std::to_string(i+1),false,false,&hall);
    Check(pixels!=warm && pixels!=last,"Named portrait rendered as default or previous look");
    last=pixels;
  }
  auto shaved=neutral;shaved.hairstyle=6;
  Check(draw(shaved,"shaved",false,false,&hall)!=warm && renderer.StageDraws().strands==1,"Shaved head lost brows or retained hair");
  for(unsigned k=0;k<41;++k) {
   auto look=neutral;if(k<12)look.face[k]=100;else if(k==12)look.age=0;else if(k==13)look.age=100;
   else if(k==14)look.scarAmount=100;else if(k==15)look.scarBrowAmount=100;
   else if(k==16)look.planes=100;else if(k<=35)look.sculpt[k-17]=100;else look.portrait=k-35;
   Check(draw(look,"channel-"+std::to_string(k))!=baseline,"Authored morph channel has no rendered effect");
  }
  for(int k=1;k<3;++k){auto look=neutral;look.iris=k;Check(draw(look,"iris-"+std::to_string(k))!=baseline,"Iris selection has no rendered effect");}
  for(auto member:{&rpg::Appearance::pupil,&rpg::Appearance::heterochromia,&rpg::Appearance::weathering,
                   &rpg::Appearance::freckles,&rpg::Appearance::lipTint,&rpg::Appearance::rouge,&rpg::Appearance::skinGrain}) {
    auto a=neutral;a.otherEye=2;a.*member=100;
    Check(draw(a,"material")!=baseline,"Inactive eye or complexion control");
  }
  for(int offset:{-100,100}) {
    auto a=neutral;a.sculpt[3]=offset;
    const auto key=offset<0?"narrow":"wide";
    Check(draw(a,std::string(key)+"-blink",false,true)!=draw(a,key),"Eye spacing broke eyelid animation");
  }
  auto changed=neutral;changed.face[0]=100;changed.age=100;changed.scarAmount=100;changed.scarBrowAmount=100;
  Check(draw(changed,"blink",false,true)!=draw(changed,"open"),"Morphed face lost eyelid animation");
  draw(changed,"helmet",true);Check(draw(neutral,"restored")==baseline,"Appearance leaked into the next portrait");
  const auto restored=renderer.StageDraws();
  Check(restored.shadow+restored.color+restored.strands==0,"Standard portraits inherited stage work");
 }
}
}
int main(int argc,char** argv){try {
  ComboChecks();
  if(argc==2 && std::string_view(argv[1])=="--combo")return 0;
  HeroAtlas();FittedMeshes();
  if(argc==2 && std::string(argv[1])=="--heroes")return 0;
  Persistence();const auto root=std::filesystem::current_path()/"creator-review";std::filesystem::create_directories(root);
  CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);Win32Window window;Check(window.Create(GetModuleHandleW(nullptr),1280,720,L"Character creator verification",false),"Hidden verification window");
  Renderer renderer;if(!renderer.Initialize(window.GetHandle(),1280,720)){std::wcerr<<renderer.Error()<<'\n';return 1;}
  if(argc==2 && std::string_view(argv[1])=="--groom") {
    HairReview(renderer,root);CoUninitialize();return 0;
  }
  if(argc==2 && std::string_view(argv[1])=="--atlas") {
    AtlasReview(renderer,root);CoUninitialize();return 0;
  }
  if(argc==2 && (std::string(argv[1])=="--character-profile" || std::string(argv[1])=="--character-profile-long")){
    CharacterProfile(renderer,root,std::string(argv[1])=="--character-profile"?360:3600);
    CoUninitialize();return 0;
  }
  ShieldStudy(renderer,root);
  Backdrop(renderer,root);Wardrobe(renderer,root);GearPoses(renderer,root);HairResponse(renderer,root);
  Wizard(renderer,root);MotionReview(renderer,root);Inspection(renderer,root);Portraits(renderer,root);IsolatedChannels(renderer,root);Check(renderer.ValidateDebugMessages(),"Final creator debug validation");CoUninitialize();
  std::cout<<"PASS: creator archive, 41 individually rendered channels per sex, hair LODs, iris patterns, blink/helmet/portrait isolation, save migration/rejection, wizard/undo\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
