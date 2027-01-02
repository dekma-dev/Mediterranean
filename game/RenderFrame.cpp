#include "game/RenderFrame.h"
#include "engine/SceneTrace.h"
#include "game/FrontierLook.h"
#include "engine/Renderer.h"
#include "game/TerrainSurface.h"
#include "game/CourtView.h"
#include "game/WatchView.h"
#include "game/NorthView.h"
#include "game/ConvoyView.h"
#include "game/CrossingView.h"
#include "game/AfterBellView.h"
#include "game/FeverWardView.h"
#include "game/SaltCuttersView.h"
#include "game/TideLedgerView.h"
#include "game/IronBellView.h"
#include "game/LanternView.h"
#include "game/BreadView.h"
#include "game/TrailCampView.h"
#include "game/TuskView.h"
#include "game/WolfView.h"
#include "game/RuneView.h"
#include "game/ExpeditionView.h"
#include "game/PopulationView.h"
#include "game/ClassEffects.h"
#include <cmath>

namespace presentation {
namespace {
// Soft ground marks follow the actual paw trail. Sample the tangent plane
// once per footprint so the pads sit on slopes without billboarding.
void ScoutTracks(Renderer& renderer,const rpg::WolfRescue::Companion& wolf) {
  if(!wolf.guiding || !wolf.visible)return;
  for(const auto& print:wolf.tracks) {
    if(print.life<=0)continue;
    const float s=std::sin(print.yaw),c=std::cos(print.yaw);
    const auto p=print.position;
    const auto ground=rpg::WorldMap::Height;
    const float h=ground(p);
    const float dx=(ground({p.x+.12f,p.z})-ground({p.x-.12f,p.z}))/.24f;
    const float dz=(ground({p.x,p.z+.12f})-ground({p.x,p.z-.12f}))/.24f;
    const auto at=[&](float u,float v){
      const float x=c*u+s*v,z=c*v-s*u;
      return DirectX::XMFLOAT3{p.x+x,h+.035f+x*dx+z*dz,p.z+z};
    };
    const float opacity=std::min(1.f,print.life*1.6f);
    const auto pad=[&](float x,float z,float w,float d){
      renderer.DrawGroundMark(at(x-w,z-d),at(x-w,z+d),at(x+w,z+d),at(x+w,z-d),
        {.33f,.94f,1.f,.96f*opacity});
    };
    pad(0,-.058f,.123f,.105f);
    for(float side:{-1.f,1.f}){
      pad(.116f*side,.031f,.047f,.066f);
      pad(.042f*side,.101f,.046f,.072f);
    }
  }
}
// A survey pin belongs to the live HUD. Use opaque, depth-tested geometry
// so cliffs and houses hide it. It has no collider, shadow or attack budget.
void WaypointFlag(Renderer& renderer,rpg::Vec2 point,float time) {
  using M=visual::Mesh;
  using S=visual::Material;
  constexpr auto noShadow=visual::ShadowMode::None;
  const float y=rpg::WorldMap::Height(point);
  renderer.DrawMesh(M::Box,{point.x,y+.63f,point.z},{.037f,1.32f,.037f},
    {.48f,.35f,.16f,1},S::Wood,0,0,noShadow);
  renderer.DrawMesh(M::SphereLow,{point.x,y+1.32f,point.z},{.087f,.10f,.087f},
    {.98f,.81f,.44f,1},S::Metal,0,0,noShadow);
  float x=point.x,z=point.z;
  for(int i=0;i<8;++i){
    const float u=(i+.5f)/8;
    const float yaw=.32f+.34f*std::sin(time*3.1f-u*6);
    const float dx=.065f*std::cos(yaw),dz=-.065f*std::sin(yaw);
    const DirectX::XMFLOAT4 tint=i==1?DirectX::XMFLOAT4{.84f,.94f,1,1}:DirectX::XMFLOAT4{.13f,.55f,.92f,1};
    renderer.DrawMesh(M::Box,{x+dx*.5f,y+1.08f-.047f*u,z+dz*.5f},{.068f,.33f*(1-u),.009f},
      tint,S::Cloth,yaw,0,noShadow);
    x+=dx;z+=dz;
  }
}
}
bool RenderFrame::Draw(Renderer& renderer,WorldView& resources,ui::HudLayout& result,const Camera* review) const {
  result.Reset();
  if(!ready_ || !renderer.FrameActive())return false;
  const localization::DisplayScope language(language_);
  renderer.SetAtmosphereTime(atmosphereTime_);
  const auto& night=scene_.World().watch.night;
  const auto shore=rpg::DrownedQuay::Distance(scene_.Player().position,rpg::DrownedQuay::centre);
  if(hud_.Gate().bell.Peal())renderer.SetNight(.28f+.075f*hud_.Gate().bell.wave);
  else if(hud_.Gate().bell.Choir())renderer.SetNight(.48f);
  else if(hud_.Gate().bell.Active())renderer.SetNight(.59f+.085f*hud_.Gate().bell.wave);
  else if(rpg::WorldMap::Offshore(scene_.Player().position)) {
    const auto& a=scene_.World().watch.cutters;
    // Dawn breaks as the pilot takes the three runners in tow.
    const float first=(a.taken || a.faults)?1.f:a.Running()?std::min(1.f,a.clock/4.f):0.f;
    const float captures=a.taken+(a.settle?1-a.settle/rpg::SaltCutters::recoil:0.f);
    renderer.SetNight(1.f-.34f*first-.12f*captures);
  }
  else if(scene_.World().watch.cutters.Paid() && shore<32.f)
    renderer.SetNight((scene_.World().watch.inquest.Paid()?.21f:.61f)*std::clamp((32.f-shore)/12.f,0.f,1.f));
  else if(night.Active())renderer.SetNight(std::clamp((33.f-night.distance)/13.f,0.f,1.f));
  else if(const auto d=rpg::Anchorage::Dist(scene_.Player().position,{54,106});d<35.f)
    renderer.SetNight(.64f*std::clamp((35.f-d)/12.f,0.f,1.f));
  else if(const auto toll=rpg::Tollhouse::Dist(scene_.Player().position,{-52,98});toll<32.f)
    renderer.SetNight(std::max(.46f*std::clamp((40.f-shore)/16.f,0.f,1.f),.67f*std::clamp((32.f-toll)/12.f,0.f,1.f)));
  else if(const auto mill=rpg::SaltMill::Distance(scene_.Player().position,rpg::SaltMill::centre);mill<34)
    renderer.SetNight(.55f*std::clamp((34.f-mill)/11.f,0.f,1.f));
  else if(!scene_.World().watch.quay.Offer() && shore<40.f)renderer.SetNight(.46f*std::clamp((40.f-shore)/16.f,0.f,1.f));
  else if(const float light=std::max(scene_.World().watch.vigil.dusk,scene_.World().watch.wagon.daybreak);light>0)renderer.SetNight(light);
  else if(!scene_.World().watch.lanterns.Offered()) {
    const float edge=rpg::LanternRun::Distance(scene_.Player().position,{-12,-25});
    const float dusk=std::clamp((15.f-edge)/7.5f,0.f,1.f);
    renderer.SetNight(.56f*dusk*dusk*(3-2*dusk));
  }
  if(!renderer.HasTerrainSurface() && !renderer.SetTerrainSurface(BuildTerrainSurface(hud_.Map()),terrainSurfaceSize))return false;
  using DirectX::XMFLOAT3;using DirectX::XMFLOAT4;
  const auto player=scene_.Player().position;const float y=scene_.Player().worldHeight;
  const auto& view=review && !drawInterface_?*review:camera_;
  renderer.SetCamera(view.eye,view.target);
  if(!review && scene_.Player().health>0) {
    // Keep the normal orbit and zoom even when the player passes under
    // branches. Never clear a view to an enemy through gameplay cover.
    XMFLOAT4 opponent{};
    const auto id=scene_.Player().attackTarget;
    const auto* foe=id?scene_.FindActor(id):scene_.Target();
    if(foe && foe->health>0 && foe->state!=rpg::EnemyState::Returning &&
        hud_.Map().CanTravel(player,foe->position,.05f)) {
      opponent={foe->position.x,rpg::WorldMap::Height(foe->position)+foe->contactHeight,
        foe->position.z,foe->Beast()?1.32f:1.5f};
    }
    renderer.SetCanopySubjects({player.x,y+1.f,player.z,1.57f},opponent);
  }
  SustainedEffects::Warnings(renderer,scene_.Warnings());
  for(unsigned i=0;i<scene_.Warnings().count;++i)
    if(warnings_[i])castfx::PrepareEnemy(renderer,scene_.Warnings().rows[i].actor,*warnings_[i]);
  diagnostics::SceneTrace::Begin(diagnostics::SceneCost::Scenery);
  resources.Draw(renderer,hud_.Map(),time_,scene_.Sparring(),merchant_,keeper_,player,training_,&world_);
  diagnostics::SceneTrace::Begin(diagnostics::SceneCost::Encounters);
  populationview::Embers(renderer,scene_.Player().position,time_);
  courtview::Draw(renderer,scene_,time_);
  watchview::Draw(renderer,scene_,time_);
  if(!hud_.Gate().Active() && !scene_.Replay())lanternview::Draw(renderer,scene_,time_);
  northview::Draw(renderer,scene_,time_);
  convoyview::Draw(renderer,scene_,time_);
  crossingview::Draw(renderer,scene_,time_);
  sealview::Draw(renderer,scene_,time_);
  defenceview::Draw(renderer,scene_,time_);
  bellview::Draw(renderer,scene_,time_);
  vigilview::Draw(renderer,scene_,time_);
  dawnview::Draw(renderer,scene_,time_);
  feverview::Draw(renderer,scene_,time_);
  quayview::Draw(renderer,scene_,time_);
  ledgerview::Draw(renderer,scene_,time_);
  ironview::Draw(renderer,scene_,hud_.Gate(),time_);
  if(drawInterface_ && hud_.InvocationAim().valid &&
     interface_.PreviewInvocation(float(renderer.Width()),float(renderer.Height())))
    runeview::Preview(renderer,scene_.Player().position,hud_.Engraving().kind,hud_.InvocationAim(),time_);
  runeview::Draw(renderer,scene_.Player(),hud_.Engraving(),time_);
  millview::Draw(renderer,scene_,time_);
  tollview::Draw(renderer,scene_,time_);
  harbourview::Draw(renderer,scene_,time_);
  lightview::Draw(renderer,scene_,time_);
  reefview::Draw(renderer,scene_,time_);
  expeditionview::Draw(renderer,scene_,time_);
  if(scene_.World().ritualActive) {
    const auto center=rpg::WorldMap::ritualSite;
    // The visible boundary is the same five-metre circle used by simulation.
    // Sample the heightfield at every ribbon corner, including sloping edges.
    const bool charging=scene_.World().ritualCharge>0;
    const XMFLOAT4 color=scene_.World().ritualStage==4?XMFLOAT4{.35f,.8f,.55f,.45f}:
      charging?XMFLOAT4{.55f,.76f,1,.5f}:XMFLOAT4{.65f,.58f,.36f,.32f};
    const auto at=[&](float a,float radius) -> XMFLOAT3 {
      const rpg::Vec2 p{center.x+std::cos(a)*radius,center.z+std::sin(a)*radius};
      return {p.x,rpg::WorldMap::Height(p)+.065f,p.z};
    };
    for(int i=0;i<48;++i) {
      const float a=i*6.2831853f/48,b=(i+1)*6.2831853f/48;
      renderer.DrawEffectRibbon(at(a,4.97f),at(a,5.03f),at(b,5.03f),at(b,4.97f),color,1,1);
    }
  }
  using M=visual::Mesh;
  using S=visual::Material;
  if(drawInterface_ && interface_.hasWaypoint && !hud_.Gate().Active() && scene_.Player().health>0) {
    const auto pin=interface_.waypoint;
    if(std::hypot(pin.x-player.x,pin.z-player.z)<40)WaypointFlag(renderer,pin,time_);
  }
  if(scene_.FriendlyTarget()>=0) {
    const auto p=rpg::Simulation::FriendlyPosition(scene_.FriendlyTarget());
    renderer.DrawEffectRing({p.x,rpg::WorldMap::Height(p)+.035f,p.z},.65f,{.35f,.85f,.4f,.65f});
  }
  for(std::size_t i=0;i<scene_.Dummies().size();++i) {
    const auto& dummy=scene_.Dummies()[i];
    if(!scene_.ShowsDummy(dummy))continue;
    const float ground=rpg::WorldMap::Height(dummy.position);
    if(scene_.Target() && scene_.Target()->id==dummy.id)
      renderer.DrawEffectRing({dummy.position.x,ground+.035f,dummy.position.z},.65f,{.85f,.65f,.25f,.65f});
  }
  const auto playerOutfit=scene_.Player().outfit;
  const auto& dye=rpg::DescribeClass(scene_.Player().classId).color;
  const auto heroTint=scene_.Player().hurtFlash>0?XMFLOAT4{1,.48f,.35f,1}:XMFLOAT4{dye[0],dye[1],dye[2],1};
  const auto& patrol=scene_.World().watch;
  XMFLOAT3 hands{};
  if(patrol.camp.Busy())
    campview::Work(renderer,patrol,player,y,facing_,playerOutfit,player_,heroTint);
  else if(patrol.bread.Carrying() || patrol.bread.canCatch)
    hands=breadview::Receive(renderer,patrol.bread,patrol.lanterns,player,y,facing_,playerOutfit,player_,heroTint);
  else if(const auto& escort=scene_.World().watch.lanterns;escort.aid>0)
    lanternview::Tend(renderer,escort,player,y,facing_,playerOutfit,player_,heroTint);
  else bellview::Hero(renderer,scene_.World().watch.after,player,y,facing_,time_,playerOutfit,player_,heroTint);
  if(!hud_.Gate().Active() && !scene_.Replay()) {
    breadview::Draw(renderer,scene_,time_,hands);
    campview::Draw(renderer,scene_,time_);
    tuskview::Draw(renderer,patrol.hunt,player,time_);
    if(drawInterface_ && interface_.hasWaypoint)ScoutTracks(renderer,patrol.rescue.wolf);
    wolfview::Draw(renderer,patrol,player,scene_.Player().height,time_);
  }
  const auto anchor=rpg::WorldMap::astralAnchor;
  const bool stable=scene_.World().anchorStable;
  const XMFLOAT4 crystal=stable?XMFLOAT4{.3f,.95f,.65f,1}:XMFLOAT4{.72f,.4f,.95f,1};
  renderer.DrawMesh(M::Rock,{anchor.x,.12f,anchor.z},{1.2f,.32f,1.2f},{.45f,.42f,.55f,1},S::Stone);
  renderer.DrawMesh(M::Crystal,{anchor.x,1.1f+std::sin(time_*2)*.12f,anchor.z},{.65f,1.4f,.65f},crystal,S::Glow,time_*.5f,0,visual::ShadowMode::None);
  if (scene_.World().channeling) {
    for (int i=0;i<8;++i) {
      const float angle=time_*2+i*.7854f;
      renderer.DrawMarkerBox({anchor.x+std::sin(angle),.5f+scene_.World().channelProgress,anchor.z+std::cos(angle)},
        {.15f,.15f,.15f},crystal,angle);
    }
  }
  diagnostics::SceneTrace::Begin(diagnostics::SceneCost::Actors);
  const auto& enemies=scene_.Combatants();
  for (int i=0;i<static_cast<int>(enemies.size())+int(scene_.Sparring());++i) {
    const auto& enemy=i<int(enemies.size())?enemies[i]:scene_.Trainer();
    if(rpg::VillageDefence::Ram(enemy.id))continue;
    if(enemy.Beast() && std::hypot(enemy.position.x-player.x,enemy.position.z-player.z)>36)continue;
    const float ground=rpg::WorldMap::Height(enemy.position);
    if (enemy.health<=0) {
      if (!enemy.looted) {
        if(enemy.kind!=rpg::EnemyKind::Trainer) {
          const auto asset=enemy.kind==rpg::EnemyKind::Wolf?authored::Asset::Wolf:enemy.kind==rpg::EnemyKind::Boar?authored::Asset::Boar:enemy.kind==rpg::EnemyKind::Wraith?authored::Asset::Revenant:
            (enemy.kind==rpg::EnemyKind::Captain||enemy.kind==rpg::EnemyKind::Reaver)?authored::Asset::Orc:authored::Asset::Skeleton;
          const auto& defeat=actors_[i].defeat;const float keep=defeat.Remaining();
          renderer.DrawAnimatedAsset(asset,{enemy.position.x,ground,enemy.position.z},enemy.facing,defeat.time,
            defeat.gait,defeat.attack*keep,defeat.travel*keep,3,{.8f,.8f,.8f,1},defeat.Gesture(),FrontierLook(enemy));
        } else renderer.DrawMesh(M::Rock,{enemy.position.x,ground+.22f,enemy.position.z},{.55f,.44f,.45f},{.51f,.34f,.15f,1},S::Cloth);
        renderer.DrawMesh(M::Crystal,{enemy.position.x,ground+1.f+std::sin(time_*3)*.1f,enemy.position.z},{.18f,.3f,.18f},{1,.82f,.3f,1},S::Glow,0,0,visual::ShadowMode::None);
      }
      continue;
    }
    const bool captain=enemy.kind==rpg::EnemyKind::Captain;
    const auto& pose=actors_[i];
    if(enemy.kind!=rpg::EnemyKind::Trainer) {
      const auto asset=enemy.kind==rpg::EnemyKind::Wolf?authored::Asset::Wolf:enemy.kind==rpg::EnemyKind::Boar?authored::Asset::Boar:enemy.kind==rpg::EnemyKind::Wraith?authored::Asset::Revenant:
        (captain||enemy.kind==rpg::EnemyKind::Reaver)?authored::Asset::Orc:authored::Asset::Skeleton;
      auto gesture=actors_[i].gesture;
      if(enemy.id==rpg::WolfRescue::hunter) {
        const auto& rescue=patrol.rescue;
        using Phase=rpg::WolfRescue::Phase;
        const float draw=rescue.phase==Phase::Draw?.3f+.7f*rescue.Fraction():
          rescue.phase==Phase::Bolt?1-rescue.Fraction():rescue.phase==Phase::Mark?rescue.Fraction():0;
        gesture.rightLift+=.83f*draw;gesture.leftLift+=.6f*draw;
        gesture.yaw+=.4f*draw;
      }
      // The wolf's airborne arc is already in the shared pose, including
      // contact sampling. Do not lift it a second time just for drawing.
      float yaw=pose.facing;
      if(enemy.id==rpg::TuskHunt::id && (patrol.hunt.Aiming() || patrol.hunt.phase==rpg::TuskHunt::Phase::Charge))
        yaw=patrol.hunt.yaw;
      renderer.DrawAnimatedAsset(asset,{enemy.position.x,ground,enemy.position.z},yaw,float(actors_[i].clock),pose.phase,pose.attack,actors_[i].travel,3,
        enemy.hitFlash>0?XMFLOAT4{1,.7f,.55f,1}:XMFLOAT4{1,1,1,1},gesture,FrontierLook(enemy));
    } else DrawPreparedCharacter(renderer,enemy.position,ground,pose.facing,
      enemy.hitFlash>0?XMFLOAT4{1,.7f,.55f,1}:XMFLOAT4{.55f,.46f,.22f,1},
      CharacterOutfit::Trainer(),trainer_,std::uint64_t(enemy.id)+16);
    if (scene_.Target() && enemy.id==scene_.Target()->id) {
      // An open ground outline leaves feet and shadows visible. Health belongs
      // to the target HUD instead of a floating opaque block above the head.
      const auto point=[&](float angle,float radius) -> XMFLOAT3 {
        const rpg::Vec2 p{enemy.position.x+std::sin(angle)*radius,enemy.position.z+std::cos(angle)*radius};
        return {p.x,rpg::WorldMap::Height(p)+.035f,p.z};
      };
      const bool leaving=enemy.state==rpg::EnemyState::Returning;
      const XMFLOAT4 tint=leaving?XMFLOAT4{.54f,.62f,.72f,.55f}:
        enemy.searchLeft>0?XMFLOAT4{1,.71f,.22f,.84f}:XMFLOAT4{1,.18f,.07f,.88f};
      const float radius=enemy.Boss()?1.08f:enemy.kind==rpg::EnemyKind::Boar?.89f:.74f;
      for(int segment=0;segment<48;++segment) {
        if((leaving || enemy.searchLeft>0) && segment%4==0)continue;
        const float a=segment*motion::tau/48,b=(segment+1)*motion::tau/48;
        renderer.DrawEffectRibbon(point(a,radius-.07f),point(a,radius),point(b,radius),point(b,radius-.07f),tint);
      }
      if(!leaving)for(int n=0;n<4;++n) {
        const float a=n*motion::tau*.25f+time_*.36f;
        const float d=radius+.13f+.043f*std::sin(time_*5);
        for(float sign:{-1.f,1.f})renderer.DrawEffectRibbon(point(a,d-.13f),point(a,d-.045f),
          point(a+.17f*sign,d+.11f),point(a+.17f*sign,d+.055f),tint);
      }
    }
  }
  if(preparing_)castfx::Prepare(renderer,scene_.Player(),sockets_);
  effects_.Illuminate(renderer,scene_.Player(),sockets_);
  castfx::Discipline(renderer,scene_.Player(),sockets_,time_);
  sustained_.Render(renderer,scene_.Player(),time_,facing_);
  effects_.Render(renderer,&sockets_);
  if(drawInterface_ && hud_.Gate().practice)ironview::PracticeTrail(renderer,interface_.review);
  diagnostics::SceneTrace::Begin(diagnostics::SceneCost::Hud);
  const bool drawInterface=drawInterface_;
  if (drawInterface && !interface_.Draw(renderer,hud_,time_,debug_,camera_.yaw,result,scene_.Feedback()))return false;
  if(!renderer.FrameActive()){result.Reset();return false;}
  // Even a hidden HUD publishes an empty valid layout, clearing old hit areas.
  result.source=source_;result.revision=revision_;result.publication=sequence_;
  result.school=scene_.Player().classId;
  result.width=float(renderer.Width());result.height=float(renderer.Height());
  result.state=interface_.StateKey();result.valid=true;
  return true;
}
}
