#pragma once
#include "game/Simulation.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace ui {
// Read-only walking guidance. Never issues movement commands or changes a quest.
class NavigationRoute {
public:
  enum class State { None, Unreachable, Travelling, Arrived };
  void Reset() { *this={}; }
  State Status() const { return state_; }
  const std::vector<rpg::Vec2>& Points() const { return points_; }
  rpg::Vec2 Destination() const { return destination_; }
  rpg::Vec2 Endpoint() const { return endpoint_; }
  float Distance() const { return distance_; }
  unsigned Searches() const { return searches_; }
  // A re-pin can arrive before this frame's HUD publication. Never send a
  // stale route, an unmarked quest or a route left over from another island.
  rpg::WolfRescue::Guide Scout(rpg::Vec2 pin) const {
    if(!marked_ || state_!=State::Travelling || points_.empty() ||
       pin.x!=destination_.x || pin.z!=destination_.z)return {};
    return {points_.front(),points_[points_.size()>1?1:0],true};
  }
  static float Separation(rpg::Vec2 a,rpg::Vec2 b) { return std::hypot(a.x-b.x,a.z-b.z); }
  static bool HasObjective(const rpg::Simulation& s) {
    return s.Watch().tracking || s.TrackedHunt()>=0 || s.ReplayActive() || s.AnchorState()!=rpg::AnchorQuest::Complete ||
      s.FrontierCompleted()<rpg::frontierQuestCount;
  }
  void Update(float dt,const rpg::Simulation& s,bool marked,rpg::Vec2 pin) {
    Update(dt,s.Map(),s.Player(),marked?pin:s.ObjectivePosition(),
      s.Health()>0 && (marked || HasObjective(s)),marked);
  }
  void Update(float dt,const rpg::WorldMap& map,rpg::Vec2 from,rpg::Vec2 goal,bool enabled,bool marked=false) {
    if(!enabled) { Reset(); return; }
    if(!std::isfinite(dt) || dt<0 || !Finite(from) || !Finite(goal)) { Reset(); return; }
    elapsed_+=std::min(dt,.25f);
    const bool newSource=state_==State::None || marked!=marked_;
    const bool changed=newSource || Separation(goal,destination_)>(marked?.0001f:.5f);
    if(!changed && elapsed_<.25f)return;
    elapsed_=0;
    const bool moved=Separation(from,origin_)>.05f;
    if(!changed && !moved)return;
    const bool teleported=Separation(from,origin_)>8;
    origin_=from;destination_=goal;marked_=marked;
    const bool solidGoal=!map.CanStand(goal,.45f);
    if(changed || teleported) {
      endpoint_=goal;
      if(solidGoal && !marked) {
        // Reach a solid objective's near face inside its interaction radius.
        float best=std::numeric_limits<float>::max();
        for(float radius:{1.25f,1.8f})for(int i=0;i<16;++i) {
          const float angle=i*6.2831853f/16;
          const rpg::Vec2 offset{std::sin(angle),std::cos(angle)};
          const rpg::Vec2 candidate{goal.x+offset.x*radius,goal.z+offset.z*radius};
          const rpg::Vec2 face{goal.x+offset.x*.55f,goal.z+offset.z*.55f};
          const float score=Separation(from,candidate);
          if(score<best && map.CanStand(candidate,.45f) && map.CanTravel(candidate,face,.05f)) {
            best=score;endpoint_=candidate;
          }
        }
      }
    } else if(!solidGoal)endpoint_=goal;
    if(!map.CanStand(from,.45f) || !map.CanStand(endpoint_,.45f)) {
      points_.clear();distance_=0;state_=State::Unreachable;return;
    }
    if(Separation(from,endpoint_)<=(solidGoal?.35f:1.6f) && map.CanTravel(from,endpoint_,.45f)) {
      points_.clear();distance_=0;state_=State::Arrived;return;
    }
    // A moving marker changes only the last leg. Limit cumulative drift from
    // the last search so a long pursuit cannot drag an old detour across town.
    bool reroute=newSource || teleported || points_.empty() ||
      Separation(endpoint_,searchTarget_)>6.f;
    if(!reroute) {
      if(map.CanTravel(from,endpoint_,.45f)) {
        points_.resize(1);points_[0]=endpoint_;searchTarget_=endpoint_;
      } else if(points_.size()==1) {
        reroute=true;
      } else {
        const auto turn=points_[points_.size()-2];
        if(Separation(points_.back(),endpoint_)>0 && !map.CanTravel(turn,endpoint_,.45f))reroute=true;
        else {
          // Walk past a corner even when it is now hidden behind the player.
          // The retained interior is static and already clearance-tested.
          auto first=points_.size()-1;
          while(first && !map.CanTravel(from,points_[first-1],.45f))--first;
          if(!first)reroute=true;
          else {
            points_.erase(points_.begin(),points_.begin()+(first-1));
            points_.back()=endpoint_;
          }
        }
      }
    }
    if(reroute) {
      points_=map.FindPath(from,endpoint_,.45f);++searches_;
      searchTarget_=endpoint_;
    }
    if(points_.empty()) { state_=State::Unreachable;distance_=0;return; }
    if(reroute || measuredLegs_!=points_.size()) {
      interior_=0;
      for(std::size_t i=1;i+1<points_.size();++i)interior_+=GroundLength(points_[i-1],points_[i]);
      measuredLegs_=points_.size();
    }
    distance_=GroundLength(from,points_.front())+interior_;
    if(points_.size()>1)distance_+=GroundLength(points_[points_.size()-2],endpoint_);
    state_=State::Travelling;
  }
private:
  static float GroundLength(rpg::Vec2 start,rpg::Vec2 end) {
    const int steps=std::max(1,int(std::ceil(Separation(start,end))));
    auto previous=start;
    float height=rpg::WorldMap::Height(start),length=0;
    for(int i=1;i<=steps;++i) {
      const float t=float(i)/steps;
      const rpg::Vec2 next{start.x+(end.x-start.x)*t,start.z+(end.z-start.z)*t};
      const float nextHeight=rpg::WorldMap::Height(next);
      length+=std::hypot(Separation(previous,next),nextHeight-height);
      previous=next;height=nextHeight;
    }
    return length;
  }
  static bool Finite(rpg::Vec2 p){return std::isfinite(p.x) && std::isfinite(p.z);}
  State state_=State::None;
  rpg::Vec2 origin_{},destination_{},endpoint_{},searchTarget_{};
  std::size_t measuredLegs_=0;
  float interior_=0;
  bool marked_=false;
  float elapsed_=0,distance_=0;
  unsigned searches_=0;
  std::vector<rpg::Vec2> points_;
};
}
