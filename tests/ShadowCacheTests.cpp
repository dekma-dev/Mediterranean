#include "engine/Renderer.h"
#include "game/Game.h"
#include "platform/Win32Window.h"
#include <filesystem>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
void Check(bool v,const char* why){if(!v)throw std::runtime_error(why);}
using Bytes=std::vector<char>;
Bytes Capture(Renderer& r,const std::filesystem::path& path){
  Check(r.Capture(path.wstring()) && r.EndFrame(false),"Capture shadow cache");
  Check(r.ValidateDebugMessages(),"Shadow cache D3D validation");
  std::ifstream file(path,std::ios::binary);return {std::istreambuf_iterator<char>(file),{}};
}
// Sample both shaders on the same frozen scene. Reverse each pair so GPU
// clocks and unrelated work cannot consistently favour the second variant.
enum class Comparison { Surfaces, Visibility, ProvinceLight, Scenery, Rigid };
void SurfaceComparison(Renderer& r,Comparison comparison=Comparison::Surfaces) {
  const bool visibility=comparison==Comparison::Visibility,province=comparison==Comparison::ProvinceLight;
  const bool scenery=comparison==Comparison::Scenery;
  const bool rigid=comparison==Comparison::Rigid;
  auto game=std::make_unique<Game>();game->Initialize();
  const auto original=game->State().Save();
  Check(r.Resize(1920,1080),"Surface comparison resize");
  r.MeasureGpuPasses(true);
  r.MeasureWorldPreparation(scenery);
  bool match=true;
  std::vector<rpg::Vec2> points={{0,-10},{-68,74},{53,100},{73,-91},{-111,111},{-39,-85}};
  // The actual run goes northwest, through several overlapping stands.
  if(province || scenery || rigid)points.insert(points.end(),{{-86.675f,84.001f},{-91.374f,89.944f},{-92.291f,91.103f}});
  for(auto point:points) {
    auto data=original;
    const auto start=data.find('\n',data.find("PROFILE "))+1;
    data.replace(start,data.find(' ',data.find(' ',start)+1)-start,std::to_string(point.x)+" "+std::to_string(point.z));
    Check(game->RestoreSnapshot(data),"Surface sample location");
    game->ExecuteFrame({},.016f);
    const bool marsh=(province || scenery || rigid) && point.x<-85 && point.z<100;
    game->SetCameraOrbit(marsh?-.68f:.85f,marsh?.30f:.42f,10);
    using Pixels=std::vector<std::uint8_t>;
    const auto draw=[&](bool specialized,Pixels* pixels=nullptr) {
      if(rigid)r.SetRigidShadersEnabled(specialized);
      else if(scenery)r.SetSceneryFilteringEnabled(specialized);
      else if(province)r.SetProvinceCloudLight(specialized);
      else if(visibility)r.SetShadowVisibilityEnabled(specialized);
      else r.SetSpecializedSurfaces(specialized);
      Check(r.BeginFrame(),"Surface begin");
      game->Render(r);
      if(pixels)Check(r.CapturePixels(*pixels),"Read surface");
      Check(r.EndFrame(false),"Surface end");
    };
    draw(false);draw(true);
    Pixels before,after;
    // After changing regions the first few reference frames can still
    // differ. Compare only after the unmodified path itself is stable.
    draw(false,&before);
    for(unsigned frame=0;frame<12;++frame) {
      draw(false,&after);
      if(after==before)break;
      before.swap(after);
    }
    Check(after==before,"Reference image is still changing");
    draw(true,&after);
    Check(!before.empty() && before.size()==after.size(),"Inconsistent surface frame");
    unsigned changed=0,peak=0;
    std::uint64_t error=0;
    for(size_t i=0;i<before.size();++i) {
      const auto delta=unsigned(std::abs(int(before[i])-int(after[i])));
      peak=std::max(peak,delta);changed+=delta>0;error+=delta;
    }
    const double mean=double(error)/before.size();
    if(province)match&=peak<=2 && mean<=.02; // Same budget as ShadowTests.
    else match&=peak<=((visibility || scenery || rigid)?0u:1u);
    if(scenery) {
      const auto& stats=r.ShadowCacheStats();
      Check(stats.replayHits && stats.reusedViews && stats.filteredRecords>1000,"Stationary scenery filtering inactive");
      Check(r.SceneryVisibilityBytes()<=2*game->StaticSceneInstances(),"Oversized scenery mask cache");
      std::cout<<"filtered "<<stats.filteredRecords<<" of "<<game->StaticSceneInstances()<<" ";
    }
    if(visibility) {
      const auto& stats=r.ShadowCacheStats();
      std::cout<<"skipped uploads "<<stats.skippedUploads<<" shadow triangles "<<stats.culledTriangles
               <<" color triangles "<<stats.culledColorTriangles<<" detail only "<<stats.detailOnlyTriangles<<" ";
      Check(stats.hits && stats.skippedUploads,"No shadow-only uploads avoided");
    }
    struct Cost { double full=0,opaque=0,setup=0;int count=0; };
    Cost cost[2]{};
    std::vector<double> timings[2][2];
    constexpr int pairs=48;
    const auto first=r.GpuFrame()+1;
    for(int i=0;i<2*pairs+5;++i) {
      // Alternate footprints every frame to charge both sides the cost of
      // rebuilding the field, even though the camera and poses stay fixed.
      const auto mode=[province](int tick) {return province?(tick&1):((tick^(tick>>1))&1);};
      const bool moving=i>=pairs;
      if(scenery && moving)game->SetCameraOrbit(.85f+.11f*(i/2),.37f,10);
      draw(mode(i)!=0);
      if(scenery && i<2*pairs) {
        const auto& stats=r.ShadowCacheStats();
        Check(stats.replayHits==unsigned(mode(i)) && stats.reusedViews==unsigned(mode(i) && !moving),
              "Stale view after orbit or inactive reference path");
        timings[moving][mode(i)].push_back(stats.prepareMs);
      }
      for(size_t j=0;j<r.GpuReadyCount();++j) {
        const auto& result=r.GpuReady()[j];
        if(!result.detailed || result.frame<first || result.frame>=first+2*pairs)continue;
        auto& sample=cost[mode(int(result.frame-first))];
        ++sample.count;sample.full+=result.milliseconds;
        sample.opaque+=result.passes[unsigned(GpuBoundary::Opaque)];
        sample.setup+=result.passes[unsigned(GpuBoundary::Setup)];
      }
    }
    std::cout<<point.x<<","<<point.z<<" changed channels "<<changed<<" peak "<<peak;
    if(scenery) {
      for(int moving=0;moving<2;++moving) {
        std::cout<<(moving?" orbit ms":" still ms");
        for(auto& samples:timings[moving]) {
          std::sort(samples.begin(),samples.end());
          std::cout<<" "<<samples[samples.size()/2];
        }
      }
      draw(false,&before);draw(true,&after);
      Check(before==after,"Orbit changed scenery pixels");
    }
    if(province)std::cout<<" mean "<<mean;
    for(const auto& sample:cost) {
      Check(sample.count>0,"No surface measurements");
      std::cout<<"  samples "<<sample.count<<" opaque "<<sample.opaque/sample.count<<" full "<<sample.full/sample.count;
      if(province)std::cout<<" setup "<<sample.setup/sample.count;
    }
    std::cout<<std::endl;
  }
  Check(match && r.ValidateDebugMessages(),"Surface comparison failed");
}
void World(Renderer& r,const std::filesystem::path& out){
  auto game=std::make_unique<Game>();game->Initialize();
  unsigned rebuilt=0;
  for(int pose=0;pose<6;++pose){
    game->ExecuteFrame({},.025f);game->SetCameraOrbit(pose*.65f,.25f+pose*.06f,5.f+pose*3);
    if(pose==4)game->OpenPanel(ui::Panel::Character);
    if(pose==5){game->OpenPanel(ui::Panel::Inventory);Check(r.Resize(1280,720),"Resize cache renderer");}
    r.SetStaticShadowCacheEnabled(true);
    Check(r.BeginFrame(),"World miss begin");game->Render(r);auto miss=Capture(r,out/(std::to_string(pose)+"-miss.png"));
    rebuilt+=r.ShadowCacheStats().rebuilds;
    if(pose==0)Check(r.ShadowCacheStats().rebuilds==1,"World cache did not build");
    if(pose==0) {
      // Deliberately overwrite the live near slice with a different light,
      // frustum and animated subject. The very next world must match exactly.
      const visual::StageLighting light{0,1};
      Check(r.BeginFrame() && r.BeginPortrait(0,0,1,1,1,false,1,&light),"Lit preview begin");
      CharacterOutfit outfit;outfit.appearance.face[0]=100;outfit.appearance.age=87;
      DrawCharacter(r,{0,0},0,.3f,{.5f,.6f,.7f,1},0,0,outfit,animation::Idle(.7f));
      Check(r.EndPortrait() && r.EndFrame(false),"Lit preview end");
      Check(!r.ShadowCacheStats().hits && !r.ShadowCacheStats().rebuilds,"Preview modified world cache");
    }
    Check(r.BeginFrame(),"World hit begin");game->Render(r);auto hit=Capture(r,out/(std::to_string(pose)+"-hit.png"));
    Check(r.ShadowCacheStats().hits==1 && r.ShadowCacheStats().avoidedTriangles>1000000,"World static shadows were not reused");
    Check(r.ShadowCacheStats().replayHits==1 && r.ShadowCacheStats().filteredRecords>1000,
          "Static world still copied in full");
    Check(r.ShadowCacheStats().keyUpdates==0 && r.ShadowCacheKeyBytes()<=Renderer::maxWorldInstances*68,
      "Stable shadows rewrote their keys or exceeded their storage budget");
    const auto hitTriangles=r.Triangles();Check(miss==hit,"Cache hit changed the world image");
    r.SetStaticShadowCacheEnabled(false);r.SetShadowVisibilityEnabled(false);r.SetRigidShadersEnabled(false);
    Check(r.BeginFrame(),"World reference begin");game->Render(r);auto reference=Capture(r,out/(std::to_string(pose)+"-reference.png"));
    Check(hit==reference && hitTriangles<r.Triangles(),"Cached shadows differ from the original complete pass or save no triangles");
    r.SetShadowVisibilityEnabled(true);r.SetRigidShadersEnabled(true);
  }
  Check(rebuilt==1,"Camera LOD changes unnecessarily rebuilt the fixed high-detail far shadow");
}
void SubmissionOrder(Renderer& r) {
  visual::StaticScene scene,extra;
  const auto box=[&](float x,float z,float red) {
    r.DrawMesh(visual::Mesh::Box,{x,0,z},{1,1,1},{red,.3f,.5f,1},visual::Material::Plain);
  };
  const auto submit=[&](bool fast,bool multiple,bool invalidate) {
    r.SetStaticShadowCacheEnabled(true);
    r.SetSceneryFilteringEnabled(fast);
    Check(r.BeginFrame(),"Ordered scenery begin");
    r.SetCamera({0,2,-6},{0,0,0});
    box(80,0,.8f);
    r.DrawStaticScene(scene,[&]{box(0,0,.2f);box(80,0,.6f);box(-80,0,.1f);});
    box(80,0,.4f);
    if(invalidate)scene.Invalidate();
    if(multiple)r.DrawStaticScene(extra,[&]{box(81,0,.9f);});
    // Change both the view and the near cascade after all submissions.
    r.SetCamera({80,2,-6},{80,0,0});
    std::vector<std::uint8_t> pixels;
    Check(r.CapturePixels(pixels) && r.EndFrame(false) && r.ValidateDebugMessages(),"Ordered scenery end");
    return pixels;
  };
  const auto full=submit(false,false,false);
  Check(full==submit(true,false,false) && r.ShadowCacheStats().filteredRecords,"Late camera or insertion order lost");
  Check(full==submit(true,false,true) && !scene.Instances(),"Queued recording died on invalidation");
  Check(full==submit(true,false,false) && !r.ShadowCacheStats().replayHits,"New recording reused an expired source");
  const auto combined=submit(true,true,false);
  Check(!r.ShadowCacheStats().replayHits && combined!=full,"Second static submission lost");
  Check(combined==submit(false,true,false),"Combined recording changed draw order");
  r.SetSceneryFilteringEnabled(true);
}
void MixedBatches(Renderer& r) {
  const auto draw=[&](bool rigid,float travel) {
    r.SetRigidShadersEnabled(rigid);
    Check(r.BeginFrame(),"Mixed batch begin");
    r.SetCamera({4,3,-6},{0,1,0});
    r.SetAtmosphereTime(travel);
    // The first instance in each pair needs no animation. The second one
    // must force the entire draw onto the general vertex path.
    r.DrawAuthoredAsset(authored::Asset::Handcart,{-1.6f,0,0},{1,1,1},0,3);
    r.DrawRollingCart({1.6f,0,0},0,0,0,1,travel);
    r.DrawMesh(visual::Mesh::Canopy,{-1.6f,2,0},{2,1,2},{.7f,.5f,.3f,1},visual::Material::Plain);
    r.DrawMesh(visual::Mesh::Canopy,{1.6f,2,0},{2,1,2},{.7f,.5f,.3f,1},visual::Material::Cloth);
    std::vector<std::uint8_t> pixels;
    Check(r.CapturePixels(pixels) && r.EndFrame(false) && r.ValidateDebugMessages(),"Mixed batch end");
    return pixels;
  };
  const auto start=draw(false,0),moving=draw(false,.7f);
  Check(start!=moving && moving==draw(true,.7f) && start==draw(true,0),"Mixed draw lost wheel or canopy motion");
}
void Invalidation(Renderer& r,const std::filesystem::path& out){
  visual::StaticScene scene;float wall=1,dynamic=0,red=.6f;bool include=true;
  const auto draw=[&](const std::string& name){
    Check(r.BeginFrame(),"Fixture begin");r.SetCamera({5,5,-8},{0,0,0});
    r.DrawStaticScene(scene,[&]{
      r.DrawMesh(visual::Mesh::Box,{0,-.2f,0},{12,.2f,12},{.6f,.6f,.6f,1},visual::Material::Plain);
      if(include)r.DrawMesh(visual::Mesh::Box,{wall,1,0},{1,2,1},{red,.4f,.2f,1},visual::Material::Plain);
    });
    r.DrawMesh(visual::Mesh::Box,{dynamic,.6f,-1.5f},{.6f,1.2f,.6f},{.2f,.3f,.7f,1},visual::Material::Plain);
    return Capture(r,out/(name+".png"));
  };
  r.SetStaticShadowCacheEnabled(true);draw("initial");Check(r.ShadowCacheStats().rebuilds==1,"Initial depth");
  const auto first=draw("stable");Check(r.ShadowCacheStats().hits==1,"Stable depth not reused");
  Check(r.ShadowCacheStats().detailOnlyTriangles>0,"Central dynamic caster rendered into both cascades");
  // A receiver beyond the detail layer must override an earlier candidate,
  // including when the camera points at a different height than the player.
  Check(r.BeginFrame(),"Depth fallback begin");
  r.SetCamera({-40,45,-24},{0,0,0});
  r.DrawStaticScene(scene,[]{});
  r.DrawMesh(visual::Mesh::Box,{0,0,0},{1,1,1},{1,1,1,1},visual::Material::Plain);
  r.DrawMesh(visual::Mesh::Sphere,{39.6f,-35.2f,24.2f},{1,1,1},{1,1,1,1},visual::Material::Plain);
  Check(r.EndFrame(false)&&r.ShadowCacheStats().hits && !r.ShadowCacheStats().detailOnlyTriangles,
        "Receiver beyond the end of the detail layer lost a dynamic caster");
  red=.2f;scene.Invalidate();const auto tinted=draw("tinted");
  Check(r.ShadowCacheStats().hits==1 && r.ShadowCacheStats().keyUpdates==0 && tinted!=first,"Tint invalidated depth or failed to change color");
  r.SetStaticShadowCacheEnabled(false);Check(tinted==draw("tinted-reference"),"Depth key omitted a necessary shader input");
  r.SetStaticShadowCacheEnabled(true);
  dynamic=2;const auto moved=draw("dynamic");Check(r.ShadowCacheStats().hits==1 && first!=moved,"Dynamic caster froze");
  wall=-2;scene.Invalidate();const auto changed=draw("changed");Check(r.ShadowCacheStats().rebuilds==1,"Moved static geometry retained old depth");
  r.SetStaticShadowCacheEnabled(false);Check(changed==draw("changed-reference"),"Rebuilt depth changed pixels");
  r.SetStaticShadowCacheEnabled(true);draw("restore");include=false;scene.Invalidate();const auto removed=draw("removed");
  Check(r.ShadowCacheStats().rebuilds==1,"Removed static caster retained depth");
  r.SetStaticShadowCacheEnabled(false);Check(removed==draw("removed-reference"),"Removed caster left ghost shadow");
  // The cloth is replayed from a static scene but moves in the vertex shader.
  // In isolation it must not create or reuse a static depth entry.
  visual::StaticScene awning;
  r.SetStaticShadowCacheEnabled(true);
  for(int frame=0;frame<2;++frame) {
    Check(r.BeginFrame(),"Awning begin");r.SetCamera({5,5,-8},{0,1,0});
    r.SetAtmosphereTime(frame*.5);
    r.DrawStaticScene(awning,[&] {
      r.DrawMesh(visual::Mesh::Canopy,{0,2,0},{5,1,3},{.7f,.48f,.26f,1},visual::Material::Cloth);
    });
    Check(r.EndFrame(false) && r.ValidateDebugMessages(),"Awning frame");
    Check(!r.ShadowCacheStats().rebuilds && !r.ShadowCacheStats().hits,"Moving awning frozen in static depth");
  }
}
}
int main(int argc,char** argv)try{
  Check(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)),"COM");
  const auto out=std::filesystem::current_path()/"shadow-cache-review";std::filesystem::create_directories(out);
  Win32Window window;Check(window.Create(GetModuleHandleW(nullptr),960,600,L"Shadow cache validation",false),"Window");
  auto r=std::make_unique<Renderer>();Check(r->Initialize(window.GetHandle(),960,600),"Renderer");
  if(argc==2 && std::string(argv[1])=="--surfaces"){SurfaceComparison(*r);return 0;}
  if(argc==2 && std::string(argv[1])=="--visibility"){SurfaceComparison(*r,Comparison::Visibility);return 0;}
  if(argc==2 && std::string(argv[1])=="--province-light"){SurfaceComparison(*r,Comparison::ProvinceLight);return 0;}
  if(argc==2 && std::string(argv[1])=="--scenery"){SurfaceComparison(*r,Comparison::Scenery);return 0;}
  if(argc==2 && std::string(argv[1])=="--rigid"){SurfaceComparison(*r,Comparison::Rigid);return 0;}
  World(*r,out);SubmissionOrder(*r);MixedBatches(*r);Invalidation(*r,out);
  r.reset();r=std::make_unique<Renderer>();Check(r->Initialize(window.GetHandle(),960,600),"Reconstructed renderer");
  Invalidation(*r,out);
  std::cout<<"PASS: exact native depth reuse, live casters, static move/removal, camera/LOD, portraits, resize and reconstruction\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
