#include "game/Game.h"
#include "engine/Audio.h"
#include "game/AuthoredLocomotion.h"
#include "tests/DashFixture.h"
#include "game/CharacterPose.h"
#include "game/CharacterView.h"
#include "engine/Renderer.h"
#include "platform/Win32Window.h"
#include <cstdlib>
#include <iostream>
#include <limits>

namespace {
using namespace DirectX;
void Require(bool ok,const char* message) { if (!ok) { std::cerr<<"FAIL: "<<message<<'\n'; std::exit(1); } }
float Distance(XMFLOAT3 a,XMFLOAT3 b) { return XMVectorGetX(XMVector3Length(XMLoadFloat3(&a)-XMLoadFloat3(&b))); }
XMFLOAT3 World(XMFLOAT3 p,rpg::Vec2 root,float yaw) {
  return {root.x+std::cos(yaw)*p.x+std::sin(yaw)*p.z,p.y,root.z-std::sin(yaw)*p.x+std::cos(yaw)*p.z};
}
void Geometry(const CharacterPose& pose) {
  for (const auto& leg : pose.legs) {
    Require(std::isfinite(leg.end.x) && std::isfinite(leg.end.y) && std::isfinite(leg.end.z),"Finite ankle targets");
    Require(leg.end.y>=.1699f,"Boots must not penetrate the flat floor");
    Require(std::abs(Distance(leg.root,leg.joint)-CharacterPose::thigh)<.0001f &&
      std::abs(Distance(leg.joint,leg.end)-CharacterPose::shin)<.0001f,"Foot placement must preserve limb lengths");
  }
  Require(pose.WeaponPoint(.96f).y>.03f,"Pelvis compensation must keep the resting sword above ground");
}
void Traverse() {
  // The fall line here runs along +X. Move in both directions and across
  // the grade, measuring the sole after the final rig scale and actor yaw.
  for(auto model:{visual::BodyModel::Male,visual::BodyModel::Female}) {
    const float scale=visual::ModelScale(model),toe=scale<1?.172f:.185f,heel=scale<1?-.107f:-.115f;
    float worstSlip=0,deepest=0,stroke=0,highest=0;
    int plants=0;
    float riseDrop=0,fallDrop=0;
    for(int hz:{30,60,144})for(float yaw:{-XM_PIDIV2,0.f,XM_PIDIV2}) {
      const float s=std::sin(yaw),c=std::cos(yaw);
      rpg::Vec2 root{-38.5f-1.5f*s,24.7f-1.5f*c};
      animation::FootPlacement controller;controller.Reset(root,yaw,model);
      animation::State state;std::array<XMFLOAT3,2> last{};int support[2]={};
      int strikes=0;
      for(int frame=0;frame<hz*3;++frame) {
        const float dt=1.f/hz,speed=frame<2*hz?1.4f:0;
        root.x+=speed*s*dt;root.z+=speed*c*dt;
        state.Update(dt,0,0,speed*dt,true,0);
        state.locomotion.Update(dt,speed*dt,1,0,0,true,0,0,true);
        animation::ApplyAuthoredLocomotion(state,dt);
        const bool left=controller.Planted(0),right=controller.Planted(1);
        const auto footfall=controller.Update(dt,root,yaw,true,true,state.pose,model);
        const bool landed=(!left && controller.Planted(0)) || (!right && controller.Planted(1));
        Require(bool(footfall)==landed,"Uncommitted or missing footfall");
        if(landed)++strikes;
        const auto pose=BuildCharacterPose(0,0,false,state.pose,rpg::WeaponForm::Blade,model);
        if(frame>=hz/2 && frame<hz*2) {
          if(yaw<0)riseDrop=std::max(riseDrop,-pose.bodyLift);
          if(yaw>0)fallDrop=std::max(fallDrop,-pose.bodyLift);
        }
        for(int i=0;i<2;++i) {
          const auto probe=[&](float x,float z) {
            auto point=pose.FootPoint(i,{x,-.17f,z});
            auto result=World({point.x*scale,point.y*scale,point.z*scale},root,yaw);
            result.y+=rpg::WorldMap::Height(root);return result;
          };
          if(!(i?right:left) && controller.Planted(i)) {
            const auto pad=probe(0,pose.footPitch[i]<0?heel:.09f);
            const auto point=*footfall;
            Require(std::hypot(point.x-pad.x,point.z-pad.z)<.002f,"Step cue is not under the loaded boot");
          }
          stroke=std::max(stroke,pose.soles[i].flex);
          const int pivot=!controller.Planted(i)?0:pose.footPitch[i]<0?-1:1;
          const auto point=probe(0,pivot<0?heel:toe);
          if(pivot && pivot==support[i]){
            ++plants;worstSlip=std::max(worstSlip,Distance(point,last[i]));
          }
          support[i]=pivot;last[i]=point;
          if(pivot)highest=std::max(highest,point.y-rpg::WorldMap::Height({point.x,point.z}));
          for(float z:{heel,0.f,.09f,.14f,toe})for(float x:{-.05f,.05f}) {
            const auto q=probe(x,z);
            deepest=std::min(deepest,q.y-rpg::WorldMap::Height({q.x,q.z}));
          }
        }
      }
      Require(strikes>=3 && strikes<=9,"Unexpected physical step count on the slope");
      Require(controller.Planted(0)&&controller.Planted(1),"Highland stop failed to settle");
      for(auto sole:state.pose.soles)Require(sole.flex<.0001f,"Toe remained folded after settling");
      const auto airborne=controller.Update(.016f,root,yaw,false,true,state.pose,model);
      Require(!state.pose.feetActive && !airborne,"Airborne actor retained a foot contact");
      controller.Update(.016f,root,yaw,true,true,state.pose,model,false);
      for(auto sole:state.pose.soles)Require(sole.flex==0,"Barefoot landing kept a boot bend");
    }
    std::cout<<"Slope scale "<<scale<<" contacts "<<plants<<" slip "<<worstSlip<<" clearance "
             <<deepest<<" to "<<highest<<" uphill/downhill compression "<<riseDrop<<"/"<<fallDrop
             <<" peak toe bend "<<stroke<<'\n';
    Require(riseDrop<.16f && fallDrop<.13f,"Stride reached too far downhill and dragged the pelvis into a crouch");
    Require(plants>500 && stroke>.30f,"Missing loaded contacts or toe articulation");
    Require(worstSlip<.002f && highest<.002f,"A supporting heel or toe drifted on the slope");
    Require(deepest>-.003f,"A toe or sidewall entered the highland surface");
  }
}
void CrossPlatform() {
  using namespace rpg;
  const auto map=std::make_unique<WorldMap>();
  for(auto model:{visual::BodyModel::Male,visual::BodyModel::Female}) {
    const float scale=visual::ModelScale(model),tip=scale<1?.172f:.185f,heel=scale<1?-.107f:-.115f;
    float penetration=0,clearance=0;
    int rampSupports=0;
    for(int hz:{30,60,144})for(float yaw:{XM_PIDIV2,-XM_PIDIV2,0.f,XM_PI}) {
      const float dt=1.f/hz,s=std::sin(yaw),c=std::cos(yaw);
      Vec2 p{platform::x-3.5f*s,platform::z-3.5f*c};
      animation::State state;
      animation::FootPlacement feet;feet.Reset(p,yaw,model);
      int transitions=0;
      bool wood=false;
      for(int frame=0;frame<4*hz;++frame) {
        const float stride=1.75f*dt;
        p.x+=s*stride;p.z+=c*stride;
        state.Update(dt,0,0,stride,true,0);
        state.locomotion.Update(dt,stride,1,0,0,true,0,0,true);
        animation::ApplyAuthoredLocomotion(state,dt);
        if(const auto contact=feet.Update(dt,p,yaw,true,true,state.pose,model)) {
          const bool onBoard=sound::GroundCue(*map,*contact)==sound::Cue::StepWood;
          const bool lifted=WorldMap::Height(*contact)>terrain::Height(contact->x,contact->z);
          Require(onBoard==lifted,"Step sound disagrees with the raised surface");
          transitions+=onBoard!=wood;wood=onBoard;
        }
        const auto pose=BuildCharacterPose(0,0,false,state.pose,WeaponForm::Blade,model);
        for(int i=0;i<2;++i) {
          float nearest=100;
          for(float z:{heel,-.044f,0.f,.038f,.09f,.113f,.14f,tip})for(float x:{-.05f,0.f,.05f}) {
            const auto v=pose.FootPoint(i,{x,-.17f,z});
            const auto q=World({scale*v.x,scale*v.y,scale*v.z},p,yaw);
            const float gap=WorldMap::Height(p)+q.y-WorldMap::Height({q.x,q.z});
            nearest=std::min(nearest,gap);
          }
          penetration=std::min(penetration,nearest);
          if(feet.Planted(i) && platform::Inset(p.x,p.z)>-.4f && platform::Inset(p.x,p.z)<platform::run+.4f) {
            ++rampSupports;
            clearance=std::max(clearance,nearest);
          }
        }
      }
      Require(transitions==2 && !wood,"Expected one entry to wood and one exit across the platform");
    }
    std::cout<<"Ramp scale "<<scale<<" supports "<<rampSupports<<" minimum "<<penetration<<" maximum "<<clearance<<'\n';
    Require(rampSupports>500 && penetration>-.005f && clearance<.006f,"Boot lost contact crossing a ramp edge");
  }
}
void JogTransitions() {
  // At intermediate speed the walk/run blend used to release the foot in
  // the same tick that it landed. Test the cross-slope path in the review.
  for(auto model:{visual::BodyModel::Female,visual::BodyModel::Male})
    for(float speed:{2.8f,3.55f,4.2f})for(int hz:{30,120,144}) {
      animation::FootPlacement controller;
      rpg::Vec2 root{-39.8f,34.5f};controller.Reset(root,0,model);
      animation::State state;
      const float dt=1.f/hz;
      int previous=-1,contacts=0;
      for(int frame=-hz/2;frame<2*hz;++frame) {
        root.z+=dt*speed;
        state.Update(dt,0,0,speed*dt,true,0);
        state.locomotion.Update(dt,speed*dt,1,0,0,true,0,0,true);
        animation::ApplyAuthoredLocomotion(state,dt);
        const bool left=controller.Planted(0);
        const auto contact=controller.Update(dt,root,0,true,true,state.pose,model);
        if(frame<0 || !contact)continue;
        const int side=(!left && controller.Planted(0))?0:1;
        Require(side!=previous && controller.Planted(side),"Jog skipped a leg or played a duplicate contact");
        ++contacts;previous=side;
      }
      Require(contacts>=4 && contacts<=8,"Missing jog support in the blended walk/run cycle");
    }
}
animation::Sample Walk(int hz,float speed,bool curved=false) {
  // This regression measures flat-ground contact. The village's new banks
  // occupy the former curved route; keep this fixture in the level clearing.
  constexpr float startZ=-18;
  animation::FootPlacement feet; feet.Reset({0,startZ},0); animation::Sample sample;
  std::array<XMFLOAT3,2> previous{};
  bool planted[2]={false,false}; float previousYaw[2]={};
  float worstSlip=0,minShift=0,maxShift=0; int contacts=0,lifts=0;
  for (int frame=1;frame<=hz*2;++frame) {
    const float t=float(frame)/hz,yaw=curved?t*.8f:0;
    const rpg::Vec2 root=curved?rpg::Vec2{speed/.8f*(1-std::cos(yaw)),startZ+speed/.8f*std::sin(yaw)}:rpg::Vec2{0,startZ+t*speed};
    Require(std::abs(rpg::WorldMap::Height(root))<1e-6f,"Flat-ground fixture entered uneven terrain");
    feet.Update(1.f/hz,root,yaw,true,true,sample);
    const auto pose=BuildCharacterPose(0,0,false,sample); Geometry(pose);
    minShift=std::min(minShift,pose.bodyShift); maxShift=std::max(maxShift,pose.bodyShift);
    for (int i=0;i<2;++i) {
      const auto actual=World(pose.FootPoint(i,{0,-.17f,.185f}),root,yaw);
      if (planted[i] && feet.Planted(i)) {
        worstSlip=std::max(worstSlip,Distance(actual,previous[i])); ++contacts;
        Require(std::abs(motion::AngleDelta(previousYaw[i],yaw+pose.footYaw[i]))<.0001f,"Planted boots must not rotate with the body");
      }
      if (pose.legs[i].end.y>.19f) ++lifts;
      previous[i]=actual; previousYaw[i]=yaw+pose.footYaw[i]; planted[i]=feet.Planted(i);
    }
  }
  std::cout<<"Support slip / "<<hz<<" Hz / speed "<<speed<<" / curved "<<curved<<": "<<worstSlip<<"; contacts "<<contacts<<"; lifts "<<lifts<<'\n';
  Require(contacts>hz/3 && lifts>hz/3,"Walking needs both grounded support and lifted recovery phases");
  Require(worstSlip<.002f,"World-space support feet must remain planted, including solved geometry");
  Require(minShift<-.003f && maxShift>.003f,"Walking must transfer body weight onto alternating support legs");
  return sample;
}
}
int main() {
  Traverse();
  CrossPlatform();
  JogTransitions();
  {
    const auto idle=BuildCharacterPose(0,0,false);
    for(const auto& leg:idle.legs) {
      const auto a=XMVector3Normalize(XMLoadFloat3(&leg.joint)-XMLoadFloat3(&leg.root));
      const auto b=XMVector3Normalize(XMLoadFloat3(&leg.end)-XMLoadFloat3(&leg.joint));
      Require(XMVectorGetX(XMVector3Dot(a,b))>std::cos(.13f),"Idle knees must follow the nearly straight anatomical bind pose");
    }
    Require(animation::TravelGait(1.4f).period>1.f&&animation::TravelGait(7.f).period>.45f,"Walking/running cadence must not collapse into rapid short steps");
    for(float speed:{1.4f,7.f}) {
      animation::FootPlacement feet;feet.Reset({0,0},0);animation::Sample sample;
      bool prior[2]={true,true};int steps=0;
      for(int frame=1;frame<=600;++frame) {
        feet.Update(1.f/60,{0,frame*speed/60},0,true,true,sample);
        for(int side=0;side<2;++side) {
          const bool planted=feet.Planted(side);
          if(frame>120&&planted&&!prior[side])++steps;
          prior[side]=planted;
        }
      }
      const float rate=steps/8.f;
      std::cout<<"Measured contacts / speed "<<speed<<": "<<rate<<" steps per second\n";
      Require(rate>(speed<2?1.6f:2.8f)&&rate<(speed<2?2.5f:3.8f),"Actual foot cadence exceeds human gait range");
    }
    animation::FootPlacement restart;restart.Reset({0,0},0);animation::Sample stopped;
    for(int frame=1;frame<=120;++frame)restart.Update(1.f/60,{0,frame*1.4f/60},0,true,true,stopped);
    for(int frame=0;frame<120;++frame)restart.Update(1.f/60,{0,2.8f},0,true,true,stopped);
    bool prior[2]={true,true};float release[2]={-1,-1};
    for(int frame=1;frame<=60;++frame) {
      restart.Update(1.f/60,{0,2.8f+frame*1.4f/60},0,true,true,stopped);
      for(int side=0;side<2;++side) {
        const bool planted=restart.Planted(side);
        if(prior[side]&&!planted&&release[side]<0)release[side]=frame/60.f;
        prior[side]=planted;
      }
    }
    Require(release[0]>=0&&release[1]>=0&&std::abs(release[0]-release[1])>.12f,"Restarting from idle must stagger the two feet, not hop together");
  }
  for (float speed : {1.f,4.4f,7.f}) {
    const auto reference=Walk(30,speed);
    for (int hz : {60,144}) {
      const auto actual=Walk(hz,speed);
      for (int i=0;i<2;++i) {
        const float error=std::hypot(reference.feet[i].z-actual.feet[i].z,reference.feet[i].y-actual.feet[i].y);
        std::cout<<"Equal-time ankle difference / "<<hz<<" Hz / side "<<i<<": "<<error<<'\n';
        Require(error<.065f,
          "Equal-time walking poses must remain close across 30/60/144 Hz");
      }
    }
    Walk(60,speed,true);
  }
  animation::FootPlacement feet; animation::Sample sample;
  feet.Reset({0,-18},0);
  for (int i=1;i<=120;++i) feet.Update(1.f/60,{0,-18+float(i)*4.4f/60},0,true,true,sample);
  for (int i=0;i<120;++i) feet.Update(1.f/60,{0,-9.2f},0,true,true,sample);
  for (int i=0;i<2;++i) Require(feet.Planted(i) && std::abs(sample.feet[i].z)<.066f,"Stopping must settle into a quiet stance without ongoing steps");
  const auto still=sample;
  Require(std::abs(sample.support)<.001f,"Standing after a stop must settle its weight transfer");
  for (int i=0;i<120;++i) feet.Update(1.f/60,{0,-9.2f},0,true,true,sample);
  for (int i=0;i<2;++i) Require(sample.feet[i].x==still.feet[i].x && sample.feet[i].z==still.feet[i].z &&
    sample.feet[i].y==still.feet[i].y,"Idle must not keep shuffling after settling");
  for (int i=1;i<=120;++i) {
    feet.Update(1.f/60,{0,-9.2f},float(i)*motion::tau/120,true,true,sample);
    Geometry(BuildCharacterPose(0,0,false,sample));
  }
  feet.Update(.02f,{0,-9.2f},0,false,true,sample); Require(!sample.feetActive && sample.support==0,"Jumping must release world contacts and support lean");
  feet.Update(.02f,{0,-9.2f},0,true,true,sample);
  Require(sample.feetActive && feet.Planted(0) && feet.Planted(1) && std::abs(sample.feet[0].z)<.001f,"Landing must establish fresh local contacts");
  feet.Update(.02f,{10,-20},1,true,true,sample);
  Require(std::abs(sample.feet[0].x+CharacterPose::standingHalfWidth)<.001f && std::abs(sample.feet[0].z)<.001f,"Teleport must discard the old support anchors");
  feet.Update(.02f,{10,-20},1,true,false,sample); Require(!sample.feetActive,"Death must release stepping state");
  for (float bad : {0.f,-1.f,std::numeric_limits<float>::quiet_NaN()}) {
    feet.Update(bad,{10,-20},1,true,true,sample); Require(!sample.feetActive,"Invalid time must not publish a new foot pose");
  }
  sample.feetActive=true; sample.feet[0]={100,-20,100,std::numeric_limits<float>::infinity()};
  sample.feet[1]={std::numeric_limits<float>::quiet_NaN(),100,-100,0}; Geometry(BuildCharacterPose(0,0,false,sample));

  Game game; game.Initialize(); rpg::Simulation reference;
  unsigned stepsHeard=0;
  for (int i=0;i<150;++i) {
    rpg::Command command; command.movement={i<80?1.f:-1.f,0}; command.jump=i==30; command.ability=i==100?2:-1;
    game.ExecuteCommand(command,1.f/60); reference.Update(1.f/60,command);
    const auto sounds=game.TakeSoundEvents();
    const auto& player=game.Scene().Player();
    for(unsigned j=0;j<sounds.count;++j) {
      const auto cue=sounds.cues[j];
      if(cue!=sound::Cue::Step && (cue<sound::Cue::StepGrass || cue>sound::Cue::StepWood))continue;
      const auto at=sounds.origins[j];
      Require(player.grounded && !player.dashing && !player.jumped && player.landingSpeed==0,
              "A jump, landing or dash played an extra step");
      Require(sounds.spatial[j] && sounds.attachedActors[j]==~0u &&
              sound::GroundCue(game.State().Map(),at)==cue,"A live footfall used a stale surface or followed the root");
      Require(std::hypot(at.x-player.position.x,at.z-player.position.z)>.025f,"A step came from the actor centre");
      ++stepsHeard;
    }
    Require(game.State().Save()==reference.Save(),"Foot placement cannot change movement, combat or persistent state");
    Require(game.PlayerAnimation().feetActive==(game.State().Grounded() && !game.State().Dashing() && game.State().Health()>0),"Player contact activation must follow actual ground/dash state");
    Geometry(BuildCharacterPose(game.PlayerPose().attack,game.PlayerPose().gait,false,game.PlayerAnimation()));
  }
  const auto saved=game.State().Save(); Require(game.RestoreSnapshot(saved),"Foot-placement save fixture");
  Require(stepsHeard>0,"No contact sounds reached the live delivery queue");
  Require(!game.PlayerAnimation().feetActive,"Reload must clear transient foot samples");
  game.ExecuteCommand({},.01f); Require(game.PlayerAnimation().feetActive,"Grounded reload must recreate local contacts");
  Require(sizeof(animation::FootPlacement)<=256,"Foot controller must remain a small fixed allocation per actor");

  // Repeated reversals with uneven updates must remain finite/reachable and stop.
  feet.Reset({0,0},0); rpg::Vec2 zigzag{};
  for (int frame=0;frame<300;++frame) {
    const float intervals[]={.05f,.007f,.013f,.021f},dt=intervals[frame%4];
    zigzag.z+=(frame/20%2?-7.f:7.f)*dt;
    feet.Update(dt,zigzag,frame/20%2?motion::tau*.5f:0,true,true,sample);
    Geometry(BuildCharacterPose(.5f,1,true,sample));
  }

  // Close-up sequence with ground/shadow contact, using the live foot controller.
  Require(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)),"COM initialization");
  Win32Window window; Require(window.Create(GetModuleHandle(nullptr),960,720,L"Foot placement checks",false),"Hidden test window");
  Renderer renderer; Require(renderer.Initialize(window.GetHandle(),960,720),"Foot-placement renderer");
  feet.Reset({0,0},0); sample={};
  rpg::Vec2 root{}; float yaw=0;
  const wchar_t* names[]={L"walk-start",L"walk-support",L"walk-recovery",L"run",L"stop",L"turn",L"landing",L"equipment"};
  for (int view=0;view<8;++view) {
    for (int frame=0;frame<(view==0?3:view<3?5:30);++frame) {
      if (view<4) root.z+=(view==3?7.f:4.4f)/60;
      if (view==5) yaw+=1.5f/30;
      feet.Update(1.f/60,root,yaw,true,true,sample);
    }
    sample.landing=view==6?.8f:0;
    renderer.BeginFrame(); renderer.SetCamera({root.x+2.6f,1.4f,root.z+3.3f},{root.x,.9f,root.z});
    renderer.DrawMesh(visual::Mesh::Box,{root.x,-.07f,root.z},{8,.14f,8},{.40f,.43f,.39f,1},visual::Material::Stone);
    CharacterOutfit outfit; outfit.armor=outfit.helm=outfit.shield=view==7;
    outfit.cloak=true; sample.clothBack=view<4?.2f:.025f; sample.clothSide=view==5?.13f:0;
    DrawCharacter(renderer,root,0,yaw,{.22f,.37f,.54f,1},0,0,outfit,sample);
    const auto path=L"feet-"+std::wstring(names[view])+L".png";
    Require(renderer.Capture(path) && renderer.EndFrame(false) && renderer.ValidateDebugMessages(),"Foot-placement inspection capture");
  }
  game.Initialize();
  const auto liveCapture=[&](const wchar_t* path) {
    const auto durable=game.State().Save(); const auto before=game.PlayerAnimation();
    renderer.BeginFrame(); game.Render(renderer,false);
    Require(renderer.Capture(path) && renderer.EndFrame(false) && renderer.ValidateDebugMessages(),"Live foot-placement capture");
    renderer.BeginFrame(); game.Render(renderer,false); Require(renderer.EndFrame(false),"Repeated live foot render");
    Require(game.State().Save()==durable,"Rendering feet must not change simulation");
    for (int i=0;i<2;++i) Require(game.PlayerAnimation().feet[i].x==before.feet[i].x &&
      game.PlayerAnimation().feet[i].z==before.feet[i].z && game.PlayerAnimation().feet[i].y==before.feet[i].y,
      "Rendering must not advance a foot step");
  };
  rpg::Command walk; walk.movement={0,1};
  for (int i=0;i<32;++i) game.ExecuteCommand(walk,1.f/60);
  game.SetCameraOrbit(2.2f,.28f,4.8f); liveCapture(L"feet-live-walk.png");
  walk.movement={1,0};
  for (int i=0;i<6;++i) game.ExecuteCommand(walk,1.f/60);
  liveCapture(L"feet-live-turn.png");
  const std::string approach="MEDITERRANEAN 3\n-4 3.8 100 0 1 0\n2 0 0 0\n0\n0 0 0 0\n"
    "100 -4 7 80 0 0 1 0 3.14159\n101 4 9 80 0 0 0 0 0\n102 0 12 120 0 0 0 0 0\n";
  Require(game.RestoreSnapshot(approach),"Enemy approach fixture");
  for (int i=0;i<30;++i) game.ExecuteCommand({},1.f/60);
  Require(game.EnemyAnimation(0).feetActive && game.State().Enemies()[0].movementDistance>0,"Approaching enemies must use planted-foot stepping");
  game.SetCameraOrbit(1.1f,.28f,5); liveCapture(L"feet-live-enemy.png");
  rpg::Command attack; attack.nextTarget=true; attack.ability=1;
  for (int i=0;i<30;++i) game.ExecuteCommand({},1.f/60);
  game.ExecuteCommand(attack,.01f);
  for (int i=0;i<15;++i) game.ExecuteCommand({},.02f);
  Require(game.Effects().TrailCount()>0,"Combat stance capture must contain an accepted strike");
  liveCapture(L"feet-live-combat.png");
  game.Initialize(); Require(game.RestoreSnapshot(test::dashFixture),"Target dash feet fixture"); game.SetCameraOrbit(2.2f,.28f,4.8f);
  rpg::Command dash; dash.ability=2; dash.nextTarget=true; game.ExecuteCommand(dash,.04f);
  liveCapture(L"dash-start.png");
  game.ExecuteCommand({},.035f);
  Require(game.PlayerAnimation().dash>.99f && !game.PlayerAnimation().feetActive,"Dash peak must use its own pose, not planted walking feet");
  liveCapture(L"dash-peak.png");
  for(int i=0;i<6;++i) game.ExecuteCommand({},.05f);
  Require(!game.State().Dashing() && game.PlayerAnimation().feetActive,"Finished dash must restore ground contacts");
  liveCapture(L"dash-finish.png");
  Require(game.RestoreSnapshot("MEDITERRANEAN 3\n3 -10 50 0 0 0\n2 0 0 0\n0\n0 0 0 0\n"
    "100 -4 7 80 0 0 0 0 0\n101 4 9 80 0 0 0 0 0\n102 0 12 120 0 0 0 0 0\n"),"Casting capture fixture");
  game.SetCameraOrbit(2.8f,.20f,3.2f);
  rpg::Command mend; mend.ability=3; game.ExecuteCommand(mend,.01f);
  for(int i=0;i<3;++i) game.ExecuteCommand({},.02f);
  liveCapture(L"cast-rise.png");
  for(int i=0;i<6;++i) game.ExecuteCommand({},.02f);
  Require(game.PlayerAnimation().cast>.99f,"Casting capture must reach the gesture peak");
  liveCapture(L"cast-peak.png");
  for(int i=0;i<30;++i) game.ExecuteCommand({},.02f);
  Require(game.PlayerAnimation().cast==0,"Casting recovery must settle completely");
  liveCapture(L"cast-recovered.png");
  std::cout<<"PASS: planted support, fixed joints, turning, stop/jump/landing/reset, authoritative-state isolation and twelve foot-placement captures. Controller bytes: "<<sizeof(animation::FootPlacement)<<'\n';
  CoUninitialize();
}
