#include "engine/BeastClips.h"
#include "engine/ClipCurve.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace bestiary {
namespace {
using namespace DirectX;
void Require(bool valid) {if(!valid)throw std::runtime_error("Invalid Frontier beast motion bank");}
struct Reader {
 std::string_view bytes;
 template<typename T> T Read() {
   Require(bytes.size()>=sizeof(T));
   T value;std::memcpy(&value,bytes.data(),sizeof(T));bytes.remove_prefix(sizeof(T));
   return value;
 }
};
float Wrap(float t){return t-std::floor(t);}
float Unit(float v){return std::isfinite(v)?std::clamp(v,0.f,1.f):0.f;}
float CycleMix(float a,float b,float t){return Wrap(a+t*std::remainder(b-a,1.f));}
// Mirrored lead in the two ordinary actions. The elite clips lead with
// the opposite side. Preserve that asymmetry in gait, audio and footprints.
float Plant(const Clip& clip,Role role,unsigned leg) {
 const bool mirrored=role==Role::Wolf || role==Role::Boar;
 return float(clip.marks[leg^unsigned(mirrored)])/clip.End();
}
float Contact(const Performance& p,unsigned leg) {
 const auto mark=[&](Action a){return Plant(Get(p.role,a),p.role,leg);};
 float bound=mark(Action::Bound);
 if(p.role>=Role::Boar) {
   // Transverse gallop. The first hind hoof loads before the lead
   // forefoot comes up, leaving a single suspension after push-off.
   const bool heavy=p.role==Role::Matriarch;
   const bool lead=(leg%2==0)==heavy;
   bound=leg<2?(lead?0.f:(heavy?.806f:.823f)):
                (lead?(heavy?.398f:.370f):(heavy?.206f:.190f));
 }
 return CycleMix(CycleMix(mark(Action::Prowl),bound,Unit(p.bound)),mark(Action::Retreat),Unit(p.reverse));
}
struct Sample {XMVECTOR q,p;};
Sample Blend(Sample a,Sample b,float weight) {
 return {XMQuaternionSlerp(a.q,b.q,weight),XMVectorLerp(a.p,b.p,weight)};
}
Sample At(const Clip& clip,unsigned bone,float frame) {
 const float t=std::clamp(std::isfinite(frame)?frame:0.f,0.f,clip.End());
 const unsigned low=std::min(unsigned(t),clip.count-2);
 const clipcurve::Interval curve(low,clip.count-1,clip.stride>0,t-float(low));
 const auto read=[&](unsigned i)->const Joint& {return clip.keys[i*clip.bones+bone];};
 const auto &a=read(curve.previous),&b=read(low),&c=read(low+1),&d=read(curve.next);
 if(curve.t<=0)return {XMLoadFloat4(&b.rotation),XMLoadFloat3(&b.shift)};
 if(curve.t>=1)return {XMLoadFloat4(&c.rotation),XMLoadFloat3(&c.shift)};
 const auto pos=curve.Value(a.shift,b.shift,c.shift,d.shift);
 return {curve.Rotation(XMLoadFloat4(&a.rotation),XMLoadFloat4(&b.rotation),XMLoadFloat4(&c.rotation),XMLoadFloat4(&d.rotation)),
         XMLoadFloat3(&pos)};
}
}
std::string_view Embedded() {
 const auto module=GetModuleHandleW(nullptr);
 const auto res=FindResourceW(module,MAKEINTRESOURCEW(312),MAKEINTRESOURCEW(10));
 Require(res!=nullptr);
 const auto data=LockResource(LoadResource(module,res));Require(data!=nullptr);
 return {static_cast<const char*>(data),SizeofResource(module,res)};
}
Bank Decode(std::string_view bytes) {
 static_assert(sizeof(Joint)==7*sizeof(float));
 Reader r{bytes};Bank bank;
 Require(bytes.size()<=1024*1024 && r.Read<unsigned>()==0x31414d42 &&
   r.Read<unsigned>()==bank.size() && r.Read<unsigned>()==bank[0].size() && r.Read<unsigned>()==7);
 for(unsigned i=0;i<bank.size();++i)for(unsigned a=0;a<bank[i].size();++a) {
   Require(r.Read<unsigned>()==i && r.Read<unsigned>()==a);
   auto& clip=bank[i][a];clip.count=r.Read<unsigned>();clip.bones=r.Read<unsigned>();
   Require(clip.count>=8 && clip.count<=120 && clip.bones==(i<2?30u:6u));
   for(auto& marker:clip.marks){marker=r.Read<unsigned>();Require(marker<clip.count-1);}
   clip.stride=r.Read<float>();const auto& m=clip.marks;
   if(a<3)Require(clip.stride>.25f && clip.stride<4 && !m[0] && m[1] && m[2] && m[3] && m[2]!=m[3]);
   else Require(clip.stride==0 && m[0] && m[0]<m[1] && m[1]<m[2] && !m[3]);
   clip.keys.reserve(clip.count*clip.bones);
   for(unsigned j=0;j<clip.count*clip.bones;++j) {
     const auto k=r.Read<Joint>();const auto q=k.rotation;const auto p=k.shift;
     Require(std::abs(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w-1)<.0001f &&
       std::abs(p.x)<4 && std::abs(p.y)<4 && std::abs(p.z)<4);
     clip.keys.push_back(k);
   }
   if(a<3)Require(!std::memcmp(clip.keys.data(),clip.keys.data()+(clip.count-1)*clip.bones,clip.bones*sizeof(Joint)));
 }
 Require(r.bytes.empty());return bank;
}
const Clip& Get(Role role,Action a) {
 static const auto bank=Decode(Embedded());
 return bank.at(unsigned(role)).at(unsigned(a));
}
float Performance::StepPhase(unsigned leg) const {
 return Active() && leg<4?Wrap(cycle-Contact(*this,leg)):0.f;
}
float Performance::StanceFraction() const {
 const float run=Unit(bound),back=Unit(reverse);
 // A transverse gallop suspends the heavy body after the last
 // hind hoof springs away, before the trailing forefoot lands.
 const float stance=role>=Role::Boar?(role==Role::Matriarch?.224f:.215f):wolfBoundStance;
 return .58f-(.58f-stance)*run*(1-back);
}
bool Performance::Stance(unsigned leg) const {
 return Active() && leg<4 && StepPhase(leg)<StanceFraction();
}
void Apply(visual::BodyPalette& out,const Performance& p,float collapse) {
 using namespace DirectX;
 if(!p.Active())return;
 const auto& walk=Get(p.role,Action::Prowl);
 const auto& bound=Get(p.role,Action::Bound);
 const auto& back=Get(p.role,Action::Retreat);
 const float phase=Wrap(p.cycle);
 const float alive=1-Unit(collapse);
 const float moving=Unit(p.moving)*alive;
 const auto layer=[&](Sample current,const Layer& l,unsigned i,float scale) {
   if(!(l.weight>0) || l.action<Action::Maul || l.action>=Action::Count)return current;
   const auto& clip=Get(p.role,l.action);
   auto key=At(clip,i,l.frame);
   if(l.action==Action::Maul || l.action==Action::Snap) {
     // The drop just past the bite marker spans only two source frames.
     // Filter symmetrically in clip time so seeking or changing refresh
     // rate cannot add lag. Keep the loaded and resting keys intact.
     const bool boar=p.role>=Role::Boar;
     const float radius=clip.End()*(boar?.047f:.041f);
     const float distance=std::abs(l.frame-float(clip.marks[1]))/clip.End();
     const float w=Unit((.26f-distance)/.14f);
     if(w>0)key=Blend(key,Blend(At(clip,i,l.frame-radius),At(clip,i,l.frame+radius),.5f),
                      (boar?.64f:.54f)*w*w*(3-2*w));
   }
   return Blend(current,key,Unit(l.weight)*scale);
 };
 // Sample each limb at equal time relative to touchdown across clips.
 // The two forelegs are much closer together in a bound than in a walk.
 float phases[5][3]{};
 for(unsigned l=0;l<4;++l) {
   const float relative=phase-Contact(p,l);
   phases[l][0]=Wrap(relative+Plant(walk,p.role,l))*walk.End();
   phases[l][1]=Wrap(relative+Plant(bound,p.role,l))*bound.End();
   phases[l][2]=Wrap(relative+Plant(back,p.role,l))*back.End();
 }
 phases[4][0]=phase*walk.End();phases[4][1]=phase*bound.End();phases[4][2]=phase*back.End();
 for(unsigned i=0;i<walk.bones;++i) {
   const unsigned limb=walk.bones==6?(i<2?4u:((i-2)^1u)):
      i>=22?2+(i-22)/4:i>=9 && i<=18?(i-9)/5:4;
   const auto base=XMLoadFloat4x4(&out.joints[i]);
   Sample joint{XMQuaternionRotationMatrix(base),base.r[3]};
   if(moving>0) {
     auto step=At(walk,i,phases[limb][0]);
     if(p.bound>0)step=Blend(step,At(bound,i,phases[limb][1]),Unit(p.bound));
     if(p.reverse>0)step=Blend(step,At(back,i,phases[limb][2]),Unit(p.reverse));
     joint=Blend(joint,step,moving);
   }
   // A charging boar keeps galloping under the authored shoulder drive.
   // Suppressing the hooves with the upper-body clip makes it skate.
   const bool leg=limb<4;
   const float support=alive*(leg?1-moving*.97f:1.f);
   joint=layer(joint,p.attack,i,support);
   joint=layer(joint,p.reaction,i,support);
   const auto rotation=XMMatrixRotationQuaternion(joint.q);
   XMStoreFloat4x4(&out.joints[i],rotation*XMMatrixTranslationFromVector(joint.p));
   XMStoreFloat4x4(&out.normals[i],rotation);
 }
}
}
