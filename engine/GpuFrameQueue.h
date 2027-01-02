#pragma once
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <array>
#include <cstdint>

// Bound CPU render-ahead without polling GPU queries or letting Map/Present
// spend a core waiting in the driver. Two frames retain CPU/GPU overlap.
class GpuFrameQueue {
public:
  GpuFrameQueue()=default;
  GpuFrameQueue(const GpuFrameQueue&)=delete;
  GpuFrameQueue& operator=(const GpuFrameQueue&)=delete;
  ~GpuFrameQueue(){Reset();}
  bool Initialize(ID3D11Device* device){
    Reset();
    if(!device||FAILED(device->QueryInterface(IID_PPV_ARGS(device_.GetAddressOf()))))return false;
    for(auto& event:events_)if(!(event=CreateEventW(nullptr,FALSE,FALSE,nullptr))){Reset();return false;}
    return true;
  }
  HRESULT Begin(){
    return Acquire(cursor_,INFINITE,false);
  }
  // S_FALSE means the slot is still pending (Poll) or window messages woke
  // the wait. Neither path consumes/replaces the outstanding completion event.
  HRESULT Poll(){return Acquire(cursor_,0,false);}
  HRESULT WaitForCapacity(){return Acquire(cursor_,INFINITE,true);}
  // A free producer slot does not mean the last submitted image is ready.
  // Walk in submission order without changing the next producer slot. A
  // message wake can split the drain across multiple owner-loop iterations.
  HRESULT WaitForIdle(){
    for(size_t i=0;i<events_.size();++i){
      const HRESULT result=Acquire((cursor_+i)%events_.size(),INFINITE,true);
      if(result!=S_OK)return result;
    }
    return S_OK;
  }
private:
  friend struct FrameAdmissionTestAccess;
  HRESULT Acquire(size_t slot,DWORD milliseconds,bool messages){
    if(!device_||!pending_[slot])return S_OK;
    LARGE_INTEGER start{},end{},frequency{};if(milliseconds)QueryPerformanceCounter(&start);
    // DXGI also signals completion on device removal. Keep the event alive
    // until then; closing a pending event on a timeout could race the driver.
    const DWORD result=messages?MsgWaitForMultipleObjectsEx(1,&events_[slot],milliseconds,QS_ALLINPUT,MWMO_INPUTAVAILABLE):
      WaitForSingleObject(events_[slot],milliseconds);
    const DWORD error=result==WAIT_FAILED?GetLastError():ERROR_GEN_FAILURE;
    if(milliseconds){
      QueryPerformanceCounter(&end);QueryPerformanceFrequency(&frequency);
      if(frequency.QuadPart>0)waitMilliseconds_+=double(end.QuadPart-start.QuadPart)*1000/double(frequency.QuadPart);
    }
    if(result==WAIT_TIMEOUT || (messages && result==WAIT_OBJECT_0+1))return S_FALSE;
    if(result!=WAIT_OBJECT_0)return HRESULT_FROM_WIN32(error);
    pending_[slot]=false;return S_OK;
  }
public:
  std::uint64_t PendingFrame()const{return pending_[cursor_]?frames_[cursor_]:0;}
  HRESULT End(std::uint64_t frame=0){
    if(!device_)return S_OK;
    if(pending_[cursor_])return E_UNEXPECTED;
    const HRESULT result=device_->EnqueueSetEvent(events_[cursor_]);
    if(SUCCEEDED(result)){frames_[cursor_]=frame;pending_[cursor_]=true;cursor_=(cursor_+1)%events_.size();}
    return result;
  }
  bool Available()const{return device_!=nullptr;}
  double WaitMilliseconds()const{return waitMilliseconds_;}
  void Reset(){
    for(size_t i=0;i<events_.size();++i)if(events_[i]){
      if(pending_[i])WaitForSingleObject(events_[i],INFINITE);
      CloseHandle(events_[i]);events_[i]=nullptr;pending_[i]=false;
    }
    device_.Reset();cursor_=0;frames_={};waitMilliseconds_=0;
  }
private:
  Microsoft::WRL::ComPtr<IDXGIDevice2> device_;
  std::array<HANDLE,2> events_{};
  std::array<bool,2> pending_{};
  std::array<std::uint64_t,2> frames_{};
  size_t cursor_=0;
  double waitMilliseconds_=0;
};
