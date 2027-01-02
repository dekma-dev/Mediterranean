#pragma once
#include "engine/Geometry.h"
#include "engine/SkinBlend.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace authored::wolf {
namespace mouth {
using DirectX::XMFLOAT3;
using DirectX::XMFLOAT4;
using visual::SkinInfluence;
using visual::Vertex;

// The Frostfang lip piping rises towards the nose. Cut in the bind
// frame, before the renderer packs the three independent body LODs.
inline constexpr float lipSlope=.098f;
inline float Lip(float z) {return .841f+lipSlope*std::max(0.f,z-.842f);}
inline float Ramp(float a,float b,float x) {
 const float t=std::clamp((x-a)/(b-a),0.f,1.f);
 return t*t*(3-2*t);
}
inline SkinInfluence Hinge(bool lower,float z) {
 const float w=lower?Ramp(.716f,.748f,z):0.f;
 return {{5,6,0,0},{1-w,w,0,0}};
}
// Roll the chin below the incisor line. Displacement vanishes on
// the lip so the two halves still close on the same contour.
inline XMFLOAT3 Chin(XMFLOAT3 p) {
 const float d=std::max(0.f,Lip(p.z)-p.y);
 const float width=1-Ramp(.010f,.099f,std::abs(p.x));
 const float forward=.010f*width*Ramp(.828f,.925f,p.z)*(1-std::exp(-d/.011f));
 const float depth=(.009f*Ramp(.803f,.865f,p.z)+.005f*Ramp(.824f,.947f,p.z))*
                   (.62f+.38f*width)*(1-std::exp(-d/.0095f));
 return {p.x,p.y-depth,p.z+forward};
}
inline void RoundChin(Vertex& v) {
 using namespace DirectX;
 const auto p=v.position;
 if(p.z<=.803f || p.y>Lip(p.z)+1.e-6f)return;
 // One-sided surface derivative below the split, including its rim.
 const auto q=Chin(p);
 const auto tangent=[&](XMFLOAT3 other){
   const auto u=Chin(other);
   return XMLoadFloat3(&u)-XMLoadFloat3(&q);
 };
 const auto x=tangent({p.x+.0001f,p.y,p.z});
 const auto y=-tangent({p.x,p.y-.0001f,p.z});
 const auto z=tangent({p.x,p.y,p.z+.0001f});
 const auto n=v.normal;
 XMStoreFloat3(&v.normal,XMVector3Normalize(XMVector3Cross(y,z)*n.x+
   XMVector3Cross(z,x)*n.y+XMVector3Cross(x,y)*n.z));
 if(p.y<Lip(p.z)-1.e-6f)v.position=q;
}
// Keep the split itself planar so neighbours still share identical
// intersection points. Bend the completed lips, gum and skin together.
// The corner recedes into the cheek, then the lip sags over the canine.
inline float LipFold(XMFLOAT3 p) {
 const float t=(p.y-Lip(p.z))/.059f;
 const float corner=Ramp(.716f,.751f,p.z)*(1-Ramp(.751f,.838f,p.z));
 const float flews=Ramp(.754f,.834f,p.z)*(1-Ramp(.834f,.92f,p.z));
 const float pad=Ramp(.886f,.947f,p.z)*(1-Ramp(.947f,.986f,p.z));
 return (.004f*corner-.011f*flews-.002f*pad)*std::exp(-t*t);
}
inline void Fold(Vertex& v) {
 const auto p=v.position;
 if(p.z<=.716f || p.z>=.986f || p.y<.66f || p.y>1.02f)return;
 const float h=LipFold(p),e=.0001f;
 const auto n=v.normal;
 const float dz=(LipFold({p.x,p.y,p.z+e})-h)/e;
 const float dy=(LipFold({p.x,p.y+e,p.z})-h)/e;
 // Inverse transpose for y' = y + h(y,z).
 const float y=n.y/(1+dy);
 using namespace DirectX;
 XMStoreFloat3(&v.normal,XMVector3Normalize(XMVectorSet(n.x,y,n.z-y*dz,0)));
 v.position.y+=h;
}
inline void ChinCoat(visual::Geometry& mesh,unsigned lod) {
 const unsigned stride=lod?6:8;
 auto solid=mesh.vertices.size();
 // Move each strip as a unit to preserve the guide width and length.
 for(auto end=mesh.vertices.size();end>=stride;end-=stride) {
   auto* guide=mesh.vertices.data()+end-stride;
   if(guide[0].color.w!=float(visual::Material::Fur))break;
   const auto a=guide[0].position,b=guide[1].position;
   solid=end-stride;
   if(a.z<.70f || a.y>1.04f)continue;
   const XMFLOAT3 root{.5f*(a.x+b.x),.5f*(a.y+b.y),.5f*(a.z+b.z)};
   auto q=Chin(root);
   q.y+=LipFold(q);
   for(unsigned k=0;k<stride;++k) {
     guide[k].position.y+=q.y-root.y;
     guide[k].position.z+=q.z-root.z;
   }
 }
 for(std::size_t i=0;i<solid;++i)Fold(mesh.vertices[i]);
}
struct Cavity {
 visual::Geometry& mesh;
 std::vector<SkinInfluence>& skin;
 unsigned Add(Vertex v,SkinInfluence w) {
   const auto id=unsigned(mesh.vertices.size());
   mesh.vertices.push_back(v);
   skin.push_back(w);
   return id;
 }
 void Face(unsigned a,unsigned b,unsigned c) {
   if(a!=b && b!=c && c!=a)mesh.indices.insert(mesh.indices.end(),{a,b,c});
 }
 // The oral side of each lip rolls inwards to the gum, then meets
 // the palate or floor at the hinge. Share the exact cut positions
 // and weights with the coat but give the fold its own hard normal.
 void Line(unsigned a,unsigned b,unsigned root,bool lower) {
   using namespace DirectX;
   const float sign=lower?1.f:-1.f;
   const auto rim=[&](unsigned id,unsigned row){
     auto p=mesh.vertices[id].position;
     auto w=skin[id];
     const float t=Ramp(.716f,.765f,p.z);
     // Roll the dark vermilion edge into the softer gingiva. Both
     // surfaces recede into their own jaw so the lips can still seal.
     if(row) {
       p.x*=row==1?.948f:row==2?.823f:.58f;
       p.y-=sign*t*(row==1?.0017f:row==2?.0085f:.006f);
       p.z=.716f+(p.z-.716f)*(row==1?.982f:row==2?.94f:.872f);
       w=Hinge(lower,p.z);
     }
     const XMFLOAT4 color=row==0?XMFLOAT4{.043f,.026f,.022f,0}:
                          row==1?XMFLOAT4{.103f,.041f,.037f,0}:
                          row==2?XMFLOAT4{.241f,.079f,.063f,0}:
                          lower?XMFLOAT4{.356f,.134f,.12f,0}:XMFLOAT4{.152f,.052f,.046f,0};
     const float slope=row==1?.56f:row==2?.12f:row==3?-.18f:0.f;
     XMFLOAT3 n;
     XMStoreFloat3(&n,XMVector3Normalize(XMVectorSet(slope*p.x*16,sign,slope*t*t,0)));
     return Add({p,n,color},w);
   };
   const auto p=mesh.vertices[a].position,q=mesh.vertices[b].position;
   const bool up=(p.z-.716f)*q.x-p.x*(q.z-.716f)>0.f;
   if(up!=lower)std::swap(a,b);
   auto u=rim(a,0),v=rim(b,0);
   for(unsigned row=1;row<=3;++row) {
     const auto m=rim(a,row),n=rim(b,row);
     Face(u,v,m); Face(m,v,n);
     u=m;v=n;
   }
   Face(u,v,root);
 }
 // The two sides of an original edge compute the intersection in
 // identical order, including across material and UV boundaries.
 Vertex Split(unsigned i,unsigned j) const {
   using namespace DirectX;
   if(mesh.vertices[i].position.y>mesh.vertices[j].position.y)std::swap(i,j);
   const auto& a=mesh.vertices[i];const auto& b=mesh.vertices[j];
   const float x=a.position.y-Lip(a.position.z),y=b.position.y-Lip(b.position.z);
   float f=x/(x-y);
   // Resolve the break in slope of the lip near the canine.
   const float z=a.position.z+f*(b.position.z-a.position.z);
   const float slope=z>.842f?lipSlope:0.f;
   f=std::clamp((.841f+slope*(a.position.z-.842f)-a.position.y)/
       ((b.position.y-a.position.y)-slope*(b.position.z-a.position.z)),0.f,1.f);
   Vertex out;
   XMStoreFloat3(&out.position,XMVectorLerp(XMLoadFloat3(&a.position),XMLoadFloat3(&b.position),f));
   XMStoreFloat3(&out.normal,XMVector3Normalize(XMVectorLerp(XMLoadFloat3(&a.normal),XMLoadFloat3(&b.normal),f)));
   out.color={.046f,.024f,.016f,a.color.w};
   return out;
 }
 void Open() {
   unsigned root[2]{};
   for(unsigned k=0;k<2;++k)
     root[k]=Add({{0,.841f,.716f},{0,k?1.f:-1.f,0},{.045f,.008f,.009f,0}},Hinge(false,.716f));
   std::vector<std::uint32_t> original;
   original.swap(mesh.indices);
   mesh.indices.reserve(original.size()+4096);
   for(std::size_t i=0;i<original.size();i+=3) {
     const auto* ids=original.data()+i;
     const auto emit=[&](){Face(ids[0],ids[1],ids[2]);};
     const auto& v=mesh.vertices;
     if(std::max({v[ids[0]].position.z,v[ids[1]].position.z,v[ids[2]].position.z})<=.716f) {
       emit();continue;
     }
     bool down[3]{};
     for(unsigned j=0;j<3;++j) {
       const auto p=v[ids[j]].position;
       down[j]=p.y<Lip(p.z);
     }
     if(down[0]==down[1] && down[0]==down[2]) {emit();continue;}
     const unsigned j=down[0]==down[1]?2:down[0]==down[2]?1:0;
     const unsigned a=ids[j],b=ids[(j+1)%3],c=ids[(j+2)%3];
     const auto e=Split(a,b),f=Split(a,c);
     if(std::max(e.position.z,f.position.z)<=.716f) {emit();continue;}
     for(unsigned side=0;side<2;++side) {
       const bool lower=side!=0;
       // Finish the slit on a shared, uncut cheek vertex. Stopping
       // halfway across the neighbouring triangle would leave a T-junction.
       const auto u=e.position.z<=.716f?b:Add(e,Hinge(lower,e.position.z));
       const auto w=f.position.z<=.716f?c:Add(f,Hinge(lower,f.position.z));
       if(lower==down[j])Face(a,u,w);
       else {Face(u,b,c);Face(u,c,w);}
       Line(u,w,root[side],lower);
     }
   }
 }
 // Elliptical enamel sections swept along a recurved crown. The upper
 // canine seats behind its lower partner and inside the closed jowl.
 void Tooth(bool lower,float x,float z,float width,float length,float sweep,unsigned sides,unsigned rows) {
   using namespace DirectX;
   const float direction=lower?1.f:-1.f;
   const auto w=Hinge(lower,z);
   const float y=Lip(z)-direction*.006f;
   const auto start=unsigned(mesh.vertices.size());
   for(unsigned row=0;row<rows;++row) {
     const float t=float(row)/float(rows);
     const float r=width*(1-t*t*.70f-.30f*t);
     const float shade=.74f+.24f*t;
     for(unsigned i=0;i<sides;++i) {
       const float a=XM_2PI*float(i)/float(sides);
       const float u=std::cos(a),v=std::sin(a);
       const XMFLOAT3 p{x+u*r,y+direction*t*length,z+v*r*1.26f-sweep*t*t};
       XMFLOAT3 normal;
       XMStoreFloat3(&normal,XMVector3Normalize(XMVectorSet(u,
           direction*((.30f+1.40f*t)*width+1.59f*sweep*t*v)/length,v*.794f,0)));
       Add({p,normal,{shade,.865f*shade,.641f*shade,0}},w);
     }
   }
   const unsigned tip=Add({{x,y+direction*length,z-sweep},{0,direction,0},{.89f,.793f,.60f,0}},w);
   const auto face=[&](unsigned a,unsigned b,unsigned c){if(lower)Face(a,b,c);else Face(a,c,b);};
   for(unsigned row=0;row<rows;++row)for(unsigned i=0;i<sides;++i) {
     const auto a=start+row*sides+i,b=start+row*sides+(i+1)%sides;
     if(row+1==rows)face(a,tip,b);
     else {face(a,a+sides,b);face(b,a+sides,b+sides);}
   }
 }
};
}
inline void FitMouth(visual::Geometry& mesh,std::vector<visual::SkinInfluence>& weights,bool overlay,unsigned lod) {
 using namespace mouth;
 if(mesh.vertices.empty() || mesh.vertices.size()!=weights.size())return;
 for(std::size_t i=0;i<mesh.vertices.size();++i) {
   const auto& v=mesh.vertices[i];
   const auto p=v.position;
   if(p.z<=.625f || p.y<.665f || p.y>1.01f)continue;
   const float region=Ramp(.625f,.704f,p.z)*Ramp(.665f,.776f,p.y)*(1-Ramp(.956f,1.01f,p.y));
   // Retain complete whiskers and the dark upper lip on the skull.
   // MapLocks propagates the first root to the rest of each hair.
   const bool jaw=(!overlay || v.color.w==float(visual::Material::Fur)) && p.y<Lip(p.z);
   const auto hinge=Hinge(jaw,p.z);
   weights[i]=region>=1?hinge:visual::MixSkin(weights[i],hinge,region);
 }
 if(overlay){ChinCoat(mesh,lod);return;}
 Cavity mouthMesh{mesh,weights};
 mouthMesh.Open();
 for(std::size_t i=0;i<mesh.vertices.size();++i) {
   auto& v=mesh.vertices[i];
   if(v.position.z>.803f && v.color.w!=0.f && weights[i].bones[1]==6 && weights[i].weights.y>.99f)
     RoundChin(v);
 }
 for(float side:{-1.f,1.f}) {
   mouthMesh.Tooth(false,side*.034f,.867f,.0084f,.031f,.010f,lod?6:10,lod?3:6);
   mouthMesh.Tooth(true,side*.029f,.9f,.0064f,.026f,.008f,lod?6:10,lod?3:5);
   if(lod==0) {
     for(int i=0;i<3;++i) {
       mouthMesh.Tooth(false,side*.041f,.834f-.019f*i,.0067f,.017f,.004f,7,3);
       mouthMesh.Tooth(true,side*.035f,.845f-.019f*i,.006f,.015f,.003f,7,3);
       mouthMesh.Tooth(false,side*(.004f+.008f*i),.912f-.0035f*i,.0039f,.013f,.002f,6,3);
       mouthMesh.Tooth(true,side*(.004f+.008f*i),.924f-.0035f*i,.0038f,.015f,.002f,6,3);
     }
   }
 }
 for(auto& v:mesh.vertices)Fold(v);
}
}
