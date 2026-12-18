#pragma once
#include "engine/AuthoredAssets.h"
#include "game/Animation.h"

// Reuse the accepted action clock, inertial transitions and impact response.
// Do not start a second animation timeline from Render or from windup guesses.
inline authored::Gesture AuthoredActorGesture(const animation::Sample& sample) {
 const auto& a=sample.action;
 authored::Gesture result;
 result.pitch=a.pitch+sample.lean*.10f-animation::ForwardRecoil(sample)*.15f;
 result.yaw=a.yaw+sample.hitSide*.07f;
 result.roll=a.roll+sample.bank*.10f-sample.hitSide*.12f;
 result.hip=a.hip;
 result.leftLift=a.left.y*1.5f+a.left.z*.8f;
 result.rightLift=a.right.y*1.5f+a.right.z*.8f;
 result.leftOpen=a.left.x+a.open*.12f;
 result.rightOpen=-a.right.x+a.open*.08f;
 const auto& clash=sample.clash;
 if(clash.approach>=0 || clash.blockAge<.5f || clash.returnAge<.58f) {
   using C=hero::Cue;
   const auto& pair=hero::Pair();
   // A missed swing can only play the approach. Start the opposing
   // recoil at the actual hit, independent of what the player targets.
   const auto apply=[&](C from,C to,float t,float weight) {
     if(weight<=0)return;
     const float f=pair.Frame(from)+(pair.Frame(to)-pair.Frame(from))*animation::Unit(t);
     const auto key=pair.Descend(f);
     const auto mix=[&](float& channel,float value) {channel+=(value-channel)*weight;};
     mix(result.pitch,key[0]*.73f);mix(result.yaw,key[1]*.76f);
     mix(result.roll,key[2]);mix(result.hip,key[3]*.68f);
     mix(result.leftLift,key[4]);mix(result.rightLift,key[5]);
     mix(result.leftOpen,key[6]*.65f);mix(result.rightOpen,key[7]*.65f);
   };
   if(clash.approach>=0)apply(C::Gather,C::Block,clash.approach,
     .75f*clash.approachWeight);
   if(clash.blockAge<.5f)apply(C::Block,C::Rebound,clash.blockAge/.18f,
     .85f*(1-animation::SmoothStep((clash.blockAge-.14f)/.36f)));
   if(clash.returnAge<.58f) {
     const float t=clash.returnAge;
     const float w=animation::SmoothStep(t/.072f)*(1-animation::SmoothStep((t-.35f)/.23f));
     if(t<.09f)apply(C::Counter,C::Reaction,t/.09f,w);
     else apply(C::Reaction,C::Recover,(t-.09f)/.49f,w);
   }
 }
 return result;
}
