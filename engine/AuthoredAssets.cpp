#include "engine/AuthoredAssets.h"
#include "engine/FrontierRig.h"
#include "engine/WolfAnimation.h"
#include "engine/BeastMotion.h"
#include "engine/QuadrupedRig.h"
#include "engine/CreatureRig.h"
#include <Windows.h>
#include <cmath>
#include <cstring>
#include <stdexcept>
namespace authored {
visual::SkinInfluence Influence(Asset asset,DirectX::XMFLOAT3 p) {
 if(asset==Asset::Wolf)return wolf::Influence(p);
 // Smooth spatial envelopes also work on the decimated meshes. The archive
 // remains an editable static source; these are presentation rigs, not gameplay.
 unsigned bone=0;float weight=0;
 if(asset==Asset::Wolf || asset==Asset::Boar) {
  if(p.y<.8f) {bone=2+(p.x>0?1u:0u)+(p.z<0?2u:0u);weight=std::clamp((.85f-p.y)/.3f,0.f,1.f);}
  else if(p.z>.45f) {bone=1;weight=std::clamp((p.z-.45f)/.35f,0.f,1.f);}
 } else {
  const float width=asset==Asset::Orc?1.22f:1.f;
  if(p.y<.95f && std::abs(p.x)<.4f*width) {
   bone=p.x<0?2:4;weight=std::clamp((.99f-p.y)/.18f,0.f,1.f);
  } else if(std::abs(p.x)>.32f*width) {
   bone=p.x<0?6:8;weight=std::clamp((std::abs(p.x)/width-.32f)/.15f,0.f,1.f);
  } else {bone=1;weight=std::clamp((p.y-.95f)/.4f,0.f,1.f);}
 }
 // A rooting boar's muzzle lies below its shoulders. Blend the head field
 // over the existing weights continuously, including the jaw/neck boundary.
 if(asset==Asset::Boar) {
  const auto smooth=[](float v){v=std::clamp(v,0.f,1.f);return v*v*(3-2*v);};
  const float head=smooth((p.z-.55f)/.35f)*smooth((p.y-.40f)/.25f);
  return {{1,bone,0,0},{head,(1-head)*weight,(1-head)*(1-weight),0}};
 }
 if(bone==2||bone==4||bone==6||bone==8) {
  const bool leg=bone<6;
  const float child=leg?std::clamp((.69f-p.y)/.19f,0.f,1.f):std::clamp((1.49f-p.y)/.23f,0.f,1.f);
  return {{bone,bone+1,0,0},{weight*(1-child),weight*child,1-weight,0}};
 }
 return {{bone,0,0,0},{weight,1-weight,0,0}};
}
visual::BodyPalette Pose(Asset asset,float time,float gait,float attack,float travel,Gesture gesture) {
 if(asset==Asset::Wolf) {
  auto result=wolf::Pose(time,gait,gesture.beast.Active()?0.f:travel);ApplyBeastCombat(result,asset,attack,gesture);
  quadruped::Apply(result,asset,gesture);
  articulation::WolfElbows(result);
  ApplyBeastCollapse(result,asset,gesture);return result;
 }
 using namespace DirectX;
 visual::BodyPalette palette{};
 const auto finite=[](float v) {return std::isfinite(v)?v:0.f;};
 time=finite(time);gait=finite(gait);attack=std::clamp(finite(attack),-1.f,1.f);travel=std::clamp(finite(travel),0.f,1.f);
 const float breath=std::sin(time*1.8f)*.012f,step=std::sin(gait)*.38f*travel;
 const bool beast=asset==Asset::Wolf||asset==Asset::Boar;
 const float collapse=beast?0.f:std::clamp(finite(gesture.collapse),0.f,1.f);
 const auto fallRotation=XMMatrixRotationX(collapse*DirectX::XM_PIDIV2);
 // At rest the model's forward-most point becomes its lowest point.
 const float floorHeight=collapse>0?Metadata()[unsigned(asset)*lodCount].bounds.maximum.z:0.f;
 const auto fall=fallRotation*XMMatrixTranslation(0,std::max(0.f,floorHeight)*collapse*collapse+.025f*collapse,0);
 const auto bounded=[&](float v,float limit) {return std::clamp(finite(v),-limit,limit);};
 const auto torsoRotation=XMMatrixRotationRollPitchYaw(bounded(gesture.pitch,.3f),bounded(gesture.yaw,.4f),bounded(gesture.roll,.25f));
 const auto torso=XMMatrixTranslation(0,-.96f,0)*torsoRotation*
   XMMatrixTranslation(0,.96f+bounded(gesture.hip,.08f),0);
 for(unsigned i=0;i<visual::bodyBones;++i) {
  XMFLOAT3 pivot{};float angle=0;
  if(beast) {
   if(i==1) {pivot={0,1,.45f};angle=breath*2;}
   if(i>=2&&i<=5 && !gesture.beast.Active()) {pivot={(i%2? .26f:-.26f),.8f,i<4?.5f:-.5f};angle=step*((i==2||i==5)?1.f:-1.f);}
  } else {
   if(i==1) {pivot={0,.96f,0};angle=breath;}
   if(i==2||i==4) {pivot={i==2?-.2f:.2f,.96f,0};angle=i==2?step:-step;}
   if(i==6||i==8) {pivot={(i==6?-.4f:.4f)*(asset==Asset::Orc?1.22f:1.f),1.69f,0};angle=(i==6?-step:step)*.55f+breath+(i==8?-attack*.9f:0);}
  }
  float open=0;
  if(!beast && (i==6 || i==8)) {
   angle-=bounded(i==6?gesture.leftLift:gesture.rightLift,1.05f);
   open=bounded(i==6?gesture.leftOpen:gesture.rightOpen,.5f)*(i==6?-1.f:1.f);
  }
  auto rotation=XMMatrixRotationX(angle)*XMMatrixRotationZ(open);
  auto transform=XMMatrixTranslation(-pivot.x,-pivot.y,-pivot.z)*rotation*XMMatrixTranslation(pivot.x,pivot.y,pivot.z);
  // Shoulder transforms inherit torso rotation, keeping arm roots attached.
  if(!beast && (i==1 || i==6 || i==8)) {transform*=torso;rotation*=torsoRotation;}
  if(collapse>0) {transform*=fall;rotation*=fallRotation;}
  XMStoreFloat4x4(&palette.joints[i],transform);
  XMStoreFloat4x4(&palette.normals[i],rotation);
 }
 if(!beast) {
  // Distal joints inherit their parent, then articulate about the bind elbow
  // or knee. Previously their vertices followed only the straight upper limb.
  for(unsigned child:{3u,5u,7u,9u}) {
   const unsigned parent=child-1;const bool leg=child<6;
   const float side=(child==3||child==7)?-1.f:1.f;
   const XMFLOAT3 pivot=leg?XMFLOAT3{side*.20f,.57f,0}:XMFLOAT3{side*.47f*(asset==Asset::Orc?1.22f:1.f),1.43f,0};
   const float phase=std::sin(gait)*(side<0?1.f:-1.f);
   const float bend=leg?-.85f*std::max(0.f,phase)*travel:
     -.22f*travel*std::abs(phase)-(child==9?.65f*std::abs(attack):.12f*std::abs(attack));
   const auto local=XMMatrixTranslation(-pivot.x,-pivot.y,-pivot.z)*XMMatrixRotationX(bend)*XMMatrixTranslation(pivot.x,pivot.y,pivot.z);
   XMStoreFloat4x4(&palette.joints[child],local*XMLoadFloat4x4(&palette.joints[parent]));
   XMStoreFloat4x4(&palette.normals[child],XMMatrixRotationX(bend)*XMLoadFloat4x4(&palette.normals[parent]));
  }
 }
 if(gesture.frontier.weight<1)polearm::Articulate(palette,asset,attack,gesture,torsoRotation*fallRotation);
 frontierRig::Apply(palette,asset,gesture,breath,fall,fallRotation);
 if(asset==Asset::Boar) {
   ApplyBeastCombat(palette,asset,attack,gesture);
   quadruped::Apply(palette,asset,gesture);
   articulation::BoarLegs(palette,gesture);
   ApplyBeastCollapse(palette,asset,gesture);
 } else if(asset==Asset::Orc || asset==Asset::Skeleton || asset==Asset::Revenant) {
   articulation::Feet(palette,gesture);
   articulation::Mantle(palette,gesture);
   if(asset==Asset::Revenant)articulation::Sword(palette,gesture);
 }
 return palette;
}
static_assert(unsigned(visual::Material::Count)==22,"Update authored shader material sentinel with material layers");
static_assert(sizeof(visual::Vertex)==40,"Authored archive stores ten float32 values per vertex");
namespace {
void Require(bool condition,const char* message) {if(!condition) throw std::runtime_error(message);}
class Reader {
public:
  explicit Reader(std::string_view source):bytes(source) {}
  template<class T> T Read() {
    Require(sizeof(T)<=bytes.size()-offset,"Truncated authored asset archive");
    T value;std::memcpy(&value,bytes.data()+offset,sizeof(T));offset+=sizeof(T);return value;
  }
  std::size_t Remaining() const {return bytes.size()-offset;}
  std::size_t Position() const {return offset;}
  void Skip(std::size_t count) {Require(count<=Remaining(),"Truncated authored mesh data");offset+=count;}
private:
  std::string_view bytes;std::size_t offset=0;
};
bool Finite(DirectX::XMFLOAT3 v) {return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
}
Catalog Inspect(std::string_view bytes) {
  Require(bytes.size()<=archiveBudget,"Authored asset archive exceeds 80 MiB");Reader read(bytes);
  Require(read.Read<std::uint32_t>()==0x3141444d,"Invalid authored asset signature");
  Require(read.Read<std::uint32_t>()==1,"Unsupported authored asset version");
  Require(read.Read<std::uint32_t>()==assetCount && read.Read<std::uint32_t>()==lodCount,"Unexpected authored asset/LOD count");
  Catalog result;
  for(unsigned i=0;i<result.size();++i) {
    auto& entry=result[i];
    entry.offset=read.Position();
    const auto vertices=read.Read<std::uint32_t>(),indices=read.Read<std::uint32_t>();
    const bool highDetail=(i%lodCount)==0;
    const auto indexBudget=i==unsigned(Asset::Oak)*lodCount?300000u:
      i==unsigned(Asset::Wolf)*lodCount||i==unsigned(Asset::Boar)*lodCount?240000u:highDetail?180000u:60000u;
    Require(vertices>0&&vertices<=(highDetail?180000u:65536u)&&indices>=3&&indices<=indexBudget&&indices%3==0,"Authored mesh exceeds vertex/triangle budget");
    entry.bounds.minimum=read.Read<DirectX::XMFLOAT3>();entry.bounds.maximum=read.Read<DirectX::XMFLOAT3>();
    const auto low=entry.bounds.minimum,high=entry.bounds.maximum;
    Require(Finite(low)&&Finite(high)&&low.x<=high.x&&low.y<=high.y&&low.z<=high.z,"Invalid authored mesh bounds");
    Require(std::size_t(vertices)*sizeof(visual::Vertex)+std::size_t(indices)*4<=read.Remaining(),"Truncated authored mesh data");
    entry.vertices=vertices;entry.indices=indices;
    read.Skip(std::size_t(vertices)*sizeof(visual::Vertex)+std::size_t(indices)*4);
    entry.bytes=read.Position()-entry.offset;
    if(i%lodCount)Require(indices<result[i-1].indices,"Authored LOD does not reduce geometry");
  }
  Require(read.Remaining()==0,"Trailing authored asset data");return result;
}
namespace {
Mesh ReadMesh(std::string_view bytes) {
    Reader read(bytes);Mesh entry;
    const auto vertices=read.Read<std::uint32_t>(),indices=read.Read<std::uint32_t>();
    entry.bounds.minimum=read.Read<DirectX::XMFLOAT3>();entry.bounds.maximum=read.Read<DirectX::XMFLOAT3>();
    const auto low=entry.bounds.minimum,high=entry.bounds.maximum;
    auto& g=entry.geometry;g.vertices.reserve(vertices);g.indices.reserve(indices);
    for(unsigned i=0;i<vertices;++i) {
      auto v=read.Read<visual::Vertex>();Require(Finite(v.position)&&Finite(v.normal),"Non-finite authored vertex");
      const auto p=v.position;const float n=v.normal.x*v.normal.x+v.normal.y*v.normal.y+v.normal.z*v.normal.z;
      Require(std::abs(p.x)<=32&&std::abs(p.y)<=32&&std::abs(p.z)<=32&&std::abs(n-1)<.005f,"Invalid authored position/normal");
      Require(p.x>=low.x-.00001f&&p.x<=high.x+.00001f&&p.y>=low.y-.00001f&&p.y<=high.y+.00001f&&p.z>=low.z-.00001f&&p.z<=high.z+.00001f,"Authored bounds exclude a vertex");
      const auto c=v.color;
      Require(std::isfinite(c.x)&&std::isfinite(c.y)&&std::isfinite(c.z)&&std::isfinite(c.w)&&c.x>=0&&c.x<=1&&c.y>=0&&c.y<=1&&c.z>=0&&c.z<=1&&c.w>=0&&c.w<unsigned(visual::Material::Count)&&std::floor(c.w)==c.w,"Invalid authored color/material");
      g.vertices.push_back(v);
    }
    for(unsigned i=0;i<indices;++i) {const auto index=read.Read<std::uint32_t>();Require(index<vertices,"Authored index out of range");g.indices.push_back(index);}
    for(unsigned i=0;i<indices;i+=3) {
      const auto& a=g.vertices[g.indices[i]];const auto& b=g.vertices[g.indices[i+1]];const auto& c=g.vertices[g.indices[i+2]];
      Require(a.color.w==b.color.w&&b.color.w==c.color.w,"Authored triangle crosses material boundary");
      using namespace DirectX;
      const auto cross=XMVector3Cross(XMLoadFloat3(&b.position)-XMLoadFloat3(&a.position),XMLoadFloat3(&c.position)-XMLoadFloat3(&a.position));
      Require(XMVectorGetX(XMVector3LengthSq(cross))>1e-18f,"Degenerate authored triangle");
      Require(XMVectorGetX(XMVector3Dot(cross,XMLoadFloat3(&a.normal)+XMLoadFloat3(&b.normal)+XMLoadFloat3(&c.normal)))>0,"Authored normals oppose winding");
    }
    Require(read.Remaining()==0,"Trailing authored mesh data");return entry;
}
}
Library Decode(std::string_view bytes) {
  const auto catalog=Inspect(bytes);Library result;
  for(unsigned i=0;i<result.size();++i)result[i]=ReadMesh(bytes.substr(catalog[i].offset,catalog[i].bytes));
  return result;
}
std::string_view EmbeddedBytes() {
  const auto module=GetModuleHandleW(nullptr);const auto resource=FindResourceW(module,MAKEINTRESOURCEW(301),RT_RCDATA);
  Require(resource!=nullptr,"Missing embedded Blender collection");
  const auto handle=LoadResource(module,resource);const auto data=handle?LockResource(handle):nullptr;
  Require(data!=nullptr,"Cannot load embedded Blender collection");
  return {static_cast<const char*>(data),SizeofResource(module,resource)};
}
const Library& Collection() {static const auto data=Decode(EmbeddedBytes());return data;}
const Catalog& Metadata() {static const auto catalog=Inspect(EmbeddedBytes());return catalog;}
Mesh DecodeMesh(Asset asset,unsigned lod) {
  Require(unsigned(asset)<assetCount && lod<lodCount,"Invalid authored mesh selection");
  const auto& entry=Metadata()[unsigned(asset)*lodCount+lod];
  return ReadMesh(EmbeddedBytes().substr(entry.offset,entry.bytes));
}
const char* Name(Asset asset) {
  static constexpr const char* names[]={"Dawnwarden","Moonweaver","Ironjaw","Oathless","Ash sentry","Frostfang","Thornback","Elder oak","Highland pine","Blighted elder","Hearth cottage","Moon inn","Border watch",
    "Coopered supply barrel","Braced merchant crate","Ironbound travel chest","Oak handcart","Masoned village well","Carpenter bench","Forged amber lantern","Charcoal iron brazier","Smith anvil and stump","Split seasoned firewood","Tied grain sacks","Carved waypost","Split-rail fence","Straw practice dummy","Woodland fern","Hazel undergrowth","Hollow storm stump","Memorial stone","Provision stall","Iron-strapped storehouse","Veteran training hall"};
  static_assert(std::size(names)==assetCount);
  return unsigned(asset)<assetCount?names[unsigned(asset)]:"Unknown asset";
}
unsigned SelectLod(float projectedHeight) {return projectedHeight>=210?0:projectedHeight>=85?1:2;}
}
