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

namespace {
void Check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::string Bytes(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
void Persistence() {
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
 void Step(Game& g){input.Update(frame);g.Update(1./60,input,0);}
 void Click(Game& g,ui::CharacterSelection::Control c){const auto r=ui::CharacterSelection::Bounds(c);frame.client={LONG(r.x+r.w/2),LONG(r.y+r.h/2)};frame.down[VK_LBUTTON]=true;Step(g);frame.down[VK_LBUTTON]=false;Step(g);}
};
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
 d.Click(g,C::Name);d.frame.down['A']=true;d.Step(g);d.frame.down['A']=false;d.Step(g);
 d.Click(g,C::Confirm);Check(g.Selection().State()==ui::CharacterSelection::Status::Saved && g.Selection().Hero().Look()==expected,"Wizard confirmation lost identity");
 const auto file=g.Selection().SaveFile();rpg::Simulation loaded;Check(loaded.Load(Bytes(file)) && loaded.Look()==expected,"Wizard did not persist full identity");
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
void IsolatedChannels(Renderer& renderer,const std::filesystem::path& root) {
 for(unsigned sex=0;sex<2;++sex) {
  rpg::Appearance neutral;neutral.sex=sex?rpg::Sex::Female:rpg::Sex::Male;
  const auto draw=[&](rpg::Appearance look,const std::string& name,bool helmet=false,bool blink=false) {
   auto outfit=CharacterOutfit::From(rpg::Inventory{},rpg::ClassId::Warrior,look);outfit.helm=helmet;
   animation::Sample motion;if(blink)motion.face.blink=1;
   Check(renderer.BeginFrame() && renderer.BeginPortrait(.15f,0,.7f,1,1,false,visual::ModelScale(outfit.model)),"Isolated portrait begin");
   DrawCharacter(renderer,{0,0},0,0,{.4f,.45f,.5f,1},0,0,outfit,motion,1);
   const auto file=root/(std::string(sex?"female-":"male-")+name+".png");
   Check(renderer.EndPortrait() && renderer.Capture(file.wstring()) && renderer.EndFrame(false),"Isolated portrait capture");return Bytes(file);
  };
  const auto baseline=draw(neutral,"neutral");
  for(unsigned k=0;k<16;++k) {
   auto look=neutral;if(k<12)look.face[k]=100;else if(k==12)look.age=0;else if(k==13)look.age=100;
   else if(k==14)look.scarAmount=100;else look.scarBrowAmount=100;
   Check(draw(look,"channel-"+std::to_string(k))!=baseline,"Authored morph channel has no rendered effect");
  }
  for(int k=1;k<3;++k){auto look=neutral;look.iris=k;Check(draw(look,"iris-"+std::to_string(k))!=baseline,"Iris selection has no rendered effect");}
  auto changed=neutral;changed.face[0]=100;changed.age=100;changed.scarAmount=100;changed.scarBrowAmount=100;
  Check(draw(changed,"blink",false,true)!=draw(changed,"open"),"Morphed face lost eyelid animation");
  draw(changed,"helmet",true);Check(draw(neutral,"restored")==baseline,"Appearance leaked into the next portrait");
 }
}
}
int main(){try {
  Persistence();const auto root=std::filesystem::current_path()/"creator-review";std::filesystem::create_directories(root);
  CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);Win32Window window;Check(window.Create(GetModuleHandleW(nullptr),1280,720,L"Character creator verification",false),"Hidden verification window");
  Renderer renderer;if(!renderer.Initialize(window.GetHandle(),1280,720)){std::wcerr<<renderer.Error()<<'\n';return 1;}
  Wizard(renderer,root);Portraits(renderer,root);IsolatedChannels(renderer,root);Check(renderer.ValidateDebugMessages(),"Final creator debug validation");CoUninitialize();
  std::cout<<"PASS: creator archive, 16 individually rendered channels per sex, hair LODs, iris patterns, blink/helmet/portrait isolation, save migration/rejection, wizard/undo\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
