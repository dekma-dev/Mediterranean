#pragma once
#include <cstdint>
#include <array>
#include <memory>
#include <vector>
#include "game/Terrain.h"
#include "game/TradingPlatform.h"

namespace rpg {
using EntityId = std::uint32_t;
struct Vec2 { float x = 0, z = 0; };
struct Trail { Vec2 from,to; float halfWidth; bool paved; };
struct GroundSurface { float dirt=0,paving=0; };
struct GroundCover { Vec2 position; float scale,yaw; bool shrub; };
enum class LandscapeKind { Boulder,Barrel,Crate,Cart,Well,Bench,Logs,Sacks,Fence,Lantern,Stump };
struct LandscapeDetail {LandscapeKind kind;Vec2 position;float scale=1,yaw=0;};
struct Resident { const char* name; const char* greeting; Vec2 position; };
enum class PropKind { Building, Tree, Ruin,Counter,SurveyStone,Dressing };
enum class BuildingRole { Homestead,WatchHall,Storehouse,TrainingHall };
struct Obstacle {
  Vec2 center;
  float halfX, halfZ, height;
  PropKind kind = PropKind::Building;
  BuildingRole role = BuildingRole::Homestead;
  int introducedVersion = 0;
  float canopyRadius=2.f;
  float RoofHeight() const { return halfX*.75f; }
  // Camera bounds include the art silhouette; actors still collide with trunks
  // and wall footprints so they can walk underneath foliage and roof overhangs.
  float CameraHalfX() const { return kind==PropKind::Tree?canopyRadius:halfX+(kind==PropKind::SurveyStone?.05f:.35f); }
  float CameraHalfZ() const { return kind==PropKind::Tree?canopyRadius:halfZ+(kind==PropKind::Building?.45f:kind==PropKind::SurveyStone?.05f:.35f); }
  float CameraHeight() const { return kind==PropKind::Counter?3.1f:
    height+(kind==PropKind::Dressing?0:kind==PropKind::Building?RoofHeight()+1.f:kind==PropKind::Tree?.5f:kind==PropKind::SurveyStone?.15f:1.f); }
};

// Shared by simulation, navigation, rendering and map UI. No platform dependencies.
class WorldMap {
public:
  WorldMap();
  static constexpr float halfWidth = terrain::halfWidth, halfDepth = terrain::halfDepth;
  static constexpr float surveyWidth=2*(halfWidth+4),surveyDepth=2*(halfDepth+4);
  // The lamp station is a second walkable component, reached only by boat.
  // Keep the terrain raster and its shader UVs in the mainland coordinate system.
  static constexpr Vec2 station{51,158},extent{17,16};
  static constexpr float northLimit=station.z+extent.z,atlasDepth=2*(northLimit+4);
  static constexpr float quayFloor=1.72f;
  static constexpr bool Offshore(Vec2 p){return p.z>halfDepth;}
  static constexpr unsigned maxCover=1700,maxShrubs=360;
  static constexpr int sceneryVersion=24;
  static constexpr Vec2 spawn{0,-10}, questGiver{-3,-10};
  static constexpr Vec2 astralAnchor{0,12.8f};
  static constexpr Vec2 trainingPost{12,-2};
  static constexpr Vec2 quartermaster{3,-12};
  static constexpr std::array<Resident,15> residents{{
    {"Warden Elian","Elian: the western watch needs a veteran. Finish the keeper's seven dispatches, then return.",{-21,2}},
    {"Surveyor Mara","Mara: the eastern coast needs a new survey. Warden Elian will send you to me when the west road is safe.",{21,3}},
    {"Archivist Serevan","Serevan: the old northern bastion still answers the beacon. Bring Mara's survey before we open its sealed road.",{10,18}},
    {"Ranger Veyra","Veyra: the hill road is watched. Break their signals before entering the pass.",{-46,20}},
    {"Keeper Orin","Orin: follow the lantern road to the eastern observatory. The wardens have lost their minds.",{44,32}},
    {"Marshal Radan","Radan: the northern gate is held by two squads. Draw them apart; their commander punishes a frontal assault.",{-8,56}},
    {"Caravaner Tessa","Tessa: our supply carts never reached the south road. Find the three caches before the raiders burn them.",{-39,-85}},
    {"Warden Ilar","Ilar: the ridge beacon must survive three answers from the mist. Prepare before you kindle it.",{-74,-70}},
    {"Captain Vesna","Vesna: the iron court commands every road in the southern province. Break its patrols before challenging the captain.",{73,-91}},
    {"Farmer Darya","Darya: the boars have rooted through our winter grain. The farm road is no longer safe.",{-27,-30}},
    {"Sawyer Boris","Boris: wolves follow the scent of our pack animals. Keep the timber road open.",{29,-30}},
    {"Forester Yana","Yana: three chests of planting records lie beyond the old pines. Bring them back intact.",{-68,25}},
    {"Hunter Sevastian","Sevastian: the grey pack follows a scarred leader. Separate its guards before the hunt.",{73,41}},
    {"Herbalist Lada","Lada: the great sow has driven everyone from the reed beds. Her brood will defend her.",{-68,74}},
    {"Quarryman Makar","Makar: our medicine chests were abandoned when the boars reached the cutting ground.",{69,82}}
  }};
  static constexpr std::array<Vec2,3> surveySites{{{22,11},{26,22},{16,25}}};
  static constexpr std::array<Vec2,9> expeditionSites{{{-54,34},{-45,46},{-36,51},{53,42},{46,52},{36,58},{-53,-98},{-37,-109},{-23,-100}}};
  static constexpr Vec2 ritualSite{-86,-91};
  // Ground-mounted plates do not add new collision to existing saves.
  static constexpr std::array<Vec2,3> courtSeals{{{86,-96},{63,-116},{94,-122}}};
  static constexpr Vec2 dockMin{platform::minX,platform::minZ},dockMax{platform::maxX,platform::maxZ};
  const std::vector<Obstacle>& Obstacles() const { return obstacles_; }
  const std::vector<Trail>& Trails() const { return trails_; }
  const std::vector<GroundCover>& Cover() const { return cover_; }
  const std::vector<LandscapeDetail>& Details() const {return details_;}
  GroundSurface SurfaceAt(Vec2 position) const;
  float GroundTraction(Vec2 position) const;
  static float Height(Vec2 p) {return Offshore(p)?quayFloor:platform::Floor(p.x,p.z,terrain::Height(p.x,p.z));}
  bool CanStand(Vec2 position, float radius) const;
  bool CanTravel(Vec2 from, Vec2 to, float radius) const;
  Vec2 MoveAndSlide(Vec2 from,Vec2 displacement,float radius) const;
  Vec2 MoveUntilContact(Vec2 from,Vec2 displacement,float radius) const;
  std::vector<Vec2> FindPath(Vec2 from, Vec2 to, float radius = .45f) const;
  void RecoverOldSceneryPosition(Vec2& position,float radius,int savedVersion) const;
  const char* AreaName(Vec2 position) const;
private:
  struct Navigation;
  std::shared_ptr<const Navigation> navigation_;
  const std::vector<Obstacle>& Nearby(Vec2 from,float reach) const;
  Vec2 Sweep(Vec2 from,Vec2 displacement,float radius,bool slide) const;
  explicit WorldMap(bool build);
  void BuildLocation();
  void BuildGroundCover();
  std::vector<Obstacle> obstacles_;
  std::vector<Trail> trails_;
  std::vector<GroundCover> cover_;
  std::vector<LandscapeDetail> details_;
};
}
