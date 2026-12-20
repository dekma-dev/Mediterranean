#include "engine/HeroMotion.h"
#include "engine/ClipCurve.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace hero {
using namespace DirectX;
namespace {
void Check(bool value){if(!value)throw std::runtime_error("Invalid hero motion atlas");}
struct Reader {
  std::string_view input;
  template<class T> T Read() {
    Check(input.size()>=sizeof(T));
    T result;std::memcpy(&result,input.data(),sizeof(T));input.remove_prefix(sizeof(T));return result;
  }
};
XMFLOAT3 Mix(const XMFLOAT3& a,const XMFLOAT3& b,float t) {
  XMFLOAT3 result;XMStoreFloat3(&result,XMVectorLerp(XMLoadFloat3(&a),XMLoadFloat3(&b),t));return result;
}
}
Bank Decode(std::string_view bytes) {
  static constexpr unsigned channels=51;
  static_assert(sizeof(Pose)==channels*sizeof(float));
  Reader r{bytes};
  Check(bytes.size()<1024*1024 && r.Read<unsigned>()==0x35414d48 && r.Read<unsigned>()==4 &&
        r.Read<unsigned>()==unsigned(Action::Count) && r.Read<unsigned>()==channels);
  Bank result;
  const auto readKey=[&r]() {
    const auto p=r.Read<Pose>();
    std::array<float,channels> values;std::memcpy(values.data(),&p,sizeof(p));
    for(float v:values)Check(std::isfinite(v)&&std::abs(v)<3.21f);
    Check(std::abs(XMVectorGetX(XMVector4LengthSq(XMLoadFloat4(&p.weapon)))-1)<.001f);
    Check(std::abs(XMVectorGetX(XMVector4LengthSq(XMLoadFloat4(&p.guard)))-1)<.001f);
    Check(p.nock>=.05f && p.nock<=.75f);
    for(const auto& d:p.drape)Check(XMVectorGetX(XMVector3LengthSq(XMLoadFloat3(&d)))<.36f);
    for(auto& a:p.side)Check(std::abs(XMVectorGetX(XMVector3LengthSq(XMLoadFloat3(&a.elbow)))-1)<.001f);
    const auto& face=p.expression;
    Check(face.x>=0 && face.x<=1.001f && face.y>=0 && face.y<=1.001f && std::abs(face.z)<=1.001f);
    return p;
  };
  for(unsigned s=0;s<result.styles.size();++s)for(unsigned i=0;i<result.styles[s].size();++i) {
    Check(r.Read<unsigned>()==s && r.Read<unsigned>()==i);
    auto& clip=result.styles[s][i];
    const unsigned n=r.Read<unsigned>(),loop=r.Read<unsigned>();
    Check(n>=4 && n<=150 && loop==unsigned(i<unsigned(Action::Jump)));
    clip.loop=loop!=0;
    for(auto& m:clip.marks){m=r.Read<unsigned>();Check(m<n-1);}
    const auto& m=clip.marks;
    if(!loop)Check(m[0]>0 && m[0]<m[1] && m[1]<m[2]);
    else if(i)Check(m[0]+m[1]==(n-1)/2 && std::min(m[0],m[1])==0);
    clip.keys.reserve(n);
    for(unsigned f=0;f<n;++f) {
      const auto p=readKey();
      clip.keys.push_back(p);
    }
    if(loop)Check(std::memcmp(&clip.keys.front(),&clip.keys.back(),sizeof(Pose))==0);
  }
  auto& pair=result.clash;
  const unsigned count=r.Read<unsigned>();
  Check(count>=9 && count<=300);
  unsigned previous=0;
  for(auto& mark:pair.marks) {
    mark=r.Read<unsigned>();
    Check(mark>previous && mark<count-1);
    previous=mark;
  }
  pair.hero.keys.reserve(count);
  pair.opponent.reserve(count);
  for(unsigned i=0;i<count;++i) {
    pair.hero.keys.push_back(readKey());
    const auto response=r.Read<Clash::Response>();
    for(float v:response)Check(std::isfinite(v) && std::abs(v)<2.5f);
    pair.opponent.push_back(response);
  }
  Check(r.input.empty());return result;
}
std::string_view Embedded() {
  const auto module=GetModuleHandleW(nullptr);
  const auto res=FindResourceW(module,MAKEINTRESOURCEW(309),MAKEINTRESOURCEW(10));
  Check(res!=nullptr);
  const auto handle=LoadResource(module,res);Check(handle!=nullptr);
  auto data=static_cast<const char*>(LockResource(handle));Check(data!=nullptr);
  return {data,SizeofResource(module,res)};
}
static const Bank& Library() {
  static const Bank library=Decode(Embedded());
  return library;
}
const Clip& Get(int style,Action action) {
  return Library().styles.at(style).at(unsigned(action));
}
const Clash& Pair(){return Library().clash;}
Clash::Response Clash::Descend(float frame)const {
  const float f=std::isfinite(frame)?std::clamp(frame,0.f,hero.Frames()):0.f;
  const auto i=std::min(unsigned(f),unsigned(opponent.size()-2));
  Response result{};
  for(unsigned j=0;j<result.size();++j)
    result[j]=opponent[i][j]+(opponent[i+1][j]-opponent[i][j])*(f-i);
  return result;
}
Pose Blend(const Pose& a,const Pose& b,float t) {
  if(t<=0)return a;
  if(t>=1)return b;
  Pose p{};
  p.shift=Mix(a.shift,b.shift,t);p.pelvis=Mix(a.pelvis,b.pelvis,t);
  p.chest=Mix(a.chest,b.chest,t);p.head=Mix(a.head,b.head,t);
  for(unsigned i=0;i<2;++i) {
    p.side[i].reach=Mix(a.side[i].reach,b.side[i].reach,t);
    p.side[i].elbow=Mix(a.side[i].elbow,b.side[i].elbow,t);
    p.side[i].foot=Mix(a.side[i].foot,b.side[i].foot,t);
  }
  XMStoreFloat4(&p.weapon,XMQuaternionNormalize(XMQuaternionSlerp(XMLoadFloat4(&a.weapon),XMLoadFloat4(&b.weapon),t)));
  for(unsigned i=0;i<p.drape.size();++i)p.drape[i]=Mix(a.drape[i],b.drape[i],t);
  XMStoreFloat4(&p.guard,XMQuaternionNormalize(XMQuaternionSlerp(XMLoadFloat4(&a.guard),XMLoadFloat4(&b.guard),t)));
  p.nock=a.nock+(b.nock-a.nock)*t;
  p.expression=Mix(a.expression,b.expression,t);
  return p;
}
Pose Clip::At(float phase)const {
  if(!std::isfinite(phase))phase=0;
  const float f=(loop?phase-std::floor(phase):std::clamp(phase,0.f,1.f))*Frames();
  const unsigned i=std::min(unsigned(f),unsigned(keys.size()-2));
  const clipcurve::Interval curve(i,unsigned(keys.size()-1),loop,f-i);
  const auto &a=keys[curve.previous],&b=keys[i],&c=keys[i+1],&d=keys[curve.next];
  if(curve.t<=0)return b;
  if(curve.t>=1)return c;
  Pose p{};
  p.shift=curve.Value(a.shift,b.shift,c.shift,d.shift);
  p.pelvis=curve.Value(a.pelvis,b.pelvis,c.pelvis,d.pelvis);
  p.chest=curve.Value(a.chest,b.chest,c.chest,d.chest);
  p.head=curve.Value(a.head,b.head,c.head,d.head);
  for(unsigned j=0;j<2;++j) {
    const auto &w=a.side[j],&x=b.side[j],&y=c.side[j],&z=d.side[j];
    p.side[j]={curve.Value(w.reach,x.reach,y.reach,z.reach),curve.Axis(w.elbow,x.elbow,y.elbow,z.elbow),
               curve.Value(w.foot,x.foot,y.foot,z.foot)};
  }
  p.weapon=curve.Rotation(a.weapon,b.weapon,c.weapon,d.weapon);
  p.guard=curve.Rotation(a.guard,b.guard,c.guard,d.guard);
  for(unsigned j=0;j<p.drape.size();++j)p.drape[j]=curve.Value(a.drape[j],b.drape[j],c.drape[j],d.drape[j]);
  p.nock=curve.Value(a.nock,b.nock,c.nock,d.nock);
  p.expression=curve.Value(a.expression,b.expression,c.expression,d.expression);
  return p;
}
}
