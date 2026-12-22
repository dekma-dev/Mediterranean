#pragma once
// The trailer owns this device. The offline grade never replaces, hooks or
// changes render targets or post-processing in the game client.
#include "tools/TrailerMovie.h"
#include <d3d11.h>
#include <d3dcompiler.h>
#include <iostream>
namespace bells {
using Microsoft::WRL::ComPtr;
using trailer::Hr;
using trailer::Check;
namespace fs=std::filesystem;
constexpr UINT width=1920,height=1080,fps=24;
using Pixels=std::vector<BYTE>;
using Movie=trailer::Movie<width,height,fps,18000000>;
struct Params {
 float time,local,progress,mode;
 float length,light,sparks,flash;
 float index,weather,blank,pad;
};
// Generate an antialiased typographic mask. The metal relief, light sweep
// and the orbiting dial are shaded separately in BellsGrade.hlsl.
inline Pixels Letters() {
 HDC dc=CreateCompatibleDC(nullptr);Check(!!dc,"Title DC");
 BITMAPINFO b{};b.bmiHeader={sizeof(BITMAPINFOHEADER),LONG(width),-LONG(height),1,32,BI_RGB};
 void* bgra=nullptr;
 auto dib=CreateDIBSection(dc,&b,DIB_RGB_COLORS,&bgra,nullptr,0);Check(!!dib,"Title mask");
 auto prior=SelectObject(dc,dib);
 SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));PatBlt(dc,0,0,width,height,BLACKNESS);
 const auto line=[&](const wchar_t* title,int y,int fontSize,int tracking,int maxWidth) {
   const int n=int(wcslen(title));
   auto font=CreateFontW(-fontSize,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,OUT_TT_PRECIS,
     CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Palatino Linotype");
   auto old=SelectObject(dc,font);SIZE size{};GetTextExtentPoint32W(dc,title,n,&size);
   const int spacing=std::min(tracking,(maxWidth-int(size.cx))/(n-1));
   SetTextCharacterExtra(dc,spacing);
   TextOutW(dc,(int(width)-size.cx-spacing*(n-1))/2,y-size.cy/2,title,n);
   SetTextCharacterExtra(dc,0);SelectObject(dc,old);DeleteObject(font);
 };
 line(L"MEDITERRANEAN",496,150,16,1660);
 line(L"ЛОЖНЫЙ ЗОВ",657,63,22,1030);
 // The chart legend occupies the red channel above the title mask.
 SetTextColor(dc,RGB(255,0,0));
 line(L"РАССВЕТНЫЙ ДОЗОР",159,60,4,790);
 line(L"КАРТА ПОГРАНИЧЬЯ",251,31,12,710);
 GdiFlush();
 Pixels result(static_cast<BYTE*>(bgra),static_cast<BYTE*>(bgra)+width*height*4);
 SelectObject(dc,prior);DeleteObject(dib);DeleteDC(dc);
 return result;
}
class Finish {
 ComPtr<ID3D11Device> dev;ComPtr<ID3D11DeviceContext> ctx;
 ComPtr<ID3D11PixelShader> ps;ComPtr<ID3D11VertexShader> vs;
 ComPtr<ID3D11Texture2D> target,cpu,input;
 ComPtr<ID3D11ShaderResourceView> picture,letters,atlas;
 ComPtr<ID3D11SamplerState> sampler;
 ComPtr<ID3D11Buffer> constants;
 ComPtr<ID3D11RenderTargetView> rt;
 ComPtr<ID3D11ShaderResourceView> Image(UINT w,UINT h,DXGI_FORMAT format,const BYTE* data,ID3D11Texture2D** save=nullptr) {
   D3D11_TEXTURE2D_DESC desc{w,h,1,1,format,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE};
   ComPtr<ID3D11Texture2D> tex;D3D11_SUBRESOURCE_DATA init{data,4*w,0};
   Hr(dev->CreateTexture2D(&desc,data?&init:nullptr,&tex));
   ComPtr<ID3D11ShaderResourceView> view;Hr(dev->CreateShaderResourceView(tex.Get(),nullptr,&view));
   if(save)*save=tex.Detach();return view;
 }
public:
 Finish(const fs::path& shader,const Pixels& map) {
   Check(map.size()==512*512*4,"Atlas format");
   Hr(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&dev,nullptr,&ctx));
   auto compile=[&](const char* entry,const char* model){
     ComPtr<ID3DBlob> code,msg;
     auto result=D3DCompileFromFile(shader.c_str(),nullptr,nullptr,entry,model,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&msg);
     if(msg)std::cerr<<static_cast<const char*>(msg->GetBufferPointer())<<std::endl;
     Hr(result);return code;
   };
   const auto v=compile("FullScreen","vs_5_0"),p=compile("Grade","ps_5_0");
   Hr(dev->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&vs));
   Hr(dev->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,&ps));
   D3D11_TEXTURE2D_DESC d{width,height,1,1,DXGI_FORMAT_B8G8R8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET};
   Hr(dev->CreateTexture2D(&d,nullptr,&target));Hr(dev->CreateRenderTargetView(target.Get(),nullptr,&rt));
   d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
   Hr(dev->CreateTexture2D(&d,nullptr,&cpu));
   picture=Image(width,height,d.Format,nullptr,input.GetAddressOf());
   letters=Image(width,height,d.Format,Letters().data());
   atlas=Image(512,512,DXGI_FORMAT_R8G8B8A8_UNORM,map.data());
   D3D11_BUFFER_DESC desc{sizeof(Params),D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER};
   Hr(dev->CreateBuffer(&desc,nullptr,&constants));
   D3D11_SAMPLER_DESC sd{};sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;
   sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;sd.MaxLOD=D3D11_FLOAT32_MAX;
   sd.ComparisonFunc=D3D11_COMPARISON_NEVER;Hr(dev->CreateSamplerState(&sd,&sampler));
   D3D11_VIEWPORT view{0,0,float(width),float(height),0,1};ctx->RSSetViewports(1,&view);
   ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
   ctx->OMSetRenderTargets(1,rt.GetAddressOf(),nullptr);ctx->VSSetShader(vs.Get(),nullptr,0);
   ctx->PSSetShader(ps.Get(),nullptr,0);ctx->PSSetSamplers(0,1,sampler.GetAddressOf());
   ID3D11ShaderResourceView* views[]={picture.Get(),letters.Get(),atlas.Get()};
   ctx->PSSetShaderResources(0,3,views);ctx->PSSetConstantBuffers(0,1,constants.GetAddressOf());
 }
 void Apply(Pixels& bytes,const Params& data) {
   bytes.resize(width*height*4);
   if(data.mode<=1)ctx->UpdateSubresource(input.Get(),0,nullptr,bytes.data(),width*4,0);
   ctx->UpdateSubresource(constants.Get(),0,nullptr,&data,0,0);ctx->Draw(3,0);
   ctx->CopyResource(cpu.Get(),target.Get());
   D3D11_MAPPED_SUBRESOURCE m{};Hr(ctx->Map(cpu.Get(),0,D3D11_MAP_READ,0,&m));
   for(UINT i=0;i<height;++i)std::memcpy(bytes.data()+i*width*4,static_cast<BYTE*>(m.pData)+i*m.RowPitch,width*4);
   ctx->Unmap(cpu.Get(),0);
 }
};
inline void Still(const fs::path& path,Pixels& pixels,unsigned step=1) {
 ComPtr<IWICImagingFactory> f;Hr(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&f)));
 ComPtr<IWICStream> stream;Hr(f->CreateStream(&stream));Hr(stream->InitializeFromFilename(path.c_str(),GENERIC_WRITE));
 ComPtr<IWICBitmapEncoder> e;Hr(f->CreateEncoder(GUID_ContainerFormatPng,nullptr,&e));Hr(e->Initialize(stream.Get(),WICBitmapEncoderNoCache));
 ComPtr<IWICBitmapFrameEncode> img;Hr(e->CreateNewFrame(&img,nullptr));Hr(img->Initialize(nullptr));
 Hr(img->SetSize(width/step,height/step));auto format=GUID_WICPixelFormat32bppBGRA;Hr(img->SetPixelFormat(&format));
 Check(format==GUID_WICPixelFormat32bppBGRA,"Still format");
 Pixels scaled;
 if(step>1) {
   scaled.reserve(pixels.size()/step/step);
   for(UINT y=0;y<height;y+=step)for(UINT x=0;x<width;x+=step) {
     const auto it=pixels.begin()+(y*width+x)*4;scaled.insert(scaled.end(),it,it+4);
   }
 }
 auto& data=step>1?scaled:pixels;
 Hr(img->WritePixels(height/step,width*4/step,UINT(data.size()),data.data()));Hr(img->Commit());Hr(e->Commit());
}
}
