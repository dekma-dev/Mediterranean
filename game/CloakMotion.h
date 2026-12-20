#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace animation {
struct ClothPoint {float x=0,y=0,z=0;};
inline constexpr int cloakLinks=6;
using CapeRail=std::array<ClothPoint,cloakLinks+1>;
struct CloakSample {
  float midSide=0,midBack=0,hemSide=0,hemBack=0,flutter=0,phase=0,twist=0;
  bool active=false;
  // Offset from the centre guide and rest width, in shoulder metres.
  std::array<CapeRail,2> edges{},folds{};
};
// The centre, two interior folds and both selvages carry separate momentum.
// The reinforced yoke shares two pinned rows in shoulder space.
class CloakMotion {
  using Point=ClothPoint;
  static constexpr int links=cloakLinks;
  static constexpr float length=.88f/links,step=1.f/240;
  std::array<Point,links+1> points_{},previous_{};
  std::array<CapeRail,2> edges_{},pastEdges_{};
  std::array<CapeRail,2> folds_{},pastFolds_{};
  float pending_=0,phase_=0,previousBodyYaw_=0,turn_=0,twist_=0,flutter_=0;
  bool ready_=false,bodyYawReady_=false;
  static float Norm(Point p){return std::sqrt(p.x*p.x+p.y*p.y+p.z*p.z);}
  static float Span(int i){return .22f+.11f*float(i)/links;}
  static Point Delta(Point a,Point b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
  static void Shift(Point& a,Point d,float amount){a.x+=amount*d.x;a.y+=amount*d.y;a.z+=amount*d.z;}
  void ResetStrip(){
    for(int i=0;i<=links;++i){
      points_[i]=previous_[i]={0,-i*length,0};
      for(int k=0;k<2;++k) {
        edges_[k][i]=pastEdges_[k][i]={(k?1.f:-1.f)*Span(i),-i*length,0};
        folds_[k][i]=pastFolds_[k][i]={(k?.5f:-.5f)*Span(i),-i*length,0};
      }
    }
    ready_=true;
  }
  // Pinning and relative mass are encoded by the share of a correction
  // assigned to the first point. Along the weave a little gathering is
  // allowed. The bias is softer, which lets the hem lag a change in heading.
  static void Constrain(Point& a,Point& b,float minimum,float maximum,float strength,float share) {
    const auto axis=Delta(b,a);
    const float n=std::max(.00001f,Norm(axis));
    const float correction=strength*(1-std::clamp(n,minimum,maximum)/n);
    Shift(a,axis,share*correction);Shift(b,axis,(share-1)*correction);
  }
  void IntegrateEdges(float h,float drag,float side,float vertical,float stride,float cadence,float lateral){
    const float friction=std::exp(-5.6f*h)*h/step;
    const float edgeLength=std::sqrt(length*length+(.11f/links)*(.11f/links));
    const float foldLength=std::sqrt(length*length+(.055f/links)*(.055f/links));
    for(int k=0;k<2;++k){
      const float sign=k?1.f:-1.f;
      auto& edge=edges_[k];
      auto& fold=folds_[k];
      for(int i=2;i<=links;++i){
        auto& p=edge[i];const auto last=p;
        const float q=float(i)/links,width=Span(i);
        const auto d=Delta(p,points_[i]);
        // Drag is larger at a free edge. Each leg displaces air behind its
        // own half of the sheet. A turn unloads one corner and loads the other.
        const float stepWake=std::sin(stride-1.55f*q)*cadence;
        const float pressure=drag*(.48f+.88f*q)-sign*(turn_*2.95f+stepWake*3.9f)*q;
        Shift(p,Delta(last,pastEdges_[k][i]),friction);
        pastEdges_[k][i]=last;
        p.x+=h*h*(side*(.35f+.72f*q)-lateral*4.6f*q-28*(d.x-sign*width)+1.7f*stepWake*q);
        p.y+=h*h*(-12.f-21.f*d.y+q*(std::max(-vertical,0.f)*.36f+drag*.17f));
        p.z+=h*h*(-pressure-32*d.z);
        // Interior warp: diffuse the gust over the width, leaving room for
        // local buckling. Delay a leg's pressure pulse as it moves downwards.
        auto& f=fold[i];const auto start=f;
        const auto residual=Delta(f,points_[i]);
        const float wake=cadence*std::sin(stride-2.45f*q+.28f*sign);
        const float billow=cadence*std::cos(2*stride-4.1f*q+.62f*sign);
        Shift(f,Delta(start,pastFolds_[k][i]),friction);
        pastFolds_[k][i]=start;
        f.x+=h*h*(side*(.35f+.7f*q)-lateral*3.2f*q-36*(residual.x-.5f*sign*width));
        f.y+=h*h*(-12.f-24*residual.y+q*(.22f*std::max(-vertical,0.f)+.12f*drag));
        f.z+=h*h*(-drag*(.4f+.76f*q)+sign*q*(turn_*1.42f+4.8f*wake)+
          3.8f*billow*q+43*(.5f*d.z-residual.z));
      }
      for(int pass=0;pass<10;++pass){
        for(int i=2;i<=links;++i){
          auto& a=edge[i-1];auto& b=edge[i];
          // Limit shear across the bias, permit compression for gathering.
          auto& centre=points_[i];
          const float width=Span(i),q=float(i)/links;
          auto& f=fold[i];
          const float half=.5f*width;
          // Preserve order, without locking the two halves into a plane.
          f.x=centre.x+sign*std::clamp(sign*(f.x-centre.x),.70f*half,1.04f*half);
          f.z=std::clamp(f.z,centre.z-.126f*q,std::min(.022f*q,centre.z+.126f*q));
          Constrain(centre,f,.89f*half,1.012f*half,.64f,0);
          Constrain(f,b,.89f*half,1.012f*half,.65f,.55f);
          // Two opposing diagonal tethers prevent the middle of a panel
          // shearing through the corner on a rapid stop or counter-cut.
          const float diagonal=std::sqrt(length*length+half*half);
          Constrain(points_[i-1],f,0,1.04f*diagonal,.36f,0);
          Constrain(fold[i-1],b,0,1.075f*diagonal,.33f,i==2?0.f:.5f);
          Constrain(fold[i-1],f,foldLength,foldLength,1.f,i==2?0.f:.5f);
          b.z=std::clamp(b.z,centre.z-.17f*q,std::min(.027f*q,centre.z+.17f*q));
          b.x=centre.x+sign*std::clamp(sign*(b.x-centre.x),width*.75f,width*1.03f);
          const auto weft=Delta(b,centre);
          const float span=std::max(.00001f,Norm(weft));
          Shift(b,weft,.64f*(std::clamp(span,width*.94f,width)-span)/span);
          const auto warp=Delta(b,a);
          const float correction=1-edgeLength/std::max(.00001f,Norm(warp));
          const float neighbour=i==2?0.f:.5f;
          Shift(a,warp,neighbour*correction);
          Shift(b,warp,(neighbour-1)*correction);
        }
      }
    }
  }
  void Integrate(float h,float speed,float vertical,float bank,float acceleration,float turnRate,
                 float stride,float cadence,float lateral,bool simulateEdges){
    turn_+=(turnRate-turn_)*(1-std::exp(-18*h));
    const float twistTarget=std::clamp(-.018f*turn_-.035f*bank,-.055f,.055f);
    twist_+=(twistTarget-twist_)*(1-std::exp(-9*h));
    phase_=std::fmod(phase_+h*(2.2f+speed*.75f),6.2831853f);
    const float damping=std::exp(-6.8f*h);
    const float drag=std::clamp(.11f*speed*speed+.32f*acceleration+.025f*vertical*vertical,0.f,7.f);
    const float side=-turn_*1.2f-bank*1.4f-3.5f*lateral+cadence*1.9f*std::sin(stride-.9f);
    for(int i=2;i<=links;++i){
      const auto p=points_[i],old=previous_[i];const float q=float(i)/links;
      previous_[i]=p;
      points_[i]={p.x+(p.x-old.x)*damping*(h/step)+side*(.35f+.65f*q)*h*h,
        p.y+(p.y-old.y)*damping*(h/step)-12.f*h*h,
        p.z+(p.z-old.z)*damping*(h/step)-drag*(.3f+.7f*q)*h*h};
    }
    for(int iteration=0;iteration<12;++iteration){
      points_[0]={};points_[1]={0,-length,0};
      for(int i=2;i<=links;++i){
        auto& a=points_[i-1];auto& b=points_[i];Point d{b.x-a.x,b.y-a.y,b.z-a.z};
        const float n=std::max(Norm(d),.00001f),error=(n-length)/n;
        const float wa=i==2?0.f:.5f,wb=1-wa;
        a.x+=d.x*error*wa;a.y+=d.y*error*wa;a.z+=d.z*error*wa;
        b.x-=d.x*error*wb;b.y-=d.y*error*wb;b.z-=d.z*error*wb;
        const float q=float(i)/links;
        b.x=std::clamp(b.x,-.20f*q*q,.20f*q*q);
        b.z=std::clamp(b.z,-.39f*q*q,0.f);
      }
    }
    if(simulateEdges)IntegrateEdges(h,drag,side,vertical,stride,cadence,lateral);
    const auto& hem=points_[links];const auto& old=previous_[links];
    const float velocity=Norm({hem.x-old.x,hem.y-old.y,hem.z-old.z})/h;
    const float target=.001f+.0035f*speed+.003f*std::abs(vertical)+.015f*std::min(velocity,1.f);
    flutter_+=(std::clamp(target,.001f,.04f)-flutter_)*(1-std::exp(-8*h));
  }
public:
  CloakSample Update(float dt,float speed,float vertical,float bank,float acceleration=0,
                     float bodyYaw=0,float rootYawRate=0,float gaitPhase=0,float strafe=0,
                     bool simulateEdges=true){
    if(!std::isfinite(dt)||dt<=0)return {};
    dt=std::min(dt,.05f);if(!ready_)ResetStrip();
    speed=std::isfinite(speed)?std::clamp(speed,0.f,9.f):0;
    vertical=std::isfinite(vertical)?std::clamp(vertical,-10.f,10.f):0;
    bank=std::isfinite(bank)?std::clamp(bank,-1.f,1.f):0;
    acceleration=std::isfinite(acceleration)?std::clamp(acceleration,-15.f,15.f):0;
    bodyYaw=std::isfinite(bodyYaw)?bodyYaw:0;
    const float bodyRate=bodyYawReady_?std::remainder(bodyYaw-previousBodyYaw_,6.2831853f)/dt:0;
    previousBodyYaw_=bodyYaw;bodyYawReady_=true;
    rootYawRate=std::isfinite(rootYawRate)?rootYawRate:0;
    const float turnRate=std::clamp(bodyRate+rootYawRate,-8.f,8.f);
    const float stride=std::isfinite(gaitPhase)?6.2831853f*gaitPhase:0;
    const float cadence=simulateEdges?std::min(1.f,speed/5.f):0.f;
    const float lateral=std::isfinite(strafe)?std::clamp(strafe,-1.f,1.f)*cadence:0;
    const auto advance=[&](CloakMotion& cloth,float h){
      cloth.Integrate(h,speed,vertical,bank,acceleration,turnRate,stride,cadence,lateral,simulateEdges);
    };
    pending_+=dt;
    while(pending_+1e-7f>=step){advance(*this,step);pending_=std::max(0.f,pending_-step);}
    // Extrapolate only the unsimulated fraction in a disposable copy. Simulation
    // history remains on the fixed clock, independent of the rendering rate.
    auto visible=*this;if(pending_>1e-7f)advance(visible,pending_);
    const auto& mid=visible.points_[3];const auto& hem=visible.points_[links];
    CloakSample sample{mid.x,std::clamp(-mid.z,0.f,.16f),hem.x,std::clamp(-hem.z,0.f,.39f),
      std::clamp(visible.flutter_,.001f,.04f),visible.phase_,visible.twist_,true};
    if(simulateEdges)for(int k=0;k<2;++k)for(int i=2;i<=links;++i) {
      auto d=Delta(visible.edges_[k][i],visible.points_[i]);
      d.x-=(k?1.f:-1.f)*Span(i);
      sample.edges[k][i]=d;
      auto fold=Delta(visible.folds_[k][i],visible.points_[i]);
      fold.x-=(k?.5f:-.5f)*Span(i);
      sample.folds[k][i]=fold;
    }
    return sample;
  }
  float MaximumStretch() const {
    float result=0;for(int i=1;i<=links;++i){const auto a=points_[i-1],b=points_[i];result=std::max(result,std::abs(Norm({b.x-a.x,b.y-a.y,b.z-a.z})-length));}return result;
  }
};
}
