#pragma once
#include "engine/Skinning.h"
#include "engine/StaticScene.h"
#include <d3d11.h>
#include <vector>
#include <cstddef>
#include <type_traits>

namespace shader {
namespace texture {
inline constexpr unsigned materials=0,shadows=1,font=2,map=3,terrain=4,frame=5,hall=6,icons=7,cloud=8,body=9,
  surfaceColor=10,surfaceNormal=11,classSpells=12,combatSpells=13,effects=14,depth=15,glow=16,priestSpells=17,
  pressure=18,surfaceColorSmall=19,surfaceNormalSmall=20,creatorDeltas=21,creatorColor=22,creatorNormal=23,creatorExpression=24,
  blendWeights=25,count=26;
}
namespace sampler {inline constexpr unsigned surface=0,shadow=1,font=2;}
enum class VertexStream { Basic,Instance,Skinned,Generated };
// The input assembler expands four unsigned bytes into the shader's uint4.
// Keep bones directly in the vertex stream. Matrix loads can start in
// parallel with the lookup of the original full-precision weight tuple.
struct JointStream {
  std::array<std::uint8_t,4> bones;
  std::uint32_t weightIndex;
  bool Pack(const visual::SkinInfluence& source,std::uint32_t index) {
    for(unsigned i=0;i<4;++i) {
      if(source.bones[i]>255)return false;
      bones[i]=static_cast<std::uint8_t>(source.bones[i]);
    }
    weightIndex=index;
    return true;
  }
};
static_assert(sizeof(JointStream)==8 && offsetof(JointStream,weightIndex)==4 && visual::paletteBones<=256);
inline std::vector<D3D11_INPUT_ELEMENT_DESC> InputElements(VertexStream stream) {
  if(stream==VertexStream::Generated)return {};
  using V=visual::Vertex;using I=visual::SceneInstance;using S=JointStream;
  std::vector<D3D11_INPUT_ELEMENT_DESC> result={
    {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,UINT(offsetof(V,position)),D3D11_INPUT_PER_VERTEX_DATA,0},
    {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,UINT(offsetof(V,normal)),D3D11_INPUT_PER_VERTEX_DATA,0},
    {"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,UINT(offsetof(V,color)),D3D11_INPUT_PER_VERTEX_DATA,0}};
  if(stream==VertexStream::Basic)return result;
  for(UINT i=0;i<4;++i)result.push_back({"WORLD",i,DXGI_FORMAT_R32G32B32A32_FLOAT,1,UINT(offsetof(I,world))+i*16,D3D11_INPUT_PER_INSTANCE_DATA,1});
  for(UINT i=0;i<4;++i)result.push_back({"INORMAL",i,DXGI_FORMAT_R32G32B32A32_FLOAT,1,UINT(offsetof(I,normal))+i*16,D3D11_INPUT_PER_INSTANCE_DATA,1});
  result.push_back({"PAINT",0,DXGI_FORMAT_R32G32B32A32_FLOAT,1,UINT(offsetof(I,color)),D3D11_INPUT_PER_INSTANCE_DATA,1});
  result.push_back({"SURFACE",0,DXGI_FORMAT_R32G32B32A32_FLOAT,1,UINT(offsetof(I,surface)),D3D11_INPUT_PER_INSTANCE_DATA,1});
  if(stream==VertexStream::Skinned){
    result.push_back({"BLENDINDICES",0,DXGI_FORMAT_R8G8B8A8_UINT,2,UINT(offsetof(S,bones)),D3D11_INPUT_PER_VERTEX_DATA,0});
    result.push_back({"BLENDWEIGHT",0,DXGI_FORMAT_R32_UINT,2,UINT(offsetof(S,weightIndex)),D3D11_INPUT_PER_VERTEX_DATA,0});
  }
  return result;
}
static_assert(std::is_standard_layout_v<visual::Vertex> && std::is_standard_layout_v<visual::SceneInstance> && std::is_standard_layout_v<visual::SkinInfluence>);
}
