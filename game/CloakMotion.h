#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace animation {
struct ClothPoint {float x=0,y=0,z=0;};
inline constexpr int cloakLinks=6;
using CapeRail=std::array<ClothPoint,cloakLinks+1>;
// Rearward envelope of the two boots at the hem, in shoulder metres.
// Sampled once by the final leg solve, consumed on the next physics tick.
using BootSweep=std::array<float,2>;
// Pose of the collar pin in actor space, after the body and feet have
// settled. The root's world travel and heading are accounted for separately.
struct CloakYoke {
  ClothPoint pin{};
  float pitch=0,yaw=0,roll=0;
  bool active=false;
};
struct CloakSample {
  float midSide=0,midBack=0,hemSide=0,hemBack=0,flutter=0,phase=0,twist=0;
  bool active=false;
  // Offset from the centre guide and rest width, in shoulder metres.
  std::array<CapeRail,2> edges{},folds{};
  // Difference between the simulated centre seam and the two-point
  // bend sent to legacy actors. Includes the actual rise of each link.
  CapeRail centre{};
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
  std::array<float,links+1> rotation_{};
  std::array<float,links+1> pressure_{},crosswind_{};
  struct Air {
    float head,across;
  };
  float pending_=0,phase_=0,previousBodyYaw_=0,turn_=0,twist_=0,flutter_=0;
  bool ready_=false,bodyYawReady_=false;
  CloakYoke lastYoke_{};
  Point velocity_{},angular_{};
  struct Load {
    Point pin{},swing{};
    Point At(float drop) const {
      return {std::clamp(pin.x+drop*swing.x,-12.f,12.f),
              std::clamp(pin.y,-7.f,9.f),
              std::clamp(pin.z+drop*swing.z,-15.f,15.f)};
    }
  };
  // Apparent acceleration of the cloth in the moving shoulder frame.
  // Estimate velocities first. A bounded filter on the fixed clock keeps
  // the single-frame reach corrections of the leg IK out of the cloth.
  Load Inertia(const Load& speed,float h) {
    const float a=1-std::exp(-26.f*h);
    auto impulse=[&](Point& state,Point target,float gain) {
      const auto change=Delta(target,state);
      Shift(state,change,a);
      const float scale=-gain*a/h;
      return Point{scale*change.x,scale*change.y,scale*change.z};
    };
    return {impulse(velocity_,speed.pin,.53f),impulse(angular_,speed.swing,.64f)};
  }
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
  void IntegrateEdges(float h,float drag,float side,float vertical,float stride,float cadence,
                      BootSweep boots,const Load& inertia){
    const float friction=std::exp(-5.6f*h)*h/step;
    const float edgeLength=std::sqrt(length*length+(.11f/links)*(.11f/links));
    const float foldLength=std::sqrt(length*length+(.055f/links)*(.055f/links));
    // Torque travels from the fastened yoke to the hem. Do this once
    // per step for both halves, including when the turn reverses.
    rotation_[1]=turn_;
    const float propagation=1-std::exp(-54*h);
    for(int i=2;i<=links;++i)
      rotation_[i]+=(rotation_[i-1]-rotation_[i])*propagation;
    for(int k=0;k<2;++k){
      const float sign=k?1.f:-1.f;
      auto& edge=edges_[k];
      auto& fold=folds_[k];
      for(int i=2;i<=links;++i){
        auto& p=edge[i];const auto last=p;
        const float q=float(i)/links,width=Span(i);
        const auto recoil=inertia.At(i*length);
        const auto d=Delta(p,points_[i]);
        // Drag is larger at a free edge. Each leg displaces air behind its
        // own half of the sheet. A turn unloads one corner and loads the other.
        const float stepWake=std::sin(stride-1.55f*q)*cadence;
        const float spin=rotation_[i];
        // The fold lies above the heel track. A boot can load the fabric
        // only from underneath, and only while it actually overtakes it.
        const float lower=std::max(0.f,3*q-2);
        const float gap=boots[k]>0.f?std::max(0.f,boots[k]*lower+fold[i].z):0.f;
        const float contact=std::min(24.f,365*gap)*lower;
        // Air catches the leading selvage. The other edge is sheltered
        // behind the torso. The pressure difference rolls the loose corner
        // over while the collar stays fixed, including on a reversal.
        const float wind=crosswind_[i];
        const float catchAir=std::max(0.f,sign*wind);
        const float pressure=pressure_[i]*(.48f+.88f*q)-sign*(spin*2.95f+stepWake*3.9f)*q+
          (2.8f*catchAir-.82f*std::abs(wind))*q;
        Shift(p,Delta(last,pastEdges_[k][i]),friction);
        pastEdges_[k][i]=last;
        const float outward=sign*width*spin*spin*.58f;
        p.x+=h*h*(side*(.35f+.72f*q)-wind*(3.f+2.f*catchAir)*q-28*(d.x-sign*width)+(outward+1.7f*stepWake)*q);
        p.y+=h*h*(-12.f-21.f*d.y+q*(std::max(-vertical,0.f)*.36f+drag*.17f));
        p.z+=h*h*(-pressure-32*d.z-.24f*contact);
        Shift(p,recoil,h*h);
        // Interior warp: diffuse the gust over the width, leaving room for
        // local buckling. Delay a leg's pressure pulse as it moves downwards.
        auto& f=fold[i];const auto start=f;
        const auto residual=Delta(f,points_[i]);
        const float wake=cadence*std::sin(stride-2.45f*q+.28f*sign);
        const float billow=cadence*std::cos(2*stride-4.1f*q+.62f*sign);
        Shift(f,Delta(start,pastFolds_[k][i]),friction);
        pastFolds_[k][i]=start;
        f.x+=h*h*(side*(.35f+.7f*q)-wind*3.2f*q-36*(residual.x-.5f*sign*width)+.5f*outward*q);
        f.y+=h*h*(-12.f-24*residual.y+q*(.22f*std::max(-vertical,0.f)+.12f*drag));
        f.z+=h*h*(-pressure_[i]*(.4f+.76f*q)+sign*q*(spin*1.42f+4.8f*wake)+
          3.8f*billow*q+43*(.5f*d.z-residual.z)-contact-1.05f*catchAir*q);
        Shift(f,recoil,h*h);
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
          if(i>2)Constrain(centre,fold[i-1],0,1.055f*diagonal,.28f,0);
          Constrain(edge[i-1],f,0,1.075f*diagonal,.30f,i==2?0.f:.5f);
          // Thick wool resists a tight crease across a single row.
          // Limit the two-link chord before restoring the warp length.
          const float share=i<4?0.f:.5f;
          Constrain(fold[i-2],f,1.91f*foldLength,2*foldLength,.28f,share);
          Constrain(edge[i-2],b,1.89f*edgeLength,2*edgeLength,.27f,share);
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
                 float stride,float cadence,Air air,bool simulateEdges,BootSweep boots,const Load& speedAtPin){
    const auto frameLoad=Inertia(speedAtPin,h);
    turn_+=(turnRate-turn_)*(1-std::exp(-18*h));
    const float twistTarget=std::clamp(-.018f*turn_-.035f*bank,-.055f,.055f);
    twist_+=(twistTarget-twist_)*(1-std::exp(-9*h));
    phase_=std::fmod(phase_+h*(2.2f+speed*.75f),6.2831853f);
    const float damping=std::exp(-6.8f*h);
    // Resolve travel in the collar frame. Backpedalling presses the
    // cloth towards the legs, where the one-sided stops take the load.
    const float head=air.head*speed;
    const float drag=std::clamp(.11f*head*std::abs(head)+.32f*acceleration+.025f*vertical*vertical,-1.1f,7.f);
    const float side=-turn_*1.2f-bank*1.4f+cadence*1.9f*std::sin(stride-.9f);
    // A brake first unloads the shoulders. The weighted hem still carries
    // air and momentum as the upper folds close. Filter at the physics
    // step so sampling a preview does not advance the pressure wave.
    pressure_[1]=drag;
    crosswind_[1]=air.across;
    const float transport=1-std::exp(-h*(35.f+2.4f*speed));
    for(int i=2;i<=links;++i){
      const auto p=points_[i],old=previous_[i];const float q=float(i)/links;
      pressure_[i]+=(pressure_[i-1]-pressure_[i])*transport;
      crosswind_[i]+=(crosswind_[i-1]-crosswind_[i])*transport;
      const float across=simulateEdges?crosswind_[i]:air.across;
      const float draft=simulateEdges?pressure_[i]:drag;
      const float wake=cadence*std::sin(2*stride-4.8f*q-.8f);
      // A rotating yoke pulls the two inner folds unequally. Resolve their
      // reaction into the middle warp as well. Without this return force the
      // centre hangs dead straight when one corner clears a raised boot.
      const float separation=simulateEdges?std::abs(folds_[0][i].z-folds_[1][i].z):0.f;
      const float catchBack=simulateEdges?std::max(0.f,2*p.z-folds_[0][i].z-folds_[1][i].z):0.f;
      const float swell=q*(11.f*catchBack+8.f*separation);
      const float tension=std::clamp(draft*(1+.29f*wake)+.048f*turn_*turn_*q+swell,-1.f,8.f);
      // The bottom binding has more mass per area. Let it carry through
      // the reversal of the inner panel without increasing free extension.
      const float inertia=i==links&&simulateEdges?std::exp(-4.25f*h):damping;
      previous_[i]=p;
      points_[i]={p.x+(p.x-old.x)*inertia*(h/step)+(side-3.1f*across)*(.35f+.65f*q)*h*h,
        p.y+(p.y-old.y)*damping*(h/step)-12.f*h*h,
        p.z+(p.z-old.z)*inertia*(h/step)-tension*(.3f+.7f*q)*h*h};
      Shift(points_[i],frameLoad.At(i*length),h*h);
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
    if(simulateEdges)IntegrateEdges(h,drag,side,vertical,stride,cadence,boots,frameLoad);
    const auto& hem=points_[links];const auto& old=previous_[links];
    const float velocity=Norm({hem.x-old.x,hem.y-old.y,hem.z-old.z})/h;
    const float target=.001f+.0035f*speed+.003f*std::abs(vertical)+.015f*std::min(velocity,1.f);
    flutter_+=(std::clamp(target,.001f,.04f)-flutter_)*(1-std::exp(-8*h));
  }
public:
  CloakSample Update(float dt,float speed,float vertical,float bank,float acceleration=0,
                     float bodyYaw=0,float rootYawRate=0,float gaitPhase=0,float strafe=0,
                     bool simulateEdges=true,BootSweep boots={},CloakYoke yoke={},float reverse=0){
    if(!std::isfinite(dt)||dt<=0)return {};
    dt=std::min(dt,.05f);if(!ready_)ResetStrip();
    speed=std::isfinite(speed)?std::clamp(speed,0.f,9.f):0;
    vertical=std::isfinite(vertical)?std::clamp(vertical,-10.f,10.f):0;
    bank=std::isfinite(bank)?std::clamp(bank,-1.f,1.f):0;
    acceleration=std::isfinite(acceleration)?std::clamp(acceleration,-15.f,15.f):0;
    bodyYaw=std::isfinite(bodyYaw)?bodyYaw:0;
    yoke.active=yoke.active && simulateEdges && std::isfinite(yoke.pin.x+yoke.pin.y+yoke.pin.z+
      yoke.pitch+yoke.yaw+yoke.roll);
    Load speedAtPin{};
    const bool tracking=yoke.active && lastYoke_.active;
    if(tracking) {
      const auto move=Delta(yoke.pin,lastYoke_.pin);
      const auto rate=[dt](float x,float limit){return std::clamp(x/dt,-limit,limit);};
      speedAtPin.pin={rate(move.x,2.f),rate(move.y,2.4f),rate(move.z,2.4f)};
      // Positive roll carries a hanging point right, positive pitch aft.
      speedAtPin.swing={rate(yoke.roll-lastYoke_.roll,4.f),0,-rate(yoke.pitch-lastYoke_.pitch,5.f)};
    } else {
      velocity_={};angular_={};
    }
    if(yoke.active)bodyYaw=yoke.yaw;
    const bool sameFrame=yoke.active==lastYoke_.active;
    const float bodyRate=bodyYawReady_ && sameFrame?std::remainder(bodyYaw-previousBodyYaw_,6.2831853f)/dt:0;
    lastYoke_=yoke;
    previousBodyYaw_=bodyYaw;bodyYawReady_=true;
    rootYawRate=std::isfinite(rootYawRate)?rootYawRate:0;
    const float turnRate=std::clamp(bodyRate+rootYawRate,-8.f,8.f);
    const float stride=std::isfinite(gaitPhase)?6.2831853f*gaitPhase:0;
    const float cadence=simulateEdges?std::min(1.f,speed/5.f):0.f;
    const float lateral=std::isfinite(strafe)?std::clamp(strafe,-1.f,1.f):0;
    reverse=std::isfinite(reverse)?std::clamp(reverse,0.f,1.f):0;
    // The four gait weights partition a stride. Recover direction before
    // applying speed, so diagonal travel does not lose half its pressure.
    const float forward=std::max(0.f,1-std::abs(lateral)-reverse)-reverse;
    const float inv=1/std::max(.001f,std::hypot(lateral,forward));
    const float yaw=yoke.active?bodyYaw:0;
    const float sn=std::sin(yaw),cs=std::cos(yaw);
    const Air air{(forward*cs+lateral*sn)*inv,(lateral*cs-forward*sn)*inv*cadence};
    const auto advance=[&](CloakMotion& cloth,float h){
      cloth.Integrate(h,speed,vertical,bank,acceleration,turnRate,stride,cadence,air,simulateEdges,boots,speedAtPin);
    };
    pending_+=dt;
    while(pending_+1e-7f>=step){advance(*this,step);pending_=std::max(0.f,pending_-step);}
    // Extrapolate only the unsimulated fraction in a disposable copy. Simulation
    // history remains on the fixed clock, independent of the rendering rate.
    auto visible=*this;if(pending_>1e-7f)advance(visible,pending_);
    const auto& mid=visible.points_[3];const auto& hem=visible.points_[links];
    CloakSample sample{mid.x,std::clamp(-mid.z,0.f,.16f),hem.x,std::clamp(-hem.z,0.f,.39f),
      std::clamp(visible.flutter_,.001f,.04f),visible.phase_,visible.twist_,true};
    if(simulateEdges) {
      // Remove just the analytic bend already applied by CloakPoint. This
      // retains the full guide profile when an authored pose adds a turn.
      const float drop=links*length;
      const float rise=drop-std::sqrt(std::max(.34f,drop*drop-hem.x*hem.x-hem.z*hem.z));
      for(int i=1;i<=links;++i) {
        const float t=float(i)/links;
        const auto bend=[&](float m,float b){return t*t*(8*m-b+t*(2*b-8*m));};
        const auto p=visible.points_[i];
        sample.centre[i]={p.x-bend(sample.midSide,sample.hemSide),
          p.y+i*length-rise*t*t,p.z+std::max(0.f,bend(sample.midBack,sample.hemBack))};
      }
    }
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
