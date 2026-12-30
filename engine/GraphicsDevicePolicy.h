#pragma once
#include <d3d11.h>

namespace graphics {
// Leave unprofiled drivers alone. This is a device-local scheduling request,
// not a single-threaded API contract. In particular it does not constrain
// future resource creation or CPU texture decoding.
inline UINT WorkerFlags(UINT vendor,bool driverDefault) {
  return !driverDefault && vendor==0x10deu ?
    UINT(D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS):0u;
}

// Retry the same presentation mode before falling back to another swap effect.
// A missing debug layer must not silently cancel the worker policy.
template<class Create>
HRESULT TryGraphicsDevice(UINT workerFlags,bool debug,const Create& create) {
  const auto attempt=[&](UINT flags) {
    HRESULT hr=create(flags|(debug?UINT(D3D11_CREATE_DEVICE_DEBUG):0u));
    if(debug && hr==DXGI_ERROR_SDK_COMPONENT_MISSING) {
      debug=false;
      hr=create(flags);
    }
    return hr;
  };
  const auto result=attempt(workerFlags);
  if(workerFlags && (result==E_INVALIDARG || result==DXGI_ERROR_INVALID_CALL ||
                     result==DXGI_ERROR_UNSUPPORTED || result==E_NOTIMPL))return attempt(0);
  return result;
}
}
