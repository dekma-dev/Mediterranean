#include "game/AuthoredLocomotion.h"
#include "game/FootPlacement.h"
#include "game/CharacterPose.h"
#include "game/CharacterView.h"
#include "game/Game.h"
#include "game/HandPose.h"
#include "game/WeaponGrip.h"
#include "game/PreviewMotion.h"
#include "game/ArmorPose.h"
#include "engine/ClipCurve.h"
#include "engine/ClassArt.h"
#include "engine/FemaleArt.h"
#include "engine/Renderer.h"
#include "platform/Win32Window.h"
#include <filesystem>
#include <iostream>
#include <cstring>
#include <fstream>

namespace {
using namespace DirectX;
void Check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
float Distance(XMFLOAT3 a,XMFLOAT3 b){return XMVectorGetX(XMVector3Length(XMLoadFloat3(&a)-XMLoadFloat3(&b)));}
float Difference(const playerclips::Frame& a,const playerclips::Frame& b){
  float value=std::abs(a.hip-b.hip);
  for(unsigned i=0;i<2;++i)value=std::max({value,Distance(a.hands[i],b.hands[i]),Distance(a.feet[i],b.feet[i])});
  for(unsigned i=0;i<2;++i)value=std::max(value,Distance(a.elbows[i],b.elbows[i]));
  return std::max({value,Distance(a.torso,b.torso),Distance(a.pelvis,b.pelvis),std::hypot(a.shift.x-b.shift.x,a.shift.y-b.shift.y)});
}
void LibraryChecks(){
  const auto bytes=playerclips::EmbeddedBytes();const auto clips=playerclips::Decode(bytes);
  Check(clips.size()==59&&bytes.size()<2*1024*1024,"Authored actions and compatibility tracks must fit the motion budget");
  for(float ready : {0.f,.25f,.5f,.75f,1.f}) {
    animation::AuthoredWeaponController controller;controller.ready=ready;
    controller.Update(.001f,0,false,false,true);
    const auto carry=playerclips::Sample(playerclips::Clip::SwordCarry,0);
    const auto guard=playerclips::Sample(playerclips::Clip::SwordGuard,0);
    const auto expected=playerclips::HasWeaponFrame(carry)?playerclips::Blend(carry,guard,ready).weapon:
      animation::BlendSwordReadyAim(carry.weapon,guard.weapon,ready);
    Check(Distance(controller.frame.weapon,expected)<.001f,"Partial-ready attack changed its incoming blade orientation");
  }
  for(auto entry : {playerclips::Clip::SwordCarryRising,playerclips::Clip::SwordCarrySweep}) {
    const auto start=playerclips::Sample(entry,0);
    const auto carry=playerclips::Sample(playerclips::Clip::SwordCarry,0);
    Check(Distance(start.hands[1],carry.hands[1])<.001f && Distance(start.weapon,carry.weapon)<.001f,
      "First cut begins at an unrelated high guard instead of the carried sword");
    const bool heavy=entry==playerclips::Clip::SwordCarrySweep;
    const float contact=combat::Contact(heavy);
    const float phase=playerclips::AttackPhase(entry,contact,contact*.4f,contact,contact+1.35f);
    Check(std::abs(phase-clips[unsigned(entry)].contact)<1e-5f,"Low-entry cut misses the authoritative contact time");
    const auto hit=playerclips::Sample(entry,phase);
    Check(hit.weapon.z>.25f && hit.hands[1].z-start.hands[1].z+hit.weapon.z*.96f>.5f,
      "Low-entry cut never delivers the blade in front of the body");
  }
  for(auto clip:{playerclips::Clip::RunForward,playerclips::Clip::RunBackward,playerclips::Clip::RunLeft,playerclips::Clip::RunRight,
      playerclips::Clip::SwordRun,playerclips::Clip::SwordRunBackward,playerclips::Clip::SwordRunLeft,playerclips::Clip::SwordRunRight,
      playerclips::Clip::StaffRun,playerclips::Clip::StaffRunBackward,playerclips::Clip::StaffRunLeft,playerclips::Clip::StaffRunRight,
      playerclips::Clip::BowRun,playerclips::Clip::BowRunBackward,playerclips::Clip::BowRunLeft,playerclips::Clip::BowRunRight}) {
    const auto& track=clips[unsigned(clip)];const auto native=animation::TravelGait(track.speed);
    Check(track.speed>5.f&&std::abs(track.duration-native.period)<1e-5f&&
      std::abs(track.duration*track.speed-native.stride)<1e-5f,"Authored run stride disagrees with native travel distance");
    // Local reach clamps used to bake a narrow pelvis trough at toe-off.
    // Check acceleration over the whole loop, including its seam, so a
    // continuous position curve cannot hide a sharp body/shoulder jolt.
    const auto count=track.frames.size()-1;const double dt=track.duration/count;
    double squaredAcceleration=0;
    for(std::size_t i=0;i<count;++i){
      const double a=(track.frames[(i+1)%count].hip-2*double(track.frames[i].hip)+track.frames[(i+count-1)%count].hip)/(dt*dt);
      squaredAcceleration+=a*a;
    }
    Check(std::sqrt(squaredAcceleration/count)<50,"Authored pelvis contains an abrupt support-release jolt");
  }
  for(unsigned i=4;i<12;++i){
    const auto clip=playerclips::Clip(i);
    Check(Difference(playerclips::Sample(clip,-.000001f),playerclips::Sample(clip,.000001f))<.0001f,"Gait loop seam");
    Check(Difference(playerclips::Sample(clip,.2f),playerclips::Sample(clip,.7f))>.025f,"Gait must articulate both halves of a stride");
    Check(Difference(playerclips::Sample(clip,.2f),playerclips::Sample(clip,4.2f))<.00001f,"Gait wrapping lost phase");
  }
  for(unsigned direction=0;direction<4;++direction){
    std::array<float,4>w{};w[direction]=1;
    float walkPeak=0,runPeak=0;
    for(int i=0;i<=100;++i)for(int side=0;side<2;++side){
      walkPeak=std::max(walkPeak,playerclips::SwingHeight(w,0,side,i/100.f));
      runPeak=std::max(runPeak,playerclips::SwingHeight(w,1,side,i/100.f));
    }
    Check(walkPeak>.025f&&walkPeak<.09f&&runPeak>walkPeak+.07f&&runPeak<=.23f,"Economical recovery must clear the ground without a high-stepping gait");
    Check(playerclips::SwingHeight(w,1,0,0)==0&&playerclips::SwingHeight(w,1,1,1)==0,"Contact endpoints must be flat");
  }
  const auto rejected=[](std::string data){try{playerclips::Decode(data);return false;}catch(const std::exception&){return true;}};
  Check(rejected(std::string(bytes.substr(0,bytes.size()-1))),"Truncated gait archive");
  auto corrupt=std::string(bytes);corrupt[8]=4;Check(rejected(corrupt),"Stale four-action resource must be rejected");
  std::size_t offset=12;for(unsigned i=0;i<4;++i)offset+=36+clips[i].frames.size()*sizeof(playerclips::Frame);
  corrupt=std::string(bytes);float bad=.5f;std::memcpy(corrupt.data()+offset+36,&bad,sizeof(bad));
  Check(rejected(corrupt),"Broken imported loop must be rejected");
  // Compatibility archives still load with zero new channels. Repacking the
  // current samples also exercises the variable on-disk stride independently
  // of the in-memory Frame layout.
  std::string legacy(bytes.substr(0,12));legacy[3]='3';legacy[4]=3;
  std::size_t pos=12;
  for(const auto& track:clips){
    legacy.append(bytes.substr(pos,36));pos+=36;
    for(std::size_t i=0;i<track.frames.size();++i){legacy.append(bytes.substr(pos,120));pos+=sizeof(playerclips::Frame);}
  }
  const auto compatibility=playerclips::Decode(legacy);
  Check(compatibility[8].frames[20].ankles[0].x==0&&compatibility[8].frames[20].knees[0].z==0,"Legacy clips must initialize extension channels");
  Check(Difference(compatibility[8].frames[20],clips[8].frames[20])==0,"PCL3 compatibility changed existing channels");
  for(unsigned version:{4u,5u}) {
    std::string previous(bytes.substr(0,12));previous[3]=char('0'+version);previous[4]=char(version);
    const std::size_t storedBytes=(version==4?40u:53u)*sizeof(float);
    pos=12;
    for(const auto& track:clips){
      previous.append(bytes.substr(pos,36));pos+=36;
      for(std::size_t i=0;i<track.frames.size();++i){previous.append(bytes.substr(pos,storedBytes));pos+=sizeof(playerclips::Frame);}
    }
    const auto decoded=playerclips::Decode(previous);
    for(unsigned i=0;i<clips.size();++i)for(unsigned k=0;k<clips[i].frames.size();++k) {
      Check(std::memcmp(&decoded[i].frames[k],&clips[i].frames[k],storedBytes)==0,
        "Previous archive changed its stored skeletal channels");
      Check(!playerclips::HasWeaponFrame(decoded[i].frames[k]),"Previous archive invented a grip roll");
    }
  }
  corrupt=std::string(bytes);bad=2;
  std::memcpy(corrupt.data()+12+36+34*sizeof(float),&bad,sizeof(bad));
  Check(rejected(corrupt),"Invalid authored knee direction must be rejected");
  Check(clips[8].frames[20].articulated==1,"Blender spine and clavicle channels were discarded");
  Check(compatibility[8].frames[20].articulated==0,"Legacy archive enabled nonexistent spine channels");
  Check(!playerclips::HasWeaponFrame(compatibility[0].frames[0]),"Legacy archive invented a gripping frame");
  Check(playerclips::HasWeaponFrame(clips[0].frames[0]),"Blender grip roll was discarded");
  for(auto clip:{playerclips::Clip::SwordCarry,playerclips::Clip::SwordGuard,playerclips::Clip::SwordRun,
      playerclips::Clip::Slash,playerclips::Clip::Overhead})for(int k=0;k<=200;++k){
    const auto f=playerclips::Sample(clip,k/200.f);
    Check(std::abs(Distance(f.weaponRight,{0,0,0})-1)<1e-5f&&
      std::abs(XMVectorGetX(XMVector3Dot(XMLoadFloat3(&f.weaponRight),XMLoadFloat3(&f.weapon))))<1e-5f,
      "Interpolated hand frame sheared or lost its authored roll");
  }
  corrupt=std::string(bytes);bad=.5f;std::memcpy(corrupt.data()+12+36+53*sizeof(float),&bad,sizeof(bad));
  Check(rejected(corrupt),"Nonorthogonal imported hand frame accepted");
  corrupt=std::string(bytes);bad=.5f;std::memcpy(corrupt.data()+12+36+52*sizeof(float),&bad,sizeof(bad));
  Check(rejected(corrupt),"Invalid skeletal extension flag accepted");
  corrupt=std::string(bytes);bad=.2f;std::memcpy(corrupt.data()+12+36+46*sizeof(float),&bad,sizeof(bad));
  Check(rejected(corrupt),"Unreachable clavicle offset accepted");
}
struct Walker {
  animation::State state;animation::FootPlacement feet;
  rpg::Vec2 position{};
  Walker(){feet.Reset(position,0);}
  void Advance(float dt,float speed,float forward,float right,bool imported=true,
              playerclips::Equipment equipment=playerclips::Equipment::None){
    position.x+=right*speed*dt;position.z+=forward*speed*dt;
    state.Update(dt,0,0,speed*dt,true,0);
    state.locomotion.Update(dt,speed*dt,forward,right,0,true,0,0,true);
    state.pose.motion=state.locomotion.pose;
    if(imported)animation::ApplyAuthoredLocomotion(state,dt,equipment);
  }
  void Update(float dt,float speed,float forward,float right,bool imported=true,
              playerclips::Equipment equipment=playerclips::Equipment::None){
    Advance(dt,speed,forward,right,imported,equipment);
    feet.Update(dt,position,0,true,true,state.pose);
  }
};
void FittingChecks() {
  for(int hz:{30,60,144}) {
    animation::TassetSwing tasset;
    const float h=1.f/hz;
    for(int tick=1;tick<=hz;++tick) {
      const float lift=.84f*tick/hz;
      Check(tasset.Advance(lift,h)>=lift,"Thigh passed through its hanging defence");
    }
    Check(tasset.Advance(0,h)>.65f,"Released plate snapped back onto the thigh");
    for(int i=0;i<hz;++i)tasset.Advance(0,h);
    Check(std::abs(tasset.angle)<.0001f,"Tasset did not settle into the padding");
  }
  // Clamping at extrema and the shared loop tangent matter most at foot contact.
  for(unsigned i=0;i<=100;++i) {
    const clipcurve::Interval curve(1,4,true,i*.01f);
    const float value=curve.Value(-3.f,.1f,.11f,4.f);
    Check(value>=.099999f && value<=.110001f,"Foot curve overshot a short contact");
    Check(curve.Value(1.f,0.f,0.f,-1.f)==0,"Foot curve moved a planted interval");
    const auto q=XMQuaternionRotationRollPitchYaw(.3f,.8f,-.4f);
    Check(std::abs(XMVectorGetX(XMVector4Dot(q,curve.Rotation(-q,q,-q,q))))>.99999f,
          "Quaternion sign changed a constant weapon rotation");
  }
  float worstStep=0,largestSeam=0,worstGait=0;
  for(int style=0;style<4;++style) {
    for(unsigned j=0;j<unsigned(hero::Action::Jump);++j) {
      const auto& clip=hero::Get(style,hero::Action(j));
      const float step=.005f/clip.Frames();
      const auto a=clip.At(-step),b=clip.At(0),c=clip.At(step);
      for(unsigned side=0;side<2;++side) {
        const auto d=XMLoadFloat3(&a.side[side].reach)+XMLoadFloat3(&c.side[side].reach)-
          XMLoadFloat3(&b.side[side].reach)*2;
        largestSeam=std::max(largestSeam,XMVectorGetX(XMVector3Length(d)));
      }
    }
  }
  for(auto id:{rpg::ClassId::Warrior,rpg::ClassId::Scout,rpg::ClassId::Mage}) {
    const ui::PreviewWeapon equipped(id);
    const bool shield=id==rpg::ClassId::Warrior;
    for(bool female:{false,true})for(unsigned route=0;route<5;++route) {
      Walker walk;animation::AuthoredWeaponController controller;
      XMFLOAT3 prior[2]{};
      constexpr float dt=1.f/240;
      for(int frame=0;frame<410;++frame) {
        const float age=frame*dt-.20f;
        const auto item=shield?playerclips::Equipment::Sword:equipped.bow?playerclips::Equipment::Bow:playerclips::Equipment::Staff;
        walk.Update(dt,route==4?0.f:6.f,route==0?1.f:route==1?-1.f:0.f,route==2?1.f:route==3?-1.f:0.f,true,item);
        equipped.Advance(controller,dt,route==4 && age<combat::Duration(true)?age:-1,true,true,1,0);
        auto sample=walk.state.pose;
        equipped.Apply(sample,controller,sample.authoredClock,true);
        const auto pose=BuildCharacterPose(0,0,shield,sample,equipped.form,
          female?visual::BodyModel::Female:visual::BodyModel::Male);
        for(unsigned side=0;side<2;++side) {
          const auto& leg=pose.legs[side];
          const auto plates=armor::Leg(leg,female?.80f:1.f);
          if(shield)for(unsigned part=0;part<3;++part) {
            const auto socket=armor::Sabaton(pose,side,part,female);
            const float z=armor::fastenings[part];
            const auto fastening=XMVector3TransformCoord(XMVectorSet(0,0,2*z,1),socket);
            const auto target=pose.FootPoint(side,{0,-visual::Sole::ankle,z*(female?.93f:1.f)});
            Check(XMVectorGetX(XMVector3Length(fastening-XMLoadFloat3(&target)))<.00001f,
                  "Sabaton fastener drifted off its moving sole");
            Check(std::abs(XMVectorGetX(XMVector3Dot(socket.r[1],socket.r[2])))<1e-6f,
                  "Toe roll sheared a rigid plate");
          }
          if(shield) {
            const auto heel=armor::Heel(pose,side,female);
            const auto ankle=XMLoadFloat3(&leg.end);
            const auto pin=XMVectorSet(0,10*visual::Sole::ankle,0,1);
            for(const auto& joint:{heel.counter,heel.cuff}) {
              const auto delta=XMVector3TransformCoord(pin,joint)-ankle;
              Check(XMVectorGetX(XMVector3Length(delta))<.00001f,"Heel fitting lost its ankle pivot");
            }
            const auto seat=pose.FootPoint(side,{0,-visual::Sole::ankle,0});
            Check(XMVectorGetX(XMVector3Length(heel.counter.r[3]-XMLoadFloat3(&seat)))<.00001f,
                  "Heel counter separated from the last");
          }
          const auto cap=XMVector3Normalize(plates.knee.r[1]);
          const auto thigh=XMVector3Normalize(plates.thigh.r[1]),shin=XMVector3Normalize(plates.greave.r[1]);
          const auto poleyn=armor::Poleyn(leg,female?.80f:1.f);
          const auto panels=armor::Tasset(pose,side,female,sample.tassetSwing[side].angle);
          const auto pin=XMVector3TransformCoord(XMVectorSet(0,-2*armor::tassetHinge,0,1),panels.upper);
          const auto contacts=armor::TassetContact(panels);
          const auto rows=XMLoadFloat4x4(&contacts);
          const auto drapePin=rows.r[0]+XMVector3Cross(rows.r[1],rows.r[2])*contacts._24;
          const auto seated=armor::SeatCuisse(plates.thigh,panels);
          Check(XMVectorGetX(XMVector3Length(pin-drapePin))<1e-5f &&
                XMVectorGetX(XMVector3Length(seated.r[3]-plates.thigh.r[3]))<=.03201f,
                "The cloth contact differs from the armour hinge or overcompresses the padding");
          Check(XMVectorGetX(XMVector3Length(panels.mount.r[3]-panels.upper.r[3]))<1e-5f &&
                XMVectorGetX(XMVector3Length(pin-panels.lower.r[3]))<1e-5f,
                "A tasset plate detached from its buckle or lower pivot");
          for(const auto* piece:{&panels.mount,&panels.upper,&panels.lower}) {
            Check(XMVectorGetX(XMMatrixDeterminant(*piece))>0 &&
                  std::abs(XMVectorGetX(XMVector3Dot(piece->r[1],piece->r[2])))<1e-6f,
                  "Pelvis travel reflected or sheared a tasset");
          }
          for(const auto* piece:{&poleyn.cop,&poleyn.upper,&poleyn.lower}) {
            Check(XMVectorGetX(XMVector3Length(piece->r[3]-XMLoadFloat3(&leg.joint)))<1.e-5f &&
                  XMVectorGetX(XMMatrixDeterminant(*piece))>0,"Knee slide lost its pivot or flipped");
          }
          Check(XMVectorGetX(XMVector3Dot(cap,XMVector3Normalize(poleyn.cop.r[1])))>.9999f &&
                XMVectorGetX(XMVector3Dot(XMVector3Normalize(cap+thigh),-XMVector3Normalize(poleyn.upper.r[1])))>.9999f &&
                XMVectorGetX(XMVector3Dot(XMVector3Normalize(cap+shin),XMVector3Normalize(poleyn.lower.r[1])))>.9999f,
                "Knee slides no longer split the bend between the two rigid shells");
          Check(std::abs(XMVectorGetX(XMVector3Dot(cap,thigh-shin)))<.0001f,"Knee plate left the hinge bisector");
          Check(XMVectorGetX(XMVector3Length(plates.knee.r[3]-XMLoadFloat3(&leg.joint)))<.037f,
                "Knee band separated from its hinge");
          const auto hand=BuildHandPose(pose,side,true,shield,0);
          const auto arm=armor::Bracer(pose.arms[side],XMLoadFloat4x4(&hand.frame),female?.80f:1.f,shield?.83f:.52f);
          const auto& chain=pose.arms[side];
          if(shield) {
            const auto bell=armor::WristLame(chain,XMLoadFloat4x4(&hand.frame));
            Check(XMVectorGetX(XMVector3Length(bell.r[3]-XMLoadFloat3(&chain.end)))<1.e-5f &&
                  std::abs(XMVectorGetX(XMMatrixDeterminant(bell))-.001f)<1.e-6f,
                  "Gauntlet floated off its pivot or collapsed");
            if(side==0 && pose.fittedBladeGrip) {
              const auto mount=ShieldMount(pose,hand);
              const auto grip=hand.Point({0,0,-.011f});
              const auto centre=mount.r[3]-mount.r[2]*.011f;
              Check(XMVectorGetX(XMVector3Length(centre-XMLoadFloat3(&grip)))<1.e-5f,
                    "Shield bar slipped out of the fist");
              if(route==0 && frame>48 && age<.45f) {
                const auto forearm=XMVector3Normalize(XMLoadFloat3(&chain.end)-XMLoadFloat3(&chain.joint));
                Check(XMVectorGetX(XMVector3Dot(forearm,XMVector3Normalize(centre-XMLoadFloat3(&chain.end))))>.77f,
                      "Shield wrist buckled on the forward stride");
              }
            }
          }
          const auto harness=armor::Harness(chain,female?.80f:1.f);
          const auto pivot=XMLoadFloat3(&chain.joint);
          const auto humerus=XMVector3Normalize(XMLoadFloat3(&chain.root)-pivot);
          const auto radius=XMVector3Normalize(pivot-XMLoadFloat3(&chain.end));
          Check(XMVectorGetX(XMVector3Length(harness.elbow.r[3]-pivot))<.0001f &&
                XMVectorGetX(XMVector3Length(harness.slide.r[3]-pivot))<.0001f &&
                XMVectorGetX(XMVector3Length(harness.upper.r[3]-pivot))<.0001f,
                "Arm harness detached at the elbow pivot");
          Check(XMVectorGetX(XMVector3Dot(humerus,XMVector3Normalize(harness.upper.r[1])))>.9999f &&
                std::abs(XMVectorGetX(XMVector3Dot(humerus-radius,harness.elbow.r[1])))<.0001f,
                "Arm plate left the upper arm or the elbow bisector");
          const auto slide=XMVector3Normalize(harness.slide.r[1]);
          const auto cop=XMVector3Normalize(harness.elbow.r[1]);
          Check(XMVectorGetX(XMVector3Dot(slide,radius+cop))>1.41f &&
                std::abs(XMVectorGetX(XMVector3Dot(slide,radius-cop)))<.0001f,
                "Lame failed to share the elbow bend with the forearm");
          for(const auto* plate:{&plates.thigh,&plates.knee,&plates.greave,&arm,&harness.elbow,&harness.upper,&harness.slide}) {
            Check(XMVectorGetX(XMMatrixDeterminant(*plate))>0,"Folded or reflected plate");
            Check(std::abs(XMVectorGetX(XMVector3Dot(plate->r[1],plate->r[2])))<.00001f,"Sheared plate");
          }
          XMFLOAT3 rim;XMStoreFloat3(&rim,arm.r[3]+arm.r[2]*.5f+arm.r[1]*.35f);
          if(frame>0) {
            const auto step=Distance(prior[side],rim);
            if(route==4)worstStep=std::max(worstStep,step);
            else worstGait=std::max(worstGait,step);
          }
          prior[side]=rim;
        }
      }
    }
  }
  std::cout<<"Wrapped arm second difference "<<largestSeam<<" m, maximum bracer step at 240 Hz, gait "
           <<worstGait<<" m, heavy attack "<<worstStep<<" m\n";
  Check(largestSeam<.00003f,"Arm velocity kink at a wrapped key");
  Check(worstGait<.025f && worstStep<.040f,"Bracer snapped across the elbow during a stride or cut");
}
void HeelAcceptanceChecks(){
  for(int hz:{30,60,144}){
    Walker walker;std::array<XMFLOAT3,2> previous{};bool supported[2]={},heelPivot[2]={};
    int heels=0,flat=0,toes=0;float slip=0,lowest=1;
    for(int tick=0;tick<hz*5;++tick){
      walker.Update(1.f/hz,1.4f,1,0);
      const auto pose=BuildCharacterPose(0,0,false,walker.state.pose);
      for(int side=0;side<2;++side){
        const bool heel=pose.footPitch[side]<0;
        auto contact=pose.FootPoint(side,{0,-.17f,heel?-.115f:.185f});
        contact.x+=walker.position.x;contact.z+=walker.position.z;
        const bool support=walker.feet.Planted(side);
        if(tick>hz){
          lowest=std::min(lowest,contact.y-rpg::WorldMap::Height({contact.x,contact.z}));
          if(support){
            heels+=pose.footPitch[side]<-.04f;
            flat+=std::abs(pose.footPitch[side])<.02f;
            toes+=pose.footPitch[side]>.12f;
            if(supported[side]&&heelPivot[side]==heel)slip=std::max(slip,Distance(contact,previous[side]));
          }
        }
        previous[side]=contact;supported[side]=support;heelPivot[side]=heel;
      }
    }
    std::cout<<"Heel acceptance "<<hz<<" Hz: heel/flat/toe "<<heels<<'/'<<flat<<'/'<<toes<<", slip "<<slip<<", floor "<<lowest<<'\n';
    Check(heels>hz/8&&flat>hz/8&&toes>hz/8,"Walking lacks heel acceptance, flat support or toe push-off");
    Check(slip<.002f,"Heel/toe support pivot slides while accepting body weight");
    Check(lowest>-.002f,"Walking sole penetrates the floor during heel acceptance");
  }
}
void FlightCarryBlendChecks(){
  // Changing the outgoing carry must retain half its effect halfway into
  // flight. A second fade before the flight blend reduced this to a quarter
  // and pulled the hands down through an unrelated neutral pose.
  const auto displacement=[](float air){
    animation::Sample sample;sample.authoredGait=true;sample.authoredBlend=1;
    sample.gaitWeights[0]=1;sample.air=air;sample.flightPhase=.45f;
    sample.authoredMotion.hands[0]={-.035f,.10f,.08f};
    const auto a=BuildCharacterPose(0,0,false,sample);
    sample.authoredMotion.hands[0].z+=.02f;
    const auto b=BuildCharacterPose(0,0,false,sample);
    return Distance(a.arms[0].end,b.arms[0].end);
  };
  const float ground=displacement(0),half=displacement(.5f);
  Check(ground>.019f&&half>ground*.45f&&half<ground*.55f,"Flight attenuated the outgoing hand carry twice");
  Check(displacement(1)<1e-6f,"Full flight retained an outgoing carry offset");
  std::cout<<"Flight carry: midpoint retains "<<half/ground<<" of outgoing hand displacement\n";
  animation::State state;animation::FootPlacement feet;rpg::Vec2 position{};feet.Reset(position,0);
  CharacterPose previous;float fastest=0;bool wasFlying=false;
  for(int tick=0;tick<3000;++tick){
    constexpr float dt=.001f;const float t=tick*dt,flight=t-1.2f;
    const bool flying=flight>0&&flight<2*motion::jumpSpeed/motion::gravity;
    const float height=flying?motion::jumpSpeed*flight-.5f*motion::gravity*flight*flight:0;
    const float velocity=flying?motion::jumpSpeed-motion::gravity*flight:0;
    position.z+=3*dt;
    state.Update(dt,height,velocity,3*dt,true,0,wasFlying&&!flying?motion::jumpSpeed:0);
    state.locomotion.Update(dt,flying?0:3*dt,1,0,0,!flying,velocity,height,true);
    animation::ApplyAuthoredLocomotion(state,dt);feet.Update(dt,position,0,!flying,true,state.pose);
    const auto pose=BuildCharacterPose(0,0,false,state.pose);
    if(t>1.2f&&t<2.5f)for(unsigned side=0;side<2;++side)fastest=std::max(fastest,Distance(pose.arms[side].end,previous.arms[side].end));
    previous=pose;wasFlying=flying;
  }
  std::cout<<"Moving jump: maximum hand change per ms "<<fastest<<" m\n";
  Check(fastest<.006f,"Moving jump retracts arms abruptly before landing");
}
void NaturalGaitChecks(){
  FlightCarryBlendChecks();
  float compression=0,palmAgreement=1,footWidth=0,highestHip=-1;
  double footSum=0,handSum=0,product=0,hipSum=0;unsigned count=0;
  for(float speed:{1.4f,6.f}){
    Walker walk;
    for(int tick=0;tick<2400;++tick){
      walk.Update(.001f,speed,1,0);
      if(tick<1200)continue;
      const auto pose=BuildCharacterPose(0,0,false,walk.state.pose);
      for(unsigned side=0;side<2;++side){
        const auto hand=BuildHandPose(pose,side,false,false,0);
        const auto frame=XMLoadFloat4x4(&hand.frame);
        const auto forearm=XMVector3Normalize(XMLoadFloat3(&pose.arms[side].end)-XMLoadFloat3(&pose.arms[side].joint));
        palmAgreement=std::min(palmAgreement,XMVectorGetX(XMVector3Dot(frame.r[1],forearm)));
        Check(Distance(hand.Point({0,-.055f,-.043f}),pose.arms[side].end)<.00001f,"Free running wrist lost its forearm attachment");
      }
      if(speed>5){
        compression=std::max(compression,-pose.bodyLift);
        highestHip=std::max(highestHip,pose.bodyLift);hipSum+=pose.bodyLift;
        footWidth=std::max(footWidth,std::abs(pose.legs[1].end.x-pose.legs[0].end.x));
        const float foot=pose.legs[0].end.z,hand=pose.arms[0].end.z;
        footSum+=foot;handSum+=hand;product+=foot*hand;++count;
      }
    }
  }
  const double covariance=product/count-(footSum/count)*(handSum/count);
  std::cout<<"Natural gait: compression "<<compression<<", mean hip "<<hipSum/count<<", running width "<<footWidth<<", wrist alignment "<<palmAgreement<<", arm/leg covariance "<<covariance<<'\n';
  Check(palmAgreement>.99f,"Free hand reflected the backswing and folded at the wrist");
  // A loaded contact is lower than flight. Bound the mean separately so a
  // short compression can absorb contact without authorizing a constant squat.
  Check(compression<.12f&&hipSum/count>-.045,"Steady run collapsed into a persistent crouch");
  Check(highestHip>.005f&&highestHip+compression>.08f,"Pelvis smoothing erased the authored flight rise");
  Check(footWidth<.22f,"Forward running retained the wide standing stance");
  Check(covariance<-.002,"Running arm failed to oppose its same-side leg");
}
void AuthoredLegChecks(){
  const std::array<float,4> forward={1,0,0,0};
  float recoveryPitch=0,livePitch=0,liveHeight=0,passingClearance=1;
  for(int side=0;side<2;++side){
    Check(std::abs(playerclips::SwingPitch(forward,1,side,0,.4f)-.4f)<1e-6f,"Toe-off must retain its real orientation");
    Check(std::abs(playerclips::SwingPitch(forward,1,side,1,.4f))<1e-6f,"Touchdown must meet the flat world anchor");
    for(int k=0;k<=100;++k)recoveryPitch=std::max(recoveryPitch,playerclips::SwingPitch(forward,1,side,k/100.f,.4f));
  }
  Walker runner;
  int passing[2]{};
  for(int k=0;k<300;++k){
    runner.Update(1.f/120,6,1,0);
    if(k<120)continue;
    const auto pose=BuildCharacterPose(0,0,false,runner.state.pose);
    for(int side=0;side<2;++side){
      livePitch=std::max(livePitch,pose.footPitch[side]);liveHeight=std::max(liveHeight,pose.legs[side].end.y);
      // High ankle recovery can hide a second toe strike as the shin
      // comes through. Measure both ends of the rotated boot above terrain.
      const float phase=runner.state.pose.authoredPhase+side*.5f;
      const float q=phase-std::floor(phase);
      if(q>.58f && q<.85f) {
        ++passing[side];
        for(float z:{-.115f,.185f}) {
          const auto pad=pose.FootPoint(side,{0,-visual::Sole::ankle,z});
          const auto ground=rpg::WorldMap::Height({runner.position.x+pad.x,runner.position.z+pad.z});
          passingClearance=std::min(passingClearance,pad.y-ground);
        }
      }
      Check(std::abs(Distance(pose.legs[side].root,pose.legs[side].joint)-CharacterPose::thigh)<1e-5f,"Authored knee plane stretched thigh");
      Check(std::abs(Distance(pose.legs[side].joint,pose.legs[side].end)-CharacterPose::shin)<1e-5f,"Authored knee plane stretched shin");
    }
  }
  Check(passing[0]>10 && passing[1]>10,"Missing samples from the passing phase of the stride");
  Check(recoveryPitch>.65f&&livePitch>.65f,"Source ankle recovery was lost between Blender and native playback");
  Check(liveHeight>.32f&&liveHeight<.45f,"Running ankle recovery must remain compact instead of reaching half a metre");
  Check(passingClearance>.035f && passingClearance<.15f,"A running boot brushed the ground or skipped the passing phase");
  auto sample=runner.state.pose;sample.feetActive=true;
  sample.feet[0]={-.13f,.42f,.12f,0,0};sample.feet[1]={.13f,.20f,-.08f,0,0};
  sample.authoredMotion.knees[0]={0,0,1};
  const auto first=BuildCharacterPose(0,0,false,sample);
  sample.authoredMotion.knees[0]={.6f,0,.8f};
  const auto second=BuildCharacterPose(0,0,false,sample);
  Check(Distance(first.legs[0].joint,second.legs[0].joint)>.02f,"Native IK discarded exported knee direction");
  Check(Distance(first.legs[0].end,second.legs[0].end)<1e-6f,"Changing knee plane moved the contact anchor");
  animation::Sample reach;reach.authoredGait=true;reach.feetActive=true;
  reach.feet[0]={-.18f,.17f,-.55f,0,0};reach.feet[1]={.18f,.17f,0,0,0};
  const auto anchored=BuildCharacterPose(0,0,false,reach);
  reach.feetReachWeight[0]=0;
  const auto recovery=BuildCharacterPose(0,0,false,reach);
  Check(recovery.bodyLift>anchored.bodyLift+.15f,"Recovering foot pulled the whole pelvis into a squat");
  Check(Distance(recovery.legs[1].end,anchored.legs[1].end)<1e-5f,"Releasing swing reach displaced the support foot");
  Check(std::abs(Distance(recovery.legs[0].root,recovery.legs[0].joint)-CharacterPose::thigh)<1e-5f&&
    std::abs(Distance(recovery.legs[0].joint,recovery.legs[0].end)-CharacterPose::shin)<1e-5f,"Free leg reach correction stretched a bone");
  std::cout<<"Authored legs: recovery pitch "<<livePitch<<", ankle height "<<liveHeight<<'\n';
}
void CuttingGripChecks(){
  float worstAlignment=1,worstRollStep=0;
  for(float speed:{0.f,1.4f,6.f}) {
    animation::State state;XMFLOAT3 previous{};
    for(int tick=0;tick<2400;++tick) {
      constexpr float dt=.001f;
      state.Update(dt,0,0,speed*dt,true,0);
      state.locomotion.Update(dt,speed*dt,1,0,0,true,0,0,true);
      animation::ApplyAuthoredLocomotion(state,dt,playerclips::Equipment::Sword);
      const auto pose=BuildCharacterPose(0,0,false,state.pose,rpg::WeaponForm::Blade);
      const auto frame=WeaponFrame(pose);
      const auto forearm=XMVector3Normalize(XMLoadFloat3(&pose.arms[1].end)-XMLoadFloat3(&pose.arms[1].joint));
      if(tick>500) {
        const float alignment=XMVectorGetX(XMVector3Dot(frame.r[0],forearm));
        worstAlignment=std::min(worstAlignment,alignment);
        // Downward carry permits wrist flexion along the cutting plane.
        // Requiring >.98 here forced the old almost-horizontal sword carry.
        Check(alignment>.80f && std::abs(XMVectorGetX(XMVector3Dot(frame.r[2],forearm)))<.22f,
          "Carried sword exceeds its wrist flexion or lateral deviation envelope");
        worstRollStep=std::max(worstRollStep,Distance(previous,pose.weaponRight));
        // A connected carrying arm shallows the trailing blade during its
        // backswing. Check its downward/backward direction and real clearance
        // together with a stricter wrist limit, rather than fixing its pitch.
        const auto tip=pose.WeaponPoint(.96f);
        Check(pose.weaponDirection.y<-.18f&&pose.weaponDirection.z<-.65f&&tip.y>.07f&&tip.x>.20f,
          "Travelling swordsman points the blade forward instead of carrying it down and clear");
        Check(Distance(BuildHandPose(pose,1,true,false,0).Point({0,-.055f,-.043f}),pose.arms[1].end)<1e-5f,
          "Cutting grip detached the wrist from the forearm");
      }
      previous=pose.weaponRight;
    }
  }
  Check(worstAlignment>.80f,"Carried sword overflexes the wrist");
  Check(worstRollStep<.003f,"Carried sword rolls abruptly at a grip-frame pole");
  std::cout<<"Cutting grip: forearm alignment "<<worstAlignment<<", maximum roll-vector change per ms "<<worstRollStep<<'\n';
}
void ContinuousCycleChecks(){
  // Directional source support must survive retargeting. Forward running has
  // a longer push than sideways/backward travel; reusing its duty everywhere
  // keeps those feet planted beyond the authored release.
  for(unsigned direction=0;direction<4;++direction){
    Walker directional;const float forward=direction==0?1.f:direction==1?-1.f:0.f;
    const float right=direction==2?-1.f:direction==3?1.f:0.f;
    const float duty=playerclips::Collection()[unsigned(playerclips::Clip::RunForward)+direction].stance;
    for(int tick=0;tick<960;++tick){
      directional.Update(1.f/240,6,forward,right);
      if(tick<480)continue;
      for(int side=0;side<2;++side){
        const float p=directional.state.pose.authoredPhase+side*.5f;
        const float q=p-std::floor(p);
        if(directional.feet.Planted(side))Check(q<duty+.009f,"Directional support outlasted its authored release");
        if(q>.02f&&q<duty-.02f)Check(directional.feet.Planted(side),"Directional support released before accepting body weight");
      }
    }
  }
  for(int hz:{30,60,144})for(float speed:{1.4f,6.f}){
    // The northern ramp begins near Z 28. Keep the constant-rate
    // measurement on level ground even for the 30 m run.
    Walker walker;walker.position.z=-6;walker.feet.Reset(walker.position,0);
    float previous=0,minRate=10,maxRate=0;bool planted[2]={true,true};
    std::array<std::vector<float>,2> contacts;
    for(int tick=0;tick<hz*5;++tick){
      walker.Update(1.f/hz,speed,1,0);
      const float phase=walker.state.pose.authoredPhase;
      if(tick>hz*2){
        const float rate=std::remainder(phase-previous,1.f)*hz;
        minRate=std::min(minRate,rate);maxRate=std::max(maxRate,rate);
        for(int side=0;side<2;++side)if(walker.feet.Planted(side)&&!planted[side])contacts[side].push_back(phase);
      }
      previous=phase;for(int side=0;side<2;++side)planted[side]=walker.feet.Planted(side);
    }
    const float expected=1/animation::TravelGait(speed).period;
    Check(minRate>expected-.003f&&maxRate<expected+.003f,"Constant travel warped the authored cycle clock");
    for(int side=0;side<2;++side){
      Check(contacts[side].size()>=2,"Both legs must complete repeated support phases");
      for(float p:contacts[side])Check(std::abs(std::remainder(p-side*.5f,1.f))<expected/hz+.015f,"Opposite contact drifted away from the half-cycle");
    }
  }
  for(int hz:{30,60,144}) {
    Walker climb;float previous=0;
    const float base=1/animation::TravelGait(6.f).period;
    for(int tick=0;tick<6*hz;++tick) {
      climb.Update(1.f/hz,6,1,0);
      const float phase=climb.state.pose.authoredPhase;
      const float rate=std::remainder(phase-previous,1.f)*hz;
      if(tick>=2*hz) {
        Check(rate>base-.003f && rate<base*1.15f,"Cycle jumped or reversed at the northern ramp");
        if(climb.position.z<27)Check(std::abs(rate-base)<.003f,"Level approach changed the authored clock");
        if(climb.position.z>33)Check(rate>base*1.08f,"Steep ascent retained the level stride");
      }
      previous=phase;
    }
    Check(std::abs(climb.position.z-36)<.002f,"Uphill cadence displaced the root");
  }
  Walker walker;float previous=0;
  for(int tick=0;tick<480;++tick){
    const float dt=1.f/144,flight=tick*dt-1,span=2*motion::jumpSpeed/motion::gravity;
    const bool air=flight>0&&flight<span;
    const float height=air?motion::jumpSpeed*flight-.5f*motion::gravity*flight*flight:0;
    walker.position.z+=6*dt;
    walker.state.Update(dt,height,air?motion::jumpSpeed-motion::gravity*flight:0,6*dt,true,0);
    walker.state.locomotion.Update(dt,air?0:6*dt,1,0,0,!air,0,height,true);
    animation::ApplyAuthoredLocomotion(walker.state,dt);
    walker.feet.Update(dt,walker.position,0,!air,true,walker.state.pose);
    const float phase=walker.state.pose.authoredPhase;
    if(tick>30)Check(std::remainder(phase-previous,1.f)>-.0001f,"Takeoff or landing played the body cycle backwards");
    previous=phase;
  }
  std::cout<<"Continuous bilateral gait: uniform clock at 30/60/144 Hz; half-cycle contacts; no reverse phase through flight\n";
}
void RecoveryTimingChecks(){
  const std::array<float,4> forward={1,0,0,0};
  float deviation=0;
  for(int side=0;side<2;++side){
    Check(playerclips::SwingProgress(forward,1,side,0)==0&&playerclips::SwingProgress(forward,1,side,1)==1,"Source recovery must retain live release and contact anchors");
    for(int frame=1;frame<100;++frame){
      const float t=frame/100.f,p=playerclips::SwingProgress(forward,1,side,t);
      Check(std::isfinite(p)&&p>=-.12f&&p<=1.12f,"Source recovery progress escaped its bounded path");
      deviation=std::max(deviation,std::abs(p-t*t*(3-2*t)));
    }
  }
  Check(deviation>.06f,"Native recovery discarded the authored heel fold and extension timing");
  animation::Sample airborne;airborne.authoredGait=true;airborne.air=1;airborne.flightPhase=.5f;
  airborne.departureFeet[0].z=.225f;airborne.departureFeet[1].z=-.225f;
  const auto leftLead=BuildCharacterPose(0,0,false,airborne);
  airborne.departureFeet[0].z=-.225f;airborne.departureFeet[1].z=.225f;
  const auto rightLead=BuildCharacterPose(0,0,false,airborne);
  const float leftSeparation=leftLead.legs[0].end.z-rightLead.legs[0].end.z;
  const float rightSeparation=rightLead.legs[1].end.z-leftLead.legs[1].end.z;
  Check(leftSeparation>.10f&&leftSeparation<.18f&&rightSeparation>.10f&&rightSeparation<.18f,
    "Running jump must retain a compact leading leg without a cycling pose");
  for(int hz:{30,60,144}){
    Game game;game.Initialize();float previous=-1;bool seen=false;
    for(int frame=0;frame<hz;++frame){
      rpg::Command command;command.jump=frame==0;command.movement={0,1};game.ExecuteCommand(command,1.f/hz);
      if(!game.State().Grounded()){
        const float phase=game.PlayerAnimation().flightPhase;
        Check(phase>=0&&phase<=1&&phase>=previous,"Ballistic animation reversed or lost its flight phase");
        previous=phase;seen=true;
      }
    }
    Check(seen&&previous>.9f,"Flight animation did not progress from takeoff to pre-contact extension");
  }
}
void FlightClockChecks(){
  for(const auto equipment:{playerclips::Equipment::None,playerclips::Equipment::Sword,playerclips::Equipment::Staff,playerclips::Equipment::Bow})
    for(float phase:{.55f,.8f,.98f}){
      animation::Sample sample;sample.authoredGait=true;sample.authoredBlend=1;sample.authoredEquipment=equipment;
      sample.air=1;sample.rise=-.7f;sample.flightPhase=phase;
      animation::StageFootPlacement feet;
      feet.Reset({},0);
      feet.Update(1.f/60,{},0,false,true,sample);
      const auto first=BuildCharacterPose(0,0,false,sample);
      Check(!sample.feetActive && sample.yoke.active && sample.yoke.forearmTrack,
            "Flight released the mantle with the ground contacts");
      for(float clock:{.37f,1.8f,27.1f}){
        sample.authoredClock=clock;const auto next=BuildCharacterPose(0,0,false,sample);
        Check(std::abs(first.bodyLift-next.bodyLift)<1e-6f,"Jump pelvis depends on unrelated idle time");
        for(int side=0;side<2;++side)Check(Distance(first.legs[side].end,next.legs[side].end)<1e-6f&&
          Distance(first.arms[side].end,next.arms[side].end)<1e-6f,"Jump limbs sampled a free-running fall loop");
      }
    }
  animation::State state;
  state.Update(.01f,.8f,-motion::jumpSpeed,0,true,0);
  Check(state.pose.extendedFall==0,"Normal jump descent must retain its landing trajectory");
  state.Update(.01f,3.f,-motion::jumpSpeed*1.8f,0,true,0);
  Check(state.pose.extendedFall>.99f,"Deep fall did not enter the separate falling pose");
  std::cout<<"Flight poses: independent of idle clock; extended fall driven by descent velocity\n";
}
void RelaxedStanceChecks(){
  const auto bend=[](const LimbPose& limb){
    const auto upper=XMVector3Normalize(XMLoadFloat3(&limb.joint)-XMLoadFloat3(&limb.root));
    const auto lower=XMVector3Normalize(XMLoadFloat3(&limb.end)-XMLoadFloat3(&limb.joint));
    return std::acos(std::clamp(XMVectorGetX(XMVector3Dot(upper,lower)),-1.f,1.f));
  };
  for(auto equipment:{playerclips::Equipment::None,playerclips::Equipment::Sword,playerclips::Equipment::Staff,playerclips::Equipment::Bow}){
    animation::State state;animation::FootPlacement feet;const rpg::Vec2 position{0,-10};feet.Reset(position,0);
    const auto form=equipment==playerclips::Equipment::Staff?rpg::WeaponForm::AstralStaff:equipment==playerclips::Equipment::Bow?rpg::WeaponForm::Handbow:rpg::WeaponForm::Blade;
    for(int tick=0;tick<600;++tick){
      constexpr float dt=1.f/120;state.Update(dt,0,0,0,true,0);state.locomotion.Update(dt,0,0,0,0,true,0,0,true);
      animation::ApplyAuthoredLocomotion(state,dt,equipment);feet.Update(dt,position,0,true,true,state.pose);
      if(tick<120)continue;
      const auto pose=BuildCharacterPose(0,0,false,state.pose,form);
      for(const auto& leg:pose.legs)Check(bend(leg)<.14f,"Relaxed idle retained a crouch");
      Check(bend(pose.arms[0])<.45f,"Free arm stayed raised or flexed in relaxed idle");
      Check(bend(pose.arms[1])<(equipment==playerclips::Equipment::Bow?.95f:.70f),"Carrying arm remained in a tense guard at rest");
      Check(std::abs(pose.upperPitch)<.04f&&std::abs(pose.bodyForward)<.005f,"Relaxed spine leaned out of its support");
    }
  }
}
void LateralClearanceChecks(){
  float minimum=10,minimumKnee=10,maximumStep=0;
  for(float speed:{1.4f,3.f,4.f,6.f})for(float right:{-1.f,1.f}){
    Walker walker;CharacterPose previous;
    for(int tick=0;tick<4000;++tick){
      walker.Update(.001f,speed,0,right);
      const auto pose=BuildCharacterPose(0,0,false,walker.state.pose);
      if(tick>1000){
        // The tracks turn into a lateral run while the chest keeps aiming.
        // Chest-X ordering alone wrongly rejects a leg passing in front of
        // the other along two distinct, non-intersecting running tracks.
        const float heading=animation::TravelHeading(walker.state.pose.gaitWeights,walker.state.pose.runBlend);
        const auto& l=pose.legs[0].end;const auto& r=pose.legs[1].end;
        minimum=std::min(minimum,(r.x-l.x)*std::cos(heading)-(r.z-l.z)*std::sin(heading));
        minimumKnee=std::min(minimumKnee,Distance(pose.legs[0].joint,pose.legs[1].joint));
        for(int side=0;side<2;++side)maximumStep=std::max(maximumStep,Distance(previous.legs[side].end,pose.legs[side].end));
      }
      previous=pose;
    }
  }
  std::cout<<"Lateral clearance "<<minimum<<" m; knee spacing "<<minimumKnee<<" m; maximum ankle change per ms "<<maximumStep<<" m\n";
  Check(minimumKnee>.155f,"Lateral knees collided");
  Check(minimum>.09f,"Lateral recovery crossed the supporting leg");
  Check(maximumStep<.014f,"Lateral clearance snapped a foot at release/contact");

  // A live D-to-A reversal blends two opposing clips while one sole
  // is still supporting the body. Constant-speed walkers miss this pivot.
  for(int hz:{30,60,144}){
    Game game;game.Initialize();
    rpg::Simulation simulation;rpg::Appearance appearance;appearance.sex=rpg::Sex::Female;
    Check(simulation.CreateCharacter(rpg::ClassId::Warrior,"Fara",appearance)&&
          game.RestoreSnapshot(simulation.Save()),"Could not set up the lateral reversal");
    std::array<XMFLOAT3,2> previous{};
    float gap=10,peak=0;
    for(int tick=-3*hz/4;tick<2*hz;++tick){
      rpg::Command command;command.steerFacing=true;command.facingYaw=0;
      if(tick>=0)command.movement={tick<hz?1.f:-1.f,0};
      game.ExecuteCommand(command,1.f/hz);
      if(tick<0)continue;
      const auto& player=game.PlayerPose();
      const auto pose=PrepareCharacter(player.attack,player.gait,game.Scene().Player().outfit,game.PlayerAnimation()).pose;
      gap=std::min(gap,Distance(pose.legs[0].joint,pose.legs[1].joint));
      for(int i=0;i<2;++i){
        if(tick)peak=std::max(peak,hz*Distance(previous[i],pose.legs[i].joint));
        previous[i]=pose.legs[i].joint;
      }
    }
    std::cout<<"Lateral reversal at "<<hz<<" Hz, knee spacing "<<gap<<" m, peak knee speed "<<peak<<" m/s\n";
    Check(gap>.155f&&peak<5.2f,"Lateral reversal crossed the knees or snapped a knee past its boot");
  }
}
void ContactsAndTransitions(){
  float worstSlip=0,worstJump=0,worstFoot=0;playerclips::Frame reference;
  for(int hz:{30,60,144,1000}){
    Walker walk;std::array<XMFLOAT3,2> previous{};bool planted[2]={};
    for(int i=0;i<hz*2;++i){
      walk.Update(1.f/hz,6,0,1);const auto pose=BuildCharacterPose(0,0,false,walk.state.pose);
      for(int side=0;side<2;++side){
        auto p=pose.FootPoint(side,{0,-.17f,.185f});p.x+=walk.position.x;p.z+=walk.position.z;
        if(planted[side]&&walk.feet.Planted(side))worstSlip=std::max(worstSlip,Distance(p,previous[side]));
        Check(p.y>=-.0001f&&pose.legs[side].end.y<=.50f,"Authored swing pierced floor or escaped reach budget");
        Check(std::abs(Distance(pose.legs[side].root,pose.legs[side].joint)-CharacterPose::thigh)<.0001f,"Authored gait stretched thigh");
        Check(std::abs(Distance(pose.legs[side].joint,pose.legs[side].end)-CharacterPose::shin)<.0001f,"Authored gait stretched shin");
        previous[side]=p;planted[side]=walk.feet.Planted(side);
      }
    }
    if(hz!=30)Check(Difference(reference,walk.state.pose.authoredMotion)<.001f,"Equal-distance authored gait depends on refresh rate");
    reference=walk.state.pose.authoredMotion;
    for(int i=0;i<hz*2;++i)walk.Update(1.f/hz,0,0,0);
    Check(Difference(walk.state.pose.authoredMotion,{})<.0001f,"Stopped player kept locomotion motion");
  }
  Walker taps;CharacterPose previous=BuildCharacterPose(0,0,false,taps.state.pose);
  for(int i=0;i<3000;++i){
    const int direction=i/150%4;const float speed=i%150<110?6.f:0.f;
    taps.Update(.001f,speed,direction==0?1.f:direction==1?-1.f:0.f,direction==2?-1.f:direction==3?1.f:0.f);
    const auto pose=BuildCharacterPose(0,0,false,taps.state.pose);
    for(int side=0;side<2;++side) {
      const float delta=Distance(previous.arms[side].end,pose.arms[side].end);
      worstFoot=std::max(worstFoot,Distance(previous.legs[side].end,pose.legs[side].end));
      if(delta>.012f)std::cerr<<"Reversal frame "<<i<<" side "<<side<<" hand "<<delta<<" hip "<<previous.bodyLift<<" -> "<<pose.bodyLift<<" feet "<<taps.state.pose.feet[0].x<<','<<taps.state.pose.feet[0].y<<','<<taps.state.pose.feet[0].z<<" | "<<taps.state.pose.feet[1].x<<','<<taps.state.pose.feet[1].y<<','<<taps.state.pose.feet[1].z<<'\n';
      worstJump=std::max(worstJump,delta);
    }
    previous=pose;
  }
  std::cout<<"Authored gait: maximum planted slip "<<worstSlip<<" m, hand change per ms "<<worstJump<<" m, ankle change per ms "<<worstFoot<<" m\n";
  Check(worstSlip<.002f,"Authored pelvis displaced world-space foot anchors");
  Check(worstJump<.012f,"Start/stop/reversal caused a visible hand snap");
  Check(worstFoot<.025f,"A wrapped early-release step teleported its recovering foot");
  // Shared locomotion must coexist with every weapon form, not just the guard.
  for(unsigned id=0;id<unsigned(rpg::ClassId::Count);++id)for(bool heavy:{false,true}){
    Walker moving;for(int i=0;i<60;++i)moving.Update(.01f,5,1,0);
    for(int frame=0;frame<80;++frame){
      moving.Update(.01f,5,1,0);auto sample=moving.state.pose;
      sample.action=animation::SampleAction(rpg::ClassId(id),heavy?animation::ActionClip::Heavy:animation::ActionClip::Basic,frame*.01f);
      sample.attackSeconds=rpg::DescribeClass(rpg::ClassId(id)).range>3?-1:frame*.01f;sample.heavyAttack=heavy;
      const auto pose=BuildCharacterPose(0,0,id==0,sample,rpg::WeaponFor(rpg::ClassId(id)).form);
      Check(pose.WeaponPoint(.96f).y>.03f,"Moving class attack put weapon through ground");
      for(const auto& arm:pose.arms){
        Check(std::abs(Distance(arm.root,arm.joint)-CharacterPose::upperArm)<.0001f&&
          std::abs(Distance(arm.joint,arm.end)-CharacterPose::forearm)<.0001f,"Moving class attack stretched an arm");
      }
    }
  }
  Game game;game.Initialize();rpg::Simulation simulation;
  for(int i=0;i<240;++i){rpg::Command command;command.movement={i<120?1.f:-1.f,0};command.jump=i==55;
    game.ExecuteCommand(command,1.f/60);simulation.Update(1.f/60,command);
    Check(game.State().Save()==simulation.Save(),"Authored locomotion changed simulation/save state");
  }
  const auto save=game.State().Save();Check(game.RestoreSnapshot(save)&&!game.PlayerAnimation().authoredGait,"Loading retained transient authored pose");
}
void WeaponMotionChecks(){
  float worstGrip=0,worstStep=0,worstFinger=0;
  for(bool staff:{false,true})for(bool heavy:{false,true})for(int hz:{30,60,144,1000}) {
    animation::AuthoredWeaponController controller;CharacterPose previous;bool havePrevious=false;
    controller.ready=1;controller.restAge=0;
    XMFLOAT3 first{};float excursion=0;
    for(int tick=0;tick<hz*2;++tick) {
      const float t=float(tick)/hz;
      controller.Update(1.f/hz,t<combat::Duration(heavy)?t:-1,heavy,staff,true);
      animation::Sample sample;sample.authoredGait=true;sample.authoredBlend=1;
      sample.authoredReady=1; // Exercise the fully engaged two-hand combat grip.
      sample.authoredEntryReady=controller.entryReady;
      sample.authoredEquipment=staff?playerclips::Equipment::Staff:playerclips::Equipment::Sword;
      sample.authoredStrike=controller.frame;sample.authoredStrikeWeight=controller.weight;
      sample.authoredStrikePhase=controller.phase;sample.authoredStrikeHeavy=heavy;
      const auto pose=BuildCharacterPose(0,0,false,sample,staff?rpg::WeaponForm::AstralStaff:rpg::WeaponForm::Blade);
      const auto tip=pose.WeaponPoint(.96f);
      for(unsigned side=0;side<2;++side)
        Check(Distance(BuildHandPose(pose,side,true,false,pose.handCast).Point({0,-.055f,-.043f}),pose.arms[side].end)<.0001f,"Wrist detached during weapon attack/recovery");
      if(tick==0)first=tip;excursion=std::max(excursion,Distance(first,tip));
      Check(std::isfinite(tip.x)&&std::isfinite(tip.y)&&std::isfinite(tip.z),"Imported weapon pose is not finite");
      Check(tip.y>.025f,"Imported weapon tip pierced floor");
      if(staff) {
        const auto hand=BuildHandPose(pose,0,true,false,pose.handCast);
        worstGrip=std::max(worstGrip,Distance(hand.Point(pose.fittedStaffGrip?weapongrip::rangedSocket:XMFLOAT3{}),pose.WeaponPoint(.26f)));
        Check(hand.curl>.99f,"Supporting staff hand did not close on shaft");
      }
      if(havePrevious&&hz==1000) {
        const float step=Distance(previous.WeaponPoint(.96f),tip);
        worstStep=std::max(worstStep,step);
        for(unsigned side=0;side<2;++side) {
          const auto before=BuildHandPose(previous,side,true,false,previous.handCast),after=BuildHandPose(pose,side,true,false,pose.handCast);
          worstFinger=std::max(worstFinger,Distance(before.Point(before.fingers[0].joints[3]),after.Point(after.fingers[0].joints[3])));
        }
      }
      if(t>combat::Duration(heavy)+.01f&&t<combat::Duration(heavy)+.05f)Check(controller.weight>0,"Recovery was cut off by the gameplay timer");
      previous=pose;havePrevious=true;
    }
    Check(excursion>.4f,"Equipped sword/staff remained static through the attack");
    Check(controller.weight==0,"Authored recovery did not finish");
    // Cancelling before release must freeze, then fade, never reach contact.
    controller={};for(int k=0;k<5;++k)controller.Update(.01f,k*.01f,heavy,staff,true);
    const auto cancelled=controller.frame;
    for(int k=0;k<25;++k) {controller.Update(.01f,-1,heavy,staff,true);Check(Difference(controller.frame,cancelled)<.0001f,"Cancelled attack advanced into phantom contact");}
    Check(controller.weight==0,"Cancelled authored strike persisted");
  }
  std::cout<<"V2 staff grip error "<<worstGrip<<" m; 1 ms weapon tip change "<<worstStep<<" m; fingertip "<<worstFinger<<" m\n";
  Check(worstGrip<.003f,"Second hand detached from staff");
  Check(worstStep<.055f,"Authored recovery or weapon orientation snapped");
  Check(worstFinger<.02f,"Authored weapon wrist or fingers snapped");
  // Exercise the actual player adapter, including ranged staff releases. The
  // same command stream must leave combat and saves identical to Simulation.
  for(auto id:{rpg::ClassId::Warrior,rpg::ClassId::Scout,rpg::ClassId::Mage})for(bool heavy:{false,true})for(int hz:{30,60,144}) {
    rpg::Simulation seed;
    Check(seed.Load("MEDITERRANEAN 3\n-4 5.2 50 0 0 0\n2 0 0 0\n0\n0 0 0 0\n100 -4 7 80 0 0 0 0 0\n101 4 9 80 0 0 0 0 0\n102 0 12 120 0 0 0 0 0\n"),"V2 combat fixture");
    auto snapshot=seed.Save();const auto p=snapshot.find("PROFILE ");
    snapshot.replace(p,snapshot.find('\n',p)-p,"PROFILE "+std::to_string(int(id))+" \"Motion\" 0 0 0");
    Game game;rpg::Simulation reference;Check(game.RestoreSnapshot(snapshot)&&reference.Load(snapshot),"V2 player setup");
    float peak=0;bool recovery=false;
    const float duration=1.3f/rpg::ClassAttackRate(id,heavy)+.5f;
    for(int k=0;k<int(hz*duration);++k) {
      rpg::Command command;if(k==0){command.ability=heavy?1:0;command.nextTarget=true;}
      game.ExecuteCommand(command,1.f/hz);reference.Update(1.f/hz,command);
      const auto& pose=game.PlayerAnimation();peak=std::max(peak,pose.authoredStrikeWeight);
      recovery|=!game.State().Attacking()&&pose.authoredStrikeWeight>.02f;
      Check(game.State().Save()==reference.Save(),"V2 presentation changed combat/save state");
      Check(pose.authoredEquipment==(id==rpg::ClassId::Mage?playerclips::Equipment::Staff:id==rpg::ClassId::Scout?playerclips::Equipment::Bow:playerclips::Equipment::Sword),"Live equipment did not select its authored clips");
    }
    if(peak<=.95f||!recovery)std::cerr<<"Live v2 class "<<int(id)<<" heavy "<<heavy<<" Hz "<<hz<<" peak "<<peak<<" recovery "<<recovery<<" attack "<<game.State().AttackSeconds()<<'\n';
    Check(peak>.95f&&recovery,"Live player did not play its full authored attack/recovery");
    Check(game.PlayerAnimation().authoredStrikeWeight==0,"Live authored recovery did not settle");
    game.SuspendInput();Check(game.PlayerAnimation().authoredStrikeWeight==0,"Focus loss retained v2 attack");
  }
}
void LoadedArmRunningChecks(){
  // A carried weapon must have a genuine shoulder/elbow arc, without the
  // high-frequency wrist acceleration caused by the old world-locked grip.
  for(auto equipment:{playerclips::Equipment::Sword,playerclips::Equipment::Staff,playerclips::Equipment::Bow}){
    animation::State state;animation::FootPlacement feet;rpg::Vec2 position{};feet.Reset(position,0);
    const auto form=equipment==playerclips::Equipment::Sword?rpg::WeaponForm::Blade:
      equipment==playerclips::Equipment::Staff?rpg::WeaponForm::AstralStaff:rpg::WeaponForm::Handbow;
    constexpr float dt=1.f/120;XMFLOAT3 before{},previous{},firstRelative{};
    double accelerationSquared=0;unsigned samples=0;float excursion=0,minimumFlex=4;
    for(int tick=0;tick<720;++tick){
      position.z+=6*dt;state.Update(dt,0,0,6*dt,true,0);
      state.locomotion.Update(dt,6*dt,1,0,0,true,0,0,true);
      animation::ApplyAuthoredLocomotion(state,dt,equipment);feet.Update(dt,position,0,true,true,state.pose);
      const auto pose=BuildCharacterPose(0,0,false,state.pose,form);const auto& arm=pose.arms[1];
      const auto wrist=XMLoadFloat3(&arm.end),root=XMLoadFloat3(&arm.root),joint=XMLoadFloat3(&arm.joint);
      XMFLOAT3 relative;XMStoreFloat3(&relative,wrist-root);
      if(tick==240)firstRelative=relative;
      if(tick>240){
        excursion=std::max(excursion,Distance(relative,firstRelative));
        const auto upper=XMVector3Normalize(joint-root),lower=XMVector3Normalize(wrist-joint);
        minimumFlex=std::min(minimumFlex,std::acos(std::clamp(XMVectorGetX(XMVector3Dot(upper,lower)),-1.f,1.f)));
        // Isolate arm motion from the unchanged planted-leg pelvis response.
        const auto acceleration=(XMLoadFloat3(&relative)-2*XMLoadFloat3(&previous)+XMLoadFloat3(&before))/(dt*dt);
        accelerationSquared+=XMVectorGetX(XMVector3LengthSq(acceleration));++samples;
        const XMFLOAT3 socket=pose.fittedBladeGrip?
          XMFLOAT3{-weapongrip::swordAlong,0,-weapongrip::swordPalmInset}:
          (pose.fittedStaffGrip||pose.fittedBowGrip)?weapongrip::rangedSocket:XMFLOAT3{};
        Check(Distance(BuildHandPose(pose,1,true,false,0).Point(socket),pose.WeaponPoint(0))<.0001f,"Running weapon detached from its fitted palm socket");
      }
      before=previous;previous=relative;
    }
    const float rms=float(std::sqrt(accelerationSquared/samples));
    std::cout<<"Loaded run "<<unsigned(equipment)<<": shoulder-relative wrist acceleration RMS "<<rms<<" m/s2; relative arc "<<excursion<<" m; minimum elbow flex "<<minimumFlex<<" rad\n";
    Check(rms<30,"Loaded running wrist has abrupt acceleration instead of a continuous carrying arc");
    Check(excursion>.06f,"Loaded arm was frozen to hide its motion");
    Check(minimumFlex>.40f,"Loaded elbow locked near full extension during running");
  }
}
void GroundedMotionChecks(){
  std::filesystem::create_directories("grounded-review");
  std::ofstream csv("grounded-review/trajectories.csv");
  csv<<"class,heavy,ready,t,tip_x,tip_y,tip_z,hip_x,hip_y,hip_z,pelvis_yaw,chest_yaw,elbow_x,elbow_y,elbow_z\n";
  for(int cls=0;cls<3;++cls)for(bool heavy:{false,true})for(float ready:{0.f,.25f,.5f,.75f,1.f}) {
    if(cls!=0 && ready>0 && ready<1)continue;
    animation::AuthoredWeaponController controller;CharacterPose previous;
    controller.ready=ready;controller.restAge=ready>0?0:4;
    float tipSpeed=0,handSpeed=0,elbowSpeed=0,tipAt=0,handAt=0,elbowAt=0,pelvisTurn=0,wristAlignment=1;
    for(int tick=0;tick<1500;++tick) {
      const float t=tick*.001f;controller.Update(.001f,t<combat::Duration(heavy)?t:-1,heavy,cls==2,true,1,cls==1);
      animation::Sample s;s.authoredGait=true;s.authoredEquipment=cls==0?playerclips::Equipment::Sword:cls==1?playerclips::Equipment::Bow:playerclips::Equipment::Staff;
      s.authoredReady=controller.ready;s.authoredEntryReady=controller.entryReady;
      s.authoredStrike=controller.frame;s.authoredStrikeWeight=controller.weight;s.authoredStrikePhase=controller.phase;s.authoredStrikeHeavy=heavy;
      s.feetActive=true;s.feet[0].x=-.18f;s.feet[1].x=.18f;
      const auto pose=BuildCharacterPose(0,0,false,s,cls==0?rpg::WeaponForm::Blade:cls==1?rpg::WeaponForm::Handbow:rpg::WeaponForm::AstralStaff);
      const auto tip=pose.WeaponPoint(.96f),hip=pose.PelvisPoint({0,.93f,0});
      if(cls==0) {
        const auto forearm=XMVector3Normalize(XMLoadFloat3(&pose.arms[1].end)-XMLoadFloat3(&pose.arms[1].joint));
        wristAlignment=std::min(wristAlignment,XMVectorGetX(XMVector3Dot(forearm,XMLoadFloat3(&pose.weaponRight))));
      }
      if(tick){
        const float speed=Distance(tip,previous.WeaponPoint(.96f))*1000;
        if(speed>tipSpeed){tipSpeed=speed;tipAt=t;}
        for(int side=0;side<2;++side) {
          float v=Distance(pose.arms[side].end,previous.arms[side].end)*1000;if(v>handSpeed){handSpeed=v;handAt=t;}
          v=Distance(pose.arms[side].joint,previous.arms[side].joint)*1000;if(v>elbowSpeed){elbowSpeed=v;elbowAt=t;}
        }
      }
      for(int side=0;side<2;++side) {
        Check(Distance(pose.legs[side].end,{side? .18f:-.18f,.17f,0})<.0001f,"Strike shifted a planted ankle");
        Check(std::abs(Distance(pose.arms[side].root,pose.arms[side].joint)-CharacterPose::upperArm)<.0001f,"Strike stretched upper arm");
      }
      pelvisTurn=std::max(pelvisTurn,std::abs(pose.pelvisRotation.y));
      if(tick%5==0)csv<<cls<<','<<heavy<<','<<ready<<','<<t<<','<<tip.x<<','<<tip.y<<','<<tip.z<<','<<hip.x<<','<<hip.y<<','<<hip.z<<','<<pose.pelvisRotation.y<<','<<pose.upperYaw<<','<<pose.arms[1].joint.x<<','<<pose.arms[1].joint.y<<','<<pose.arms[1].joint.z<<'\n';
      previous=pose;
    }
    std::cout<<"Grounded "<<cls<<" heavy "<<heavy<<" ready "<<ready<<": tip "<<tipSpeed<<" @ "<<tipAt<<"; hand "<<handSpeed<<" @ "<<handAt<<"; elbow "<<elbowSpeed<<" @ "<<elbowAt<<" m/s; pelvis turn "<<pelvisTurn<<'\n';
    Check(pelvisTurn>.015f,"Full-body strike lost authored pelvis rotation");
    Check(tipSpeed<22.f&&handSpeed<13.f&&elbowSpeed<13.f,"Retargeted strike has a wrist, elbow or weapon discontinuity");
    Check(wristAlignment>.64f,"Cutting hand deviates excessively from its forearm");
  }
}
void BowMotionChecks(){
  float worstStep=0,worstNock=0;
  for(bool heavy:{false,true}) {
    animation::AuthoredWeaponController controller;CharacterPose previous;bool havePrevious=false,drawn=false,released=false;
    for(int tick=0;tick<2000;++tick) {
      const float t=tick*.001f;controller.Update(.001f,t<combat::Duration(heavy)?t:-1,heavy,false,true,1,true);
      animation::Sample sample;sample.authoredGait=true;sample.authoredBlend=1;sample.authoredEquipment=playerclips::Equipment::Bow;
      sample.authoredStrike=controller.frame;sample.authoredStrikeWeight=controller.weight;sample.authoredStrikePhase=controller.phase;sample.authoredStrikeHeavy=heavy;
      const auto pose=BuildCharacterPose(0,0,true,sample,rpg::WeaponForm::Handbow);
      for(unsigned side=0;side<2;++side)
        Check(Distance(BuildHandPose(pose,side,true,false,0).Point({0,-.055f,-.043f}),pose.arms[side].end)<.0001f,"Archer wrist detached during draw/release");
      if(havePrevious)for(unsigned side=0;side<2;++side){const float step=Distance(previous.arms[side].end,pose.arms[side].end);worstStep=std::max(worstStep,step);
        if(step>.025f)std::cout<<"Bow jump heavy "<<heavy<<" t "<<t<<" side "<<side<<" phase "<<controller.phase<<" draw "<<previous.bowDraw<<" -> "<<pose.bowDraw<<" delta "<<step<<'\n';}
      if(pose.bowDraw>.95f) {
        const auto nock=pose.BowNockPoint();
        if(pose.bowStringGrip>.95f)
          worstNock=std::max(worstNock,Distance(nock,BuildHandPose(pose,0,true,false,0).Point(weapongrip::bowStringContact)));
        drawn=true;
        Check(BuildHandPose(pose,0,true,false,0).curl>.75f,"Archer drawing hand stayed open");
        const auto contact=playerclips::Collection()[unsigned(heavy?playerclips::Clip::BowPowerRelease:playerclips::Clip::BowRelease)].contact;
        if(controller.phase<contact)Check(pose.bowArrow>.9f,"Drawing bow lost its nocked arrow");
      }
      const auto contact=playerclips::Collection()[unsigned(heavy?playerclips::Clip::BowPowerRelease:playerclips::Clip::BowRelease)].contact;
      if(controller.phase>contact) {Check(pose.bowArrow==0,"Released arrow respawned during recovery");released=true;}
      Check(pose.bowDraw>=0&&pose.bowDraw<=1&&pose.bowArrow>=0&&pose.bowArrow<=1,"Invalid bow draw/release channel");
      previous=pose;havePrevious=true;
    }
    Check(drawn&&released&&controller.weight==0,"Bow did not draw, release and settle");
  }
  std::cout<<"Bow nock error "<<worstNock<<" m; hand step per ms "<<worstStep<<" m\n";
  Check(worstNock<.01f,"Drawing hand detached from the string");
  Check(worstStep<.025f,"Archery draw/release snapped the wrist");
}
void WeaponCarryChecks(){
  using E=playerclips::Equipment;
  for(auto equipment:{E::Sword,E::Staff,E::Bow}) {
    const auto form=equipment==E::Staff?rpg::WeaponForm::AstralStaff:equipment==E::Bow?rpg::WeaponForm::Handbow:rpg::WeaponForm::Blade;
    animation::Sample sample;sample.authoredGait=true;sample.authoredEquipment=equipment;
    const auto relaxed=BuildCharacterPose(0,0,false,sample,form);
    sample.authoredReady=1;const auto guard=BuildCharacterPose(0,0,false,sample,form);
    if(equipment==E::Bow)Check(relaxed.bowArrow==0&&guard.bowArrow==0,"Relaxed bow carries an unsupported arrow");
    Check(Distance(relaxed.WeaponPoint(.8f),guard.WeaponPoint(.8f))>.16f,"Relaxed carry and combat guard are indistinguishable");
    if(equipment==E::Staff)Check(relaxed.staffGripWeight==0&&guard.staffGripWeight>.99f,"Staff support hand must release during relaxed carry");
    if(equipment==E::Sword) {
      const auto shieldPose=BuildCharacterPose(0,0,true,sample,form);
      Check(Distance(BuildHandPose(shieldPose,0,true,true,0).Point({0,-.055f,-.043f}),shieldPose.arms[0].end)<.0001f,"Shield grip separated the wrist from the arm");
    }
    for(unsigned direction=0;direction<4;++direction)for(float run:{0.f,1.f}) {
      sample={};sample.authoredGait=true;sample.authoredEquipment=equipment;sample.gaitWeights[direction]=1;
      CharacterPose previous;float excursion=0;XMFLOAT3 first{};
      for(int i=0;i<=1000;++i) {
        sample.authoredMotion=playerclips::Locomotion(sample.gaitWeights,run,i/1000.f,equipment);
        const auto pose=BuildCharacterPose(0,0,false,sample,form);
        for(unsigned side=0;side<2;++side) {
          const auto hand=BuildHandPose(pose,side,true,false,pose.handCast);
          Check(Distance(hand.Point({0,-.055f,-.043f}),pose.arms[side].end)<.0001f,"Wrist detached from forearm during equipped movement");
          Check(std::abs(Distance(pose.arms[side].joint,pose.arms[side].end)-CharacterPose::forearm)<.0001f,"Forearm stretched to reach weapon socket");
        }
        const auto tip=pose.WeaponPoint(equipment==E::Staff?-.72f:equipment==E::Bow?-.64f:.96f);
        Check(tip.y>.025f,"Carried weapon intersects the floor");
        if(i)Check(Distance(previous.WeaponPoint(.96f),pose.WeaponPoint(.96f))<.008f,"Directional weapon carry has a discontinuity");
        else first=pose.WeaponPoint(.96f);
        excursion=std::max(excursion,Distance(first,pose.WeaponPoint(.96f)));previous=pose;
      }
        if(excursion<=.035f)std::cerr<<"Carry excursion "<<excursion<<" m, equipment "<<unsigned(equipment)<<", direction "<<direction<<", run "<<run<<'\n';
        Check(excursion>.035f,"Carried weapon is frozen during locomotion");
    }
    animation::AuthoredWeaponController controller;
    for(int i=0;i<400;++i)controller.Update(.01f,i<40?i*.01f:-1,false,equipment==E::Staff,true,1,equipment==E::Bow);
    Check(controller.ready<.02f,"Weapon did not settle back to relaxed carry after combat");
    controller.Update(.01f,0,false,equipment==E::Staff,true,1,equipment==E::Bow);
    Check(controller.ready>0&&controller.ready<.15f,"Combat guard engages with a snap");
  }
}
void EquippedFlightChecks(){
  using E=playerclips::Equipment;
  float worstHand=0,worstTip=0,worstShield=0;
  for(auto equipment:{E::Sword,E::Staff,E::Bow})for(bool shield:{false,true}) {
    if(shield&&equipment!=E::Sword)continue;
    const auto form=equipment==E::Staff?rpg::WeaponForm::AstralStaff:equipment==E::Bow?rpg::WeaponForm::Handbow:rpg::WeaponForm::Blade;
    animation::State state;CharacterPose previous;XMFLOAT3 previousShield{};bool initialized=false;
    for(int tick=0;tick<2200;++tick) {
      const float flight=tick*.001f-.4f;const bool flying=flight>0&&flight<.6f;
      const float height=flying?5*flight*(.6f-flight):0,velocity=flying?3-10*flight:0;
      state.Update(.001f,height,velocity,0,true,0,tick==1000?3.f:0);
      animation::ApplyAuthoredLocomotion(state,.001f,equipment);
      const auto pose=BuildCharacterPose(0,0,shield,state.pose,form);
      if(equipment==E::Bow)Check(pose.bowArrow==0,"Jumping archer carries an unsupported arrow");
      for(unsigned side=0;side<2;++side) {
        Check(Distance(BuildHandPose(pose,side,true,shield,0).Point({0,-.055f,-.043f}),pose.arms[side].end)<.0001f,"Equipped flight detached the wrist");
        Check(std::abs(Distance(pose.arms[side].joint,pose.arms[side].end)-CharacterPose::forearm)<.0001f,"Equipped flight stretched the forearm");
        if(initialized){
          const float step=Distance(previous.arms[side].end,pose.arms[side].end);
          if(step>.006f)std::cout<<"Flight wrist step "<<step<<", equipment "<<unsigned(equipment)<<", side "<<side<<", tick "<<tick<<", air "<<state.pose.air<<", landing "<<state.pose.landing<<'\n';
          worstHand=std::max(worstHand,step);
        }
      }
      const float tip=equipment==E::Sword?.96f:equipment==E::Staff?-.72f:-.64f;
      Check(pose.WeaponPoint(tip).y+height>.04f,"Equipped flight or landing pierced floor");
      if(initialized) {
        const float step=Distance(previous.WeaponPoint(tip),pose.WeaponPoint(tip));
        if(step>.018f)std::cout<<"Flight tip step "<<step<<", equipment "<<unsigned(equipment)<<", tick "<<tick<<", air "<<state.pose.air<<", landing "<<state.pose.landing<<'\n';
        worstTip=std::max(worstTip,step);
      }
      if(shield) {
        const auto plate=ShieldFrame(pose);
        Check(std::abs(XMVectorGetX(XMMatrixDeterminant(plate))-1)<.0001f,"Shield frame sheared or reflected");
        XMFLOAT3 corner;XMStoreFloat3(&corner,XMVector3TransformCoord(XMVectorSet(.27f,.38f,.14f,1),plate));
        if(initialized)worstShield=std::max(worstShield,Distance(previousShield,corner));
        previousShield=corner;
      }
      previous=pose;initialized=true;
    }
  }
  std::cout<<"Equipped jump/landing per-ms hand "<<worstHand<<", tip "<<worstTip<<", shield "<<worstShield<<" m\n";
  Check(worstHand<.006f&&worstTip<.018f&&worstShield<.012f,"Equipped jump/landing snapped an attachment");
  // Rotate a solved forearm while keeping the torso fixed. The shield must
  // follow that exact rotation instead of retaining the old chest orientation.
  auto pose=BuildCharacterPose(0,0,true,{});const auto before=ShieldFrame(pose);
  const auto turn=XMMatrixRotationAxis(XMVector3Normalize(XMVectorSet(1,.3f,.2f,0)),.35f);
  XMStoreFloat3(&pose.arms[0].joint,XMLoadFloat3(&pose.arms[0].end)+XMVector3TransformNormal(XMLoadFloat3(&pose.arms[0].joint)-XMLoadFloat3(&pose.arms[0].end),turn));
  const auto after=ShieldFrame(pose);
  const auto neutral=BuildCharacterPose(0,0,true,{});
  const auto from=XMVector3Normalize(XMLoadFloat3(&neutral.arms[0].end)-XMLoadFloat3(&neutral.arms[0].joint));
  const auto target=XMVector3Normalize(XMLoadFloat3(&pose.arms[0].end)-XMLoadFloat3(&pose.arms[0].joint));
  Check(XMVectorGetX(XMVector3Length(XMVector3TransformNormal(from,after)-target))<.0001f,"Shield ignored the solved forearm rotation");
  Check(XMVectorGetX(XMVector3Length(before.r[2]-after.r[2]))>.05f,"Shield stayed rigid on the chest");
}
void CaptureGaits(Renderer& renderer,const std::filesystem::path& root) {
  Walker before,after;auto outfit=CharacterOutfit::From(rpg::Inventory{},rpg::ClassId::Warrior);outfit.helm=false;outfit.shield=false;
  for(int frame=0;frame<90;++frame){
    const float speed=frame<18?2.f:frame<60?6.f:0.f;
    before.Update(1.f/30,speed,1,0,false);after.Update(1.f/30,speed,1,0);
    renderer.BeginFrame();renderer.SetCamera({0,1.7f,4.8f},{0,1.f,0});
    renderer.DrawMesh(visual::Mesh::Box,{0,-.1f,0},{8,.2f,8},{.24f,.23f,.21f,1},visual::Material::Stone);
    DrawCharacter(renderer,{-1,0},0,.45f,{.4f,.45f,.50f,1},0,0,outfit,before.state.pose,1);
    DrawCharacter(renderer,{1,0},0,.45f,{.4f,.45f,.50f,1},0,0,outfit,after.state.pose,2);
    renderer.DrawHudRect(.15f,.065f,.29f,.07f,{.035f,.03f,.025f,.92f});
    renderer.DrawHudRect(.61f,.065f,.29f,.07f,{.035f,.03f,.025f,.92f});
    renderer.DrawText(.18f,.08f,"Раньше",{1,.92f,.72f,1},2);
    renderer.DrawText(.64f,.08f,"Движения Blender",{1,.92f,.72f,1},2);
    Check(renderer.Capture((root/("compare-"+std::to_string(frame)+".png")).wstring())&&renderer.EndFrame(false),"Before/after movement capture");
  }
  for(unsigned direction=0;direction<4;++direction)for(unsigned pace=0;pace<2;++pace){
    Walker walk;for(int frame=0;frame<51;++frame)walk.Update(1.f/60,pace?6.f:2.f,
      direction==0?1.f:direction==1?-1.f:0.f,direction==2?-1.f:direction==3?1.f:0.f);
    renderer.BeginFrame();renderer.SetCamera({1.7f,1.7f,3.5f},{0,1.f,0});
    renderer.DrawMesh(visual::Mesh::Box,{0,-.1f,0},{8,.2f,8},{.24f,.23f,.21f,1},visual::Material::Stone);
    DrawCharacter(renderer,{0,0},0,0,{.4f,.45f,.50f,1},0,0,outfit,walk.state.pose,1);
    Check(renderer.Capture((root/("direction-"+std::to_string(direction)+"-"+std::to_string(pace)+".png")).wstring())&&renderer.EndFrame(false),"Directional native gait capture");
  }
  Check(renderer.ValidateDebugMessages(),"Authored locomotion GPU diagnostics");
}
void CaptureWeapon(Renderer& renderer,const std::filesystem::path& root,bool staff) {
  for(bool heavy:{false,true}) {
    animation::AuthoredWeaponController controller;
    auto kit=CharacterOutfit::From(rpg::Inventory{},staff?rpg::ClassId::Mage:rpg::ClassId::Warrior);
    kit.helm=false;kit.shield=false;
    for(int frame=0;frame<42;++frame) {
      const float t=frame/30.f;controller.Update(1.f/30,t<combat::Duration(heavy)?t:-1,heavy,staff,true);
      animation::Sample sample;sample.authoredGait=true;sample.authoredEquipment=staff?playerclips::Equipment::Staff:playerclips::Equipment::Sword;
      sample.authoredStrike=controller.frame;sample.authoredStrikeWeight=controller.weight;sample.authoredStrikePhase=controller.phase;sample.authoredStrikeHeavy=heavy;
      renderer.BeginFrame();renderer.SetCamera({1.9f,1.5f,3.8f},{0,.95f,0});
      renderer.DrawMesh(visual::Mesh::Box,{0,-.1f,0},{8,.2f,8},{.24f,.23f,.21f,1},visual::Material::Stone);
      DrawCharacter(renderer,{0,0},0,0,{.4f,.45f,.50f,1},0,0,kit,sample,1);
      Check(renderer.Capture((root/(std::string(staff?"staff-":"sword-")+(heavy?"heavy-":"basic-")+std::to_string(frame)+".png")).wstring())&&renderer.EndFrame(false),"V2 weapon capture");
    }
  }
  Check(renderer.ValidateDebugMessages(),"Weapon capture GPU diagnostics");
}
// Fixed cameras and identical contact phases for comparing gear against the
// underlying rig. Use actual character and equipment passes, including shadows.
void CaptureFittings(Renderer& renderer,const std::filesystem::path& root) {
  for(unsigned variant=0;variant<4;++variant) {
    rpg::Appearance look;look.sex=(variant&1)?rpg::Sex::Female:rpg::Sex::Male;
    const auto id=variant==2?rpg::ClassId::Scout:variant==3?rpg::ClassId::Mage:rpg::ClassId::Warrior;
    auto kit=CharacterOutfit::From(rpg::Inventory{},id,look);
    kit.helm=kit.weapon=kit.tunic=kit.armor=kit.shoulders=kit.belt=kit.gloves=kit.trousers=kit.boots=true;
    kit.shield=variant<2;
    const ui::PreviewWeapon equipped(id);
    animation::AuthoredWeaponController controller;
    const auto capture=[&](std::string label,animation::Sample sample,float yaw,XMFLOAT3 eye,XMFLOAT3 target) {
      equipped.Apply(sample,controller,sample.authoredClock,true);
      Check(renderer.BeginFrame(),"Fitting frame");
      renderer.SetCamera(eye,target);
      renderer.DrawMesh(visual::Mesh::Box,{0,-.1f,0},{12,.2f,12},{.23f,.22f,.21f,1},visual::Material::Stone);
      DrawCharacter(renderer,{},0,yaw,{.4f,.45f,.5f,1},0,0,kit,sample,1);
      const auto path=root/(std::to_string(variant)+"-"+label+".png");
      Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Fitting capture");
    };
    capture("idle",{},.48f,{0,1.36f,2.45f},{0,.96f,0});
    capture("hand",{},1.28f,{0,1.31f,1.22f},{0,1.06f,0});
    capture("back",{},2.38f,{0,1.4f,1.45f},{0,1.22f,0});
    Walker walk;
    for(int frame=0;frame<96;++frame) {
      walk.Update(1.f/60,6,1,0);
      if(frame<60 || (variant && frame%9))continue;
      capture("run-"+std::to_string(frame),walk.state.pose,-1.04f,{0,1.15f,2.42f},{0,.94f,0});
      if(!variant && frame%6==0)capture("knee-"+std::to_string(frame),walk.state.pose,-.84f,{0,.62f,1.18f},{0,.5f,0});
    }
    for(int frame=0;frame<42;++frame) {
      const float t=frame/30.f;equipped.Advance(controller,1.f/30,t<combat::Duration(true)?t:-1,true,true,1,0);
      if(variant && frame%7)continue;
      animation::Sample sample;sample.authoredClock=t;
      capture("strike-"+std::to_string(frame),sample,-.56f,{0,1.34f,2.74f},{0,1.12f,0});
    }
  }
  Check(renderer.ValidateDebugMessages(),"Fitting diagnostics");
}
void MantleGeometryChecks() {
  const auto archive=atlas::Decode(atlas::EmbeddedBytes());
  for(bool female:{false,true}) {
    for(auto cut:{atlas::Cut::Warrior,atlas::Cut::Scout}) {
      const auto slot=atlas::Slot(cut,female,atlas::Piece::Yoke)-atlas::first;
      std::vector<XMFLOAT3> roots;
      for(unsigned lod=0;lod<2;++lod) {
        const auto& g=archive[slot+lod].mesh;
        const unsigned stride=lod?6:8;
        auto first=g.vertices.size();
        while(first && g.vertices[first-1].color.w==float(visual::Material::Fur))--first;
        const auto count=g.vertices.size()-first;
        Check(first && count && count%stride==0,"Unpaired mantle vertices");
        const auto indices=count/stride*(stride-2)*3;
        Check(indices<g.indices.size(),"Mantle backing lost its triangles");
        for(std::size_t i=0;i<indices;++i) {
          const auto id=g.indices[g.indices.size()-indices+i];
          Check(id>=first && (id-first)/stride==i/(3*(stride-2)),"Fur shares a vertex between locks");
        }
        for(std::size_t i=0;i<count/stride;++i) {
          const auto a=g.vertices[first+i*stride].position,b=g.vertices[first+i*stride+1].position;
          const XMFLOAT3 root{(a.x+b.x)*.5f,(a.y+b.y)*.5f,(a.z+b.z)*.5f};
          if(!lod)roots.push_back(root);
          else Check(i<roots.size() && Distance(roots[i],root)<.001f,"Pelt roots migrate on LOD switch");
        }
      }
    }
    for(unsigned lod=0;lod<2;++lod) {
      const auto part=classart::Part::ScoutBelt;
      const auto id=classart::Mesh(part,lod);
      const auto& fitted=femaleart::Garment(femaleart::GarmentMesh(id));
      const auto& g=female?fitted.mesh:classart::Collection()[unsigned(part)][lod];
      const auto& skin=female?fitted.influences:classart::GarmentInfluences(id);
      Check(skin.size()==g.vertices.size(),"Quiver skin length");
      // Compare actual case and shaft cross sections at the lip. In the
      // previous male kit these were separated by over 15 cm.
      XMFLOAT3 caseSum{},shaftSum{};
      unsigned rim=0,shafts=0;
      for(std::size_t j=0;j<g.vertices.size();++j) {
        const auto& v=g.vertices[j];const auto p=v.position;
        if(p.y<1.f)continue;
        Check(skin[j].bones[0]==1 && skin[j].weights.x>.9999f,"Quiver creases with arm or spine");
        if(p.y<1.445f || p.y>1.502f)continue;
        const bool wood=v.color.w==float(visual::Material::Wood);
        auto& sum=wood?shaftSum:caseSum;
        sum.x+=p.x;sum.z+=p.z;
        if(wood)++shafts;else ++rim;
      }
      Check(shafts && rim,"Arrow shafts or case missing at the mouth");
      Check(std::hypot(shaftSum.x/shafts-caseSum.x/rim,shaftSum.z/shafts-caseSum.z/rim)<.026f,
            "Arrow cluster outside the quiver");
    }
  }
}
// Record the hand, point and torso on the simulation clock so the same
// contact can be inspected even when comparing different capture rates.
void BrakingStrikeChecks() {
  const ui::PreviewWeapon weapon(rpg::ClassId::Warrior);
  // Change which boot is in the air as the player comes to a halt.
  for(int hz:{30,60,120,144})for(int entry:{0,11,12,15})for(bool heavy:{false,true}) {
    Walker walk;
    animation::AuthoredWeaponController controller;
    const float dt=1.f/hz;
    const int contact=int(std::round(hz*combat::Contact(heavy)));
    const bool longCatch=heavy && hz==120 && entry==15;
    float sweep[2]{};
    XMFLOAT3 rearPad{};
    for(int tick=-2*hz-entry*hz/30;tick<=(longCatch?60:contact);++tick) {
      const float age=dt*tick;
      walk.Advance(dt,5.6f*std::clamp((.18f-age)/.32f,0.f,1.f),1,0,true,playerclips::Equipment::Sword);
      auto& sample=walk.state.pose;
      weapon.Advance(controller,dt,age>=0?age:-1,heavy,true,1,0);
      weapon.Apply(sample,controller,sample.authoredClock,true);
      walk.feet.Update(dt,walk.position,0,true,true,sample);
      for(int side=0;side<2;++side)sweep[side]=std::max(sweep[side],sample.bootSweep[side]);
      if(tick==contact)
        Check(walk.feet.Planted(0)||walk.feet.Planted(1),"Braking sword strike landed with neither foot supporting the body");
      if(longCatch && tick>=contact) {
        const auto pose=BuildCharacterPose(0,0,false,sample);
        const float split=std::abs(pose.legs[0].end.z-pose.legs[1].end.z);
        Check(walk.feet.Planted(0)&&walk.feet.Planted(1),"Balanced catch started another step during follow-through");
        Check(split>.30f && split<.49f && std::abs(pose.footYaw[0])>.20f,"Rear boot lost its open brace");
        Check(std::min(sweep[0],sweep[1])>.12f,"Running heels no longer drive both folds of the cloak");
        const auto pad=pose.FootPoint(0,{0,-visual::Sole::ankle,.185f});
        if(tick==contact)rearPad=pad;
        if(tick==60) {
          const auto heel=pose.FootPoint(0,{0,-visual::Sole::ankle,-.115f});
          Check(heel.y>.034f && std::abs(pad.y)<.002f && std::abs(pose.footPitch[1])<.01f,
                "The rear heel did not roll up behind a grounded lead boot");
          Check(Distance(pad,rearPad)<.004f,"The rear toe slid as the sword carried through");
        }
      }
    }
  }
}
// A braking demo can mask the extra dip when the same attack is made
// while holding forward. Sample both fitted bodies at the two gameplay
// speeds, including the return to the running guard and a queued stroke.
void SprintLandingChecks() {
  constexpr float dt=1.f/120;
  Walker walk;
  walk.position.z=-10;
  walk.feet.Reset(walk.position,0);
  const ui::PreviewWeapon kit(rpg::ClassId::Warrior);
  animation::AuthoredWeaponController controller;
  CharacterPose last,prior;
  float ankleChange=0,kneeChange=0;
  float foldedHeight[2]{},rise[2]{};
  for(int tick=0;tick<300;++tick) {
    walk.Advance(dt,7,1,0,true,playerclips::Equipment::Sword);
    auto& sample=walk.state.pose;
    kit.Advance(controller,dt,-1,false,true,1,0);
    kit.Apply(sample,controller,sample.authoredClock,true);
    walk.feet.Update(dt,walk.position,0,true,true,sample);
    const auto pose=BuildCharacterPose(0,0,false,sample);
    if(tick>110)for(int i=0;i<2;++i) {
      const auto change=[](XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c) {
        return XMVectorGetX(XMVector3Length(XMLoadFloat3(&a)-2*XMLoadFloat3(&b)+XMLoadFloat3(&c)));
      };
      const auto& leg=pose.legs[i];
      // Heel recovery precedes extension. Raising the toes after the
      // knee has passed the chest would also give a good height maximum.
      if(leg.end.z<leg.root.z-.16f)foldedHeight[i]=std::max(foldedHeight[i],leg.end.y);
      rise[i]=std::max(rise[i],leg.joint.y);
      ankleChange=std::max(ankleChange,change(leg.end,last.legs[i].end,prior.legs[i].end));
      kneeChange=std::max(kneeChange,change(leg.joint,last.legs[i].joint,prior.legs[i].joint));
    }
    prior=last;last=pose;
  }
  for(int i=0;i<2;++i)
    Check(foldedHeight[i]>.49f && rise[i]>.63f,"Sprint lost its trailing calf fold or forward knee drive");
  Check(ankleChange<.024f && kneeChange<.016f,"Heel or knee snapped into a sprint plant at 120 Hz");
}
void MovingStrideChecks() {
  const ui::PreviewWeapon weapon(rpg::ClassId::Warrior);
  using Body=visual::BodyModel;
  for(auto model:{Body::Male,Body::Female})for(float speed:{4.f,7.f})for(bool shield:{false,true}) {
    animation::StageFootPlacement feet;
    animation::AuthoredWeaponController controller;
    Walker walk;
    feet.Reset({},0,model);
    constexpr float dt=1.f/60;
    CharacterPose last,prior;
    float hip=0,knee=0,carry=0,windup=0,hit=0,highElbow=0,elbowSpeed=0;
    for(int tick=-120;tick<120;++tick) {
      const int start=shield && tick>=33?33:0;
      const bool heavy=!shield || start>0;
      const float time=dt*(tick-start);
      walk.Advance(dt,speed,1,0,true,playerclips::Equipment::Sword);
      auto& s=walk.state.pose;
      weapon.Advance(controller,dt,time>=0&&time<combat::Duration(heavy)?time:-1,heavy,true,1,0);
      weapon.Apply(s,controller,s.authoredClock,true);
      feet.Update(dt,walk.position,0,true,true,s,model,true,shield);
      const auto p=BuildCharacterPose(0,0,shield,s,rpg::WeaponForm::Blade,model);
      if(tick>=-60) {
        const auto change=[](XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c) {
          return XMVectorGetX(XMVector3Length(XMLoadFloat3(&a)-2*XMLoadFloat3(&b)+XMLoadFloat3(&c)));
        };
        hip=std::max(hip,std::abs(p.bodyLift-2*last.bodyLift+prior.bodyLift));
        for(int i=0;i<2;++i) {
          knee=std::max(knee,change(p.legs[i].joint,last.legs[i].joint,prior.legs[i].joint));
          elbowSpeed=std::max(elbowSpeed,Distance(p.arms[i].joint,last.arms[i].joint)/dt);
          const auto& local=s.yoke.ankles[i];
          const auto turn=XMMatrixRotationRollPitchYaw(p.upperPitch+.068f,p.upperYaw,p.upperRoll);
          const auto pin=s.yoke.pin;
          XMFLOAT3 ankle;
          XMStoreFloat3(&ankle,XMVectorSet(pin.x,pin.y,pin.z,1)+
            XMVector3TransformNormal(XMVectorSet(local.x,local.y,local.z,0),turn));
          Check(s.yoke.shinTrack&&Distance(ankle,p.legs[i].end)<.001f,"Shin contact left its boot pivot");
        }
        if(tick<0)carry=std::max(carry,change(p.arms[1].end,last.arms[1].end,prior.arms[1].end));
        if(heavy && time>=0) {
          const float velocity=Distance(p.WeaponPoint(.96f),last.WeaponPoint(.96f))/dt;
          if(time<.15f)windup=std::max(windup,velocity);
          if(time>.20f && time<.34f)hit=std::max(hit,velocity);
          if(time>.53f && time<.83f)highElbow=std::max(highElbow,p.arms[1].joint.y-p.arms[1].end.y);
        }
      }
      prior=last;last=p;
    }
    std::cout<<"Running load "<<speed<<" m/s, shield "<<shield<<" model "<<int(model)
             <<", hip / knee / wrist change "<<hip<<" / "<<knee<<" / "<<carry
             <<", elbow speed "<<elbowSpeed<<", wind-up / cut "<<windup<<" / "<<hit<<"\n";
    Check(hip<(speed==4?.013f:.026f),"Running strike interrupted the support cycle");
    Check(carry<(speed==4?.016f:.029f),"Running guard followed a hip snap");
    Check(knee<(speed==4?.063f:.098f),"The trailing leg snapped through a straight knee");
    Check(elbowSpeed<12.f,"Elbow flipped across the wrist during a running strike");
    Check(hit>14.f&&windup<.92f*hit,"Sword picked up faster than the moving cut");
    Check(highElbow<.16f,"The returning elbow remained above the hilt");
  }
}
void RunningEntryChecks() {
  // Run through a complete stride and brake on a raised carry. Sampling
  // the actual attachment catches a dip even if wrist speed is plausible.
  const ui::PreviewWeapon weapon(rpg::ClassId::Warrior);
  constexpr float dt=1.f/120;
  for(bool heavy:{false,true}) {
    Walker walk;
    animation::AuthoredWeaponController controller;
    float lowest[2]={1,1},rebound=0,initial=0,dip=0;
    int samples[2]{};
    for(int f=-300;f<=16;++f) {
      const float t=f*dt;
      walk.Advance(dt,5.6f*std::clamp((.18f-t)/.32f,0.f,1.f),1,0,true,playerclips::Equipment::Sword);
      auto& s=walk.state.pose;
      weapon.Advance(controller,dt,f<0?-1.f:t,heavy,true,1,0);
      weapon.Apply(s,controller,s.authoredClock,true);
      walk.feet.Update(dt,walk.position,0,true,true,s);
      if(f< -144)continue;
      const auto p=BuildCharacterPose(0,0,false,s);
      if(f< -36)for(int k=0;k<2;++k) {
        const float a=s.authoredPhase+.5f*k;
        const float q=a-std::floor(a);
        if(q>.62f && q<.94f) {
          ++samples[k];
          const float y=p.legs[k].end.y;
          lowest[k]=std::min(lowest[k],y);
          rebound=std::max(rebound,y-lowest[k]);
        } else lowest[k]=1.f;
      }
      const float tip=p.WeaponPoint(.96f).y;
      if(f==0)initial=tip;
      if(f>0)dip=std::max(dip,initial-tip);
    }
    Check(samples[0]>18 && samples[1]>18 && rebound<.009f,"Boot rose a second time before landing");
    Check(initial>1.35f && dip<.16f,"Running sword dropped through the standing guard on entry");
  }
}
void StrideChecks(Renderer* capture=nullptr,const std::filesystem::path& root={}) {
  const auto id=rpg::ClassId::Warrior;
  auto kit=CharacterOutfit::From(rpg::Inventory{},id);
  kit.weapon=kit.armor=kit.shoulders=kit.gloves=kit.cloak=kit.tunic=kit.belt=kit.trousers=kit.boots=true;
  kit.helm=kit.shield=false;
  const ui::PreviewWeapon weapon(id);
  constexpr float dt=1.f/120;
  std::ofstream log;
  if(capture) {
    log.open(root/"stride.csv");
    Check(bool(log),"Stride trace file");
    log<<"heavy,t,phase,yaw,pitch,roll,shift,hip,gripX,gripY,gripZ,tipX,tipY,tipZ,heelL,heelR,mid,hem,edgeL,edgeR\n";
  }
  for(bool heavy:{false,true}) {
    Walker walk;
    animation::AuthoredWeaponController controller;
    XMFLOAT3 lastGrip{},lastTip{};
    float gripSpeed=0,tipSpeed=0,split=0;
    float rear=0,front=0,liftPeak=0,cutPeak=0,followSpeed=0;
    float shieldRear=1,shieldFront=-1;
    float impactReach=0,returnReach=1,liftReach=1;
    float cross=0,arms=0,legs=0,previousLift=0,previousRise=0,hipJolt=0;
    std::array<XMFLOAT3,2> lastKnee{},priorKnee{};
    float heelZ[2]{},lowestAfterHit=1,recovered=-1;
    bool onGround[2]{};
    int contacts=0;
    for(int f=-252;f<=180;++f) {
      const float age=f*dt;
      const float speed=heavy?5.6f*std::clamp((.18f-age)/.32f,0.f,1.f):0;
      walk.Advance(dt,speed,1,0,true,playerclips::Equipment::Sword);
      auto& sample=walk.state.pose;
      weapon.Advance(controller,dt,age>=0 && age<combat::Duration(heavy)?age:-1,heavy,true,1,0);
      weapon.Apply(sample,controller,sample.authoredClock,true);
      walk.feet.Update(dt,walk.position,0,true,true,sample);
      if(f< -120)continue;
      const auto p=BuildCharacterPose(0,0,false,sample);
      const auto a=p.WeaponPoint(0),b=p.WeaponPoint(.96f);
      if(heavy && age<-.22f)
        Check(p.arms[1].root.y-p.arms[1].joint.y>.115f,"Loaded running elbow rose above its carrying arc");
      const auto collar=p.UpperPoint({0,1.49f,-.117f});
      const auto& pin=sample.yoke.pin;
      Check(sample.yoke.active && Distance(collar,{pin.x,pin.y,pin.z})<.002f,
            "Cloth is following the source clip instead of the fitted collar");
      Check(sample.yoke.heelTrack,"The final boot positions never reached the cloth solver");
      for(int side=0;side<2;++side) {
        const auto h=sample.yoke.heels[side];
        const auto back=XMMatrixRotationRollPitchYaw(p.upperPitch+.068f,p.upperYaw,p.upperRoll);
        XMFLOAT3 contact;
        XMStoreFloat3(&contact,XMLoadFloat3(&collar)+XMVector3TransformNormal(XMVectorSet(h.x,h.y,h.z,0),back));
        Check(Distance(contact,p.FootPoint(side,{0,-.102f,-.060f}))<.017f,
              "Boot pressure was not measured in the fitted collar frame");
        const auto elbow=sample.yoke.elbows[side];
        XMStoreFloat3(&contact,XMLoadFloat3(&collar)+XMVector3TransformNormal(
          XMVectorSet(elbow.x,elbow.y,elbow.z,0),back));
        Check(sample.yoke.armTrack && Distance(contact,p.arms[side].joint)<.017f,
              "The cloak was loaded by an elbow outside the fitted collar frame");
        const auto wrist=sample.yoke.wrists[side];
        XMStoreFloat3(&contact,XMLoadFloat3(&collar)+XMVector3TransformNormal(
          XMVectorSet(wrist.x,wrist.y,wrist.z,0),back));
        Check(sample.yoke.forearmTrack && Distance(contact,p.arms[side].end)<.017f,
              "The cloak lost the bracer on a loaded arm");
        const auto knee=sample.yoke.knees[side];
        XMStoreFloat3(&contact,XMLoadFloat3(&collar)+XMVector3TransformNormal(
          XMVectorSet(knee.x,knee.y,knee.z,0),back));
        Check(sample.yoke.thighTrack && Distance(contact,p.legs[side].joint)<.017f,
              "Knee contact was not measured in the fitted collar frame");
      }
      if(heavy) {
        const float after=age-combat::Contact(true);
        if(after>.025f && after<.13f)lowestAfterHit=std::min(lowestAfterHit,p.bodyLift);
        if(after>.29f && after<.39f)recovered=std::max(recovered,p.bodyLift);
      }
      const float left=p.mantle.edges[0].back().z,right=p.mantle.edges[1].back().z;
      if(heavy && age<-.2f){
        // One complete 5.6 m/s cycle. Compare signed separations rather
        // than absolute reach, which includes the forward sword carry.
        if(f< -30) {
          const auto forearm=XMVector3Normalize(XMLoadFloat3(&p.arms[1].end)-XMLoadFloat3(&p.arms[1].joint));
          Check(XMVectorGetX(XMVector3Dot(forearm,XMLoadFloat3(&p.weaponRight)))>.84f,
                "Warrior performance rolled the running hand back over the pommel");
          const float arm=p.arms[1].end.z-p.arms[0].end.z;
          const float leg=p.legs[0].end.z-p.legs[1].end.z;
          arms+=arm*arm;legs+=leg*leg;cross+=arm*leg;
          const float rise=p.bodyLift-previousLift;
          for(int side=0;side<2;++side) {
            const auto knee=p.legs[side].joint;
            const float heel=walk.position.z+p.FootPoint(side,{0,-.17f,-.115f}).z;
            const bool planted=walk.feet.Planted(side);
            if(f> -120 && planted && !onGround[side]) {
              Check(std::abs(heel-heelZ[side])<.004f,"Heel still advancing into the support phase");
              ++contacts;
            }
            onGround[side]=planted;heelZ[side]=heel;
            if(f> -119) {
              const auto curve=XMLoadFloat3(&knee)-2*XMLoadFloat3(&lastKnee[side])+XMLoadFloat3(&priorKnee[side]);
              Check(XMVectorGetX(XMVector3Length(curve))<.016f,
                    "Knee accelerated too sharply through toe-off or recovery at 120 Hz");
            }
            priorKnee[side]=lastKnee[side];lastKnee[side]=knee;
          }
          if(f> -119)hipJolt=std::max(hipJolt,std::abs(rise-previousRise));
          previousLift=p.bodyLift;previousRise=rise;
        }
        const float reach=p.arms[0].end.z-p.legs[0].root.z;
        rear=std::min(rear,reach);front=std::max(front,reach);
        const auto guard=BuildCharacterPose(0,0,true,sample);
        const auto grip=BuildHandPose(guard,0,true,true,0).Point({0,0,0});
        const float plate=grip.z-guard.arms[0].root.z;
        shieldRear=std::min(shieldRear,plate);shieldFront=std::max(shieldFront,plate);
      }
      if(age>=0 && age<.63f){
        gripSpeed=std::max(gripSpeed,Distance(lastGrip,a)/dt);
        const float speedAtPoint=Distance(lastTip,b)/dt;
        tipSpeed=std::max(tipSpeed,speedAtPoint);
        const float impact=combat::Contact(heavy);
        const float reach=Distance(p.arms[1].root,p.arms[1].end);
        if(age>impact*.45f && age<impact*.75f)liftReach=std::min(liftReach,reach);
        if(std::abs(age-impact)<=dt)impactReach=std::max(impactReach,reach);
        if(f==int(std::round(impact/dt))) {
          // Sample the effective cutting point, not just the tip or the
          // weapon quaternion. X cuts, Z is the normal to the blade face.
          const auto edge=XMLoadFloat3(&p.weaponRight);
          const auto flat=XMVector3Cross(edge,XMLoadFloat3(&p.weaponDirection));
          const auto travel=XMVectorLerp(XMLoadFloat3(&a)-XMLoadFloat3(&lastGrip),
            XMLoadFloat3(&b)-XMLoadFloat3(&lastTip),.8f);
          const float cutting=XMVectorGetX(XMVector3Dot(travel,edge));
          Check(cutting>.05f && std::abs(XMVectorGetX(XMVector3Dot(travel,flat)))<.24f*cutting,
                "The sword struck with the flat or back of the blade");
        }
        if(age>impact+.18f && age<impact+.32f)returnReach=std::min(returnReach,reach);
        // First complete sample interval after contact. The old independent
        // recovery clock discarded most of the blade speed in one tick.
        if(f==int(std::ceil(impact/dt))+1)followSpeed=speedAtPoint;
        if(age<impact*.5f)liftPeak=std::max(liftPeak,speedAtPoint);
        else if(age<impact+.025f)cutPeak=std::max(cutPeak,speedAtPoint);
        split=std::max(split,std::abs(left-right));
      }
      lastGrip=a;lastTip=b;
      if(heavy && f==36)
        Check(std::max(p.legs[0].end.y,p.legs[1].end.y)<.205f,"Trailing foot still high at the overhead contact");
      if(age>=.30f && age<=.56f)for(int i=0;i<2;++i)if(walk.feet.Planted(i)) {
        const auto& end=p.legs[i].end;
        const auto& anchor=sample.feet[i];
        Check(Distance(end,{anchor.x,anchor.y,anchor.z})<.005f,"Sword follow-through moved a planted boot");
      }
      if(!capture)continue;
      auto& renderer=*capture;
      log<<heavy<<','<<age<<','<<sample.authoredPhase<<','<<p.upperYaw<<','<<p.upperPitch<<','<<p.upperRoll<<','
         <<p.bodyShift<<','<<p.bodyLift<<','<<a.x<<','<<a.y<<','<<a.z<<','<<b.x<<','<<b.y<<','<<b.z<<','
         <<p.legs[0].end.y<<','<<p.legs[1].end.y<<','<<p.mantle.midBack<<','<<p.mantle.hemBack<<','<<left<<','<<right<<'\n';
      if(f%2 || (!heavy && (f< -6 || f>78)))continue;
      const auto shot=[&](const std::string& tag,float yaw,float depth,float height=1.035f) {
        Check(renderer.BeginFrame(),"Stride frame");
        renderer.SetCamera({0,height+.025f,depth},{0,height,0});
        renderer.DrawMesh(visual::Mesh::Box,{0,-.1f,0},{12,.2f,12},{.22f,.20f,.18f,1},visual::Material::Stone);
        DrawCharacter(renderer,{},0,yaw,{.4f,.45f,.5f,1},0,0,kit,sample,1);
        auto file=root/(tag+"-"+std::to_string(f+120)+".png");
        Check(renderer.Capture(file.wstring()) && renderer.EndFrame(false),"Stride capture");
      };
      if(heavy)shot("stride",2.27f,2.67f);
      if(!heavy || (f>=-12 && f<=92))shot(heavy?"power":"cut",-.91f,2.92f);
      if(heavy && f%12==0)shot("train",3.09f,2.16f);
      if(heavy && f>=-12 && f<=108)shot("arc",-1.27f,3.92f,1.37f);
    }
    Check(gripSpeed<(heavy?13.f:17.f) && tipSpeed<(heavy?38.f:48.f),"Sword carry snaps during lift or contact");
    std::cout<<(heavy?"Overhead":"Short cut")<<" tip speed in lift / cut: "<<liftPeak<<" / "<<cutPeak<<" m/s\n";
    Check(liftPeak<.9f*cutPeak,"Sword lifts as fast as the committed strike");
    if(heavy) {
      const float opposition=cross/std::max(.0001f,std::sqrt(arms*legs));
      std::cout<<"Running arm/leg opposition "<<opposition<<", maximum change in hip rise "<<hipJolt<<" m\n";
      Check(opposition>.40f,"Sprint pumps the hand forward with the same leg");
      Check(hipJolt<.014f,"Trailing foot jerked the pelvis at toe-off");
      Check(contacts>=1,"Missing sprint touchdown");
      Check(recovered-lowestAfterHit>.029f,"Hips parked over the front foot after the heavy cut");
    }
    Check(followSpeed>.39f*cutPeak,"Sword stopped abruptly on the contact marker");
    Check(impactReach>.524f && liftReach<impactReach-.028f && returnReach<impactReach-.028f,
          "Sword elbow stayed locked during lift or recovery");
    if(heavy)Check(shieldFront-shieldRear>.065f && shieldFront-shieldRear<.22f,
                   "The running shield is either frozen or swinging like the empty hand");
    Check(split>.038f,"Cloak corners ignored the swing of the equipped hero");
    if(heavy)Check(rear<-.10f && front>.32f,"The free arm never passes the hip during a run");
  }
  if(capture)Check(capture->ValidateDebugMessages(),"Stride graphics diagnostics");
}
void CaptureMantles(Renderer& renderer,const std::filesystem::path& root) {
  constexpr rpg::ClassId ids[]={rpg::ClassId::Warrior,rpg::ClassId::Scout,rpg::ClassId::Mage,rpg::ClassId::Priest};
  for(unsigned variant=0;variant<8;++variant) {
    rpg::Appearance look;look.sex=variant>=4?rpg::Sex::Female:rpg::Sex::Male;
    const auto id=ids[variant%4];
    auto kit=CharacterOutfit::From(rpg::Inventory{},id,look);
    kit.weapon=kit.armor=kit.shoulders=kit.gloves=kit.cloak=kit.tunic=kit.belt=kit.trousers=kit.boots=true;
    kit.helm=kit.shield=false;
    const ui::PreviewWeapon weapon(id);
    animation::AuthoredWeaponController controller;
    Walker walk;
    animation::Sample rest;
    weapon.Apply(rest,controller,0,true);
    const auto capture=[&](std::string label,float yaw,float h,float depth,const animation::Sample& sample) {
      const float fit=visual::ModelScale(kit.model);
      Check(renderer.BeginFrame(),"Mantle frame");
      renderer.SetCamera({0,(h+.10f)*fit,depth*fit},{0,h*fit,0});
      renderer.DrawMesh(visual::Mesh::Box,{0,-.1f,0},{12,.2f,12},{.22f,.20f,.18f,1},visual::Material::Stone);
      DrawCharacter(renderer,{},0,yaw,{.4f,.45f,.5f,1},0,0,kit,sample,1);
      const auto path=root/(std::to_string(variant)+"-"+label+".png");
      Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Mantle capture");
    };
    capture("front",-.22f,1.35f,.97f,rest);
    capture("profile",1.17f,1.32f,.93f,rest);
    capture("rear",2.87f,1.28f,1.09f,rest);
    capture("mantle",3.02f,1.085f,1.69f,rest);
    capture("distance",-.38f,.97f,9.f,rest);
    capture("waist",.41f,.94f,.98f,rest);
    kit.cloak=false;capture("open",-.32f,1.35f,.98f,rest);kit.cloak=true;
    if(id==rpg::ClassId::Scout) {
      kit.cloak=false;capture("saddle",2.74f,1.27f,1.39f,rest);kit.cloak=true;
      capture("quiver",2.80f,1.34f,1.22f,rest);
      for(int f=0;f<52;++f) {
        walk.Update(1.f/30,f<20?5.f:0,1,0,true,playerclips::Equipment::Bow);
        auto& sample=walk.state.pose;
        const float t=(f-20)/30.f;
        weapon.Advance(controller,1.f/30,t>=0 && t<combat::Duration(false)?t:-1,false,true,1,0);
        weapon.Apply(sample,controller,sample.authoredClock,true);
        if(f%5==0)capture("draw-"+std::to_string(f),1.98f,1.15f,1.85f,sample);
      }
    }
    if(variant!=0 && variant!=4)continue;
    for(int f=0;f<114;++f) {
      const float age=(f-42)/30.f;
      const float pace=f<41?5.6f:f<50?5.6f*(50-f)/9.f:0;
      walk.Update(1.f/30,pace,1,0,true,playerclips::Equipment::Sword);
      auto& sample=walk.state.pose;
      weapon.Advance(controller,1.f/30,age>=0 && age<combat::Duration(true)?age:-1,true,true,1,0);
      weapon.Apply(sample,controller,sample.authoredClock,true);
      if(f<18 || (variant && f%7))continue;
      capture("move-"+std::to_string(f),2.24f,1.05f,2.25f,sample);
      if(f%9==0)capture("lift-"+std::to_string(f),-.76f,1.29f,1.24f,sample);
    }
  }
  Check(renderer.ValidateDebugMessages(),"Mantle graphics diagnostics");
}
enum class CaptureSet { All, Gait, Sword, Staff, Fittings, Mantles, Stride };
void Captures(CaptureSet set=CaptureSet::All) {
  const auto root=std::filesystem::current_path()/"authored-locomotion-check";std::filesystem::create_directories(root);
  Win32Window window;Check(window.Create(GetModuleHandleW(nullptr),1280,720,L"Authored locomotion comparison",false),"Hidden comparison window");
  Renderer renderer;Check(renderer.Initialize(window.GetHandle(),1280,720),"Comparison renderer");
  if(set==CaptureSet::All || set==CaptureSet::Gait)CaptureGaits(renderer,root);
  if(set==CaptureSet::All || set==CaptureSet::Sword)CaptureWeapon(renderer,root,false);
  if(set==CaptureSet::All || set==CaptureSet::Staff)CaptureWeapon(renderer,root,true);
  if(set==CaptureSet::Fittings)CaptureFittings(renderer,root);
  if(set==CaptureSet::Mantles)CaptureMantles(renderer,root);
  if(set==CaptureSet::Stride)StrideChecks(&renderer,root);
}
}
int main(int argc,char** argv){try{
  if(argc==2&&std::string_view(argv[1])=="--grounded-only") {LibraryChecks();GroundedMotionChecks();return 0;}
  if(argc==2&&std::string_view(argv[1])=="--weapons-only") {WeaponMotionChecks();std::cout<<"PASS: v2 weapon motion\n";return 0;}
  if(argc==2) {
    const std::string_view mode=argv[1];
    if(mode=="--fittings-only") {FittingChecks();return 0;}
    if(mode=="--capture-only") {Captures();return 0;}
    if(mode=="--capture-gait") {Captures(CaptureSet::Gait);return 0;}
    if(mode=="--capture-sword") {Captures(CaptureSet::Sword);return 0;}
    if(mode=="--capture-staff") {Captures(CaptureSet::Staff);return 0;}
    if(mode=="--capture-fittings") {Captures(CaptureSet::Fittings);return 0;}
    if(mode=="--capture-mantles") {MantleGeometryChecks();Captures(CaptureSet::Mantles);return 0;}
    if(mode=="--capture-stride") {Captures(CaptureSet::Stride);return 0;}
  }
  if(argc==2&&std::string_view(argv[1])=="--flight-only") {LibraryChecks();EquippedFlightChecks();return 0;}
  if(argc==2&&std::string_view(argv[1])=="--bow-only") {LibraryChecks();BowMotionChecks();WeaponCarryChecks();EquippedFlightChecks();std::cout<<"PASS: archery draw, release, carry and flight\n";return 0;}
  LibraryChecks();GroundedMotionChecks();RelaxedStanceChecks();NaturalGaitChecks();AuthoredLegChecks();CuttingGripChecks();HeelAcceptanceChecks();ContinuousCycleChecks();LateralClearanceChecks();RecoveryTimingChecks();FlightClockChecks();ContactsAndTransitions();WeaponMotionChecks();LoadedArmRunningChecks();BowMotionChecks();WeaponCarryChecks();EquippedFlightChecks();
  FittingChecks();MantleGeometryChecks();BrakingStrikeChecks();RunningEntryChecks();SprintLandingChecks();MovingStrideChecks();StrideChecks();
  if(!(argc==2&&std::string_view(argv[1])=="--motion-only"))Captures();
  std::cout<<"PASS: imported gait loops, directional weapon carry, equipped jumps, combat guards, contacts, transition continuity, gameplay isolation and native comparison\n";}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
