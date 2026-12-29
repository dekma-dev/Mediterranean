#include "engine/FemaleArt.h"
#include "engine/ClassArt.h"
#include <Windows.h>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace femaleart {
namespace {
void Check(bool ok,const char* reason) { if(!ok)throw std::runtime_error(reason); }
struct Reader {
 std::string_view bytes;std::size_t offset=0;
 template<class T>T Get() {
  Check(sizeof(T)<=bytes.size()-offset,"Truncated female wardrobe");
  T result;std::memcpy(&result,bytes.data()+offset,sizeof(T));offset+=sizeof(T);return result;
 }
};
}
Library Decode(std::string_view bytes) {
 Check(bytes.size()<=40*1024*1024,"Female wardrobe exceeds byte budget");Reader r{bytes};
 Check(r.Get<unsigned>()==0x314b4746 && r.Get<unsigned>()==1 &&
  r.Get<unsigned>()==garmentCount && r.Get<unsigned>()==2,"Invalid female wardrobe header");
 Library result;
 for(unsigned part=0;part<garmentCount;++part) {
  Check(r.Get<unsigned>()==parts[part],"Unexpected female garment order");
  for(unsigned lod=0;lod<2;++lod) {
   auto& body=result[part][lod];auto& g=body.mesh;
   const auto nv=r.Get<unsigned>(),ni=r.Get<unsigned>();
   Check(nv>=3 && nv<65536 && ni>=3 && ni<300000 && ni%3==0,"Invalid female garment counts");
   Check(std::size_t(nv)*(sizeof(visual::Vertex)+sizeof(visual::SkinInfluence))+std::size_t(ni)*4<=bytes.size()-r.offset,"Truncated female garment");
   if(lod)Check(ni<result[part][0].mesh.indices.size()*.65,"Female garment LOD did not reduce geometry");
   g.vertices.reserve(nv);g.indices.reserve(ni);body.influences.reserve(nv);
   for(unsigned i=0;i<nv;++i) {
    const auto v=r.Get<visual::Vertex>();
    Check(std::isfinite(v.position.x)&&std::isfinite(v.position.y)&&std::isfinite(v.position.z)&&
     std::abs(v.position.x)<2 && std::abs(v.position.y)<3 && std::abs(v.position.z)<2,"Female garment escaped attachment envelope");
    const float n=v.normal.x*v.normal.x+v.normal.y*v.normal.y+v.normal.z*v.normal.z;
    Check(std::isfinite(n)&&std::abs(n-1)<.002f,"Invalid female garment normal");
    for(float c:{v.color.x,v.color.y,v.color.z})Check(std::isfinite(c)&&c>=0&&c<=1,"Invalid female garment color");
    Check(std::isfinite(v.color.w)&&v.color.w>=0&&v.color.w<unsigned(visual::Material::Count)&&std::floor(v.color.w)==v.color.w,"Invalid female garment material");
    g.vertices.push_back(v);
   }
   for(unsigned i=0;i<nv;++i) {
    auto skin=r.Get<visual::SkinInfluence>();float sum=0;const float w[]={skin.weights.x,skin.weights.y,skin.weights.z,skin.weights.w};
    for(unsigned k=0;k<4;++k) {
     Check(skin.bones[k]<visual::sourceBodyBones && std::isfinite(w[k]) && w[k]>=0 && w[k]<=1,"Invalid female garment influence");sum+=w[k];
     if(parts[part]>=21 && parts[part]<=23)Check(skin.bones[k]==0 || (skin.bones[k]>=2 && skin.bones[k]<=5),"Invalid female hem bone");
    }
    Check(std::abs(sum-1)<.0001f,"Unnormalized female garment weights");body.influences.push_back(skin);
   }
   for(unsigned i=0;i<ni;++i) {const auto index=r.Get<unsigned>();Check(index<nv,"Invalid female garment index");g.indices.push_back(index);}
  }
 }
 Check(r.offset==bytes.size(),"Trailing female wardrobe data");return result;
}
std::string_view EmbeddedBytes() {
 const auto module=GetModuleHandleW(nullptr);
 const auto resource=FindResourceW(module,MAKEINTRESOURCEW(308),MAKEINTRESOURCEW(10));
 Check(resource!=nullptr,"Missing fitted female wardrobe");
 const auto handle=LoadResource(module,resource);const auto data=handle?LockResource(handle):nullptr;
 Check(data!=nullptr,"Cannot read fitted female wardrobe");return {static_cast<const char*>(data),SizeofResource(module,resource)};
}
Library Load() {
  auto result=Decode(EmbeddedBytes());
  for(unsigned part=0;part<garmentCount;++part)for(auto& lod:result[part])for(std::size_t i=0;i<lod.influences.size();++i) {
   const auto& v=lod.mesh.vertices[i];const bool rigid=part<2 && v.color.w!=float(visual::Material::ArmingCloth);
   const bool quiver=parts[part]==unsigned(classart::Part::ScoutBelt) && v.position.y>1.f;
   lod.influences[i]=visual::ArticulateTorso(v.position,lod.influences[i],rigid || quiver);
  }
  return result;
}
const Library& Collection() {
 static const auto library=Load();
 return library;
}
visual::Mesh GarmentMesh(visual::Mesh original) {
 if(visual::IsFemaleGarmentMesh(original))return original;
 if(original<visual::Mesh::OldWarriorChest || original>visual::Mesh::OldMageCuffLow)return original;
 const unsigned index=unsigned(original)-unsigned(visual::Mesh::OldWarriorChest);
 for(unsigned p=0;p<garmentCount;++p)if(parts[p]==index/2)return visual::Mesh(unsigned(visual::Mesh::FemaleWarriorChest)+p*2+index%2);
 return original;
}
const visual::BodyGeometry& Garment(visual::Mesh mesh) {
 Check(visual::IsFemaleGarmentMesh(mesh),"Not a female garment mesh");
 const unsigned index=unsigned(mesh)-unsigned(visual::Mesh::FemaleWarriorChest);return Collection()[index/2][index%2];
}
}
