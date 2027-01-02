#include "game/WorldMap.h"
#include "game/Population.h"
#include "game/TuskHunt.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <queue>

namespace rpg {
namespace {
constexpr int columns=int(WorldMap::halfWidth)*2-1,rows=int(WorldMap::halfDepth+WorldMap::northLimit)-1,total=columns*rows;
constexpr Vec2 Point(int index) {
  return {float(index%columns)-(WorldMap::halfWidth-1),float(index/columns)-(WorldMap::halfDepth-1)};
}
constexpr unsigned Edge(int dx,int dz) {return 1u<<((dz+1)*3+dx+1);}

bool Intersects(const Obstacle& o,Vec2 p,float radius) {
  const float dx=p.x-std::clamp(p.x,o.center.x-o.halfX,o.center.x+o.halfX);
  const float dz=p.z-std::clamp(p.z,o.center.z-o.halfZ,o.center.z+o.halfZ);
  return dx*dx+dz*dz<radius*radius;
}

// Keep the original 10 cm lattice, including grazing and reverse queries.
// Clip the sample indices on the dominant axis, never resample the segment.
bool Crosses(const Obstacle& o,Vec2 from,Vec2 to,float radius,int steps) {
  const float margin=radius+.0001f;
  if(std::max(from.x,to.x)<o.center.x-o.halfX-margin || std::min(from.x,to.x)>o.center.x+o.halfX+margin ||
     std::max(from.z,to.z)<o.center.z-o.halfZ-margin || std::min(from.z,to.z)>o.center.z+o.halfZ+margin)return false;
  int first=1,stop=steps;
  const float dx=to.x-from.x,dz=to.z-from.z;
  if(steps>24) {
    const bool x=std::abs(dx)>=std::abs(dz);
    const float span=(x?o.halfX:o.halfZ)+margin;
    const float d=x?o.center.x-from.x:o.center.z-from.z;
    const float ratio=steps/(x?dx:dz);
    const float mid=d*ratio,width=span*std::abs(ratio);
    first=std::max(first,int(mid-width)-1);
    stop=std::min(stop,int(mid+width)+2);
  }
  for(int i=first;i<stop;++i) {
    const float t=float(i)/steps;
    if(Intersects(o,{from.x+dx*t,from.z+dz*t},radius))return true;
  }
  return false;
}
}

// Built once from the final collision geometry, shared by all simulation
// snapshots. No actor, search queue or mutable cache lives in this index.
struct WorldMap::Navigation {
  static constexpr float side=8.f,padding=2.f;
  static constexpr int width=int(halfWidth*2/side)+1,depth=int((halfDepth+northLimit)/side)+1;
  static int X(float x){return std::clamp(int((x+halfWidth)/side),0,width-1);}
  static int Z(float z){return std::clamp(int((z+halfDepth)/side),0,depth-1);}
  std::array<std::vector<Obstacle>,width*depth> buckets;
  std::array<std::uint16_t,total> blocked{};
  std::array<float,total> height{};

  explicit Navigation(const WorldMap& map) {
    constexpr float actor=.45f;
    for(int i=0;i<total;++i) {
      const auto p=Point(i);
      height[i]=Height(p);
      // The atlas extends outside the walkable coast in the north.
      if(Offshore(p)) {
        if(std::abs(p.x-station.x)>extent.x-actor || std::abs(p.z-station.z)>extent.z-actor)blocked[i]=0x1ff;
      } else if(p.z>halfDepth-actor)blocked[i]=0x1ff;
    }
    for(const auto& o:map.Obstacles()) {
      // Duplicate the short list in source order to keep sweep tie breaks.
      for(int z=Z(o.center.z-o.halfZ-padding-.001f);z<=Z(o.center.z+o.halfZ+padding+.001f);++z)
        for(int x=X(o.center.x-o.halfX-padding-.001f);x<=X(o.center.x+o.halfX+padding+.001f);++x)
          buckets[z*width+x].push_back(o);
      // Only edges within one grid step of this prop can be obstructed.
      const int cx=int(o.center.x-Point(0).x),cz=int(o.center.z-Point(0).z);
      const int rx=int(o.halfX)+3,rz=int(o.halfZ)+3;
      for(int z=std::max(0,cz-rz);z<=std::min(rows-1,cz+rz);++z)
        for(int x=std::max(0,cx-rx);x<=std::min(columns-1,cx+rx);++x) {
          const int at=z*columns+x;
          const auto p=Point(at);
          if(Intersects(o,p,actor)){blocked[at]=0x1ff;continue;}
          for(int dz=-1;dz<=1;++dz)for(int dx=-1;dx<=1;++dx) {
            if(!dx && !dz)continue;
            if(Crosses(o,p,{p.x+dx,p.z+dz},actor,dx && dz?15:10))
              blocked[at]|=std::uint16_t(Edge(dx,dz));
          }
        }
    }
  }
};

const std::vector<Obstacle>& WorldMap::Nearby(Vec2 from,float reach) const {
  if(!navigation_ || reach>Navigation::padding)return obstacles_;
  return navigation_->buckets[Navigation::Z(from.z)*Navigation::width+Navigation::X(from.x)];
}

WorldMap::WorldMap() {
  // Immutable content is built and routed once, then cheaply copied for save
  // validation and independent simulations. No global mutable actor state.
  static const WorldMap prototype(true);
  *this=prototype;
}
WorldMap::WorldMap(bool) {
  obstacles_ = {{{-8,-8},2.8f,2.5f,4.f},{{8,-8},2.8f,2.5f,4.f,PropKind::Building,BuildingRole::WatchHall},
    {{-10,3},1.3f,1.3f,3.f,PropKind::Building,BuildingRole::Storehouse},
    {{10,1},1.5f,1.5f,3.4f,PropKind::Building,BuildingRole::TrainingHall},{{0,15},2,1,2,PropKind::Ruin},
    {{3,-13.3f},1.1f,.4f,.85f,PropKind::Counter}};
  for (float x : {-14.f,14.f}) for (float z : {-14.f,-2.f,10.f})
    obstacles_.push_back({{x,z},.35f,.35f,3.9f,PropKind::Tree});
  // Expansion props stay outside the legacy playable rectangle, preserving saves.
  obstacles_.push_back({{-24,6},2,2,3.4f,PropKind::Building,BuildingRole::WatchHall});
  obstacles_.push_back({{25,-1},2,2,3.1f,PropKind::Building,BuildingRole::Storehouse});
  obstacles_.push_back({{12,22},1.5f,1.5f,3.5f,PropKind::Building,BuildingRole::Homestead});
  obstacles_.push_back({{0,29},2,1,2.8f,PropKind::Ruin});
  for(const auto p:{Vec2{-26,-10},Vec2{-23,-15},Vec2{-25,11},Vec2{-17,24},
      Vec2{24,-13},Vec2{19,-17},Vec2{26,9},Vec2{18,18},Vec2{-11,26}})
    obstacles_.push_back({p,.35f,.35f,4.4f,PropKind::Tree});
  for(const auto p:surveySites) obstacles_.push_back({p,.35f,.25f,.7f,PropKind::SurveyStone});
  trails_={{{0,-17},{0,-10},1.3f,true},{{0,-10},{0,-3},1.25f,true},
    {{-4.7f,-11},{4.7f,-11},1.f,true},{{0,-3},{-1,3},1.1f,false},{{-1,3},{0,10.8f},1.1f,false},
    {{0,10.8f},astralAnchor,1.f,false},{{-.5f,0},{-8.8f,0},.85f,false},{{-8.8f,0},{-12.5f,-1},.85f,false},
    {{-.5f,0},{6,-2},.85f,false},{{6,-2},trainingPost,.9f,false},
    {{-12.5f,-1},{-20,-1},.9f,false},{{-20,-1},{-21,2},.9f,false},{{-21,2},{-20,12},.85f,false},
    {{-20,12},{-21,23},.85f,false},{{12,-2},{12.5f,0},.9f,false},{{12.5f,0},{19,0},.9f,false},{{19,0},{21,3},.9f,false},
    {{21,3},{20.5f,11},.85f,false},{{20.5f,11},{23,20},.85f,false},{{23,20},{16,23.5f},.85f,false},
    {{0,12.8f},{4,12.8f},.9f,false},{{4,12.8f},{8,16},.9f,false},{{8,16},{10,18},.9f,false},{{8,16},{3,22},.85f,false},
    {{3,22},{0,27},.9f,false},
    {{0,-17},{0,-22},.85f,false},{{0,-22},{-10,-25},.8f,false},
    {{-10,-25},{-19,-21},.8f,false},{{-19,-21},{-19,-16},.8f,false},
    {{0,-22},{10,-25},.8f,false},{{10,-25},{16,-22},.8f,false},
    {{16,-22},{16,-16},.8f,false}};
  // Three expeditions branch off the established roads. All services have
  // open approaches; buildings sit beside, rather than across, their routes.
  const Trail extensions[]={
    {{-21,23},{-34,21},1.1f,false},{{-34,21},{-46,20},1.1f,false},
    {{-46,20},{-54,32},1,false},{{-54,32},{-45,44},1,false},{{-45,44},{-36,49},1,false},
    {{23,20},{29,18},1.1f,false},{{29,18},{34,27},1.1f,false},{{34,27},{44,32},1.1f,false},
    {{44,32},{53,40},1,false},{{53,40},{46,50},1,false},{{46,50},{36,56},1,false},
    {{3,22},{8,36},1.2f,false},{{8,36},{-8,56},1.2f,false},
    {{-8,56},{-18,64},1.2f,false},{{-18,64},{0,71},1.2f,false},{{0,71},{15,64},1.2f,false},
    {{0,-22},{6,-39},1,false},{{6,-39},{22,-55},1,false},{{22,-55},{40,-60},1,false}};
  trails_.insert(trails_.end(),std::begin(extensions),std::end(extensions));
  for(const auto p:{Vec2{-50,18},Vec2{48,30},Vec2{-12,53},Vec2{25,-60}})
    obstacles_.push_back({p,2.3f,2.1f,4.f,PropKind::Building,BuildingRole::WatchHall});
  for(const auto p:{Vec2{-58,38},Vec2{57,46},Vec2{-3,74},Vec2{17,-60}})
    obstacles_.push_back({p,2,1.5f,3.4f,PropKind::Ruin});
  for(const auto p:expeditionSites) obstacles_.push_back({p,.35f,.25f,1.2f,PropKind::SurveyStone});
  obstacles_.push_back({ritualSite,.45f,.45f,1.5f,PropKind::SurveyStone});
  const Trail southRoads[]={
    {{6,-39},{-12,-57},1.2f,false},{{-12,-57},{-29,-72},1.2f,false},{{-29,-72},{-39,-85},1.2f,false},
    {{-39,-85},{-53,-96},1,false},{{-53,-96},{-37,-107},1,false},{{-37,-107},{-23,-98},1,false},
    {{-39,-85},{-60,-76},1.2f,false},{{-60,-76},{-74,-70},1.2f,false},{{-74,-70},{-86,-88},1.1f,false},
    {{40,-60},{58,-74},1.2f,false},{{58,-74},{73,-91},1.2f,false},{{73,-91},{87,-101},1.2f,false},
    {{87,-101},{99,-109},1.1f,false},{{73,-91},{63,-112},1,false}};
  trails_.insert(trails_.end(),std::begin(southRoads),std::end(southRoads));
  for(const auto p:{Vec2{-39,-91},Vec2{-79,-66},Vec2{79,-87}})
    obstacles_.push_back({p,2.3f,2.1f,4.f,PropKind::Building,BuildingRole::WatchHall});
  for(const auto p:{Vec2{-94,-104},Vec2{102,-115},Vec2{64,-119}})
    obstacles_.push_back({p,2,1.5f,3.5f,PropKind::Ruin});
  // Authored outbuildings and gate towers frame the existing southern missions.
  // Versioned footprints allow an older save on a new foundation to recover.
  for(const auto p:{Vec2{-47,-77},Vec2{-45,-115},Vec2{-84,-65}})
    obstacles_.push_back({p,1.8f,1.6f,3.2f,PropKind::Building,BuildingRole::Homestead,21});
  for(const auto p:{Vec2{-59,-104},Vec2{-96,-80},Vec2{-103,-93},Vec2{81,-106},Vec2{93,-94},Vec2{107,-105}})
    obstacles_.push_back({p,1.7f,1.5f,5.6f,PropKind::Ruin,BuildingRole::Homestead,21});
  // These approaches avoid the guard stations and keep each seal reachable.
  for(const auto t:{Trail{{87,-101},{86,-96},.65f,false},Trail{{63,-112},{63,-116},.65f,false},
      Trail{{99,-109},{94,-122},.65f,false}}) trails_.push_back(t);
  for(const auto grove:{Vec2{-62,-85},Vec2{-62,-109},Vec2{-88,-64},Vec2{-109,-85},Vec2{-111,-105},
      Vec2{76,-119},Vec2{106,-93},Vec2{111,-113}}) for(int i=0;i<5;++i) {
    const Vec2 p{grove.x+std::cos(i*2.4f)*float(2+i),grove.z+std::sin(i*2.4f)*float(2+i)};
    bool service=false;
    for(const auto& npc:residents) service|=std::hypot(p.x-npc.position.x,p.z-npc.position.z)<4;
    for(const auto seal:courtSeals) service|=std::hypot(p.x-seal.x,p.z-seal.z)<5;
    if(!service && CanStand(p,2) && SurfaceAt(p).dirt<.01f)
      obstacles_.push_back({p,.4f,.4f,5.8f,PropKind::Tree,BuildingRole::Homestead,21});
  }
  // Small groves frame the roads and leave sightlines around encounter camps.
  for(const auto grove:{Vec2{-60,10},Vec2{-61,52},Vec2{61,23},Vec2{59,61},Vec2{-32,65},Vec2{28,70},Vec2{-28,-51},Vec2{48,-48},
      Vec2{-55,-118},Vec2{-96,-70},Vec2{-102,-110},Vec2{95,-80},Vec2{53,-102},Vec2{107,-118},Vec2{-94,95},Vec2{92,96}})
    for(int i=0;i<5;++i) {
      Vec2 p{grove.x+std::cos(i*2.4f)*float(2+i),grove.z+std::sin(i*2.4f)*float(2+i)};
      if(CanStand(p,1.8f) && SurfaceAt(p).dirt<.01f) obstacles_.push_back({p,.4f,.4f,5.2f,PropKind::Tree});
    }
  // Six inhabited districts, with versioned footprints for older saves.
  for(int d=0;d<population::districtCount;++d) {
    const auto c=population::districts[d].yard;const auto npc=residents[9+d].position;
    obstacles_.push_back({c,2.3f,2.1f,3.8f,PropKind::Building,BuildingRole::Homestead,22});
    obstacles_.push_back({{c.x-12,c.z-5},2.3f,2.1f,3.5f,PropKind::Building,BuildingRole::Storehouse,22});
    const Vec2 approach=d==0?Vec2{-10,-25}:d==1?Vec2{16,-22}:d==2?Vec2{-46,20}:d==3?Vec2{53,40}:d==4?Vec2{-32,65}:Vec2{59,61};
    trails_.push_back({approach,npc,.95f,false});
    trails_.push_back({npc,{c.x,c.z+5},.7f,false});
    trails_.push_back({npc,population::districts[d].habitat,.65f,false});
  }
  for(const auto& p:population::Props()) {
    const auto h=population::HalfSize(p.kind);if(h.x==0)continue;
    const float cs=std::abs(std::cos(p.yaw)),sn=std::abs(std::sin(p.yaw));
    obstacles_.push_back({p.position,(cs*h.x+sn*h.z)*p.scale,(sn*h.x+cs*h.z)*p.scale,
      population::PropHeight(p.kind)*p.scale,PropKind::Dressing,BuildingRole::Homestead,22});
  }
  for(const auto& d:population::districts)for(int i=0;i<20;++i) {
    const float a=i*2.39996f,r=12.f+i%4*2.f;
    const Vec2 p{d.habitat.x+std::sin(a)*r,d.habitat.z+std::cos(a)*r};
    bool service=false;for(const auto& n:residents)service|=std::hypot(p.x-n.position.x,p.z-n.position.z)<5;
    if(!service && CanStand(p,2.1f) && SurfaceAt(p).dirt<.01f)
      obstacles_.push_back({p,.4f,.4f,5.4f,PropKind::Tree,BuildingRole::Homestead,22});
  }
  BuildLocation();
  // Traverse the limestone shelf to the customs pier.
  trails_.push_back({{22,95},{37,86},1.32f,false});
  trails_.push_back({{37,86},{54,87},1.32f,false});
  trails_.push_back({{54,87},{54,125},2.18f,true});
  trails_.push_back({{47,98},{61,98},1.52f,true});
  // Rail spur and customs court on the western approach.
  trails_.push_back({{-21,99},{-39,80},1.22f,false});
  trails_.push_back({{-39,80},{-52,76},1.22f,false});
  trails_.push_back({{-52,76},{-52,109},2.43f,true});
  trails_.push_back({{-58,83},{-46,83},1.42f,true});
  trails_.push_back({{-52,111},{-52,113},11.62f,true});
  // Walkable towpath from the wreck to the salt works. Baked dirt and
  // paving feed the terrain shader, footstep surface and map together.
  trails_.push_back({{-21,99},{-1,93},1.13f,false});
  trails_.push_back({{-1,93},{22,95},1.13f,false});
  trails_.push_back({{22,95},{22,124},1.52f,true});
  trails_.push_back({{14,102},{30,102},1.47f,true});
  // Reconnect paths around solid authored set dressing. Rendering and navigation
  // share the resulting segments, so a drawn road never passes through a cart.
  std::vector<Trail> routed;
  for(const auto& trail:trails_) {
    if(CanTravel(trail.from,trail.to,.6f)){routed.push_back(trail);continue;}
    const auto path=FindPath(trail.from,trail.to,.6f);Vec2 previous=trail.from;
    for(const auto next:path) {
      if(std::hypot(next.x-previous.x,next.z-previous.z)>.01f)
        routed.push_back({previous,next,std::min(trail.halfWidth,.65f),trail.paved});
      previous=next;
    }
  }
  trails_=std::move(routed);
  BuildGroundCover();
  obstacles_.push_back({{51,149},3.18f,3.18f,18.f,PropKind::Dressing});
  obstacles_.push_back({{40,151},2.1f,1.72f,4.f,PropKind::Dressing});
  obstacles_.push_back({{59,168},1.02f,.59f,1.18f,PropKind::Dressing});
  obstacles_.push_back({{51,170},.79f,.26f,2.1f,PropKind::Dressing});
  obstacles_.push_back({{39.54f,144.85f},3.89f,.96f,1.62f,PropKind::Dressing});
  navigation_=std::make_shared<Navigation>(*this);
}

GroundSurface WorldMap::SurfaceAt(Vec2 p) const {
  if (!std::isfinite(p.x) || !std::isfinite(p.z)) return {};
  const auto edge=[](float distance) {
    const float t=std::clamp((distance+.15f)/.65f,0.f,1.f); return 1-t*t*(3-2*t);
  };
  float dirt=0,paving=edge((std::hypot(p.x/4.f,(p.z+10)/2.2f)-1)*2.2f);
  for (const auto& trail : trails_) {
    // Coverage is exactly zero beyond halfWidth + 0.5 m. Reject distant
    // segments before projection/hypot; retain a small conservative margin.
    if((trail.paved?paving:dirt)==1.f) continue;
    const float reach=trail.halfWidth+.5001f;
    if(p.x<std::min(trail.from.x,trail.to.x)-reach || p.x>std::max(trail.from.x,trail.to.x)+reach ||
       p.z<std::min(trail.from.z,trail.to.z)-reach || p.z>std::max(trail.from.z,trail.to.z)+reach) continue;
    const float dx=trail.to.x-trail.from.x,dz=trail.to.z-trail.from.z;
    const float t=std::clamp(((p.x-trail.from.x)*dx+(p.z-trail.from.z)*dz)/(dx*dx+dz*dz),0.f,1.f);
    const float weight=edge(std::hypot(p.x-trail.from.x-t*dx,p.z-trail.from.z-t*dz)-trail.halfWidth);
    if (trail.paved) paving=std::max(paving,weight); else dirt=std::max(dirt,weight);
  }
  if(p.z>=90 && p.x>=41 && p.x<=67)
    paving=std::max(paving,edge(std::max(std::max(42.4f-p.x,p.x-65.6f),91.5f-p.z)));
  if(p.z>100 && p.x>=10 && p.x<=34) {
    const float r=std::hypot(p.x-22,p.z-114);
    paving=std::max(paving,edge(r-10.45f)*(.86f+.12f*std::cos(r*2.7f)));
  }
  dirt=std::max(dirt,edge(std::hypot(p.x-trainingPost.x,p.z-trainingPost.z)-2.8f));
  // The churned ground feeds the same material, footprints and step sounds
  // as the trails. Keep the grass between the three worn approaches.
  const float hx=p.x-TuskHunt::centre.x,hz=p.z-TuskHunt::centre.z;
  if(std::abs(hx)<7.5f && std::abs(hz)<7.5f) {
    const float marks=.27f*std::sin(hx*2.3f+hz)+.15f*std::sin(hz*4.f-hx*.72f);
    const float distance=std::hypot(hx,hz);
    float ground=edge(distance-1.86f+marks);
    for(float angle:TuskHunt::bearings) {
      const float along=hx*std::sin(angle)+hz*std::cos(angle);
      const float cross=hx*std::cos(angle)-hz*std::sin(angle);
      const float end=along-std::clamp(along,0.f,TuskHunt::radius-.6f);
      ground=std::max(ground,edge(std::hypot(cross,end)-.84f+marks));
    }
    const float wear=.48f*edge(std::abs(distance-3.83f+marks)-.59f);
    dirt=std::max(dirt,std::max(wear,ground*(.84f+.31f*marks)));
  }
  // Worn service yards and bare earth around the ritual/court mark habitation.
  for(unsigned i=6;i<residents.size();++i)
    dirt=std::max(dirt,edge(std::hypot(p.x-residents[i].position.x,p.z-residents[i].position.z)-2.4f)*.8f);
  dirt=std::max(dirt,edge(std::hypot(p.x-ritualSite.x,p.z-ritualSite.z)-5.2f)*.7f);
  for(const auto seal:courtSeals) dirt=std::max(dirt,edge(std::hypot(p.x-seal.x,p.z-seal.z)-1.6f)*.85f);
  dirt=std::max(dirt,edge(std::hypot(p.x-astralAnchor.x,p.z-astralAnchor.z)-2.2f));
  return {dirt*(1-paving),paving};
}

float WorldMap::GroundTraction(Vec2 p) const {
  if(!std::isfinite(p.x) || !std::isfinite(p.z)) return 1.f;
  const auto surface=SurfaceAt(p);
  const float ground=.80f+.10f*surface.dirt+.20f*surface.paving;
  // Blend the deck edge over a boot width so response cannot jump on a seam.
  const float outside=-platform::Inset(p.x,p.z);
  const float blend=std::clamp((.2f-outside)/.4f,0.f,1.f);
  const float weight=blend*blend*(3-2*blend);
  return ground+(.95f-ground)*weight;
}

bool WorldMap::CanStand(Vec2 p,float radius) const {
  if (!std::isfinite(p.x) || !std::isfinite(p.z) || !std::isfinite(radius) || radius<=0 ||
    (Offshore(p)?std::abs(p.x-station.x)>extent.x-radius || std::abs(p.z-station.z)>extent.z-radius:
                 std::abs(p.x)>halfWidth-radius || std::abs(p.z)>halfDepth-radius)) return false;
  for(const auto& o:Nearby(p,radius))if(Intersects(o,p,radius))return false;
  return true;
}

Vec2 WorldMap::MoveAndSlide(Vec2 from,Vec2 displacement,float radius) const {
  return Sweep(from,displacement,radius,true);
}
Vec2 WorldMap::MoveUntilContact(Vec2 from,Vec2 displacement,float radius) const {
  return Sweep(from,displacement,radius,false);
}
Vec2 WorldMap::Sweep(Vec2 from,Vec2 displacement,float radius,bool slide) const {
  if (!CanStand(from,radius) || !std::isfinite(displacement.x) || !std::isfinite(displacement.z)) return from;
  const Vec2 centre=Offshore(from)?station:Vec2{};
  const Vec2 limits=Offshore(from)?extent:Vec2{halfWidth,halfDepth};
  // Sweep a circular actor against rectangle faces and rounded corners. The
  // residual vector loses only its inward normal component: no axis priority.
  for (int iteration=0;iteration<4;++iteration) {
    const float lengthSq=displacement.x*displacement.x+displacement.z*displacement.z;
    if (!std::isfinite(lengthSq) || lengthSq<1e-12f) break;
    float hit=1; Vec2 normal{}; bool collided=false;
    const auto accept=[&](float t,Vec2 n) {
      if (t>=0 && t<=hit && displacement.x*n.x+displacement.z*n.z<-1e-7f) {
        hit=t; normal=n; collided=true;
      }
    };
    for (float side : {-1.f,1.f}) {
      if (side*displacement.x>0) accept((centre.x+side*(limits.x-radius)-from.x)/displacement.x,{-side,0});
      if (side*displacement.z>0) accept((centre.z+side*(limits.z-radius)-from.z)/displacement.z,{0,-side});
    }
    for (const auto& o : Nearby(from,radius+std::max(std::abs(displacement.x),std::abs(displacement.z)))) {
      const Vec2 end{from.x+displacement.x,from.z+displacement.z};
      if (std::max(from.x,end.x)<o.center.x-o.halfX-radius || std::min(from.x,end.x)>o.center.x+o.halfX+radius ||
          std::max(from.z,end.z)<o.center.z-o.halfZ-radius || std::min(from.z,end.z)>o.center.z+o.halfZ+radius) continue;
      for (float side : {-1.f,1.f}) {
        if (side*displacement.x<0) {
          const float t=(o.center.x+side*(o.halfX+radius)-from.x)/displacement.x;
          if (std::abs(from.z+displacement.z*t-o.center.z)<=o.halfZ) accept(t,{side,0});
        }
        if (side*displacement.z<0) {
          const float t=(o.center.z+side*(o.halfZ+radius)-from.z)/displacement.z;
          if (std::abs(from.x+displacement.x*t-o.center.x)<=o.halfX) accept(t,{0,side});
        }
      }
      for (float sx : {-1.f,1.f}) for (float sz : {-1.f,1.f}) {
        const Vec2 offset{from.x-o.center.x-sx*o.halfX,from.z-o.center.z-sz*o.halfZ};
        // Double precision protects the near root for long dash sweeps.
        const double b=double(offset.x)*displacement.x+double(offset.z)*displacement.z;
        const double c=double(offset.x)*offset.x+double(offset.z)*offset.z-double(radius)*radius;
        const double a=double(displacement.x)*displacement.x+double(displacement.z)*displacement.z;
        const double determinant=b*b-a*c;
        if (b>=0 || determinant<0) continue;
        const float t=float(c/(-b+std::sqrt(determinant)));
        if (t<0 || t>hit) continue;
        const Vec2 contact{offset.x+displacement.x*t,offset.z+displacement.z*t};
        if (contact.x*sx>=0 && contact.z*sz>=0) {
          const float length=std::hypot(contact.x,contact.z);
          if (length>0) accept(t,{contact.x/length,contact.z/length});
        }
      }
    }
    Vec2 next{from.x+displacement.x*hit,from.z+displacement.z*hit};
    if (collided) { next.x+=normal.x*.0001f; next.z+=normal.z*.0001f; }
    // Never publish a penetrating result after floating-point rounding or a
    // simultaneous contact. Unconsumed motion is dropped after four contacts.
    if (!CanStand(next,radius)) break;
    from=next;
    if (!collided || !slide) break;
    displacement.x*=1-hit; displacement.z*=1-hit;
    const float inward=std::min(0.f,displacement.x*normal.x+displacement.z*normal.z);
    displacement.x-=normal.x*inward; displacement.z-=normal.z*inward;
  }
  return from;
}

bool WorldMap::CanTravel(Vec2 from,Vec2 to,float radius) const {
  if (Offshore(from)!=Offshore(to) || !CanStand(from,radius) || !CanStand(to,radius)) return false;
  const float distance=std::hypot(to.x-from.x,to.z-from.z);
  const int steps=std::max(1,static_cast<int>(std::ceil(distance/.1f)));
  // The boundary is convex and both endpoints are valid. Only props near the
  // segment can block an interior sample. Preserve the original sample lattice
  // and rounded-rectangle clearance; this is rejection, not coarser collision.
  if(navigation_ && radius<=1.5f && distance+radius>Navigation::padding) {
    // Each interval fits inside the padded bucket at its midpoint, even
    // diagonally. Use the bucket only as a candidate set. Crosses always
    // tests the ORIGINAL segment, preserving the 10 cm lattice at seams.
    const float reach=Navigation::padding-radius-.001f;
    const int intervals=int(std::ceil(distance/(2*reach)));
    int previous=-1;
    for(int i=0;i<intervals;++i) {
      const float t=(i+.5f)/intervals;
      const int bucket=Navigation::Z(from.z+(to.z-from.z)*t)*Navigation::width+
                       Navigation::X(from.x+(to.x-from.x)*t);
      if(bucket==previous)continue;
      previous=bucket;
      for(const auto& o:navigation_->buckets[bucket])if(Crosses(o,from,to,radius,steps))return false;
    }
  } else {
    for(const auto& o:Nearby(from,radius+distance))if(Crosses(o,from,to,radius,steps))return false;
  }
  return true;
}

std::vector<Vec2> WorldMap::FindPath(Vec2 from,Vec2 to,float radius) const {
  if (Offshore(from)!=Offshore(to) || !CanStand(from,radius) || !CanStand(to,radius)) return {};
  if (CanTravel(from,to,radius)) return {to};
  const auto point=Point;
  const auto* grid=radius==.45f?navigation_.get():nullptr;
  // Anchor to a visible free grid point rather than rounding into an obstacle.
  const auto anchor=[&](Vec2 p) {
    int best=-1; float nearest=std::numeric_limits<float>::max();
    const auto origin=point(0);
    const int cx=int(std::round(p.x-origin.x)),cz=int(std::round(p.z-origin.z));
    for(int ring=0;ring<std::max(columns,rows);++ring) {
      // Visit just the perimeter in the original tie-break order. An
      // unreachable anchor used to rescan the entire square for every ring.
      for(int dz=-ring;dz<=ring;++dz) for(int dx=-ring;dx<=ring;dx+=(std::abs(dz)==ring?1:2*ring)) {
        const int x=cx+dx,z=cz+dz;if(x<0 || z<0 || x>=columns || z>=rows) continue;
        const int i=z*columns+x;const auto candidate=point(i);
        const float distance=std::hypot(candidate.x-p.x,candidate.z-p.z);
        if(distance<nearest && CanTravel(p,candidate,radius)) {nearest=distance;best=i;}
      }
      if(best>=0 && ring+.5f>nearest) break;
    }
    return best;
  };
  const int start=anchor(from), goal=anchor(to);
  if (start<0 || goal<0) return {};
  struct Visit { float score; int index; };
  struct Later { bool operator()(Visit a,Visit b) const {
    return a.score==b.score?a.index>b.index:a.score>b.score;
  }};
  std::priority_queue<Visit,std::vector<Visit>,Later> open;
  // FindPath is synchronous and non-recursive. Stamp only visited cells, so
  // a two-metre detour for a mob never clears three province-sized arrays.
  // The scratch survives snapshots but never carries map data between calls.
  struct Node { float cost=0;int previous=-1;unsigned stamp=0; };
  thread_local std::vector<Node> nodes(total);
  thread_local unsigned epoch=0;
  epoch+=2;
  if(epoch==0){std::fill(nodes.begin(),nodes.end(),Node{});epoch=2;}
  const auto closed=epoch+1;
  nodes[start]={0,-1,epoch};open.push({0,start});
  const auto destination=point(goal);
  while (!open.empty()) {
    const int current=open.top().index; open.pop();
    if(nodes[current].stamp==closed)continue;
    nodes[current].stamp=closed;
    if (current==goal) break;
    const int x=current%columns,z=current/columns;
    for (int dz=-1;dz<=1;++dz) for (int dx=-1;dx<=1;++dx) {
      if ((dx==0 && dz==0) || x+dx<0 || x+dx>=columns || z+dz<0 || z+dz>=rows) continue;
      const int next=(z+dz)*columns+x+dx;
      if(nodes[next].stamp==closed)continue;
      // A clear hero-sized edge also clears a smaller companion. A blocked
      // one may be a valid narrow passage. Test those with the real radius.
      // Keep the author's unindexed road pass and the original tie breaks.
      if(navigation_ && radius<=.45f) {
        const auto& masks=navigation_->blocked;
        const bool blocked=(masks[current]&(Edge(0,0)|Edge(dx,dz))) || (masks[next]&Edge(0,0));
        if(blocked && (grid || !CanTravel(point(current),point(next),radius)))continue;
      } else if(!CanTravel(point(current),point(next),radius))continue;
      const float rise=navigation_?navigation_->height[next]-navigation_->height[current]:Height(point(next))-Height(point(current));
      const float nextCost=nodes[current].cost+std::hypot(dx!=0 && dz!=0?1.41421356f:1.f,rise);
      if(nodes[next].stamp==epoch && nextCost>=nodes[next].cost)continue;
      nodes[next]={nextCost,current,epoch};
      const Vec2 p=point(next);
      const float xGap=std::abs(p.x-destination.x),zGap=std::abs(p.z-destination.z);
      // Flat octile distance is a lower bound for the eight elevated edges.
      // Preserve the original authoring pass when baking roads without a grid.
      const float estimate=grid?std::max(xGap,zGap)+.41421356f*std::min(xGap,zGap):std::hypot(xGap,zGap);
      open.push({nextCost+estimate,next});
    }
  }
  if(nodes[goal].stamp!=closed)return {};
  std::vector<Vec2> route;
  for (int index=goal;index!=-1;index=nodes[index].previous) route.push_back(point(index));
  std::reverse(route.begin(),route.end()); route.push_back(to);
  // Greedy line-of-sight smoothing; every returned segment retains full clearance.
  std::vector<Vec2> result;
  Vec2 last=from;
  for (std::size_t i=0;i<route.size();) {
    std::size_t furthest=i;
    for(std::size_t j=route.size();j>i;--j)
      if(CanTravel(last,route[j-1],radius)){furthest=j-1;break;}
    result.push_back(route[furthest]); last=route[furthest]; i=furthest+1;
  }
  return result;
}

const char* WorldMap::AreaName(Vec2 p) const {
  if(TuskHunt::InField(p))return "HUNTER'S CLEARING";
  if(Offshore(p))return "THE GLASS LIGHT";
  if(p.z>=85 && p.x>=41 && p.x<=67)return "CUSTOMS ANCHORAGE";
  if(p.z>=73 && p.x>=-65 && p.x<=-39)return "THE BLACK TOLLHOUSE";
  if(p.z>92 && p.x>=8 && p.x<=36)return "THE SALT MILL";
  if(p.z>96 && p.x>=-39 && p.x<=-3)return "THE DROWNED QUAY";
  for(const auto& d:population::districts)if(std::hypot(p.x-d.yard.x,p.z-d.yard.z)<16 ||
    std::hypot(p.x-d.habitat.x,p.z-d.habitat.z)<21)return d.name;
  if(p.z<-76) return p.x<-60?"THE MISTWARD RIDGE":p.x>40?"THE IRON COURT":"THE BROKEN CARAVAN ROAD";
  if(p.z>50) return "THE ASHEN PASS";
  if(p.x<-33) return "THE SIGNAL HILLS";
  if(p.x>33) return "THE EASTERN OBSERVATORY";
  if(p.z<-36) return "THE WEATHERED HEATH";
  if(p.z<-19) return "THE WINDWORN MEADOW";
  if(p.x<-17) return "WESTWARD REACH";
  if(p.x>17) return "THE SURVEY COAST";
  if(p.z>19) return "THE SUNDERED BASTION";
  if (p.z<-4) return "DAWNWATCH VILLAGE";
  if (p.z>5) return "BROKEN WATCH CAMP";
  if (p.x<-5) return "ASTRAL DOCK";
  if (p.x>5) return "TRAINING GROUNDS";
  return "FRONTIER ROAD";
}
}
