#include "engine/CreatorArt.h"
#include <Windows.h>
#include <DirectXPackedVector.h>
#include <cstring>
#include <cmath>
#include <stdexcept>

namespace creator {
namespace {
void Require(bool ok){if(!ok)throw std::runtime_error("Invalid character creator archive");}
struct Reader {
  std::string_view bytes;std::size_t offset=0;
  template<class T>T Get(){Require(offset<=bytes.size() && sizeof(T)<=bytes.size()-offset);T v;std::memcpy(&v,bytes.data()+offset,sizeof(v));offset+=sizeof(v);return v;}
};
}
Archive Decode(std::string_view bytes) {
  Require(bytes.size()<80*1024*1024);Reader r{bytes};Archive result;result.bytes=bytes;
  Require(r.Get<unsigned>()==0x31524343 && r.Get<unsigned>()==1 && r.Get<unsigned>()==26);
  const auto morphVertices=r.Get<unsigned>();Require(morphVertices>0 && morphVertices<120000);
  unsigned heads=0;
  for(unsigned m=0;m<26;++m) {
    auto& mesh=result.meshes[m];mesh.vertices=r.Get<unsigned>();mesh.indices=r.Get<unsigned>();mesh.offset=r.offset;
    Require(mesh.vertices>=3 && mesh.vertices<250000 && mesh.indices>=3 && mesh.indices<=600000 && mesh.indices%3==0);
    Require(std::size_t(mesh.vertices)*sizeof(visual::Vertex)+std::size_t(mesh.indices)*4<=bytes.size()-r.offset);
    const bool head=m<3 || (m>=13 && m<16);
    for(unsigned i=0;i<mesh.vertices;++i) {
      const auto v=r.Get<visual::Vertex>();
      for(float p:{v.position.x,v.position.y,v.position.z})Require(std::isfinite(p)&&std::abs(p)<3);
      const float n=v.normal.x*v.normal.x+v.normal.y*v.normal.y+v.normal.z*v.normal.z;
      Require(std::isfinite(n) && std::abs(n-1)<.01f);
      for(float c:{v.color.x,v.color.y,v.color.z,v.color.w})Require(std::isfinite(c));
      if(head)Require(v.color.w==float(heads+i+1));
    }
    if(head)heads+=mesh.vertices;
    for(unsigned i=0;i<mesh.indices;++i)Require(r.Get<unsigned>()<mesh.vertices);
  }
  Require(heads==morphVertices && bytes.size()-r.offset==std::size_t(heads)*16*12);
  result.deltas=bytes.substr(r.offset);
  // Reject nonfinite packed values before an invalid shader address/deformation reaches the GPU.
  while(r.offset<bytes.size())Require(std::isfinite(DirectX::PackedVector::XMConvertHalfToFloat(r.Get<std::uint16_t>())));
  return result;
}
const Archive& Embedded() {
  static const auto archive=[] {
    const auto module=GetModuleHandleW(nullptr);const auto resource=FindResourceW(module,MAKEINTRESOURCEW(340),MAKEINTRESOURCEW(10));
    Require(resource!=nullptr);const auto handle=LoadResource(module,resource);Require(handle!=nullptr);
    const auto data=LockResource(handle);Require(data!=nullptr);
    return Decode({static_cast<const char*>(data),SizeofResource(module,resource)});
  }();return archive;
}
visual::Geometry Geometry(unsigned index) {
  const auto& archive=Embedded();Require(index<archive.meshes.size());const auto& m=archive.meshes[index];visual::Geometry g;
  g.vertices.resize(m.vertices);g.indices.resize(m.indices);
  std::memcpy(g.vertices.data(),archive.bytes.data()+m.offset,m.vertices*sizeof(visual::Vertex));
  std::memcpy(g.indices.data(),archive.bytes.data()+m.offset+m.vertices*sizeof(visual::Vertex),m.indices*4);return g;
}
visual::Mesh Hair(bool female,unsigned style) {
  Require(style<4);return visual::Mesh(unsigned(visual::Mesh::CreatorHair0)+(female?8:0)+style*2);
}
}
