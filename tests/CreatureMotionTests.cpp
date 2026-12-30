#include "game/BeastLocomotion.h"
#include "game/CombatEffects.h"
#include "game/Game.h"
#include "game/RenderFrame.h"
#include "tests/FieldCombatFixture.h"
#include "tests/PackFixture.h"
#include "game/Population.h"
#include "engine/Audio.h"
#include "engine/Renderer.h"
#include "engine/CreatureRig.h"
#include "engine/Polearm.h"
#include "engine/AtlasArt.h"
#include "engine/FrontierDetail.h"
#include "platform/Win32Window.h"
#include <wincodec.h>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {
using namespace DirectX;
using A=authored::Asset;
void Check(bool value,const char* message) {if(!value)throw std::runtime_error(message);}
float Distance(XMFLOAT3 a,XMFLOAT3 b) {return std::sqrt((a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y)+(a.z-b.z)*(a.z-b.z));}
void Finite(const visual::BodyPalette& p) {
 for(unsigned i=0;i<visual::paletteBones;++i) for(const auto* matrix:{&p.joints[i],&p.normals[i]})
   for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c)Check(std::isfinite(matrix->m[r][c]),"Non-finite creature palette");
}
void DistalJoints() {
 // Both variants lead with different legs. The loaded hock must stay
 // open through recovery, including the interval after the hit marker.
 for(auto role:{bestiary::Role::Wolf,bestiary::Role::Leader})
   for(auto action:{bestiary::Action::Maul,bestiary::Action::Snap,bestiary::Action::Stagger})
     for(unsigned frame=0;frame<32;++frame) {
       authored::Gesture g;
       auto& b=g.beast;
       b.role=role;
       auto& layer=action==bestiary::Action::Stagger?b.reaction:b.attack;
       layer.weight=1;layer.action=action;
       const float phase=float(frame)/31;
       layer.frame=phase*bestiary::Get(role,action).End();
       const auto rig=authored::Pose(A::Wolf,1.37f+phase,0,0,0,g);
       if(role==bestiary::Role::Leader && action==bestiary::Action::Snap && frame==15) {
         const auto fore=authored::quadruped::Paw(rig,A::Wolf,1);
         Check(std::abs(fore.y-.065f)<.003f,"Scapula lift pulled the lead paw off the ground");
       }
       for(unsigned i:{2u,3u}) {
         const auto leg=authored::quadruped::Limb(A::Wolf,i);
         const auto knee=authored::quadruped::Point(rig,leg.lower,leg.knee);
         const auto heel=authored::quadruped::Point(rig,leg.ankle,leg.wrist);
         const auto paw=authored::quadruped::Paw(rig,A::Wolf,i);
         const auto shin=XMVector3Normalize(XMLoadFloat3(&knee)-XMLoadFloat3(&heel));
         const auto foot=XMVector3Normalize(XMLoadFloat3(&paw)-XMLoadFloat3(&heel));
         Check(XMVectorGetX(XMVector3Dot(shin,foot))<.8192f,"Wolf hock closed below 35 degrees");
       }
     }
 // A leather strip trailing a thigh can enter the boot envelope. Only
 // the greave beside it belongs to the ankle.
 {
   visual::Geometry detail;
   detail.vertices.assign(2,{{.146f,.183f,.064f},{0,0,1},{1,1,1,float(visual::Material::SaddleLeather)}});
   visual::SkinInfluence skin[2]={{{4,0,0,0},{1,0,0,0}},{{5,0,0,0},{1,0,0,0}}};
   authored::articulation::Fit(A::Skeleton,detail,skin,true);
   Check(skin[0].bones[0]==4 && skin[0].weights.x==1,"Tabard caught the ankle when the knee flexed");
   Check(skin[1].bones[0]==authored::articulation::ankle+1,"Shin plate missed its boot");
 }
 // Adjacent throat vertices can arrive with radically different dominant
 // joints after decimation. They must still move as one piece of skin.
 for(float sign:{-1.f,1.f}) {
   visual::Geometry neck;
   neck.vertices={{{sign*.1479f,.7694f,.5222f},{0,0,1},{}},
                  {{sign*.1278f,.7923f,.5534f},{0,0,1},{}}};
   const unsigned leg=sign>0?10u:15u;
   visual::SkinInfluence w[2]={{{leg,leg-1,0,0},{.477f,.523f,0,0}},{{4,5,0,0},{.6f,.4f,0,0}}};
   authored::articulation::Fit(A::Wolf,neck,w,false);
   for(unsigned frame=0;frame<32;++frame) {
     authored::Gesture g;
     g.beast.role=bestiary::Role(0);g.beast.cycle=float(frame)/32;g.beast.moving=1;g.beast.bound=1;
     const auto rig=authored::Pose(A::Wolf,1.37f+g.beast.cycle,0,0,0,g);
     const auto eval=[&](unsigned i) {
       const auto& wi=w[i].weights;
       const float weight[4]={wi.x,wi.y,wi.z,wi.w};
       auto q=XMVectorZero();
       for(unsigned j=0;j<4;++j) {
         const auto v=authored::quadruped::Point(rig,w[i].bones[j],neck.vertices[i].position);
         q+=XMLoadFloat3(&v)*weight[j];
       }
       return q;
     };
     Check(XMVectorGetX(XMVector3Length(eval(1)-eval(0)))<.08f,"Wolf throat splits at full reach");
   }
 }
 for(unsigned side=0;side<2;++side) {
   const auto leg=authored::quadruped::Limb(A::Wolf,side);
   visual::Geometry detail;
   for(float h:{.042f,.151f,.25f})
     detail.vertices.push_back({{leg.paw.x,h,.323f},{0,1,0},{}});
   visual::SkinInfluence skin[3]{};
   authored::articulation::Fit(A::Wolf,detail,skin,true);
   Check(skin[0].bones[2]==leg.toe && skin[0].weights.z>.99f,"Forepaw pad stretched with the radius");
   Check(skin[1].bones[1]==leg.ankle && skin[1].weights.y>.5f,"Forepaw carpal bridge missing");
   Check(skin[2].bones[0]==leg.lower && skin[2].weights.x>.99f,"Forelimb is attached to the toes");
 }
 // The lowered brush sits beside the hock. A hind-leg weight at its
 // root makes the silhouette split when that paw leaves the ground.
 for(unsigned lod=0;lod<3;++lod) {
   const auto mesh=authored::DecodeMesh(A::Wolf,lod);
   std::vector<visual::SkinInfluence> skin(mesh.geometry.vertices.size());
   authored::articulation::Fit(A::Wolf,mesh.geometry,skin.data(),false);
   unsigned brush=0;
   for(unsigned i=0;i<skin.size();++i) {
     const auto p=mesh.geometry.vertices[i].position;
     if(p.z>-.72f || p.y>.49f)continue;
     const auto& w=skin[i];
     Check(w.bones[0]>=19 && w.bones[1]<=21 && w.bones[1]==w.bones[0]+1 &&
           std::abs(w.weights.x+w.weights.y-1)<1e-5f,"Wolf brush bound to a hind leg");
     ++brush;
   }
   Check(brush>0,"Missing distal wolf brush");
 }
 using namespace authored;
 using quadruped::Point;
 for(bool elite:{false,true})for(unsigned frame=0;frame<96;++frame) {
   Gesture g;
   const float u=frame/96.f;
   g.beast.role=elite?bestiary::Role::Matriarch:bestiary::Role::Boar;
   g.beast.cycle=u;g.beast.moving=1;g.beast.bound=.62f;
   g.supportLift=.065f;g.supportPitch=.22f;g.supportRoll=-.04f;
   const auto pose=Pose(A::Boar,u,u,0,1,g);
   Finite(pose);
   for(unsigned i=0;i<4;++i) {
     const unsigned upper=articulation::shoulder+i,lower=articulation::shank+i,foot=articulation::hoof+i;
     const float x=(i&1)?-.274f:.274f;
     XMFLOAT3 a{x,.762f,i<2?.458f:-.406f},b{x,.369f,i<2?.342f:-.567f},c{x,.081f,i<2?.414f:-.396f};
     auto hip=Point(pose,upper,a),knee=Point(pose,lower,b),hoof=Point(pose,foot,c);
     Check(Distance(knee,Point(pose,upper,b))<.0001f && Distance(hoof,Point(pose,lower,c))<.0001f,"Separated boar hock or hoof");
     Check(std::abs(Distance(hip,knee)-Distance(a,b))<.0001f &&
           std::abs(Distance(knee,hoof)-Distance(b,c))<.0001f,"Boar segment stretched");
     Check(Distance(hoof,Point(pose,quadruped::Limb(A::Boar,i).upper,c))<.0001f,"Hoof lost its stance driver");
   }
 }
 // Both rear soles must land on the sockets used by the contact solver.
 // A correct joint palette alone can hide a displaced bind mesh.
 for(unsigned lod=0;lod<3;++lod) {
   auto mesh=DecodeMesh(A::Wolf,lod);
   for(unsigned i:{2u,3u}) {
     const auto leg=quadruped::Limb(A::Wolf,i);
     float nearest=1;
     for(auto& v:mesh.geometry.vertices)nearest=std::min(nearest,Distance(leg.paw,v.position));
     Check(nearest<.087f,"Wolf rear pad does not cover the contact socket");
   }
 }
 for(float side:{-1.f,1.f}) {
   visual::Geometry mesh;
   for(float y:{.064f,.48f,.828f,.830f})
     mesh.vertices.push_back({{.167f*side,y,y<.1f?-.33f:y<.6f?-.266f:-.386f},{0,1,0},{}});
   visual::SkinInfluence skin[4]{};
   for(auto& w:skin)w={{side>0?22u:26u,0,0,0},{1,0,0,0}};
   articulation::Fit(A::Wolf,mesh,skin,true);
   const auto leg=quadruped::Limb(A::Wolf,side>0?2:3);
   Check(skin[0].bones[2]==leg.toe && skin[0].weights.z>.91f,"Paw curls around the hock");
   Check(skin[1].bones[1]==leg.upper && skin[1].weights.y>.6f,"Knee pinned to abdomen");
   Check(skin[2].bones[0]==1 && skin[3].bones[0]==1 &&
         std::abs(skin[2].weights.x-skin[3].weights.x)<.01f,"Hard seam across the pelvis");
 }
 // A fully weighted contact tracks terrain even during swing. At rest
 // its whole cloven sole must share the plane, not just the old marker.
 for(unsigned i=0;i<4;++i) {
   auto rig=Pose(A::Boar,0);
   Gesture g;
   auto marker=quadruped::Limb(A::Boar,i);
   g.paws[i]={quadruped::Paw(rig,A::Boar,i),1};
   g.paws[i].target.z+=.072f;
   quadruped::Apply(rig,A::Boar,g);
   articulation::BoarLegs(rig,g);
   const auto rolled=Point(rig,articulation::hoof+i,marker.paw);
   Check(Distance(rolled,quadruped::Paw(rig,A::Boar,i))<.0001f,"Loaded hoof rolled through contact");
   auto toe=marker.paw;toe.z+=.074f;
   Check(std::abs(Point(rig,articulation::hoof+i,toe).y-rolled.y)<.0001f,"Loaded toe left support plane");
 }
 // The fitted layer is decoded from the same resource as the client.
 // Require complete shaft attachments, unbroken robes and matching feet on both LODs.
 auto gallery=atlas::Decode(atlas::EmbeddedBytes());
 for(unsigned role=0;role<unsigned(atlas::Frontier::Count);++role)for(unsigned lod=0;lod<2;++lod) {
   auto f=atlas::Frontier(role);auto asset=atlas::Base(f);
   auto& body=gallery[atlas::Slot(f)-atlas::first+lod];
   articulation::Fit(asset,body.mesh,body.influences.data(),true);
   unsigned haft=0,skirt=0,shoe=0;
   for(unsigned i=0;i<body.mesh.vertices.size();++i) {
     const auto& v=body.mesh.vertices[i];
     const auto& joint=body.influences[i];
     const auto w=joint.weights;
     Check(std::abs(w.x+w.y+w.z+w.w-1)<.0001f && std::min({w.x,w.y,w.z,w.w})>=0,"Invalid detail weights");
     if(asset==A::Revenant && v.position.y<.45f && v.color.w==float(visual::Material::ArmingCloth)) {
       for(unsigned j:joint.bones)Check(j<6,"An arm is pulling the revenant hem");
       ++skirt;
     }
     if(polearm::Armed(asset) && joint.bones[0]==polearm::socket && w.x==1)++haft;
     if(asset==A::Boar && v.position.y<.12f && joint.bones[3]>=articulation::hoof && w.w>.95f)++shoe;
   }
   if(polearm::Armed(asset))Check(haft>100,"Missing rigid shaft detail");
   if(asset==A::Revenant)Check(skirt>20,"Missing fitted robe");
   if(asset==A::Boar)Check(shoe>80,"Missing cloven hoof layer");
 }
}
void Solvers() {
 // The hind paw must pass outside the forepaw when the body gathers.
 // Check both wolves on the actual clip keys, before terrain contacts.
 for(unsigned role=0;role<2;++role) {
   unsigned passes[2]={};
   for(unsigned frame=0;frame<32;++frame) {
     authored::Gesture g;
     g.beast.role=bestiary::Role(role);
     g.beast.cycle=float(frame)/32;
     g.beast.moving=1;g.beast.bound=1;
     const auto rig=authored::Pose(A::Wolf,1.37f+g.beast.cycle,0,0,0,g);
     for(unsigned side=0;side<2;++side) {
       const auto fore=authored::quadruped::Paw(rig,A::Wolf,side);
       const auto hind=authored::quadruped::Paw(rig,A::Wolf,side+2);
       if(std::abs(fore.z-hind.z)>=.12f || std::abs(fore.y-hind.y)>=.16f)continue;
       ++passes[side];
       Check((hind.x-fore.x)*(side?-1.f:1.f)>.035f,"Gallop folds both paws onto one track");
     }
   }
   Check(passes[0] && passes[1],"Missing gather phase on one side of the gallop");
 }
 for(auto asset:{A::Wolf,A::Boar}) {
   const auto base=authored::Pose(asset,0);auto unchanged=base;
   authored::quadruped::Apply(unchanged,asset,{});
   Check(std::memcmp(&base,&unchanged,sizeof(base))==0,"Neutral foot constraints changed accepted bind");
   for(unsigned i=0;i<4;++i) {
     const auto paw=authored::quadruped::Paw(base,asset,i);
     auto target=paw;target.y+=.045f;target.z+=.015f;
     authored::Gesture g;g.paws[i]={target,1};auto solved=base;authored::quadruped::Apply(solved,asset,g);Finite(solved);
     const auto actual=authored::quadruped::Paw(solved,asset,i);
     Check(Distance(actual,target)<.007f,"Reachable paw target not solved");
     for(unsigned other=0;other<4;++other)if(other!=i)
       Check(Distance(authored::quadruped::Paw(solved,asset,other),authored::quadruped::Paw(base,asset,other))<1e-6f,"One leg moved another leg");
     if(asset==A::Wolf) {
       const auto leg=authored::quadruped::Limb(asset,i);
       const auto point=[&](const auto& p,unsigned bone,XMFLOAT3 bind){return authored::quadruped::Point(p,bone,bind);};
       const float before=Distance(point(base,leg.lower,leg.knee),point(base,leg.upper,leg.hip));
       const float after=Distance(point(solved,leg.lower,leg.knee),point(solved,leg.upper,leg.hip));
       Check(std::abs(after-before)<1e-5f,"Wolf IK stretches upper limb");
       Check(Distance(point(solved,leg.upper,leg.knee),point(solved,leg.lower,leg.knee))<.0001f,"Wolf knee joint disconnected");
       Check(Distance(point(solved,leg.lower,leg.wrist),point(solved,leg.ankle,leg.wrist))<.0001f,"Wolf wrist joint disconnected");
     }
     g.paws[i].target={100,-100,100};auto distant=base;authored::quadruped::Apply(distant,asset,g);Finite(distant);
     Check(Distance(paw,authored::quadruped::Paw(distant,asset,i))<.30f,"Unreachable foot tears limb");
     g.paws[i].target.x=std::numeric_limits<float>::quiet_NaN();auto invalid=base;
     authored::quadruped::Apply(invalid,asset,g);Finite(invalid);
     Check(std::memcmp(&base,&invalid,sizeof(base))==0,"Invalid paw target did not retain pose");
   }
 }
}
void Terrain() {
 const auto ground=[](rpg::Vec2 p){return .12f*p.x+.22f*p.z+.035f*std::sin(p.x*8)*std::cos(p.z*5);};
 for(auto asset:{A::Wolf,A::Boar})for(float yaw:{0.f,1.1f,3.1f}) {
   authored::Gesture gesture=presentation::BeastLocomotion::Support({0,0},yaw,asset==A::Wolf,ground);
   presentation::QuadrupedContacts feet;
   for(int frame=0;frame<120;++frame) {
     gesture.paws={};const auto base=authored::Pose(asset,0,0,0,0,gesture);
     feet.Update(1.f/120,asset,400,{0,0},yaw,0,0,0,base,gesture,ground);
     Check(feet.count==0,"Standing/spawn emitted phantom footsteps");
   }
   const auto corrected=authored::Pose(asset,0,0,0,0,gesture);Finite(corrected);
   for(unsigned i=0;i<4;++i) {
     const auto paw=authored::quadruped::Paw(corrected,asset,i);
     const rpg::Vec2 world{std::cos(yaw)*paw.x+std::sin(yaw)*paw.z,-std::sin(yaw)*paw.x+std::cos(yaw)*paw.z};
     const float error=std::abs(paw.y-ground(world)-(asset==A::Wolf?.065f:.08f));
     Check(error<.025f,"Standing paw failed rough slope contact");
   }
   gesture.paws={};auto base=authored::Pose(asset,0);
   feet.Update(.02f,asset,400,{20,20},yaw,0,.5f,2,base,gesture,ground);
   Check(feet.count==0,"Teleport emitted footsteps");
   feet.Reset();Check(feet.count==0 && !feet.Planted(0),"Contact reset retained anchors");
 }
}
void RatesAndLifecycle() {
 const auto flat=[](rpg::Vec2){return 0.f;};
 for(auto asset:{A::Wolf,A::Boar}) {
   int reference=-1;
   for(int hz:{22,30,60,144,1000}) {
     presentation::QuadrupedContacts feet;authored::Gesture gesture;unsigned events=0;
     const float speed=1.4f,travel=asset==A::Wolf?authored::wolf::TravelAtSpeed(speed):speed/3.2f;
     const float stride=asset==A::Wolf?authored::wolf::Blend(travel).stride:1.15f;
     for(int n=0;n<hz*3;++n) {
       const float t=float(n)/hz,phase=t*speed/stride*motion::tau;
       gesture.paws={};const auto base=authored::Pose(asset,t,phase,0,travel,gesture);
       feet.Update(1.f/hz,asset,400,{0,t*speed},0,phase,travel,speed,base,gesture,flat);
       events+=feet.count;
       for(unsigned i=0;i<feet.count;++i)Check(std::abs(feet.events[i].position.y)<1e-6f && feet.events[i].strength>0,"Foot event not on actual terrain");
       const auto pose=authored::Pose(asset,t,phase,0,travel,gesture);Finite(pose);
     }
     if(reference>=0)Check(std::abs(reference-int(events))<=2,"Touchdown count varies with refresh rate");
     Check(events>8 && events<30,"Missing or excessive touchdown events");reference=int(events);
   }
   rpg::Enemy enemy;enemy.id=400;enemy.kind=asset==A::Wolf?rpg::EnemyKind::Wolf:rpg::EnemyKind::Boar;
   enemy.health=enemy.MaxHealth();enemy.position={0,-10};enemy.state=rpg::EnemyState::Idle;
   presentation::BeastLocomotion beast;beast.Reset(enemy.id);motion::MovementSample movement;
   for(int n=0;n<240;++n)beast.Update(1.f/120,enemy,movement,{},1,false);
   Check(std::abs(beast.gesture.headYaw)>.01f && beast.feet.count==0,"Idle animal lacks quiet motion or emits steps");
   const float idle=beast.idleBlend;enemy.windup=.2f;enemy.state=rpg::EnemyState::Pursuing;
   for(int n=0;n<60;++n)beast.Update(1.f/120,enemy,movement,{},1,true);
   Check(beast.idleBlend<idle*.05f,"Quiet gestures did not yield to combat");
   beast.feet.count=2;enemy.health=0;beast.Update(.02f,enemy,movement,{},1,true);
   Check(beast.feet.count==0,"Dead creature replayed last footsteps");
   beast.Reset();Check(beast.gesture.paws[0].weight==0 && beast.feet.count==0,"Respawn retained paw targets");
   enemy.health=enemy.MaxHealth();beast.Update(.02f,enemy,movement,{},1,false,false);
   Check(beast.gesture.paws[0].weight==0,"Distant animal retained detailed IK work");
   beast.Update(.02f,enemy,movement,{},1,false,true);
   Check(beast.feet.count==0,"Entering detailed range emitted stale contact sounds");
   enemy.windup=0;enemy.state=rpg::EnemyState::Idle;beast.idleBlend=1;beast.idleVelocity=0;
   beast.clock=double(motion::tau)*20-.001;beast.Update(.0005f,enemy,movement,{},1,false);
   const auto old=beast.gesture;beast.Update(.001f,enemy,movement,{},1,false);
   Check(std::abs(old.headYaw-beast.gesture.headYaw)<.001f && std::abs(old.tail-beast.gesture.tail)<.001f,"Idle clock wrap snapped a gesture");
 }
}
void EventsAndEffects() {
 presentation::CreatureContacts contacts;
 for(unsigned i=0;i<30;++i)contacts.Add({400+i,{17-float(i)*.5f,0,0},0,1,i%2==0},{0,0});
 Check(contacts.count==16,"Contact pool overflow");
 for(unsigned i=0;i<contacts.count;++i)Check(contacts.events[i].position.x<=10,"Nearby contacts displaced by distant ones");
 contacts.Add({999,{100,0,0},0,1,false},{0,0});Check(contacts.count==16,"Out-of-range contact accepted");
 contacts.Reset();rpg::Simulation state;sound::Events audio;const auto player=state.Player();
 for(unsigned i=0;i<8;++i)contacts.Add({400+i,{player.x+8-i,0,player.z},0,1,i%2==0},player);
 const auto save=state.Save();audio.Update(state,&contacts);Check(audio.count==3,"Ground sound burst must select at most three nearest contacts");
 for(unsigned i=0;i<audio.count;++i)Check(audio.spatial[i] && audio.origins[i].x-player.x<=3.01f,"Ground sound lost spatial position/nearest priority");
 Check(save==state.Save(),"Presentation changed durable gameplay state");
 contacts.Reset();audio.Update(state,&contacts);Check(audio.count==0,"Empty contact frame replayed a sound");
 contacts.Add({999,{player.x,0,player.z},std::numeric_limits<float>::quiet_NaN(),1,false},player);
 Check(contacts.count==0,"Invalid heading entered contact effects");
 contacts.Add({400,{player.x+1,0,player.z},0,.65f/4,true},player);audio.Update(state,&contacts);
 Check(audio.count==1 && audio.cues[0]>=sound::Cue::HoofGrass && audio.cues[0]<=sound::Cue::HoofWood,"Slow roaming boar steps became silent");
 for(bool hoof:{false,true})for(int z=-100;z<100;z+=5)for(int x=-100;x<100;x+=5) {
   const auto expected=sound::GroundCue(state.Map(),{float(x),float(z)});
   const auto cue=sound::CreatureGroundCue(state.Map(),{float(x),float(z)},hoof);
   Check(sound::IsStep(cue) && cue!=expected,"Species terrain selection fell back to player steps");
 }
 CombatEffects effects;rpg::Vec2 soil{};bool found=false;
 for(int x=-10;x<=10&&!found;++x)for(int z=-20;z<=0&&!found;++z) {
   rpg::Vec2 p{float(x),float(z)};if(state.Map().SurfaceAt(p).paving<.1f){soil=p;found=true;}
 }
 Check(found,"Soil fixture absent");
 for(unsigned n=0;n<100;++n)effects.EmitFootstep({400,{soil.x,0,soil.z},0,1,false},state.Map());
 Check(effects.FootprintCount()==64,"Footprint pool exceeded capacity");
 for(int n=0;n<60;++n)effects.Advance(.05f);
 Check(effects.FootprintCount()==0,"Footprints failed to expire");
 effects.EmitFootstep({400,{soil.x,0,soil.z},0,1,true},state.Map());effects.Reset();
 Check(effects.FootprintCount()==0,"Reset retained footprints");
 bool stone=false;
 for(int x=-10;x<=10&&!stone;++x)for(int z=-10;z<=10&&!stone;++z) {
   const rpg::Vec2 p{float(x),float(z)};
   if(state.Map().SurfaceAt(p).paving>.5f) {
     effects.EmitFootstep({400,{p.x,0,p.z},0,1,true},state.Map());stone=true;
   }
 }
 Check(stone&&effects.FootprintCount()==0,"Stone should sound but not retain soil prints");
}
void Workload() {
 // Measure only presentation math after resource warmup, not an asserted FPS.
 std::array<presentation::BeastLocomotion,36> controllers;
 std::array<rpg::Enemy,36> enemies;
 for(unsigned i=0;i<enemies.size();++i) {
   auto& e=enemies[i];e.id=400+i;e.kind=i%2?rpg::EnemyKind::Wolf:rpg::EnemyKind::Boar;
   e.health=e.MaxHealth();e.position={float(i%6)*2,-10.f-float(i/6)*2};controllers[i].Reset(e.id);
 }
 motion::MovementSample move;move.forward=1;
 const auto start=std::chrono::steady_clock::now();
 for(unsigned frame=0;frame<120;++frame)for(unsigned i=0;i<enemies.size();++i) {
   auto& e=enemies[i];e.movementDistance=.015f;e.position.z+=e.movementDistance;
   controllers[i].Update(1.f/60,e,move,{},1,false);
 }
 const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/120;
 std::cout<<"36 near creatures, presentation CPU average: "<<ms<<" ms/update (not whole-game FPS)\n";
}
void CloseFittings() {
 visual::BodyGeometry sample;
 for(auto p:{XMFLOAT3{0,0,0},XMFLOAT3{1,0,0},XMFLOAT3{0,1,0},XMFLOAT3{1,1,0}})
   sample.mesh.vertices.push_back({p,{0,0,1},{.2f,.3f,.4f,18}});
 sample.mesh.indices={0,1,2,2,1,3};
 sample.influences.resize(4,{{1,2,0,0},{.75f,.25f,0,0}});
 sample.influences[2]={{2,1,0,0},{.75f,.25f,0,0}};
 atlas::detail::Forge(sample);
 const auto& faces=sample.mesh.indices;
 Check(sample.mesh.vertices.size()==9 && sample.influences.size()==9 && faces.size()==24,
       "Lost a fitting vertex or failed to weld an edge");
 Check(faces[5]==faces[13],"Neighbouring plates split their shared edge");
 const auto& w=sample.influences[faces[5]];
 Check(w.bones[0]!=w.bones[1] && w.weights.x==.5f && w.weights.y==.5f,
       "Interpolated weights by slot instead of joint");
 // A chased metal strip can be much narrower than the half-edge
 // displacement implied by the surface normals at its two ends.
 visual::BodyGeometry rim;
 rim.mesh.vertices={{{0,0,0},{0,.8f,.6f},{1,1,1,18}},
                    {{1,0,0},{.48f,.64f,.6f},{1,1,1,18}},
                    {{.4f,.004f,0},{0,.8f,.6f},{1,1,1,18}}};
 rim.mesh.indices={0,1,2};
 rim.influences.assign(3,{{1,0,0,0},{1,0,0,0}});
 atlas::detail::Forge(rim);
 for(unsigned k=0;k<12;k+=3) {
   const auto p=rim.mesh.vertices.at(rim.mesh.indices.at(k)).position;
   const auto q=rim.mesh.vertices.at(rim.mesh.indices.at(k+1)).position;
   const auto r=rim.mesh.vertices.at(rim.mesh.indices.at(k+2)).position;
   Check((q.x-p.x)*(r.y-p.y)-(r.x-p.x)*(q.y-p.y)>.00019f,"Curvature folded a narrow metal rim");
 }
 visual::BodyGeometry tuft;
 for(unsigned j=0;j<8;++j) {
   const float code=float(16+(j%2)*8+j/2*2)/1024;
   tuft.mesh.vertices.push_back({{.01f*(j%2),.028f*(j/2),0},{0,0,1},{.4f,.5f,.6f,17+code}});
   tuft.influences.push_back({{j+1,0,0,0},{1,0,0,0}});
 }
 tuft.mesh.indices={2,1,0,3,1,2,4,3,2,5,3,4,6,5,4,7,5,6};
 auto fans=tuft;
 for(unsigned j=0;j<8;++j) {
   auto v=tuft.mesh.vertices[j];
   v.position.x=.03f+v.position.x*2;
   fans.mesh.vertices.push_back(v);
   fans.influences.push_back({{12,0,0,0},{1,0,0,0}});
 }
 for(auto j:tuft.mesh.indices)fans.mesh.indices.push_back(j+8);
 const auto fibreCount=atlas::detail::Comb(fans,true);
 Check(fibreCount==fans.mesh.indices.size(),"Wrong translucent index range");
 unsigned wide=0,narrow=0;
 for(auto j:fans.mesh.indices) {
   Check(j>=16 && j<fans.mesh.vertices.size(),"Bristle index outside expanded groom");
   const auto& v=fans.mesh.vertices[j];
   const auto root=fans.influences.at(j).bones[0];
   Check(root==1 || root==12,"Bristle borrowed a joint from another guide");
   (root==12?wide:narrow)++;
   Check(v.color.w>17 && v.color.w<18 && std::abs(Distance(v.normal,{})-1)<1.e-4f,
         "Invalid groom UV packing or fibre normal");
   const auto code=unsigned(std::lround((v.color.w-17.f)*524288.f));
   const unsigned corner=(j-16)%8;
   Check((code&255)!=0 && (code&256)==0 && ((code>>9)&15)==(corner%2)*8+(corner/2)*2,
         "Coverage bits corrupted the groom texture coordinates");
 }
 Check(narrow && wide==2*narrow,"Root width lost during coat expansion");
 // In the game a solid claw or piece of a muzzle precedes the fibres.
 tuft.mesh.indices.insert(tuft.mesh.indices.begin(),{0,1,2});
 const auto coatCount=atlas::detail::Comb(tuft,false);
 Check(coatCount+3==tuft.mesh.indices.size(),"Claw blended with the fur");
 tuft.mesh.indices.erase(tuft.mesh.indices.begin(),tuft.mesh.indices.begin()+3);
 Check(tuft.mesh.indices.size()>18 && tuft.influences.size()==tuft.mesh.vertices.size(),"Missing guard hairs");
 for(auto j:tuft.mesh.indices) {
   Check(j>=8 && j<tuft.mesh.vertices.size(),"Guard hair index outside its fan");
   Check(tuft.influences[j].bones[0]==1,"Guard hair tip slipped to another joint");
 }
}
void AtlasIndexPages() {
 // A synthetic VI01 archive keeps this boundary test independent of the current art.
 struct Packed {
   XMFLOAT3 position;
   std::int16_t normal[3]{0,0,32767};
   std::uint16_t material=0;
   std::uint8_t color[4]{},joints[4]{},weights[4]{255};
 };
 static_assert(sizeof(Packed)==32);
 constexpr unsigned slot=atlas::Slot(atlas::Frontier::Wolf)-atlas::first;
 constexpr unsigned firstPage=65535,vertices=firstPage+3;
 std::size_t lastPage=0;
 const auto fixture=[&](unsigned version,bool large) {
   std::string bytes="VI01";
   const auto put=[&](const auto& v){bytes.append(reinterpret_cast<const char*>(&v),sizeof(v));};
   put(version);put(atlas::models);put(atlas::lods);
   for(unsigned i=0;i<atlas::models*atlas::lods;++i) {
     const bool paged=large && i==slot;
     const unsigned count=paged?vertices:i%atlas::lods?3u:9u;
     put(i);put(count);put(count); // one index per vertex
     for(unsigned j=0;j<count;j+=3) {
       const float x=float(j/3%256)/256,y=float(j/3/256)/256;
       for(auto p:{XMFLOAT3{x,y,0},XMFLOAT3{x+.001f,y,0},XMFLOAT3{x,y+.001f,0}})put(Packed{p});
     }
     if(paged){put(0u);put(firstPage);}
     for(unsigned j=0;j<(paged?firstPage:count);++j)put(std::uint16_t(j));
     if(paged) {
       lastPage=bytes.size();
       put(firstPage);put(3u);
       for(unsigned j=0;j<3;++j)put(std::uint16_t(j));
     }
   }
   return bytes;
 };
 Check(atlas::Decode(fixture(1,false))[slot].mesh.indices.size()==9,"Legacy VI archive rejected");
 const auto bytes=fixture(2,true);
 const auto library=atlas::Decode(bytes);
 const auto& mesh=library[slot].mesh;
 Check(mesh.vertices.size()==vertices && mesh.indices.size()==vertices,"Lost VI page geometry");
 for(unsigned j=0;j<vertices;++j)Check(mesh.indices[j]==j,"Incorrect VI page index rebasing");
 const auto reject=[&](std::size_t offset,auto value,const char* message) {
   auto broken=bytes;std::memcpy(broken.data()+offset,&value,sizeof(value));
   try {(void)atlas::Decode(broken);}catch(const std::runtime_error&){return;}
   Check(false,message);
 };
 reject(4,1u,"Legacy VI accepted a paged mesh");
 reject(lastPage,vertices,"Accepted VI page base outside mesh");
 reject(lastPage+4,0u,"Accepted empty VI page");
 reject(lastPage+4,2u,"Accepted partial triangle in VI page");
 reject(lastPage+4,6u,"Accepted VI page longer than remaining indices");
 reject(lastPage+8,std::uint16_t(3),"Accepted VI index outside rebased mesh");
}
void Archive() {
 const auto bytes=bestiary::Embedded();
 const auto bank=bestiary::Decode(bytes);
 unsigned keys=0;
 for(const auto& set:bank)for(const auto& clip:set)keys+=clip.count;
 Check(keys==1088,"Frontier beast samples missing");
 const auto reject=[](std::string_view data){
   try {(void)bestiary::Decode(data);}catch(const std::runtime_error&){return;}
   Check(false,"Accepted invalid Frontier beast motion");
 };
 reject(bytes.substr(0,bytes.size()-1));reject(std::string(bytes)+"!");
 for(const auto pos:{0u,16u,20u,24u,28u,32u,52u}) {
   std::string broken(bytes);std::memset(broken.data()+pos,0xff,4);reject(broken);
 }
}
void Hunt() {
 using O=rpg::BeastOutcome;using B=bestiary::Action;
 auto game=std::make_unique<Game>();game->Initialize();
 auto frame=std::make_unique<presentation::RenderFrame>();
 for(int hz:{30,60,144})for(unsigned i=0;i<std::size(fieldtest::hunts);++i) {
   fieldtest::StartHunt(*game,i);
   const auto take=fieldtest::hunts[i];
   const auto& s=game->State();const auto& e=s.Beasts().front();
   const auto expected=take.defense==fieldtest::Defense::Guard?O::Absorbed:take.defense==fieldtest::Defense::Dodge?O::Miss:O::Hit;
   const auto role=presentation::BeastPerformance::Select(take.wolf,take.elite);
   const auto attack=take.elite?B::Maul:B::Snap;
   const auto& marks=bestiary::Get(role,attack).marks;
   const auto read=[&]()->const presentation::RenderFrame::ActorVisual&{
     Check(game->CaptureRenderFrame(*frame,false),"Hunt render frame");
     const auto& a=frame->Actors().at(s.Enemies().size());
     Check(a.id==e.id && a.gesture.beast.role==role,"Hunt rig changed identity");
     return a;
   };
   int released=-1;bool reaction=false;
   for(int tick=0;tick<hz*3;++tick) {
     game->ExecuteCommand(fieldtest::HuntInput(*game,i,tick==0),1.f/hz);
     game->TakeSoundEvents();
     for(unsigned n=0;n<s.VisualEventCount();++n) {
       const auto& event=s.VisualEvents()[n];
       if(event.actor!=e.id || event.beastOutcome==O::None)continue;
       Check(released<0 && event.beastOutcome==expected,"Wrong or duplicate beast outcome");
       released=tick;
       const auto& a=read();const auto& layer=a.gesture.beast.attack;
       Check(layer.action==attack && layer.weight>.99f && std::abs(layer.frame-marks[1])<.55f,"Strike did not meet contact marker");
       const bool struck=s.Health()<100;
       Check(struck==(expected==O::Hit),"Hunt health disagrees with outcome");
       if(expected==O::Absorbed)Check(s.Barrier()>0,"Guard did not absorb");
       {
         presentation::BeastLocomotion probe;probe.gesture=a.gesture;probe.phase=a.phase;probe.travel=a.travel;
         const auto jaw=probe.Mouth(e.position,a.facing,take.wolf,float(a.clock),a.attack);
         const float gap=std::hypot(jaw.x-s.Player().x,jaw.z-s.Player().z);
         const float height=jaw.y-rpg::WorldMap::Height(s.Player());
         if(expected!=O::Miss)Check(gap<.56f && height>.25f && height<1.5f,"Distant or buried animal hit");
         else Check(gap>1.8f,"Missed animal steered after the player");
         if(hz==60)std::cout<<"Hunt "<<i<<" gap "<<gap<<" height "<<height<<"\n";
       }
     }
     if(released>=0 && tick==released+hz/4) {
       const auto& layer=read().gesture.beast.reaction;
       reaction=layer.action==B::Break && layer.weight>.1f;
     }
   }
   Check(released>0 && reaction==(expected!=O::Hit),"Check or recovery missing");
   const auto& p=read().gesture.beast;
   Check(p.attack.weight==0 && p.reaction.weight==0 && !p.lift && !p.reach,"Hunt did not settle");
 }
 // Blocked at the edge of the pine cache. The boar must check its
 // weight on contact, without a second release at the end of the windup.
 for(int hz:{30,120,144}) {
   Check(game->RestoreSnapshot(packtest::Start(4)),"Load wildlife cover");
   game->TakeSoundEvents();
   const auto& s=game->State();
   const auto id=packtest::shots[4].boar;
   int collision=-1,ground=0,wood=0;
   bool checked=false;
   rpg::Vec2 origin{};
   for(int tick=0;tick<2*hz;++tick) {
     game->ExecuteCommand(packtest::Input(4,tick,hz),1.f/hz);
     for(unsigned n=0;n<s.VisualEventCount();++n) {
       const auto& e=s.VisualEvents()[n];
       if(e.actor!=id || e.kind!=rpg::CombatVisualKind::BeastCollision)continue;
       Check(collision<0,"Repeated cover contact");
       collision=tick;origin=e.position;
     }
     const auto sounds=game->TakeSoundEvents();
     for(unsigned n=0;n<sounds.count;++n) {
       const auto cue=sounds.cues[n];
       Check(cue!=sound::Cue::BoarRush,"Blocked rush played a second impact");
       if(!sounds.spatial[n] || collision<0 ||
          std::hypot(sounds.origins[n].x-origin.x,sounds.origins[n].z-origin.z)>.015f)continue;
       ground+=cue==sound::Cue::LandDirt;
       wood+=cue==sound::Cue::HoofWood;
     }
     if(collision>=0 && tick==collision+int(.225f*hz)) {
       Check(game->CaptureRenderFrame(*frame,false),"Cover render frame");
       const auto& a=frame->Actors().at(s.Enemies().size()+rpg::population::pineBoar);
       const auto& p=a.gesture.beast;
       Check(a.id==id && p.attack.weight<.01f && p.reach<.01f &&
         p.reaction.action==B::Break && p.reaction.weight>.85f,"Missing brace at chest");
       checked=true;
     }
   }
   Check(ground==1 && wood==1 && checked,"Lost or repeated debris sounds");
 }
 for(unsigned i:{1u,5u}) {
   fieldtest::StartHunt(*game,i,rpg::ClassId::Scout);
   const auto& s=game->State();const auto id=s.Beasts().front().id;
   bool dodged=false;
   for(int n=0;n<150;++n) {
     game->ExecuteCommand(fieldtest::HuntInput(*game,i,n==0),1.f/60);
     for(unsigned j=0;j<s.VisualEventCount();++j) {
       const auto& event=s.VisualEvents()[j];
       if(event.actor==id && event.beastOutcome!=O::None) {
         Check(!dodged && event.beastOutcome==O::Evaded && s.Health()==s.MaxHealth(),"Scout evasion became a block");
         dodged=true;
       }
     }
   }
   Check(dodged,"Missing evasion outcome");
 }
}
void Footwork() {
 using B=bestiary::Action;
 for(unsigned role=0;role<4;++role) {
   float cycle=0,matched=0;unsigned steps=0;
   for(int hz:{30,60,144}) {
     rpg::Enemy e;e.id=408;e.kind=role<2?rpg::EnemyKind::Wolf:rpg::EnemyKind::Boar;
     e.position={-38.5f,24.7f};e.elite=role%2!=0;e.health=e.MaxHealth();
     e.state=rpg::EnemyState::Pursuing;e.facing=0;
     const auto asset=role<2?A::Wolf:A::Boar;
     presentation::BeastLocomotion b;b.Reset(e.id);b.Place(e);
     motion::MovementSample m{};
     const float dt=1.f/hz;
     unsigned touches=0;float low=1,slip=0,jump=0;
     XMFLOAT3 last[4]{};bool planted[4]{};
     for(int n=0;n<3*hz;++n) {
       const float speed=n<hz?3.1f:n<2*hz?0.f:-1.2f;
       e.movementDistance=std::abs(speed)*dt;e.position.z+=speed*dt;
       m.forward=speed<0?-1.f:1.f;
       b.Update(dt,e,m,{},1,true);touches+=b.feet.count;
       const auto rig=authored::Pose(asset,float(b.clock),b.phase,0,b.travel,b.gesture);Finite(rig);
       for(unsigned l=0;l<4;++l) {
         auto paw=authored::quadruped::Paw(rig,asset,l);
         paw.x+=e.position.x;paw.z+=e.position.z;paw.y+=rpg::WorldMap::Height(e.position);
         low=std::min(low,paw.y-rpg::WorldMap::Height({paw.x,paw.z}));
         const bool pin=b.feet.Planted(l);
         if(n>0) {
           const float delta=Distance(paw,last[l]);
           jump=std::max(jump,delta);
           if(pin && planted[l])slip=std::max(slip,Distance(paw,last[l]));
         }
         planted[l]=pin;last[l]=paw;
       }
       if(n==hz)cycle=b.gesture.beast.cycle;
       if(n>hz && n<2*hz)Check(cycle==b.gesture.beast.cycle,"Braking advanced a stationary paw cycle");
     }
     const auto& p=b.gesture.beast;
     std::cout<<"Paws "<<role<<"/"<<hz<<" rate "<<p.cycle<<" steps "<<touches<<" low "<<low<<" slide "<<slip<<" max "<<jump<<"\n";
     if(hz==30){matched=p.cycle;steps=touches;}
     Check(std::abs(p.cycle-matched)<.0001f && touches==steps,"Stride or touchdown count depends on refresh rate");
     Check(low>.015f && slip<.11f && jump*hz<17.f,"Foot came through slope or popped on a stride transition");
     Check(p.reverse>.99f && touches>=4,"No reverse locomotion or contacts");
     e.movementDistance=0;e.windup=e.WindupDuration()*.2f;
     b.Update(dt,e,{}, {},1,true);const auto held=p.attack.frame;
     e.windup=0;e.stunned=1;
     b.Update(dt,e,{}, {},1,true,true,rpg::BeastOutcome::None,true);
     Check(p.attack.weight>.9f && p.attack.frame==held && b.performance.cancelled,"Interruption played the rest of a bite");
     for(int n=0;n<hz/8;++n)b.Update(dt,e,{}, {},1,true);
     Check(p.reaction.action==B::Stagger && p.reaction.weight>.35f,"Missing flinch");
     for(int n=0;n<hz;++n)b.Update(dt,e,{}, {},1,true);
     Check(!p.attack.weight && !p.reaction.weight && !b.feet.count,"Stale interrupted strike");
     b.Reset();Check(!b.gesture.beast.Active() && !b.feet.Planted(0),"Rebind retained previous occupant");
   }
 }
}
void GameTransitions() {
 rpg::Simulation reference;const auto home=reference.Beasts()[0].home;rpg::Vec2 p{};bool found=false;
 for(unsigned i=0;i<16&&!found;++i) {
   const float angle=i*motion::tau/16;p={home.x+std::sin(angle)*5,home.z+std::cos(angle)*5};
   found=reference.CanStand(p)&&reference.Map().CanTravel(p,home,.45f);
 }
 Check(found,"No contact integration approach");
 auto snapshot=reference.Save();const auto at=snapshot.find('\n',snapshot.find("PROFILE "))+1;
 std::ostringstream row;row<<p.x<<' '<<p.z<<" 100 0 0 0";
 snapshot.replace(at,snapshot.find('\n',at)-at,row.str());
 Game game;game.Initialize();Check(reference.Load(snapshot)&&game.RestoreSnapshot(snapshot),"Creature integration fixture");
 bool contacted=false;
 for(unsigned n=0;n<240&&!contacted;++n) {
   reference.Update(1.f/60,{});game.ExecuteCommand({},1.f/60);
   Check(reference.Save()==game.State().Save(),"Contacts changed real navigation/combat/save state");
   contacted=game.CreatureSteps().count>0;
 }
 Check(contacted,"Live creatures did not feed shared foot contacts");
 game.SuspendInput();Check(game.CreatureSteps().count==0,"Focus suspension retained footsteps");
 game.ExecuteCommand({},0);Check(game.CreatureSteps().count==0,"Invalid game update retained footsteps");
 Check(game.RestoreSnapshot(game.State().Save())&&game.CreatureSteps().count==0&&game.Effects().FootprintCount()==0,"Reload retained contact history");
}
std::vector<unsigned char> Capture(Renderer& renderer,const std::filesystem::path& path) {
 Check(renderer.Capture(path.wstring())&&renderer.EndFrame(false)&&renderer.ValidateDebugMessages(),"Native creature/ground pass capture");
 using Microsoft::WRL::ComPtr;ComPtr<IWICImagingFactory> factory;ComPtr<IWICBitmapDecoder> decoder;
 ComPtr<IWICBitmapFrameDecode> frame;ComPtr<IWICFormatConverter> converter;
 Check(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))),"WIC factory");
 Check(SUCCEEDED(factory->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder)) &&
   SUCCEEDED(decoder->GetFrame(0,&frame)) && SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
   SUCCEEDED(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)),"Capture decoding");
 UINT w=0,h=0;converter->GetSize(&w,&h);std::vector<unsigned char> pixels(size_t(w)*h*4);
 Check(SUCCEEDED(converter->CopyPixels(nullptr,w*4,UINT(pixels.size()),pixels.data())),"Capture pixels");return pixels;
}
void NativeCaptures() {
 Win32Window window;Renderer renderer;
 Check(window.Create(GetModuleHandleW(nullptr),960,720,L"Creature motion checks",false)&&renderer.Initialize(window.GetHandle(),960,720),"Native renderer");
 const auto dir=std::filesystem::current_path()/"creature-motion-check";std::filesystem::create_directories(dir);
 for(auto asset:{A::Wolf,A::Boar})for(int view=0;view<3;++view) {
   const float yaw=float(view)*1.7f;
   const auto height=[](rpg::Vec2 p){return p.z*.20f+p.x*.10f;};
   presentation::QuadrupedContacts feet;authored::Gesture gesture;
   for(int n=0;n<120;++n) {
     gesture=presentation::BeastLocomotion::Support({0,0},yaw,asset==A::Wolf,height);
     const auto base=authored::Pose(asset,0,0,0,0,gesture);
     feet.Update(1.f/120,asset,400,{0,0},yaw,0,0,0,base,gesture,height);
   }
   renderer.BeginFrame();renderer.SetCamera({3,1.7f,3.5f},{0,.6f,0});
   const auto support=presentation::BeastLocomotion::Support({0,0},0,true,height);
   renderer.DrawMesh(visual::Mesh::Box,{0,-.08f,0},{7,.15f,7},{.33f,.32f,.27f,1},visual::Material::Stone,0,support.supportPitch,visual::ShadowMode::Cast,support.supportRoll);
   renderer.DrawAnimatedAsset(asset,{0,0,0},yaw,0,0,0,0,0,{1,1,1,1},gesture);
   Capture(renderer,dir/(std::to_string(unsigned(asset))+"-slope-"+std::to_string(view)+".png"));
 }
 std::vector<unsigned char> plain,marked;
 for(bool mark:{false,true}) {
   renderer.BeginFrame();renderer.SetCamera({0,3,3},{0,0,0});
   renderer.DrawMesh(visual::Mesh::Box,{0,-.10f,0},{6,.20f,6},{.6f,.55f,.45f,1},visual::Material::Stone);
   if(mark)renderer.DrawGroundMark({-.5f,.015f,-.5f},{-.5f,.015f,.5f},{.5f,.015f,.5f},{.5f,.015f,-.5f},{.08f,.06f,.04f,.65f});
   Check(renderer.EffectVertices()==(mark?6u:0u),"Ground vertices missing from shared budget");
   auto pixels=Capture(renderer,dir/(mark?"ground-mark.png":"ground-plain.png"));
   (mark?marked:plain)=std::move(pixels);
 }
 unsigned darker=0,brighter=0;
 for(size_t i=0;i<plain.size();i+=4) {
   const int before=int(plain[i])+plain[i+1]+plain[i+2],after=int(marked[i])+marked[i+1]+marked[i+2];
   darker+=after<before-6;brighter+=after>before+6;
 }
 Check(darker>300 && brighter<10,"Ground marks glow or do not draw with normal alpha");
 renderer.BeginFrame();for(unsigned i=0;i<2000;++i)renderer.DrawGroundMark({0,0,0},{0,0,1},{1,0,1},{1,0,0},{0,0,0,1});
 for(unsigned i=0;i<2000;++i)renderer.DrawEffectGlow({0,1,0},1,{1,1,1,1});
 Check(renderer.EffectVertices()<=Renderer::maxEffectVertices,"Ground plus spell effects exceeded shared vertex budget");
 Check(renderer.EndFrame(false)&&renderer.ValidateDebugMessages(),"Bounded ground/effect flush");
}
}
int main() {try {
 CoInitializeEx(nullptr,COINIT_MULTITHREADED);
 Solvers();DistalJoints();Terrain();RatesAndLifecycle();EventsAndEffects();Workload();CloseFittings();AtlasIndexPages();Archive();Footwork();Hunt();GameTransitions();NativeCaptures();
 std::cout<<"PASS: creature joints, terrain, refresh rates, lifecycle, sound/footprint bounds and native color/shadow passes\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
