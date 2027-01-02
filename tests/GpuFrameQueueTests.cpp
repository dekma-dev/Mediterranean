#include "engine/GpuFrameQueue.h"
#include "engine/GraphicsDevicePolicy.h"
#include "engine/ThreadCosts.h"
#include <sstream>
#include <iostream>
#include <cstdlib>
#include <type_traits>

void Check(bool ok,const char* message){if(!ok){std::cerr<<message<<'\n';std::exit(1);}}
void SchedulingPolicy(){
  constexpr UINT worker=D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS;
  Check(graphics::WorkerFlags(0x10de,false)==worker && !graphics::WorkerFlags(0x10de,true) &&
        !graphics::WorkerFlags(0,false) && !graphics::WorkerFlags(0x8086,false) &&
        !graphics::WorkerFlags(0x1002,false),"Driver policy crossed its adapter or diagnostic boundary");
  std::vector<UINT> calls;
  const auto result=graphics::TryGraphicsDevice(worker,true,[&](UINT flags) {
    calls.push_back(flags);
    if(flags&D3D11_CREATE_DEVICE_DEBUG)return DXGI_ERROR_SDK_COMPONENT_MISSING;
    return flags?E_INVALIDARG:S_OK;
  });
  Check(result==S_OK && calls==std::vector<UINT>{worker|D3D11_CREATE_DEVICE_DEBUG,worker,0},
        "Lost worker flag on debug fallback or failed to retry the original device");
  calls.clear();
  Check(graphics::TryGraphicsDevice(worker,false,[&](UINT flags){
    calls.push_back(flags);return DXGI_ERROR_DEVICE_REMOVED;
  })==DXGI_ERROR_DEVICE_REMOVED && calls.size()==1,"Masked a real device loss as unsupported scheduling");
  diagnostics::ThreadCosts costs;
  costs.Capture(0);costs.Capture(60);
  std::ostringstream report;costs.Write(report);
  Check(report.str().find("Peak sampled worker CPU")!=std::string::npos,"Native thread sampling failed");
}
void WorkerWindows(){
  struct Sample {unsigned GlitchesSinceEngineStarted=0,ActiveSourceVoiceCount=0,MaximumCyclesPerQuantum=0;} sample;
  diagnostics::SessionWorkers windows;
  unsigned queries=0;
  const auto read=[&]{++queries;return sample;};
  windows.Observe(0,true,true,{0,0,0},read);
  windows.Observe(.5,true,true,{1,145,102},read);
  Check(queries==1,"Mixer polled between intervals");
  sample={1,1,1024};
  windows.Observe(1,true,true,{2,16,0},read);
  windows.Observe(1.1,true,true,{3,300,291},read);
  windows.Interrupt();
  sample={5,6,9000};
  windows.Observe(30,true,true,{4,500,10},read);
  windows.Observe(32,false,true,{5,700,55},read);
  sample={6,3,2048};
  windows.Observe(33,false,true,{6,42,5},read);
  std::ostringstream report;windows.Write(report);
  Check(queries==5 && report.str().find("Foreground CPU windows (at least 1 s): 2")!=std::string::npos &&
    report.str().find("2048 / 3")!=std::string::npos && report.str().find("9000 / 6")==std::string::npos &&
    report.str().find("1 / 1 / 145 / 102")!=std::string::npos &&
    report.str().find("6 / 6 / 42 / 5")!=std::string::npos &&
    report.str().find("Longest frame in complete windows")!=std::string::npos &&
    report.str().find("glitches across measured windows: 2")!=std::string::npos,
    "Focus gap or selection boundary polluted worker profile");
}
int main(){
  SchedulingPolicy();
  WorkerWindows();
  static_assert(!std::is_copy_constructible_v<GpuFrameQueue>);
  Microsoft::WRL::ComPtr<ID3D11Device> device;Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
  Check(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context)),"Create queue-test device");
  D3D11_TEXTURE2D_DESC desc{};desc.Width=desc.Height=512;desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
  desc.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;desc.BindFlags=D3D11_BIND_RENDER_TARGET;
  Microsoft::WRL::ComPtr<ID3D11Texture2D> target,staging;Microsoft::WRL::ComPtr<ID3D11RenderTargetView> view;
  Check(SUCCEEDED(device->CreateTexture2D(&desc,nullptr,&target))&&SUCCEEDED(device->CreateRenderTargetView(target.Get(),nullptr,&view)),"Create queue-test target");
  desc.BindFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  Check(SUCCEEDED(device->CreateTexture2D(&desc,nullptr,&staging)),"Create queue-test readback");
  GpuFrameQueue queue;Check(queue.Initialize(device.Get())&&queue.Available(),"Native GPU completion events unavailable");
  for(int frame=0;frame<180;++frame){
    Check(queue.PendingFrame()==(frame>=2?std::uint64_t(frame-1):0),"Wrong blocking submission at wrap");
    Check(SUCCEEDED(queue.Begin()),"A queued frame must finish without polling");
    Check(!queue.PendingFrame(),"Reclaimed frame remained pending");
    const float color[]={float(frame),.25f,.5f,1};context->ClearRenderTargetView(view.Get(),color);
    if(frame==179)context->CopyResource(staging.Get(),target.Get());
    Check(SUCCEEDED(queue.End(frame+1)),"GPU frame event submission failed");
  }
  context->Flush();
  HRESULT drained;
  do {
    MSG message{};while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE))DispatchMessageW(&message);
    drained=queue.WaitForIdle();
  }while(drained==S_FALSE);
  Check(drained==S_OK && queue.WaitForIdle()==S_OK && queue.Poll()==S_OK,"Full drain must be repeatable");
  const double waited=queue.WaitMilliseconds();
  D3D11_MAPPED_SUBRESOURCE mapped{};Check(SUCCEEDED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped)),"Read drained GPU frame");
  const auto* pixel=static_cast<const float*>(mapped.pData);
  Check(pixel[0]==179&&pixel[1]==.25f&&pixel[2]==.5f&&pixel[3]==1,"Queue drain lost or reordered submitted work");context->Unmap(staging.Get(),0);
  Check(queue.Initialize(device.Get()),"Queue must support a fresh device lifecycle");
  Check(SUCCEEDED(queue.End())&&SUCCEEDED(queue.End()),"Initial two in-flight slots");
  Check(queue.End()==E_UNEXPECTED,"Pending events must not be overwritten by excess producer frames");
  Check(SUCCEEDED(queue.Begin())&&SUCCEEDED(queue.End()),"Queue must recover after producer backpressure");
  queue.Reset();Check(!queue.Initialize(nullptr)&&!queue.Available(),"Missing device must leave the queue unavailable");
  Check(SUCCEEDED(queue.Begin())&&SUCCEEDED(queue.End())&&queue.WaitForIdle()==S_OK,"Unavailable queue must be a no-op fallback");
  std::cout<<"PASS: 180 native GPU frames, event waits, ordered completion, drain/reinitialize, bounded producer and unavailable fallback; event wait ms "<<waited<<'\n';
}
