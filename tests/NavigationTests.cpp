#include "game/Simulation.h"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <chrono>
#include <string>
#include <array>
#include <algorithm>
#include <vector>

void Require(bool value,const char* message) {
  if (!value) { std::cerr << message << '\n'; std::exit(1); }
}
void CheckRoute(const rpg::WorldMap& map,rpg::Vec2 start,rpg::Vec2 goal) {
  const auto route=map.FindPath(start,goal);
  Require(!route.empty(),"Expected a navigable route");
  rpg::Vec2 previous=start;
  float length=0;
  for (const auto& waypoint : route) {
    Require(map.CanTravel(previous,waypoint,.45f),"Route must preserve actor clearance on every segment");
    length+=std::hypot(waypoint.x-previous.x,waypoint.z-previous.z);
    previous=waypoint;
  }
  Require(std::hypot(previous.x-goal.x,previous.z-goal.z)<.001f,"Route must reach requested goal");
  Require(length<100,"Route must not wander indefinitely");
}
// Original sampled implementation retained as an independent equivalence oracle.
bool ReferenceTravel(const rpg::WorldMap& map,rpg::Vec2 from,rpg::Vec2 to,float radius) {
  if(!map.CanStand(from,radius) || !map.CanStand(to,radius)) return false;
  const int steps=std::max(1,int(std::ceil(std::hypot(to.x-from.x,to.z-from.z)/.1f)));
  for(int i=1;i<steps;++i) {
    const float t=float(i)/steps;
    if(!map.CanStand({from.x+(to.x-from.x)*t,from.z+(to.z-from.z)*t},radius)) return false;
  }
  return true;
}
void ProvinceChecks(const rpg::WorldMap& map,bool benchmark) {
  // Real routes back to the initial quest giver. Include camera test sites
  // far outside the village loop, and offset the first step on each run.
  constexpr rpg::Vec2 starts[]={{0,-10},{0,-20},{-26,-30},{40,32},{75,41},{-74,-70},
    {-37,-107},{73,-91},{69,82},{53,100},{-68,74},{-111,111}};
  for(auto start:starts) {
    double sum=0,peak=0;
    unsigned count=0;
    for(int k=0;k<3;++k) {
      const rpg::Vec2 from{start.x+k*.25f,start.z};
      const auto begin=std::chrono::steady_clock::now();
      const auto route=map.FindPath(from,rpg::WorldMap::questGiver);
      const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
      sum+=ms;peak=std::max(peak,ms);count+=unsigned(route.size());
      Require(!route.empty(),"Province route unexpectedly disconnected");
      auto previous=from;
      for(auto waypoint:route) {
        Require(ReferenceTravel(map,previous,waypoint,.45f),"Long route clips terrain or a prop");
        previous=waypoint;
      }
      Require(previous.x==rpg::WorldMap::questGiver.x && previous.z==rpg::WorldMap::questGiver.z,"Missing endpoint");
    }
    if(benchmark)std::cout<<start.x<<','<<start.z<<" avg "<<sum/3<<" max "<<peak<<" ms, waypoints "<<count<<'\n';
  }
  // Compare indexed short-range lookups with a full, independent prop scan.
  // Test both sides of every bucket boundary and the detached island.
  for(int z=-128;z<=174;z+=8)for(int x=-120;x<=120;x+=8)
    for(float delta:{-.001f,0.f,.001f})for(float radius:{.05f,.4f,.45f,1.99f,2.01f}) {
      const rpg::Vec2 p{x+delta,z-delta};
      const auto centre=map.Offshore(p)?map.station:rpg::Vec2{};
      const auto size=map.Offshore(p)?map.extent:rpg::Vec2{map.halfWidth,map.halfDepth};
      bool free=std::abs(p.x-centre.x)<=size.x-radius && std::abs(p.z-centre.z)<=size.z-radius;
      for(const auto& o:map.Obstacles()) {
        if(!free)break;
        const float dx=p.x-std::clamp(p.x,o.center.x-o.halfX,o.center.x+o.halfX);
        const float dz=p.z-std::clamp(p.z,o.center.z-o.halfZ,o.center.z+o.halfZ);
        if(dx*dx+dz*dz<radius*radius)free=false;
      }
      Require(map.CanStand(p,radius)==free,"Spatial lookup missed a bucket edge");
    }
}
void TravelChecks(const rpg::WorldMap& map,bool benchmark) {
  struct Query {rpg::Vec2 from,to;float radius;};std::vector<Query> queries;
  unsigned seed=12345;
  const auto coordinate=[&]() {seed=seed*1664525u+1013904223u;return float((seed>>8)%6200)/100-31;};
  for(int i=0;i<4096;++i) queries.push_back({{coordinate(),coordinate()},{coordinate(),coordinate()},std::array<float,4>{.05f,.4f,.45f,1.f}[i%4]});
  if(!benchmark) {
    for(const auto& q:queries) Require(map.CanTravel(q.from,q.to,q.radius)==ReferenceTravel(map,q.from,q.to,q.radius),"Travel optimization changed clearance");
    // Include long paths crossing padded cell seams, both ends of the
    // acceleration range, and larger actors using the full prop scan.
    for(int i=0;i<192;++i) {
      const rpg::Vec2 a{coordinate()*3.5f,coordinate()*3.5f},b{coordinate()*3.5f,coordinate()*3.5f};
      const float radius=std::array<float,6>{.05f,.45f,.60f,1.49f,1.5f,1.51f}[i%6];
      Require(map.CanTravel(a,b,radius)==ReferenceTravel(map,a,b,radius) &&
              map.CanTravel(b,a,radius)==ReferenceTravel(map,b,a,radius),"Long travel changed the sample lattice");
    }
    const auto expected=map.FindPath({-111,111},rpg::WorldMap::questGiver);
    for(int i=0;i<12;++i) {
      map.FindPath({53,100},{-68,74},i%2?.45f:.6f);
      const auto repeated=map.FindPath({-111,111},rpg::WorldMap::questGiver);
      Require(repeated.size()==expected.size() && !expected.empty(),"Previous search leaked into route length");
      for(std::size_t j=0;j<expected.size();++j)
        Require(repeated[j].x==expected[j].x && repeated[j].z==expected[j].z,"Previous search changed a retained waypoint");
    }
    for(const auto& o:map.Obstacles()) for(float radius:{.05f,.4f,.45f,1.f}) for(float epsilon:{-.0001f,0.f,.0001f}) {
      const float x=o.center.x-o.halfX-radius+epsilon;
      const rpg::Vec2 from{x,o.center.z-o.halfZ-1},to{x,o.center.z+o.halfZ+1};
      Require(map.CanTravel(from,to,radius)==ReferenceTravel(map,from,to,radius),"Broad-phase rejection changed tangential clearance");
      Require(map.CanTravel(to,from,radius)==ReferenceTravel(map,to,from,radius),"Reverse travel changed tangential clearance");
    }
    return;
  }
  unsigned checksum=0;const auto start=std::chrono::steady_clock::now();
  for(int repeat=0;repeat<8;++repeat) for(const auto& q:queries) checksum+=map.CanTravel(q.from,q.to,q.radius);
  const auto travel=std::chrono::steady_clock::now();
  for(int repeat=0;repeat<100;++repeat) for(const auto goal:{rpg::Vec2{-21,2},rpg::Vec2{21,3},rpg::Vec2{10,18},rpg::Vec2{0,27}})
    checksum+=unsigned(map.FindPath({0,-10},goal).size());
  const auto end=std::chrono::steady_clock::now();
  std::cout<<"32768 travel queries ms: "<<std::chrono::duration<double,std::milli>(travel-start).count()
    <<"; 400 paths ms: "<<std::chrono::duration<double,std::milli>(end-travel).count()<<"; checksum: "<<checksum<<'\n';
}
rpg::GroundSurface ReferenceSurface(const rpg::WorldMap& map,rpg::Vec2 p) {
  if(!std::isfinite(p.x) || !std::isfinite(p.z)) return {};
  const auto edge=[](float distance) {const float t=std::clamp((distance+.15f)/.65f,0.f,1.f);return 1-t*t*(3-2*t);};
  float dirt=0,paving=edge((std::hypot(p.x/4.f,(p.z+10)/2.2f)-1)*2.2f);
  for(const auto& trail:map.Trails()) {
    const float dx=trail.to.x-trail.from.x,dz=trail.to.z-trail.from.z;
    const float t=std::clamp(((p.x-trail.from.x)*dx+(p.z-trail.from.z)*dz)/(dx*dx+dz*dz),0.f,1.f);
    const float weight=edge(std::hypot(p.x-trail.from.x-t*dx,p.z-trail.from.z-t*dz)-trail.halfWidth);
    if(trail.paved) paving=std::max(paving,weight);else dirt=std::max(dirt,weight);
  }
  // The boarding apron covers x = 42.4..65.6 from the quay northwards.
  // Use signed edge distances independently of the production broad phase.
  const float apron=std::max({42.4f-p.x,p.x-65.6f,91.5f-p.z});
  paving=std::max(paving,edge(apron));
  // The circular yard is laid in worn concentric courses. Evaluate it
  // without the production bounding box, including at the blend edge.
  const float radial=std::hypot(p.x-22.f,p.z-114.f);
  paving=std::max(paving,edge(radial-10.45f)*(.86f+.12f*std::cos(radial*2.7f)));
  dirt=std::max(dirt,edge(std::hypot(p.x-rpg::WorldMap::trainingPost.x,p.z-rpg::WorldMap::trainingPost.z)-2.8f));
  // Evaluate the clearing on the entire survey, without the production
  // rejection box. Each trail has round ends and stops short of its posts.
  const float x=p.x+17.5f,z=p.z+41.5f,r=std::hypot(x,z);
  const float rough=.27f*std::sin(x*2.3f+z)+.15f*std::sin(z*4.f-x*.72f);
  const float depth=.84f+.31f*rough;
  dirt=std::max(dirt,edge(r-1.86f+rough)*depth);
  dirt=std::max(dirt,.48f*edge(std::abs(r-3.83f+rough)-.59f));
  for(float a:rpg::TuskHunt::bearings) {
    const float along=x*std::sin(a)+z*std::cos(a);
    const float past=along<0?along:std::max(0.f,along-(rpg::TuskHunt::radius-.6f));
    const float d=std::hypot(x*std::cos(a)-z*std::sin(a),past);
    dirt=std::max(dirt,edge(d-.84f+rough)*depth);
  }
  dirt=std::max(dirt,edge(std::hypot(p.x-rpg::WorldMap::astralAnchor.x,p.z-rpg::WorldMap::astralAnchor.z)-2.2f));
  for(unsigned i=6;i<rpg::WorldMap::residents.size();++i) {
    const auto p0=rpg::WorldMap::residents[i].position;
    dirt=std::max(dirt,edge(std::hypot(p.x-p0.x,p.z-p0.z)-2.4f)*.8f);
  }
  dirt=std::max(dirt,edge(std::hypot(p.x-rpg::WorldMap::ritualSite.x,p.z-rpg::WorldMap::ritualSite.z)-5.2f)*.7f);
  for(const auto seal:rpg::WorldMap::courtSeals) dirt=std::max(dirt,edge(std::hypot(p.x-seal.x,p.z-seal.z)-1.6f)*.85f);
  return {dirt*(1-paving),paving};
}
void SurfaceChecks(const rpg::WorldMap& map,bool benchmark) {
  std::vector<rpg::Vec2> points;
  for(int z=0;z<256;++z) for(int x=0;x<256;++x)
    points.push_back({((x+.5f)/256-.5f)*rpg::WorldMap::surveyWidth,(.5f-(z+.5f)/256)*rpg::WorldMap::surveyDepth});
  for(const auto& trail:map.Trails()) for(auto p:{trail.from,trail.to})
    for(float offset:{-1.f,1.f}) for(float epsilon:{-.0001f,0.f,.0001f}) {
      points.push_back({p.x+offset*(trail.halfWidth+.5f+epsilon),p.z});
      points.push_back({p.x,p.z+offset*(trail.halfWidth+.5f+epsilon)});
    }
  for(auto p:points) {
    const auto expected=ReferenceSurface(map,p),actual=map.SurfaceAt(p);
    Require(expected.dirt==actual.dirt && expected.paving==actual.paving,"Surface optimization changed terrain weights");
  }
  if(!benchmark) return;
  double checksum=0;const auto start=std::chrono::steady_clock::now();
  for(int repeat=0;repeat<16;++repeat) for(auto p:points) {const auto s=map.SurfaceAt(p);checksum+=s.dirt+s.paving;}
  std::cout<<"Surface queries: "<<points.size()*16<<"; ms: "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<"; checksum: "<<checksum<<'\n';
}
// Matched player/companion queries. Timings are descriptive and not CTest thresholds.
void EscortRoutes(const rpg::WorldMap& map,bool benchmark) {
  using V=rpg::Vec2;
  std::vector<std::pair<V,V>> streets;
  for(const auto& building:map.Obstacles())if(building.kind==rpg::PropKind::Building) {
    const auto p=building.center;
    for(int axis=0;axis<2;++axis){
      const V delta=axis?V{0,building.halfZ+1}:V{building.halfX+1,0};
      const V a{p.x-delta.x,p.z-delta.z},b{p.x+delta.x,p.z+delta.z};
      if(map.CanStand(a,.45f) && map.CanStand(b,.45f) && !map.CanTravel(a,b,.28f))
        streets.push_back({a,b});
    }
    if(streets.size()>=64)break;
  }
  Require(streets.size()>=8,"Missing village corner cases");
  for(float radius:{.28f,.45f}){
    std::vector<double> times;
    unsigned turns=0;
    for(int run=0;run<(benchmark?7:1);++run)for(const auto& street:streets) {
      const auto a=run%2?street.second:street.first,b=run%2?street.first:street.second;
      const auto start=std::chrono::steady_clock::now();
      const auto path=map.FindPath(a,b,radius);
      times.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count());
      Require(!path.empty(),"No route around building");
      auto p=a;
      for(auto q:path) {
        Require(ReferenceTravel(map,p,q,radius),"Street route cuts into a wall");
        p=q;
      }
      Require(p.x==b.x && p.z==b.z,"Street route lost its endpoint");
      turns+=unsigned(path.size());
    }
    std::sort(times.begin(),times.end());
    if(benchmark)std::cout<<"Radius "<<radius<<" searches "<<times.size()<<" points "<<turns
      <<" us p50/p95/max "<<times[times.size()/2]<<' '<<times[times.size()*95/100]<<' '<<times.back()<<'\n';
  }
}
int main(int argc,char** argv) {
  rpg::WorldMap map;
  if(argc==2 && std::string(argv[1])=="--surface-benchmark") {SurfaceChecks(map,true);return 0;}
  if(argc==2 && std::string(argv[1])=="--field-benchmark") {ProvinceChecks(map,true);return 0;}
  if(argc==2 && std::string(argv[1])=="--escort-benchmark"){EscortRoutes(map,true);return 0;}
  EscortRoutes(map,false);
  ProvinceChecks(map,false);
  SurfaceChecks(map,false);
  using Ship=rpg::Anchorage;
  CheckRoute(map,{22,95},Ship::pier);
  for(auto post:{Ship::registerDesk,Ship::sentry})for(auto hold:Ship::doors){
    CheckRoute(map,Ship::pier,post);
    CheckRoute(map,post,hold);
    CheckRoute(map,hold,Ship::wheel);
  }
  for(auto p:Ship::anchors){
    CheckRoute(map,Ship::wheel,p);
    CheckRoute(map,p,Ship::skiff);
    Require(std::abs(map.Height(p)-map.Height(Ship::centre))<.001f,"Uneven deck");
  }
  using Toll=rpg::Tollhouse;
  CheckRoute(map,{-21,99},Toll::steps);
  for(auto p:{Toll::office,Toll::keeper,Toll::archive}) {
    CheckRoute(map,Toll::steps,p);
    CheckRoute(map,p,Toll::lever);
  }
  CheckRoute(map,Toll::lever,Toll::brakes[0]);
  CheckRoute(map,Toll::brakes[0],Toll::brakes[1]);
  CheckRoute(map,Toll::brakes[1],Toll::gate);
  for(unsigned n=0;n<4;++n) {
    auto p=Toll::Local(n,1.3f,Toll::offset);
    CheckRoute(map,Toll::gate,p);
    Require(map.SurfaceAt(p).paving>.95f,"Broken stone under tollhouse cover");
  }
  CheckRoute(map,rpg::SaltMill::landing,rpg::SaltMill::desk);
  CheckRoute(map,{-21,99},rpg::SaltMill::landing);
  for(auto p:rpg::SaltMill::valves) {
    CheckRoute(map,rpg::SaltMill::capstan,p);
    Require(map.SurfaceAt(p).paving>.73f,"A pressure plate lost its stone footing");
  }
  Require(map.SurfaceAt({33,114}).paving==0 && map.SurfaceAt({31,114}).paving>.73f,
          "The worn courtyard must reach the arena edge and end outside it");
  if(argc==2 && std::string(argv[1])=="--benchmark") {TravelChecks(map,true);return 0;}
  TravelChecks(map,false);
  Require(std::string(map.AreaName({-21,23}))=="WESTWARD REACH" &&
    std::string(map.AreaName({26,22}))=="THE SURVEY COAST" &&
    std::string(map.AreaName({0,27}))=="THE SUNDERED BASTION","Expanded encounters must retain their region names.");
  const auto wall=map.MoveAndSlide({4,-8},{3,1},.4f);
  Require(std::abs(wall.x-4.8f)<.0002f && std::abs(wall.z+7)<.0002f,
    "Swept collision must reach the wall and preserve tangential movement");
  const auto dash=map.MoveAndSlide({0,-8},{15,0},.4f);
  Require(std::abs(dash.x-4.8f)<.0002f,"Long displacement must not tunnel through a building");
  const auto trunk=map.MoveAndSlide({12,-2},{4,0},.4f);
  Require(std::abs(trunk.x-13.25f)<.0002f,"Long displacement must not tunnel through a thin trunk");
  const auto edge=map.MoveAndSlide({rpg::WorldMap::halfWidth-1,rpg::WorldMap::halfDepth-2},{4,4},.4f);
  Require(map.CanStand(edge,.4f) && std::abs(edge.x-(rpg::WorldMap::halfWidth-.4f))<.0002f && std::abs(edge.z-(rpg::WorldMap::halfDepth-.4f))<.0002f,
    "Simultaneous map-edge contacts must slide safely into the corner");
  for (int hz : {30,60,144}) {
    rpg::Vec2 p{4,-8};
    for (int i=0;i<hz;++i) { p=map.MoveAndSlide(p,{3.f/hz,1.f/hz},.4f); Require(map.CanStand(p,.4f),"Wall slide penetrated"); }
    Require(std::hypot(p.x-wall.x,p.z-wall.z)<.001f,"Wall contact and sliding must agree across update rates");
  }
  for (float offset : {-.2f,0.f,.2f}) {
    const auto right=map.MoveAndSlide({4,-11.5f+offset},{2,2},.4f);
    const auto left=map.MoveAndSlide({-4,-11.5f+offset},{-2,2},.4f);
    Require(map.CanStand(right,.4f) && map.CanStand(left,.4f),"Rounded corner sweep penetrated");
    Require(std::abs(right.x+left.x)<.001f && std::abs(right.z-left.z)<.001f,
      "Corner response must not favor the X direction or one side of the map");
  }
  const auto away=map.MoveAndSlide(wall,{-1,0},.4f);
  Require(away.x<wall.x-.99f,"Moving away from contact must not stick");
  const auto invalid=map.MoveAndSlide({0,-10},{std::numeric_limits<float>::quiet_NaN(),1},.4f);
  Require(invalid.x==0 && invalid.z==-10,"Invalid displacement must leave the actor in place");
  unsigned sweeps=0;
  for (int x=1-int(rpg::WorldMap::halfWidth);x<rpg::WorldMap::halfWidth;x+=2)
    for (int z=1-int(rpg::WorldMap::halfDepth);z<rpg::WorldMap::halfDepth;z+=2) {
    const rpg::Vec2 start{float(x),float(z)};
    if (!map.CanStand(start,.4f)) continue;
    for (int angle=0;angle<16;++angle) {
      const rpg::Vec2 delta{std::cos(angle*.39269908f)*3.5f,std::sin(angle*.39269908f)*3.5f};
      const auto end=map.MoveAndSlide(start,delta,.4f);
      Require(map.CanStand(end,.4f),"Swept movement must always finish outside static obstacles");
      Require(std::hypot(end.x-start.x,end.z-start.z)<=3.5005f,"Sliding must not add movement energy");
      ++sweeps;
    }
  }
  std::cout<<"Swept collision safety cases: "<<sweeps<<'\n';
  Require(!map.CanTravel({-12,-8},{-4,-8},.45f),"Direct route through house must fail");
  CheckRoute(map,{-12,-8},{-4,-8});
  CheckRoute(map,{4,-8},{12,-8});
  CheckRoute(map,{0,12},{0,18});
  CheckRoute(map,{0,-10},{-15,3});
  CheckRoute(map,{-13,10},{15,10});
  Require(map.FindPath({-8,-8},{0,0}).empty(),"Blocked starting point must not create a route");
  Require(map.FindPath({0,0},{rpg::WorldMap::halfWidth+1,0}).empty(),"Outside goal must not create a route");
  Require(!map.CanStand({std::numeric_limits<float>::quiet_NaN(),0},.4f),"NaN coordinates must be rejected");
  Require(!map.CanStand({14,-2},.4f),"Visible tree trunk must be solid");
  Require(!map.CanTravel({3,-15},{3,-11},.45f),"The visible shop counter must block a direct route.");
  CheckRoute(map,{3,-15},{3,-11});

  for (const auto& trail : map.Trails()) {
    if(!map.CanTravel(trail.from,trail.to,.45f)) {
      std::cerr<<"Blocked trail: "<<trail.from.x<<','<<trail.from.z<<" -> "<<trail.to.x<<','<<trail.to.z<<'\n';
      Require(false,"A visible route must be traversable by the player.");
    }
  }
  Require(std::string(map.AreaName({0,-24}))=="THE WINDWORN MEADOW","Southern landscape lost its region label");
  CheckRoute(map,rpg::WorldMap::spawn,{-19,-21});
  CheckRoute(map,rpg::WorldMap::spawn,{16,-22});
  Require(map.SurfaceAt({0,-22}).dirt>.9f,"Southern route does not reach the landscape surface");
  for (float z=rpg::WorldMap::dockMin.z;z<=rpg::WorldMap::dockMax.z;z+=.1f)
    for (float x=rpg::WorldMap::dockMin.x;x<=rpg::WorldMap::dockMax.x;x+=.1f)
      Require(map.CanStand({x,z},.1f),"The dock must not overlap a tree trunk or building footprint.");
  Require(map.SurfaceAt({0,-10}).paving>.99f && map.SurfaceAt({0,-5}).paving>.99f,
    "The plaza and village street must retain their paved surface.");
  for (auto p : {rpg::Vec2{-11,-.65f},rpg::WorldMap::trainingPost,rpg::WorldMap::astralAnchor})
    Require(map.SurfaceAt(p).dirt>.99f,"Dock, training and anchor routes must be visible on the ground.");
  Require(map.SurfaceAt({-15,16}).dirt+map.SurfaceAt({-15,16}).paving==0,"The outer meadow must remain grass.");
  for (int z=-38;z<=38;++z) for (int x=-34;x<=34;++x) {
    const auto surface=map.SurfaceAt({x*.5f,z*.5f});
    Require(std::isfinite(surface.dirt) && std::isfinite(surface.paving) && surface.dirt>=0 && surface.paving>=0 &&
      surface.dirt+surface.paving<=1.00001f,"Ground weights must remain finite, nonnegative and normalized.");
  }
  for (float invalid : {std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()}) {
    const auto surface=map.SurfaceAt({invalid,0});
    Require(surface.dirt==0 && surface.paving==0,"Invalid positions must not poison the ground texture.");
  }
  const rpg::WorldMap repeat;
  Require(!map.Cover().empty() && map.Cover().size()<=rpg::WorldMap::maxCover && map.Cover().size()==repeat.Cover().size(),
    "Ground cover must have a bounded, repeatable allocation.");
  unsigned shrubs=0;
  for (std::size_t i=0;i<map.Cover().size();++i) {
    const auto& cover=map.Cover()[i]; const auto& same=repeat.Cover()[i];
    Require(cover.position.x==same.position.x && cover.position.z==same.position.z && cover.scale==same.scale &&
      cover.yaw==same.yaw && cover.shrub==same.shrub,"Rebuilding a world must not move vegetation.");
    Require(map.CanStand(cover.position,.8f),"Ground cover must clear solid props and the island boundary.");
    const auto surface=map.SurfaceAt(cover.position);
    Require(surface.dirt+surface.paving<=.06f,"Ground cover must stay off visible roads.");
    for (auto point : {rpg::WorldMap::questGiver,rpg::WorldMap::quartermaster,rpg::WorldMap::astralAnchor})
      Require(std::hypot(cover.position.x-point.x,cover.position.z-point.z)>2,
        "Ground cover must not obscure an interaction point.");
    Require(std::hypot(cover.position.x-rpg::WorldMap::trainingPost.x,cover.position.z-rpg::WorldMap::trainingPost.z)>4,
      "The sparring arena must stay clear.");
    if (cover.shrub) ++shrubs;
  }
  Require(shrubs>0 && shrubs<=rpg::WorldMap::maxShrubs,"Shrub population must stay inside the environment budget.");
  std::cout << "Ground cover: " << map.Cover().size()-shrubs << " grass clumps, " << shrubs << " shrubs.\n";

  rpg::Simulation simulation;
  for (float pitch : {-.15f,-.4f,-.75f}) {
    const float range=simulation.CameraDistance({0,-10},1.4f,{0,-std::cos(pitch)},std::sin(pitch),18);
    Require(range>0 && range<18 && 1.4f+std::sin(pitch)*range>=.2999f,
      "Upward-looking cameras must retract above the floor before rendering.");
  }
  Require(simulation.CameraDistance({3,-15},2.65f,{0,1},0,3)==3,
    "The supply canopy must not auto-zoom the camera.");
  Require(simulation.CameraDistance({3,-15},.5f,{0,1},0,3)==3,
    "The stall counter may occlude a low camera without zooming it.");
  Require(simulation.CameraDistance({3,-15},1.6f,{0,1},0,3)==3,
    "The open space above the counter must not collapse the camera distance.");
  Require(simulation.CameraDistance({1.96f,-15},1.6f,{0,1},0,3)==3,
    "The stall uprights must not collapse the boom.");
  Require(simulation.CameraDistance({3,-15},2.95f,{0,1},0,3)==3,
    "A camera above the cloth must not collide with an empty bounding box.");
  Require(simulation.CameraDistance({3,-10},1.4f,{0,-std::cos(.45f)},std::sin(.45f),10)==10,
    "The normal shop camera must clear the awning instead of collapsing into the player.");
  Require(simulation.CameraDistance({8,-13},5.2f,{0,1},0,4)==4,
    "The watch hall gable must not force camera movement.");
  const std::string returning="MEDITERRANEAN 3\n0 -10 100 0 0 0\n2 0 0 0\n0\n0 0 0 0\n"
    "100 -4 5 80 0 0 2 0 3.14159\n101 4 9 80 0 0 0 0 0\n102 0 12 120 0 0 0 0 0\n";
  Require(simulation.Load(returning),"Returning enemy fixture must load");
  const float initialFacing=simulation.Enemies()[0].facing;
  simulation.Update(.05f,{});
  Require(std::abs(std::remainder(simulation.Enemies()[0].facing-initialFacing,6.2831853f))<=.5001f &&
    simulation.Enemies()[0].movementDistance<.001f,"A returning enemy must turn before walking backward");
  for (int i=0;i<7;++i) simulation.Update(.05f,{});
  const auto before=simulation.Enemies()[0].position;
  simulation.Update(.05f,{});
  const auto& enemy=simulation.Enemies()[0];
  const float dx=enemy.position.x-before.x,dz=enemy.position.z-before.z;
  const float distance=std::hypot(dx,dz);
  Require(distance>.01f && enemy.state==rpg::EnemyState::Returning,"Return fixture must actually move home");
  Require((std::sin(enemy.facing)*dx+std::cos(enemy.facing)*dz)/distance>.99f,
    "Returning enemies must face their travel direction instead of walking backward");
  Require(std::abs(enemy.movementDistance-distance)<.0001f,"Movement feedback must match actual navigation travel");
  const auto movingSave=simulation.Save();
  rpg::Simulation loaded;
  Require(loaded.Load(movingSave) && loaded.Save()==movingSave && loaded.Enemies()[0].movementDistance==0,
    "Loading must retain durable state and reset transient movement feedback");
  for (int i=0;i<60;++i) simulation.Update(.05f,{});
  Require(simulation.Enemies()[0].state==rpg::EnemyState::Idle && simulation.Enemies()[0].movementDistance==0,
    "Arriving home must stop the walking pose");

  const std::string recovering="MEDITERRANEAN 3\n-4 5.5 100 0 0 0\n2 0 0 0\n0\n0 0 0 0\n"
    "100 -4 7 80 1 0 1 0 3.14159\n101 4 9 80 0 0 0 0 0\n102 0 12 120 0 0 0 0 0\n";
  Require(simulation.Load(recovering),"Stationary recovery fixture must load");
  simulation.Update(.05f,{});
  Require(!simulation.Enemies()[0].path.empty() && simulation.Enemies()[0].movementDistance==0,
    "A retained navigation path must not imply walking while the enemy is standing in melee range");
  for (int i=0;i<20;++i) simulation.Update(.05f,{});
  Require(simulation.Enemies()[0].windup>0 && simulation.Enemies()[0].movementDistance==0,
    "A committed windup must keep the feet stationary");
  std::cout << "Navigation checks passed.\n";
}
