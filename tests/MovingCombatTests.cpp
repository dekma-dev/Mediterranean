#include "game/Game.h"
#include "game/RenderFrame.h"
#include "engine/Polearm.h"
#include "game/HandPose.h"
#include "game/CharacterView.h"
#include "game/ArmorPose.h"
#include "game/ClassClothing.h"
#include "engine/Renderer.h"
#include "tests/FieldCombatFixture.h"
#include "tests/CounterFixture.h"
#include "tests/EmberFixture.h"
#include "tests/ArrowFixture.h"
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
   frame=ShieldMount(p,BuildHandPose(p,0,true,true,0));
   frame=XMMatrixTranslation(-.035f,-.04f,.14f)*frame;
 }else{
   const auto hand=BuildHandPose(p,0,true,false,p.handCast);
   frame=armor::Bracer(p.arms[0],XMLoadFloat4x4(&hand.frame),female?.8f:1.f,.52f);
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
struct GripSample {
 XMFLOAT3 edge{};
 float support=0;
};
GripSample MeasureGrip(authored::Asset asset,const authored::Gesture& gesture) {
 using namespace DirectX;
 using namespace authored::polearm;
 const auto rig=authored::Pose(asset,0,0,0,0,gesture);
 const auto point=[&](unsigned joint,XMFLOAT3 pos) {
   XMFLOAT3 result;
   XMStoreFloat3(&result,XMVector3TransformCoord(XMLoadFloat3(&pos),XMLoadFloat4x4(&rig.joints[joint])));
   Check(std::isfinite(result.x+result.y+result.z),"Invalid weapon transform");return result;
 };
 const bool orc=asset==authored::Asset::Orc;
 const auto& bind=orc?axe:spear;
 constexpr unsigned blade=authored::polearm::socket;
 const auto grip=point(blade,bind.grip);
 Check(Distance(grip,point(9,bind.grip))<.0002f,"Weapon slipped from the main hand");
 GripSample result{point(blade,bind.edge)};
 Check(std::abs(Distance(result.edge,grip)-Distance(bind.grip,bind.edge))<.0002f,"Weapon length changed");
 if(gesture.frontier.grip>0) {
   auto handle=bind.grip;handle.y+=gesture.frontier.grip;
   result.support=Distance(point(blade,handle),point(7,{orc?-.598f:-.47f,1.073f,.062f}));
 }
 return result;
}

void FrontierMotion() {
 using A=frontier::Action;
 using R=frontier::Role;
 const auto bytes=frontier::Embedded();
 const auto bank=frontier::Decode(bytes);
 unsigned keys=0;
 for(const auto& role:bank)for(const auto& clip:role) {
   keys+=unsigned(clip.keys.size());
   if(clip.travel>0) {
     Check(Distance(clip.At(-.25f).limb[1].foot,clip.At(clip.Last()-.25f).limb[1].foot)<.00001f,"Frontier loop seam");
   }
 }
 Check(keys==3634 && bank.size()==8 && unsigned(A::Count)==11,"Incomplete enemy bank");
 const auto bad=[](std::string_view bytes) {
   try{frontier::Decode(bytes);}catch(const std::runtime_error&){return;}
   Check(false,"Damaged enemy bank accepted");
 };
 bad(bytes.substr(0,bytes.size()-1));bad(bytes.substr(1));
 auto corrupt=std::string(bytes);corrupt[28]=char(125);bad(corrupt);
 corrupt=bytes;corrupt[50]=char(255);corrupt[51]=char(127);bad(corrupt);
 constexpr R roles[]={R::Raider,R::Captain,R::Reaver,R::Hunter,R::Breaker,R::Warden,R::Overlord,R::Regent};
 unsigned trials=0;
 float support=0,peak=0;
 for(unsigned i=0;i<std::size(roles);++i)for(int hz:{30,60,144})for(unsigned pattern=0;pattern<(i>=4?3u:1u);++pattern) {
   const auto& setup=fieldtest::encounters[i];
   Enemy e;e.kind=setup.kind;e.rank=setup.rank;e.health=e.MaxHealth();e.bossAttack=pattern;
   e.position={-38.5f,24.7f};
   const float duration=e.WindupDuration(),dt=1.f/hz;
   presentation::FrontierController c;c.Reset(e.kind,e.rank,0,duration,pattern);
   Check(c.role==roles[i],"Wrong performance for enemy");
   const auto asset=i==0?authored::Asset::Skeleton:authored::Asset::Orc;
   XMFLOAT3 last{};bool planted=false;
   const int wind=int(std::round(duration*hz));
   for(int f=-hz;f<=wind+hz;++f) {
     motion::MovementSample move;
     if(f<0) {move.forward=1;move.vz=2.4f;e.position.z+=move.vz*dt;}
     e.windup=f<0?0:std::max(0.f,(wind-f)*dt);
     c.Advance(dt,presentation::ActorFrame(e),move,f==wind?0.f:1.f,true,false);
     const auto& p=c.performance;
     if(c.feet[0].fixed || c.feet[1].fixed)planted=true;
     Check(p.weight==1 && std::abs(p.ground[0])<=.14f && std::abs(p.ground[1])<=.14f,"Invalid slope offsets");
     if(f==wind) {
       Check(p.impact>.999f && p.wind<.001f,"Strike missed release");
       if(i>=4)Check((pattern==0?p.overhead:pattern==1?p.sweep:p.thrust)>.999f,"Wrong boss attack");
     }
     if(f==wind+hz)Check(!p.impact && !p.rebound && !p.wind,"Strike failed to settle");
     if(i==3)continue;
     authored::Gesture g;g.frontier=p;
     const auto m=MeasureGrip(asset,g);
     if(f==wind && hz==60) {
       // The held pose fades around joint pivots, including the blade socket.
       EnemyDefeat fallen;
       for(int t=0;t<=64;++t) {
         fallen.UpdatePose(dt,false,1,0,0,g,0);
         const auto dead=fallen.Gesture();
         MeasureGrip(asset,dead);
       }
       Check(fallen.Gesture().frontier.weight==0,"Dead enemy still pursuing");
     }
     support=std::max(support,m.support);
     if(f>-hz && hz==144)peak=std::max(peak,Distance(m.edge,last));
     last=m.edge;
   }
   Check(planted,"No support foot during pursuit");
   c.Reset(e.kind,e.rank,.18f,duration,pattern);
   Check(c.performance.wind>.20f,"Lost loaded attack");
   e.stunned=1;
   const auto start=c.performance.wind;
   for(int f=0;f<hz;++f)c.Advance(dt,presentation::ActorFrame(e),{},1,true,f==0);
   Check(start>c.performance.wind && !c.performance.wind && !c.performance.impact && !c.performance.flinch && c.recovery==1,"Interrupt released an attack");
   e.stunned=0;
   motion::MovementSample lateral;lateral.right=-1;lateral.vx=-2.3f;
   for(int f=0;f<hz/2;++f)c.Advance(dt,presentation::ActorFrame(e),lateral,1,true,false);
   Check(c.right<-.8f && c.travel>.8f,"No lateral stride");
   motion::MovementSample retreat;retreat.forward=-1;retreat.vz=-1.6f;
   for(int f=0;f<hz/2;++f)c.Advance(dt,presentation::ActorFrame(e),retreat,1,true,false);
   Check(c.forward<-.8f && c.right>-.1f,"Failed to reverse stride");
   c.Advance(dt,presentation::ActorFrame(e),{},1,false,false);
   Check(!c.travel && !c.feet[0].fixed && !c.feet[1].fixed,"Inactive guard retained a plant");
   ++trials;
 }
 std::cout<<"Frontier "<<keys<<" keys, "<<trials<<" attacks, support error "<<support<<", edge step "<<peak<<std::endl;
 Check(support<.001f && peak<.16f,"Frontier grip or edge discontinuity");
}

void PolearmBlock() {
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 auto frame=std::make_unique<presentation::RenderFrame>();
 for(auto kind:{EnemyKind::Raider,EnemyKind::Reaver}) {
   float support=0,contact=0,peak=0;
   const auto asset=kind==EnemyKind::Raider?authored::Asset::Skeleton:authored::Asset::Orc;
   for(float gap:{1.58f,1.95f})for(int hz:{30,60,144})for(bool female:{false,true}) {
     fieldtest::Challenge(game,female);
     auto& foe=const_cast<Enemy&>(game.State().Enemies()[0]);
     foe.kind=kind;foe.health=foe.MaxHealth();foe.home.x=foe.position.x=game.State().Player().x+gap;
     XMFLOAT3 prev{};bool blocked=false;
     for(int t=0;t<hz;++t) {
       game.ExecuteCommand(fieldtest::DuelInput(t,hz),1.f/hz);
       Check(game.CaptureRenderFrame(*frame,false),"Guard pose unavailable");
       const auto& g=frame->Actors().front().gesture;
       const auto m=MeasureGrip(asset,g);
       Check(g.frontier.grip>0,"Two-handed grip missing");
       support=std::max(support,m.support);
       if(t && hz==144)peak=std::max(peak,Distance(prev,m.edge));
       prev=m.edge;
       if(!blocked && game.PlayerAnimation().clash.blockAge<.04f) {
         Check(g.braceWeight>.99f,"Guard not tracked by weapon");
         contact=std::max(contact,Distance(m.edge,g.braceTarget));
         blocked=true;
       }
     }
     Check(blocked,"Two-handed block was not tested");
   }
   Check(support<.001f && contact<.002f,"Lost hand or plate contact in two-handed guard");
   Check(peak<.12f,"Weapon snapped during release from a close guard");
   std::cout<<"Block "<<unsigned(kind)<<" support "<<support<<" shield "<<contact<<" edge step "<<peak<<std::endl;
 }
}
void ContestedGuard() {
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 for(int hz:{30,60,144})for(bool reverse:{false,true}) {
   fieldtest::Challenge(game,reverse);
   auto& a=const_cast<Enemy&>(game.State().Enemies()[0]);
   auto& b=const_cast<Enemy&>(game.State().Enemies()[1]);
   b.home=b.position={game.State().Player().x+1.58f,game.State().Player().z+.67f};
   b.facing=-1.97f;b.state=EnemyState::Pursuing;
   // The second contact is inside the same guard interval. Reverse the
   // arrival order without changing entity order or the input target.
   a.windup=reverse?.64f:.58f;b.windup=reverse?.58f:.64f;
   unsigned ready=0,releases=0;
   for(int t=0;t<hz*9/10;++t) {
     game.ExecuteCommand(fieldtest::DuelInput(t,hz),1.f/hz);
     for(std::size_t i=0;i<game.State().VisualEventCount();++i) {
       const auto& e=game.State().VisualEvents()[i];
       if(e.kind==CombatVisualKind::DisciplineReady) {
         ++ready;Check(e.target==(reverse?101:100),"Wrong attacker in contested guard");
       }
       if(e.kind==CombatVisualKind::EnemySwing && (e.actor==100 || e.actor==101))++releases;
     }
     if(t==hz*3/4) {
       const auto& first=game.EnemyAnimation(reverse?1:0).clash;
       const auto& next=game.EnemyAnimation(reverse?0:1).clash;
       Check(first.blockAge<.22f && next.blockAge>=1,"Guard recoil leaked into another attacker");
     }
   }
   Check(releases==2 && ready==1,"A guard must be consumed once across two hits");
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
void MovingArrows(){
 using K=CombatVisualKind;using P=ui::ReleaseMeter::Phase;
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 auto frame=std::make_unique<presentation::RenderFrame>();
 for(unsigned i=0;i<std::size(arrowtest::runs);++i) {
   const auto a=arrowtest::Approach(i);
   Check(game.RestoreSnapshot(arrowtest::Start(i)),"Arrow approach");
   game.SetCameraOrbit(a.yaw,.45f,10);game.TakeSoundEvents();
   ui::ReleaseMeter meter;
   int contacts=0,draws=0,caught=0,soundPins=0,lowered=0;
   float forwardError=0,maxDraw=0;
   bool cancelled=false;
   for(int n=0;n<350;++n) {
     game.ExecuteCommand(arrowtest::Input(i,n,120),1.f/120);
     const auto audio=game.TakeSoundEvents();
     for(unsigned j=0;j<audio.count;++j) {
       soundPins+=audio.cues[j]==sound::Cue::ArrowPin;
       lowered+=audio.cues[j]==sound::Cue::BowLetDown;
     }
     const auto& s=game.State();const auto& body=game.Scene().Player();
     Check(game.CaptureRenderFrame(*frame,true),"Arrow publication");
     const auto& h=frame->Hud();meter.Update(1.f/120,h);
     Check(std::abs(frame->View().yaw-a.yaw)<.001f && s.DodgeSide()==h.DodgeSide() &&
       s.DodgeSide()==body.dodgeSide && h.ScoutExit().visible==body.scoutExit.visible &&
       h.ScoutExit().aim==body.scoutExit.aim && h.ScoutExit().end.x==body.scoutExit.end.x &&
       h.ScoutExit().end.z==body.scoutExit.end.z,"Input side, destination or orbit changed on publication");
     if(body.dashing) {
       Check(game.PlayerAnimation().dodgeSide==arrowtest::runs[i].side,"Pose missed the leading side");
       ++caught;
     }
     if(meter.Active())Check(meter.target==(contacts?a.boar:a.wolf) &&
       meter.target==s.AttackTargetId() && meter.TargetName(h)[0],"Meter jumped to selected opponent");
     if(meter.phase==P::Cancelled) {
       cancelled=true;Check(!s.Dashing() && !game.Effects().ProjectilePath(a.wolf),"Let-down left arrow in flight");
     }
     if(s.PreparingProjectile() && contacts==0) {
       const auto& sample=game.PlayerAnimation();const auto& outfit=body.outfit;
       const auto pose=BuildCharacterPose(0,game.PlayerPose().gait,outfit.shield,sample,WeaponFor(body.classId).form,outfit.model);
       maxDraw=std::max(maxDraw,pose.bowDraw);
       if(pose.bowDraw>.95f && pose.bowArrow>.9f) {
         using namespace DirectX;
         const auto at=pose.BowNockPoint();
         const auto line=XMVector3Normalize(XMLoadFloat3(&sample.focusPoint)-XMLoadFloat3(&at));
         const auto shaft=XMVector3Cross(XMLoadFloat3(&pose.weaponRight),XMLoadFloat3(&pose.weaponDirection));
         forwardError=std::max(forwardError,XMVectorGetX(XMVector3Length(line-shaft)));
         ++draws;
       }
     }
     for(unsigned j=0;j<s.VisualEventCount();++j) {
       const auto& e=s.VisualEvents()[j];
       if(e.kind==K::SpellCast) {
         const auto* victim=game.Scene().FindActor(e.target);
         Check(victim && meter.phase==P::Flying,"Release without a flight");
         const float yaw=std::atan2(victim->position.x-body.position.x,victim->position.z-body.position.z);
         const float error=std::abs(motion::AngleDelta(game.PlayerPose().facing,yaw));
         if(contacts)Check(error<.19f,"Return shot facing the first opponent");
       }
       if(e.kind!=K::Hit && e.kind!=K::HeavyHit)continue;
       const auto* path=game.Effects().ProjectilePath(e.actor);
       Check(path && Distance(path->Point(1),{e.position.x,e.height,e.position.z})<.002f &&
         meter.phase==(e.pinned?P::Pinned:e.discipline?P::Pursuit:P::Landed),"Arrow endpoint or receipt disagrees with contact");
       ++contacts;
     }
   }
   const bool pair=i>=1 && i<=3,pin=i<4 || i==7;
   std::cout<<"Scout "<<i<<" draw "<<maxDraw<<" aligned samples "<<draws<<" error "<<forwardError
     <<" contacts "<<contacts<<" pinned "<<soundPins<<" lowered "<<lowered<<'\n';
   Check(!pin || (draws && forwardError<.04f),"Bow never aligned to the first opponent");
   Check((caught>0)==(pair || i==7) && cancelled==(i==4 || i==6) &&
     contacts==(pair?2:cancelled?0:1) && soundPins==int(pin) && lowered==int(cancelled) &&
     meter.Opacity()==0,"Missing or repeated pin, let-down or step");
 }
}
void MovingSpells(){
 using K=CombatVisualKind;using P=ui::ReleaseMeter::Phase;
 auto owner=std::make_unique<Game>();auto& game=*owner;
 game.Initialize();auto frame=std::make_unique<presentation::RenderFrame>();
 for(unsigned i=0;i<std::size(embertest::takes);++i) {
   const auto& t=embertest::takes[i];
   Check(game.RestoreSnapshot(embertest::Start(i)),"Moving caster restore");
   game.SetCameraOrbit(t.yaw,.45f,10);
   ui::ReleaseMeter meter;bool charging=false,flying=false,landed=false,stopped=false;
   for(int n=0;n<294;++n) {
     game.ExecuteCommand(embertest::Input(i,n,120),1.f/120);game.TakeSoundEvents();
     const auto& s=game.State();
     Check(game.CaptureRenderFrame(*frame,true),"Moving caster publication");
     const auto& h=frame->Hud();
     meter.Update(1.f/120,h);
     Check(std::abs(frame->View().yaw-t.yaw)<.001f && h.ProjectileInFlight()==s.ProjectileInFlight() &&
       h.PreparingProjectile()==s.PreparingProjectile() && h.CanEvadeAfterRelease()==s.CanEvadeAfterRelease(),
       "Changing target moved camera or lost the flight");
     if(meter.Active())Check(meter.target==t.target && meter.TargetName(h)[0] && meter.seconds>=0 &&
       meter.fraction>=0 && meter.fraction<=1,"Mage meter followed selection");
     charging|=meter.phase==P::Preparing;
     if(meter.phase==P::Flying) {
       flying=true;Check(game.Effects().ProjectilePath(t.target),"In-flight target lost its bolt");
     }
     if(meter.phase==P::Cancelled) {
       stopped=true;Check(meter.failure==(i==3?CastFailure::Manual:CastFailure::Cover) &&
         !game.Effects().ProjectilePath(t.target),"Bad fizzle in meter");
     }
     for(unsigned k=0;k<s.VisualEventCount();++k){
       const auto& e=s.VisualEvents()[k];
       if(e.kind!=K::Hit && e.kind!=K::HeavyHit)continue;
       const auto* path=game.Effects().ProjectilePath(t.target);
       Check(e.actor==t.target && path && Distance(path->Point(1),{e.position.x,e.height,e.position.z})<.002f &&
         meter.phase==P::Landed,"Visible contact or impact meter missed original target");
       landed=true;
     }
   }
   const bool cancelled=i==3 || i==4;
   Check(charging && stopped==cancelled && flying!=cancelled && landed==flying && meter.Opacity()==0,
     "Cast readout sequence or expiry");
 }
}
void MovingCounters(){
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 auto frame=std::make_unique<presentation::RenderFrame>();
 for(unsigned take=0;take<std::size(countertest::takes);++take) {
   const auto& test=countertest::takes[take];const auto& shot=packtest::shots[test.scene];
   Check(game.RestoreSnapshot(countertest::Start(take)),"Moving counter snapshot");
   game.SetCameraOrbit(shot.yaw,.45f,10);
   const auto& s=game.State();
   ui::CounterReceipt receipt;bool progress=false,raised=false,ready=false,counter=false;
   CharacterPose previous{};float wrist=0,tip=0,plate=0,clearance=10;
   int tipAt=-1,wristAt=-1,bossAt=-1;
   for(int n=0;n<310;++n) {
     const auto cmd=countertest::Input(s,take,n,120);
     game.ExecuteCommand(cmd,1.f/120);
     game.TakeSoundEvents();
     receipt.Update(1.f/120,s);
     const auto& pose=game.PlayerAnimation();
     const auto& outfit=game.Scene().Player().outfit;
     const auto p=BuildCharacterPose(game.PlayerPose().attack,game.PlayerPose().gait,true,pose,
       WeaponFor(ClassId::Warrior).form,outfit.model);
     if(n>=test.strike && n<test.strike+172) {
       const float gripStep=Distance(p.arms[1].end,previous.arms[1].end);
       const float edgeStep=Distance(p.WeaponPoint(.93f),previous.WeaponPoint(.93f));
       const float shieldStep=Distance(SpellReleasePoint(p,true),SpellReleasePoint(previous,true));
       if(gripStep>wrist){wrist=gripStep;wristAt=n;}
       if(edgeStep>tip){tip=edgeStep;tipAt=n;}
       if(shieldStep>plate){plate=shieldStep;bossAt=n;}
       if(n%3==0)clearance=std::min(clearance,SurfaceGap(p,true,false));
     }
     previous=p;
     if(n==test.guard || n==test.strike || s.VisualEventCount()) {
       Check(game.CaptureRenderFrame(*frame,true),"Counter publication");
       const auto& hud=frame->Hud();
       Check(hud.AttackTargetId()==s.AttackTargetId() && hud.ShieldTransfer()==s.ShieldTransfer() &&
             hud.ShieldThreat()==s.ShieldThreat(),"Detached HUD transfer");
       Check(std::abs(frame->View().yaw-shot.yaw)<.001f,"Pivot hijacked camera");
       for(unsigned k=0;k<hud.Incoming().count;++k) {
         const auto& foe=hud.Incoming().rows[k].actor;
         if(foe.id==shot.wolf && n==test.strike) {
           const auto timing=ui::CompareInterrupt(hud,foe);
           progress=timing.marker>0 && timing.marker<=1 && !timing.late;
         }
         if(receipt.stopped && n<test.strike+100)
           Check(foe.id!=shot.wolf,"Interrupted bite left a warning");
       }
       if(n==test.guard && test.guard-test.strike<36)
         Check(hud.Opportunity().phase==ui::OpportunityView::Phase::GuardQueued,"No guard buffer indicator");
     }
     if(s.ShieldTransfer() && p.shieldCover>.35f)raised=true;
     ready|=receipt.blocked==shot.boar;
     counter|=receipt.returned==shot.boar && pose.clash.counter>0;
   }
   std::cout<<"Transfer "<<take<<" wrist "<<wrist<<" @"<<wristAt<<" edge "<<tip<<" @"<<tipAt
     <<" shield "<<plate<<" @"<<bossAt<<" gap "<<clearance<<" raised "<<raised<<std::endl;
   Check(progress && ready==test.parry && counter==test.parry && (!test.parry || raised),
     "Lost transfer, interruption deadline or parry receipt");
   Check(std::isfinite(wrist+tip+plate+clearance),"Non-finite shield movement");
   Check(wrist<.18f && tip<.45f && plate<.24f,"Shield transfer snapped at 120 Hz");
   Check(clearance<10 && clearance>.06f,"Sword crossed shield during transfer");
 }
}
// Exercise the actual client order, including aim at a low target and
// world-locked feet. Sampling a standalone clip misses both transitions.
void RunnerAndCutTransitions(){
 auto game=std::make_unique<Game>();game->Initialize();
 constexpr float dt=1.f/60;
 for(int path=0;path<4;++path){
  const bool strafe=path==0,chain=path==3;
  if(strafe){
   Simulation sim;Appearance look;look.sex=Sex::Female;
   Check(sim.CreateCharacter(ClassId::Warrior,"Arden",look)&&game->RestoreSnapshot(sim.Save()),"Strafe fixture");
  }else fieldtest::Start(*game,ClassId::Warrior,path==2,true);
  float startTip=0,lowestTip=10,lowestHip=0,drop=0,kneeChange=0;
  bool committed=false;
  CharacterPose prev{},prior{};
  for(int tick=-45;tick<(strafe?165:90);++tick){
   Command c;c.steerFacing=true;c.facingYaw=strafe?0.f:DirectX::XM_PIDIV2;
   if(tick>=0){
    if(strafe)c.movement={tick<60?1.f:tick<135?-1.f:0.f,0};
    else{
     if(tick==15)c.ability=path==2?12:0;
     if(chain&&tick==60)c.ability=1;
     if(!chain&&tick<48)c.movement={0,.28f};
    }
   }
   game->ExecuteCommand(c,dt);
   const auto& actor=game->PlayerPose();const auto& body=game->Scene().Player();
   const auto& sample=game->PlayerAnimation();
   const auto pose=PrepareCharacter(actor.attack,actor.gait,body.outfit,sample).pose;
   if(tick>=0){
    if(strafe){
     lowestHip=std::min(lowestHip,pose.bodyLift);
     for(int i=0;i<2;++i){
      const auto a=prior.legs[i].joint,b=prev.legs[i].joint;
      kneeChange=std::max(kneeChange,Distance(pose.legs[i].joint,{2*b.x-a.x,2*b.y-a.y,2*b.z-a.z}));
     }
    }else if(chain){
     if(tick==60)startTip=pose.WeaponPoint(.96f).y;
     if(tick>=60&&tick<67){
      committed|=body.heavy&&body.attackSeconds>=0;
      lowestTip=std::min(lowestTip,pose.WeaponPoint(.96f).y);
     }
    }else{
     committed|=sample.authoredStrikeWeight>.95f;
     if(tick>51&&tick<82)drop=std::max(drop,prev.bodyLift-pose.bodyLift);
    }
   }
   prior=prev;prev=pose;
  }
  if(strafe){
   Check(lowestHip>-.12f&&kneeChange<.105f,"Reversing a strafe overextended a leg or snapped the knee");
  }else if(chain){
   Check(committed&&startTip-lowestTip<.065f,"Queued overhead drove the blade down before lifting");
  }else Check(committed&&drop<.034f,"Stepping downhill after a cut dropped the hips in one frame");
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
int main(){try{Check(sizeof(CombatEffects)<=CombatEffects::stateBudget,"Exceeded shared effects state budget including physical particles");MovingSpells();MovingArrows();MovingCounters();History();FrontierMotion();PolearmBlock();ContestedGuard();GuardAndReturn();MobileReleases();ActualContacts();RunnerAndCutTransitions();LostTarget();std::cout<<"PASS: moving arrivals, immutable wakes, refresh-rate agreement, target selection/death/load isolation. Effect state bytes: "<<sizeof(CombatEffects)<<'\n';}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
