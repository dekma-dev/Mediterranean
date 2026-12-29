#include "engine/ClassArt.h"
#include "engine/FemaleArt.h"
#include <Windows.h>
#include <algorithm>
#include <cstring>
#include <cmath>
#include <stdexcept>
namespace classart {
namespace {
void Check(bool value,const char* reason){if(!value)throw std::runtime_error(reason);}
struct Reader {
 std::string_view bytes;std::size_t offset=0;
 template<class T>T Get(){Check(sizeof(T)<=bytes.size()-offset,"Truncated class art");T value;std::memcpy(&value,bytes.data()+offset,sizeof(T));offset+=sizeof(T);return value;}
};
}
template<class Parts>
Parts ReadParts(std::string_view bytes,unsigned magic,std::size_t budget){
 Check(bytes.size()<=budget,"Class art byte budget exceeded");Reader r{bytes};
 Check(r.Get<unsigned>()==magic && r.Get<unsigned>()==1 && r.Get<unsigned>()==std::tuple_size_v<Parts> && r.Get<unsigned>()==2,"Invalid class art header");
 Parts result;std::size_t decodedBytes=0;
 for(auto& item:result)for(unsigned lod=0;lod<2;++lod){
  auto& g=item[lod];const unsigned vertices=r.Get<unsigned>(),indices=r.Get<unsigned>();
  Check(vertices>=3&&vertices<65536&&indices>=3&&indices<300000&&indices%3==0,"Invalid class art counts");
  Check(std::size_t(vertices)*sizeof(visual::Vertex)+std::size_t(indices)*4<=bytes.size()-r.offset,"Truncated class art mesh");
  g.vertices.reserve(vertices);g.indices.reserve(indices);
  std::vector<unsigned char> missingNormal(vertices);
  for(unsigned i=0;i<vertices;++i){
   const auto v=r.Get<visual::Vertex>();
   Check(std::isfinite(v.position.x)&&std::isfinite(v.position.y)&&std::isfinite(v.position.z)&&std::abs(v.position.x)<2&&std::abs(v.position.y)<3&&std::abs(v.position.z)<2,"Class art escaped attachment envelope");
   const float n=v.normal.x*v.normal.x+v.normal.y*v.normal.y+v.normal.z*v.normal.z;
   Check(std::isfinite(n)&&(n==0 || std::abs(n-1)<.001f),"Invalid class art normal");
   missingNormal[i]=n==0;
   for(float c:{v.color.x,v.color.y,v.color.z})Check(std::isfinite(c)&&c>=0&&c<=1,"Invalid class art color");
   Check(std::isfinite(v.color.w)&&v.color.w>=0&&v.color.w<unsigned(visual::Material::Count)&&std::floor(v.color.w)==v.color.w,"Invalid class art material");
   g.vertices.push_back(v);
  }
  for(unsigned i=0;i<indices;++i){const auto index=r.Get<unsigned>();Check(index<vertices,"Invalid class art index");g.indices.push_back(index);}
  // Oppositely wound faces can cancel Blender's shared vertex normal. Split
  // only these corners and reconstruct each face normal; retain all valid art.
  for(unsigned i=0;i<indices;i+=3){
   const auto ia=g.indices[i],ib=g.indices[i+1],ic=g.indices[i+2];
   if(!missingNormal[ia]&&!missingNormal[ib]&&!missingNormal[ic])continue;
   const auto a=g.vertices[ia].position,b=g.vertices[ib].position,c=g.vertices[ic].position;
   const DirectX::XMFLOAT3 u{b.x-a.x,b.y-a.y,b.z-a.z},v{c.x-a.x,c.y-a.y,c.z-a.z};
   DirectX::XMFLOAT3 normal{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
   const float length=std::sqrt(normal.x*normal.x+normal.y*normal.y+normal.z*normal.z);
   Check(std::isfinite(length)&&length>1e-10f,"Degenerate class art face has no normal");
   normal.x/=length;normal.y/=length;normal.z/=length;
   for(unsigned corner=0;corner<3;++corner){
    auto& index=g.indices[i+corner];if(!missingNormal[index])continue;
    if(missingNormal[index]==1){g.vertices[index].normal=normal;missingNormal[index]=2;}
    else {auto vertex=g.vertices[index];vertex.normal=normal;
     Check(g.vertices.size()<65535,"Repaired class art exceeded vertex budget");
     index=unsigned(g.vertices.size());g.vertices.push_back(vertex);
    }
   }
  }
  Check(std::find(missingNormal.begin(),missingNormal.end(),1)==missingNormal.end(),"Unused class art vertex has no normal");
  decodedBytes+=g.vertices.size()*sizeof(visual::Vertex)+g.indices.size()*4;
  Check(decodedBytes<=budget,"Repaired class art exceeded byte budget");
  if(lod)Check(indices<item[0].indices.size()*.65f,"Class art LOD did not reduce geometry");
 }
 Check(r.offset==bytes.size(),"Trailing class art data");return result;
}
Library Decode(std::string_view bytes){return ReadParts<Library>(bytes,0x3154494b,geometryByteBudget);}
CampaignLibrary DecodeCampaign(std::string_view bytes){return ReadParts<CampaignLibrary>(bytes,0x31504d43,24*1024*1024);}
CampaignLibrary LoadCampaign(){
  const auto module=GetModuleHandleW(nullptr);
  const auto resource=FindResourceW(module,MAKEINTRESOURCEW(313),MAKEINTRESOURCEW(10));
  Check(resource!=nullptr,"Missing campaign gear");
  const auto handle=LoadResource(module,resource);const auto data=handle?LockResource(handle):nullptr;
  Check(data!=nullptr,"Cannot read campaign gear");
  return DecodeCampaign({static_cast<const char*>(data),SizeofResource(module,resource)});
}
const visual::Geometry& CampaignMesh(visual::Mesh mesh){
 Check(visual::IsCampaignMesh(mesh),"Invalid campaign mesh");
 static const auto parts=LoadCampaign();
 const unsigned offset=unsigned(mesh)-unsigned(visual::Mesh::SaltBlade);
 return parts[offset/2][offset%2];
}
Library Load() {
 const auto module=GetModuleHandleW(nullptr);const auto resource=FindResourceW(module,MAKEINTRESOURCEW(305),MAKEINTRESOURCEW(10));
 Check(resource!=nullptr,"Missing Blender class art");const auto handle=LoadResource(module,resource);const auto data=handle?LockResource(handle):nullptr;
 Check(data!=nullptr,"Cannot read Blender class art");return Decode({static_cast<const char*>(data),SizeofResource(module,resource)});
}
const Library& Collection(){static const auto library=Load();return library;}
visual::Mesh Mesh(Part part,unsigned lod){return visual::Mesh(unsigned(visual::Mesh::OldWarriorChest)+unsigned(part)*2+std::min(lod,1u));}
GarmentWeights DecodeGarmentWeights(std::string_view bytes,const Library& meshes) {
 Check(bytes.size()<=weightByteBudget,"Garment weight budget exceeded");Reader r{bytes};
 Check(r.Get<unsigned>()==0x32545747 && r.Get<unsigned>()==2 && r.Get<unsigned>()==12 && r.Get<unsigned>()==2,"Invalid garment weight header");
 GarmentWeights result;
 std::array<bool,unsigned(Part::Count)> seen{};
 for(unsigned record=0;record<12;++record) {
  const unsigned part=r.Get<unsigned>();
  Check(part<unsigned(Part::Count) && visual::IsGarmentMesh(Mesh(Part(part))) && !seen[part],"Invalid or duplicate garment part");
  seen[part]=true;
  for(unsigned lod=0;lod<2;++lod) {
  const auto count=r.Get<unsigned>();
  Check(count==meshes[part][lod].vertices.size(),"Garment weight/mesh count mismatch");
  Check(std::size_t(count)*sizeof(visual::SkinInfluence)<=bytes.size()-r.offset,"Truncated garment weights");
  auto& weights=result[part][lod];weights.reserve(count);
  for(unsigned v=0;v<count;++v) {
   const auto influence=r.Get<visual::SkinInfluence>();const float values[]={influence.weights.x,influence.weights.y,influence.weights.z,influence.weights.w};float sum=0;
   for(unsigned k=0;k<4;++k) {
    Check(influence.bones[k]<visual::sourceBodyBones,"Invalid garment bone");
    if(part>=unsigned(Part::WarriorSkirt) && part<=unsigned(Part::MageSkirt))
     Check(influence.bones[k]==0 || (influence.bones[k]>=2 && influence.bones[k]<=5),"Invalid hem bone");
    Check(std::isfinite(values[k]) && values[k]>=0 && values[k]<=1,"Invalid garment influence");sum+=values[k];
   }
   Check(std::abs(sum-1)<.0001f,"Unnormalized garment weights");weights.push_back(influence);
  }
  }
 }
 Check(r.offset==bytes.size(),"Trailing garment weights");return result;
}
std::string_view GarmentWeightBytes() {
 const auto module=GetModuleHandleW(nullptr);const auto resource=FindResourceW(module,MAKEINTRESOURCEW(306),MAKEINTRESOURCEW(10));
 Check(resource!=nullptr,"Missing Blender garment weights");const auto handle=LoadResource(module,resource);const auto data=handle?LockResource(handle):nullptr;
 Check(data!=nullptr,"Cannot read garment weights");return {static_cast<const char*>(data),SizeofResource(module,resource)};
}
std::vector<visual::SkinInfluence> FitCampaignGarment(visual::Mesh kind,const visual::Geometry& shape) {
 using M=visual::Mesh;
 Check(visual::IsCampaignClothing(kind),"Invalid campaign clothing");
 std::vector<visual::SkinInfluence> result;
 const bool belt=kind>=M::CourierSash && kind<=M::WayfarerClaspSlimLow;
 result.reserve(shape.vertices.size());
 for(const auto& v:shape.vertices) {
   const float t=belt?0.f:std::clamp((v.position.y-.975f)/.19f,0.f,1.f);
   const float chest=t*t*(3-2*t);
   result.push_back({{0,1,0,0},{1-chest,chest,0,0}});
 }
 return result;
}
const std::vector<visual::SkinInfluence>& GarmentInfluences(visual::Mesh mesh) {
 if(visual::IsCampaignClothing(mesh)) {
  // Cloth bridges the turn between waist and ribcage. Keep belt fittings
  // on the pelvis and the upper breastplate on the chest, in both LODs.
  using M=visual::Mesh;
  static constexpr unsigned first=unsigned(M::EmberCoat);
  static const auto fits=[] {
   std::array<std::vector<visual::SkinInfluence>,unsigned(M::KeeperStoleLightLow)-first+1> result;
   for(unsigned part=0;part<result.size();++part) {
    const M kind=M(first+part);
    result[part]=FitCampaignGarment(kind,CampaignMesh(kind));
   }
   return result;
  }();
  return fits[unsigned(mesh)-first];
 }
 if(visual::IsFemaleGarmentMesh(mesh))return femaleart::Garment(mesh).influences;
 Check(visual::IsGarmentMesh(mesh),"Not a skinned garment mesh");
 static const auto weights=FitGarments(Collection());
 const unsigned index=unsigned(mesh)-unsigned(visual::Mesh::OldWarriorChest);return weights[index/2][index%2];
}
GarmentWeights FitGarments(const Library& parts) {
 auto result=DecodeGarmentWeights(GarmentWeightBytes(),parts);
  for(unsigned part=0;part<result.size();++part)for(unsigned lod=0;lod<2;++lod)
   for(std::size_t i=0;i<result[part][lod].size();++i) {
    const auto& vertex=parts[part][lod].vertices[i];
    const bool warriorChest=part==unsigned(Part::WarriorChest)||part==unsigned(Part::WarriorVeteranChest);
    // The plate and leather-faced brigandine keep their shape. The continuous
    // arming doublet underneath follows the same spine/clavicles as the body;
    // making every warrior vertex rigid pulled its neckline away from the skin.
    const bool flexibleCloth=vertex.color.w==float(visual::Material::ArmingCloth);
    // The case, standoffs, shafts and fletchings form a single chest
    // attachment above the waist. Do not bend them across the clavicle.
    const bool quiver=part==unsigned(Part::ScoutBelt) && vertex.position.y>1.f;
    result[part][lod][i]=visual::ArticulateTorso(vertex.position,result[part][lod][i],quiver || (warriorChest&&!flexibleCloth));
   }
 return result;
}
}
