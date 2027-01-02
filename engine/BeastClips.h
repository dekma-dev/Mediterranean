#pragma once
#include "engine/Skinning.h"
#include <array>
#include <string_view>
#include <vector>

namespace bestiary {
enum class Role:unsigned char {Wolf,Leader,Boar,Matriarch,Count};
enum class Action:unsigned char {Prowl,Bound,Retreat,Maul,Snap,Break,Stagger,Count};
struct Joint {DirectX::XMFLOAT4 rotation;DirectX::XMFLOAT3 shift;};
struct Clip {
 unsigned count=0,bones=0;
 std::array<unsigned,4> marks{};
 float stride=0;
 std::vector<Joint> keys;
 float End() const {return float(count-1);}
};
using Bank=std::array<std::array<Clip,unsigned(Action::Count)>,unsigned(Role::Count)>;
std::string_view Embedded();
Bank Decode(std::string_view);
const Clip& Get(Role,Action);

// No bone arrays or pointers in the published frame. Four legs use a
// common clock, including when the blend changes during braking.
struct Layer {
 Action action=Action::Maul;
 float frame=0,weight=0;
};
struct Performance {
 static constexpr float wolfBoundStance=.255f;
 Role role=Role::Count;
 float cycle=0,moving=0,bound=0,reverse=0;
 Layer attack{},reaction{};
 float reach=0,lift=0; // Local to the support plane, never applied to navigation.
 bool Active() const {return role<Role::Count;}
 float StepPhase(unsigned leg) const;
 float StanceFraction() const;
 bool Stance(unsigned leg) const;
};
void Apply(visual::BodyPalette&,const Performance&,float collapse);
}
