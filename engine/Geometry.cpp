#include "engine/Canopy.h"
#include "FaceBroadHead.generated.h"
#include "FaceBroadHeadMedium.generated.h"
#include "FaceBroadHeadFar.generated.h"
#include "FaceBroadHair.generated.h"
#include "FaceBroadHairLow.generated.h"
#include "FaceLeanHead.generated.h"
#include "FaceLeanHeadMedium.generated.h"
#include "FaceLeanHeadFar.generated.h"
#include "FaceLeanHair.generated.h"
#include "FaceLeanHairLow.generated.h"
#include "FaceYoungHead.generated.h"
#include "FaceYoungHeadMedium.generated.h"
#include "FaceYoungHeadFar.generated.h"
#include "FaceYoungHair.generated.h"
#include "FaceYoungHairLow.generated.h"
#include "FaceMatureHead.generated.h"
#include "FaceMatureHeadMedium.generated.h"
#include "FaceMatureHeadFar.generated.h"
#include "FaceMatureHair.generated.h"
#include "FaceMatureHairLow.generated.h"
#include "FaceElderHead.generated.h"
#include "FaceElderHeadMedium.generated.h"
#include "FaceElderHeadFar.generated.h"
#include "FaceElderHair.generated.h"
#include "FaceElderHairLow.generated.h"
#include "PlayerHead.generated.h"
#include "PlayerHeadMedium.generated.h"
#include "PlayerHeadFar.generated.h"
#include "PlayerHair.generated.h"
#include "PlayerHairLow.generated.h"
#include "PlayerEye.generated.h"
#include "PlayerEyeLow.generated.h"
#include "PlayerBoot.generated.h"
#include "PlayerBootMaleFitted.generated.h"
#include "PlayerBootMaleFittedLow.generated.h"
#include "PlayerBootFemaleFitted.generated.h"
#include "PlayerBootFemaleFittedLow.generated.h"
#include "PlayerBootMaleFittedRight.generated.h"
#include "PlayerBootMaleFittedRightLow.generated.h"
#include "PlayerBootFemaleFittedRight.generated.h"
#include "PlayerBootFemaleFittedRightLow.generated.h"
#include "PlayerBootLow.generated.h"
#include "PlayerFoot.generated.h"
#include "PlayerFootLow.generated.h"
#include "FauldLow.generated.h"
#include "Fauld.generated.h"
#include "ShoulderRightLow.generated.h"
#include "ShoulderRight.generated.h"
#include "ShoulderLeftLow.generated.h"
#include "ShoulderLeft.generated.h"
#include "Rerebrace.generated.h"
#include "RerebraceLow.generated.h"
#include "GuildSleeve.generated.h"
#include "GuildSleeveLow.generated.h"
#include "RoadCowl.generated.h"
#include "RoadCowlLow.generated.h"
#include "PilgrimPin.generated.h"
#include "PilgrimPinLow.generated.h"
#include "GothicTippet.generated.h"
#include "GothicTippetLow.generated.h"
#include "PorterGuard.generated.h"
#include "PorterGuardLow.generated.h"
#include "WingedCouter.generated.h"
#include "WingedCouterLow.generated.h"
#include "ElbowLame.generated.h"
#include "ElbowLameLow.generated.h"
#include "Instep.generated.h"
#include "InstepLow.generated.h"
#include "HeelCounter.generated.h"
#include "HeelCounterLow.generated.h"
#include "AnkleCuff.generated.h"
#include "AnkleCuffLow.generated.h"
#include "GreaveBack.generated.h"
#include "GreaveBackLow.generated.h"
#include "Gauntlet.generated.h"
#include "GauntletLow.generated.h"
#include "WristLame.generated.h"
#include "WristLameLow.generated.h"
#include "MantleClasp.generated.h"
#include "WatchMantle.generated.h"
#include "TravellerMantle.generated.h"
#include "MantleClaspLow.generated.h"
#include "MantleClaspSlim.generated.h"
#include "MantleClaspSlimLow.generated.h"
#include "SabatonLame.generated.h"
#include "SabatonLameLow.generated.h"
#include "ToeCap.generated.h"
#include "ToeCapLow.generated.h"
#include "Poleyn.generated.h"
#include "PoleynLow.generated.h"
#include "KneeLame.generated.h"
#include "KneeLameLow.generated.h"
#include "TassetMount.generated.h"
#include "TassetMountLow.generated.h"
#include "TassetUpper.generated.h"
#include "TassetUpperLow.generated.h"
#include "TassetLower.generated.h"
#include "TassetLowerLow.generated.h"
#include "ArmingBlade.generated.h"
#include "ArmingBladeLow.generated.h"
#include "ArmingHilt.generated.h"
#include "ArmingHiltLow.generated.h"
#include "ArmingInlay.generated.h"
#include "ArmingInlayLow.generated.h"
#include "VigilBlade.generated.h"
#include "VigilBladeLow.generated.h"
#include "VigilHilt.generated.h"
#include "VigilHiltLow.generated.h"
#include "VigilInlay.generated.h"
#include "VigilInlayLow.generated.h"
#include "SwordGrip.generated.h"
#include "SwordGripLow.generated.h"
#include "BracerLiner.generated.h"
#include "BracerLinerLow.generated.h"
#include "Gaiter.generated.h"
#include "GaiterLow.generated.h"
#include "GaiterSlim.generated.h"
#include "GaiterSlimLow.generated.h"
#include "PauldronCrown.generated.h"
#include "PauldronCap.generated.h"
#include "PauldronCapLow.generated.h"
#include "PauldronCrownLow.generated.h"
#include "PauldronSpaulder.generated.h"
#include "PauldronSpaulderLow.generated.h"
#include "PauldronLame.generated.h"
#include "PauldronLameLow.generated.h"
#include "PauldronSkirt.generated.h"
#include "PauldronSkirtLow.generated.h"
#include <stdexcept>
#include "engine/Geometry.h"
#include "game/TradingPlatform.h"
#include "engine/ClassArt.h"
#include "engine/FemaleArt.h"
#include "engine/CreatorArt.h"
#include "FemaleHead.generated.h"
#include "FemaleHeadMedium.generated.h"
#include "FemaleHeadFar.generated.h"
#include "FemaleHair.generated.h"
#include "FemaleHairLow.generated.h"

#include "engine/Landscape.h"
#include "game/WorldMap.h"
#include "engine/Skinning.h"
#include "engine/HandSkinning.h"
#include "Blade.generated.h"
#include "Cuirass.generated.h"
#include "CuirassLow.generated.h"
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace visual {
using namespace DirectX;
Frustum::Frustum(const XMFLOAT4X4& m) {
  planes_={{
    {m._14+m._11,m._24+m._21,m._34+m._31,m._44+m._41},
    {m._14-m._11,m._24-m._21,m._34-m._31,m._44-m._41},
    {m._14+m._12,m._24+m._22,m._34+m._32,m._44+m._42},
    {m._14-m._12,m._24-m._22,m._34-m._32,m._44-m._42},
    {m._13,m._23,m._33,m._43},{m._14-m._13,m._24-m._23,m._34-m._33,m._44-m._43}}};
  for (std::size_t i=0;i<planes_.size();++i) {
    const auto& p=planes_[i]; lengths_[i]=std::sqrt(p.x*p.x+p.y*p.y+p.z*p.z);
  }
}
// Clip the ray swept by a sphere against all six planes expanded by its
// radius. The enlarged corners intentionally admit some false positives.
bool Frustum::IntersectsSweep(const XMFLOAT3& c,float radius,const XMFLOAT3& direction) const {
  float enter=0,leave=FLT_MAX;
  for (std::size_t i=0;i<planes_.size();++i) {
    const auto& p=planes_[i];
    const float distance=c.x*p.x+c.y*p.y+c.z*p.z+p.w+radius*lengths_[i];
    const float slope=direction.x*p.x+direction.y*p.y+direction.z*p.z;
    if (distance<0) {
      if (slope<=0) return false;
      enter=std::max(enter,-distance/slope);
    } else if (slope<0) leave=std::min(leave,-distance/slope);
    if (enter>leave) return false;
  }
  return true;
}
// Project the three transformed half axes onto each plane. This is the
// support of the original box even with mirrored, scaled or sheared instances.
bool Frustum::VisibleBox(const XMFLOAT3& c,const XMFLOAT3& h,const XMFLOAT4X4& w) const {
  const XMFLOAT3 center{c.x*w._11+c.y*w._21+c.z*w._31+w._41,
                        c.x*w._12+c.y*w._22+c.z*w._32+w._42,
                        c.x*w._13+c.y*w._23+c.z*w._33+w._43};
  for(std::size_t i=0;i<planes_.size();++i) {
    const auto& p=planes_[i];
    const float distance=center.x*p.x+center.y*p.y+center.z*p.z+p.w;
    if(distance>=0)continue;
    const float extent=h.x*std::abs(w._11*p.x+w._12*p.y+w._13*p.z)
                      +h.y*std::abs(w._21*p.x+w._22*p.y+w._23*p.z)
                      +h.z*std::abs(w._31*p.x+w._32*p.y+w._33*p.z);
    if(distance+extent < -.03f*lengths_[i])return false;
  }
  return true;
}
bool Frustum::VisibleSphere(const XMFLOAT3& center,float radius) const {
  for (std::size_t i=0;i<planes_.size();++i) {
    const auto& p=planes_[i];
    if (center.x*p.x+center.y*p.y+center.z*p.z+p.w < -radius*lengths_[i]) return false;
  }
  return true;
}
bool VisibleSphere(const XMFLOAT3& center,float radius,const XMFLOAT4X4& m) {
  return Frustum(m).VisibleSphere(center,radius);
}
namespace {
constexpr float pi=3.14159265359f;
void Triangle(Geometry& g,unsigned a,unsigned b,unsigned c) { g.indices.insert(g.indices.end(),{a,b,c}); }
void Quad(Geometry& g,XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 d) {
  const auto first=static_cast<unsigned>(g.vertices.size());
  for (auto p : {a,b,c,d}) g.vertices.push_back({p,{}});
  Triangle(g,first,first+1,first+2); Triangle(g,first,first+2,first+3);
}
void Normals(Geometry& g) {
  for (auto& v : g.vertices) v.normal={};
  for (std::size_t i=0;i<g.indices.size();i+=3) {
    auto& a=g.vertices[g.indices[i]]; auto& b=g.vertices[g.indices[i+1]]; auto& c=g.vertices[g.indices[i+2]];
    const auto n=XMVector3Cross(XMLoadFloat3(&b.position)-XMLoadFloat3(&a.position),XMLoadFloat3(&c.position)-XMLoadFloat3(&a.position));
    for (auto index : {g.indices[i],g.indices[i+1],g.indices[i+2]}) {
      auto& v=g.vertices[index]; XMStoreFloat3(&v.normal,XMLoadFloat3(&v.normal)+n);
    }
  }
  for (auto& v : g.vertices) {
    const auto n=XMLoadFloat3(&v.normal);
    XMStoreFloat3(&v.normal,XMVectorGetX(XMVector3LengthSq(n))>1e-20f?XMVector3Normalize(n):XMVectorSet(0,1,0,0));
  }
}
// Turned collar in metres around the neck socket. The outer stand, two cords
// and folded lining share a profile, including the dip under the chin.
// Shared, metre-scale platform with mitred ramps, rounded plank shoulders,
// dark joint recesses and square-headed fasteners. The walking envelope
// ignores millimetre-scale seams so the ankles never chatter on the planks.
Geometry TradingPlatform() {
  using namespace rpg::platform;
  Geometry g;
  const auto point=[](float u,float v) {
    return XMFLOAT3{u,Floor(x+u,z+v,0.f),v};
  };
  using Corners=std::array<XMFLOAT3,4>;
  const auto face=[&](XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 d,XMFLOAT4 color) {
    Quad(g,a,b,c,d);
    for(size_t i=g.vertices.size()-4;i<g.vertices.size();++i)g.vertices[i].color=color;
  };
  const auto plank=[&](Corners rim,unsigned index) {
    const float warm=.87f+.18f*std::sin(index*13.72f);
    const XMFLOAT4 grain{warm,.76f*warm,.51f*warm,float(Material::Wood)};
    const XMFLOAT4 edge{warm*.74f,warm*.61f,warm*.42f,float(Material::Wood)};
    Corners top=rim;
    for(unsigned i=0;i<4;++i) {
      auto& p=top[i];
      for(const auto& q:{rim[(i+1)%4],rim[(i+3)%4]}) {
        const float dx=q.x-rim[i].x,dz=q.z-rim[i].z;
        const float amount=.006f/std::hypot(dx,dz);
        p.x+=dx*amount;p.z+=dz*amount;
      }
      p=point(p.x,p.z);rim[i].y-=.009f;
    }
    face(top[0],top[1],top[2],top[3],grain);
    for(unsigned i=0;i<4;++i) {
      const auto j=(i+1)%4;
      face(rim[i],rim[j],top[j],top[i],edge);
    }
  };
  const auto ring=[&](float d) {
    const float u=halfX-d,v=halfZ-d;
    return Corners{point(-u,-v),point(-u,v),point(u,v),point(u,-v)};
  };
  for(int course=0;course<3;++course) {
    const auto outer=ring(run*course/3),inner=ring(run*(course+1)/3);
    for(unsigned i=0;i<4;++i) {
      const auto j=(i+1)%4;
      plank({outer[i],outer[j],inner[j],inner[i]},4*course+i);
    }
  }
  constexpr float width=halfX-run,depth=halfZ-run;
  constexpr int boards=16;
  for(int i=0;i<boards;++i) {
    const float a=depth*(2.f*i/boards-1),b=depth*(2.f*(i+1)/boards-1);
    plank({point(-width,a),point(-width,b),point(width,b),point(width,a)},i+12);
    for(float side:{-1.f,1.f}) {
      const float u=side*(width-.092f),v=(a+b)*.5f+.013f*(i%2?1.f:-1.f);
      const auto stud=[&](float r,float h) {
        return Corners{{{u-r,h,v-r},{u-r,h,v+r},{u+r,h,v+r},{u+r,h,v-r}}};
      };
      const auto base=stud(.022f,rise),cap=stud(.014f,rise+.007f);
      const XMFLOAT4 iron{.19f,.15f,.12f,float(Material::Metal)};
      face(cap[0],cap[1],cap[2],cap[3],{.36f,.31f,.23f,float(Material::Metal)});
      for(unsigned k=0;k<4;++k)face(base[k],base[(k+1)%4],cap[(k+1)%4],cap[k],iron);
    }
  }
  Normals(g);
  return g;
}

Geometry StandingCollar() {
  Geometry g;
  constexpr unsigned segments=96;
  constexpr XMFLOAT4 wool{.42f,.41f,.39f,float(Material::ArmingCloth)};
  constexpr XMFLOAT4 welt{.16f,.088f,.045f,float(Material::SaddleLeather)};
  constexpr XMFLOAT4 wire{.76f,.49f,.19f,float(Material::ForgedSteel)};
  constexpr XMFLOAT4 lining{.065f,.04f,.024f,float(Material::WornLeather)};
  struct Roll { float y,x,z;XMFLOAT4 fabric; };
  constexpr Roll rows[]={
    {-.074f,.164f,.136f,lining},{-.073f,.193f,.175f,welt},
    {-.071f,.194f,.177f,wire},{-.067f,.192f,.176f,wire},
    {-.064f,.190f,.173f,welt},{-.052f,.183f,.168f,wool},
    {-.032f,.164f,.151f,wool},{-.019f,.141f,.135f,welt},
    {-.013f,.132f,.129f,wire},{-.010f,.131f,.128f,wire},
    {-.008f,.126f,.124f,welt},{.002f,.117f,.117f,wool},
    {.020f,.109f,.109f,wool},{.028f,.108f,.107f,wool},
    {.030f,.109f,.108f,wire},{.033f,.109f,.108f,wire},
    {.035f,.107f,.106f,welt},{.041f,.106f,.105f,welt},
    {.044f,.104f,.103f,wire},{.045f,.101f,.100f,wire},
    {.044f,.096f,.095f,lining},{.037f,.084f,.083f,lining},
    {.022f,.075f,.073f,lining},{-.022f,.073f,.073f,lining}};
  // Split material boundaries so an interpolated material ID cannot select
  // another material at the piping. Every strip has its own rolled edge.
  for(unsigned row=1;row<std::size(rows);++row) {
    const auto first=unsigned(g.vertices.size());
    for(unsigned i=0;i<segments;++i) {
      const float a=XM_2PI*i/segments,x=std::sin(a),z=std::cos(a);
      for(unsigned edge:{row-1,row}) {
        const auto& ring=rows[edge];
        const float front=std::max(0.f,z);
        const float bib=std::clamp((-ring.y-.018f)/.05f,0.f,1.f);
        const float dip=front*front*(.018f+(.009f+.031f*bib)*std::exp(-x*x*36));
        const float gather=.0013f*std::sin(12*a+ring.y*22);
        auto color=rows[row].fabric;
        if(row==7 && i%4==0) {color.x*=.81f;color.y*=.78f;color.z*=.76f;}
        g.vertices.push_back({{x*(ring.x+gather),ring.y-dip,z*(ring.z+gather)}, {},color});
      }
    }
    for(unsigned i=0;i<segments;++i) {
      const auto a=first+2*i,b=first+2*((i+1)%segments);
      Triangle(g,a,b,b+1);Triangle(g,a,b+1,a+1);
    }
  }
  Normals(g);return g;
}
// Each row is height, horizontal radius, depth radius. Shared ring vertices give
// smooth curved surfaces without storing a separate model for every body part.
Geometry GuardArmor(bool cuirass,bool low) {
  Geometry g;
  // Original fitted harness, authored in metres around its attachment origin.
  // The breastplate has a narrow waist, rib volume, a central keel and rolled
  // neckline. The smaller plate is a curved, tapered limb/waist guard.
  const std::vector<XMFLOAT3> profile=cuirass?std::vector<XMFLOAT3>{
    {-.25f,.236f,.165f},{-.242f,.242f,.172f},{-.228f,.231f,.163f},
    {-.18f,.222f,.163f},{-.11f,.247f,.185f},{-.025f,.286f,.201f},
    {.06f,.298f,.199f},{.13f,.284f,.180f},{.20f,.236f,.142f},
    {.225f,.209f,.125f},{.234f,.212f,.132f},{.242f,.207f,.127f}}:
    std::vector<XMFLOAT3>{{-.5f,.22f,.20f},{-.475f,.27f,.25f},{-.43f,.27f,.23f},
    {-.20f,.44f,.28f},{.12f,.5f,.30f},{.40f,.43f,.26f},{.47f,.43f,.28f},{.5f,.41f,.25f}};
  const unsigned columns=low?12:32,stride=columns+1,rows=unsigned(profile.size());
  const float arc=cuirass?pi:1.55f;
  for(unsigned shell=0;shell<2;++shell) {
    for(unsigned row=0;row<rows;++row) for(unsigned col=0;col<=columns;++col) {
      const auto r=profile[row];const float angle=-arc+2*arc*col/columns;
      const float front=std::max(0.f,std::cos(angle));
      const float ridge=cuirass?.016f*std::pow(front,12.f):.11f*std::pow(front,10.f);
      const float flute=cuirass?.003f*std::sin(angle*8)*std::sin(angle*8)*front:.018f*std::cos(angle*6)*front;
      const float thickness=shell?(cuirass?.008f:.035f):0;
      const bool edge=row==0 || row==1 || row>=rows-2 || (!cuirass && (col==0 || col==columns));
      const float shade=.86f+.10f*front;
      const XMFLOAT4 tint=shell?XMFLOAT4{.22f,.25f,.27f,1}:edge?XMFLOAT4{.72f,.54f,.29f,1}:XMFLOAT4{shade*.80f,shade*.88f,shade,1};
      g.vertices.push_back({{std::sin(angle)*(r.y-thickness),r.x,std::cos(angle)*(r.z-thickness)+ridge+flute},{},tint});
    }
    for(unsigned row=0;row+1<rows;++row) for(unsigned col=0;col<columns;++col) {
      const unsigned a=shell*rows*stride+row*stride+col,b=a+1,d=a+stride,c=d+1;
      if(!shell) {Triangle(g,a,b,d);Triangle(g,b,c,d);}
      else {Triangle(g,a,d,b);Triangle(g,b,d,c);}
    }
  }
  // Separate edge vertices preserve sharp metal hems and avoid averaging an
  // inner normal into the outer shell. Close the top/bottom and plate sides.
  const auto bridge=[&](unsigned a,unsigned b,unsigned c,unsigned d) {
    const auto start=unsigned(g.vertices.size());
    for(auto index:{a,b,c,d}) {auto v=g.vertices[index];v.color={.72f,.54f,.29f,1};g.vertices.push_back(v);}
    Triangle(g,start,start+1,start+2);Triangle(g,start,start+2,start+3);
  };
  const unsigned inner=rows*stride;
  for(unsigned col=0;col<columns;++col) {
    bridge(col,inner+col,inner+col+1,col+1);
    const auto a=(rows-1)*stride+col;bridge(a,a+1,inner+a+1,inner+a);
  }
  if(!cuirass) for(unsigned row=0;row+1<rows;++row) {
    const auto a=row*stride,b=a+stride;bridge(a,b,inner+b,inner+a);
    bridge(a+columns,inner+a+columns,inner+b+columns,b+columns);
  }
  if(cuirass) {
    const auto surface=[&](float x,float y) {
      unsigned row=0;while(row+2<rows && y>profile[row+1].x) ++row;
      const auto a=profile[row],b=profile[row+1];const float t=std::clamp((y-a.x)/(b.x-a.x),0.f,1.f);
      const float rx=a.y+(b.y-a.y)*t,rz=a.z+(b.z-a.z)*t;
      const float angle=std::asin(std::clamp(x/rx,-.99f,.99f)),front=std::cos(angle);
      return front*rz+.016f*std::pow(front,12.f)+.003f*std::sin(angle*8)*std::sin(angle*8)*front;
    };
    // Raised chased ribs follow the fitted surface rather than floating flat
    // in front of it. The branching arch is an original Dawnwatch motif.
    for(float side:{-1.f,1.f}) for(unsigned branch=0;branch<2;++branch) {
      const unsigned steps=low?8:16,base=unsigned(g.vertices.size());
      for(unsigned step=0;step<=steps;++step) {
        const float t=float(step)/steps;
        const float x=side*(.034f+(.15f+branch*.025f)*std::pow(1-t,1.6f));
        const float y=.145f-branch*.035f-t*(.25f-branch*.045f);
        for(unsigned rim=0;rim<3;++rim) {
          const float px=x+(int(rim)-1)*.0045f;
          g.vertices.push_back({{px,y,surface(px,y)+.002f+(rim==1?.003f:0)},{},{.86f,.65f,.35f,1}});
        }
      }
      for(unsigned step=0;step<steps;++step) for(unsigned rim=0;rim<2;++rim) {
        const unsigned a=base+step*3+rim,b=a+1,c=b+3,d=a+3;
        Triangle(g,a,d,b);Triangle(g,b,d,c);
      }
    }
  }
  Normals(g);return g;
}
Geometry Lathe(const std::vector<XMFLOAT3>& profile,unsigned segments,float irregular=0,float bend=0) {
  Geometry g;
  for (unsigned row=0;row<profile.size();++row) for (unsigned j=0;j<segments;++j) {
    const float angle=2*pi*j/segments;
    const auto p=profile[row];
    const float noise=1+irregular*(.5f*std::sin(angle*5+row*1.7f)+.3f*std::cos(angle*3-row));
    const float shift=bend*std::sin((p.x+.5f)*2);
    const float shade=1-irregular*.2f+irregular*.2f*std::sin(j*3.f+row);
    g.vertices.push_back({{std::sin(angle)*p.y*noise+shift,p.x,std::cos(angle)*p.z*noise},{},{shade,shade,shade,1}});
  }
  for (unsigned row=0;row+1<profile.size();++row) for (unsigned j=0;j<segments;++j) {
    const auto a=row*segments+j,b=row*segments+(j+1)%segments,c=b+segments,d=a+segments;
    Triangle(g,a,b,d); Triangle(g,b,c,d);
  }
  // Caps need separate vertices: blending their normals into a flared trunk or
  // narrow limb reverses the lighting on some triangles at the rim.
  const unsigned last=static_cast<unsigned>(profile.size()-1)*segments;
  const unsigned bottomRing=static_cast<unsigned>(g.vertices.size());
  for (unsigned j=0;j<segments;++j) { const auto vertex=g.vertices[j]; g.vertices.push_back(vertex); }
  const unsigned topRing=static_cast<unsigned>(g.vertices.size());
  for (unsigned j=0;j<segments;++j) { const auto vertex=g.vertices[last+j]; g.vertices.push_back(vertex); }
  const unsigned bottom=static_cast<unsigned>(g.vertices.size());
  g.vertices.push_back({{bend*std::sin((profile.front().x+.5f)*2),profile.front().x,0},{}});
  const unsigned top=static_cast<unsigned>(g.vertices.size());
  g.vertices.push_back({{bend*std::sin((profile.back().x+.5f)*2),profile.back().x,0},{}});
  for (unsigned j=0;j<segments;++j) {
    Triangle(g,bottomRing+j,bottom,bottomRing+(j+1)%segments);
    Triangle(g,topRing+j,topRing+(j+1)%segments,top);
  }
  Normals(g); return g;
}
std::vector<XMFLOAT3> SphereProfile() {
  std::vector<XMFLOAT3> p;
  for (int i=0;i<=10;++i) {
    const float angle=.08f+(pi-.16f)*i/10;
    p.push_back({-.5f*std::cos(angle),.5f*std::sin(angle),.5f*std::sin(angle)});
  }
  return p;
}
// A six-flanged mace for the watch. The broad sides hollow towards a spine,
// leaving polished arrises on both edges. Dimensions are local to the palm.
Geometry WatchMace() {
  Geometry g;
  auto fit=[&](const std::vector<XMFLOAT3>& profile,Material material,XMFLOAT3 dye) {
    auto fitting=Lathe(profile,16);
    const auto start=std::uint32_t(g.vertices.size());
    for(auto v:fitting.vertices) {
      const float y=v.position.y;
      const float patina=.92f+.055f*std::sin(156*y+47*v.position.x)+.025f*std::sin(387*v.position.z);
      const float wear=patina+.22f*std::abs(v.normal.y);
      v.color={dye.x*wear,dye.y*wear,dye.z*wear,float(material)};
      g.vertices.push_back(v);
    }
    for(auto i:fitting.indices)g.indices.push_back(start+i);
  };
  const XMFLOAT3 brass{.58f,.382f,.175f},steel{.28f,.287f,.30f};
  fit({{-.103f,.023f,.021f},{-.094f,.024f,.022f},{-.087f,.021f,.019f},
       {-.065f,.020f,.018f},{-.01f,.019f,.017f},{.056f,.020f,.018f},
       {.085f,.022f,.020f},{.101f,.025f,.022f}},Material::SaddleLeather,{.255f,.145f,.086f});
  fit({{-.146f,.013f,.013f},{-.141f,.023f,.023f},{-.128f,.034f,.034f},{-.12f,.034f,.034f},
       {-.108f,.024f,.024f},{-.1f,.024f,.024f},{-.095f,.027f,.026f},{-.09f,.023f,.022f}},
      Material::WornMetal,brass);
  fit({{.096f,.021f,.021f},{.103f,.026f,.026f},{.114f,.026f,.026f},{.122f,.021f,.021f},
       {.345f,.018f,.018f},{.376f,.022f,.022f},{.391f,.031f,.031f},{.401f,.032f,.032f},
       {.420f,.028f,.028f},{.544f,.030f,.030f},{.583f,.034f,.034f},{.61f,.025f,.025f},
       {.632f,.024f,.024f},{.661f,.007f,.007f}},Material::ForgedSteel,steel);
  for(float y:{.105f,.393f,.606f}) {
    const float r=y<.15f?.027f:y<.45f?.034f:.031f;
    fit({{y-.006f,r-.003f,r-.003f},{y-.003f,r,r},{y+.004f,r,r},{y+.007f,r-.003f,r-.003f}},
        Material::WornMetal,brass);
  }
  // Ten stations from the lower barb to the upper point, with rolled
  // bevels. The first and last sections terminate inside the steel socket.
  constexpr float stations[][3]={{.405f,.028f,.007f},{.422f,.048f,.010f},
    {.439f,.074f,.011f},{.444f,.075f,.011f},{.464f,.066f,.013f},{.514f,.083f,.014f},
    {.555f,.097f,.013f},{.566f,.093f,.012f},{.59f,.051f,.010f},{.608f,.024f,.007f}};
  constexpr float bevel[][3]={{0,-1,.56f},{.44f,-.47f,.85f},{.89f,-.61f,1.06f},
    {1,-.19f,1.62f},{1,.19f,1.54f},{.89f,.61f,1.04f},{.44f,.47f,.83f},{0,1,.55f}};
  Geometry vane;
  for(const auto& s:stations)for(const auto& b:bevel) {
    const float r=.016f+b[0]*(s[1]-.016f),v=b[2];
    vane.vertices.push_back({{b[1]*s[2],s[0],r},{},{v*.363f,v*.36f,v*.344f,float(Material::ForgedSteel)}});
  }
  for(unsigned i=0;i<72;++i) {
    const unsigned j=i%8==7?i-7:i+1;
    Triangle(vane,i,j,i+8);Triangle(vane,j,j+8,i+8);
  }
  Normals(vane);
  for(int n=0;n<6;++n) {
    const auto offset=std::uint32_t(g.vertices.size());
    const auto spin=XMMatrixRotationY((n+.5f)*XM_PI/3);
    for(auto v:vane.vertices) {
      XMStoreFloat3(&v.position,XMVector3TransformCoord(XMLoadFloat3(&v.position),spin));
      XMStoreFloat3(&v.normal,XMVector3TransformNormal(XMLoadFloat3(&v.normal),spin));
      g.vertices.push_back(v);
    }
    for(auto ix:vane.indices)g.indices.push_back(offset+ix);
  }
  return g;
}
// Complete, immutable weapons in grip-local metres. Parts are merged once at
// startup: worn trim and fitted hardware do not multiply per-frame draw calls.
Geometry Equipment(Mesh mesh) {
  Geometry g;
  const XMFLOAT4 wood{.30f,.16f,.075f,1},iron{.46f,.51f,.55f,1},brass{.80f,.57f,.24f,1},pale{.85f,.89f,.88f,1};
  const auto append=[&](const Geometry& part,const XMMATRIX& transform,XMFLOAT4 color) {
    const auto offset=std::uint32_t(g.vertices.size());
    const auto normal=XMMatrixTranspose(XMMatrixInverse(nullptr,transform));
    for(auto v:part.vertices) {
      XMStoreFloat3(&v.position,XMVector3TransformCoord(XMLoadFloat3(&v.position),transform));
      XMStoreFloat3(&v.normal,XMVector3Normalize(XMVector3TransformNormal(XMLoadFloat3(&v.normal),normal)));
      v.color={v.color.x*color.x,v.color.y*color.y,v.color.z*color.z,1};g.vertices.push_back(v);
    }
    for(auto i:part.indices) g.indices.push_back(offset+i);
  };
  const auto shape=[&](const std::vector<XMFLOAT3>& profile,unsigned sides,XMFLOAT4 color,const XMMATRIX& transform=XMMatrixIdentity()) {
    append(Lathe(profile,sides),transform,color);
  };
  const auto box=[&](XMFLOAT3 p,XMFLOAT3 size,XMFLOAT4 color,float roll=0.f) {
    append(BuildMesh(Mesh::Box),XMMatrixScaling(size.x,size.y,size.z)*XMMatrixRotationZ(roll)*XMMatrixTranslation(p.x,p.y,p.z),color);
  };
  const auto rod=[&](XMFLOAT3 a,XMFLOAT3 b,float radius,XMFLOAT4 color) {
    const auto delta=XMLoadFloat3(&b)-XMLoadFloat3(&a);
    const float length=XMVectorGetX(XMVector3Length(delta));
    const auto y=delta/length;
    const auto seed=std::abs(XMVectorGetY(y))>.9f?XMVectorSet(0,0,1,0):XMVectorSet(0,1,0,0);
    const auto x=XMVector3Normalize(XMVector3Cross(seed,y)),z=XMVector3Cross(x,y);
    const XMMATRIX frame{x,y,z,XMVectorSet(a.x,a.y,a.z,1)};
    shape({{0,radius,radius},{length,radius*.85f,radius*.85f}},8,color,frame);
  };
  const auto jewel=[&](XMFLOAT3 p,float radius,float height,XMFLOAT4 color) {
    shape({{0,.004f,.004f},{height*.25f,radius,radius},{height*.75f,radius*.70f,radius*.70f},{height,.004f,.004f}},6,color,
      XMMatrixTranslation(p.x,p.y,p.z));
  };
  if(mesh==Mesh::WeaponPistol || mesh==Mesh::WeaponHandbow) {
    shape({{-.13f,.027f,.028f},{-.09f,.024f,.024f},{.09f,.024f,.024f},{.16f,.044f,.05f}},12,wood);
    box({0,.14f,.02f},{.09f,.085f,.27f},brass);
    if(mesh==Mesh::WeaponPistol) {
      // Y-profile is rotated onto +Z. A dark inset sits just behind the rim.
      shape({{-.07f,.049f,.049f},{.30f,.040f,.040f},{.34f,.044f,.044f},{.40f,.044f,.044f}},12,brass,
        XMMatrixRotationX(XM_PIDIV2)*XMMatrixTranslation(0,.16f,0));
      shape({{0,.029f,.029f},{.004f,.029f,.029f}},12,{.035f,.032f,.03f,1},
        XMMatrixRotationX(XM_PIDIV2)*XMMatrixTranslation(0,.16f,.4001f));
      box({0,.216f,-.075f},{.025f,.065f,.045f},iron);
      box({0,.211f,.31f},{.015f,.026f,.025f},iron);
      rod({0,-.01f,.055f},{0,-.035f,.12f},.008f,brass);
      rod({0,-.035f,.12f},{0,.10f,.15f},.008f,brass);
    } else {
      box({0,.16f,.11f},{.046f,.04f,.50f},wood);
      box({0,.184f,.13f},{.012f,.008f,.46f},iron);
      for(float side:{-1.f,1.f}) {
        XMFLOAT3 last{0,.16f,.28f};
        for(int i=1;i<=6;++i) {
          const float t=i/6.f;XMFLOAT3 next{side*t*.33f,.16f+.025f*std::sin(t*XM_PI),.28f-.14f*t*t};
          rod(last,next,.013f,brass);last=next;
        }
        rod(last,{0,.16f,-.06f},.0028f,pale);
      }
      rod({0,.191f,-.065f},{0,.191f,.36f},.004f,pale);
    }
    return g;
  }
  const bool staff=mesh==Mesh::WeaponGroveStaff || mesh==Mesh::WeaponAstralStaff || mesh==Mesh::WeaponAshStaff;
  const float bottom=staff?-.73f:-.12f,top=staff?.67f:mesh==Mesh::WeaponBaton?.54f:.45f;
  shape({{bottom,.026f,.026f},{bottom+.01f,.028f,.028f},{-.09f,.024f,.024f},{.09f,.024f,.024f},
    {top-.04f,.023f,.023f},{top,.035f,.035f}},12,wood);
  for(float y:{staff?bottom+.015f:-.13f,-.12f,.105f,top-.045f})
    shape({{y,.034f,.034f},{y+.022f,.034f,.034f}},12,brass);
  // Leather binding is real raised geometry, kept above the closed grip radius.
  for(int i=0;i<5;++i) shape({{-.08f+i*.034f,.025f,.025f},{-.069f+i*.034f,.025f,.025f}},10,{.14f,.09f,.055f,1});
  if(mesh==Mesh::WeaponMace) {
    shape({{.37f,.05f,.05f},{.42f,.075f,.075f},{.62f,.075f,.075f},{.67f,.038f,.038f}},12,iron);
    for(int i=0;i<6;++i) {
      const float a=i*XM_PI/3;
      append(Lathe({{.40f,.012f,.012f},{.45f,.08f,.024f},{.60f,.08f,.024f},{.64f,.012f,.012f}},6),
        XMMatrixTranslation(.045f,0,0)*XMMatrixRotationY(a),pale);
    }
  } else if(mesh==Mesh::WeaponCleaver) {
    shape({{.11f,.035f,.022f},{.18f,.10f,.024f},{.68f,.14f,.026f},{.76f,.125f,.02f},{.80f,.08f,.004f}},8,iron);
    box({0,.12f,0},{.27f,.045f,.065f},brass);
    for(int i=0;i<3;++i) box({.05f,.27f+i*.14f,.026f},{.04f,.018f,.008f},brass);
  } else if(mesh==Mesh::WeaponBaton) {
    jewel({0,.48f,0},.035f,.14f,pale);
    jewel({0,-.18f,0},.044f,.07f,brass);
  } else {
    const XMFLOAT4 stone=mesh==Mesh::WeaponGroveStaff?XMFLOAT4{.35f,.69f,.25f,1}:
      mesh==Mesh::WeaponAshStaff?XMFLOAT4{.65f,.82f,.72f,1}:
      mesh==Mesh::WeaponScepter?XMFLOAT4{.94f,.79f,.33f,1}:XMFLOAT4{.42f,.51f,.91f,1};
    const float crown=staff?.68f:.42f;
    jewel({0,crown,0},mesh==Mesh::WeaponFocus?.11f:.075f,.22f,stone);
    for(int i=0;i<4;++i) {
      const float a=i*XM_PIDIV2;
      const XMFLOAT3 root{std::sin(a)*.035f,crown-.04f,std::cos(a)*.035f};
      const XMFLOAT3 mid{std::sin(a)*.13f,crown+.08f,std::cos(a)*.13f};
      const XMFLOAT3 tip{std::sin(a)*.07f,crown+.25f,std::cos(a)*.07f};
      const auto trim=mesh==Mesh::WeaponGroveStaff?wood:brass;
      rod(root,mid,.013f,trim);rod(mid,tip,.011f,trim);
      if(mesh==Mesh::WeaponGroveStaff) jewel(mid,.025f,.10f,stone);
    }
    if(mesh==Mesh::WeaponAshStaff) {
      XMFLOAT3 last{0,.65f,0};
      for(int i=1;i<=10;++i) {
        const float a=i*XM_PI*.15f;
        XMFLOAT3 next{.17f*(1-std::cos(a)),.65f+.17f*std::sin(a),0};
        rod(last,next,.024f,wood);last=next;
      }
    }
  }
  return g;
}

std::vector<float> BoundaryAngles() {
  std::vector<float> angles;
  for (int i=0;i<64;++i) angles.push_back(2*pi*i/64);
  const float corner=std::atan2(rpg::WorldMap::halfWidth+.3f,rpg::WorldMap::halfDepth+.3f);
  for (auto angle : {corner,pi-corner,pi+corner,2*pi-corner}) angles.push_back(angle);
  std::sort(angles.begin(),angles.end()); return angles;
}
XMFLOAT3 Edge(float angle,float scale,float height) {
  const float x=std::sin(angle),z=std::cos(angle);
  const float edge=std::min((rpg::WorldMap::halfWidth+.3f)/std::max(.0001f,std::abs(x)),
    (rpg::WorldMap::halfDepth+.3f)/std::max(.0001f,std::abs(z)));
  const float bump=.35f+.35f*(1+std::sin(angle*11))* .5f;
  return {x*(edge+bump)*scale,height,z*(edge+bump)*scale};
}
float Hash(int x,int y) {
  std::uint32_t h=std::uint32_t(x)*374761393u+std::uint32_t(y)*668265263u;
  h=(h^(h>>13))*1274126177u; return float(h^(h>>16))/4294967295.f;
}
}

static void AppendFitting(Geometry& base,Geometry part,Material surface) {
  const auto offset=static_cast<std::uint32_t>(base.vertices.size());
  for(auto& v:part.vertices)v.color.w=float(surface);
  base.vertices.insert(base.vertices.end(),part.vertices.begin(),part.vertices.end());
  for(auto i:part.indices)base.indices.push_back(offset+i);
}

// The grip is common to both kits. Keep material seams independent
// without splitting each carried weapon into four draws.
static Geometry FittedSword(bool veteran,bool low) {
  using namespace compiled_mesh;
  Geometry sword;
  AppendFitting(sword,veteran?(low?VigilBladeLow():VigilBlade()):(low?ArmingBladeLow():ArmingBlade()),Material::ForgedSteel);
  AppendFitting(sword,veteran?(low?VigilHiltLow():VigilHilt()):(low?ArmingHiltLow():ArmingHilt()),Material::ForgedSteel);
  AppendFitting(sword,veteran?(low?VigilInlayLow():VigilInlay()):(low?ArmingInlayLow():ArmingInlay()),Material::WornMetal);
  AppendFitting(sword,low?SwordGripLow():SwordGrip(),Material::SaddleLeather);
  return sword;
}

// The islands of WarriorShoulder in gothic-fittings.blend are exported in
// this order. Keep the rims and rivets on the same hinge as their plate.
// Replace the first island with its rolled, fluted cap from the new fit.
static Geometry ShoulderSection(unsigned section,bool low,const classart::Library& parts) {
  struct Island { unsigned nearEnd,farEnd,plate; };
  static constexpr Island islands[]={
    {26768,6154,0},{29880,6868,1},{32992,7582,2},{36104,8296,3},{37544,8516,0},{37832,8560,0},
    {38120,8604,2},{38228,8632,0},{38336,8660,2},{38444,8688,3},{38732,8732,0},{39020,8776,2},
    {39128,8804,0},{39236,8832,2},{39344,8860,3},{43904,9868,1},{48464,10876,2},{53024,11884,3}
  };
  const auto& shell=parts[unsigned(classart::Part::WarriorShoulder)][low];
  const auto last=islands[std::size(islands)-1];
  if(shell.indices.size()!=3*(low?last.farEnd:last.nearEnd))
    throw std::runtime_error("WarriorShoulder topology changed. Re-export the pauldron islands.");
  Geometry out;
  if(section==0)AppendFitting(out,low?compiled_mesh::PauldronCapLow():compiled_mesh::PauldronCap(),
                              Material::ForgedSteel);
  std::vector<std::uint32_t> remap(shell.vertices.size(),UINT32_MAX);
  unsigned begin=3*(low?islands[0].farEnd:islands[0].nearEnd);
  for(unsigned n=1;n<std::size(islands);++n) {
    const auto& island=islands[n];
    const auto end=3*(low?island.farEnd:island.nearEnd);
    if(island.plate==section)for(auto i=begin;i<end;++i) {
      const auto src=shell.indices[i];
      auto& dst=remap[src];
      if(dst==UINT32_MAX) {
        auto v=shell.vertices[src];
        v.position={10*v.position.x,10*v.position.y,10*v.position.z};
        dst=std::uint32_t(out.vertices.size());
        out.vertices.push_back(v);
      }
      out.indices.push_back(dst);
    }
    begin=end;
  }
  using namespace compiled_mesh;
  using Detail=Geometry(*)();
  static constexpr Detail relief[][2]={
    {PauldronCrown,PauldronCrownLow},
    {PauldronSpaulder,PauldronSpaulderLow},
    {PauldronLame,PauldronLameLow},
    {PauldronSkirt,PauldronSkirtLow}
  };
  AppendFitting(out,relief[section][low](),Material::WornMetal);
  return out;
}

Geometry BuildClassMesh(Mesh mesh,const classart::Library& parts) {
  if(mesh>=Mesh::PauldronCrown && mesh<=Mesh::PauldronSkirtLow) {
    const unsigned index=unsigned(mesh)-unsigned(Mesh::PauldronCrown);
    return ShoulderSection(index/2,(index&1)!=0,parts);
  }
  if(mesh==Mesh::LinedBracer || mesh==Mesh::LinedBracerLow) {
    const bool low=mesh==Mesh::LinedBracerLow;
    auto shell=parts[unsigned(classart::Part::WarriorBracer)][low];
    AppendFitting(shell,low?compiled_mesh::BracerLinerLow():compiled_mesh::BracerLiner(),Material::SaddleLeather);
    return shell;
  }
  if(!IsClassArt(mesh))throw std::invalid_argument("Unknown class armor mesh");
  const unsigned index=unsigned(mesh)-unsigned(Mesh::OldWarriorChest);
  return parts[index/2][index%2];
}
Geometry BuildMesh(Mesh mesh) {
  if(mesh==Mesh::WardenMace)return WatchMace();
  if(mesh==Mesh::GuildSleeve)return compiled_mesh::GuildSleeve();
  if(mesh==Mesh::GuildSleeveLow)return compiled_mesh::GuildSleeveLow();
  if(mesh==Mesh::RoadCowl)return compiled_mesh::RoadCowl();
  if(mesh==Mesh::RoadCowlLow)return compiled_mesh::RoadCowlLow();
  if(mesh==Mesh::PilgrimPin)return compiled_mesh::PilgrimPin();
  if(mesh==Mesh::PilgrimPinLow)return compiled_mesh::PilgrimPinLow();
  if(mesh==Mesh::GothicTippet)return compiled_mesh::GothicTippet();
  if(mesh==Mesh::GothicTippetLow)return compiled_mesh::GothicTippetLow();
  if(mesh==Mesh::PorterGuard)return compiled_mesh::PorterGuard();
  if(mesh==Mesh::PorterGuardLow)return compiled_mesh::PorterGuardLow();
  if(IsCampaignMesh(mesh))return classart::CampaignMesh(mesh);
  if(IsClassArt(mesh) || IsFittedArmor(mesh))return BuildClassMesh(mesh,classart::Collection());
  if(mesh==Mesh::ArmingSword || mesh==Mesh::ArmingSwordLow)
    return FittedSword(false,mesh==Mesh::ArmingSwordLow);
  if(mesh==Mesh::VigilSword || mesh==Mesh::VigilSwordLow)
    return FittedSword(true,mesh==Mesh::VigilSwordLow);
  if(IsFemaleGarmentMesh(mesh))return femaleart::Garment(mesh).mesh;
  if(mesh>=Mesh::PortraitHair0 && mesh<=Mesh::Moustache3)return creator::Geometry(26+unsigned(mesh)-unsigned(Mesh::PortraitHair0));
  if(IsCreatorHair(mesh)){const unsigned i=unsigned(mesh)-unsigned(Mesh::CreatorHair0);return creator::Geometry(i<8?3+i:i<16?16+i-8:i<18?11+i-16:24+i-18);}
  if(mesh==Mesh::FemaleHead)return creator::Geometry(13);
  if(mesh==Mesh::FemaleHeadMedium)return creator::Geometry(14);
  if(mesh==Mesh::FemaleHeadFar)return creator::Geometry(15);
  if(mesh==Mesh::FemaleHair)return compiled_mesh::FemaleHair();
  if(mesh==Mesh::FemaleHairLow)return compiled_mesh::FemaleHairLow();

  if(mesh==Mesh::GuardShoulderLeft) return compiled_mesh::ShoulderLeft();
  if(mesh==Mesh::GuardShoulderLeftLow) return compiled_mesh::ShoulderLeftLow();
  if(mesh==Mesh::Rerebrace) return compiled_mesh::Rerebrace();
  if(mesh==Mesh::RerebraceLow) return compiled_mesh::RerebraceLow();
  if(mesh==Mesh::Couter) return compiled_mesh::WingedCouter();
  if(mesh==Mesh::CouterLow) return compiled_mesh::WingedCouterLow();
  if(mesh==Mesh::ElbowLame) return compiled_mesh::ElbowLame();
  if(mesh==Mesh::ElbowLameLow) return compiled_mesh::ElbowLameLow();
  if(mesh==Mesh::Instep) return compiled_mesh::Instep();
  if(mesh==Mesh::InstepLow) return compiled_mesh::InstepLow();
  if(mesh==Mesh::HeelCounter) return compiled_mesh::HeelCounter();
  if(mesh==Mesh::HeelCounterLow) return compiled_mesh::HeelCounterLow();
  if(mesh==Mesh::AnkleCuff) return compiled_mesh::AnkleCuff();
  if(mesh==Mesh::AnkleCuffLow) return compiled_mesh::AnkleCuffLow();
  if(mesh==Mesh::GreaveBack) return compiled_mesh::GreaveBack();
  if(mesh==Mesh::GreaveBackLow) return compiled_mesh::GreaveBackLow();
  if(mesh==Mesh::Gauntlet) return compiled_mesh::Gauntlet();
  if(mesh==Mesh::GauntletLow) return compiled_mesh::GauntletLow();
  if(mesh==Mesh::WristLame) return compiled_mesh::WristLame();
  if(mesh==Mesh::WristLameLow) return compiled_mesh::WristLameLow();
  if(mesh==Mesh::MantleClasp) return compiled_mesh::MantleClasp();
  if(mesh==Mesh::MantleClaspLow) return compiled_mesh::MantleClaspLow();
  if(mesh==Mesh::MantleClaspSlim) return compiled_mesh::MantleClaspSlim();
  if(mesh==Mesh::MantleClaspSlimLow) return compiled_mesh::MantleClaspSlimLow();
  if(mesh==Mesh::SabatonLame) return compiled_mesh::SabatonLame();
  if(mesh==Mesh::SabatonLameLow) return compiled_mesh::SabatonLameLow();
  if(mesh==Mesh::ToeCap) return compiled_mesh::ToeCap();
  if(mesh==Mesh::ToeCapLow) return compiled_mesh::ToeCapLow();
  if(mesh==Mesh::Poleyn) return compiled_mesh::Poleyn();
  if(mesh==Mesh::PoleynLow) return compiled_mesh::PoleynLow();
  if(mesh==Mesh::KneeLame) return compiled_mesh::KneeLame();
  if(mesh==Mesh::KneeLameLow) return compiled_mesh::KneeLameLow();
  if(mesh==Mesh::TassetMount) return compiled_mesh::TassetMount();
  if(mesh==Mesh::TassetMountLow) return compiled_mesh::TassetMountLow();
  if(mesh==Mesh::TassetUpper) return compiled_mesh::TassetUpper();
  if(mesh==Mesh::TassetUpperLow) return compiled_mesh::TassetUpperLow();
  if(mesh==Mesh::TassetLower) return compiled_mesh::TassetLower();
  if(mesh==Mesh::TassetLowerLow) return compiled_mesh::TassetLowerLow();
  if(mesh==Mesh::GuardShoulderRight) return compiled_mesh::ShoulderRight();
  if(mesh==Mesh::GuardShoulderRightLow) return compiled_mesh::ShoulderRightLow();
  if(mesh==Mesh::GuardFauld) return compiled_mesh::Fauld();
  if(mesh==Mesh::GuardFauldLow) return compiled_mesh::FauldLow();
  if(mesh==Mesh::GuardCuirass) return compiled_mesh::Cuirass();
  if(mesh==Mesh::GuardCuirassLow) return compiled_mesh::CuirassLow();
  if(mesh==Mesh::GuardPlate || mesh==Mesh::GuardPlateLow) return GuardArmor(false,mesh==Mesh::GuardPlateLow);
  if(mesh>=Mesh::WeaponMace && mesh<=Mesh::WeaponCleaver) return Equipment(mesh);
  if (IsBodyMesh(mesh)) return CharacterBody(BodyMeshLevel(mesh),MeshBodyModel(mesh)).mesh;
  if (IsHandMesh(mesh)) return CharacterHand((unsigned(mesh)-unsigned(Mesh::Hand))/2,(unsigned(mesh)-unsigned(Mesh::Hand))%2!=0).mesh;
  if (mesh==Mesh::WatchBell) {
    // Run down the hollow inner wall, across the flared lip and back
    // over the waist, two raised mouldings and the suspension crown.
    return Lathe({{.32f,.02f,.02f},{.31f,.162f,.162f},{.27f,.199f,.199f},
      {-.15f,.255f,.255f},{-.33f,.335f,.335f},{-.445f,.455f,.455f},
      {-.474f,.495f,.495f},{-.453f,.518f,.518f},{-.419f,.514f,.514f},
      {-.405f,.493f,.493f},{-.345f,.421f,.421f},{-.259f,.366f,.366f},
      {-.239f,.37f,.37f},{-.215f,.36f,.36f},{-.209f,.343f,.343f},
      {-.12f,.31f,.31f},{.14f,.267f,.267f},{.15f,.28f,.28f},
      {.17f,.279f,.279f},{.18f,.26f,.26f},{.266f,.249f,.249f},
      {.321f,.212f,.212f},{.35f,.114f,.114f},{.385f,.071f,.071f},
      {.49f,.071f,.071f},{.5f,.004f,.004f}},36);
  }
  if (mesh==Mesh::TradingPlatform)return TradingPlatform();
  if (mesh==Mesh::StandingCollar)return StandingCollar();
  if (mesh==Mesh::CoatPanel) {
    Geometry g;
    constexpr unsigned rows=10,columns=8,stride=columns+1,sideVertices=(rows+1)*stride;
    for(unsigned side=0;side<2;++side) {
      for(unsigned row=0;row<=rows;++row) for(unsigned column=0;column<=columns;++column) {
        const float t=float(row)/rows,u=2.f*column/columns-1;
        // Pleats gather at the belt and relax toward a curved, turned hem.
        // Preserve the shared topology and two-sided normals at every LOD.
        const float pleat=(.025f+.035f*t)*std::cos(u*3*3.14159265f);
        const float hem=.025f*t*t*t*(1-u*u);
        const XMFLOAT3 p{u*(.36f+.14f*t),.5f-t+hem,.72f+.18f*(1-u*u)+pleat+.025f*t*t*t};
        const bool trim=column==0 || column==columns || row==rows;
        const float shade=1-.12f*t+.04f*std::cos(u*3*3.14159265f);
        g.vertices.push_back({p,{},trim?XMFLOAT4{.72f,.57f,.33f,1}:XMFLOAT4{shade,shade,shade,1}});
      }
      for(unsigned row=0;row<rows;++row) for(unsigned column=0;column<columns;++column) {
        const unsigned a=side*sideVertices+row*stride+column,b=a+1,c=b+stride,d=a+stride;
        if(side==0) {Triangle(g,a,b,c);Triangle(g,a,c,d);}
        else {Triangle(g,a,c,b);Triangle(g,a,d,c);}
      }
    }
    Normals(g);return g;
  }
  if(mesh==Mesh::Pauldron || mesh==Mesh::PauldronLow) {
    // Rolled lower edge, raised crown and elongated shoulder shell. Reuses
    // the same attachment transform and distant-detail policy as other armor.
    auto g=Lathe({{-.5f,.35f,.43f},{-.39f,.43f,.50f},{-.27f,.45f,.50f},
      {-.15f,.40f,.47f},{.10f,.37f,.43f},{.34f,.26f,.32f},{.5f,.035f,.05f}},
      mesh==Mesh::Pauldron?32:12);
    for(auto& v:g.vertices) {
      const float ridge=std::max(0.f,1-std::abs(v.position.x)/.10f);
      v.position.y+=.025f*ridge*std::max(0.f,v.position.y+.15f);
      if(v.position.y<-.27f) v.color={.81f,.76f,.64f,1};
    }
    Normals(g);return g;
  }
  if(mesh==Mesh::Helm || mesh==Mesh::HelmLow) {
    // Fitted bowl with rolled brow and a raised central ridge, replacing the
    // spherical cap. The distant variant retains the same silhouette.
    auto g=Lathe({{-.5f,.46f,.45f},{-.44f,.50f,.49f},{-.34f,.47f,.47f},
      {-.05f,.46f,.46f},{.22f,.37f,.39f},{.40f,.23f,.27f},{.5f,.035f,.045f}},
      mesh==Mesh::Helm?32:12);
    for(auto& v:g.vertices) {
      const float crown=std::max(0.f,1-std::abs(v.position.x)/.09f);
      v.position.y+=.035f*crown*std::max(0.f,v.position.y+.34f);
      if(v.position.y<-.34f) v.color={.77f,.73f,.62f,1};
    }
    Normals(g);return g;
  }
  if (mesh==Mesh::Cloak || mesh==Mesh::GuardCloak) {
    const bool guard=mesh==Mesh::GuardCloak;
    Geometry g=guard?compiled_mesh::WatchMantle():compiled_mesh::TravellerMantle();
    for(auto& v:g.vertices) {
      // The cut carries rest distances to the sides and the actual torn
      // hem. Pass the closer one in the unused alpha of the opaque wool.
      const float d=std::min(v.color.x,v.color.y),edge=v.color.z;
      const float t=-v.position.y/(guard?.88f:.82f);
      const float shade=1-.18f*t-.12f*edge;
      // Actors without the player's embroidery shader retain a dyed crest.
      if(guard) {
        const bool spine=edge<.055f && t>.22f && t<.66f;
        const bool arch=t>.24f && t<.59f && std::abs(edge-(.08f+(.59f-t)*.88f))<.045f;
        const bool crown=t>.20f && t<.25f && edge<.36f;
        v.color=(d<.031f || spine || arch || crown)?XMFLOAT4{.68f*shade,.49f*shade,.25f*shade,d}:
          XMFLOAT4{.31f*shade,.075f*shade,.045f*shade,d};
      } else {
        v.color=d<.001f?XMFLOAT4{.66f,.48f,.22f,d}:XMFLOAT4{.13f*shade,.28f*shade,.39f*shade,d};
      }
    }
    return g;
  }
  if (mesh==Mesh::Masonry) {
    Geometry g;
    const auto face=[&](std::vector<XMFLOAT3> points) {
      const auto a=XMLoadFloat3(&points[0]),b=XMLoadFloat3(&points[1]),c=XMLoadFloat3(&points[2]);
      if (XMVectorGetX(XMVector3Dot(XMVector3Cross(b-a,c-a),a+b+c))<0) std::reverse(points.begin(),points.end());
      const auto first=static_cast<unsigned>(g.vertices.size());
      for (auto p : points) g.vertices.push_back({p,{}});
      for (unsigned i=1;i+1<points.size();++i) Triangle(g,first,first+i,first+i+1);
    };
    const auto point=[](int axis,float fixed,float u,float v) {
      if (axis==0) return XMFLOAT3{fixed,u,v};
      if (axis==1) return XMFLOAT3{v,fixed,u};
      return XMFLOAT3{u,v,fixed};
    };
    for (int axis=0;axis<3;++axis) {
      for (float side : {-1.f,1.f})
        face({point(axis,side*.5f,-.4f,-.4f),point(axis,side*.5f,.4f,-.4f),
          point(axis,side*.5f,.4f,.4f),point(axis,side*.5f,-.4f,.4f)});
      for (float u : {-1.f,1.f}) for (float v : {-1.f,1.f})
        face({point(axis,-.4f,u*.5f,v*.4f),point(axis,-.4f,u*.4f,v*.5f),
          point(axis,.4f,u*.4f,v*.5f),point(axis,.4f,u*.5f,v*.4f)});
    }
    for (float x : {-1.f,1.f}) for (float y : {-1.f,1.f}) for (float z : {-1.f,1.f})
      face({{x*.5f,y*.4f,z*.4f},{x*.4f,y*.5f,z*.4f},{x*.4f,y*.4f,z*.5f}});
    Normals(g); return g;
  }
  if (mesh==Mesh::Barrel) return Lathe({{-.5f,.40f,.40f},{-.43f,.43f,.43f},{-.25f,.48f,.48f},
    {0,.50f,.50f},{.25f,.48f,.48f},{.43f,.43f,.43f},{.5f,.40f,.40f}},16);
  if (mesh==Mesh::Arch) {
    Geometry g;
    // Separate masonry wedges retain mortar gaps and crisp face normals.
    for (int stone=0;stone<12;++stone) {
      const float a=stone*pi/12+.012f,b=(stone+1)*pi/12-.012f;
      const auto p=[](float angle,float radius,float depth) {
        return XMFLOAT3{std::cos(angle)*radius,std::sin(angle)*radius,depth};
      };
      const auto ia=p(a,.36f,-.5f),ib=p(b,.36f,-.5f),oa=p(a,.5f,-.5f),ob=p(b,.5f,-.5f);
      const auto iA=p(a,.36f,.5f),iB=p(b,.36f,.5f),oA=p(a,.5f,.5f),oB=p(b,.5f,.5f);
      Quad(g,ia,ib,ob,oa); Quad(g,iA,oA,oB,iB);
      Quad(g,oa,ob,oB,oA); Quad(g,ia,iA,iB,ib);
      Quad(g,ia,oa,oA,iA); Quad(g,ib,iB,oB,ob);
    }
    Normals(g); return g;
  }
  if (mesh==Mesh::Canopy) {
    Geometry g;
    // A bowed sheet with stripes and a short valance, opaque both sides.
    const auto panel=[&](XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 d,float shade) {
      const auto start=g.vertices.size(); Quad(g,a,b,c,d); Quad(g,d,c,b,a);
      for (auto i=start;i<g.vertices.size();++i) g.vertices[i].color={shade,shade,shade,1};
    };
    for (int strip=0;strip<10;++strip) {
      const float left=-.5f+strip*.1f,right=left+.1f,shade=strip%2?.58f:1.f;
      for (int row=0;row<8;++row) {
        const float z=-.5f+row*.125f,next=z+.125f;
        const auto height=[](float depth) { return .10f*std::cos(depth*pi)-.12f*depth; };
        panel({left,height(z),z},{left,height(next),next},{right,height(next),next},{right,height(z),z},shade);
      }
      panel({left,.06f,-.5f},{left,-.09f,-.5f},{right,-.09f,-.5f},{right,.06f,-.5f},shade);
    }
    Normals(g); return g;
  }
  if (mesh==Mesh::Foliage) {
    Geometry g;
    // Folded, opaque leaves with separate back faces give the crown real gaps.
    // No alpha texture, transparency sorting or per-frame mesh generation.
    for (unsigned leaf=0;leaf<144;++leaf) {
      const float y=-.92f+1.84f*(leaf%108+.5f)/108,angle=leaf*2.399963f+Hash(int(leaf),5)*.3f;
      const float radial=std::sqrt(1-y*y),radius=(leaf<108?.30f:.18f)+Hash(int(leaf),9)*.08f;
      const XMFLOAT3 center{std::sin(angle)*radial*radius,y*radius,std::cos(angle)*radial*radius};
      const auto normal=XMVector3Normalize(XMVectorSet(std::sin(angle)*radial,y+.6f,std::cos(angle)*radial,0));
      const auto tangent=XMVector3Normalize(XMVector3Cross(normal,XMVectorSet(0,1,0,0)));
      const auto bitangent=XMVector3Cross(tangent,normal);
      const float roll=Hash(int(leaf),13)*6.2831853f;
      const auto right=tangent*std::cos(roll)+bitangent*std::sin(roll);
      const auto up=XMVector3Cross(right,normal);
      const float width=.035f+Hash(int(leaf),3)*.03f,length=.075f+Hash(7,int(leaf))*.045f;
      const auto c=XMLoadFloat3(&center);
      // Six tapered edge points give each leaf a fuller blade instead of a
      // four-corner diamond. The shallow ridge avoids a rigid paper-fold look.
      const float curl=(Hash(int(leaf),17)-.5f)*.012f;
      const XMVECTOR points[]={c-up*length,c-right*width-up*length*.38f,
        c-right*width*.78f+up*length*.40f,c+up*length+normal*curl,
        c+right*width*.78f+up*length*.40f,c+right*width-up*length*.38f,c+normal*.010f};
      const float shade=.76f+Hash(int(leaf),11)*.24f;
      const float age=Hash(int(leaf),23);
      for (unsigned side=0;side<2;++side) {
        const auto start=static_cast<unsigned>(g.vertices.size());
        unsigned pointIndex=0;
        for (const auto& point : points) {
          XMFLOAT3 p; XMStoreFloat3(&p,point);
          const float pigment=pointIndex==6?1.f:pointIndex==0?.84f:.92f;
          const float underside=(side?.91f:1.f)*pigment;
          g.vertices.push_back({p,{},{shade*(.88f+.12f*age)*underside,shade*underside,
            shade*(.74f+.14f*age)*(side?1.12f:1.f)*pigment,1}});
          ++pointIndex;
        }
        for (unsigned edge=0;edge<6;++edge)
          if (side==0) Triangle(g,start+edge,start+(edge+1)%6,start+6);
          else Triangle(g,start+(edge+1)%6,start+edge,start+6);
      }
    }
    Normals(g); return g;
  }
  if (mesh==Mesh::Grass) {
    Geometry g;
    for (unsigned blade=0;blade<12;++blade) {
      const float angle=blade*2.399963f,width=.022f+Hash(int(blade),1)*.018f,height=.22f+Hash(2,int(blade))*.23f;
      const float radius=.22f*std::sqrt(Hash(int(blade),6));
      const float x=std::sin(angle)*radius,z=std::cos(angle)*radius,dx=std::cos(angle)*width,dz=-std::sin(angle)*width;
      const XMFLOAT3 points[]={{x-dx,.005f,z-dz},{x+dx,.005f,z+dz},
        {x-dx*.6f,height*.58f,z-dz*.6f},{x+dx*.6f,height*.58f,z+dz*.6f},
        {x+std::sin(angle)*.10f,height,z+std::cos(angle)*.10f}};
      for (unsigned side=0;side<2;++side) {
        const auto start=static_cast<unsigned>(g.vertices.size());
        for (const auto& p : points) {
          const float shade=.6f+.4f*p.y/height; g.vertices.push_back({p,{},{shade,shade,shade,1}});
        }
        const unsigned faces[][3]={{0,2,1},{1,2,3},{2,4,3}};
        for (const auto& face : faces) Triangle(g,start+face[0],start+face[side?2:1],start+face[side?1:2]);
      }
    }
    Normals(g); return g;
  }
  if(mesh==Mesh::FaceBroadHead) return compiled_mesh::FaceBroadHead();
  if(mesh==Mesh::FaceBroadHeadMedium) return compiled_mesh::FaceBroadHeadMedium();
  if(mesh==Mesh::FaceBroadHeadFar) return compiled_mesh::FaceBroadHeadFar();
  if(mesh==Mesh::FaceBroadHair) return compiled_mesh::FaceBroadHair();
  if(mesh==Mesh::FaceBroadHairLow) return compiled_mesh::FaceBroadHairLow();
  if(mesh==Mesh::FaceLeanHead) return compiled_mesh::FaceLeanHead();
  if(mesh==Mesh::FaceLeanHeadMedium) return compiled_mesh::FaceLeanHeadMedium();
  if(mesh==Mesh::FaceLeanHeadFar) return compiled_mesh::FaceLeanHeadFar();
  if(mesh==Mesh::FaceLeanHair) return compiled_mesh::FaceLeanHair();
  if(mesh==Mesh::FaceLeanHairLow) return compiled_mesh::FaceLeanHairLow();
  if(mesh==Mesh::FaceYoungHead) return compiled_mesh::FaceYoungHead();
  if(mesh==Mesh::FaceYoungHeadMedium) return compiled_mesh::FaceYoungHeadMedium();
  if(mesh==Mesh::FaceYoungHeadFar) return compiled_mesh::FaceYoungHeadFar();
  if(mesh==Mesh::FaceYoungHair) return compiled_mesh::FaceYoungHair();
  if(mesh==Mesh::FaceYoungHairLow) return compiled_mesh::FaceYoungHairLow();
  if(mesh==Mesh::FaceMatureHead) return compiled_mesh::FaceMatureHead();
  if(mesh==Mesh::FaceMatureHeadMedium) return compiled_mesh::FaceMatureHeadMedium();
  if(mesh==Mesh::FaceMatureHeadFar) return compiled_mesh::FaceMatureHeadFar();
  if(mesh==Mesh::FaceMatureHair) return compiled_mesh::FaceMatureHair();
  if(mesh==Mesh::FaceMatureHairLow) return compiled_mesh::FaceMatureHairLow();
  if(mesh==Mesh::FaceElderHead) return compiled_mesh::FaceElderHead();
  if(mesh==Mesh::FaceElderHeadMedium) return compiled_mesh::FaceElderHeadMedium();
  if(mesh==Mesh::FaceElderHeadFar) return compiled_mesh::FaceElderHeadFar();
  if(mesh==Mesh::FaceElderHair) return compiled_mesh::FaceElderHair();
  if(mesh==Mesh::FaceElderHairLow) return compiled_mesh::FaceElderHairLow();
  if(mesh==Mesh::Eye) return compiled_mesh::PlayerEye();
  if(mesh==Mesh::EyeLow) return compiled_mesh::PlayerEyeLow();
  if(mesh==Mesh::Head)return creator::Geometry(0);
  if(mesh==Mesh::HeadMedium)return creator::Geometry(1);
  if(mesh==Mesh::HeadFar)return creator::Geometry(2);
  if(mesh==Mesh::Hair) return compiled_mesh::PlayerHair();
  if(mesh==Mesh::HairLow) return compiled_mesh::PlayerHairLow();
  if(IsSkinnedBoot(mesh)) {
    const unsigned index=unsigned(mesh)-unsigned(Mesh::BootMaleLeft);
    // Each calf is fitted independently; mirroring the left shell opens gaps
    // or intersects the retained asymmetric body, especially on the female rig.
    Geometry g;
    switch(index) {
      case 0:g=compiled_mesh::PlayerBootMaleFitted();break;
      case 1:g=compiled_mesh::PlayerBootMaleFittedLow();break;
      case 2:g=compiled_mesh::PlayerBootMaleFittedRight();break;
      case 3:g=compiled_mesh::PlayerBootMaleFittedRightLow();break;
      case 4:g=compiled_mesh::PlayerBootFemaleFitted();break;
      case 5:g=compiled_mesh::PlayerBootFemaleFittedLow();break;
      case 6:g=compiled_mesh::PlayerBootFemaleFittedRight();break;
      default:g=compiled_mesh::PlayerBootFemaleFittedRightLow();break;
    }
    // Only the close left female export in v30 was wound inside out.
    // Keep back-face culling and repair its normals and winding together.
    if(mesh==Mesh::BootFemaleLeft) {
      for(std::size_t i=0;i<g.indices.size();i+=3)std::swap(g.indices[i+1],g.indices[i+2]);
      for(auto& v:g.vertices)v.normal={-v.normal.x,-v.normal.y,-v.normal.z};
    }
    // The folded leather upper overlaps the fitted last. Keep it in the
    // existing boot draw and on the calf side of the ankle blend. The
    // left slim leg sits six millimetres farther forward in bind space.
    const bool low=index&1,petite=index>=4;
    auto gaiter=petite?(low?compiled_mesh::GaiterSlimLow():compiled_mesh::GaiterSlim()):
                       (low?compiled_mesh::GaiterLow():compiled_mesh::Gaiter());
    if(!(index&2)) {
      for(auto& v:gaiter.vertices) {
        v.position.x=-v.position.x;v.normal.x=-v.normal.x;
        if(petite)v.position.z+=.006f;
      }
      for(size_t i=0;i<gaiter.indices.size();i+=3)std::swap(gaiter.indices[i+1],gaiter.indices[i+2]);
    }
    AppendFitting(g,std::move(gaiter),Material::WornLeather);
    // The v30 last has a medial sweep in bind space. Centre the welt on
    // the same line as the heel and toe contacts before skinning. The
    // calf fit and all vertices shared with the shin stay untouched.
    const float sign=(index&2)?1.f:-1.f;
    const float slope=sign*(index>=4?.207f:.233f),bias=sign*(index>=4?.010f:.0116f);
    for(auto& v:g.vertices) {
      v.color.w=float(Material::WornLeather);
      auto& p=v.position;
      if(p.y>=.157f)continue;
      const float t=std::clamp((p.y-.088f)/.069f,0.f,1.f);
      const float fade=1-t*t*(3-2*t),shift=bias+slope*p.z;
      p.x+=fade*shift;
      // Inverse transpose of the varying shear, including the vamp.
      auto& n=v.normal;
      n.y+=n.x*shift*(6*t*(1-t)/.069f);
      n.z-=n.x*fade*slope;
      XMStoreFloat3(&n,XMVector3Normalize(XMLoadFloat3(&n)));
    }
    return g;
  }
  if(mesh==Mesh::PlayerBoot) return compiled_mesh::PlayerBoot();
  if(mesh==Mesh::PlayerBootLow) return compiled_mesh::PlayerBootLow();
  if(IsAnatomicalFoot(mesh)) {
    auto g=(mesh==Mesh::FootLeftLow || mesh==Mesh::FootRightLow)?compiled_mesh::PlayerFootLow():compiled_mesh::PlayerFoot();
    if(mesh==Mesh::FootRight || mesh==Mesh::FootRightLow) {
      for(auto& v:g.vertices){v.position.x=-v.position.x;v.normal.x=-v.normal.x;}
      for(std::size_t i=0;i<g.indices.size();i+=3)std::swap(g.indices[i+1],g.indices[i+2]);
    }
    return g;
  }
  if (mesh==Mesh::Boot || mesh==Mesh::BootLow) {
    auto g=Lathe({{-.5f,.37f,.44f},{-.38f,.44f,.49f},{-.18f,.43f,.47f},{.02f,.36f,.37f},
      {.19f,.28f,.24f},{.5f,.27f,.24f}},mesh==Mesh::Boot?24:12);
    // Flat sole and extended toe; the upper rows form an ankle instead of a ball.
    for (auto& v : g.vertices) v.position.z+=.12f*(.5f-v.position.y);
    Normals(g); return g;
  }
  if (mesh==Mesh::Sphere || mesh==Mesh::SphereLow) return Lathe(SphereProfile(),mesh==Mesh::Sphere?24:12);
  if (mesh==Mesh::Palm) return Lathe({{-.5f,.28f,.30f},{-.36f,.35f,.40f},{-.12f,.47f,.50f},
    {.20f,.50f,.43f},{.42f,.48f,.32f},{.5f,.40f,.23f}},12);
  if (mesh==Mesh::Finger) return Lathe({{-.5f,.35f,.33f},{-.35f,.50f,.47f},{.20f,.46f,.43f},
    {.40f,.42f,.40f},{.5f,.30f,.28f}},8);
  if (mesh==Mesh::Feature) return Lathe({{-.5f,.16f,.12f},{-.35f,.38f,.31f},{0,.5f,.5f},
    {.35f,.38f,.31f},{.5f,.16f,.12f}},12);
  if (mesh==Mesh::Rock) return Lathe(SphereProfile(),12,.24f,.05f);
  if (mesh==Mesh::Trunk) return Lathe({{-.5f,.5f,.5f},{-.4f,.38f,.39f},{0,.25f,.28f},{.4f,.19f,.22f},{.5f,.12f,.14f}},10,.12f,.14f);
  if (mesh==Mesh::Torso || mesh==Mesh::TorsoLow) return Lathe({{-.5f,.39f,.4f},{-.38f,.37f,.38f},{-.26f,.35f,.36f},
    {-.13f,.36f,.38f},{-.05f,.37f,.4f},{.08f,.45f,.44f},{.22f,.5f,.46f},
    {.34f,.47f,.4f},{.43f,.35f,.32f},{.5f,.22f,.25f}},mesh==Mesh::Torso?24:12);
  if (mesh==Mesh::Limb || mesh==Mesh::LimbLow) return Lathe({{-.5f,.24f,.24f},{-.40f,.36f,.36f},{-.25f,.38f,.39f},{-.1f,.4f,.4f},
    {.08f,.44f,.45f},{.25f,.46f,.46f},{.42f,.42f,.42f},{.5f,.25f,.25f}},mesh==Mesh::Limb?20:10);
  if (mesh==Mesh::Blade) return compiled_mesh::Blade();
  if (mesh==Mesh::Crystal) return Lathe({{-.5f,.07f,.06f},{-.25f,.4f,.35f},{.28f,.3f,.29f},{.5f,.04f,.03f}},6,.12f);
  Geometry g;
  if (mesh==Mesh::Box) {
    Quad(g,{-.5f,-.5f,-.5f},{-.5f,.5f,-.5f},{.5f,.5f,-.5f},{.5f,-.5f,-.5f});
    Quad(g,{.5f,-.5f,.5f},{.5f,.5f,.5f},{-.5f,.5f,.5f},{-.5f,-.5f,.5f});
    Quad(g,{-.5f,-.5f,.5f},{-.5f,.5f,.5f},{-.5f,.5f,-.5f},{-.5f,-.5f,-.5f});
    Quad(g,{.5f,-.5f,-.5f},{.5f,.5f,-.5f},{.5f,.5f,.5f},{.5f,-.5f,.5f});
    Quad(g,{-.5f,.5f,-.5f},{-.5f,.5f,.5f},{.5f,.5f,.5f},{.5f,.5f,-.5f});
    Quad(g,{-.5f,-.5f,.5f},{-.5f,-.5f,-.5f},{.5f,-.5f,-.5f},{.5f,-.5f,.5f});
  } else if (mesh==Mesh::Roof) {
    Quad(g,{-.5f,-.5f,-.5f},{-.5f,-.5f,.5f},{0,.5f,.5f},{0,.5f,-.5f});
    Quad(g,{0,.5f,-.5f},{0,.5f,.5f},{.5f,-.5f,.5f},{.5f,-.5f,-.5f});
    g.vertices.insert(g.vertices.end(),{{{-.5f,-.5f,-.5f},{}},{{0,.5f,-.5f},{}},{{.5f,-.5f,-.5f},{}},
      {{.5f,-.5f,.5f},{}},{{0,.5f,.5f},{}},{{-.5f,-.5f,.5f},{}}});
    Triangle(g,8,9,10); Triangle(g,11,12,13);
  } else if (mesh==Mesh::Ridge) {
    constexpr unsigned segments=32,rings=8;
    g.vertices.push_back({{0,RidgeHeight(0,0),0},{}});
    for(unsigned ring=1;ring<=rings;++ring) for(unsigned i=0;i<segments;++i) {
      const float a=i*2*pi/segments,r=float(ring)/rings,x=std::sin(a)*r,z=std::cos(a)*r;
      g.vertices.push_back({{x,RidgeHeight(x,z),z},{}});
    }
    for(unsigned i=0;i<segments;++i) Triangle(g,0,1+i,1+(i+1)%segments);
    for(unsigned ring=1;ring<rings;++ring) for(unsigned i=0;i<segments;++i) {
      const auto a=1+(ring-1)*segments+i,b=1+(ring-1)*segments+(i+1)%segments;
      Triangle(g,a,a+segments,b);Triangle(g,b,a+segments,b+segments);
    }
    // A tapered underside replaces the former square cliff/platform silhouette.
    const auto skirt=unsigned(g.vertices.size());
    for(unsigned i=0;i<segments;++i) g.vertices.push_back(g.vertices[1+(rings-1)*segments+i]);
    const auto bottom=unsigned(g.vertices.size());g.vertices.push_back({{0,-.7f,0},{}});
    for(unsigned i=0;i<segments;++i) Triangle(g,bottom,skirt+(i+1)%segments,skirt+i);
  } else if (mesh==Mesh::Terrain || mesh==Mesh::Cliff) {
    using namespace rpg::terrain;
    if(mesh==Mesh::Terrain) {
      for(int z=0;z<rows;++z) for(int x=0;x<columns;++x)
        g.vertices.push_back({{left+x*cell,Heights()[z*columns+x],front+z*cell},{}});
      for(int z=0;z<rows-1;++z) for(int x=0;x<columns-1;++x) {
        const unsigned i=z*columns+x;Triangle(g,i,i+columns,i+1);Triangle(g,i+1,i+columns,i+columns+1);
      }
    } else {
      std::vector<XMFLOAT3> rim;
      for(int x=0;x<columns;++x)rim.push_back({left+x*cell,Height(left+x*cell,front),front});
      for(int z=1;z<rows;++z)rim.push_back({-left,Height(-left,front+z*cell),front+z*cell});
      for(int x=columns-2;x>=0;--x)rim.push_back({left+x*cell,Height(left+x*cell,-front),-front});
      for(int z=rows-2;z>0;--z)rim.push_back({left,Height(left,front+z*cell),front+z*cell});
      for(auto p:rim)g.vertices.push_back({p,{}});
      for(auto p:rim)g.vertices.push_back({{p.x,-8,p.z},{},{.65f,.65f,.65f,1}});
      const auto count=unsigned(rim.size());
      for(unsigned i=0;i<count;++i) {const auto j=(i+1)%count;Triangle(g,i,j,i+count);Triangle(g,j,j+count,i+count);}
    }
  }
  Normals(g); return g;
}

std::vector<std::uint8_t> BuildMaterialLayer(Material material,unsigned size) {
  if(material==Material::Bark)return CanopyLayer(size);
  std::vector<std::uint8_t> pixels(static_cast<std::size_t>(size)*size*4);
  std::vector<float> heights(static_cast<std::size_t>(size)*size);
  // Periodic lattice noise keeps height and color continuous across wrap seams.
  const auto noise=[](float u,float v,int period) {
    const float x=u*period,y=v*period;
    const int ix=int(std::floor(x)),iy=int(std::floor(y));
    const auto wrap=[&](int value) { return (value%period+period)%period; };
    const float a=x-std::floor(x),b=y-std::floor(y),sx=a*a*(3-2*a),sy=b*b*(3-2*b);
    const float low=Hash(wrap(ix),wrap(iy))*(1-sx)+Hash(wrap(ix+1),wrap(iy))*sx;
    const float high=Hash(wrap(ix),wrap(iy+1))*(1-sx)+Hash(wrap(ix+1),wrap(iy+1))*sx;
    return low*(1-sy)+high*sy;
  };
  const auto smooth=[](float value) { value=std::clamp(value,0.f,1.f); return value*value*(3-2*value); };
  for (unsigned y=0;y<size;++y) for (unsigned x=0;x<size;++x) {
    const float u=float(x)/size,v=float(y)/size;
    const float broad=noise(u,v,4),fine=noise(u,v,24);
    float value=.86f+.12f*broad,height=0,roughness=.8f;
    switch (material) {
    case Material::Wood: {
      // Warp fine grain with periodic, elongated growth variation. Keep the
      // relief shallow so timber reads as wood rather than corrugated metal.
      const float grain=.5f+.5f*std::sin(2*pi*(u*18+.75f*noise(u*3,v,4)+.15f*noise(u,v,8)));
      const float plank=u*4-std::floor(u*4);
      const float edge=smooth(std::min(plank,1-plank)/.055f);
      const float growth=noise(u,v,8);
      value=(.72f+.10f*grain+.12f*broad)*(.72f+.28f*edge);
      height=.0025f*grain+.009f*edge+.002f*growth; roughness=.76f+.16f*growth; break;
    }
    case Material::Stone: {
      // Mineral strata and small pits, periodic in both axes for triplanar wraps.
      const float strata=.5f+.5f*std::sin(2*pi*(v*5+.35f*noise(u,v,4)));
      const float pit=smooth((fine-.63f)*7);
      value=.65f+.22f*broad+.08f*fine+.045f*strata-.09f*pit;
      height=.022f*broad+.004f*strata-.007f*pit;
      roughness=.78f+.18f*fine; break;
    }
    case Material::Ground: {
      // Packed soil grains and shallow gravel, baked into the existing mip chain.
      const float grain=noise(u,v,48),gravel=smooth((noise(u,v,16)-.56f)*6);
      value=.72f+.16f*noise(u,v,10)+.08f*fine+.06f*grain+.06f*gravel;
      height=.005f*noise(u,v,16)+.002f*grain+.006f*gravel;
      roughness=.86f+.10f*fine-.07f*gravel; break;
    }
    case Material::WornCloth: case Material::Cloth: {
      // Uneven warp/weft and diagonal twill; periodic and mip-filtered by the
      // existing material array. No extra samples or resident texture layers.
      const float warp=std::sin(u*2*pi*24),weft=std::sin(v*2*pi*24);
      const float weave=warp*weft,twill=std::sin(2*pi*(u*12-v*12));
      const float fold=std::sin(2*pi*(u*3+.18f*noise(u,v,4)));
      value=.86f+.035f*weave+.018f*twill+.035f*fold+.065f*broad+.015f*fine;
      height=.0006f*weave+.0003f*twill+.0015f*fold;
      if(material==Material::WornCloth) {
        // Garment folds belong to the tailored mesh. At twelve repeats per
        // metre the old height field made millimetre thread look corrugated.
        value=.89f+.012f*weave+.007f*twill+.035f*broad+.009f*fine;
        height=.00006f*weave+.00003f*twill;
      }
      roughness=.86f+.08f*broad+.035f*(.5f+.5f*weave); break;
    }
    case Material::Roof: {
      const float row=std::floor(v*6),ty=v*6-row;
      const float tx=u*4+row*.5f-std::floor(u*4+row*.5f);
      const float edge=smooth(std::min(tx,1-tx)/.09f)*smooth(ty/.12f);
      const int column=int(std::floor(u*4+row*.5f));
      const float tileShade=Hash(column%4,int(row));
      value=(.56f+edge*(.26f+.10f*ty)+.04f*fine)*(.84f+.20f*tileShade);
      height=.032f*edge+.012f*ty; roughness=.72f+.16f*fine; break;
    }
    case Material::Plaster:
      value=.87f+.10f*broad+.03f*fine; height=.004f*fine; roughness=.94f; break;
    case Material::WornMetal: case Material::Metal: {
      const float scratch=noise(u,v*4,32);
      const float tarnish=smooth((noise(u,v,8)-.45f)*3);
      const float brushed=.5f+.5f*std::sin(2*pi*(u*48+.12f*noise(u,v,8)));
      const float pits=smooth((.24f-noise(u,v,32))*6);
      value=.84f+.10f*broad+.035f*scratch+.015f*brushed-.06f*tarnish-.025f*pits;
      height=.0003f*scratch+.00018f*brushed-.0006f*pits;
      roughness=.27f+.15f*broad+.08f*scratch+.12f*tarnish+.06f*pits; break;
    }
    case Material::Hair: {
      // Swept strands, not the cloth weave previously used by the hair cap.
      const float strand=.5f+.5f*std::sin(2*pi*(u*45+.25f*std::sin(v*2*pi)));
      value=.80f+.09f*broad+.055f*strand;
      height=.00022f*strand;roughness=.69f+.12f*broad;break;
    }
    case Material::WornLeather: case Material::Leather: {
      // Broad irregular grain and shallow creases, rather than woven cloth.
      const float grain=noise(u,v,40),creases=smooth((.32f-noise(u,v,12))*5);
      const float wear=smooth((noise(u,v,8)-.52f)*3)*(1-creases);
      value=.78f+.13f*broad+.07f*grain-.055f*creases+.025f*wear;
      height=.0008f*grain-.0014f*creases;
      roughness=.57f+.17f*broad+.08f*creases-.14f*wear;break;
    }
    case Material::ForgedSteel: case Material::RivetedMail: {
      const float hammer=noise(u,v,10),fineHammer=noise(u,v,42);
      const float abrasion=std::pow(.5f+.5f*std::sin(2*pi*(u*43+.045f*noise(u,v,8))),14.f);
      const float oxidation=smooth((noise(u,v,8)-.57f)*5);
      value=.84f+.11f*hammer+.04f*fineHammer-.12f*oxidation+.025f*abrasion;
      height=.00022f*hammer+.00004f*fineHammer-.000035f*abrasion;
      // Polished working steel and oxidized recesses should reflect differently;
      // uniformly rough grey metal made the forged equipment read as plastic.
      roughness=.38f+.16f*hammer+.24f*oxidation-.045f*abrasion;
      if(material==Material::RivetedMail){value*=.9f;roughness+=.09f;}
      break;
    }
    case Material::SaddleLeather: {
      const float grain=noise(u,v,36),pore=smooth((.28f-grain)*8);
      const float crease=smooth((.30f-noise(u,v,7))*7);
      value=.79f+.13f*broad+.07f*grain-.09f*crease;
      height=.00016f*grain-.00012f*pore-.0003f*crease;
      roughness=.60f+.15f*broad+.10f*crease;break;
    }
    case Material::ArmingCloth: {
      const float twill=std::sin(2*pi*(u*22-v*22));
      const float weave=std::sin(2*pi*u*44)*std::sin(2*pi*v*44);
      value=.83f+.10f*broad+.025f*fine+.025f*twill+.016f*weave;
      height=.000025f*twill+.000018f*weave;
      roughness=.88f+.08f*broad;break;
    }
    case Material::Skin:
      // Low-contrast pores avoid the plastic uniform sheen without baking
      // lighting into skin or changing the selected complexion.
      value=.96f+.025f*broad+.015f*fine;
      height=.00015f*fine;roughness=.61f+.09f*broad+.025f*fine;break;
    case Material::Leaves: {
      // Fine cuticle grain and wax variation remain in the existing mipmapped
      // layer; avoid a repeated painted vein that would cross leaf boundaries.
      const float grain=noise(u,v,32);
      value=.88f+.09f*broad+.03f*grain;
      height=.00025f*grain;
      roughness=.65f+.18f*broad+.06f*fine;break;
    }
    case Material::Plain: case Material::Glow: value=1; break;
    default: break;
    }
    if(material==Material::WornMetal) {value*=.91f+.09f*broad;roughness=std::min(.92f,roughness+.22f);}
    if(material==Material::WornLeather) {value*=.94f+.06f*fine;roughness=std::max(.72f,roughness);}
    if(material==Material::WornCloth) {value*=.95f+.05f*broad;roughness=std::max(.92f,roughness);}
    const auto i=(static_cast<std::size_t>(y)*size+x)*4;
    pixels[i]=static_cast<std::uint8_t>(std::clamp(value,0.f,1.f)*255);
    pixels[i+3]=static_cast<std::uint8_t>(roughness*255);
    heights[static_cast<std::size_t>(y)*size+x]=height;
  }
  for (unsigned y=0;y<size;++y) for (unsigned x=0;x<size;++x) {
    const float du=(heights[static_cast<std::size_t>(y)*size+(x+1)%size]-
      heights[static_cast<std::size_t>(y)*size+(x+size-1)%size])*size*.5f;
    const float dv=(heights[static_cast<std::size_t>((y+1)%size)*size+x]-
      heights[static_cast<std::size_t>((y+size-1)%size)*size+x])*size*.5f;
    const auto encode=[](float slope) { return static_cast<std::uint8_t>(std::lround(std::clamp(128.f+slope*32.f,0.f,255.f))); };
    const auto i=(static_cast<std::size_t>(y)*size+x)*4;
    pixels[i+1]=encode(du); pixels[i+2]=encode(dv);
  }
  return pixels;
}
}
