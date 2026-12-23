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
#include "game/RuneView.h"
#include "game/ExpeditionView.h"
#include "game/PopulationView.h"
#include "game/ClassEffects.h"
#include <cmath>

namespace presentation {
bool RenderFrame::Draw(Renderer& renderer,WorldView& resources,ui::HudLayout& result,const Camera* review) const {
  result.Reset();
  if(!ready_ || !renderer.FrameActive())return false;
  const localization::DisplayScope language(language_);
  renderer.SetAtmosphereTime(atmosphereTime_);
  const auto& night=scene_.World().watch.night;
  const auto shore=rpg::DrownedQuay::Distance(scene_.Player().position,rpg::DrownedQuay::centre);
  if(hud_.Gate().bell.Active())renderer.SetNight(.59f+.085f*hud_.Gate().bell.wave);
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
  bellview::Hero(renderer,scene_.World().watch.after,player,y,facing_,time_,playerOutfit,player_,scene_.Player().hurtFlash>0?XMFLOAT4{1,.48f,.35f,1}:
    XMFLOAT4{rpg::DescribeClass(scene_.Player().classId).color[0],rpg::DescribeClass(scene_.Player().classId).color[1],rpg::DescribeClass(scene_.Player().classId).color[2],1});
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
    CharacterOutfit enemyOutfit; enemyOutfit.armor=captain; enemyOutfit.helm=captain;
    enemyOutfit.face=HumanFace::Broad;enemyOutfit.appearance={0,1,0};
    if(enemy.kind==rpg::EnemyKind::Wraith) {enemyOutfit.weapon=false;enemyOutfit.cloak=true;}
    if(enemy.Boss()) {enemyOutfit.shoulders=true;enemyOutfit.cloak=true;enemyOutfit.gloves=true;}
    const auto& pose=actors_[i];
    if(enemy.kind!=rpg::EnemyKind::Trainer) {
      const auto asset=enemy.kind==rpg::EnemyKind::Wolf?authored::Asset::Wolf:enemy.kind==rpg::EnemyKind::Boar?authored::Asset::Boar:enemy.kind==rpg::EnemyKind::Wraith?authored::Asset::Revenant:
        (captain||enemy.kind==rpg::EnemyKind::Reaver)?authored::Asset::Orc:authored::Asset::Skeleton;
      const auto gesture=actors_[i].gesture;
      // The paws leave the ground only during the simulated lunge. A
      // rooted wolf stays planted. At contact the asset is grounded again.
      float lift=0,yaw=pose.facing;
      if(enemy.followUp && enemy.windup>0 && enemy.stunned<=0 && enemy.rooted<=0) {
        if(enemy.kind==rpg::EnemyKind::Wolf && enemy.windup<rpg::Enemy::leapSeconds) {
          const float u=1-enemy.windup/rpg::Enemy::leapSeconds;
          lift=1.86f*u*(1-u);
        } else if(enemy.kind==rpg::EnemyKind::Boar) {
          const float u=1-enemy.windup/enemy.WindupDuration();
          // Load the shoulder then drive across the locked cone and settle.
          yaw+=.43f*std::sin(u*motion::tau)*std::sin(u*motion::tau*.5f);
        }
      }
      renderer.DrawAnimatedAsset(asset,{enemy.position.x,ground+lift,enemy.position.z},yaw,float(actors_[i].clock),pose.phase,pose.attack,actors_[i].travel,3,
        enemy.hitFlash>0?XMFLOAT4{1,.7f,.55f,1}:XMFLOAT4{1,1,1,1},gesture,FrontierLook(enemy));
    } else DrawPreparedCharacter(renderer,enemy.position,ground,pose.facing,
      enemy.hitFlash>0?XMFLOAT4{1,.7f,.55f,1}:enemy.kind==rpg::EnemyKind::Trainer?XMFLOAT4{.55f,.46f,.22f,1}:enemy.kind==rpg::EnemyKind::Wraith?XMFLOAT4{.35f,.30f,.61f,1}:enemy.kind==rpg::EnemyKind::Reaver?XMFLOAT4{.53f,.34f,.19f,1}:captain?XMFLOAT4{.36f,.19f,.48f,1}:XMFLOAT4{.65f,.2f,.25f,1},
      enemyOutfit,trainer_,std::uint64_t(enemy.id)+16);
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
