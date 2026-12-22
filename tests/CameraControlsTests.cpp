#include "game/Game.h"
#include "tests/EmberFixture.h"
#include "tests/ArrowFixture.h"
#include "tests/PrayerFixture.h"
#include "tests/LighthouseFixture.h"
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
 const auto draw=[&](const char* name,int mode){
   Check(r.BeginFrame(),"Canopy begin");
   r.SetCamera({0,2,-9},{0,1,0});
   if(mode==1)r.SetCanopySubjects({0,1,0,1.55f});
   if(mode==2)r.SetCanopySubjects({0,1,-7,1.55f});
   r.DrawAuthoredAsset(authored::Asset::Pine,{0,0,-4},{1,1,1},0);
   XMFLOAT2 screen{};
   Check(r.Project({0,1,0},screen) && std::abs(screen.x-.5f)<.001f &&
     std::abs(screen.y-.5f)<.001f,"Tree moved the camera");
   const auto file=out/name;
   Check(r.Capture(file.wstring()) && r.EndFrame(false),"Canopy draw");
   std::ifstream input(file,std::ios::binary);
   return std::string(std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>());
 };
 const auto original=draw("whole.png",0);
 const auto cut=draw("window.png",1);
 Check(!original.empty() && !cut.empty() && original!=cut,"Foreground tree never opened");
 Check(draw("repeat.png",1)==cut,"Canopy shimmered at rest");
 Check(draw("behind.png",2)==original,"Tree behind the player lost coverage");
 Check(draw("reset.png",0)==original,"Sightline leaked to the next camera");
 r.SetCombatLightingEnabled(true);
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
 MageInput();ScoutInput();PrayerInput();FreeLook();ButtonHandoffs();Cancellations();ObstructedTravel();
 const auto output=std::filesystem::absolute(argc>1?argv[1]:"camera-controls-review");std::filesystem::create_directories(output);
 Win32Window window;Renderer renderer;
 Check(window.Create(GetModuleHandleW(nullptr),1280,720,L"Camera controls review",false) && renderer.Initialize(window.GetHandle(),1280,720),"Native camera test startup");
 NorthInput(renderer,output);WatchInput(renderer);GateInput(renderer);DressingInput(renderer);Canopy(renderer,output);NativePicking(renderer,output);
 std::cout<<"PASS: fixed prop distance, free look, independent movement, button handoffs, cancellation and UI/target ownership\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
