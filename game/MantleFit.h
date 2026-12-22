#pragma once
#include "game/CharacterPose.h"

// Project the moving backing of the wool in the collar frame. Work on
// the five physical rails, before adding the thickness and sewn pleats.
// No frame history here. A shadow, paper doll or second view must produce
// the same surface from the same sample.
namespace mantle {
using namespace DirectX;
constexpr int rows=animation::cloakLinks+1,columns=5;
using Sheet=std::array<std::array<XMFLOAT3,columns>,rows>;

inline Sheet Pattern(bool guard) {
  Sheet pattern{};
  for(int j=0;j<rows;++j) {
    const float t=float(j)/(rows-1);
    const float depth=-.025f-.115f*t*t-(guard?.040f*std::sin(XM_PI*t):0.f);
    for(int i=0;i<columns;++i) {
      const float u=.5f*(i-2);
      pattern[j][i]={u*(.22f+(guard?.11f:.14f)*t),-(guard?.88f:.82f)*t,depth-.035f*u*u};
    }
  }
  return pattern;
}

// Settle the assembled garment, including the roll over the shoulder and
// the rotating chest. Projecting each vertex towards a single pin leaves
// adjacent threads free to stretch in opposite directions during a cut.
inline void Tailor(Sheet& sheet,const Sheet& pattern) {
  auto tie=[&](int a,int i,int b,int k,float allowance,float stiffness) {
    auto& left=sheet[a][i];
    auto& right=sheet[b][k];
    const auto rest=XMLoadFloat3(&pattern[a][i])-XMLoadFloat3(&pattern[b][k]);
    const auto delta=XMLoadFloat3(&right)-XMLoadFloat3(&left);
    const float limit=XMVectorGetX(XMVector3LengthSq(rest))*allowance*allowance;
    const float span=XMVectorGetX(XMVector3LengthSq(delta));
    if(span<=limit)return; // Wool can gather without pushing the neighbour away.
    const auto correction=delta*((1-std::sqrt(limit/span))*stiffness);
    const float share=a==0?0.f:a==b?.5f:.30f;
    XMStoreFloat3(&left,XMLoadFloat3(&left)+correction*share);
    XMStoreFloat3(&right,XMLoadFloat3(&right)-correction*(1-share));
  };
  for(int pass=0;pass<7;++pass) {
    // Alternate sweep direction so left and right cuts load both edges alike.
    for(int j=1;j<rows;++j) {
      for(int k=0;k<columns-1;++k) {
        const int i=pass%2?columns-2-k:k;
        tie(j,i,j,i+1,.995f,.92f);
        // Reserve a little of the diagonal length for the sculpted
        // folds outside the backing, particularly at the angled hem.
        tie(j-1,i,j,i+1,.986f,.78f);
        tie(j-1,i+1,j,i,.986f,.78f);
      }
      for(int i=0;i<columns;++i)tie(j-1,i,j,i,j>3?.979f:.998f,1.f);
    }
  }
}

inline Sheet Fit(const CharacterPose& pose,bool guard,const std::array<XMFLOAT3,2>& hip,
                 const std::array<XMFLOAT3,2>& knee) {
  const auto& c=pose.mantle;
  const auto pattern=Pattern(guard);
  Sheet sheet=pattern;
  const float drop=guard?.88f:.82f;
  const float pitch=std::clamp(pose.upperPitch+.068f,-.56f,.75f);
  const float yaw=std::clamp(pose.upperYaw,-1.15f,1.15f);
  // Bring the binding's inertia into the collar frame once. Shoulder
  // movement and body contact must act on the same side of the cloth.
  const auto toCollar=XMMatrixTranspose(XMMatrixRotationRollPitchYaw(pitch,yaw,pose.upperRoll));
  const auto carry=XMVector3TransformNormal(XMVectorSet(c.carry.x,0,c.carry.z,0),toCollar);
  const float lift=drop-std::sqrt(std::max(.34f,drop*drop-c.hemSide*c.hemSide-c.hemBack*c.hemBack));
  for(int j=0;j<rows;++j) {
    const float t=float(j)/(rows-1);
    const float pinned=1-animation::SmoothStep(t/.42f);
    const float release=animation::SmoothStep((t-.085f)/.915f);
    const auto bend=[&](float m,float b){return t*t*(8*m-b+t*(2*b-8*m));};
    const float side=bend(c.midSide,c.hemSide)+c.centre[j].x;
    const float back=std::max(0.f,bend(c.midBack,c.hemBack))-c.centre[j].z;
    const float loose=c.slack*animation::SmoothStep((t-.16f)/.84f);
    // Bank with the clasp, not with the whole back. Gravity draws the
    // free panel back towards vertical under the moving attachment.
    const auto rotate=XMMatrixRotationY((1.12f*c.twist-.49f*yaw+.55f*c.yawLag*t)*release)*
                      XMMatrixRotationX(-pitch*.66f*release)*
                      XMMatrixRotationZ(-.71f*pose.upperRoll*release);
    for(int i=0;i<columns;++i) {
      auto& p=sheet[j][i];
      const float u=(i-2)*.5f;
      const int k=i>2?1:0;
      const auto& collar=pose.shoulderOffset[k];
      const auto d=i==2?animation::ClothPoint{}:(i%2?c.folds[k][j]:c.edges[k][j]);
      const float anchor=std::abs(u)*pinned;
      const float roll=anchor*std::abs(u);
      // The top edge stays inside the yoke. Let the outside fold slip
      // around the shoulder rather than pinning a second, wider row.
      p.x*=1-.175f*pinned;
      p.x+=side+d.x+.46f*anchor*collar.x;
      p.y+=lift*t*t+c.centre[j].y*(drop/.88f)+loose+d.y-.040f*roll+.60f*anchor*collar.y;
      p.z+=-back-loose*(.36f+1.92f*(1-t))+d.z+.051f*roll+.54f*anchor*collar.z;
      // The air pulse travels from the spine to the binding. Carry it
      // through the constraints, including the mass on the two corners.
      const float phase=c.phase-6.3f*t+(1.42f+8*c.twist*t)*u;
      const float sway=c.flutter*t*t*(.25f+.75f*t)*(.76f+.24f*u*u);
      p.z-=sway*std::sin(phase)+c.twist*t*t*p.x;
      p.y+=sway*.22f*std::sin(phase+.98f*t);
      p.x+=c.twist*t*t*std::sin(5*p.x);
      XMStoreFloat3(&p,XMVector3TransformNormal(XMLoadFloat3(&p),rotate)+carry*(release*t));
      // Lift a panel before it reaches the thigh. The vertex pass still
      // separates the lining from the actual calf and the moving heel.
      if(j>=2)for(int leg=0;leg<2;++leg) {
        const float q=std::clamp((hip[leg].y-p.y)/std::max(.08f,hip[leg].y-knee[leg].y),0.f,1.f);
        const float dx=p.x-hip[leg].x-q*(knee[leg].x-hip[leg].x);
        const float depth=hip[leg].z+q*(knee[leg].z-hip[leg].z)-.154f+3.1f*dx*dx;
        p.z-=std::clamp(p.z-depth,0.f,.13f)*animation::SmoothStep((t-.32f)/.27f);
      }
    }
  }
  auto smooth=sheet;
  for(int j=1;j<rows-1;++j)for(int i=0;i<columns;++i) {
    auto offset=[&](int y){return XMLoadFloat3(&sheet[y][i])-XMLoadFloat3(&pattern[y][i]);};
    XMStoreFloat3(&smooth[j][i],XMLoadFloat3(&sheet[j][i])+
                  (offset(j-1)+offset(j+1)-offset(j)*2.f)*.18f);
  }
  // The reinforced hem shares a narrow buckle between neighbouring
  // pleats. Smooth displacement only, keeping the shaped cut intact.
  for(int j=rows-3;j<rows;++j) {
    const auto row=smooth[j];
    auto shift=[&](int i){return XMLoadFloat3(&row[i])-XMLoadFloat3(&pattern[j][i]);};
    for(int i=1;i<columns-1;++i) {
      const float weight=(j-(rows-4))*.063f;
      XMStoreFloat3(&smooth[j][i],XMLoadFloat3(&row[i])+
        (shift(i-1)+shift(i+1)-shift(i)*2.f)*weight);
    }
  }
  Tailor(smooth,pattern);
  for(int j=0;j<rows;++j)for(int i=0;i<columns;++i)
    XMStoreFloat3(&smooth[j][i],XMLoadFloat3(&smooth[j][i])-XMLoadFloat3(&pattern[j][i]));
  return smooth;
}
}
