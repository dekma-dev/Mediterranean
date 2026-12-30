#pragma once
#include "game/WorldMap.h"
#include <algorithm>
#include <cmath>

namespace rpg {
// Iva's side road stays independent of the watch orders and of the F7 roster.
// One bit per post records a wound, including one which has already been treated.
struct LanternRun {
  enum class Phase { Offer, Walk, Volley, Wounded, ReturnFire, Report, Paid };
  static constexpr Vec2 start{-6.45f,-11.6f};
  static constexpr Vec2 posts[]{{-3.45f,-22.65f},{-10.6f,-24.7f},{-17,-21.85f}};
  static constexpr Vec2 wards[]{{-3.35f,-26.15f},{-10.45f,-28.f},{-19.9f,-23.75f}};
  static constexpr float radius=2.18f,core=1.16f,strip=.48f,hold=.4f,bandage=1.3f;
  static constexpr float recoil=1.14f,flight=.82f,reach=1.92f,leash=6.5f;
  // The village also has a quest giver and the investigation's seal press.
  static constexpr float offerReach=1.58f;
  static float Distance(Vec2 a,Vec2 b){return std::hypot(a.x-b.x,a.z-b.z);}
  Phase phase=Phase::Offer;
  unsigned post=0,wounds=0;
  float elapsed=0,charge=0,aid=0;
  bool diversionUsed=false;
  bool Offered()const{return phase==Phase::Offer;}
  bool Paid()const{return phase==Phase::Paid;}
  bool Active()const{return !Offered() && !Paid();}
  bool Incoming()const{return phase==Phase::Volley;}
  bool Busy()const{return Incoming() || aid>0;}
  bool Down()const{return phase==Phase::Wounded;}
  bool Reflected()const{return phase==Phase::ReturnFire;}
  bool Lit(unsigned i)const{return i<post || (i==post && (Reflected() || phase==Phase::Report || Paid()));}
  unsigned Losses()const{return (wounds&1u)+((wounds>>1)&1u)+(wounds>>2);}
  int Reward()const{return 30-4*int(Losses());}
  Vec2 From()const{return post?posts[post-1]:start;}
  Vec2 Ward()const{return wards[post];}
  Vec2 Beacon()const{return posts[post];}
  Vec2 Spire()const{
    const auto p=Beacon(),q=Ward();
    return {q.x+1.35f*(q.x-p.x),q.z+1.35f*(q.z-p.z)};
  }
  float WalkTime()const{return Distance(From(),Beacon())/2.35f;}
  float Window()const{return 3.65f-.4f*float(post);}
  float Remaining()const{return Window()-elapsed;}
  Vec2 Position()const{
    if(Offered())return start;
    if(phase!=Phase::Walk)return Beacon();
    const Vec2 a=From(),b=Beacon();
    const float t=std::clamp(elapsed/WalkTime(),0.f,1.f);
    return {a.x+t*(b.x-a.x),a.z+t*(b.z-a.z)};
  }
  bool Near(Vec2 p)const{return Distance(p,Position())<=(Offered()?offerReach:reach);}
  // Let the hero circle the patient and walk away freely. Never displace a
  // stationary hero or change the route to a live seal.
  Vec2 Approach(Vec2 from,Vec2 to)const {
    if(!Down() && phase!=Phase::Report)return to;
    const auto p=Beacon();
    const float d=Distance(p,to);
    if(d>=.96f || d>=Distance(p,from))return to;
    if(d<.001f)return from;
    const float k=std::min(.96f,Distance(p,from))/d;
    return {p.x+k*(to.x-p.x),p.z+k*(to.z-p.z)};
  }
  bool Waiting(Vec2 p)const{return phase==Phase::Walk && Distance(p,Position())>leash;}
  // Only the gold floor conducts. No facing, class, equipment or target check.
  bool Conducts(Vec2 p)const{
    const auto q=Ward();
    const float d=Distance(q,p);
    if(d>radius)return false;
    if(post==1)return d>=core;
    if(post==2)return std::abs(p.x-q.x)>=strip && std::abs(p.z-q.z)>=strip;
    return true;
  }
  Vec2 Guide()const{
    const auto p=Ward();
    if(post==1)return {p.x,p.z+1.65f};
    if(post==2)return {p.x+1.05f,p.z+1.05f};
    return p;
  }
  Vec2 Goal()const{return Incoming()?Guide():Position();}
  bool Ready()const{return charge>=hold;}
  const char* Instruction()const{
    if(!post)return "Stand in the gold seal. Stay grounded until impact.";
    if(post==1)return "The centre burns. Hold the golden rim.";
    return "Avoid the red cross. Hold any gold quarter.";
  }
};
}
