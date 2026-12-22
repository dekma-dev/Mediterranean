#pragma once
#include "game/Classes.h"
#include "game/ComboPractice.h"
#include "game/AttackMotion.h"
#include <array>
#include <algorithm>
#include <cmath>

namespace ui {
// Presentation of a legal builder, alternate builder, finisher sequence.
// Everything is indexed by a fixed simulation tick, including the intervals
// where a new attack can take ownership of the previous recovery.
struct ComboTimeline {
  static constexpr int frequency=120;
  struct Beat {
    int ability=0;
    float rate=1;
    int begin=0,release=0,hit=0,end=0;
    bool Heavy()const{return ability==1;}
    // Quantising only the two cue frames creates a nearly stationary
    // wrist followed by a double step. Distribute the subframe remainder
    // across each interval while landing on both exact source markers.
    float Time(int frame)const {
      const float launch=combat::StrokeStart(Heavy()),impact=combat::Contact(Heavy());
      if(frame==release)return launch;
      if(frame==hit)return impact;
      const auto between=[&](int a,int b,float start,float finish) {
        return start+(finish-start)*float(frame-a)/float(std::max(1,b-a));
      };
      if(frame<release)return between(begin,release,0,launch);
      if(frame<hit)return between(release,hit,launch,impact);
      return between(hit,end,impact,combat::Duration(Heavy()));
    }
  };
  std::array<Beat,3> beats{};
  int tick=0,length=0;
  bool ranged=false;

  void Start(rpg::ClassId school) {
    ranged=rpg::DescribeClass(school).range>3;
    int next=42;
    for(unsigned i=0;i<beats.size();++i) {
      auto& beat=beats[i];beat.ability=ComboPractice::skills[i];beat.begin=next;
      beat.rate=beat.ability==12?rpg::AdvancedRate(school,12):rpg::ClassAttackRate(school,beat.Heavy());
      const auto frame=[&](float seconds){return beat.begin+int(std::ceil(seconds*frequency/beat.rate-.0001f));};
      beat.release=frame(combat::StrokeStart(beat.Heavy()));
      beat.hit=frame(combat::Contact(beat.Heavy()));
      beat.end=frame(combat::Duration(beat.Heavy()));
      next=beat.end+5;
    }
    // Complete the long, class-specific recovery before wrapping to rest.
    const auto& last=beats.back();
    length=last.begin+int(std::ceil((ranged?1.36f:1.65f)*frequency/last.rate))+60;
    tick=0;
  }
  int Index()const{return tick>=beats[2].begin?2:tick>=beats[1].begin?1:0;}
  float Marker(unsigned i)const{return float(ranged?beats[i].release:beats[i].hit)/std::max(1,length-1);}
  bool Crossed(int previous,int cue)const {
    return tick>=previous?(previous<cue && cue<=tick):(previous<cue || cue<=tick);
  }
};
}
