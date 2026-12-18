#pragma once
#include "game/Animation.h"
#include "game/WorldMap.h"
#include "engine/CharacterModel.h"
#include <limits>

namespace animation::surface {
// Gait planning happens on a horizontal plane in model metres. Only this
// stage samples the rendered terrain. A fixed plant is refitted from its
// anchor, never from the previous frame's displaced ankle.
inline rpg::Vec2 Anchor(const Foot& foot) {
  const float pivot=foot.pitch<0?-.115f:.185f;
  const float dz=pivot*(1-std::cos(foot.pitch))+visual::Sole::ankle*std::sin(foot.pitch);
  return {foot.x-std::sin(foot.yaw)*dz,foot.z-std::cos(foot.yaw)*dz};
}

template<bool levelFloor>
inline visual::Sole Fit(Foot& foot,const Foot& from,const Foot& goal,float recovery,
                        visual::BodyModel model,bool boots) {
  using namespace DirectX;
  const bool petite=model==visual::BodyModel::Female;
  const float scale=visual::ModelScale(model);
  const float heel=petite?-.107f:-.115f,tip=petite?.172f:.185f;
  const float load=1-SmoothStep(recovery/.31f)*(1-SmoothStep((recovery-.56f)/.44f));
  auto origin=Anchor(foot);
  const float c=std::cos(foot.yaw),s=std::sin(foot.yaw);
  const auto ground=[scale](rpg::Vec2 p) {
    if constexpr(levelFloor)return 0.f;
    else return rpg::WorldMap::Height({scale*p.x,scale*p.z})/scale;
  };
  const auto height=[&](float across,float forward) {
    return ground({origin.x+c*across+s*forward,origin.z-s*across+c*forward});
  };
  visual::Sole sole;
  if constexpr(!levelFloor) {
    // Fit longitudinal grade from heel and toe, then crossfall in that
    // tilted frame. Two cross sections also handle a diagonal triangle seam.
    const float span=petite?.054f:.064f;
    const float dz=(height(0,tip)-height(0,heel))/(tip-heel);
    const float dx=(height(span,.085f)-height(-span,.085f)+
                    height(span,-.056f)-height(-span,-.056f))/(4*span);
    sole.grade=-std::clamp(std::atan(dz),-.76f,.76f)*load;
    sole.bank=std::clamp(std::atan(dx*std::cos(sole.grade)),-.62f,.62f)*load;
  }
  sole.flex=boots?std::clamp(foot.pitch,0.f,visual::Sole::maxFlex)*load:0;
  const auto plane=sole.Frame(0,foot.yaw),rotation=sole.Frame(foot.pitch,foot.yaw);
  // The horizontal planner stores the ankle over the centre of its lane.
  // Rotate about that ankle, then find the ground beneath the displaced
  // sole. Rotating about a buried sole shifted the whole stance downhill.
  const auto rise=XMVector3TransformNormal(XMVectorSet(0,visual::Sole::ankle,0,0),plane);
  origin.x-=XMVectorGetX(rise);origin.z-=XMVectorGetZ(rise);
  const float pivot=foot.pitch<0?heel:tip;
  // Hold the actual toe pad or heel fixed while the ankle rolls over it.
  // The planned swing height is the clearance above the old rigid rocker.
  const auto toe=sole.Bend({0,-visual::Sole::ankle,pivot});
  const auto offset=XMVectorSubtract(XMVector3TransformNormal(XMVectorSet(0,0,pivot,0),plane),
                    XMVector3TransformNormal(XMLoadFloat3(&toe),rotation));
  const float old=visual::Sole::ankle*std::cos(foot.pitch)+
                  (foot.pitch<0?.115f:.185f)*std::abs(std::sin(foot.pitch));
  const float lift=std::max(0.f,foot.y-old);
  foot.x=origin.x+XMVectorGetX(offset);
  foot.z=origin.z+XMVectorGetZ(offset);
  float floor=ground(origin);
  if constexpr(!levelFloor) {
    // A flat support plane can bridge the crest of a ramp. During roll
    // this lifts the loaded heel or toe into the air. Fit the actual bent
    // boot around its fixed horizontal pivot instead. Work relative to the
    // anchor so a change of ground height never feeds the next step.
    const float width=petite?.055f:.066f;
    floor=-std::numeric_limits<float>::max();
    for(float z:{heel,-.08f,-.044f,0.f,.038f,visual::Sole::hinge,.09f,.113f,.14f,.156f,tip}) {
      const auto pad=sole.Bend({0,-visual::Sole::ankle,z});
      const auto centre=XMVectorAdd(offset,XMVector3TransformNormal(XMLoadFloat3(&pad),rotation));
      for(float x:{-width,0.f,width}) {
        const auto p=XMVectorMultiplyAdd(rotation.r[0],XMVectorReplicate(x),centre);
        floor=std::max(floor,ground({origin.x+XMVectorGetX(p),origin.z+XMVectorGetZ(p)})-XMVectorGetY(p));
      }
    }
    if(recovery>0 && recovery<1) {
      // Carry a swing across hollows and start climbing before the ankle
      // reaches the next rise. The effect vanishes at both stationary ends.
      const float start=ground(Anchor(from)),end=ground({goal.x,goal.z});
      const float bridge=start+(end-start)*SmoothStep(recovery);
      floor+=std::max(0.f,bridge-floor)*(1-load);
    }
  }
  foot.y=floor+XMVectorGetY(offset)+lift;
  return sole;
}
}
