#include "engine/Renderer.h"
#include "platform/Win32Window.h"
#include <Windows.h>
#include <filesystem>
#include <iostream>
#include <chrono>
#include <cmath>
#include <array>

namespace {
// Fixed cameras keep material comparisons independent of the free camera and HUD.
using A=authored::Asset;
using F=atlas::Frontier;
struct SurfaceView {
  const char* name;
  A asset;
  DirectX::XMFLOAT3 eye,target;
  F variant=F::Count;
  float yaw=DirectX::XM_PI;
};
constexpr SurfaceView surfaces[]={
  {"cottage",A::Cottage,{2.1f,2.2f,-4.35f},{0,1.42f,0}},
  {"wall",A::Cottage,{.24f,1.1f,-2.36f},{-.13f,1.f,-.82f}},
  {"inn",A::Inn,{-2.34f,2.6f,-5.52f},{0,1.82f,0}},
  {"roof",A::Inn,{2.33f,4.04f,-1.38f},{.72f,2.65f,-.18f}},
  {"slate",A::Cottage,{-2.28f,3.26f,-.65f},{-.58f,2.30f,0}},
  {"store",A::Storehouse,{-3.44f,3.f,-4.05f},{0,1.41f,0}},
  {"hall",A::TrainingHall,{-3.14f,2.6f,-4.65f},{0,1.89f,0}},
  {"tower",A::Tower,{1.69f,2.14f,-3.25f},{0,1.55f,0}},
  {"oak",A::Oak,{.64f,1.91f,-5.16f},{0,1.64f,0}},
  {"trunk",A::Oak,{.65f,.92f,-1.9f},{0,.8f,0}},
  {"crown",A::Oak,{.85f,2.52f,-2.56f},{0,2.4f,-.98f}},
  {"pine",A::Pine,{.48f,2.16f,-5.19f},{0,1.84f,0}},
  {"needles",A::Pine,{-1.53f,1.5f,-1.42f},{-.43f,1.47f,-.44f}},
  {"leaves",A::Oak,{-1.45f,3.58f,-1.73f},{-.77f,2.61f,-.59f}},
  {"snag",A::DeadTree,{.58f,1.72f,-3.98f},{0,1.42f,0}},
  {"stump",A::Stump,{.56f,.89f,-1.13f},{0,.24f,0}},
  {"wolf",A::Wolf,{1.85f,1.04f,-1.25f},{0,.59f,0}},
  {"guard",A::Wolf,{-2.03f,.95f,-.85f},{0,.62f,-.15f}},
  {"ruff",A::Wolf,{-.69f,1.13f,-1.59f},{0,.85f,-.71f},F::Leader},
  {"leader",A::Wolf,{1.1f,.95f,-1.94f},{0,.77f,-.63f},F::Leader},
  {"bristle",A::Boar,{-2.25f,.95f,-.85f},{0,.71f,0}},
  {"boar",A::Boar,{2.14f,1.16f,-1.28f},{0,.71f,0}},
  {"matriarch",A::Boar,{-1.25f,.78f,-2.1f},{0,.84f,-.57f},F::Matriarch},
  {"raider",A::Skeleton,{.98f,1.63f,-2.2f},{0,1.42f,0},F::Raider},
  {"captain",A::Orc,{.86f,1.75f,-1.94f},{0,1.43f,0},F::Captain},
  {"plate",A::Orc,{-.63f,1.62f,-1.29f},{0,1.51f,0},F::Warden},
  {"hunter",A::Revenant,{-.76f,1.39f,-2.52f},{0,1.17f,0},F::Hunter},
};
bool CaptureSurfaces(Renderer& renderer,const std::filesystem::path& dir) {
  for(const auto& view:surfaces) {
    renderer.BeginFrame();
    renderer.SetCamera(view.eye,view.target);
    if(authored::Animated(authored::Slot(view.asset)))
      renderer.DrawAnimatedAsset(view.asset,{},view.yaw,.6f,0,0,0,0,{1,1,1,1},{},view.variant);
    else renderer.DrawAuthoredAsset(view.asset,{},{1,1,1},view.yaw,0);
    if(!renderer.Capture((dir/(std::string(view.name)+".png")).wstring()) ||
       !renderer.EndFrame(false) || !renderer.ValidateDebugMessages()) return false;
  }
  return true;
}
void Frame(Renderer& renderer,unsigned index,float yaw,unsigned lod,float time=0) {
  const auto asset=authored::Asset(index);
  const auto& b=authored::Collection()[index*authored::lodCount].bounds;
  const float height=b.maximum.y-b.minimum.y;
  const float span=std::max({height,b.maximum.x-b.minimum.x,b.maximum.z-b.minimum.z,1.f});
  renderer.BeginFrame();renderer.SetCamera({span*1.0f,height*.8f,-span*1.8f},{0,height*.48f,0});
  renderer.DrawMesh(visual::Mesh::Box,{0,-.06f,0},{span*1.6f,.12f,span*1.6f},{.22f,.25f,.23f,1},visual::Material::Stone);
  if(index<unsigned(authored::Asset::Oak))
    renderer.DrawAnimatedAsset(asset,{0,-b.minimum.y,0},yaw+DirectX::XM_PI,time,time*3,0,.65f,lod);
  else renderer.DrawAuthoredAsset(asset,{0,-b.minimum.y,0},{1,1,1},yaw+DirectX::XM_PI,lod);
  renderer.DrawHudRect(0,0,1,.098f,{.025f,.035f,.05f,.94f});
  renderer.DrawText(.02f,.019f,"BLENDER COLLECTION  /  "+std::to_string(index+1)+" OF "+std::to_string(authored::assetCount)+"  /  "+authored::Name(asset),{.9f,.82f,.6f,1},1.8f);
  renderer.DrawText(.02f,.059f,"Left/Right: model   A/D: rotate   L: detail   Space: turntable   Esc: close",{.73f,.79f,.8f,1},1.1f);
  renderer.DrawHudRect(0,.946f,1,.054f,{.025f,.035f,.05f,.94f});
  renderer.DrawText(.02f,.963f,"Native DirectX 11 materials and shadows | Animated asset review | LOD: "+(lod==3?std::string("automatic"):std::to_string(lod)),{.75f,.8f,.82f,1},1.2f);
}
}
int wmain(int argc,wchar_t** argv) {
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  CoInitializeEx(nullptr,COINIT_MULTITHREADED);
  const bool materials=argc==3&&std::wstring(argv[1])==L"--surfaces";
  const bool capture=materials||(argc==3&&std::wstring(argv[1])==L"--capture");
  if(argc!=1&&!capture) {std::cerr<<"Usage: MediterraneanAssetReview [--capture directory | --surfaces directory]\n";return 2;}
  try {
    Win32Window window;Renderer renderer;
    if(!window.Create(GetModuleHandleW(nullptr),1280,800,L"Mediterranean - Blender asset review",!capture)||
       !renderer.Initialize(window.GetHandle(),1280,800)) {std::wcerr<<renderer.Error();return 1;}
    if(capture) {
      std::filesystem::create_directories(argv[2]);
      if(materials) {
        if(CaptureSurfaces(renderer,argv[2]))return 0;
        std::wcerr<<renderer.Error();return 1;
      }
      for(unsigned i=0;i<authored::assetCount;++i) {
        Frame(renderer,i,.35f,0);
        const auto path=std::filesystem::path(argv[2])/(std::to_wstring(i+1)+L".png");
        if(!renderer.Capture(path.wstring())||!renderer.EndFrame(false)||!renderer.ValidateDebugMessages()) {std::wcerr<<renderer.Error();return 1;}
        std::cout<<"Rendered "<<authored::Name(authored::Asset(i))<<'\n';
      }
      return 0;
    }
    unsigned index=10,lod=3;float yaw=.35f,time=0;bool spin=false;
    std::array<bool,256> previous{};auto last=std::chrono::steady_clock::now();
    for(;;) {
      MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {if(msg.message==WM_QUIT)return 0;TranslateMessage(&msg);DispatchMessageW(&msg);}
      const auto now=std::chrono::steady_clock::now();const float dt=std::min(.05f,std::chrono::duration<float>(now-last).count());last=now;
      if(GetForegroundWindow()==window.GetHandle()) {
        const auto pressed=[&](unsigned key) {const bool down=(GetAsyncKeyState(int(key))&0x8000)!=0;const bool edge=down&&!previous[key];previous[key]=down;return edge;};
        if(pressed(VK_ESCAPE))return 0;
        if(pressed(VK_RIGHT))index=(index+1)%authored::assetCount;
        if(pressed(VK_LEFT))index=(index+authored::assetCount-1)%authored::assetCount;
        if(pressed('L'))lod=(lod+1)%4;
        if(pressed(VK_SPACE))spin=!spin;
        if(GetAsyncKeyState('A')&0x8000)yaw-=dt;
        if(GetAsyncKeyState('D')&0x8000)yaw+=dt;
      } else previous.fill(false);
      if(spin)yaw+=dt*.35f;
      RECT client{};GetClientRect(window.GetHandle(),&client);
      if(client.right<=0||client.bottom<=0) {WaitMessage();continue;}
      if((client.right!=renderer.Width()||client.bottom!=renderer.Height())&&!renderer.Resize(client.right,client.bottom))return 1;
      time+=dt;Frame(renderer,index,yaw,lod,time);if(!renderer.EndFrame())return 1;
    }
  } catch(const std::exception& error) {std::cerr<<error.what();return 1;}
}
