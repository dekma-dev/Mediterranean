#pragma once
#include <array>
#include <string>
#include "engine/Utf8.h"

namespace rpg {
enum class Sex { Male, Female };
// Small, versioned cosmetic choices; independent of combat stats and equipment.
struct Appearance {
  int skin=0, hair=0, dye=0;
  Sex sex=Sex::Male;
  int hairstyle=0, iris=0, eyeColor=0, age=45, scar=0, scarAmount=0, scarSite=0, scarBrowAmount=0;
  std::array<int,12> face{}; // Signed percentages; authored keys, never combat stats.
  bool hideHelm=false,hideCloak=false;
  static constexpr int count=5;
  bool Valid() const {
    if(!(skin>=0 && skin<count && hair>=0 && hair<count && dye>=0 && dye<count && (sex==Sex::Male || sex==Sex::Female)))return false;
    if(hairstyle<0 || hairstyle>3 || iris<0 || iris>2 || eyeColor<0 || eyeColor>=count || age<0 || age>100 ||
       scar<0 || scar>3 || scarAmount<0 || scarAmount>100 || scarSite<0 || scarSite>1 || scarBrowAmount<0 || scarBrowAmount>100)return false;
    for(int value:face)if(value<-100 || value>100)return false;
    return true;
  }
  bool operator==(const Appearance& o)const {
    return skin==o.skin && hair==o.hair && dye==o.dye && sex==o.sex && hairstyle==o.hairstyle && iris==o.iris &&
      eyeColor==o.eyeColor && age==o.age && scar==o.scar && scarAmount==o.scarAmount && scarSite==o.scarSite && scarBrowAmount==o.scarBrowAmount && face==o.face &&
      hideHelm==o.hideHelm && hideCloak==o.hideCloak;
  }
  bool operator!=(const Appearance& o)const{return !(*this==o);}
  std::array<float,16> MorphWeights()const {
    std::array<float,16> w{};for(unsigned i=0;i<face.size();++i)w[i]=face[i]*.01f;
    w[12]=age<45?(45-age)/45.f:0;w[13]=age>45?(age-45)/55.f:0;
    w[14]=scarAmount*.01f;w[15]=scarBrowAmount*.01f;return w;
  }
};
struct Swatch { const char* name; float r,g,b; };
inline constexpr std::array<Swatch,5> eyeColors{{
  {"Brown",.29f,.20f,.115f},{"Green",.12f,.26f,.10f},{"Blue",.10f,.24f,.38f},
  {"Grey",.26f,.29f,.31f},{"Amber",.43f,.29f,.08f}
}};
inline constexpr std::array<const char*,12> faceLabels{{"Nose width","Nose projection","Nose bridge","Nose tip",
  "Chin width","Chin projection","Jaw width","Cheekbone width","Cheek fullness","Lip fullness","Mouth width","Upper lip"}};
inline constexpr std::array<Swatch,5> skinTones{{
  {"Sunworn",.72f,.51f,.35f},{"Fair",.88f,.70f,.55f},{"Olive",.60f,.46f,.30f},
  {"Bronze",.43f,.28f,.18f},{"Umber",.26f,.16f,.11f}
}};
inline constexpr std::array<Swatch,5> hairColors{{
  {"Chestnut",.19f,.13f,.08f},{"Raven",.055f,.047f,.042f},{"Wheat",.58f,.43f,.21f},
  {"Copper",.40f,.15f,.065f},{"Silver",.62f,.63f,.61f}
}};
inline constexpr std::array<Swatch,5> tunicDyes{{
  {"Class colors",0,0,0},{"Oxblood",.34f,.095f,.08f},{"Forest",.12f,.24f,.15f},
  {"Midnight",.12f,.19f,.31f},{"Linen",.62f,.54f,.39f}
}};
inline bool NameLetter(unsigned c) {
  return (c>='A' && c<='Z') || (c>='a' && c<='z') || (c>=0x410 && c<=0x44f) || c==0x401 || c==0x451;
}
inline std::size_t NameLength(std::string_view name) {
  std::size_t length=0;
  for(std::size_t offset=0;offset<name.size();++length) text::Next(name,offset);
  return length;
}
inline bool ValidCharacterName(const std::string& name) {
  if(name.empty() || name.size()>40 || NameLength(name)>20 || name.front()==' ' || name.back()==' ') return false;
  bool letter=false;
  for(std::size_t offset=0;offset<name.size();) {
    const auto c=text::Next(name,offset);
    if(NameLetter(c)) letter=true;
    else if(c!=' ' && c!='-' && c!='\'') return false;
  }
  return letter;
}
}
