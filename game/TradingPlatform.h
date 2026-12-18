#pragma once
#include <algorithm>
#include <cmath>

namespace rpg::platform {
// All four sides of the warehouse platform are traversable. Each sloping
// strip meets its neighbour on a 45 degree mitre, as in the actual mesh.
inline constexpr float minX=-13.35f,maxX=-9.75f,minZ=-3.2f,maxZ=1.25f;
inline constexpr float x=(minX+maxX)*.5f,z=(minZ+maxZ)*.5f;
inline constexpr float halfX=(maxX-minX)*.5f,halfZ=(maxZ-minZ)*.5f;
inline constexpr float rise=.16f,run=.5f;
inline float Inset(float px,float pz) {
  return std::min(std::min(px-minX,maxX-px),std::min(pz-minZ,maxZ-pz));
}
inline bool Contains(float px,float pz) {
  return px>=minX && px<=maxX && pz>=minZ && pz<=maxZ;
}
inline float Floor(float px,float pz,float soil) {
  if(!Contains(px,pz))return soil;
  return std::max(soil,rise*std::clamp(Inset(px,pz)/run,0.f,1.f));
}
}
