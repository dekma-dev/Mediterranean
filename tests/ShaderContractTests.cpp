#include "engine/SceneShader.h"
#include "engine/BlendWeights.h"
#include "tools/ShaderContract.h"
#include <set>
#include <iostream>
#include <cstring>

namespace {
void Check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
std::vector<std::string> Compile(const std::string& source,const char* entry,
                                 std::set<std::string>* coverage=nullptr) {
  Microsoft::WRL::ComPtr<ID3DBlob> code,errors;
  const auto hr=D3DCompile(source.data(),source.size(),"ContractRegression",nullptr,nullptr,entry,
    entry[0]=='V'?"vs_5_0":"ps_5_0",D3DCOMPILE_ENABLE_STRICTNESS,0,&code,&errors);
  if(FAILED(hr))throw std::runtime_error(errors?static_cast<const char*>(errors->GetBufferPointer()):"D3DCompile failed");
  auto buffers=shader_contract::Validate(code->GetBufferPointer(),code->GetBufferSize(),entry);
  if(!coverage)return buffers;
  Microsoft::WRL::ComPtr<ID3D11ShaderReflection> reflection;
  Check(SUCCEEDED(D3DReflect(code->GetBufferPointer(),code->GetBufferSize(),IID_PPV_ARGS(&reflection))),"Coverage reflection");
  D3D11_SHADER_DESC description{};reflection->GetDesc(&description);
  for(unsigned i=0;i<description.BoundResources;++i){D3D11_SHADER_INPUT_BIND_DESC binding{};reflection->GetResourceBindingDesc(i,&binding);if(binding.Type!=D3D_SIT_CBUFFER)coverage->insert(binding.Name);}
  return buffers;
}
void Reject(const char* entry,const char* before,const char* after,const char* detail) {
  std::string source=sceneShader;const auto at=source.find(before);Check(at!=std::string::npos,"Missing shader mutation target");
  source.replace(at,std::strlen(before),after);
  bool rejected=false;
  try{Compile(source,entry);}catch(const std::runtime_error& e){rejected=std::string(e.what()).find(detail)!=std::string::npos;}
  Check(rejected,"Shader ABI regression was not rejected with the expected diagnostic");
}
void RejectSnippet(const char* source,const char* diagnostic){
  bool rejected=false;try{Compile(source,"PSMain");}catch(const std::runtime_error& e){rejected=std::string(e.what()).find(diagnostic)!=std::string::npos;}
  Check(rejected,"Synthetic resource contract violation was not caught");
}
}
int main()try {
  visual::SkinInfluence source{{0,7,31,255},{.5f,.25f,.1875f,.0625f}};
  shader::JointStream packed{};
  visual::BlendWeights table;
  const auto first=table.Intern(source.weights);
  Check(packed.Pack(source,first) && packed.bones[0]==0 && packed.bones[1]==7 &&
        packed.bones[2]==31 && packed.bones[3]==255 &&
        packed.weightIndex==first && !std::memcmp(&source.weights,&table.Rows()[first],sizeof(source.weights)),
        "Joint stream lost an index or modified blend weights");
  source.bones[2]=256;
  Check(!packed.Pack(source,first),"Joint stream silently truncated an oversized index");
  const auto other=table.Intern({1,0,0,0});
  Check(first!=other && other==table.Intern({1,0,0,0}) && first==table.Intern(source.weights),
        "Shared blend weights were not reused");
  const auto signedZero=table.Intern({1,-0.f,0,0});
  Check(signedZero!=other,"Bitwise-distinct weights merged");
  // More tuples than cache slots force collisions. Check every row after
  // all evictions and reallocations, including addresses above 65535.
  std::vector<std::uint32_t> refs;
  for(unsigned i=1;i<=131072;++i) {
    const float t=i/262144.f;
    refs.push_back(table.Intern({t,1-t,0,0}));
  }
  for(unsigned i=0;i<refs.size();++i) {
    const float t=(i+1)/262144.f;
    const DirectX::XMFLOAT4 expected{t,1-t,0,0};
    Check(refs[i]<table.Rows().size() && !std::memcmp(&expected,&table.Rows()[refs[i]],sizeof(expected)),
          "Blend weight cache collision corrupted a previous vertex");
  }
  source.bones[2]=31;
  Check(refs.back()>65535 && packed.Pack(source,refs.back()) && packed.weightIndex==refs.back(),
        "Blend weight row index was truncated");
  Reject("PSHud","fontAtlas : register(t2)","fontAtlas : register(t31)","fontAtlas: resource register");
  Reject("PSHud","fontSampler : register(s2)","fontSampler : register(s3)","fontSampler: resource register");
  Check(Compile(sceneShader,"VSMain").empty() && Compile(sceneShader,"PSHud").empty(),
        "HUD must not depend on world or lighting constants");
  std::set<std::string> buffers,resourceCoverage;
  for(const char* entry:{"VSMain","PSHud","PSMain","PSGround","PSScenery","VSWorld","VSRigid","VSRigidShadow","VSShadow","VSHairShadow","PSHairShadow","VSBody","VSBodyShadow","VSHand","VSHandShadow","VSSky","PSSky","PSCloudLight","VSEffect","PSEffect","VSGlow","PSGlowSource","PSGlowHorizontal","PSGlowVertical","PSGlowComposite","PSPressure"})
    for(auto& name:Compile(sceneShader,entry,&resourceCoverage))buffers.insert(name);
  Check(buffers.size()==shader_contract::Layouts().size(),"Some GPU upload layouts were never reflected");
  Check(resourceCoverage.size()==shader_contract::Resources().size(),"Some texture/sampler/structured resources were never reflected");
  Reject("VSRigidShadow","float4 color; float4 eyeAndHud;","float4 eyeAndHud; float4 color;","Scene.color");
  Reject("VSRigidShadow","matrix wvp;","row_major matrix wvp;","Scene.wvp");
  Reject("VSRigidShadow","shadowVP[2]","shadowVP[3]","CPU buffer size");
  Reject("VSRigidShadow","Scene : register(b0)","Scene : register(b1)","register mismatch");
  Reject("PSEffect","float4 rightRadius; float4 upRadius;","float4 upRadius; float4 rightRadius;","rightRadius");
  Reject("PSEffect","spellVolumes[24]","spellVolumes[25]","CPU buffer size");
  Reject("PSPressure","float4 radiiAge;float4 axisStyle;","float4 axisStyle;float4 radiiAge;","radiiAge");
  Reject("VSBody","StructuredBuffer<float4> bodyRows","Buffer<float4> bodyRows","bodyRows: resource kind");
  Reject("VSMain","float3 n : NORMAL;","float3 n : TANGENT;","missing CPU vertex semantic");
  Reject("VSMain","float4 tint : COLOR;","float4 tint : COLOR1;","missing CPU vertex semantic");
  Reject("VSBody","uint4 bones : BLENDINDICES;","int4 bones : BLENDINDICES;","vertex component type");
  Reject("VSBody","uint weightIndex : BLENDWEIGHT;","int weightIndex : BLENDWEIGHT;","vertex component type");
  Reject("VSHand","blendWeights : register(t25)","blendWeights : register(t28)","blendWeights: resource register");
  RejectSnippet("StructuredBuffer<float2> bodyRows : register(t9); float4 PSMain() : SV_TARGET { return float4(bodyRows[0],0,1); }","structured element stride");
  RejectSnippet("Texture2D<float4> alien : register(t31); float4 PSMain() : SV_TARGET { return alien.Load(int3(0,0,0)); }","unregistered resource");
  RejectSnippet("Texture2DArray<float> shadowMap : register(t1); SamplerComparisonState fontSampler : register(s2); float4 PSMain() : SV_TARGET {return float4(shadowMap.SampleCmpLevelZero(fontSampler,float3(.5,.5,0),.5),0,0,1);}","sampler comparison mode");
  RejectSnippet("Texture2D<uint4> mapArtwork : register(t3); float4 PSMain() : SV_TARGET {return float4(mapArtwork.Load(int3(0,0,0)));}","texture return type");
  RejectSnippet("StructuredBuffer<uint4> creatorDeltas : register(t21); float4 PSMain() : SV_TARGET { return float4(creatorDeltas[0]); }","structured element stride");
  std::cout<<"PASS: shader stages, constant buffers, blend weight table, vertex signatures, structured stride and negative ABI mutations\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
