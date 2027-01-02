#pragma once
#include "engine/CreatureRig.h"
#include "engine/WolfAnimation.h"
#include "game/Motion.h"
#include "game/CreatureContacts.h"

namespace presentation {
class QuadrupedContacts {
 struct Foot {
   DirectX::XMFLOAT3 anchor{},from{};
   float weight=0,step=-1;
   bool planted=false,transfer=false;
 };
 std::array<Foot,4> feet_{};
 bool ready_=false;
 rpg::Vec2 previousPosition_{};
public:
 std::array<CreatureContact,4> events{};
 unsigned count=0;
 void Reset() {*this={};}
 static bool Stance(authored::Asset asset,unsigned leg,float phase,float travel) {
   float offset=0,stance=.6f;
   if(asset==authored::Asset::Wolf) {
     const auto blend=authored::wolf::Blend(travel);
     const auto profile=[&](unsigned clip) {
       const float walk[]={0,.5f,.25f,.75f},trot[]={0,.5f,.5f,0},gallop[]={0,.12f,.53f,.65f};
       return std::pair<float,float>{clip==1?walk[leg]:clip==2?trot[leg]:gallop[leg],clip==1?.68f:clip==2?.54f:.34f};
     };
     auto a=profile(blend.first),b=profile(blend.second);
     float difference=std::remainder(b.first-a.first,1.f);
     offset=a.first+difference*blend.blend;stance=a.second+(b.second-a.second)*blend.blend;
   } else {
     // The boar's sinusoidal leg swing reaches forward at a quarter cycle.
     // Plant during its backward sweep, not while the hoof travels forward.
     offset=leg==0 || leg==3?.75f:.25f;stance=.5f;
   }
   const float cycle=phase/motion::tau+offset;
   return cycle-std::floor(cycle)<stance;
 }
 template<class Height> void Update(float dt,authored::Asset asset,rpg::EntityId id,rpg::Vec2 position,float yaw,
    float phase,float travel,float speed,const visual::BodyPalette& base,authored::Gesture& gesture,Height height,
    float landingTime=-1.f,bool charge=false,float supportWeight=1.f) {
   count=0;if(!std::isfinite(dt)||dt<=0)return;
   const float c=std::cos(yaw),s=std::sin(yaw),ground=height(position);
   const bool wolf=asset==authored::Asset::Wolf;
   const float sole=wolf?.065f:.08f;
   const auto& clip=gesture.beast;
   const bool authored=clip.Active();
   const bool moving=speed>.10f;
   const bool returning=authored && landingTime>=0;
   const float anchorLimit=returning?(wolf?.226f:.32f):.19f;
   const auto stance=[&](unsigned i){return authored?clip.Stance(i):Stance(asset,i,phase,travel);};
   const bool jump=ready_ && std::hypot(position.x-previousPosition_.x,position.z-previousPosition_.z)>.85f;
   if(jump)Reset();
   std::array<DirectX::XMFLOAT3,4> points{};
   for(unsigned i=0;i<4;++i) {
     const auto paw=authored::quadruped::Paw(base,asset,i);
     points[i]={position.x+c*paw.x+s*paw.z,ground+paw.y,position.z-s*paw.x+c*paw.z};
   }
   if(!ready_) {
     for(unsigned i=0;i<4;++i) {
       auto& f=feet_[i];f.anchor=points[i];
       f.anchor.y=height({f.anchor.x,f.anchor.z})+sole;
       f.planted=!moving || stance(i);f.weight=0;
     }
     ready_=true;previousPosition_=position;
   }
   bool adjusting=false;for(const auto& f:feet_)adjusting|=f.step>=0;
   for(unsigned i=0;i<4;++i) {
     auto& f=feet_[i];const auto raw=points[i];
     // A stationary collider can still be stepping into a bite. Release a
     // paw when the authored combat performance lifts it off the terrain.
     const float clearance=raw.y-height({raw.x,raw.z})-sole;
     const bool action=authored && (clip.attack.weight>.05f || clip.reaction.weight>.05f);
     const bool lifted=action && (clip.lift>.018f || clearance>(f.planted?.035f:.016f));
     bool planted=(!moving || stance(i)) && !lifted;
     // The catch precedes the retreat cycle. Carry one diagonal back
     // while the other takes the load. End each lift with zero speed
     // and measure it from both edges of the pad, even on a bank.
     float returnLift=0.f;
     if(returning) {
       const auto arc=[&](float a,float b) {
         const float u=std::clamp((landingTime-a)/(b-a),0.f,1.f);
         return 16*u*u*(1-u)*(1-u);
       };
       bool catchLoad=clearance<.052f || f.planted;
       if(wolf) {
         returnLift=i==0?.091f*arc(.038f,.321f):i==1?.082f*arc(.095f,.588f):
                    i==2?.054f*arc(.070f,.243f)+.067f*arc(.332f,.642f):
                         .038f*arc(.008f,.113f)+.074f*arc(.211f,.409f);
       } else {
         // The trailing hoof recovers under the belly. Keep the other
         // hind hoof anchored, then catch the chest one forefoot at a
         // time. Raw ankle height alone misses contact on a steep bank.
         const bool heavy=clip.role==bestiary::Role::Matriarch;
         if(i==0)returnLift=.081f*arc(heavy?.24f:.155f,heavy?.49f:.395f);
         if(i==1)returnLift=.080f*arc(heavy?.416f:.309f,.68f);
         if(i==2 && !charge)returnLift=.066f*arc(.122f,.481f);
         if(i==3 && charge)returnLift=.083f*arc(.078f,.444f);
         const float catchTime=charge?(heavy && i==1?.24f:.164f):(i<2?.058f:0.f);
         catchLoad|=landingTime>catchTime;
       }
       returnLift*=supportWeight;
       planted=returnLift<.016f && catchLoad && (supportWeight>.5f || planted);
     }
     if(!f.transfer && (lifted || (authored && moving) || returning))f.step=-1;
     const float error=std::hypot(raw.x-f.anchor.x,raw.z-f.anchor.z);
     // The matriarch brakes on hind hoof 2 after a charge. On a slow
     // restart let it take a short step before the walking reach limit
     // takes over. Keep the arc alive as the attack layer fades out.
     const bool release=returning && charge && clip.role==bestiary::Role::Matriarch &&
       i==2 && supportWeight<.92f && speed<1.5f && f.planted && error>.095f && !adjusting;
     if(release || (!returning && !moving && f.planted && !adjusting && !lifted && !action && error>.09f)) {
       f.transfer=release;
       f.from=f.anchor;f.step=0;adjusting=true;
     }
     if(f.step>=0) {
       f.step=std::min(.16f,f.step+dt);const float t=f.step/.16f,u=t*t*(3-2*t);
       f.anchor={f.from.x+(raw.x-f.from.x)*u,0,f.from.z+(raw.z-f.from.z)*u};
       f.anchor.y=height({f.anchor.x,f.anchor.z})+sole+.045f*std::sin(3.14159265f*t);
       planted=true;
       if(f.step>=.16f){f.step=-1;f.transfer=false;}
     } else if(authored && planted && f.planted && error>anchorLimit) {
       // Carry only the excess beyond the reach of the solver. Resetting
       // to the raw foot here makes the paw jump by the full reach limit.
       const float keep=anchorLimit/error;
       f.anchor.x=raw.x+(f.anchor.x-raw.x)*keep;
       f.anchor.z=raw.z+(f.anchor.z-raw.z)*keep;
       f.anchor.y=height({f.anchor.x,f.anchor.z})+sole;
     } else if(planted && (!f.planted || (!returning && error>((wolf || authored)?.23f:.14f)))) {
       f.anchor=raw;f.anchor.y=height({raw.x,raw.z})+sole;
       // No event for spawn, idle settle, or a contact correction forced by a
       // long turn. Sound/dust only follows a new moving stance.
       // The first few centimetres of a boar's reversal can cross a
       // marker just by changing the gait blend. A hoof with no loaded
       // stride yet must not stamp a second footprint there.
       if(!f.planted && moving && (wolf || !authored || clip.moving>.5f))
         events[count++]={id,{f.anchor.x,f.anchor.y-sole,f.anchor.z},yaw,
         std::clamp(speed/(wolf?3.f:4.f),.15f,1.f),!wolf};
     }
     f.planted=planted;
     f.weight=motion::Ease(f.weight,planted?1.f:0.f,planted?38.f:returning?19.f:30.f,dt);
     // During swing preserve the authored lift, adding only terrain height
     // residual beyond the body's fitted support plane.
     const float plane=ground+gesture.supportLift;
     const float lx=c*(raw.x-position.x)-s*(raw.z-position.z),lz=s*(raw.x-position.x)+c*(raw.z-position.z);
     const float floor=height({raw.x,raw.z});
     const float predicted=plane+std::tan(gesture.supportRoll)*lx-std::tan(gesture.supportPitch)*lz;
     float correction=std::clamp(floor-predicted,-.18f,.18f);
     // The heel is already flexed in swing. Consume its available
     // clearance before adding the full residual of a rising bank.
     if(authored && wolf && moving && !planted && i>=2 && correction>0) {
       const float clear=std::clamp((raw.y-predicted-sole)/.083f,0.f,1.f);
       correction=std::max(floor+sole+.031f*clear-raw.y,correction*(1-.90f*clear*clear*(3-2*clear)));
     }
     if(!authored && !wolf && moving && !planted) {
       float cycle=phase/motion::tau+(i==0 || i==3?.75f:.25f);cycle-=std::floor(cycle);
       correction+=.055f*std::sin((cycle-.5f)*motion::tau)*travel;
     }
     DirectX::XMFLOAT3 target{raw.x+(f.anchor.x-raw.x)*f.weight,
       raw.y+correction+(f.anchor.y-raw.y-correction)*f.weight,
       raw.z+(f.anchor.z-raw.z)*f.weight};
     if(authored)target.y=std::max(target.y,height({target.x,target.z})+sole);
     // The paw centre clears the ground before the rolled toe or heel does.
     // Sample both ends in the same world frame as the pinned contact.
     if(authored) {
       const auto pad=authored::quadruped::Paw(base,asset,i);
       for(bool front:{false,true}) {
         const auto edge=authored::articulation::Sole(base,asset,i,front);
         const float ex=edge.x-pad.x,ez=edge.z-pad.z;
         const float h=height({target.x+c*ex+s*ez,target.z-s*ex+c*ez});
         target.y=std::max(target.y,h+(pad.y-edge.y)+returnLift);
       }
     }
     const float dx=target.x-position.x,dz=target.z-position.z;
     gesture.paws[i]={{c*dx-s*dz,target.y-ground,s*dx+c*dz},1};
   }
   previousPosition_=position;
 }
 bool Planted(unsigned leg) const {return ready_ && feet_.at(leg).planted;}
};
}
