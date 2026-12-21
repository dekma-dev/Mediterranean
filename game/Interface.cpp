#include "game/Localization.h"
#include "game/Portraits.h"
#include "game/FrontierLook.h"
#include "engine/Utf8.h"
#include "game/Interface.h"
#include "game/SpellArtwork.h"
#include "game/BuildLayout.h"
#include "game/CharacterView.h"
#include "game/CharacterSelection.h"
#include "game/SelectionFrame.h"
#include "game/MapArtwork.h"
#include "game/UiSkin.h"
#include "game/EncounterView.h"
#include "game/CombatHud.h"
#include "game/CombatText.h"
#include "engine/Renderer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include <iomanip>
#include <utility>

namespace ui {
namespace {
using Color=DirectX::XMFLOAT4;
using Point=DirectX::XMFLOAT2;
template<unsigned Segments> const std::array<Point,Segments+1>& CirclePoints() {
 static const auto points=[] {
  std::array<Point,Segments+1> result{};
  for (unsigned i=0;i<=Segments;++i) {
   const float angle=i*6.2831853f/Segments;
   result[i]={std::cos(angle),std::sin(angle)};
  }
  return result;
 }();
 return points;
}
const Color ink{.97f,.93f,.80f,1},muted{.78f,.74f,.65f,1},gold{.86f,.67f,.30f,1};
const Color dark{.055f,.044f,.032f,.99f},border{.39f,.34f,.24f,1},blue{.23f,.46f,.63f,1};
std::string Tenths(float value) {
 std::ostringstream text;
 text<<std::fixed<<std::setprecision(1)<<std::ceil(std::max(0.f,value)*10)/10;
 return text.str();
}
std::string Seconds(float value) {
 std::ostringstream text;
 if (value<1) return Tenths(value);
 else text<<int(std::ceil(value));
 return text.str();
}
std::string Number(float value) {
 std::ostringstream text; text<<std::setprecision(4)<<value; return text.str();
}
std::string SpellEffect(const HudSnapshot& s,int ability) {
 if(ability>=8) {
   return Number((ability==12?s.StrikeDamage():s.HeavyDamage())*rpg::AdvancedDamageMultiplier(s.Class(),ability))+" base damage / level "+std::to_string(rpg::SpellLevel(ability));
 }
 if (ability==7) return Number(s.StrikeDamage()*.9f)+" damage / builds reserve";
 if (ability==6) return Number(s.HeavyDamage()*(s.Class()==rpg::ClassId::Demonologist?1.6f:1.1f))+" base damage / full reserve";
 if (ability==5) return Number(s.HeavyDamage()*(s.Class()==rpg::ClassId::Demonologist?.85f:.65f))+" base damage / tactical contact";
 if (ability==0) return Number(s.StrikeDamage())+" base damage";
 if (ability==1) return Number(s.HeavyDamage())+" base damage"+
   (s.HasTalent(rpg::Talent::Executioner)?" / "+Number(s.HeavyDamage()*1.25f)+" at half target HP":"");
 if (ability==2) return s.RetreatMobility()?Number(s.CombatStyleInfo().retreatDistance)+" m backward escape / no target required":"5 m acquisition / 1.5 m stopping distance";
 if(s.Class()==rpg::ClassId::Scout) return "Evade the next hit within 3 seconds"+
   (s.RecoveryWard()>0?" / "+Number(s.RecoveryWard())+" barrier":std::string{});
 if(!rpg::ClassHealer(s.Class())) return Number(s.RecoveryWard())+" barrier / "+Number(rpg::ClassRecoveryCost(s.Class()))+" health cost";
 return "Up to "+Number(s.MendHealingNow())+" healing"+
   (s.HasTalent(rpg::Talent::Mercy)?" / "+Number(s.MendHealing()+20)+" at low HP":"")+
   (rpg::ClassRecoveryBarrier(s.Class())>0?" / "+Number(rpg::ClassRecoveryBarrier(s.Class()))+" ward":"");
}
template<class State> std::string TalentEffect(const State& s,int index) {
 const auto info=s.TalentDefinition(index);
 if(info.strike || info.heavy) return "+"+Number(info.strike)+" basic / +"+Number(info.heavy)+" heavy damage";
 if(info.health) return "+"+Number(info.health)+" maximum health";
 if(info.armor) return "+"+Number(info.armor)+" damage reduction";
 if(info.castSpeed) {
  std::string result;
  if(s.RecoveryCastDuration()>0)result="+"+Number(info.castSpeed*100)+"% cast speed";
  const auto append=[&](const std::string& part){if(!result.empty())result+=" / ";result+=part;};
  if(info.mend)append("+"+Number(rpg::ClassHealer(s.Class())?info.mend:info.mend*.5f)+(rpg::ClassHealer(s.Class())?" healing":" barrier capacity"));
  if(info.mendCooldown)append("Recovery cooldown: -"+Number(info.mendCooldown)+"s");
  return result;
 }
 if(info.mend) return "+"+Number(rpg::ClassHealer(s.Class())?info.mend:info.mend*.5f)+(rpg::ClassHealer(s.Class())?" healing":" barrier capacity");
 if(info.mendCooldown) return "Recovery cooldown: -"+Number(info.mendCooldown)+"s";
 if(info.dashCooldown) return "Dash cooldown: -"+Number(info.dashCooldown)+"s";
 if(info.basicCooldown) return "Basic cooldown: -"+Number(info.basicCooldown)+"s";
 if(info.heavyCooldown) return "Heavy cooldown: -"+Number(info.heavyCooldown)+"s";
 if(index==int(rpg::Talent::Overflow) && !rpg::ClassHealer(s.Class()))return "+12 barrier capacity";
 if(index>=9) return info.effect;
 return index==6?"Heavy: +25% finishing damage":rpg::ClassHealer(s.Class())?"Healing: +20 at low health":"Barrier: +10 at low health";
}
Color IconUv(int tile) {
 // Authored atlas cell edges, inset three source pixels to exclude separators.
 // The last painted row is taller; explicit UVs keep every object intact.
 constexpr float xx[]={0,252,500,750,1005,1254};
 constexpr float yy[]={0,249,485,730,962,1254};
 const int col=tile%5,row=tile/5;
 return {(xx[col]+3)/1254,(yy[row]+3)/1254,(xx[col+1]-3)/1254,(yy[row+1]-3)/1254};
}
struct Canvas {
 Renderer& r; Layout layout;
 explicit Canvas(Renderer& renderer):r(renderer),layout(float(r.Width()),float(r.Height())) {}
 Point P(float x,float y) const { return {(layout.x+x*layout.scale)/r.Width(),(layout.y+y*layout.scale)/r.Height()}; }
 void RectFill(Rect a,Color c) { const auto p=P(a.x,a.y); r.DrawHudRect(p.x,p.y,a.w*layout.scale/r.Width(),a.h*layout.scale/r.Height(),c); }
 void Gradient(Rect a,Color top,Color bottom) {
  const auto p=P(a.x,a.y);
  r.DrawHudGradient(p.x,p.y,a.w*layout.scale/r.Width(),a.h*layout.scale/r.Height(),top,bottom);
 }
 void Art(Rect a,Renderer::UiArt art=Renderer::UiArt::Frame,Color uv={0,0,1,1},Color tint={1,1,1,1}) {
  const auto p=P(a.x,a.y);r.DrawUiArt(art,p.x,p.y,a.w*layout.scale/r.Width(),a.h*layout.scale/r.Height(),uv,tint);
 }
 void Skin(Rect a,float corner=24,Color tint={1,1,1,1},bool center=true) {
  skin::Panel(a.x,a.y,a.w,a.h,corner,[&](float x,float y,float w,float h,float u,float v,float uu,float vv) {
   Art({x,y,w,h},Renderer::UiArt::Frame,{u,v,uu,vv},tint);
  },center);
 }
 void Frame(Rect a,Color fill=dark,Color line=border) {
  RectFill({a.x+2,a.y+3,a.w,a.h},{0,0,0,.5f});
  const float corner=std::min(18.f,a.h*.28f);Skin(a,corner);
  RectFill({a.x+5,a.y+5,a.w-10,a.h-10},{fill.x,fill.y,fill.z,.28f});
  if (line.y>.5f) {
   Line(a.x+5,a.y+2,a.x+a.w-5,a.y+2,1,line);
   Line(a.x+5,a.y+a.h-3,a.x+a.w-5,a.y+a.h-3,1,{line.x,line.y,line.z,.6f});
  }
 }
 // Quiet inset used inside major windows: reserve ornate borders for hierarchy.
 void Inset(Rect a,float warmth=0,bool selected=false) {
  Art(a,Renderer::UiArt::Frame,{.30f,.30f,.70f,.70f},{.55f,.59f,.61f,1});
  Gradient(a,{.035f,.04f,.045f,.40f},{.015f,.018f,.02f,.66f});
  Gradient(a,{.56f,.43f,.26f,.10f*warmth},{.10f,.11f,.12f,0});
  Line(a.x,a.y,a.x+a.w,a.y,1,{.02f,.02f,.018f,.9f});
  Line(a.x,a.y+a.h,a.x+a.w,a.y+a.h,1,{.42f,.37f,.28f,.40f});
  if(selected) {
   Line(a.x+1,a.y+3,a.x+1,a.y+a.h-3,2,{.72f,.58f,.34f,1});
   Line(a.x+3,a.y+3,a.x+3,a.y+a.h-3,1,{.22f,.16f,.09f,1});
  }
 }
 void Button(Rect a,bool enabled=true,bool highlight=false,bool primary=false) {
  Skin(a,std::min(16.f,a.h*.32f),enabled?Color{1,1,1,1}:Color{.48f,.48f,.48f,1});
  const float edge=std::min(6.f,a.h*.14f);
  const Color tint=primary?Color{.30f,.22f,.13f,highlight?.78f:.65f}:Color{.15f,.17f,.18f,highlight?.62f:.24f};
  RectFill({a.x+edge,a.y+edge,a.w-2*edge,a.h-2*edge},enabled?tint:Color{0,0,0,.3f});
  Gradient({a.x+edge,a.y+edge,a.w-2*edge,a.h-2*edge},
    {1,.85f,.57f,enabled?.075f:.025f},{0,0,0,.24f});
  if(highlight && enabled) {
   Line(a.x+7,a.y+4,a.x+a.w-7,a.y+4,1,{1,.82f,.45f,1});
   Line(a.x+7,a.y+a.h-5,a.x+a.w-7,a.y+a.h-5,1,{1,.82f,.45f,.6f});
  }
 }
 void Text(float x,float y,const std::string& s,float size=18,Color c=ink,bool literal=false) {
  if (c.x+c.y+c.z>1) {
   const auto shadow=P(x+1,y+1); r.DrawText(shadow.x,shadow.y,s,{.01f,.015f,.008f,c.w*.85f},size*layout.scale/12,literal);
  }
  const auto p=P(x,y); r.DrawText(p.x,p.y,s,c,size*layout.scale/12,literal);
 }
 float Width(const std::string& s,float size=18,bool literal=false) const { return r.TextWidth(s,size*layout.scale/12,literal)/layout.scale; }
 void FitText(float x,float y,float width,const std::string& s,float size=18,Color c=ink,bool literal=false) {
  size*=std::min(1.f,width/std::max(1.f,Width(s,size,literal)));Text(x,y,s,size,c,literal);
 }
 void Center(float x,float y,float width,const std::string& s,float size=18,Color c=ink,bool literal=false) {
  size*=std::min(1.f,width/std::max(1.f,Width(s,size,literal)));Text(x+(width-Width(s,size,literal))*.5f,y,s,size,c,literal);
 }
 void Wrap(float x,float y,float width,const std::string& text,float size=16,Color c=muted,int maxLines=3) {
  std::istringstream paragraphs(localization::Translate(text)); std::string paragraph; int row=0;
  while (row<maxLines && std::getline(paragraphs,paragraph)) {
   std::istringstream words(paragraph); std::string word,line;
   while (words>>word) {
    const auto candidate=line.empty()?word:line+" "+word;
    if (Width(candidate,size)>width && !line.empty()) {
     Text(x,y+row*(size+5),line,size,c); line=word;
     if (++row>=maxLines) return;
    } else line=candidate;
   }
   if (!line.empty()) Text(x,y+row*(size+5),line,size,c);
   ++row;
  }
 }
 std::vector<std::string> Lines(float width,const std::string& text,float size) const {
  std::vector<std::string> result;
  std::istringstream paragraphs(localization::Translate(text)); std::string paragraph;
  while (std::getline(paragraphs,paragraph)) {
   std::istringstream words(paragraph); std::string word,line;
   while (words>>word) {
    const auto candidate=line.empty()?word:line+" "+word;
    if (Width(candidate,size)>width && !line.empty()) { result.push_back(line); line.clear(); }
    // Keep unusually long authored words inside the dialogue frame as well.
    if (Width(word,size)>width) {
     for (std::size_t offset=0;offset<word.size();) {
      const auto begin=offset; text::Next(word,offset);
      const auto ch=word.substr(begin,offset-begin);
      if (!line.empty() && Width(line+ch,size)>width) { result.push_back(line); line.clear(); }
      line+=ch;
     }
    } else line+=line.empty()?word:" "+word;
   }
   result.push_back(line);
  }
  return result;
 }
 void Paragraph(Rect area,const std::string& text,float size=14,Color color=muted,float leading=3) {
  // Avoid a lone final Cyrillic letter on the next line of a narrow node.
  std::istringstream words(localization::Translate(text));std::string word;
  float widest=0;
  while(words>>word) widest=std::max(widest,Width(word,size));
  if(widest>area.w) size=std::max(8.f,size*area.w/widest);
  auto lines=Lines(area.w,text,size);
  const auto height=[&] { return lines.empty()?0.f:float(lines.size())*(size+leading)-leading; };
  // Measure the complete translation before drawing; never discard the final
  // sentence merely because its English version used fewer lines.
  while(size>8 && height()>area.h) {size-=.5f;lines=Lines(area.w,text,size);}
  for(std::size_t row=0;row<lines.size();++row)
   Text(area.x,area.y+float(row)*(size+leading),lines[row],size,color);
 }
 void Triangle(Point a,Point b,Point c,Color tint) { r.DrawHudTriangle(P(a.x,a.y),P(b.x,b.y),P(c.x,c.y),tint); }
 void Line(float x,float y,float tx,float ty,float width,Color tint) {
  const float length=std::hypot(tx-x,ty-y); if (length<.01f) return;
  const float dx=-(ty-y)*width*.5f/length,dy=(tx-x)*width*.5f/length;
  Triangle({x+dx,y+dy},{tx+dx,ty+dy},{tx-dx,ty-dy},tint);
  Triangle({x+dx,y+dy},{tx-dx,ty-dy},{x-dx,y-dy},tint);
 }
 void Oval(float x,float y,float rx,float ry,Color color) {
  const auto& points=CirclePoints<24>();
  for (int i=0;i<24;++i) {
   const auto a=points[i],b=points[i+1];
   Triangle({x,y},{x+a.x*rx,y+a.y*ry},{x+b.x*rx,y+b.y*ry},color);
  }
 }
 void Ring(float x,float y,float radius,Color tint,float width=1) {
  const auto& points=CirclePoints<32>();
  for (int i=0;i<32;++i) {
   const auto a=points[i],b=points[i+1];
   Line(x+a.x*radius,y+a.y*radius,x+b.x*radius,y+b.y*radius,width,tint);
  }
 }
 void Diamond(float x,float y,float rx,float ry,Color tint) {
  Triangle({x,y-ry},{x+rx,y},{x,y+ry},tint); Triangle({x,y-ry},{x,y+ry},{x-rx,y},tint);
 }
 void Scroll(float x,float y,float side=1,float scale=1) {
  static const auto curve=[] {
   std::array<DirectX::XMFLOAT3,22> result{};
   for (int i=1;i<=22;++i) {
    const float t=i/22.f,angle=t*7.2f;
    result[i-1]={std::sin(angle),1-std::cos(angle),(1-t)*14};
   }
   return result;
  }();
  Point previous{x,y};
  for (const auto& sample : curve) {
   const float rad=sample.z*scale;
   Point p{x+side*(sample.x*rad),y+sample.y*rad};
   Line(previous.x,previous.y,p.x,p.y,2*scale,{.22f,.30f,.14f,1});
   Line(previous.x,previous.y-1,p.x,p.y-1,.6f*scale,{.51f,.49f,.25f,.8f}); previous=p;
  }
 }
 void Window(Rect a) {
  RectFill({a.x+4,a.y+6,a.w,a.h},{0,0,0,.55f});
  Skin(a,28);
  // Keep the antique frame, but quiet the leather behind body text.
  Gradient({a.x+11,a.y+11,a.w-22,a.h-22},{.028f,.022f,.017f,.62f},{.012f,.015f,.014f,.81f});
  Line(a.x+17,a.y+17,a.x+a.w-17,a.y+17,1,{.67f,.52f,.30f,.35f});
  // Restrained inset stitching and metal corner studs leave the content clear.
  for(float side:{0.f,1.f}) {
   const float x=a.x+8+side*(a.w-16);
   for(float y=a.y+34;y<a.y+a.h-28;y+=24)
    Line(x,y,x,y+4,1,{.52f,.40f,.23f,.65f});
   for(float end:{0.f,1.f}) {
    const float y=a.y+9+end*(a.h-18);
    RectFill({x-2,y-2,4,4},{.67f,.51f,.27f,1});
    RectFill({x-1,y-1,2,1},{.91f,.75f,.44f,1});
   }
  }
 }
 void Banner(Rect a,const std::string& label,float size=18,bool literal=false) {
  Skin(a,std::min(20.f,a.h*.48f));
  RectFill({a.x+12,a.y+5,a.w-24,a.h-10},{.25f,.10f,.035f,.45f});
  Center(a.x+14,a.y+(a.h-size)*.5f-2,a.w-28,label,size,{1,.88f,.61f,1},literal);
 }
 void EmptySlot(Rect a) {
  Skin(a,10,{.46f,.44f,.38f,1});
  Gradient({a.x+4,a.y+4,a.w-8,a.h-8},{.005f,.008f,.006f,.78f},{.04f,.034f,.025f,.60f});
  Diamond(a.x+a.w*.5f,a.y+a.h*.5f,2,3,{.43f,.35f,.21f,.35f});
 }
 void Alcove(Rect a) {
  Skin(a,18);
  Art({a.x+6,a.y+6,a.w-12,a.h-12},Renderer::UiArt::Hall,{.32f,0,.67f,1},{.66f,.69f,.72f,1});
  Oval(a.x+a.w*.5f,a.y+a.h-28,a.w*.28f,9,{.005f,.008f,.01f,.6f});
 }
 void Parchment(Rect a) {
  Frame(a,{.66f,.52f,.32f,1},{.30f,.21f,.11f,1});
  Gradient({a.x+4,a.y+4,a.w-8,a.h-8},{.83f,.74f,.54f,1},{.68f,.55f,.35f,1});
  for (int i=0;i<90;++i) {
   const float x=a.x+7+std::fmod(i*71.71f,a.w-14),y=a.y+7+std::fmod(i*43.31f,a.h-14);
   Line(x,y,std::min(a.x+a.w-7,x+3+i%11),y,.6f,{.30f,.20f,.10f,.13f});
  }
  for (int i=0;i<6;++i) {
   RectFill({a.x+4+i,a.y+4,1,a.h-8},{.24f,.15f,.065f,.12f});
   RectFill({a.x+a.w-5-i,a.y+4,1,a.h-8},{.24f,.15f,.065f,.10f});
  }
 }
 // Painted armor crest with a live level/threat medallion.
 void Portrait(float x,float y,const HudSnapshot& s,const HudActor* enemy=nullptr,int friendly=-1) {
  Skin({x-29,y-29,58,59},17);
  Gradient({x-24,y-24,48,47},{.16f,.20f,.22f,1},{.025f,.035f,.045f,1});
  const auto p=P(x-24,y-24);
  const float modelScale=!enemy && friendly<0?visual::ModelScale(CharacterOutfit::From(s.Items(),s.Class(),s.Look()).model):1.f;
  if(r.BeginPortrait(p.x,p.y,48*layout.scale/r.Width(),47*layout.scale/r.Height(),enemy && enemy->Beast()?.65f:1.f,false,modelScale)) {
   if(enemy && enemy->kind==rpg::EnemyKind::Dummy) {
    r.DrawMesh(visual::Mesh::Sphere,{0,1.9f,0},{.4f,.45f,.35f},{.61f,.49f,.28f,1},visual::Material::Cloth);
    r.DrawMesh(visual::Mesh::Torso,{0,1.3f,0},{.85f,.75f,.4f},{.6f,.49f,.29f,1},visual::Material::Cloth);
   } else if((enemy && enemy->kind!=rpg::EnemyKind::Trainer) || friendly==0 || friendly==2) {
    const auto asset=friendly==0?authored::Asset::Guardian:friendly==2?authored::Asset::Mage:
     enemy->kind==rpg::EnemyKind::Wolf?authored::Asset::Wolf:enemy->kind==rpg::EnemyKind::Boar?authored::Asset::Boar:enemy->kind==rpg::EnemyKind::Wraith?authored::Asset::Revenant:
     enemy->kind==rpg::EnemyKind::Captain || enemy->kind==rpg::EnemyKind::Reaver?authored::Asset::Orc:authored::Asset::Skeleton;
    r.DrawAnimatedAsset(asset,{enemy && enemy->Beast()?-.18f:0,enemy && enemy->Beast()?.52f:0,enemy && enemy->Beast()?-.35f:0},enemy && enemy->Beast()?.35f:0,0,0,0,0,0,
      {1,1,1,1},{},enemy?presentation::FrontierLook(*enemy):atlas::Frontier::Count);
   } else {
    auto outfit=CharacterOutfit::From(s.Items(),s.Class(),s.Look());
    if(friendly>=0 || enemy) {outfit=CharacterOutfit{};outfit.weapon=false;outfit.helm=false;outfit.classId=friendly==1?rpg::ClassId::Scout:rpg::ClassId::Paladin;}
    if(friendly>=0 && unsigned(friendly)<residentAppearances.size()) {
     outfit.face=residentAppearances[friendly].face;outfit.appearance=residentAppearances[friendly].colors;
    } else if(enemy) {outfit.face=HumanFace::Broad;outfit.appearance={0,1,0};}
    DrawCharacter(r,{0,0},0,0,{s.ClassInfo().color[0],s.ClassInfo().color[1],s.ClassInfo().color[2],1},0,0,outfit,animation::Idle(0));
   }
   r.EndPortrait();
  }
  Oval(x,y+25,12,10,{.07f,.055f,.035f,1}); Ring(x,y+25,10,gold);
  Center(x-11,y+17,22,friendly>=0?"+":enemy?enemy->kind==rpg::EnemyKind::Dummy?"T":"!":std::to_string(s.Level()),12);
 }
 void CooldownSweep(Rect a,float fraction) {
  const float end=std::clamp(fraction,0.f,1.f)*6.2831853f;
  const Point center{a.x+a.w*.5f,a.y+a.h*.5f};
  const auto edge=[&](float angle) {
   float x=std::sin(angle),y=-std::cos(angle),m=std::max(std::abs(x),std::abs(y));
   return Point{center.x+x/m*a.w*.5f,center.y+y/m*a.h*.5f};
  };
  for (float from=0;from<end;from+=.09817477f)
   Triangle(center,edge(from),edge(std::min(end,from+.09817477f)),{.006f,.012f,.025f,.70f});
  if(fraction>0 && fraction<1) {
   const auto boundary=edge(end);
   Line(center.x,center.y,boundary.x,boundary.y,1,{.94f,.78f,.43f,.60f});
  }
 }
 void Vitality(Rect a,float fraction,float trail) {
  // Faceted brass housing, with clipped green glass and a separate damage tail.
  const float bevel=std::min(a.h*.5f,10.f),mid=a.y+a.h*.5f;
  const Point edge[]={{a.x,mid},{a.x+bevel,a.y},{a.x+a.w-bevel,a.y},{a.x+a.w,mid},
    {a.x+a.w-bevel,a.y+a.h},{a.x+bevel,a.y+a.h}};
  for(int i=0;i<6;++i)Triangle({a.x+a.w*.5f,mid},edge[i],edge[(i+1)%6],{.055f,.075f,.035f,1});
  for(int i=0;i<6;++i)Line(edge[i].x,edge[i].y,edge[(i+1)%6].x,edge[(i+1)%6].y,1.5f,
    i<3?Color{.65f,.57f,.29f,1}:Color{.22f,.18f,.085f,1});
  const auto fill=[&](float amount,bool lost) {
    const float width=(a.w-8)*std::clamp(amount,0.f,1.f);
    for(int band=0;band<8;++band) {
      const float t=(band+.5f)/8,dy=3+(a.h-6)*band/8,dh=(a.h-6)/8;
      const float inset=3+std::abs(2*t-1)*std::max(0.f,bevel-3);
      const float right=std::min(a.w-inset,4+width);
      if(right<=inset)continue;
      const float light=band<3?.62f+.13f*band:1-(band-2)*.14f;
      RectFill({a.x+inset,a.y+dy,right-inset,dh+.1f},lost?Color{.80f*light,.49f*light,.16f*light,1}:
        Color{.44f*light,.70f*light,.16f*light,1});
    }
  };
  fill(trail,true);fill(fraction,false);
  Line(a.x+bevel+2,a.y+3,a.x+a.w-bevel-2,a.y+3,1,{.82f,.90f,.53f,.48f});
 }
 void ExpiryBorder(Rect a,float seconds,Color color) {
  if(!std::isfinite(seconds)||seconds<=0)return;
  // This explicitly marks the final three seconds, not an invented full
  // duration for a debuff first observed halfway through its lifetime.
  float left=std::clamp(seconds/3.f,0.f,1.f)*2*(a.w+a.h);
  if(seconds<3)color.w*=.65f+.35f*std::cos(seconds*9.f);
  const Point corners[]={{a.x,a.y},{a.x+a.w,a.y},{a.x+a.w,a.y+a.h},{a.x,a.y+a.h},{a.x,a.y}};
  for(int edge=0;edge<4 && left>0;++edge) {
   const auto p=corners[edge],q=corners[edge+1];const float length=edge%2?a.h:a.w,t=std::min(1.f,left/length);
   Line(p.x,p.y,p.x+(q.x-p.x)*t,p.y+(q.y-p.y)*t,1.5f,color);left-=length;
  }
 }
};
// A section owns its render transform and returns all generated input regions
// to the outer 1280x720 canvas. Pointer state is restored before any other panel.
struct HudSection {
 Canvas& canvas;std::vector<Region>& regions;float& mouseX;float& mouseY;
 Layout previous;HudTransform transform;std::size_t first;float px,py;
 HudSection(Canvas& c,std::vector<Region>& r,float& mx,float& my,HudTransform t):
   canvas(c),regions(r),mouseX(mx),mouseY(my),previous(c.layout),transform(t),first(r.size()),px(mx),py(my) {
   c.layout.x+=t.x*c.layout.scale;c.layout.y+=t.y*c.layout.scale;c.layout.scale*=t.scale;
   mx=(mx-t.x)/t.scale;my=(my-t.y)/t.scale;
 }
 ~HudSection(){for(std::size_t n=first;n<regions.size();++n)regions[n].rect=transform.Map(regions[n].rect);
   canvas.layout=previous;mouseX=px;mouseY=py;}
 HudSection(const HudSection&)=delete;
 HudSection& operator=(const HudSection&)=delete;
};
std::string ItemTypeLabel(const rpg::ItemInfo& info) {
 return info.slot==rpg::GearSlot::Weapon?std::string(info.type)+(info.id==Item::Watchguard?" / Uncommon":" / Common"):info.type;
}
void PaintedIcon(Canvas& c,Rect rect,int tile,float alpha=1) {
 if(tile<0 || tile>=25) return;
 c.Art(rect,Renderer::UiArt::Icons,IconUv(tile),{1,1,1,alpha});
}
void Icon(Canvas& c,Rect rect,Item item,float alpha=1,rpg::ClassId id=rpg::ClassId::Warrior) {
 if(item==Item::None) return;
 int tile=-1;
 if(item==Item::Starter || item==Item::Watchguard) tile=int(rpg::WeaponFor(id).form);
 else if(item>=Item::Potion && item<=Item::Cloak) tile=11+int(item)-int(Item::Potion);
 PaintedIcon(c,rect,tile,alpha);
}
void ClassSigil(Canvas& c,Rect rect,rpg::ClassId id,float alpha=1) {
 PaintedIcon(c,rect,int(rpg::WeaponFor(id).form),alpha);
}
void AbilityArtwork(Canvas& c,Rect rect,int ability,rpg::ClassId id=rpg::ClassId::Warrior,float alpha=1) {
 const auto art=SpellArtwork(id,ability);
 if(art.tile>=0) {
   c.Art(rect,art.priest?Renderer::UiArt::PriestSpells:art.combat?Renderer::UiArt::CombatSpells:Renderer::UiArt::ClassSpells,art.Uv(),{1,1,1,alpha});return;
 }
 if(ability==2) PaintedIcon(c,rect,22,alpha);
 else if(ability==3) {
  if(rpg::ClassHealer(id)) PaintedIcon(c,rect,23,alpha);
  else if(id==rpg::ClassId::Scout) PaintedIcon(c,rect,22,alpha);
  else Icon(c,rect,Item::Shield,alpha,id);
 }
 else if(ability>=5) {
  ClassSigil(c,rect,id,alpha);
  if(ability>=8) {
   const Color accent=id==rpg::ClassId::Mage?(ability==8?Color{.5f,.85f,1,alpha}:Color{1,.45f,.17f,alpha}):Color{gold.x,gold.y,gold.z,alpha};
   for(int n=0;n<(ability==8?3:1);++n)
    c.Line(rect.x+4+n*5.f,rect.y+rect.h-5,rect.x+rect.w-4,rect.y+4+n*5.f,2,accent);
   c.Text(rect.x+rect.w-13,rect.y+rect.h-14,ability==8?"V":ability==9?"VIII":ability==10?"VI":"X",9,{ink.x,ink.y,ink.z,alpha});
  }
  if(ability==6) for(float side:{0.f,1.f}) {
   const float x=rect.x+2+side*(rect.w-4);
   c.Line(x,rect.y+2,x,rect.y+rect.h-2,1.5f,{gold.x,gold.y,gold.z,alpha});
   c.Line(rect.x+2,rect.y+2+side*(rect.h-4),rect.x+rect.w-2,rect.y+2+side*(rect.h-4),1.5f,{gold.x,gold.y,gold.z,alpha});
  }
 }
 else if(ability==4) PaintedIcon(c,rect,11,alpha);
 else if(ability==1 && (id==rpg::ClassId::Warrior || id==rpg::ClassId::Paladin || id==rpg::ClassId::Demonologist)) PaintedIcon(c,rect,24,alpha);
 else {
  PaintedIcon(c,rect,int(rpg::WeaponFor(id).form),alpha);
  if(ability==1) {
   c.Line(rect.x+3,rect.y+4,rect.x+rect.w-3,rect.y+4,2,{gold.x,gold.y,gold.z,alpha});
   c.Line(rect.x+3,rect.y+8,rect.x+rect.w-3,rect.y+8,1,{gold.x,gold.y,gold.z,alpha});
  }
 }
}
void TalentIcon(Canvas& c,Rect rect,int index,float alpha=1,rpg::ClassId id=rpg::ClassId::Warrior) {
 if(rpg::ValidTalent(rpg::Talent(index)) && (rpg::AdvancedClass(id) || id==rpg::ClassId::Priest)) {
   const int row=index/3,branch=index%3;
   constexpr int offense[]{0,1,6,7,1,6};
   const int ability=branch==0?offense[row]:branch==1 && (row==2 || row==5)?2:3;
   const auto art=SpellArtwork(id,ability);
   c.Art(rect,art.priest?Renderer::UiArt::PriestSpells:art.combat?Renderer::UiArt::CombatSpells:Renderer::UiArt::ClassSpells,art.Uv(),{1,1,1,alpha});
   // A milestone is a passive enhancement of its class action, not generic Mend.
   // Small engraved pips distinguish depth without obscuring the existing art.
   for(int n=0;n<=row;++n)c.Diamond(rect.x+4+n*(rect.w-8)/6,rect.y+rect.h-3,1.5f,1.5f,{.95f,.78f,.42f,alpha});
   return;
 }
 if(id!=rpg::ClassId::Warrior && index%3==0) {ClassSigil(c,rect,id,alpha);return;}
 if (index==int(rpg::Talent::Pursuit)) {
  AbilityArtwork(c,rect,2,id); return;
 }
 if (index%3!=2) {
  Icon(c,rect,index%3==0?(index<3?Item::Starter:Item::Watchguard):Item::Shield,alpha);
  return;
 }
 PaintedIcon(c,rect,23,alpha);
 if(index>=3) c.Line(rect.x+4,rect.y+rect.h-3,rect.x+rect.w-4,rect.y+rect.h-3,2,{.88f,.76f,.45f,alpha});
}
Point MapPoint(Rect a,rpg::Vec2 p) { const float depth=rpg::WorldMap::surveyDepth,span=depth*a.w/a.h;
 return {a.x+(p.x+span*.5f)/span*a.w,a.y+(.5f-p.z/depth)*a.h}; }
void Atlas(Canvas& c,const HudSnapshot& sim,Rect a,bool compact,bool waypoint,rpg::Vec2 pin,const NavigationRoute& route) {
 if (compact) {
  const auto p=c.P(a.x,a.y);
  c.r.DrawRoundMapArtwork(p.x,p.y,a.w*c.layout.scale/c.r.Width(),a.h*c.layout.scale/c.r.Height());
 } else {
 c.RectFill(a,{.88f,.80f,.63f,1});
 const float width=a.h*rpg::WorldMap::surveyWidth/rpg::WorldMap::surveyDepth;
 const auto top=c.P(a.x+(a.w-width)*.5f,a.y);
 c.r.DrawMapArtwork(top.x,top.y,width*c.layout.scale/c.r.Width(),a.h*c.layout.scale/c.r.Height());
 }
 const Color mapInk{.29f,.25f,.17f,1};
 const auto lettering=[&](float x,float y,const std::string& text,float size) {
  const auto p=c.P(x,y);
  c.r.DrawText(p.x,p.y,text,mapInk,size*c.layout.scale/12);
 };
 if (!compact) {
  // A paper sheet with ink rules and marginal annotations; world projection is unchanged.
  for (float inset : {4.f,7.f}) {
   const Color rule{.40f,.32f,.20f,inset==4?.65f:.30f};
   c.Line(a.x+inset,a.y+inset,a.x+a.w-inset,a.y+inset,.7f,rule);
   c.Line(a.x+inset,a.y+a.h-inset,a.x+a.w-inset,a.y+a.h-inset,.7f,rule);
   c.Line(a.x+inset,a.y+inset,a.x+inset,a.y+a.h-inset,.7f,rule);
   c.Line(a.x+a.w-inset,a.y+inset,a.x+a.w-inset,a.y+a.h-inset,.7f,rule);
  }
  lettering(a.x+15,a.y+a.h*.54f,"Astral dock",14);
  const auto dock=MapPoint(a,{(rpg::WorldMap::dockMin.x+rpg::WorldMap::dockMax.x)*.5f,
    (rpg::WorldMap::dockMin.z+rpg::WorldMap::dockMax.z)*.5f});
  c.Line(a.x+92,a.y+a.h*.54f+12,dock.x-9,dock.y+8,.65f,{.40f,.32f,.20f,.65f});
  lettering(a.x+a.w-94,a.y+a.h*.48f,"Training\ngrounds",14);
  const auto post=MapPoint(a,rpg::WorldMap::trainingPost);
  c.Line(post.x+12,post.y,a.x+a.w-103,a.y+a.h*.48f+17,.65f,{.40f,.32f,.20f,.65f});
  const std::pair<const char*,rpg::Vec2> labels[]={{"THE ASHEN PASS",{0,77}},
    {"THE SIGNAL HILLS",{-45,60}},{"THE EASTERN OBSERVATORY",{42,66}},{"DAWNWATCH VILLAGE",{0,-23}},
    {"THE WEATHERED HEATH",{12,-58}},{"THE MISTWARD RIDGE",{-78,-113}},
    {"THE IRON COURT",{80,-122}},{"THE BROKEN CARAVAN ROAD",{-30,-122}}};
  for (const auto& label : labels) {
   const auto p=MapPoint(a,label.second);
   const float width=c.Width(label.first,11),x=std::clamp(p.x-width*.5f,a.x+10,a.x+a.w-width-10),y=p.y;
   c.RectFill({x-4,y-2,width+8,18},{.90f,.83f,.66f,.92f});
   lettering(x,y,label.first,11);
   c.Line(x,y+14,x+width,y+14,.65f,{.40f,.32f,.20f,.45f});
  }
  const float x=a.x+20,y=a.y+a.h-34,span=5*a.h/rpg::WorldMap::surveyDepth;
  c.Line(x,y,x+span,y,1,mapInk);
  for (float t : {0.f,.5f,1.f}) c.Line(x+span*t,y-3,x+span*t,y+3,.8f,mapInk);
  lettering(x,y+5,"0",10); lettering(x+span-14,y+5,"5 m",10);
 }
 // Ink dots follow the same clearance-tested polyline as the walking guide.
 // Clip each dot to the paper/round minimap rather than leaking into its frame.
 if(route.Status()==NavigationRoute::State::Travelling) {
  auto previous=MapPoint(a,sim.Player());float carry=0;int budget=1024;
  const float spacing=compact?3.5f:7.f,radius=compact?.8f:1.7f;
  for(const auto point:route.Points()) {
   const auto next=MapPoint(a,point);const float length=std::hypot(next.x-previous.x,next.y-previous.y);
   if(length>.001f) {
    for(;carry<length && budget>0;carry+=spacing,--budget) {
     const float t=carry/length,x=previous.x+(next.x-previous.x)*t,y=previous.y+(next.y-previous.y)*t;
     if(!a.Contains(x-radius,y-radius) || !a.Contains(x+radius,y+radius) ||
       (compact && std::hypot(x-a.x-a.w*.5f,y-a.y-a.h*.5f)>a.w*.5f-4))continue;
     c.Oval(x,y,radius+1,radius+1,{.24f,.18f,.10f,.95f});
     c.Oval(x,y,radius,radius,waypoint?Color{.39f,.70f,.83f,1}:Color{.95f,.76f,.37f,1});
    }
    carry-=length;
   }
   previous=next;if(budget<=0)break;
  }
 }
 const auto marker=[&](rpg::Vec2 position,Color tint,float radius) {
  const auto p=MapPoint(a,position); c.Oval(p.x,p.y,radius+1,radius+1,{.08f,.12f,.13f,1}); c.Oval(p.x,p.y,radius,radius,tint);
 };
 for (const auto& e : sim.Combatants()) if (e.health>0 || !e.looted)
  marker(e.position,e.health>0?Color{.72f,.20f,.15f,1}:gold,compact?2.f:4.f);
 marker(rpg::WorldMap::questGiver,{.98f,.77f,.25f,1},compact?3.f:5.f);
 marker(rpg::WorldMap::astralAnchor,{.59f,.38f,.84f,1},compact?3.f:5.f);
 marker(rpg::WorldMap::trainingPost,{.35f,.72f,.76f,1},compact?3.f:5.f);
 marker(rpg::WorldMap::quartermaster,{.95f,.57f,.22f,1},compact?3.f:5.f);
 for(int d=0;d<6;++d)if(sim.HuntState(d)==1 && rpg::HuntGather(d))for(int i=0;i<3;++i)if(!(sim.HuntMarks(d)&(1u<<i)))
  marker(rpg::population::Cache(d,i),{.35f,.69f,.88f,1},compact?2.f:4.f);
 for(const auto& npc:rpg::WorldMap::residents) {
  marker(npc.position,{.85f,.67f,.27f,1},compact?3.f:5.f);
  if(!compact) {const auto p=MapPoint(a,npc.position);lettering(p.x-36,p.y+9,npc.name,11);}
 }
 if(sim.SurveyActive()) for(unsigned i=0;i<rpg::WorldMap::surveySites.size();++i)
  marker(rpg::WorldMap::surveySites[i],sim.SurveyMask()&(1u<<i)?Color{.4f,.58f,.34f,1}:Color{.35f,.69f,.88f,1},compact?2.f:4.f);
 if(sim.ExpeditionActive()) for(int i=0;i<3;++i)
  marker(sim.ExpeditionSite(i),sim.ExpeditionMask()&(1u<<i)?Color{.4f,.58f,.34f,1}:Color{.95f,.55f,.22f,1},compact?3.f:5.f);
 if(sim.RitualActive()) marker(rpg::WorldMap::ritualSite,{.5f,.7f,.95f,1},compact?4.f:7.f);
 if(sim.CourtActive()) for(int i=0;i<3;++i)
   marker(rpg::WorldMap::courtSeals[i],sim.CourtSeals()&(1u<<i)?Color{.35f,.52f,.33f,1}:Color{.92f,.39f,.13f,1},compact?4.f:7.f);
 if(sim.Watch().defence.Secured()) {
   using B=rpg::AfterBell;
   const auto& job=sim.Watch().after;
   const float size=compact?3.5f:6.f;
   const Color aqua{.35f,.86f,1,1};
   if(job.Paid()) {
     marker(B::mill,aqua,size);
     if(!job.cargo.Done()) {
       marker(job.cargo.cart,{1,.8f,.2f,1},size+1);
       if(job.cargo.Road()) {
         marker(rpg::TimberRun::dock,aqua,size);
         for(int i=0;i<2;++i)if(!job.cargo.Loaded(i))marker(rpg::TimberRun::crate[i],{.61f,1,.6f,1},size);
       }
     }
   }
   else {
     if(job.Working() && job.wood)for(unsigned i=0;i<2;++i) {
       if(!job.Tied(i))marker(B::pier[i],job.Cold(i)?aqua:Color{1,.35f,.16f,1},size);
       if(job.wet==3 && !job.Tied(i) && job.tow!=i)marker(B::wreck[i],aqua,size);
     }
     if(job.Working() && !job.wood)for(unsigned i=0;i<3;++i)marker(B::lamps[i],i<job.lit?aqua:muted,size);
     marker(job.goal,{1,.8f,.2f,1},size+1);
   }
 }
 if(sim.Watch().raid.Paid() && !sim.Watch().defence.Secured()) {
   using D=rpg::VillageDefence;
   const auto& d=sim.Watch().defence;
   if(d.Dormant() || d.Report())marker(rpg::BrokenSeal::scout,{1,.87f,.35f,1},compact?4.f:6.f);
   if(d.Ready())marker(D::rally,{1,.77f,.17f,1},compact?4.f:7.f);
   if(d.Assault()) {
     for(const auto& p:D::winch)marker(p,{.46f,.85f,1,1},compact?3.f:5.f);
     for(const auto& a:sim.Combatants())if(D::Member(a.id) && a.health>0)
       marker(a.position,{1,.27f,.082f,1},D::Ram(a.id)?5.f:3.f);
   }
 }
 if(sim.Watch().night.Home() && !sim.Watch().raid.Paid()) {
   using R=rpg::BrokenSeal;
   const auto& r=sim.Watch().raid;
   const auto size=compact?3.5f:6.f;
   if(r.Waiting() || r.Report())marker(R::scout,{1,.87f,.35f,1},size);
   if(r.Searching()) {
     if(!r.Seal())marker(R::press,{.98f,.76f,.31f,1},size);
     if(!r.wick)marker(r.TrailGoal(),{.49f,.88f,1,1},size);
   }
   if(r.Marching() || r.Fighting())marker(r.Site(),{1,.35f,.13f,1},size);
 }
 if(sim.Watch().night.Active()) {
   const auto& run=sim.Watch().night;
   if(!compact)for(int i=1;i<=24;++i) {
     const float u=i/25.f;
     marker(rpg::NightCrossing::Path(u),u>run.u?Color{.48f,.86f,1,1}:muted,1.45f);
   }
   marker(run.Position(),{1,.78f,.2f,1},compact?4.f:6.f);
   marker(rpg::NightCrossing::exit,{.34f,.9f,.67f,1},compact?3.f:6.f);
   for(int i=0;i<2;++i)if(run.standing&(1u<<i))marker(rpg::NightCrossing::posts[i],{1,.25f,.06f,1},compact?2.f:4.f);
 } else if(sim.Watch().convoy.Started()) {
   const auto& cart=sim.Watch().convoy;
   if(!compact && !cart.Paid())for(int i=1;i<20;++i) {
     const float u=float(i)/20;
     marker(rpg::ReliefConvoy::Route(cart.ridge,u),u>cart.progress?Color{.34f,.78f,.86f,1}:muted,1.3f);
   }
   marker(rpg::ReliefConvoy::depot,{.57f,.9f,.67f,1},compact?3.f:6.f);
   if(!cart.Paid())marker(cart.Position(),{.36f,.91f,1,1},compact?4.f:6.f);
 }
 if(sim.Watch().north.Started()) {
   const auto& n=sim.Watch().north;
   marker(rpg::NorthRoad::signal,n.paid?Color{.34f,.78f,.86f,1}:Color{.94f,.57f,.23f,1},compact?3.f:6.f);
   if(n.Active() && !n.Clear() && !(n.fallen&1))marker(n.mark,{1,.84f,.33f,1},compact?4.f:6.f);
 }
 if(sim.Watch().Posted()) {
   if(sim.Watch().CanRing())marker(rpg::GateWatch::bell,{1,.45f,.2f,1},compact?3.f:6.f);
   marker(rpg::GateWatch::ledger,{.64f,.94f,.65f,1},compact?3.f:5.f);
 }
 if (sim.Watch().tracking || sim.TrackedHunt()>=0 || sim.AnchorState()!=rpg::AnchorQuest::Complete || sim.FrontierCompleted()<rpg::frontierQuestCount) {
  const auto p=MapPoint(a,sim.ObjectivePosition());
  c.Ring(p.x,p.y,compact?5.f:10.f,mapInk,compact?2.5f:3.5f);
  c.Ring(p.x,p.y,compact?5.f:10.f,{.98f,.85f,.40f,1},compact?1.f:2.f);
 }
 if (waypoint) {
  const auto p=MapPoint(a,pin); c.Line(p.x,p.y,p.x,p.y-12,2,{.15f,.30f,.49f,1});
  c.Triangle({p.x,p.y-12},{p.x+9,p.y-9},{p.x,p.y-5},{.18f,.48f,.80f,1});
 }
 const auto p=MapPoint(a,sim.Player()); const float angle=sim.Facing(),size=compact?5.f:8.f;
 const auto arrow=[&](float x,float y) -> Point { return {p.x+std::cos(angle)*x-std::sin(angle)*y,p.y+std::sin(angle)*x+std::cos(angle)*y}; };
 c.Oval(p.x,p.y,size+2,size+2,{.07f,.13f,.18f,.85f});
 c.Triangle(arrow(0,-size),arrow(-size*.65f,size*.7f),arrow(size*.65f,size*.7f),{.68f,.87f,1,1});
 if (!compact) {
  const float x=a.x+a.w-52,y=a.y+66;
  c.Ring(x,y,19,{.40f,.32f,.20f,.65f},.65f);
  for (int i=0;i<8;++i) {
   const float bearing=i*3.14159265f/4,radius=i%2?15.f:29.f;
   const Point tip{x+std::sin(bearing)*radius,y-std::cos(bearing)*radius};
   const Point left{x+std::sin(bearing-.35f)*6,y-std::cos(bearing-.35f)*6};
   const Point right{x+std::sin(bearing+.35f)*6,y-std::cos(bearing+.35f)*6};
   c.Triangle({x,y},left,tip,{.35f,.28f,.17f,.9f});
   c.Triangle({x,y},tip,right,{.71f,.59f,.38f,1});
   c.Line(left.x,left.y,tip.x,tip.y,.65f,mapInk);
   c.Line(right.x,right.y,tip.x,tip.y,.65f,mapInk);
  }
  lettering(x-5,y-49,"N",15); lettering(x+34,y-8,"E",11);
  lettering(x-4,y+31,"S",11); lettering(x-43,y-8,"W",11);
 }
}
}

void RenderLoading(Renderer& renderer,LoadingStage stage) {
 Canvas c(renderer);
 renderer.DrawHudRect(0,0,1,1,{.018f,.014f,.01f,1});
 c.Art({0,0,1280,720},Renderer::UiArt::Hall);
 c.Gradient({0,0,1280,300},{.01f,.008f,.006f,.92f},{.01f,.008f,.006f,0});
 c.Gradient({0,390,1280,330},{.01f,.008f,.006f,0},{.01f,.008f,.006f,.96f});
 c.Center(0,58,1280,"MEDITERRANEAN",40,{.86f,.79f,.64f,1});
 c.Center(0,115,1280,"T H E   D A W N W A T C H   C H R O N I C L E",13,ink);
 c.Window({270,466,740,186});
 c.Banner({390,449,500,38},"Beyond the weathered gates",22);
 const char* titles[]={"Preparing the island","Reading your chronicles","Tuning the instruments","Entering Dawnwatch"};
 const char* details[]={"Laying roads, raising the watch and preparing the journey.",
  "Gathering your heroes and their saved journeys.","Preparing the music and sounds of the frontier.",
  "Preparing the landscape and your first view of the world."};
 const unsigned index=std::min(unsigned(stage),3u);
 c.Center(290,503,700,titles[index],21,ink);
 c.Center(290,540,700,details[index],14,muted);
 for(unsigned i=0;i<4;++i) {
  const float x=412+115.f*i;
  if(i<3) c.Line(x+15,591,x+100,591,1,border);
  c.Frame({x,584,15,15},i<=index?Color{.48f,.31f,.10f,1}:dark,i==index?gold:border);
  if(i<=index) c.RectFill({x+5,589,5,5},i==index?ink:gold);
 }
 c.Center(290,620,700,"WASD  Travel     M  Atlas     J  Journal     Esc  Menu",12,gold);
 c.Center(0,681,1280,"Your chronicle awaits.",13,muted);
}

// Brass relief and inset enamel, using the current native UI materials. These
// small controls share their exact input bounds with the character-stage logic.
void CreationJewel(Canvas& c,Rect a,float hover,bool active=false,bool enabled=true) {
 const float x=a.x+a.w*.5f,y=a.y+a.h*.5f,r=std::min(a.w,a.h)*.48f;
 const float strength=enabled?1.f:.38f;
 c.Oval(x,y+2,r+1,r+1,{.012f,.014f,.015f,.85f});
 c.Oval(x,y,r,r,{.31f*strength,.24f*strength,.12f*strength,1});
 c.Ring(x,y,r-1,{.84f*strength,.67f*strength,.34f*strength,1},2);
 c.Ring(x,y,r-3,{.20f,.16f,.10f,1},1.5f);
 for(int layer=7;layer>=0;--layer) {
   const float t=float(layer)/7,rr=(r-4)*(0.35f+.65f*t);
   c.Oval(x,y-1-(1-t)*r*.21f,rr,rr,
     {(.025f+(1-t)*.06f)*strength,(.075f+(1-t)*.24f+hover*.07f)*strength,(.11f+(1-t)*.31f+hover*.08f)*strength,1});
 }
 c.Ring(x,y,r-5,{.16f,.39f,.43f,.7f},1);
 c.Oval(x-r*.2f,y-r*.38f,r*.25f,r*.10f,{.79f,.92f,.83f,.24f*strength});
 for(int n=0;n<8;++n) {
   const float angle=n*6.2831853f/8,rr=r-1;
   c.Oval(x+std::sin(angle)*rr,y+std::cos(angle)*rr,1.1f,1.1f,{.95f*strength,.79f*strength,.45f*strength,.8f});
 }
 if(active)c.Ring(x,y,r+1,{.94f,.81f,.48f,.75f},1.5f);
}
void CreationArrow(Canvas& c,Rect a,bool right,float hover,bool pressed,bool enabled=true) {
 const float strength=enabled?1.f:.35f;const auto tint=[&](Color color){color.x*=strength;color.y*=strength;color.z*=strength;return color;};
 const float x=a.x+a.w*.5f,y=a.y+a.h*.5f+(pressed?1.f:0.f),w=a.w*.45f,h=a.h*.45f;
 const auto diamond=[&](float inset,Color color){color=tint(color);c.Triangle({x-w+inset,y},{x,y-h+inset},{x+w-inset,y},color);
   c.Triangle({x-w+inset,y},{x+w-inset,y},{x,y+h-inset},color);};
 diamond(0,{.77f,.58f,.28f,1});diamond(2,{.20f,.16f,.08f,1});diamond(4,{.055f,.22f+hover*.08f,.29f+hover*.09f,1});
 c.Line(x-w+1,y,x,y-h+1,1.3f,tint(ink));c.Line(x,y-h+1,x+w-1,y,1.3f,tint(gold));
 const float sign=right?1.f:-1.f;c.Line(x-sign*3,y-5,x+sign*3,y,2,tint(ink));c.Line(x+sign*3,y,x-sign*3,y+5,2,tint(gold));
}
void CreationCrest(Canvas& c,Rect rect,rpg::ClassId id,float glow) {
 const float x=rect.x+rect.w*.5f,y=rect.y+rect.h*.5f;
 constexpr Point contour[]={{-.48f,-.40f},{-.29f,-.45f},{0,-.58f},{.29f,-.45f},{.48f,-.40f},{.42f,.23f},{0,.57f},{-.42f,.23f}};
 const auto shape=[&](float scale,Color color) {
   for(int n=0;n<8;++n){const auto a=contour[n],b=contour[(n+1)%8];
     c.Triangle({x,y},{x+a.x*rect.w*scale,y+a.y*rect.h*scale},{x+b.x*rect.w*scale,y+b.y*rect.h*scale},color);}
 };
 shape(1.08f,{.025f,.033f,.032f,1});shape(1,{.43f+.30f*glow,.40f+.23f*glow,.27f+.10f*glow,1});
 shape(.86f,{.09f,.14f,.15f,1});
 c.Art({x-rect.w*.33f,y-rect.h*.34f,rect.w*.66f,rect.h*.68f},Renderer::UiArt::Icons,
   IconUv(int(rpg::WeaponFor(id).form)),{.80f+.20f*glow,.82f+.18f*glow,.80f+.20f*glow,1});
 for(int n=0;n<8;++n){const auto a=contour[n],b=contour[(n+1)%8];
   c.Line(x+a.x*rect.w,y+a.y*rect.h,x+b.x*rect.w,y+b.y*rect.h,1,n<4?Color{.84f,.77f,.52f,.62f+.38f*glow}:Color{.24f,.22f,.13f,1});}
 c.Diamond(x,y-rect.h*.48f,2.8f,3.2f,{.47f,.76f,.79f,.6f+.4f*glow});
 c.Diamond(x,y+rect.h*.43f,2,2.5f,{.75f,.62f,.34f,1});
}
void RenderCharacterSelection(Renderer& renderer,const SelectionFrame& selection,SelectionLayout& result) {
 Canvas c(renderer);using C=CharacterSelection::Control;using Page=CharacterSelection::Page;using Status=CharacterSelection::Status;
 const auto page=selection.Screen();const bool roster=page==Page::Roster,customize=page==Page::Customize;
 const bool valid=!roster || selection.State()!=Status::Unreadable,saved=selection.State()==Status::Saved;
 const auto& hero=selection.Hero();const auto& info=hero.ClassInfo();
 renderer.DrawHudRect(0,0,1,1,{.017f,.016f,.014f,1});
 const auto& view=selection.PreviewStage();
 const float sky=view.lighting.sky,fire=view.lighting.fire;
 // One continuous painted backdrop. Pan towards the window as the camera
 // closes in. The dissolve uses the identical UV transform and exposure.
 const float crop=.072f*view.zoom;
 const auto hall=[&](Rect rect,float opacity) {
   const float u=1-2*crop;
   c.Art(rect,Renderer::UiArt::Hall,
     {crop+rect.x*u/1280,.66f*crop+rect.y*u/720,crop+(rect.x+rect.w)*u/1280,.66f*crop+(rect.y+rect.h)*u/720},
     {1-.12f*sky-.19f*fire,1-.02f*sky-.44f*fire,1-.48f*fire,opacity});
 };
 hall({0,0,1280,720},1);
 if(valid) {
   const auto& stageClass=rpg::DescribeClass(view.school);
   auto stage=CharacterSelection::StageBounds();
   stage.x-=170*view.zoom;stage.w+=340*view.zoom;stage.h+=100*view.zoom;
   // Leave the top row of rehearsal controls clear in close-up. Keep the
   // same framing when comparing hair with and without the helmet.
   if(customize) {
     const float inset=48.f*animation::SmoothStep((view.zoom-.65f)/.35f);
     stage.y+=inset;stage.h-=inset;
   }
   // Reserve vertical travel for the jump without cropping the landing.
   // The camera tracks the subject increasingly tightly towards face zoom.
   const float follow=1-animation::SmoothStep(view.zoom/.72f);
   // Move the camera back, keeping the viewport and its clipping planes
   // intact. Scaling both aim and distance preserves the floor projection.
   const float room=(view.motion.mode==StageMotion::Mode::Jump?.66f:
     view.motion.mode==StageMotion::Mode::Chain?.14f:0.f)*follow;
   const auto p=c.P(stage.x,stage.y);
   const float scale=visual::ModelScale(view.outfit.model);
   const auto head=selection.Body().pose.HeadPoint({0,1.76f,0});
   const float track=view.motion.mode!=StageMotion::Mode::Rest?animation::SmoothStep((view.zoom-.32f)/.62f):0;
   const float side=view.motion.side*follow-track*head.x,depth=-track*head.z;
   const float dx=side*std::cos(view.yaw)+depth*std::sin(view.yaw),dz=depth*std::cos(view.yaw)-side*std::sin(view.yaw);
   const float floorX=651-dx*stage.h/(2*std::tan(.285f)*(4.5f-dz));
   const float floorY=345+stage.h*1.05f/(2*std::tan(.285f)*(4.5f-dz));
   const float rise=view.motion.height;
   if(view.zoom<.5f)for(int ring=5;ring>0;--ring)
     c.Oval(floorX,floorY,ring*(15.f+rise*3)/(1+room),ring*2.6f,{.015f,.012f,.01f,.16f*(1-view.zoom*2)*view.opacity/(1+rise*2)});
   if(view.opacity>.001f && renderer.BeginPortrait(p.x,p.y,stage.w*c.layout.scale/renderer.Width(),stage.h*c.layout.scale/renderer.Height(),view.zoom,true,scale*(1+room),&view.lighting)) {
     DrawPreparedCharacter(renderer,{dx*scale,dz*scale},(rise*follow-track*(head.y-1.74f))*scale,view.yaw,{stageClass.color[0],stageClass.color[1],stageClass.color[2],1},view.outfit,selection.Body());
     if(view.effects)selection.RenderEffects(renderer);
     renderer.EndPortrait();
   }
   // Composite the same painted stage over the figure. This dissolves only
   // its presentation without touching meshes, facial shading or world shaders.
   if(view.opacity<1)hall(stage,1-view.opacity);
 }
 c.Gradient({0,0,1280,138},{.015f,.018f,.023f,.84f},{.015f,.018f,.023f,0});
 c.Gradient({0,588,1280,132},{.015f,.018f,.023f,0},{.015f,.018f,.023f,.92f});
 // Keep the stage open. Only text rails receive a translucent scrim.
 if(!customize)c.Gradient({22,156,302,438},{.018f,.025f,.028f,.84f},{.018f,.025f,.028f,.30f});
 if(!customize)c.Gradient({996,94,262,518},{.018f,.025f,.028f,.70f},{.018f,.025f,.028f,.38f});
 c.Skin({4,4,1272,712},20,{.85f,.87f,.86f,1},false);
 for(int side=0;side<2;++side) for(int ring=5;ring>0;--ring)
   c.Oval(393+side*413.f,356,ring*17.f,ring*26.f,{.68f,.40f,.17f,(.022f+.007f*std::sin(selection.Time()*1.7f+side))/5});
 for(int i=0;i<18;++i) {
   const float t=selection.Time(),x=328+std::fmod(i*91.f+t*(2+i%3),630.f),y=150+std::fmod(i*61.f-t*7+6000.f,430.f);
   c.Oval(x,y,1.1f,1.1f,{.95f,.76f,.43f,.09f+.08f*std::sin(t*.8f+i)});
 }
 c.Text(34,30,"MEDITERRANEAN",28,{.86f,.79f,.64f,1});
 c.Text(36,67,"T H E   D A W N W A T C H   C H R O N I C L E",10,muted);
 c.Center(360,28,570,roster?"YOUR CHARACTERS":selection.Restyling()?"CHANGE APPEARANCE":customize?"GIVE YOUR HERO AN IDENTITY":"CHOOSE YOUR CALLING",22,ink);
 c.Center(360,58,570,roster?"Dawnwatch  /  Local campaign":selection.Restyling()?info.name:customize?"II  /  Identity":"I  /  Calling",13,gold);
 c.Center(1004,74,244,customize?"Appearance":roster?"The company":"The eleven callings",16,ink);
 if(!valid)c.Center(326,353,650,"Character unavailable",22,muted);
 const auto button=[&](C control,const char* label) {
   const auto a=CharacterSelection::Bounds(control);const bool enabled=selection.Enabled(control),focused=selection.Focus()==control;
   const bool primary=control==C::Enter || control==C::Next || control==C::Confirm || control==C::Create;
   c.Button(a,enabled,focused,primary);
   if(primary) {
     c.Gradient({a.x+7,a.y+7,a.w-14,a.h-14},{.025f,.16f,.20f,1},{.012f,.045f,.055f,1});
     CreationJewel(c,{a.x+a.w-44,a.y+3,40,40},selection.Highlight(control),focused,enabled);
     const float x=a.x+a.w-25,y=a.y+23;
     c.Line(x-7,y,x-2,y+6,2,enabled?ink:muted);c.Line(x-2,y+6,x+9,y-7,2,enabled?gold:muted);
   }
   if(enabled)c.Gradient({a.x+5,a.y+4,a.w-10,a.h-8},{.96f,.72f,.36f,.16f*selection.Highlight(control)},{.6f,.36f,.12f,.025f*selection.Highlight(control)});
   c.Center(a.x+7,a.y+(a.h-17)*.5f-1+(selection.Pressed(control)?1.5f:0),a.w-(primary?54.f:14.f),label,primary?15.f:14.f,enabled?ink:muted);
 };
 // The bottom rail is shared by all three pages; hit rectangles never drift.
 c.Art({14,640,1252,64},Renderer::UiArt::Frame,{.27f,.28f,.72f,.71f},{.52f,.66f,.70f,.86f});
 c.Line(26,640,1254,640,1,{.68f,.58f,.36f,.8f});
 auto enteredName=selection.DraftName();while(!enteredName.empty() && enteredName.back()==' ')enteredName.pop_back();
 if(selection.Comparing()) {
   c.Gradient({526,563,248,38},{.016f,.042f,.053f,.96f},{.012f,.028f,.032f,.80f});
   c.Center(526,574,248,"Original appearance",15,gold);
 } else if(!customize || rpg::ValidCharacterName(enteredName))
   c.Center(410,578,460,roster && !saved?"An unclaimed calling":hero.Nickname(),18,ink,roster?saved:true);
 // A small equipment/view dock leaves the upper stage and the figure open.
 // Every icon has the same hit rectangle used by mouse, keyboard and hints.
 c.Gradient({412,607,446,39},{.025f,.065f,.075f,.65f},{.015f,.025f,.03f,.22f});
 c.Line(418,646,852,646,1,{.65f,.54f,.30f,.65f});
 const auto dock=[&](C control,bool active) {
   const auto r=CharacterSelection::Bounds(control);const bool enabled=selection.Enabled(control);
   CreationJewel(c,r,selection.Highlight(control),active || selection.Focus()==control,enabled);
   return Rect{r.x+8,r.y+8+(selection.Pressed(control)?1.f:0),r.w-16,r.h-16};
 };
 for(int i=0;i<3;++i) {
   const auto r=dock(C(int(C::Dress0)+i),int(selection.PreviewDress())==i);
   Icon(c,r,i==0?Item::Belt:i==1?Item::Tunic:Item::Shoulders,valid?1.f:.35f,hero.Class());
 }
 const auto close=dock(C::Closeup,selection.Closeup());
 c.Ring(close.x+10,close.y+10,7,valid?ink:muted,1.4f);c.Line(close.x+15,close.y+15,close.x+24,close.y+24,2,gold);
 AbilityArtwork(c,dock(C::Pose,false),rpg::ValidSpell(selection.PreviewAbility())?selection.PreviewAbility():0,hero.Class());
 const auto play=dock(C::Showcase,selection.Showcasing());
 if(selection.Showcasing()) {c.RectFill({play.x+6,play.y+5,4,17},gold);c.RectFill({play.x+16,play.y+5,4,17},gold);}
 else c.Triangle({play.x+7,play.y+4},{play.x+7,play.y+23},{play.x+23,play.y+13},gold);
 const auto reset=dock(C::ResetView,false);
 for(int i=0;i<12;++i) {
   const float a=.65f+i*.40f,b=a+.40f;
   c.Line(reset.x+13+std::sin(a)*8,reset.y+13-std::cos(a)*8,
     reset.x+13+std::sin(b)*8,reset.y+13-std::cos(b)*8,1.5f,gold);
 }
 c.Triangle({reset.x+15,reset.y+3},{reset.x+23,reset.y+7},{reset.x+15,reset.y+10},gold);
 CreationArrow(c,CharacterSelection::Bounds(C::Left),false,selection.Highlight(C::Left),selection.Pressed(C::Left),selection.Enabled(C::Left));
 CreationArrow(c,CharacterSelection::Bounds(C::Right),true,selection.Highlight(C::Right),selection.Pressed(C::Right),selection.Enabled(C::Right));
 c.Line(603,611,603,643,1,border);c.Line(797,611,797,643,1,border);
 const char* outfit=selection.PreviewDress()==CharacterSelection::Dress::Equipped?"Equipped outfit":selection.PreviewDress()==CharacterSelection::Dress::Travel?"Travel outfit":"Veteran outfit";
 c.Center(486,660,382,selection.Showcasing()?"Class showcase":outfit,14,gold);
 c.Center(486,682,382,selection.PreviewDress()==CharacterSelection::Dress::Equipped?"Drag to rotate / Wheel to zoom":"Outfit preview only; equipment is earned in the world.",11,muted);
 if(selection.PreviewAction()>=0) {
   c.Center(352,539,600,hero.Spell(selection.PreviewAbility()).name,13,gold);
   c.Center(352,557,600,selection.PreviewTiming().phase,10,muted);
 }
 if(roster) {
   if(valid) {
     ClassSigil(c,{34,184,52,52},hero.Class());c.FitText(98,186,216,saved?hero.Nickname():info.name,22,ink,saved);
     c.FitText(98,216,216,saved?"Level "+std::to_string(hero.Level()):"Choose a saved hero or create a new one",15,gold);
     c.FitText(34,258,280,info.role,14,muted);
     c.Line(34,294,314,294,1,border);
     c.Text(34,326,saved?"SAVED JOURNEY":"A NEW CHRONICLE",12,gold);
     c.Wrap(34,355,280,saved?"Continue this hero's expedition, equipment, talents and quest progress.":
       "Create a character: choose a class, customize your appearance and give your hero a name.",16,ink,5);
     if(selection.Changed())c.Wrap(34,424,280,"Save changed. Review the hero before entering.",13,gold,2);
     if(saved)button(C::Restyle,"Change appearance");
   } else {
     c.Wrap(34,195,280,"Unable to read this character",21,ink,2);
     c.Text(34,262,"The saved file has been kept.",14,gold);
     c.Wrap(34,328,280,"Refresh after restoring this save. Your other characters are still available, and you can create another hero.",15,ink,7);
   }
   button(C::Create,"Create character");button(C::Enter,"Enter World");button(C::Refresh,"Refresh [R]");button(C::Quit,"Exit game");
 } else {
   if(!customize){ClassSigil(c,{34,170,50,50},hero.Class());c.Text(98,175,info.name,23,ink);c.FitText(98,204,216,info.role,12,gold);}
   if(!customize) {
     using View=CharacterSelection::CallingView;const auto calling=selection.CallingScreen();
     for(int tab=0;tab<3;++tab) {
       const auto control=C(int(C::Overview)+tab);const auto r=CharacterSelection::Bounds(control);
       button(control,tab==0?"Overview":tab==1?"Battle arts":"Talent paths");
       if(int(calling)==tab)c.Line(r.x+6,r.y+r.h-4,r.x+r.w-6,r.y+r.h-4,2,gold);
     }
     if(calling==View::Overview) {
       c.Wrap(34,286,280,info.identity,17,ink,5);
       c.Line(34,402,314,402,1,border);
       const char* labels[]={"VITALITY","ARMOR","REACH"};
       const std::string values[]={std::to_string(int(hero.MaxHealth())),Number(hero.DamageReduction()),Number(info.range)+" m"};
       for(int stat=0;stat<3;++stat){const float x=34+94.f*stat;c.Center(x,420,90,labels[stat],10,gold);c.Center(x,439,90,values[stat],21,ink);}
       c.Text(34,487,hero.CombatStyleInfo().resource,15,gold);c.Wrap(34,512,280,hero.CombatStyleInfo().payoff,13,ink,4);
     } else if(calling==View::Arts) {
       const int selected=rpg::ValidSpell(selection.PreviewAbility())?selection.PreviewAbility():0;
       for(int i=0;i<selection.PreviewArtCount();++i) {
         const int ability=CharacterSelection::previewArts[i];const auto control=C(int(C::Art0)+i);const auto r=CharacterSelection::Bounds(control);
         c.Button(r,true,selection.Focus()==control || selection.Hover()==control,selected==ability);
         AbilityArtwork(c,{r.x+3,r.y+3,r.w-6,r.h-6},ability,hero.Class());
         c.Text(r.x+3,r.y+3,std::to_string(rpg::SpellLevel(ability)),10,ink);
       }
       const float lift=selection.PreviewArtCount()>7?44.f:0.f;
       c.Text(34,334+lift,"Select an art to see it in motion",11,muted);const auto spell=hero.Spell(selected);
       AbilityArtwork(c,{34,361+lift,44,44},selected,hero.Class());c.FitText(88,362+lift,226,spell.name,19,ink);
       c.Wrap(88,389+lift,226,spell.targeting,10,gold,2);c.Wrap(34,425+lift,280,spell.description,13,ink,selection.PreviewArtCount()>7?5:7);
       c.Line(34,561,314,561,1,border);c.Text(34,573,"CD "+Number(hero.AbilityCooldown(selected))+" s",11,gold);
       c.Text(174,573,spell.range>0?"Range "+Number(spell.range)+" m":"Self",11,gold);
       const auto timing=selection.PreviewTiming();
       c.RectFill({34,592,280,6},{.025f,.045f,.05f,1});
       const std::array<float,4> boundaries{0,timing.release,timing.follow,1};
       const std::array<Color,3> colors{{{.35f,.60f,.70f,1},{1,.82f,.40f,1},{.48f,.58f,.40f,1}}};
       for(int phase=0;phase<3;++phase) {
         const float start=boundaries[phase],end=std::min(boundaries[phase+1],timing.progress);
         if(end>start)c.RectFill({34+280*start,593,280*(end-start),4},colors[phase]);
       }
       for(float point:{timing.release,timing.follow})c.Line(34+280*point,590,34+280*point,600,1,gold);
       button(C::Replay,"Replay art");button(C::Stop,"Stop preview");
     } else {
       const int branch=selection.CallingBranch();
       for(int i=0;i<3;++i){const auto control=C(int(C::Branch0)+i);const auto r=CharacterSelection::Bounds(control);
         c.Button(r,true,selection.Focus()==control || selection.Hover()==control,i==branch);c.Center(r.x+4,r.y+8,r.w-8,info.branches[i],12,i==branch?ink:muted);}
       const int inspected=selection.InspectedTalent();unsigned path=0;
       for(int index=inspected;rpg::ValidTalent(rpg::Talent(index));index=int(hero.TalentDefinition(index).prerequisite))path|=1u<<index;
       // Draw the actual dependency graph, including the two branches from the
       // foundation. Row order is not a prerequisite chain.
       for(int row=0;row<6;++row) {
         const int index=row*3+branch;const int parent=int(hero.TalentDefinition(index).prerequisite);
         if(!rpg::ValidTalent(rpg::Talent(parent)) || parent%3!=branch)continue;
         const auto from=CharacterSelection::Bounds(C(int(C::Talent0)+parent/3)),to=CharacterSelection::Bounds(C(int(C::Talent0)+row));
         const bool active=(path&(1u<<index))!=0;
         c.Line(from.x+from.w*.5f,from.y+from.h,to.x+to.w*.5f,to.y,5,{.015f,.027f,.03f,1});
         c.Line(from.x+from.w*.5f,from.y+from.h,to.x+to.w*.5f,to.y,active?2.f:1.f,active?gold:Color{.31f,.40f,.41f,1});
         c.Diamond(to.x+to.w*.5f,to.y-5,3,4,active?gold:muted);
       }
       for(int row=0;row<6;++row) {
         const int index=row*3+branch;const auto talent=hero.TalentDefinition(index);
         const auto control=C(int(C::Talent0)+row);const auto r=CharacterSelection::Bounds(control);
         c.Button(r,true,selection.Hover()==control || selection.Focus()==control,index==inspected);
         TalentIcon(c,{r.x+9,r.y+5,34,32},index,1,hero.Class());
         c.RectFill({r.x-10,r.y+3,24,15},{.02f,.04f,.045f,.96f});c.Center(r.x-10,r.y+4,24,std::to_string(talent.level),11,gold);
         const float width=row==1 || row==2?132.f:228.f;
         const float x=std::clamp(r.x+r.w*.5f-width*.5f,34.f,314.f-width);
         c.RectFill({x,r.y+r.h+1,width,17},{.015f,.025f,.028f,.94f});
         c.Center(x,r.y+r.h+3,width,talent.name,11,index==inspected?gold:ink);
       }
     }
     button(C::Next,"Appearance & name");
   } else {
     c.Gradient({22,248,302,142},{.018f,.065f,.08f,.94f},{.018f,.035f,.043f,.75f});
     c.Skin({22,248,302,142},18,{.63f,.72f,.68f,1},false);
     CreationJewel(c,{34,255,54,54},selection.Highlight(C::Name),selection.Focus()==C::Name);
     ClassSigil(c,{45,266,32,32},hero.Class());c.FitText(102,265,204,info.name,22,ink);
     if(selection.Restyling()) {
       c.Text(102,295,"Level "+std::to_string(hero.Level()),13,gold);
       c.FitText(36,319,275,hero.Nickname(),21,ink,true);
       c.Wrap(36,350,271,"Your name, class and progress are preserved.",12,muted,2);
     } else {
     c.Text(102,295,"HERO'S NAME",11,gold);const auto a=CharacterSelection::Bounds(C::Name);
     c.Button(a,true,selection.Focus()==C::Name);const auto& name=selection.DraftName();
     const auto& edit=selection.NameSelection();const auto length=rpg::NameLength(name);
     const float size=18*std::min(1.f,(a.w-20)/std::max(1.f,c.Width(name,18,true)));
     std::array<float,21> advances{};
     for(std::size_t n=0;n<=length;++n)advances[n]=c.Width(name.substr(0,NameEditor::Byte(name,n)),size,true);
     result.advances=advances;result.measured=true;
     const bool editing=selection.Focus()==C::Name;
     if(editing && edit.Selected())c.RectFill({a.x+10+advances[edit.Begin()],a.y+7,advances[edit.End()]-advances[edit.Begin()],26},{.20f,.39f,.46f,.8f});
     if(name.empty())c.Text(a.x+10,a.y+10,"Enter a name",18,muted);
     else c.Text(a.x+10,a.y+10,name,size,ink,true);
     if(editing && std::fmod(selection.Time(),1.f)<.55f)c.Line(a.x+10+advances[edit.caret],a.y+8,a.x+10+advances[edit.caret],a.y+31,1.5f,ink);
     c.Text(262,297,std::to_string(length)+" / 20",10,muted);
     const bool nameReady=rpg::ValidCharacterName(name);
     if(!name.empty())c.Text(34,368,nameReady?"Name is ready":"At least one letter; no spaces at the ends.",12,nameReady?Color{.60f,.79f,.66f,1}:gold);
     if(editing)c.Wrap(34,402,280,"Ctrl+A selects / Ctrl+V pastes. Arrows move the cursor; Shift selects.",12,muted,4);
     }
     if(selection.Enabled(C::StudySeek) && selection.Focus()!=C::Name) {
       c.Gradient({22,393,302,57},{.02f,.06f,.08f,.92f},{.015f,.028f,.035f,.78f});
       if(view.motion.mode==StageMotion::Mode::Chain) {
         const auto& seq=view.motion.sequence;
         int selectionIndex=seq.Index();
         for(int i=0;i<3;++i)if(selection.Hover()==C(int(C::Beat0)+i))selectionIndex=i;
         c.FitText(34,399,278,hero.Spell(seq.beats[selectionIndex].ability).name,15,gold);
         c.FitText(34,424,278,"Select a skill to freeze the sequence.",12,muted);
       } else if(view.motion.reply>0) {
         c.FitText(34,399,278,view.motion.phase<(view.motion.moment+view.motion.reply)*.5f?
           "I   Intercept":"II   Riposte",15,gold);
         c.FitText(34,424,278,"Key pose switches between the two contacts.",12,muted);
       } else c.Wrap(34,400,278,view.motion.held?"Drag the timeline or click it and step with the arrow keys. Rotate to inspect the pose.":"Drag the gold timeline to freeze a pose. Change clothes and lighting at any time.",12,muted,3);
     }
     c.Gradient({22,453,302,130},{.018f,.052f,.066f,.93f},{.015f,.028f,.035f,.85f});
     c.Skin({22,453,302,130},16,{.68f,.72f,.68f,1},false);
     c.Center(34,466,278,"Preview lighting",13,gold);
     const auto tab=[&](C control,const char* text,bool active) {
       const auto r=CharacterSelection::Bounds(control);
       const float glow=selection.Highlight(control);
       c.Gradient(r,active?Color{.12f,.32f,.35f,.95f}:Color{.07f,.15f,.17f,.65f+.3f*glow},{.012f,.033f,.04f,.95f});
       const auto edge=active?gold:Color{.31f+.24f*glow,.35f+.24f*glow,.31f,.95f};
       c.Line(r.x,r.y,r.x+r.w,r.y,1,edge);
       c.Line(r.x,r.y+r.h-1,r.x+r.w,r.y+r.h-1,active?2.f:1.f,edge);
       c.Center(r.x+3,r.y+9+(selection.Pressed(control)?1:0),r.w-6,text,13,active || glow>.4f?ink:muted);
     };
     const char* takes[]={"At rest","Run cycle","Sidestep","Jump arc","Strike pose","Expression"};
     for(int i=0;i<6;++i)tab(C(int(C::StudyRest)+i),takes[i],int(view.motion.mode)==i);
     if(selection.Enabled(C::StudyQuick)) {
       tab(C::StudyQuick,"Quick strike",view.motion.mode==StageMotion::Mode::Quick);
       tab(C::StudyWard,view.outfit.classId==rpg::ClassId::Warrior?"Block & return":"Block stance",view.motion.mode==StageMotion::Mode::Ward);
       tab(C::StudyStagger,"Hit reaction",view.motion.mode==StageMotion::Mode::Stagger);
       tab(C::StudyChain,"Attack chain",view.motion.mode==StageMotion::Mode::Chain);
     }
     tab(C::StudyHold,view.motion.held?"Resume take":"Hold take",view.motion.held);
     tab(C::StudyTorso,"Torso",std::abs(view.zoom-.52f)<.04f);
     tab(C::StudyHelm,"Headgear",view.outfit.helm);
     if(selection.Enabled(C::StudySeek)) {
       const bool chain=view.motion.mode==StageMotion::Mode::Chain;
       const auto& seq=view.motion.sequence;
       bool atMoment=false;
       for(int i=0;i<view.motion.MarkerCount();++i)
         atMoment|=std::abs(view.motion.phase-view.motion.Marker(i))<.0001f;
       tab(C::StudyMoment,"Key pose",view.motion.held && atMoment);
       tab(C::StudySlow,"Speed x0.25",view.motion.slow);
       const auto track=CharacterSelection::Bounds(C::StudySeek);
       const float y=track.y+8,head=track.x+track.w*view.motion.phase;
       c.Line(track.x,y,track.x+track.w,y,4,{.014f,.019f,.021f,.95f});
       c.Line(track.x,y,head,y,2,gold);
       for(int i=0;i<=24;++i) {
         const float x=track.x+i*track.w/24.f,d=i%4==0?4.f:2.f;
         c.Line(x,y-d,x,y+d,1,x<=head?gold:muted);
       }
       for(int i=0;i<view.motion.MarkerCount();++i) {
         const float cue=track.x+track.w*view.motion.Marker(i);
         c.Line(cue,y-8,cue,y+8,2,ink);
         c.Diamond(cue,y-6,4,3,gold);
         if(!chain)continue;
         const auto control=C(int(C::Beat0)+i);
         const auto r=CharacterSelection::Bounds(control);
         const auto& beat=seq.beats[i];
         const bool active=seq.Index()==i && seq.tick>=beat.begin && seq.tick<beat.end;
         const float progress=animation::Unit(float(seq.tick-beat.begin)/(beat.end-beat.begin));
         if(i<2)c.Line(r.x+29,r.y+59,r.x+29,r.y+79,2,progress>=1?gold:border);
         c.Button(r,true,selection.Hover()==control || selection.Focus()==control,active);
         AbilityArtwork(c,{r.x+6,r.y+6,47,47},beat.ability,hero.Class());
         c.Diamond(r.x+4,r.y+5,11,11,active?gold:border);
         c.Center(r.x-6,r.y-2,20,std::to_string(i+1),12,ink);
         c.Line(r.x+4,r.y+56,r.x+4+51*progress,r.y+56,3,gold);
       }
       c.Diamond(head,y,6,6,gold);c.Diamond(head,y,3,3,view.motion.held?ink:Color{.13f,.44f,.48f,1});
     }
     const char* lights[]={"Great hall","Daylight","Firelight"};
     for(int i=0;i<3;++i)tab(C(int(C::LightHall)+i),lights[i],selection.LightPreset()==i);
     button(C::Compare,selection.Comparing()?"Original appearance":"Hold to compare");
     auto look=hero.Look();
     c.Gradient({22,98,302,136},{.026f,.087f,.099f,.96f},{.011f,.023f,.033f,.92f});
     c.Skin({22,98,302,136},16,{.68f,.72f,.68f,1},false);
     c.Center(34,111,278,"Portrait collection",16,gold);
     for(int index=0;index<6;++index) {
       auto control=C(int(C::Preset0)+index);
       const auto& preset=rpg::portrait::Preset(look.sex,index%5);
       rpg::Appearance neutral;neutral.sex=look.sex;neutral.dye=look.dye;
       neutral.hideCloak=look.hideCloak;neutral.hideHelm=look.hideHelm;
       const bool active=(index==5?neutral:preset.Apply(look))==look;
       tab(control,index==5?"Neutral face":preset.name,active);
       const auto r=CharacterSelection::Bounds(control);
       if(active)c.Diamond(r.x+r.w*.5f,r.y+r.h-5,4,3,gold);
     }
     c.Gradient({998,99,260,539},{.013f,.034f,.043f,.80f},{.016f,.029f,.032f,.86f});
     c.Skin({998,99,260,539},16,{.72f,.75f,.65f,1},false);
     c.Gradient({1004,108,248,111},{.025f,.11f,.14f,.84f},{.018f,.045f,.06f,.40f});
     for(const auto control:{C::Male,C::Female}) {
       const auto r=CharacterSelection::Bounds(control);
       const bool chosen=(look.sex==rpg::Sex::Female)==(control==C::Female);
       c.Button(r,true,selection.Hover()==control || selection.Focus()==control,chosen);
       c.Gradient({r.x+5,r.y+4,r.w-10,r.h-8},{.96f,.72f,.36f,.16f*selection.Highlight(control)},{.6f,.36f,.12f,.025f*selection.Highlight(control)});
       c.Center(r.x+5,r.y+10+(selection.Pressed(control)?1.f:0),r.w-10,control==C::Female?"Female":"Male",14,chosen?ink:muted);
       if(chosen)c.Line(r.x+8,r.y+r.h-4,r.x+r.w-8,r.y+r.h-4,2,gold);
     }
     const auto choice=[&](float y,const char* title,const auto& palette,int chosen,C first,C left,C right) {
       const bool authored=first==C::Skin0?look.pigments[rpg::Appearance::Skin]!=0:first==C::Hair0 && look.pigments[rpg::Appearance::Hair]!=0;
       const auto displayed=authored?rpg::portrait::Color(look,first==C::Skin0?rpg::Appearance::Skin:rpg::Appearance::Hair):palette[chosen];
       const Rect band{1004,y-46,248,82};
       c.Gradient({band.x,band.y,band.w,76},{.025f,.11f,.14f,.84f},{.018f,.045f,.06f,.40f});
       c.Line(1008,y-44,1250,y-44,1,{.44f,.64f,.63f,.7f});
       c.Line(1008,y+35,1250,y+35,1,{.44f,.38f,.25f,.7f});
       c.FitText(1012,y-29,132,title,13,ink);
       for(int index=0;index<rpg::Appearance::count;++index){const auto control=C(int(first)+index);const auto r=CharacterSelection::Bounds(control);const auto& swatch=palette[index];
         c.Button(r,true,selection.Hover()==control || selection.Focus()==control,!authored && index==chosen);
         c.RectFill({r.x+5,r.y+5,r.w-10,r.h-10},swatch.r==0?Color{info.color[0],info.color[1],info.color[2],1}:Color{swatch.r,swatch.g,swatch.b,1});
         c.Gradient({r.x+5,r.y+5,r.w-10,r.h-10},{1,.94f,.83f,.15f},{0,0,0,.3f});
         if(!authored && index==chosen)c.Line(r.x+4,r.y+r.h-3,r.x+r.w-4,r.y+r.h-3,2,gold);
       }
       for(const auto control:{left,right}) {
         const auto r=CharacterSelection::Bounds(control);const bool hovered=selection.Hover()==control || selection.Focus()==control;
         CreationArrow(c,r,control==right,hovered?1.f:selection.Highlight(control),selection.Pressed(control));
       }
       CreationJewel(c,{1180,y-42,40,40},0,true);
       if(authored)c.Diamond(1200,y-22,10,10,{displayed.r,displayed.g,displayed.b,1});
       else c.Center(1180,y-33,40,std::to_string(chosen+1),20,ink);
       c.Center(1035,y+24,184,displayed.name,10,ink);
     };
     const int appearancePage=selection.AppearancePage();
     for(int i=0;i<10;++i)tab(C(int(C::Colors)+i),rpg::portrait::tabs[i],appearancePage==i || (appearancePage==10 && i==4) || (appearancePage==11 && i==0));
     if(!appearancePage) {
       choice(278,"COMPLEXION",rpg::skinTones,look.skin,C::Skin0,C::SkinLeft,C::SkinRight);
       choice(364,"HAIR COLOR",rpg::hairColors,look.hair,C::Hair0,C::HairLeft,C::HairRight);
       choice(450,"TUNIC DYE",rpg::tunicDyes,look.dye,C::Dye0,C::DyeLeft,C::DyeRight);
       c.Wrap(1012,491,232,selection.Restyling()?"Apply changes to save this look. Cancel keeps your original appearance.":"Appearance is saved when you create the character.",12,muted,3);
       tab(C::Pigments,"Portrait pigments",false);
     }else {
       for(int row=0;row<rpg::portrait::Rows(appearancePage,look.sex);++row) {
         const float y=238.f+row*48;
         auto field=rpg::portrait::Bind(look,appearancePage,row);
         c.Gradient({1004,y-9,248,45},{.025f,.11f,.14f,.84f},{.018f,.045f,.06f,.40f});
         c.FitText(1012,y-5,130,field.label,13,ink);
         const int raw=field.value;
         const bool slider=field.Slider();
         std::string value=std::to_string(raw+(slider || appearancePage==11 || (appearancePage==7 && row<2)?0:1));
         const char* description=field.description;
         if(slider) {
           const auto control=C(int(C::Slider0)+row);const auto r=CharacterSelection::Bounds(control);
           const float left=r.x+5,right=r.x+r.w-5,mid=r.y+r.h*.5f;
           const float t=field.low==0?raw*.01f:(raw+100)*.005f;
           const float x=left+(right-left)*t,origin=field.low==0?left:(left+right)*.5f;
           c.Line(left,mid,right,mid,5,{.007f,.015f,.018f,1});
           c.Line(left,mid,right,mid,2,{.22f,.31f,.3f,1});
           if(std::abs(x-origin)>.1f)c.Line(origin,mid,x,mid,3,{.30f,.69f,.72f,1});
           for(int n=0;n<=4;++n){const float tick=left+(right-left)*n/4;c.Line(tick,mid-3,tick,mid+3,1,muted);}
           const float size=5+selection.Highlight(control)*1.5f;
           c.Diamond(x,mid,size,size+2,gold);c.Diamond(x,mid,size-2,size,selection.Pressed(control)?ink:Color{.06f,.38f,.45f,1});
         } else {
           const auto area=appearancePage==11?rpg::Appearance::Pigment(row):appearancePage==10 && row==2?rpg::Appearance::SecondIris:rpg::Appearance::Iris;
           const auto color=rpg::portrait::Color(look,area);
           const bool eye=appearancePage==11 || (appearancePage==1 && row==2) || (appearancePage==10 && (row==1 || row==2));
           if(eye)c.Oval(1019,y+21,6,6,{color.r,color.g,color.b,1});
           c.FitText(eye?1031.f:1012.f,y+15,111,description,12,muted);
         }
         c.Center(1176,y+7,42,value,14,gold);
         for(int direction=0;direction<2;++direction){const auto control=C(int(C::Detail0Minus)+row*2+direction);
           CreationArrow(c,CharacterSelection::Bounds(control),direction!=0,selection.Hover()==control || selection.Focus()==control?1.f:selection.Highlight(control),selection.Pressed(control));}
       }
     }
     if(appearancePage==11) {
       tab(C::Pigments,"Basic colors",false);
     }else if(appearancePage==4 || appearancePage==10) {
       if(appearancePage==10)c.Wrap(1012,483,232,"Heterochromia blends the second color into one eye.",12,muted,3);
       tab(C::IrisDetail,appearancePage==4?"Irises and pupils":"Eyes and brow",false);
     }else if(appearancePage==7) {
       c.Wrap(1012,489,232,"Blend the two faces. The second face takes over at 100%. Other edits stay in place.",13,muted,5);
     }else if(appearancePage==9) {
       const char* tip=look.hairstyle==6?"Shaved is selected. Use the left hairstyle arrow to bring back hair.":
         look.sex==rpg::Sex::Female?"Set brow color under Colors, Portrait pigments.":
         "Set independent brow and beard colors under Colors, Portrait pigments.";
       c.Wrap(1012,500,232,tip,13,muted,4);
     }else if(appearancePage>=2)c.Wrap(1012,535,232,"Drag a marker to shape the face. Use the wheel for fine adjustments.",12,muted,3);
     c.FitText(1045,595,169,rpg::portrait::titles[appearancePage],13,ink);
     c.Center(1060,619,140,std::to_string(appearancePage+1)+" / "+std::to_string(rpg::portrait::pages),10,muted);
     for(const auto control:{C::AppearancePrevious,C::AppearanceNext})CreationArrow(c,CharacterSelection::Bounds(control),control==C::AppearanceNext,
       selection.Hover()==control || selection.Focus()==control?1.f:selection.Highlight(control),selection.Pressed(control));
     const auto random=CharacterSelection::Bounds(C::RandomAppearance),undo=CharacterSelection::Bounds(C::UndoAppearance);
     CreationJewel(c,random,selection.Highlight(C::RandomAppearance),selection.Focus()==C::RandomAppearance);
     const float dx=random.x+22,dy=random.y+22+(selection.Pressed(C::RandomAppearance)?1.f:0.f);
     c.Triangle({dx-12,dy-7},{dx,dy-13},{dx+12,dy-7},{.89f,.74f,.43f,1});
     c.Triangle({dx-12,dy-7},{dx+12,dy-7},{dx,dy},{.77f,.61f,.30f,1});
     c.Triangle({dx-12,dy-7},{dx,dy},{dx,dy+13},{.67f,.47f,.20f,1});
     c.Triangle({dx-12,dy-7},{dx,dy+13},{dx-12,dy+6},{.67f,.47f,.20f,1});
     c.Triangle({dx,dy},{dx+12,dy-7},{dx+12,dy+6},{.92f,.78f,.43f,1});
     c.Triangle({dx,dy},{dx+12,dy+6},{dx,dy+13},{.92f,.78f,.43f,1});
     for(auto p:std::array<Point,5>{{{dx,dy-7},{dx-7,dy},{dx-4,dy+6},{dx+5,dy+3},{dx+8,dy-1}}})c.Oval(p.x,p.y,1.5f,1.5f,{.13f,.10f,.05f,1});
     const bool canUndo=selection.Enabled(C::UndoAppearance);CreationJewel(c,undo,selection.Highlight(C::UndoAppearance),selection.Focus()==C::UndoAppearance,canUndo);
     for(int n=0;n<13;++n){const float a=.7f+n*.34f,b=a+.34f;
       c.Line(undo.x+22-std::sin(a)*11,undo.y+22-std::cos(a)*11,undo.x+22-std::sin(b)*11,undo.y+22-std::cos(b)*11,1.6f,canUndo?gold:Color{.36f,.33f,.27f,1});}
     c.Triangle({undo.x+10,undo.y+11},{undo.x+10,undo.y+22},{undo.x+20,undo.y+18},canUndo?gold:Color{.36f,.33f,.27f,1});
     const auto redo=CharacterSelection::Bounds(C::RedoAppearance);
     const bool canRedo=selection.Enabled(C::RedoAppearance);
     CreationJewel(c,redo,selection.Highlight(C::RedoAppearance),selection.Focus()==C::RedoAppearance,canRedo);
     const auto redoInk=canRedo?gold:Color{.36f,.33f,.27f,1};
     for(int n=0;n<13;++n){const float a=.7f+n*.34f,b=a+.34f;
       c.Line(redo.x+22+std::sin(a)*11,redo.y+22-std::cos(a)*11,redo.x+22+std::sin(b)*11,redo.y+22-std::cos(b)*11,1.6f,redoInk);}
     c.Triangle({redo.x+34,redo.y+11},{redo.x+34,redo.y+22},{redo.x+24,redo.y+18},redoInk);
     button(C::Confirm,selection.Restyling()?"Apply changes":"Create character");
   }
   if(!selection.Restyling())button(C::Back,"< Back");
   button(C::Cancel,"Cancel");
 }
 if(roster) {
   const int selected=selection.SelectedProfile();
   if(!selection.ProfileCount())c.Paragraph({1014,170,222,130},"Your company is waiting for its first hero.",18,ink,4);
   for(int row=0;row<CharacterSelection::profilesPerPage;++row) {
     const int index=selection.ProfileOffset()+row;if(index>=selection.ProfileCount())break;
     const auto control=C(int(C::Profile0)+row);const auto a=CharacterSelection::Bounds(control);const auto& profile=selection.SavedProfile(index);
     const bool chosen=index==selected,ready=profile.status==Status::Saved;const float glow=chosen?1.f:selection.Highlight(control);
     c.Gradient(a,{.18f,.28f,.29f,.18f+.40f*glow},{.025f,.045f,.05f,.28f+.28f*glow});
     c.Line(a.x+6,a.y+a.h-1,a.x+a.w-5,a.y+a.h-1,1,chosen?gold:Color{.40f,.47f,.45f,.45f});
     if(chosen){c.Line(a.x+6,a.y+2,a.x+a.w-5,a.y+2,1,gold);c.Diamond(a.x+4,a.y+a.h*.5f,3,5,gold);}
     if(rpg::ValidClass(profile.school))CreationCrest(c,{a.x+a.w-43,a.y+7,38,38},profile.school,glow);
     c.FitText(a.x+12,a.y+8,181,ready?profile.name:"Character unavailable",17,ready?ink:muted,ready);
     c.FitText(a.x+12,a.y+31,181,ready?std::string(rpg::DescribeClass(profile.school).name)+" / Lv. "+std::to_string(profile.level):"Save needs attention",11,ready?gold:muted);
   }
   for(auto control:{C::PreviousProfiles,C::NextProfiles})CreationArrow(c,CharacterSelection::Bounds(control),control==C::NextProfiles,
     selection.Enabled(control)?selection.Highlight(control):0,selection.Pressed(control),selection.Enabled(control));
   c.Center(1048,582,156,std::to_string(selection.ProfileCount())+" / "+std::to_string(CharacterSelection::maxProfiles)+" characters",12,ink);
   c.Center(1048,599,156,std::to_string(selection.ProfileOffset()/CharacterSelection::profilesPerPage+1)+" / "+
     std::to_string(std::max(1,(selection.ProfileCount()+CharacterSelection::profilesPerPage-1)/CharacterSelection::profilesPerPage)),10,muted);
 }
 if(!customize && !roster)for(int i=0;i<int(rpg::ClassId::Count);++i) {
   const auto control=C(int(C::Class0)+i);const auto a=CharacterSelection::Bounds(control);
   const bool chosen=int(selection.SelectedClass())==i;
   const float glow=chosen?1.f:selection.Highlight(control);
   c.Gradient({a.x,a.y+3,a.w-26,a.h-6},{.35f,.46f,.45f,.035f+.26f*glow},{.025f,.05f,.06f,.12f+.19f*glow});
   c.Line(a.x+8,a.y+a.h-2,a.x+a.w-18,a.y+a.h-2,1,chosen?gold:Color{.43f,.52f,.52f,.30f});
   if(chosen){c.Line(a.x+8,a.y+3,a.x+a.w-18,a.y+3,1,{.72f,.70f,.42f,.65f});c.Diamond(a.x+4,a.y+a.h*.5f,3,5,gold);}
   CreationCrest(c,{a.x+a.w-43,a.y+2,38,38},rpg::ClassId(i),glow);
   c.FitText(a.x+12,a.y+13,182,rpg::classes[i].name,16,chosen?ink:muted);
 }
 if(!selection.Notice().empty()){
   c.Gradient({340,150,620,62},{.02f,.025f,.03f,.92f},{.02f,.025f,.03f,.72f});
   c.Wrap(356,162,588,selection.Notice(),14,gold,2);
 }
 const auto hint=selection.Hint();const char* title=nullptr;const char* description=nullptr;
 if(!customize && selection.CallingScreen()==CharacterSelection::CallingView::Arts && hint>=C::Art0 && hint<=C::Art13) {
   const int ability=CharacterSelection::previewArts[int(hint)-int(C::Art0)];
   const auto spell=hero.Spell(ability);const auto details=selection.InspectArt(ability);
   const float x=332,y=std::clamp(CharacterSelection::Bounds(hint).y-90,166.f,230.f);
   c.Frame({x,y,318,372},{.018f,.040f,.05f,.98f},{.54f,.55f,.36f,1});
   AbilityArtwork(c,{x+14,y+15,46,46},ability,hero.Class());
   c.FitText(x+70,y+16,232,spell.name,20,gold);
   c.Text(x+70,y+43,"Lv. "+std::to_string(rpg::SpellLevel(ability)),11,ink);
   c.Line(x+14,y+72,x+304,y+72,1,border);
   c.Paragraph({x+14,y+84,290,34},spell.targeting,12,gold,2);
   c.Paragraph({x+14,y+127,290,105},spell.description,13,ink,6);
   const char* labels[]={details.ranged?"Preparation":"Wind-up","Recovery","Cooldown","Range"};
   const float values[]={details.windup,details.recovery,hero.AbilityCooldown(ability),spell.range};
   for(int n=0;n<4;++n) {
     const float xx=x+14+(n%2)*149.f,yy=y+239+(n/2)*40.f;
     c.Inset({xx,yy,141,36});c.Text(xx+7,yy+4,labels[n],11,muted);
     c.Text(xx+7,yy+18,Number(std::round(values[n]*100.f)/100.f)+(n==3?" m":" s"),13,ink);
   }
   c.FitText(x+14,y+329,290,"Click to demonstrate this art",12,gold);
   c.FitText(x+14,y+346,290,"Preview only; learn abilities in the world.",11,muted);
 }
 if(selection.InspectedTalent()>=0) {
   const int index=selection.InspectedTalent();const auto talent=hero.TalentDefinition(index);const auto a=CharacterSelection::TalentCardBounds();
   c.Frame(a,{.018f,.042f,.047f,.98f},{.51f,.54f,.38f,1});
   TalentIcon(c,{a.x+14,a.y+16,40,44},index,1,hero.Class());
   c.FitText(a.x+66,a.y+17,a.w-80,talent.name,18,gold);
   c.Text(a.x+66,a.y+44,"Requires level "+std::to_string(talent.level),12,ink);
   c.Line(a.x+14,a.y+72,a.x+a.w-14,a.y+72,1,border);
   c.Paragraph({a.x+14,a.y+84,a.w-28,48},TalentEffect(hero,index),14,gold,3);
   c.Paragraph({a.x+14,a.y+144,a.w-28,92},talent.description,13,ink,3);
   c.Line(a.x+14,a.y+247,a.x+a.w-14,a.y+247,1,border);
   c.FitText(a.x+14,a.y+259,a.w-28,rpg::ValidTalent(talent.prerequisite)?
     std::string("Needs: ")+hero.TalentDefinition(int(talent.prerequisite)).name:"Foundation milestone",12,gold);
   c.FitText(a.x+14,a.y+281,a.w-28,"Learn milestones in the world with N.",11,muted);
   c.FitText(a.x+14,a.y+298,a.w-28,"Click to pin / Esc to close",10,muted);
 }
 if(!customize && hint>=C::Class0 && hint<=C::Class10) {
   const auto id=rpg::ClassId(int(hint)-int(C::Class0));const auto& calling=rpg::DescribeClass(id);
   const auto style=rpg::ClassCombat(id);const auto anchor=CharacterSelection::Bounds(hint);
   const float x=706,y=std::clamp(anchor.y-36,110.f,190.f);
   c.Frame({x,y,282,386},{.018f,.045f,.05f,.98f},{.51f,.54f,.38f,1});
   ClassSigil(c,{x+14,y+14,40,40},id);c.FitText(x+62,y+14,204,calling.name,20,ink);
   c.FitText(x+62,y+40,204,calling.role,11,gold);c.Line(x+14,y+64,x+268,y+64,1,border);
   c.Paragraph({x+14,y+76,254,62},calling.identity,13,ink,3);
   c.Text(x+14,y+146,style.resource,13,gold);c.Paragraph({x+14,y+168,254,40},style.payoff,12,muted,3);
   for(int n=0;n<2;++n) {
     const int ability=n?6:5;const auto spell=rpg::ClassSpell(id,ability);const float row=y+218+n*76.f;
     AbilityArtwork(c,{x+14,row,30,30},ability,id);c.FitText(x+52,row+1,216,spell.name,15,gold);
     c.FitText(x+52,row+20,216,spell.targeting,10,muted);
     c.Paragraph({x+14,row+34,254,36},spell.description,11,ink,2);
   }
   c.Center(x+12,y+371,258,"Select a class to inspect its battle arts",10,muted);
 }
 if(hint>=C::Dress0 && hint<=C::Dress2) {
   title=hint==C::Dress0?"Equipped outfit":hint==C::Dress1?"Travel outfit":"Veteran outfit";
   description=hint==C::Dress0?"Inspect this hero's actual equipment.":"Outfit preview only; equipment is earned in the world.";
 } else if(hint==C::Closeup){title=selection.Closeup()?"Full figure":"Face close-up";description="Drag to rotate / Wheel to zoom";}
 else if(hint==C::Pose){title="Try next art";description="Preview the next class attack without changing your build.";}
 else if(hint==C::Showcase){title=selection.Showcasing()?"Stop showcase":"Class showcase";description="Watch basic, heavy, tactical and signature attacks with sound.";}
 else if(hint==C::ResetView){title="Reset view";description="Restore the view and equipped outfit; stop the demonstration.";}
 else if(hint==C::Left || hint==C::Right){title="Rotate character";description="Drag to rotate / Wheel to zoom";}
 else if(hint==C::Replay){title="Replay art";description="Repeat the selected art without learning it or changing your character.";}
 else if(hint==C::Stop){title="Stop preview";description="Stop the demonstration and return smoothly to the ready stance.";}
 else if(hint==C::RandomAppearance){title="Random appearance";description="Try new colors, hair, eyes and facial features. Scars stay in place.";}
 else if(hint==C::UndoAppearance){title="Undo appearance change";description="Restore the previous appearance, including sex and color choices.";}
 else if(hint==C::RedoAppearance){title="Redo appearance change";description="Restore the change you just undid. Ctrl+Y";}
 else if(hint==C::Compare){title="Original appearance";description="Hold here or hold Space to see the original. Release to return.";}
 if(title) {
   const auto a=CharacterSelection::Bounds(hint);const float x=std::clamp(a.x+a.w*.5f-160,332.f,648.f);
   c.Frame({x,504,320,74});c.Text(x+12,515,title,16,gold);c.Wrap(x+12,539,296,description,12,ink,2);
 }
 if(selection.PageAge()<.20f)c.RectFill({22,156,302,438},{.018f,.025f,.028f,.30f*std::pow(1-selection.PageAge()/.20f,2.f)});
}

void Interface::AdvanceHud(float seconds,const HudSnapshot& s) {
 const float healthSeconds=seconds;
 const float frameSeconds=std::clamp(healthSeconds,0.f,.05f);
 if(characterOpen)fitting.Update(frameSeconds,s.Items(),previewYaw,s.Class());
 navigation_.Update(frameSeconds,s.Map(),s.Player(),hasWaypoint?waypoint:s.ObjectivePosition(),s.Health()>0 && (hasWaypoint || s.Watch().tracking || s.TrackedHunt()>=0 || s.ReplayActive() || s.AnchorState()!=rpg::AnchorQuest::Complete || s.FrontierCompleted()<rpg::frontierQuestCount),hasWaypoint);
 playerHealth_.Update(s.Health(),s.MaxHealth(),0,healthSeconds);
 if(const auto* target=s.TargetActor()) targetHealth_.Update(target->health,target->MaxHealth(),target->id,healthSeconds);
 else targetHealth_.Reset();
 if(std::hypot(mouseX_-hoverX_,mouseY_-hoverY_)>3) hoverTime_=0;
 else hoverTime_=std::min(1.f,hoverTime_+frameSeconds);
 hoverX_=mouseX_;hoverY_=mouseY_;
}
// Compatibility path for isolated callers. The actual Game update publishes
// and advances explicitly; repeated native draws do not tick HUD clocks.
void Interface::Render(Renderer& r,const rpg::Simulation& state,float time,bool debug,float yaw) {
 HudSnapshot frame;frame.Capture(state,0);AdvanceHud(time-lastRenderTime_,frame);lastRenderTime_=time;
 Render(r,frame,time,debug,yaw);
}
void Interface::Render(Renderer& renderer,const HudSnapshot& s,float time,bool debug,float cameraYaw) {
 HudLayout result;
 // Keep the legacy synchronous path reusable too. The world-frame consumer
 // owns its separate output buffer and never calls this wrapper.
 result.regions.swap(regions_);
 if(Draw(renderer,s,time,debug,cameraYaw,result))ApplyLayout(std::move(result));
 else InvalidateHitRegions();
}
static void DrawCombatNumbers(Renderer& renderer,const WorldPlates& plates,const std::vector<rpg::CombatFeedback>& feedbacks) {
  CombatTextLayout numbers;
  const Layout textLayout(float(renderer.Width()),float(renderer.Height()));
  for (std::size_t i=0;i<feedbacks.size();++i) {
    const auto& feedback=feedbacks[i];
    const auto view=ReadCombatText(feedback);if(view.opacity<=0)continue;
    DirectX::XMFLOAT2 screen;
    if (!renderer.Project({feedback.position.x,rpg::WorldMap::Height(feedback.position)+2.25f,feedback.position.z},screen)) continue;
    const float size=view.size*textLayout.scale;
    const float width=renderer.TextWidth(view.text,size);
    screen.x+=(view.x*textLayout.scale-width*.5f)/renderer.Width();screen.y+=view.y*textLayout.scale/renderer.Height();
    if(screen.x<.015f || screen.x+width/renderer.Width()>.985f || screen.y<.045f || screen.y>.80f)continue;
    const auto placed=numbers.Place({textLayout.LocalX(screen.x*renderer.Width()),textLayout.LocalY(screen.y*renderer.Height()),
      width/textLayout.scale,view.size*13.f},plates);
    screen.x=(placed.x*textLayout.scale+textLayout.x)/renderer.Width();
    screen.y=(placed.y*textLayout.scale+textLayout.y)/renderer.Height();
    const float edge=std::max(1.f,textLayout.scale);
    for(const auto offset:{DirectX::XMFLOAT2{-edge,0},DirectX::XMFLOAT2{edge,0},DirectX::XMFLOAT2{0,-edge},DirectX::XMFLOAT2{0,edge}})
      renderer.DrawText(screen.x+offset.x/renderer.Width(),screen.y+offset.y/renderer.Height(),view.text,{.025f,.018f,.012f,view.opacity*.9f},size);
    renderer.DrawText(screen.x,screen.y,view.text,{view.color[0],view.color[1],view.color[2],view.opacity},size);
  }
}
bool Interface::Draw(Renderer& renderer,const HudSnapshot& s,float time,bool debug,float cameraYaw,HudLayout& layoutResult,
 const std::vector<rpg::CombatFeedback>& feedbacks) const {
 layoutResult.Reset();if(!renderer.FrameActive())return false;
 layoutResult.selected=selected;layoutResult.selectedBag=selectedBag;layoutResult.selectedTalent=selectedTalent;
 layoutResult.questPage=questPage;layoutResult.questTextKey=questTextKey_;
 // Section transforms are scoped to these local pointer coordinates.
 float drawMouseX=mouseX_,drawMouseY=mouseY_;
 const auto finish=[&] {
   if(!renderer.FrameActive()){layoutResult.Reset();return false;}
   layoutResult.reconcile=true;layoutResult.valid=true;return true;
 };
 Canvas c(renderer);
 const auto actionHud=ActionHudLayout::At(float(renderer.Width()),float(renderer.Height()),ActionBarPercent());
 const auto actionTransform=actionHud.bars;
 const auto warningTransform=HudTransform::At(float(renderer.Width()),float(renderer.Height()),608,s.Sparring() || s.SparringReportTime()>0?205.f:24.f);
 const auto castTransform=actionHud.casts;
 const auto mapTransform=HudTransform::At(float(renderer.Width()),float(renderer.Height()),1280,0);
 struct StatusTip { std::string name,description,value; };
 std::vector<StatusTip> statusTips;
 const auto statusBadge=[&](float x,float y,int icon,const std::string& name,const std::string& description,
     const std::string& value,bool harmful,float remaining=0,int kind=-1) {
   const Rect rect{x,y,34,30};
   c.Frame(rect,dark,harmful?Color{.75f,.30f,.16f,1}:gold);
   PaintedIcon(c,{x+3,y+3,28,24},icon);
   c.RectFill({x+2,y+18,30,10},{.02f,.02f,.015f,.82f});
   c.Center(x+2,y+19,30,value,9,ink);
   const Color accents[]={{.79f,.58f,1,1},{.43f,.86f,.84f,1},{.42f,.67f,1,1},{1,.49f,.30f,1}};
   c.ExpiryBorder({x+2,y+2,30,26},remaining,kind>=0 && kind<4?accents[kind]:gold);
   layoutResult.regions.push_back({rect,{Action::InspectStatus,int(statusTips.size())},false});
   statusTips.push_back({name,description,value});
 };
 layoutResult.school=s.Class();
 layoutResult.state=StateKey(); layoutResult.width=float(renderer.Width()); layoutResult.height=float(renderer.Height());
 if (!renderer.HasMapArtwork() && !renderer.SetMapArtwork(BuildMapArtwork(s.Map()),512)) return false;
 // Collect projected bodies first. Near bodies win overlapping picks; visible
 // nameplates are then packed separately and retain the actor's stable identity.
 struct WorldTarget { rpg::EntityId id; Rect body; const char* name; const HudActor* actor; float depth; bool friendly,selected; };
 std::array<WorldTarget,128> worldTargets{};std::size_t worldCount=0;WorldPlates plates;bool nearbyCombat=false;
 const auto worldTarget=[&](rpg::EntityId id,rpg::Vec2 position,const char* name,bool friendly,const HudActor* actor=nullptr) {
  const float distance=std::hypot(position.x-s.Player().x,position.z-s.Player().z);
  if(worldCount==worldTargets.size() || distance>22 || !s.Map().CanTravel(s.Player(),position,.05f)) return;
  Point head,foot;float depth=0;
  const bool ram=actor && rpg::VillageDefence::Ram(id);
  const float floorY=rpg::WorldMap::Height(position);
  if(!renderer.Project({position.x,floorY+(ram?2.86f:actor && actor->Beast()?1.6f:2.35f),position.z},head,&depth) || !renderer.Project({position.x,rpg::WorldMap::Height(position),position.z},foot)) return;
  const float x=c.layout.LocalX(head.x*renderer.Width()),y=c.layout.LocalY(head.y*renderer.Height());
  const float bottom=c.layout.LocalY(foot.y*renderer.Height()),height=std::clamp(bottom-y,25.f,220.f);
  if(x<0 || x>1280 || y<0 || y>720) return;
  const bool selected=friendly?s.FriendlyTarget()==int(id-rpg::Simulation::friendlyBase):s.TargetActor() && s.TargetActor()->id==id;
  Rect hit{x-std::max(20.f,height*.24f),y,std::max(40.f,height*.48f),height};
  if(ram) {
    // A human-sized pick rectangle misses both wheels and most of the roof
    // from an oblique view. Project the cart hull without its swinging beam.
    float left=x,right=x,top=y,low=bottom;
    for(float side:{-1.f,1.f})for(float end:{-1.36f,1.36f})for(float h:{.16f,2.08f}) {
      Point corner;
      if(!renderer.Project({position.x+side,floorY+h,position.z+end},corner))continue;
      const float px=c.layout.LocalX(corner.x*renderer.Width()),py=c.layout.LocalY(corner.y*renderer.Height());
      left=std::min(left,px);right=std::max(right,px);top=std::min(top,py);low=std::max(low,py);
    }
    hit={left,top,right-left,low-top};
  }
  worldTargets[worldCount++]={id,hit,name,actor,depth,friendly,selected};
  const bool casting=actor && s.VisibleEnemyCast(*actor);
  const bool engaged=actor && (actor->state==rpg::EnemyState::Pursuing || actor->state==rpg::EnemyState::Returning || actor->health<actor->MaxHealth());
  nearbyCombat=nearbyCombat || (actor && actor->state==rpg::EnemyState::Pursuing && distance<12);
  if(friendly || actor)
   plates.Add({id,x,y-3,144,actor?(casting?53.f:32.f):17.f,distance,selected?4:(casting || (releaseMeter_.Active() && releaseMeter_.target==id))?3:engaged?2:friendly?1:0});
 };
 for(const auto& enemy:s.Combatants()) if(enemy.health>0) worldTarget(enemy.id,enemy.position,enemy.Name(),false,&enemy);
 for(const auto& dummy:s.Dummies()) if(!(s.Sparring() && dummy.id==210)) worldTarget(dummy.id,dummy.position,dummy.Name(),false,&dummy);
 for(int i=0;i<rpg::Simulation::friendlyCount;++i) worldTarget(rpg::Simulation::friendlyBase+i,rpg::Simulation::FriendlyPosition(i),rpg::Simulation::FriendlyName(i),true);
 if(s.Sparring()) {const auto& actor=s.SparringOpponent();if(actor.health>0) worldTarget(actor.id,actor.position,actor.Name(),false,&actor);}
 std::sort(worldTargets.begin(),worldTargets.begin()+worldCount,[](const auto& a,const auto& b) {
   return a.depth!=b.depth?a.depth>b.depth:a.id>b.id;
 });
 for(std::size_t i=0;i<worldCount;++i) layoutResult.regions.push_back({worldTargets[i].body,{Action::SelectActor,int(worldTargets[i].id)},true});
 const bool combatLayout=!HasPanels();
 const bool drill=combatLayout && practice_.Visible(s) && !ReadWorldInteraction(s).Active() && worldInteraction_.Opacity()<=0;
 const int drillSlot=drill?PracticeSlot(s.Class()):-1;
 if(drill) {
   const auto panelArea=castTransform.Map(Rect{470,488,340,44});
   plates.Reserve(panelArea.x,panelArea.y,panelArea.w,panelArea.h);
 }
 const auto interactionPrompt=s.InteractionPrompt();
 const bool showInteractionPrompt=panel==Panel::None && !s.Watch().night.Active() && s.Health()>0 && !interactionPrompt.empty() &&
   (!nearbyCombat || s.Watch().defence.CanFire()) && !s.Attacking() && !s.CastingRecovery();
 const auto quests=ReadQuestTracking(s);
 const bool showTracker=!inventoryOpen || panel!=Panel::None;
 const float questTextHeight=std::min(120.f,float(c.Lines(231,s.Objective(),13).size())*17);
 unsigned otherQuests=0;for(unsigned i=0;i<quests.count;++i)otherQuests+=!quests.entries[i].selected;
 const auto& northern=s.Watch().north;
 const auto& convoy=s.Watch().convoy;
 const auto& night=s.Watch().night;
 const auto& raid=s.Watch().raid;
 const auto& defence=s.Watch().defence;
 const auto& after=s.Watch().after;
 const bool showAfter=defence.Secured() && combatLayout && s.Health()>0 &&
   (after.Paid()?(!after.cargo.Done() && (after.atMill || after.cargo.nearCart || after.cargo.pulling || s.Watch().tracking)):
    (s.Watch().tracking || after.atBoss || after.Busy() || (after.Offer() && after.range<16)));
 const bool showDefence=raid.Paid() && !defence.Secured() && combatLayout && s.Health()>0 &&
   (s.Watch().tracking || defence.Assault() || defence.atGate || defence.atScout || (defence.Dormant() && s.Watch().atVillage));
 const bool showRaid=night.Home() && !raid.Paid() && combatLayout && s.Health()>0 &&
   (s.Watch().tracking || raid.Fighting() || raid.nearPress || raid.nearCache || raid.nearScout || (raid.Waiting() && s.Watch().atVillage));
 const bool showNight=night.Active() && combatLayout && s.Health()>0 && (s.Watch().tracking || night.distance<=14);
 const bool showConvoy=!night.Active() && combatLayout && s.Health()>0 && ((convoy.Active() && (s.Watch().tracking || convoy.distance<=14)) || (convoy.Paid() && convoy.atCart));
 const bool showNorth=!night.Active() && !showConvoy && combatLayout && northern.Started() && (northern.atRoad || s.Watch().tracking) && s.Health()>0;
 const bool showWatchReceipt=!showNorth && !northern.paid && combatLayout && s.Watch().Paid() && s.Watch().atPass && s.Health()>0;
 const Rect tracker{1016,194,250,(showAfter || showDefence || showRaid || showNight || showConvoy || showNorth)?222.f:showWatchReceipt?150.f:(s.Gate().Active() || (combatLayout && s.Watch().Posted() && (s.Watch().tracking || s.Watch().atPass)))?222.f:72+questTextHeight+44*otherQuests+(s.SupplyChannelSite()>=0?22.f:0.f)};
 const bool showQuestNotices=combatLayout && !s.Gate().Active() && !s.Sparring() && s.SparringReportTime()<=0 && !s.ReplayActive();
 unsigned noticeCount=0;
 if(showQuestNotices)for(const auto& n:questActivity_.Notices())if(n.remaining>0)++noticeCount;
 // Keep the E instruction clear. Retain the newest two notices near a usable
 // object; the third may use that space only when no instruction is drawn.
 noticeCount=std::min(noticeCount,showInteractionPrompt?2u:3u);
 if(noticeCount)plates.Reserve(394,177,492,72.f*noticeCount);
 const auto nearbyLoot=s.NearbyLoot();const auto& lootReport=s.LastLoot();
 const bool lootCard=combatLayout && s.Health()>0 && (nearbyLoot.bodies>0 || lootReport.remaining>0);
 const Rect lootBounds{22,474,std::min(300.f,actionTransform.X(328)-34),128};
 if(lootCard)plates.Reserve(lootBounds.x,lootBounds.y,lootBounds.w,lootBounds.h);
 const auto& incoming=s.Incoming();
 const auto warningInk=[](const HudActor& actor) {
   if(actor.kind==rpg::EnemyKind::Wraith)return Color{.83f,.63f,1.f,1};
   if(actor.followUp)return actor.kind==rpg::EnemyKind::Wolf?Color{.75f,.7f,1,1}:Color{1,.42f,.25f,1};
   if(actor.kind==rpg::EnemyKind::Wolf)return Color{.52f,.86f,1,1};
   if(actor.kind==rpg::EnemyKind::Boar)return Color{1,.62f,.20f,1};
   return actor.Interruptible()?Color{.95f,.52f,.18f,1}:Color{.76f,.51f,.95f,1};
 };
 const auto anchors=CombatHudAnchors(!combatLayout);
 plates.Reserve(anchors.player.x-3,anchors.player.y,246,70);
 if(s.TargetActor() || s.FriendlyTarget()>=0) plates.Reserve(anchors.target.x,anchors.target.y,257,70);
 const auto mapBounds=mapTransform.Map(Rect{1090,3,176,178});
 plates.Reserve(mapBounds.x,mapBounds.y,mapBounds.w,mapBounds.h);
 if(showTracker)plates.Reserve(tracker.x,tracker.y,tracker.w,tracker.h);
 const auto dockBounds=actionTransform.Map(Rect{328,592,624,118});
 plates.Reserve(dockBounds.x,dockBounds.y,dockBounds.w,dockBounds.h);
 if(combatLayout && (ReadPlayerCast(s).ability>=0 || castReceipt_.Opacity()>0 || releaseMeter_.Opacity()>0 || ReadWorldInteraction(s).Active() || worldInteraction_.Opacity()>0)) {
  const auto meter=castTransform.Map(s.Class()==rpg::ClassId::Priest?Rect{438,506,384,52}:Rect{445,510,360,48});plates.Reserve(meter.x,meter.y,meter.w,meter.h);
 }
 if(combatLayout && ReadOpportunity(s).phase!=OpportunityView::Phase::None){
  const auto rail=castTransform.Map(Rect{475,559,330,31});plates.Reserve(rail.x,rail.y,rail.w,rail.h);
 }
 const float counterAlpha=counterReceipt_.Opacity();
 const float boardTop=s.Sparring() || s.SparringReportTime()>0?205.f:24.f;
 const float boardHeight=incoming.count?24+incoming.count*36.f:0.f;
 if(combatLayout && (incoming.count || counterAlpha>0)) {
  const auto board=warningTransform.Map(Rect{438,boardTop,340,boardHeight+(counterAlpha>0?32.f:0.f)});
  plates.Reserve(board.x,board.y,board.w,board.h);
 }
 const auto& care=s.Care();
 const bool showHunt=combatLayout && s.Health()>0 && !s.Gate().Active() && !s.Sparring() && !s.ReplayActive() && !incoming.count &&
   counterAlpha<=0 && !noticeCount && (care.Threatened() || care.returning || care.wait>0 || care.active ||
   (s.Health()<s.MaxHealth() && !s.CastingRecovery() && !s.Attacking() && !ReadWorldInteraction(s).Active()));
 const Rect pursuitBoard{463,boardTop,290,45};
 if(showHunt){
  const auto box=warningTransform.Map(pursuitBoard);
  plates.Reserve(box.x,box.y,box.w,box.h);
 }
 plates.Arrange();
 DrawCombatNumbers(renderer,plates,feedbacks);
 for(std::size_t i=0;i<plates.count;++i) {
  const auto& plate=plates.rows[i];if(!plate.visible) continue;
  const auto found=std::find_if(worldTargets.begin(),worldTargets.begin()+worldCount,[&](const auto& t){return t.id==plate.id;});
  if(found==worldTargets.begin()+worldCount) continue;
  const auto& target=*found;const auto* actor=target.actor;
  const float x=plate.x,y=plate.y;
  const Color accent=target.friendly?Color{.65f,.88f,.53f,1}:target.selected?gold:Color{.88f,.73f,.58f,1};
  if(std::abs(y+plate.height-plate.anchorY)>5)
   c.Line(x+72,y+plate.height,plate.anchorX,plate.anchorY,.7f,{accent.x,accent.y,accent.z,.55f});
  c.Center(x+3,y,138,target.name,11,accent);
  if(target.selected) {
   if(actor && actor->windup<=0 && actor->state!=rpg::EnemyState::Returning && actor->kind!=rpg::EnemyKind::Dummy) {
     const float inset=2.f*std::sin(time*5);
     const Color red=actor->searchLeft>0?gold:Color{1,.24f,.105f,1};
     for(float side:{-1.f,1.f}) {
       const float start=x+72+side*(45+inset);
       for(float d:{4.f,1.8f}) {
         const Color edge=d>3?Color{.11f,.018f,.007f,1}:red;
         c.Line(start,y+32,start-side*11,y+38,d,edge);
         c.Line(start-side*11,y+38,start-side*24,y+38,d,edge);
       }
     }
   }
   c.Line(x+1,y+4,x+5,y+9,1.5f,gold);c.Line(x+5,y+9,x+1,y+14,1.5f,gold);
   c.Line(x+143,y+4,x+139,y+9,1.5f,gold);c.Line(x+139,y+9,x+143,y+14,1.5f,gold);
  }
  if(actor) {
   const float fraction=std::clamp(actor->health/actor->MaxHealth(),0.f,1.f);
   const bool returning=actor->state==rpg::EnemyState::Returning;
   c.RectFill({x+19,y+16,106,11},{.025f,.021f,.018f,.93f});
   c.Gradient({x+21,y+18,102*fraction,7},returning?Color{.4f,.43f,.46f,1}:Color{.72f,.32f,.20f,1},{.23f,.065f,.035f,1});
   c.Line(x+20,y+16,x+124,y+16,1,target.selected?gold:border);
   c.Center(x+22,y+16,100,std::to_string(int(std::ceil(fraction*100)))+"%",10,ink);
   if(releaseMeter_.Active() && releaseMeter_.target==plate.id) {
     const bool flying=releaseMeter_.phase==ReleaseMeter::Phase::Flying;
     const auto light=flying?Color{1,.76f,.32f,1}:s.Class()==rpg::ClassId::Scout?Color{.68f,1,.44f,1}:Color{.50f,.84f,1,1};
     c.Line(x+20,y+28,x+124,y+28,2,{.03f,.03f,.04f,.92f});
     const float location=x+20+104*releaseMeter_.fraction;
     c.Line(x+20,y+28,location,y+28,1.6f,light);
     c.Diamond(location,y+28,2.5f,3,light);
   }
   if(actor->rooted>0 && s.Class()==rpg::ClassId::Scout) {
     // The actual pin timer remains on the victim after switching opponents.
     c.Skin({x-27,y+13,45,18},8,{1,1,1,.94f});
     c.Center(x-26,y+14,42,Seconds(actor->rooted)+"s",11,{.90f,1,.56f,1});
     c.Line(x-24,y+29,x-24+39*std::clamp(actor->rooted*.5f,0.f,1.f),y+29,2,{.73f,.92f,.25f,1});
   }
   if(actor->elite || actor->Boss()) c.Diamond(x+12,y+21,4,5,gold);
   if(actor->stunned>0 || actor->rooted>0 || actor->snared>0 || actor->exposed>0) {
    const int icon=actor->stunned>0 || actor->exposed>0?24:22;
    PaintedIcon(c,{x+128,y+16,12,12},icon);
   }
   if(s.VisibleEnemyCast(*actor)) {
    const Color castColor=warningInk(*actor);
    c.RectFill({x+19,y+30,106,5},{.035f,.025f,.02f,.94f});
    c.RectFill({x+20,y+31,104*std::clamp(1-actor->windup/actor->WindupDuration(),0.f,1.f),3},castColor);
    c.Center(x,y+36,144,std::string(actor->AttackName())+" "+Seconds(actor->windup)+"s",10,castColor);
    if(!actor->Interruptible()) {c.RectFill({x+9,y+30,6,5},castColor);c.Ring(x+12,y+29,2,castColor);}
   }
  }
  layoutResult.regions.push_back({{x,y,plate.width,plate.height},{Action::SelectActor,int(plate.id)},true});
 }
 for(int d=0;d<6;++d) {
  const auto p=rpg::WorldMap::residents[9+d].position;DirectX::XMFLOAT2 projected;
  if(s.HuntState(d)==2 || std::hypot(p.x-s.Player().x,p.z-s.Player().z)>24 ||
    !renderer.Project({p.x,rpg::WorldMap::Height(p)+2.9f,p.z},projected))continue;
  const float x=c.layout.LocalX(projected.x*renderer.Width()),y=c.layout.LocalY(projected.y*renderer.Height());
  c.Center(x-14,y-14,28,s.HuntReady(d)?"?":s.HuntState(d)==0?"!":"...",25,gold);
 }
 if(showAfter && (after.Offer() || after.Report() || after.range<16.f)) {
   const auto p=after.goal;
   DirectX::XMFLOAT2 projected;
   if(after.range<20 && renderer.Project({p.x,rpg::WorldMap::Height(p)+(after.Working()?2.45f:2.66f),p.z},projected)) {
     const float x=c.layout.LocalX(projected.x*renderer.Width()),y=c.layout.LocalY(projected.y*renderer.Height());
     if(after.Offer() || after.Report()) {
       c.Center(x-82,y-36,164,after.wood?"Carpenter Yasen":"Wounded scout",13,ink);
       c.Center(x-14,y-19,28,after.Report()?"?":"!",28,gold);
     } else if(!after.aiming) {
       c.Line(x-6,y-9,x,y,2.5f,gold);c.Line(x,y,x+6,y-9,2.5f,gold);
     }
   }
 }
 if(night.Home() && ((raid.Waiting() || raid.Report()) && raid.distance<18.f || (raid.Paid() && (defence.Dormant() || defence.Report()) && std::hypot(s.Player().x-rpg::BrokenSeal::scout.x,s.Player().z-rpg::BrokenSeal::scout.z)<18.f)) && combatLayout) {
   const auto p=rpg::BrokenSeal::scout;
   DirectX::XMFLOAT2 projected;
   if(renderer.Project({p.x,rpg::WorldMap::Height(p)+2.35f,p.z},projected)) {
     const float x=c.layout.LocalX(projected.x*renderer.Width()),y=c.layout.LocalY(projected.y*renderer.Height());
     c.Center(x-15,y-17,30,(raid.Report() || defence.Report())?"?":"!",28,gold);
   }
 }
 const auto button=[&](Rect rect,const std::string& label,Action action,int value=0,bool enabled=true) {
  const bool hover=rect.Contains(drawMouseX,drawMouseY);
  c.Button(rect,enabled,false);
  if(hover && enabled) c.RectFill({rect.x+3,rect.y+3,rect.w-6,rect.h-6},
    {.85f,.63f,.27f,(pointerHeld_?.24f:.12f)*std::min(1.f,hoverTime_*8+.15f)});
  const float press=hover && enabled && pointerHeld_?1.f:0.f;
  c.Center(rect.x,rect.y+(rect.h-15)*.5f-2+press,rect.w,label,15,enabled?ink:Color{.52f,.50f,.45f,1});
  layoutResult.regions.push_back({rect,{action,value},enabled});
 };
 Item inspectedGear=dragging_?dragItem_:Item::None;
 if(!dragging_ && inventoryOpen && (panel==Panel::None || panel==Panel::Merchant))
  for(int i=0;i<rpg::Inventory::capacity;++i)
   if(Rect{1010+float(i%6)*40,255+float(i/6)*42,37,39}.Contains(drawMouseX,drawMouseY)) inspectedGear=s.Items().Bag()[i].item;
 const auto compatibleGear=rpg::ValidItem(inspectedGear)?Describe(inspectedGear).slot:rpg::GearSlot::None;
 const auto slot=[&](Rect rect,Item item,bool selectedSlot=false,int bag=-1,int gear=-1) {
  const bool destination=gear>=0 && compatibleGear!=rpg::GearSlot::None && gear==int(compatibleGear);
  selectedSlot=selectedSlot || destination;
  if (item==Item::None) {
   c.EmptySlot(rect);
   if(destination) {c.Line(rect.x+2,rect.y+2,rect.x+rect.w-2,rect.y+2,2,gold);c.Line(rect.x+2,rect.y+rect.h-2,rect.x+rect.w-2,rect.y+rect.h-2,2,gold);}
   // Empty bag cells clear inspection but remain valid drag destinations.
   layoutResult.regions.push_back({rect,{Action::SelectItem,int(Item::None)},bag>=0,bag,gear});
   layoutResult.regions.back().event.inventory.source=bag;
   return;
  }
  const bool rare=item==Item::Ward || item==Item::Watchguard || item==Item::Helm || item==Item::Shield;
  const bool hover=rect.Contains(drawMouseX,drawMouseY);
  c.Frame(rect,{.03f,.065f,.065f,1},hover || selectedSlot?gold:rare?Color{.35f,.64f,.31f,1}:Color{.44f,.43f,.25f,1});
  c.Gradient({rect.x+4,rect.y+4,rect.w-8,rect.h-8},rare?Color{.14f,.31f,.20f,1}:Color{.14f,.22f,.25f,1},{.025f,.045f,.06f,1});
  for (int i=0;i<5;++i) c.Line(rect.x+rect.w*.5f,rect.y+rect.h*.5f,rect.x+5+i*(rect.w-10)/4,rect.y+5,1,{.52f,.60f,.39f,.15f});
  Icon(c,{rect.x+3,rect.y+3,rect.w-6,rect.h-6},item,dragging_ && item==dragItem_?.35f:1.f,s.Class());
  if(selectedSlot) {
   c.Line(rect.x+3,rect.y+rect.h-3,rect.x+rect.w-3,rect.y+rect.h-3,2,gold);
   c.Diamond(rect.x+rect.w*.5f,rect.y+rect.h-4,3,2,{1,.86f,.51f,1});
  }
  for(float dx : {4.f,rect.w-5}) {
   c.Oval(rect.x+dx,rect.y+4,1.4f,1.4f,gold);
   c.Line(rect.x+dx,rect.y+rect.h-8,rect.x+dx,rect.y+rect.h-4,.8f,border);
  }
  if (Equipped(s,item)) c.Diamond(rect.x+rect.w-5,rect.y+5,3,3,{.66f,.92f,.39f,1});
  if (item==Item::Potion) c.Text(rect.x+rect.w-15,rect.y+rect.h-16,std::to_string(bag>=0?s.Items().Bag()[bag].count:s.Potions()),12,{1,.94f,.57f,1});
  layoutResult.regions.push_back({rect,{Action::SelectItem,static_cast<int>(item)},true,bag,gear});
  layoutResult.regions.back().event.inventory.source=bag;
 };
 const auto blockWindow=[&](Rect rect) { layoutResult.regions.push_back({rect,{},false}); c.Window(rect); };
 const auto close=[&](Rect rect,Panel which) { button(rect,"X",Action::Close,int(which)); };

 // Combat frames sit beside the action; side windows move them to the top.
 if(combatLayout) {
  // Restrained crimson crescents leave the character and hotbars unobstructed.
  // Bearings stay in world space so orbiting the camera rotates feedback too.
  for(const auto& pulse:damageDirection_.pulses) {
   const float alpha=DamageDirection::Opacity(pulse);
   if(alpha<=.001f) continue;
   const float angle=DamageDirection::ScreenAngle(pulse,cameraYaw);
   for(int segment=0;segment<12;++segment) {
    const float a=angle-.24f+segment*.04f,b=a+.04f;
    const float edge=1-std::abs((segment+.5f)/6-1);
    const float x=640+std::sin(a)*174,y=340-std::cos(a)*112;
    const float nx=640+std::sin(b)*174,ny=340-std::cos(b)*112;
    c.Line(x,y,nx,ny,5,{.48f,.035f,.025f,alpha*(.3f+.55f*edge)});
    c.Line(x,y,nx,ny,1.5f,{1,.48f,.22f,alpha*edge});
   }
   const float x=640+std::sin(angle)*163,y=340-std::cos(angle)*101;
   c.Line(x,y,640+std::sin(angle-.055f)*174,340-std::cos(angle-.055f)*112,2,{1,.65f,.35f,alpha});
   c.Line(x,y,640+std::sin(angle+.055f)*174,340-std::cos(angle+.055f)*112,2,{1,.65f,.35f,alpha});
  }
 if(showHunt){
   HudSection section(c,layoutResult.regions,drawMouseX,drawMouseY,warningTransform);
   const float x=pursuitBoard.x,y=pursuitBoard.y;
   const Color brass{.90f,.67f,.33f,1},sage{.60f,.95f,.71f,1},fire{1,.55f,.34f,1};
   const bool search=care.searching>0;
   const bool clear=!care.Threatened();
   const bool wounded=s.Health()<s.MaxHealth();
   const auto tone=clear?sage:care.hunting?fire:brass;
   const char* heading=care.active?"Dressing wounds":care.hunting?"In pursuit":search?"Searching the trail":
     care.wait>0?"Pursuit broken":care.returning?"Returning home":"First aid";
   const char* sub=care.active?"Move or press X to stop":care.hunting?(search?"Another enemy is searching":"Break sight or leave their ground"):
     search?"Stay out of sight":care.wait>0?"Catching breath":wounded?"H   Dress wounds":"Out of combat";
   const float focus=care.active?care.elapsed/(rpg::FieldCare::interval*rpg::FieldCare::wraps):
     care.hunting?1.f:search?care.searchLeft/rpg::Enemy::memorySeconds:
     care.wait>0?1-care.wait/rpg::FieldCare::respite:1.f;
   c.Gradient(pursuitBoard,{.073f,.048f,.028f,.94f},{.025f,.021f,.017f,.85f});
   const bool canWrap=clear && wounded && care.wait<=0 && !s.Attacking() &&
     !s.CastingRecovery() && !ReadWorldInteraction(s).Active();
   const bool hover=canWrap && pursuitBoard.Contains(drawMouseX,drawMouseY);
   if(hover)c.RectFill(pursuitBoard,{.38f,.46f,.23f,.22f});
   c.Line(x,y,x+290,y,1,hover?sage:brass);
   c.Line(x,y+44,x+290,y+44,1,hover?sage:border);
   c.Skin({x+5,y+5,35,35},8);
   PaintedIcon(c,{x+8,y+8,29,29},clear?4:search?21:18);
   c.FitText(x+46,y+3,171,heading,14,tone);
   c.FitText(x+46,y+21,232,sub,11,ink);
   const std::string value=care.active?std::to_string(care.ticks)+" / 4":care.hunting?std::to_string(care.hunting):
     search?Tenths(care.searchLeft)+"s":care.wait>0?Tenths(care.wait)+"s":care.returning?std::to_string(care.returning):"";
   c.Center(x+224,y+3,60,value,13,gold);
   c.Gradient({x+46,y+37,234*std::clamp(focus,0.f,1.f),4},tone,{tone.x*.5f,tone.y*.5f,tone.z*.5f,1});
   if(care.active)for(int mark=1;mark<4;++mark)c.Line(x+46+mark*58.5f,y+36,x+46+mark*58.5f,y+42,2,ink);
   // Include the intended direction in the hit region. A stale stop
   // cannot become a new start if healing completed between frames.
   // Pursuit status replaces the old cast list in the same screen space.
   // Only the actionable dressing control should intercept a camera press.
   if(canWrap)layoutResult.regions.push_back({pursuitBoard,{Action::FieldDressing,care.active?0:1},true});
 }
  if(incoming.count) {
   HudSection section(c,layoutResult.regions,drawMouseX,drawMouseY,warningTransform);
   const Rect board{438,boardTop,340,boardHeight};
   c.Gradient(board,{.025f,.022f,.019f,.88f},{.025f,.022f,.019f,.55f});
   c.Line(board.x,board.y,board.x+board.w,board.y,1,border);
   bool lance=false,blade=false;
   for(unsigned i=0;i<incoming.count;++i)if(incoming.rows[i].threatens) {
     lance|=incoming.rows[i].actor.kind==rpg::EnemyKind::Wraith;
     blade|=incoming.rows[i].actor.kind==rpg::EnemyKind::Reaver;
   }
   c.FitText(board.x+8,board.y+3,324,lance && blade?"CROSSFIRE / Ctrl+Tab":"INCOMING ATTACKS / Ctrl+Tab",11,gold);
   layoutResult.regions.push_back({board,{},false});
   for(unsigned i=0;i<incoming.count;++i) {
    const auto& row=incoming.rows[i];const auto& enemy=row.actor;
    const float y=board.y+24+i*36;
    const Rect hit{board.x+5,y-2,330,34};
    const bool selected=s.TargetActor() && s.TargetActor()->id==enemy.id;
    const float progress=std::clamp(1-enemy.windup/enemy.WindupDuration(),0.f,1.f);
    if(row.threatens)c.Gradient(hit,{.32f,.085f,.025f,.23f+.16f*progress},{.16f,.04f,.025f,.08f});
    if(hit.Contains(drawMouseX,drawMouseY) || selected)
      c.RectFill(hit,selected?Color{.42f,.28f,.10f,.30f}:Color{.45f,.38f,.23f,.18f});
    if(selected) c.Line(hit.x,y,hit.x,y+29,2,gold);
    layoutResult.regions.push_back({hit,{Action::SelectThreat,int(enemy.id)},true});
    const Color accent=warningInk(enemy);
    // A broken/open marker permits interruption; the enclosed shield means
    // movement is required. Shape distinguishes these even without colour.
    const float markerX=board.x+14,markerY=y+6;
    c.Line(markerX-4,markerY-5,markerX+4,markerY-5,1.3f,accent);
    c.Line(markerX-4,markerY-5,markerX-4,markerY+1,1.3f,accent);
    c.Line(markerX+4,markerY-5,markerX+4,markerY+1,1.3f,accent);
    if(!enemy.Interruptible()){
      c.Line(markerX-4,markerY+1,markerX,markerY+5,1.3f,accent);
      c.Line(markerX+4,markerY+1,markerX,markerY+5,1.3f,accent);
    }else c.Line(markerX-2,markerY+3,markerX+4,markerY-3,1.4f,accent);
    c.FitText(board.x+24,y,161,enemy.AttackName(),12,ink);
    c.FitText(board.x+190,y,97,enemy.Boss()?(enemy.Enraged()?"BOSS / ENRAGED":"BOSS"):enemy.Name(),10,muted);
    std::ostringstream countdown;countdown<<std::fixed<<std::setprecision(1)<<std::ceil(enemy.windup*10)/10<<"s";
    c.Center(board.x+290,y,40,countdown.str(),12,accent);
    c.RectFill({board.x+9,y+15,320,3},{.1f,.08f,.06f,1});
    c.Gradient({board.x+9,y+15,320*progress,3},accent,{accent.x*.55f,accent.y*.55f,accent.z*.55f,1});
    c.Line(board.x+9+320*progress,y+14,board.x+9+320*progress,y+19,1,ink);
    // Show the current camera-relative source even if the attacker has
    // left the screen. Turning the camera must never reorder or steer casts.
    const float bearing=std::atan2(enemy.position.x-s.Player().x,enemy.position.z-s.Player().z)-cameraYaw;
    const float sn=std::sin(bearing),cs=std::cos(bearing);
    const float bx=board.x+16,by=y+25;
    const auto arrowInk=row.threatens?accent:muted;
    c.Ring(bx,by,6,{.38f,.31f,.19f,.85f});
    c.Line(bx-2*sn,by+2*cs,bx+5*sn,by-5*cs,1.7f,arrowInk);
    for(int d:{-1,1})c.Line(bx+5*sn,by-5*cs,bx+sn+d*3*cs,by-cs+d*3*sn,1.5f,arrowInk);
    const auto timing=CompareInterrupt(s,enemy);
    const char* hint=row.threatens?enemy.Counterplay():"CLEAR NOW - WATCH THE WARNING";
    Color hintInk=arrowInk;
    if(timing.marker>=0) {
      hintInk=timing.late?Color{1,.48f,.29f,1}:Color{1,.93f,.65f,1};
      const float marker=board.x+9+320*timing.marker;
      c.Line(marker,y+12,marker,y+21,2,hintInk);
      hint=timing.late?"ENEMY STRIKES FIRST":"INTERRUPT IN FLIGHT";
    } else if(s.ShieldThreat()==enemy.id && s.GuardWindow()>0) {
      const auto p=s.Player();
      const float angle=std::atan2(enemy.position.x-p.x,enemy.position.z-p.z)-s.Facing();
      hint=std::cos(angle)<.25f?"TURNING THE SHIELD":
        enemy.windup>=s.GuardWindow()?"GUARD EXPIRES FIRST":"SHIELD FACING ATTACK";
      if(!row.threatens)hint="CLEAR NOW - WATCH THE WARNING";
    } else if(selected && s.QueuedAttack()==3 && row.threatens)hint="SHIELD AFTER CONTACT";
    c.FitText(board.x+29,y+20,297,hint,10,hintInk);
   }
  }
 }
 if(counterAlpha>0) {
   HudSection section(c,layoutResult.regions,drawMouseX,drawMouseY,warningTransform);
   const float y=boardTop+boardHeight+2;
   const char* labels[]={"INTERRUPTED","PARRIED","RIPOSTE HIT"};
   const bool done[]={true,counterReceipt_.blocked!=0,counterReceipt_.returned!=0};
   const Color lit[]={{1,.70f,.34f,1},{.59f,.86f,1,1},{1,.91f,.57f,1}};
   for(int k=0;k<3;++k) {
     const float x=438+114.f*k;
     const bool latest=done[k] && (k==2 || !done[k+1]);
     const float flash=latest?1-combat::Smooth(counterReceipt_.age/.32f):0;
     const Color tint=done[k]?lit[k]:Color{.57f,.54f,.46f,1};
     const float f=.12f+.17f*flash;
     c.Gradient({x,y,112,25},{tint.x*f,tint.y*f,tint.z*f,.95f*counterAlpha},{.04f,.026f,.021f,.83f*counterAlpha});
     c.Center(x+2,y+5,108,labels[k],11,{tint.x,tint.y,tint.z,counterAlpha});
     if(done[k])c.Line(x,y+24,x+112,y+24,1+flash,{tint.x,tint.y,tint.z,counterAlpha});
   }
 }
 const float ux=anchors.player.x,uy=anchors.player.y;
 layoutResult.regions.push_back({{ux-3,uy,246,70},{},false});
 c.Banner({ux+48,uy,190,21},s.Nickname(),13,true);
 c.Portrait(ux+27,uy+33,s);
 c.Vitality({ux+51,uy+24,189,21},s.Health()/s.MaxHealth(),playerHealth_.trail);
 c.Center(ux+55,uy+28,181,std::to_string(int(s.Health()))+" / "+std::to_string(int(s.MaxHealth()))+
   (s.Barrier()>0?"  [+"+Number(s.Barrier())+"]":""),11);
 // Reserve belongs to the unit frame. Keep the middle of the battlefield open.
 const auto& style=s.CombatStyleInfo();const auto& tint=s.ClassInfo().color;
 const Color classAccent{tint[0],tint[1],tint[2],1};
 const Rect reserve{ux+52,uy+44,187,12};
 c.Skin(reserve,5);c.RectFill({reserve.x+4,reserve.y+3,179,6},{.055f,.04f,.025f,1});
 const float reserveUnit=179.f/std::max(1,style.capacity);
 for(int i=0;i<style.capacity;++i)
  c.Gradient({reserve.x+4+i*reserveUnit,reserve.y+3,reserveUnit-2,6},i<s.ClassResource()?classAccent:Color{.16f,.13f,.09f,1},
    i<s.ClassResource()?Color{classAccent.x*.4f,classAccent.y*.4f,classAccent.z*.4f,1}:Color{.065f,.045f,.025f,1});
 c.Center(reserve.x+3,reserve.y,181,std::string(style.resource)+"  "+std::to_string(s.ClassResource())+" / "+std::to_string(style.capacity),9,ink);
 const bool prepared=s.Level()>=10 && s.Cooldown(11)==0 && s.TargetActor() && s.FinisherSetup(*s.TargetActor());
 ClassSigil(c,{ux+54,uy+57,12,12},s.Class());
 if(s.Class()==rpg::ClassId::Priest && (prayer_.Visible() || s.PrayerSeconds()>0)) {
   using Fail=rpg::CastFailure;
   const Color sky{.60f,.89f,1,1},heal{.56f,1,.74f,1};
   c.RectFill({ux+67,uy+55,173,16},{.015f,.022f,.027f,.83f});
   if(prayer_.interrupted!=Fail::None) {
     const char* cause=prayer_.interrupted==Fail::Manual?"Prayer cancelled":
       prayer_.interrupted==Fail::Damage?"Hit broke prayer":"Movement broke prayer";
     c.FitText(ux+70,uy+57,165,cause,11,{1,.57f,.36f,1});
   } else {
     const bool active=s.PrayerSeconds()>0;
     const char* outcome=active?"Light ward":prayer_.broken?"Ward broken":
       prayer_.restored>0?"Healing received":prayer_.absorbed>0?"Ward held":"Ward expired";
     c.FitText(ux+69,uy+55,76,outcome,11,active?sky:ink);
     if(active)c.FitText(ux+147,uy+55,32,Tenths(s.PrayerSeconds())+"s",10,sky);
     else if(prayer_.restored>0)c.FitText(ux+147,uy+55,32,"+"+Number(prayer_.restored),11,heal);
     if(prayer_.absorbed>0) {
       c.FitText(ux+179,uy+55,34,"Blocked",10,sky);
       c.FitText(ux+215,uy+55,24,Number(prayer_.absorbed),11,ink);
     }
     if(active)c.Line(ux+69,uy+71,ux+69+166*s.PrayerSeconds()/rpg::Simulation::prayerDuration,uy+71,1.5f,sky);
   }
 } else c.FitText(ux+70,uy+58,166,s.EmpoweredAttack()?"EMPOWERED CAST":s.EmpoweredReady()?(prepared?"COMBO PRIMED":"HEAVY READY"):
   "Lv. "+std::to_string(s.Level())+" / "+s.ClassName(),10,s.EmpoweredReady()?gold:muted);
 layoutResult.regions.push_back({reserve,{Action::InspectStatus,int(statusTips.size())},false});
 statusTips.push_back({style.resource,s.EmpoweredReady()?"Your class reserve is full. Spend it with a heavy attack or signature.":"Build with basic hits",
   std::to_string(s.ClassResource())+" / "+std::to_string(style.capacity)});
 const float statusY=uy+CombatHudLayout::statusOffset;
 int playerStatus=0;
 if(s.PrayerSeconds()>0) statusBadge(ux+58+playerStatus++*39,statusY,17,"Light ward",
   "This layer takes damage first. Absorbing the first hit grants Benediction.",Number(s.PrayerWard()),false,s.PrayerSeconds());
 if(s.Barrier()>s.PrayerWard()) statusBadge(ux+58+playerStatus++*39,statusY,17,"Protective ward",
   "Absorbs incoming damage. The number is remaining protection, not seconds.",Number(s.Barrier()-s.PrayerWard()),false);
 if(s.EvasionSeconds()>0) statusBadge(ux+58+playerStatus++*39,statusY,22,"Evasion",
   "Evades the next incoming hit while this effect lasts.",Seconds(s.EvasionSeconds())+"s",false,s.EvasionSeconds());
 if(s.EmpoweredReady()) statusBadge(ux+58+playerStatus++*39,statusY,24,"Full reserve",
   "Your class reserve is full. Spend it with a heavy attack or signature.","Ready",false);
 if(rpg::HasDiscipline(s.Class())) {
   const auto mask=s.ElementMask();const int elements=int(bool(mask&1))+int(bool(mask&2))+int(bool(mask&4));
   statusBadge(ux+58+playerStatus++*39,statusY,s.Class()==rpg::ClassId::Warrior?18:s.Class()==rpg::ClassId::Scout?22:24,
     rpg::DisciplineName(s.Class()),rpg::DisciplineDescription(s.Class()),
     s.ConfluenceCast()?"Active":s.DisciplineSeconds()>0?Seconds(s.DisciplineSeconds())+"s":elements?std::to_string(elements)+" / 3":"-",false,s.DisciplineSeconds());
 }
 if (s.TargetActor()) {
  const auto& target=*s.TargetActor();
  const float tx=anchors.target.x,ty=anchors.target.y;
  layoutResult.regions.push_back({{tx,ty,257,70},{},false});
  c.Banner({tx+1,ty,202,21},target.Name(),13); c.Portrait(tx+227,ty+33,s,&target);
  c.Vitality({tx+2,ty+24,203,21},target.health/target.MaxHealth(),targetHealth_.trail);
  c.Center(tx+7,ty+28,193,std::to_string(int(std::ceil(target.health)))+" / "+std::to_string(int(target.MaxHealth()))+
    "  ("+std::to_string(int(std::ceil(100*std::clamp(target.health/target.MaxHealth(),0.f,1.f))))+"%)",11);
  const auto distance=std::to_string(int(std::ceil(std::hypot(s.Player().x-target.position.x,s.Player().z-target.position.z))));
  const std::string condition=s.CourtProtected(target)?"Court ward / break seals":target.stunned>0?"Stunned  "+Seconds(target.stunned)+"s":
    target.rooted>0?"Rooted  "+Seconds(target.rooted)+"s":target.snared>0?"Snared  "+Seconds(target.snared)+"s":
    target.exposed>0?"Exposed +25%  "+Seconds(target.exposed)+"s":"";
  if(target.state==rpg::EnemyState::Returning)c.FitText(tx+8,ty+51,191,"Returning",11,muted);
  else if(target.searchLeft>0){
    c.FitText(tx+8,ty+51,130,"Searching",11,gold);
    c.Center(tx+139,ty+51,60,Tenths(target.searchLeft)+"s",11,gold);
  } else if(target.followUp && target.windup<=0 && condition.empty()){
    c.FitText(tx+8,ty+51,81,"Next attack",10,muted);
    c.FitText(tx+90,ty+51,109,target.AttackName(),10,warningInk(target));
  } else c.FitText(tx+8,ty+51,191,!condition.empty()?condition:target.kind==rpg::EnemyKind::Dummy?"Immortal / Regenerates 200 HP/s":distance+" m  /  Selected target",10,muted);
  if (s.VisibleEnemyCast(target)) {
   const Rect cast{tx+8,ty+CombatHudLayout::castOffset,195,19};
   c.Frame(cast,{.12f,.035f,.02f,1},{.67f,.34f,.12f,1});
   c.Gradient({cast.x+3,cast.y+3,189*std::clamp(1-target.windup/target.WindupDuration(),0.f,1.f),13},
     warningInk(target),{.22f,.12f,.08f,1});
   c.Center(cast.x,cast.y+3,cast.w,std::string(target.AttackName())+" / "+Seconds(target.windup)+"s",11,ink);
   const auto visibleEnd=incoming.rows.begin()+incoming.count;
   const auto warning=std::find_if(incoming.rows.begin(),visibleEnd,[&](const auto& row){return row.actor.id==target.id;});
   const bool clear=warning!=visibleEnd && !warning->threatens;
   c.Center(cast.x-30,cast.y+cast.h+3,cast.w+60,clear?"CLEAR NOW - WATCH THE WARNING":
     std::string(target.Enraged()?"ENRAGED - ":"")+target.Counterplay(),10,clear?muted:ink);
   layoutResult.regions.push_back({cast,{},false});
  }
  else if(targetCastReceipt_.actor==target.id && targetCastReceipt_.Opacity()>0) {
   using R=TargetCastReceipt::Result;const auto result=targetCastReceipt_.result;const float fade=targetCastReceipt_.Opacity();
   const Rect cast{tx+8,ty+CombatHudLayout::castOffset,195,19};
   const Color color=result==R::Interrupted?Color{.90f,.28f,.18f,fade}:result==R::Released?Color{.92f,.71f,.34f,fade}:Color{.44f,.50f,.53f,fade};
   c.Skin(cast,6,{1,1,1,fade});
   c.Gradient({cast.x+3,cast.y+3,189*(result==R::Released?1:targetCastReceipt_.progress),13},color,{color.x*.3f,color.y*.3f,color.z*.3f,fade});
   c.Center(cast.x+4,cast.y+3,cast.w-8,result==R::Interrupted?"Interrupted":result==R::Released?"Released":"Cast stopped",11,{1,.94f,.80f,fade});
   c.FitText(cast.x,cast.y+cast.h+3,cast.w,targetCastReceipt_.name,10,{.91f,.84f,.69f,fade});
   layoutResult.regions.push_back({cast,{},false});
  }
  for(const auto& effect:TargetStatusEffects(target)) statusBadge(tx+10+effect.slot*39,
    ty+CombatHudLayout::statusOffset,effect.icon,effect.name,effect.description,Seconds(effect.seconds)+"s",true,effect.seconds,effect.slot);
 }
 if(s.FriendlyTarget()>=0) {
  const int npc=s.FriendlyTarget();const float tx=anchors.target.x,ty=anchors.target.y;
  layoutResult.regions.push_back({{tx,ty,257,70},{},false});
  c.Banner({tx+1,ty,202,21},rpg::Simulation::FriendlyName(npc),13);
  c.Portrait(tx+227,ty+33,s,nullptr,npc);
  c.Center(tx+7,ty+29,192,"FRIENDLY / NON-COMBAT",11,{.60f,.90f,.53f,1});
  c.Center(tx+7,ty+51,192,"Approach and press E to interact",10,muted);
 }
 {
 HudSection section(c,layoutResult.regions,drawMouseX,drawMouseY,mapTransform);
 c.Oval(1170,94,81,81,{.025f,.04f,.02f,1});
 Atlas(c,s,{1096,20,148,148},true,hasWaypoint,waypoint,navigation_);
 c.Ring(1170,94,77,{.30f,.33f,.10f,1},5); c.Ring(1170,94,80,gold,1.5f); c.Ring(1170,94,74,gold,1);
 for (int i=0;i<16;++i) {
  const float a=i*6.2831853f/16;
  c.Line(1170+std::sin(a)*75,94+std::cos(a)*75,1170+std::sin(a)*79,94+std::cos(a)*79,1,gold);
 }
 c.Diamond(1170,17,6,9,{.39f,.51f,.16f,1}); c.Text(1164,23,"N",12);
 c.Banner({1057,3,209,25},s.Map().AreaName(s.Player()),13);
 c.Banner({1118,158,104,23},"Atlas  [M]",12);
 layoutResult.regions.push_back({{1090,13,160,168},{Action::Map},true});
 }
 if (showTracker && s.Gate().Active()) {
  // The rehearsal replaces the campaign tracker without moving the live
  // cast warnings. Each row keeps its actor id when the other sentry dies.
  const auto& round=s.Gate();
  using Phase=rpg::GateDrill::Phase;
  const bool finished=round.Finished();
  const auto title=round.phase==Phase::Victory?"Gate secured":round.phase==Phase::Defeat?"Patrol prevailed":
    round.phase==Phase::Boundary?"Left the pass":round.phase==Phase::Timeout?"Time elapsed":"GATE DRILL";
  const Color amethyst{.79f,.61f,1,1},copper{1,.64f,.33f,1},jade{.52f,.94f,.75f,1};
  c.Gradient(tracker,{.057f,.047f,.035f,.92f},{.027f,.022f,.02f,.83f});
  c.Line(1016,194,1266,194,1,gold);
  c.FitText(1026,199,163,title,14,round.phase==Phase::Victory?jade:gold);
  const auto elapsed=std::max(0.f,round.time-rpg::GateDrill::ready);
  c.Center(1192,199,70,Tenths(finished?elapsed:std::max(0.f,rpg::GateDrill::limit-elapsed))+"s",14,ink);
  layoutResult.regions.push_back({tracker,{},false});
  for(int j=0;j<2;++j) {
    const auto& unit=s.Combatants()[j];
    const auto hue=j?copper:amethyst;
    const float y=225.f+j*40;
    const bool focused=s.TargetActor() && s.TargetActor()->id==unit.id;
    const Rect row{1022,y-3,237,37};
    if(focused || row.Contains(drawMouseX,drawMouseY))c.RectFill(row,{.32f,.24f,.14f,.51f});
    c.Line(1023,y,1023,y+29,focused?3.f:1.f,hue);
    c.FitText(1030,y,139,unit.Name(),12,hue);
    const auto state=unit.health<=0?"Defeated":unit.searchLeft>0?"Searching":
      unit.state==rpg::EnemyState::Returning?"Returning":unit.stunned>0?"Stunned":
      unit.windup>0?(j?"Winding up":"Casting"):unit.state==rpg::EnemyState::Pursuing?"Pursuing":"Ready";
    c.FitText(1174,y,80,state,11,ink);
    c.RectFill({1030,y+19,220,5},{.06f,.04f,.04f,1});
    const float health=std::clamp(unit.health/unit.MaxHealth(),0.f,1.f);
    if(health>0)c.Gradient({1030,y+19,220*health,5},hue,{hue.x*.38f,hue.y*.38f,hue.z*.38f,1});
    if(round.phase==Phase::Battle && unit.health>0 && unit.searchLeft<=0)
      layoutResult.regions.push_back({row,{Action::GateTarget,int(unit.id)},true});
  }
  const auto stat=[&](float x,float y,const char* key,int value,Color tint) {
    c.FitText(x,y,79,key,11,muted);c.Center(x+78,y,33,std::to_string(value),12,tint);
  };
  stat(1028,305,"Damage dealt",int(round.dealt),ink);
  stat(1144,305,"Taken",int(round.taken),copper);
  stat(1028,326,"Interrupts",int(round.interrupts),jade);
  stat(1144,326,"Absorbed",int(round.absorbed),amethyst);
  stat(1028,347,"Dodged",int(round.dodges),jade);
  stat(1144,347,"Cover",int(round.cover),jade);
  c.Line(1025,369,1256,369,1,border);
  c.FitText(1028,377,226,"F7   Retry     /     F6   Return",13,gold);
  c.FitText(1028,397,225,"Practice only. Progress is safe.",11,muted);
  if(round.phase==Phase::Approach || finished) {
    const Rect badge{444,150,392,71};
    c.Gradient(badge,{.044f,.029f,.025f,.95f},{.04f,.02f,.02f,.68f});
    c.Line(444,150,836,150,1,gold);
    c.Center(444,156,392,finished?std::string(title):Tenths(std::max(0.f,rpg::GateDrill::ready-round.time)),22,gold);
    c.FitText(462,191,360,finished?"F7   Retry     /     F6   Return":"Use the arch for cover or interrupt the lance.",14,ink);
    layoutResult.regions.push_back({badge,{},false});
  }
 } else if(showTracker && showAfter) {
  using B=rpg::AfterBell;
  const auto& job=after;
  constexpr Color aqua{.51f,.89f,1,1},good{.56f,.95f,.71f,1},ember{1,.53f,.26f,1};
  c.Gradient(tracker,{.092f,.112f,.126f,.97f},{.025f,.034f,.041f,.93f});
  layoutResult.regions.push_back({tracker,{},false});
  c.Line(1016,194,1266,194,1,gold);
  c.FitText(1027,203,166,job.Paid()?"THE FIRST LOAD":"AFTER THE BELL",15,gold);
  c.Center(1194,203,62,Tenths(job.range)+"m",13,ink);
  c.Line(1026,226,1256,226,1,{.61f,.44f,.21f,.71f});
  if(job.Paid()) {
    const auto& cart=job.cargo;
    c.FitText(1027,236,132,"Lost crates",14,aqua);
    c.Center(1194,236,61,std::to_string(cart.Count())+" / 2",14,gold);
    c.FitText(1027,261,116,"Delivery",14,ink);
    c.FitText(1163,261,90,std::to_string(cart.Fare())+" gold",14,gold);
    c.Line(1026,285,1256,285,1,{.61f,.44f,.21f,.71f});
    c.Wrap(1027,296,224,cart.pulling?(cart.nearDock?"Unload here with E. This finishes the run.":cart.pickup>=0?
      "Press E for the crate. Each adds 12 gold.":"Tow the load between the posts. Green marks show optional crates. E parks the cart."):
      cart.Road()?"Use E beside the parked cart. Your cargo is still on it.":"Take the cart west of Boris with E or use F8 to leave without it.",14,ink,5);
  } else if(job.Offer() || job.Report()) {
    c.FitText(1027,237,226,job.wood?"Carpenter Yasen":"Wounded scout",15,aqua);
    c.Wrap(1027,267,223,job.Report()?"Bring word to the watch to open the timber road.":
      job.wood?"Find the carpenter by the south gate. Both posts are burning.":"Meet the scout by the village standard. The lamps went dark.",14,ink,4);
    c.FitText(1027,354,224,job.atBoss?(job.Report()?"E   Collect payment":"E   Accept the order"):"Follow the gold mark",14,gold);
  } else if(job.wood) {
    for(int i=0;i<2;++i) {
      const bool towing=job.tow==unsigned(i);
      const float y=237+30.f*i;
      c.FitText(1027,y,111,i?"East post":"West post",14,ink);
      c.FitText(1144,y,111,job.Tied(i)?"Rebuilt":towing?"On the rope":job.Cold(i)?"Doused":"Burning",13,
                job.Tied(i)?good:towing?gold:job.Cold(i)?aqua:ember);
    }
    c.Line(1026,291,1256,291,1,{.61f,.44f,.21f,.71f});
    c.Wrap(1027,302,223,job.water?"Walk to a burning post and use E. Jumping spills water.":job.Hauling()?
      (job.tow?"Tow the beam to the east post. Jump to release.":"Tow the beam to the west post. Jump to release."):
      job.wet==3?"Take a beam from a ruined ram. Use E beside the timber.":"Fill the bucket at the trough between the houses.",14,ink,4);
  } else {
    c.FitText(1027,237,153,"Signal lamps",14,ink);
    c.Center(1192,237,60,std::to_string(job.lit)+" / 3",14,gold);
    for(unsigned i=0;i<3;++i) {
      const float x=1051+i*88.f;
      const Color lit=i<job.lit?good:i==job.lit?gold:muted;
      c.Ring(x,279,12,lit,2);
      c.Center(x-11,271,22,std::to_string(i+1),13,lit);
      if(i<2)c.Line(x+14,279,x+74,279,2,i<job.lit?good:muted);
    }
    c.Wrap(1027,305,224,job.lit==3?"Open the lockbox at the end of the last beam.":job.aiming?
      (job.aligned?"Hold still until the lens catches.":"Walk onto the gold mark inside the blue circle."):"Take the next lamp with E. Your position steers its beam.",14,ink,4);
    if(job.aiming) {
      c.RectFill({1027,369,226,5},{.22f,.17f,.11f,1});
      if(job.focus)c.RectFill({1027,369,226*job.focus/B::focusTime,5},good);
    }
  }
  button({1023,383,237,24},"F8   Orders and travel",Action::Dispatch);
 } else if(showTracker && showDefence) {
  using D=rpg::VillageDefence;
  const auto& d=defence;
  constexpr Color cold{.49f,.84f,1,1},hot{1,.44f,.18f,1},safe{.51f,.9f,.7f,1};
  c.Gradient(tracker,{.116f,.075f,.064f,.98f},{.03f,.038f,.047f,.94f});
  layoutResult.regions.push_back({tracker,{},false});
  c.Line(1016,194,1266,194,1,gold);
  c.FitText(1027,202,175,"DAWNWATCH UNDER SIEGE",14,gold);
  c.Center(1206,202,49,d.Dormant()?"F8":d.Report()?"?":std::to_string(d.wave+1)+" / 3",14,ink);
  c.Line(1026,224,1256,224,1,{.61f,.44f,.21f,.71f});
  if(d.Dormant()) {
    c.FitText(1027,235,226,"THE SOUTH BARRICADE",14,cold);
    c.Wrap(1027,262,225,"The column is marching. Rally the watch and hold the breach against three rams.",14,ink,4);
    c.FitText(1027,343,225,raid.Seal()?"Use the seal to divert an escort":"Muster at the standard",13,gold);
  } else {
    c.FitText(1027,229,92,"Gate",13,ink);
    c.FitText(1119,229,51,std::to_string(d.wall)+"%",13,d.wall<45?hot:safe);
    c.FitText(1171,229,65,"Powder",13,ink);
    c.FitText(1240,229,14,std::to_string(d.stock),13,d.stock?hot:muted);
    c.RectFill({1027,247,227,5},{.22f,.11f,.09f,1});
    if(d.wall)c.RectFill({1027,247,2.27f*d.wall,5},d.wall<45?hot:safe);
    if(d.Assault()) {
      const bool warn=d.charge>0;
      const char* hint=warn?"MOVE CLEAR OF THE GATE":!d.liveRam?"Defeat the escort":d.bolt?"Bolt in flight":
        d.cooldown>0?"Winch reloading":d.station<0?"E   Use either winch":d.station && d.stock?"E   FIRE POWDER":"E   FIRE CHAIN";
      c.FitText(1027,258,185,hint,13,warn?hot:gold);
      if(d.liveRam && (warn || d.cooldown))c.FitText(1217,258,40,Seconds(warn?D::brace-d.charge:d.cooldown),12,ink);
      if(d.liveRam)c.RectFill({1027,276,227*(warn?d.charge/D::brace:1-d.cooldown/D::reload),3},warn?hot:cold);
      unsigned rowIndex=0;
      for(const auto& a:s.Combatants())if(D::Member(a.id)) {
        const float y=285+31.f*rowIndex++;
        const Rect row{1022,y-3,238,29};
        const bool alive=a.health>0;
        if(alive && ((s.TargetActor() && s.TargetActor()->id==a.id)||row.Contains(drawMouseX,drawMouseY)))
          c.RectFill(row,{.24f,.19f,.11f,.91f});
        const Color healthColor=a.stunned>0?cold:hot;
        c.FitText(1027,y,150,a.Name(),12,alive?ink:muted);
        c.FitText(1183,y,71,alive?std::to_string(int(std::ceil(a.health)))+" HP":"Defeated",12,alive?healthColor:muted);
        if(alive) {
          c.RectFill({1027,y+19,227*a.health/a.MaxHealth(),4},healthColor);
          layoutResult.regions.push_back({row,{Action::WatchTarget,int(a.id)},true});
        }
      }
    } else {
      c.FitText(1027,263,170,d.Report()?"THE ROAD IS CLEAR":d.Breach()?"REGROUP":"SOUTH BARRICADE",14,gold);
      c.Center(1202,263,54,Tenths(d.range)+"m",12,ink);
      c.Wrap(1027,292,224,d.Report()?"Collect your pay by the village standard.":d.Breach()?"Your stores and gate will reset to the start of this wave.":
        d.diverted==d.wave+1?"The seal drew one fighter away. Break the ram first.":"Break the ram and its escort. Fire the winches between attacks.",13,ink,3);
      c.FitText(1027,353,225,d.Report()?"E   REPORT TO THE SCOUT":d.atGate?(d.Breach()?"E   RETRY WAVE":"E   SOUND THE HORN"):"Approach the horn",14,cold);
    }
  }
  button({1023,383,237,24},d.Dormant()?"F8   Rally the watch":"F8   Orders and travel",Action::Dispatch);
 } else if(showTracker && showRaid) {
  using R=rpg::BrokenSeal;
  const auto& r=raid;
  constexpr Color frost{.58f,.86f,1,1},flame{1,.48f,.22f,1},safe{.48f,.92f,.71f,1};
  c.Gradient(tracker,{.101f,.083f,.062f,.97f},{.027f,.033f,.039f,.91f});
  layoutResult.regions.push_back({tracker,{},false});
  c.Line(1016,194,1266,194,1,gold);
  c.FitText(1027,202,174,"THE BROKEN SEAL",14,gold);
  if(!r.Searching() || !r.Both())c.Center(1200,202,55,Tenths(r.distance)+"m",12,ink);
  c.Line(1026,225,1256,225,1,{.57f,.4f,.18f,.64f});
  if(r.Fighting()) {
    for(unsigned i=0;i<2;++i) {
      const float y=234.f+29*i;
      if(r.west && i && !r.wick)continue;
      c.FitText(1027,y,118,r.west?(i?"Second snare":"First snare"):(i?"Long fuse":"Short fuse"),13,ink);
      const bool spent=r.spent&(1u<<i);
      const auto tint=spent?muted:r.west?frost:r.Armed(i)?flame:safe;
      const auto left=R::Fuse(i)-r.clock;
      const std::string state=r.west?(spent?"Sprung":"Set"):spent?"Burned":r.Armed(i)?Seconds(left):"Safe";
      c.FitText(1153,y,96,state,13,tint);
      c.RectFill({1027,y+19,227*(r.Armed(i) && !r.west?left/R::Fuse(i):1.f),3},tint);
    }
    unsigned slot=0;
    for(const auto& a:s.Combatants())if(R::Member(a.id)) {
      const float y=294+29.f*slot++;
      const Rect row{1022,y-3,238,28};
      const bool alive=a.health>0;
      if(alive && ((s.TargetActor() && s.TargetActor()->id==a.id)||row.Contains(drawMouseX,drawMouseY)))
        c.RectFill(row,{.24f,.19f,.11f,.91f});
      c.FitText(1027,y,152,a.Name(),12,alive?ink:muted);
      c.FitText(1186,y,68,alive?std::to_string(int(std::ceil(a.health)))+" HP":"Defeated",12,alive?flame:muted);
      if(alive) {
        c.RectFill({1027,y+18,227*a.health/a.MaxHealth(),4},flame);
        layoutResult.regions.push_back({row,{Action::WatchTarget,int(a.id)},true});
      }
    }
    c.FitText(1027,355,225,r.west?(r.Armed(0)||r.Armed(1)?"Lure him onto the rope":"Defeat the captain"):
      r.nearFuse>=0?"E   CUT FUSE":r.Armed(0)||r.Armed(1)?"Reach the burning fuse":"Defeat the raiders",13,gold);
  } else {
    c.FitText(1027,237,226,r.Waiting()?"THE SCOUT'S ACCOUNT":r.Report()?"THE ROAD IS CLEAR":
      r.Searching()?"EVIDENCE":r.west?"WESTERN ROAD":"EASTERN YARD",13,gold);
    if(r.Searching()) {
      c.FitText(1027,264,207,r.Seal()?"Seal restored":"Carter's press",13,r.Seal()?safe:ink);
      c.FitText(1027,289,170,r.wick?"Fuse recovered":"Soot tracks",13,r.wick?safe:ink);
      c.FitText(1210,289,42,std::to_string(r.tracks)+" / 3",13,ink);
    } else if(r.Report()) {
      c.FitText(1027,268,225,"Report to the scout",14,ink);
      c.FitText(1027,294,225,"85 XP / "+std::to_string(r.Reward())+" gold",15,safe);
    } else c.Wrap(1027,265,222,r.Waiting()?"The scout is beside the village standard.":r.west?"Lead the captain across a blue rope.":"Reach the yard and save the powder.",13,ink,3);
    const char* hint=r.Waiting()?(r.nearScout?"E   HEAR THE SCOUT":"Meet the scout"):r.Report()?"E   REPORT TO THE SCOUT":
      r.Marching()?"Approach the marked site":r.nearPress?"E   EXAMINE SEAL":r.nearCache?"E   TAKE THE FUSE":
      r.Both()?"Choose a plan in F8":r.trail?"Follow the soot":"Find the press";
    c.FitText(1027,325,225,hint,14,frost);
    if(r.Searching() && (r.Seal() || r.wick))c.FitText(1027,353,222,"F8   Choose the ambush",13,gold);
  }
  button({1023,383,237,24},"F8   Orders and travel",Action::Dispatch);
 } else if(showTracker && showNight) {
  using N=rpg::NightCrossing;
  constexpr Color frost{.52f,.84f,1,1},fire{1,.48f,.22f,1},safe{.45f,.9f,.68f,1};
  c.Gradient(tracker,{.055f,.089f,.139f,.97f},{.027f,.03f,.048f,.91f});
  layoutResult.regions.push_back({tracker,{},false});
  c.Line(1016,194,1266,194,1,frost);
  c.FitText(1027,201,169,"NIGHT CROSSING",14,gold);
  c.Center(1199,201,57,Tenths(night.distance)+"m",12,ink);
  const auto bar=[&](float y,float v,Color col){
    c.RectFill({1027,y,227,5},{.2f,.19f,.16f,1});
    c.RectFill({1027,y,227*std::clamp(v,0.f,1.f),5},col);
  };
  bar(222,night.u,frost);
  c.FitText(1027,234,148,"Scout's breath",13,ink);
  c.Center(1188,234,66,std::to_string(int(std::ceil(100*night.breath)))+"%",13,ink);
  bar(254,night.breath,night.breath<.28f?fire:safe);
  const bool close=night.distance<=N::leadRange;
  const auto hint=!close?"Return to the scout":night.Fighting()?"Defeat the alerted guard":
    night.Escaped()?(night.distance>3?"Meet the scout at the coach":"E   BOARD THE COACH"):
    night.seen?(night.lit?"E   COVER LANTERN":"Step away from the lookout"):
    !night.breath?"E   OPEN LANTERN":!night.leading?"Walk ahead on the blue trail":
    night.lit?"E   COVER LANTERN":"E   OPEN LANTERN";
  c.FitText(1027,266,226,hint,14,(night.seen || night.Fighting())?fire:gold);
  for(const auto& actor:s.Combatants())if(N::Member(actor.id)) {
    const auto i=actor.id-N::first;
    const bool danger=night.alarm&(1u<<i),alive=actor.health>0;
    const float y=291+32.f*i;
    const Rect row{1023,y-3,237,29};
    if(alive && ((s.TargetActor() && s.TargetActor()->id==actor.id) || row.Contains(drawMouseX,drawMouseY)))
      c.RectFill(row,{.22f,.2f,.16f,.88f});
    c.FitText(1027,y,132,actor.Name(),12,alive?ink:muted);
    const auto state=!alive?"Defeated":danger?"Alarm":night.exposure[i]>0?"Watching":"Unaware";
    c.FitText(1166,y,86,state,12,!alive?muted:danger || night.exposure[i]>0?fire:safe);
    bar(y+19,danger?actor.health/actor.MaxHealth():night.exposure[i]/N::notice,fire);
    if(alive)layoutResult.regions.push_back({row,{Action::WatchTarget,int(actor.id)},true});
  }
  c.FitText(1027,357,149,night.lit?"Lantern open":"Lantern covered",13,night.lit?gold:frost);
  c.Center(1180,357,75,std::to_string(night.Reward())+" gold",12,gold);
  button({1023,383,237,24},"F8   Orders and travel",Action::Dispatch);
 } else if(showTracker && showConvoy) {
  using C=rpg::ReliefConvoy;
  using P=C::Phase;
  const auto& cart=s.Watch().convoy;
  constexpr Color blue{.4f,.82f,.91f,1},good{.52f,.9f,.64f,1},red{1,.44f,.24f,1};
  const bool shot=cart.aim>0 || cart.bolt>0;
  const auto glow=cart.inLane?good:shot?red:gold;
  const auto meter=[&](float y,float h,float t,Color col){
    c.RectFill({1027,y,227,h},{.21f,.14f,.10f,1});
    c.RectFill({1027,y,227*std::clamp(t,0.f,1.f),h},col);
  };
  c.Gradient(tracker,{.085f,.059f,.033f,.96f},{.025f,.023f,.019f,.89f});
  layoutResult.regions.push_back({tracker,{},false});
  c.Line(1016,194,1266,194,1,gold);
  c.FitText(1027,200,167,"RELIEF CONVOY",14,gold);
  c.Center(1195,201,60,Tenths(cart.distance)+"m",12,ink);
  c.FitText(1027,221,173,cart.damage==3?"Broken axle":"Wagon integrity",13,cart.damage?red:ink);
  c.Center(1201,221,54,std::to_string(cart.Integrity())+"%",13,ink);
  meter(240,7,cart.Integrity()*.01f,cart.damage>1?red:good);
  if(cart.Defending()) {
    const char* warning=cart.distance>15?"Return to the ambush":!shot?cart.damage==3?"Clear the road to repair":"Defeat the ambushers":
      cart.inLane?"Covering the cart":cart.bolt>0?"Fire in flight!":"Block the line or hit the slinger";
    c.FitText(1027,253,184,warning,13,glow);
    if(shot)c.Center(1212,253,43,Tenths(cart.aim+cart.bolt)+"s",12,glow);
    meter(274,4,cart.bolt>0?cart.bolt/C::flight:cart.aim/5.5f,glow);
    for(const auto& actor:s.Combatants())if(C::Member(actor.id)) {
      const auto y=284.f+(actor.id-cart.Shooter())*31.f;
      const Rect row{1023,y-2,237,29};
      const bool alive=actor.health>0;
      if((s.TargetActor() && s.TargetActor()->id==actor.id) || row.Contains(drawMouseX,drawMouseY))
        c.RectFill(row,{.33f,.25f,.1f,.65f});
      c.FitText(1028,y,162,actor.Name(),13,alive?ink:muted);
      const auto ratio=std::clamp(actor.health/actor.MaxHealth(),0.f,1.f);
      c.Center(1190,y,64,alive?std::to_string(int(std::ceil(ratio*100)))+"%":"Defeated",11,ink);
      meter(y+19,4,ratio,red);
      if(alive)layoutResult.regions.push_back({row,{Action::WatchTarget,int(actor.id)},true});
    }
    if(s.Watch().Ambushers()==1)c.FitText(1027,319,226,"The false order drew off the blade.",12,good);
  } else {
    c.FitText(1027,254,225,cart.Paid()?"Medicine delivered":cart.waiting?"The wagon is waiting":cart.ridge?"Ridge road":"Woodland road",14,blue);
    meter(280,4,cart.progress,blue);
    for(float stop:{0.f,.30f,.72f,1.f})c.Oval(1027+227*stop,282,4,4,cart.progress>=stop?gold:muted);
    c.Wrap(1027,295,227,cart.work>0?"Remain beside the wagon.":cart.Paid()?
      (s.Health()<s.MaxHealth()?"E   RECEIVE TREATMENT":"The infirmary is stocked. Take the coach home."):
      cart.phase==P::Arrival?"E   DELIVER MEDICINE":cart.phase==P::Rally?(cart.damage?"E   REPAIR AND DEPART":"E   RESUME THE MARCH"):
      cart.waiting?"Catch up with the wagon.":"Stay within nine metres. Watch both sides of the road.",13,ink,2);
    if(cart.work>0)meter(336,5,1-cart.work/cart.WorkTime(),good);
  }
  c.FitText(1027,351,150,"Shots blocked",12,muted);
  c.Center(1160,351,30,std::to_string(cart.blocks),12,ink);
  c.Center(1192,351,64,std::to_string(cart.Reward())+" gold",12,gold);
  button({1023,383,237,24},"F8   Orders and travel",Action::Dispatch);
 } else if(showTracker && showNorth) {
  using N=rpg::NorthRoad;
  using P=N::Phase;
  const auto& n=s.Watch().north;
  const bool listening=n.phase==P::Exchange;
  const bool chase=n.phase==P::Running;
  const bool hidden=n.phase==P::Password;
  const Color fire{1,.56f,.29f,1},jade{.53f,.93f,.74f,1};
  const auto accent=n.Clear()?jade:chase || n.suspicion>0 || n.phase==P::Exposed?fire:gold;
  c.Gradient(tracker,{.073f,.051f,.029f,.96f},{.025f,.022f,.018f,.84f});
  layoutResult.regions.push_back({tracker,{},false});
  c.Line(1016,194,1266,194,1,gold);
  c.FitText(1026,200,189,"NORTHERN ORDERS",14,gold);
  c.Center(1214,200,43,n.paid?"3 / 3":n.Clear()?"2 / 3":n.Fight() || listening?"1 / 3":"0 / 3",12,ink);
  const char* status=n.paid?"Signal lit":n.raising>0?"Lighting signal":n.Clear()?(hidden?"Password learned":"Post secured"):
    n.phase==P::Intercept?"Courier intercepted":n.phase==P::Exposed?"Post alerted":
    n.phase==P::Waiting?"Approach the lantern":chase?"Stop the runner!":listening?"Listen to the exchange":
    n.looking?"He is looking back!":n.suspicion>0?"Too close!":n.seen?"Follow the lantern":"Losing sight";
  c.FitText(1026,225,182,status,14,accent);
  if(!n.Clear() && !n.Fight())c.Center(1207,225,52,Tenths(n.range)+"m",13,ink);
  const auto bar=[&](float y,float fraction,Color color) {
    c.RectFill({1027,y,227,5},{.22f,.17f,.11f,1});
    c.RectFill({1027,y,227*std::clamp(fraction,0.f,1.f),5},color);
  };
  if(n.Clear()) {
    bar(249,n.paid?1.f:n.raising>0?1-n.raising/N::signalTime:0.f,jade);
    c.Wrap(1027,264,225,n.paid?(hidden?"The password sent the patrol away.":n.phase==P::Intercept?"The captain fell without reinforcements.":"The road is safe after the battle."):
       n.raising>0?"Keep still by the fire.":n.nearSignal?"E   LIGHT THE SIGNAL":hidden?"Password: Third flame. Light the brazier by the hall.":"Light the brazier beside the northern hall.",13,ink,3);
    c.FitText(1027,328,227,hidden?"60 XP / 35 gold":n.phase==P::Intercept?"60 XP / 30 gold":"60 XP / 20 gold",13,gold);
  } else if(n.Fight()) {
    c.Wrap(1027,252,226,n.phase==P::Exposed?"Dodge the captain's blows. Break his line of fire.":"Stop the courier and defeat the captain by the hall.",13,ink,3);
    for(const auto& actor:s.Combatants())if(N::Member(actor.id)) {
      const float y=306.f+33.f*(actor.id-N::messenger);
      const Rect row{1022,y-2,237,30};
      if((s.TargetActor() && s.TargetActor()->id==actor.id) || row.Contains(drawMouseX,drawMouseY))
        c.RectFill(row,{.33f,.25f,.1f,.65f});
      c.FitText(1027,y,165,actor.Name(),13,actor.health>0?ink:muted);
      const float hp=std::clamp(actor.health/actor.MaxHealth(),0.f,1.f);
      c.Center(1191,y,64,hp>0?std::to_string(int(std::ceil(hp*100)))+"%":"Defeated",11,ink);
      bar(y+19,hp,fire);
      if(hp>0)layoutResult.regions.push_back({row,{Action::WatchTarget,int(actor.id)},true});
    }
  } else {
    // The safe band moves as the runner turns. The pip is the actual range.
    const auto x=[](float metres){return 1027.f+227.f*std::clamp(metres/14.f,0.f,1.f);};
    c.RectFill({1027,250,227,9},{.16f,.12f,.1f,1});
    c.RectFill({1027,250,x(n.radius)-1027,9},{.61f,.19f,.11f,1});
    c.RectFill({x(n.radius),250,x(listening?10.f:12.f)-x(n.radius),9},{.19f,.52f,.37f,1});
    c.RectFill({x(n.range)-2,247,4,15},ink);
    c.Wrap(1027,268,226,chase?"Hit him before he reaches the post!":
      listening?(n.observed<N::recall-.0001f?"You missed his route. Prepare to fight.":n.heard>1.2f?"Courier: The third flame.":n.heard>.15f?"Captain: Which light guides the column?":"Keep 6 to 10 m away until you hear the password."):
      n.phase==P::Waiting?"Approach to 6 m. Attack or follow him.":
      "Keep the mark in the green band. Attack to intercept.",13,ink,3);
    c.FitText(1027,322,164,listening?"Password":chase?"Flight":"Suspicion",12,muted);
    if(listening)c.Center(1199,322,60,Tenths(N::window-n.exchange)+"s",12,fire);
    bar(340,listening?n.heard/N::listen:chase?n.clock/12.f:n.suspicion/N::warning,listening?jade:fire);
    if(!(n.fallen&1))button({1024,352,235,25},"Select courier",Action::WatchTarget,int(N::messenger),n.seen);
  }
  button({1023,383,237,24},"F8   Orders and travel",Action::Dispatch);
 } else if(showTracker && showWatchReceipt) {
  const auto& w=s.Watch();
  c.Gradient(tracker,{.075f,.082f,.055f,.94f},{.027f,.026f,.021f,.83f});
  c.Line(1016,194,1266,194,1,gold);
  c.Center(1025,200,232,"THE SILENT BELL",14,gold);
  c.Center(1025,224,232,"Dispatch complete",14,{.64f,.90f,.55f,1});
  c.FitText(1029,250,223,w.rung?"Received 40 XP and 15 gold":"Received 40 XP and 25 gold",13,ink);
  c.FitText(1029,271,223,w.rung?"Bell sounded":"No alarm / bonus paid",12,muted);
  layoutResult.regions.push_back({tracker,{},false});
  button({1023,302,237,30},"F8   Orders and travel",Action::Dispatch);
 } else if(showTracker && combatLayout && s.Watch().Posted() && (s.Watch().tracking || s.Watch().atPass)) {
  const auto& w=s.Watch();
  constexpr Color copper{1,.58f,.28f,1},jade{.52f,.91f,.72f,1};
  const bool danger=w.alarm>0 || w.arrival>0;
  const auto hue=danger?copper:w.CanRing()?gold:jade;
  c.Gradient(tracker,{.055f,.041f,.027f,.95f},{.027f,.026f,.021f,.78f});
  c.Line(1016,194,1266,194,1,gold);
  c.FitText(1026,200,185,"THE SILENT BELL",14,gold);
  c.Center(1213,200,47,std::to_string(w.Defeated())+" / "+std::to_string(w.Required()),13,ink);
  const char* status=w.Clear()?"Pass secured":w.work>0?"Cutting rope":w.arrival>0?"Reserve inbound":w.rung?"Bell sounded":
    w.cut?"Rope severed":!w.CanRing()?"Lookout down":w.delay>0?"Call disrupted":w.alarm>0?"Raising alarm":"Bell armed";
  const float remaining=w.work>0?w.work:w.arrival>0?w.arrival:w.delay>0?w.delay:w.alarm>0?rpg::GateWatch::soundTime-w.alarm:0;
  const float total=w.work>0?rpg::GateWatch::cutTime:w.arrival>0?rpg::GateWatch::arrivalTime:w.delay>0?4.f:rpg::GateWatch::soundTime;
  c.FitText(1026,226,171,status,14,hue);
  if(remaining>0)c.Center(1201,226,56,Tenths(remaining)+"s",13,hue);
  c.RectFill({1027,247,227,5},{.23f,.16f,.1f,1});
  if(remaining>0)c.RectFill({1027,247,227*std::clamp(1-remaining/total,0.f,1.f),5},hue);
  const char* detail=w.Clear()?(w.nearLedger?"E   TAKE THE LEDGER":"Collect the watch ledger by the eastern hall."):
    w.arrival>0?"Watch the northern road. A third guard is coming.":
    w.alarm>0?"Break sight, interrupt the lookout or cut the rope.":
    w.work>0?"Hold still until the rope breaks.":w.nearBell && w.CanRing()?"E   CUT THE BELL ROPE":
    w.CanRing()?"West wall / E at the rope":"Defeat the remaining sentries.";
  c.Wrap(1027,260,226,detail,13,ink,2);
  layoutResult.regions.push_back({tracker,{},false});
  for(const auto& unit:s.Combatants())if(rpg::GateWatch::Member(unit.id)) {
    const float y=304+25.f*(unit.id-rpg::GateWatch::first);
    const Rect rect{1022,y-2,237,24};
    const bool focused=s.TargetActor() && s.TargetActor()->id==unit.id;
    if(focused || (unit.health>0 && rect.Contains(drawMouseX,drawMouseY)))c.RectFill(rect,{.35f,.25f,.12f,.6f});
    c.FitText(1027,y,166,unit.Name(),12,unit.health<=0?muted:focused?gold:ink);
    const float hp=std::clamp(unit.health/unit.MaxHealth(),0.f,1.f);
    if(hp>0)c.Center(1196,y,56,std::to_string(int(std::ceil(hp*100)))+"%",11,ink);
    else c.FitText(1193,y,61,"Defeated",11,jade);
    if(hp>0) {
      c.RectFill({1027,y+17,224*hp,2},unit.id==rpg::GateWatch::first?Color{.77f,.53f,.97f,1}:copper);
      layoutResult.regions.push_back({rect,{Action::WatchTarget,int(unit.id)},true});
    }
  }
  button({1023,383,237,24},"F8   Orders and travel",Action::Dispatch);
 } else if (showTracker) {
  // Text and a quiet backing preserve the view of the world. The actual entry
  // opens the journal, rather than behaving as a dead decorative rectangle.
  c.Gradient(tracker,{.025f,.021f,.016f,.60f},{.025f,.021f,.016f,.12f});
  c.Line(1020,217,1262,217,1,{.58f,.45f,.25f,.75f});
  c.FitText(1028,198,195,s.ReplayActive()?"VETERAN REHEARSAL":"EXPEDITION",12,gold);
  c.Center(1234,198,25,"J",12,gold);
  if(combatLayout && s.Health()>0 && !s.ReplayActive() && !s.Sparring() && !s.Care().Threatened() && s.Care().wait<=0)
    c.FitText(1028,tracker.y+tracker.h+3,229,"F6   Gate drill",12,gold);
  if(combatLayout && s.Health()>0 && !s.ReplayActive() && !s.Sparring() && (!northern.paid || s.Watch().atPass || s.Watch().atVillage))
    button({1020,tracker.y+tracker.h+22,242,26},northern.paid?"F8   Watch road":s.Watch().Paid()?"F8   Northern orders":"F8   The silent bell",Action::Dispatch);
  c.Paragraph({1028,225,231,questTextHeight},s.Objective(),13,ink,4);
  c.Line(1020,225,1020,225+questTextHeight,2,{gold.x,gold.y,gold.z,.8f});
  layoutResult.regions.push_back({tracker,{Action::Journal},true});
  if(tracker.Contains(drawMouseX,drawMouseY)) c.Line(1020,222,1020,tracker.y+tracker.h-5,2,gold);
  float footer=225+questTextHeight+3;
  if(s.RitualActive() && s.RitualStage()>0 && s.RitualStage()<4) {
    c.RectFill({1028,footer-5,230,3},border);c.RectFill({1028,footer-5,230*s.RitualCharge(),3},{.36f,.65f,.79f,1});
  }
  if(s.CourtChannelSite()>=0) {
    c.RectFill({1028,footer-5,230,3},border);c.RectFill({1028,footer-5,230*s.CourtChannelProgress(),3},{.72f,.40f,.15f,1});
  }
  if(s.SupplyChannelSite()>=0) {
    c.RectFill({1028,footer,230,16},border);
    c.RectFill({1029,footer+1,228*s.SupplyChannelProgress(),14},{.38f,.30f,.10f,1});
    c.Center(1028,footer+1,230,"Recovering supplies",11,ink);footer+=22;
  }
  for(unsigned i=0;i<quests.count;++i) {
    const auto& q=quests.entries[i];if(q.selected)continue;
    const Rect row{1020,footer,242,42};const bool hover=row.Contains(drawMouseX,drawMouseY);
    const bool ready=q.stage==rpg::QuestStage::TurnIn;
    c.Line(row.x,footer,1260,footer,1,{.58f,.45f,.25f,.35f});
    if(hover)c.Gradient(row,{.30f,.24f,.13f,pointerHeld_?.62f:.38f},{.10f,.09f,.06f,.15f});
    c.Center(1024,footer+5,15,ready?"?":q.stage==rpg::QuestStage::Offer?"!":"-",16,ready?gold:muted);
    c.FitText(1043,footer+5,209,q.title,12,hover || ready?gold:ink);
    c.FitText(1043,footer+23,209,q.summary,11,ready?gold:muted);
    layoutResult.regions.push_back({row,{Action::TrackHunt,q.route},true});footer+=44;
  }
  if(navigation_.Status()!=NavigationRoute::State::None) {
   const Color tint=hasWaypoint?Color{.56f,.76f,.88f,1}:gold;
   c.Ring(1040,footer+15,12,{.49f,.39f,.23f,.85f},1);
   if(navigation_.Status()==NavigationRoute::State::Travelling) {
    const auto next=navigation_.Points().front();
    const float angle=std::atan2(next.x-s.Player().x,next.z-s.Player().z)-cameraYaw;
    const auto turn=[&](float x,float y)->Point{return {1040+std::cos(angle)*x-std::sin(angle)*y,footer+15+std::sin(angle)*x+std::cos(angle)*y};};
    c.Triangle(turn(0,-9),turn(-5,6),turn(5,6),tint);
   } else c.Diamond(1040,footer+15,4,4,tint);
   c.FitText(1058,footer,196,hasWaypoint?"Route to waypoint":"Route to objective",11,tint);
   c.FitText(1058,footer+16,196,navigation_.Status()==NavigationRoute::State::Arrived?"Destination reached":
     navigation_.Status()==NavigationRoute::State::Unreachable?"No walkable route":
     std::to_string(int(std::ceil(navigation_.Distance())))+" m on foot",12,ink);
  }
 }
 if(showQuestNotices) {
  float y=177;unsigned drawn=0;
  for(const auto& n:questActivity_.Notices())if(n.remaining>0) {
    if(drawn>=noticeCount)break;++drawn;
    const float opacity=n.Opacity(),slide=(1-std::clamp((5-n.remaining)/.2f,0.f,1.f))*5;
    const Color accent{gold.x,gold.y,gold.z,opacity};const float top=y+slide;
    c.Gradient({394,top,492,68},{.025f,.021f,.016f,.62f*opacity},{.025f,.021f,.016f,.08f*opacity});
    c.Center(406,top+3,468,n.Label(),10,accent);
    c.Center(406,top+17,468,n.title,17,{ink.x,ink.y,ink.z,opacity});
    if(c.Lines(468,n.detail,13).size()==1)c.Center(406,top+39,468,n.detail,13,accent);
    else c.Paragraph({406,top+37,468,28},n.detail,13,accent,2);
    y+=72;
  }
 }
 if (s.Sparring() || s.SparringReportTime()>0) {
  layoutResult.regions.push_back({{470,105,506,81},{},false});
  c.Window({470,105,506,81});
  c.Text(485,113,s.Sparring()?"SPARRING  /  "+std::to_string(int(std::ceil(s.SparringSeconds())))+" seconds":s.SparringResult(),17,gold);
  c.Text(485,141,"Dealt "+std::to_string(s.SparringDamageDealt())+"  /  Taken "+std::to_string(s.SparringDamageTaken())+"  /  No XP or loot",13);
  c.Text(485,164,s.Sparring()?"E stops. Nonlethal. Potions are consumed normally.":"Health and consumables are not refunded. E at the post starts again.",11,muted);
 }
 if((s.ReplayActive() || s.ReplayReportTime()>0) && panel==Panel::None && !characterOpen) {
  const auto& report=s.ReplayReport();
  const Rect board{20,24,360,148};layoutResult.regions.push_back({board,{},false});c.Window(board);
  c.FitText(34,34,332,s.ReplayActive()?"VETERAN REHEARSAL":report.victory?"REHEARSAL COMPLETE":"REHEARSAL ENDED",16,gold);
  c.Text(34,61,"Time "+std::to_string(int(report.seconds))+" s / Interrupts "+std::to_string(report.interrupts),13,ink);
  c.Text(34,83,"Dealt "+std::to_string(int(report.damage))+" / Taken "+std::to_string(int(report.taken)),13,ink);
  c.Text(34,105,"Absorbed "+std::to_string(int(report.absorbed))+" / No XP or loot",12,muted);
  if(s.ReplayActive()) button({34,130,330,28},"End rehearsal / keep campaign",Action::EndReplay);
  else c.FitText(34,140,330,"Health and consumables are not refunded.",12,muted);
 }
 c.Skin({0,704,1280,16},7,{.65f,.64f,.57f,1});
 const float xp=s.Level()==rpg::levelCap?1.f:float(s.Experience()-s.LevelStartExperience())/(s.NextLevelExperience()-s.LevelStartExperience());
 const auto drawHotbars=[&]() {
 HudSection section(c,layoutResult.regions,drawMouseX,drawMouseY,actionTransform);
 // Gaps and ornament belong to the dock too: dropping between two cells
 // must not be mistaken for removing the spell into the world.
 layoutResult.regions.push_back({{328,592,624,118},{},false});
 c.Window({344,648,592,62}); c.Scroll(329,676,-1,1.5f); c.Scroll(951,676,1,1.5f);
 c.Window({344,592,592,57});
 c.RectFill({442,650,397,2},border); c.RectFill({442,650,397*xp,2},{.55f,.63f,.29f,1});
 for (int slotIndex=0;slotIndex<hotbarSlots;++slotIndex) {
  const int i=HotbarSpell(slotIndex,s.Class());
  const float x=350+(slotIndex%10)*58.f,y=slotIndex<10?653.f:597.f; const Rect rect{x,y,54,51};
  const bool hover=rect.Contains(drawMouseX,drawMouseY);
  if(i<0) c.EmptySlot(rect);
  else {
    c.Frame(rect,{.08f,.12f,.055f,1},i==1 && s.EmpoweredReady()?classAccent:hover?gold:border);
    AbilityArtwork(c,{x+4,y+4,46,43},i,s.Class());
  }
  const bool ready=!CapturesMovement() && i>=0 && (rpg::ValidSpell(i)?std::string(s.AbilityStatus(i))=="READY":CanUse(s,Item::Potion));
  const bool fold=i==3 && s.CanFoldPrayer();
  const float cooldown=i<0 || fold?0:rpg::ValidSpell(i)?s.Cooldown(i):s.PotionCooldown();
  if(fold) {
    c.Gradient({x+4,y+24,46,23},{.12f,.4f,.55f,.15f},{.05f,.14f,.22f,.95f});
    c.Center(x+4,y+27,46,Number(s.PrayerCapacity()),15,{.67f,.94f,1,1});
    c.Line(x+4,y+4,x+50,y+4,2,{.66f,.92f,1,1});
  }
  if(i>=0 && !ready) c.RectFill({x+4,y+4,46,43},{.02f,.025f,.01f,.36f});
  // Readiness stays legible without relying solely on dimmed artwork.
  if(i>=0 && cooldown<=0) c.Line(x+7,y+48,x+47,y+48,2,
    ready?Color{.64f,.79f,.45f,.9f}:Color{.65f,.29f,.20f,.85f});
  if(cooldown>0) {
    const float fraction=std::clamp(cooldown/(rpg::ValidSpell(i)?s.AbilityCooldown(i):3.f),0.f,1.f);
    c.CooldownSweep({x+4,y+4,46,43},fraction);
    if(cooldown<=1) {
      const float returning=1-cooldown;
      c.Gradient({x+4,y+4,46,43},{1,.56f,.12f,.12f+returning*.16f},{.60f,.24f,.05f,0});
      c.Line(x+5,y+48,x+49,y+48,1,{1,.73f,.24f,.45f+returning*.4f});
    }
    c.Center(x,y+19,54,Seconds(cooldown),19,cooldown<=1?Color{1,.86f,.52f,1}:ink);
  }
  if(hover) c.RectFill({x+3,y+3,48,45},{.85f,.65f,.3f,(pointerHeld_?.23f:.12f)*std::min(1.f,hoverTime_*8+.15f)});
  if(i>=0 && !CapturesMovement() && !dragging_) {
    const float returned=abilityFeedback_.Ready(i),used=abilityFeedback_.Used(i);
    if(used>0) {
      c.Gradient({x+4,y+4,46,43},{1,.86f,.59f,used*.32f},{1,.68f,.28f,0});
      c.Line(x+5,y+5,x+49,y+5,2,{1,.91f,.71f,used*.85f});
    }
    if(returned>0) {
      const float pulse=std::sin(returned*3.14159265f),spread=(1-returned)*7;
      for(float side:{-1.f,1.f})for(float vertical:{-1.f,1.f}) {
        const float px=x+27+side*(23+spread),py=y+25+vertical*(22+spread);
        c.Line(px-side*7,py,px+side*2,py,1.6f,{1,.83f,.45f,pulse*.8f});
        c.Line(px,py-vertical*7,px,py+vertical*2,1.6f,{1,.88f,.60f,pulse*.8f});
      }
      c.Gradient({x+4,y+4,46,43},{1,.82f,.42f,pulse*.17f},{1,.86f,.61f,0});
    }
  }
  if(i==4) c.Center(x+32,y+32,18,std::to_string(s.Potions()),12,ink);
  // A dark key plate keeps the binding legible over bright spell artwork.
  const float keyWidth=slotIndex<10?14.f:42.f;
  c.Gradient({x+3,y+2,keyWidth,13},{.015f,.014f,.012f,.94f},{.04f,.03f,.02f,.65f});
  c.Text(x+5,y+1,BindingLabel(slotIndex),slotIndex<10?13.f:11.f,{1,.94f,.76f,1});
  if(dragging_ && dragSpell_>=0 && hover) {
    c.Frame({x+1,y+1,52,49},{0,0,0,0},{.95f,.79f,.41f,1});
    c.Line(x+5,y+48,x+49,y+48,2,{1,.91f,.68f,1});
  }
  if(slotIndex==drillSlot && !dragging_) {
    const bool available=ready || s.CanBufferAttack(i);
    const Color accent=available?Color{1,.81f,.37f,1}:Color{.66f,.57f,.42f,.82f};
    const float t=2*std::sin(time*5);
    for(float side:{-1.f,1.f}) {
      const float cx=x+27+side*24;
      c.Line(cx,y+17,cx,y+33,2,accent);
      c.Line(cx,y+25,cx-side*(5+t),y+21,2,accent);
      c.Line(cx,y+25,cx-side*(5+t),y+29,2,accent);
    }
  }
  if(i>=0 && i==s.QueuedAttack()) {
    c.Line(x+4,y+47,x+50,y+47,3,classAccent);
    c.Center(x,y+33,54,"NEXT",10,ink);
  }
  if(i>=0 && (s.ChainReady(i) || s.DisciplineReady(i)) && (ready || s.CanBufferAttack(i))) {
    const float pulse=.55f+.20f*std::sin(time*5);
    const Color glow=s.DisciplineReady(i)?Color{classAccent.x,classAccent.y,classAccent.z,pulse}:Color{.85f,.73f,.38f,pulse};
    c.Line(x+2,y+2,x+52,y+2,2,glow);c.Line(x+2,y+49,x+52,y+49,2,glow);
    c.Line(x+2,y+2,x+2,y+49,2,glow);c.Line(x+52,y+2,x+52,y+49,2,glow);
    if(s.ChainReady(i))c.Center(x+34,y+33,18,std::to_string(s.ChainSteps()),11,gold);
  }
  layoutResult.regions.push_back({rect,{Action::Hotbar,slotIndex},ready || (!CapturesMovement() && s.CanBufferAttack(i))});

 }
 };
 drawHotbars();
 {
 HudSection section(c,layoutResult.regions,drawMouseX,drawMouseY,castTransform);
 if(drill) {
   const int step=practice_.confirmed,next=practice_.Next();
   const bool done=next<0;
   const Color checked{.55f,.93f,.64f,1};
   c.Skin({470,488,340,44},8,{1,1,1,1});
   c.Gradient({475,492,330,36},{.046f,.067f,.073f,.97f},{.022f,.026f,.03f,.90f});
   for(int j=0;j<3;++j) {
     const float x=479.f+j*39;
     const Color mark=j<step?checked:j==step?gold:border;
     if(j<2)c.Line(x+31,510,x+39,510,2,j<step?checked:border);
     c.Frame({x,494,31,31},{.06f,.04f,.03f,1},mark);
     AbilityArtwork(c,{x+2,496,27,27},ComboPractice::skills[j],s.Class(),j>step?.48f:1.f);
     if(j<step) {
       c.RectFill({x+14,513,16,12},{.02f,.09f,.04f,.93f});
       c.Line(x+17,518,x+21,522,2,checked);c.Line(x+21,522,x+28,515,2,checked);
     } else if(j==step)c.Diamond(x+15,494,4,3,gold);
   }
   if(done) {
     c.FitText(597,495,166,"Sequence completed",13,checked);
     c.FitText(597,511,166,"Successful attempts",11,ink);
     c.Center(755,502,45,std::to_string(practice_.completed),15,checked);
   } else {
     const std::string status=s.AbilityStatus(next);
     const bool queued=s.QueuedAttack()==next;
     const auto hint=drillSlot<0?"Bind from N":queued?"Queued":
       status=="READY"?"Next hit":s.CanBufferAttack(next)?"Can queue":status.c_str();
     c.FitText(597,494,148,s.Spell(next).name,13,gold);
     c.FitText(597,510,148,hint,11,ink);
     if(drillSlot>=0)c.Center(746,495,55,BindingLabel(drillSlot),13,ink);
     if(step>0)c.Center(746,510,55,Seconds(s.ChainSeconds())+"s",11,muted);
   }
   const float fraction=done?practice_.receipt/1.45f:s.ChainSeconds()/5.f;
   c.RectFill({477,527,326*std::clamp(fraction,0.f,1.f),2},done?checked:classAccent);
 } else if(s.ChainSteps()>0 && !HasPanels()) {
   c.Gradient({480,518,290,16},{.06f,.04f,.025f,.82f},{.06f,.04f,.025f,.24f});
   c.FitText(486,520,278,(s.ChainSteps()>=2?"CHAIN READY":"CHAIN STARTED")+std::string(" / ")+std::to_string(s.ChainSteps())+" / "+Seconds(s.ChainSeconds())+"s",10,gold);
   c.RectFill({485,532,280*s.ChainSeconds()/5,1},classAccent);
 }
 const auto opportunity=ReadOpportunity(s);
 if(opportunity.phase!=OpportunityView::Phase::None && !HasPanels()) {
   using P=OpportunityView::Phase;
   const bool collecting=opportunity.phase==P::Elements,guard=opportunity.phase==P::Guard,mobile=opportunity.phase==P::Casting;
   const bool shieldQueued=opportunity.phase==P::GuardQueued;
   const float fraction=std::clamp(opportunity.remaining/opportunity.duration,0.f,1.f);
   const float opacity=shieldQueued?1.f:combat::Smooth(opportunity.remaining/.16f)*combat::Smooth((opportunity.duration-opportunity.remaining)/.10f);
   c.Skin({475,559,330,31},8,{1,1,1,opacity});
   c.Gradient({480,562,320,25},{classAccent.x*.24f,classAccent.y*.24f,classAccent.z*.24f,opacity*.9f},{.025f,.022f,.018f,opacity*.65f});
   AbilityArtwork(c,{480,562,25,25},opportunity.icon,s.Class(),opacity);
   c.FitText(511,561,234,shieldQueued?"SHIELD QUEUED":guard?"PARRY WINDOW":rpg::DisciplineName(s.Class()),12,{ink.x,ink.y,ink.z,opacity});
   c.Center(753,561,45,Seconds(opportunity.remaining)+"s",11,{classAccent.x,classAccent.y,classAccent.z,opacity});
   std::string hint;
   if(shieldQueued)hint="Finish the swing, then raise the shield";
   else if(guard)hint=s.ShieldThreat()?"Turning to the selected attacker":"Face the incoming strike";
   else if(mobile)hint="Moving cast / already committed";
   else if(!collecting){const auto keys=OpportunityBindings(s);hint=keys.empty()?"Assign a matching spell from N":
     std::string(s.Class()==rpg::ClassId::Mage?"Moving cast: ":"Empowered hit: ")+keys;}
   if(collecting){
     const char* names[]={"Fire imprint","Frost imprint","Arcane imprint"};
     const Color colors[]={{1,.59f,.26f,opacity},{.56f,.84f,1,opacity},{.83f,.65f,1,opacity}};
     for(int n=0;n<3;++n){const bool earned=(opportunity.elements&(1u<<n))!=0;const float x=511+n*96.f;
       c.Frame({x,578,7,7},earned?colors[n]:Color{.08f,.07f,.06f,opacity},earned?colors[n]:border);
       c.FitText(x+11,576,78,names[n],11,earned?colors[n]:Color{.47f,.44f,.39f,opacity});}
   }else c.FitText(511,576,s.Class()==rpg::ClassId::Mage?244.f:284.f,hint,10,{.83f,.81f,.72f,opacity});
   if(s.Class()==rpg::ClassId::Mage && !collecting){
     const Color colors[]={{1,.48f,.18f,opacity},{.43f,.8f,1,opacity},{.78f,.55f,1,opacity}};
     for(int n=0;n<3;++n){const float x=765+n*11.f;const bool earned=(opportunity.elements&(1u<<n))!=0;
       c.Frame({x,578,8,8},earned?colors[n]:Color{.08f,.07f,.06f,opacity},earned?colors[n]:border);}
   }
   c.RectFill({480,588,320*fraction,1},{classAccent.x,classAccent.y,classAccent.z,opacity*.85f});
 }else if(!drill && s.EvasionSeconds()>0 && !ReadWorldInteraction(s).Active() && worldInteraction_.Opacity()<=0)
   c.Center(505,505,270,"EVASION / "+Seconds(s.EvasionSeconds())+"s",12,classAccent);
 const auto cast=ReadPlayerCast(s);
 const float receipt=castReceipt_.Opacity();
 if(s.Class()==rpg::ClassId::Priest && cast.ability==3) {
   const Color warm{1,.85f,.49f,1},ice{.62f,.9f,1,1},leaf{.58f,1,.75f,1};
   const float duration=s.RecoveryCastDuration();
   const bool fold=s.CanFoldPrayer();
   int key=-1;
   for(int slot=0;slot<hotbarSlots;++slot)
     if(HotbarSpell(slot,s.Class())==3){key=slot;break;}
   c.Gradient({438,506,384,52},{.082f,.064f,.044f,.98f},{.021f,.031f,.045f,.95f});
   c.Skin({441,514,40,40},8);
   AbilityArtwork(c,{444,517,34,34},3,s.Class());
   c.FitText(485,509,149,s.Spell(3).name,12,warm);
   const float heal=std::min(s.MaxHealth()-s.Health(),s.MendHealingNow());
   c.FitText(638,509,54,"+"+Number(heal),12,leaf);
   c.Center(697,509,44,Tenths(cast.remaining)+"s",11,ink);
   c.Center(741,509,77,"X / Cancel",10,ink);
   c.Skin({481,526,335,15},8);
   const float fill=325*cast.progress;
   c.Gradient({486,529,fill,9},{1,.82f,.41f,1},{.59f,.27f,.04f,1});
   for(int n=1;n<4;++n) {
     const float x=486+325*.25f*n;
     c.Line(x,527,x,539,1.8f,cast.progress>=.25f*n?ice:muted);
   }
   c.Line(486+fill,527,486+fill,539,1.4f,ink);
   // Danger marks share the heal clock. A warning behind cover or a swing
   // outside its sector should not predict an interruption.
   bool danger=false;
   for(unsigned n=0;n<incoming.count;++n){
     const auto& row=incoming.rows[n];
     if(!row.threatens || row.actor.windup>cast.remaining)continue;
     danger=true;
     const float x=486+325*(cast.progress+row.actor.windup/duration);
     for(float side:{-1.f,1.f})c.Line(x+side*4,526,x,532,2,{1,.31f,.16f,1});
     c.Line(x,532,x,539,2,{1,.31f,.16f,1});
   }
   const auto caption=fold?"Turn into ward":"Ward at first mark";
   if(key>=0)c.Center(484,541,40,BindingLabel(key),11,fold?warm:muted);
   c.FitText(526,540,115,caption,12,fold?ice:muted);
   if(fold)c.FitText(643,540,26,Number(s.PrayerCapacity()),12,ice);
   if(s.QueuedAttack()>=0)c.FitText(671,541,139,s.Spell(s.QueuedAttack()).name,11,leaf);
   else if(danger)c.FitText(671,541,139,"Hit before heal",11,{1,.51f,.31f,1});
   else if(s.CanBufferAttack(0) || s.CanBufferAttack(1))c.FitText(671,541,139,"Queue next spell",11,leaf);
   layoutResult.regions.push_back({{438,506,384,52},{},false});
 } else if(releaseMeter_.Opacity()>0 && !ReadWorldInteraction(s).Active() && cast.ability!=3) {
   using P=ReleaseMeter::Phase;using F=rpg::CastFailure;
   const auto& m=releaseMeter_;const float a=m.Opacity();
   const bool prep=m.phase==P::Preparing,flight=m.phase==P::Flying;
   const bool failed=m.failure!=F::None || m.phase==P::Absorbed;
   const bool bow=s.Class()==rpg::ClassId::Scout;
   const Color light=failed?Color{1,.42f,.28f,a}:bow && prep?Color{.77f,.88f,.43f,a}:prep?Color{.42f,.82f,1,a}:
     flight?Color{1,.72f,.27f,a}:Color{.63f,.94f,.62f,a};
   const char* stage=bow?(
      m.phase==P::Missed?"Arrow missed":m.phase==P::Absorbed?"Arrow deflected":
      m.failure==F::Cover?"Line blocked":m.failure==F::Range?"OUT OF RANGE":
      m.failure==F::Lost?"Arrow target lost":m.failure==F::Movement?"Draw broken":
      m.failure==F::Manual?"Bow lowered":m.phase==P::Pinned?"Pinned":
      m.phase==P::Pursuit?"Pursuit hit":prep?"Drawing bow":flight?"Arrow in flight":"Arrow hit"):
      m.failure==F::Cover?"Cover blocks spell":m.failure==F::Range?"OUT OF RANGE":
      m.failure==F::Lost?"Spell target lost":m.failure==F::Movement?"Interrupted":
      m.failure==F::Manual?"Cast cancelled":m.phase==P::Absorbed?"Spell absorbed":
      prep?"Preparing spell":flight?"In flight":"Spell landed";
   c.Gradient({445,511,360,45},{.052f,.045f,.038f,.96f*a},{.02f,.025f,.036f,.88f*a});
   c.Skin({445,517,35,35},8,{1,1,1,a});
   AbilityArtwork(c,{448,520,29,29},m.ability,s.Class(),a);
   c.FitText(485,514,134,stage,11,light);
   c.FitText(623,514,106,m.TargetName(s),11,{ink.x,ink.y,ink.z,a});
   if(prep)c.Center(730,514,72,"X / Cancel",10,{1,.87f,.66f,a});
   else if(flight && s.Dashing())c.Center(730,514,72,"Evading",10,{.65f,.90f,1,a});
   c.Skin({481,531,322,22},8,{1,1,1,a});
   const float w=312*m.fraction;
   c.Gradient({486,535,w,14},{light.x*.64f,light.y*.63f,light.z*.54f,a},{light.x*.28f,light.y*.25f,light.z*.23f,a});
   if(m.Active()){
     c.Line(486+w,534,486+w,550,1.5f,light);
     if(prep && !failed && s.Cooldown(2)<=0) {
       const float start=1-.22f*s.AttackRate()/combat::StrokeStart(s.HeavyAttack());
       c.Line(486+312*std::max(0.f,start),550,798,550,2,{.66f,.85f,1,a});
     }
   }
   c.FitText(489,535,144,s.Spell(m.ability).name,11,{ink.x,ink.y,ink.z,a});
   const auto& landing=s.ScoutExit();
   if(landing.visible && (landing.obstructed || landing.aim==F::Range || landing.aim==F::Cover)) {
     const char* warning=landing.obstructed?"Short step":landing.aim==F::Range?"Beyond range":"Line blocked";
     c.FitText(637,535,107,warning,10,{1,.55f,.32f,a});
   } else if(s.QueuedAttack()==2) {
     const char* direction=bow?(s.DodgeSide()<0?"Step left":s.DodgeSide()>0?"Step right":"Step back"):"Blink queued";
     c.FitText(637,535,107,direction,10,{1,.88f,.49f,a});
   } else if(bow && s.Dashing()) {
     if(s.QueuedAttack()==0 || s.QueuedAttack()==12)
       c.FitText(637,535,m.Active()?107.f:156.f,"Shot on landing",10,{1,.88f,.49f,a});
     else for(int slot=0;slot<hotbarSlots;++slot) {
       const int action=HotbarSpell(slot,s.Class());
       if((action==0 || action==12) && s.CanBufferAttack(action)) {
         c.FitText(637,535,107,BindingLabel(slot)+" / "+s.Spell(action).name,10,{.85f,1,.53f,a});break;
       }
     }
   } else if(!failed && (s.CanBufferAttack(2) || (flight && s.CanEvadeAfterRelease()))) {
     for(int slot=0;slot<hotbarSlots;++slot)if(HotbarSpell(slot,s.Class())==2) {
       c.FitText(637,535,107,BindingLabel(slot)+(bow?" + A / D":" / "+std::string(s.Spell(2).name)),10,{1,.89f,.67f,a});break;
     }
   }
   if(m.Active())c.Center(745,535,51,Seconds(m.seconds)+"s",11,{ink.x,ink.y,ink.z,a});
   layoutResult.regions.push_back({{445,511,360,45},{},false});
 } else if(cast.ability>=0 || receipt>0) {
   const int ability=cast.ability>=0?cast.ability:castReceipt_.ability;
   const bool preparing=cast.ability>=0;
   const float opacity=preparing?1.f:receipt;
   c.Skin({475,534,330,21},8,{1,1,1,opacity});
   const Color castColor=!preparing?(castReceipt_.interrupted?Color{.72f,.19f,.12f,receipt}:Color{1,.82f,.41f,receipt}):
     ability==3?Color{.55f,.64f,.35f,1}:classAccent;
   c.Gradient({480,538,320*(preparing?cast.progress:1),13},castColor,{castColor.x*.35f,castColor.y*.35f,castColor.z*.35f,castColor.w});
   if(preparing)c.Line(480+320*cast.progress,537,480+320*cast.progress,552,1.5f,{1,.89f,.62f,.9f});
   c.Skin({445,530,28,28},8,{1,1,1,opacity});AbilityArtwork(c,{448,533,22,22},ability,s.Class(),opacity);
   const bool raised=!preparing && ability==3 && !castReceipt_.interrupted &&
     s.Class()==rpg::ClassId::Priest && prayer_.initial>0 && prayer_.restored==0;
   c.FitText(486,538,preparing?238.f:174.f,raised?"Light ward":s.Spell(ability).name,11,{ink.x,ink.y,ink.z,opacity});
   c.Center(preparing?740.f:668.f,538,preparing?57.f:129.f,preparing?Seconds(cast.remaining)+"s":castReceipt_.interrupted?"Interrupted":raised?"Ward raised":"Released",11,{ink.x,ink.y,ink.z,opacity});
   layoutResult.regions.push_back({{445,530,360,28},{},false});
 }
 else {
   const auto current=ReadWorldInteraction(s);
   const auto action=current.Active()?current:worldInteraction_.action;
   const float opacity=current.Active()?1.f:worldInteraction_.Opacity();
   if(action.Active() && opacity>0) {
     const bool done=!current.Active() && worldInteraction_.completed;
     const Color accent=current.Active()?Color{.72f,.56f,.29f,opacity}:
       done?Color{.40f,.68f,.38f,opacity}:Color{.73f,.28f,.18f,opacity};
     c.Center(475,514,330,current.Active()?"Remain still to finish":done?"Action completed":"Action interrupted",11,{ink.x,ink.y,ink.z,opacity});
     c.Skin({475,534,330,21},8,{1,1,1,opacity});
     const float progress=std::clamp(action.progress,0.f,1.f);
     c.Gradient({480,538,320*progress,13},accent,{accent.x*.35f,accent.y*.35f,accent.z*.35f,opacity});
     if(current.Active())c.Line(480+320*progress,537,480+320*progress,552,1.5f,{1,.89f,.62f,opacity});
     c.FitText(486,538,245,action.name,11,{ink.x,ink.y,ink.z,opacity});
     c.Center(740,538,57,current.Active()?Seconds(action.duration*(1-progress))+"s":done?"Done":"Stopped",11,{ink.x,ink.y,ink.z,opacity});
     layoutResult.regions.push_back({{475,510,330,48},{},false});
   }
 }
 }
 // Keep the combat center for casts and abilities. Utility navigation belongs
 // on the lower edge, as in the PvE reference, outside the action rows.
 if (panel==Panel::None) {
  const char* labels[]={"C","I","N","M","J","Esc"};
  const char* hints[]={"C Gear","I Bag","N Build","M Atlas","J Journal","Esc"};
  const Action actions[]={Action::Character,Action::Inventory,Action::Build,Action::Map,Action::Journal,Action::Menu};
  for(int i=0;i<6;++i) {
   const Rect nav{1034+i*39.f,677,36,30};
   button(nav,labels[i],actions[i]);
   layoutResult.regions.back().hint=hints[i];
   if((i==0 && characterOpen) || (i==1 && inventoryOpen))
    c.Line(nav.x+7,nav.y+nav.h-3,nav.x+nav.w-7,nav.y+nav.h-3,2,gold);
  }
 }
 if (s.TalentPoints()>0) {
  if(panel==Panel::None) {
   c.Oval(1130,674,9,9,{.35f,.20f,.06f,1}); c.Ring(1130,674,9,gold);
   c.Center(1121,667,18,std::to_string(s.TalentPoints()),12,ink);
   layoutResult.regions.push_back({{1121,665,18,18},{Action::Build},true});
  }
 }
 c.Text(22,674,std::to_string(s.Gold())+" gold",16,gold);
 if(lootCard) {
  const bool receipt=lootReport.remaining>0;
  const auto& shown=receipt?lootReport:nearbyLoot;
  const float alpha=nearbyLoot.bodies?1.f:std::clamp(lootReport.remaining/.6f,0.f,1.f);
  const auto lootTint=[&](Color color){color.w*=alpha;return color;};
  const auto box=lootBounds;const float x=box.x,y=box.y,w=box.w;
  c.Skin(box,16,{1,1,1,alpha});
  c.FitText(x+14,y+10,w-28,receipt?(shown.gold || shown.potions?"SPOILS RECEIVED":shown.blocked?"BAG IS FULL":"REMAINS SEARCHED"):"NEARBY SPOILS",14,lootTint(gold));
  c.FitText(x+14,y+31,w-28,std::string(receipt?"Searched remains: ":"Within reach: ")+std::to_string(shown.bodies),11,lootTint(muted));
  c.Oval(x+26,y+65,8,8,lootTint(gold));c.Ring(x+26,y+65,5,lootTint(border),1);
  c.FitText(x+42,y+57,w*.46f-42,(receipt?"+":"")+std::to_string(shown.gold)+" gold",13,lootTint(ink));
  Icon(c,{x+w*.48f,y+50,30,30},Item::Potion,alpha);
  c.FitText(x+w*.48f+36,y+57,w*.52f-48,(receipt?"+":"")+std::to_string(shown.potions)+" potions",13,lootTint(ink));
  layoutResult.regions.push_back({box,{},false});
  if(nearbyLoot.bodies) {
   button({x+12,y+91,w-24,27},receipt && shown.blocked?"Collect remaining spoils":"Collect all nearby spoils",Action::CollectLoot);
   if(receipt && shown.blocked)c.FitText(x+14,y+78,w-28,"Left on remains: "+std::to_string(shown.blocked),10,{1,.67f,.35f,1});
  } else c.FitText(x+14,y+96,w-28,shown.blocked?"Unclaimed spoils remain":shown.gold || shown.potions?"Stored in your bag and purse":"No additional spoils",11,lootTint(muted));
 }
 c.Text(22,695,"WASD Move   LMB View   RMB Turn   F11 Display",11,muted);
 if (!characterOpen && panel!=Panel::Quest) c.Wrap(22,614,std::min(385.f,actionTransform.X(328)-34),s.Message(),14,ink,3);
 if (panel==Panel::None && s.Health()>0) {
  if (showInteractionPrompt) {
   const float w=std::min(510.f,c.Width(interactionPrompt,14)+30);c.Frame({640-w/2,360,w,27});c.Center(640-w/2,365,w,interactionPrompt,14,gold);
  }
  if (s.Channeling()) {
    HudSection section(c,layoutResult.regions,drawMouseX,drawMouseY,castTransform);
    c.RectFill({470,586,340,3},border); c.RectFill({470,586,340*s.ChannelProgress(),3},blue);
  }
 }

 // Independent side windows: no world dimming, keyboard movement remains live.
 if (characterOpen) {
  blockWindow({12,116,438,500});
  c.Banner({30,106,265,31},s.Nickname(),19,true); close({420,121,24,24},Panel::Character);
  c.Frame({65,146,188,23},{.16f,.29f,.26f,1},{.42f,.47f,.32f,1});
  c.Center(65,151,188,"Level "+std::to_string(s.Level())+"  /  "+s.ClassName(),12);
  c.Alcove({65,176,188,329});
  const Rect display{70,181,178,316};
  layoutResult.regions.push_back({display,{Action::InspectOutfit},true});
  auto clothes=s.Items();
  const int trying=fitting.ApplyToCopy(clothes);
  const auto difference=FittingRoom::Compare(s.Items(),clothes);
  auto appearance=s.Look();
  if(fitting.Trying(Item::Helm) && clothes.Worn(rpg::GearSlot::Head)==Item::Helm)appearance.hideHelm=false;
  if(fitting.Trying(Item::Cloak) && clothes.Worn(rpg::GearSlot::Back)==Item::Cloak)appearance.hideCloak=false;
  const auto outfit=CharacterOutfit::From(clothes,s.Class(),appearance);
  const auto p=c.P(70,181);
  const visual::StageLighting alcove{.55f,.05f,false};
  if (renderer.BeginPortrait(p.x,p.y,display.w*c.layout.scale/renderer.Width(),display.h*c.layout.scale/renderer.Height(),fitting.Zoom(),false,visual::ModelScale(outfit.model),&alcove)) {
   auto pose=fitting.Pose(time,s.Class(),outfit.weapon);
   DrawCharacter(renderer,{0,0},0,previewYaw,
     {s.ClassInfo().color[0],s.ClassInfo().color[1],s.ClassInfo().color[2],1},0,0,outfit,pose);
   renderer.EndPortrait();
  }
  if(trying || (dragging_ && compatibleGear!=rpg::GearSlot::None)) {
    c.Gradient({70,181,178,25},{.02f,.12f,.13f,.96f},{.02f,.07f,.08f,.75f});
    c.Center(70,186,178,dragging_?"Drop to try on":"Fitting only",12,gold);
  }
  if(display.Contains(drawMouseX,drawMouseY) && !dragging_) {
    c.Gradient({70,466,178,31},{.01f,.02f,.025f,.4f},{.01f,.02f,.025f,.92f});
    c.Center(70,475,178,"Drag / Wheel / RMB reset",11,ink);
  }
  using G=rpg::GearSlot;
  const G left[]={G::Chest,G::Legs,G::Feet,G::Shoulders,G::Back};
  const G right[]={G::Weapon,G::Offhand,G::Head,G::Hands,G::Waist};
  const char* leftLabels[]={"Chest","Legs","Feet","Shoulders","Back"};
  const char* rightLabels[]={"Weapon","Off hand","Head","Hands","Waist"};
  for (int row=0;row<5;++row) {
   const float y=190+row*64.f;
   slot({23,y,38,40},s.Items().Worn(left[row]),false,-1,int(left[row]));
   slot({258,y,38,40},s.Items().Worn(right[row]),false,-1,int(right[row]));
   c.Center(15,y+44,54,leftLabels[row],10,muted);
   c.Center(251,y+44,52,rightLabels[row],10,muted);
  }
  if(dragging_ && compatibleGear!=G::None)
    c.FitText(26,520,266,std::string("Fits highlighted slot / ")+s.ItemDefinition(inspectedGear).name,11,gold,true);
  else {
    button({26,512,trying?73.f:129.f,27},"Basic",Action::PreviewStrike,0,outfit.weapon);
    if(trying)button({102,512,114,27},"Clear fitting",Action::ClearFitting);
    button({trying?219.f:162.f,512,trying?72.f:129.f,27},"Heavy",Action::PreviewStrike,1,outfit.weapon);
  }
  const auto visibility=[&](float x,G slot,bool hidden,const char* label) {
    const Rect box{x,545,129,27};
    c.Button(box,true,box.Contains(drawMouseX,drawMouseY));
    c.Frame({x+9,552,13,13},{.035f,.055f,.05f,1},hidden?muted:gold);
    if(!hidden) {
      c.Line(x+11,558,x+15,562,2,gold);c.Line(x+15,562,x+21,554,2,gold);
    }
    c.Center(x+25,550,98,label,13,hidden?muted:ink);
    layoutResult.regions.push_back({box,{Action::ShowGear,int(slot)},true});
  };
  visibility(26,G::Head,s.Look().hideHelm,"Show helm");
  visibility(162,G::Back,s.Look().hideCloak,"Show cloak");
  button({26,579,34,27},"<",Action::RotatePreview,-1);
  button({64,579,63,27},"Front",Action::RotatePreview,0);
  button({131,579,34,27},">",Action::RotatePreview,1);
  button({174,579,117,27},inventoryOpen?"Close bag [I]":"Open bag [I]",Action::Inventory);
  c.Frame({304,152,132,449},{.07f,.12f,.10f,1});
  c.Gradient({309,157,122,75},{.28f,.20f,.09f,.5f},{.08f,.05f,.025f,.3f});
  c.Center(304,163,132,"VITALITY",12,gold);
  c.Center(310,186,120,std::to_string(int(s.Health()))+" / "+std::to_string(int(s.MaxHealth())),16);
  c.Frame({314,211,112,12});
  c.Gradient({317,214,106*std::clamp(s.Health()/s.MaxHealth(),0.f,1.f),6},{.56f,.27f,.20f,1},{.28f,.08f,.07f,1});
  c.Center(304,239,132,"COMBAT",12,gold);
  c.Frame({312,260,116,49},{.13f,.20f,.14f,1});
  Icon(c,{316,265,32,36},Item::Shield);
  c.Text(354,266,"Armor",12,muted); c.Text(354,282,std::to_string(int(s.DamageReduction())),20,ink);
  const auto delta=[&](float x,float y,float width,int value){
    if(value)c.Center(x,y,width,(value>0?"+":"")+std::to_string(value),13,
      value>0?Color{.42f,.97f,.85f,1}:Color{1,.51f,.36f,1});
  };
  delta(384,285,42,difference.armor);
  for (int i=0;i<2;++i) {
   const float x=312+i*60.f;
   c.Frame({x,314,56,80},{.14f,.20f,.14f,1},{.36f,.39f,.24f,1});
   c.Center(x,319,56,i?"Heavy":"Basic",11,gold);
   Icon(c,{x+13,334,30,30},i?Item::Watchguard:Item::Starter,1,s.Class());
   const int change=i?difference.heavy:difference.strike;
   c.Center(x,368,change?29:56,std::to_string(int(i?s.HeavyDamage():s.StrikeDamage())),change?16:21,ink);
   delta(x+27,370,29,change);
  }
  c.Center(304,407,132,"PROGRESSION",11,gold);
  const float characterXp=s.Level()==rpg::levelCap?1.f:std::clamp(float(s.Experience()-s.LevelStartExperience())/
    float(s.NextLevelExperience()-s.LevelStartExperience()),0.f,1.f);
  c.Center(310,426,120,"Level "+std::to_string(s.Level()),19);
  c.Frame({314,453,112,10}); c.Gradient({317,456,106*characterXp,4},blue,{.13f,.25f,.42f,1});
  c.Center(310,469,120,s.Level()==rpg::levelCap?"Level cap reached":std::to_string(s.NextLevelExperience()-s.Experience())+" XP to next level",10,muted);
  c.Line(314,484,426,484,1,border);
  c.Text(316,501,"Gold",12,muted);
  const auto wealth=std::to_string(s.Gold()); c.Text(422-c.Width(wealth,14),500,wealth,14,gold);
  c.Text(316,528,"Potions",12,muted);
  const auto potions=std::to_string(s.Potions()); c.Text(422-c.Width(potions,14),527,potions,14,ink);
  int wornCount=0; for(int i=0;i<rpg::Inventory::gearCount;++i) wornCount+=s.Items().Worn(rpg::GearSlot(i))!=Item::None;
  c.Center(310,572,120,std::to_string(wornCount)+" / "+std::to_string(rpg::Inventory::gearCount)+" slots equipped",10,muted);
  button({314,546,112,22},"Talents  /  N",Action::Build);
  const Rect statCards[]={{310,160,120,66},{312,260,116,49},{312,314,56,80},{372,314,56,80},{310,407,120,73}};
  for(int i=0;i<5;++i) {
   const auto rect=statCards[i];
   if(rect.Contains(drawMouseX,drawMouseY)) c.Line(rect.x+1,rect.y+4,rect.x+1,rect.y+rect.h-4,1,gold);
   layoutResult.regions.push_back({rect,{Action::InspectStat,i},false});
  }
 }
 if (inventoryOpen) {
  blockWindow({994,196,276,452}); c.Banner({1023,186,218,31},"Bag",19); close({1239,201,24,24},Panel::Inventory);
  c.Text(1013,231,"BELONGINGS",11,gold);
  button({1183,223,69,25},"Sort",Action::InventoryChange);
  layoutResult.regions.back().event.inventory.action=rpg::InventoryAction::Sort;
  if (!Owned(s,layoutResult.selected)) layoutResult.selected=Item::None;
  if (layoutResult.selectedBag<0 || layoutResult.selectedBag>=rpg::Inventory::capacity || s.Items().Bag()[layoutResult.selectedBag].item!=layoutResult.selected)
    layoutResult.selectedBag=s.Items().Find(layoutResult.selected);
  for (int i=0;i<24;++i) {
   const Rect rect{1010+float(i%6)*40,255+float(i/6)*42,37,39};
   const auto item=s.Items().Bag()[i].item;
   slot(rect,item,layoutResult.selectedBag==i,i);
   if(fitting.Trying(item))c.Line(rect.x+4,rect.y+rect.h-4,rect.x+rect.w-4,rect.y+rect.h-4,2,{.39f,.93f,.88f,1});
  }
  c.Frame({1008,430,248,27},{.035f,.065f,.06f,1});
  const int used=s.Items().UsedSlots();
  c.Text(1017,435,std::to_string(used)+" / 24 slots",12,used==24?Color{1,.57f,.37f,1}:muted);
  c.RectFill({1017,451,136,2},{.18f,.16f,.12f,1});
  c.RectFill({1017,451,136*used/24.f,2},used==24?Color{.85f,.38f,.22f,1}:gold);
  c.Oval(1173,443,5,5,gold); c.FitText(1183,435,65,std::to_string(s.Gold()),13,gold);
  const auto info=s.ItemDefinition(layoutResult.selected);
  c.Frame({1008,464,248,104},{.065f,.105f,.09f,1});
  c.Gradient({1012,468,240,40},{.28f,.20f,.09f,.5f},{.08f,.05f,.025f,.3f});
  if(layoutResult.selected!=Item::None) Icon(c,{1017,473,30,30},layoutResult.selected,1,s.Class());
  c.FitText(1056,475,190,layoutResult.selected==Item::None?"Select an item":info.name,13,layoutResult.selected==Item::Watchguard || layoutResult.selected==Item::Ward?Color{.63f,.85f,.43f,1}:ink);
  c.Text(1056,494,layoutResult.selected==Item::None?"Inspect your belongings":ItemTypeLabel(info),10,muted);
  c.Line(1017,510,1247,510,1,{.37f,.40f,.24f,1});
  std::string detail=info.description;
  const auto delta=[](float value) { return (value>=0?std::string("+"):std::string())+std::to_string(int(value)); };
  if (info.slot==rpg::GearSlot::Weapon) {
   detail="Basic "+std::to_string(int(info.strike+s.StrikeBonus()+s.ClassInfo().strike))+"  /  Heavy "+std::to_string(int(info.heavy+s.HeavyBonus()+s.ClassInfo().heavy))+" damage.\n";
   const auto& current=Describe(s.Items().Worn(info.slot));
   detail+=Equipped(s,layoutResult.selected)?(rpg::PhysicalLauncher(rpg::WeaponFor(s.Class()).form)?"Equipped / required to fire":"Equipped / remove to fight unarmed"):"Vs worn: "+delta(info.strike-current.strike)+" strike / "+delta(info.heavy-current.heavy)+" heavy";
  } else if (info.slot!=rpg::GearSlot::None) {
   detail="Damage reduction: "+std::to_string(int(info.armor))+".\n";
   detail+=Equipped(s,layoutResult.selected)?"Equipped / right-click to remove":"Compared to worn: "+delta(info.armor-Describe(s.Items().Worn(info.slot)).armor)+" armor";
  }
  if(layoutResult.selected==Item::None) detail="Click a slot to inspect. Drag gear to equip or right-click to use.";
  c.Wrap(1018,518,230,detail,11,ink,3);
  const int count=layoutResult.selectedBag>=0?s.Items().Bag()[layoutResult.selectedBag].count:0;
  const bool split=count>1 && s.Items().UsedSlots()<rpg::Inventory::capacity && s.Health()>0;
  if (panel==Panel::Merchant) {
   const rpg::TradeCommand sale{rpg::TradeAction::Sell,layoutResult.selected,layoutResult.selectedBag};
   button({1011,574,132,27},Equipped(s,layoutResult.selected)?"Unequip to sell":layoutResult.selectedBag<0?"Select bag item":"Sell one "+std::to_string(rpg::SellPrice(layoutResult.selected))+" g",
     Action::Sell,int(layoutResult.selected),std::string(s.TradeStatus(sale))=="Available");
   layoutResult.regions.back().event.inventory.source=layoutResult.selectedBag;
  }
  if (layoutResult.selected==Item::Potion) {
   button({panel==Panel::Merchant?1148.f:1011.f,574,panel==Panel::Merchant?102.f:239.f,27},"Split half",Action::InventoryChange,0,split);
   layoutResult.regions.back().event.inventory={rpg::InventoryAction::Split,layoutResult.selectedBag,-1,layoutResult.selected,count/2};
  } else if(panel==Panel::None && layoutResult.selectedBag>=0 && info.slot!=rpg::GearSlot::None) {
   button({1011,574,239,27},fitting.Trying(layoutResult.selected)?"Remove from fitting":"Try on",Action::TryOn,int(layoutResult.selected));
  }
  const bool usable=CanUse(s,layoutResult.selected);
  std::string label=layoutResult.selected==Item::Potion?(s.Health()<=0?"Defeated":s.Health()>=s.MaxHealth()?"Full health":s.PotionCooldown()>0?"Cooling down":"Drink draught"):
   layoutResult.selected==Item::None?"Select an item":Equipped(s,layoutResult.selected)?"Unequip":"Equip";
  button({1011,606,239,29},label,Action::UseItem,int(layoutResult.selected),usable);
  layoutResult.regions.back().event.inventory.source=layoutResult.selectedBag;
 }

 if (panel==Panel::Merchant) {
  // Side windows remain interactive while the service window captures movement.
  blockWindow(WindowBounds(Panel::Merchant)); c.Banner({487,116,472,35},"Dawnwatch quartermaster",21);
  close({939,158,24,24},Panel::Merchant);
  c.Text(489,168,"FIELD SUPPLIES",13,gold); c.Text(755,168,std::to_string(s.Gold())+" gold",14,gold);
  for (int i=0;i<int(rpg::shopOffers.size());++i) {
   const auto& offer=rpg::shopOffers[i]; const auto info=s.ItemDefinition(offer.item); const float y=196+i*70.f;
   c.Frame({487,y,471,66},{.065f,.11f,.06f,1}); c.Frame({496,y+10,43,46},{.11f,.20f,.14f,1},gold);
   Icon(c,{500,y+14,35,38},offer.item,1,s.Class());
   c.FitText(550,y+6,292,info.name,16,ink);
   c.FitText(550,y+28,292,"Stock "+std::to_string(s.ShopStock(i))+" / "+std::to_string(offer.stock)+"   |   "+info.type,11,muted);
   const bool available=std::string(s.PurchaseStatus(i))=="Available";
   c.FitText(550,y+45,292,available?(offer.item==Item::Potion?"Restores up to 40 health.":"Protection +"+std::to_string(int(info.armor))+" while equipped."):s.PurchaseStatus(i),12,available?ink:gold);
   button({854,y+12,92,30},"Buy "+std::to_string(offer.price)+" g",Action::Purchase,i,available);
   c.RectFill({854,y+49,92,3},{.18f,.14f,.08f,1});
   c.RectFill({854,y+49,92*std::clamp(s.ShopStock(i)/float(std::max(1,offer.stock)),0.f,1.f),3},gold);
   if(!available) c.Line(489,y+8,489,y+58,2,{.69f,.34f,.18f,1});
  }
  int heldItems=0;for(int i=0;i<int(Item::Count);++i) heldItems+=s.BuybackCount(Item(i));
  c.Text(490,418,"BUYBACK",13,gold);
  c.FitText(590,418,368,heldItems?std::to_string(heldItems)+" held / hover to compare, click to reclaim":"Nothing sold yet / sold items appear below",12,muted);
  for (int i=0;i<int(Item::Count);++i) {
   const auto item=Item(i); const int count=s.BuybackCount(item);
   const Rect rect{490+(i%9)*51.f,447+(i/9)*66.f,43,45};
   if (count==0) { c.EmptySlot(rect); continue; }
   const bool available=std::string(s.TradeStatus({rpg::TradeAction::Buyback,item}))=="Available";
   c.Frame(rect,{.08f,.16f,.11f,1},rect.Contains(drawMouseX,drawMouseY)?gold:border);
   Icon(c,{rect.x+4,rect.y+4,35,37},item,available?1.f:.5f,s.Class());
   if (count>1) c.Text(rect.x+28,rect.y+28,std::to_string(count),12,gold);
   c.Center(rect.x,rect.y+50,rect.w,std::to_string(rpg::SellPrice(item))+" g",12,gold);
   layoutResult.regions.push_back({rect,{Action::Buyback,i},available});
  }
  c.Gradient({487,578,471,39},{.31f,.22f,.10f,.20f},{.05f,.04f,.025f,.12f});
  c.Wrap(496,583,451,merchantNotice.empty()?"Unequip gear before selling. Buyback is saved until reclaimed or R resets the expedition.":merchantNotice,12,ink,2);
  c.Text(490,624,"E or X closes trade. C opens your equipment.",12,muted);
 } else if(panel==Panel::Dispatch) {
  using O=rpg::WatchOrder;
  const auto& w=s.Watch();
  blockWindow(WindowBounds(Panel::Dispatch));
  close({429,121,24,24},Panel::Dispatch);
  const auto& caseFile=w.raid;
  const auto& wall=w.defence;
  const auto& job=w.after;
  if(wall.Secured() && (job.Active() || w.atVillage || (job.Offer() && job.range<15) || (job.Paid() && job.atMill)) &&
     !w.convoy.atCart && !w.north.atRoad && !w.atPass) {
    const bool ready=s.CanTakeCoach();
    const Color paperInk{.215f,.125f,.06f,1},patina{.48f,.89f,.75f,1};
    c.Banner({44,103,378,42},job.Paid()?"THE TIMBER ROAD":"After the bell",20);
    c.Center(29,153,423,job.Paid()?(job.cargo.Done()?"Delivery complete":"THE FIRST LOAD"):job.wood?"Carpenter Yasen":"Wounded scout",14,gold);
    c.Parchment({32,180,416,155});
    const char* account=job.Paid() && !job.cargo.Done()?
      "Boris needs a driver. Hitch the cart west of the mill with E. Bring it through the gate for 24 gold. Each lost crate adds 12 gold. You may still take the coach.":job.Paid()?"The wagons are running again. You can ride from the village to Boris at the sawmill and back. The watch has paid your wages.":
      job.Report()?(job.wood?"Feel that oak. Their rams will hold our gate for twenty winters. Come to my bench and I will sign the road ticket.":
      "That lockbox held the last road pass. Bring it to my standard. The carters have been waiting all night."):
      job.wood?"I can brace the gate with their own rams. Fetch water for both posts first. Hitch each beam with E and tow it to the same side of the road.":
      "Turn the three lamps to find the lost pass. Take a lens with E. Walk to its gold mark, face any way you like and stand still until the next lamp lights.";
    c.Wrap(47,191,386,account,15,paperInk,5);
    c.Line(47,293,432,293,1,paperInk);
    c.FitText(47,303,193,job.Offer()?"Siege payment received":job.Paid()?"Reward received":"Road wages",14,paperInk);
    c.FitText(261,303,82,job.Offer()?"120 XP":"95 XP",14,paperInk);
    c.FitText(342,303,93,std::to_string(job.Offer()?wall.Reward():rpg::AfterBell::gold)+" gold",14,paperInk);
    if(job.Paid()) {
      const auto& cart=job.cargo;
      c.Gradient({38,343,401,54},{.13f,.106f,.069f,1},{.055f,.047f,.038f,1});
      for(int i=0;i<2;++i) {
        const float x=47+121.f*i;
        const auto color=cart.Loaded(i)?patina:muted;
        c.Line(x,357,x+24,357,2,color);c.Line(x,381,x+24,381,2,color);
        c.Line(x,357,x,381,2,color);c.Line(x+24,357,x+24,381,2,color);
        if(cart.Loaded(i)){c.Line(x+4,370,x+9,376,3,color);c.Line(x+9,376,x+21,361,3,color);}
        c.FitText(x+32,362,87,i?"South":"North",13,color);
      }
      c.FitText(300,361,131,std::to_string(cart.Fare())+" gold",16,gold);
    } else if(job.wood) {
      for(unsigned i=0;i<2;++i) {
        const float x=38+204.f*i;
        const Color state=job.Tied(i)?patina:job.Cold(i)?ink:Color{1,.51f,.26f,1};
        c.Gradient({x,343,195,55},{.17f,.12f,.079f,1},{.055f,.047f,.038f,1});
        for(int j=0;j<4;++j)c.Line(x+14+8.f*j,385,x+14+8.f*j,355+(j%2)*4.f,5,state);
        c.Line(x+10,379,x+43,363,3,gold);
        c.FitText(x+55,349,135,i?"East post":"West post",14,gold);
        c.FitText(x+55,373,135,job.Tied(i)?"Rebuilt":job.tow==i?"On the rope":job.Cold(i)?"Doused":"Burning",13,state);
      }
    } else {
      for(unsigned i=0;i<4;++i) {
        const float x=78+105.f*i;
        const auto lit=i<job.lit || job.Paid() || job.Report()?patina:i==job.lit?gold:muted;
        if(i<3)c.Line(x+16,360,x+89,360,2,i<job.lit?patina:muted);
        c.Ring(x,360,14,lit,2);
        c.Center(x-12,351,24,i==3?"?":std::to_string(i+1),14,lit);
        c.Center(x-45,382,90,i==0?"Gate":i==1?"Road":i==2?"Ridge":"Lockbox",12,lit);
      }
    }
    c.FitText(39,409,404,job.Paid()?(job.cargo.pulling?"Park the cart before travelling.":job.cargo.Road()?
      "Your cart is marked on the map.":"The village coach runs to the sawmill."):job.Offer()?
      (job.wood?"Speak to Yasen at the south barricade.":"Speak to the scout by the village standard."):
      job.Report()?"E   Collect payment":"The sawmill route opens on delivery.",14,ink);
    if(job.cargo.Road() && !w.atVillage && !job.atMill)
      button({37,440,402,35},w.tracking?"Track other quests":"Track the cart",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace));
    else if(job.Paid())button({37,440,402,35},job.atMill?"Return to Dawnwatch":"Ride to the sawmill",Action::WatchOrder,int(job.atMill?O::MillHome:O::Sawmill),ready);
    else if(job.Offer())button({37,440,402,35},"Accept the order",Action::WatchOrder,int(O::JoinWork),ready && job.atBoss);
    else button({37,440,402,35},w.tracking?"Track other quests":"Track reconstruction",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace));
    if(w.atVillage) {
      button({37,484,130,34},"South gate",Action::WatchOrder,int(O::Road),ready);
      button({172,484,130,34},"Outpost",Action::WatchOrder,int(O::North),ready);
      button({307,484,132,34},"Infirmary",Action::WatchOrder,int(O::Infirmary),ready);
    } else c.FitText(38,489,402,"F8   Orders and travel",14,muted);
  } else if(caseFile.Paid() && wall.Active() &&
     !w.convoy.atCart && !w.north.atRoad && !w.atPass) {
    const bool done=wall.Secured() || wall.Report();
    const Color brown{.215f,.125f,.06f,1},skyInk{.56f,.86f,1,1};
    c.Banner({44,103,378,42},"Dawnwatch under siege",20);
    c.Center(29,153,423,wall.Secured()?"WATCH REPORT":done?"THE ROAD IS CLEAR":wall.Breach()?"REGROUP":"THE SOUTH BARRICADE",14,gold);
    c.Parchment({32,180,416,154});
    c.Wrap(47,190,385,wall.Secured()?"The bell is silent. Three broken rams lie across the road. At dawn the children were counting the dents in the gate.":
      done?"The marshal has fallen. Bring the watch back to the scout at the village standard. The better the gate held, the higher your pay.":
      "Sound the horn with E. Attack the ram or use E beside a winch. Chain stops the ram. The east winch spends powder first. Leave the red circle before impact.",15,brown,5);
    c.Line(47,294,432,294,1,brown);
    c.FitText(47,303,382,wall.Secured()?"Reward received":done?"Report to the scout":"Each new wave repairs 20 gate and heals 35 HP.",14,brown);
    for(unsigned i=0;i<3;++i) {
      const float x=37+136.f*i;
      const bool clear=done || i<wall.wave;
      c.Gradient({x,343,130,52},clear?Color{.08f,.26f,.21f,1}:i==wall.wave?Color{.36f,.18f,.08f,1}:Color{.12f,.12f,.13f,1},{.06f,.06f,.058f,1});
      c.Center(x,348,130,i==0?"I   Vanguard":i==1?"II   Breakers":"III   Marshal",13,gold);
      c.Center(x,371,130,clear?"Cleared":wall.diverted==i+1?"Diverted":i==0?"1 escort":"2 escorts",13,skyInk);
    }
    c.FitText(42,409,65,"Gate",15,ink);
    c.FitText(111,409,65,std::to_string(wall.wall)+"%",15,gold);
    if(done) {
      c.FitText(191,409,104,"120 XP",15,skyInk);
      c.FitText(307,409,126,std::to_string(wall.Reward())+" gold",15,gold);
    } else {
      c.FitText(192,409,118,"Powder",15,ink);
      c.FitText(316,409,115,std::to_string(wall.stock),15,gold);
    }
    if(wall.Secured())button({37,440,402,35},"Return to game",Action::Close,int(Panel::Dispatch));
    else button({37,440,402,35},w.tracking?"Track other quests":"Track the siege",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace));
    if(w.atVillage) {
      const bool travel=s.CanTakeCoach() && !wall.Assault();
      button({37,484,130,34},"South gate",Action::WatchOrder,int(O::Road),travel);
      button({172,484,130,34},"Outpost",Action::WatchOrder,int(O::North),travel);
      button({307,484,132,34},"Infirmary",Action::WatchOrder,int(O::Infirmary),travel);
    } else c.FitText(38,489,402,"F8   Orders and travel",14,muted);
  } else if(w.night.Home() && (caseFile.Active() || w.atVillage) &&
     !w.convoy.atCart && !w.north.atRoad && !w.atPass) {
    using R=rpg::BrokenSeal;
    const auto& r=caseFile;
    const bool story=r.Waiting() || (r.Searching() && r.nearScout && !r.Seal() && !r.tracks);
    const bool ready=s.CanTakeCoach();
    const bool village=std::hypot(s.Player().x-rpg::WorldMap::spawn.x,s.Player().z-rpg::WorldMap::spawn.z)<=21.f;
    const Color inkBrown{.215f,.125f,.06f,1},jade{.47f,.95f,.77f,1};
    c.Banner({44,103,378,42},"The broken seal",20);
    c.Center(29,153,423,r.nearPress?"THE CARTER'S PRESS":r.Paid()?"WATCH REPORT":story?"THE SCOUT'S ACCOUNT":
        r.Searching()?"EVIDENCE":r.Report()?"THE ROAD IS CLEAR":r.west?"WESTERN ROAD":"EASTERN YARD",14,gold);
    if(r.nearPress) {
      // Each band has six physical stops. Match the split gold line at twelve.
      c.Gradient({34,181,411,200},{.12f,.092f,.065f,1},{.052f,.043f,.031f,1});
      constexpr float x=137,y=283;
      c.Ring(x,y,88,{.13f,.09f,.06f,1},8);
      c.Ring(x,y,89,gold,2);
      c.Line(x-9,y-97,x,y-84,3,gold);c.Line(x,y-84,x+9,y-97,3,gold);
      c.Line(x,y-81,x,y,2,{1,.8f,.38f,.72f});
      const char* labels[]{"Turn outer ring","Turn middle ring","Turn inner ring"};
      for(int i=0;i<3;++i) {
        const float radius=69.f-23*i;
        const bool aligned=!r.ring[i];
        const Color metal=aligned?jade:gold;
        c.Ring(x,y,radius,{.23f,.135f,.067f,1},20);
        c.Ring(x,y,radius-9,metal,1.4f);
        c.Ring(x,y,radius+9,metal,1.4f);
        for(unsigned j=0;j<6;++j) {
          const float a=j*1.04719755f,dx=std::sin(a),dy=-std::cos(a);
          const bool notch=r.ring[i]==j;
          c.Line(x+dx*(radius-7),y+dy*(radius-7),x+dx*(radius+7),y+dy*(radius+7),
                 notch?7.f:2.f,notch?metal:Color{.52f,.35f,.17f,.9f});
          if(notch)c.Ring(x+dx*radius,y+dy*radius,5,ink,1.25f);
        }
        // The brass dial itself and its matching row use the same order.
        const float extent=radius+11;
        Region band{{x-extent,y-extent,extent*2,extent*2},{Action::WatchOrder,int(O::OuterRing)+i},ready};
        band.innerRatio=(radius-11)/extent;
        layoutResult.regions.push_back(band);
        if(ready && band.Contains(drawMouseX,drawMouseY)) {
          c.Ring(x,y,radius-9,ink,2);c.Ring(x,y,radius+9,ink,2);
        }
        button({235,224+48.f*i,200,41},labels[i],Action::WatchOrder,int(O::OuterRing)+i,ready);
      }
      c.Ring(x,y,6,jade,5);
      c.FitText(239,193,194,"Align all three marks",14,ink);
      c.Wrap(41,397,390,"Line up the bright notches under the top arrow. Each click turns one band by one stop.",15,ink,3);
    } else {
      const char* text=r.Paid()?(r.west?
        "The seal is ours. We changed the watchword at every gate. His riders will never get through on forged orders again.":
        r.saved==3?"Both powder kegs are safe. I heard the watch haul them in. Tonight there will be lights on every stretch of wall.":
        r.saved?"One keg survived. That buys us a night. Tomorrow I will walk the walls myself.":
        "We lost the powder, but the fire raiser paid for it. I will send the men to clear the ashes. Take your pay."):
        story?(w.night.alarm?
        "They heard us on the ridge. I saw their captain seal two orders. Check the cart west of the road and the black tracks south of the stall.":
        "They never saw us. I heard two orders. Their captain rides west. Someone is taking powder east. Find the press on the cart and the soot below the stall."):
        r.Searching()?(r.Both()?"The captain rides west. Your second snare is ready. Or use his pass in the east yard to send the guard away. You can only stop one raid.":
        r.Seal()?"The seal names the captain. Ambush him on the western road with one snare, or follow the soot to get cord for another.":
        r.wick?"The fuse leads to the east yard. The fire raiser has a guard. Restore the seal at the cart to send him away, or attack them both.":
        "Two leads, one raid. Examine the brass press at the western cart. Or follow three sets of boot prints south of the stall. Each clue opens a plan."):
        r.Report()?"Bring the news back to the scout beside the standard in Dawnwatch. The watch will pay for the evidence and the cargo saved.":
        r.west?"Stand beyond a blue snare so the captain walks into it. It interrupts his attack and leaves him exposed. Keep clear of his shock wave.":
        "The raid begins as you enter the yard. Cut the short fuse first. Use E at each keg between attacks. Leave a red circle before it erupts.";
      c.Parchment({32,180,416,155});
      c.Wrap(47,191,386,text,15,inkBrown,5);
      c.Line(47,294,432,294,1,inkBrown);
      if(r.Paid()) {
        c.FitText(47,304,320,"Reward received",14,inkBrown);
        c.FitText(43,353,156,"85 XP",19,jade);
        c.FitText(245,353,172,std::to_string(r.Reward())+" gold",19,gold);
        c.FitText(41,388,312,"Next   Dawnwatch under siege",15,gold);
        c.FitText(355,388,65,"Powder",13,ink);
        c.FitText(421,388,24,std::to_string(rpg::VillageDefence::Powder(r)),13,gold);
        c.FitText(41,413,394,r.Seal()?"Use the seal once. Choose which escort to divert.":"Three waves. Defend the south barricade.",13,ink);
        if(r.Seal()) {
          button({37,440,198,35},"II   Divert marksman",Action::WatchOrder,int(O::DivertBow),ready);
          button({241,440,198,35},"III   Divert raider",Action::WatchOrder,int(O::DivertBlade),ready);
        } else button({37,440,402,35},"Rally the watch",Action::WatchOrder,int(O::Muster),ready);
      } else c.FitText(47,304,380,"85 XP / 35 to 55 gold",14,inkBrown);
      if(r.Waiting()) {
        c.FitText(39,350,402,"The scout is beside the village standard.",14,ink);
        button({37,384,402,40},"Hear the scout",Action::WatchOrder,int(O::Investigate),ready && r.nearScout);
      } else if(r.Searching()) {
        c.FitText(38,342,402,village?"Choose a lead or commit to one battle.":"Return to Dawnwatch to choose a plan.",14,gold);
        button({37,367,197,37},r.Seal()?"Seal restored":"Find the press",Action::WatchOrder,int(O::SealLead),!r.Seal());
        button({242,367,197,37},r.wick?"Fuse recovered":"Follow the soot",Action::WatchOrder,int(O::TrackLead),!r.wick);
        button({37,407,197,37},"Western ambush",Action::WatchOrder,int(O::WestRoad),ready && village && r.Seal());
        button({242,407,197,37},"Defend the yard",Action::WatchOrder,int(O::EastYard),ready && village && r.wick);
      } else if(!r.Paid()) {
        c.FitText(38,354,402,r.Report()?"E   REPORT TO THE SCOUT":r.west?"Lure him onto the rope":"Cut fuses between attacks",15,gold);
        if(r.Report())c.FitText(38,385,402,std::to_string(r.Reward())+" gold",16,jade);
      }
      if(r.Active())button({37,447,402,33},w.tracking?"Track other quests":"Track the investigation",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace));
    }
    if(w.atVillage) {
      button({37,484,130,34},"South gate",Action::WatchOrder,int(O::Road),ready);
      button({172,484,130,34},"Outpost",Action::WatchOrder,int(O::North),ready);
      button({307,484,132,34},"Infirmary",Action::WatchOrder,int(O::Infirmary),ready);
    } else c.FitText(38,489,402,"F8   Orders and travel",14,muted);
  } else if(w.night.Active()) {
    const auto& run=w.night;
    const bool here=w.atVillage || w.atPass || w.north.atRoad || w.convoy.atCart;
    c.Banner({44,103,378,42},"Night crossing",20);
    c.Center(29,154,423,run.lit?"Lantern open":"Lantern covered",14,gold);
    c.Parchment({32,180,416,156});
    const Color umber{.215f,.125f,.06f,1};
    c.Wrap(47,193,385,"Lead the wounded along the blue trail. E covers the flame inside a patrol sweep. Open it outside the sweep to restore breath. Keep your distance from both guards.",15,umber,6);
    c.Line(48,297,430,297,1,umber);
    c.FitText(47,305,382,"60 XP / 40 gold less 10 per alert",14,umber);
    c.FitText(39,348,405,"Rejoin at the village, gate or outpost.",14,gold);
    button({37,380,402,40},"Rejoin the wounded",Action::WatchOrder,int(O::Rejoin),here && s.CanTakeCoach() && run.distance>rpg::NightCrossing::leadRange);
    button({37,429,402,40},w.tracking?"Track other quests":"Track the wounded",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace));
    c.FitText(38,503,402,"F8   Orders and travel",14,muted);
  } else if(w.convoy.Active() || (w.convoy.Paid() && w.convoy.atCart)) {
    const auto& cart=w.convoy;
    const bool ready=s.CanTakeCoach();
    const bool here=w.atVillage || w.atPass || w.north.atRoad;
    c.Banner({44,103,378,42},"Relief convoy",20);
    c.Center(29,154,423,cart.ridge?"Ridge road":"Woodland road",14,gold);
    c.Parchment({32,180,416,156});
    const Color umber{.215f,.125f,.06f,1};
    const bool rescue=cart.Paid() && !w.night.Home();
    const char* note=rescue?"A wounded scout needs a coach to Dawnwatch. Guide him past two lookouts. Cover your lantern with E to slip through the beams. At the infirmary, E treats your wounds.":cart.Paid()?"The wounded have their medicine. Press E to receive treatment. The coach now connects the infirmary to all watch stops.":
      cart.Defending()?"Stand on the burning line to take the shot yourself, or hit the slinger before he fires. A bolt in flight will keep going.":
      cart.Stopped()?"Approach the wagon and press E. Keep still while the drover secures the cargo or unloads it at the infirmary.":
      "Guard the medicine on the way to the field hospital. The drover will wait if you fall behind. Each hit costs five gold, up to fifteen.";
    c.Wrap(47,194,385,note,15,umber,6);
    c.Line(48,297,430,297,1,umber);
    if(rescue)c.FitText(47,305,382,"60 XP / 40 gold less 10 per alert",14,umber);
    else {
      c.FitText(47,305,312,"Delivery reward",14,umber);
      c.Center(335,305,93,std::to_string(cart.Reward())+" gold",14,umber);
    }
    if(cart.Paid()) {
      button({37,380,rescue?196.f:402.f,40},"Return to Dawnwatch",Action::WatchOrder,int(O::Home),ready);
      if(rescue)button({241,380,198,40},"Night crossing",Action::WatchOrder,int(O::Night),ready);
      button({37,429,402,40},"Ride to the northern outpost",Action::WatchOrder,int(O::North),ready);
    } else {
      c.FitText(39,348,405,"Rejoin at the village, gate or outpost.",14,gold);
      button({37,380,402,40},"Rejoin the convoy",Action::WatchOrder,int(O::Rejoin),here && ready && cart.distance>rpg::ReliefConvoy::escortRange);
      button({37,429,402,40},w.tracking?"Track other quests":"Track the convoy",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace));
    }
    c.FitText(38,503,402,"F8   Orders and travel",14,muted);
  } else if(w.Paid()) {
    using N=rpg::NorthRoad;
    using P=N::Phase;
    const auto& n=w.north;
    const bool offer=n.paid && n.atRoad && !w.convoy.Started();
    c.Banner({44,103,378,42},offer?"Relief convoy":"Northern orders",20);
    c.Center(29,154,423,n.paid?"WATCH ROAD OPEN":w.rung?"THE GATE WARNED THE COURIER":"THE COURIER SUSPECTS NOTHING",13,gold);
    c.Parchment({32,180,416,156});
    const Color umber{.215f,.125f,.06f,1};
    const char* brief=offer?"The wounded need medicine. Escort the wagon through two ambushes. The ridge pays more, but a reaver holds the pass. The woodland route is quicker.":n.paid?(n.phase==P::Password?"The false password sent the patrol north. A blue flame now marks the free road.":
      n.phase==P::Intercept?"The order never reached its captain. The watch flies our colours again.":"The post fell after a hard fight. The watch keeps a fire for those who fell."):
      n.Clear()?"Light the signal by the watch hall. Press E and stand still until the flame changes.":
      n.Fight()?"The captain can strike the ground or sweep a blade around him. Step out of his reach, then relight the post.":
      "The ledger names a courier on the north road. Stop him and fight the captain alone, or follow his lantern and learn the password. Keep 7 to 10 m away when he looks back.";
    c.Wrap(47,193,385,brief,15,umber,6);
    c.Line(48,297,430,297,1,umber);
    c.FitText(47,305,382,offer?"75 XP / lose 5 gold per hit, up to 15":n.Clear()?(n.phase==P::Password?"60 XP / 35 gold":n.phase==P::Intercept?"60 XP / 30 gold":"60 XP / 20 gold"):
       "60 XP / 20 to 35 gold",14,umber);
    const bool ready=s.CanTakeCoach();
    if(n.paid) {
      const bool here=w.atVillage || w.atPass || n.atRoad;
      c.FitText(39,348,405,offer?(n.phase==P::Password?"Blue flame / lone slinger, first shot in 4.3 s":n.phase==P::Intercept?"Green flame / two foes, first shot in 5.5 s":"Amber flame / two foes, first shot in 2.45 s"):here && ready?"Choose a stop on the watch road":"Travel from a watch post or Dawnwatch when safe.",14,gold);
      if(offer) {
        button({37,380,196,40},"Ride to the south gate",Action::WatchOrder,int(O::Road),ready);
        button({37,429,196,40},"Return to Dawnwatch",Action::WatchOrder,int(O::Home),ready);
        button({241,380,198,40},"Ridge / 45 gold",Action::WatchOrder,int(O::Ridge),ready);
        button({241,429,198,40},"Woods / 35 gold",Action::WatchOrder,int(O::Hollow),ready);
      } else if(here) {
        button({37,380,402,40},n.atRoad?"Ride to the south gate":"Ride to the northern outpost",
               Action::WatchOrder,int(n.atRoad?O::Road:O::North),ready);
        button({37,429,w.convoy.Paid()?196.f:402.f,40},w.atVillage?"Ride to the south gate":"Return to Dawnwatch",
               Action::WatchOrder,int(w.atVillage?O::Road:O::Home),ready);
        if(w.convoy.Paid())button({241,429,198,40},"Field infirmary",Action::WatchOrder,int(O::Infirmary),ready);
      }
    } else {
      const bool depart=(w.atVillage || w.atPass);
      c.FitText(39,348,405,n.Busy()?"The courier is on the move.":depart?"Depart for the northern road":"Travel available at the gate and in Dawnwatch",14,gold);
      if(depart)button({37,380,w.atPass?197.f:402.f,40},"Northern road",Action::WatchOrder,int(O::North),ready);
      if(w.atPass || n.atRoad)button({depart?243.f:37.f,380,depart?196.f:402.f,40},"Return to Dawnwatch",Action::WatchOrder,int(O::Home),ready);
      button({37,454,402,36},w.tracking?"Track other quests":n.Active()?"Track northern orders":"Accept and mark on the atlas",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace),n.Active() || ready);
    }
    c.FitText(38,503,402,"F8   Orders and travel",14,muted);
  } else {
  c.Banner({44,103,378,42},"The silent bell",20);
  c.Center(29,154,423,"DAWNWATCH   /   SOUTHERN ROAD",13,gold);
  c.Parchment({32,180,416,156});
  const Color umber{.215f,.125f,.06f,1};
  const char* brief=w.Clear()?"The ledger lies on a wooden stand outside the eastern hall. Take it with E. The watch pays only once.":
    w.rung?"The watch heard the alarm. Defeat the reserve and the sentries, then collect the ledger at the eastern hall.":
    w.cut?"The bell is silent. Defeat both guards, then take the ledger from the stand by the eastern hall.":
    "A lookout watches the pass. Break his sight or interrupt his cast before the bell rings. The western trail leads to the rope. Stand by the wall and press E to cut it. Defeat the guards and take their ledger.";
  c.Wrap(47,193,385,brief,15,umber,6);
  c.Line(48,297,430,297,1,umber);
  c.FitText(47,305,382,"40 XP / 15 gold / 10 extra for silence",14,umber);
  const auto ready=s.CanTakeCoach();
  const char* info=w.atVillage?"Choose an approach or travel on foot":
      w.atPass?"Return coach available outside combat":"The coach departs from Dawnwatch.";
  c.FitText(39,349,402,info,14,gold);
  if(w.atVillage) {
    button({37,380,194,40},"Main road",Action::WatchOrder,int(O::Road),ready);
    button({241,380,198,40},"Western trail",Action::WatchOrder,int(O::Trail),ready);
    c.FitText(43,423,183,"Direct assault",12,muted);
    c.FitText(247,423,185,"Behind the bell",12,muted);
  } else if(w.atPass && w.Posted()) {
    button({37,380,402,40},"Return to Dawnwatch",Action::WatchOrder,int(O::Home),ready);
  } else {
    c.Wrap(39,386,400,"You can follow the marked route on foot. Start outside the pass.",14,ink,2);
  }
  button({37,454,402,36},w.tracking?"Track other quests":w.Posted()?"Track the gate contract":"Accept and mark on the atlas",
    Action::WatchOrder,int(w.tracking?O::Untrack:O::Track),w.Posted() || (ready && !w.atPass));
  c.FitText(39,507,395,"F8   Orders and travel",14,muted);
  }
 } else if (panel==Panel::Quest) {
  // Conversations block pointer input within their window, while movement stays live.
  blockWindow(WindowBounds(Panel::Quest));
  close({429,121,24,24},Panel::Quest);
  const auto id=s.QuestDialogue(); const auto stage=s.DialogueStage();
  const auto& quest=rpg::DescribeQuest(id);
  const bool rehearsal=s.ReplayAvailable(id) || (s.ReplayActive() && id==s.CurrentQuest());
  const int textKey=int(id)*4+int(stage);
  if (layoutResult.questTextKey!=textKey) { layoutResult.questPage=0; layoutResult.questTextKey=textKey; }
  c.Text(40,130,quest.speaker,14,gold);
  const float titleSize=std::min(21.f,21.f*400/std::max(1.f,c.Width(quest.title,21)));
  c.Text(40,164,quest.title,titleSize,ink);
  const char* heading=rehearsal?"VETERAN REHEARSAL":stage==rpg::QuestStage::Offer?"QUEST OFFER":stage==rpg::QuestStage::Progress?"IN PROGRESS":
    stage==rpg::QuestStage::TurnIn?"READY TO COMPLETE":"QUEST COMPLETED";
  const Color questAccent=stage==rpg::QuestStage::TurnIn || stage==rpg::QuestStage::Complete?
    Color{.57f,.80f,.38f,1}:gold;
  c.Line(34,153,448,153,1,questAccent);
  c.Parchment({32,195,416,174});
  const Color manuscript{.22f,.145f,.075f,1};
  c.Text(40,202,heading,11,manuscript);
  const auto lines=c.Lines(400,rehearsal && !s.ReplayActive()?
    "Revisit this cleared battlefield with your current build. The enemies and objectives return; your campaign remains completed. This is a live, lethal encounter. No XP, gold or loot are awarded. Potions are consumed normally. You may leave using the rehearsal panel; saving and loading also ends the rehearsal.":rpg::QuestStory(id,stage),16);
  constexpr int rows=7;
  const int pages=std::max(1,(int(lines.size())+rows-1)/rows);
  layoutResult.questPage=std::clamp(layoutResult.questPage,0,pages-1);
  for (int row=0;row<rows && layoutResult.questPage*rows+row<int(lines.size());++row)
    c.Text(40,219+row*20.f,lines[layoutResult.questPage*rows+row],16,manuscript);
  if (pages>1) {
   button({40,374,73,25},"Previous",Action::QuestPage,-1,layoutResult.questPage>0);
   c.Center(130,380,220,"Page "+std::to_string(layoutResult.questPage+1)+" / "+std::to_string(pages),12,muted);
   button({367,374,73,25},"Next",Action::QuestPage,1,layoutResult.questPage+1<pages);
  } else c.Center(130,380,220,"Complete passage / 1 page",12,muted);
  c.RectFill({130,398,220,2},{.19f,.15f,.09f,1});
  c.RectFill({130,398,220*(layoutResult.questPage+1)/float(pages),2},gold);
  c.Frame({34,408,414,66},{.045f,.085f,.07f,1});
  const bool hunting=rpg::HuntingQuest(id);const int hunt=rpg::HuntIndex(id);
  const bool sites=(hunting && rpg::HuntGather(hunt)) || id==rpg::QuestId::Watch9 || id==rpg::QuestId::Watch11 || id==rpg::QuestId::Watch12 || id==rpg::QuestId::Watch14;
  const bool ritual=id==rpg::QuestId::Watch15,court=id==rpg::QuestId::Watch16;
  const int required=hunting?rpg::HuntRequired(hunt):id==rpg::QuestId::Patrol?1:ritual?3:sites?3:id>=rpg::QuestId::Watch11?6:3;
  const bool survey=id==rpg::QuestId::Watch9;const unsigned mask=survey?s.SurveyMask():s.ExpeditionMask();
  const int progress=hunting?std::min(required,s.HuntProgress(hunt)):(rehearsal && !s.ReplayActive()) || (stage==rpg::QuestStage::Offer && id>=rpg::QuestId::Watch1)?0:stage==rpg::QuestStage::Complete?required:
    ritual?std::max(0,s.RitualStage()-1):sites?int(bool(mask&1))+int(bool(mask&2))+int(bool(mask&4)):std::min(required,s.DefeatedCount());
  c.FitText(46,416,390,std::string("OBJECTIVES  /  ")+(ritual?"Waves ":sites?"Sites ":"Enemies ")+std::to_string(progress)+" / "+std::to_string(required)+
    (court && s.CourtActive()?" / Seals "+std::to_string(3-s.CourtWardCount())+" / 3":"")+
    (id==rpg::QuestId::Anchor && s.AnchorState()>=rpg::AnchorQuest::Return?"  /  Anchor stable":""),12,gold);
  c.Wrap(46,436,390,ritual?"Defeat each wave, then hold the beacon circle for four seconds.":
    court?"Defeat sentries, break three seals, then defeat the captain.":quest.objective,14,ink,2);
  c.RectFill({46,471,390,2},{.18f,.16f,.10f,1});
  c.RectFill({46,471,390*std::clamp(progress/float(required),0.f,1.f),2},questAccent);
  c.Frame({34,484,414,70},{.07f,.12f,.08f,1},gold);
  if(rehearsal) {
   c.Text(48,499,"NO CAMPAIGN REWARDS",13,gold);
   c.Wrap(48,516,380,"Compare time, damage, interrupts and protection with different builds.",12,ink,2);
  } else if (quest.item!=rpg::Item::None && rpg::ValidItem(quest.item)) {
   Icon(c,{46,496,42,45},quest.item,1,s.Class());
   c.FitText(100,492,334,std::string(stage==rpg::QuestStage::Complete?"RECEIVED  /  ":"REWARD  /  ")+
     std::to_string(quest.gold)+" gold  /  "+std::to_string(quest.experience)+" XP",13,gold);
   c.FitText(100,512,334,s.ItemDefinition(quest.item).name,16,ink);
   const auto& item=Describe(quest.item);
   const auto stats=item.slot==rpg::GearSlot::Weapon?
     "Base strike "+std::to_string(int(item.strike))+" / Heavy "+std::to_string(int(item.heavy))+"  -  In your bag":
     "Protection "+std::to_string(int(item.armor))+"  -  Equipped on completion";
   c.FitText(100,534,334,stats,11,muted);
  } else if(quest.gold>0) {
   c.Text(48,499,stage==rpg::QuestStage::Complete?"RECEIVED":"REWARD",13,gold);
   c.FitText(48,523,380,std::to_string(quest.gold)+" gold  /  "+std::to_string(quest.experience)+" XP",18,ink);
  } else { c.Text(48,499,"FIELD EXPERIENCE",13,gold); c.Text(48,523,std::to_string(quest.experience)+" XP / class progression",18,ink); }
  const auto action=s.QuestPrimaryAction();
  const std::string status=s.QuestConfirmStatus();
  c.FitText(40,561,400,status=="READY"?(rehearsal?"Health and consumables are not refunded.":"Read the assignment and rewards before confirming."):status,13,muted);
  if (action!=rpg::QuestAction::None) {
   button({38,590,160,34},stage==rpg::QuestStage::Offer?"Decline":"Later",Action::Close,int(Panel::Quest));
   button({242,590,202,34},action==rpg::QuestAction::BeginReplay?"Begin rehearsal":action==rpg::QuestAction::FinishReplay?"Finish rehearsal":stage==rpg::QuestStage::Offer?"Accept quest":"Complete quest",
     Action::QuestConfirm,int(action),status=="READY");
  } else button({242,590,202,34},"Close",Action::Close,int(Panel::Quest));
 } else if (panel!=Panel::None) {
  if(panel==Panel::Menu) {c.RectFill({0,0,1280,720},{0,0,0,.16f}); layoutResult.regions.clear();}
  if (panel==Panel::Menu) {
   c.Window({476,148,328,566}); c.Banner({490,137,300,34},"MEDITERRANEAN",20);
   c.Center(476,177,328,"Dawnwatch expedition",12,muted);
   button({496,197,288,34},"Return to game  /  Esc",Action::Close);
   button({496,241,139,32},"Character  /  C",Action::Character); button({645,241,139,32},"Inventory  /  I",Action::Inventory);
   button({496,281,139,32},"Atlas  /  M",Action::Map); button({645,281,139,32},"Journal  /  J",Action::Journal);
   button({496,327,288,32},fullscreen?"Fullscreen  /  F11":"Windowed  /  F11",Action::Fullscreen);
   button({496,369,139,32},"Save game",Action::Save); button({645,369,139,32},"Load game",Action::Load);
   c.Line(500,418,780,418,1,border);
   const auto volumeMeter=[&](float y,const char* name,int volume,Action action) {
    c.Text(500,y,std::string(name)+(volume==0?"  /  Muted":"  /  "+std::to_string(volume)+"%"),13,volume==0?muted:ink);
    for(int step=0;step<=10;++step) {
     const Rect cell{500+18.f*step,y+16,17,12};
     const bool hover=cell.Contains(drawMouseX,drawMouseY);
     const bool lit=step>0 && step*10<=volume;
     c.RectFill(cell,{.025f,.022f,.018f,1});
     c.Gradient({cell.x+1,cell.y+2,15,8},lit?Color{.74f,.55f,.24f,1}:Color{.22f,.19f,.13f,1},
       lit?Color{.38f,.25f,.10f,1}:Color{.10f,.08f,.05f,1});
     if(step==0) c.Line(cell.x+4,cell.y+9,cell.x+12,cell.y+3,1,volume==0?gold:muted);
     if(hover) c.Line(cell.x,cell.y+12,cell.x+17,cell.y+12,1,ink);
     if(step*10==volume) c.Line(cell.x,cell.y,cell.x+17,cell.y,1,gold);
     layoutResult.regions.push_back({cell,{action,step*10-volume},true});
    }
   };
   volumeMeter(427,"Music",musicVolume,Action::MusicVolume);
   button({712,427,30,25},"-",Action::MusicVolume,-10,musicVolume>0);
   button({752,427,30,25},"+",Action::MusicVolume,10,musicVolume<100);
   volumeMeter(461,"Effects",effectsVolume,Action::EffectsVolume);
   button({712,461,30,25},"-",Action::EffectsVolume,-10,effectsVolume>0);
   button({752,461,30,25},"+",Action::EffectsVolume,10,effectsVolume<100);
   c.Text(500,502,"Language",13,ink);
   button({586,498,94,28},"Русский",Action::Language,0,localization::Current()!=localization::Language::Russian);
   button({690,498,94,28},"English",Action::Language,1,localization::Current()!=localization::Language::English);
   c.Text(500,535,"Action bar size / "+std::to_string(ActionBarPercent())+"%",13,ink);
   button({712,531,30,25},"-",Action::ActionBarSize,-10,ActionBarPercent()>80);
   button({752,531,30,25},"+",Action::ActionBarSize,10,ActionBarPercent()<120);
   c.Text(500,556,"1-0 / Ctrl+1-0  /  Drag to arrange",10,muted);
   button({496,578,288,32},"Save & choose character",Action::CharacterSelection);
   button({496,618,288,32},"Exit to desktop",Action::Quit);
   c.Center(476,662,328,audioAvailable?"Click a meter to set volume; first mark mutes.":"Audio unavailable / levels retained",11,muted);
   if (!menuNotice.empty()) c.Wrap(496,683,288,menuNotice,11,gold,2);
   return finish();
  }
  if (panel==Panel::Build) {
   layoutResult.selectedTalent=std::clamp(layoutResult.selectedTalent,0,int(rpg::Talent::Count)-1);
   blockWindow(WindowBounds(Panel::Build)); c.Banner({123,43,1003,39},"Champion build",23);
   close({1146,61,27,27},Panel::Build);
   c.FitText(124,108,292,"Level "+std::to_string(s.Level())+"  /  "+s.ClassName(),16,ink);
   c.Frame({850,102,306,32},{.07f,.16f,.13f,1},s.TalentPoints()>0?gold:border);
   c.Center(850,109,306,std::to_string(s.TalentPoints())+" talent point"+(s.TalentPoints()==1?"":"s")+" available",15,gold);
   button({594,102,218,32},loadoutsPage?"Talents & spellbook":planningBuild?"Review draft":"Saved builds",Action::BuildPage);
   if(!loadoutsPage) button({428,106,154,24},planningBuild?"Discard draft":"Plan a build",Action::PlanBuild);
   if (loadoutsPage) {
    const auto name=[&s](int mask) -> std::string {
     if (mask<0) return "Empty slot";
     if (!mask) return "Unspent talents";
     for (int i=0;i<int(rpg::buildPresets.size());++i) if (unsigned(mask)==rpg::buildPresets[i].mask) return rpg::ClassPresetName(s.Class(),i);
     if(rpg::TalentCount(unsigned(mask))>2) return std::string(s.ClassInfo().name)+" / "+std::to_string(rpg::TalentCount(unsigned(mask)))+" talents";
     std::string result;
     for (int i=0;i<int(rpg::Talent::Count);++i) if (rpg::HasTalent(unsigned(mask),rpg::Talent(i))) {
      if (!result.empty()) result+=" + ";
      result+=s.TalentDefinition(i).name;
     }
     return result;
    };
    const char* slotNames[]={"LOADOUT I","LOADOUT II","LOADOUT III"};
    for (int i=0;i<3;++i) {
     const int mask=s.Loadout(i);
     const Rect card{124,156+i*94.f,332,82};
     c.Frame(card,selectedLoadout==i?Color{.10f,.19f,.17f,1}:dark,selectedLoadout==i?gold:border);
     c.Text(card.x+14,card.y+10,std::string(slotNames[i])+(mask>=0 && unsigned(mask)==s.BuildMask()?" / ACTIVE":""),13,gold);
     c.Wrap(card.x+14,card.y+33,207,name(mask),13,mask<0?muted:ink,2);
     if (mask>=0) {
      int shown=0;
      for (int t=0;t<int(rpg::Talent::Count) && shown<2;++t) if (rpg::HasTalent(unsigned(mask),rpg::Talent(t)))
       TalentIcon(c,{card.x+237+(shown++)*39.f,card.y+34,28,31},t,1,s.Class());
     }
     layoutResult.regions.push_back({card,{Action::SelectLoadout,i},true});
    }
    button({124,448,332,32},"Preview my active build",Action::SelectBuildPreset,-1);
    c.Text(124,482,"SPECIALIZATION PRESETS / LEVEL 3",11,gold);
    for (int i=0;i<int(rpg::buildPresets.size());++i)
     button({124+(i%2)*172.f,502+(i/2)*34.f,160,29},rpg::ClassPresetName(s.Class(),i),Action::SelectBuildPreset,i);
    button({124,608,336,25},"Edit preview on talent tree",Action::EditBuild);
    c.Frame({488,150,668,454},{.035f,.08f,.075f,1});
    c.Text(512,166,"BUILD PREVIEW",12,gold);
    c.Text(512,188,name(previewBuild),19,ink);
    const unsigned mask=previewBuild<0?s.BuildMask():unsigned(previewBuild);
    const int cost=rpg::TalentCount(mask),earned=s.EarnedPoints();
    c.Text(512,220,cost>earned?"Requires "+std::to_string(cost)+" points / "+std::to_string(earned)+" earned":
      std::to_string(cost)+" of "+std::to_string(earned)+" earned points / "+std::to_string(earned-cost)+" unspent",12,muted);
    c.Text(796,249,"CURRENT",11,muted); c.Text(925,249,"PREVIEW",11,gold); c.Text(1060,249,"CHANGE",11,muted);
    const auto live=s.PreviewBuild(s.BuildMask()),proposed=s.PreviewBuild(mask);
    const float proposedWard=rpg::ClassRecoveryBarrier(s.Class())+
      (proposed.mend-s.ClassInfo().healing)*.5f+
      (rpg::HasTalent(mask,rpg::Talent::Mercy) && s.Health()<=proposed.health*.35f?10.f:0.f)+
      (rpg::HasTalent(mask,rpg::Talent::Overflow)?12.f:0.f);
    const char* labels[]={"Maximum health","Basic damage","Heavy damage","Damage reduction",rpg::ClassHealer(s.Class())?"Self healing":"Barrier capacity","Mobility cooldown","Recovery cooldown","Basic cooldown","Heavy cooldown","Recovery cast"};
    const float current[]={live.health,live.strike,live.heavy,live.armor,rpg::ClassHealer(s.Class())?live.mend:s.RecoveryWard(),live.dashCooldown,live.mendCooldown,live.basicCooldown,live.heavyCooldown,live.recoveryCast};
    const float next[]={proposed.health,proposed.strike,proposed.heavy,proposed.armor,rpg::ClassHealer(s.Class())?proposed.mend:proposedWard,proposed.dashCooldown,proposed.mendCooldown,proposed.basicCooldown,proposed.heavyCooldown,proposed.recoveryCast};
    for (int i=0;i<10;++i) {
     const float y=273+i*17.5f,delta=next[i]-current[i]; const std::string unit=i>=5?"s":"";
     if (i%2==0) c.RectFill({505,y-2,632,17.5f},{.075f,.125f,.11f,1});
     c.Text(512,y,labels[i],13,ink); c.Text(810,y,Number(current[i])+unit,13,muted);
     c.Text(940,y,Number(next[i])+unit,13,gold);
     c.Text(1071,y,delta==0?"--":std::string(delta>0?"+":"")+Number(delta)+unit,13,
       delta==0?muted:((i>=5?delta<0:delta>0)?Color{.57f,.83f,.45f,1}:Color{.94f,.55f,.40f,1}));
    }
    const std::string conditional=rpg::HasTalent(mask,rpg::Talent::Executioner)?
      std::string(s.TalentDefinition(6).name)+": Heavy deals "+Number(proposed.heavy*1.25f)+" at or below half enemy health.":
      rpg::HasTalent(mask,rpg::Talent::Mercy)?std::string(s.TalentDefinition(8).name)+(rpg::ClassHealer(s.Class())?": Healing restores up to "+Number(proposed.mend+20):": Barrier gains 10 capacity")+" at or below 35% health.":
      "Base spell values shown with your current level and worn equipment.";
    c.Wrap(512,449,620,conditional,13,ink,2);
    const bool confirming=pendingBuild.action!=rpg::BuildAction::None;
    if (confirming) {
     const bool applying=pendingBuild.action==rpg::BuildAction::Apply;
     const std::string status=s.LoadoutStatus(pendingBuild);
     c.Text(512,487,applying?"Apply this build?":s.Loadout(pendingBuild.slot)>=0?"Replace the saved build in this slot?":"Store this build in the selected slot?",16,gold);
     c.Wrap(512,511,620,applying?"Health cannot increase; excess health is clamped. Active cooldowns keep counting down.":
       "Only this saved slot changes. Your active talents stay as they are. Press F5 afterward to save to disk.",12,muted,2);
     button({512,552,300,32},applying?"Confirm apply":"Confirm store",Action::ConfirmBuild,0,
       status==(applying?"Ready to apply":"Ready to store"));
     button({832,552,300,32},"Cancel",Action::CancelBuild);
     if (status!=(applying?"Ready to apply":"Ready to store")) c.Text(512,586,status,11,gold);
    } else {
     const std::string apply=s.LoadoutStatus({rpg::BuildAction::Apply,previewBuild,selectedLoadout});
     const std::string store=s.LoadoutStatus({rpg::BuildAction::Store,previewBuild,selectedLoadout});
     c.Wrap(512,500,300,apply,12,muted,2); c.Wrap(832,500,300,store,12,muted,2);
     button({512,552,300,32},"Apply preview",Action::RequestBuildApply,0,apply=="Ready to apply");
     button({832,552,300,32},"Store in loadout "+std::to_string(selectedLoadout+1),Action::RequestBuildStore,0,store=="Ready to store");
    }
    c.Wrap(488,612,668,s.Message(),11,muted,2);
    return finish();
   }
   c.Frame(buildlayout::Spells,{.15f,.075f,.045f,1});
   c.Center(132,160,176,"SPELLS",14,gold);
   const int spellCount=rpg::AdvancedClass(s.Class())?14:7;
   for(int card=0;card<spellCount;++card) {
    const int i=card>=4?card+1:card;
    const Rect spellSlot=buildlayout::Spell(card,spellCount);
    const bool hovered=spellSlot.Contains(drawMouseX,drawMouseY);
    c.Inset(spellSlot,hovered?1.f:0.f,selectedSpell==i);
    const float icon=spellCount>11?18.f:spellCount>9?23.f:29.f;
    const Rect art{spellSlot.x+4,spellSlot.y+4,icon,icon};
    c.Frame({art.x-2,art.y-2,art.w+4,art.h+4});
    AbilityArtwork(c,art,i,s.Class());
    const float remaining=s.Cooldown(i);
    if(remaining>0) c.CooldownSweep(art,std::clamp(remaining/s.AbilityCooldown(i),0.f,1.f));
    c.Paragraph({spellSlot.x+36,spellSlot.y+1,136,spellCount>9?16.f:21.f},s.Spell(i).name,spellCount>9?11.f:13.f,ink,1);
    std::string bindings;
    for(int binding=0;binding<hotbarSlots;++binding) if(HotbarSpell(binding,s.Class())==i) {if(!bindings.empty()) bindings+="/";bindings+=BindingLabel(binding);}
    c.FitText(spellSlot.x+36,spellSlot.y+(spellCount>11?13:spellCount>9?18:23),136,(bindings.empty()?"Unbound":"Key "+bindings)+
      (s.Level()<rpg::SpellLevel(i)?" / Lv "+std::to_string(rpg::SpellLevel(i)):remaining>0?" / "+Seconds(remaining)+"s remaining":""),10,remaining>0?gold:muted);
    if(hovered)
      c.Line(spellSlot.x+4,spellSlot.y+spellSlot.h-2,spellSlot.x+spellSlot.w-4,spellSlot.y+spellSlot.h-2,1,gold);
    layoutResult.regions.push_back({spellSlot,{Action::SelectSpell,i},true});
   }
   c.Paragraph({132,551,176,17},"Drag to an action row",11,muted,1);
   const auto& branches=s.ClassInfo().branches;
   const Color branchColors[]={{.83f,.54f,.31f,1},{.40f,.64f,.83f,1},{.45f,.77f,.57f,1}};
   const unsigned shownBuild=planningBuild && previewBuild>=0?unsigned(previewBuild):s.BuildMask();
   for (int branch=0;branch<3;++branch) {
    const auto field=buildlayout::Field(branch);
    c.Frame(field,{.17f,.085f,.055f,1});
    c.Center(field.x+10,160,field.w-20,branches[branch],15,branchColors[branch]);
    // Route actual prerequisites through the narrow gutter, behind the nodes.
    // Specializations and mastery both descend from the foundation.
    for(int i=branch;i<int(rpg::Talent::Count);i+=3) {
     const auto parent=s.TalentDefinition(i).prerequisite;
     if(!rpg::ValidTalent(parent)) continue;
     const auto from=buildlayout::Talent(int(parent)),to=buildlayout::Talent(i);
     const Color wire=rpg::HasTalent(shownBuild,parent)?branchColors[branch]:border;
     c.Line(from.x,from.y+27,field.x+8,from.y+27,1,wire);
     c.Line(field.x+8,from.y+27,field.x+8,to.y+27,1,wire);
     c.Line(field.x+8,to.y+27,to.x,to.y+27,1,wire);
    }
   }
   for (int i=0;i<int(rpg::Talent::Count);++i) {
    const auto talent=rpg::Talent(i); const auto& info=s.TalentDefinition(i);
    const bool learned=planningBuild?rpg::HasTalent(unsigned(std::max(0,previewBuild)),talent):s.HasTalent(talent);
    unsigned trial=unsigned(std::max(0,previewBuild));
    const bool available=planningBuild?rpg::TogglePlannedTalent(trial,talent):std::string(s.TalentStatus(talent))=="Ready to learn";
    const Rect rect=buildlayout::Talent(i);
    const bool hovered=rect.Contains(drawMouseX,drawMouseY),selectedNode=selectedSpell<0 && !confirmTalentReset && i==layoutResult.selectedTalent;
    const Color accent=learned?Color{.57f,.83f,.45f,1}:available?gold:border;
    c.Inset(rect,hovered?1.f:0.f,selectedNode);
    c.Frame({rect.x+4,rect.y+4,33,35},dark,accent);
    TalentIcon(c,{rect.x+7,rect.y+7,27,29},i,learned || available?1.f:.45f,s.Class());
    c.RectFill({rect.x+23,rect.y+25,13,14},{.015f,.018f,.02f,.95f});
    c.Center(rect.x+23,rect.y+25,13,std::to_string(info.level),10,ink);
    c.Paragraph({rect.x+42,rect.y+6,96,29},info.name,13,learned || available?ink:muted,1);
    const char* state=learned?(planningBuild?"IN DRAFT":"LEARNED"):available?"AVAILABLE / 1 POINT":
      !planningBuild && s.Level()<info.level?"LEVEL LOCKED":info.prerequisite!=rpg::Talent::Count &&
      !(planningBuild?rpg::HasTalent(unsigned(std::max(0,previewBuild)),info.prerequisite):s.HasTalent(info.prerequisite))?"Requires parent":
      planningBuild?"DRAFT LIMIT":"UNAVAILABLE";
    c.FitText(rect.x+5,rect.y+40,132,state,10,learned || available?accent:muted);
    if(hovered) c.Line(rect.x+4,rect.y+rect.h-1,rect.x+rect.w-4,rect.y+rect.h-1,1,gold);
    layoutResult.regions.push_back({rect,{Action::SelectTalent,i},true});
   }
   c.Frame({850,150,306,454},{.035f,.08f,.075f,1});
   if (confirmTalentReset) {
    c.Wrap(874,173,258,"Reset your talents?",22,gold,2);
    c.Paragraph({874,240,258,92},"Refund all spent points for free. Your spells return to their foundation power.",15,ink);
    c.Paragraph({874,338,258,125},"Health will not be restored. Losing Vitality lowers your maximum and clamps excess health. Active cooldowns keep counting down.",14,muted);
    const std::string status=s.TalentResetStatus();
    c.Wrap(874,478,258,status,13,gold,2);
    button({874,524,258,32},"Confirm reset",Action::ResetTalents,0,status=="Ready to reset");
    button({874,563,258,28},"Keep current build",Action::CancelTalentReset);
   } else if (rpg::ValidSpell(selectedSpell)) {
    const auto& spell=s.Spell(selectedSpell);
    AbilityArtwork(c,{874,166,48,48},selectedSpell,s.Class());
    c.FitText(937,175,195,selectedSpell>=8?"ADVANCED DISCIPLINE":selectedSpell==7?"SETUP SPELL":selectedSpell==6?"SIGNATURE SPELL":selectedSpell==5?"CLASS TECHNIQUE":"FOUNDATION SPELL",13,gold);
    c.Paragraph({937,195,195,27},"Drag the card to bind / level "+std::to_string(rpg::SpellLevel(selectedSpell)),11,muted,2);
    c.FitText(874,231,258,spell.name,22,ink);
    c.Paragraph({874,264,258,35},SpellEffect(s,selectedSpell),14,gold,2);
    c.Paragraph({874,305,258,98},selectedSpell==1?std::string(style.resource)+": "+std::to_string(style.capacity)+
      " basic hits fill the reserve. "+style.payoff:spell.description,selectedSpell>=12?11.f:13.f,muted,2);
    c.FitText(874,413,258,"Cooldown "+Number(s.AbilityCooldown(selectedSpell))+"s / "+
      (spell.range>0?Number(spell.range)+" m":"self"),13,ink);
    c.FitText(874,435,258,(selectedSpell<2 || selectedSpell>=5)?"Contact "+Number(spell.contact)+"s / recovery "+Number(spell.recovery)+"s":
      selectedSpell==2?Number(s.RetreatMobility()?style.retreatDistance:3.5f)+" m travel / "+Number(s.MobilityDuration())+"s burst":
      (spell.contact>0?Number(spell.contact)+"s stationary preparation":"Instant defense"),12,muted);
    c.Paragraph({874,455,258,25},s.Class()==rpg::ClassId::Mage && s.NormallySteadyAttack(selectedSpell) && !s.SteadyAttack(selectedSpell)?
      "Confluence allows movement":selectedSpell==1 && style.steadyHeavy?"Stand still until release":spell.targeting,12,muted,1);
    c.Text(874,483,"RELATED TALENTS",11,gold);
    for(int i=0;i<3;++i) if (rpg::ValidTalent(spell.upgrades[i])) {
     const auto talent=spell.upgrades[i];
     button({874,503+i*30.f,258,26},std::string(s.HasTalent(talent)?"* ":"")+s.TalentDefinition(int(talent)).name,
       Action::SelectTalent,int(talent));
    }
   } else {
   const auto talent=rpg::Talent(layoutResult.selectedTalent); const auto& info=s.TalentDefinition(layoutResult.selectedTalent);
   const bool learned=planningBuild?rpg::HasTalent(unsigned(std::max(0,previewBuild)),talent):s.HasTalent(talent);
   unsigned trial=unsigned(std::max(0,previewBuild));
   const bool editable=planningBuild && rpg::TogglePlannedTalent(trial,talent);
   const std::string status=planningBuild?(editable?(learned?"Remove this path and dependent nodes":"Add to draft / no live changes"):"Needs prerequisite or a free draft point"):s.TalentStatus(talent);
   TalentIcon(c,{874,166,48,52},layoutResult.selectedTalent,1,s.Class());
   c.FitText(937,175,195,branches[layoutResult.selectedTalent%3],14,branchColors[layoutResult.selectedTalent%3]);
   c.FitText(937,199,195,layoutResult.selectedTalent>=9?"Advanced discipline":layoutResult.selectedTalent<3?"Foundation talent":layoutResult.selectedTalent<6?"Specialization / option A":"Specialization / option B",11,muted);
   c.Paragraph({874,232,258,44},info.name,20,gold,2);
   c.Paragraph({874,283,258,34},TalentEffect(s,layoutResult.selectedTalent),15,ink,2);
   c.Paragraph({874,326,258,91},info.description,14,muted,3);
   c.Line(874,423,1132,423,1,border);
   c.Text(874,436,"Requires level "+std::to_string(info.level),13,ink);
   if(info.prerequisite==rpg::Talent::Count) c.FitText(874,460,258,"No prerequisite / foundation talent",12,muted);
   else {
    const Rect prerequisite{874,456,258,30};
    const bool owned=planningBuild?rpg::HasTalent(unsigned(std::max(0,previewBuild)),info.prerequisite):s.HasTalent(info.prerequisite);
    c.Frame(prerequisite,{.07f,.10f,.075f,1},prerequisite.Contains(drawMouseX,drawMouseY)?gold:border);
    c.FitText(882,462,226,std::string(owned?"Met: ":"Needs: ")+s.TalentDefinition(int(info.prerequisite)).name,12,owned?ink:gold);
    c.Text(1115,461,">",14,gold);
    layoutResult.regions.push_back({prerequisite,{Action::SelectTalent,int(info.prerequisite)},true});
   }
   c.Paragraph({874,493,258,43},status,13,learned?Color{.57f,.83f,.45f,1}:gold,2);
   button({874,546,258,37},planningBuild?(learned?"Remove from draft":"Add to draft"):learned?"Learned":"Learn / 1 point",
     planningBuild?Action::DraftTalent:Action::LearnTalent,layoutResult.selectedTalent,planningBuild?editable:status=="Ready to learn");
   }
   c.FitText(148,574,664,"Select a node to inspect its effect and prerequisites.",11,muted);
   c.Frame({148,589,480,8}); c.RectFill({151,592,474*xp,2},gold);
   button({666,590,146,28},planningBuild?"Clear draft":"Reset talents",planningBuild?Action::DraftTalent:Action::ConfirmTalentReset,planningBuild?-1:0,
     planningBuild?previewBuild>0:std::string(s.TalentResetStatus())=="Ready to reset" && !confirmTalentReset);
   c.Text(148,607,s.Level()==rpg::levelCap?"Level cap reached  /  "+std::to_string(s.EarnedPoints())+" points earned":
     std::to_string(s.Experience())+" XP  /  "+std::to_string(s.NextLevelExperience())+" for next level",12,muted);
   c.FitText(148,623,984,planningBuild?"DRAFT: "+std::to_string(rpg::TalentCount(unsigned(std::max(0,previewBuild))))+" / 5 points. Review draft to apply or save. Live talents are unchanged.":
     "N or X closes. Choices are saved with F5. The world remains active.",12,muted);
   if(dragging_ && dragSpell_>=0) {
    drawHotbars();
    c.Frame({drawMouseX-23,drawMouseY-23,46,46},dark,gold);
    AbilityArtwork(c,{drawMouseX-20,drawMouseY-20,40,40},dragSpell_,s.Class());
   }
   return finish();
  }
  const bool map=panel==Panel::Map;
  const Rect frame=WindowBounds(map?Panel::Map:Panel::Journal);
  blockWindow(frame); c.Banner({frame.x+27,frame.y-9,frame.w-85,39},map?"Atlas of Dawnwatch":"Expedition journal",23);
  close({frame.x+frame.w-38,frame.y+9,27,27},panel);
  if (map) {
   const Rect mapRect{155,126,645,480}; c.Frame({151,122,653,488}); Atlas(c,s,mapRect,false,hasWaypoint,waypoint,navigation_);
   layoutResult.regions.push_back({mapRect,{Action::PlaceWaypoint},true});
   const bool surveying=mapRect.Contains(drawMouseX,drawMouseY);
   const float depth=rpg::WorldMap::surveyDepth,span=depth*mapRect.w/mapRect.h;
   const rpg::Vec2 surveyed{(drawMouseX-mapRect.x)/mapRect.w*span-span*.5f,
     (.5f-(drawMouseY-mapRect.y)/mapRect.h)*depth};
   const bool accessible=surveying && s.CanStand(surveyed);
   const Color surveyInk=accessible?Color{.22f,.31f,.18f,1}:Color{.51f,.19f,.10f,1};
   c.Frame({151,82,653,32},{.07f,.06f,.04f,1});
   if(surveying) {
    c.FitText(164,90,626,std::string(s.Map().AreaName(surveyed))+" / "+
      std::to_string(int(std::ceil(std::hypot(s.Player().x-surveyed.x,s.Player().z-surveyed.z))))+
      " m away / "+(accessible?"Click to mark":"Cannot place a waypoint here"),13,accessible?ink:Color{1,.65f,.43f,1});
    // Keep the survey reticle inside the paper even at the sheet edges.
    const float px=std::clamp(drawMouseX,mapRect.x+8,mapRect.x+mapRect.w-8);
    const float py=std::clamp(drawMouseY,mapRect.y+8,mapRect.y+mapRect.h-8);
    c.Line(px-6,py,px-2,py,1,surveyInk);c.Line(px+2,py,px+6,py,1,surveyInk);
    c.Line(px,py-6,px,py-2,1,surveyInk);c.Line(px,py+2,px,py+6,1,surveyInk);
   } else c.FitText(164,90,626,"Survey the parchment to inspect an area and place a waypoint.",13,muted);
   const auto& assignment=rpg::DescribeQuest(s.CurrentQuest());
   c.Frame({827,124,298,183},{.055f,.065f,.035f,.95f});
   c.Text(840,135,"CURRENT ASSIGNMENT",11,gold);
   c.Wrap(840,157,272,assignment.title,18,ink,2);
   c.Line(840,204,1112,204,1,border);
   const auto objective=s.Objective();const auto firstLine=objective.find('\n');
   c.Wrap(840,214,272,firstLine==std::string::npos?objective:objective.substr(firstLine+1),13,muted,3);
   button({840,271,272,27},"Read assignment / J",Action::Journal);
   const std::pair<Color,const char*> legend[]={{{.68f,.87f,1,1},"Your position and facing"},{gold,"Keeper / quest objective"},{{.72f,.20f,.15f,1},"Living raider"},{{.59f,.38f,.84f,1},"Astral anchor"},{{.35f,.72f,.76f,1},"Sparring post"},{{.95f,.57f,.22f,1},"Quartermaster"}};
   c.Text(840,319,"SURVEY KEY",11,gold);
   for (int i=0;i<6;++i) { c.Oval(842,346+i*21.f,3,3,legend[i].first); c.Text(854,338+i*21.f,legend[i].second,12,muted); }
   c.Frame({827,478,298,75},{.07f,.06f,.04f,1});
   c.Text(840,489,hasWaypoint?"Route to waypoint":"Route to objective",11,gold);
   const auto bearing=navigation_.Status()==NavigationRoute::State::None?s.Player():navigation_.Destination();
   c.FitText(840,509,272,s.Map().AreaName(bearing),16,ink);
   c.FitText(840,533,272,navigation_.Status()==NavigationRoute::State::Arrived?"Destination reached":
     navigation_.Status()==NavigationRoute::State::Unreachable?"No walkable route":
     navigation_.Status()==NavigationRoute::State::Travelling?std::to_string(int(std::ceil(navigation_.Distance())))+" m on foot":
     "Click ground to mark / right-click to clear",11,muted);
   if (hasWaypoint) button({833,562,286,39},"Clear waypoint",Action::ClearWaypoint);
   c.Text(156,619,"Markers guide you; they do not move your character automatically.",13,muted);
  } else {
   const int current=std::clamp(int(s.CurrentQuest())-int(rpg::QuestId::Patrol),0,rpg::frontierQuestCount+1);
   const int selected=journalSelection>=0 && journalSelection<rpg::frontierQuestCount+8?journalSelection:current;
   const bool commissions=selected>=rpg::frontierQuestCount+2;
   const auto completed=[&](int chapter) {
    return chapter>=rpg::frontierQuestCount+2?s.HuntState(chapter-rpg::frontierQuestCount-2)==2:chapter==0?s.QuestState()==rpg::Quest::Complete:chapter==1?s.AnchorState()==rpg::AnchorQuest::Complete:chapter-2<s.FrontierCompleted();
   };
   button({208,117,195,27},"Campaign",Action::SelectJournal,-1);
   button({410,117,195,27},"Local commissions",Action::SelectJournal,rpg::frontierQuestCount+2);
   c.Parchment({208,151,397,384});
   for(int i=commissions?rpg::frontierQuestCount+2:0;i<(commissions?rpg::frontierQuestCount+8:rpg::frontierQuestCount+2);++i) {
    const auto id=rpg::QuestId(int(rpg::QuestId::Patrol)+i);const auto& quest=rpg::DescribeQuest(id);
    const bool done=completed(i);
    const Rect row{218,156+(commissions?i-rpg::frontierQuestCount-2:i)*(commissions?60.f:21.f),377,commissions?54.f:21.f};
    if(i==selected) {
     c.RectFill(row,{.28f,.16f,.06f,.24f});
     c.RectFill({218,row.y,3,row.h},{.40f,.20f,.07f,.9f});
    } else if(row.Contains(drawMouseX,drawMouseY)) c.RectFill(row,{.40f,.25f,.10f,.12f});
    layoutResult.regions.push_back({row,{Action::SelectJournal,i},true});
    c.FitText(227,row.y+3,270,std::to_string(i+1)+". "+quest.title,12,{.22f,.15f,.09f,1});
    if(commissions)c.FitText(227,row.y+25,350,"Level "+std::to_string(rpg::population::districts[rpg::HuntIndex(id)].rank)+" / "+quest.speaker,12,{.32f,.22f,.13f,1});
    c.FitText(501,row.y+5,86,done?"Completed":commissions?(s.HuntState(rpg::HuntIndex(id))==1?"In progress":"Available"):id>s.CurrentQuest()?"Locked":id==s.CurrentQuest()?"Current assignment":"Campaign assignment",9,{.32f,.22f,.13f,1});
   }
   const auto id=rpg::QuestId(int(rpg::QuestId::Patrol)+selected);
   const auto& quest=rpg::DescribeQuest(id);
   const bool done=completed(selected),locked=!commissions && selected>current;
   c.Frame({622,158,450,377});
   c.Text(643,176,done?"COMPLETED CHAPTER":commissions?"LOCAL COMMISSION":locked?"SEALED CHAPTER":"CURRENT ASSIGNMENT",12,gold);
   c.Wrap(643,207,402,quest.title,23,ink,2);
   c.Line(643,267,1048,267,1,border);
   const std::string story=locked?"Continue your current assignment to unlock this chapter of the expedition.":done?quest.complete:quest.offer;
   float storySize=16;
   while(storySize>12 && c.Lines(402,story,storySize).size()*(storySize+5)>186) storySize-=1;
   c.Wrap(643,282,402,story,storySize,muted,int(186/(storySize+5)));
   if(!locked) {
    c.Text(643,475,std::string(done?"REWARD RECEIVED / ":"REWARD / ")+std::to_string(quest.experience)+" XP",15,gold);
    c.FitText(643,501,402,std::to_string(quest.gold)+" gold / "+quest.speaker,13,muted);
   }
   if(commissions) button({734,545,338,43},"Track this commission",Action::TrackHunt,rpg::HuntIndex(id),s.HuntState(rpg::HuntIndex(id))==1);
   else button({734,545,338,43},"Track current objective on atlas",Action::Map);
   c.Wrap(209,552,397,s.Objective(),14,muted,2);
   c.Text(209,606,"The world remains active while reading the journal.",14,muted);
  }
 }
 // Lift drop targets above the spellbook only during a real spell drag.
 // Their final regions must match their visual order and vanish on cancellation.
 if(dragging_ && dragSpell_>=0) drawHotbars();
 // Reverse hit order matches pointer dispatch: covered cells never leak tooltips.
 for (auto it=layoutResult.regions.rbegin();!dragging_ && it!=layoutResult.regions.rend();++it) if (it->Contains(drawMouseX,drawMouseY)) {
  if(it->hint) {
   const float x=std::clamp(it->rect.x-60,940.f,1090.f);c.Frame({x,636,180,30});c.Center(x+6,643,168,it->hint,13,ink);
  } else if(it->event.action==Action::InspectStatus) {
   const auto& status=statusTips[it->event.value];
   const float x=std::clamp(it->rect.x-80,8.f,962.f);
   const float y=it->rect.y>300?it->rect.y-151:it->rect.y+37;
   c.Window({x,y,310,141});c.FitText(x+14,y+14,282,status.name+" / "+status.value,17,gold);
   c.Line(x+14,y+43,x+296,y+43,1,border);
   c.Wrap(x+14,y+56,282,status.description,14,ink,4);
  } else if(it->event.action==Action::InspectStat) {
   const int stat=it->event.value;
   const char* titles[]={"Vitality","Armor protection","Basic attack","Heavy attack","Character progression"};
   const std::string values[]={Number(s.Health())+" / "+Number(s.MaxHealth())+" health",
     Number(s.DamageReduction())+" damage reduction",Number(s.StrikeDamage())+" base damage",
     Number(s.HeavyDamage())+" base damage","Level "+std::to_string(s.Level())+" / "+std::to_string(rpg::levelCap)};
   const std::string details[]={"Maximum health includes your class and learned talents. Learning a health talent does not heal you.",
     "Flat damage reduction from your class, worn armor and learned talents. This is not a percentage.",
     "Your weapon, class and learned talents contribute to this value. Conditional combat effects can change a hit's final damage.",
     "Your weapon, class and learned talents contribute to this value. Class reserve and conditional combat effects can change the final hit.",
     s.Level()==rpg::levelCap?"You have reached the current level cap. Open Talents to review or plan your build.":
       std::to_string(s.NextLevelExperience()-s.Experience())+" XP remaining to the next level. Open Talents to review your available upgrades."};
   const float y=std::clamp(it->rect.y,120.f,470.f);
   c.Window({458,y,306,204});c.FitText(474,y+15,274,titles[stat],19,gold);
   c.Line(474,y+45,748,y+45,1,border);c.FitText(474,y+58,274,values[stat],16,ink);
   c.Wrap(474,y+91,274,details[stat],13,muted,5);
   c.Text(474,y+178,"Live character values / read-only",11,gold);
  } else if (it->event.action==Action::SelectItem || it->event.action==Action::Purchase || it->event.action==Action::Buyback) {
   const bool purchase=it->event.action==Action::Purchase;
   const bool buyback=it->event.action==Action::Buyback;
   const Item item=purchase?rpg::shopOffers[it->event.value].item:static_cast<Item>(it->event.value);
   if (!rpg::ValidItem(item)) break;
   const auto info=s.ItemDefinition(item); const auto summary=SummarizeItem(s,item);
   const Item worn=info.slot!=rpg::GearSlot::None?s.Items().Worn(info.slot):Item::None;
   const bool compare=rpg::ValidItem(worn) && worn!=item;
   const float width=compare?628.f:309.f;
   const float x=std::clamp(drawMouseX>640?drawMouseX-width-20:drawMouseX+21,8.f,1272.f-width),y=std::clamp(drawMouseY-42,8.f,466.f);
   if(compare) {
    const float wx=x+319;const auto wornInfo=s.ItemDefinition(worn);const auto wornStats=SummarizeItem(s,worn);
    c.Window({wx,y,309,246});
    c.Gradient({wx+9,y+8,291,31},{.17f,.28f,.13f,.6f},{.04f,.08f,.04f,.3f});
    c.Text(wx+16,y+17,"CURRENTLY EQUIPPED",12,{.66f,.85f,.48f,1});
    Icon(c,{wx+14,y+49,40,42},worn,1,s.Class());
    c.FitText(wx+64,y+49,229,wornInfo.name,16,gold);
    c.FitText(wx+64,y+75,229,ItemTypeLabel(wornInfo),11,muted);
    c.Line(wx+14,y+101,wx+295,y+101,1,border);
    c.FitText(wx+14,y+114,281,wornStats.stats,14,ink);
    c.Wrap(wx+14,y+145,281,wornInfo.description,12,muted,3);
    c.FitText(wx+14,y+218,281,"Equipping the inspected item replaces this slot",11,gold);
   }
   c.Window({x,y,309,246}); Icon(c,{x+13,y+12,34,38},item,1,s.Class());
   c.FitText(x+57,y+11,238,info.name,16,gold); c.FitText(x+57,y+37,238,ItemTypeLabel(info),11,muted);
   c.RectFill({x+14,y+62,281,1},border);
   c.FitText(x+14,y+73,281,summary.stats,14,ink);
   const Color comparison=summary.difference>0?Color{.48f,.86f,.37f,1}:summary.difference<0?Color{1,.43f,.32f,1}:muted;
   c.Gradient({x+11,y+94,287,39},{comparison.x,comparison.y,comparison.z,.12f},{.02f,.025f,.02f,.15f});
   c.Wrap(x+14,y+99,281,summary.comparison,13,comparison,2);
   c.Wrap(x+14,y+142,281,info.description,12,muted,3);
   const std::string quantity=it->bag>=0?"Stack "+std::to_string(s.Items().Bag()[it->bag].count):"Owned "+std::to_string(s.Items().Count(item));
   c.FitText(x+14,y+198,281,purchase?"Price "+std::to_string(rpg::shopOffers[it->event.value].price)+" gold":buyback?
     "Reclaim "+std::to_string(rpg::SellPrice(item))+" gold / Held "+std::to_string(s.BuybackCount(item)):
     quantity+"   |   Sell "+std::to_string(rpg::SellPrice(item))+" gold each",12,gold);
   const std::string action=purchase?(it->enabled?"Click Buy to purchase one":s.PurchaseStatus(it->event.value)):
     buyback?(it->enabled?"Click to reclaim one into your bag":s.TradeStatus({rpg::TradeAction::Buyback,item})):
     s.Health()<=0?"Recover before using equipment/items":item==Item::Potion?(s.Health()>=s.MaxHealth()?"Health is full":s.PotionCooldown()>0?"Potion is cooling down":"Right-click: drink  /  Drag: move"):
     Equipped(s,item)?"Right-click: remove  /  Drag: move":"Right-click: equip  /  Drag: move";
   c.FitText(x+14,y+221,281,action,12,ink);
  } else if (panel!=Panel::Merchant && it->event.action==Action::Hotbar && hoverTime_>.35f && !dragging_) {
   const int ability=HotbarSpell(it->event.value,s.Class());if(ability<0) break; const bool potion=ability==4;
   const std::string detail=potion?"Restores up to 40 health.":SpellEffect(s,ability);
   const std::string status=potion?(s.Health()<=0?"DEFEATED":s.Potions()==0?"NO POTIONS":s.Health()>=s.MaxHealth()?"FULL HEALTH":s.PotionCooldown()>0?"COOLDOWN":"READY"):s.AbilityStatus(ability);
   // Measure translated prose before anchoring the complete card above its
   // row. Fixed two-line boxes silently hid class-chain rules in Russian.
   const float slotX=(it->rect.x-actionTransform.x)/actionTransform.scale;
   const float slotY=(it->rect.y-actionTransform.y)/actionTransform.scale;
   HudSection section(c,layoutResult.regions,drawMouseX,drawMouseY,actionTransform);
   const float x=std::clamp(slotX-120,345.f,605.f);
   const auto detailLines=c.Lines(302,detail,13);
   const auto descriptionLines=c.Lines(302,potion?"Restores health immediately. Shares a three-second potion cooldown.":s.Spell(ability).description,11);
   const float detailHeight=float(detailLines.size())*18,descriptionHeight=float(descriptionLines.size())*16;
   const float height=158+detailHeight+descriptionHeight,top=slotY-8-height;
   c.Window({x,top,330,height});
   AbilityArtwork(c,{x+14,top+14,36,36},ability,s.Class());
   c.FitText(x+61,top+13,253,potion?"Healing draught":s.Spell(ability).name,18,gold);
   c.FitText(x+61,top+36,253,"KEY "+BindingLabel(it->event.value)+" / "+
     (potion?"CONSUMABLE":ability==6?"SIGNATURE":ability==5?"TECHNIQUE":ability==7?"SETUP":"CLASS ABILITY"),10,muted);
   c.Line(x+14,top+58,x+316,top+58,1,border);
   for(std::size_t row=0;row<detailLines.size();++row)c.Text(x+14,top+67+float(row)*18,detailLines[row],13,ink,true);
   for(std::size_t row=0;row<descriptionLines.size();++row)c.Text(x+14,top+71+detailHeight+float(row)*16,descriptionLines[row],11,muted,true);
   const float footer=top+77+detailHeight+descriptionHeight;
   const float remaining=potion?s.PotionCooldown():s.Cooldown(ability);
   c.FitText(x+14,footer,302,"Cooldown: "+Number(potion?3.f:s.AbilityCooldown(ability))+"s"+
     (potion?"  /  Stock: "+std::to_string(s.Potions()):ability!=3?"  /  "+std::string(ability==2 && s.RetreatMobility()?"Travel: ":"Range: ")+Number(s.Spell(ability).range)+" m":""),12,muted);
   const Color readiness=status=="READY"?Color{.57f,.84f,.40f,1}:Color{1,.64f,.40f,1};
   c.Gradient({x+12,footer+21,306,25},{readiness.x,readiness.y,readiness.z,.16f},{.02f,.025f,.02f,.4f});
   c.FitText(x+20,footer+27,290,status+(remaining>0?" / "+Seconds(remaining)+"s remaining":""),12,readiness);
   c.FitText(x+14,footer+51,302,"Right-click: unbind / drag outside: remove",10,muted);
  }
  break;
 }
 if(dragging_ && dragSpell_>=0) {
   {
   // Retain the pointer as the pivot so the carried icon does not jump.
   HudSection section(c,layoutResult.regions,drawMouseX,drawMouseY,{actionTransform.scale,drawMouseX*(1-actionTransform.scale),drawMouseY*(1-actionTransform.scale)});
   c.Frame({drawMouseX-23,drawMouseY-23,46,46},dark,gold);
   AbilityArtwork(c,{drawMouseX-20,drawMouseY-20,40,40},dragSpell_,s.Class());
   }
   const bool overUi=PointerOverWindow() || std::any_of(layoutResult.regions.begin(),layoutResult.regions.end(),[&](const Region& region) {
     return region.event.action!=Action::SelectActor && region.rect.Contains(drawMouseX,drawMouseY);
   });
   if(dragHotbar_>=0 && !overUi) {
     const float x=std::clamp(drawMouseX-115,8.f,1042.f),y=std::clamp(drawMouseY+27,8.f,688.f);
     c.Frame({x,y,230,24},{.12f,.035f,.02f,.95f},gold);
     c.Center(x,y+5,230,"Release to remove / restore from N",10,ink);
   }
 }
 if (dragging_ && dragItem_!=Item::None) {
  for (auto it=layoutResult.regions.rbegin();it!=layoutResult.regions.rend();++it) if (it->rect.Contains(drawMouseX,drawMouseY)) {
   bool compatible=it->bag>=0 || (dragBag_>=0 && it->gear==int(Describe(dragItem_).slot));
   if (it->bag>=0 && dragGear_>=0) {
    const auto replacement=s.Items().Bag()[it->bag].item;
    compatible=replacement==Item::None || int(Describe(replacement).slot)==dragGear_;
   }
   if (it->bag>=0 || it->gear>=0) c.Skin(it->rect,10,compatible?Color{.5f,.9f,.3f,1}:Color{.9f,.2f,.1f,1},false);
   break;
  }
  c.Frame({drawMouseX-21,drawMouseY-21,42,42},{.04f,.08f,.04f,.8f},gold);
  Icon(c,{drawMouseX-19,drawMouseY-19,38,38},dragItem_,1,s.Class());
 }
 if (noticeTime>0 && panel==Panel::None) {
  layoutResult.regions.push_back({{465,111,510,58},{},false});
  c.Frame({465,111,510,58},{.035f,.06f,.025f,.95f});
  c.Wrap(477,123,486,inventoryNotice,14,ink,2);
 }
 if (s.Health()<=0 && panel==Panel::None && !s.Gate().Active()) {
  c.Window({460,285,510,146}); c.Banner({481,276,468,37},"Return to Dawnwatch",23);
  c.Center(460,336,510,"Press Enter to recover with your progress intact.",17);
  c.Center(460,374,510,"Quests, equipment and collected loot are retained.",14,muted);
 }
 if (debug) {
  c.Frame({24,102,360,94}); c.Text(35,110,"Draws "+std::to_string(renderer.LastDrawCalls())+"   GPU "+std::to_string(renderer.GpuMilliseconds()).substr(0,5)+" ms",15);
  c.Text(35,133,"Meshes "+std::to_string(renderer.MeshBytes()/1024)+" KiB   F2 HUD   F3 metrics",12,muted);
  const auto& detail=renderer.LastBodyLodCounts();
  c.Text(35,151,"Body detail: "+std::to_string(detail[0])+" near / "+std::to_string(detail[1])+" mid / "+std::to_string(detail[2])+" far",12,muted);
  const auto& parts=renderer.LastAttachmentLodCounts();
  c.Text(35,169,"Parts: "+std::to_string(parts[0])+" simplified / "+std::to_string(parts[1])+" omitted",12,muted);
 }
 return finish();
}
}
