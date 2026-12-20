#pragma once
#include <DirectXMath.h>
#include <array>
#include <string_view>
#include <vector>

namespace frontier {
enum class Role:unsigned {Raider,Captain,Reaver,Hunter,Breaker,Overlord,Warden,Regent,Count};
enum class Action:unsigned {Walk,Run,Back,Left,Right,Ward,Strike,Riposte,Flinch,SlipLeft,SlipRight,Count};
using V=DirectX::XMFLOAT3;
struct Limb { V upper,lower,foot; };
struct Pose {
 V shift,turn;
 std::array<Limb,2> limb; // -X, +X
 V shaft;
};
struct Clip {
 std::vector<Pose> keys;
 std::array<unsigned,4> marks{};
 float travel=0;
 float Last() const {return float(keys.size()-1);}
 Pose At(float frame) const;
};
using Set=std::array<Clip,unsigned(Action::Count)>;
using Bank=std::array<Set,unsigned(Role::Count)>;
std::string_view Embedded();
Bank Decode(std::string_view bytes);
const Clip& Get(Role role,Action action);
Pose Mix(const Pose&,const Pose&,float weight);

// Owned by each published gesture. Ground heights and action phases are
// sampled on the simulation owner and never advanced by a render pass.
struct Performance {
 Pose pose{};
 float weight=0,wind=0,impact=0,rebound=0,flinch=0;
 float sweep=0,overhead=0,thrust=0;
 float grip=0;
 std::array<float,2> ground{};
};
}
