#include "game/Localization.h"
#include "engine/Utf8.h"
#include "engine/Renderer.h"
#include "engine/GraphicsDevicePolicy.h"
#include "engine/Polearm.h"
#include "engine/CreatureRig.h"
#include "engine/WolfMouth.h"
#include "engine/FrontierDetail.h"
#include "engine/Sole.h"
#include "engine/FemaleArt.h"
#include "engine/CreatorArt.h"
#include "game/Appearance.h"
#include "engine/ClassArt.h"
#include "engine/MeshUpload.h"
#include "engine/MailLinks.h"
#include "game/WorldMap.h"
#include "SceneBytecode.generated.h"
#include "engine/Shadow.h"
#include "engine/ShadowCoverage.h"
#include "engine/InstanceTransform.h"
#include "engine/SurfaceStorage.h"
#include "engine/SurfaceOrder.h"
#include "engine/Canopy.h"
#include "engine/ShaderInterface.h"
#include "engine/BlendWeights.h"
#include <chrono>
#include <memory>
#include <cmath>
#include <d3d11sdklayers.h>
#include <dxgi1_4.h>
#include <cstring>
#include <sstream>
#include <vector>
#include <wincodec.h>
#include <algorithm>
using namespace DirectX;
using Microsoft::WRL::ComPtr;
namespace {
// DeformCloth also animates the fabric canopy and the handcart wheels.
// Neither may share the rigid depth cache or the rigid vertex shaders.
bool RigidSurface(const XMFLOAT4& tag) {
 return tag.w==0 && tag.z!=-20 && tag.z!=-30;
}
// Blender exports the joinery as separate hard-edged faces. Mark the long
// rails at upload, before nonuniform house scaling can change their aspect.
void MarkRails(visual::Geometry& mesh) {
 for(std::size_t j=0;j<mesh.indices.size();j+=3) {
   auto& a=mesh.vertices[mesh.indices[j]];
   if(a.color.w!=float(visual::Material::Wood))continue;
   auto& b=mesh.vertices[mesh.indices[j+1]];
   auto& c=mesh.vertices[mesh.indices[j+2]];
   const auto p=XMLoadFloat3(&a.position),q=XMLoadFloat3(&b.position),r=XMLoadFloat3(&c.position);
   XMFLOAT3 size;
   XMStoreFloat3(&size,XMVectorMax(p,XMVectorMax(q,r))-XMVectorMin(p,XMVectorMin(q,r)));
   if(std::max(size.x,size.z)>std::max(.07f,size.y*1.45f)) {
     for(auto* vertex:{&a,&b,&c})vertex->color.x=-std::abs(vertex->color.x);
   }
 }
}
// Coats and shoulder pelts use pairs of vertices along each lock. Reserve
// the fractional bits of the GPU material word for strip coordinates. Neither
// the RGB dye nor the serialized material IDs and bone weights are changed.
void MapLocks(visual::Geometry& mesh,unsigned lod,std::vector<visual::SkinInfluence>* mantle=nullptr,
              atlas::Frontier actor=atlas::Frontier::Count) {
 const bool wolf=actor>=atlas::Frontier::Wolf && actor<atlas::Frontier::Boar;
 const bool animal=actor>=atlas::Frontier::Wolf && actor<atlas::Frontier::Count;
 const unsigned rows=lod?3:4,stride=rows*2;
 // A yoke also contains lining and metalwork. Only the final run of
 // paired, tapered strips is a pelt. Leave ordinary triangles alone.
 std::size_t first=mantle?mesh.vertices.size():0;
 while(first && mesh.vertices[first-1].color.w==float(visual::Material::Fur))--first;
 const auto count=mesh.vertices.size()-first,indices=count/stride*(stride-2)*3;
 if(!count || count%stride || indices>mesh.indices.size() || (!mantle && indices!=mesh.indices.size()))return;
 const auto start=mesh.indices.size()-indices;
 for(std::size_t j=0;j<indices;++j) {
   const auto id=mesh.indices[start+j];
   if(id<first || (id-first)/stride!=j/(3*(stride-2)))return;
 }
 if(animal)atlas::detail::LayCoat(mesh,first,rows,!wolf);
 for(unsigned j=0;j<count;++j) {
   auto& dye=mesh.vertices[first+j].color;
   if(dye.w!=float(visual::Material::Fur))continue;
   // A lock follows the clavicle at its root, even when its tip extends
   // onto the other side of a skin-weight boundary during a sword cut.
   if(mantle)(*mantle)[first+j]=(*mantle)[first+j-j%stride];
   const unsigned row=(j%stride)/2,seed=1+(j/stride)%63;
   const unsigned code=seed*16+(j%2)*8+row*6/(rows-1);
   dye.w+=code/1024.f;
   if(animal) {
     // Use the same pixel coverage filter as the near fibres. Each distant
     // tuft is one broad strip. Thin its edges and tips in strip space so
     // the guard hairs do not turn into solid white needles at the switch.
     // Four-row guides also render alone between the close fibre
     // cutoff and the actual mesh LOD transition. Comb replaces this
     // field with each individual fibre width for the close pass.
     const unsigned fill=lod?(row==0?219u:row==1?178u:97u):
                               (row==0?212u:row==1?172u:row==2?125u:74u);
     dye.w+=fill/524288.f;
   }
 }
}
}
// Only queried by explicit reports, outside measured frames. The two DXGI
// segment groups are not interchangeable with process working set or the
// amount of dedicated memory printed on the adapter.
std::string Renderer::MemoryDiagnostics() const {
 ComPtr<IDXGIDevice> dxgi;
 ComPtr<IDXGIAdapter> adapter;
 ComPtr<IDXGIAdapter3> budgets;
 if(!device_ || FAILED(device_.As(&dxgi)) || FAILED(dxgi->GetAdapter(&adapter)) ||
    FAILED(adapter.As(&budgets)))return "DXGI memory budgets unavailable\n";
 std::ostringstream out;
 const auto sample=[&](DXGI_MEMORY_SEGMENT_GROUP group,const char* name) {
  DXGI_QUERY_VIDEO_MEMORY_INFO info{};
  out<<"DXGI "<<name<<" usage / budget MiB: ";
  if(SUCCEEDED(budgets->QueryVideoMemoryInfo(0,group,&info)))
    out<<info.CurrentUsage/1048576.0<<" / "<<info.Budget/1048576.0;
  else out<<"unavailable";
  out<<'\n';
 };
 sample(DXGI_MEMORY_SEGMENT_GROUP_LOCAL,"local");
 sample(DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL,"non-local");
 return out.str();
}
std::string Renderer::AdapterDiagnostics() const {
 ComPtr<IDXGIDevice> dxgi; ComPtr<IDXGIAdapter> adapter; DXGI_ADAPTER_DESC desc{};
 if(!device_ || FAILED(device_.As(&dxgi)) || FAILED(dxgi->GetAdapter(&adapter)) || FAILED(adapter->GetDesc(&desc)))
  return "Adapter: unavailable\n";
 char name[512]{};
 WideCharToMultiByte(CP_UTF8,0,desc.Description,-1,name,sizeof(name),nullptr,nullptr);
 std::ostringstream report;
 report<<"Adapter: "<<name<<"\nVendor / device ID: "<<desc.VendorId<<" / "<<desc.DeviceId
       <<"\nD3D11 internal threading optimizations: "
       <<((device_->GetCreationFlags()&D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS)?"restricted":"driver default")
       <<"\nDedicated video memory bytes: "<<desc.DedicatedVideoMemory;
 LARGE_INTEGER version{};
 if(SUCCEEDED(adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice),&version)))
  report<<"\nDriver version: "<<HIWORD(version.HighPart)<<'.'<<LOWORD(version.HighPart)<<'.'
        <<HIWORD(version.LowPart)<<'.'<<LOWORD(version.LowPart);
 else report<<"\nDriver version: unavailable";
 DXGI_SWAP_CHAIN_DESC presentation{};
 if(swapChain_ && SUCCEEDED(swapChain_->GetDesc(&presentation)))
  report<<"\nPresentation: "<<(presentation.SwapEffect==DXGI_SWAP_EFFECT_FLIP_DISCARD?"flip discard":"blit discard")
        <<" / "<<presentation.BufferCount<<" buffers";
 ComPtr<IDXGIOutput> output;
 DXGI_OUTPUT_DESC display{};
 DEVMODEW mode{};mode.dmSize=sizeof(mode);
 if(swapChain_ && SUCCEEDED(swapChain_->GetContainingOutput(&output)) &&
    SUCCEEDED(output->GetDesc(&display)) && EnumDisplaySettingsW(display.DeviceName,ENUM_CURRENT_SETTINGS,&mode)
    && mode.dmDisplayFrequency>1)
  report<<"\nDesktop refresh Hz (integer): "<<mode.dmDisplayFrequency;
 else report<<"\nDesktop refresh Hz: unavailable";
 report<<"\nShared system memory capacity MiB: "<<desc.SharedSystemMemory/1048576.0;
 const auto elements=[](ID3D11Buffer* buffer,UINT stride) {
   D3D11_BUFFER_DESC info{};
   if(buffer)buffer->GetDesc(&info);
   return info.ByteWidth/stride;
 };
 report<<"\nMesh upload counts (vertices / skin weights / 16-bit indices / 32-bit indices): "
       <<elements(vertices_.Get(),sizeof(visual::Vertex))<<" / "<<elements(skinWeights_.Get(),sizeof(shader::JointStream))
       <<" / "<<elements(smallIndices_.Get(),sizeof(std::uint16_t))<<" / "<<elements(indices_.Get(),sizeof(std::uint32_t));
 std::size_t rebased=0;
 for(const auto& page:indexPages_)rebased+=page.count;
 report<<"\nMesh index pages / rebased indices / extra vertex bytes / net bytes saved: "
       <<indexPages_.size()<<" / "<<rebased<<" / "<<indexBoundaryBytes_<<" / "<<(std::int64_t(2*rebased)-std::int64_t(indexBoundaryBytes_));
 report<<"\nGeometry preparation (including texture overlap) / buffer upload ms: "<<meshPackMs_<<" / "<<meshUploadMs_;
 if(blendWeightView_) {
   D3D11_SHADER_RESOURCE_VIEW_DESC table{};
   blendWeightView_->GetDesc(&table);
   const auto count=elements(skinWeights_.Get(),sizeof(shader::JointStream));
   report<<"\nSkin weight table rows / stream and table bytes: "<<table.Buffer.NumElements<<" / "
         <<count*sizeof(shader::JointStream)+table.Buffer.NumElements*sizeof(XMFLOAT4);
 }
 report<<"\nD3D feature level: "<<unsigned(device_->GetFeatureLevel())
       <<"\nTexture preparation: "<<textureLoadingStats_.prepared<<" prepared / "<<textureLoadingStats_.delivered<<" delivered"
       <<"\nTextures uploaded during geometry preparation: "<<overlappedTextures_
       <<"\nTexture staging peak bytes / packets: "<<textureLoadingStats_.peakBytes<<" / "<<textureLoadingStats_.peakPackets
       <<"\nTexture decode / producer wait / consumer wait seconds: "<<textureLoadingStats_.decodeSeconds<<" / "
       <<textureLoadingStats_.producerWaitSeconds<<" / "<<textureLoadingStats_.consumerWaitSeconds<<'\n';
 return report.str()+MemoryDiagnostics();
}
namespace {
using Vertex = visual::Vertex;
using Constants=shader::Scene;
}
bool Renderer::Check(HRESULT result, const wchar_t* operation) {
 if (SUCCEEDED(result)) return true;
 frameFailed_=true;
 // Preserve the first failure; subsequent aborts must not hide its origin.
 if(FAILED(failureCode_)) return false;
 failureCode_=result;
 removedReason_=device_?device_->GetDeviceRemovedReason():S_OK;
 std::wostringstream s; s << operation << L" failed (0x" << std::hex << static_cast<unsigned long>(result) << L").";
 if(FAILED(removedReason_)) s << L" Device removal reason: 0x" << static_cast<unsigned long>(removedReason_) << L".";
 error_ = s.str(); OutputDebugStringW(error_.c_str()); return false;
}
Renderer::~Renderer() {
 // Unbind context-held references and submit pending work before draining
 // completion events. All old swap-chain references die before replacement.
 if(context_) {
  gpuTimer_.End(context_.Get());
  bindings_.Clear();
  context_->ClearState(); context_->Flush();
 }
 gpuQueue_.Reset();
 // A flip chain has exclusive ownership of its HWND. Drain deferred releases
 // before a recovering renderer tries to reuse the same window.
 target_.Reset();
 swapChain_.Reset();
 if(context_)context_->Flush();
}
bool Renderer::Initialize(HWND window, int width, int height,const visual::BodyGeometry* previewBody,const std::function<bool()>& keepLoading,bool driverDefault) {
 if(device_ || FAILED(failureCode_)) return Check(E_UNEXPECTED,L"Initialize renderer twice");
 if(!IsWindow(window) || width<=0 || height<=0 || width>D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION || height>D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)
  return Check(E_INVALIDARG,L"Initialize renderer dimensions/window");
 if(previewBody) {
  try {
   visual::ValidateBodyGeometry(*previewBody);
   for(const auto& v:previewBody->mesh.vertices) previewBodyRadius_=std::max(previewBodyRadius_,std::sqrt(v.position.x*v.position.x+v.position.y*v.position.y+v.position.z*v.position.z));
  }
  catch(const std::exception&) {error_=L"Invalid imported body preview geometry.";return false;}
 }
 loadingThread_=GetCurrentThreadId();
 if(!ContinueLoading(keepLoading))return false;
 // Local ownership joins/cancels the CPU worker on EVERY exit. A replacement
 // renderer cannot receive a packet from an earlier device generation.
 resources::TexturePreparation preparation;
 struct LoadingStats {
  Renderer& renderer;resources::TexturePreparation& preparation;
  ~LoadingStats(){preparation.Stop();renderer.textureLoadingStats_=preparation.Stats();}
 } loadingStats{*this,preparation};
 DXGI_SWAP_CHAIN_DESC d{};
 d.BufferCount=2; d.BufferDesc.Width=width; d.BufferDesc.Height=height;
 d.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM; d.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
 d.OutputWindow=window; d.SampleDesc.Count=1; d.Windowed=TRUE; d.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
 // Inspect the default adapter without forcing a particular GPU on laptops.
 // Failure to read the descriptor retains normal D3D11 scheduling.
 UINT workerFlags=0;
 if(!driverDefault) {
  ComPtr<IDXGIFactory1> factory;
  ComPtr<IDXGIAdapter1> adapter;
  DXGI_ADAPTER_DESC1 description{};
  if(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf()))) &&
     SUCCEEDED(factory->EnumAdapters1(0,adapter.GetAddressOf())) &&
     SUCCEEDED(adapter->GetDesc1(&description)))
    workerFlags=graphics::WorkerFlags(description.VendorId,driverDefault);
 }
#ifdef _DEBUG
 constexpr bool debug=true;
#else
 constexpr bool debug=false;
#endif
 const D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_0}; D3D_FEATURE_LEVEL actual{};
 const auto create=[&](UINT flags) {
  swapChain_.Reset(); context_.Reset(); device_.Reset();
  return D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,
    flags,levels,1,D3D11_SDK_VERSION,&d,swapChain_.GetAddressOf(),device_.GetAddressOf(),&actual,context_.GetAddressOf());
 };
 HRESULT hr=graphics::TryGraphicsDevice(workerFlags,debug,create);
 if(FAILED(hr)) {
  // Older DXGI versions and incompatible window surfaces need blit presentation.
  d.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
  hr=graphics::TryGraphicsDevice(workerFlags,debug,create);
 }
 if (!Check(hr,L"Create DirectX 11 device")) return false;
 if(!Check(bindings_.Attach(context_.Get()),L"Attach graphics resource bindings"))return false;
 // Windows 8+ event completion is optional on older DXGI implementations.
 // A missing event path retains normal driver scheduling, not a busy loop.
 gpuQueue_.Initialize(device_.Get());
 ComPtr<IDXGIFactory> factory;
 if (SUCCEEDED(swapChain_->GetParent(IID_PPV_ARGS(factory.GetAddressOf()))))
  factory->MakeWindowAssociation(window,DXGI_MWA_NO_ALT_ENTER);
 if (!CreateTargets(width,height) || !CreatePipeline(previewBody,preparation,keepLoading) || !CreateCreatorResources()) return false;
 if(!ContinueLoading(keepLoading))return false;
 SetCamera({0,3,-6},{0,1,0});
 ready_=true;
 return true;
}
bool Renderer::CreateTargets(int width, int height) {
 // Publish one complete size-dependent set, never partially replaced views.
 ComPtr<ID3D11RenderTargetView> target;
 ComPtr<ID3D11DepthStencilView> depth,effectDepth;
 ComPtr<ID3D11ShaderResourceView> effectResource;
 ComPtr<ID3D11Texture2D> back;
 if (!Check(swapChain_->GetBuffer(0,IID_PPV_ARGS(back.GetAddressOf())),L"Get back buffer")) return false;
 if (!Check(device_->CreateRenderTargetView(back.Get(),nullptr,target.GetAddressOf()),L"Create render target")) return false;
 D3D11_TEXTURE2D_DESC d{}; d.Width=width; d.Height=height; d.MipLevels=1; d.ArraySize=1;
 d.Format=DXGI_FORMAT_R24G8_TYPELESS; d.SampleDesc.Count=1; d.BindFlags=D3D11_BIND_DEPTH_STENCIL|D3D11_BIND_SHADER_RESOURCE;
 ComPtr<ID3D11Texture2D> texture;
 if (!Check(device_->CreateTexture2D(&d,nullptr,texture.GetAddressOf()),L"Create depth texture")) return false;
 D3D11_DEPTH_STENCIL_VIEW_DESC depthDesc{};depthDesc.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;depthDesc.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
 if (!Check(device_->CreateDepthStencilView(texture.Get(),&depthDesc,depth.GetAddressOf()),L"Create depth view")) return false;
 depthDesc.Flags=D3D11_DSV_READ_ONLY_DEPTH|D3D11_DSV_READ_ONLY_STENCIL;
 if (!Check(device_->CreateDepthStencilView(texture.Get(),&depthDesc,effectDepth.GetAddressOf()),L"Create depth view")) return false;
 D3D11_SHADER_RESOURCE_VIEW_DESC view{};view.Format=DXGI_FORMAT_R24_UNORM_X8_TYPELESS;view.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;view.Texture2D.MipLevels=1;
 if (!Check(device_->CreateShaderResourceView(texture.Get(),&view,effectResource.GetAddressOf()),L"Create depth view")) return false;
 target_=std::move(target); depth_=std::move(depth); effectDepthView_=std::move(effectDepth); effectDepthResource_=std::move(effectResource);
 width_=width; height_=height; return true;
}
bool Renderer::Resize(int width, int height) {
 if(!ready_ || frameActive_ || entryImage_==EntryImage::Submitted || FAILED(failureCode_)) return Check(E_UNEXPECTED,L"Resize outside idle renderer");
 if(width<0 || height<0 || width>D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION || height>D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)
  return Check(E_INVALIDARG,L"Resize renderer dimensions");
 if (width<=0 || height<=0 || (width==width_ && height==height_)) return true;
 entryImage_=EntryImage::None; // A completed image belongs to the old dimensions.
 bindings_.Clear();
 portraits_={};
 target_.Reset();depth_.Reset();effectDepthView_.Reset();effectDepthResource_.Reset();
 pressureView_.Reset();pressureCopy_.Reset();pressureCount_=pressureSubmitted_=pressurePasses_=0;
 for(auto& view:glowViews_)view.Reset();for(auto& target:glowTargets_)target.Reset();glowWidth_=glowHeight_=0;
 if (!Check(swapChain_->ResizeBuffers(0,width,height,DXGI_FORMAT_UNKNOWN,0),L"Resize swap chain")) return false;
 return CreateTargets(width,height);
}
bool Renderer::ContinueLoading(const std::function<bool()>& keepLoading) {
 if(GetCurrentThreadId()!=loadingThread_)return Check(E_UNEXPECTED,L"Texture upload on a foreign thread");
 return !keepLoading || keepLoading() || Check(HRESULT_FROM_WIN32(ERROR_CANCELLED),L"Cancel graphics loading");
}
struct Renderer::TextureUploads {
 std::vector<resources::TextureRequest> manifest=resources::TextureManifest();
 std::size_t next=0;
 ComPtr<ID3D11Texture2D> texture;
 UINT mips=0;
};

// The worker decodes while this thread packs geometry. Consume only ready
// packets at mesh boundaries. A layer's staging reservation ends immediately
// after UpdateSubresource, even when its array still needs more layers.
bool Renderer::PumpTextures(TextureUploads& uploads,resources::TexturePreparation& preparation,
 const std::function<bool()>& keepLoading,bool drain) {
 using Kind=resources::TextureKind;
 using Result=resources::TexturePreparation::Result;
 if(!drain && !overlapTextures_)return true;
 while(uploads.next<uploads.manifest.size()) {
  if(drain && !ContinueLoading(keepLoading)){preparation.Cancel();return false;}
  resources::PreparedTexture pixels;
  const auto result=preparation.Take(pixels,std::chrono::milliseconds(drain?16:0));
  if(result==Result::Pending){
   if(!drain)return true;
   continue;
  }
  if(result==Result::Failed){
   const auto error=preparation.Error();
   return Check(FAILED(preparation.FailureCode())?preparation.FailureCode():E_UNEXPECTED,error.c_str());
  }
  if(result!=Result::Ready)
    return Check(result==Result::Cancelled?HRESULT_FROM_WIN32(ERROR_CANCELLED):E_UNEXPECTED,L"Texture preparation ended before upload");
  const auto& request=uploads.manifest[uploads.next];
  if(!(pixels.Request()==request) || !pixels.Pixels() || pixels.Bytes()!=request.Bytes())
    return Check(E_INVALIDARG,L"Prepared texture does not match upload manifest");
  const auto slot=request.slot;
  const UINT layers=request.kind==Kind::Surface?visual::SurfaceLayers(slot/2):1u;
  if(!request.layer) {
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=request.width;desc.Height=request.height;desc.ArraySize=layers;
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.SampleDesc.Count=1;
    desc.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET;
    desc.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;
    if(!Check(device_->CreateTexture2D(&desc,nullptr,uploads.texture.ReleaseAndGetAddressOf()),L"Create prepared texture"))return false;
    uploads.texture->GetDesc(&desc);uploads.mips=desc.MipLevels;
  }
  if(!uploads.texture || request.layer>=layers)return Check(E_INVALIDARG,L"Invalid texture array layer");
  context_->UpdateSubresource(uploads.texture.Get(),D3D11CalcSubresource(0,request.layer,uploads.mips),
                              nullptr,pixels.Pixels(),request.width*4,0);
  pixels.Reset();
  if(request.layer+1==layers){
    auto* view=std::addressof(effectAtlas_);
    auto* bytes=&materialBytes_;
    switch(request.kind) {
     case Kind::Surface: view=std::addressof(surfaceViews_.at(slot));break;
     case Kind::Interface: view=std::addressof(uiViews_.at(slot));bytes=&uiBytes_;break;
     case Kind::Effect: bytes=&effectTextureBytes_;break;
     case Kind::Creator: view=std::addressof(creatorTextures_.at(slot));break;
    }
    if(!Check(device_->CreateShaderResourceView(uploads.texture.Get(),nullptr,view->ReleaseAndGetAddressOf()),L"Create prepared texture view"))return false;
    context_->GenerateMips(view->Get());
    for(UINT w=request.width,h=request.height;;w=std::max(1u,w/2),h=std::max(1u,h/2)) {
      *bytes+=std::size_t(w)*h*4*layers;if(w==1 && h==1)break;
    }
    uploads.texture.Reset();
  }
  ++uploads.next;
  if(!drain){++overlappedTextures_;return true;}
 }
 return true;
}
bool Renderer::CreatePipeline(const visual::BodyGeometry* previewBody,resources::TexturePreparation& preparation,const std::function<bool()>& keepLoading) {
 const auto *vs=&compiled_scene::VSMain,*ps=&compiled_scene::PSMain,*world=&compiled_scene::VSWorld,*shadow=&compiled_scene::VSShadow;
 const auto *body=&compiled_scene::VSBody,*bodyShadow=&compiled_scene::VSBodyShadow;
 const auto *hand=&compiled_scene::VSHand,*handShadow=&compiled_scene::VSHandShadow;
 const auto *sky=&compiled_scene::VSSky,*skyPs=&compiled_scene::PSSky,*effectVs=&compiled_scene::VSEffect,*effectPs=&compiled_scene::PSEffect;
 const auto& cloud=compiled_scene::PSCloudLight;
 if (!Check(device_->CreatePixelShader(cloud.GetBufferPointer(),cloud.GetBufferSize(),nullptr,cloudLightShader_.GetAddressOf()),L"Create cloud lighting shader")) return false;
 if (!Check(device_->CreateVertexShader(effectVs->GetBufferPointer(),effectVs->GetBufferSize(),nullptr,effectVertexShader_.GetAddressOf()),L"Create effect vertex shader") ||
   !Check(device_->CreatePixelShader(effectPs->GetBufferPointer(),effectPs->GetBufferSize(),nullptr,effectPixelShader_.GetAddressOf()),L"Create effect pixel shader")) return false;
 if (!Check(device_->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,vertexShader_.GetAddressOf()),L"Create HUD shader") ||
   !Check(device_->CreateVertexShader(body->GetBufferPointer(),body->GetBufferSize(),nullptr,bodyShader_.GetAddressOf()),L"Create skinning shader") ||
   !Check(device_->CreateVertexShader(bodyShadow->GetBufferPointer(),bodyShadow->GetBufferSize(),nullptr,bodyShadowShader_.GetAddressOf()),L"Create skinned shadow shader") ||
   !Check(device_->CreateVertexShader(hand->GetBufferPointer(),hand->GetBufferSize(),nullptr,handShader_.GetAddressOf()),L"Create hand shader") ||
   !Check(device_->CreateVertexShader(handShadow->GetBufferPointer(),handShadow->GetBufferSize(),nullptr,handShadowShader_.GetAddressOf()),L"Create hand shadow shader") ||
   !Check(device_->CreateVertexShader(world->GetBufferPointer(),world->GetBufferSize(),nullptr,worldShader_.GetAddressOf()),L"Create instance shader") ||
   !Check(device_->CreateVertexShader(shadow->GetBufferPointer(),shadow->GetBufferSize(),nullptr,shadowShader_.GetAddressOf()),L"Create shadow shader") ||
   !Check(device_->CreateVertexShader(compiled_scene::VSRigid.GetBufferPointer(),compiled_scene::VSRigid.GetBufferSize(),nullptr,rigidShader_.GetAddressOf()),L"Create rigid scenery shader") ||
   !Check(device_->CreateVertexShader(compiled_scene::VSRigidShadow.GetBufferPointer(),compiled_scene::VSRigidShadow.GetBufferSize(),nullptr,rigidShadowShader_.GetAddressOf()),L"Create rigid depth shader") ||
   !Check(device_->CreateVertexShader(compiled_scene::VSHairShadow.GetBufferPointer(),compiled_scene::VSHairShadow.GetBufferSize(),nullptr,hairShadowVertex_.GetAddressOf()),L"Create hair shadow vertex shader") ||
   !Check(device_->CreatePixelShader(compiled_scene::PSHairShadow.GetBufferPointer(),compiled_scene::PSHairShadow.GetBufferSize(),nullptr,hairShadowPixel_.GetAddressOf()),L"Create hair coverage shader") ||
   !Check(device_->CreateVertexShader(sky->GetBufferPointer(),sky->GetBufferSize(),nullptr,skyShader_.GetAddressOf()),L"Create sky shader") ||
   !Check(device_->CreatePixelShader(compiled_scene::PSGround.data,compiled_scene::PSGround.size,nullptr,groundPixel_.GetAddressOf()),L"Create surface shader") ||
   !Check(device_->CreatePixelShader(compiled_scene::PSScenery.data,compiled_scene::PSScenery.size,nullptr,sceneryPixel_.GetAddressOf()),L"Create surface shader") ||
   !Check(device_->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,pixelShader_.GetAddressOf()),L"Create surface shader") ||
   !Check(device_->CreatePixelShader(compiled_scene::PSHud.data,compiled_scene::PSHud.size,nullptr,hudPixel_.GetAddressOf()),L"Create HUD shader") ||
   !Check(device_->CreatePixelShader(skyPs->GetBufferPointer(),skyPs->GetBufferSize(),nullptr,skyPixel_.GetAddressOf()),L"Create sky pixel shader")) return false;
 auto elements=shader::InputElements(shader::VertexStream::Basic);
 if (!Check(device_->CreateInputLayout(elements.data(),UINT(elements.size()),vs->data,vs->size,layout_.GetAddressOf()),L"Create HUD layout"))return false;
 elements=shader::InputElements(shader::VertexStream::Instance);
 if (!Check(device_->CreateInputLayout(elements.data(),UINT(elements.size()),world->data,world->size,worldLayout_.GetAddressOf()),L"Create instance layout"))return false;
 elements=shader::InputElements(shader::VertexStream::Skinned);
 if (!Check(device_->CreateInputLayout(elements.data(),UINT(elements.size()),body->data,body->size,bodyLayout_.GetAddressOf()),L"Create skinned layout"))return false;
 static_assert(sizeof(Instance)==160,"Instance layout must match the shader.");
 static_assert(sizeof(visual::SkinInfluence)==32 && sizeof(visual::BodyPalette)==visual::bodyPaletteRows*sizeof(XMFLOAT4),"Keep skinning layouts synchronized with HLSL.");
 static_assert(sizeof(visual::HandPalette)==1024 && sizeof(visual::HandPalette)*visual::maxHands==65536,"Hand palettes must match HLSL and the D3D11 constant limit.");
 const auto packStart=std::chrono::steady_clock::now();
 TextureUploads uploads;
 uiBytes_=effectTextureBytes_=materialBytes_=overlappedTextures_=0;
 std::vector<Vertex> vertices;
 indexPages_.clear();
 indexBoundaryBytes_=0;
 geometry::IndexUpload indexUpload(indexPages_);
 auto& indices=indexUpload.wide;
 auto& smallIndices=indexUpload.indices16;
 std::vector<shader::JointStream> joints;
 std::vector<shader::JointStream> sourceJoints;
 std::vector<visual::SkinInfluence> influences;
 atlas::Library fitted;
 try { (void)authored::Metadata();fitted=atlas::Decode(atlas::EmbeddedBytes()); }
 catch(const std::exception& exception) {
  const std::string message=exception.what();error_=L"Blender collection: "+std::wstring(message.begin(),message.end());return false;
 }
 // Put skinned meshes first. Their global vertex indices now share a compact
 // weight prefix; static terrain/scenery never fetches this input stream.
 // This preserves draw indexing without a zero-filled weight for every rock,
 // leaf and terrain vertex, or additional vertex-buffer binds per draw.
 try {
 // Capacity hints for the shipped collection, rounded up from the upload
 // counts. These aren't limits. Preview meshes and future exports can grow.
 // In particular, avoid copying the whole vertex buffer near the end of load.
 vertices.reserve(16500000);
 smallIndices.reserve(indexPaging_?62500000:19200000);
 indices.reserve(indexPaging_?10500000:53000000);
 joints.reserve(12500000);
 visual::BlendWeights blendWeights(700000);
 visual::MeshUpload upload;
 for(unsigned group=0;group<2;++group) for (unsigned i=0;i<meshCount;++i) {
  if(!ContinueLoading(keepLoading) || !PumpTextures(uploads,preparation,keepLoading,false))return false;
  const auto kind=static_cast<visual::Mesh>(i);
  const bool skinned=visual::IsBodyMesh(kind)||visual::IsSkinnedBoot(kind)||visual::IsGarmentMesh(kind)||visual::IsHandMesh(kind)||authored::Animated(i)||atlas::Skinned(i);
  if(skinned!=(group==0))continue;
  influences.clear();
  std::vector<std::uint32_t> control;
  geometry::SurfaceOrder order;
  bool reordered=false;
  visual::Geometry generated;
  const visual::Geometry* source=nullptr;
  if(atlas::IsMesh(i)) {
   auto& part=fitted[i-atlas::first].mesh;
   if(i>=atlas::firstEnemy && i<atlas::helmet) {
     auto& skin=fitted[i-atlas::first].influences;
     const auto actor=atlas::Frontier((i-atlas::firstEnemy)/atlas::lods);
     authored::articulation::Fit(atlas::Base(actor),part,skin.data(),true);
     if(atlas::Base(actor)==authored::Asset::Wolf)
       authored::wolf::FitMouth(part,skin,true,(i-atlas::firstEnemy)%atlas::lods);
     // Hooves and claws precede the contiguous strip run, like a yoke lining.
     const bool animal=i>=atlas::Slot(atlas::Frontier::Wolf);
     if(animal)MapLocks(part,(i-atlas::first)%atlas::lods,&skin,actor);
     // The authored cage retains the full silhouette. Reuse its indices
     // for both shadow cascades, without drawing individual hairs there.
     if(i==atlas::Slot(actor) && part.vertices.size()>UINT16_MAX) {
       control=part.indices;
       auto& surface=fitted[i-atlas::first];
       if(animal)meshes_[i].fibreCount=atlas::detail::Comb(surface,actor>=atlas::Frontier::Boar);
       else atlas::detail::Forge(surface);
       if(indexPaging_ && !animal && part.vertices.size()<=20u*65532)
         reordered=order.Build(part.indices,part.vertices.size(),control);
     }
   }
   if(i<atlas::firstEnemy && (i-atlas::first)/atlas::lods%unsigned(atlas::Piece::Count)==unsigned(atlas::Piece::Yoke))
     MapLocks(part,(i-atlas::first)%atlas::lods,&fitted[i-atlas::first].influences);
   source=&part;
  }
  else if(i>=authored::firstMesh){
   try {generated=authored::DecodeMesh(authored::Asset((i-authored::firstMesh)/authored::lodCount),(i-authored::firstMesh)%authored::lodCount).geometry;}
   catch(const std::exception& exception){const std::string message=exception.what();error_=L"Blender mesh: "+std::wstring(message.begin(),message.end());return false;}
   const auto asset=authored::Asset((i-authored::firstMesh)/authored::lodCount);
   const unsigned lod=(i-authored::firstMesh)%authored::lodCount;
   authored::articulation::AlignHands(asset,generated);
   if(asset==authored::Asset::Boar) {
     // Hair on the continuous MDA hide is the short muzzle coat.
     // Only the separate atlas hairs are whiskers. Treating both as
     // whiskers loses all pelt shading where the field groom thins.
     for(auto& v:generated.vertices)
       if(v.color.w==float(visual::Material::Hair))v.color.w=float(visual::Material::Fur);
   }
   if(asset==authored::Asset::Wolf) {
     for(const auto& vertex:generated.vertices)influences.push_back(authored::Influence(asset,vertex.position));
     authored::articulation::Fit(asset,generated,influences.data(),false);
     authored::wolf::FitMouth(generated,influences,false,lod);
   }
   if((asset==authored::Asset::Oak && lod==0) || (asset==authored::Asset::Pine && lod<=1))
     visual::MapCanopy(generated,asset==authored::Asset::Pine);
   if(asset==authored::Asset::Cottage || asset==authored::Asset::Inn ||
      asset==authored::Asset::TrainingHall || asset==authored::Asset::Storehouse)MarkRails(generated);
   source=&generated;
  }
  else if(previewBody&&visual::IsBodyMesh(kind)) {
   source=&previewBody->mesh;
   influences=previewBody->influences;
  } else {
   auto part=upload.Take(kind);
   generated=std::move(part.mesh);
   if(!part.influences.empty())influences=std::move(part.influences);
   source=&generated;
  }
  const auto& mesh=*source;
  // Indices are local to a mesh. BaseVertexLocation selects the same packed
  // vertex and joint ranges for both index widths, including all shadow LODs.
  auto& range=meshes_[i];
  range.base=static_cast<INT>(vertices.size());
  const auto sourceCount=mesh.vertices.size();
  const auto vertexCount=reordered?order.sourceVertex.size():sourceCount;
  // Keep the frequently instanced oak and the shadow/control meshes
  // single-draw. Their index saving is small compared with the extra
  // submissions for a grove or a whole pack of enemies.
  const bool page=indexPaging_ && i!=authored::Slot(authored::Asset::Oak);
  if(!control.empty() && !indexUpload.Append(control,vertexCount,false,range.control))
    return Check(E_INVALIDARG,L"Invalid control mesh indices");
  if(!indexUpload.Append(reordered?order.indices:mesh.indices,vertexCount,page,range))
    return Check(E_INVALIDARG,L"Invalid mesh triangle indices");
  if(!mesh.vertices.empty()) {
   auto lo=XMLoadFloat3(&mesh.vertices.front().position),hi=lo;
   float radiusSquared=0;
   for(const auto& v:mesh.vertices) {
    const auto p=XMLoadFloat3(&v.position);
    lo=XMVectorMin(lo,p);hi=XMVectorMax(hi,p);
    radiusSquared=std::max(radiusSquared,v.position.x*v.position.x+v.position.y*v.position.y+v.position.z*v.position.z);
   }
   range.radius=std::sqrt(radiusSquared);
   XMStoreFloat3(&range.center,XMVectorScale(XMVectorAdd(hi,lo),.5f));
   XMStoreFloat3(&range.half,XMVectorScale(XMVectorSubtract(hi,lo),.5f));
  }
  if(reordered){
    indexBoundaryBytes_+=(vertexCount-mesh.vertices.size())*(sizeof(Vertex)+sizeof(shader::JointStream));
    for(auto id:order.sourceVertex)vertices.push_back(mesh.vertices[id]);
  }else vertices.insert(vertices.end(),mesh.vertices.begin(),mesh.vertices.end());
  if(atlas::IsMesh(i)) {
    auto& part=fitted[i-atlas::first];
    if(atlas::Skinned(i)) {
      influences=std::move(part.influences);
    }
    part={};
  }
  else if(visual::IsSkinnedBoot(kind)) {
    for(const auto& vertex:mesh.vertices)influences.push_back(visual::BootInfluence(kind,vertex.position));
  }
  else if(visual::IsGarmentMesh(static_cast<visual::Mesh>(i))) {
    if(influences.size()!=mesh.vertices.size())return Check(E_INVALIDARG,L"Mismatched garment joint stream");
    if(kind==visual::Mesh::OldWarriorSkirt || kind==visual::Mesh::OldWarriorSkirtLow ||
       kind==visual::Mesh::FemaleWarriorSkirt || kind==visual::Mesh::FemaleWarriorSkirtLow)
      visual::FitMailLinks(mesh,vertices.data()+(vertices.size()-mesh.vertices.size()),
                           influences.data());
  } else if(authored::Animated(i) && influences.empty()) {
    const auto asset=authored::Asset((i-authored::firstMesh)/authored::lodCount);
    for(const auto& vertex:mesh.vertices)influences.push_back(authored::Influence(asset,vertex.position));
    authored::articulation::Fit(asset,mesh,influences.data(),false);
    authored::polearm::Attach(asset,mesh,influences.data());
  }
  if(skinned) {
   if(joints.size()!=std::size_t(range.base) || influences.size()!=sourceCount || joints.size()+vertexCount!=vertices.size())
    return Check(E_INVALIDARG,L"Mismatched mesh joint stream");
   // Intern once per original vertex. The weight lookup is a bounded
   // direct-mapped cache, so even its eviction order must remain stable.
   if(reordered){sourceJoints.clear();sourceJoints.reserve(sourceCount);}
   auto& packed=reordered?sourceJoints:joints;
   for(const auto& influence:influences){
    if(!packed.emplace_back().Pack(influence,blendWeights.Intern(influence.weights)))
      return Check(E_INVALIDARG,L"Mesh joint exceeds packed index range");
   }
   if(reordered)for(auto id:order.sourceVertex)joints.push_back(sourceJoints[id]);
  }
 }
 // Keep the immutable table behind its view. Release the scratch lookup
 // and CPU rows before the driver stages the larger geometry streams.
 const auto uploadStart=std::chrono::steady_clock::now();
 meshPackMs_=std::chrono::duration<double,std::milli>(uploadStart-packStart).count();
 const auto& weights=blendWeights.Rows();
 if(weights.empty() || weights.size()>UINT_MAX/sizeof(XMFLOAT4))
   return Check(E_INVALIDARG,L"Invalid skin weight table size");
 D3D11_BUFFER_DESC desc{};
 desc.ByteWidth=UINT(weights.size()*sizeof(XMFLOAT4));
 desc.Usage=D3D11_USAGE_IMMUTABLE;
 desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
 desc.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
 desc.StructureByteStride=sizeof(XMFLOAT4);
 D3D11_SUBRESOURCE_DATA initial{};initial.pSysMem=weights.data();
 ComPtr<ID3D11Buffer> table;
 if(!Check(device_->CreateBuffer(&desc,&initial,table.GetAddressOf()),L"Create blend weight table"))return false;
 D3D11_SHADER_RESOURCE_VIEW_DESC view{};
 view.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;
 view.Buffer.NumElements=UINT(weights.size());
 if(!Check(device_->CreateShaderResourceView(table.Get(),&view,blendWeightView_.GetAddressOf()),L"Create blend weight view"))return false;
 meshBytes_=desc.ByteWidth;
 } catch(const std::exception& exception) {
  const std::string message=exception.what();
  error_=L"Mesh upload: "+std::wstring(message.begin(),message.end());return false;
 }
 // A LOD swap must retain a conservative bound for every reduction level.
 for(unsigned a=0;a<authored::assetCount;++a) {
  float radius=0;for(unsigned lod=0;lod<authored::lodCount;++lod)radius=std::max(radius,meshes_[authored::firstMesh+a*authored::lodCount+lod].radius);
  for(unsigned lod=0;lod<authored::lodCount;++lod)meshes_[authored::firstMesh+a*authored::lodCount+lod].radius=radius;
 }
 std::vector<visual::SkinInfluence>().swap(influences);
 std::vector<shader::JointStream>().swap(sourceJoints);
 // Release smaller streams first so their CPU copies are gone when the
 // driver stages the much larger immutable vertex buffer.
 D3D11_BUFFER_DESC b{};b.Usage=D3D11_USAGE_IMMUTABLE;
 D3D11_SUBRESOURCE_DATA data{};
 const auto uploadStream=[&](auto& source,auto& buffer,UINT binding,const wchar_t* label) {
  if(source.empty())return binding==D3D11_BIND_INDEX_BUFFER || Check(E_INVALIDARG,label);
  if(source.size()>UINT_MAX/sizeof(source.front()))return Check(E_INVALIDARG,label);
  b.BindFlags=binding;
  b.ByteWidth=static_cast<UINT>(source.size()*sizeof(source.front()));
  data.pSysMem=source.data(); meshBytes_+=b.ByteWidth;
  if(!Check(device_->CreateBuffer(&b,&data,buffer.GetAddressOf()),label))return false;
  std::decay_t<decltype(source)>().swap(source);
  return true;
 };
 if(!uploadStream(indices,indices_,D3D11_BIND_INDEX_BUFFER,L"Create mesh indices") ||
    !uploadStream(smallIndices,smallIndices_,D3D11_BIND_INDEX_BUFFER,L"Create compact mesh indices") ||
    !uploadStream(joints,skinWeights_,D3D11_BIND_VERTEX_BUFFER,L"Create skin weights") ||
    !uploadStream(vertices,vertices_,D3D11_BIND_VERTEX_BUFFER,L"Create reusable meshes"))return false;
 meshUploadMs_=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-packStart).count()-meshPackMs_;
 b={}; b.ByteWidth=sizeof(Constants); b.Usage=D3D11_USAGE_DEFAULT; b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
 if (!Check(device_->CreateBuffer(&b,nullptr,constants_.GetAddressOf()),L"Create constants")) return false;
 b.ByteWidth=sizeof(spellVolumes_);
 if(!Check(device_->CreateBuffer(&b,nullptr,spellVolumeConstants_.GetAddressOf()),L"Create spell volumes"))return false;
 b.ByteWidth=sizeof(spellFields_);
 if(!Check(device_->CreateBuffer(&b,nullptr,spellFieldConstants_.GetAddressOf()),L"Create spell field constants"))return false;
 b.ByteWidth=sizeof(visual::TransientLightBlock);
 const visual::TransientLightBlock emptyLights{};
 D3D11_SUBRESOURCE_DATA lightData{};lightData.pSysMem=&emptyLights;
 if(!Check(device_->CreateBuffer(&b,&lightData,combatLightConstants_.GetAddressOf()),L"Create combat light constants"))return false;
 b.ByteWidth=sizeof(XMFLOAT4);
 const XMFLOAT4 emptyField{};
 D3D11_SUBRESOURCE_DATA fieldData{}; fieldData.pSysMem=&emptyField;
 if (!Check(device_->CreateBuffer(&b,&fieldData,cloudLightConstants_.GetAddressOf()),L"Create cloud field constants")) return false;
 b={};b.ByteWidth=sizeof(visual::BodyPalette)*visual::maxBodies;b.Usage=D3D11_USAGE_DEFAULT;b.BindFlags=D3D11_BIND_SHADER_RESOURCE;
 b.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;b.StructureByteStride=sizeof(XMFLOAT4);
 if (!Check(device_->CreateBuffer(&b,nullptr,skinConstants_.GetAddressOf()),L"Create skin palettes")) return false;
 D3D11_SHADER_RESOURCE_VIEW_DESC skinView{};skinView.Format=DXGI_FORMAT_UNKNOWN;skinView.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;skinView.Buffer.NumElements=sizeof(visual::BodyPalette)*visual::maxBodies/sizeof(XMFLOAT4);
 if(!Check(device_->CreateShaderResourceView(skinConstants_.Get(),&skinView,skinPaletteView_.GetAddressOf()),L"Create skin palette view"))return false;
 b={};b.ByteWidth=sizeof(visual::HandPalette)*visual::maxHands;b.Usage=D3D11_USAGE_DYNAMIC;b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;b.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
 if (!Check(device_->CreateBuffer(&b,nullptr,handConstants_.GetAddressOf()),L"Create hand palettes")) return false;
 b.ByteWidth=16380*sizeof(Vertex); b.Usage=D3D11_USAGE_DYNAMIC; b.BindFlags=D3D11_BIND_VERTEX_BUFFER; b.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
 if (!Check(device_->CreateBuffer(&b,nullptr,hudVertices_.GetAddressOf()),L"Create HUD buffer")) return false;
 instanceCapacity_=initialWorldInstances;
 b.ByteWidth=instanceCapacity_*sizeof(Instance);
 if (!Check(device_->CreateBuffer(&b,nullptr,instances_.GetAddressOf()),L"Create bounded instance buffer")) return false;
 instanceScratch_.reserve(instanceCapacity_); hud_.reserve(16380); effects_.reserve(maxEffectVertices);
 groundMarks_.reserve(1536);attackMarks_.reserve(3600);
 cloudSprites_.reserve(96);cloudVertices_.reserve(96*6);
 D3D11_RASTERIZER_DESC r{}; r.FillMode=D3D11_FILL_SOLID; r.CullMode=D3D11_CULL_BACK; r.DepthClipEnable=TRUE;
 if (!Check(device_->CreateRasterizerState(&r,rasterizer_.GetAddressOf()),L"Create rasterizer")) return false;
 r.CullMode=D3D11_CULL_NONE;
 if (!Check(device_->CreateRasterizerState(&r,effectRasterizer_.GetAddressOf()),L"Create effect rasterizer")) return false;
 r.CullMode=D3D11_CULL_BACK;
 // Receiver-plane filtering handles slopes; a large raster bias erases boot/step
 // contact shadows. Keep only a small, bounded floating-point raster offset.
 r.DepthBias=16; r.SlopeScaledDepthBias=.15f; r.DepthBiasClamp=.0001f;
 if (!Check(device_->CreateRasterizerState(&r,shadowRasterizer_.GetAddressOf()),L"Create shadow rasterizer")) return false;
 D3D11_DEPTH_STENCIL_DESC z{}; z.DepthEnable=TRUE; z.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL; z.DepthFunc=D3D11_COMPARISON_LESS;
 if (!Check(device_->CreateDepthStencilState(&z,depthOn_.GetAddressOf()),L"Create depth state")) return false;
 z.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO; z.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;
 if (!Check(device_->CreateDepthStencilState(&z,effectDepth_.GetAddressOf()),L"Create effect depth state")) return false;
 z.DepthEnable=FALSE; z.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;
 if (!Check(device_->CreateDepthStencilState(&z,depthOff_.GetAddressOf()),L"Create HUD depth state")) return false;
 shadowProjection_=visual::ShadowProjections({0,0,0});
 if (!gpuTimer_.Initialize(device_.Get())) { error_=L"Could not create GPU timing queries."; return false; }
 if (!font_.Initialize(device_.Get())) { error_=L"Could not rasterize the interface font."; return false; }
 D3D11_SAMPLER_DESC fontSampler{}; fontSampler.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;
 fontSampler.AddressU=fontSampler.AddressV=fontSampler.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
 fontSampler.MaxLOD=D3D11_FLOAT32_MAX;
 if (!Check(device_->CreateSamplerState(&fontSampler,fontSampler_.GetAddressOf()),L"Create font sampler")) return false;
 D3D11_BLEND_DESC blend{}; auto& channel=blend.RenderTarget[0]; channel.BlendEnable=TRUE;
 channel.SrcBlend=D3D11_BLEND_SRC_ALPHA; channel.DestBlend=D3D11_BLEND_INV_SRC_ALPHA; channel.BlendOp=D3D11_BLEND_OP_ADD;
 channel.SrcBlendAlpha=D3D11_BLEND_ONE; channel.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA; channel.BlendOpAlpha=D3D11_BLEND_OP_ADD;
 channel.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
 if (!Check(device_->CreateBlendState(&blend,hudBlend_.GetAddressOf()),L"Create interface blending")) return false;
 channel.DestBlend=D3D11_BLEND_ONE; channel.SrcBlendAlpha=D3D11_BLEND_ZERO; channel.DestBlendAlpha=D3D11_BLEND_ONE;
 if (!Check(device_->CreateBlendState(&blend,effectBlend_.GetAddressOf()),L"Create effect blending")) return false;
 return CreateMaterials(keepLoading) && PumpTextures(uploads,preparation,keepLoading,true);
}

bool Renderer::CreateCreatorResources() {
 const auto bytes=creator::Embedded().deltas;
 D3D11_BUFFER_DESC b{};b.ByteWidth=UINT(bytes.size());b.Usage=D3D11_USAGE_IMMUTABLE;b.BindFlags=D3D11_BIND_SHADER_RESOURCE;
 b.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;b.StructureByteStride=12;
 D3D11_SUBRESOURCE_DATA data{};data.pSysMem=bytes.data();
 if(!Check(device_->CreateBuffer(&b,&data,creatorDeltaBuffer_.GetAddressOf()),L"Create authored facial morphs"))return false;
 D3D11_SHADER_RESOURCE_VIEW_DESC srv{};srv.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;srv.Buffer.NumElements=b.ByteWidth/12;
 if(!Check(device_->CreateShaderResourceView(creatorDeltaBuffer_.Get(),&srv,creatorDeltaView_.GetAddressOf()),L"Create facial morph view"))return false;
 meshBytes_+=b.ByteWidth;
 b={};b.ByteWidth=sizeof(creatorWeights_);b.Usage=D3D11_USAGE_DEFAULT;b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
 if(!Check(device_->CreateBuffer(&b,nullptr,creatorWeightBuffer_.GetAddressOf()),L"Create facial weights"))return false;
 return true;
}

bool Renderer::CreateMaterials(const std::function<bool()>& keepLoading) {
 constexpr UINT size=visual::materialSize,layers=static_cast<UINT>(visual::Material::Count);
 D3D11_TEXTURE2D_DESC texture{}; texture.Width=texture.Height=size; texture.MipLevels=0; texture.ArraySize=layers;
 texture.Format=DXGI_FORMAT_R8G8B8A8_UNORM; texture.SampleDesc.Count=1; texture.Usage=D3D11_USAGE_DEFAULT;
 texture.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET; texture.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;
 ComPtr<ID3D11Texture2D> materials;
 if (!Check(device_->CreateTexture2D(&texture,nullptr,materials.GetAddressOf()),L"Create procedural material array")) return false;
 materials->GetDesc(&texture);
 for (UINT layer=0;layer<layers;++layer) {
  if(!ContinueLoading(keepLoading))return false;
  const auto pixels=visual::BuildMaterialLayer(static_cast<visual::Material>(layer),size);
  context_->UpdateSubresource(materials.Get(),D3D11CalcSubresource(0,layer,texture.MipLevels),nullptr,pixels.data(),size*4,0);
 }
 if (!Check(device_->CreateShaderResourceView(materials.Get(),nullptr,materialView_.GetAddressOf()),L"Create material view")) return false;
 context_->GenerateMips(materialView_.Get());
 for (UINT dimension=size;dimension;dimension/=2) materialBytes_+=dimension*dimension*4*layers;
 texture={}; texture.Width=texture.Height=visual::shadowSize; texture.MipLevels=1;
 texture.ArraySize=visual::shadowLayers; texture.SampleDesc.Count=1;
 texture.Format=DXGI_FORMAT_R32_TYPELESS; texture.BindFlags=D3D11_BIND_DEPTH_STENCIL|D3D11_BIND_SHADER_RESOURCE;
 if (!Check(device_->CreateTexture2D(&texture,nullptr,shadowTexture_.GetAddressOf()),L"Create two-layer shadow map")) return false;
 D3D11_DEPTH_STENCIL_VIEW_DESC depth{}; depth.Format=DXGI_FORMAT_D32_FLOAT; depth.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2DARRAY;
 depth.Texture2DArray.ArraySize=1;
 for (unsigned layer=0;layer<visual::shadowLayers;++layer) {
  depth.Texture2DArray.FirstArraySlice=layer;
  if (!Check(device_->CreateDepthStencilView(shadowTexture_.Get(),&depth,shadowDepth_[layer].GetAddressOf()),L"Create shadow layer depth view")) return false;
 }
 D3D11_SHADER_RESOURCE_VIEW_DESC resource{}; resource.Format=DXGI_FORMAT_R32_FLOAT;
 resource.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
 resource.Texture2DArray.MipLevels=1; resource.Texture2DArray.ArraySize=visual::shadowLayers;
 if (!Check(device_->CreateShaderResourceView(shadowTexture_.Get(),&resource,shadowView_.GetAddressOf()),L"Create shadow resource view")) return false;
 materialBytes_+=visual::shadowSize*visual::shadowSize*4*visual::shadowLayers;
 // Preserve the exact static far-layer depth. Dynamic casters are rendered
 // over a copy every frame; the detail layer retains its original live pass.
 texture.ArraySize=1;texture.BindFlags=D3D11_BIND_DEPTH_STENCIL;
 depth.Texture2DArray.FirstArraySlice=0;
 if(!Check(device_->CreateTexture2D(&texture,nullptr,staticShadowTexture_.GetAddressOf()),L"Create static shadow cache") ||
    !Check(device_->CreateDepthStencilView(staticShadowTexture_.Get(),&depth,staticShadowDepth_.GetAddressOf()),L"Create static shadow cache depth"))return false;
 materialBytes_+=visual::shadowSize*visual::shadowSize*4;
 staticShadowValid_=false;
 // A two-metre grid preserves the broad cloud footprint without repeating
 // twelve volume samples for every vertex of the island and its characters.
 texture={}; texture.Width=texture.Height=cloudLightSize; texture.MipLevels=1;
 texture.ArraySize=1; texture.SampleDesc.Count=1; texture.Format=DXGI_FORMAT_R32_FLOAT;
 texture.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
 ComPtr<ID3D11Texture2D> cloudLight;
 if (!Check(device_->CreateTexture2D(&texture,nullptr,cloudLight.GetAddressOf()),L"Create cloud lighting field") ||
     !Check(device_->CreateRenderTargetView(cloudLight.Get(),nullptr,cloudLightTarget_.GetAddressOf()),L"Create cloud lighting target") ||
     !Check(device_->CreateShaderResourceView(cloudLight.Get(),nullptr,cloudLightView_.GetAddressOf()),L"Create cloud lighting view")) return false;
 materialBytes_+=cloudLightSize*cloudLightSize*sizeof(float);
 D3D11_SAMPLER_DESC sampler{}; sampler.Filter=D3D11_FILTER_ANISOTROPIC; sampler.MaxAnisotropy=4;
 sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;
 sampler.MaxLOD=D3D11_FLOAT32_MAX;
 if (!Check(device_->CreateSamplerState(&sampler,surfaceSampler_.GetAddressOf()),L"Create surface sampler")) return false;
 sampler.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_MIP_POINT; sampler.ComparisonFunc=D3D11_COMPARISON_LESS_EQUAL;
 sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D11_TEXTURE_ADDRESS_BORDER;
 for (auto& channel : sampler.BorderColor) channel=1;
 return Check(device_->CreateSamplerState(&sampler,shadowSampler_.GetAddressOf()),L"Create shadow sampler");
}
Renderer::FrameCapacity Renderer::AcquireFrameCapacity(Admission mode) {
 if(!ready_ || frameActive_ || FAILED(failureCode_) ||
    entryImage_!=(mode==Admission::Entry?EntryImage::Submitted:EntryImage::None)) {
  Check(E_UNEXPECTED,L"Acquire frame capacity outside idle renderer");return FrameCapacity::Failed;
 }
 if(!Check(device_->GetDeviceRemovedReason(),L"Check graphics device before admission"))return FrameCapacity::Failed;
 const HRESULT result=mode==Admission::Entry?gpuQueue_.WaitForIdle():
   mode==Admission::Wait?gpuQueue_.WaitForCapacity():gpuQueue_.Poll();
 if(!Check(result,L"Acquire queued GPU frame capacity"))return FrameCapacity::Failed;
 // Device removal also signals a DXGI completion event. Do not treat it as
 // permission to consume a new input edge or advance gameplay.
 if(result==S_OK && !Check(device_->GetDeviceRemovedReason(),L"Check graphics device after admission"))return FrameCapacity::Failed;
 return result==S_OK?FrameCapacity::Ready:FrameCapacity::Deferred;
}
Renderer::FrameCapacity Renderer::PollFrameCapacity(){return AcquireFrameCapacity(Admission::Poll);}
Renderer::FrameCapacity Renderer::WaitFrameCapacity(){return AcquireFrameCapacity(Admission::Wait);}
Renderer::FrameCapacity Renderer::WaitForWorldEntry(){
 const auto result=AcquireFrameCapacity(Admission::Entry);
 if(result==FrameCapacity::Ready)entryImage_=EntryImage::Ready;
 return result;
}
bool Renderer::BeginFrame() {
 if(!ready_ || frameActive_ || entryImage_!=EntryImage::None || FAILED(failureCode_)) return Check(E_UNEXPECTED,L"Begin frame outside idle renderer");
 // A bounded CPU submission failure discards only its completed frame.
 // HRESULT/device/protocol failures remain sticky until reconstruction.
 frameFailed_=false;error_.clear();
 if(!Check(device_->GetDeviceRemovedReason(),L"Check graphics device before frame"))return false;
 if(!Check(gpuQueue_.Begin(),L"Wait for queued GPU frame"))return false;
 frameActive_=true;
 offlineReadback_=false;
 bindings_.ResetStatistics();
 combatLights_.Reset();soleContacts_.Reset();night_=0;searchBeams_={};
 drawCalls_=0; stageDraws_={}; portrait_=false; skyPending_=true;
 cloudLightUpdates_=0;
 shadowCacheStats_={};
 scenery_.source.reset();scenery_.deferred=scenery_.multiple=false;
 context_->OMSetBlendState(nullptr,nullptr,0xffffffff);
 triangles_=0;
 gpuTimer_.Begin(context_.Get(),measureGpuPasses_);
 hud_.clear();
 effects_.clear();groundMarks_.clear();attackMarks_.clear();cloudSprites_.clear();cloudVertices_.clear();effectVertices_=0;
 spellVolumeCount_=0;spellVolumeCoverage_=0;
 spellGlowPasses_=0;
 pressureCount_=pressureSubmitted_=pressurePasses_=0;pressureClosed_=false;
 spellFieldCount_=0;
 for (auto& batch : world_) batch.clear();
 bodyCount_=handCount_=creatorCount_=0;
 bodyLodCounts_={}; bodyLodHistory_.BeginFrame();
 attachmentBody_=255; attachmentLodCounts_={};
 const float sky[]={.19f,.23f,.38f,1};
 if(!BindTargets(1,target_.GetAddressOf(),depth_.Get()))return false;
 context_->ClearRenderTargetView(target_.Get(),sky);
 context_->ClearDepthStencilView(depth_.Get(),D3D11_CLEAR_DEPTH|D3D11_CLEAR_STENCIL,1,0);
 D3D11_VIEWPORT v{0,0,static_cast<float>(width_),static_cast<float>(height_),0,1};
 context_->RSSetViewports(1,&v); context_->RSSetState(rasterizer_.Get());
 context_->VSSetConstantBuffers(shader::slot::scene,1,constants_.GetAddressOf()); context_->PSSetConstantBuffers(shader::slot::scene,1,constants_.GetAddressOf());
 context_->PSSetConstantBuffers(shader::slot::lights,1,combatLightConstants_.GetAddressOf());
 // A launcher/roster can render a portrait before any world. Bind valid
 // resources even though portrait shaders bypass atmospheric lighting.
 context_->VSSetConstantBuffers(shader::slot::cloud,1,cloudLightConstants_.GetAddressOf());
 BindResources(RenderBindings::Stage::Vertex,shader::texture::cloud,1,cloudLightView_.GetAddressOf());
 BindSamplers(RenderBindings::Stage::Vertex,shader::sampler::font,1,fontSampler_.GetAddressOf());
 return true;
}
void Renderer::DrawSky() {
 if(!FrameActive())return;
 // SetCamera can arrive after BeginFrame (including capture camera overrides).
 // Opaque geometry fills depth first, rejecting hidden sky pixels before the
 // expensive cloud shader. Finish before effects/HUD or a portrait changes it.
 if (!skyPending_) return;
 skyPending_=false;
 if(!BindTargets(1,target_.GetAddressOf(),depth_.Get()))return;
 D3D11_VIEWPORT viewport{0,0,float(width_),float(height_),0,1};
 context_->RSSetViewports(1,&viewport); context_->RSSetState(rasterizer_.Get());
 context_->OMSetBlendState(nullptr,nullptr,0xffffffff);
 Constants data{}; data.atmosphere.x=atmospherePhase_;data.color.x=night_;
 XMStoreFloat4x4(&data.world,XMMatrixTranspose(XMMatrixInverse(nullptr,XMLoadFloat4x4(&viewProjection_))));
 data.eyeAndHud={eye_.x,eye_.y,eye_.z,0};
 context_->UpdateSubresource(constants_.Get(),0,nullptr,&data,0,0);
 context_->IASetInputLayout(nullptr); context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
 context_->VSSetShader(skyShader_.Get(),nullptr,0); context_->PSSetShader(skyPixel_.Get(),nullptr,0);
 context_->OMSetDepthStencilState(effectDepth_.Get(),0);
 context_->Draw(3,0); ++drawCalls_; ++triangles_;
}
void Renderer::SetSearchBeam(unsigned index,XMFLOAT3 p,float radius,float yaw,float halfArc,float alert) {
 if(index>=searchBeams_.size() || portrait_ || !FrameActive())return;
 for(float value:{p.x,p.y,p.z,radius,yaw,halfArc,alert})if(!std::isfinite(value))return;
 if(radius<=0 || halfArc<=0 || halfArc>1.57f)return;
 searchBeams_[index]={{p.x,p.y,p.z,radius},
                     {std::sin(yaw),std::cos(yaw),std::cos(halfArc),std::clamp(alert,0.f,1.f)}};
}
void Renderer::SetAtmosphereTime(double seconds) {
 if (portrait_ || !std::isfinite(seconds) || seconds<0) return;
 // A closed drift path avoids accumulated float error and a visible wrap seam.
 atmospherePhase_=float(std::fmod(seconds,1800.0)*(6.283185307179586/1800.0));
}
void Renderer::PrepareCloudLight() {
 if(!FrameActive())return;
 // The old 64 m half extent sent every vertex beyond the village through
 // twelve volume integrations. Keep the original two-metre lattice and
 // illuminate the mainland, lamp station and offshore wooded skyline.
 const float extent=provinceLight_?192.f:64.f;
 const float north=provinceLight_?float(cloudLightSize):extent;
 const XMFLOAT4 field{cloudLightFieldEnabled_?float(cloudLightSize):0.f,extent-1,north-1,0};
 context_->UpdateSubresource(cloudLightConstants_.Get(),0,nullptr,&field,0,0);
 context_->VSSetConstantBuffers(shader::slot::cloud,1,cloudLightConstants_.GetAddressOf());
 context_->PSSetConstantBuffers(shader::slot::cloud,1,cloudLightConstants_.GetAddressOf());
 if (cloudLightFieldEnabled_ && cloudLightPhase_!=atmospherePhase_) {
  // Unbind before making this SRV an output. The field depends only on phase,
  // not camera, viewport, shadow focus or actor pose. No readback or lag.
  if(!BindTargets(1,cloudLightTarget_.GetAddressOf(),nullptr))return;
  context_->OMSetBlendState(nullptr,nullptr,0xffffffff);
  context_->OMSetDepthStencilState(depthOff_.Get(),0);
  context_->RSSetState(rasterizer_.Get());
  // Skip the empty outer strips. Sample limits above stop at the first
  // and last written texel centres, including the asymmetric northern rim.
  const float origin=(float(cloudLightSize)-extent)*.5f;
  D3D11_VIEWPORT viewport{origin,origin,extent,(extent+north)*.5f,0,1};
  context_->RSSetViewports(1,&viewport);
  Constants data{}; data.atmosphere.x=atmospherePhase_;
  context_->UpdateSubresource(constants_.Get(),0,nullptr,&data,0,0);
  context_->IASetInputLayout(nullptr);
  context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  context_->VSSetShader(skyShader_.Get(),nullptr,0);
  context_->PSSetShader(cloudLightShader_.Get(),nullptr,0);
  context_->Draw(3,0); ++drawCalls_; ++triangles_; ++cloudLightUpdates_;
  if(!BindTargets(0,nullptr,nullptr))return;
  cloudLightPhase_=atmospherePhase_;
 }
 BindResources(RenderBindings::Stage::Vertex,shader::texture::cloud,1,cloudLightView_.GetAddressOf());
 BindSamplers(RenderBindings::Stage::Vertex,shader::sampler::font,1,fontSampler_.GetAddressOf());
}
void Renderer::SetCamera(const XMFLOAT3& eye,const XMFLOAT3& target) {
 canopyPlayer_=canopyOpponent_={};
 eye_=eye;
 auto view=XMMatrixLookAtLH(XMLoadFloat3(&eye),XMLoadFloat3(&target),XMVectorSet(0,1,0,0));
 auto projection=XMMatrixPerspectiveFovLH(XM_PIDIV4,static_cast<float>(width_)/height_,.1f,280.f);
 XMStoreFloat4x4(&viewProjection_,view*projection);
 if (!portrait_) SetShadowFocus(target);
}
void Renderer::SetShadowFocus(const XMFLOAT3& focus) {
 if (portrait_ || !std::isfinite(focus.x) || !std::isfinite(focus.y) || !std::isfinite(focus.z)) return;
 shadowProjection_=visual::ShadowProjections(focus);
}
bool Renderer::Project(const XMFLOAT3& world,XMFLOAT2& screen,float* depth) const {
 XMFLOAT4 clip;
 XMStoreFloat4(&clip,XMVector4Transform(XMVectorSet(world.x,world.y,world.z,1),XMLoadFloat4x4(&viewProjection_)));
 if (clip.w<=0 || clip.z<0 || clip.z>clip.w || clip.x<-clip.w || clip.x>clip.w || clip.y<-clip.w || clip.y>clip.w)
  return false;
 screen={(clip.x/clip.w+1)*.5f,(1-clip.y/clip.w)*.5f};
 if(depth) *depth=clip.w;
 return true;
}
void Renderer::DrawRollingCart(const XMFLOAT3& position,float yaw,float pitch,float roll,float scale,float travel) {
 if(!std::isfinite(scale) || scale<=0 || !std::isfinite(travel))return;
 auto& carts=world_[authored::Slot(authored::Asset::Handcart)];
 const auto before=carts.size();
 DrawAuthoredAsset(authored::Asset::Handcart,position,{scale,scale,scale},yaw,3,pitch,roll);
 if(carts.size()==before)return;
 auto& instance=carts.back().instance;
 instance.surface.z=-30.f;
 // Shaft points down local -Z. Store a unit complex rotation for both passes.
 const float angle=-travel/(.539f*scale);
 instance.normal._14=std::cos(angle);instance.normal._24=std::sin(angle);
}
void Renderer::DrawAuthoredAsset(authored::Asset asset,const XMFLOAT3& position,const XMFLOAT3& scale,float yaw,unsigned detail,float pitch,float roll) {
 if(unsigned(asset)>=authored::assetCount || scale.x<=0 || scale.y<=0 || scale.z<=0) return;
 if(authored::Animated(authored::Slot(asset)) && bodyCount_>=visual::maxBodies) {error_=L"Authored actor palette budget exceeded.";frameFailed_=true;return;}
 const unsigned selected=authored::Slot(asset,detail>=3?0:std::min(detail,2u));
 DrawMesh(visual::Mesh(selected),position,scale,{1,1,1,1},visual::Material::Count,yaw,pitch,visual::ShadowMode::Cast,roll);
 world_[selected].back().reserved=detail<3?1:0;world_[selected].back().body=255;
 // Static authored architecture and stores opt into Dawnwatch surfaces.
 // The same instance word is an actor index on animated assets.
 if(!authored::Animated(selected)) {
   using A=authored::Asset;
   float& tag=world_[selected].back().instance.surface.z;
   switch(asset) {
     case A::Oak:tag=-21;break;
     case A::Pine:tag=-22;break;
     case A::DeadTree:tag=-23;break;
     case A::Stump:tag=-24;break;
     case A::Cottage:case A::Storehouse:tag=-25;break;
     case A::Inn:case A::TrainingHall:tag=-26;break;
     case A::Tower:tag=-27;break;
     default:tag=-18;break;
   }
 }
 if(authored::Animated(selected)) {
  auto& gpu=bodyPalettes_[bodyCount_];gpu={};bodyActors_[bodyCount_]=0;playerBodies_[bodyCount_]=false;
  for(unsigned bone=0;bone<visual::paletteBones;++bone) {
   XMStoreFloat4x4(&gpu.joints[bone],XMMatrixIdentity());gpu.normals[bone]=gpu.joints[bone];
  }
  world_[selected].back().instance.surface.z=float(bodyCount_++);
  world_[selected].back().radius+=1.f;
 }
}
// The two resident rigs and fitted axes change geometry at the shared
// equipment boundary. Their original distant bodies carry the old helmets
// and double axe. Select a compatible body for both manual and camera LOD.
static unsigned FittedBodyLevel(authored::Asset asset,unsigned level,bool dressed) {
 const bool resident=asset==authored::Asset::Guardian || asset==authored::Asset::Mage;
 // Field guides are rooted on the field hide. The coarser bare hide
 // has no matching groom and pulls away at the crest and lower legs.
 const bool coat=asset==authored::Asset::Wolf || asset==authored::Asset::Boar;
 return resident || (dressed && (asset==authored::Asset::Orc || coat))?std::min(level,atlas::lods-1):level;
}
unsigned Renderer::DrawAnimatedAsset(authored::Asset asset,const XMFLOAT3& position,float yaw,float time,float gait,float attack,float travel,unsigned detail,const XMFLOAT4& tint,authored::Gesture gesture,atlas::Frontier model) {
 if(model==atlas::Frontier::Count) {
   if(asset==authored::Asset::Wolf)model=atlas::Frontier::Wolf;
   if(asset==authored::Asset::Boar)model=atlas::Frontier::Boar;
 }
 const bool dressed=model<atlas::Frontier::Count && atlas::Base(model)==asset;
 if(detail<authored::lodCount)detail=FittedBodyLevel(asset,detail,dressed);
 const auto before=bodyCount_;
 DrawAuthoredAsset(asset,position,{1,1,1},yaw,detail);
 if(bodyCount_==before)return visual::maxBodies;
 auto& item=world_[authored::Slot(asset,detail>=3?0:std::min(detail,2u))].back();
 item.instance.color=tint;
 // A coat or harness follows the same palette, including the defeated pose.
 // Defer automatic LOD until the final camera, just like its parent.
 if(asset==authored::Asset::Guardian || asset==authored::Asset::Mage)
   item.instance.normal._14=6.f; // outfitted residents, in bind space
 if(dressed) {
   // Both mesh and fittings share the same bind-space texture family.
   // Normal columns' w components are unused by the direction transform.
   item.instance.normal._14=asset==authored::Asset::Wolf?1.f:asset==authored::Asset::Boar?2.f:3.f;
   if(asset==authored::Asset::Wolf || asset==authored::Asset::Boar) {
     item.instance.normal._24=(model==atlas::Frontier::Leader || model==atlas::Frontier::Matriarch)?1.f:0.f;
     // The presentation clock already has a per-animal offset. A quick
     // downstroke and a slower re-opening also work with a paused clock.
     const bool wolf=asset==authored::Asset::Wolf;
     const float period=wolf?8.81f:10.19f;
     const float t=std::fmod(std::isfinite(time)?std::abs(time):0.f,period);
     const auto blink=[&](float at){
       const float k=std::clamp((t-at)/(t<at?-.071f:.143f),0.f,1.f);
       return 1-k*k*(3-2*k);
     };
     const float shutter=blink(wolf?2.83f:3.22f)+blink(wolf?6.11f:7.96f);
     item.instance.normal._34=std::clamp(shutter*(1-gesture.beast.attack.weight)+gesture.collapse,0.f,1.f);
   }
   item.radius=std::max(item.radius,meshes_[atlas::Slot(model)].radius+1.f);
   if(detail>=3)item.reserved|=std::uint8_t((unsigned(model)+1)<<2);
   else world_[atlas::Slot(model)+std::min(detail,atlas::lods-1)].push_back(item);
 }
 const auto palette=authored::Pose(asset,time,gait,attack,travel,gesture);
 if(dressed && (asset==authored::Asset::Wolf || asset==authored::Asset::Boar)) {
   const auto world=XMLoadFloat4x4(&item.instance.world);
   for(unsigned pair=0;pair<2;++pair) {
     std::array<XMFLOAT3,4> feet;
     for(unsigned edge=0;edge<4;++edge) {
       const auto p=authored::articulation::Sole(palette,asset,2*pair+edge/2,edge%2!=0);
       XMStoreFloat3(&feet[edge],XMVector3TransformCoord(XMLoadFloat3(&p),world));
     }
     AddSoleContacts(feet);
   }
 }
 auto& gpu=bodyPalettes_[before];
 if(asset==authored::Asset::Wolf && dressed) {
   // Flex of each femur relative to the pelvis, after terrain IK. The
   // quadriceps corrective is shared by the skin, guard hairs and shadow.
   const auto flex=[&](unsigned side) {
     const auto leg=authored::quadruped::Limb(asset,side);
     const auto axis=XMVector3TransformNormal(XMLoadFloat3(&leg.knee)-XMLoadFloat3(&leg.hip),
                                             XMLoadFloat4x4(&palette.joints[leg.upper]));
     const auto up=XMVector3Normalize(XMLoadFloat4x4(&palette.joints[1]).r[1]);
     return authored::articulation::Ease(-.185f,-.015f,XMVectorGetX(XMVector3Dot(up,axis)));
   };
   gpu.deformation={0,0,flex(2),flex(3)};
 }
 for(unsigned bone=0;bone<visual::paletteBones;++bone) {
  XMStoreFloat4x4(&gpu.joints[bone],XMMatrixTranspose(XMLoadFloat4x4(&palette.joints[bone])));
  XMStoreFloat4x4(&gpu.normals[bone],XMMatrixTranspose(XMLoadFloat4x4(&palette.normals[bone])));
 }
 return before;
}
void Renderer::DrawTidalBasin(const XMFLOAT3& p,float rx,float rz) {
 if(!(rx>0 && rz>0))return;
 // World-space centre and reciprocal radii let the pixel shader share
 // the shoreline equation used by movement and the tide hazard.
 // Continue beyond the northern map boundary to the offshore reefs.
 DrawMarkerBox({p.x,p.y-.012f,p.z+38},{rx*2+126,.024f,rz*2+76},{p.x,p.z,1/rx,1/rz},0);
 world_[static_cast<unsigned>(visual::Mesh::Box)].back().instance.surface.z=-31;
}
void Renderer::DrawMarkerBox(const XMFLOAT3& p,const XMFLOAT3& s,const XMFLOAT4& color,float yaw) {
 DrawMesh(visual::Mesh::Box,p,s,color,visual::Material::Plain,yaw,0,visual::ShadowMode::None);
}
void Renderer::Queue(visual::Mesh mesh,const XMMATRIX& transform,const XMFLOAT4& color,visual::Material material,visual::ShadowMode shadow,unsigned maxDetail) {
 // Private callers construct scaled orthonormal bases, never sheared matrices.
 Item item{};
 item.body=attachmentBody_; item.maxDetail=std::uint8_t(std::min(maxDetail,2u));
 const auto elevated=transform*XMLoadFloat4x4(&modelTransform_)*XMMatrixTranslation(0,elevation_,0);
 XMStoreFloat4x4(&item.instance.world,elevated);
 const auto prepared=visual::PrepareInstanceTransform(elevated);
 XMStoreFloat4x4(&item.instance.normal,prepared.normal);
 item.instance.color=color; item.instance.surface={static_cast<float>(material),shadow==visual::ShadowMode::Cast?1.f:0.f,0,0};
 // surface.y is zero for non-casters, one for regular casters and two for
 // the hero's rig. Retain the flag through attachment LOD redistribution.
 if(attachmentBody_<bodyCount_ && playerBodies_[attachmentBody_] && item.instance.surface.y!=0)item.instance.surface.y=2;
 // A face is smaller than the PCF footprint: extrapolating each tiny triangle's
 // receiver plane across the curved nose produces triangular self-shadow marks.
 if(mesh==visual::Mesh::TradingPlatform)item.instance.surface.z=-19;
 if(mesh==visual::Mesh::Canopy && material==visual::Material::Cloth)item.instance.surface.z=-20;
 if(visual::IsHeadMesh(mesh)) item.instance.surface.w=-1;
 if(visual::IsHairMesh(mesh)) item.instance.surface.w=visual::IsCreatorHair(mesh)?-16.f:(mesh==visual::Mesh::Hair||mesh==visual::Mesh::HairLow||visual::IsFemaleHairMesh(mesh))?-14.f:-7.f;
 if(visual::IsGarmentMesh(mesh)) item.instance.surface.w=-9; // unbound asset-review draw
 const auto& m=item.instance.world; item.center={m._41,m._42,m._43};
 item.radius=meshes_[static_cast<unsigned>(mesh)].radius*prepared.radiusScale;
 world_[static_cast<unsigned>(mesh)].push_back(item);
}
void Renderer::DrawMesh(visual::Mesh mesh,const XMFLOAT3& p,const XMFLOAT3& s,const XMFLOAT4& color,
 visual::Material material,float yaw,float pitch,visual::ShadowMode shadow,float roll,unsigned maxDetail) {
 if (s.x<=0 || s.y<=0 || s.z<=0) return;
 Queue(mesh,XMMatrixScaling(s.x,s.y,s.z)*XMMatrixRotationX(pitch)*XMMatrixRotationZ(roll)*XMMatrixRotationY(yaw)*
  XMMatrixTranslation(p.x,p.y,p.z),color,material,shadow,maxDetail);
}
void Renderer::DrawCloak(const XMFLOAT3& shoulder,float yaw,float pitch,float roll,float side,float back,bool guard,const XMFLOAT4& tint,const XMFLOAT4& profile,const XMFLOAT3& ripple,float chestTurn,atlas::Cut cut,bool quiver) {
 const auto mesh=guard?visual::Mesh::GuardCloak:visual::Mesh::Cloak;
 DrawMesh(mesh,shoulder,{1,1,1},tint,(tint.x==1&&tint.y==1&&tint.z==1)?visual::Material::Cloth:visual::Material::WornCloth,yaw,pitch,visual::ShadowMode::Cast,roll);
 auto& item=world_[static_cast<unsigned>(mesh)].back();
 item.instance.surface.z=std::isfinite(side)?std::clamp(side,-.20f,.20f):0;
 // Positive w identifies cloth. Both shadow and color use the same deformation.
 item.instance.surface.w=.001f+(std::isfinite(back)?std::clamp(back,0.f,.35f):0);
 if(ripple.x>0 && std::isfinite(ripple.x) && std::isfinite(ripple.y) && std::isfinite(ripple.z) &&
    std::isfinite(profile.x) && std::isfinite(profile.y) && std::isfinite(profile.z) && std::isfinite(profile.w)) {
  item.instance.surface.z=std::clamp(profile.x,-.10f,.10f);
  item.instance.surface.w=.001f+std::clamp(profile.y,0.f,.16f);
  // Cloth deflection occupies only the fractional part. Use the integer
  // part as a one-based palette address, including in the shadow pass.
  if(item.instance.surface.y>1.5f)item.instance.surface.w+=1.f+float(attachmentBody_);
  item.instance.normal._41=std::clamp(profile.z,-.20f,.20f);
  item.instance.normal._42=std::clamp(profile.w,0.f,.39f);
  item.instance.normal._43=std::clamp(ripple.x,0.f,.04f);
  item.instance.normal._14=ripple.y;item.instance.normal._24=std::clamp(ripple.z,-.055f,.055f);
 } else {
  item.instance.normal._41=item.instance.surface.z;
  item.instance.normal._42=item.instance.surface.w-.001f;
  item.instance.normal._43=0;
  item.instance.surface.z*=.25f;item.instance.surface.w=.001f+(item.instance.surface.w-.001f)*.25f;
  item.instance.normal._14=item.instance.normal._24=0;
 }
 // Undeformed shoulder orientation is in the object matrix. The free sheet
 // progressively sheds torso pitch and axial rotation towards the hem.
 item.instance.normal._34=std::isfinite(chestTurn)?std::clamp(chestTurn,-1.15f,1.15f):0.f;
 item.instance.normal._44=std::isfinite(pitch)?std::clamp(pitch,-.56f,.75f):0.f;
 // Opaque cloth has no opacity channel to animate. Pass the actual cut
 // independently of dye colour, so heraldry cannot change with the tint.
 if(cut<atlas::Cut::Count && item.instance.surface.y>1.5f)
   item.instance.color.w=float(1+unsigned(cut))*(quiver?-1.f:1.f);
 item.radius+=.54f; // Covers hem bend, side lag, twist and flutter together.
}
void Renderer::DrawBow(visual::Mesh mesh,const XMMATRIX& transform,float draw,float arrow,float pull,XMFLOAT2 nockShift) {
 Queue(mesh,transform,{1,1,1,1},visual::Material::Count,visual::ShadowMode::Cast,2);
 auto& item=world_[unsigned(mesh)].back();
 item.instance.surface.z=std::isfinite(draw)?std::clamp(draw,0.f,1.f):0;
 // (-3,-2) is reserved for archery, separate from hands (-2) and faces (<=-3).
 item.instance.surface.w=-2.1f-.8f*(std::isfinite(arrow)?std::clamp(arrow,0.f,1.f):1);
 // The two authored bows have different working lengths. Share the actual
 // tip span with string/limb deformation in color and both shadow passes.
 item.instance.normal._41=(mesh==visual::Mesh::OldScoutBow||mesh==visual::Mesh::OldScoutBowLow)?.57f:.64f;
 item.instance.normal._42=std::isfinite(pull)&&pull>=-.07f?std::clamp(pull,-.07f,.85f):.40f*item.instance.surface.z;
 item.instance.normal._43=std::isfinite(nockShift.x)?std::clamp(nockShift.x,-.7f,.7f):0;
 item.instance.normal._44=std::isfinite(nockShift.y)?std::clamp(nockShift.y,-.45f,.45f):0;
 item.radius+=1.2f; // Covers forward draw plus the lifting nock's lateral/vertical travel.
}
void Renderer::DrawCoatPanel(visual::Mesh mesh,XMFLOAT3 hem,XMFLOAT3 waist,XMFLOAT3 knee,float width,float depth,XMFLOAT3 facing,const XMFLOAT4& paint) {
 DrawMeshBetween(mesh,hem,waist,width,depth,paint,visual::Material::Count,facing);
 auto& item=world_[unsigned(mesh)].back();
 XMStoreFloat3(&knee,XMVector3TransformCoord(XMLoadFloat3(&knee),XMLoadFloat4x4(&modelTransform_)));knee.y+=elevation_;
 XMFLOAT3 local;XMStoreFloat3(&local,XMVector3TransformCoord(XMLoadFloat3(&knee),XMMatrixInverse(nullptr,XMLoadFloat4x4(&item.instance.world))));
 item.instance.surface.z=std::clamp(local.y+.5f,.15f,.85f);item.instance.surface.w=-6;
 // Cloth hangs outside the leg already (the authored panel lies at z=.75).
 // Add only the knee clearance that exceeds that drape. Adding the complete
 // knee offset inflated the front into a shelf and pulled the back inward.
 // Row 3 is unused by normal transforms and carries this bounded deformation.
 const float clearance=.75f-.09f/std::max(depth,.01f);
 item.instance.normal._41=local.x;item.instance.normal._42=0;
 item.instance.normal._43=std::max(0.f,local.z-clearance);
 item.radius+=.4f;
}
void Renderer::DrawEye(const XMMATRIX& transform,const XMFLOAT3& iris,XMFLOAT2 gaze,int pattern,int pupil) {
 const float x=std::isfinite(gaze.x)?std::clamp(gaze.x,-.003f,.003f):0;
 const float y=std::isfinite(gaze.y)?std::clamp(gaze.y,-.002f,.002f):0;
 // Rotate the authored cornea with the gaze. Sliding only the iris across a
 // fixed globe disconnects its depth and wet highlight from the pupil.
 const auto rotation=XMMatrixRotationRollPitchYaw(-std::asin(y/.013875f),std::asin(x/.01535f),0);
 Queue(visual::Mesh::Eye,rotation*transform,{iris.x,iris.y,iris.z,1},visual::Material::Plain,visual::ShadowMode::Cast,1);
 auto& item=world_[unsigned(visual::Mesh::Eye)].back();
 item.instance.surface.w=-15;
 item.instance.normal._14=float(std::clamp(pattern,0,2)+1);
 item.instance.normal._24=.16f+.0032f*std::clamp(pupil,0,100);
 item.instance.normal._41=item.instance.normal._42=0;
}
// Called immediately after DrawHead. Only follicle rows in the archive
// carry root offsets. Copy the same identity to both shadow and colour draws.
void Renderer::DrawFacialHair(visual::Mesh mesh,const XMMATRIX& transform,const XMFLOAT4& tint,float expression) {
 const bool classic=mesh>=visual::Mesh::CreatorBrows0 && mesh<=visual::Mesh::CreatorBrows3;
 if((!classic && (mesh<visual::Mesh::Brow0 || mesh>visual::Mesh::Moustache3)) || !creatorCount_ || !FrameActive())return;
 auto& batch=world_[unsigned(mesh)];
 auto start=batch.size();
 DrawMeshTransformed(mesh,transform,tint,visual::Material::Hair);
 if(batch.size()==start)return;
 auto& item=batch.back();
 item.instance.surface.z=-1;
 item.instance.normal._14=float(creatorCount_);
 item.instance.normal._24=std::isfinite(expression)?std::clamp(expression,-1.f,1.f):0;
 item.instance.normal._44=creatorWeights_[creatorCount_*12-2].w;
 item.radius+=.035f;
}
void Renderer::DrawHair(visual::Mesh mesh,const XMMATRIX& transform,const XMFLOAT4& tint,
                        float length,XMFLOAT3 mid,XMFLOAT3 tip,HairFit fit) {
 if(!visual::IsCreatorHair(mesh) || mesh>visual::Mesh::PortraitHair7 || (mesh>=visual::Mesh::CreatorBrows0 && mesh<=visual::Mesh::CreatorBrows3) || !FrameActive())return;
 auto& batch=world_[unsigned(mesh)];
 const auto start=batch.size();
 DrawMeshTransformed(mesh,transform,tint,visual::Material::Hair);
 if(batch.size()==start)return;
 // Sign selects the volume normal field. Magnitude selects the lining profile.
 batch.back().instance.normal._44=(mesh>=visual::Mesh::PortraitHair0?-1.f:1.f)*float(fit);
 if(!std::isfinite(length) || length<=0)return;
 // The spare translation column/row are ignored by the 3x3 normal transform.
 // Use the same instance data for both shadow cascades and color.
 auto& item=batch.back();auto& n=item.instance.normal;
 const auto offset=[](float v){return std::isfinite(v)?std::clamp(v,-.10f,.10f):0.f;};
 n._14=offset(mid.x);n._24=offset(mid.y);n._34=offset(mid.z);
 n._41=offset(tip.x);n._42=offset(tip.y);n._43=offset(tip.z);
 item.instance.surface.z=std::clamp(length,.07f,.22f);
 item.radius+=.18f;
}
void Renderer::DrawHead(const XMMATRIX& transform,const XMFLOAT4& color,float blink,float expression,visual::Mesh mesh,const rpg::Appearance* appearance) {
 if(!visual::IsHeadMesh(mesh))mesh=visual::Mesh::Head;
 Queue(mesh,transform,color,visual::Material::Skin,visual::ShadowMode::Cast,2);
 auto& item=world_[unsigned(mesh)].back();
 item.instance.surface.z=std::isfinite(blink)?std::clamp(blink,0.f,1.f):0;
 // [-5,-3] identifies facial deformation, separate from cloth and receiver bias.
 const bool player=visual::IsFemaleHeadMesh(mesh)||mesh==visual::Mesh::Head||mesh==visual::Mesh::HeadMedium||mesh==visual::Mesh::HeadFar;
 item.instance.surface.w=(player?-12.f:-4.f)-(std::isfinite(expression)?std::clamp(expression,-1.f,1.f):0);
 item.radius+=.012f;
 if(player && appearance && appearance->Valid()) {
   if(creatorCount_>=32){error_=L"Facial identity palette exceeded";frameFailed_=true;return;}
   const auto weights=appearance->MorphWeights();std::array<float,44> active{};unsigned count=0;
   for(unsigned k=0;k<weights.size();++k)if(std::abs(weights[k])>.00001f)active[count++]=float(k*4+2)+weights[k];
   active[41]=float(appearance->browPattern);
   active[42]=appearance->skinGrain*.01f;
   active[43]=float(count);
   std::memcpy(creatorWeights_.data()+creatorCount_*12,active.data(),sizeof(active));
   creatorWeights_[creatorCount_*12+11]={appearance->weathering*.01f,appearance->freckles*.01f,appearance->rouge*.01f,appearance->lipTint*.01f};
   item.instance.normal._14=float(++creatorCount_);
   item.instance.normal._44=float(count);
   item.instance.normal._24=appearance->age*.01f;item.instance.normal._34=float(appearance->scar+1);
   item.instance.normal._41=appearance->scarAmount*.01f;item.instance.normal._42=appearance->scarBrowAmount*.01f;
   item.instance.normal._43=appearance->EyeOffset();
   item.radius+=.03f;
 }
}
unsigned Renderer::DrawBody(XMFLOAT3 position,float yaw,const visual::BodyPalette& palette,std::uint64_t actor,visual::BodyModel model,bool player) {
 if(bodyCount_>=visual::maxBodies) { error_=L"Scene exceeded the 32 skinned-body budget."; frameFailed_=true; return visual::maxBodies; }
 auto& gpu=bodyPalettes_[bodyCount_]; gpu.colors=palette.colors;
 gpu.volume=palette.volume;gpu.deformation=palette.deformation;
 // Both arm segments use raw endpoint pairs. Clear them on NPC slot reuse.
 for(unsigned i=visual::contactSlot;i<visual::contactSlot+2;++i)
  gpu.normals[i]=player?palette.normals[i]:XMFLOAT4X4{};
 // The drape grid occupies only the joint matrices. Its first two
 // corresponding normal matrices store the hanging armour contacts.
 for(unsigned i=visual::drapeSlot;i<visual::drapeSlot+2;++i)
  gpu.normals[i]=player?palette.normals[i]:XMFLOAT4X4{};
 if(player)std::copy_n(palette.joints.begin()+visual::drapeSlot,visual::drapeSlots+2,
                       gpu.joints.begin()+visual::drapeSlot);
 if(player && palette.deformation.z>0) {
  // These two entries are float4 endpoints, never transposed skin matrices.
  for(unsigned leg=0;leg<2;++leg)
   gpu.joints[visual::contactSlot+leg]=palette.joints[visual::contactSlot+leg];
 } else gpu.deformation.z=0;
 bodyActors_[bodyCount_]=actor;bodyModels_[bodyCount_]=model;
 for(unsigned bone=0;bone<visual::bodyBones;++bone) {
  auto matrix=XMLoadFloat4x4(&palette.joints[bone]),normal=XMLoadFloat4x4(&palette.normals[bone]);
  if(palette.deformation.x>0){
   auto rigid=XMMatrixRotationQuaternion(XMLoadFloat4(&palette.volume[bone].rotation));
   normal-=rigid;rigid.r[3]=matrix.r[3];matrix-=rigid;
  }
  // Volume mode uploads only the small affine residual alongside the dual
  // quaternion. This avoids four extra rigid transforms per vertex/pass.
  XMStoreFloat4x4(&gpu.joints[bone],XMMatrixTranspose(matrix));
  XMStoreFloat4x4(&gpu.normals[bone],XMMatrixTranspose(normal));
 }
 const auto bodyMesh=model==visual::BodyModel::Female?visual::Mesh::FemaleBody:visual::Mesh::Body;
 DrawMesh(bodyMesh,position,{1,1,1},{1,1,1,1},visual::Material::Cloth,yaw);
 playerBodies_[bodyCount_]=player;
 auto& item=world_[unsigned(bodyMesh)].back(); item.instance.surface.z=float(bodyCount_++);
 if(player)item.instance.surface.y=2;
 // Shader-only marker: fitted player garments use metric seams. Imported
 // preview bodies retain their own vertex material regions and coordinates.
 if(previewBodyRadius_==0) item.instance.surface.x=14;
 // Covers every solved limb/torso pose, including fully raised arms. Bounds are
 // intentionally conservative; the simulation's collision body is unchanged.
 item.radius=3.f;
 if(previewBodyRadius_>0) {
  // Frobenius norm bounds nonuniform scaling/shear of the bind sphere.
  // A weighted blend stays inside the largest transformed-joint bound.
  for(const auto& m:palette.joints) {
   const float linear=m._11*m._11+m._12*m._12+m._13*m._13+m._21*m._21+m._22*m._22+m._23*m._23+m._31*m._31+m._32*m._32+m._33*m._33;
   const float translation=std::sqrt(m._41*m._41+m._42*m._42+m._43*m._43);
   item.radius=std::max(item.radius,previewBodyRadius_*std::sqrt(linear)+translation);
  }
 }
 item.body=255;
 return bodyCount_-1;
}
void Renderer::DrawAtlasPiece(atlas::Cut cut,atlas::Piece piece,unsigned body,const XMMATRIX& transform,const XMFLOAT4& paint) {
 if(body>=bodyCount_ || cut>=atlas::Cut::Count || piece>=atlas::Piece::Count) {error_=L"Invalid VI garment owner.";frameFailed_=true;return;}
 const auto slot=atlas::Slot(cut,bodyModels_[body]==visual::BodyModel::Female,piece);
 Queue(visual::Mesh(slot),transform,paint,visual::Material::Count,visual::ShadowMode::Cast,2);
 auto& item=world_[slot].back();
 if(piece==atlas::Piece::Yoke)item.instance.normal._14=5.f; // fitted mantle, shared by colour and shadow
 item.body=std::uint8_t(body);item.instance.surface.z=float(body);item.radius=3.f;
}
void Renderer::DrawGarment(visual::Mesh mesh,unsigned body,const XMMATRIX& transform,const XMFLOAT4& paint,float side,float back,float hem) {
 if(body>=bodyCount_ || !visual::IsGarmentMesh(mesh)) {error_=L"Invalid skinned garment owner.";frameFailed_=true;return;}
 const bool belt=mesh>=visual::Mesh::OldWarriorBelt && mesh<=visual::Mesh::OldMageBeltLow;
 if(!visual::IsCampaignClothing(mesh) && bodyModels_[body]==visual::BodyModel::Female)mesh=femaleart::GarmentMesh(mesh);
 Queue(mesh,transform,paint,visual::Material::Count,visual::ShadowMode::Cast,2);
 auto& item=world_[unsigned(mesh)].back();item.body=std::uint8_t(body);
 if(mesh>=visual::Mesh::StewardApron && mesh<=visual::Mesh::KeeperStoleLightLow)
   item.instance.normal._14=6.f;
 // The campaign overgarments were fitted to the outside of the VI tunic.
 // Use the same skin path as that tunic, without the undercoat inset.
 item.instance.surface.z=float(body);item.instance.surface.w=visual::IsCampaignClothing(mesh)?0.f:-8.f;
 // This component isn't used by the normal transform (direction w=0).
 item.instance.normal._44=belt?2.f:1.f;
 item.instance.normal._41=std::isfinite(side)?std::clamp(side,-.07f,.07f):0;
 item.instance.normal._42=std::isfinite(back)?std::clamp(back,0.f,.08f):0;
 item.instance.normal._43=std::clamp(hem,.25f,.8f);item.radius=3.f;
}
void Renderer::DrawBoot(unsigned side,unsigned body,const XMMATRIX& transform,const XMFLOAT4& color,float flex) {
 if(body>=bodyCount_ || side>1) {error_=L"Invalid skinned boot owner.";frameFailed_=true;return;}
 const auto mesh=visual::Mesh(unsigned(bodyModels_[body]==visual::BodyModel::Female?visual::Mesh::BootFemaleLeft:visual::Mesh::BootMaleLeft)+side*2);
 Queue(mesh,transform,color,visual::Material::Count,visual::ShadowMode::Cast,2);
 auto& item=world_[unsigned(mesh)].back();item.body=std::uint8_t(body);
 item.instance.surface.z=float(body);item.radius=3.f;
 item.instance.surface.w=-17;
 item.instance.normal._41=std::isfinite(flex)?std::clamp(flex,0.f,visual::Sole::maxFlex):0;
 item.instance.normal._42=visual::Sole::hinge;
 item.instance.normal._43=visual::Sole::span;
 item.instance.normal._44=bodyModels_[body]==visual::BodyModel::Female?2.f:1.f;
}
void Renderer::DrawHand(const XMMATRIX& transform,const visual::HandPalette& palette,bool mirrored,const XMFLOAT4& color,visual::Material material) {
 if(handCount_>=visual::maxHands) { error_=L"Scene exceeded the 64 skinned-hand budget."; frameFailed_=true; return; }
 auto& gpu=handPalettes_[handCount_];
 for(unsigned bone=0;bone<visual::handBones;++bone)
  XMStoreFloat4x4(&gpu.joints[bone],XMMatrixTranspose(XMLoadFloat4x4(&palette.joints[bone])));
 const auto mesh=mirrored?visual::Mesh::HandMirrored:visual::Mesh::Hand;
 Queue(mesh,transform,color,material,visual::ShadowMode::Cast);
 auto& item=world_[unsigned(mesh)].back(); item.instance.surface.z=float(handCount_++);
 // Finger triangles are much smaller than a PCF footprint. Avoid projecting
 // their receiver planes across neighboring fingers, while retaining shade.
 item.instance.surface.w=-2;
 // Covers opened and curled fingers; hand frames are rigid, in world metres.
 item.radius=.23f;
}
void Renderer::DrawSegment(const XMFLOAT3& from,const XMFLOAT3& to,float width,float depth,
 const XMFLOAT4& color,visual::Material material) {
 DrawMeshBetween(visual::Mesh::Limb,from,to,width,depth,color,material);
}
void Renderer::DrawMeshBetween(visual::Mesh mesh,const XMFLOAT3& from,const XMFLOAT3& to,float width,float depth,
 const XMFLOAT4& color,visual::Material material,XMFLOAT3 facing) {
 const auto delta=XMLoadFloat3(&to)-XMLoadFloat3(&from);
 const float length=XMVectorGetX(XMVector3Length(delta));
 if (length<.001f || width<=0 || depth<=0) return;
 const auto up=delta/length;
 auto right=XMVector3Cross(up,XMLoadFloat3(&facing));
 if (XMVectorGetX(XMVector3LengthSq(right))<.0001f)
   right=XMVector3Cross(up,std::abs(XMVectorGetX(up))<.9f?XMVectorSet(1,0,0,0):XMVectorSet(0,1,0,0));
 right=XMVector3Normalize(right);
 const auto forward=XMVector3Cross(right,up);
 const XMMATRIX basis(right,up,forward,XMVectorSet(0,0,0,1));
 Queue(mesh,XMMatrixScaling(width,length,depth)*basis*
  XMMatrixTranslation((from.x+to.x)*.5f,(from.y+to.y)*.5f,(from.z+to.z)*.5f),color,material);
}
void Renderer::DrawStaticScene(visual::StaticScene& scene,const std::function<void()>& emit) {
 if(!frameActive_ && scene.batches_)return;
 // A single recorded world owns all immutable casters in ordinary gameplay.
 // Combined submissions keep the original order and use full key comparison.
 if(frameActive_ && scenery_.source) {
  if(scenery_.deferred)ReplayScenery(false);
  scenery_.source.reset();scenery_.multiple=true;
 }
 if (!scene.batches_) {
  std::array<std::size_t,meshCount> starts{};
  for (unsigned mesh=0;mesh<meshCount;++mesh) starts[mesh]=world_[mesh].size();
  emit();
  auto recorded=std::make_shared<Scenery>();
  for (unsigned mesh=0;mesh<meshCount;++mesh){
   const bool fixed=!visual::IsBodyMesh(visual::Mesh(mesh)) && !visual::IsSkinnedBoot(visual::Mesh(mesh)) && !visual::IsGarmentMesh(visual::Mesh(mesh)) &&
     !visual::IsHandMesh(visual::Mesh(mesh)) && !authored::Animated(mesh) && !atlas::IsMesh(mesh);
   for(std::size_t i=starts[mesh];i<world_[mesh].size();++i) {
    auto& item=world_[mesh][i];
    if(fixed && RigidSurface(item.instance.surface))item.reserved|=2;
   }
   (*recorded)[mesh].assign(world_[mesh].begin()+starts[mesh],world_[mesh].end());
   // During startup only record CPU instances. No draw or extra Present,
   // and keep the queue capacity for the first interactive frame.
   if(!frameActive_)world_[mesh].resize(starts[mesh]);
  }
  scene.batches_=std::move(recorded);
  if(frameActive_ && !scenery_.multiple)scenery_.source=scene.batches_;
  return; // The initial draws are already queued, exactly once.
 }
 if(!scenery_.multiple && !portrait_) {
  scenery_.source=scene.batches_;
  for(unsigned mesh=0;mesh<meshCount;++mesh)scenery_.starts[mesh]=world_[mesh].size();
  scenery_.deferred=true;
  return;
 }
 for (unsigned mesh=0;mesh<meshCount;++mesh) {
  const auto& batch=(*scene.batches_)[mesh];
  world_[mesh].insert(world_[mesh].end(),batch.begin(),batch.end());
 }
}
void Renderer::ReplayScenery(bool filter) {
 scenery_.deferred=false;
 const auto& source=*scenery_.source;
 if(!filter) {
  for(unsigned mesh=0;mesh<meshCount;++mesh) {
   const auto& records=source[mesh];
   if(!records.empty())world_[mesh].insert(world_[mesh].begin()+scenery_.starts[mesh],records.begin(),records.end());
  }
  return;
 }
 // One byte per source record, in original mesh order. A camera override
 // after DrawStaticScene must affect this frame, including the near light.
 const bool sameSource=visibilitySource_.lock()==scenery_.source;
 const bool sameFar=sameSource && !std::memcmp(&visibilityFar_,&shadowProjection_[0],sizeof(visibilityFar_));
 const bool sameNear=sameSource && !std::memcmp(&visibilityNear_,&shadowProjection_[1],sizeof(visibilityNear_));
 const bool sameCamera=sameSource && !std::memcmp(&visibilityCamera_,&viewProjection_,sizeof(visibilityCamera_));
 if(!sameSource) {
  std::size_t count=0;
  for(const auto& batch:source)count+=batch.size();
  sceneryMasks_.resize(count);
 }
 ++shadowCacheStats_.replayHits;
 const bool sameView=sameFar && sameNear && sameCamera;
 if(sameView)++shadowCacheStats_.reusedViews;
 const visual::Frustum farLight(shadowProjection_[0]),nearLight(shadowProjection_[1]),camera(viewProjection_);
 std::size_t index=0;
 for(unsigned mesh=0;mesh<meshCount;++mesh) {
  const auto& records=source[mesh];
  if(records.empty())continue;
  auto& batch=world_[mesh];
  const auto suffix=batch.size();
  for(const auto& item:records) {
   auto& mask=sceneryMasks_[index++];
   // Only independent, rigid records keep identical bounds through LOD.
   // Cloth, actors and attachments stay on the regular visibility path.
   constexpr std::uint8_t live=0xff;
   if(!sameView) {
    if((item.reserved&2) && item.body==255 && item.reserved<4) {
     const bool casts=item.instance.surface.y!=0;
     if(!sameFar)mask=std::uint8_t((mask&6u)|(casts && farLight.VisibleSphere(item.center,item.radius)?1:0));
     if(!sameNear)mask=std::uint8_t((mask&5u)|(casts && nearLight.VisibleSphere(item.center,item.radius)?2:0));
     if(!sameCamera)mask=std::uint8_t((mask&3u)|(camera.VisibleSphere(item.center,item.radius)?4:0));
    }else mask=live;
   }
   // The far layer is already resident. Offscreen near casters must
   // survive because they can still cast onto a visible receiver.
   if(!(mask&6u)) {
    ++shadowCacheStats_.filteredRecords;
    if(mask)++shadowCacheStats_.skippedUploads;
    continue;
   }
   batch.push_back(item);
   batch.back().visibility=mask==live?0:mask;
  }
  if(suffix!=scenery_.starts[mesh])
   std::rotate(batch.begin()+scenery_.starts[mesh],batch.begin()+suffix,batch.end());
 }
 visibilitySource_=scenery_.source;
 visibilityCamera_=viewProjection_;visibilityNear_=shadowProjection_[1];visibilityFar_=shadowProjection_[0];
}
bool Renderer::FlushWorld() {
 if(!FrameActive())return false;
 using Clock=std::chrono::steady_clock;
 const bool measure=measureWorldPreparation_ && !portrait_;
 const auto started=measure?Clock::now():Clock::time_point{};
 bool cacheFar=!portrait_ && staticShadowCacheEnabled_;
 const bool filtered=scenery_.deferred && sceneryFiltering_ && cacheFar && shadowVisibility_ &&
   staticShadowValid_ && !staticShadowKeys_.empty() && shadowSource_.lock()==scenery_.source &&
   !std::memcmp(&staticShadowProjection_,&shadowProjection_[0],sizeof(staticShadowProjection_));
 if(scenery_.deferred)ReplayScenery(filtered);
 const auto source=std::move(scenery_.source);
 scenery_.multiple=false;
 if (std::all_of(world_.begin(),world_.end(),[](const auto& batch) { return batch.empty(); })) {
  DrawSky(); return true;
 }
 // The far light uses immutable source geometry at full authored detail.
 // Camera LOD still controls color and near shadows, but cannot change this
 // depth cache. Compare source order BEFORE redistributing camera LOD batches.
 std::size_t shadowKeyCount=0;
 if(cacheFar && !filtered) {
  if(std::memcmp(&staticShadowProjection_,&shadowProjection_[0],sizeof(staticShadowProjection_))!=0)staticShadowValid_=false;
  const visual::Frustum light(shadowProjection_[0]);
  for(unsigned mesh=0;mesh<meshCount;++mesh)for(const auto& item:world_[mesh])
   if((item.reserved&2) && item.instance.surface.y!=0 && light.VisibleSphere(item.center,item.radius)) {
    if(shadowKeyCount==staticShadowKeys_.size()) {
     staticShadowValid_=false;staticShadowKeys_.push_back({mesh,item.instance.world});++shadowCacheStats_.keyUpdates;
    }else{
     auto& key=staticShadowKeys_[shadowKeyCount];
     if(key.mesh!=mesh || std::memcmp(&key.world,&item.instance.world,sizeof(key.world))!=0) {
      staticShadowValid_=false;key={mesh,item.instance.world};++shadowCacheStats_.keyUpdates;
     }
    }
    ++shadowKeyCount;
   }
  if(shadowKeyCount!=staticShadowKeys_.size()){staticShadowValid_=false;staticShadowKeys_.resize(shadowKeyCount);}
  cacheFar=shadowKeyCount!=0;
  shadowSource_=source;
 }
 // Choose only once the final camera is known: captures can override it after
 // queueing. A body's color and both shadow passes share the selected mesh.
 std::array<unsigned,visual::maxBodies> bodyLevels{};
 const auto& camera=viewProjection_;
 const float projectionScale=std::sqrt(camera._12*camera._12+camera._22*camera._22+camera._32*camera._32);
 for(const auto baseMesh:{visual::Mesh::Body,visual::Mesh::FemaleBody}) {
 auto& bodies=world_[unsigned(baseMesh)];std::size_t kept=0;
 for(const auto& item : bodies) {
  const auto p=item.center;
  const float depth=p.x*camera._14+(p.y+.9f)*camera._24+p.z*camera._34+camera._44;
  // Behind-eye casters still affect the shadow maps. Use radial distance there
  // instead of promoting every distant, offscreen body to maximum detail.
  const float distance=depth>.1f?depth:std::sqrt((p.x-eye_.x)*(p.x-eye_.x)+(p.y+.9f-eye_.y)*(p.y+.9f-eye_.y)+(p.z-eye_.z)*(p.z-eye_.z));
  const float pixels=1.8f*visual::ModelScale(bodyModels_[unsigned(item.instance.surface.z)])*projectionScale*height_*.5f/std::max(.1f,distance);
  const auto level=portrait_ || !bodyLodEnabled_?0:bodyLodHistory_.Select(bodyActors_[unsigned(item.instance.surface.z)],pixels);
  bodyLevels[unsigned(item.instance.surface.z)]=level;
  if(!portrait_) ++bodyLodCounts_[level];
  if(level) world_[unsigned(baseMesh)+level].push_back(item);
  else bodies[kept++]=item;
 }
 bodies.resize(kept);
 }
 // Resolve attachments from the same owner decision, before any color/shadow
 // culling. Scenery has no owner, even when it reuses a character mesh shape.
 if(!portrait_ && attachmentLodEnabled_) for(unsigned mesh=0;mesh<meshCount;++mesh) {
  auto& batch=world_[mesh]; std::size_t retained=0;
  for(std::size_t i=0;i<batch.size();++i) {
   const auto& item=batch[i];
   const auto level=item.body<bodyCount_?bodyLevels[item.body]:0;
   if(level>item.maxDetail) { ++attachmentLodCounts_[1]; continue; }
   const auto replacement=atlas::IsMesh(mesh) && level?visual::Mesh(atlas::Reduced(mesh)):visual::AttachmentMesh(visual::Mesh(mesh),level);
   if(unsigned(replacement)!=mesh) {
    // Keep bounds conservative even if a reduced ring samples a larger radius.
    auto reduced=item;
    reduced.radius*=std::max(1.f,meshes_[unsigned(replacement)].radius/std::max(.0001f,meshes_[mesh].radius));
    reduced.body=255; world_[unsigned(replacement)].push_back(reduced); ++attachmentLodCounts_[0];
   } else {
    if(retained!=i) batch[retained]=item;
    ++retained;
   }
  }
  batch.resize(retained);
 }
 // Resolve LOD after replaying cached scenery, against this frame's camera.
 for(unsigned a=0;a<authored::assetCount;++a) {
  const unsigned slot=authored::firstMesh+a*authored::lodCount;
  auto& batch=world_[slot];std::size_t retained=0;
  for(const auto& item:batch) {
   const auto p=item.center;
   const float distance=std::sqrt((p.x-eye_.x)*(p.x-eye_.x)+(p.y-eye_.y)*(p.y-eye_.y)+(p.z-eye_.z)*(p.z-eye_.z));
   const float pixels=item.radius*2*projectionScale*height_*.5f/std::max(.1f,distance);
   // Dense crowns need not promote 90k-triangle leaf geometry merely because
   // their bounding sphere is tall. Keep authored LODs; change only selection.
   const bool tree=a>=unsigned(authored::Asset::Oak) && a<=unsigned(authored::Asset::DeadTree);
   const unsigned requested=(item.reserved&1) || portrait_?0:authored::SelectLod(pixels*(tree?.55f:1.f));
   const unsigned costume=item.reserved>>2;
   const unsigned level=FittedBodyLevel(authored::Asset(a),requested,costume!=0);
   if(costume) {
    const auto fitting=atlas::Slot(atlas::Frontier(costume-1))+std::min(level,atlas::lods-1);
    world_[fitting].push_back(item);
   }
   if(level) world_[slot+level].push_back(item);else batch[retained++]=item;
  }
  batch.resize(retained);
 }
 struct Batch { unsigned mesh; UINT first,count; };
 constexpr unsigned colorPass=visual::shadowLayers,passCount=colorPass+1;
 // This mask order gives each pass at most two contiguous ranges per mesh.
 // A shared object occupies one upload slot, regardless of how many passes use it.
 constexpr unsigned maskOrder[]={1,3,7,5,4,6,2};
 static_assert(passCount==3,"Visibility ordering assumes two shadow passes and one color pass.");
 std::array<std::array<Batch,meshCount*2>,passCount> passes{};
 std::array<unsigned,passCount> batchCounts{};
 // The world has already flushed at BeginPortrait. Its near slice is rebuilt
 // on every world submission, so the stage can borrow it without allocating
 // another depth map or touching the reusable far cache and its keys.
 const bool stage=portrait_ && stageLit_;
 // The compact equipment view borrows stage lighting and strand AA only.
 // Leave both world cascades intact and avoid another shadow submission.
 const unsigned firstPass=stage && stageLight_.selfShadow?1u:portrait_?colorPass:0u;
 const auto& detail=stage?stageProjection_:shadowProjection_[1];
 const std::array<visual::Frustum,passCount> frusta={visual::Frustum(shadowProjection_[0]),
   visual::Frustum(detail),visual::Frustum(viewProjection_)};
 instanceScratch_.clear();
 farCasters_.clear();
 const bool reuseFar=cacheFar && staticShadowValid_;
 const visual::DetailCoverage coverage(shadowProjection_[1]);
 bool detailOnly=cacheFar && shadowVisibility_;
 std::uint64_t staticTriangles=0;
 const auto sourceMesh=[](unsigned mesh) {
   return authored::firstMesh+(mesh-authored::firstMesh)/authored::lodCount*authored::lodCount;
 };
 const auto& sun=visual::daylightSun;
 const XMFLOAT3 awayFromLight{-sun.x,-sun.y,-sun.z};
 // Enclose the four-tap-wide PCF footprint, receiver normal bias and
 // rasterization at the coarsest (360 m) shadow grid. Near uses the same sun.
 constexpr float guard=5.f*visual::wideShadowSpan/visual::shadowSize+.5f;
 // Between close and field LOD the original control surface is sufficient.
 // Decide per visible batch, so actors of the same kind stay instanced.
 std::array<bool,meshCount> closeSurface{};
 const float closeDistance=projectionScale*height_*.5f/155.f;
 for (unsigned mesh=0;mesh<meshCount;++mesh) {
  std::array<UINT,8> counts{},offsets{};
  for (auto& item : world_[mesh]) {
   if(!filtered || !item.visibility) {
    item.visibility=0;
    for (unsigned pass=firstPass;pass<passCount;++pass) {
     if (pass<colorPass && item.instance.surface.y==0) continue;
     if (frusta[pass].VisibleSphere(item.center,item.radius))
       item.visibility|=1u<<pass;
    }
   }
   // Refine the sphere only for rigid scenery. The wide cache may substitute
   // another LOD, so its visibility must never depend on this box.
   if(shadowVisibility_ && !portrait_ && (item.reserved&2) && (item.visibility&6u)
       && meshes_[mesh].count>=384 && item.instance.surface.z!=-30) {
    const auto& range=meshes_[mesh];
    if((item.visibility&4u) && !frusta[colorPass].VisibleBox(range.center,range.half,item.instance.world)) {
     shadowCacheStats_.culledColorTriangles+=range.count/3;
     item.visibility&=~4u;
    }
    if((item.visibility&6u)==2u && !frusta[1].VisibleBox(range.center,range.half,item.instance.world)) {
     shadowCacheStats_.culledTriangles+=range.count/3;
     item.visibility&=~2u;
    }
   }
   if(detailOnly && (item.visibility&4u) && !coverage.ReceiverSafe(item.center,item.radius)) {
    // A high ridge or a deep valley can fall beyond the near light's depth
    // range. One possible receiver there restores the full wide pass.
    const auto& range=meshes_[mesh];
    const bool rigid=(item.reserved&2) || mesh==unsigned(visual::Mesh::Terrain)
                      || mesh==unsigned(visual::Mesh::Cliff) || mesh==unsigned(visual::Mesh::Box);
    const auto& tag=item.instance.surface;
    detailOnly=rigid && tag.w==0 && tag.z!=-30 && tag.z!=-20 &&
               coverage.RigidReceiverSafe(range.center,range.half,item.instance.world);
   }
   if(shadowVisibility_ && !portrait_ && item.visibility && !(item.visibility&(1u<<colorPass))) {
    const bool immutable=(item.reserved&2)!=0;
    // Never clip the immutable wide map to today's camera. A camera turn
    // can expose a receiver next frame without invalidating that map.
    const unsigned live=immutable?(item.visibility&2u):item.visibility;
    if(live && !frusta[colorPass].IntersectsSweep(item.center,item.radius+guard,awayFromLight)) {
     shadowCacheStats_.culledTriangles+=std::uint64_t(meshes_[mesh].ShadowIndices()/3)*((live&1)+(live>>1));
     item.visibility&=~live;
    }
    if(immutable && reuseFar && item.visibility==1)item.visibility=0;
    if(!item.visibility)++shadowCacheStats_.skippedUploads;
   }
   if(meshes_[mesh].control.count && (item.visibility&(1u<<colorPass)) && !closeSurface[mesh]) {
     const float dx=item.center.x-eye_.x,dy=item.center.y-eye_.y,dz=item.center.z-eye_.z;
     closeSurface[mesh]=portrait_ || (item.reserved&1) || !attachmentLodEnabled_ ||
                        dx*dx+dy*dy+dz*dz<closeDistance*closeDistance;
   }
   ++counts[item.visibility];
  }
  UINT end=static_cast<UINT>(instanceScratch_.size());
  for (unsigned mask : maskOrder) {
   const UINT start=end,count=counts[mask]; offsets[mask]=start;
   if (count>maxInstances-end) { error_=L"Scene exceeded the "+std::to_wstring(maxInstances)+L" visible-instance budget."; return false; }
   end+=count;
   if (!count) continue;
   for (unsigned pass=0;pass<passCount;++pass) if (mask&(1u<<pass)) {
    auto& used=batchCounts[pass];
    if (used && passes[pass][used-1].mesh==mesh && passes[pass][used-1].first+passes[pass][used-1].count==start)
      passes[pass][used-1].count+=count;
    else passes[pass][used++]={mesh,start,count};
   }
  }
  if(end>instanceScratch_.capacity()) {
   unsigned room=instanceCapacity_;
   while(room<end)room=std::min(maxInstances,room*2);
   instanceScratch_.reserve(room);
  }
  instanceScratch_.resize(end);
  if(!portrait_)farCasters_.resize(end);
  // Stable counting scatter preserves the old mask/mesh draw order in one scan.
  for (const auto& item : world_[mesh]) if (item.visibility){
    const auto index=offsets[item.visibility]++;instanceScratch_[index]=item.instance;
    // Only immutable unskinned scenery enters this cache. Character palettes
    // and deforming attachments remain dynamic even inside a StaticScene.
    if(!portrait_) {
     // Keep the original visibility mask and colour draw order. Defer the
     // decision until all potential shadow receivers have been examined.
     if(item.reserved&2)farCasters_[index]=mesh>=authored::firstMesh && !(item.reserved&1)?
       FarCaster::FixedSource:FarCaster::Fixed;
     else farCasters_[index]=detailOnly && (item.visibility&3u)==3u &&
       coverage.ContainsCaster(item.center,item.radius)?FarCaster::DetailCandidate:FarCaster::Live;
    }
  }
 }
 // A dynamic-only scene has nothing to reuse; retain the cheap original clear.

 if(!portrait_){
  staticShadowBatches_.clear();dynamicShadowBatches_.clear();
  for(unsigned b=0;b<batchCounts[0];++b){
   const auto& batch=passes[0][b];
   for(UINT first=batch.first;first<batch.first+batch.count;){
    const auto kind=farCasters_[first];UINT end=first+1;
    while(end<batch.first+batch.count && farCasters_[end]==kind)++end;
    const unsigned mesh=kind==FarCaster::FixedSource?sourceMesh(batch.mesh):batch.mesh;
    const auto triangles=std::uint64_t(meshes_[mesh].ShadowIndices()/3)*(end-first);
    if(kind==FarCaster::DetailCandidate && detailOnly)shadowCacheStats_.detailOnlyTriangles+=triangles;
    else if(kind==FarCaster::Live || kind==FarCaster::DetailCandidate)dynamicShadowBatches_.push_back({mesh,first,end-first});
    else if(!reuseFar) {
     staticShadowBatches_.push_back({mesh,first,end-first});
     staticTriangles+=triangles;
    }
    first=end;
   }
  }
  // Source keys were compared before camera LOD selection. Stable frames do
  // not rewrite them; source geometry/transform/removal still invalidate.
 }
 // Shadow-only/fully culled scenes do not consume surface cloud lighting.
 if(measure)shadowCacheStats_.prepareMs+=std::chrono::duration<double,std::milli>(Clock::now()-started).count();
 visual::TransientLightBlock combatLightBlock{};
 if(!portrait_) {
  if(combatLightingEnabled_)combatLightBlock=combatLights_.Block();
  combatLightBlock.count.y=night_;combatLightBlock.searchBeams=searchBeams_;
  combatLightBlock.canopyPlayer=canopyPlayer_;combatLightBlock.canopyOpponent=canopyOpponent_;
  soleContacts_.Write(combatLightBlock);
 }
 context_->UpdateSubresource(combatLightConstants_.Get(),0,nullptr,&combatLightBlock,0,0);
 context_->PSSetConstantBuffers(shader::slot::lights,1,combatLightConstants_.GetAddressOf());
 if (!portrait_ && batchCounts[colorPass]) PrepareCloudLight();
 if (!instanceScratch_.empty()) {
  if(instanceScratch_.size()>instanceCapacity_) {
   // The visibility checks above run before allocation. Grow just once
   // after all mesh batches have been counted, without dropping a caster.
   unsigned next=instanceCapacity_;
   while(next<instanceScratch_.size())next=std::min(maxInstances,next*2);
   D3D11_BUFFER_DESC desc{};
   instances_->GetDesc(&desc);
   desc.ByteWidth=next*sizeof(Instance);
   ComPtr<ID3D11Buffer> expanded;
   if(!Check(device_->CreateBuffer(&desc,nullptr,expanded.GetAddressOf()),L"Grow scene instance buffer"))return false;
   instances_=std::move(expanded);
   instanceCapacity_=next;
  }
  D3D11_MAPPED_SUBRESOURCE mapped{};
  if (!Check(context_->Map(instances_.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped),L"Upload scene instances")) return false;
  std::memcpy(mapped.pData,instanceScratch_.data(),instanceScratch_.size()*sizeof(Instance));
  context_->Unmap(instances_.Get(),0);
 }
 if(bodyCount_) {
  // Structured storage keeps 32 actors with 32 joints beyond the 64 KiB cbuffer limit.
  const D3D11_BOX used{0,0,0,UINT(bodyCount_*sizeof(visual::BodyPalette)),1,1};
  context_->UpdateSubresource(skinConstants_.Get(),0,&used,bodyPalettes_.data(),0,0);
 }
 BindResources(RenderBindings::Stage::Vertex,shader::texture::body,1,skinPaletteView_.GetAddressOf());
 BindResources(RenderBindings::Stage::Vertex,shader::texture::blendWeights,1,blendWeightView_.GetAddressOf());
 BindResources(RenderBindings::Stage::Pixel,shader::texture::body,1,skinPaletteView_.GetAddressOf());
 if(creatorCount_)context_->UpdateSubresource(creatorWeightBuffer_.Get(),0,nullptr,creatorWeights_.data(),0,0);
 context_->VSSetConstantBuffers(shader::slot::creator,1,creatorWeightBuffer_.GetAddressOf());
 BindResources(RenderBindings::Stage::Vertex,shader::texture::creatorDeltas,1,creatorDeltaView_.GetAddressOf());
 ID3D11ShaderResourceView* creatorMaps[]={creatorTextures_[0].Get(),creatorTextures_[1].Get(),creatorTextures_[2].Get()};
 BindResources(RenderBindings::Stage::Pixel,shader::texture::creatorColor,3,creatorMaps);
 // Close leaf and needle shells share coverage with the detail depth pass.
 BindResources(RenderBindings::Stage::Pixel,shader::texture::materials,1,materialView_.GetAddressOf());
 BindSamplers(RenderBindings::Stage::Pixel,shader::sampler::surface,1,surfaceSampler_.GetAddressOf());
 BindSamplers(RenderBindings::Stage::Pixel,shader::sampler::font,1,fontSampler_.GetAddressOf());
 if(handCount_) {
  D3D11_MAPPED_SUBRESOURCE mapped{};
  if(!Check(context_->Map(handConstants_.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped),L"Upload hand palettes")) return false;
  std::memcpy(mapped.pData,handPalettes_.data(),handCount_*sizeof(visual::HandPalette));
  context_->Unmap(handConstants_.Get(),0);
 }
 context_->VSSetConstantBuffers(shader::slot::hands,1,handConstants_.GetAddressOf());
 ID3D11Buffer* buffers[]={vertices_.Get(),instances_.Get(),skinWeights_.Get()};
 const UINT strides[]={sizeof(Vertex),sizeof(Instance),sizeof(shader::JointStream)},offsets[]={0,0,0};
 context_->IASetVertexBuffers(0,3,buffers,strides,offsets);
 DXGI_FORMAT indexFormat=DXGI_FORMAT_UNKNOWN;
 context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
 context_->OMSetDepthStencilState(depthOn_.Get(),0);
 context_->OMSetBlendState(nullptr,nullptr,0xffffffff);
 if(!portrait_)gpuTimer_.Mark(context_.Get(),GpuBoundary::Setup);
 for (unsigned pass=firstPass;pass<passCount;++pass) {
  const bool shadowPass=pass<colorPass;
  if (shadowPass) {
   if(!BindTargets(0,nullptr,shadowDepth_[pass].Get()))return false;
   if(pass!=0 || !cacheFar)context_->ClearDepthStencilView(shadowDepth_[pass].Get(),D3D11_CLEAR_DEPTH,1,0);
  }
  Constants data{}; data.atmosphere.x=atmospherePhase_;
  const auto& projection=shadowPass?(pass==1?detail:shadowProjection_[0]):viewProjection_;
  XMStoreFloat4x4(&data.wvp,XMMatrixTranspose(XMLoadFloat4x4(&projection)));
  for (unsigned layer=0;layer<visual::shadowLayers;++layer)
   XMStoreFloat4x4(&data.shadowVP[layer],XMMatrixTranspose(XMLoadFloat4x4(layer==1?&detail:&shadowProjection_[0])));
  data.color={1,1,1,1}; data.eyeAndHud={eye_.x,eye_.y,eye_.z,portrait_?-1.f:0.f};
  if(stage) {
   data.eyeAndHud.w=-2;
   data.sun=stageLight_.Key();
   data.atmosphere={stageLight_.sky,stageLight_.fire,stageLight_.selfShadow?stageTexel_:0,0};
  }
  context_->UpdateSubresource(constants_.Get(),0,nullptr,&data,0,0);
  D3D11_VIEWPORT viewport{0,0,shadowPass?float(visual::shadowSize):float(width_),shadowPass?float(visual::shadowSize):float(height_),0,1};
  if (portrait_ && !shadowPass) viewport=portraitViewport_;
  context_->RSSetViewports(1,&viewport);
  context_->RSSetState(shadowPass?shadowRasterizer_.Get():rasterizer_.Get());
  if (!shadowPass) {
   if(!BindTargets(1,target_.GetAddressOf(),depth_.Get()))return false;
   ID3D11ShaderResourceView* views[]={materialView_.Get(),shadowView_.Get()};
   ID3D11SamplerState* samplers[]={surfaceSampler_.Get(),shadowSampler_.Get()};
   BindResources(RenderBindings::Stage::Pixel,shader::texture::materials,2,views); BindSamplers(RenderBindings::Stage::Pixel,shader::sampler::surface,2,samplers);
   BindResources(RenderBindings::Stage::Pixel,shader::texture::terrain,1,terrainView_.GetAddressOf());
   ID3D11ShaderResourceView* surfaces[]={surfaceViews_[0].Get(),surfaceViews_[1].Get()};
   BindResources(RenderBindings::Stage::Pixel,shader::texture::surfaceColor,2,surfaces);
   ID3D11ShaderResourceView* smallSurfaces[]={surfaceViews_[2].Get(),surfaceViews_[3].Get()};
   BindResources(RenderBindings::Stage::Pixel,shader::texture::surfaceColorSmall,2,smallSurfaces);
   BindSamplers(RenderBindings::Stage::Pixel,shader::sampler::font,1,fontSampler_.GetAddressOf());
  }
  if(!FrameActive())return false;
  bool hasFibres=false;
  const auto draw=[&](const auto& batches,unsigned count,bool strands=false,bool fibres=false){
  ID3D11VertexShader* lastVertex=nullptr;
  ID3D11InputLayout* lastLayout=nullptr;
  ID3D11PixelShader* lastPixel=nullptr;
  for (unsigned b=0;b<count;++b) {
   const auto& batch=batches[b];
   const auto& full=meshes_[batch.mesh];
   const bool cage=full.control.count && (shadowPass || !closeSurface[batch.mesh]);
   const auto& selected=cage?full.control:static_cast<const geometry::IndexRange&>(full);
   auto mesh=selected;
   const UINT fibreCount=cage?0:full.fibreCount;
   const auto kind=static_cast<visual::Mesh>(batch.mesh);
   if(strands && !visual::IsCreatorHair(kind))continue;
   if(fibres) {
     if(!fibreCount)continue;
     mesh.start+=mesh.count-fibreCount;
     mesh.count=fibreCount;
   } else if(fibreCount) {
     hasFibres=true;
     mesh.count-=fibreCount;
     if(!mesh.count)continue;
   }
   const bool cardHair=visual::IsCreatorHair(kind)||kind==visual::Mesh::Hair||kind==visual::Mesh::HairLow||visual::IsFemaleHairMesh(kind);
   // One far-cascade texel covers a whole spray. Its fixed hull is stable
   // across camera LOD changes. Resolve individual gaps on the near map.
   const bool foliage=batch.mesh==authored::Slot(authored::Asset::Pine) || batch.mesh==authored::Slot(authored::Asset::Pine,1) ||
                      batch.mesh==authored::Slot(authored::Asset::Oak);
   const bool cutout=cardHair || (foliage && pass==1);
   const unsigned skin=(visual::IsSkinnedBoot(kind)||visual::IsBodyMesh(kind)||visual::IsGarmentMesh(kind)||authored::Animated(batch.mesh)||atlas::Skinned(batch.mesh))?1:visual::IsHandMesh(kind)?2:shadowPass&&cutout?3:0;
   auto* pixel=shadowPass?(skin==3?hairShadowPixel_.Get():nullptr):pixelShader_.Get();
   bool rigid=rigidShaders_ && !portrait_ && !skin;
   bool scenery=specializedSurfaces_ && !portrait_ && !shadowPass && !skin;
   if(rigid || scenery) {
     // Mixed batches can use scenery materials while still needing the full
     // vertex shader for cloth waves or axle rotation. Check both predicates.
     bool ground=true;
     for(UINT k=0;k<batch.count;++k) {
       const auto& tag=instanceScratch_[batch.first+k].surface;
       if(!RigidSurface(tag))rigid=false;
       if(tag.w!=0 || tag.z==-31 || tag.x>float(visual::Material::Count))scenery=false;
       if(!rigid && !scenery)break;
       if(tag.x!=float(visual::Material::Ground) || tag.z!=0)ground=false;
     }
     if(scenery)pixel=ground?groundPixel_.Get():sceneryPixel_.Get();
   }
   auto* vertex=skin==3?hairShadowVertex_.Get():skin==2?(shadowPass?handShadowShader_.Get():handShader_.Get()):
     skin==1?(shadowPass?bodyShadowShader_.Get():bodyShader_.Get()):
     rigid?(shadowPass?rigidShadowShader_.Get():rigidShader_.Get()):(shadowPass?shadowShader_.Get():worldShader_.Get());
   const bool firstDraw=!lastVertex;
   if(vertex!=lastVertex) {
    auto* layout=skin==1||skin==2?bodyLayout_.Get():worldLayout_.Get();
    if(layout!=lastLayout){context_->IASetInputLayout(layout);lastLayout=layout;}
    context_->VSSetShader(vertex,nullptr,0);lastVertex=vertex;
   }
   if(firstDraw || pixel!=lastPixel) {
     context_->PSSetShader(pixel,nullptr,0);lastPixel=pixel;
   }
   const auto format=mesh.narrow?DXGI_FORMAT_R16_UINT:DXGI_FORMAT_R32_UINT;
   if(indexFormat!=format) {
    context_->IASetIndexBuffer(mesh.narrow?smallIndices_.Get():indices_.Get(),format,0);
    indexFormat=format;
   }
   // The lower detail coat uses broad cutout locks. Close fibres are
   // drawn once, separately from their opaque teeth, feet and fittings.
   const bool coat=!shadowPass && !fibres && !fibreCount &&
     batch.mesh>=atlas::Slot(atlas::Frontier::Wolf) && batch.mesh<atlas::helmet;
   if(coat)context_->OMSetBlendState(hudBlend_.Get(),nullptr,0xffffffff);
   if(!mesh.pageCount){
     context_->DrawIndexedInstanced(mesh.count,batch.count,mesh.start,full.base,batch.first);
     ++drawCalls_;
   }else{
     // Only depth survives shadow rendering. Reuse the instanced batch
     // across pages there, keeping exact order for colour and alpha.
     drawCalls_+=geometry::SubmitPages(indexPages_,selected,mesh.start-selected.start,mesh.count,shadowPass?1:batch.count,
       [&](unsigned first,unsigned length,unsigned base,unsigned instance){
         context_->DrawIndexedInstanced(length,shadowPass?batch.count:1,first,full.base+INT(base),batch.first+instance);
       });
   }
   if(coat)context_->OMSetBlendState(nullptr,nullptr,0xffffffff);
   triangles_+=mesh.count/3*batch.count;
  }
  };
  if(pass==0 && cacheFar){
   if(!reuseFar){
    if(!BindTargets(0,nullptr,staticShadowDepth_.Get()))return false;
    context_->ClearDepthStencilView(staticShadowDepth_.Get(),D3D11_CLEAR_DEPTH,1,0);
    draw(staticShadowBatches_,unsigned(staticShadowBatches_.size()));
    if(!FrameActive())return false;
    staticShadowProjection_=shadowProjection_[0];staticShadowValid_=true;
    cachedStaticTriangles_=staticTriangles;
    ++shadowCacheStats_.rebuilds;
   } else {++shadowCacheStats_.hits;shadowCacheStats_.avoidedTriangles+=cachedStaticTriangles_;}
   // The live destination was bound above to remove all SRV aliases; unbind
   // both depth views before copying the complete D32 subresource.
   if(!BindTargets(0,nullptr,nullptr))return false;
   context_->CopySubresourceRegion(shadowTexture_.Get(),0,0,0,0,staticShadowTexture_.Get(),0,nullptr);
   if(!BindTargets(0,nullptr,shadowDepth_[0].Get()))return false;
   draw(dynamicShadowBatches_,unsigned(dynamicShadowBatches_.size()));
  }else if(pass==0 && staticTriangles) {
   // Diagnostic no-cache mode uses the identical high-detail light geometry.
   draw(staticShadowBatches_,unsigned(staticShadowBatches_.size()));
   draw(dynamicShadowBatches_,unsigned(dynamicShadowBatches_.size()));
  }else {
   const auto before=drawCalls_;
   draw(passes[pass],batchCounts[pass]);
   if(stage)(shadowPass?stageDraws_.shadow:stageDraws_.color)+=drawCalls_-before;
  }
  if(!portrait_)gpuTimer_.Mark(context_.Get(),pass==0?GpuBoundary::FarShadow:
    pass==1?GpuBoundary::NearShadow:GpuBoundary::Opaque);
  // The opaque core has established depth for skin, headgear and dense hair.
  // Blend only the fine edges of the visible groom and brows, with depth read
  // only, so a translucent strand cannot punch a hole in a lock behind it.
  if(stage && !shadowPass) {
   data.eyeAndHud.w=-3;
   context_->UpdateSubresource(constants_.Get(),0,nullptr,&data,0,0);
   context_->OMSetDepthStencilState(effectDepth_.Get(),0);
   context_->OMSetBlendState(hudBlend_.Get(),nullptr,0xffffffff);
   const auto before=drawCalls_;
   draw(passes[pass],batchCounts[pass],true);
   stageDraws_.strands+=drawCalls_-before;
   context_->OMSetDepthStencilState(depthOn_.Get(),0);
   context_->OMSetBlendState(nullptr,nullptr,0xffffffff);
  }
  if(hasFibres && !shadowPass) {
   // Composite against the actual background. A nearly transparent
   // hair must not write a solid depth sample over its neighbours.
   if(!portrait_)DrawSky();
   if(!FrameActive())return false;
   data.eyeAndHud.w=stage?-2.f:portrait_?-1.f:0.f;
   context_->UpdateSubresource(constants_.Get(),0,nullptr,&data,0,0);
   context_->OMSetDepthStencilState(effectDepth_.Get(),0);
   context_->OMSetBlendState(hudBlend_.Get(),nullptr,0xffffffff);
   draw(passes[pass],batchCounts[pass],false,true);
   context_->OMSetDepthStencilState(depthOn_.Get(),0);
   context_->OMSetBlendState(nullptr,nullptr,0xffffffff);
  }
 }
 // Consume even a fully culled queue before changing camera/portrait state.
 for (auto& batch : world_) batch.clear();
 bodyCount_=handCount_=creatorCount_=0;
 attachmentBody_=255;
 DrawSky();
 if(!portrait_)gpuTimer_.Mark(context_.Get(),GpuBoundary::Sky);
 return true;
}
void Renderer::EffectQuad(XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 d,XMFLOAT4 color,float startAlpha,float endAlpha,float radial) {
 // Cosmetic saturation drops the newest quad, never grows an unbounded queue.
 if ((portrait_ && !portraitEffects_) || color.w<=0 || EffectVertices()+6>maxEffectVertices) return;
 const XMFLOAT4 first{color.x,color.y,color.z,color.w*std::clamp(startAlpha,0.f,1.f)};
 const XMFLOAT4 last{color.x,color.y,color.z,color.w*std::clamp(endAlpha,0.f,1.f)};
 const Vertex va{a,{0,0,radial},first},vb{b,{0,1,radial},first},vc{c,{1,1,radial},last},vd{d,{1,0,radial},last};
 effects_.insert(effects_.end(),{va,vb,vc,va,vc,vd});
}
void Renderer::DrawEffectRibbon(XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 d,XMFLOAT4 color,float startAlpha,float endAlpha) {
 EffectQuad(a,b,c,d,color,startAlpha,endAlpha,0);
}
void Renderer::DrawFlameRibbon(XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 d,float from,float to,float phase,
 XMFLOAT4 color,float startAlpha,float endAlpha) {
 const auto finite=[](XMFLOAT3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);};
 if((portrait_ && !portraitEffects_) || EffectVertices()+6>maxEffectVertices || !finite(a)||!finite(b)||!finite(c)||!finite(d) ||
   !std::isfinite(from)||!std::isfinite(to)||!std::isfinite(phase)||!std::isfinite(startAlpha)||!std::isfinite(endAlpha) ||
   !std::isfinite(color.x)||!std::isfinite(color.y)||!std::isfinite(color.z)||!std::isfinite(color.w)||color.w<=0)return;
 const float u=from*2.4f-phase*5.f,v=to*2.4f-phase*5.f;
 if(!std::isfinite(u)||!std::isfinite(v))return;
 const XMFLOAT4 first{color.x,color.y,color.z,color.w*std::clamp(startAlpha,0.f,1.f)},
   last{color.x,color.y,color.z,color.w*std::clamp(endAlpha,0.f,1.f)};
 const Vertex va{a,{u,0,4},first},vb{b,{u,1,4},first},vc{c,{v,1,4},last},vd{d,{v,0,4},last};
 effects_.insert(effects_.end(),{va,vb,vc,va,vc,vd});
}
void Renderer::DrawEffectGlow(XMFLOAT3 center,float radius,XMFLOAT4 color) {
 EffectBillboard(center,radius,color,1);
}
void Renderer::DrawFilamentRibbon(XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 d,float from,float to,float phase,
 XMFLOAT4 color,float startAlpha,float endAlpha) {
 const auto finite=[](XMFLOAT3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);};
 if((portrait_ && !portraitEffects_) || EffectVertices()+6>maxEffectVertices || !finite(a)||!finite(b)||!finite(c)||!finite(d) ||
   !std::isfinite(from)||!std::isfinite(to)||!std::isfinite(phase)||!std::isfinite(startAlpha)||!std::isfinite(endAlpha) ||
   !std::isfinite(color.x)||!std::isfinite(color.y)||!std::isfinite(color.z)||!std::isfinite(color.w)||color.w<=0)return;
 const float u=from*2.f-phase*3.f,v=to*2.f-phase*3.f;
 if(!std::isfinite(u)||!std::isfinite(v))return;
 const XMFLOAT4 first{color.x,color.y,color.z,color.w*std::clamp(startAlpha,0.f,1.f)},
   last{color.x,color.y,color.z,color.w*std::clamp(endAlpha,0.f,1.f)};
 const Vertex va{a,{u,0,5},first},vb{b,{u,1,5},first},vc{c,{v,1,5},last},vd{d,{v,0,5},last};
 effects_.insert(effects_.end(),{va,vb,vc,va,vc,vd});
}
void Renderer::DrawGroundMark(XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 d,XMFLOAT4 color) {
 if(portrait_ || color.w<=0 || groundMarks_.size()+6>1536 || EffectVertices()+6>maxEffectVertices)return;
 const Vertex va{a,{0,0,1},color},vb{b,{0,1,1},color},vc{c,{1,1,1},color},vd{d,{1,0,1},color};
 groundMarks_.insert(groundMarks_.end(),{va,vb,vc,va,vc,vd});
}
void Renderer::DrawEffectRing(XMFLOAT3 center,float radius,XMFLOAT4 color) {
 EffectBillboard(center,radius,color,2);
}
void Renderer::EffectBillboard(XMFLOAT3 center,float radius,XMFLOAT4 color,float shape) {
 if (radius<=0 || color.w<=0) return;
 auto forward=XMLoadFloat3(&eye_)-XMLoadFloat3(&center);
 if (XMVectorGetX(XMVector3LengthSq(forward))<.00001f) return;
 forward=XMVector3Normalize(forward);
 const auto axis=std::abs(XMVectorGetY(forward))>.99f?XMVectorSet(1,0,0,0):XMVectorSet(0,1,0,0);
 const auto right=XMVector3Normalize(XMVector3Cross(axis,forward))*radius;
 const auto up=XMVector3Normalize(XMVector3Cross(forward,right))*radius;
 const auto origin=XMLoadFloat3(&center);
 XMFLOAT3 a,b,c,d;
 XMStoreFloat3(&a,origin-right-up); XMStoreFloat3(&b,origin-right+up);
 XMStoreFloat3(&c,origin+right+up); XMStoreFloat3(&d,origin+right-up);
 EffectQuad(a,b,c,d,color,1,1,shape);
}
void Renderer::DrawEffectStreak(XMFLOAT3 from,XMFLOAT3 to,float width,XMFLOAT4 color) {
 if (width<=0 || color.w<=0) return;
 const auto start=XMLoadFloat3(&from),finish=XMLoadFloat3(&to),direction=finish-start;
 auto side=XMVector3Cross(direction,XMLoadFloat3(&eye_)-(start+finish)*.5f);
 if (XMVectorGetX(XMVector3LengthSq(side))<1e-10f) { DrawEffectGlow(to,width,color); return; }
 side=XMVector3Normalize(side)*width;
 XMFLOAT3 a,b,c,d;
 XMStoreFloat3(&a,start-side); XMStoreFloat3(&b,start+side);
 XMStoreFloat3(&c,finish+side); XMStoreFloat3(&d,finish-side);
 EffectQuad(a,b,c,d,color,1,1,3);
}
void Renderer::DrawEffectSurface(EffectArt art,XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 d,XMFLOAT4 color) {
 if(!effectAtlas_ || int(art)<0 || int(art)>7)return;
 EffectQuad(a,b,c,d,color,1,1,8.f+int(art));
}
void Renderer::DrawEffectSprite(EffectArt art,XMFLOAT3 center,float width,float height,float rotation,XMFLOAT4 tint,bool cloud) {
 if((portrait_ && !portraitEffects_) || !effectAtlas_ || int(art)<0 || int(art)>7 || !std::isfinite(width) || !std::isfinite(height) ||
    !std::isfinite(rotation) || !std::isfinite(center.x) || !std::isfinite(center.y) || !std::isfinite(center.z) ||
    width<=0 || height<=0 || tint.w<=0 || EffectVertices()+6>maxEffectVertices || (cloud && cloudSprites_.size()>=96))return;
 XMFLOAT4 clip;XMStoreFloat4(&clip,XMVector4Transform(XMVectorSet(center.x,center.y,center.z,1),XMLoadFloat4x4(&viewProjection_)));
 if(clip.w<=.1f)return;
 // Fade before a billboard reaches the lens instead of filling the screen.
 tint.w*=std::clamp((clip.w-.1f)/(.25f+std::max(width,height)*.4f),0.f,1.f);
 const auto origin=XMLoadFloat3(&center),view=XMLoadFloat3(&eye_)-origin;
 if(XMVectorGetX(XMVector3LengthSq(view))<1e-8f)return;
 const auto forward=XMVector3Normalize(view);
 const auto axis=std::abs(XMVectorGetY(forward))>.99f?XMVectorSet(1,0,0,0):XMVectorSet(0,1,0,0);
 const auto horizontal=XMVector3Normalize(XMVector3Cross(axis,forward));
 const auto vertical=XMVector3Cross(forward,horizontal);
 const auto right=(horizontal*std::cos(rotation)+vertical*std::sin(rotation))*std::min(width,6.f);
 const auto up=(vertical*std::cos(rotation)-horizontal*std::sin(rotation))*std::min(height,6.f);
 XMFLOAT3 a,b,c,d;XMStoreFloat3(&a,origin-right-up);XMStoreFloat3(&b,origin-right+up);
 XMStoreFloat3(&c,origin+right+up);XMStoreFloat3(&d,origin+right-up);
 // Atlas V increases downwards, unlike the analytic ribbon coordinate.
 const float material=8.f+int(art);
 const Vertex va{a,{0,1,material},tint},vb{b,{0,0,material},tint},vc{c,{1,0,material},tint},vd{d,{1,1,material},tint};
 if(cloud)cloudSprites_.push_back({{va,vb,vc,va,vc,vd},clip.w});
 else effects_.insert(effects_.end(),{va,vb,vc,va,vc,vd});
}
void Renderer::DrawSpellVolume(SpellMedium medium,XMFLOAT3 center,XMFLOAT3 direction,XMFLOAT3 radii,
 float phase,XMFLOAT4 tint,unsigned seed) {
 const auto finite=[](XMFLOAT3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);};
 if((portrait_ && !portraitEffects_) || int(medium)<0 || int(medium)>3 || !finite(center) || !finite(direction) ||
    !finite(radii) || !std::isfinite(phase) || !std::isfinite(tint.x) || !std::isfinite(tint.y) ||
    !std::isfinite(tint.z) || !std::isfinite(tint.w) || tint.w<=0 || std::min({radii.x,radii.y,radii.z})<.003f ||
    std::max({radii.x,radii.y,radii.z})>3.5f || spellVolumeCount_>=maxSpellVolumes || cloudSprites_.size()>=96 || EffectVertices()+6>maxEffectVertices)return;
 auto axis=XMLoadFloat3(&direction);const float directionLength=XMVectorGetX(XMVector3LengthSq(axis));
 if(!std::isfinite(directionLength) || directionLength<1e-8f)return;
 axis=XMVector3Normalize(axis);
 const auto reference=std::abs(XMVectorGetY(axis))>.95f?XMVectorSet(1,0,0,0):XMVectorSet(0,1,0,0);
 const auto right=XMVector3Normalize(XMVector3Cross(reference,axis)),up=XMVector3Cross(axis,right);
 const auto origin=XMLoadFloat3(&center),toEye=XMLoadFloat3(&eye_)-origin;
 const float distance=XMVectorGetX(XMVector3Length(toEye));
 const float bound=std::sqrt(radii.x*radii.x+radii.y*radii.y+radii.z*radii.z);
 // A conservative front proxy permits proper depth clipping *inside* the
 // medium. Never ray-march a screen-filling volume around/behind the lens.
 if(!std::isfinite(distance) || distance<=bound+.16f)return;
 tint.w*=std::clamp((distance-bound-.16f)/(.35f+bound*.3f),0.f,1.f);
 XMFLOAT4 clip;XMStoreFloat4(&clip,XMVector4Transform(XMVectorSet(center.x,center.y,center.z,1),XMLoadFloat4x4(&viewProjection_)));
 if(clip.w<=bound+.10f)return;
 const auto matrix=XMLoadFloat4x4(&viewProjection_);
 float minX=2,minY=2,maxX=-2,maxY=-2,nearDepth=1;
 // Project the enclosing oriented box. A sphere proxy around a narrow shaft
 // wasted pixels in empty corners and exhausted the crowd budget prematurely.
 for(float x:{-1.f,1.f})for(float y:{-1.f,1.f})for(float z:{-1.f,1.f}){
  const auto p=XMVectorSetW(origin+right*(x*radii.x)+up*(y*radii.y)+axis*(z*radii.z),1);
  XMFLOAT4 q;XMStoreFloat4(&q,XMVector4Transform(p,matrix));if(q.w<=.10f)return;
  minX=std::min(minX,q.x/q.w);maxX=std::max(maxX,q.x/q.w);minY=std::min(minY,q.y/q.w);maxY=std::max(maxY,q.y/q.w);
  nearDepth=std::min(nearDepth,q.z/q.w);
 }
 minX=std::max(-1.f,minX);maxX=std::min(1.f,maxX);minY=std::max(-1.f,minY);maxY=std::min(1.f,maxY);
 const float coverage=std::max(0.f,maxX-minX)*std::max(0.f,maxY-minY)*.25f;
 if(coverage<=0 || spellVolumeCoverage_+coverage>1.25f)return;
 const auto inverse=XMMatrixInverse(nullptr,matrix);
 const auto corner=[&](float x,float y){XMFLOAT3 result;XMStoreFloat3(&result,XMVector3TransformCoord(XMVectorSet(x,y,nearDepth,1),inverse));return result;};
 const auto a=corner(minX,minY),b=corner(minX,maxY),c=corner(maxX,maxY),d=corner(maxX,minY);
 auto& volume=spellVolumes_[spellVolumeCount_];
 volume.centerKind={center.x,center.y,center.z,float(medium)};
 XMStoreFloat4(&volume.rightRadius,right);volume.rightRadius.w=radii.x;
 XMStoreFloat4(&volume.upRadius,up);volume.upRadius.w=radii.y;
 XMStoreFloat4(&volume.axisRadius,axis);volume.axisRadius.w=radii.z;
 volume.clock={std::fmod(phase,120.f),float(seed%1024),coverage>.025f?20.f:12.f,0};volume.tint=tint;
 // Transmittance belongs in the sorted alpha pass. Additive-only integration
 // bleaches the entire fire body white against a bright daytime background.
 const float material=32.f+spellVolumeCount_;
 const Vertex va{a,{0,0,material},{1,1,1,1}},vb{b,{0,1,material},{1,1,1,1}},
   vc{c,{1,1,material},{1,1,1,1}},vd{d,{1,0,material},{1,1,1,1}};
 cloudSprites_.push_back({{va,vb,vc,va,vc,vd},clip.w});
 ++spellVolumeCount_;spellVolumeCoverage_+=coverage;
}
bool Renderer::FlushEffects() {
 if(!FrameActive())return false;
 if(!CompositePressure())return false;
 if(groundMarks_.empty() && attackMarks_.empty() && effects_.empty() && cloudSprites_.empty())return true;
 const bool glow=spellGlowEnabled_ && (!effects_.empty() || !cloudSprites_.empty());
 if(glow){if(!CreateSpellGlow())return false;const float black[4]={};context_->ClearRenderTargetView(glowTargets_[0].Get(),black);}
 // Read-only DSV allows soft intersections to sample the same depth safely.
 if(!BindTargets(1,target_.GetAddressOf(),effectDepthView_.Get()))return false;
 BindResources(RenderBindings::Stage::Pixel,shader::texture::effects,1,effectAtlas_.GetAddressOf());
 BindResources(RenderBindings::Stage::Pixel,shader::texture::depth,1,effectDepthResource_.GetAddressOf());
 BindSamplers(RenderBindings::Stage::Pixel,shader::sampler::font,1,fontSampler_.GetAddressOf());
 if(spellVolumeCount_)context_->UpdateSubresource(spellVolumeConstants_.Get(),0,nullptr,spellVolumes_.data(),0,0);
 context_->PSSetConstantBuffers(shader::slot::volumes,1,spellVolumeConstants_.GetAddressOf());
 if(spellFieldCount_)context_->UpdateSubresource(spellFieldConstants_.Get(),0,nullptr,spellFields_.data(),0,0);
 context_->PSSetConstantBuffers(shader::slot::fields,1,spellFieldConstants_.GetAddressOf());
 std::sort(cloudSprites_.begin(),cloudSprites_.end(),[](const CloudSprite& a,const CloudSprite& b){return a.depth>b.depth;});
 cloudVertices_.clear();
 for(const auto& sprite:cloudSprites_)cloudVertices_.insert(cloudVertices_.end(),sprite.vertices.begin(),sprite.vertices.end());
 cloudSprites_.clear();
 const auto flush=[&](std::vector<Vertex>& vertices,ID3D11BlendState* blend,bool luminous) {
  if(!FrameActive())return false;
  if(vertices.empty())return true;
  const UINT stride=sizeof(Vertex),offset=0,count=static_cast<UINT>(vertices.size());
  D3D11_MAPPED_SUBRESOURCE mapped{};
  if(!Check(context_->Map(hudVertices_.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped),L"Upload combat effects"))return false;
  std::memcpy(mapped.pData,vertices.data(),count*sizeof(Vertex));context_->Unmap(hudVertices_.Get(),0);
  Constants data{};data.atmosphere.x=atmospherePhase_;XMStoreFloat4x4(&data.wvp,XMMatrixTranspose(XMLoadFloat4x4(&viewProjection_)));
  data.eyeAndHud={eye_.x,eye_.y,eye_.z,portrait_?-1.f:0.f};context_->UpdateSubresource(constants_.Get(),0,nullptr,&data,0,0);
  context_->IASetVertexBuffers(0,1,hudVertices_.GetAddressOf(),&stride,&offset);
  context_->IASetInputLayout(layout_.Get());context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  context_->VSSetShader(effectVertexShader_.Get(),nullptr,0);context_->PSSetShader(effectPixelShader_.Get(),nullptr,0);
  context_->RSSetState(effectRasterizer_.Get());context_->OMSetDepthStencilState(effectDepth_.Get(),0);
  context_->OMSetBlendState(blend,nullptr,0xffffffff);
  context_->Draw(count,0);++drawCalls_;triangles_+=count/3;effectVertices_+=count;
  if(glow && luminous)EmitSpellGlow(count);
  context_->RSSetState(rasterizer_.Get());context_->OMSetBlendState(nullptr,nullptr,0xffffffff);
  vertices.clear();return FrameActive();
 };
 // Dark terrain marks precede luminous particles; both retain depth testing.
 const bool ok=flush(groundMarks_,hudBlend_.Get(),false) && flush(cloudVertices_,hudBlend_.Get(),true) && flush(effects_,effectBlend_.Get(),true);
 if(ok && glow)CompositeSpellGlow();
 if(!FrameActive())return false;
 // A warning is part of the terrain, but must survive additive spells and
 // their bloom. Reattach read-only depth so actors and cover still occlude it.
 if(ok && !attackMarks_.empty()){
  if(!BindTargets(1,target_.GetAddressOf(),effectDepthView_.Get()))return false;
  if(!flush(attackMarks_,hudBlend_.Get(),false))return false;
 }
 if(!BindTargets(1,target_.GetAddressOf(),depth_.Get()))return false;
 return ok;
}
void Renderer::DrawHudTriangle(XMFLOAT2 a,XMFLOAT2 b,XMFLOAT2 c,const XMFLOAT4& color) {
 // A consistent screen-space winding keeps all authored UI polygons visible.
 if ((b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x)<0) std::swap(b,c);
 for (auto p : {a,b,c}) hud_.push_back({{p.x*2-1,1-p.y*2,.5f},{0,0,0},color});
}
void Renderer::DrawHudRect(float x,float y,float width,float height,const XMFLOAT4& color) {
 if (width<=0 || height<=0) return;
 // The creator opens with a full opaque plate. FlushHud always draws it
 // after the world and before any portrait, so no sky pixel can contribute.
 // Keep the sky for letterboxing, transparent menus and partial overlays.
 if(skyPending_ && x==0 && y==0 && width==1 && height==1 && color.w==1)skyPending_=false;
 DrawHudTriangle({x,y},{x+width,y},{x+width,y+height},color);
 DrawHudTriangle({x,y},{x+width,y+height},{x,y+height},color);
}
void Renderer::DrawHudGradient(float x,float y,float width,float height,XMFLOAT4 top,XMFLOAT4 bottom) {
 if(width<=0 || height<=0) return;
 const Vertex a{{x*2-1,1-y*2,.5f},{0,0,0},top},b{{(x+width)*2-1,1-y*2,.5f},{0,0,0},top};
 const Vertex c{{(x+width)*2-1,1-(y+height)*2,.5f},{0,0,0},bottom},d{{x*2-1,1-(y+height)*2,.5f},{0,0,0},bottom};
 hud_.insert(hud_.end(),{a,b,c,a,c,d});
}
void Renderer::DrawUiArt(UiArt art,float x,float y,float width,float height,XMFLOAT4 uv,XMFLOAT4 tint) {
 if (width<=0 || height<=0) return;
 const float texture=3.f+static_cast<float>(art);
 const Vertex a{{x*2-1,1-y*2,.5f},{uv.x,uv.y,texture},tint};
 const Vertex b{{(x+width)*2-1,1-y*2,.5f},{uv.z,uv.y,texture},tint};
 const Vertex c{{(x+width)*2-1,1-(y+height)*2,.5f},{uv.z,uv.w,texture},tint};
 const Vertex d{{x*2-1,1-(y+height)*2,.5f},{uv.x,uv.w,texture},tint};
 hud_.insert(hud_.end(),{a,b,c,a,c,d});
}
bool Renderer::FlushHud() {
 if (!FlushWorld() || !FlushEffects()) return false;
 pressureClosed_=true;
 if (hud_.empty()) return true;
 const UINT stride=sizeof(Vertex),offset=0;
 context_->IASetVertexBuffers(0,1,hudVertices_.GetAddressOf(),&stride,&offset);
 context_->IASetInputLayout(layout_.Get());
 context_->VSSetShader(vertexShader_.Get(),nullptr,0); context_->PSSetShader(hudPixel_.Get(),nullptr,0);
 context_->OMSetDepthStencilState(depthOff_.Get(),0);
 context_->OMSetBlendState(hudBlend_.Get(),nullptr,0xffffffff);
 auto* atlas=font_.View(); BindResources(RenderBindings::Stage::Pixel,shader::texture::font,1,&atlas);
 BindResources(RenderBindings::Stage::Pixel,shader::texture::map,1,mapView_.GetAddressOf());
 ID3D11ShaderResourceView* art[]={uiViews_[0].Get(),uiViews_[1].Get(),uiViews_[2].Get()};
 BindResources(RenderBindings::Stage::Pixel,shader::texture::frame,3,art);
 BindResources(RenderBindings::Stage::Pixel,shader::texture::combatSpells,1,uiViews_[3].GetAddressOf());
 BindResources(RenderBindings::Stage::Pixel,shader::texture::classSpells,1,uiViews_[4].GetAddressOf());
 BindResources(RenderBindings::Stage::Pixel,shader::texture::priestSpells,1,uiViews_[5].GetAddressOf());
 BindSamplers(RenderBindings::Stage::Pixel,shader::sampler::font,1,fontSampler_.GetAddressOf());
 for (std::size_t start=0;start<hud_.size();start+=16380) {
  const UINT count=static_cast<UINT>(std::min<std::size_t>(16380,hud_.size()-start));
  D3D11_MAPPED_SUBRESOURCE mapped{};
  if (!Check(context_->Map(hudVertices_.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped),L"Upload HUD geometry")) return false;
  std::memcpy(mapped.pData,hud_.data()+start,count*sizeof(Vertex)); context_->Unmap(hudVertices_.Get(),0);
  if(!FrameActive())return false;
  context_->Draw(count,0);++drawCalls_;triangles_+=count/3;
 }
 hud_.clear(); return true;
}
bool Renderer::DrawHudPortrait(float x,float y,float width,float height,float closeup,float scale,
                               const ui::PortraitIdentity& identity,const std::function<void()>& submit) {
 // The backdrop and portrait share a rectangle. Copy just those pixel centres,
 // before the level gem or other live overlays are submitted. Never read back
 // to the CPU or keep a reference to a swap-chain buffer across a resize.
 const auto render=[&] {
   if(!BeginPortrait(x,y,width,height,closeup,false,scale))return false;
   submit();
   return EndPortrait();
 };
 if(!FrameActive() || portrait_ || !(x>=0 && y>=0 && width>0 && height>0 &&
    x+width<=1 && y+height<=1 && width*width_<=256 && height*height_<=256))return render();
 const auto edge=[](float value){return UINT(std::round(value));};
 const UINT left=edge(x*width_),top=edge(y*height_);
 const UINT right=left+edge(width*width_),bottom=top+edge(height*height_);
 if(right<=left || bottom<=top || right>UINT(width_) || bottom>UINT(height_))return render();
 const UINT w=right-left,h=bottom-top;
 auto& tile=portraits_[identity.Player()?0:1];
 const std::array<float,6> view{x,y,width,height,closeup,scale};
 const bool reuse=tile.texture && tile.viewport==view && tile.identity==identity;
 if(reuse) {
   if(!FlushHud()){frameFailed_=true;return false;}
 } else {
   if(!render())return false;
   if(!tile.texture || tile.width!=w || tile.height!=h) {
     D3D11_TEXTURE2D_DESC desc{};
     desc.Width=w;desc.Height=h;desc.ArraySize=desc.MipLevels=desc.SampleDesc.Count=1;
     desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.Usage=D3D11_USAGE_DEFAULT;
     ComPtr<ID3D11Texture2D> next;
     if(FAILED(device_->CreateTexture2D(&desc,nullptr,next.GetAddressOf())))return true;
     tile.texture=std::move(next);tile.width=w;tile.height=h;
   }
 }
 ComPtr<ID3D11Resource> back;
 target_->GetResource(back.GetAddressOf());
 if(!BindTargets(0,nullptr,nullptr))return false;
 if(reuse) {
   context_->CopySubresourceRegion(back.Get(),0,left,top,0,tile.texture.Get(),0,nullptr);
   ++portraitHits_;
 } else {
   const D3D11_BOX box{left,top,0,right,bottom,1};
   context_->CopySubresourceRegion(tile.texture.Get(),0,0,0,0,back.Get(),0,&box);
   tile.viewport=view;tile.identity=identity;
 }
 return BindTargets(1,target_.GetAddressOf(),depth_.Get());
}
bool Renderer::BeginPortrait(float x,float y,float width,float height,float closeup,bool effects,float subjectScale,
                             const visual::StageLighting* stage) {
 // A previous HUD portrait may already have aborted scene submission.
 // Preserve its diagnostic and let EndFrame discard the failed frame.
 if(frameFailed_)return false;
 if(!FrameActive() || portrait_)return Check(E_UNEXPECTED,L"Begin portrait outside active frame");
 if(!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(width) || !std::isfinite(height) || !std::isfinite(subjectScale) || !std::isfinite(closeup) || (stage && !stage->Valid()) || subjectScale<=0 || width<=0 || height<=0)
  return Check(E_INVALIDARG,L"Invalid portrait viewport");
 if (!FlushHud()) { frameFailed_=true; return false; }
 savedCamera_=viewProjection_; savedEye_=eye_; portrait_=true;portraitEffects_=effects;
 portraitViewport_={x*width_,y*height_,width*width_,height*height_,0,1};
 context_->RSSetViewports(1,&portraitViewport_);
 closeup=std::clamp(closeup,0.f,1.f);
 eye_={0,(1.1f+.58f*closeup)*subjectScale,(4.5f-3.15f*closeup)*subjectScale};
 float aim=1.05f+.63f*closeup;
 stageLit_=stage!=nullptr;
 if(stage) {
  stageLight_=*stage;
  stageProjection_=stage->Projection(closeup,subjectScale);
  stageTexel_=visual::StageLighting::Span(closeup,subjectScale)/visual::shadowSize;
  // Dolly by equal ratios per wheel notch. Lift the aim early so the head
  // stays in frame throughout the move from boots to the fine detail view.
  const float lift=closeup*(1.66f-.66f*closeup);
  aim=1.05f+.544f*lift;
  eye_={0,(aim+.052f)*subjectScale,4.5f*std::pow(.232f,closeup)*subjectScale};
 }
 const auto view=XMMatrixLookAtLH(XMLoadFloat3(&eye_),XMVectorSet(0,aim*subjectScale,0,1),XMVectorSet(0,1,0,0));
 XMStoreFloat4x4(&viewProjection_,view*XMMatrixPerspectiveFovLH(.57f,portraitViewport_.Width/portraitViewport_.Height,.1f,20.f));
 context_->ClearDepthStencilView(depth_.Get(),D3D11_CLEAR_DEPTH,1,0);
 return true;
}
bool Renderer::EndPortrait() {
 if(frameFailed_) {
  // Preserve a submission error while unwinding its portrait scope. Turning
  // it into a protocol HRESULT would incorrectly poison the whole device.
  if(portrait_) {portrait_=portraitEffects_=false;viewProjection_=savedCamera_;eye_=savedEye_;}
  return false;
 }
 if(!FrameActive() || !portrait_)return Check(E_UNEXPECTED,L"End portrait without matching begin");
 const bool success=FlushWorld() && FlushEffects(); frameFailed_=frameFailed_ || !success;
 portrait_=portraitEffects_=false; viewProjection_=savedCamera_; eye_=savedEye_;
 if(!success)return false;
 D3D11_VIEWPORT viewport{0,0,float(width_),float(height_),0,1}; context_->RSSetViewports(1,&viewport);
 return success;
}
bool Renderer::EndFrame(bool vsync) {
 return FinishFrame(vsync?Delivery::VSync:Delivery::Immediate);
}
bool Renderer::SubmitWorldEntry() {return FinishFrame(Delivery::Entry);}
bool Renderer::PresentWorldEntry() {
 if(entryImage_!=EntryImage::Ready || FAILED(failureCode_))return Check(E_UNEXPECTED,L"Present before world ready");
 if(!Check(device_->GetDeviceRemovedReason(),L"Check device before world entry"))return false;
 entryImage_=EntryImage::None;
 return Check(swapChain_->Present(1,0),L"Present first world frame");
}
bool Renderer::FinishFrame(Delivery delivery) {
 // A failure in the final flush needs the same queue fence and cleanup
 // as a failure while drawing the HUD. Never present a partial world.
 if(FrameActive() && !portrait_ && !FlushHud())frameFailed_=true;
 if(frameFailed_) {
  if(frameActive_ && SUCCEEDED(failureCode_)) {
   gpuTimer_.End(context_.Get());
   Check(gpuQueue_.End(gpuTimer_.Frame()),L"Signal discarded GPU frame");
  }
  frameActive_=false;return false;
 }
 if(!FrameActive() || portrait_)return Check(E_UNEXPECTED,L"End frame outside active world frame");
 lastDrawCalls_=drawCalls_;
 lastBodyLodCounts_=bodyLodCounts_;
 lastAttachmentLodCounts_=attachmentLodCounts_;
 gpuTimer_.End(context_.Get());
 frameActive_=false;
 if(!Check(gpuQueue_.End(gpuTimer_.Frame()),L"Signal queued GPU frame"))return false;
 // Flip presentation unbinds the back buffer behind the OM state cache.
 // Release it explicitly so even two consecutive HUD-only frames bind it.
 if(!Check(bindings_.Targets(0,nullptr,nullptr),L"Release frame targets"))return false;
 if(delivery==Delivery::Entry) {
  // No Present to submit the event, and no readback or extra render target.
  context_->Flush();
  entryImage_=EntryImage::Submitted;
  return true;
 }
 // An offscreen capture has already read the whole frame. Keep one stable
 // render surface instead of rotating invisible buffers between readbacks.
 // Submit the completion event even without Present. Timed frames, visible
 // windows and normal VSync runs always take the real presentation path.
 if(offlineReadback_ && delivery==Delivery::Immediate) {context_->Flush();return true;}
 return Check(swapChain_->Present(delivery==Delivery::VSync?1:0,0),L"Present frame");
}

bool Renderer::CapturePixels(std::vector<std::uint8_t>& pixels) {
 if(frameFailed_)return false;
 if(!ready_)return Check(E_UNEXPECTED,L"Capture unavailable renderer");
 if (frameActive_ && !FlushHud()) return false;
 ComPtr<ID3D11Texture2D> back,staging;
 if (!Check(swapChain_->GetBuffer(0,IID_PPV_ARGS(back.GetAddressOf())),L"Get capture buffer")) return false;
 D3D11_TEXTURE2D_DESC desc{}; back->GetDesc(&desc);
 desc.Usage=D3D11_USAGE_STAGING; desc.BindFlags=0; desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ; desc.MiscFlags=0;
 if (!Check(device_->CreateTexture2D(&desc,nullptr,staging.GetAddressOf()),L"Create capture buffer")) return false;
 context_->CopyResource(staging.Get(),back.Get());
 D3D11_MAPPED_SUBRESOURCE mapped{};
 if (!Check(context_->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped),L"Read capture buffer")) return false;
 pixels.resize(static_cast<std::size_t>(width_)*height_*4);
 for (int row=0;row<height_;++row)
  std::memcpy(pixels.data()+static_cast<std::size_t>(row)*width_*4,
   static_cast<const BYTE*>(mapped.pData)+static_cast<std::size_t>(row)*mapped.RowPitch,width_*4);
 context_->Unmap(staging.Get(),0);
 DXGI_SWAP_CHAIN_DESC presentation{};
 offlineReadback_=SUCCEEDED(swapChain_->GetDesc(&presentation)) && !IsWindowVisible(presentation.OutputWindow);
 for (std::size_t i=0;i<pixels.size();i+=4) std::swap(pixels[i],pixels[i+2]);
 return true;
}
bool Renderer::Capture(const std::wstring& path) {
 std::vector<BYTE> pixels;
 if(!CapturePixels(pixels))return false;
 const HRESULT initialized=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
 if (FAILED(initialized) && initialized!=RPC_E_CHANGED_MODE) return Check(initialized,L"Initialize image encoder");
 const auto encode=[&]() {
  ComPtr<IWICImagingFactory> factory; ComPtr<IWICStream> stream;
  ComPtr<IWICBitmapEncoder> encoder; ComPtr<IWICBitmapFrameEncode> frame;
  ComPtr<IPropertyBag2> properties;
  if (!Check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(factory.GetAddressOf())),L"Create image encoder")) return false;
  if (!Check(factory->CreateStream(stream.GetAddressOf()),L"Create image stream") ||
      !Check(stream->InitializeFromFilename(path.c_str(),GENERIC_WRITE),L"Open capture output")) return false;
  if (!Check(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,encoder.GetAddressOf()),L"Create PNG encoder") ||
      !Check(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache),L"Initialize PNG encoder") ||
      !Check(encoder->CreateNewFrame(frame.GetAddressOf(),properties.GetAddressOf()),L"Create PNG frame") ||
      !Check(frame->Initialize(properties.Get()),L"Initialize PNG frame") ||
      !Check(frame->SetSize(width_,height_),L"Set PNG dimensions")) return false;
  WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;
  if (!Check(frame->SetPixelFormat(&format),L"Set PNG format")) return false;
  if (format!=GUID_WICPixelFormat32bppBGRA) { error_=L"PNG encoder did not accept BGRA."; return false; }
  return Check(frame->WritePixels(height_,width_*4,static_cast<UINT>(pixels.size()),pixels.data()),L"Write PNG pixels") &&
   Check(frame->Commit(),L"Commit PNG frame") && Check(encoder->Commit(),L"Commit PNG");
 };
 const bool success=encode();
 if (SUCCEEDED(initialized)) CoUninitialize();
 return success;
}

bool Renderer::ValidateDebugMessages() {
#ifdef _DEBUG
 ComPtr<ID3D11InfoQueue> messages;
 if (SUCCEEDED(device_.As(&messages))) {
  for (UINT64 i=0;i<messages->GetNumStoredMessagesAllowedByRetrievalFilter();++i) {
   SIZE_T size=0; messages->GetMessage(i,nullptr,&size);
   std::vector<unsigned char> storage(size);
   auto* message=reinterpret_cast<D3D11_MESSAGE*>(storage.data());
   if (SUCCEEDED(messages->GetMessage(i,message,&size)) && message->Severity<=D3D11_MESSAGE_SEVERITY_WARNING) {
    const std::string description(message->pDescription);
    error_=L"DirectX validation: "+std::wstring(description.begin(),description.end()); return false;
   }
  }
  messages->ClearStoredMessages();
 }
#endif
 return true;
}

float Renderer::TextWidth(const std::string& source,float size,bool literal) const {
 const auto text=literal?source:localization::Translate(source);
 float line=0,width=0;
 for (std::size_t offset=0;offset<text.size();) {
  const auto ch=text::Next(text,offset);
  if (ch=='\n') { width=std::max(width,line); line=0; }
  else line+=font_.Character(ch).advance*size*.5f;
 }
 return std::max(width,line);
}
bool Renderer::SetTerrainSurface(const std::vector<std::uint8_t>& pixels,unsigned size) {
 if(!ready_ || frameFailed_)return Check(E_UNEXPECTED,L"Upload terrain to unavailable renderer");
 if (size!=256 || pixels.size()!=static_cast<std::size_t>(size)*size*4) {
  error_=L"Invalid terrain surface dimensions."; frameFailed_=true; return false;
 }
 D3D11_TEXTURE2D_DESC desc{}; desc.Width=desc.Height=size; desc.ArraySize=1; desc.SampleDesc.Count=1;
 desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM; desc.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET;
 desc.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;
 ComPtr<ID3D11Texture2D> texture;
 if (!Check(device_->CreateTexture2D(&desc,nullptr,texture.GetAddressOf()),L"Create terrain surface")) { frameFailed_=true; return false; }
 context_->UpdateSubresource(texture.Get(),0,nullptr,pixels.data(),size*4,0);
 if (!Check(device_->CreateShaderResourceView(texture.Get(),nullptr,terrainView_.ReleaseAndGetAddressOf()),L"Create terrain surface view")) { frameFailed_=true; return false; }
 context_->GenerateMips(terrainView_.Get()); terrainBytes_=0;
 for (auto dimension=size;dimension;dimension/=2) terrainBytes_+=dimension*dimension*4;
 return true;
}
bool Renderer::SetMapArtwork(const std::vector<std::uint8_t>& pixels,unsigned size) {
 if(!ready_ || frameFailed_)return Check(E_UNEXPECTED,L"Upload map to unavailable renderer");
 if (pixels.size()!=static_cast<std::size_t>(size)*size*4 || size!=512) {
  error_=L"Invalid map artwork dimensions."; frameFailed_=true; return false;
 }
 D3D11_TEXTURE2D_DESC desc{}; desc.Width=desc.Height=size; desc.ArraySize=1; desc.SampleDesc.Count=1;
 desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM; desc.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET;
 desc.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;
 ComPtr<ID3D11Texture2D> texture;
 if (!Check(device_->CreateTexture2D(&desc,nullptr,texture.GetAddressOf()),L"Create map artwork")) { frameFailed_=true; return false; }
 context_->UpdateSubresource(texture.Get(),0,nullptr,pixels.data(),size*4,0);
 if (!Check(device_->CreateShaderResourceView(texture.Get(),nullptr,mapView_.ReleaseAndGetAddressOf()),L"Create map view")) { frameFailed_=true; return false; }
 context_->GenerateMips(mapView_.Get()); mapBytes_=0;
 for (auto dimension=size;dimension;dimension/=2) mapBytes_+=dimension*dimension*4;
 return true;
}
void Renderer::DrawMapArtwork(float x,float y,float width,float height) {
 const XMFLOAT4 tint{1,1,1,1};
 const Vertex a{{x*2-1,1-y*2,.5f},{0,0,2},tint},b{{(x+width)*2-1,1-y*2,.5f},{1,0,2},tint};
 const Vertex c{{(x+width)*2-1,1-(y+height)*2,.5f},{1,1,2},tint},d{{x*2-1,1-(y+height)*2,.5f},{0,1,2},tint};
 hud_.insert(hud_.end(),{a,b,c,a,c,d});
}
void Renderer::DrawRoundMapArtwork(float x,float y,float width,float height) {
 const XMFLOAT4 tint{1,1,1,1};
 const auto vertex=[&](float dx,float dy) -> Vertex {
  // The circular survey keeps the same world scale on both axes.
  return {{(x+width*(.5f+dx*.5f))*2-1,1-(y+height*(.5f+dy*.5f))*2,.5f},
    {.5f+dx*.5f*rpg::WorldMap::atlasDepth/rpg::WorldMap::surveyWidth,.5f+dy*.5f,2},tint};
 };
 const auto center=vertex(0,0);
 for (int i=0;i<64;++i) {
  const float a=i*XM_2PI/64,b=(i+1)*XM_2PI/64;
  hud_.insert(hud_.end(),{center,vertex(std::cos(a),std::sin(a)),vertex(std::cos(b),std::sin(b))});
 }
}
void Renderer::DrawText(float x,float y,const std::string& source,const XMFLOAT4& color,float size,bool literal) {
 const auto text=literal?source:localization::Translate(source);
 const float start=x,scale=size*.5f,dx=32*scale/width_,dy=32*scale/height_;
 for (std::size_t offset=0;offset<text.size();) {
  const auto ch=text::Next(text,offset);
  if (ch=='\n') { y+=30*scale/height_; x=start; continue; }
  const auto& glyph=font_.Character(ch);
  if (ch!=' ') {
   const float u=glyph.u,v=glyph.v,du=32.f/512,dv=32.f/512;
   const Vertex a{{x*2-1,1-y*2,.5f},{u,v,1},color};
   const Vertex b{{(x+dx)*2-1,1-y*2,.5f},{u+du,v,1},color};
   const Vertex c{{(x+dx)*2-1,1-(y+dy)*2,.5f},{u+du,v+dv,1},color};
   const Vertex d{{x*2-1,1-(y+dy)*2,.5f},{u,v+dv,1},color};
   hud_.insert(hud_.end(),{a,b,c,a,c,d});
  }
  x+=glyph.advance*scale/width_;
 }
}
