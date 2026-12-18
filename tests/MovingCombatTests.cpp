#include "game/Game.h"
#include "game/RenderFrame.h"
#include "engine/Polearm.h"
#include "game/HandPose.h"
#include "game/ClassClothing.h"
#include "engine/Renderer.h"
#include "tests/FieldCombatFixture.h"
#include "game/SpellTrajectory.h"
#include <iostream>
#include <stdexcept>
#include <array>
using namespace rpg;
using DirectX::XMFLOAT3;
namespace {
void Check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
float Distance(XMFLOAT3 a,XMFLOAT3 b){return std::sqrt((a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y)+(a.z-b.z)*(a.z-b.z));}
void History(){
 for(auto school:{ClassId::Mage,ClassId::Scout,ClassId::Priest})for(int ability:{0,9}){
  CombatVisualEvent event;event.kind=CombatVisualKind::SpellCast;event.school=school;event.ability=ability;
  event.target=100;event.destination={1,7};event.destinationHeight=1.25f;event.flight=.37f;
  const XMFLOAT3 origin{0,1,0},end=spellvfx::ProjectilePosition(event,origin,1);
  std::array<XMFLOAT3,21> baseline{};
  for(int hz:{30,60,144,1000}){
   spellvfx::FlightPath path;path.Reset(event,origin);Check(path.Active(),"Flight did not initialize");
   float age=0;XMFLOAT3 retained{};bool sampled=false;
   while(age<event.flight){age=std::min(event.flight,age+1.f/hz);
    path.Advance(event,origin,age,{end.x+age*4,end.y+age*.3f,end.z-age*2});
    if(age>.15f){if(!sampled){retained=path.Point(.1f);sampled=true;}else Check(Distance(retained,path.Point(.1f))==0,"Steering rewrote the travelled wake");}
   }
   Check(Distance(path.Point(1),{end.x+age*4,end.y+age*.3f,end.z-age*2})<.0001f,"Moving target arrival missed");
   Check(path.Samples()<=spellvfx::FlightPath::capacity,"Flight history overflow");
   const auto head=path.Point(1);path.Advance(event,origin,age+1,{100,20,30});Check(Distance(head,path.Point(1))==0,"Completed flight followed later target motion");
   for(unsigned i=0;i<baseline.size();++i){const auto p=path.Point(i/20.f);if(hz==30)baseline[i]=p;else Check(Distance(p,baseline[i])<.002f,"Flight path depends on refresh rate");}
  }
  spellvfx::FlightPath invalid;event.flight=NAN;invalid.Reset(event,origin);Check(!invalid.Active(),"Invalid flight accepted");
 }
}
Simulation Hero(ClassId id){
 Simulation s;Check(s.Load("MEDITERRANEAN 3\n-4 5.2 50 0 3 90\n5 1 1 0\n4\n0 0 0 0\n"
 "100 -4 7 0 0 1 3 0 0\n101 4 9 0 0 1 3 0 0\n102 0 12 0 0 1 3 0 0\n"),"Hero fixture");
 auto save=s.Save();const auto at=save.find("PROFILE ");save.replace(at,save.find('\n',at)-at,"PROFILE "+std::to_string(int(id))+" \"Moving\" 8 1 3");
 Check(s.Load(save),"Class fixture");return s;
}
// Test the equipped mesh vertices in the weapon frame, not just
// the distance between two joints. Reconstruct the same bracer segment
// and shield palm offset used by the near character pass.
float SurfaceGap(const CharacterPose& p,bool shield,bool female) {
 using namespace DirectX;
 static const auto cuff=visual::BuildMesh(visual::Mesh::OldMageCuff);
 static const auto plate=visual::BuildMesh(oldstyle::Mesh(ClassId::Warrior,4));
 XMMATRIX frame;
 if(shield) {
   frame=ShieldFrame(p);
   const auto palm=BuildHandPose(p,0,true,true,0).Point({0,0,0});
   frame.r[3]=XMVectorSetW(XMLoadFloat3(&palm),1);
   frame=XMMatrixTranslation(-.035f,-.04f,.14f)*frame;
 }else{
   const auto wrist=XMLoadFloat3(&p.arms[0].end),elbow=XMLoadFloat3(&p.arms[0].joint);
   const auto a=XMVectorLerp(wrist,elbow,.06f),b=XMVectorLerp(wrist,elbow,.52f);
   const auto up=XMVector3Normalize(b-a);
   auto right=XMVector3Cross(up,XMVectorSet(0,0,1,0));
   if(XMVectorGetX(XMVector3LengthSq(right))<.0001f)right=XMVector3Cross(up,XMVectorSet(1,0,0,0));
   right=XMVector3Normalize(right);
   const float width=female?.116f:.145f;
   frame=XMMATRIX(right*width,b-a,XMVector3Cross(right,up)*width,XMVectorSetW((a+b)*.5f,1));
 }
 const auto local=frame*XMMatrixInverse(nullptr,WeaponFrame(p));
 float nearest=100;
 for(const auto& v:(shield?plate:cuff).vertices) {
   const auto sample=XMVector3TransformCoord(XMLoadFloat3(&v.position),local);
   const float h=std::clamp(XMVectorGetY(sample),shield?-.083f:-.724f,shield?.93f:.918f);
   const float d=XMVectorGetX(XMVector3LengthSq(sample-XMVectorSet(0,h,0,0)));
   nearest=std::min(nearest,d);
 }
 return std::sqrt(nearest);
}
void MobileReleases() {
 using namespace DirectX;
 for(auto id:{ClassId::Warrior,ClassId::Scout,ClassId::Mage,ClassId::Priest}) {
  float peak=0,grade=0,miss=0,lead=0,hem=0,retreat=0;
  unsigned trials=0,plants=0;float clearance=10,slip=0;
  auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
  for(int hz:{30,60,144})for(int route=0;route<4;++route)for(bool female:{false,true}) {
   const bool down=route==1;
   fieldtest::Start(game,id,female,down);
   const float sign=down?1.f:-1.f;
   const auto start=game.State().Player();
   const int skill=route==1?12:0;
   bool cast=false,switched=false,contact=false;
   CharacterPose previous{};
   XMFLOAT3 pad[2]{};int supports[2]{};
   for(int f=0;f<hz*2;++f) {
    Command input;
    input.steerFacing=true;input.facingYaw=sign*XM_PIDIV2;
    const float speed=id==ClassId::Warrior?.19f:.62f;
    if(route!=3 && f<hz*3/4)input.movement=route==2?Vec2{-sign*speed,0}:Vec2{0,sign*speed};
    if(f==hz/4)input.ability=skill;
    if(f==hz/4+1)input.selectActor=101;
    game.ExecuteCommand(input,1.f/hz);
    const auto& s=game.PlayerAnimation();
    const auto& body=game.Scene().Player();
    const auto& outfit=body.outfit;
    const auto pose=BuildCharacterPose(0,game.PlayerPose().gait,outfit.shield,s,WeaponFor(id).form,outfit.model);
    if(id==ClassId::Warrior)Check(outfit.shield,"Missing shield in field trial");
    if(hz==144 && body.attacking && (id==ClassId::Warrior || id==ClassId::Mage))
      clearance=std::min(clearance,SurfaceGap(pose,id==ClassId::Warrior,female));
    for(unsigned j=0;j<2;++j) {
      const auto pivot=s.feetActive && s.feetReachWeight[j]>.99999f?(pose.footPitch[j]<0?-1:1):0;
      const float scale=visual::ModelScale(outfit.model);
      const auto toe=pose.FootPoint(j,{0,-.17f,pivot<0?(female?-.107f:-.115f):(female?.172f:.185f)});
      XMFLOAT3 point;
      XMStoreFloat3(&point,XMVector3TransformCoord(XMLoadFloat3(&toe)*scale,
         XMMatrixRotationY(game.PlayerPose().facing)*XMMatrixTranslation(body.position.x,body.worldHeight,body.position.z)));
      if(pivot && pivot==supports[j] && body.attacking) {
        ++plants;slip=std::max(slip,Distance(point,pad[j]));
      }
      supports[j]=pivot;pad[j]=point;
    }
    if(f && hz==144)for(unsigned j=0;j<2;++j)peak=std::max(peak,Distance(previous.arms[j].end,pose.arms[j].end));
    previous=pose;
    grade=std::max(grade,std::max(std::abs(s.grade),std::abs(s.crossfall)));
    if(route==2)retreat=std::max(retreat,s.gaitWeights[1]);
    else lead=std::max(lead,s.gaitWeights[2]+s.gaitWeights[3]);
    hem=std::max(hem,std::abs(pose.mantle.hemSide-s.cloak.hemSide));
    if(body.attacking && f>hz/4) {
     Check(body.attackTarget==100,"Selection redirected the attack");
     if(game.Scene().Target() && game.Scene().Target()->id==101)switched=true;
     if(route==3 && switched)Check(std::abs(s.face.yaw)<.04f && std::abs(s.face.eyeYaw)<.04f,
       "Selection pulled attention away from the held shot");
     const auto* actor=game.Scene().FindActor(100);
     Check(actor!=nullptr,"Missing committed actor");
     const float scale=visual::ModelScale(outfit.model);
     const float dx=actor->position.x-body.position.x,dz=actor->position.z-body.position.z;
     const float c=std::cos(game.PlayerPose().facing),sn=std::sin(game.PlayerPose().facing);
     Check(std::abs(s.focusPoint.z*scale-(dx*sn+dz*c))<.001f &&
           std::abs(s.focusPoint.x*scale-(dx*c-dz*sn))<.001f,"Mobile focus attached to wrong actor");
     Check(std::abs(s.focusPoint.y*scale+body.worldHeight-WorldMap::Height(actor->position)-actor->contactHeight)<.001f,
           "Mobile focus ignored the terrain");
     if(id==ClassId::Scout && pose.bowDraw>.95f && pose.bowArrow>.9f) {
       const auto nock=pose.BowNockPoint();
       const auto forward=XMVector3Cross(XMLoadFloat3(&pose.weaponRight),XMLoadFloat3(&pose.weaponDirection));
       const auto line=XMVector3Normalize(XMLoadFloat3(&s.focusPoint)-XMLoadFloat3(&nock));
       miss=std::max(miss,XMVectorGetX(XMVector3Length(line-forward)));
       ++trials;
     }
    }
    for(std::size_t n=0;n<game.State().VisualEventCount();++n) {
     const auto& e=game.State().VisualEvents()[n];
     if(e.kind==CombatVisualKind::SpellCast)cast=e.target==100;
     if(e.kind==CombatVisualKind::Hit && e.primary)contact=e.actor==100;
    }
   }
   Check(switched && contact && (cast || id==ClassId::Warrior),"Missing hit while moving or switching targets");
   if(route==3)Check(std::abs(game.PlayerAnimation().face.yaw)>.12f,
     "Attention did not return to selected actor after recovery");
   const float walked=std::hypot(game.State().Player().x-start.x,game.State().Player().z-start.z);
   Check(route==3?walked<.001f:walked>.15f,"Incorrect movement during field trial");
  }
  std::cout<<"field "<<int(id)<<" wrist "<<peak<<" grade "<<grade<<" lateral "<<lead<<" reverse "<<retreat
           <<" cape "<<hem<<" bow error "<<miss<<" samples "<<trials<<" anchor "<<slip<<" plants "<<plants;
  if(clearance<10)std::cout<<" mesh gap "<<clearance;
  std::cout<<std::endl;
  Check(grade>.02f && lead>.12f && retreat>.1f && hem>.005f,"Missing grade, gait or drape");
  Check(plants>100 && slip<.002f,"Planted foot slid during a moving attack");
  Check(peak<.22f,"Arm jumped during a moving strike");
  if(id==ClassId::Warrior || id==ClassId::Mage)
    Check(clearance<10 && clearance>(id==ClassId::Warrior?.06f:.055f),"Weapon crossed equipment");
  if(id==ClassId::Scout)Check(trials && miss<.012f,"Arrow left the shooting plane");
 }
}
void GuardAndReturn(){
 using E=fieldtest::Exchange;
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 unsigned runs=0;
 auto frame=std::make_unique<presentation::RenderFrame>();
 float worstWrist=0,worstTip=0,smallest=100,worstContact=0,worstEdge=0;
 unsigned contacts=0;
 for(auto how:{E::Frontal,E::Miss,E::Behind,E::Late,E::Interrupted,E::Lost,E::Redirect,E::Lethal})
 for(int hz:{30,60,144})for(bool female:{false,true}) {
  fieldtest::Challenge(game,female,how);
  bool guard=false,block=false,counter=false,received=false,switched=false;
  bool hit=false,ready=false;
  const bool expected=how==E::Frontal || how==E::Lost || how==E::Redirect || how==E::Lethal;
  const unsigned victim=how==E::Redirect?1:0;
  CharacterPose prev{};
  XMFLOAT3 previousEdge{};
  for(int t=0;t<hz*2;++t) {
   if(how==E::Lost && t==hz+1) {
     auto& e=const_cast<Enemy&>(game.State().Enemies()[0]);
     e.health=0;e.state=EnemyState::Dead;
   }
   game.ExecuteCommand(fieldtest::DuelInput(t,hz,how,female?12:0),1.f/hz);
   const auto& s=game.PlayerAnimation();
   const auto& outfit=game.Scene().Player().outfit;
   const auto pose=BuildCharacterPose(0,game.PlayerPose().gait,outfit.shield,s,WeaponFor(ClassId::Warrior).form,outfit.model);
   if(t && hz==144 && how==E::Frontal) {
    worstWrist=std::max(worstWrist,Distance(pose.arms[1].end,prev.arms[1].end));
    const float tip=Distance(pose.WeaponPoint(.93f),prev.WeaponPoint(.93f));
    worstTip=std::max(worstTip,tip);
    smallest=std::min(smallest,SurfaceGap(pose,true,female));
   }
   if(how==E::Frontal || how==E::Miss || how==E::Behind || how==E::Interrupted) {
     Check(game.CaptureRenderFrame(*frame,false),"Duel capture");
     const auto& actor=frame->Actors().front();
     if(how!=E::Frontal)Check(actor.gesture.braceWeight==0,"Unexpected magnetic shield");
     else {
       using namespace DirectX;
       using namespace authored::polearm;
       const auto rig=authored::Pose(authored::Asset::Orc,float(actor.clock),actor.phase,actor.attack,actor.travel,actor.gesture);
       XMFLOAT3 edge;
       XMStoreFloat3(&edge,XMVector3TransformCoord(XMLoadFloat3(&axe.edge),XMLoadFloat4x4(&rig.joints[authored::polearm::socket])));
       if(t && hz==144)worstEdge=std::max(worstEdge,Distance(edge,previousEdge));
       previousEdge=edge;
       if(!block && s.clash.blockAge<.04f) {
         Check(actor.gesture.braceWeight>.99f,"Lost shield target in the render frame");
         const float delta=Distance(edge,actor.gesture.braceTarget);
         std::cout<<"shield contact "<<hz<<" female "<<female<<" gap "<<delta<<std::endl;
         worstContact=std::max(worstContact,delta);
         ++contacts;
       }
     }
   }
   prev=pose;
   for(std::size_t i=0;i<game.State().VisualEventCount();++i) {
    const auto& e=game.State().VisualEvents()[i];
    if(e.kind==CombatVisualKind::BarrierHit && e.actor==0) {
      Check(e.target==(expected?100:0),"Wrong plate impact source");
    }
    if(e.kind==CombatVisualKind::DisciplineReady) {
      Check(e.target==100,"Block lost attacker identity");
      ready=true;
    }
    if(e.kind==CombatVisualKind::Hit && e.discipline) {
      Check(e.actor==100+victim,"Wrong counter victim");
      hit=true;
    }
   }
   if(t<hz*4/5 && game.Scene().Target() && game.Scene().Target()->id==101)switched=true;
   if(t<hz/2 && pose.shieldCover>.35f)guard=true;
   const auto& first=game.EnemyAnimation(0).clash;
   const auto& second=game.EnemyAnimation(1).clash;
   if(s.clash.blockAge<.4f) {
     Check(ready && switched,"Anticipated incoming hit or fixture did not retarget");
     if(how!=E::Lost && how!=E::Lethal)Check(std::abs(first.blockAge-s.clash.blockAge)<.001f,"Rebound drifted");
     block=true;
   }
   if(s.clash.counter>=0)counter=true;
   Check(second.blockAge>=1,"Uninvolved opponent flinched");
   Check(game.EnemyAnimation(1-victim).clash.returnAge>=1,"Return leaked to another actor");
   if(game.EnemyAnimation(victim).clash.returnAge<.55f) {
     Check(hit && game.State().Enemies()[victim].health>0,"Reaction without live primary hit");
     received=true;
   }
  }
  Check(guard,"Shield not raised during guard window");
  Check(ready==expected && block==expected,"Missed, rear or interrupted contact granted block");
  Check(counter==expected,"Counter pose without opportunity or missing swing");
  Check(hit==(expected && how!=E::Lost),"Lost target received a counter");
  Check(received==(how==E::Frontal || how==E::Redirect),"Missing recoil or dead victim reacted");
  Check(game.PlayerAnimation().clash.counter<0 && game.PlayerAnimation().clash.guard==0 &&
    game.EnemyAnimation(victim).clash.returnAge>.7f,"Unsettled exchange");
  ++runs;
 }
 std::cout<<"axe contacts "<<contacts<<" worst gap "<<worstContact<<" peak edge "<<worstEdge<<std::endl;
 Check(contacts==6 && worstContact<.005f && worstEdge<.14f,"Axe missed or snapped to the shield");
 Check(worstWrist<.18f && worstTip<.43f,"Paired return snapped at the grip or tip");
 Check(smallest>.06f,"Paired return clipped shield");
 std::cout<<"paired runs "<<runs<<" peak wrist "<<worstWrist<<" tip "<<worstTip<<" shield vertices "<<smallest<<std::endl;
}
void ActualContacts(){
 for(auto school:{ClassId::Mage,ClassId::Scout,ClassId::Priest})for(int hz:{30,60,144})for(bool changeSelection:{false,true}){
  auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();Check(game.RestoreSnapshot(Hero(school).Save()),"Restore fixture");
  auto& enemy=const_cast<Enemy&>(game.State().Enemies()[0]);enemy.kind=EnemyKind::Raider;enemy.health=enemy.MaxHealth();
  enemy.position=enemy.home={-4,11.5f};enemy.state=EnemyState::Pursuing;enemy.attackCooldown=10;
  Command cast;cast.selectActor=100;cast.ability=1;game.ExecuteCommand(cast,1.f/hz);
  bool release=false,contact=false;Vec2 releaseTarget{};
  for(int frame=0;frame<hz*3 && !contact;++frame){
   Command input;if(release && changeSelection)input.selectActor=101;
   game.ExecuteCommand(input,1.f/hz);
   for(std::size_t i=0;i<game.State().VisualEventCount();++i){const auto& e=game.State().VisualEvents()[i];
    if(e.kind==CombatVisualKind::SpellCast){release=true;releaseTarget=e.destination;Check(e.target==100,"Release lost committed target identity");}
    if(e.kind==CombatVisualKind::HeavyHit && e.primary){
     contact=true;Check(e.actor==100,"Selection redirected committed damage");
     const auto* path=game.Effects().ProjectilePath(100);Check(path,"Real release has no tracked path");
     const float error=Distance(path->Point(1),{e.position.x,e.height,e.position.z});
     Check(error<.002f,"Visible flight endpoint differs from confirmed damage contact");
     Check(std::hypot(e.position.x-releaseTarget.x,e.position.z-releaseTarget.z)>.04f,"Fixture did not move target during flight");
     std::cout<<"contact "<<int(school)<<" @ "<<hz<<" Hz, retarget="<<changeSelection<<", error="<<error
      <<", former endpoint miss="<<std::hypot(e.position.x-releaseTarget.x,e.position.z-releaseTarget.z)<<'\n';
    }
   }
  }
  Check(release && contact,"Moving combat did not release and hit");
  Check(game.RestoreSnapshot(Hero(school).Save()) && !game.Effects().ProjectilePath(100),"Load retained a committed projectile");
 }
}
void LostTarget(){
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();Check(game.RestoreSnapshot(Hero(ClassId::Mage).Save()),"Lost fixture");
 auto& enemy=const_cast<Enemy&>(game.State().Enemies()[0]);enemy.position=enemy.home={-4,11.5f};enemy.health=enemy.MaxHealth();enemy.rooted=100;
 Command cast;cast.selectActor=100;cast.ability=1;game.ExecuteCommand(cast,.01f);
 for(int i=0;i<200 && !game.Effects().ProjectilePath(100);++i)game.ExecuteCommand({},.01f);
 const auto* path=game.Effects().ProjectilePath(100);Check(path,"Lost-target release");const auto destination=path->Target();
 enemy.health=0;enemy.state=EnemyState::Dead;
 bool inspected=false;
 for(int i=0;i<100;++i){Command select;select.selectActor=101;game.ExecuteCommand(select,.01f);
  for(std::size_t j=0;j<game.State().VisualEventCount();++j){const auto k=game.State().VisualEvents()[j].kind;Check(k!=CombatVisualKind::Hit && k!=CombatVisualKind::HeavyHit,"Lost target produced fabricated impact");}
  if(const auto* p=game.Effects().ProjectilePath(100)){Check(Distance(destination,p->Target())==0,"Dead projectile acquired replacement target");inspected=true;}
 }
 Check(inspected && !game.Effects().ProjectilePath(100),"Lost flight did not drain");
}
}
int main(){try{Check(sizeof(CombatEffects)<=CombatEffects::stateBudget,"Exceeded shared effects state budget including physical particles");History();GuardAndReturn();MobileReleases();ActualContacts();LostTarget();std::cout<<"PASS: moving arrivals, immutable wakes, refresh-rate agreement, target selection/death/load isolation. Effect state bytes: "<<sizeof(CombatEffects)<<'\n';}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
