#include "game/Game.h"
#include "game/CharacterPose.h"
#include "game/MantleFit.h"
#include "engine/PlayerClips.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <memory>

namespace {
void Require(bool value,const char* message) {
  if (!value) { std::cerr<<message<<'\n'; std::exit(1); }
}
void CloakInertiaChecks() {
  // A straight lateral shoulder shift has no yaw. The binding should
  // initially trail, pass through vertical once and come to rest.
  float reference=0;
  for(int hz:{30,60,120,240}) {
    animation::CloakMotion cloth;
    animation::CloakYoke pin{{0,1.49f,-.117f},0,0,0,true};
    float low=0,high=0;
    animation::CloakSample sample;
    for(int i=0;i<=hz*2;++i) {
      const float t=float(i)/hz;
      pin.pin.x=.12f*animation::SmoothStep(t/.23f);
      sample=cloth.Update(1.f/hz,0,0,0,0,0,0,0,0,true,{},pin);
      low=std::min(low,sample.carry.x);
      high=std::max(high,sample.carry.x);
    }
    if(hz==30)reference=low;
    Require(low<-.015f && low>-.05f && high>.0005f && std::abs(low-reference)<.003f,
            "Lateral collar travel lost binding momentum or depends on display rate");
    Require(std::abs(sample.carry.x)+std::abs(sample.carry.z)<.0001f,
            "Free binding did not settle after a shoulder shift");
    pin.pin.x=-.21f;
    cloth.Update(1.f/hz,0,0,0,0,0,0,0,0,true,{},pin);
    Require(cloth.Update(1.f/hz,0,0,0).carry.x==0,"Reset left a sideways impulse in the cloak");
  }
  // Braking out of a quarter turn must not spin the entire garment
  // around the neck. Measure the actual projected rails on both cuts.
  for(int hz:{30,60,120,240}) {
    animation::CloakMotion cloth;
    animation::CloakYoke pin{{0,1.49f,-.117f},0,0,0,true};
    CharacterPose pose{};
    float lag=0,overshoot=0;
    for(int tick=0;tick<=hz*2;++tick) {
      const float t=float(tick)/hz;
      const float turn=animation::SmoothStep(t/.38f);
      pose.upperYaw=pin.yaw=turn*1.04f;
      pose.upperRoll=pin.roll=.19f*std::sin(turn*DirectX::XM_PI);
      pose.mantle=cloth.Update(1.f/hz,t<.38f?5.f:0.f,0,0,0,0,0,t,.48f,true,{},pin);
      lag=std::min(lag,pose.mantle.yawLag);
      if(t>.38f)overshoot=std::max(overshoot,pose.mantle.yawLag);
      if(t>.85f)continue;
      for(bool guard:{true,false}) {
        using namespace DirectX;
        const auto pattern=mantle::Pattern(guard);
        const std::array<XMFLOAT3,2> hips{{{-.10f,-.55f,.13f},{.10f,-.55f,.13f}}};
        const std::array<XMFLOAT3,2> knees{{{-.11f,-.90f,.14f},{.11f,-.88f,.05f}}};
        const auto offset=mantle::Fit(pose,guard,hips,knees);
        Require(std::abs(offset[0][2].x)+std::abs(offset[0][2].y)+std::abs(offset[0][2].z)<1.e-6f,
                "Loaded cloak detached from its central pin");
        for(int j=1;j<mantle::rows;++j)for(int i=0;i<mantle::columns;++i) {
          const auto rest=XMLoadFloat3(&pattern[j][i])-XMLoadFloat3(&pattern[j-1][i]);
          const auto bent=rest+XMLoadFloat3(&offset[j][i])-XMLoadFloat3(&offset[j-1][i]);
          Require(XMVectorGetX(XMVector3Length(bent))<1.035f*XMVectorGetX(XMVector3Length(rest)),
                  "Projected cloak rail overstretched on a turn");
        }
      }
    }
    Require(lag<-.13f && overshoot>.008f && std::abs(pose.mantle.yawLag)<.001f,
            "Cloak binding lost its lag, check or return");
  }
  // When the turn checks, the top starts the return while the heavy
  // lower binding is still going out. A rigid twist cannot do this.
  for(int hz:{30,60,120,144}) {
    animation::CloakMotion cloth;
    animation::CloakSample cape;
    cloth.Update(1.f/hz,0,0,0,0,0);
    for(int tick=0;tick<hz;++tick) {
      cape=cloth.Update(1.f/hz,0,0,0,0,0,tick<hz/2?4.f:0.f);
      if(tick+1==hz*2/3) {
        Require(cape.edges[1][3].z-cape.edges[0][3].z<-.005f &&
              cape.edges[1].back().z-cape.edges[0].back().z>.15f,
              "The return wave reached the hem before the shoulders");
      }
    }
    Require(cape.edges[1].back().z-cape.edges[0].back().z<-.04f &&
          cape.folds[1].back().z-cape.folds[0].back().z<-.015f,
          "The hem did not follow the upper cloth back after a turn");
  }
  // Hold the speed fixed and change just the direction in the yoke
  // frame. Reversing should unload the back, strafing should load one
  // selvage, and changing sides cannot instantly reverse the hem.
  for(int hz:{30,60,144}) {
    animation::CloakMotion cloth;
    float time=0;
    const auto travel=[&](int ticks,float across,float reverse) {
      animation::CloakSample result;
      for(int i=0;i<ticks;++i) {
        time+=1.f/hz;
        result=cloth.Update(1.f/hz,5.2f,0,0,0,0,0,time*1.4f,across,true,{},{},reverse);
      }
      return result;
    };
    const auto forward=travel(2*hz,0,0);
    const auto back=travel(2*hz,0,1);
    const auto left=travel(2*hz,-1,0);
    const auto reversal=travel(1,1,0);
    const auto right=travel(2*hz,1,0);
    Require(forward.hemBack>.12f && back.hemBack<forward.hemBack*.26f,
            "Backpedalling still inflates the cape like a forward run");
    Require(left.hemSide>.06f && reversal.hemSide>.04f && right.hemSide<-.06f,
            "Crosswind stopped or teleported the weighted hem");
    Require(left.hemBack<forward.hemBack*.72f && right.hemBack<forward.hemBack*.72f,
            "Strafing applied full forward pressure");
  }
  // Hold speed, heading and authored phase constant. Only a displacement
  // of the actual shoulder fastener can throw the lower panel backwards.
  float referenceThrow=0;
  for(int hz:{30,60,120,240}) {
    animation::CloakMotion cloth;
    animation::CloakSample cape;
    animation::CloakYoke yoke{{0,1.49f,-.117f},0,.8f,0,true};
    auto tick=[&]{return cloth.Update(1.f/hz,0,0,0,0,0,0,0,0,true,{},yoke);};
    cape=tick();
    Require(cape.hemBack<.0001f && std::abs(cape.hemSide)<.0001f,"First collar sample kicked the cloth");
    float thrown=0;
    for(int i=1;i<=hz*3;++i) {
      const float t=std::min(1.f,5.f*i/hz);
      yoke.pin.z=-.117f+.13f*t*t*(3-2*t);
      cape=tick();
      thrown=std::max(thrown,cape.hemBack);
      Require(cloth.MaximumStretch()<.001f,"Collar recoil stretched the centre seam");
    }
    if(!referenceThrow)referenceThrow=thrown;
    Require(thrown>.020f && std::abs(thrown-referenceThrow)<.006f,"Collar inertia missing or frame dependent");
    Require(cape.hemBack<.002f,"Cloth did not settle on the new shoulder position");
    yoke.active=false;tick();
    yoke.active=true;yoke.pin.z=-.185f;yoke.yaw=-.8f;
    cape=tick();
    Require(cape.hemBack<.002f && std::abs(cape.hemSide)<.002f,"Rebinding to a different collar caused a false impulse");
  }
  // The collar catches the binding on ascent but cannot push it down.
  float referenceSlack=0;
  for(int hz:{30,60,120,240}) {
    animation::CloakMotion cloth;
    animation::CloakYoke pin{{0,1.49f,-.117f},0,0,0,true};
    auto tick=[&]{return cloth.Update(1.f/hz,0,0,0,0,0,0,0,0,true,{},pin);};
    auto cape=tick();
    float peak=0;
    for(int i=1;i<=hz;++i) {
      const float t=std::min(1.f,i/(hz*.112f));
      pin.pin.y=1.49f-.12f*t*t*(3-2*t);
      cape=tick();
      peak=std::max(peak,cape.slack);
    }
    if(hz==30)referenceSlack=peak;
    Require(peak>.035f && peak<.066f && std::abs(peak-referenceSlack)<.006f,
            "Falling collar dragged the binding down or depended on frame rate");
    Require(cape.slack<.0001f,"Cloak still gathered after the landing");
    pin.pin.y=1.49f;
    Require(tick().slack==0,"Rising shoulder left slack in a taut panel");
    pin.active=false;tick();
    pin.active=true;pin.pin.y=1.12f;
    Require(tick().slack==0,"Rebound collar retained the previous actor's speed");
  }
  // Torso cuts and facing changes must excite a stationary cloak; reset must
  // establish a fresh shoulder pose, not differentiate across a teleport.
  for(int hz : {30,60,144}) {
    animation::CloakMotion cloth;
    auto initial=cloth.Update(1.f/hz,0,0,0,0,1.7f);
    Require(std::abs(initial.hemSide)<1e-6f,"Initial torso angle kicked the cloak");
    float peakSide=0,peakTwist=0,peakSplit=0;
    animation::CloakSample s;
    for(int i=0;i<3*hz;++i) {
      const float t=(i+1.f)/hz;
      const float yaw=1.7f+.65f*std::sin(3.14159265f*std::min(t/.6f,1.f));
      s=cloth.Update(1.f/hz,0,0,0,0,yaw);
      peakSide=std::max(peakSide,std::abs(s.hemSide));
      peakTwist=std::max(peakTwist,std::abs(s.twist));
      peakSplit=std::max(peakSplit,std::abs(s.edges[0].back().z-s.edges[1].back().z));
      for(const auto& edge:s.edges) {
        for(unsigned row=0;row<2;++row)
          Require(edge[row].x==0 && edge[row].y==0 && edge[row].z==0,"The yoke detached in a cut");
        for(const auto p:edge)
          Require(std::isfinite(p.x+p.y+p.z) && std::abs(p.z)<.185f && std::abs(p.x)<.09f,
            "The lateral cloak constraint escaped its envelope");
      }
    }
    Require(peakSide>.025f && peakTwist>.012f,"Standing cut did not transfer momentum to the cloak");
    Require(peakSplit>.043f,"Outside selvage did not continue moving after the shoulders turned");
    for(const auto& edge:s.edges)Require(std::abs(edge.back().z)<.004f,"Selvage retained energy after the cut");
    Require(std::abs(s.hemSide)<.003f && std::abs(s.twist)<.002f,"Cut-driven cloak did not settle");
    for(int i=0;i<hz/2;++i)s=cloth.Update(1.f/hz,0,0,0,0,1.7f,2.f);
    Require(s.hemSide<-.025f,"Facing turn did not load the stationary cloak");
  }
  // Equal speed with different acceleration must load the cloth differently.
  // The response is integrated, never a one-frame displacement of the hem.
  animation::CloakMotion accelerating,coasting;
  animation::CloakSample accelerated,coasted;
  for(int i=0;i<24;++i){
    accelerated=accelerating.Update(1.f/120,3,0,0,8);
    coasted=coasting.Update(1.f/120,3,0,0,0);
  }
  Require(accelerated.midBack>coasted.midBack+.001f && accelerated.hemBack>coasted.hemBack,
    "Cloak ignores acceleration load at the same travel speed");
  // A heavy hem must follow the middle of the cloth, then continue moving
  // after braking. Compare the same forcing at three render rates.
  std::array<animation::CloakSample,3> samples{};
  for(unsigned rate=0;rate<3;++rate) {
    const int hz=rate==0?30:rate==1?60:144;
    animation::CloakMotion cloth;
    animation::CloakSample early,loaded,stopped,settled;
    for(int tick=0;tick<3*hz;++tick) {
      const auto s=cloth.Update(1.f/hz,tick<hz?6.f:0.f,0,tick<hz?.7f:0.f);
      Require(cloth.MaximumStretch()<.001f,"Cloak links stretched by more than one millimetre");
      Require(s.active && std::isfinite(s.phase) && s.midBack>=0 && s.midBack<=.16f &&
        s.hemBack>=0 && s.hemBack<=.39f && std::abs(s.hemSide)<=.20f && s.flutter<=.04f,
        "Cloak inertia escaped its finite rendering envelope");
      if(tick==hz/6-1)early=s;
      if(tick==hz-1)loaded=s;
      if(tick==hz+hz/6-1)stopped=s;
      if(tick==3*hz-1)settled=s;
    }
    // Distributed aerodynamic load no longer obeys the old two-spring 3.5x
    // ratio. Check a changing bend profile rather than that implementation.
    Require(early.hemBack<early.midBack*3 && loaded.hemBack>loaded.midBack*2.4f &&
      loaded.hemBack-loaded.midBack>.08f,
      "Cloak middle and hem moved as one rigid board");
    Require(stopped.hemBack>loaded.hemBack*.65f && stopped.flutter>settled.flutter*3,
      "Cloak lost its trailing momentum at a stop");
    Require(settled.hemBack<.03f && std::abs(settled.hemSide)<.002f,
      "Cloak did not settle after braking and turning");
    samples[rate]=stopped;
  }
  for(unsigned i=1;i<3;++i)Require(std::abs(samples[i].hemBack-samples[0].hemBack)<.006f &&
    std::abs(samples[i].hemSide-samples[0].hemSide)<.006f,"Cloak motion depends on render frequency");
  for(unsigned i=1;i<3;++i)for(unsigned k=0;k<2;++k) {
    const auto a=samples[i].edges[k].back(),b=samples[0].edges[k].back();
    Require(std::abs(a.x-b.x)+std::abs(a.y-b.y)+std::abs(a.z-b.z)<.005f,"Cloak edge depends on rendering rate");
    const auto p=samples[i].folds[k].back(),q=samples[0].folds[k].back();
    Require(std::abs(p.x-q.x)+std::abs(p.y-q.y)+std::abs(p.z-q.z)<.005f,"Interior fold depends on rendering rate");
  }
  // Lift just one heel into a hanging panel. Air speed, turn and phase
  // are zero, so this response can only come from the boot contact.
  for(int side=0;side<2;++side) {
    float reference=0;
    for(int hz:{30,60,120,240}) {
      animation::CloakMotion cloth;
      animation::CloakSample s;
      animation::BootSweep boots{};
      boots[side]=.28f;
      for(int i=0;i<hz/5;++i)s=cloth.Update(1.f/hz,0,0,0,0,0,0,0,0,true,boots);
      const float split=s.folds[1-side].back().z-s.folds[side].back().z;
      Require(split>.014f && s.hemBack>.002f,"Raised heel failed to load its fold and centre seam");
      if(hz==30)reference=split;
      else Require(std::abs(split-reference)<.001f,"Boot contact varies with render frequency");
      for(int i=0;i<3*hz;++i)s=cloth.Update(1.f/hz,0,0,0);
      Require(std::abs(s.folds[side].back().z)<.004f && s.hemBack<.005f,
              "Boot pressure stayed in the fabric after release");
    }
  }
  // The left foot crosses under the right fold. A per-side wake or an
  // extra kick from the old envelope would lift the wrong side.
  float crossing=0;
  for(int hz:{30,60,144,240}) {
    animation::CloakMotion cloth;
    animation::CloakYoke yoke;
    yoke.active=yoke.heelTrack=true;
    yoke.heels[1]={.16f,-1.4f,-.41f};
    animation::CloakSample s;
    for(int tick=0;tick<=hz/6;++tick) {
      const float t=6.f*tick/hz;
      yoke.heels[0]={.16f,-1.17f+.31f*t,-.30f};
      s=cloth.Update(1.f/hz,0,0,0,0,0,0,0,0,true,{.3f,0},yoke);
      if(tick==0)Require(std::abs(s.folds[0].back().z)+std::abs(s.folds[1].back().z)<.0001f,
                         "Boot below the hem caught the fabric");
    }
    const float bend=s.folds[0].back().z-s.folds[1].back().z;
    Require(bend>.016f,"Crossed heel failed to load the opposite fold");
    if(hz==30)crossing=bend;
    else Require(std::abs(bend-crossing)<.002f,"Moving heel pressure depends on display rate");
    yoke.heels[0].y=-1.42f;
    for(int tick=0;tick<3*hz;++tick)s=cloth.Update(1.f/hz,0,0,0,0,0,0,0,0,true,{},yoke);
    Require(std::abs(s.folds[1].back().z)<.004f && s.hemBack<.005f,
            "The moving heel left a permanent crease after release");
  }
  // Brush a single sleeve past a still panel. Keep the other arm, boots,
  // collar and air fixed. Only the contacted edge should rise and release.
  for(int side:{0,1})for(int hz:{30,60,120,144,240}) {
    animation::CloakMotion cloth;
    animation::CloakYoke yoke;
    yoke.active=yoke.armTrack=true;
    for(int i=0;i<2;++i) {
      yoke.shoulders[i]={i?.22f:-.22f,-.06f,.117f};
      yoke.elbows[i]={i?.24f:-.24f,-.34f,.13f};
    }
    animation::CloakSample s;
    for(int i=1;i<=hz/3;++i) {
      yoke.elbows[side].z=.13f-.21f*std::min(1.f,5.f*i/hz);
      s=cloth.Update(1.f/hz,0,0,0,0,0,0,0,0,true,{},yoke);
    }
    Require(s.edges[side][2].z<-.035f && s.edges[side][3].z<-.025f &&
            std::abs(s.edges[1-side][2].z)<.003f,"Sleeve contact did not stay local to the loaded edge");
    yoke.elbows[side].z=.13f;
    for(int i=0;i<3*hz;++i)s=cloth.Update(1.f/hz,0,0,0,0,0,0,0,0,true,{},yoke);
    Require(std::abs(s.edges[side][2].z)<.001f && std::abs(s.edges[side][3].z)<.001f,
            "Cloak stuck to the sleeve after the arm moved forward");
  }
  // A reaching shoulder moves relative to a stationary collar before
  // its elbow touches the cloak. Keep the sleeve clear of the surface
  // so this measures tension from the yoke alone.
  for(int side:{0,1})for(int hz:{30,60,144,240}) {
    animation::CloakMotion cloth;
    animation::CloakYoke yoke;
    yoke.active=yoke.armTrack=true;
    for(int i=0;i<2;++i) {
      yoke.shoulders[i]={i?.22f:-.22f,-.06f,.15f};
      yoke.elbows[i]={i?.24f:-.24f,-.34f,.19f};
    }
    animation::CloakSample s;
    float peak=0,other=0,pleat=0;
    for(int i=0;i<=hz*2;++i) {
      const float u=std::min(1.f,float(i)/(hz*.155f));
      yoke.shoulders[side].z=.15f+.052f*u*u*(3-2*u);
      s=cloth.Update(1.f/hz,0,0,0,0,0,0,0,0,true,{},yoke);
      Require(s.edges[side][1].z==0 && s.folds[side][1].z==0,"Shoulder load moved a clasp");
      peak=std::max(peak,-s.edges[side][2].z);
      pleat=std::max(pleat,-s.folds[side][2].z);
      other=std::max(other,std::abs(s.edges[1-side][2].z));
    }
    Require(peak>.004f && pleat>.001f && other<.001f && std::abs(s.edges[side][2].z)<.001f,
            "Cloak ignored shoulder acceleration or failed to release local tension");
  }
  // The forearm passes behind the seam while the upper sleeve remains
  // clear. Include a near end-on sweep in the collar frame. An XY-only
  // projection silently loses the distal end of this section.
  for(int side:{0,1})for(int hz:{30,60,144,240}) {
    animation::CloakMotion cloth;
    animation::CloakYoke yoke;
    yoke.active=yoke.armTrack=yoke.forearmTrack=true;
    for(int k=0;k<2;++k) {
      const float x=k?.23f:-.23f;
      yoke.shoulders[k]={x,-.06f,.14f};
      yoke.elbows[k]={x,-.31f,.135f};
      yoke.wrists[k]={x,-.52f,.22f};
    }
    animation::CloakSample s;
    const auto advance=[&] {s=cloth.Update(1.f/hz,0,0,0,0,0,0,0,0,true,{},yoke);};
    auto& wrist=yoke.wrists[side];
    wrist.y=-.31f;wrist.z=-.13f;
    for(int i=0;i<hz/3;++i)advance();
    Require(s.edges[side][2].z<-.022f && std::abs(s.edges[1-side][2].z)<.003f,
            "A bracer crossing behind the elbow failed to move its own cloak edge");
    wrist.z=.40f;
    for(int i=0;i<hz*3;++i)advance();
    Require(std::abs(s.edges[side][2].z)<.001f,"The cloth followed a departing bracer");
  }
  // Hold knee and heel out of contact, then bring the greave under
  // one side of the lining. It must push only that side, then clear.
  for(int side:{0,1})for(int hz:{30,60,144,240}) {
    animation::CloakMotion cloth;
    animation::CloakYoke yoke;
    yoke.active=yoke.thighTrack=yoke.shinTrack=true;
    for(int k=0;k<2;++k) {
      const float x=k?.155f:-.155f;
      yoke.hips[k]={x,-.42f,.15f};
      yoke.knees[k]={x,-.76f,.07f};
      yoke.ankles[k]={x,-1.1f,.07f};
    }
    yoke.ankles[side]={yoke.knees[side].x,-.906f,-.24f};
    animation::CloakSample s;
    for(int tick=0;tick<hz/4;++tick)s=cloth.Update(1.f/hz,0,0,0,0,0,0,0,0,true,{},yoke);
    Require(s.folds[side].back().z+.006f<s.folds[1-side].back().z,"Shin passed through the hanging fold");
    yoke.shinTrack=false;
    for(int tick=0;tick<3*hz;++tick)s=cloth.Update(1.f/hz,0,0,0,0,0,0,0,0,true,{},yoke);
    Require(std::abs(s.folds[side].back().z)<.005f,"Greave stayed attached after its support was removed");
  }
  // Isolate thigh contact from wind, heels and the render-only blockers.
  // After the knee retracts, its impulse should still travel to the hem.
  float kneeBend=0;
  for(int hz:{30,60,120,144,240})for(int side:{0,1}) {
    animation::CloakMotion cloth;
    animation::CloakYoke yoke;
    yoke.active=yoke.thighTrack=true;
    for(int k=0;k<2;++k) {
      const float x=k?.148f:-.148f;
      yoke.hips[k]={x,-.55f,.143f};
      yoke.knees[k]={x,-.92f,.143f};
    }
    for(int tick=0;tick<=hz*3;++tick) {
      const float time=float(tick)/hz;
      const float t=std::min(1.f,6*time)*std::clamp(2.f-4*time,0.f,1.f);
      yoke.knees[side].z=.143f-.34f*t;
      yoke.knees[side].y=-.92f+.164f*t*t;
      const auto s=cloth.Update(1.f/hz,0,0,0,0,0,0,0,0,true,{},yoke);
      const float bend=s.folds[1-side][5].z-s.folds[side][5].z;
      if(tick==hz/6) {
        Require(bend>.025f && s.hemBack<.01f,"Thigh missed the local fold or pulled the whole hem");
        if(!kneeBend)kneeBend=bend;
        Require(std::abs(kneeBend-bend)<.002f,"Thigh contact changed with frame rate or side");
      }
      if(tick==hz/2)Require(s.hemBack>.035f,"Thigh impulse did not reach the lower binding");
      if(tick==hz*3)Require(s.hemBack<.005f && std::abs(bend)<.004f,"Knee left a permanent crease");
    }
  }
  animation::CloakMotion stride;
  float left=0,right=0,buckle=0,curvature=0;
  for(int i=0;i<360;++i) {
    const auto s=stride.Update(1.f/120,5.6f,0,0,0,0,0,float(i%90)/90);
    // Rebuild the seam from the same centre and residual as the GPU.
    // A two-point curve can match both end positions while stretching
    // intermediate links and losing the pressure wave from the yoke.
    animation::ClothPoint previous{};
    const float rise=.88f-std::sqrt(.88f*.88f-s.hemSide*s.hemSide-s.hemBack*s.hemBack);
    for(int row=1;row<=animation::cloakLinks;++row) {
      const float t=float(row)/animation::cloakLinks;
      const auto bend=[=](float m,float b){return t*t*(8*m-b+t*(2*b-8*m));};
      const auto d=s.centre[row];
      const animation::ClothPoint p{d.x+bend(s.midSide,s.hemSide),d.y-.88f*t+rise*t*t,
        d.z-std::max(0.f,bend(s.midBack,s.hemBack))};
      const float link=std::hypot(p.x-previous.x,p.y-previous.y,p.z-previous.z);
      Require(std::abs(link-.88f/animation::cloakLinks)<.001f,"Rendered cloak centre lost a solved link");
      if(row==1)Require(std::abs(p.x)+std::abs(p.z)<1e-5f,"Cloak centre slipped off its pinned seam");
      curvature=std::max(curvature,std::abs(d.z));
      previous=p;
    }
    const float difference=s.edges[0].back().z-s.edges[1].back().z;
    for(unsigned k=0;k<2;++k) {
      for(int row=0;row<=animation::cloakLinks;++row) {
        const auto f=s.folds[k][row],e=s.edges[k][row];
        if(row<2)Require(f.x==0 && f.y==0 && f.z==0,"Cloak pleat pulled away from the collar");
        const float half=.11f+.055f*float(row)/animation::cloakLinks;
        const float side=k?1.f:-1.f;
        Require(std::isfinite(f.x+f.y+f.z) && half+side*f.x>.052f && half+side*(e.x-f.x)>.052f,
          "Interior fold crossed another strip");
        if(i>180)buckle=std::max(buckle,std::abs(f.z-.5f*e.z));
      }
    }
    if(i>180){left=std::min(left,difference);right=std::max(right,difference);}
  }
  Require(left<-.022f && right>.022f,"Both corners of a running cape move as a single rigid panel");
  Require(buckle>.009f,"Cloak interior is rigidly interpolated across the width");
  Require(curvature>.002f,"Cloak centre discarded the intermediate guide positions");
  animation::State state;
  for(int i=0;i<120;++i)state.Update(1.f/60,0,0,.1f,true,0);
  Require(state.pose.cloak.active && state.pose.cloak.hemBack>.10f,"Locomotion did not drive cloak inertia");
  state.Reset();Require(!state.pose.cloak.active,"Reset retained the previous cloak state");
  state.Update(1.f/60,0,0,0,true,0);
  Require(state.pose.cloak.hemBack<.001f,"Reset retained hidden cloth velocity");
}
bool Finite(DirectX::XMFLOAT3 p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
float Distance(DirectX::XMFLOAT3 a,DirectX::XMFLOAT3 b) {
  return std::sqrt((a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y)+(a.z-b.z)*(a.z-b.z));
}
void StandingTransferChecks() {
  for(float shift:{-.043f,-.024f,.019f,.043f}) {
    auto pose=BuildCharacterPose(0,0,false);
    const auto previous=pose;
    pose.ShiftStance(shift);
    Require(std::abs(pose.bodyShift-previous.bodyShift-shift)<1e-5f,"No standing weight transfer");
    for(unsigned foot=0;foot<2;++foot) {
      const auto& leg=pose.legs[foot];
      Require(Distance(leg.end,previous.legs[foot].end)<.0001f,"Standing shift moved a planted foot");
      Require(std::abs(Distance(leg.root,leg.joint)-CharacterPose::thigh)<.0001f &&
              std::abs(Distance(leg.joint,leg.end)-CharacterPose::shin)<.0001f,
              "Shifting weight stretched a leg");
      Require(Distance(leg.root,pose.PelvisPoint({foot?CharacterPose::hipHalfWidth:
              -CharacterPose::hipHalfWidth,.93f,0}))<.0001f,"Standing hip separated from the pelvis");
    }
  }
}
void RepeatTakeoffRegressions() {
  float worstHip=0,worstHand=0,worstClipTiming=0;
  for(int hz : {22,30,60,144,1000}) for(float delay : {0.f,.03f,.06f,.09f,.15f,.25f,.4f}) {
    auto gameFixture=std::make_unique<Game>();auto& game=*gameFixture; game.Initialize(); rpg::Command jump; jump.jump=true;
    game.ExecuteCommand(jump,.001f);
    for(int frame=0;!game.State().Grounded() && frame<hz*2;++frame) game.ExecuteCommand({},1.f/hz);
    Require(game.State().Grounded(),"Repeat-jump fixture must land");
    for(float t=0;t<delay-1e-7f;) { const float dt=std::min(1.f/hz,delay-t); game.ExecuteCommand({},dt); t+=dt; }
    const auto before=BuildCharacterPose(0,game.PlayerPose().gait,false,game.PlayerAnimation());
    game.ExecuteCommand(jump,.001f);
    Require(!game.State().Grounded(),"Repeat-jump fixture must take off again");
    const auto after=BuildCharacterPose(0,game.PlayerPose().gait,false,game.PlayerAnimation());
    worstHip=std::max(worstHip,Distance(before.legs[0].root,after.legs[0].root));
    for(int side=0;side<2;++side) worstHand=std::max(worstHand,Distance(before.arms[side].end,after.arms[side].end));
    for(int frame=0;frame<20;++frame) game.ExecuteCommand({},.01f);
    Require(game.PlayerAnimation().landing==0,"Previous landing crouch must release during the new ascent");
  }
  for(int hz : {22,30,60,144,1000}) {
    auto gameFixture=std::make_unique<Game>();auto& game=*gameFixture; game.Initialize(); rpg::Command jump; jump.jump=true;
    game.ExecuteCommand(jump,.001f);
    for(float t=.001f;t<.8f-1e-7f;) { const float dt=std::min(1.f/hz,.8f-t); game.ExecuteCommand({},dt); t+=dt; }
    const auto expected=animation::SampleClip(animation::MotionClip::Land,.2f);
    worstClipTiming=std::max(worstClipTiming,std::abs(game.PlayerAnimation().motion.hip-expected.hip));
  }
  std::cout<<"Repeat takeoff 1 ms: hip "<<worstHip<<", hand "<<worstHand<<"; landing clip timing error "<<worstClipTiming<<'\n';
  Require(worstHip<.005f && worstHand<.005f && worstClipTiming<.0001f,
    "Repeated takeoff must preserve the visible crouch; landing clips must use actual contact time");
}
void ClipLibraryRegressions() {
  const auto magnitude=[](animation::MotionChannels c) {
    return std::max({std::abs(c.hip),std::abs(c.pitch),std::abs(c.roll),std::abs(c.yaw),std::abs(c.reach)});
  };
  for(unsigned clip=0;clip<unsigned(animation::MotionClip::Count);++clip) {
    const auto id=animation::MotionClip(clip); const auto& definition=animation::locomotionClips[clip];
    for(unsigned key=0;key<=4;++key) {
      const float time=definition.duration*key/4,epsilon=.00001f;
      const auto center=animation::SampleClip(id,time),before=animation::SampleClip(id,time-epsilon),after=animation::SampleClip(id,time+epsilon);
      Require(magnitude(after-before)<.0001f,"Authored clip keys and loop boundaries must be position-continuous");
      Require(magnitude((center-before)*(1/epsilon)-(after-center)*(1/epsilon))<.015f,
        "Authored clip keys and loop boundaries must preserve velocity");
    }
    for(int i=0;i<=200;++i) {
      const auto value=animation::SampleClip(id,definition.duration*i/200);
      Require(std::isfinite(magnitude(value)) && magnitude(value)<.07f,"Additive clips must remain within their small motion envelope");
    }
  }
  animation::MotionChannels reference;
  for(int hz : {22,30,60,144,1000}) {
    animation::LocomotionController controller;
    for(float t=0;t<1.f-1e-7f;) {
      const float dt=std::min(1.f/hz,1-t); controller.Update(dt,4*dt,1,0,0,true,0,0,true); t+=dt;
    }
    if(hz!=22) Require(magnitude(controller.pose-reference)<.0001f,"Steady stride must agree at equal time/distance across update rates");
    reference=controller.pose;
    for(int i=0;i<hz*2;++i) controller.Update(1.f/hz,0,0,0,0,true,0,0,true);
    Require(magnitude(controller.pose)<.00001f,"Stopping must blend fully back to idle");
  }
  for(int hz:{30,60,144,1000}) {
    animation::LocomotionController pivot;
    for(int i=0;i<hz;++i) pivot.Update(1.f/hz,0,0,0,2,true,0,0,true);
    Require(std::abs(pivot.phase-.36f)<.0001f,"Stationary turn cadence must advance consistently without walking");
    const float phase=pivot.phase;
    for(int i=0;i<hz;++i) pivot.Update(1.f/hz,0,0,0,2,false,1,1,true);
    Require(pivot.phase==phase,"Airborne turning must not trigger planted pivot steps");
  }
  // The start/catch layer must follow travel, not pitch forward for every direction.
  for(float direction:{-1.f,1.f}) {
    animation::LocomotionController c;
    for(int i=0;i<12;++i) c.Update(.01f,.02f,direction,0,0,true,0,0,true);
    Require(c.startForward==direction,"Start push lost travel direction");
    c.Update(.01f,0,0,0,0,true,0,0,true);
    Require(c.stopForward==direction,"Stop catch lost last travel direction");
    c.Update(.01f,0,0,0,0,true,0,0,true);
    Require(c.stopForward==direction,"Idle input redirected active stop clip");
  }
  {
    animation::LocomotionController reverse;
    for(int i=0;i<60;++i) reverse.Update(.01f,.03f,1,0,0,true,0,0,true);
    reverse.Update(.01f,.03f,-1,0,0,true,0,0,true);
    Require(reverse.reverseAge==0 && reverse.reverseForward==1,"Reversal must catch weight along old travel");
    for(int i=0;i<100;++i) reverse.Update(.01f,.03f,-1,0,0,true,0,0,true);
    Require(reverse.reverseAge>.99f,"Sustained travel retriggered the reversal catch");
  }
  const float directions[][2]={{1,0},{-1,0},{0,-1},{0,1}};
  {
    animation::LocomotionController taps;
    float largestStep=0;
    for(int i=0;i<2000;++i) {
      const auto before=taps.pose;
      taps.Update(.001f,i%100<70?.004f:0,1,0,0,true,0,0,true);
      largestStep=std::max(largestStep,magnitude(taps.pose-before));
    }
    std::cout<<"Rapid-tap maximum channel change per millisecond: "<<largestStep<<'\n';
    // The fastest authored pitch segment reaches about 1 rad/s; blending can
    // add to that slope. A 2 rad/s bound still catches the old 20 mm pose cut.
    Require(largestStep<.002f,"Rapid start/stop taps must not cut or restart a nonzero clip");
  }
  for(unsigned direction=0;direction<4;++direction) {
    animation::LocomotionController controller;
    for(int i=0;i<100;++i) controller.Update(.01f,.04f,directions[direction][0],directions[direction][1],0,true,0,0,true);
    Require(controller.weights[direction]>.999f,"Directional travel must select its matching clip");
    controller.Update(.01f,0,0,0,0,true,0,0,false);
    Require(magnitude(controller.pose)==0 && controller.weights[direction]==0,"Death/reset must discard clip blending and timers");
  }
  std::cout<<"PASS: 11 locomotion clips, continuous keys/loops, directional blending, equal-distance stride, stop/reset\n";
}
void ClassContactRegressions() {
  using C=rpg::ClassId;
  for(C school:{C::Warrior,C::Scout,C::Mage,C::Priest})for(bool heavy:{false,true}) {
    const auto profile=animation::ClassImpact(school,heavy);
    float reference=-1;
    for(int hz:{22,30,60,144,1000}) {
      animation::State front,rear,side;
      front.ApplyImpact(0,0,profile,1);rear.ApplyImpact(0,0,profile,-1);side.ApplyImpact(0,1,profile,0);
      for(float t=0;t<.11f-1e-7f;) {const float dt=std::min(1.f/hz,.11f-t);
        for(auto* state:{&front,&rear,&side})state->Update(dt,0,0,0,true,0);t+=dt;}
      Require(front.pose.hitForward>0 && rear.pose.hitForward<0 && side.pose.hitForward==0,
        "Front/rear/side contacts lost incoming force direction");
      Require(side.pose.hitSide>0 && std::abs(front.pose.hitForward+rear.pose.hitForward)<.00001f,
        "Mirrored impacts must produce mirrored body response");
      const auto a=BuildCharacterPose(0,0,false,front.pose),b=BuildCharacterPose(0,0,false,rear.pose);
      Require(a.upperPitch<b.upperPitch,"Rear contacts still bend the torso backward");
      if(reference>=0)Require(std::abs(front.pose.hit-reference)<.0001f,"Class reaction depends on frame rate");
      reference=front.pose.hit;
      const float carried=rear.pose.hitForward;
      rear.ApplyImpact(0,0,animation::ClassImpact(C::Scout,false),1);
      Require(std::abs(rear.pose.hitForward-carried)<.00001f,"New class contact snapped the outgoing recoil");
      rear.Update(.01f,0,0,0,false,0);
      Require(rear.pose.hit==0 && rear.pose.hitForward==0,"Death kept a class impact alive");
    }
  }
  // Two contacts can arrive in one update. Different weights and opposite
  // directions must produce the same visible result at equal world time.
  float reference=2;
  for(int hz:{22,30,60,144,1000}) {
    animation::State state;
    for(float t=0;t<.13f-1e-7f;) {
      const float end=std::min(.13f,t+1.f/hz);state.Update(end-t,0,0,0,true,0);
      if(t<.017f && end>=.017f)state.ApplyImpact(end-.017f,.4f,animation::ClassImpact(C::Mage,true),1);
      if(t<.041f && end>=.041f)state.ApplyImpact(end-.041f,-.6f,animation::ClassImpact(C::Scout,false),-1);
      t=end;
    }
    if(reference!=2)Require(std::abs(state.pose.hitForward-reference)<.0001f,"Mixed contacts depend on event batching");
    reference=state.pose.hitForward;
  }
  const char* fixture="MEDITERRANEAN 3\n12 -3.8 140 0 3 90\n5 1 1 0\n4\n0 0 0 0\n"
    "100 -4 7 0 0 1 3 0 0\n101 4 9 0 0 1 3 0 0\n102 0 12 0 0 1 3 0 0\n";
  for(C school:{C::Warrior,C::Scout,C::Mage,C::Priest})for(int ability:{0,1})for(int hz:{30,60,144}) {
    auto gameFixture=std::make_unique<Game>();auto& game=*gameFixture;Require(game.RestoreSnapshot(fixture),"Dummy reaction fixture");
    auto save=game.State().Save();const auto at=save.find("PROFILE ");
    save.replace(at,save.find('\n',at)-at,"PROFILE "+std::to_string(int(school))+" \"Tester\" 7 1 3");
    Require(game.RestoreSnapshot(save),"Dummy reaction class fixture");
    rpg::Command command;command.selectActor=210;command.ability=ability;
    game.ExecuteCommand(command,.001f);
    float time=0,contact=-1;animation::ImpactProfile profile;
    for(int n=0;n<hz*3 && contact<0;++n) {
      game.ExecuteCommand({},1.f/hz);time+=1.f/hz;
      for(std::size_t e=0;e<game.State().VisualEventCount();++e) {
        const auto& event=game.State().VisualEvents()[e];
        if(event.actor==210 && (event.kind==rpg::CombatVisualKind::Hit || event.kind==rpg::CombatVisualKind::HeavyHit)) {
          contact=time-event.elapsed;
          profile=animation::ClassImpact(event.school,event.heavy || event.kind==rpg::CombatVisualKind::HeavyHit);
        }
      }
      if(contact<0)Require(game.DummyAnimation(0).hit==0,"Dummy reacted before accepted contact");
    }
    Require(contact>=0,"Class attack must hit the selected dummy");
    const float end=contact+.12f;
    for(;time<end-1e-7f;) {const float dt=std::min(1.f/hz,end-time);game.ExecuteCommand({},dt);time+=dt;}
    Require(std::abs(game.DummyAnimation(0).hit-profile.strength*animation::Pulse(.12f,profile.peak))<.0002f,
      "Dummy ignored class profile or actual contact age");
    Require(game.DummyAnimation(1).hit==0,"A single-target hit rocked another dummy");
    Require(game.RestoreSnapshot(game.State().Save()) && game.DummyAnimation(0).hit==0,"Loaded dummy retained a stale reaction");
  }
  std::cout<<"PASS: directional four-class contacts, mixed impact batching and live dummy timing/reset\n";
}
void ContactAndWeaponRegressions() {
  bool passed=true;
  const auto check=[&](bool value,const char* message) {
    if (!value) { std::cerr<<message<<'\n'; passed=false; }
  };
  const char* imminent="MEDITERRANEAN 3\n-4 5.2 100 0 0 0\n2 0 0 0\n0\n0 0 0 0\n"
    "100 -4 7 80 0 0 1 0.017 3.14159\n101 4 9 80 0 0 0 0 0\n102 0 12 120 0 0 0 0 0\n";
  float worstRecoil=0,worstTint=0,worstWeapon=0;
  for (int hz : {22,30,60,144,1000}) {
    auto gameFixture=std::make_unique<Game>();auto& game=*gameFixture; Require(game.RestoreSnapshot(imminent),"Recoil contact fixture must load");
    for(float t=0;t<.12f-1e-7f;) {
      const float dt=std::min(1.f/hz,.12f-t); game.ExecuteCommand({},dt); t+=dt;
    }
    worstRecoil=std::max(worstRecoil,std::abs(game.PlayerAnimation().hit-animation::Pulse(.103f,.055f)));
    check(game.State().Health()<100,"Recoil fixture must receive damage");

    std::string attack=imminent; attack.replace(attack.find("0.017 3.14159"),5,"0.65");
    Require(game.RestoreSnapshot(attack),"Outgoing contact fixture must load");
    rpg::Command strike; strike.nextTarget=true; strike.ability=0;
    game.ExecuteCommand(strike,.01f);
    for(float t=0;t<.233f-1e-7f;) {
      const float dt=std::min(1.f/hz,.233f-t); game.ExecuteCommand({},dt); t+=dt;
    }
    check(game.State().Enemies()[0].health<80,"Outgoing contact must damage the enemy");
    worstRecoil=std::max(worstRecoil,std::abs(game.EnemyAnimation(0).hit-animation::Pulse(.053f,.055f)));
    worstTint=std::max(worstTint,std::abs(game.State().Enemies()[0].hitFlash-.147f));
  }
  const char* crowd="MEDITERRANEAN 3\n-4 5.2 100 0 0 0\n2 0 0 0\n0\n0 0 0 0\n"
    "100 -4 7 80 0 0 1 0.04 3.14159\n101 4 9 80 0 0 0 0 0\n102 -4 7 120 0 0 1 0.01 3.14159\n";
  for(float step : {.001f,.01f,.05f}) {
    auto gameFixture=std::make_unique<Game>();auto& game=*gameFixture; Require(game.RestoreSnapshot(crowd),"Multiple recoil fixture must load");
    for(float t=0;t<.05f-1e-7f;) {
      const float dt=std::min(step,.05f-t); game.ExecuteCommand({},dt); t+=dt;
    }
    const float expected=std::max(animation::Pulse(.03f,.055f)*std::exp(-.24f),animation::Pulse(.01f,.055f));
    worstRecoil=std::max(worstRecoil,std::abs(game.PlayerAnimation().hit-expected));
    check(game.State().Health()==76,"Two contacts must both land without changing damage");
    const auto saved=game.State().Save(); Require(game.RestoreSnapshot(saved),"Recoil save must load");
    check(game.PlayerAnimation().hit==0,"Loading must discard impact history");
  }
  for (bool heavy : {false,true}) for (bool shield : {false,true}) for (int layer=0;layer<4;++layer) {
    animation::Sample base;
    base.air=layer==0?1.f:0; base.rise=.4f; base.landing=layer==1?.8f:0;
    base.dash=layer==2?.7f:0; base.dashBrake=layer==3?.6f:0;
    const auto rest=BuildCharacterPose(0,.4f,shield,base);
    for(float boundary : {0.f,combat::Duration(heavy)-.000001f}) {
      auto timed=base; timed.attackSeconds=boundary; timed.heavyAttack=heavy;
      const auto pose=BuildCharacterPose(0,.4f,shield,timed);
      worstWeapon=std::max(worstWeapon,Distance(rest.WeaponPoint(.96f),pose.WeaponPoint(.96f)));
    }
  }
  std::cout<<"Contact/weapon regressions: recoil error "<<worstRecoil<<", tint age error "<<worstTint
    <<", weapon boundary displacement "<<worstWeapon<<'\n';
  check(worstRecoil<.0001f,"Player/enemy recoil must start at actual contact, including multiple contacts in one frame");
  check(worstTint<.0001f,"Enemy tint must age from contact instead of frame end");
  check(worstWeapon<.0001f,"Attack boundaries must retain the underlying airborne, landing and burst weapon orientation");
  Require(passed,"Contact/weapon regressions failed");
}
void LocomotionContinuityRegressions() {
  float ankleStep=0,handStep=0,hipStep=0,bootTurn=0,shoulderTurn=0;
  // Exercise many points in the real contact cycle, including sprinting and
  // camera-facing side/back steps. A single favourable stride misses the pop.
  for (int hz : {30,60,144}) for (bool sprint : {false,true}) for (int direction=0;direction<4;++direction) {
    rpg::Command command; command.sprint=sprint; command.steerFacing=true;
    const rpg::Vec2 directions[]={{0,1},{1,0},{0,-1},{0,0}};
    command.movement=directions[direction];
    for (int frames=1;frames<=hz*3/2;++frames) {
      // Game owns a noncopyable command executor. Reproduce the same prefix
      // in an independent fixture instead of copying its execution state.
      auto gameFixture=std::make_unique<Game>();auto& game=*gameFixture;game.Initialize();command.jump=false;
      for(int prefix=0;prefix<frames;++prefix) {
        command.facingYaw=direction==3?prefix*1.5f/hz:0;
        game.ExecuteCommand(command,1.f/hz);
      }
      Require(game.PlayerAnimation().feetActive,"Takeoff fixture must begin with ground contacts");
      const auto before=BuildCharacterPose(0,game.PlayerPose().gait,false,game.PlayerAnimation());
      command.jump=true; game.ExecuteCommand(command,.001f);
      Require(!game.State().Grounded(),"Takeoff fixture must actually leave the ground");
      const auto after=BuildCharacterPose(0,game.PlayerPose().gait,false,game.PlayerAnimation());
      hipStep=std::max(hipStep,Distance(before.legs[0].root,after.legs[0].root));
      shoulderTurn=std::max(shoulderTurn,std::abs(motion::AngleDelta(before.upperYaw,after.upperYaw)));
      for(int side=0;side<2;++side) {
        ankleStep=std::max(ankleStep,Distance(before.legs[side].end,after.legs[side].end));
        handStep=std::max(handStep,Distance(before.arms[side].end,after.arms[side].end));
        bootTurn=std::max(bootTurn,std::abs(motion::AngleDelta(before.footYaw[side],after.footYaw[side])));
      }
    }
  }
  float idleStep=0,clothAcceleration=0;
  animation::State cloth;
  auto previousIdle=animation::Idle(0);
  for(int i=1;i<=10000;++i) {
    const auto idle=animation::Idle(i*.001f);
    idleStep=std::max(idleStep,std::abs(idle.clothSide-previousIdle.clothSide));
    previousIdle=idle;
    const float velocity=cloth.clothSideVelocity;
    cloth.Update(.001f,0,0,0,true,0);
    clothAcceleration=std::max(clothAcceleration,std::abs(cloth.clothSideVelocity-velocity)/.001f);
  }
  std::cout<<"Takeoff max 1 ms change: ankle "<<ankleStep<<", hand "<<handStep<<", hip "<<hipStep
    <<", boot yaw "<<bootTurn<<", shoulder yaw "<<shoulderTurn
    <<"; idle cloth step "<<idleStep<<", live cloth acceleration "<<clothAcceleration<<'\n';
  Require(ankleStep<.005f && handStep<.005f && hipStep<.005f &&
    bootTurn<.02f && shoulderTurn<.02f,
    "Takeoff must preserve reach, arm counter-swing and boot heading at every departing stride");
  Require(idleStep<.0001f && clothAcceleration<.12f,
    "Wrapping the idle clock must not teleport the preview cloak or kick the live cloak");
}
void TransitionRegressions() {
  bool passed=true;
  const auto check=[&](bool value,const char* message) {
    if (!value) { std::cerr<<"Transition: "<<message<<'\n'; passed=false; }
  };
  const char* duel="MEDITERRANEAN 3\n-4 5.8 100 0 0 0\n2 0 0 0\n0\n0 0 0 0\n"
    "100 -4 7 80 0 0 1 0 3.14159265\n101 4 9 80 0 0 0 0 0\n102 0 12 120 0 0 0 0 0\n";
  auto gameFixture=std::make_unique<Game>();auto& game=*gameFixture; Require(game.RestoreSnapshot(duel),"Variable-step recoil fixture must load.");
  rpg::Command strike; strike.nextTarget=true; strike.ability=0;
  game.ExecuteCommand(strike,.01f);
  for(int i=0;i<18;++i) game.ExecuteCommand({},.01f);
  check(game.State().Enemies()[0].damagedThisUpdate,"A successful strike must publish an impact event.");
  game.ExecuteCommand({},.01f);
  check(!game.State().Enemies()[0].damagedThisUpdate,"An impact event must not repeat on the next update.");
  for(int i=0;i<36;++i) game.ExecuteCommand({},.01f);
  strike.nextTarget=false; strike.ability=1; game.ExecuteCommand(strike,.01f);
  for(int i=0;i<5;++i) game.ExecuteCommand({},.05f);
  const float beforeHit=game.EnemyAnimation(0).hit,health=game.State().Enemies()[0].health;
  auto splitFixture=std::make_unique<Game>();auto& split=*splitFixture;Require(split.RestoreSnapshot(duel),"Split recoil fixture must load.");
  rpg::Command splitStrike;splitStrike.nextTarget=true;splitStrike.ability=0;
  split.ExecuteCommand(splitStrike,.01f);
  for(int i=0;i<55;++i)split.ExecuteCommand({},.01f);
  splitStrike.nextTarget=false;splitStrike.ability=1;split.ExecuteCommand(splitStrike,.01f);
  for(int i=0;i<5;++i)split.ExecuteCommand({},.05f);
  for(int i=0;i<50;++i) split.ExecuteCommand({},.001f);
  game.ExecuteCommand({},.05f);
  Require(beforeHit>0 && game.State().Enemies()[0].health<health,"Second-hit fixture must damage a living enemy.");
  check(game.State().Enemies()[0].damagedThisUpdate,"A second strike must publish its own impact event.");
  rpg::Simulation restored;
  const auto hitSave=game.State().Save();
  Require(restored.Load(hitSave),"Impact-time save must load.");
  check(restored.Save()==hitSave && !restored.Enemies()[0].damagedThisUpdate && !restored.DamagedThisUpdate(),
    "Transient impact events must not enter the save format or replay on load.");
  check(std::abs(game.EnemyAnimation(0).hit-split.EnemyAnimation(0).hit)<.0001f,
    "A longer frame must preserve recoil at the actual second contact, matching split updates.");
  float secondAge=-1;
  for(std::size_t i=0;i<game.State().VisualEventCount();++i) {
    const auto& event=game.State().VisualEvents()[i];
    if(event.actor==game.State().Enemies()[0].id && event.kind==rpg::CombatVisualKind::HeavyHit)secondAge=event.elapsed;
  }
  Require(secondAge>=0,"Second heavy contact must expose its sub-frame age");
  for(float left=animation::ClassImpact(rpg::ClassId::Warrior,true).peak-secondAge;left>1e-7f;) {
    const float dt=std::min(.05f,left);game.ExecuteCommand({},dt);left-=dt;
  }
  check(game.EnemyAnimation(0).hit>.98f,"The second impact must reach its own recoil peak.");
  game.ExecuteCommand(strike,.01f);
  check(!game.State().Enemies()[0].damagedThisUpdate,"A rejected cooldown command must not emit a damage event.");

  const char* fatal="MEDITERRANEAN 3\n-4 5.8 5 0 0 0\n2 0 0 0\n0\n0 0 0 0\n"
    "100 -4 7 80 0 0 1 0.25 3.14159265\n101 4 9 80 0 0 0 0 0\n102 0 12 120 0 0 0 0 0\n";
  Require(game.RestoreSnapshot(fatal),"Fatal counterattack fixture must load.");
  strike.nextTarget=true; strike.ability=0; game.ExecuteCommand(strike,.01f);
  for (int i=0;i<6;++i) game.ExecuteCommand({},.05f);
  Require(game.State().Health()==0 && game.State().Enemies()[0].hitFlash>0,
    "Fatal counterattack must leave a living enemy with an unfinished damage flash.");
  for (int i=0;i<40;++i) game.ExecuteCommand({},.05f);
  check(game.EnemyAnimation(0).hit==0,"A frozen damage flash after player defeat must not replay recoil forever.");
  check(game.State().Enemies()[0].hitFlash==0,"Enemy damage tint must fade after player defeat.");
  check(game.EnemyPose(0).attack<.0001f,
    "A living enemy's finishing strike must settle after player defeat, not freeze at full extension.");
  const auto defeatedSave=game.State().Save();
  Require(game.RestoreSnapshot(defeatedSave),"Defeated encounter must reload.");
  check(game.EnemyPose(0).attack==0,
    "Loading a defeated encounter must not restore a frozen enemy strike pose.");
  check(!game.State().DamagedThisUpdate() && !game.State().Enemies()[0].damagedThisUpdate,
    "Defeat updates must clear old impact events.");

  const float expected=animation::Gesture(.8f-.6f,.09f,.42f);
  for (int hz : {30,60,144,0}) {
    game.Initialize(); rpg::Command jump; jump.jump=true;
    double elapsed=0; int steps=0,contacts=0;
    while (elapsed<.8-1e-8) {
      const double varied[]={.05,.004,.011,.027};
      const float dt=static_cast<float>(std::min(hz?1.0/hz:varied[steps++%4],.8-elapsed));
      game.ExecuteCommand(elapsed==0?jump:rpg::Command{},dt); elapsed+=dt;
      if (game.State().LandingSpeed()>0) {
        ++contacts;
        check(std::abs(elapsed-game.State().LandingElapsed()-.6)<.00001 &&
          std::abs(game.State().LandingSpeed()-7.2f)<.0001f,
          "Ground contact must report the actual impact time and speed.");
        const auto landingSave=game.State().Save();
        Require(restored.Load(landingSave),"Landing-time save must load.");
        check(restored.Save()==landingSave && restored.LandingSpeed()==0 && restored.LandingElapsed()==0,
          "Loading must discard the last frame's landing event.");
      }
    }
    check(contacts==1,"Each jump must emit exactly one landing event, including uneven steps.");
    const float actual=game.PlayerAnimation().landing;
    std::cout<<"Landing at 0.8 s / "<<hz<<" Hz: "<<actual<<" (expected "<<expected<<")\n";
    check(std::abs(actual-expected)<.001f,"Landing timing and impact strength must not depend on frame rate.");
  }
  Require(passed,"Animation transition regressions failed.");
}
}
int main() {
  StandingTransferChecks();
  CloakInertiaChecks();
  ClassContactRegressions();
  {
    const auto bytes=playerclips::EmbeddedBytes();
    Require(playerclips::Decode(bytes).size()==unsigned(playerclips::Clip::Count),"All Blender player action and gait clips must be embedded");
    for(auto length : {std::size_t(0),std::size_t(12),bytes.size()-1}) {
      bool rejected=false;
      try { playerclips::Decode(bytes.substr(0,length)); } catch(const std::exception&) { rejected=true; }
      Require(rejected,"Truncated player motion must be rejected");
    }
    for(bool heavy : {false,true}) {
      const auto clip=heavy?playerclips::Clip::Overhead:playerclips::Clip::Slash;
      const auto& track=playerclips::Collection()[unsigned(clip)];
      Require(std::abs(playerclips::AttackPhase(clip,combat::Contact(heavy),combat::StrokeStart(heavy),combat::Contact(heavy),combat::Duration(heavy))-track.contact)<1e-6f,
        "Blender contact must follow the authoritative combat clock");
      const auto posed=[&](float phase) {
        animation::Sample s;s.authoredGait=true;s.authoredEquipment=playerclips::Equipment::Sword;
        s.authoredStrike=playerclips::Sample(clip,phase);s.authoredStrikeWeight=1;
        s.authoredStrikeHeavy=heavy;s.authoredStrikePhase=phase;
        return BuildCharacterPose(0,0,false,s);
      };
      // PCL3 carries chest/pelvis rotation separately from local hand offsets.
      // Check the actual retargeted wrist and tip, not one additive channel.
      const auto load=posed(track.load),contact=posed(track.contact);
      std::cout<<"Imported strike "<<heavy<<": wrist "<<Distance(load.arms[1].end,contact.arms[1].end)
        <<", tip "<<Distance(load.WeaponPoint(.96f),contact.WeaponPoint(.96f))<<'\n';
      Require(Distance(load.arms[1].end,contact.arms[1].end)>.10f &&
        Distance(load.WeaponPoint(.96f),contact.WeaponPoint(.96f))>.40f,
        "Retargeted weapon and wrist must travel through the strike");
    }
    Require(Distance(playerclips::Sample(playerclips::Clip::Jump,.3f).feet[0],playerclips::Sample(playerclips::Clip::Jump,.6f).feet[0])>.01f,
      "Imported jump must contain articulated foot motion");
  }
  for(float side:{-1.f,1.f}) {
    float reference=0;
    for(int hz:{30,60,144,1000}) {
      animation::State reaction;reaction.ApplyImpact(0,side);
      for(int frame=0;frame<hz;++frame) reaction.Update(1.f/hz,0,0,0,true,0);
      Require(std::abs(reaction.pose.hitSide)<.0001f,"Directional recoil must settle");
      reaction.Reset();reaction.ApplyImpact(0,side);
      // Equal-time sampling, including a short final step.
      float time=0;
      while(time<.1f) {const float dt=std::min(1.f/hz,.1f-time);reaction.Update(dt,0,0,0,true,0);time+=dt;}
      Require(reaction.pose.hitSide*side>.8f,"Side impact must produce a signed shoulder response");
      if(reference!=0) Require(std::abs(reaction.pose.hitSide-reference)<.0001f,"Directional impact depends on refresh rate");
      reference=reaction.pose.hitSide;
      const float before=reaction.pose.hitSide;reaction.ApplyImpact(0,-side);
      Require(std::abs(reaction.pose.hitSide-before)<.00001f,"Opposing contact must preserve the existing recoil at onset");
      reaction.Update(.05f,0,0,0,true,0);
      Require(std::isfinite(reaction.pose.hitSide) && std::abs(reaction.pose.hitSide)<=1,"Repeated reactions must remain bounded");
      reaction.Update(.01f,0,0,0,false,0);Require(reaction.pose.hitSide==0,"Defeat must clear directional recoil");
    }
  }
  float referenceLag=0,referenceLean=0;
  for(int hz:{1000,144,60,30}) {
    animation::LocomotionController turn;
    const auto advance=[&](float duration,float rate,bool grounded) {
      for(float age=0;age<duration-1e-6f;) {
        const float dt=std::min(1.f/hz,duration-age);
        turn.Update(dt,grounded?2.f*dt:0,1,0,rate,grounded,0,0,true);age+=dt;
        Require(std::abs(turn.turnLag)<=.141f && std::abs(turn.turnLean)<=.073f,
          "Turn inertia must stay within the authored rig range");
      }
    };
    advance(.3f,3,true);advance(.17f,-3,true);
    if(hz==1000) {referenceLag=turn.turnLag;referenceLean=turn.turnLean;}
    else Require(std::abs(turn.turnLag-referenceLag)<.0001f && std::abs(turn.turnLean-referenceLean)<.0001f,
      "Turn inertia must agree across frame rates at equal elapsed time");
    Require(turn.turnLag>0 && turn.turnLean>0,"Reversing a turn must reverse its shoulder lag and bank");
    const float before=turn.turnLag;
    turn.Update(.001f,0,0,0,0,false,2,.1f,true);
    Require(std::abs(turn.turnLag-before)<.002f,"Takeoff must release turn inertia without snapping");
    advance(1.f,0,false);
    Require(std::abs(turn.turnLag)<.00001f && std::abs(turn.turnLean)<.00001f,"Turn inertia must settle after turning stops");
    turn.Update(.01f,0,0,0,0,true,0,0,false);
    Require(turn.turnLag==0 && turn.turnLean==0,"Defeat must clear turn inertia");
  }
  for(bool heavy:{false,true}) {
    animation::State state;state.pose.attackSeconds=combat::StrokeStart(heavy);state.pose.heavyAttack=heavy;
    state.SettleWeapon(.001f,true);
    const auto before=BuildCharacterPose(0,0,false,state.pose);
    state.pose.attackSeconds=-1;state.SettleWeapon(.001f,true);
    const auto after=BuildCharacterPose(0,0,false,state.pose);
    Require(Distance(before.arms[1].end,after.arms[1].end)<.001f,
      "Cancelling a loaded stroke must not teleport the weapon hand to idle");
    Require(state.pose.attackSeconds<0 && state.pose.carriedAttackSeconds==combat::StrokeStart(heavy),
      "Cancellation must retain a frozen pose without advancing to phantom contact");
    for(int i=0;i<160;++i) state.SettleWeapon(.001f,true);
    Require(state.pose.carriedAttackWeight==0,"Cancelled weapon must settle fully within 160 ms");
  }
  // Enrage cooldowns and interruption lockouts must never masquerade as an
  // animation clock. Only accepted release events start follow-through.
  for(int hz:{30,60,144,1000}) {
    auto bossFixture=std::make_unique<Game>();auto& boss=*bossFixture;boss.Initialize();
    auto& foes=const_cast<std::vector<rpg::Enemy>&>(boss.State().Enemies());
    for(auto& foe:foes) {foe.health=0;foe.state=rpg::EnemyState::Dead;}
    auto& foe=foes[0];foe.kind=rpg::EnemyKind::Captain;foe.rank=1;
    foe.health=foe.MaxHealth()*.3f;foe.position=foe.home={0,-6};
    foe.state=rpg::EnemyState::Pursuing;foe.facing=3.14159265f;foe.windup=.01f;
    boss.ExecuteCommand({},.01f);
    Require(std::abs(boss.EnemyAnimation(0).attackSeconds-combat::Contact(true))<.0001f,
      "Enraged boss release must begin at contact rather than skip recovery");
    for(float t=0;t<.12f-1e-6f;) {
      const float dt=std::min(1.f/hz,.12f-t);boss.ExecuteCommand({},dt);t+=dt;
    }
    Require(std::abs(boss.EnemyAnimation(0).attackSeconds-(combat::Contact(true)+.12f))<.0001f,
      "Boss recovery clock must advance consistently at different frame rates");
    foe.health=foe.MaxHealth();foe.attackCooldown=.5f;
    boss.ExecuteCommand({},.001f);
    Require(std::abs(boss.EnemyAnimation(0).attackSeconds-(combat::Contact(true)+.121f))<.0001f,
      "Health/cooldown changes must not jump an existing recovery pose");
    auto interruptedFixture=std::make_unique<Game>();auto& interrupted=*interruptedFixture;interrupted.Initialize();
    auto& stopped=const_cast<std::vector<rpg::Enemy>&>(interrupted.State().Enemies())[0];
    stopped.attackCooldown=.8f;stopped.windup=0;
    interrupted.ExecuteCommand({},.01f);
    Require(interrupted.EnemyAnimation(0).attackSeconds<0,
      "An interruption lockout without a release must not fabricate a swing");
  }
  // A direction reversal must retain blend velocity at the input edge. The
  // previous first-order filter immediately changed its slope by ~14/s.
  animation::LocomotionController blend;
  for(int i=0;i<1000;++i) blend.Update(.001f,.002f,1,0,0,true,0,0,true);
  const float oldWeight=blend.weights[0];
  blend.Update(.0001f,.0002f,-1,0,0,true,0,0,true);
  Require(std::abs(blend.weights[0]-oldWeight)/.0001f<.1f,
    "Reversal must begin with a continuous blend slope");
  for(int i=0;i<250;++i) blend.Update(.001f,.002f,-1,0,0,true,0,0,true);
  Require(blend.weights[1]>.98f,"Smooth reversal must remain responsive within 250 ms");
  RepeatTakeoffRegressions();
  ClipLibraryRegressions();
  ContactAndWeaponRegressions();
  TransitionRegressions();
  LocomotionContinuityRegressions();
  {
    auto jumperFixture=std::make_unique<Game>();auto& jumper=*jumperFixture; jumper.Initialize(); rpg::Command walk; walk.movement={0,1};
    for(int i=0;i<19;++i) jumper.ExecuteCommand(walk,1.f/60);
    const auto grounded=BuildCharacterPose(0,jumper.PlayerPose().gait,false,jumper.PlayerAnimation());
    walk.jump=true; jumper.ExecuteCommand(walk,.001f);
    const auto airborne=BuildCharacterPose(0,jumper.PlayerPose().gait,false,jumper.PlayerAnimation());
    Require(!jumper.PlayerAnimation().feetActive && jumper.PlayerAnimation().departure>.99f,
      "Takeoff must immediately release contacts but retain the departing stride");
    for(int i=0;i<2;++i) Require(Distance(grounded.legs[i].end,airborne.legs[i].end)<.025f,
      "A running jump must not snap the feet into a generic airborne pose");
    walk.jump=false;
    for(int i=0;i<10;++i) jumper.ExecuteCommand(walk,.02f);
    Require(jumper.PlayerAnimation().departure==0,"The takeoff blend must finish while still in flight");
    jumper.RestoreSnapshot(jumper.State().Save());
    Require(jumper.PlayerAnimation().departure==0 && !jumper.PlayerAnimation().feetActive,
      "Loading cannot retain a previous jump's departing foot arrangement");
  }
  // Cloth follows motion with inertia and settles independently of rendering.
  // Compare a complete accelerate / air / stop timeline at equal wall time.
  animation::Sample clothReference;
  for (int hz : {30,60,144}) {
    animation::State state;
    for (int i=0;i<hz;++i) state.Update(1.f/hz,0,0,7.f/hz,true,0);
    Require(state.pose.clothBack>.25f && state.pose.clothBack<.28f,"Running must lift the free cloak hem");
    const float before=state.pose.clothBack;
    state.Update(.001f,.5f,5,0,true,0);
    Require(std::abs(before-state.pose.clothBack)<.001f,"A takeoff cannot snap the cloth to its new flow target");
    for (int i=0;i<hz;++i) state.Update(1.f/hz,0,0,0,true,0);
    Require(std::abs(state.pose.clothBack-.025f)<.0001f,"Stopped cloth must return to its hanging rest shape");
    if (hz==30) clothReference=state.pose;
    else Require(std::abs(state.pose.clothSide-clothReference.clothSide)<.001f &&
      std::abs(state.pose.clothBack-clothReference.clothBack)<.0001f,"Cloth must agree across update rates");
    state.Reset();
    Require(state.pose.clothSide==0 && state.pose.clothBack==0 && state.clothSideVelocity==0 && state.clothBackVelocity==0,
      "Reload/reset must discard cloth momentum");
  }
  for (float support : {-1.f,0.f,1.f}) for(float bank : {-1.f,0.f,1.f}) {
    animation::Sample sample; sample.feetActive=true; sample.support=support; sample.bank=bank;
    sample.feet[0]={-.18f,.17f,0,0}; sample.feet[1]={.18f,.17f,0,0};
    const auto pose=BuildCharacterPose(0,0,true,sample);
    for(int side=0;side<2;++side) {
      Require(Distance(pose.legs[side].end,{side==0?-.18f:.18f,.17f,0})<.0001f,
        "Banking and weight transfer must preserve both planted contacts");
      Require(Distance(pose.arms[side].root,pose.UpperPoint({side==0?-CharacterPose::shoulderHalfWidth:CharacterPose::shoulderHalfWidth,1.43f,0}))<.0001f,
        "Torso roll must keep the shoulders attached");
    }
    const auto x=pose.UpperDirection({1,0,0}),y=pose.UpperDirection({0,1,0});
    Require(std::abs(x.x*y.x+x.y*y.y+x.z*y.z)<.0001f,"Torso rotation must remain orthogonal");
  }
  for(int hz : {30,60,144}) {
    auto casterFixture=std::make_unique<Game>();auto& caster=*casterFixture;
    Require(caster.RestoreSnapshot("MEDITERRANEAN 3\n3 -10 50 0 0 0\n2 0 0 0\n0\n0 0 0 0\n"
      "100 -4 7 80 0 0 0 0 0\n101 4 9 80 0 0 0 0 0\n102 0 12 120 0 0 0 0 0\n"),"Cast fixture must load");
    rpg::Command mend; mend.ability=3; caster.ExecuteCommand(mend,.01f);
    Require(caster.State().Health()==50 && caster.State().Barrier()==30,"Defensive gesture must not heal the warrior");
    float elapsed=0;
    while(elapsed<.36f-1e-6f) {
      const float dt=std::min(1.f/hz,.36f-elapsed); caster.ExecuteCommand(mend,dt); elapsed+=dt;
    }
    Require(std::abs(caster.PlayerAnimation().cast-animation::Gesture(.36f,.18f,.72f))<.0001f,
      "Cast recovery must agree across frame rates; rejected cooldown input must not restart it");
    const auto pose=BuildCharacterPose(0,0,false,caster.PlayerAnimation());
    Require(pose.arms[0].end.y>1.2f,"Iron guard must raise an unshielded forearm");
    const auto save=caster.State().Save();
    Require(caster.RestoreSnapshot(save) && caster.PlayerAnimation().cast==0,"Loading must clear the casting gesture");
    for(int i=0;i<hz;++i) caster.ExecuteCommand({},1.f/hz);
    Require(caster.PlayerAnimation().cast==0,"An inactive spell must not replay its gesture");
  }
  Require(animation::Gesture(.0001f,.09f,.42f)/.0001f<.04f &&
    animation::Gesture(.4199f,.09f,.42f)/.0001f<.01f,
    "Landing compression must start and end without an abrupt pose velocity");
  const auto neutral=BuildCharacterPose(0,0,false),tinyStep=BuildCharacterPose(0,.0001f,false);
  Require((tinyStep.legs[1].end.y-neutral.legs[1].end.y)/.0001f<.001f,
    "Foot lift must begin with zero slope at the grounded half of the stride.");
  animation::State lowAir,highAir;
  lowAir.airBlend=highAir.airBlend=1;
  lowAir.Update(.001f,.2499f,0,0,true,0); highAir.Update(.001f,.25f,0,0,true,0);
  Require((highAir.pose.air-lowAir.pose.air)/.0001f<.1f,
    "Air pose must join its full-height plateau without a sharp velocity corner.");
  // Fixed-length joints, planted idle/landing ankles and attached weapon safety
  // across extreme combinations, including simultaneous attack and impact.
  for (float air : {0.f,.5f,1.f}) for (float rise : {-1.f,0.f,1.f})
    for (float landing : {0.f,1.f}) for (float hit : {0.f,1.f}) for (float breath : {-1.f,1.f})
    for (float gait : {-1.f,0.f,1.f}) for (float swing : {0.f,.5f,1.f}) for (bool shield : {false,true})
    for (float lean : {-1.f,0.f,1.f}) for(float cast : {0.f,1.f}) {
    animation::Sample sample{breath,breath,air,rise,landing,hit,1}; sample.lean=lean; sample.cast=cast;
    const auto pose=BuildCharacterPose(swing,gait,shield,sample);
    for (int side=0;side<2;++side) {
      const auto& arm=pose.arms[side]; const auto& leg=pose.legs[side];
      Require(Finite(arm.root) && Finite(arm.joint) && Finite(arm.end) && Finite(leg.joint) && Finite(leg.end),"Animation produced a non-finite joint.");
      Require(std::abs(Distance(arm.root,arm.joint)-CharacterPose::upperArm)<.0001f &&
        std::abs(Distance(arm.joint,arm.end)-CharacterPose::forearm)<.0001f &&
        std::abs(Distance(leg.root,leg.joint)-CharacterPose::thigh)<.0001f &&
        std::abs(Distance(leg.joint,leg.end)-CharacterPose::shin)<.0001f,"Animation stretched a limb.");
      Require(leg.end.y>=.1699f,"Animation pushed a foot below the standing floor.");
      if (air==0 && gait==0) Require(std::abs(leg.end.y-.17f)<.0001f,"Idle/landing ankle must stay grounded while the knees bend.");
    }
    Require(std::abs(Distance(pose.weaponDirection,{0,0,0})-1)<.0001f,"Weapon orientation lost normalization.");
    Require(pose.arms[1].end.y+pose.weaponDirection.y*.96f>.08f,"Animation drove the sword tip through the floor.");
    const auto shoulder=pose.UpperPoint({CharacterPose::shoulderHalfWidth,1.43f,0});
    Require(Distance(shoulder,pose.arms[1].root)<.0001f,"Torso transform detached the arm root.");
  }
  for (float invalid : {std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity(),-100.f,100.f}) {
    const auto pose=BuildCharacterPose(invalid,invalid,true,{invalid,invalid,invalid,invalid,invalid,invalid,invalid});
    Require(Finite(pose.arms[0].end) && Finite(pose.legs[1].end) && Finite(pose.UpperPoint({0,1.76f,0})),"Invalid animation channels must sanitize safely.");
  }
  // Full dash and braking poses retain fixed limbs and a clear weapon tip.
  for (float phase : {0.f,.1f,.22f,.45f,.68f,.9f,1.f}) for (bool shield : {false,true})
    for (float air : {0.f,1.f}) for (float impact : {0.f,1.f}) for (float swing : {0.f,1.f}) {
    animation::Sample sample; sample.dash=motion::DashSpeed(phase);
    sample.dashBrake=animation::DashBrake(phase); sample.dashPhase=phase;
    sample.dashLoad=animation::Gesture(phase,.10f,.32f); sample.dashImpact=impact; sample.air=air; sample.cast=1;
    const auto pose=BuildCharacterPose(swing,0,shield,sample);
    for (int side=0;side<2;++side) {
      const auto& leg=pose.legs[side]; const auto& arm=pose.arms[side];
      Require(Finite(leg.end) && Finite(arm.end) && leg.end.y>=.1699f,"Burst poses must remain finite and above the floor");
      Require(std::abs(Distance(leg.root,leg.joint)-CharacterPose::thigh)<.0001f &&
        std::abs(Distance(leg.joint,leg.end)-CharacterPose::shin)<.0001f &&
        std::abs(Distance(arm.root,arm.joint)-CharacterPose::upperArm)<.0001f &&
        std::abs(Distance(arm.joint,arm.end)-CharacterPose::forearm)<.0001f,"Dash poses must not stretch limbs");
    }
    Require(pose.WeaponPoint(.96f).y>.08f,"The forward lean must keep the blade out of the floor");
  }
  // Inspect the entire authored melee arc, including the transition to idle.
  for(bool heavy : {false,true}) for(bool shield : {false,true}) {
    animation::Sample contact; contact.attackSeconds=combat::Contact(heavy); contact.heavyAttack=heavy;
    const auto blade=BuildCharacterPose(0,0,shield,contact).WeaponPoint(.75f);
    Require(blade.y>.85f && blade.y<1.6f && blade.z>.6f,
      "At authoritative contact the blade must reach forward at torso height");
    auto previous=BuildCharacterPose(0,0,shield);
    float largestTwist=0;
    for(int frame=0;frame<=800;++frame) {
      animation::Sample sample; sample.attackSeconds=frame*.001f; sample.heavyAttack=heavy;
      const auto pose=BuildCharacterPose(0,0,shield,sample);
      largestTwist=std::max(largestTwist,std::abs(pose.upperYaw));
      Require(Distance(pose.WeaponPoint(.96f),previous.WeaponPoint(.96f))<.055f,
        "The weapon arc must remain continuous at wind-up, contact and recovery boundaries");
      for(int side=0;side<2;++side) {
        const auto& arm=pose.arms[side];
        Require(Finite(arm.end) && std::abs(Distance(arm.root,arm.joint)-CharacterPose::upperArm)<.0001f &&
          std::abs(Distance(arm.joint,arm.end)-CharacterPose::forearm)<.0001f,"Timed attacks must preserve arm lengths");
        Require(pose.legs[side].end.y>=.1699f,"Attack load must keep feet above the ground");
      }
      Require(pose.WeaponPoint(.96f).y>.08f,"Timed weapon strokes must clear the floor");
      previous=pose;
    }
    Require(largestTwist>.30f,"Melee must involve the torso, not just a raised forearm");
  }
  // Breathing and the half-frequency sway must not snap at a phase wrap.
  for (float time : {motion::tau/1.8f,motion::tau*2/1.8f,100.f}) {
    const auto before=animation::Idle(time-.0001f,1.7f),after=animation::Idle(time+.0001f,1.7f);
    Require(std::abs(before.breath-after.breath)<.001f && std::abs(before.sway-after.sway)<.001f,"Idle animation snaps at a phase boundary.");
  }
  animation::Sample idleReference;
  for (int hz : {30,60,144}) {
    animation::State state;
    for (int i=0;i<hz*8;++i) state.Update(1.f/hz,0,0,0,true,0);
    if (hz!=30) Require(std::abs(state.pose.breath-idleReference.breath)<.0001f &&
      std::abs(state.pose.sway-idleReference.sway)<.0001f,"Idle rate depends on frame rate.");
    idleReference=state.pose;
    auto gameFixture=std::make_unique<Game>();auto& game=*gameFixture; game.Initialize(); rpg::Command jump; jump.jump=true;
    bool rising=false,falling=false,landed=false; float peakLanding=0;
    for (int i=0;i<hz*2;++i) {
      game.ExecuteCommand(i==0?jump:rpg::Command{},1.f/hz);
      const auto sample=game.PlayerAnimation();
      if (game.State().Height()>.3f && game.State().VerticalSpeed()>1) rising=rising || sample.air>.1f;
      if (game.State().Height()>.3f && game.State().VerticalSpeed()<-1) falling=falling || sample.rise<0;
      if (i>hz/2 && game.State().Height()==0) {
        landed=true; Require(sample.air==0,"Grounded character retained floating jump feet.");
        peakLanding=std::max(peakLanding,sample.landing);
      }
    }
    Require(rising && falling && landed && peakLanding>.9f && peakLanding<=1,"Jump must traverse rise, fall and bounded landing compression.");
    Require(game.PlayerAnimation().landing==0 && game.PlayerAnimation().air==0,"Landing must settle completely.");
    const auto save=game.State().Save();
    game.ExecuteCommand(jump,.05f); Require(game.PlayerAnimation().air>0,"Takeoff must start the air pose.");
    Require(game.RestoreSnapshot(save) && game.PlayerAnimation().air==0 && game.PlayerAnimation().landing==0 &&
      game.PlayerAnimation().hit==0 && game.State().Save()==save,"Load must reset animation without modifying durable progress.");
    game.ExecuteCommand(jump,.05f); rpg::Command restart; restart.restart=true; game.ExecuteCommand(restart,.05f);
    Require(game.PlayerAnimation().air==0 && game.PlayerAnimation().travel==0,"Restart must discard the previous pose.");
  }
  animation::State hit;
  for(int hz : {30,60,144}) {
    auto weightedFixture=std::make_unique<Game>();auto& weighted=*weightedFixture; weighted.Initialize(); rpg::Command run; run.movement={0,1};
    weighted.ExecuteCommand(run,1.f/hz);
    Require(weighted.PlayerAnimation().lean>0,"Acceleration must lean into forward travel");
    for(int i=0;i<hz;++i) weighted.ExecuteCommand(run,1.f/hz);
    for(int i=0;i<hz/10;++i) weighted.ExecuteCommand({},1.f/hz);
    Require(weighted.PlayerAnimation().lean<0,"Braking must counterbalance forward momentum");
    const auto snapshot=weighted.State().Save();
    Require(weighted.RestoreSnapshot(snapshot) && weighted.PlayerAnimation().lean==0,"Loading must reset inertial lean");
    rpg::Command jump; jump.jump=true; float peakHeight=0,peakCamera=0;
    for(int i=0;i<hz*2;++i) {
      weighted.ExecuteCommand(i==0?jump:rpg::Command{},1.f/hz);
      peakHeight=std::max(peakHeight,weighted.State().Height());
      peakCamera=std::max(peakCamera,weighted.CameraHeight());
    }
    Require(peakHeight>1 && peakCamera>1.6f && peakCamera<1.8f,
      "Jump camera must retain some vertical tracking without following the full jump arc");
    Require(std::abs(weighted.CameraHeight()-1.4f)<.0001f,"Jump camera must settle back to its ground target");
  }
  hit.Update(.01f,0,0,0,true,0); hit.ApplyImpact(0);
  for (int i=0;i<5;++i) hit.Update(.01f,0,0,0,true,0);
  Require(hit.pose.hit>.98f,"A hit must produce a bounded recoil peak.");
  for (int i=0;i<100;++i) hit.Update(.01f,0,0,0,true,0);
  Require(hit.pose.hit==0,"Old hit flash must not keep retriggering recoil.");
  hit.Update(.01f,0,0,0,true,0); hit.ApplyImpact(0); hit.Update(.05f,0,0,0,true,0);
  Require(hit.pose.hit>.98f,"A new hit must retrigger after recovery.");
  for (int i=0;i<2;++i) {
    hit.Update(.01f,0,0,0,true,0);
    const float recoil=hit.pose.hit; hit.ApplyImpact(0);
    Require(hit.hitAge==0 && hit.pose.hit==recoil,
      "A new impact must retain the recoil at contact, including consecutive hits");
  }
  const auto unchanged=hit.pose;
  for (float dt : {0.f,-1.f,std::numeric_limits<float>::quiet_NaN()}) hit.Update(dt,1,6,1,true,1);
  for (float elapsed : {-1.f,std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()}) hit.ApplyImpact(elapsed);
  Require(hit.pose.hit==unchanged.hit && hit.pose.air==unchanged.air,"Invalid elapsed time must not advance animation.");
  hit.Update(.01f,0,0,0,false,1);
  Require(hit.pose.hit==0 && hit.pose.breath==0 && hit.pose.landing==0,"Defeat must clear reactions and breathing.");
  animation::State repeatJump;
  repeatJump.Update(.01f,0,0,0,true,0,7.2f); repeatJump.Update(.05f,0,0,0,true,0);
  repeatJump.Update(.04f,0,0,0,true,0);
  Require(repeatJump.pose.landing>.8f,"Landing fixture must compress.");
  repeatJump.Update(.01f,0,7.2f,0,true,0);
  Require(repeatJump.pose.landing>.8f && repeatJump.landingStrength==0,
    "Takeoff must discard the old impact event while retaining its visible crouch for release");
  for(int i=0;i<15;++i) repeatJump.Update(.01f,.5f,4,0,true,0);
  Require(repeatJump.pose.landing==0,"The departing crouch must settle promptly during ascent");
  repeatJump.Reset(); repeatJump.Update(.01f,.01f,7,0,true,0,7.2f,.001f);
  Require(repeatJump.pose.landing==0,"Buffered contact/takeoff with no visible crouch must not add an airborne impact pose");
  const char* encounter="MEDITERRANEAN 3\n-4 5.8 100 0 0 0\n2 0 0 0\n0\n0 0 0 0\n"
    "100 -4 7 80 0 0 1 0 3.14159265\n101 4 9 80 0 0 0 0 0\n102 0 12 120 0 0 0 0 0\n";
  auto gameFixture=std::make_unique<Game>();auto& game=*gameFixture; rpg::Simulation reference;
  Require(game.RestoreSnapshot(encounter) && reference.Load(encounter),"Animation encounter fixture must load.");
  bool enemyRecoil=false,playerRecoil=false;
  for (int i=0;i<180;++i) {
    rpg::Command command; if (i==0) command.nextTarget=true; if (i==1) command.ability=0;
    const float previousHealth=game.State().Health();
    game.ExecuteCommand(command,1.f/60); reference.Update(1.f/60,command);
    Require(game.State().DamagedThisUpdate()==(game.State().Health()<previousHealth),
      "Player damage events must match actual hits, not the duration of the flash.");
    Require(game.State().Save()==reference.Save(),"Animation must not change authoritative combat or persistent state.");
    Require(game.EnemyPose(0).facing==game.State().Enemies()[0].facing,"Recoil must not rotate the committed attack cone.");
    enemyRecoil=enemyRecoil || game.EnemyAnimation(0).hit>.5f;
    playerRecoil=playerRecoil || game.PlayerAnimation().hit>.5f;
  }
  Require(enemyRecoil,"Real enemy damage must reach the animation layer.");
  Require(playerRecoil,"Real player damage must reach the animation layer.");
  std::cout<<"PASS: animation layers, fixed joints, floor/weapon clearance, phase continuity, jump/landing, recoil and reset lifecycle.\n";
}
