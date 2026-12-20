#pragma once
#include "game/Simulation.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <string>

namespace ui {
struct CombatTextView {
  std::string text;
  std::array<float,3> color{1,.86f,.46f};
  float x=0,y=0,size=1.65f,opacity=0;
};
// Screen-space motion in a 720p reference view. Camera distance changes the
// anchor, not the text size/speed. No render-time state or vector-index offsets.
inline CombatTextView ReadCombatText(const rpg::CombatFeedback& feedback) {
  CombatTextView view;
  const float t=feedback.age;
  if(!std::isfinite(t) || t<0 || t>=1.5f || !std::isfinite(feedback.position.x) || !std::isfinite(feedback.position.z))return view;
  const auto smooth=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);};
  view.opacity=smooth(t/.035f)*(1-smooth((t-1.0f)/.5f));
  // Stable alternating fan lanes prevent labels jumping sideways as old hits
  // leave the bounded feedback buffer. The onset remains attached to contact.
  constexpr int lanes[]={0,-1,1,-2,2};const int lane=lanes[feedback.sequence%5];
  view.x=lane*24.f*smooth(t/.34f);
  view.y=-14.f-72.f*(1-std::exp(-t*1.3f));
  view.size=1.65f+.34f*std::sin(std::clamp(t/.22f,0.f,1.f)*3.14159265f);
  const auto amount=std::to_string(feedback.amount);
  switch(feedback.kind) {
    case rpg::FeedbackKind::Damage:view.text=amount;break;
    case rpg::FeedbackKind::Hurt:view.text="-"+amount;view.color={1,.32f,.26f};view.x-=66;view.y+=44;break;
    case rpg::FeedbackKind::Heal:view.text="+"+amount;view.color={.40f,1,.62f};view.x+=66;view.y+=18;break;
    case rpg::FeedbackKind::Absorb:view.text="ABSORB "+amount;view.color={.70f,.84f,1};view.x-=54;view.y+=70;view.size*=.8f;break;
    case rpg::FeedbackKind::Experience:view.text="XP "+amount;view.color={.68f,.74f,1};view.y-=46;view.size*=.8f;break;
    case rpg::FeedbackKind::LevelUp:view.text="LEVEL "+amount+" / N: BUILD";view.y-=74;break;
    case rpg::FeedbackKind::Miss:
      if(feedback.incoming){view.text="DODGED";view.color={.62f,.94f,.93f};view.x-=42;view.y+=22;}
      else {view.text="MISSED";view.color={.8f,.8f,.8f};}
      view.size*=.85f;break;
    case rpg::FeedbackKind::Interrupt:view.text="INTERRUPTED";view.color={.4f,.85f,1};view.y-=26;view.size*=.85f;break;
  }
  return view;
}

// Place numbers around the final nameplates, without ever changing the
// clickable actor layout. Use the actual localized width at the current scale.
struct CombatTextLayout {
  struct Box {float x,y,w,h;};
  std::array<Box,24> labels{};
  std::size_t count=0;

  template<class Plates>
  Box Place(Box wanted,const Plates& plates) {
    Box best=wanted;
    float cost=1e9f;
    const auto obstacles=[&](auto visit) {
      for(std::size_t i=0;i<plates.count;++i){
        const auto& p=plates.rows[i];if(p.visible)visit(Box{p.x,p.y,p.width,p.height});
      }
      for(std::size_t i=0;i<plates.reservedCount;++i){
        const auto& p=plates.reserved[i];visit(Box{p.x,p.y,p.width,p.height});
      }
      for(std::size_t i=0;i<count;++i)visit(labels[i]);
    };
    constexpr float pad=3.f;
    const auto overlaps=[pad](Box a,Box b){
      return a.x<b.x+b.w+pad && a.x+a.w+pad>b.x && a.y<b.y+b.h+pad && a.y+a.h+pad>b.y;
    };
    const auto tryPosition=[&](float x,float y) {
      const float dx=x-wanted.x,dy=y-wanted.y;
      // Preserve the rising lane. Slide parallel to an obstacle's edge
      // before considering a larger jump across it.
      const float distance=dx*dx+dy*dy*(dy<0?1.f:1.55f);
      if(distance>=cost || distance>88*88 || y<8 || y+wanted.h>588)return;
      const Box candidate{x,y,wanted.w,wanted.h};
      bool blocked=false;
      obstacles([&](Box b){blocked|=overlaps(candidate,b);});
      if(!blocked){cost=distance;best=candidate;}
    };
    tryPosition(wanted.x,wanted.y);
    if(cost>0)obstacles([&](Box b) {
      if(!overlaps(wanted,b))return;
      tryPosition(wanted.x,b.y-pad-wanted.h);
      tryPosition(wanted.x,b.y+b.h+pad);
      tryPosition(b.x-pad-wanted.w,wanted.y);
      tryPosition(b.x+b.w+pad,wanted.y);
    });
    if(count<labels.size())labels[count++]=best;
    return best;
  }
};
}
