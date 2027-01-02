#include "game/BeastLocomotion.h"
#include "game/CastEffects.h"
#include "game/CombatEffects.h"
#include "game/Game.h"
#include "game/RenderFrame.h"
#include "tests/FieldCombatFixture.h"
#include "tests/PackFixture.h"
#include "game/Population.h"
#include "engine/Audio.h"
#include "engine/Renderer.h"
#include "engine/CreatureRig.h"
#include "engine/CharacterModel.h"
#include "engine/WolfMouth.h"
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
// Without terrain targets, tilting or advancing a clip should move all
// sockets together. A planted pad used to drop 48 mm in Snap on an uphill
// slope, and a raised hind paw could deviate by 173 mm during a bound.
void WolfSupport(const visual::BodyPalette& flat,float time,authored::Gesture g) {
 using namespace authored::quadruped;
 for(float pitch:{-.36f,.36f}) {
   g.supportPitch=pitch;
   if(pitch>0) {
     g.supportRoll=.11f;g.supportLift=.035f;
     if(g.beast.attack.weight>0) {g.beast.reach=.72f;g.beast.lift=.11f;}
   }
   const auto supported=authored::Pose(A::Wolf,time,0,0,0,g);
   const auto frame=XMMatrixTranslation(0,g.beast.lift,g.beast.reach)*
     XMMatrixRotationRollPitchYaw(pitch,0,g.supportRoll)*XMMatrixTranslation(0,g.supportLift,0);
   const auto check=[&](unsigned joint,XMFLOAT3 bind) {
     const auto p=Point(flat,joint,bind);
     XMFLOAT3 expected;XMStoreFloat3(&expected,XMVector3TransformCoord(XMLoadFloat3(&p),frame));
     Check(Distance(Point(supported,joint,bind),expected)<.0001f,"Terrain or lunge altered wolf limb flexion");
   };
   for(unsigned i=0;i<4;++i) {
     const auto leg=Limb(A::Wolf,i);
     check(leg.upper,leg.hip);check(leg.lower,leg.knee);
     check(leg.ankle,leg.wrist);check(leg.toe,leg.paw);
   }
 }
}
void WolfCarriage() {
 // Adjacent points of the old nape were pulled by a shoulder blade and
 // an ear. Both layers should follow the spine at this seam instead.
 visual::Geometry nape;
 nape.vertices={{{.048f,1.153f,.275f},{0,1,0},{}},{{.048f,1.153f,.312f},{0,1,0},{}}};
 for(bool overlay:{false,true}) {
   visual::SkinInfluence skin[2]={{{9,14,0,0},{.6f,.4f,0,0}},{{7,8,0,0},{.6f,.4f,0,0}}};
   authored::articulation::Fit(A::Wolf,nape,skin,overlay);
   for(const auto& w:skin) {
     for(auto joint:w.bones)Check(joint>=2 && joint<=5,"Wolf crest picked up an ear or scapula");
     Check(std::abs(w.weights.x+w.weights.y+w.weights.z+w.weights.w-1)<1e-5f,"Wolf crest lost skin weight");
   }
   for(auto role:{bestiary::Role::Wolf,bestiary::Role::Leader}) {
     authored::Gesture g;
     g.beast.role=role;
     const auto standing=authored::Pose(A::Wolf,1.37f,0,0,0,g);
     const auto eye=authored::quadruped::Point(standing,5,{.132f,1.041f,.717f});
     const auto nose=authored::quadruped::Point(standing,5,{0,.92f,.981f});
     const auto withers=authored::quadruped::Point(standing,3,{0,1.156f,.2f});
     const auto left=authored::quadruped::Paw(standing,A::Wolf,2);
     const auto right=authored::quadruped::Paw(standing,A::Wolf,3);
     Check(std::max(left.z,right.z)<-.40f && std::abs(left.z-right.z)>.034f,
           "Wolf hind pads are tucked together under the abdomen at rest");
     Check(eye.y>withers.y+.022f && eye.y<withers.y+.195f,"Wolf lost its alert neck silhouette");
     Check(nose.z>eye.z+.18f && nose.y<eye.y,"Wolf muzzle tilted up at rest");
     for(unsigned frame=0;frame<32;++frame) {
       g.beast.cycle=frame/32.f;
       g.beast.bound=g.beast.moving=1;
       const auto rig=authored::Pose(A::Wolf,1.37f+g.beast.cycle,0,0,0,g);
       const auto a=visual::SkinVertex(nape.vertices[0],skin[0],rig).position;
       const auto b=visual::SkinVertex(nape.vertices[1],skin[1],rig).position;
       Check(Distance(a,b)<.080f && b.z>a.z,"Wolf nape pinches or separates during bound");
     }
   }
 }
}
void BoarHide() {
 using namespace authored::articulation;
 using authored::quadruped::Point;
 for(auto role:{bestiary::Role::Boar,bestiary::Role::Matriarch}) {
   authored::Gesture g;
   g.beast.role=role;
   g.supportRoll=.17f;
   const auto still=authored::Pose(A::Boar,1,0,0,0,g);
   g.beast.bound=g.beast.moving=1;
   float travel[4]{};
   for(unsigned frame=0;frame<64;++frame) {
     g.beast.cycle=frame/64.f;
     const auto pose=authored::Pose(A::Boar,1,0,0,0,g);
     for(unsigned i=0;i<4;++i) {
       const XMFLOAT3 side{(i&1)?-.274f:.274f,.876f,i<2?.39f:-.46f};
       const auto skin=BoarSkin(side);
       Check(skin.bones[3]==girdle+i && skin.weights.w>.99f,"Shoulder hide follows the wrong leg");
       Check(Distance(Point(still,0,side),Point(still,girdle+i,side))<.0001f,"Boar hide drifts at rest");
       const float slip=Distance(Point(pose,0,side),Point(pose,girdle+i,side));
       Check(slip<.09f,"Boar shoulder separated from the ribs");
       travel[i]=std::max(travel[i],slip);
     }
   }
   for(unsigned i=0;i<4;++i)Check(travel[i]>(i<2?.068f:.040f),"Boar side locked to the ribs");
 }
}
void WolfMotion() {
 using namespace authored::quadruped;
 using Role=bestiary::Role;
 using Action=bestiary::Action;
 for(auto role:{Role::Wolf,Role::Leader}) {
   // Translation interpolation previously detached the knee by over
   // 20 cm half-way between prowl and bound. Test both sides of the
   // transition, including a partial brake and a ground correction.
   for(float run:{0.f,.25f,.5f,.75f,1.f})for(unsigned tick=0;tick<72;++tick) {
     authored::Gesture g;
     g.beast.role=role;g.beast.moving=tick%2?.68f:1.f;
     g.beast.bound=run;g.beast.cycle=tick/72.f;
     g.supportPitch=.22f;g.supportRoll=-.08f;
     const auto raw=authored::Pose(A::Wolf,1,0,0,0,g);
     const unsigned contact=tick%4;
     auto pad=Paw(raw,A::Wolf,contact);
     pad.y+=.04f;
     g.paws[contact]={pad,1};
     const auto pose=authored::Pose(A::Wolf,1,0,0,0,g);
     for(unsigned i=0;i<4;++i) {
       const auto leg=Limb(A::Wolf,i);
       const auto seam=[&](unsigned joint,XMFLOAT3 p){
         Check(Distance(Point(pose,joint,p),Point(pose,joint+1,p))<.0001f,"Wolf limb disconnected across gait blend");
       };
       seam(leg.upper,leg.knee);seam(leg.lower,leg.wrist);seam(leg.ankle,leg.paw);
       if(i<2) {
         const auto padJoint=authored::articulation::elbowPad+i;
         const auto centre=Point(pose,leg.lower,leg.knee);
         Check(Distance(centre,Point(pose,padJoint,leg.knee))<.0001f,"Wolf elbow skin left the solved pivot");
         auto tip=leg.knee;
         tip.z-=.046f;
         Check(std::abs(Distance(centre,Point(pose,padJoint,tip))-.046f)<.0001f,"Wolf elbow volume compressed");
       }
     }
   }
   const auto action=role==Role::Leader?Action::Maul:Action::Snap;
   const auto& clip=bestiary::Get(role,action);
   const auto gape=[&](float fraction) {
     authored::Gesture g;
     g.beast.role=role;g.beast.attack={action,clip.marks[1]*fraction,1};
     const auto rig=authored::Pose(A::Wolf,1,0,0,0,g);
     const XMFLOAT3 hinge{0,.846f,.716f},lip{0,.848f,.933f};
     Check(Distance(Point(rig,5,hinge),Point(rig,6,hinge))<.0001f,"Wolf jaw slipped away from the skull");
     return Distance(Point(rig,5,lip),Point(rig,6,lip));
   };
   Check(gape(.90f)>.065f && gape(1.f)>.035f && gape(1.16f)<.002f,"Bite no longer closes across contact");
   float spread=0;
   unsigned gathered=0,extended=0,highGathered=0,highExtended=0;
   XMFLOAT3 previous[2]{},velocity[2]{};
   for(unsigned frame=0;frame<120;++frame) {
     authored::Gesture g;
     g.beast.role=role;g.beast.bound=g.beast.moving=1;g.beast.cycle=frame/120.f;
     const auto pose=authored::Pose(A::Wolf,1,0,0,0,g);
     // An extended silhouette alone does not establish suspension.
     // Check the edges of all four pads in both parts of the cycle.
     float clearance=1.f;
     for(unsigned i=0;i<4;++i)for(bool front:{false,true})
       clearance=std::min(clearance,authored::articulation::Sole(pose,A::Wolf,i,front).y);
     float span=0;
     for(unsigned i=0;i<2;++i) {
       const auto leg=Limb(A::Wolf,i);
       const auto elbow=Point(pose,leg.lower,leg.knee);
       const XMFLOAT3 delta{elbow.x-previous[i].x,elbow.y-previous[i].y,elbow.z-previous[i].z};
       if(frame>=2)Check(Distance(delta,velocity[i])<.009f,"Foreleg snaps at full extension");
       previous[i]=elbow;velocity[i]=delta;
     }
     for(unsigned i:{2u,3u}) {
       const auto leg=Limb(A::Wolf,i);
       const auto knee=Point(pose,leg.lower,leg.knee),heel=Point(pose,leg.ankle,leg.wrist);
       Check(knee.y>heel.y,"Gallop drives the hock above the stifle");
       Check(Point(pose,leg.upper,leg.hip).y>knee.y+.015f,"Gallop folds the stifle above the pelvis");
       for(unsigned fore:{0u,1u})
         span=std::max(span,Paw(pose,A::Wolf,fore).z-Paw(pose,A::Wolf,i).z);
     }
     spread=std::max(spread,span);
     if(clearance>.008f && span<.60f)++gathered;
     if(clearance>.008f && span>1.60f)++extended;
     if(clearance>.030f && span<.60f)++highGathered;
     if(clearance>.030f && span>1.60f)++highExtended;
   }
   Check(gathered>=6 && extended>=6,"Missing gathered or extended suspension in wolf gallop");
   Check(highGathered>=3 && highExtended>=3,"Wolf skims the ground during one of its two suspensions");
   Check(spread>1.49f,"Wolf no longer extends through suspension");
   // The second stroke already travels with the actor. Test the visual
   // root through wind-up, take-off, the followUp flag change and landing.
   for(bool pinned:{false,true}) {
     rpg::Enemy e;e.kind=rpg::EnemyKind::Wolf;e.elite=role==Role::Leader;
     e.health=e.MaxHealth();e.position={-38.5f,24.7f};e.followUp=true;
     if(pinned)e.rooted=1;
     const rpg::Vec2 target{e.position.x,e.position.z+3.6f};
     presentation::BeastLocomotion b;
     float high=0;
     for(int tick=-60;tick<=44;++tick) {
       e.windup=std::max(0.f,-tick/120.f);
       e.followUp=tick<0;
       e.movementDistance=(!pinned && tick<0 && e.windup<rpg::Enemy::leapSeconds)?
         std::clamp(target.z-e.position.z-1.2f,0.f,8.f/120):0;
       e.position.z+=e.movementDistance;
       b.Update(1.f/120,e,{}, {},tick>0?tick/120.f:0.f,true,true,
         tick==0?rpg::BeastOutcome::Hit:rpg::BeastOutcome::None,false,&target);
       const auto& pose=b.gesture.beast;
       Check(pose.reach==0 && (tick<0 || pose.lift==0),"Double lunge on follow-up attack");
       high=std::max(high,pose.lift);
     }
     Check(pinned?high==0:high>.13f && high<.20f,"Follow-up arc lost its ground constraint");
   }
 }
 for(unsigned lod=0;lod<authored::lodCount;++lod) {
   auto mesh=authored::DecodeMesh(A::Wolf,lod).geometry;
   const auto faces=mesh.indices.size();
   auto skin=authored::wolf::Collection().weights[lod];
   authored::articulation::Fit(A::Wolf,mesh,skin.data(),false);
   authored::wolf::FitMouth(mesh,skin,false,lod);
   Check(mesh.indices.size()>faces && mesh.vertices.size()==skin.size(),"Mouth missing on a wolf LOD");
   for(auto i:mesh.indices)Check(i<skin.size(),"Mouth outside the skin buffer");
   for(const auto& s:skin)Check(std::abs(s.weights.x+s.weights.y+s.weights.z+s.weights.w-1)<.001f,"Invalid wolf skin weight");
 }
}
void BoarMotion() {
 using namespace authored;
 using B=bestiary::Action;
 for(float side:{-1.f,1.f}) {
   const auto ear=articulation::BoarSkin({side*.29f,1.274f,.813f});
   Check(ear.bones[2]==articulation::pinna+unsigned(side<0) && ear.weights.z>.9f,
         "The outer boar ear stays on the skull when the pinna turns");
   for(float end:{-.43f,.47f}) {
     const auto claw=articulation::BoarSkin({side*.158f,.084f,end});
     Check(claw.weights.w>.999f && claw.bones[3]==articulation::hoof+(end<0?2:0)+unsigned(side<0),
           "Inner claw followed the boar's trunk during swing");
   }
 }
 const auto tail=articulation::BoarSkin({.135f,.545f,-1.075f});
 Check(tail.bones[2]==articulation::switchTip && tail.weights.z>.95f,"The boar tail lost its switch");
 for(auto role:{bestiary::Role::Boar,bestiary::Role::Matriarch}) {
   // A follow-up turns the shoulder and snout through the cone, but
   // must not drag the ground-contact targets in the same arc.
   for(float progress:{.25f,.75f}) {
     rpg::Enemy e;e.id=408;e.kind=rpg::EnemyKind::Boar;e.elite=role==bestiary::Role::Matriarch;
     e.position={-38.5f,24.7f};e.health=e.MaxHealth();e.state=rpg::EnemyState::Pursuing;
     e.followUp=true;e.windup=(1-progress)*e.WindupDuration();
     presentation::BeastLocomotion b;b.Reset(e.id);b.Place(e);
     motion::MovementSample m{};
     b.Update(1.f/60,e,m,{},1,true);
     auto g=b.gesture;
     const float side=progress<.5f?1.f:-1.f;
     Check(side*g.yaw>.08f && side*g.headYaw>.12f,"Boar follow-up lost the shoulder or tusk sweep");
     const auto sweep=Pose(A::Boar,0,0,0,0,g);
     g.headYaw=g.yaw=0;
     const auto neutral=Pose(A::Boar,0,0,0,0,g);
     for(unsigned i=0;i<4;++i)
       Check(Distance(quadruped::Paw(sweep,A::Boar,i),quadruped::Paw(neutral,A::Boar,i))<.001f,
             "Boar follow-up rotated the hoof targets");
   }
   for(auto action:{B::Break,B::Stagger}) {
     Gesture g;g.beast.role=role;
     const auto& clip=bestiary::Get(role,action);
     float lift=0,step=0;
     for(unsigned k=clip.marks[0];k<=clip.marks[2];++k) {
       g.beast.reaction={action,float(k),1};
       const auto pose=Pose(A::Boar,0,0,0,0,g);
       unsigned grounded=0;
       for(unsigned i=0;i<4;++i) {
         const auto pad=quadruped::Paw(pose,A::Boar,i);
         const auto rest=quadruped::Limb(A::Boar,i).paw;
         lift=std::max(lift,pad.y-rest.y);step=std::max(step,rest.z-pad.z);
         if(Distance(pad,rest)<.0001f)++grounded;
       }
       Check(grounded>=2,"Boar flinch unloaded both diagonals");
     }
     Check(lift>.05f && step>.05f,"Boar lost the authored recoil step");
     g.beast.moving=g.beast.bound=1;g.beast.cycle=.37f;
     g.beast.reaction.frame=float(clip.marks[1]);
     const auto rushing=Pose(A::Boar,0,0,0,0,g);
     g.beast.reaction={};
     const auto stride=Pose(A::Boar,0,0,0,0,g);
     for(unsigned i=0;i<4;++i)
       Check(Distance(quadruped::Paw(rushing,A::Boar,i),quadruped::Paw(stride,A::Boar,i))<.0001f,
             "Recoil moved a galloping hoof");
   }
   for(auto action:{B::Prowl,B::Bound,B::Retreat,B::Maul,B::Snap}) {
     const auto& clip=bestiary::Get(role,action);
     float low=10,high=-10,lift[4]={};
     unsigned airborne=0,highFlight=0,splitFlight=0;
     for(unsigned frame=0;frame<120;++frame) {
       Gesture g;
       auto& b=g.beast;b.role=role;
       const float u=frame/120.f;
       if(action<=B::Retreat) {
         b.cycle=u;b.moving=1;b.bound=action==B::Bound?1.f:0.f;b.reverse=action==B::Retreat?1.f:0.f;
       } else b.attack={action,clip.End()*u,1};
       const auto pose=Pose(A::Boar,u,0,0,0,g);
       Finite(pose);
       const auto nose=quadruped::Point(pose,1,{0,.78f,1.105f});
       low=std::min(low,nose.y);high=std::max(high,nose.y);
       float lowest=1.f;
       for(unsigned i=0;i<4;++i) {
         const auto toe=articulation::Sole(pose,A::Boar,i,true);
         const auto heel=articulation::Sole(pose,A::Boar,i,false);
         const float clearance=std::min(heel.y,toe.y);
         Check(clearance>-.0001f,"Cloven hoof crosses the floor before terrain IK");
         lift[i]=std::max(lift[i],clearance);
         lowest=std::min(lowest,clearance);
         if(action<=B::Retreat && b.Stance(i))
           Check(std::abs(heel.y-toe.y)<.0001f && clearance<.008f,"Loaded boar hoof tips off the ground");
         if(action==B::Bound) {
           // Check the two actual ends of the claw through recovery.
           // Rolling the whole driver used to leave a level, dragging
           // hind toe and fold the distal link past horizontal.
           const float swing=(b.StepPhase(i)-b.StanceFraction())/(1-b.StanceFraction());
           if(swing>.31f && swing<.37f)
             Check(heel.y-toe.y>.06f && clearance>.132f,"Boar did not pick up the heel after push-off");
           if(i<2 && swing>.77f && swing<.82f)
             Check(toe.y>heel.y,"Boar forehoof still curled under at full reach");
           const float side=i%2?-1.f:1.f;
           const auto hock=quadruped::Point(pose,articulation::shank+i,
               {side*.274f,.369f,i<2?.342f:-.567f});
           const auto fetlock=quadruped::Point(pose,articulation::hoof+i,
               {side*.241f,.155f,i<2?.418f:-.489f});
           Check(hock.y>fetlock.y+.006f,"Boar folded the fetlock through the hock");
         }
       }
       if(lowest>.008f)++airborne;
       if(lowest>.030f) {
         ++highFlight;
         const auto separation=[&](unsigned i) {
           return std::abs(quadruped::Paw(pose,A::Boar,i).z-quadruped::Paw(pose,A::Boar,i+1).z);
         };
         if(separation(0)>.18f && separation(2)>.18f)++splitFlight;
       }
     }
     if(action==B::Bound) {
       Check(airborne>=3 && high-low<.16f,"Boar gallop lost suspension or rocks the whole skull");
       Check(highFlight>=10 && splitFlight>=4,"Boar gallop lost its split-hoof flight phase");
       for(float h:lift)Check(h>.062f,"Boar drags a hoof during recovery");
     }
     if(action==B::Snap || action==B::Maul)
       Check(!airborne && high-low>.26f && std::max(lift[0],lift[1])>.075f,"Boar toss lost its planted lead step");
   }
 }
}
void DistalJoints() {
 BoarMotion();
 WolfMotion();
 WolfCarriage();
 // A straight hock can disguise a completely folded stifle. Measure
 // the femur and tibia separately through push-off and the loop seam.
 for(auto role:{bestiary::Role::Wolf,bestiary::Role::Leader}) {
   using namespace authored::quadruped;
   bool opened[2]{};
   XMFLOAT3 previous[2]{},velocity[2]{};
   for(unsigned frame=0;frame<122;++frame) {
     authored::Gesture g;
     g.beast.role=role;g.beast.moving=g.beast.bound=1;g.beast.cycle=(frame%120)/120.f;
     const auto pose=authored::Pose(A::Wolf,1,0,0,0,g);
     for(unsigned i=0;i<4;++i) {
       const auto limb=Limb(A::Wolf,i);
       const auto knee=Point(pose,limb.lower,limb.knee),distal=Point(pose,limb.ankle,limb.wrist);
       Check(knee.y>distal.y+.05f,"Wolf elbow or stifle collapses onto its distal joint");
       if(i<2)continue;
       const auto hip=Point(pose,limb.upper,limb.hip);
       const auto femur=XMVector3Normalize(XMLoadFloat3(&hip)-XMLoadFloat3(&knee));
       const auto shin=XMVector3Normalize(XMLoadFloat3(&distal)-XMLoadFloat3(&knee));
       const float cosine=XMVectorGetX(XMVector3Dot(femur,shin));
       if(g.beast.Stance(i))Check(cosine<.35f,"Loaded wolf stifle closes below 70 degrees");
       const unsigned side=i-2;
       if(cosine<-.70f && distal.z<hip.z)opened[side]=true;
       XMFLOAT3 delta;
       XMStoreFloat3(&delta,XMLoadFloat3(&knee)-XMLoadFloat3(&previous[side]));
       if(frame>=2)Check(Distance(delta,velocity[side])<.010f,"Wolf stifle snaps at extension");
       previous[side]=knee;velocity[side]=delta;
     }
   }
   Check(opened[0] && opened[1],"Wolf push-off no longer extends both hind limbs");
 }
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
       WolfSupport(rig,1.37f+phase,g);
       // The lead paw rises during the wind-up. A planted-paw test alone
       // misses the forearm folding almost horizontal against the chest.
       if((role==bestiary::Role::Wolf && action==bestiary::Action::Snap) ||
          (role==bestiary::Role::Leader && action==bestiary::Action::Maul)) {
         for(unsigned i:{0u,1u}) {
           const auto leg=authored::quadruped::Limb(A::Wolf,i);
           const auto elbow=authored::quadruped::Point(rig,leg.lower,leg.knee);
           const auto wrist=authored::quadruped::Point(rig,leg.ankle,leg.wrist);
           Check(elbow.y-wrist.y>.145f,"Forearm folded under the chest during bite");
         }
       }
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
 // At full extension the brush swings away from the sacrum while
 // the leading scapula retracts. Neither may lift a strip of back.
 for(bool overlay:{false,true}) {
   visual::Geometry back;
   for(int i=0;i<=70;++i)
     back.vertices.push_back({{.063f,.956f,-.7f+.01f*i},{0,1,0},{}});
   std::vector<visual::SkinInfluence> skin(back.vertices.size());
   for(auto& w:skin)w={{19,9,0,0},{.58f,.42f,0,0}};
   authored::articulation::Fit(A::Wolf,back,skin.data(),overlay);
   float previous=1;
   for(const auto& w:skin) {
     float pelvis=0;
     const float weights[]={w.weights.x,w.weights.y,w.weights.z,w.weights.w};
     for(unsigned k=0;k<4;++k) {
       if(weights[k]<=.0001f)continue;
       Check(w.bones[k]>=1 && w.bones[k]<=3,"Wolf lumbar coat follows a limb or the brush");
       if(w.bones[k]==1)pelvis+=weights[k];
     }
     Check(std::abs(previous-pelvis)<.04f,"Wolf lumbar skin has a hard weight boundary");
     previous=pelvis;
   }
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
     XMFLOAT3 a{x,.762f,i<2?.458f:-.406f},b{x,.369f,i<2?.342f:-.567f};
     const XMFLOAT3 c{(i&1)?-.241f:.241f,.155f,i<2?.418f:-.489f};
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
     WolfSupport(rig,1.37f+g.beast.cycle,g);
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
     if(asset==A::Boar)authored::articulation::BoarLegs(solved,g);
     const auto actual=authored::quadruped::Paw(solved,asset,i);
     Check(Distance(actual,target)<.007f,"Reachable paw target not solved");
     const auto heel=authored::articulation::Sole(solved,asset,i,false);
     const auto toe=authored::articulation::Sole(solved,asset,i,true);
     Check(std::abs(Distance(heel,toe)-(asset==A::Wolf?.148f:.12f))<.0001f,"Compressed paw contact");
     for(bool tip:{false,true}) {
       const auto a=authored::articulation::Sole(base,asset,i,tip);
       const auto b=authored::articulation::Sole(solved,asset,i,tip);
       const auto joint=asset==A::Wolf?authored::quadruped::Limb(asset,i).toe:authored::articulation::hoof+i;
       const auto centre=authored::quadruped::Limb(asset,i).paw;
       const auto pivot=authored::quadruped::Point(base,joint,centre);
       const auto moved=authored::quadruped::Point(solved,joint,centre);
       Check(std::abs(Distance(pivot,a)-Distance(moved,b))<.0001f,"Ground contact left its toe during IK");
       Check(Distance(a,b)>.015f,"Contact failed to follow raised paw");
     }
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
 // A counter-hit is a one-tick event. It must not snap the swinging
 // hoof to the ground and then resume its return arc on the next tick.
 for(bool charge:{false,true}) {
   rpg::Enemy e;e.id=408;e.kind=rpg::EnemyKind::Boar;e.health=e.MaxHealth();
   e.position={-38.5f,24.7f};e.state=rpg::EnemyState::Pursuing;e.facing=0;
   presentation::BeastLocomotion b;b.Reset(e.id);b.Place(e);
   motion::MovementSample m{};m.forward=1;
   const int counter=charge?16:30;
   for(int k=-120;k<=counter+1;++k) {
     e.movementDistance=charge && k<0?(k<-60?1.3f:4.f)/60:0;
     e.position.z+=e.movementDistance;
     e.windup=k<0 && -k/60.f<=e.WindupDuration()?-k/60.f:0;
     const rpg::Vec2 aim{e.position.x,e.position.z+1.55f};
     b.Update(1.f/60,e,m,{},k>=0?k/60.f:1.f,true,true,
              k==0?rpg::BeastOutcome::Hit:rpg::BeastOutcome::None,k==counter,&aim);
     if(k<counter-1)continue;
     const auto rig=authored::Pose(A::Boar,float(b.clock),b.phase,0,b.travel,b.gesture);
     for(bool tip:{false,true}) {
       const auto edge=authored::articulation::Sole(rig,A::Boar,charge?3:1,tip);
       const float ground=rpg::WorldMap::Height({e.position.x+edge.x,e.position.z+edge.z});
       Check(edge.y+rpg::WorldMap::Height(e.position)-ground>.045f,"Counter-hit interrupted a raised hoof");
     }
   }
 }
 // A retreat may report a free paw while its rolled toe still touches
 // the bank. Track each edge from its own touchdown, without using pin.
 for(bool elite:{false,true})for(bool sprint:{false,true}) {
   rpg::Enemy e;e.id=408;e.kind=rpg::EnemyKind::Wolf;e.elite=elite;
   e.position={-38.5f,24.7f};e.health=e.MaxHealth();e.state=rpg::EnemyState::Pursuing;e.facing=0;
   presentation::BeastLocomotion b;b.Reset(e.id);b.Place(e);
   motion::MovementSample m{};m.forward=1;
   bool touching[8]{};
   XMFLOAT3 contact[8]{};
   unsigned loaded=0;
   for(int frame=0;frame<180;++frame) {
     const int k=frame-120;
     e.movementDistance=sprint && k<0?(frame<60?1.3f:4.f)/60:0;
     e.position.z+=e.movementDistance;
     e.windup=k<0 && -k/60.f<=e.WindupDuration()?-k/60.f:0;
     const rpg::Vec2 aim{e.position.x,e.position.z+1.55f};
     b.Update(1.f/60,e,m,{},k>=0?k/60.f:1.f,true,true,
              k==0?rpg::BeastOutcome::Hit:rpg::BeastOutcome::None,false,&aim);
     if(k<0)continue;
     const auto rig=authored::Pose(A::Wolf,float(b.clock),b.phase,0,b.travel,b.gesture);
     bool supported=false;
     for(unsigned j=0;j<8;++j) {
       auto edge=authored::articulation::Sole(rig,A::Wolf,j/2,(j&1)!=0);
       edge.x+=e.position.x;edge.z+=e.position.z;
       const float gap=edge.y+rpg::WorldMap::Height(e.position)-rpg::WorldMap::Height({edge.x,edge.z});
       Check(gap>-.001f,"Wolf recovery buries a paw");
       supported|=gap<.02f;
       const bool down=gap<=.012f;
       if(down && !touching[j])contact[j]=edge;
       if(down)Check(std::hypot(edge.x-contact[j].x,edge.z-contact[j].z)<.03f,
                     "Wolf slides on a grounded pad while recovering from a bite");
       touching[j]=down;
     }
     if(supported)++loaded;
   }
   Check(loaded>=55,"Wolf floats through the catch instead of loading a paw");
 }
 // Check the completed solve on the steep downhill and the next
 // upslope. A legal target can still be missed at either reach stop.
 for(bool charging:{false,true}) {
   rpg::Enemy e;e.id=408;e.kind=rpg::EnemyKind::Wolf;e.elite=true;
   e.position={-38.5f,24.7f};e.health=e.MaxHealth();e.state=rpg::EnemyState::Pursuing;e.facing=0;
   presentation::BeastLocomotion b;b.Reset(e.id);b.Place(e);
   motion::MovementSample m{};m.forward=1;
   unsigned supports=0;
   for(int frame=0;frame<120;++frame) {
     const float speed=charging?(frame<60?1.3f:4.f):4.1f;
     e.movementDistance=speed/60;e.position.z+=e.movementDistance;
     const float remaining=(120-frame)/60.f;
     e.windup=charging && remaining<=e.WindupDuration()?remaining:0.f;
     const rpg::Vec2 aim{e.position.x,e.position.z+1.55f};
     b.Update(1.f/60,e,m,{},1,true,true,rpg::BeastOutcome::None,false,charging?&aim:nullptr);
     if(frame<64)continue;
     const auto rig=authored::Pose(A::Wolf,float(b.clock),b.phase,0,b.travel,b.gesture);
     for(unsigned i=0;i<4;++i)if(b.feet.Planted(i)) {
       ++supports;
       float gap=1.f;
       for(bool toe:{false,true}) {
         const auto edge=authored::articulation::Sole(rig,A::Wolf,i,toe);
         const auto ground=rpg::WorldMap::Height({e.position.x+edge.x,e.position.z+edge.z});
         gap=std::min(gap,edge.y+rpg::WorldMap::Height(e.position)-ground);
       }
       Check(gap>-.001f && gap<.015f,"Wolf missed a loaded contact at a reach stop on the bank");
     }
   }
   Check(supports>20,"Wolf did not load the slope during the test");
 }
 // A short bank under the paw may differ from the body's support plane.
 // Probe the whole pad at a rotated heading and nonzero world position.
 for(auto role:{bestiary::Role::Wolf,bestiary::Role::Leader})for(float grade:{-.28f,.28f}) {
   const rpg::Vec2 origin{2.5f,-1.5f};
   constexpr float yaw=1.13f;
   const float c=std::cos(yaw),s=std::sin(yaw);
   const auto ground=[&](rpg::Vec2 p){return grade*(s*(p.x-origin.x)+c*(p.z-origin.z));};
   authored::Gesture g;g.beast.role=role;
   const auto base=authored::Pose(A::Wolf,0,0,0,0,g);
   presentation::QuadrupedContacts feet;
   feet.Update(1.f/60,A::Wolf,400,origin,yaw,0,0,0,base,g,ground);
   for(unsigned i=0;i<4;++i) {
     const auto pad=authored::quadruped::Paw(base,A::Wolf,i);
     const auto target=g.paws[i].target;
     for(bool tip:{false,true}) {
       const auto edge=authored::articulation::Sole(base,A::Wolf,i,tip);
       const float x=target.x+edge.x-pad.x,z=target.z+edge.z-pad.z;
       const rpg::Vec2 world{origin.x+c*x+s*z,origin.z-s*x+c*z};
       Check(target.y+edge.y-pad.y>=ground(world)-.0001f,"Wolf pad target buries a rolled sole on a bank");
     }
   }
 }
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
   beast.clock=12.6/(.94+.016*(enemy.id%9))-.001;beast.Update(.0005f,enemy,movement,{},1,false);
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
 // First-use order fixes both the winding and the order in which two
 // faces limit the relief of a shared midpoint.
 Check(faces==std::vector<std::uint32_t>{0,4,6,4,1,5,6,5,2,4,5,6,
                                         2,5,8,5,1,7,8,7,3,5,7,8},
       "Fitting subdivision reordered triangles");
 // A fan of disjoint triangles has twice the closed-mesh edge estimate.
 // Repeat them backwards after the bucket chains and storage have grown.
 visual::BodyGeometry seams;
 constexpr unsigned panels=256;
 for(unsigned i=0;i<panels;++i) {
   const unsigned a=3*i;
   for(unsigned j=0;j<3;++j) {
     seams.mesh.vertices.push_back(sample.mesh.vertices[j]);
     seams.influences.push_back(sample.influences[j]);
   }
   seams.mesh.indices.insert(seams.mesh.indices.end(),{a,a+1,a+2});
 }
 seams.mesh.indices.insert(seams.mesh.indices.end(),{2,1,0});
 atlas::detail::Forge(seams);
 Check(seams.mesh.vertices.size()==panels*6 && seams.influences.size()==panels*6 &&
       seams.mesh.indices.size()==(panels+1)*12,"Open fitting seams were merged or dropped");
 for(unsigned i=0;i<panels;++i)for(unsigned j=0;j<3;++j)
   Check(seams.mesh.indices[i*12+9+j]==(panels+i)*3+j,"An edge hash collision merged unrelated seams");
 Check(seams.mesh.indices[panels*12+9]==panels*3+1 &&
       seams.mesh.indices[panels*12+10]==panels*3 &&
       seams.mesh.indices[panels*12+11]==panels*3+2,"Lost an early edge after growing the table");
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
 // A low bite slides to the bottom edge of a tilted shield. Test the
 // projection in the shield's own axes, including a smaller defender.
 for(float scale:{.88f,1.f}) {
   castfx::Attachments a;
   a.focus={3,1.1f,7};a.plate=true;
   a.plateRight={0,0,-scale};a.plateUp={.6f*scale,.8f*scale,0};
   const auto hit=castfx::ShieldContact(a,{2.4f,.3f,7});
   Check(Distance(hit,{3-.6f*.381f*scale,1.1f-.8f*.381f*scale,7})<.0001f,
         "Low beast hit missed the shield rim");
   Check(Distance(castfx::ShieldContact(a,a.focus),a.focus)<.0001f,"Shield boss moved on direct hit");
   a.plate=false;
   Check(Distance(castfx::ShieldContact(a,hit),a.focus)<.0001f,"Shield contact leaked into another weapon");
 }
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
   const bool highBlock=role==bestiary::Role::Leader && take.defense==fieldtest::Defense::Guard;
   float nearest=1.f,tuskGap=1.f,cutHeight=0,cutRise=0;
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
         if(expected!=O::Miss)Check((highBlock || gap<.56f) && height>.25f && height<1.5f,"Distant or buried animal hit");
         else Check(gap>1.8f,"Missed animal steered after the player");
         if(take.wolf && expected==O::Absorbed)
           Check(gap>.36f,"Wolf jaw continued through a raised shield toward the player");
         if(highBlock)
           Check(height>.56f,"Leader ducked below the lower edge of the raised shield");
         if(hz==60)std::cout<<"Hunt "<<i<<" gap "<<gap<<" height "<<height<<"\n";
       }
     }
     // Test the leading edge of the upper jaw against the moving shield.
     // Distance to the player's origin misses the tilted plate entirely.
     if(highBlock && (released<0 || (tick-released)*10<=hz)) {
       const auto& a=read();
       const auto& p=frame->Scene().Player();
       const auto plate=castfx::FromPose(frame->Player().pose,{p.position.x,p.worldHeight,p.position.z},
         game->PlayerPose().facing,rpg::WeaponForm::Blade,true,true,true,p.outfit.model);
       const auto rig=authored::Pose(A::Wolf,float(a.clock),a.phase,a.attack,a.travel,a.gesture);
       const auto tip=authored::quadruped::Point(rig,5,{0,.908f,1.014f});
       const auto world=XMMatrixRotationY(a.facing)*XMMatrixTranslation(e.position.x,rpg::WorldMap::Height(e.position),e.position.z);
       const auto offset=XMVector3TransformCoord(XMLoadFloat3(&tip),world)-XMLoadFloat3(&plate.focus);
       const auto right=XMLoadFloat3(&plate.plateRight),up=XMLoadFloat3(&plate.plateUp);
       const float size=XMVectorGetX(XMVector3Length(up));
       const auto local=[&](FXMVECTOR dir){return XMVectorGetX(XMVector3Dot(offset,dir))/(size*size);};
       Check(size>.5f,"Invalid shield scale");
       if(std::hypot(local(right)/.235f,(local(up)+.042f)/.339f)<=1.f) {
         // SpellReleasePoint sits 95 mm ahead of the leather face in local space.
         const float gap=local(XMVector3Cross(right,up))+.095f*size;
         Check(gap>-.021f,"Leader clipped through the moving shield");
         if(released>=0)nearest=std::min(nearest,std::abs(gap));
       }
     }
     if(!take.wolf && expected==O::Hit && released>=0 && tick-released<=hz/4) {
       const auto& a=read();
       const auto& p=frame->Scene().Player();
       const auto rig=authored::Pose(A::Boar,float(a.clock),a.phase,a.attack,a.travel,a.gesture);
       const auto world=XMMatrixRotationY(a.facing)*XMMatrixTranslation(e.position.x-p.position.x,
         rpg::WorldMap::Height(e.position)-p.worldHeight,e.position.z-p.position.z);
       const auto local=[&](XMFLOAT3 point) {
         const auto pos=authored::quadruped::Point(rig,1,point);
         return XMVector3TransformCoord(XMLoadFloat3(&pos),world);
       };
       const auto disc=local({0,.65f,1.409f});
       const float x=XMVectorGetX(disc),z=XMVectorGetZ(disc);
       // The outside of the snout passes alongside the leg as the
       // inside cutter sweeps up. Test the entire follow-through.
       Check(std::hypot(x,z)>.235f,"Boar snout returned through defender");
       // Centres of the bend, cutting edge and tip on the inner tusk.
       // The tip curves back toward the cheek, away from the target.
       const XMVECTOR cutter[]={
         local(take.elite?XMFLOAT3{.196f,.671f,1.171f}:XMFLOAT3{-.178f,.661f,1.148f}),
         local(take.elite?XMFLOAT3{.201f,.712f,1.165f}:XMFLOAT3{-.180f,.688f,1.146f}),
         local(take.elite?XMFLOAT3{.169f,.798f,1.091f}:XMFLOAT3{-.16f,.742f,1.10f})};
       if(tick==released)cutHeight=XMVectorGetY(cutter[0]);
       if(tick-released==hz/15)cutRise=XMVectorGetY(cutter[0])-cutHeight;
       // A close pass on the return stroke is too late to explain a hit.
       const float scale=visual::ModelScale(p.outfit.model);
       const auto facing=XMMatrixScaling(scale,scale,scale)*XMMatrixRotationY(game->PlayerPose().facing);
       for(const auto& leg:frame->Player().pose.legs) {
         const auto knee=XMVector3TransformCoord(XMLoadFloat3(&leg.joint),facing);
         // A rising cutter may brush the thigh or shin between
         // samples of the knee crossing, especially on a shorter rig.
         for(auto endpoint:{leg.root,leg.end}) {
           const auto limb=XMVector3TransformCoord(XMLoadFloat3(&endpoint),facing)-knee;
           const float length2=XMVectorGetX(XMVector3LengthSq(limb));
           Check(length2>.001f,"Invalid defender leg");
           for(const auto& tusk:cutter) {
             const float u=XMVectorGetX(XMVector3Dot(tusk-knee,limb))/length2;
             const auto separation=tusk-knee-limb*std::clamp(u,0.f,1.f);
             if((tick-released)*30<=hz)
               tuskGap=std::min(tuskGap,XMVectorGetX(XMVector3Length(separation)));
           }
         }
       }
     }
     if(released>=0 && tick==released+hz/4) {
       const auto& layer=read().gesture.beast.reaction;
       reaction=layer.action==B::Break && layer.weight>.1f;
     }
   }
   if(highBlock)Check(nearest<.037f,"Leader did not reach shield face");
   if(!take.wolf && expected==O::Hit) {
     std::cout<<"Tusk "<<i<<"/"<<hz<<" limb distance "<<tuskGap<<" rise "<<cutRise<<"\n";
     Check(tuskGap<.13f && cutRise>.05f,"Inside tusk did not cut up at impact");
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
 Solvers();DistalJoints();BoarHide();Terrain();RatesAndLifecycle();EventsAndEffects();Workload();CloseFittings();AtlasIndexPages();Archive();Footwork();Hunt();GameTransitions();NativeCaptures();
 std::cout<<"PASS: creature joints, terrain, refresh rates, lifecycle, sound/footprint bounds and native color/shadow passes\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
