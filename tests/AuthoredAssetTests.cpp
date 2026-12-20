#include "engine/AuthoredAssets.h"
#include "engine/Canopy.h"
#include "engine/Polearm.h"
#include "engine/WolfAnimation.h"
#include "engine/Renderer.h"
#include "platform/Win32Window.h"
#include "game/AuthoredActorMotion.h"
#include "game/EnemyDefeat.h"
#include "game/Game.h"
#include "tests/DashFixture.h"
#include <filesystem>
#include <iostream>
#include <limits>
#include <cstring>
#include <stdexcept>

void Check(bool ok,const char* message) {if(!ok)throw std::runtime_error(message);}
template<class T> void Put(std::string& bytes,std::size_t offset,T value) {std::memcpy(bytes.data()+offset,&value,sizeof(value));}
void Reject(const std::string& bytes) {bool rejected=false;try{authored::Decode(bytes);}catch(const std::runtime_error&){rejected=true;}Check(rejected,"Malformed authored archive accepted");}
void WeaponRig(const authored::Library& library) {
 using namespace authored::polearm;
 using namespace DirectX;
 using A=authored::Asset;
 constexpr unsigned expected[][3]={{992,439,274},{31,19,12}};
 for(auto asset:{A::Orc,A::Skeleton}) {
   const auto& bind=asset==A::Orc?axe:spear;
   for(unsigned lod=0;lod<authored::lodCount;++lod) {
     const auto& mesh=library[unsigned(asset)*authored::lodCount+lod].geometry;
     std::vector<visual::SkinInfluence> weights(mesh.vertices.size());
     Attach(asset,mesh,weights.data());
     unsigned count=0;
     for(const auto& v:weights)if(v.bones[0]==authored::polearm::socket && v.weights.x==1)++count;
     Check(count==expected[asset==A::Skeleton][lod],"Lost a weapon island or attached clothing");
     for(std::size_t i=0;i<mesh.indices.size();i+=3) {
       const auto bone=weights[mesh.indices[i]].bones[0];
       for(int j=1;j<3;++j)Check(weights[mesh.indices[i+j]].bones[0]==bone,"Tear across weapon surface");
     }
   }
   for(float force:{0.f,.5f,1.f})for(float w:{0.f,.5f,1.f}) {
     authored::Gesture gesture;gesture.braceWeight=w;gesture.braceTarget={.12f,1.21f,1.22f};
     const auto rig=authored::Pose(asset,.63f,.7f,force,.4f,gesture);
     const auto grip=XMLoadFloat3(&bind.grip),edge=XMLoadFloat3(&bind.edge);
     const auto transform=XMLoadFloat4x4(&rig.joints[authored::polearm::socket]);
     const auto wrist=XMVector3TransformCoord(grip,XMLoadFloat4x4(&rig.joints[9]));
     const auto tip=XMVector3TransformCoord(edge,transform);
     const auto distance=[](FXMVECTOR a,FXMVECTOR b){return XMVectorGetX(XMVector3Length(a-b));};
     Check(distance(wrist,XMVector3TransformCoord(grip,transform))<.0001f,"Detached hostile weapon");
     Check(std::abs(distance(wrist,tip)-distance(grip,edge))<.0001f,"Deformed hostile weapon");
     if(w==1)Check(distance(tip,XMLoadFloat3(&gesture.braceTarget))<.01f,"Missed reachable contact");
   }
 }
}
void CheckCrown(authored::Asset asset,const authored::Library& library,unsigned lod=0) {
  const bool pine=asset==authored::Asset::Pine;
  const auto& source=library[unsigned(asset)*authored::lodCount+lod].geometry;
  auto upload=source;
  const unsigned count=visual::MapCanopy(upload,pine);
  Check(count>0 && upload.indices==source.indices,"Lost the canopy during UV mapping");
  for(unsigned i=0;i<upload.vertices.size();++i) {
    const auto& s=source.vertices[i];
    const auto& v=upload.vertices[i];
    if(s.color.w!=float(visual::Material::Leaves)) {
      Check(!std::memcmp(&s,&v,sizeof(v)),"Leaf coordinates leaked into bark");
      continue;
    }
    Check(v.color.w==s.color.w && v.color.x<0 && v.color.x>=-1 &&
          v.color.y>=0 && v.color.y<=1 && v.color.z>=0 && v.color.z<=1,"Invalid canopy UV or leaf dye");
    Check(!std::memcmp(&v.position,&s.position,sizeof(v.position)) &&
          !std::memcmp(&v.normal,&s.normal,sizeof(v.normal)),"Changed branch silhouette or normals");
  }
  // A disconnected back would let the other side fill the needle gaps.
  const auto at=[&](std::size_t i){return upload.vertices[upload.indices[i]].color;};
  for(std::size_t i=0;i<upload.indices.size();i+=3) {
    if(at(i).w!=float(visual::Material::Leaves))continue;
    const auto a=at(i),b=at(i+1),c=at(i+2);
    Check(a.z==b.z && b.z==c.z && std::abs((b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x))>1e-6f,
          "Leaf dye split or texture collapsed");
  }
}
int main() {
 try {
  CoInitializeEx(nullptr,COINIT_MULTITHREADED);
  const auto source=std::string(authored::EmbeddedBytes());
  const auto& library=authored::Collection();std::size_t triangles=0,bytes=0;
  WeaponRig(library);
  CheckCrown(authored::Asset::Oak,library);
  CheckCrown(authored::Asset::Pine,library);
  CheckCrown(authored::Asset::Pine,library,1);
  const auto catalog=authored::Inspect(source);
  for(unsigned i=0;i<authored::meshCount;++i){
    const auto single=authored::DecodeMesh(authored::Asset(i/authored::lodCount),i%authored::lodCount);
    const auto& original=library[i];
    Check(catalog[i].vertices==original.geometry.vertices.size() && catalog[i].indices==original.geometry.indices.size(),"Runtime metadata counts differ from decoded archive");
    Check(std::memcmp(&catalog[i].bounds,&original.bounds,sizeof(authored::Bounds))==0,"Runtime metadata bounds changed");
    Check(single.geometry.indices==original.geometry.indices && single.geometry.vertices.size()==original.geometry.vertices.size() &&
      std::memcmp(single.geometry.vertices.data(),original.geometry.vertices.data(),single.geometry.vertices.size()*sizeof(visual::Vertex))==0,"Single-mesh upload changed authored geometry");
  }
  for(const auto invalid:{authored::Asset::Count,authored::Asset(999)}){bool rejected=false;
    try{authored::DecodeMesh(invalid);}catch(const std::runtime_error&){rejected=true;}Check(rejected,"Invalid mesh selection accepted");}
  const auto wolfBytes=std::string(authored::wolf::EmbeddedBytes());
  const auto& wolf=authored::wolf::Collection();Check(wolf.bones==30,"Wolf anatomical skeleton lost joints");
  const auto rejectWolf=[](const std::string& b){bool rejected=false;try{authored::wolf::Decode(b);}catch(const std::runtime_error&){rejected=true;}Check(rejected,"Malformed wolf animation accepted");};
  rejectWolf(wolfBytes.substr(0,wolfBytes.size()-1));
  auto brokenWolf=wolfBytes;Put(brokenWolf,8,33u);rejectWolf(brokenWolf);
  brokenWolf=wolfBytes;Put(brokenWolf,20,30u);rejectWolf(brokenWolf);
  brokenWolf=wolfBytes;Put(brokenWolf,36,std::numeric_limits<float>::quiet_NaN());rejectWolf(brokenWolf);
  brokenWolf=wolfBytes;brokenWolf.push_back('x');rejectWolf(brokenWolf);
  for(const auto& m:library) {triangles+=m.geometry.indices.size()/3;bytes+=m.geometry.vertices.size()*40+m.geometry.indices.size()*4;}
  Check(bytes<authored::archiveBudget,"Authored geometry budget");
  const auto pine=unsigned(authored::Asset::Pine)*authored::lodCount;
  Check(library[pine+1].geometry.indices.size()<library[pine].geometry.indices.size()*.6 &&
        library[pine+2].geometry.indices.size()<library[pine+1].geometry.indices.size()*.6,
        "Pine needle shoots must reduce at both distant LODs");
  for(auto size:{std::size_t(0),std::size_t(15),source.size()-1})Reject(source.substr(0,size));
  auto bad=source;Put(bad,0,0u);Reject(bad);
  bad=source;Put(bad,4,2u);Reject(bad);
  bad=source;Put(bad,16,0xffffffffu);Reject(bad);
  bad=source;Put(bad,48,std::numeric_limits<float>::quiet_NaN());Reject(bad);
  bad=source;Put(bad,60,0.f);Put(bad,64,0.f);Put(bad,68,0.f);Reject(bad);
  bad=source;Put(bad,84,99.f);Reject(bad);
  bad=source;Put(bad,48+library[0].geometry.vertices.size()*40,0xffffffffu);Reject(bad);
  bad=source;bad.push_back('x');Reject(bad);
  Check(authored::SelectLod(300)==0&&authored::SelectLod(150)==1&&authored::SelectLod(30)==2,"Distance LOD thresholds");
  const auto muzzle=authored::Influence(authored::Asset::Boar,{.12f,.66f,1.1f});
  Check(muzzle.bones[0]==1&&muzzle.weights.x>.99f,"Lowered boar muzzle must follow the head, not a foreleg");
  Win32Window window;Renderer renderer;
  Check(window.Create(GetModuleHandleW(nullptr),960,720,L"Authored asset checks",false),"Hidden window");
  Check(renderer.Initialize(window.GetHandle(),960,720),"Embedded GPU buffers");
  for(unsigned a=0;a<unsigned(authored::Asset::Oak);++a) {
    const auto asset=authored::Asset(a);
    const auto rest=authored::Pose(asset,0),moving=authored::Pose(asset,1,.8f,.6f,1);
    float displacement=0;
    for(unsigned lod=0;lod<authored::lodCount;++lod) {
      for(const auto& vertex:library[a*authored::lodCount+lod].geometry.vertices) {
        const auto weights=authored::Influence(asset,vertex.position);
        const float ws[]={weights.weights.x,weights.weights.y,weights.weights.z,weights.weights.w};float sum=0;
        for(unsigned k=0;k<4;++k){Check(weights.bones[k]<(asset==authored::Asset::Wolf?30u:visual::bodyBones)&&std::isfinite(ws[k])&&ws[k]>=0,"Invalid animation influence");sum+=ws[k];}
        Check(std::abs(sum-1)<1e-5f,"Unnormalized animation influence");
        const auto bind=visual::SkinVertex(vertex,weights,rest),posed=visual::SkinVertex(vertex,weights,moving);
        Check(std::abs(bind.position.x-vertex.position.x)+std::abs(bind.position.y-vertex.position.y)+std::abs(bind.position.z-vertex.position.z)<1e-5f,"Bind pose changed mesh");
        Check(std::isfinite(posed.position.x)&&std::isfinite(posed.position.y)&&std::isfinite(posed.position.z),"Nonfinite animated vertex");
        displacement+=std::abs(posed.position.y-bind.position.y)+std::abs(posed.position.z-bind.position.z);
      }
      renderer.BeginFrame();renderer.SetCamera({3,2,-5},{0,1,0});
      renderer.DrawAnimatedAsset(asset,{0,0,0},DirectX::XM_PI,1,.8f,.6f,1,lod);
      Check(renderer.Capture(L"authored-motion-"+std::to_wstring(a)+L"-"+std::to_wstring(lod)+L".png")&&renderer.EndFrame(false)&&renderer.ValidateDebugMessages(),"Animated color/shadow/LOD render failed");
    }
    Check(displacement>1,"Actor remained static");
  }
  visual::StaticScene cached;
  for(auto asset:{authored::Asset::Orc,authored::Asset::Skeleton,authored::Asset::Revenant}) {
    const auto pose=authored::Pose(asset,1,DirectX::XM_PIDIV2,.7f,1);
    Check(std::abs(pose.joints[3]._23-pose.joints[2]._23)+std::abs(pose.joints[3]._22-pose.joints[2]._22)>.1f,"Swing knee remains locked to thigh");
    Check(std::abs(pose.joints[9]._22-pose.joints[8]._22)>.01f,"Striking elbow remains locked to upper arm");
    bool shin=false,forearm=false;
    for(const auto& v:library[unsigned(asset)*3].geometry.vertices) {
      const auto w=authored::Influence(asset,v.position);const float weights[]={w.weights.x,w.weights.y,w.weights.z,w.weights.w};
      for(unsigned k=0;k<4;++k) {shin|=(w.bones[k]==3||w.bones[k]==5)&&weights[k]>.5f;forearm|=(w.bones[k]==7||w.bones[k]==9)&&weights[k]>.5f;}
    }
    Check(shin&&forearm,"Authored distal limbs have no deforming weights");
  }
  for(unsigned clip=0;clip<4;++clip) {
    const float travel=clip==0?0.f:clip==1?.3f:clip==2?.675f:1.f;
    for(unsigned frame=0;frame<8;++frame) {
      renderer.BeginFrame();renderer.SetCamera({2.8f,1.25f,-2.3f},{0,.55f,0});
      renderer.DrawAnimatedAsset(authored::Asset::Wolf,{0,0,0},DirectX::XM_PI,frame*.13f,frame*DirectX::XM_2PI/8,0,travel,frame%3);
      Check(renderer.Capture(L"wolf-clip-"+std::to_wstring(clip)+L"-"+std::to_wstring(frame)+L".png")&&renderer.EndFrame(false)&&renderer.ValidateDebugMessages(),"Wolf clip and shadow rendering");
    }
  }
  for(int hz:{30,60,144,240}) {
    EnemyDefeat death;death.Reset(true);animation::Sample pose;pose.travel=.7f;pose.action.pitch=.12f;
    death.Update(0,false,.4f,1,pose);
    Check(death.Gesture().collapse==0&&death.attack==.4f,"Death onset lost pose");
    float last=0;
    for(int i=0;i<hz*2;++i) {
      death.Update(1.f/hz,false,0,0,{});const float collapse=death.Gesture().collapse;
      Check(collapse>=last&&collapse<=1,"Collapse is non-monotonic");last=collapse;
    }
    Check(death.Gesture().collapse==1&&death.Remaining()==0,"Death does not settle");
    death.Reset(false);Check(death.Gesture().collapse==1,"Loaded corpse replays death");
    death.Update(.01f,true,0,0,{});Check(death.age<0&&death.Gesture().collapse==0,"Revival retained collapse");
  }
  const auto captures=std::filesystem::current_path()/"authored-combat-check";
  std::filesystem::create_directories(captures);
  for(const auto asset:{authored::Asset::Skeleton,authored::Asset::Orc,authored::Asset::Revenant}) {
    const auto id=asset==authored::Asset::Revenant?rpg::ClassId::Mage:asset==authored::Asset::Orc?rpg::ClassId::Demonologist:rpg::ClassId::Warrior;
    const auto clip=asset==authored::Asset::Skeleton?animation::ActionClip::Basic:animation::ActionClip::Heavy;
    const auto rest=authored::Pose(asset,0);
    for(unsigned stage=0;stage<5;++stage) {
      animation::Sample sample;
      if(stage>0 && stage<4)sample.action=animation::SampleAction(id,clip,animation::ActionDuration(clip)*(.15f+.25f*stage));
      if(stage==4){sample.hit=.8f;sample.hitSide=.7f;}
      const auto gesture=AuthoredActorGesture(sample);
      const auto posed=authored::Pose(asset,0,0,0,0,gesture);
      float moved=0;
      for(unsigned lod=0;lod<authored::lodCount;++lod) {
        for(const auto& v:library[unsigned(asset)*authored::lodCount+lod].geometry.vertices) {
          const auto influence=authored::Influence(asset,v.position);
          const auto p=visual::SkinVertex(v,influence,posed);
          const float d=std::abs(p.position.x-v.position.x)+std::abs(p.position.y-v.position.y)+std::abs(p.position.z-v.position.z);
          Check(std::isfinite(d)&&d<2,"Combat gesture exploded mesh");
          if(v.position.y<.7f && std::abs(v.position.x)<.3f)Check(d<1e-5f,"Upper-body gesture displaced planted legs");
          moved+=d;
        }
      }
      Check(stage?moved>.01f:moved<.01f,"Gesture missing or neutral pose changed");
      renderer.BeginFrame();renderer.SetCamera({3,2,-5},{0,1,0});
      renderer.DrawMesh(visual::Mesh::Box,{0,-.06f,0},{8,.12f,8},{.22f,.25f,.23f,1},visual::Material::Stone);
      renderer.DrawAnimatedAsset(asset,{0,0,0},DirectX::XM_PI,0,0,0,0,0,{1,1,1,1},gesture);
      renderer.DrawText(.02f,.025f,std::string(authored::Name(asset))+" / "+(stage==0?"NEUTRAL":stage==4?"HIT RESPONSE":"ACTION "+std::to_string(stage)),{1,.86f,.6f,1},1.8f);
      Check(renderer.Capture((captures/(std::to_string(unsigned(asset))+"-"+std::to_string(stage)+".png")).wstring())&&renderer.EndFrame(false)&&renderer.ValidateDebugMessages(),"Combat gesture render/shadows");
    }
    authored::Gesture invalid;invalid.pitch=std::numeric_limits<float>::quiet_NaN();invalid.leftLift=std::numeric_limits<float>::infinity();
    const auto sanitized=authored::Pose(asset,0,0,0,0,invalid);
    Check(std::memcmp(&sanitized,&rest,sizeof(rest))==0,"Invalid gesture was not sanitized to neutral");
    for(unsigned stage=0;stage<5;++stage) {
      EnemyDefeat defeat;defeat.Reset(true);defeat.Update(EnemyDefeat::duration*stage/4,false,0,0,{});
      const auto gesture=defeat.Gesture();const auto palette=authored::Pose(asset,0,0,0,0,gesture);
      for(unsigned lod=0;lod<authored::lodCount;++lod)for(const auto& v:library[unsigned(asset)*authored::lodCount+lod].geometry.vertices) {
        const auto p=visual::SkinVertex(v,authored::Influence(asset,v.position),palette);
        Check(std::isfinite(p.position.y),"Death pose nonfinite");
        if(stage==4)Check(p.position.y>=-.12f&&p.position.y<1.3f,"Corpse is underground or standing");
      }
      renderer.BeginFrame();renderer.SetCamera({3,2,-5},{0,.65f,.6f});
      renderer.DrawMesh(visual::Mesh::Box,{0,-.06f,0},{8,.12f,8},{.22f,.25f,.23f,1},visual::Material::Stone);
      renderer.DrawAnimatedAsset(asset,{0,0,0},DirectX::XM_PI,0,0,0,0,0,{1,1,1,1},gesture);
      Check(renderer.Capture((captures/("death-"+std::to_string(unsigned(asset))+"-"+std::to_string(stage)+".png")).wstring())&&renderer.EndFrame(false)&&renderer.ValidateDebugMessages(),"Death color/shadow capture");
    }
  }
  unsigned nearTriangles=0;
  {
    std::string fixture=test::dashFixture;
    fixture.replace(fixture.find("-4 2 100"),std::strlen("-4 2 100"),"-4 5.5 100");
    fixture.replace(fixture.find("100 -4 7 80"),11,"100 -4 7 1");
    Game game;game.Initialize();Check(game.RestoreSnapshot(fixture),"Death integration fixture");
    rpg::Command target;target.nextTarget=true;game.ExecuteCommand(target,1.f/120);
    rpg::Command strike;strike.ability=0;game.ExecuteCommand(strike,1.f/120);
    for(unsigned i=0;i<240;++i)game.ExecuteCommand({},1.f/120);
    Check(game.State().Enemies()[0].health<=0&&!game.State().Enemies()[0].looted,"Death test failed to defeat enemy");
    const auto saved=game.State().Save();
    game.SetCameraOrbit(.4f,.6f,5);
    renderer.BeginFrame();game.Render(renderer,false);
    Check(renderer.Capture((captures/"corpse-world.png").wstring())&&renderer.EndFrame(false),"World corpse render");
    Check(game.RestoreSnapshot(saved)&&game.State().Save()==saved,"Corpse load changed save");
    renderer.BeginFrame();game.Render(renderer,false);Check(renderer.EndFrame(false),"Loaded corpse render");
    rpg::Command loot;loot.interact=true;game.ExecuteCommand(loot,1.f/120);
    Check(game.State().Enemies()[0].looted,"Corpse blocked existing loot interaction");
  }
  // Compare like-for-like geometry work, without a cold far-cache miss only
  // on the first frame. Cache correctness is exercised by ShadowCacheTests.
  renderer.SetStaticShadowCacheEnabled(false);
  for(unsigned frame=0;frame<3;++frame) {
    renderer.BeginFrame();renderer.SetCamera(frame==1?DirectX::XMFLOAT3{0,4,-100}:DirectX::XMFLOAT3{3,3,-6},{0,1.5f,0});
    renderer.DrawStaticScene(cached,[&] {renderer.DrawAuthoredAsset(authored::Asset::Cottage,{0,0,0},{1,1,1},DirectX::XM_PI);});
    Check(cached.Instances()==1,"Authored asset did not batch into one cached instance");
    Check(renderer.Capture(L"authored-lod-"+std::to_wstring(frame)+L".png")&&renderer.EndFrame(false)&&renderer.ValidateDebugMessages(),"Authored render/shadow validation");
    const auto geometryTriangles=renderer.Triangles()-renderer.CloudLightUpdates();
    if(!frame)nearTriangles=geometryTriangles;
    else if(frame==1)Check(geometryTriangles<nearTriangles/2,"Cached scenery failed to reduce LOD after camera movement");
    else Check(geometryTriangles==nearTriangles,"Cached scenery failed to restore near LOD");
  }
  std::cout<<"PASS: "<<authored::assetCount<<" assets, "<<authored::meshCount<<" bounded meshes, "<<triangles<<" triangles, "<<bytes<<" bytes; corrupt archive rejection, GPU/shadows and cached-scene LOD\n";
  return 0;
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
