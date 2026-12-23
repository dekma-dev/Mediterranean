#pragma once
#include "engine/PlayerClips.h"
#include "engine/HeroMotion.h"
#include "game/AttackMotion.h"
#include "game/CombatWeight.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace animation {
// The take has a long pause at the apex and a very dense final sweep. Price
// the path in shoulder, hand and blade travel. Reserve some source time for
// the pause, so the hand still reverses gradually under the weight of the hilt.
struct SwordPreparation {
  static constexpr unsigned samples=96;
  std::array<float,samples+1> distance{};
  explicit SwordPreparation(const hero::Clip& clip) {
    using namespace DirectX;
    auto previous=clip.At(0);
    for(unsigned i=1;i<=samples;++i) {
      const auto next=clip.At(clip.Marker(1)*float(i)/samples);
      const auto hand=XMVectorSubtract(XMLoadFloat3(&next.side[1].reach),XMLoadFloat3(&previous.side[1].reach));
      const float angle=std::abs(XMVectorGetX(XMQuaternionDot(XMLoadFloat4(&previous.weapon),XMLoadFloat4(&next.weapon))));
      distance[i]=distance[i-1]+XMVectorGetX(XMVector3Length(hand))+
        .58f*std::acos(std::min(1.f,angle))+.34f*std::abs(next.chest.y-previous.chest.y);
      previous=next;
    }
    for(unsigned i=1;i<=samples;++i)
      distance[i]=.33f*float(i)/samples+.67f*distance[i]/std::max(distance.back(),.001f);
  }
  float Phase(float t)const {
    if(t<=0 || t>=1)return t;
    auto upper=std::lower_bound(distance.begin()+1,distance.end(),t);
    if(upper==distance.end())return 1;
    const float before=*(upper-1);
    return (float(upper-distance.begin()-1)+(t-before)/(*upper-before))/samples;
  }
};
inline float SwordWindup(float time,bool heavy) {
  static const SwordPreparation light(hero::Get(0,hero::Action::Attack)),power(hero::Get(0,hero::Action::Power));
  // Give the wrist time to open before the blade arrives. Carry this
  // change through the measured contact tangent in SwordContactPhase.
  time+=(heavy?.235f:.187f)*(1-time)*combat::Smooth((time-.08f)/.69f);
  // Roll into the lift from the travelling guard with a shallow slope.
  // The endpoint and its tangent remain on the original strike clock.
  // Spread the change from lift to extension over both sides of the
  // wrist-speed peak. Value, slope and curvature match at both ends.
  // The contact marker and its tangent remain unchanged.
  const float centre=heavy?.70f:.78f,halfSpan=heavy?.295f:.205f;
  // Give the fast last third of the cut more clock time. The added
  // travel and its first derivative vanish at entry and at contact.
  const float tail=1-time;
  time+=(heavy?1.f:2.8f)*time*time*time*time*time*tail*tail;
  const float d=time-centre;
  const float window=std::max(0.f,1-d*d/(halfSpan*halfSpan));
  time-=(heavy?.13f:.06f)*d*window*window*window;
  const float left=1-time;
  time-=time*left*left*left*(heavy?.48f:.55f);
  const float t=(heavy?power:light).Phase(time);
  const float gather=time*(1-time);
  const float authored=time+.46f*time*time*gather+(heavy?.96f:0.f)*gather*gather;
  return authored+.76f*(t-authored);
}
// The hero lift and the longer PCL recovery meet at the right time but
// with different playback rates. Join them with a common tangent. The
// correction is zero at contact and fades before the next queued action.
inline float SwordContactPhase(float phase,float clock,bool heavy,float impact,
                               float load,float marker,float recovery) {
  const float dt=clock-combat::Contact(heavy);
  const float approach=heavy?.083f:.056f;
  if(dt<=-approach || dt>=.22f)return phase;
  static const float lightRate=(1-SwordWindup(.999f,false))/.001f;
  static const float heavyRate=(1-SwordWindup(.999f,true))/.001f;
  const float incoming=impact*(heavy?heavyRate:lightRate)/combat::Contact(heavy);
  const float a=(marker-load)/(.60f*combat::Contact(heavy)),b=(1-marker)/recovery;
  const float outgoing=(2*a*b/(a+b))*(1-impact)/(1-marker);
  const float join=.62f*incoming+.38f*outgoing;
  if(dt<=0) {
    const float u=1+dt/approach;
    return phase+(join-incoming)*dt*u*u*u;
  }
  const float decay=std::exp(-dt/(heavy?.085f:.076f))*(1-combat::Smooth((dt-.12f)/.10f));
  return phase+(join-outgoing)*dt*decay;
}
inline DirectX::XMFLOAT3 BlendWeaponAim(DirectX::XMFLOAT3 from,DirectX::XMFLOAT3 to,float weight);
inline DirectX::XMFLOAT3 BlendSwordReadyAim(DirectX::XMFLOAT3 from,DirectX::XMFLOAT3 to,float weight){
  using namespace DirectX;
  if(weight<=0)return from;if(weight>=1)return to;
  const auto a=XMVector3Normalize(XMLoadFloat3(&from)),b=XMVector3Normalize(XMLoadFloat3(&to));
  float separation=std::clamp(1-XMVectorGetX(XMVector3Dot(a,b)),0.f,1.f);
  separation=separation*separation*(3-2*separation);
  // An outboard spherical arc raises the sword around the right arm. Unlike
  // adding a direction vector, this cannot cancel a leftward follow-through.
  // Nearby poses retain their direct interpolation and identical poses stay put.
  const DirectX::XMFLOAT3 outside{.90630779f,0,.42261826f};
  const auto first=BlendWeaponAim(from,outside,weight),second=BlendWeaponAim(outside,to,weight);
  const auto curved=BlendWeaponAim(first,second,weight);
  if(separation>=1)return curved;
  return BlendWeaponAim(BlendWeaponAim(from,to,weight),curved,separation);
}
inline DirectX::XMFLOAT3 BlendWeaponAim(DirectX::XMFLOAT3 from,DirectX::XMFLOAT3 to,float weight){
  using namespace DirectX;
  if(weight<=0)return from;if(weight>=1)return to;
  auto a=XMLoadFloat3(&from),b=XMLoadFloat3(&to);
  if(XMVectorGetX(XMVector3LengthSq(a))<1e-8f)return to;
  if(XMVectorGetX(XMVector3LengthSq(b))<1e-8f)return from;
  a=XMVector3Normalize(a);b=XMVector3Normalize(b);
  const float dot=std::clamp(XMVectorGetX(XMVector3Dot(a,b)),-1.f,1.f);
  XMVECTOR value;
  if(dot>.9995f)value=XMVector3Normalize(XMVectorLerp(a,b,weight));
  else {
    auto tangent=XMVectorSubtract(b,XMVectorScale(a,dot));
    if(XMVectorGetX(XMVector3LengthSq(tangent))<1e-7f){
      const auto guide=std::abs(XMVectorGetZ(a))<.9f?XMVectorSet(0,0,1,0):XMVectorSet(0,1,0,0);
      tangent=XMVectorSubtract(guide,XMVectorMultiply(a,XMVector3Dot(guide,a)));
    }
    const float angle=std::acos(dot)*weight;
    value=XMVectorAdd(XMVectorScale(a,std::cos(angle)),XMVectorScale(XMVector3Normalize(tangent),std::sin(angle)));
  }
  XMFLOAT3 result;XMStoreFloat3(&result,value);return result;
}
// Player presentation clock. Contacts/releases still belong to Simulation.
// Recovery may finish after the attack timer; interruption freezes the outgoing
// pose instead of advancing through a hit which the simulation cancelled.
struct AuthoredWeaponController {
  static float LoadEnvelope(float t,float ramp=.15f) {
    t=std::clamp(t,0.f,1.f);
    // Smooth acceleration/deceleration with a longer constant-speed middle.
    // A single smoothstep concentrated the carry-to-guard turn into a short
    // peak even when all source keys were continuous.
    constexpr float pi=3.14159265f;
    const auto edge=[=](float u){return (u-ramp/pi*std::sin(pi*u/ramp))*.5f/(1-ramp);};
    return t<ramp?edge(t):t>1-ramp?1-edge(1-t):(t-ramp*.5f)/(1-ramp);
  }
  playerclips::Frame frame{},outgoing{};
  hero::Pose heroStroke{},outgoingStroke{};
  float heroTechnique=0,outgoingTechnique=0;
  float elbowReserve=0,outgoingReserve=0;
  // Contact weight and premultiplied grip roll (radians). Keep both on
  // interruption so changing attack type can't flip the edge mid-swing.
  DirectX::XMFLOAT2 cuttingEdge{},outgoingEdge{};
  // Pitch (radians) and hilt rise (metres) at the high running carry.
  // Preserve these like the wrist roll when a cut is interrupted.
  DirectX::XMFLOAT2 runningEntry{},outgoingEntry{};
  float weight=0,phase=0,last=-1,clock=-1,blendAge=1,cancelAge=1,outgoingWeight=0,rate=1;
  float ready=0,entryReady=0,restAge=4;
  float support=1;
  float StrikeYaw()const {
    const float mix=style<0?0.f:.93f-.2f*heroTechnique;
    return weight*(frame.torso.y+(heroStroke.chest.y-frame.torso.y)*mix);
  }
  bool heavy=false,staff=false,tail=false,bow=false;
  CombatWeight accent{},outgoingAccent{},mechanics{},outgoingMechanics{};
  int ability=-1,style=-1;
  static constexpr float cancelDuration=.20f;
  void Update(float dt,float seconds,bool isHeavy,bool isStaff,bool enabled,float playbackRate=1,bool isBow=false,int currentAbility=-1,int currentStyle=-1) {
    if(!enabled) {*this={};return;}
    if(!std::isfinite(dt)||dt<=0)return;
    dt=std::min(dt,.05f);
    const float previousReady=ready;
    const bool active=std::isfinite(seconds)&&seconds>=0;
    restAge=active?0:std::min(4.f,restAge+dt);
    // A caster needs time to close the other hand around the shaft.
    // Keep the palm available between two casts separated by a few ticks.
    if(currentStyle==2) {
      const float target=active || restAge<.12f?0.f:1.f;
      support=std::clamp(support+std::clamp(target-support,-dt/.095f,dt/.21f),0.f,1.f);
    } else support=1;
    const float targetReady=1-combat::Smooth((restAge-1.6f)/1.2f);
    const float guardTime=isStaff||isBow||targetReady<ready?.18f:.32f;
    ready+=(targetReady-ready)*(1-std::exp(-dt/guardTime));
    const bool begin=active&&(last<0||seconds<last-.001f||isHeavy!=heavy||isStaff!=staff||isBow!=bow||currentAbility!=ability||currentStyle!=style);
    if(begin) {
      outgoingStroke=heroStroke;outgoingTechnique=heroTechnique;outgoingReserve=elbowReserve;
      outgoingEdge=cuttingEdge;outgoingEntry=runningEntry;
      entryReady=previousReady;outgoing=frame;outgoingAccent=accent;outgoingMechanics=mechanics;
      outgoingWeight=weight;blendAge=0;heavy=isHeavy;staff=isStaff;bow=isBow;ability=currentAbility;style=currentStyle;
    }
    if(active) {clock=seconds;tail=false;cancelAge=1;rate=std::clamp(std::isfinite(playbackRate)?playbackRate:1.f,.1f,4.f);}
    else if(last>=0) {
      tail=last>=combat::Duration(heavy)-.06f;
      if(!tail) {outgoing=frame;outgoingWeight=weight;cancelAge=0;blendAge=1;}
    }
    if(!active&&tail)clock+=dt*rate;
    if(active||tail) {
      const auto clip=bow?(heavy?playerclips::Clip::BowPowerRelease:playerclips::Clip::BowRelease):staff?(heavy?playerclips::Clip::StaffSweep:playerclips::Clip::StaffThrust):
        (heavy?playerclips::Clip::Overhead:playerclips::Clip::Slash);
      const float contact=staff||bow?combat::StrokeStart(heavy):combat::Contact(heavy);
      // Let the loaded arm decelerate after contact before returning to guard.
      // This is presentation recovery; damage/release and cooldown stay on
      // the simulation clock, and a new attack can still interrupt the tail.
      // Blade recovery carries the returning arm's momentum for longer than
      // a release gesture. Contact/queue responsiveness is unchanged; a new
      // accepted stroke can blend out this tail immediately.
      const float recovery=staff||bow?(heavy?1.15f:.90f):(heavy?1.35f:1.15f);
      const float start=contact*.40f,end=contact+recovery;
      phase=playerclips::AttackPhase(clip,clock,start,contact,end);
      auto target=playerclips::Sample(clip,phase);
      if(!staff&&!bow&&(style<0||style==0)) {
        // A relaxed sword cannot reach a high guard and cut back down inside
        // the first contact interval. The source has a separate low-entry cut.
        const auto entry=heavy?playerclips::Clip::SwordCarrySweep:playerclips::Clip::SwordCarryRising;
        const auto carry=playerclips::Sample(entry,playerclips::AttackPhase(entry,clock,start,contact,end));
        // Match the carry/guard blend used by CharacterPose at attack entry.
        // Easing this a second time changes the starting pose at partial ready.
        const float initial=std::clamp(entryReady,0.f,1.f);
        // After contact, finish one coherent cut. Continuing to mix opposite
        // rising/downward recoveries can align the shaft with the forearm.
        const float destination=initial>=.5f?1.f:0.f;
        const float prepared=initial+(destination-initial)*combat::Smooth((clock-contact)/.24f);
        const bool authoredGrip=playerclips::HasWeaponFrame(carry)&&playerclips::HasWeaponFrame(target);
        const auto aim=BlendSwordReadyAim(carry.weapon,target.weapon,prepared);
        target=playerclips::Blend(carry,target,prepared);
        if(!authoredGrip)target.weapon=aim;
      }
      if(style==0 && (ability==8 || ability==11 || ability==14)) {
        // Wide techniques cross the body instead of reusing the overhead chop.
        // Re-time the imported slash to this action's authoritative contact.
        const auto sweep=playerclips::Sample(playerclips::Clip::Slash,
          playerclips::AttackPhase(playerclips::Clip::Slash,clock,start,contact,end));
        target.hands[1]=sweep.hands[1];target.elbows[1]=sweep.elbows[1];target.weapon=sweep.weapon;target.weaponRight=sweep.weaponRight;
        target.torso.y=sweep.torso.y;target.pelvis.y=sweep.pelvis.y;
        if(ability==14){
          // Crossing steel carries a second returning arc after the accepted
          // contact. Blend only the weapon arm; planted feet keep their source.
          const auto returning=playerclips::Sample(playerclips::Clip::Slash,
            ReturnCutPhase(phase,playerclips::Collection()[unsigned(playerclips::Clip::Slash)].contact));
          const auto counter=playerclips::Blend(target,returning,.75f*combat::Smooth((clock-contact-.10f)/.40f));
          target.hands[1]=counter.hands[1];target.elbows[1]=counter.elbows[1];
          target.weapon=counter.weapon;target.weaponRight=counter.weaponRight;
        }
      }
      if(style==1) {
        const float strike=playerclips::Collection()[unsigned(clip)].contact;
        const float after=(phase-strike)/(1-strike);
        const float follow=after<.20f?combat::Smooth(after/.20f):1-combat::Smooth((after-.20f)/.80f);
        // The string hand follows back past the cheek as the bow arm stays
        // extended, then both settle. The existing nock solve owns the draw.
        target.hands[0].z-=.085f*follow;target.hands[0].x-=.025f*follow;
        target.hands[0].y+=.025f*follow;target.elbows[0].z-=.08f*follow;
        target.hands[1].z+=.018f*follow;
        if(ability==8 || ability==14){
          target.hands[1].x+=.075f*follow;target.hands[1].y+=.035f*follow;
          target.torso.y-=.07f*follow;target.pelvis.y-=.025f*follow;
        }
      }
      if(style==0 && ability==12) {
        // The backhand actually crosses in the opposite direction. Keep the
        // lower-body load/accent clock forward and reverse only the weapon arm.
        const auto reverse=playerclips::Sample(clip,ReturnCutPhase(phase,playerclips::Collection()[unsigned(clip)].contact));
        target.hands[1]=reverse.hands[1];target.elbows[1]=reverse.elbows[1];target.weapon=reverse.weapon;target.weaponRight=reverse.weaponRight;
      }
      if(style==3) {
        // A one-handed reliquary gathers toward the chest and sends the free
        // palm forward. Reuse the contact clock, not the staff's two-hand grip.
        const float strike=playerclips::Collection()[unsigned(clip)].contact;
        const auto pulse=[&](float begin,float peak,float end){return phase<peak?combat::Smooth((phase-begin)/(peak-begin)):1-combat::Smooth((phase-peak)/(end-peak));};
        const float gather=pulse(0,strike*.70f,strike+.10f),send=pulse(strike*.55f,strike+(1-strike)*.18f,1);
        const float solemn=ability==5 || ability==6?1.f:.72f;
        target={};
        target.hands[0]={.16f*gather+.09f*send,(.28f*gather+.23f*send)*solemn,.06f*gather+.31f*send};
        target.hands[1]={-.10f*gather-.035f*send,(.25f*gather+.12f*send)*solemn,.07f*gather+.08f*send};
        target.weapon={.08f,.93f,.32f};
        if(ability>=8){
          if(ability==8 || ability==11){
            const float grandeur=ability==11?1.f:.65f;
            target.hands[0].y+=grandeur*(.22f*gather+.18f*send);
            target.hands[0].x-=grandeur*.18f*send;target.hands[1].y+=grandeur*.10f*gather;
          }else if(ability==9){
            target.hands[0].y+=.28f*gather-.08f*send;target.hands[0].z+=.08f*send;
          }else if(ability==14){
            target.hands[0].x+=.12f*gather-.20f*send;target.hands[0].y+=.13f*gather;
            target.hands[1].x-=.08f*send;target.hands[1].y+=.08f*send;
          }else if(ability==12){
            target.hands[0].y*=.65f;target.hands[1].y*=.65f;
          }else if(ability==13){target.hands[0].x+=.12f*gather;target.hands[0].z-=.09f*gather;}
        }
      }
      // Load the guarded source action from the incoming carry throughout
      // preparation, arriving at full action weight on the contact clock.
      const float entrance=staff||bow?std::min(.22f,contact):contact;
      // Spread the lift from a lowered carry across preparation. A peaked
      // smoothstep made the string hand catch up in a short late burst.
      const float guardedLoad=LoadEnvelope(clock/entrance,bow?.075f:.15f);
      // The sword take starts at the hip. A moving carry can be 25 cm
      // higher. Transfer that reach and its orientation together during lift.
      const bool lowEntry=!staff&&!bow&&(style<0||style==0)&&
        ability!=8&&ability!=11&&ability!=12&&ability!=14;
      // A short cut from a low wrist needs time to clear the belt.
      // Keep the hit marker, easing into the loaded pose before it.
      const float entry=style==0?std::min(contact,heavy?.193f:.172f):.010f;
      // Reach the moving elbow progressively. Leave the fastest part of
      // the arc for the cut rather than catching up to the lifting hand.
      const float incomingTime=std::clamp(clock/entry,0.f,1.f);
      const float entryArc=incomingTime*(1-incomingTime);
      const float transfer=combat::Smooth(incomingTime)+(style==0?(heavy?.43f:.85f)*entryArc*entryArc:0.f);
      const float load=lowEntry?transfer:guardedLoad;
      // Complete the authored follow-through before blending to guard. An
      // early second fade folded the blade toward the forearm in mid-cut.
      const float release=contact+(staff||bow?.10f:heavy?.50f:.40f);
      const bool returnCut=style==0 && !heavy && !staff && !bow && ability==12;
      // An accepted backhand can start from the previous follow-through.
      // There is no reason to lower the hand to idle between these cuts.
      const bool chainedSword=style==0 && lowEntry && outgoingWeight>0;
      const float entryWeight=returnCut || chainedSword?load+(1-load)*outgoingWeight:load;
      const float w=entryWeight*(1-combat::Smooth((clock-release)/(end-release)));
      // The longest queued wind-up lasts 239 ms. Capping the fade
      // at 200 ms left the old sword and elbow in the entire recovery.
      blendAge=std::min(.25f,blendAge+dt);
      // Fade an interrupted stroke once. Multiplying two entrance envelopes
      // compressed a fresh attack's preparation into its last few frames.
      // On a queued overhead cut carry the raised hand straight from
      // its outgoing guard. Dropping its weight towards idle introduced
      // an extra downward stroke before the actual backswing.
      const float handoff=style>=0?std::min(chainedSword?(heavy?.239f:.154f):.10f,contact/rate):.10f;
      // The first sample of an interrupt is still at the outgoing
      // socket. Advancing by a display tick here pulls the wrist ahead
      // of the new action, especially at a low display rate.
      const float elapsed=chainedSword?std::min(blendAge,clock/rate):blendAge;
      const float blend=outgoingWeight<=0?1.f:chainedSword?
        LoadEnvelope(elapsed/handoff,.31f):combat::Smooth(elapsed/handoff);
      weight=outgoingWeight*(1-blend)+w*blend;
      // Blend weighted displacements, so a nearly invisible incoming guard does
      // not pull the still-visible outgoing hand to an unrelated position.
      const float frameBlend=weight>.00001f?w*blend/weight:1;
      frame=playerclips::Blend(outgoing,target,frameBlend);
      if(style>=0 && style<4) {
        // Freeze the actual outgoing performance on interruption. Sampling the
        // old attack at the new clock would snap the elbow and the lead foot.
        const auto& take=hero::Get(style,heavy?hero::Action::Power:hero::Action::Attack);
        const auto& track=playerclips::Collection()[unsigned(clip)];
        const float impact=take.Marker(1);
        // A fast cast has just 90 ms before release. Spend more of that
        // time on the forward thrust instead of squeezing it into the last
        // two frames of a long demonstration wind-up.
        const float loadTime=std::clamp(clock/contact,0.f,1.f);
        const float wind=take.Marker(0);
        const float lift=heavy?.50f:.33f;
        const float launch=loadTime<lift?wind*loadTime/lift:
          wind+(impact-wind)*(loadTime-lift)/(1-lift);
        const float draw=impact*(.44f+.56f*loadTime);
        const float raw=phase<track.contact?(staff?launch:bow&&!heavy?draw:style==0?impact*SwordWindup(loadTime,heavy):phase*impact/track.contact):
          impact+(phase-track.contact)*(1-impact)/(1-track.contact);
        const float t=style==0 && !staff && !bow?
          SwordContactPhase(raw,clock,heavy,impact,track.load,track.contact,recovery):raw;
        auto sampled=take.At(t);
        float reserve=0;
        DirectX::XMFLOAT2 edge{};
        if(returnCut) {
          // Retrace the *loaded* half of the blade take from the low
          // left guard. The hips lead the turn. The shoulder opens while
          // the elbow still reaches across the body. Carry the tip up and
          // out beyond impact, then let the wrist and ribs settle.
          const float after=clock-contact;
          const float sweep=combat::Smooth((clock+.008f)/.425f);
          const float relax=combat::Smooth((after-.19f)/.48f);
          const float releaseArm=combat::Smooth((after-.125f)/.38f);
          const float progress=combat::Smooth((contact+.008f)/.425f);
          const float line=impact+.36f*(progress-sweep);
          const auto arc=take.At(line);
          const auto rest=take.At(0);
          // The arc-length clock of the forward cut can skip the entire
          // crouch in two frames on a reversal. Transfer the supporting
          // leg and off arm on the hip clock, independently of tip speed.
          const float drive=combat::Smooth(clock/.29f);
          const auto plant=hero::Blend(take.At(impact+.075f),take.At(impact-.11f),drive);
          sampled=hero::Blend(plant,rest,relax);
          const float sink=combat::Smooth(clock/.104f);
          const float rise=combat::Smooth((clock-.096f)/.214f);
          const float seat=combat::Smooth((after-.125f)/.237f);
          sampled.shift.y=(-.066f-.021f*sink+.059f*rise-.019f*seat)*(1-relax)+rest.shift.y*relax;
          const auto blade=hero::Blend(arc,rest,relax);
          sampled.side[1].reach=blade.side[1].reach;
          sampled.side[1].elbow=blade.side[1].elbow;
          sampled.weapon=blade.weapon;
          const float turn=combat::Smooth((clock-.011f)/.317f);
          const float hip=combat::Smooth(clock/.268f);
          const float reach=4*sweep*(1-sweep);
          sampled.chest.y=(-.52f+1.11f*turn)*(1-relax)+rest.chest.y*relax;
          sampled.chest.x=(.22f-.24f*turn)*(1-relax)+rest.chest.x*relax;
          sampled.chest.z=.098f*(turn-.5f)*(1-relax);
          sampled.pelvis.y=(-.24f+.54f*hip)*(1-relax)+rest.pelvis.y*relax;
          sampled.head.y=-.46f*sampled.chest.y;
          sampled.side[1].reach.x-=.068f*reach+.12f*releaseArm*(1-relax);
          sampled.side[1].reach.y+=.082f*reach-.14f*releaseArm*(1-relax);
          sampled.side[1].reach.z+=.055f*reach;
          sampled.side[0].reach.x-=.102f*(1-relax);
          reserve=.048f*(1-reach)*(1-relax);
          edge.x=combat::Smooth(loadTime/.81f)*(1-relax);
          edge.y=1.74f*edge.x;
        }
        if(style==0 && lowEntry) {
          // Round the reversal at the top of the lift in time, not in
          // key indices. The arclength clock runs fastest through this
          // part of the take. Keep the planted feet and hit sample exact.
          const float soften=combat::Smooth(loadTime/.32f)*(1-combat::Smooth((loadTime-.64f)/.34f));
          if(soften>0) {
            // Filter in action time. Use a second pair of samples to
            // spread the reversal across the whole forearm. Keep the
            // quick blade turn a little tighter than its hand path.
            // Taper the window with continuous velocity. Clipping its
            // radius at either boundary created two visible ticks on
            // the fast cut. Both outer samples stay inside the lift.
            const float width=heavy?.10f:.14f;
            const float radius=width*combat::Smooth(loadTime/(2.5f*width))*
              combat::Smooth((1-loadTime)/(2.5f*width));
            const auto liftAt=[&](float u) {
              return take.At(SwordContactPhase(impact*SwordWindup(u,heavy),u*contact,heavy,impact,
                                               track.load,track.contact,recovery));
            };
            const auto earlier=liftAt(loadTime-radius);
            const auto adjacent=hero::Blend(earlier,liftAt(loadTime+radius),.5f);
            const auto outer=hero::Blend(liftAt(loadTime-2*radius),liftAt(loadTime+2*radius),.5f);
            const auto arc=hero::Blend(sampled,hero::Blend(adjacent,outer,heavy?.4f:.25f),
                                       (heavy?.92f:.82f)*soften);
            sampled.side[1].reach=arc.side[1].reach;
            sampled.side[1].elbow=arc.side[1].elbow;
            // Brake the rib cage before the sword changes direction. A
            // sharp reversal here also jerked the shield and both clasps.
            sampled.chest=arc.chest;
            sampled.side[0].reach=arc.side[0].reach;
            sampled.side[0].elbow=arc.side[0].elbow;
            sampled.guard=arc.guard;
            sampled.weapon=heavy?arc.weapon:hero::Blend(sampled,adjacent,.48f*soften).weapon;
          }
          // The blade clock compresses the performer's dip into one or
          // two ticks. The hips have to load the foot before the wrist
          // changes direction. Transfer weight over the full preparation
          // and rejoin the take with zero correction velocity at impact.
          if(loadTime<1) {
            const float plant=combat::Smooth(loadTime/(heavy?.57f:.49f));
            const float launchHip=combat::Smooth((loadTime-(heavy?.42f:.33f))/(heavy?.58f:.67f));
            const auto readyPose=take.At(0);
            const auto hitPose=take.At(impact);
            const float dip=readyPose.shift.y-(heavy?.062f:.039f)*plant;
            sampled.shift.y=dip+(hitPose.shift.y-dip)*launchHip;
            const auto weightShift=hero::Blend(readyPose,hitPose,launchHip);
            sampled.shift.x=weightShift.shift.x;
            sampled.shift.z=weightShift.shift.z;
            sampled.pelvis=weightShift.pelvis;
          }
          // Start the turn at the waist; let the shoulder catch the pelvis
          // before contact. A short cut has less room for a full backswing.
          const float out=std::max(0.f,(t-impact)/(1-impact));
          const float coil=std::sin(3.14159265f*loadTime);
          const float loadArc=coil*coil;
          const float releaseArc=combat::Smooth(out/.13f)*(1-combat::Smooth((out-.14f)/.48f));
          // The source performer has longer arms. Let the sword elbow
          // fold on the lift, open into the contact and lead the return.
          // Work in the action clock so rate changes preserve the hit.
          const float after=clock-contact;
          edge.x=combat::Smooth((loadTime-.12f)/.66f)*(1-combat::Smooth((after-.058f)/(heavy?.34f:.25f)));
          // Fitted blade local X runs between the two cutting edges.
          // Index it along the tangential travel at the impact marker.
          edge.y=edge.x*(heavy?1.035f:1.66f);
          const float gatherArm=combat::Smooth(loadTime/.43f)*(1-combat::Smooth((loadTime-.54f)/.46f));
          const float drawIn=combat::Smooth((after-.016f)/(heavy?.29f:.22f));
          const float recover=1-combat::Smooth((after-(heavy?.34f:.26f))/(heavy?.38f:.32f));
          reserve=gatherArm*(heavy?.066f:.055f)+drawIn*recover*(heavy?.082f:.062f);
          // The wrist checks the blade after the forearm has started
          // to draw in. Keep the crossguard and all fingers in that frame.
          if(after>0) {
            using namespace DirectX;
            const float check=combat::Smooth((after-.039f)/(heavy?.246f:.186f))*
              (1-combat::Smooth((after-(heavy?.39f:.26f))/(heavy?.61f:.49f)));
            auto& held=sampled.side[1];
            held.reach.y+=drawIn*recover*(heavy?.048f:.030f);
            held.reach.x+=check*(heavy?.052f:.034f);
            // Return from the elbow. As the hand crosses the ribs the
            // point comes up first, leaving room for the wrist to uncoil.
            // Let the upper arm hang below the hilt as it comes back
            // around the ribs. Lifting this pole left the elbow pointing
            // skyward for half a second after the blade had stopped.
            held.elbow.y-=check*.47f;
            held.elbow.x+=check*.29f;
            held.reach.x+=check*.078f;
            held.reach.z-=check*.041f;
            const auto brake=XMQuaternionRotationRollPitchYaw(
              (heavy?-.847f:-.621f)*check,(heavy?.33f:.38f)*check,-.044f*check);
            XMStoreFloat4(&sampled.weapon,XMQuaternionNormalize(XMQuaternionMultiply(
              XMLoadFloat4(&sampled.weapon),brake)));
          }
          // The pelvis sets before contact. The chest and trailing hand
          // continue over it, then recover progressively after the blade.
          // Apply these offsets inside the take so an interrupted swing
          // keeps its actual outgoing posture during handoff.
          const float drive=combat::Smooth((loadTime-.46f)/.50f)*(1-combat::Smooth((out-.04f)/.42f));
          const float absorb=combat::Smooth((loadTime-.78f)/.22f)*(1-combat::Smooth((out-.085f)/.45f));
          sampled.pelvis.x+=drive*(heavy?.062f:.034f);
          sampled.shift.z+=drive*(heavy?.047f:.029f);
          sampled.shift.y-=absorb*(heavy?.039f:.023f);
          sampled.chest.x+=absorb*(heavy?.066f:.036f);
          sampled.head.x-=absorb*(heavy?.035f:.022f);
          sampled.pelvis.y-=loadArc*(heavy?.076f:.061f);
          sampled.shift.z-=loadArc*(heavy?.033f:.017f);
          sampled.shift.z+=releaseArc*(heavy?.041f:.024f);
          sampled.chest.x+=releaseArc*(heavy?.058f:.032f);
          // The front knee takes the load, then extends while the rear
          // foot is still pushing. Start returning the hips before the
          // rib cage. A check in the arms alone leaves the body parked
          // over the lead foot through the whole recovery.
          if(after>0) {
            const float recoveryTime=after*(heavy?1.f:1.34f);
            const float yield=combat::Smooth(recoveryTime/.078f)*(1-combat::Smooth((recoveryTime-.078f)/.17f));
            const float ease=1-combat::Smooth((recoveryTime-.35f)/.39f);
            const float rise=combat::Smooth((recoveryTime-.076f)/.25f)*ease;
            const float straighten=combat::Smooth((recoveryTime-.132f)/.24f)*ease;
            const float mass=heavy?1.f:.63f;
            sampled.shift.y+=mass*(.055f*rise-.013f*yield);
            sampled.shift.z+=mass*(.016f*yield-.054f*rise);
            sampled.pelvis.x-=mass*.073f*rise;
            sampled.chest.x+=mass*(.034f*yield-.082f*straighten);
            sampled.head.x+=mass*(.043f*straighten-.018f*yield);
          }
          // The balancing hand folds toward the ribs through the wind-up
          // then travels behind the belt during the follow-through.
          auto& balance=sampled.side[0].reach;
          balance.x-=.026f*loadArc+.050f*releaseArc+.033f*drive;
          // Brace through the elbow. The hand and shield stay above
          // the belt while the shoulder travels back with the ribs.
          balance.y+=.073f*loadArc+.092f*releaseArc+.021f*drive;
          balance.z-=.051f*loadArc+.083f*releaseArc+.067f*drive;
          sampled.side[0].elbow.z-=.33f*drive+.23f*releaseArc;
          if(loadTime<1) {
            using namespace DirectX;
            // Wind from the elbow. Keep the point forward of the hand
            // longer, especially for a short cut from a low carry. Rotate
            // the entire hilt so the blade, knuckles and crossguard agree.
            const float gather=loadArc*(heavy?.248f:.48f);
            auto& right=sampled.side[1];
            // Rotate the elbow under the lifting hand. An outward
            // pole alone spreads the back arm level with the shoulder
            // on the way up, then inverts the forearm on a quick cut.
            right.elbow.y-=loadArc*(heavy?.59f:.34f);
            right.elbow.z-=loadArc*.082f;
            // Sweep the hilt around the elbow. Folding the grip right
            // into the shoulder makes the elbow flip out to the side
            // before the hand can rise past the clavicle.
            const float advance=combat::Smooth(loadTime/.275f)*(1-combat::Smooth((loadTime-.28f)/.49f));
            right.reach.x-=loadArc*(heavy?.042f:.058f);
            right.reach.z+=gather*.29f+advance*(heavy?.168f:.108f);
            // On the short diagonal cut, lead the lift and already
            // start lowering the hilt as the forearm extends. Following
            // the point all the way up gave the wrist a late kick.
            right.reach.y-=loadArc*(heavy?.09f:.043f+.42f*(loadTime-.50f));
            const auto q=XMLoadFloat4(&sampled.weapon);
            const auto axis=XMVector3Rotate(XMVectorSet(0,1,0,0),q);
            const auto forward=XMVectorSet(0,0,1,0);
            const auto tilt=XMQuaternionNormalize(XMVectorSetW(XMVector3Cross(axis,forward),
              1+std::max(-.99f,XMVectorGetZ(axis))));
            const auto correction=XMQuaternionSlerp(XMQuaternionIdentity(),tilt,gather);
            XMStoreFloat4(&sampled.weapon,XMQuaternionNormalize(XMQuaternionMultiply(q,correction)));
          }
          if(loadTime<1) {
            const auto contactPose=take.At(impact);
            if(!heavy) {
              const float shorten=.21f*loadArc;
              auto& hand=sampled.side[1].reach;
              hand.x+=(contactPose.side[1].reach.x-hand.x)*shorten;
              hand.z+=(contactPose.side[1].reach.z-hand.z)*shorten;
              sampled.chest.y-=.137f*loadArc;
            }
            // A short cut changes line at the elbow with the point still
            // forward. Reserve the wider backswing for the overhead blow.
            using namespace DirectX;
            XMStoreFloat4(&sampled.weapon,XMQuaternionSlerp(XMLoadFloat4(&sampled.weapon),
              XMLoadFloat4(&contactPose.weapon),(heavy?.21f:.48f)*loadArc));
          }
        }
        if(ability==12) {
          // The alternate builder is still one committed strike. Accents
          // travel with the sampled arms through cancellation and recovery.
          const float follow=(t-impact)/(1-impact);
          const float emphasis=combat::Smooth(t/(impact*.64f))*(1-combat::Smooth((follow-.15f)/.7f));
          const auto tilt=[&](float roll) {
            using namespace DirectX;
            XMStoreFloat4(&sampled.weapon,XMQuaternionNormalize(XMQuaternionMultiply(
              XMLoadFloat4(&sampled.weapon),XMQuaternionRotationRollPitchYaw(0,0,roll*emphasis))));
          };
          auto& free=sampled.side[0];auto& held=sampled.side[1];
          if(style==1) {
            // Cant the bow around the shooting axis for the twin release.
            // The nock solve uses the same rolled frame for both hands.
            tilt(-.87f);
            sampled.chest.z-=.14f*emphasis;
            sampled.shift.y-=.065f*emphasis;
            sampled.pelvis.z-=.07f*emphasis;
          } else if(style==2) {
            // Ice travels from an elevated open palm. Keep the butt of
            // the staff on the weapon side during the counter-rotation.
            tilt(-.32f);
            held.reach.x+=.14f*emphasis;held.reach.y+=.12f*emphasis;
            free.reach.x-=.13f*emphasis;free.reach.y+=.29f*emphasis;
            sampled.chest.x-=.14f*emphasis;
            sampled.head.x+=.10f*emphasis;
            sampled.chest.y+=.17f*emphasis;
          } else if(style==3) {
            // Bring the reliquary to the heart, then turn the palm outward.
            tilt(.31f);
            held.reach.x-=.25f*emphasis;held.reach.y+=.31f*emphasis;
            held.reach.z-=.14f*emphasis;
            free.reach.x-=.18f*emphasis;free.reach.y-=.14f*emphasis;
            sampled.chest.y-=.36f*emphasis;sampled.head.y+=.29f*emphasis;
            sampled.chest.x-=.13f*emphasis;
          }
        }
        if(style==0 && lowEntry && loadTime<.69f) {
          // Enter through the elbow, not the first low hip key of the
          // standing take. The live guard and the demonstration both
          // used to accelerate upwards during the same 40 ms interval.
          // Carry the hilt towards the loaded key while the point trails.
          // Meet the unmodified descending arc before contact.
          const float gather=1-combat::Smooth((loadTime-.09f)/.60f);
          const auto liftPose=take.At(impact*SwordWindup(heavy?.49f:.52f,heavy));
          const float pull=gather*(heavy?.73f:.56f);
          const auto leading=hero::Blend(sampled,liftPose,pull);
          sampled.side[1].reach=leading.side[1].reach;
          sampled.side[1].elbow=leading.side[1].elbow;
          sampled.chest.y=leading.chest.y;
          if(!heavy)sampled.chest.y-=.18f*pull;
          sampled.side[1].reach.x+=.039f*pull;
          sampled.side[1].reach.z-=(heavy?.058f:.029f)*pull;
          if(chainedSword)sampled.weapon=leading.weapon;
          // Carry the hilt around the outside of the ribs. The short
          // cut otherwise retracts the elbow sharply behind the back,
          // then chases the wrist as the blade accelerates. A queued
          // cut already has forward extension in the outgoing hand.
          const float lead=1-combat::Smooth((loadTime-.18f)/.51f);
          auto& arm=sampled.side[1];
          const float reach=lead*(heavy?.035f:.075f);
          arm.reach.z+=reach;
          arm.reach.x-=.27f*reach;
          arm.elbow.z+=lead*(heavy?.085f:.21f);
          arm.elbow.y-=lead*(heavy?.095f:.17f);
        }
        if(style==0 && lowEntry && !heavy && loadTime<1) {
          // Start unwinding at the sternum before the elbow extends.
          // Distribute the change of line over the descending arc and
          // preserve both velocity and orientation at the strike marker.
          const float turn=combat::Smooth((loadTime-.17f)/.39f)*(1-combat::Smooth((loadTime-.56f)/.38f));
          sampled.chest.y-=.15f*turn;
          const float pass=combat::Smooth((loadTime-.32f)/.35f)*(1-combat::Smooth((loadTime-.67f)/.33f));
          const auto hit=take.At(impact);
          const auto arc=hero::Blend(sampled,hit,.154f*pass);
          sampled.side[1].reach=arc.side[1].reach;
          sampled.side[1].elbow=arc.side[1].elbow;
          sampled.weapon=arc.weapon;
        }
        heroStroke=hero::Blend(outgoingStroke,sampled,outgoingWeight>0?frameBlend:1.f);
        // The first keys of the standing take are below the belt. From
        // the high carry shorten that arc and meet the unaltered take
        // while still winding up. Queued cuts enter from their own guard.
        const float carryTime=lowEntry && !chainedSword && style==0?
          (1-entryReady)*(1-combat::Smooth((loadTime-.056f)/(heavy?.34f:.45f))):0.f;
        const float mix=outgoingWeight>0?frameBlend:1.f;
        runningEntry.x=outgoingEntry.x*(1-mix)+mix*carryTime*(heavy?1.40f:1.04f);
        runningEntry.y=outgoingEntry.y*(1-mix)+mix*carryTime*(heavy?.040f:.042f);
        elbowReserve=outgoingReserve+(reserve-outgoingReserve)*frameBlend;
        cuttingEdge.x=outgoingEdge.x+(edge.x-outgoingEdge.x)*frameBlend;
        cuttingEdge.y=outgoingEdge.y+(edge.y-outgoingEdge.y)*frameBlend;
        const bool special=style==0 && (ability==8 || ability==11 || (ability==12&&!returnCut) || ability==14);
        // Open the sword elbow through an interrupted return cut. The
        // two elbow guides can cross the shoulder-to-wrist axis even
        // though both endpoints are valid. Start on the handoff clock,
        // before the new attack has enough weight to guide the elbow.
        if(style==0 && ability==12 && !returnCut && outgoingWeight>0) {
          const float open=4*blend*(1-blend)*outgoingWeight;
          heroStroke.side[1].elbow.x+=.48f*open;
        }
        heroTechnique=outgoingTechnique+(float(special)-outgoingTechnique)*frameBlend;
      }
      // A weighted linear direction can collapse between opposing cuts. Its
      // later normalization whips the attached wrist through the zero vector.
      // Positions keep their weighted blend; orientation follows a unit arc.
      if(!playerclips::HasWeaponFrame(outgoing)||!playerclips::HasWeaponFrame(target))
        frame.weapon=BlendWeaponAim(outgoing.weapon,target.weapon,frameBlend);
      const float accentBlend=weight>.00001f?w*blend/weight:1;
      accent=outgoingAccent*(1-accentBlend)+AbilityAccent(style,ability,phase,playerclips::Collection()[unsigned(clip)].contact)*accentBlend;
      // The support/brace follows the outgoing strike too. Recomputing it from
      // the new phase in the pose builder reset the chest and pelvis in one
      // frame when an accepted attack interrupted the previous recovery.
      const auto body=staff?CombatWeight{}:AttackWeight(bow,heavy,phase,playerclips::Collection()[unsigned(clip)].contact);
      mechanics=outgoingMechanics*(1-accentBlend)+body*accentBlend;
      if(clock>=end) {tail=false;clock=-1;weight=0;}
    } else if(cancelAge<cancelDuration) {
      const float previousCancel=combat::Smooth(cancelAge/cancelDuration);
      cancelAge=std::min(cancelDuration,cancelAge+dt);frame=outgoing;
      // The frozen wind-up carries an incoming stance as well as a weapon
      // frame. Return that stance continuously on cancellation; otherwise
      // its last nonzero sample drops straight from carry into combat guard.
      const float nextCancel=combat::Smooth(cancelAge/cancelDuration);
      const float release=(nextCancel-previousCancel)/std::max(.000001f,1-previousCancel);
      entryReady+=(ready-entryReady)*release;
      weight=outgoingWeight*(1-nextCancel);
    } else weight=0;
    last=active?seconds:-1;
  }
};
}
