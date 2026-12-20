#include "engine/FrontierMotion.h"
#include "engine/ClipCurve.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace frontier {
namespace {
void Check(bool ok) {if(!ok)throw std::runtime_error("Invalid Frontier motion bank");}
struct Reader {
 std::string_view bytes;
 template<class T>T Read() {
   Check(bytes.size()>=sizeof(T));
   T value;std::memcpy(&value,bytes.data(),sizeof(T));bytes.remove_prefix(sizeof(T));return value;
 }
};
V Blend(V a,V b,float t) {return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};}
void UnitVector(V v) {Check(std::abs(v.x*v.x+v.y*v.y+v.z*v.z-1)<.001f);}
}
std::string_view Embedded() {
 const auto module=GetModuleHandleW(nullptr);
 const auto res=FindResourceW(module,MAKEINTRESOURCEW(310),MAKEINTRESOURCEW(10));
 Check(res!=nullptr);
 const auto data=LockResource(LoadResource(module,res));Check(data!=nullptr);
 return {static_cast<const char*>(data),SizeofResource(module,res)};
}
Bank Decode(std::string_view bytes) {
 static_assert(sizeof(Pose)==27*sizeof(float));
 Reader r{bytes};
 Bank bank;
 Check(bytes.size()<=1024*1024 && r.Read<unsigned>()==0x31414d46 && r.Read<unsigned>()==bank.size() &&
   r.Read<unsigned>()==bank.front().size() && r.Read<unsigned>()==27);
 for(unsigned role=0;role<bank.size();++role)for(unsigned action=0;action<bank[role].size();++action) {
   auto& clip=bank[role][action];
   Check(r.Read<unsigned>()==role && r.Read<unsigned>()==action);
   const unsigned count=r.Read<unsigned>();
   Check(count>=8 && count<=120);
   for(auto& m:clip.marks){m=r.Read<unsigned>();Check(m<count-1);}
   const auto& m=clip.marks;
   clip.travel=r.Read<float>();
   const bool loop=action<unsigned(Action::Ward);
   if(loop) {
     Check(clip.travel>.1f && clip.travel<6 && std::min(m[0],m[1])==0 && 2*(m[0]+m[1])==count-1);
     Check(m[2]!=m[3]);
   } else {
     Check(clip.travel==0 && m[0]>0 && m[0]<m[1]);
     if(action==unsigned(Action::Strike) || action==unsigned(Action::Riposte))Check(m[1]<m[2] && m[2]<m[3]);
     else Check(m[2]==0 && m[3]==0);
   }
   clip.keys.reserve(count);
   for(unsigned i=0;i<count;++i) {
     const auto key=r.Read<Pose>();
     for(auto v:{key.shift,key.turn,key.limb[0].foot,key.limb[1].foot})
       Check(std::abs(v.x)<=3.15f && std::abs(v.y)<=3.15f && std::abs(v.z)<=3.15f);
     UnitVector(key.shaft);
     for(const auto& side:key.limb){UnitVector(side.upper);UnitVector(side.lower);}
     clip.keys.push_back(key);
   }
   if(loop)Check(std::memcmp(&clip.keys.front(),&clip.keys.back(),sizeof(Pose))==0);
 }
 Check(r.bytes.empty());return bank;
}
const Clip& Get(Role role,Action action) {
 static const auto bank=Decode(Embedded());
 return bank.at(unsigned(role)).at(unsigned(action));
}
Pose Mix(const Pose& a,const Pose& b,float t) {
 Pose p;
 p.shift=Blend(a.shift,b.shift,t);p.turn=Blend(a.turn,b.turn,t);p.shaft=Blend(a.shaft,b.shaft,t);
 for(unsigned i=0;i<2;++i) {
   const auto& x=a.limb[i];const auto& y=b.limb[i];
   p.limb[i]={Blend(x.upper,y.upper,t),Blend(x.lower,y.lower,t),Blend(x.foot,y.foot,t)};
 }
 return p;
}
Pose Clip::At(float frame)const {
 if(!std::isfinite(frame))frame=0;
 if(travel>0)frame-=std::floor(frame/Last())*Last();
 const float t=std::clamp(frame,0.f,Last());
 const auto lo=std::min(unsigned(t),unsigned(keys.size()-2));
 const clipcurve::Interval curve(lo,unsigned(keys.size()-1),travel>0,t-float(lo));
 const auto &a=keys[curve.previous],&b=keys[lo],&c=keys[lo+1],&d=keys[curve.next];
 if(curve.t<=0)return b;
 if(curve.t>=1)return c;
 Pose p;
 p.shift=curve.Value(a.shift,b.shift,c.shift,d.shift);
 p.turn=curve.Value(a.turn,b.turn,c.turn,d.turn);
 p.shaft=curve.Axis(a.shaft,b.shaft,c.shaft,d.shaft);
 for(unsigned j=0;j<2;++j) {
   const auto &w=a.limb[j],&x=b.limb[j],&y=c.limb[j],&z=d.limb[j];
   p.limb[j]={curve.Axis(w.upper,x.upper,y.upper,z.upper),curve.Axis(w.lower,x.lower,y.lower,z.lower),
              curve.Value(w.foot,x.foot,y.foot,z.foot)};
 }
 return p;
}
}
