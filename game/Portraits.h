#pragma once
#include "game/Appearance.h"

namespace rpg::portrait {
struct Tint {float r,g,b;};
struct Look {
  const char* name;
  int skin,hair,eyeColor,hairstyle,iris,age,scar,cheek,brow;
  std::array<int,12> face;
  std::array<int,19> sculpt;
  std::array<int,Appearance::portraitFields.size()> fields;

  int source;
  std::array<Tint,Appearance::PigmentCount> pigments;
  Appearance Apply(Appearance a)const {
    a.pigments.fill(source);
    if(a.sex==Sex::Female)a.pigments[Appearance::Beard]=0;
    a.skin=skin;a.hair=hair;a.eyeColor=eyeColor;a.hairstyle=hairstyle;
    a.iris=iris;a.age=age;a.scar=scar;a.scarAmount=cheek;a.scarBrowAmount=brow;a.scarSite=brow>0;
    a.face=face;a.sculpt=sculpt;
    for(unsigned i=0;i<fields.size();++i)a.*Appearance::portraitFields[i]=fields[i];
    return a;
  }
};
inline constexpr Look all[]={
#include "game/PortraitLooks.inc"
};
static_assert(sizeof(all)/sizeof(Look)==10);
inline const Look& Preset(Sex sex,int index){return all[(sex==Sex::Female?5:0)+index];}

inline Swatch Color(const Appearance& a,Appearance::Pigment channel) {
  const int source=a.pigments[channel];
  if(source>=1 && source<=5) {
    const auto& preset=Preset(a.sex,source-1);
    const auto rgb=preset.pigments[channel];
    return {preset.name,rgb.r,rgb.g,rgb.b};
  }
  switch(channel) {
  case Appearance::Skin:return skinTones[a.skin];
  case Appearance::Iris:return eyeColors[a.eyeColor];
  case Appearance::SecondIris:return eyeColors[a.otherEye];
  case Appearance::Hair:return hairColors[a.hair];
  default:return Color(a,Appearance::Hair);
  }
}
inline constexpr int pages=12;
inline constexpr const char* tabs[pages]={"Colors","Details","Nose","Features","Eyes","Shape","Relief","Blend","Skin","Hair","Irises","Pigments"};
inline constexpr const char* titles[pages]={"Colors","Hair, eyes and age","Face: nose and chin","Face: cheeks and lips",
  "Eyes and brow","Bone structure","Profile and expression","Portrait blend","Skin details","Hair and brows","Irises and pupils","Portrait pigments"};
inline constexpr const char* sculptNames[]={"Lid opening","Eye tilt","Brow height","Eye spacing","Brow arch","Brow ridge",
  "Midface","Cheek height","Temple width","Jaw angle","Chin length","Chin cleft",
  "Nose length","Nose curve","Nose asymmetry","Mouth corners","Lip bow","Ear angle","Face asymmetry"};
inline int Rows(int page,Sex sex) {
  if(page==0)return 0;
  if(page==1)return 7;
  if(page==7)return 5;
  if(page==10)return 5;
  if(page==11)return sex==Sex::Female?5:6;
  if(page==9)return sex==Sex::Female?3:5;
  return 6;
}
// One binding for draw, pointer, wheel, keyboard and step buttons.
// Page 1 retains the original scar-site switch. Each site owns its depth.
struct Binding {
  const char* label;
  int& value;
  int low,high;
  const char* description="";
  bool Slider()const{return high==100;}
};
inline Binding Bind(Appearance& a,int page,int row) {
  if(page==11) {
    constexpr const char* labels[]={"Complexion","Hair color","Eye color","Other iris","Eyebrows","Beard"};
    auto& source=a.pigments[row];
    return {labels[row],source,0,5,source?Preset(a.sex,source-1).name:row>=4?"Match hair":"Basic swatch"};
  }
  if(page==2 || page==3) {
    int i=(page-2)*6+row;
    return {faceLabels[i],a.face[i],-100,100};
  }
  if((page>=4 && page<=6) || (page==7 && row==4)) {
    int i=page==7?18:(page-4)*6+row;
    return {sculptNames[i],a.sculpt[i],-100,100};
  }
  if(page==7) {
    if(row==2)return {"Second influence",a.mix,0,100};
    if(row==3)return {"Facial planes",a.planes,0,100};
    int& value=row?a.secondPortrait:a.portrait;
    return {row?"Second face":"First face",value,0,5,value?Preset(a.sex,value-1).name:"Neutral face"};
  }
  if(page==10) {
    if(row==2)return {"Other iris",a.otherEye,0,4,Color(a,Appearance::SecondIris).name};
    if(row==3)return {"Heterochromia",a.heterochromia,0,100};
    if(row==4)return {"Pupil size",a.pupil,0,100};
    // Share the iris pattern and primary colour with the quick edits.
    ++row;
  }
  if(page==8) {
    constexpr const char* patterns[]={"Same as cheek","Healed cut","Stitched","Branched","Burn"};
    if(row==4)return {"Skin grain",a.skinGrain,0,100};
    if(row==5)return {"Brow scar",a.browPattern,0,4,patterns[a.browPattern]};
    constexpr const char* labels[]={"Weathering","Freckles","Flush","Lip tint"};
    return {labels[row],a.*Appearance::portraitFields[7+row],0,100};
  }
  if(page==9 && row!=0) {
    constexpr const char* brows[]={"Classic","Straight brows","High arch","Notched brows"};
    constexpr const char* beards[]={"Clean shaven","Stubble","Goatee","Full beard"};
    constexpr const char* moustaches[]={"Clean shaven","Short trim","Long trim"};
    if(row==1)return {"Silver strands",a.silver,0,100};
    if(row==2)return {"Eyebrows",a.brows,0,3,brows[a.brows]};
    if(row==3)return {"Beard",a.beard,0,3,beards[a.beard]};
    return {"Moustache",a.moustache,0,2,moustaches[a.moustache]};
  }
  constexpr const char* maleHair[]={"Swept","Crop","Side part","Tied","Slicked back","Tousled","Shaved"};
  constexpr const char* femaleHair[]={"Bob","Braid","Waves","Short","Fringe","Side part","Shaved"};
  constexpr const char* irises[]={"Radial","Crypts","Rings"};
  constexpr const char* scars[]={"Healed cut","Stitched","Branched","Burn"};
  switch(row) {
  case 0:return {"Hairstyle",a.hairstyle,0,6,(a.sex==Sex::Female?femaleHair:maleHair)[a.hairstyle]};
  case 1:return {"Iris pattern",a.iris,0,2,irises[a.iris]};
  case 2:return {"Eye color",a.eyeColor,0,4,Color(a,Appearance::Iris).name};
  case 3:return {"Age",a.age,0,100};
  case 4:return {"Scar pattern",a.scar,0,3,scars[a.scar]};
  case 5:return {"Scar depth",a.scarSite?a.scarBrowAmount:a.scarAmount,0,100};
  default:return {"Scar placement",a.scarSite,0,1,a.scarSite?"Brow":"Cheek"};
  }
}
}
