#include "game/CharacterRig.h"
#include "game/ArmorPose.h"
#include "game/HandPose.h"
#include "engine/Renderer.h"
#include "platform/Win32Window.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <map>
#include <queue>
#include <limits>
#include <wincodec.h>

namespace {
using namespace DirectX;
void Check(bool ok,const char* message) { if(!ok) { std::cerr<<message<<'\n'; std::exit(1); } }
float Distance(XMFLOAT3 a,XMFLOAT3 b) { return XMVectorGetX(XMVector3Length(XMLoadFloat3(&a)-XMLoadFloat3(&b))); }
std::vector<unsigned char> Pixels(const std::wstring& path) {
  using Microsoft::WRL::ComPtr;
  ComPtr<IWICImagingFactory> factory; ComPtr<IWICBitmapDecoder> decoder;
  ComPtr<IWICBitmapFrameDecode> frame; ComPtr<IWICFormatConverter> converter;
  Check(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))) &&
    SUCCEEDED(factory->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder)) &&
    SUCCEEDED(decoder->GetFrame(0,&frame)) && SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
    SUCCEEDED(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)),
    "LOD diagnostic PNG decode");
  UINT width=0,height=0; Check(SUCCEEDED(converter->GetSize(&width,&height)) && width==960 && height==720,"LOD image dimensions");
  std::vector<unsigned char> pixels(width*height*4);
  Check(SUCCEEDED(converter->CopyPixels(nullptr,width*4,UINT(pixels.size()),pixels.data())),"LOD pixel read"); return pixels;
}
void WardrobeChecks() {
  using namespace visual;
  const auto collar=BuildMesh(Mesh::StandingCollar);
  Check(!collar.vertices.empty() && !collar.indices.empty(),"Missing collar");
  for(const auto& v:collar.vertices) {
    const float r=std::hypot(v.position.x,v.position.z);
    Check(r>.069f && r<.198f && v.position.y<.048f && v.position.y>-.135f,
          "Collar lining outside the fitted socket");
    Check(std::abs(XMVectorGetX(XMVector3Length(XMLoadFloat3(&v.normal)))-1)<.001f,
          "Invalid lining normal");
  }
  for(auto model:{BodyModel::Male,BodyModel::Female}) {
    for(auto school:{rpg::ClassId::Mage,rpg::ClassId::Priest,rpg::ClassId::Warrior,rpg::ClassId::Scout}) {
      CharacterOutfit outfit;
      outfit.classId=school;outfit.model=model;
      for(unsigned step=0;step<=32;++step) {
        animation::Sample s;s.air=std::sin(XM_PI*step/32);s.rise=std::cos(XM_PI*step/32);
        const auto pose=BuildCharacterPose(0,s.rise,false,s,rpg::WeaponFor(school).form,model);
        const auto rig=BuildCharacterRig(pose,outfit,{1,1,1,1});
        Check(rig.deformation.z>0 && (rig.deformation.w==1)==(model==BodyModel::Female),"Wrong garment cut");
        for(unsigned leg=0;leg<2;++leg) {
          const auto& row=rig.joints[contactSlot+leg];
          const auto& chain=pose.legs[leg];
          Check(Distance({row._11,row._12,row._13},chain.root)<.00001f &&
                Distance({row._21,row._22,row._23},chain.joint)<.00001f &&
                Distance({row._31,row._32,row._33},chain.end)<.00001f,
                "Garment contacts detached from solved leg");
          Check(row._14>row._24 && row._24>row._34 && row._34>.05f,"Invalid leg radii");
        }
      }
      const auto rest=BuildCharacterPose(0,0,false);
      outfit.tunic=false;
      Check(BuildCharacterRig(rest,outfit,{1,1,1,1}).deformation.z==0,"Undressed body retained tailoring");
      outfit.tunic=true;outfit.face=HumanFace::Elder;
      Check(BuildCharacterRig(rest,outfit,{1,1,1,1}).deformation.z==0,"Resident adopted player tailoring");
    }
  }
}
void GarmentContactImage(Renderer& renderer) {
  // Move only the contact envelope. The skin matrices, camera, fabric and
  // lighting remain identical. This catches missing/transposed GPU rows.
  CharacterOutfit outfit;outfit.classId=rpg::ClassId::Mage;
  const auto rig=BuildCharacterRig(BuildCharacterPose(0,0,false),outfit,{.3f,.3f,.6f,1});
  const auto capture=[&](float forward,const wchar_t* path) {
    auto posed=rig;
    posed.joints[visual::contactSlot]._23+=forward;
    Check(renderer.BeginFrame(),"Contact capture begin");
    renderer.SetCamera({1.5f,.95f,1.5f},{0,.65f,0});
    const auto id=renderer.DrawBody({},0,posed,1,visual::BodyModel::Male,true);
    renderer.DrawGarment(visual::Mesh::OldMageSkirt,id,XMMatrixIdentity(),{1,1,1,1},0,0,.31f);
    Check(renderer.Capture(path) && renderer.EndFrame(false),"Contact capture end");
    return Pixels(path);
  };
  const auto idle=capture(0,L"skin-contact-idle.png"),raised=capture(.19f,L"skin-contact-step.png");
  unsigned changed=0;
  for(std::size_t i=0;i<idle.size();i+=4)
    if(std::abs(int(idle[i])-int(raised[i]))>3)++changed;
  Check(changed>90 && changed<idle.size()/16,"Garment contact absent or unbounded");
  Check(idle==capture(0,L"skin-contact-reset.png"),"A previous pose leaked into a new presentation");
}
void ForefootChecks(Renderer& renderer) {
  // The curved part must preserve the length of the contact line and
  // reach the rigid toe pad tangentially. Neither calf nor heel may bend.
  for(float angle:{.001f,.1f,.27f,.46f,.60f}) {
    const visual::Sole curve{0,0,angle};
    float length=0;
    XMFLOAT3 last{0,-.17f,0};
    for(int mm=1;mm<=185;++mm) {
      const auto p=curve.Bend({0,-.17f,mm*.001f});
      Check(p.z>last.z && p.y>=last.y-.000001f,"Folded or inverted tread");
      length+=Distance(last,p);last=p;
    }
    Check(std::abs(length-.185f)<.00001f,"Flex stretched the outsole");
    Check(Distance(curve.Bend({.03f,.08f,-.042f}),{.03f,.08f,-.042f})<1e-7f,"Bent the boot shaft");
    const auto rot=curve.Frame(angle,0);
    auto pad=[&](float z) {
      XMFLOAT3 p=curve.Bend({0,-.17f,z});
      return XMVectorGetY(XMVector3TransformCoord(XMLoadFloat3(&p),rot));
    };
    Check(std::abs(pad(.157f)-pad(.185f))<1e-6f,"Toe pad fails to lie flat during push");
  }
  const auto pose=BuildCharacterPose(0,0,false);
  const auto rig=BuildCharacterRig(pose,{}, {.3f,.4f,.6f,1});
  auto take=[&](float flex,const wchar_t* path) {
    Check(renderer.BeginFrame(),"Boot capture begin");
    renderer.SetCamera({-.72f,.17f,.10f},{-.12f,.095f,.05f});
    const unsigned actor=renderer.DrawBody({},0,rig,1,visual::BodyModel::Male,true);
    {
      auto attachments=renderer.AttachToBody(actor);
      renderer.DrawBoot(0,actor,XMMatrixIdentity(),{.36f,.22f,.135f,1},flex);
    }
    Check(renderer.Capture(path)&&renderer.EndFrame(false),"Boot capture end");
    return Pixels(path);
  };
  const auto flat=take(0,L"sole-flat.png"),bent=take(.56f,L"sole-bend.png");
  std::size_t changed=0;
  for(std::size_t i=0;i<flat.size();i+=4)
    if(std::abs(int(flat[i])-int(bent[i]))>4)++changed;
  Check(changed>240 && changed<flat.size()/20,"GPU boot bend missing or applied to the entire leg");
  Check(flat==take(0,L"sole-return.png"),"Boot bend persisted after release");
}
void Silhouette(unsigned level) {
  const auto prefix=L"skin-lod-"+std::to_wstring(level);
  const auto a=Pixels(prefix+L"-auto.png"),b=Pixels(prefix+L"-full.png"),background=Pixels(prefix+L"-background.png");
  std::vector<bool> masks[2]; unsigned difference=0,unmatched=0,covered=0;
  for(auto& mask : masks) mask.resize(960*720);
  for(std::size_t pixel=0;pixel<masks[0].size();++pixel) {
    for(int channel=0;channel<3;++channel) {
      masks[0][pixel]=masks[0][pixel] || std::abs(int(a[pixel*4+channel])-int(background[pixel*4+channel]))>16;
      masks[1][pixel]=masks[1][pixel] || std::abs(int(b[pixel*4+channel])-int(background[pixel*4+channel]))>16;
    }
    covered+=masks[0][pixel] || masks[1][pixel]; difference+=masks[0][pixel]!=masks[1][pixel];
  }
  for(int side=0;side<2;++side) for(int y=2;y<718;++y) for(int x=2;x<958;++x) if(masks[side][y*960+x]) {
    bool nearby=false;
    for(int dy=-2;dy<=2;++dy) for(int dx=-2;dx<=2;++dx) nearby=nearby || masks[1-side][(y+dy)*960+x+dx];
    unmatched+=!nearby;
  }
  std::cout<<"LOD "<<level<<" silhouette: "<<difference<<" differing / "<<covered<<" covered pixels; "<<unmatched<<" beyond 2 px\n";
  Check(covered>100 && unmatched==0 && difference<float(covered)*.12f,"Body LOD silhouette must stay within two pixels and 12 percent coverage at its largest retained size");
  if(level==0) Check(a==b,"Near detail must remain pixel-identical when automatic LOD is enabled");
}
void Topology(unsigned level) {
  const auto& body=visual::CharacterBody(level); const auto& mesh=body.mesh;
  Check(mesh.vertices.size()==body.influences.size(),"Every body vertex needs skin weights");
  std::map<std::pair<unsigned,unsigned>,unsigned> edges;
  std::vector<std::vector<unsigned>> links(mesh.vertices.size());
  for(std::size_t t=0;t<mesh.indices.size();t+=3) for(unsigned k=0;k<3;++k) {
    const auto a=mesh.indices[t+k],b=mesh.indices[t+(k+1)%3];
    Check(a<mesh.vertices.size() && b<mesh.vertices.size() && a!=b,"Invalid body index");
    ++edges[std::minmax(a,b)]; links[a].push_back(b); links[b].push_back(a);
  }
  for(const auto& edge : edges) Check(edge.second==2,"Continuous body must be a closed two-manifold surface");
  std::vector<bool> visited(mesh.vertices.size()); std::queue<unsigned> pending; pending.push(0); visited[0]=true;
  unsigned connected=0;
  while(!pending.empty()) { const auto a=pending.front(); pending.pop(); ++connected;
    for(auto b : links[a]) if(!visited[b]) { visited[b]=true; pending.push(b); }
  }
  Check(connected==mesh.vertices.size(),"Chest, pelvis, arms and legs must belong to one connected mesh");
  visual::BodyPalette identity{};
  for(unsigned bone=0;bone<visual::bodyBones;++bone) {
    XMStoreFloat4x4(&identity.joints[bone],XMMatrixIdentity()); XMStoreFloat4x4(&identity.normals[bone],XMMatrixIdentity());
  }
  for(std::size_t i=0;i<mesh.vertices.size();++i) {
    const auto& v=mesh.vertices[i]; const auto& influence=body.influences[i];
    const float weights[]={influence.weights.x,influence.weights.y,influence.weights.z,influence.weights.w};
    float sum=0; for(unsigned k=0;k<4;++k) { Check(influence.bones[k]<visual::bodyBones && weights[k]>=0,"Invalid bone weight"); sum+=weights[k]; }
    Check(std::abs(sum-1)<.000001f,"Skin weights must sum to one");
    const auto rest=visual::SkinVertex(v,influence,identity);
    Check(Distance(rest.position,v.position)<.000001f && Distance(rest.normal,v.normal)<.000001f,"Identity skinning must preserve the bind mesh");
    Check(v.color.w>=0 && v.color.w<visual::bodyRegions,"Invalid body material region");
  }
  const auto bytes=mesh.vertices.size()*(sizeof(visual::Vertex)+sizeof(visual::SkinInfluence))+mesh.indices.size()*4;
  std::cout<<"Body level "<<level<<": "<<mesh.vertices.size()<<" vertices, "<<mesh.indices.size()/3<<" triangles, "<<bytes<<" immutable bytes\n";
  // Refined anatomy: 64,000 / 7,000 / 1,800 triangles. Only the close mesh
  // grows; the archive decoder separately enforces the 4 MiB total.
  constexpr std::size_t byteBudget[]={3*1024*1024,384*1024,96*1024};
  constexpr std::size_t triangleBudget[]={65536,7500,2000};
  Check(bytes<byteBudget[level] && mesh.indices.size()/3<triangleBudget[level],"Shared body exceeds its explicit geometry budget");
  if(level) Check(mesh.indices.size()<visual::CharacterBody(level-1).mesh.indices.size()*.65,
    "Each reduced body must remove substantial geometry");
}
void Poses(unsigned level) {
  const auto& body=visual::CharacterBody(level);
  for(int frame=0;frame<=80;++frame) for(bool shield : {false,true}) {
    animation::Sample sample; sample.air=frame<20?frame/20.f:0; sample.rise=.7f;
    sample.landing=frame>=20 && frame<40?(frame-20)/20.f:0;
    sample.attackSeconds=frame>=40?(frame-40)*.02f:-1; sample.heavyAttack=frame%2==0;
    sample.bank=std::sin(frame*.2f); sample.hit=frame>65?.6f:0;
    const auto pose=BuildCharacterPose(0,std::sin(frame*.1f),shield,sample);
    const auto palette=BuildCharacterRig(pose,{}, {.22f,.37f,.54f,1});
    Check(palette.deformation.x==1,"Human rig silently fell back to collapsing matrix skinning");
    const auto& bind=visual::BodyBindPose();
    for(unsigned bone=0;bone<visual::bodyBones;++bone) {
      const auto reference=XMMatrixTranspose(XMMatrixInverse(nullptr,XMLoadFloat4x4(&palette.joints[bone])));
      for(const auto normal : {XMVectorSet(1,0,0,0),XMVectorSet(0,1,0,0),XMVectorSet(0,0,1,0),XMVectorSet(.3f,.7f,-.4f,0)}) {
        const auto a=XMVector3TransformNormal(normal,reference);
        const auto b=XMVector3TransformNormal(normal,XMLoadFloat4x4(&palette.normals[bone]));
        Check(XMVectorGetX(XMVector3Length(a-b))<.000003f,"Optimized rig normal must match the general inverse transpose");
      }
    }
    for(unsigned side=0;side<2;++side) for(unsigned limb=0;limb<2;++limb) {
      const unsigned first=(limb?6:2)+side*2; const auto& chain=limb?pose.arms[side]:pose.legs[side];
      for(unsigned segment=0;segment<2;++segment) {
        XMFLOAT3 a,b; const auto matrix=XMLoadFloat4x4(&palette.joints[first+segment]);
        XMStoreFloat3(&a,XMVector3TransformCoord(XMLoadFloat3(&bind[first+segment].from),matrix));
        XMStoreFloat3(&b,XMVector3TransformCoord(XMLoadFloat3(&bind[first+segment].to),matrix));
        Check(Distance(a,segment?chain.joint:chain.root)<.000001f && Distance(b,segment?chain.end:chain.joint)<.000001f,
          "Rig must follow solved feet, hands and fixed-length joints");
      }
    }
    for(std::size_t i=0;i<body.mesh.vertices.size();++i) {
      const auto v=visual::SkinVertex(body.mesh.vertices[i],body.influences[i],palette);
      Check(std::isfinite(v.position.x) && std::isfinite(v.position.y) && std::isfinite(v.position.z),"Skinning must remain finite");
      Check(Distance(v.position,{0,0,0})<3 && v.position.y>.01f,"Deformed body must fit culling bounds and clear the floor");
      Check(std::abs(Distance(v.normal,{0,0,0})-1)<.00001f,"Deformed normals must remain unit length");
    }
  }
}
void NeckAttachmentChecks() {
  const auto& body=visual::CharacterBody(0);
  const auto rest=BuildCharacterRig(BuildCharacterPose(0,0,false),{}, {.3f,.4f,.5f,1});
  auto warrior=CharacterOutfit::From(rpg::Inventory{},rpg::ClassId::Warrior);warrior.tunic=true;
  Check(BuildCharacterRig(BuildCharacterPose(0,0,false),warrior,{.3f,.4f,.5f,1}).deformation.y==0,
    "Obsolete collar shrink must not detach the connected body neck");
  unsigned attached=0,anchored=0;
  for(float yaw:{-.62f,.62f})for(float pitch:{-.245f,.245f}) {
    animation::Sample sample;sample.face.yaw=yaw;sample.face.pitch=pitch;
    const auto pose=BuildCharacterPose(0,0,false,sample);
    const auto rig=BuildCharacterRig(pose,{}, {.3f,.4f,.5f,1});
    for(std::size_t i=0;i<body.mesh.vertices.size();++i) {
      const auto& v=body.mesh.vertices[i];const auto p=v.position;
      if(p.y>1.515f && std::abs(p.x)<.065f) {
        const auto q=visual::SkinVertex(v,body.influences[i],rig).position;
        Check(Distance(q,pose.HeadPoint(p))<.00002f,"Upper body neck detached from the frozen head attachment");++attached;
      }
      if(p.y>1.38f && p.y<1.43f && std::abs(p.x)<.10f) {
        const auto a=visual::SkinVertex(v,body.influences[i],rig).position,b=visual::SkinVertex(v,body.influences[i],rest).position;
        Check(Distance(a,b)<.00002f,"Head turn dragged the clavicles/chest");++anchored;
      }
    }
  }
  Check(attached>100 && anchored>100,"Missing connected neck/chest deformation probes");
  const visual::SkinInfluence chest{{1,0,0,0},{1,0,0,0}};
  const auto collar=visual::ArticulateTorso({.05f,1.53f,.04f},chest);
  for(auto bone:collar.bones)Check(bone!=visual::neckBone,"Garment collar must remain attached to the torso");
}
void TerminalAttachmentChecks() {
  CharacterPose rest;
  for(unsigned side=0;side<2;++side) {
    const auto& a=visual::BodyBindPose()[6+side*2];
    const auto& b=visual::BodyBindPose()[7+side*2];rest.arms[side]={a.from,a.to,b.to};
  }
  for(auto model:{visual::BodyModel::Male,visual::BodyModel::Female})for(unsigned frame=0;frame<50;++frame) {
    animation::Sample sample;sample.air=frame<20?.8f:0;sample.rise=.6f;sample.attackSeconds=frame>=20?(frame-20)*.025f:-1;
    CharacterOutfit outfit;outfit.model=model;
    const auto pose=BuildCharacterPose(0,std::sin(frame*.17f),false,sample,rpg::WeaponForm::Blade,model);
    const auto palette=BuildCharacterRig(pose,outfit,{.3f,.3f,.3f,1});
    for(unsigned side=0;side<2;++side) {
      const auto a=BuildHandPose(rest,side,false,false,0),b=BuildHandPose(pose,side,true,false,pose.handCast);
      // An attached wrist alone cannot detect a sleeve counter-rotating
      // inside its straps. Compare off-axis directions in the live frames.
      const unsigned bone=7+2*side;
      const auto& segment=visual::BodyBindPose()[bone];
      const auto bind=visual::BoneFrame(segment.from,segment.to);
      const auto skin=bind*XMLoadFloat4x4(&palette.joints[bone]);
      const auto plate=armor::Bracer(pose.arms[side],XMLoadFloat4x4(&b.frame),1.f,.86f);
      Check(XMVectorGetX(XMVector3Dot(skin.r[0],XMVector3Normalize(plate.r[0])))<-.99999f,
            "Sleeve twist separated from the rotating bracer");
      for(auto p:{XMFLOAT3{0,-.055f,-.043f},XMFLOAT3{.03f,-.055f,-.043f},XMFLOAT3{0,-.055f,-.032f}}) {
        auto q=a.Point(p);XMFLOAT3 transformed;
        XMStoreFloat3(&transformed,XMVector3TransformCoord(XMLoadFloat3(&q),XMLoadFloat4x4(&palette.joints[visual::wristBone+side])));
        Check(Distance(transformed,b.Point(p))<.000002f,"Anatomical wrist does not follow the actual gripping palm");
      }
      auto q=visual::BodyBindPose()[3+side*2].to;XMFLOAT3 transformed;
      XMStoreFloat3(&transformed,XMVector3TransformCoord(XMLoadFloat3(&q),XMLoadFloat4x4(&palette.joints[visual::ankleBone+side])));
      Check(Distance(transformed,pose.FootPoint(side,{0,0,0}))<.000002f,"Anatomical ankle detached from boot pivot");
    }
  }
}
void ArticulatedTorsoChecks() {
  animation::Sample sample;sample.authoredGait=true;sample.authoredBlend=1;sample.gaitWeights={1,0,0,0};sample.runBlend=1;
  float shoulderTravel=0,spineDifference=0;
  for(int frame=0;frame<120;++frame){
    sample.authoredMotion=playerclips::Locomotion(sample.gaitWeights,1,frame/120.f);
    const auto pose=BuildCharacterPose(0,0,false,sample);const auto rig=BuildCharacterRig(pose,{}, {.3f,.4f,.5f,1});
    Check(pose.spineWeight>.99f&&rig.deformation.x==1,"Articulated run lost spine or volume preservation");
    const auto chest=XMLoadFloat4x4(&rig.joints[1]),lower=XMLoadFloat4x4(&rig.joints[10]);
    spineDifference=std::max(spineDifference,XMVectorGetX(XMVector3Length(XMVector3TransformNormal(XMVectorSet(0,1,0,0),chest)-XMVector3TransformNormal(XMVectorSet(0,1,0,0),lower))));
    for(unsigned side=0;side<2;++side){
      const XMFLOAT3 bind{side?CharacterPose::shoulderHalfWidth:-CharacterPose::shoulderHalfWidth,1.43f,0};XMFLOAT3 shoulder;
      XMStoreFloat3(&shoulder,XMVector3TransformCoord(XMLoadFloat3(&bind),XMLoadFloat4x4(&rig.joints[12+side])));
      Check(Distance(shoulder,pose.arms[side].root)<.00001f,"Clavicle skin joint detached from the upper arm");
      shoulderTravel=std::max(shoulderTravel,Distance(pose.shoulderOffset[side],{}));
    }
  }
  Check(spineDifference>.04f&&shoulderTravel>.003f,"Running remained a rigid torso with immobile shoulders");
  unsigned spineVertices=0,shoulderVertices=0;
  for(const auto& skin:visual::CharacterBody().influences)for(unsigned bone:skin.bones){spineVertices+=bone==10||bone==11;shoulderVertices+=bone==12||bone==13;}
  Check(spineVertices>100&&shoulderVertices>20,"New skeleton was not bound to the runtime body");
  std::cout<<"Articulated torso: spine direction separation "<<spineDifference<<", clavicle motion "<<shoulderTravel<<", spine/shoulder bindings "<<spineVertices<<'/'<<shoulderVertices<<'\n';
}
void FootwearSkinningChecks() {
  // Test the fitted surface, not just coincidence of two ankle pivots. The
  // old rigid boot passed the pivot check while its cuff visibly left the calf.
  unsigned enclosed=0;float largestOffset=0;
  for(auto model:{visual::BodyModel::Male,visual::BodyModel::Female})for(unsigned side=0;side<2;++side) {
    const auto kind=visual::Mesh(unsigned(model==visual::BodyModel::Female?visual::Mesh::BootFemaleLeft:visual::Mesh::BootMaleLeft)+side*2);
    const auto boot=visual::BuildMesh(kind);
    const auto& body=visual::CharacterBody(0,model).mesh;
    for(std::size_t v=0;v<body.vertices.size();v+=7) {
      const auto p=body.vertices[v].position;
      if((p.x>0)!=(side!=0)||p.y<.16f||p.y>.265f)continue;
      const auto origin=XMLoadFloat3(&p),direction=XMVector3Normalize(XMVectorSet(p.x-(side?.18f:-.18f),0,p.z+.012f,0));
      float distance=1;
      for(std::size_t f=0;f<boot.indices.size();f+=3) {
        const auto a=XMLoadFloat3(&boot.vertices[boot.indices[f]].position);
        const auto e=XMLoadFloat3(&boot.vertices[boot.indices[f+1]].position)-a;
        const auto g=XMLoadFloat3(&boot.vertices[boot.indices[f+2]].position)-a;
        const auto h=XMVector3Cross(direction,g);const float det=XMVectorGetX(XMVector3Dot(e,h));
        if(std::abs(det)<1e-9f)continue;
        const auto d=origin-a;const float u=XMVectorGetX(XMVector3Dot(d,h))/det;
        if(u<0||u>1)continue;
        const auto q=XMVector3Cross(d,e);const float w=XMVectorGetX(XMVector3Dot(direction,q))/det;
        if(w<0||u+w>1)continue;
        const float t=XMVectorGetX(XMVector3Dot(g,q))/det;if(t>0)distance=std::min(distance,t);
      }
      if(!(distance>.003f&&distance<.04f))std::cout<<"Boot fit: model="<<unsigned(model)<<", side="<<side<<", point="<<p.x<<','<<p.y<<','<<p.z<<", clearance="<<distance<<'\n';
      Check(distance>.003f&&distance<.04f,"Fitted boot shaft leaves a hole or intersects the anatomical calf");
      largestOffset=std::max(largestOffset,distance);++enclosed;
    }
    for(float pitch:{-.2f,.5f,1.f}) {
      auto pose=BuildCharacterPose(0,.6f,false,{},rpg::WeaponForm::Blade,model);pose.footPitch[side]=pitch;
      CharacterOutfit outfit;outfit.model=model;
      const auto rig=BuildCharacterRig(pose,outfit,{.3f,.3f,.3f,1});
      unsigned calf=0,sole=0;
      for(const auto& vertex:boot.vertices) {
        const auto influence=visual::BootInfluence(kind,vertex.position);
        const auto posed=visual::SkinVertex(vertex,influence,rig);
        const bool top=vertex.position.y>.266f,bottom=vertex.position.y<.12f;
        if(!top&&!bottom)continue;
        const unsigned bone=top?3+side*2:visual::ankleBone+side;XMFLOAT3 expected;
        XMStoreFloat3(&expected,XMVector3TransformCoord(XMLoadFloat3(&vertex.position),XMLoadFloat4x4(&rig.joints[bone])));
        Check(Distance(posed.position,expected)<.00001f,"Boot cuff/sole does not follow the shared calf/ankle skin joint");
        calf+=top;sole+=bottom;
      }
      Check(calf>100&&sole>100,"Boot lost its articulated shaft or rigid sole");
    }
  }
  Check(enclosed>40,"Footwear fit test did not sample both anatomical calves");
  std::cout<<"Fitted boots: "<<enclosed<<" enclosed calf samples, maximum shell clearance "<<largestOffset<<" m\n";
}
void LodSelection() {
  Check(visual::SelectBodyLod(500)==0 && visual::SelectBodyLod(100)==1 && visual::SelectBodyLod(30)==2,"Projected-size detail selection");
  for(float invalid : {-1.f,std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()})
    Check(visual::SelectBodyLod(invalid)==0,"Invalid projections must retain full detail");
  visual::BodyLodHistory history;
  Check(history.Select(1,200)==0 && history.Select(2,100)==1 && history.Select(3,40)==2,"Actors need independent LOD history");
  for(int i=0;i<20;++i) {
    history.BeginFrame();
    Check(history.Select(1,i%2?149.f:151.f)==0 && history.Select(2,i%2?149.f:151.f)==1,
      "Small camera changes must not alternate body geometry");
  }
  Check(history.Select(1,20)==2 && history.Select(1,400)==0,"Large camera changes must cross all LOD boundaries immediately");
  history.BeginFrame(); history.BeginFrame(); history.BeginFrame();
  Check(history.Select(1,145)==1,"Expired actor history must not retain stale near detail");
  history.Reset(); Check(history.Select(1,145)==1,"Reset must discard LOD history");
  for(unsigned id=4;id<1000;++id) history.Select(id,40);
  Check(history.Select(1,400)==0,"Bounded history replacement must remain usable");
}
void VolumePreservation() {
  visual::BodyPalette palette{};
  for(unsigned i=0;i<visual::bodyBones;++i){
    const auto transform=XMMatrixRotationY((i%2?1.f:-1.f)*XMConvertToRadians(80));
    XMStoreFloat4x4(&palette.joints[i],transform);XMStoreFloat4x4(&palette.normals[i],transform);
  }
  visual::Vertex vertex{};vertex.position={1,0,0};vertex.normal={1,0,0};
  visual::SkinInfluence weights{{0,1,0,0},{.5f,.5f,0,0}};
  const auto linear=visual::SkinVertex(vertex,weights,palette);
  visual::PreserveBodyVolume(palette);
  Check(palette.deformation.x==1,"Rigid palette must enable volume preservation");
  const auto volume=visual::SkinVertex(vertex,weights,palette);
  Check(Distance(linear.position,{0,0,0})<.18f&&std::abs(Distance(volume.position,{0,0,0})-1)<1e-5f,
    "Twisting a blended joint must preserve its cross section");
  auto& flipped=palette.volume[1];
  XMStoreFloat4(&flipped.rotation,-XMLoadFloat4(&flipped.rotation));
  XMStoreFloat4(&flipped.translation,-XMLoadFloat4(&flipped.translation));
  Check(Distance(visual::SkinVertex(vertex,weights,palette).position,volume.position)<1e-5f,"Antipodal quaternion changed the surface");
  for(unsigned i=0;i<visual::bodyBones;++i){
    const auto transform=XMMatrixScaling(.995f,1.007f,1)*XMMatrixRotationZ(.7f)*XMMatrixTranslation(.2f,1.1f,-.3f);
    XMStoreFloat4x4(&palette.joints[i],transform);
    XMStoreFloat4x4(&palette.normals[i],XMMatrixTranspose(XMMatrixInverse(nullptr,transform)));
  }
  palette.deformation={};const auto affine=visual::SkinVertex(vertex,weights,palette);
  visual::PreserveBodyVolume(palette);const auto retained=visual::SkinVertex(vertex,weights,palette);
  Check(Distance(affine.position,retained.position)<1e-5f&&Distance(affine.normal,retained.normal)<1e-5f,
    "Bind-length correction or rigid attachment changed under volume preservation");
}
void RigContinuity() {
  float worst=0,worstJoint=0,worstExcess=0; unsigned worstBone=0; int worstFrame=0,worstLayer=0; bool worstHeavy=false;
  for(bool heavy : {false,true}) for(bool shield : {false,true}) for(int layer=0;layer<4;++layer) {
    visual::BodyPalette previous{};
    for(int frame=0;frame<=800;++frame) {
      animation::Sample sample; sample.attackSeconds=frame*.001f; sample.heavyAttack=heavy;
      sample.air=layer==1?1.f:0; sample.rise=.5f; sample.cast=layer==2?1.f:0; sample.landing=layer==3?1.f:0;
      const auto rig=BuildCharacterRig(BuildCharacterPose(0,0,shield,sample),{}, {.2f,.4f,.6f,1});
      if(frame)for(const auto pair:{std::pair<unsigned,unsigned>{0,2},{2,3},{0,4},{4,5},{1,6},{6,7},{1,8},{8,9}}){
        auto point=visual::BodyBindPose()[pair.second].from;point.z+=.08f;
        visual::Vertex vertex{};vertex.position=point;vertex.normal={0,0,1};
        visual::SkinInfluence weights{{pair.first,pair.second,0,0},{.5f,.5f,0,0}};
        const auto a=visual::SkinVertex(vertex,weights,previous),b=visual::SkinVertex(vertex,weights,rig);
        float boneTravel=0;
        for(unsigned bone:{pair.first,pair.second}){
          const auto p=XMLoadFloat3(&point);
          boneTravel=std::max(boneTravel,XMVectorGetX(XMVector3Length(
            XMVector3TransformCoord(p,XMLoadFloat4x4(&rig.joints[bone]))-
            XMVector3TransformCoord(p,XMLoadFloat4x4(&previous.joints[bone])))));
        }
        Check(Distance(a.position,b.position)<2*boneTravel+.003f,"Blended joint surface flipped independently of its bones");
      }
      if(frame) for(unsigned bone=0;bone<visual::bodyBones;++bone) {
        const auto& rest=visual::BodyBindPose()[bone];
        float jointStep=0;
        for(const auto endpoint : {rest.from,rest.to}) {
          const auto p=XMLoadFloat3(&endpoint);
          jointStep=std::max(jointStep,XMVectorGetX(XMVector3Length(XMVector3TransformCoord(p,XMLoadFloat4x4(&rig.joints[bone]))-
            XMVector3TransformCoord(p,XMLoadFloat4x4(&previous.joints[bone])))));
        }
        // Off-axis skin points reveal twist that joint endpoint tests miss.
        for(const auto offset : {XMFLOAT3{.08f,0,0},XMFLOAT3{0,0,.08f}}) {
          const auto p=XMVectorSet((rest.from.x+rest.to.x)*.5f+offset.x,(rest.from.y+rest.to.y)*.5f,
            (rest.from.z+rest.to.z)*.5f+offset.z,1);
          const float step=XMVectorGetX(XMVector3Length(XMVector3TransformCoord(p,XMLoadFloat4x4(&rig.joints[bone]))-
            XMVector3TransformCoord(p,XMLoadFloat4x4(&previous.joints[bone]))));
          // Fast elbow travel at a nearly extended attack is legitimate. At
          // an 8 cm radius, bound skin motion relative to both joint endpoints
          // instead of imposing a speed cap on the authored attack itself.
          worstExcess=std::max(worstExcess,step-2*jointStep-.002f);
          if(step>worst) {
            worst=step; worstBone=bone; worstFrame=frame; worstLayer=layer; worstHeavy=heavy;
            worstJoint=jointStep;
          }
        }
      }
      previous=rig;
    }
  }
  std::cout<<"Rig 1 ms maximum surface probe change: "<<worst<<" on bone "<<worstBone
    <<", frame "<<worstFrame<<", layer "<<worstLayer<<", heavy "<<worstHeavy<<", joint change "<<worstJoint
    <<", excess skin motion "<<worstExcess<<'\n';
  Check(worstExcess==0,"Skinned limbs must not flip independently of their solved joints through attack poses");
}
}
int main() {
  WardrobeChecks();
  FootwearSkinningChecks();
  TerminalAttachmentChecks();
  VolumePreservation(); RigContinuity(); LodSelection(); ArticulatedTorsoChecks(); NeckAttachmentChecks();
  for(unsigned level=0;level<visual::bodyLodCount;++level) { Topology(level); Poses(level); }
  Check(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)),"COM initialization");
  Win32Window window; Check(window.Create(GetModuleHandle(nullptr),960,720,L"Skinned body checks",false),"Hidden skin test window");
  Renderer renderer; Check(renderer.Initialize(window.GetHandle(),960,720),"Skin renderer initialization");
  GarmentContactImage(renderer);
  ForefootChecks(renderer);
  const auto idlePalette=BuildCharacterRig(BuildCharacterPose(0,0,false),{}, {.2f,.4f,.6f,1});
  for(int level=0;level<3;++level) {
    const float distance=level==0?5.f:level==1?9.6f:22.f;
    renderer.BeginFrame(); renderer.SetCamera({0,1,distance},{0,1,0});
    Check(renderer.Capture(L"skin-lod-"+std::to_wstring(level)+L"-background.png") && renderer.EndFrame(false),"LOD background capture");
    unsigned counts[2]{};
    for(int full=0;full<2;++full) {
      renderer.SetBodyLodEnabled(!full);
      // Seed the coarse level, then approach its upper hysteresis boundary:
      // this is its largest retained size and the strictest silhouette check.
      renderer.BeginFrame(); renderer.SetCamera({0,1,level==0?5.f:level==1?16.f:34.f},{0,1,0});
      renderer.DrawBody({0,0,0},0,idlePalette,42); Check(renderer.EndFrame(false),"LOD history seed");
      renderer.BeginFrame(); renderer.SetCamera({0,1,5},{0,1,0});
      renderer.DrawBody({0,0,0},0,idlePalette,42);
      // The final camera can arrive after queueing; selection must follow it.
      renderer.SetCamera({0,1,distance},{0,1,0});
      Check(renderer.Capture(L"skin-lod-"+std::to_wstring(level)+(full?L"-full.png":L"-auto.png")) && renderer.EndFrame(false),"LOD capture");
      Check(renderer.BodyLodCounts()[full?0:level]==1,"Rendered body must use the final camera's detail level");
      counts[full]=renderer.Triangles();
    }
    Check(level==0?counts[0]==counts[1]:counts[0]<counts[1]*.66f,"Distant bodies must reduce actual submitted triangles");
    Silhouette(level);
  }
  renderer.SetBodyLodEnabled(true);
  renderer.BeginFrame(); renderer.SetCamera({0,1,34},{0,1,0}); renderer.DrawBody({0,0,0},0,idlePalette,42);
  Check(renderer.BeginPortrait(.7f,.1f,.25f,.7f),"LOD world-to-portrait transition");
  const auto beforePortrait=renderer.Triangles();
  renderer.DrawBody({0,0,0},0,idlePalette,42); Check(renderer.EndPortrait(),"Full-detail portrait flush");
  Check(renderer.Triangles()-beforePortrait==visual::CharacterBody().mesh.indices.size()/3,"Portrait must always keep full body detail");
  renderer.DrawBody({0,0,0},0,idlePalette,42); Check(renderer.EndFrame(false),"Restore world detail after portrait");
  Check(renderer.BodyLodCounts()[2]==2,"Portrait must not overwrite the world's detail history");
  renderer.BeginFrame(); renderer.SetCamera({0,1,-34},{0,1,-35}); renderer.DrawBody({0,0,0},0,idlePalette,42);
  Check(renderer.EndFrame(false) && renderer.BodyLodCounts()[2]==1,"Distant behind-eye shadow casters must retain reduced detail");
  Check(renderer.Resize(960,1440),"LOD resolution change");
  renderer.SetBodyLodEnabled(true); renderer.BeginFrame(); renderer.SetCamera({0,1,16},{0,1,0}); renderer.DrawBody({0,0,0},0,idlePalette,42);
  Check(renderer.EndFrame(false) && renderer.BodyLodCounts()[0]==1,"Higher pixel coverage must increase detail at the same world distance");
  Check(renderer.Resize(960,720),"Restore LOD diagnostic size");
  const wchar_t* names[]={L"idle",L"stride",L"jump",L"landing",L"strike",L"heavy",L"cast",L"recoil"};
  for(int view=0;view<8;++view) {
    animation::Sample sample; sample.air=view==2?1.f:0; sample.rise=.5f; sample.landing=view==3?.8f:0;
    sample.attackSeconds=view==4?.18f:view==5?.30f:-1; sample.heavyAttack=view==5;
    sample.cast=view==6?1.f:0; sample.hit=view==7?1.f:0;
    renderer.BeginFrame(); renderer.SetCamera({2.7f,1.7f,3.7f},{0,.9f,0});
    renderer.DrawMesh(visual::Mesh::Box,{0,-.075f,0},{8,.15f,8},{.50f,.50f,.47f,1},visual::Material::Stone);
    CharacterOutfit outfit; outfit.armor=outfit.shoulders=outfit.helm=outfit.cloak=view%2==1;
    DrawCharacter(renderer,{0,0},0,0,{.22f,.37f,.54f,1},0,view==1?.8f:0,outfit,sample);
    const auto path=L"skin-"+std::wstring(names[view])+L".png";
    Check(renderer.Capture(path) && renderer.EndFrame(false) && renderer.ValidateDebugMessages(),"Skinned color/shadow capture");
  }
  // Multiple actors must retain distinct palettes; portraits may flush/reuse
  // slots without corrupting the world or the next frame's bones.
  renderer.BeginFrame(); renderer.SetCamera({0,2,6},{0,1,0});
  DrawCharacter(renderer,{-1,0},0,0,{.2f,.4f,.6f,1},0,.8f);
  DrawCharacter(renderer,{1,0},0,0,{.6f,.2f,.2f,1},.8f,-.8f);
  Check(renderer.BeginPortrait(.70f,.05f,.28f,.80f),"Portrait after skinned actors");
  DrawCharacter(renderer,{0,0},0,0,{.3f,.6f,.3f,1},0,0);
  Check(renderer.EndPortrait() && renderer.Capture(L"skin-world-portrait.png") && renderer.EndFrame(false) && renderer.ValidateDebugMessages(),
    "Palette reuse across world/portrait flushes");
  const auto palette=BuildCharacterRig(BuildCharacterPose(0,0,false),{}, {.2f,.4f,.6f,1});
  renderer.BeginFrame();
  for(unsigned i=0;i<visual::maxBodies+1;++i) renderer.DrawBody({float(i),0,0},0,palette);
  Check(!renderer.EndFrame(false),"Palette overflow must fail safely rather than address beyond the constant buffer");
  renderer.BeginFrame(); renderer.DrawBody({0,0,0},0,palette);
  Check(renderer.EndFrame(false) && renderer.ValidateDebugMessages(),"A new frame must recover after palette-budget failure");
  std::cout<<"PASS: connected weighted topology, bind/posed rig, finite normals/bounds, GPU color/shadow/portrait rendering\n";
  CoUninitialize();
}
