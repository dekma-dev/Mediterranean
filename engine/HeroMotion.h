#pragma once
#include <DirectXMath.h>
#include <array>
#include <string_view>
#include <vector>

namespace hero {
enum class Action : unsigned {
  Idle, Walk, Run, Back, RushBack, WalkLeft, WalkRight, Left, Right, Jump,
  EvadeLeft, EvadeRight, Attack, Power, Ward, Stagger, Count
};
struct Arm {
  DirectX::XMFLOAT3 reach,elbow,foot;
};
struct Pose {
  DirectX::XMFLOAT3 shift,pelvis,chest,head;
  std::array<Arm,2> side;
  DirectX::XMFLOAT4 weapon;
  // Tail displacements from the authored chest-space bind, in metres.
  std::array<DirectX::XMFLOAT3,3> drape;
  DirectX::XMFLOAT4 guard{0,0,0,1};
  float nock=0;
  DirectX::XMFLOAT3 expression{}; // blink, brace, signed horizontal gaze
};
struct Clip {
  bool loop=false;
  std::array<unsigned,3> marks{};
  std::vector<Pose> keys;
  float Frames()const{return float(keys.size()-1);}
  float Seconds()const{return Frames()/30.f;}
  float Marker(unsigned index)const{return marks.at(index)/Frames();}
  Pose At(float phase)const;
};
using Set=std::array<Clip,unsigned(Action::Count)>;
enum class Cue : unsigned { Gather, Raise, Block, Rebound, Counter, Reaction, Recover, Count };
struct Clash {
  using Response=std::array<float,8>;
  std::array<unsigned,unsigned(Cue::Count)> marks{};
  Clip hero;
  std::vector<Response> opponent;
  float Frame(Cue cue)const{return float(marks.at(unsigned(cue)));}
  Pose Intercept(float frame)const{return hero.At(frame/hero.Frames());}
  Response Descend(float frame)const;
};
struct Bank {
  std::array<Set,4> styles;
  Clash clash;
};
const Clash& Pair();
Bank Decode(std::string_view bytes);
std::string_view Embedded();
const Clip& Get(int style,Action action);
Pose Blend(const Pose& a,const Pose& b,float t);
}
