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
  // Boot centres in the same rotating collar frame as the render mesh.
  std::array<ClothPoint,2> heels{};
  bool heelTrack=false;
  std::array<ClothPoint,2> shoulders{},elbows{};
  bool armTrack=false;
  std::array<ClothPoint,2> hips{},knees{};
  bool thighTrack=false;
  std::array<ClothPoint,2> ankles{};
  bool shinTrack=false;
  std::array<ClothPoint,2> wrists{};
  bool forearmTrack=false;
};
struct CloakSample {
  float midSide=0,midBack=0,hemSide=0,hemBack=0,flutter=0,phase=0,twist=0;
  bool active=false;
  // Offset from the centre guide and rest width, in shoulder metres.
  std::array<CapeRail,2> edges{},folds{};
  // Difference between the simulated centre seam and the two-point
  // bend sent to legacy actors. Includes the actual rise of each link.
  CapeRail centre{};
  // Vertical slack between the moving collar and the heavy lower binding.
  float slack=0;
  // Angular displacement of the weighted binding relative to the yoke.
  float yawLag=0;
  // Horizontal offset of the suspended binding, in actor axes.
  ClothPoint carry{};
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
  std::array<float,links+1> rotation_{},spinRate_{};
  std::array<float,links+1> pressure_{},crosswind_{};
  struct Air {
    float head,across;
  };
  float pending_=0,phase_=0,previousBodyYaw_=0,turn_=0,twist_=0,flutter_=0;
  bool ready_=false,bodyYawReady_=false;
  CloakYoke lastYoke_{};
  Point velocity_{},angular_{};
  std::array<Point,2> shoulderRate_{};
  // Each side of the reinforced collar rests on a moving shoulder.
  // In collar space the common translation and turn are already gone.
  // A reach accelerates the binding first, leaving the loose wool behind.
  Point ShoulderLoad(int k,Point speed,float h,bool tracked) {
    auto& filtered=shoulderRate_[k];
    if(!tracked) {filtered={};return {};}
    const float blend=1-std::exp(-29.f*h);
    const auto delta=Delta(speed,filtered);
    Shift(filtered,delta,blend);
    const float gain=-blend/h;
    const float lift=std::clamp(filtered.y,-.65f,.65f);
    return {std::clamp(.52f*gain*delta.x,-10.f,10.f),
            std::clamp(.44f*gain*delta.y,-9.f,9.f),
            std::clamp(.71f*gain*delta.z-6.f*lift,-16.f,16.f)};
  }
  float freeDrop_=0,bindingSpeed_=0;
  float bindingAngle_=0,bindingSpin_=0;
  Point carry_{},carrySpeed_{};
  // The binding hangs from a moving pin. Keep velocity in actor axes:
  // otherwise a reversal of the rib cage also reverses the free hem.
  void Suspend(float h,Point pin) {
    const auto axis=[h](float& d,float& v,float rate) {
      d-=rate*h;
      v-=h*(16.f*v+168.f*d);
      d+=h*v;
    };
    axis(carry_.x,carrySpeed_.x,pin.x);
    axis(carry_.z,carrySpeed_.z,pin.z);
  }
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
  // Resolve incident pressure on the previous shape of the cloth. As a
  // strip lifts it presents less area to the wind. The air flowing along
  // the strip then loads the following rows, rather than pulling all six
  // rows straight back. Keep the vertical reaction of the inclined cloth.
  static Point Pressure(Point along,float draft) {
    const float inv=1/std::max(.01f,std::hypot(along.y,along.z));
    const float face=std::clamp(-along.y*inv,0.f,1.f);
    const float force=draft*face*face;
    return {0,-along.z*inv*force,-face*force};
  }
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
  // Form a panel from the *previous* step. Damp only the motion through
  // the cloth, so air brakes a billowing panel more than a folded one
  // travelling edge-on. The signed normal cancels out on the opposite side.
  static Point PanelDrag(Point along,Point across,Point movement) {
    Point n{along.y*across.z-along.z*across.y,along.z*across.x-along.x*across.z,
            along.x*across.y-along.y*across.x};
    const float inv=1/std::max(Norm(n),.0001f);
    const float v=(n.x*movement.x+n.y*movement.y+n.z*movement.z)*inv/step;
    const float force=-.87f*std::clamp(v*std::abs(v),-14.f,14.f)*inv;
    return {n.x*force,n.y*force,n.z*force};
  }
  struct HeelContact {
    std::array<Point,2> centres{},velocity{};
    bool tracked=false;
    // Distribute a soft unilateral contact over the neighbouring rails.
    // Weight by position, never by the foot index. A crossed step can
    // catch the opposite fold, or pass under a lifted hem entirely.
    void Push(Point& p,int row,float h) const {
      if(!tracked || row<links-2)return;
      const float t=float(row)/links;
      const float back=.025f+.115f*t*t;
      float pressure=0;
      Point load{},wake{};
      for(int k=0;k<2;++k) {
        const auto d=Delta(p,centres[k]);
        const auto v=velocity[k];
        // A recovering boot usually passes *below* the binding. Carry
        // some of the air from its upward/backward stroke to the panel
        // above it. This falls off well before reaching a planted heel.
        const float reach=1-13.f*d.x*d.x-4.f*d.y*d.y-6.f*(d.z-back)*(d.z-back);
        if(reach>0) {
          const float draft=std::max(0.f,.67f*v.y-v.z);
          const float wind=reach*reach*std::min(5.5f,.29f*draft*draft);
          wake.x+=wind*.08f*v.x;
          wake.y+=wind*.25f;
          wake.z-=wind;
        }
        const float gap=d.z-back+.074f;
        if(gap<=0)continue;
        const float x=d.x/.181f,y=d.y/.202f;
        const float w=1-x*x-y*y;
        if(w<=0)continue;
        const float push=w*w*std::min(36.f,gap*(380.f-43.f*v.z));
        if(push<=pressure)continue;
        pressure=push;
        load={.058f*v.x*push,.063f*v.y*push,-push};
      }
      Shift(p,wake,h*h);
      Shift(p,load,h*h);
    }
  };
  // Give the fabric momentum before the per-vertex clearance pass.
  // A leg sweeping back can lift an inner fold and slide it sideways,
  // even when the heel is still well below the bottom binding.
  struct LegContact {
    struct Sweep {
      Point start{},axis{},startVelocity{},endVelocity{};
      float inverse=0;
    };
    // Knee and calf share a joint. Pick the stronger contact at the
    // seam, otherwise a bent knee kicks the same fold twice.
    std::array<Sweep,4> sweeps{};
    int count=0;
    void Push(Point& p,int row,float h) const {
      if(!count||row<3)return;
      const float q=float(row)/links;
      const float back=.025f+.115f*q*q;
      Point load{};
      for(int index=0;index<count;++index) {
        const auto& leg=sweeps[index];
        const auto d=Delta(p,leg.start);
        const auto a=leg.axis;
        // Same rear support as ClothSupport. Find the deepest point
        // of a tapered leg, including a knee pointing towards the back.
        constexpr float curve=5.1f;
        const float radius=index<2?.134f:.099f,taper=index<2?.035f:.016f;
        const float t=std::clamp((d.x*a.x+d.y*a.y-(a.z+taper)/(2*curve))*leg.inverse,0.f,1.f);
        const float x=d.x-t*a.x,y=d.y-t*a.y;
        const float overlap=d.z-back-t*a.z+radius-taper*t-curve*(x*x+y*y);
        if(overlap<=0)continue;
        auto v=leg.startVelocity;
        Shift(v,Delta(leg.endVelocity,v),t);
        // A withdrawing leg cannot pull the cloth along. Keep the
        // stronger contact only if the two knees overlap in projection.
        const float push=std::min(32.f,overlap*(388.f-45.f*v.z));
        if(push>-load.z)load={.064f*v.x*push,.049f*v.y*push,-push};
      }
      Shift(p,load,h*h);
    }
  };
  struct Sleeve {
    // Two overlapping tapered sections meet at the elbow. Both act on
    // the same patch of fabric, so use the deepest contact only.
    struct Section {
      Point root{},axis{},startSpeed{},endSpeed{};
      float radius=0,taper=0;
      void Fit(Point a,Point b,float start,float end) {
        root=a;axis=Delta(b,a);radius=start;taper=end-start;
      }
      void Contact(Point p,float& load,Point& velocity,float& coupling) const {
        if(radius<=0)return;
        const auto d=Delta(p,root);
        // Maximise the back surface along the segment. A forearm can
        // point straight back at the cloth, where a projected XY axis
        // would collapse and drop the entire wrist from the solve.
        const auto sample=[&](float t) {
          const float r=radius+t*taper;
          const float x=d.x-t*axis.x,y=d.y-t*axis.y;
          const float square=r*r-x*x-y*y;
          if(square<=0)return;
          const float depth=d.z-t*axis.z+std::sqrt(square);
          if(depth<=load)return;
          load=depth;
          velocity=startSpeed;
          Shift(velocity,Delta(endSpeed,startSpeed),t);
          coupling=std::min(1.f,2*square/(r*r));
        };
        sample(0);sample(1);
        const float a=axis.x*axis.x+axis.y*axis.y-taper*taper;
        if(a<=1.e-7f)return;
        const float b=d.x*axis.x+d.y*axis.y+radius*taper;
        const float peak=radius*radius-d.x*d.x-d.y*d.y+b*b/a;
        if(peak<=0)return;
        const float t=b/a-axis.z*std::sqrt(peak/(a*(a+axis.z*axis.z)));
        if(t>0 && t<1)sample(t);
      }
    };
    Section upper{},lower{};
    void Push(Point& p,Point motion,float h) const {
      float depth=0,coupling=0;
      Point slip{};
      upper.Contact(p,depth,slip,coupling);
      lower.Contact(p,depth,slip,coupling);
      if(depth<=0)return;
      // Friction is limited by the normal reaction and stops as soon
      // as the back of the bracer leaves the cloth.
      Shift(slip,motion,-1/step);
      const float pulse=std::clamp(485*depth-8.f*slip.z,0.f,33.f)*coupling;
      const float friction=std::min(7.f*coupling,.38f*pulse/std::max(.001f,std::hypot(slip.x,slip.y)));
      p.z-=h*h*pulse;
      p.x+=h*h*slip.x*friction;
      p.y+=h*h*slip.y*friction;
    }
  };
  using Sleeves=std::array<Sleeve,2>;
  void IntegrateEdges(float h,float drag,float side,float vertical,float stride,float cadence,
                      BootSweep boots,const Load& inertia,const HeelContact& heels,const Sleeves& sleeves,
                      const LegContact& legs){
    const float friction=std::exp(-5.6f*h)*h/step;
    const float edgeLength=std::sqrt(length*length+(.11f/links)*(.11f/links));
    const float foldLength=std::sqrt(length*length+(.055f/links)*(.055f/links));
    // Torque travels from the fastened yoke to the hem. Do this once
    // per step for both halves, including when the turn reverses.
    rotation_[1]=turn_;
    std::array<float,links+1> angularLoad{};
    for(int i=2;i<=links;++i) {
      // Damped torsion between successive rows. A heavier binding
      // follows more slowly and can overshoot once when the cut stops.
      const float frequency=97.f-31.f*float(i)/links;
      spinRate_[i]+=h*frequency*(frequency*(rotation_[i-1]-rotation_[i])-1.48f*spinRate_[i]);
      rotation_[i]+=h*spinRate_[i];
      // Tangential inertia changes sign as the cut checks, even before
      // angular velocity returns to zero. Bound abrupt facing changes.
      angularLoad[i]=.63f*std::clamp(spinRate_[i],-74.f,74.f);
    }
    for(int k=0;k<2;++k){
      const float sign=k?1.f:-1.f;
      auto& edge=edges_[k];
      auto& fold=folds_[k];
      const auto& shoulder=sleeves[k].upper;
      const auto pull=ShoulderLoad(k,shoulder.startSpeed,h,shoulder.radius>0);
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
        const float pressure=pressure_[i]*(.48f+.88f*q)-sign*(spin*2.14f+stepWake*2.5f)*q+
          (2.8f*catchAir-.82f*std::abs(wind))*q;
        const auto edgeStep=Delta(last,pastEdges_[k][i]);
        const auto edgeDrag=PanelDrag(Delta(last,pastEdges_[k][i-1]),Delta(last,fold[i]),edgeStep);
        const float alpha=angularLoad[i];
        Shift(p,edgeStep,friction);
        Shift(p,edgeDrag,h*h);
        pastEdges_[k][i]=last;
        const float outward=sign*width*spin*spin*.58f;
        p.x+=h*h*(side*(.35f+.72f*q)-wind*(3.f+2.f*catchAir)*q-28*(d.x-sign*width)+(outward+1.7f*stepWake)*q);
        p.y+=h*h*(-12.f-21.f*d.y+q*(std::max(-vertical,0.f)*.36f+drag*.17f));
        p.x-=h*h*alpha*d.z;
        Shift(p,Pressure(Delta(last,pastEdges_[k][i-1]),pressure),h*h);
        p.z+=h*h*(-32*d.z-.24f*contact+alpha*d.x);
        Shift(p,recoil,h*h);
        // Do not displace the clasp or either pinned row. Transmit
        // the impulse through the upper bias, then let warp constraints
        // carry it to the hem instead of driving every row at once.
        const float tension=i==2?1.f:i==3?.44f:i==4?.12f:0.f;
        Shift(p,pull,h*h*tension);
        heels.Push(p,i,h);
        legs.Push(p,i,h);
        // Interior warp: diffuse the gust over the width, leaving room for
        // local buckling. Delay a leg's pressure pulse as it moves downwards.
        auto& f=fold[i];const auto start=f;
        const auto residual=Delta(f,points_[i]);
        const float wake=cadence*std::sin(stride-2.45f*q+.28f*sign);
        const float billow=cadence*std::cos(2*stride-4.1f*q+.62f*sign);
        const auto foldStep=Delta(start,pastFolds_[k][i]);
        const auto foldDrag=PanelDrag(Delta(start,pastFolds_[k][i-1]),Delta(last,previous_[i]),foldStep);
        Shift(f,foldStep,friction);
        Shift(f,foldDrag,h*h);
        pastFolds_[k][i]=start;
        f.x+=h*h*(side*(.35f+.7f*q)-wind*3.2f*q-36*(residual.x-.5f*sign*width)+.5f*outward*q);
        f.y+=h*h*(-12.f-24*residual.y+q*(.22f*std::max(-vertical,0.f)+.12f*drag));
        f.x-=h*h*alpha*residual.z;
        Shift(f,Pressure(Delta(start,pastFolds_[k][i-1]),pressure_[i]*(.4f+.76f*q)),h*h);
        f.z+=h*h*(sign*q*(spin*1.04f+3.45f*wake)+
          2.85f*billow*q+43*(.5f*d.z-residual.z)-contact-1.05f*catchAir*q+alpha*residual.x);
        Shift(f,recoil,h*h);
        Shift(f,pull,.52f*h*h*tension);
        heels.Push(f,i,h);
        legs.Push(f,i,h);
        if(i<=3 || (i==4 && sleeves[k].lower.radius>0)) {
          sleeves[k].Push(p,edgeStep,h);
          sleeves[k].Push(f,foldStep,h);
        }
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
          // The doubled hem and the sewn side binding take a wider
          // bend than the softer interior of the same wool panel.
          const float bound=i==links?1.968f:1.93f;
          Constrain(fold[i-2],f,bound*foldLength,2*foldLength,.28f,share);
          Constrain(edge[i-2],b,(bound+.014f)*edgeLength,2*edgeLength,.30f,share);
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
      // The two layers of the hem dissipate shear. Damp a crease
      // relative to the adjacent fold, preserving translation and
      // leaving the sewn rows pinned. Exchange equal and opposite
      // impulses, weighted for the heavier outer binding.
      for(int i=2;i<=links;++i) {
        const auto slip=Delta(Delta(edge[i],pastEdges_[k][i]),Delta(fold[i],pastFolds_[k][i]));
        const float damping=1-std::exp(-h*(i==links?33.f:15.f));
        Shift(pastEdges_[k][i],slip,.38f*damping);
        Shift(pastFolds_[k][i],slip,-.62f*damping);
      }
    }
  }
  void Integrate(float h,float speed,float vertical,float bank,float acceleration,float turnRate,
                 float stride,float cadence,Air air,bool simulateEdges,BootSweep boots,const Load& speedAtPin,
                 const HeelContact& heels,const Sleeves& sleeves,const LegContact& legs){
    const auto frameLoad=Inertia(speedAtPin,h);
    if(simulateEdges && lastYoke_.active) {
      // The seam turns immediately but the hem has angular momentum.
      // Integrate spin in the actor's inertial frame, then subtract
      // collar travel. A reversal can keep the binding moving even
      // when the shoulders are already facing the other way.
      bindingAngle_-=turnRate*h;
      bindingSpin_-=h*(18.f*bindingSpin_+236.f*bindingAngle_);
      bindingAngle_+=h*bindingSpin_;
      // The warp can lift the hem but cannot push it down. Track the
      // binding in actor space while the collar descends underneath it.
      // Gravity closes the slack, drag and folded cloth dissipate energy.
      const float pinSpeed=speedAtPin.pin.y;
      bindingSpeed_-=h*(9.81f+5.f*bindingSpeed_+90.f*freeDrop_);
      freeDrop_+=h*(bindingSpeed_-pinSpeed);
      if(freeDrop_<=0 || freeDrop_>.13f) {
        freeDrop_=std::clamp(freeDrop_,0.f,.13f);
        bindingSpeed_=pinSpeed;
      }
      Suspend(h,speedAtPin.pin);
    }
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
    const float transport=1-std::exp(-h*(simulateEdges?18.f+2.1f*speed:35.f+2.4f*speed));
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
      const auto relative=Delta(p,previous_[i-1]);
      const float wind=tension*(.3f+.7f*q);
      const auto load=simulateEdges?Pressure(relative,wind):Point{0,0,-wind};
      previous_[i]=p;
      points_[i]={p.x+(p.x-old.x)*inertia*(h/step)+(side-3.1f*across)*(.35f+.65f*q)*h*h,
        p.y+(p.y-old.y)*damping*(h/step)+(load.y-12.f)*h*h,
        p.z+(p.z-old.z)*inertia*(h/step)+load.z*h*h};
      Shift(points_[i],frameLoad.At(i*length),h*h);
      heels.Push(points_[i],i,h);
      legs.Push(points_[i],i,h);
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
    if(simulateEdges)IntegrateEdges(h,drag,side,vertical,stride,cadence,boots,frameLoad,heels,sleeves,legs);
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
    yoke.heelTrack=yoke.active && yoke.heelTrack;
    for(auto heel:yoke.heels)
      if(!std::isfinite(heel.x+heel.y+heel.z))yoke.heelTrack=false;
    HeelContact heels;
    heels.tracked=yoke.heelTrack;
    const auto start=heels.tracked && lastYoke_.heelTrack?lastYoke_.heels:yoke.heels;
    if(heels.tracked) {
      boots={}; // The older per-side envelope would load the same boot twice.
      const auto speedOf=[dt](float x){return std::clamp(x/dt,-6.f,6.f);};
      for(int k=0;k<2;++k) {
        const auto d=Delta(yoke.heels[k],start[k]);
        heels.velocity[k]={speedOf(d.x),speedOf(d.y),speedOf(d.z)};
      }
    }
    yoke.armTrack=yoke.active && simulateEdges && yoke.armTrack;
    for(int k=0;k<2;++k) {
      const auto a=yoke.shoulders[k],b=yoke.elbows[k];
      const float span=Norm(Delta(a,b));
      if(!std::isfinite(span) || span<.06f || span>.6f)yoke.armTrack=false;
    }
    yoke.forearmTrack=yoke.armTrack && yoke.forearmTrack;
    for(int k=0;k<2 && yoke.forearmTrack;++k) {
      const float span=Norm(Delta(yoke.elbows[k],yoke.wrists[k]));
      if(!std::isfinite(span) || span<.08f || span>.5f)yoke.forearmTrack=false;
    }
    const auto wrists=lastYoke_.forearmTrack?lastYoke_.wrists:yoke.wrists;
    const auto& previousArms=lastYoke_.armTrack?lastYoke_:yoke;
    const auto shoulders=previousArms.shoulders,elbows=previousArms.elbows;
    Sleeves sleeves{};
    if(yoke.armTrack)for(int k=0;k<2;++k) {
      const auto speedOf=[dt](Point d) {
        const float scale=1/std::max(dt,Norm(d)/5.f);
        return Point{d.x*scale,d.y*scale,d.z*scale};
      };
      auto& sleeve=sleeves[k];
      sleeve.upper.startSpeed=speedOf(Delta(yoke.shoulders[k],shoulders[k]));
      sleeve.upper.endSpeed=speedOf(Delta(yoke.elbows[k],elbows[k]));
      if(yoke.forearmTrack) {
        sleeve.lower.startSpeed=sleeve.upper.endSpeed;
        sleeve.lower.endSpeed=speedOf(Delta(yoke.wrists[k],wrists[k]));
      }
    }
    yoke.thighTrack=yoke.active && simulateEdges && yoke.thighTrack;
    for(int k=0;k<2 && yoke.thighTrack;++k) {
      const float span=Norm(Delta(yoke.hips[k],yoke.knees[k]));
      if(!std::isfinite(span)||span<.10f||span>.65f)yoke.thighTrack=false;
    }
    yoke.shinTrack=yoke.shinTrack&&yoke.thighTrack;
    for(int k=0;k<2 && yoke.shinTrack;++k) {
      const float span=Norm(Delta(yoke.knees[k],yoke.ankles[k]));
      if(!std::isfinite(span)||span<.10f||span>.65f)yoke.shinTrack=false;
    }
    const auto& previousLegs=lastYoke_.thighTrack?lastYoke_:yoke;
    const auto ankles=lastYoke_.shinTrack?lastYoke_.ankles:yoke.ankles;
    const auto hips=previousLegs.hips,knees=previousLegs.knees;
    LegContact legs;
    legs.count=yoke.shinTrack?4:yoke.thighTrack?2:0;
    if(legs.count) {
      const auto velocity=[dt](Point d) {
        const float scale=1/std::max(dt,Norm(d)/6.f);
        return Point{d.x*scale,d.y*scale,d.z*scale};
      };
      for(int k=0;k<2;++k) {
        legs.sweeps[k].startVelocity=velocity(Delta(yoke.hips[k],hips[k]));
        legs.sweeps[k].endVelocity=velocity(Delta(yoke.knees[k],knees[k]));
        if(yoke.shinTrack) {
          legs.sweeps[k+2].startVelocity=legs.sweeps[k].endVelocity;
          legs.sweeps[k+2].endVelocity=velocity(Delta(yoke.ankles[k],ankles[k]));
        }
      }
    }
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
      freeDrop_=bindingSpeed_=0;
      bindingAngle_=bindingSpin_=0;
      carry_=carrySpeed_={};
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
      // Sample the boot at the end of each substep, including a partial
      // display step. Do not apply a whole frame's movement at once.
      const float progress=std::clamp(1-(pending_-h)/dt,0.f,1.f);
      if(heels.tracked) {
        heels.centres=start;
        for(int k=0;k<2;++k)Shift(heels.centres[k],Delta(yoke.heels[k],start[k]),progress);
      }
      if(yoke.armTrack)for(int k=0;k<2;++k) {
        auto& sleeve=sleeves[k];
        const auto between=[progress](Point p,Point q) {
          Shift(p,Delta(q,p),progress);
          return p;
        };
        const auto elbow=between(elbows[k],yoke.elbows[k]);
        sleeve.upper.Fit(between(shoulders[k],yoke.shoulders[k]),elbow,.115f,.086f);
        if(yoke.forearmTrack)
          sleeve.lower.Fit(elbow,between(wrists[k],yoke.wrists[k]),.086f,.058f);
      }
      for(int index=0;index<legs.count;++index) {
        const int k=index%2;
        auto& leg=legs.sweeps[index];
        leg.start=index<2?hips[k]:knees[k];
        auto end=index<2?knees[k]:ankles[k];
        Shift(leg.start,Delta(index<2?yoke.hips[k]:yoke.knees[k],leg.start),progress);
        Shift(end,Delta(index<2?yoke.knees[k]:yoke.ankles[k],end),progress);
        const auto a=leg.axis=Delta(end,leg.start);
        leg.inverse=1/std::max(.00001f,a.x*a.x+a.y*a.y);
      }
      const float wake=cadence*(heels.tracked?.58f:1.f);
      cloth.Integrate(h,speed,vertical,bank,acceleration,turnRate,stride,wake,air,simulateEdges,boots,speedAtPin,heels,sleeves,legs);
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
      // Smooth the last millimetres as the material takes tension again.
      const float slack=visible.freeDrop_;
      sample.slack=.075f*std::tanh(slack*slack/(.075f*(slack+.007f)));
      sample.yawLag=.48f*std::tanh(visible.bindingAngle_/.48f);
      const auto d=visible.carry_;
      const float gain=.46f/std::sqrt(1+112.f*(d.x*d.x+d.z*d.z));
      sample.carry={gain*d.x,0,gain*d.z};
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
