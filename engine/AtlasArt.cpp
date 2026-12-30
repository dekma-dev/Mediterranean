#include "engine/AtlasArt.h"
#include <Windows.h>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace atlas {
namespace {
struct Packed {
  DirectX::XMFLOAT3 position;
  std::int16_t normal[3];
  std::uint16_t material;
  std::uint8_t color[4],joints[4],weights[4];
};
static_assert(sizeof(Packed)==32);
void Check(bool ok,const char* message) {if(!ok)throw std::runtime_error(message);}
struct Reader {
  std::string_view bytes;
  template<class T> T Get() {
    Check(bytes.size()>=sizeof(T),"Truncated VI mesh");
    T value;std::memcpy(&value,bytes.data(),sizeof(T));bytes.remove_prefix(sizeof(T));return value;
  }
};
}
Library Decode(std::string_view bytes) {
  Reader r{bytes};
  Check(r.Get<unsigned>()==0x31304956,"Invalid VI signature");
  const auto version=r.Get<unsigned>();
  Check(bytes.size()<(version==2?112u:48u)*1024*1024,"VI archive exceeds budget");
  Check((version==1 || version==2) &&
        r.Get<unsigned>()==models && r.Get<unsigned>()==lods,"Incompatible VI archive");
  Library result;
  for(unsigned i=0;i<result.size();++i) {
    auto& body=result[i];auto& mesh=body.mesh;
    Check(r.Get<unsigned>()==i,"Invalid VI record order");
    const auto nv=r.Get<unsigned>(),ni=r.Get<unsigned>();
    const bool close=version==2 && i>=firstEnemy-first && i<helmet-first && i%lods==0;
    Check(nv>=3 && nv<=(close?180000u:65535u) &&
          ni>=3 && ni%3==0 && ni<=(close?900000u:180000u),"Invalid VI mesh size");
    Check(nv*sizeof(Packed)+ni*sizeof(std::uint16_t)<=r.bytes.size(),"Truncated VI geometry");
    if(i%lods)Check(ni<result[i-1].mesh.indices.size()/2,"Invalid VI reduced mesh");
    const bool garment=i<pieces*lods;
    const auto asset=garment?authored::Asset::Count:Base(Frontier(i/lods-pieces));
    // Fittings on the spear/axe follow the rigid grip socket beside the
    // original ten deform channels. Clothing cannot use that socket.
    const bool armed=asset==authored::Asset::Skeleton || asset==authored::Asset::Orc;
    const unsigned bones=asset==authored::Asset::Wolf?30u:visual::sourceBodyBones+unsigned(armed);
    mesh.vertices.reserve(nv);body.influences.reserve(nv);mesh.indices.reserve(ni);
    for(unsigned j=0;j<nv;++j) {
      const auto v=r.Get<Packed>();const auto& p=v.position;
      Check(std::abs(p.x)<2 && std::abs(p.y)<3 && std::abs(p.z)<2,"Invalid VI coordinates");
      const DirectX::XMFLOAT3 n{v.normal[0]/32767.f,v.normal[1]/32767.f,v.normal[2]/32767.f};
      Check(std::abs(n.x*n.x+n.y*n.y+n.z*n.z-1)<.001f && v.material<unsigned(visual::Material::Count),"Invalid VI surface");
      mesh.vertices.push_back({p,n,{v.color[0]/255.f,v.color[1]/255.f,v.color[2]/255.f,float(v.material)}});
      visual::SkinInfluence skin;unsigned sum=0;
      for(unsigned k=0;k<4;++k) {
        Check(v.joints[k]<bones,"VI joint outside actor rig");
        skin.bones[k]=v.joints[k];sum+=v.weights[k];
      }
      Check(sum==255,"Invalid VI weights");
      skin.weights={v.weights[0]/255.f,v.weights[1]/255.f,v.weights[2]/255.f,v.weights[3]/255.f};
      if(garment) {
        const bool plate=i/lods/unsigned(Piece::Count)%unsigned(Cut::Count)==unsigned(Cut::Warrior)
          && i/lods%unsigned(Piece::Count)==unsigned(Piece::Tunic);
        skin=visual::ArticulateTorso(p,skin,plate);
      }
      body.influences.push_back(skin);
    }
    // Large close-ups use contiguous pages of triangles. Indices on disk
    // stay 16-bit. Rebase once here for a single draw and skin palette.
    for(unsigned remaining=ni;remaining;) {
      const unsigned base=nv>65535?r.Get<unsigned>():0;
      const unsigned count=nv>65535?r.Get<unsigned>():ni;
      Check(base<nv && count && count%3==0 && count<=remaining,"Invalid VI index page");
      for(unsigned j=0;j<count;++j) {
        const auto index=base+r.Get<std::uint16_t>();Check(index<nv,"VI index outside mesh");
        if(j%3)Check(mesh.vertices[index].color.w==mesh.vertices[mesh.indices.back()].color.w,"Mixed VI triangle materials");
        mesh.indices.push_back(index);
      }
      remaining-=count;
    }
  }
  Check(r.bytes.empty(),"Trailing VI archive data");return result;
}
std::string_view EmbeddedBytes() {
  const auto module=GetModuleHandleW(nullptr);
  const auto id=FindResourceW(module,MAKEINTRESOURCEW(311),RT_RCDATA);
  Check(id!=nullptr,"Missing VI archive");
  const auto handle=LoadResource(module,id);
  const auto data=handle?LockResource(handle):nullptr;
  Check(data!=nullptr,"Cannot read VI archive");
  return {static_cast<const char*>(data),SizeofResource(module,id)};
}
}
