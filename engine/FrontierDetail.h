#pragma once
#include "engine/AtlasArt.h"
#include "engine/SkinBlend.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Construct the close surface once, in bind space. The control vertices
// stay first so the same stream and palette can cast cheaper shadows.
namespace atlas::detail {
using Skin=visual::SkinInfluence;
using Point=DirectX::XMFLOAT3;
inline Point Diff(Point a,Point b) {return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Point Offset(Point p,Point d,float t) {return {p.x+t*d.x,p.y+t*d.y,p.z+t*d.z};}
inline float Dot(Point a,Point b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Point Unit(Point p,Point fallback) {
  float q=Dot(p,p);
  return q>1.e-12f?Offset({},p,1/std::sqrt(q)):fallback;
}

// A tangent-plane displacement that is small relative to an edge can
// still turn a narrow filigree triangle inside out. Bound the projected
// area lost by each of the four children. With unsigned terms the bound
// stays valid if a neighbour later pulls a shared midpoint closer in.
inline void ProtectRelief(const Point corners[3],Point* const mids[3]) {
  const auto cross=[](Point a,Point b) {
    return Point{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
  };
  Point edge[3],base[3],lift[3];
  for(unsigned i=0;i<3;++i) {
    edge[i]=Diff(corners[(i+1)%3],corners[i]);
    base[i]=Offset(corners[i],edge[i],.5f);
    lift[i]=Diff(*mids[i],base[i]);
  }
  const auto face=cross(edge[0],edge[1]);
  const auto area=[&](Point a,Point b){return std::abs(Dot(face,cross(a,b)));};
  float centre=0,corner=0;
  for(unsigned i=0;i<3;++i) {
    const auto j=(i+1)%3;
    const float pair=area(lift[i],lift[j]);
    centre+=.5f*area(lift[i],edge[i])+pair;
    corner=std::max(corner,.5f*(area(lift[i],edge[j])+area(lift[j],edge[i]))+pair);
  }
  // Each unperturbed child starts with a quarter of the parent area.
  const float limit=.20f*Dot(face,face),loss=std::max(centre,corner);
  if(loss>limit)for(unsigned i=0;i<3;++i)*mids[i]=Offset(base[i],lift[i],limit/loss);
}

inline void Forge(visual::BodyGeometry& body) {
  auto& vertices=body.mesh.vertices;auto& weights=body.influences;
  auto& indices=body.mesh.indices;
  std::vector<std::uint32_t> out;out.reserve(indices.size()*4);
  // One compact entry per edge, in first-use order. Open seams can push
  // the actual count past indices.size()/2. Count before growing either
  // vertex stream so a few boundary edges cannot force a second copy.
  struct Edge {unsigned a,b,next;};
  const unsigned base=unsigned(vertices.size());
  std::vector<Edge> edges;
  edges.reserve(indices.size()/2+indices.size()/16);
  {
    std::size_t buckets=1;
    while(buckets<indices.size()/2)buckets*=2;
    std::vector<unsigned> heads(buckets,~0u);
    const auto split=[&](unsigned i,unsigned j) {
      const auto hash=std::min(i,j)*0x9e3779b1u ^ std::max(i,j)*0x85ebca77u;
      auto& head=heads[(hash^(hash>>16))&(buckets-1)];
      for(unsigned k=head;k!=~0u;k=edges[k].next) {
        const auto& e=edges[k];
        if((e.a==i && e.b==j) || (e.a==j && e.b==i))return base+k;
      }
      edges.push_back({i,j,head});
      head=unsigned(edges.size()-1);
      return base+head;
    };
    for(std::size_t i=0;i<indices.size();i+=3) {
      const unsigned a=indices[i],b=indices[i+1],c=indices[i+2];
      const unsigned x=split(a,b),y=split(b,c),z=split(c,a);
      out.insert(out.end(),{a,x,z,x,b,y,z,y,c,x,y,z});
    }
  }
  vertices.reserve(base+edges.size());weights.reserve(base+edges.size());
  // Cubic Hermite midpoint projected onto both tangent planes. Suppress
  // rounding on sharp corners, thin hems and the tips of spear blades.
  // Preserve the orientation of the first encounter for float rounding.
  for(const auto& edge:edges) {
    const auto i=edge.a,j=edge.b;
    const auto& a=vertices[i];const auto& b=vertices[j];
    const Point d=Diff(b.position,a.position);
    const float smooth=std::clamp(2.f*Dot(a.normal,b.normal)-.7f,0.f,1.f);
    auto p=Offset(a.position,d,.5f);
    p=Offset(p,a.normal,-.125f*smooth*Dot(d,a.normal));
    p=Offset(p,b.normal, .125f*smooth*Dot(d,b.normal));
    const auto n=Unit(Offset(a.normal,b.normal,1.f),a.normal);
    const auto& x=a.color;const auto& y=b.color;
    const auto skin=visual::MixSkin(weights[i],weights[j],.5f);
    vertices.push_back({p,n,{.5f*(x.x+y.x),.5f*(x.y+y.y),.5f*(x.z+y.z),x.w}});
    weights.push_back(skin);
  }
  // A correction on a shared edge must reach its neighbours in the
  // original face order. Only original corners enter the midpoint pass.
  for(std::size_t i=0;i<out.size();i+=12) {
    const unsigned a=out[i],b=out[i+4],c=out[i+8];
    const unsigned x=out[i+9],y=out[i+10],z=out[i+11];
    const Point corners[]={vertices[a].position,vertices[b].position,vertices[c].position};
    Point* mids[]={&vertices[x].position,&vertices[y].position,&vertices[z].position};
    ProtectRelief(corners,mids);
  }
  out.swap(indices);
}

// Each four-row groom guide describes a ribbon of undercoat. Split the
// width into tapered, slightly diverging guard hairs. Anchor both edges
// and all descendants to one root even across the jaw and paw joints.
inline unsigned Comb(visual::BodyGeometry& body,bool bristles) {
  auto& v=body.mesh.vertices;auto& skin=body.influences;auto& idx=body.mesh.indices;
  std::size_t firstGuide=v.size();
  while(firstGuide && unsigned(v[firstGuide-1].color.w)==unsigned(visual::Material::Fur) &&
        v[firstGuide-1].color.w>float(visual::Material::Fur))--firstGuide;
  const auto guides=(v.size()-firstGuide)/8;
  if(!guides || (v.size()-firstGuide)%8 || guides*18>idx.size())return 0;
  const auto start=idx.size()-guides*18;
  // Allocate by root width. Narrow eyelid tufts and broad ruff locks
  // should have comparable fibre spacing. Bound the whole animal so a
  // denser authored groom cannot multiply the upload size without limit.
  const auto budget=std::min<std::size_t>(136000,guides*18);
  const auto density=[&](std::size_t base) {
    const auto d=Diff(v[base+1].position,v[base].position);
    return std::clamp(std::sqrt(Dot(d,d)),.004f,.021f);
  };
  double total=0,cumulative=0;
  for(std::size_t i=firstGuide;i<v.size();i+=8)total+=density(i);
  v.reserve(v.size()+budget*8);
  skin.reserve(v.capacity());
  const auto source=idx;
  idx.resize(start);idx.reserve(start+budget*18);
  unsigned seed=137,used=0;
  const auto noise=[&]() {
    seed=1664525u*seed+1013904223u;
    return float(seed>>8)*(1.f/16777216.f);
  };
  for(std::size_t i=0;i<guides;++i) {
    const auto base=unsigned(firstGuide+8*i);
    const auto root=skin[base];
    cumulative+=density(base);
    const unsigned next=unsigned(.5+budget*cumulative/total);
    const unsigned strands=next-used;
    used=next;
    if(!strands)continue;
    Point mid[4],across[4];
    for(unsigned j=0;j<4;++j) {
      const auto p=v[base+2*j].position;
      across[j]=Diff(v[base+2*j+1].position,p);
      mid[j]=Offset(p,across[j],.5f);
    }
    const float width=std::sqrt(Dot(across[0],across[0]));
    const auto lateral=Unit(across[0],{1,0,0});
    const auto spine=Diff(mid[3],mid[0]);
    const float length=std::sqrt(Dot(spine,spine));
    // A parting is shared by adjacent guides. Keep the comb in bind space
    // so small groups of hairs keep the same lean through a stride.
    const auto& p0=mid[0];
    const float ridge=std::clamp((p0.y-(bristles?.78f:.53f))*3.5f,0.f,1.f);
    const float neck=std::clamp(((bristles?.94f:.539f)-p0.z)*4.f,0.f,1.f);
    const float loft=ridge*neck;
    const float comb=std::sin(49*p0.z+23*p0.x+3*std::sin(17*p0.y-9*p0.z));
    const float tuft=std::sin(77*p0.x-29*p0.y+17*p0.z+comb);
    // Long winter guard hairs turn back over the ruff and the flanks.
    // Exclude the short coat on paws, ears and the moving jaw. Give the
    // brush its own lay, independent of the height of the hindquarters.
    const float brush=bristles?0.f:std::clamp((-p0.z-.69f)*7.f,0.f,1.f);
    const float longHair=std::max(brush,loft)*std::clamp((length-.021f)*26.f,0.f,1.f);
    const float curl=std::sin(42*p0.x+39*p0.y-19*p0.z+1.7f*tuft);
    // Interpolate the four samples, rather than treating them as Bezier
    // handles. Short underfur stops along the arc, without folding its tip.
    const auto sample=[&](float t) {
      const float x=t*3;
      const unsigned j=std::min(unsigned(x),2u);
      const float f=x-j;
      const auto a=Diff(mid[j+1],mid[j?j-1:0]);
      const auto b=Diff(mid[std::min(j+2,3u)],mid[j]);
      auto p=Offset(mid[j],Diff(mid[j+1],mid[j]),f*f*(3-2*f));
      p=Offset(p,a,(j?.5f:1.f)*f*(1-f)*(1-f));
      return Offset(p,b,(j==2?1.f:.5f)*f*f*(f-1));
    };
    for(unsigned s=0;s<strands;++s) {
      const float u=(s+.1f+.80f*noise())/strands-.5f;
      const bool guard=noise()<(bristles?.64f:.43f);
      const float reach=(guard?.82f+.27f*noise():.46f+.39f*noise())*
        (1.f+loft*(.067f*comb+.051f*tuft));
      const float splay=(noise()-.5f)*std::min(.344f*length,width*2.16f);
      const float wave=(noise()-.5f)*length*(bristles?.031f:.067f);
      const float rise=length*((guard?.014f:-.018f)+(noise()-.5f)*.093f+
        loft*((bristles?.060f:.025f)+.032f*comb));
      const float tone=.826f+.24f*noise()+(guard?.014f:0.f);
      const float roll=(noise()-.5f)*(bristles?.39f:.28f);
      const float radius=width*(.55f+.32f*noise())/strands;
      const unsigned code=16*(1+unsigned(63*noise()));
      const auto offset=unsigned(v.size())-base;
      for(unsigned row=0;row<4;++row) {
        const float t=row/3.f;
        const auto sideAxis=Unit(across[row],lateral);
        const auto normal=v[base+2*row].normal;
        auto p=sample(t*reach);
        // Gather the fibres into smaller locks before fanning out the ends.
        const float cluster=(u<.094f*curl?-.24f:.24f)-u;
        const float group=width*cluster*(bristles?.36f:.14f+.32f*longHair)*t*(1-t)*4;
        p=Offset(p,sideAxis,u*width*(1-.31f*t)+splay*t*t+wave*t*(1-t)*4+group);
        const float arc=longHair*length*t*t;
        p.x+=arc*(.064f*tuft+.051f*curl);
        p.y-=arc*t*((bristles?.041f:.131f)+.054f*curl);
        p.z-=arc*((bristles?.064f:.119f)+.089f*comb);
        p=Offset(p,normal,rise*t*(1.7f-.7f*t));
        p=Offset(p,normal,arc*((guard?.089f:.021f)+.046f*curl));
        // Give the rasterizer a footprint even at the taper. Retain
        // the physical width separately for pixel-integrated coverage.
        const float fibre=radius*(1-.27f*t-.62f*t*t);
        const float r=fibre+(bristles?.00052f:.00066f);
        const auto fill=std::clamp(unsigned(.5f+255*fibre/r),1u,255u);
        for(unsigned side=0;side<2;++side) {
          auto strand=v[base+row*2+side];
          strand.position=Offset(p,sideAxis,side?r:-r);
          strand.normal=Unit(Offset(strand.normal,sideAxis,roll+(side?.105f:-.105f)),normal);
          const float dye=tone*(guard?.994f+.029f*t:.973f-.045f*t)*(1+.035f*tuft*loft);
          strand.color.x*=dye;strand.color.y*=dye;strand.color.z*=dye;
          // A float at 17 has 19 fractional bits. Leave one guard bit
          // between the original ten-bit lock coordinates and the fill.
          strand.color.w=float(visual::Material::Fur)+(code+side*8+row*2)/1024.f+fill/524288.f;
          v.push_back(strand);skin.push_back(root);
        }
      }
      for(unsigned k=0;k<18;++k)idx.push_back(source[start+i*18+k]+offset);
    }
  }
  return unsigned(idx.size()-start);
}
}
