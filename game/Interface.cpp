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
#include <initializer_list>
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
// The first read explains intent. Authoritative numbers and conditional
// effects are still drawn from the live spell, not stored in these prompts.
const char* SpellTactic(rpg::ClassId school,int id) {
 using C=rpg::ClassId;
 if(!rpg::AdvancedClass(school) || id<0 || id>14 || (id>=4 && id<=7))return nullptr;
 static constexpr const char* tips[4][11]={
  { // Warrior — foundation 0–3, then advanced 8–14
   "A quick strike starts a chain. Follow it with a reverse cut.",
   "Stop a wind-up with a heavy hit. A full Rage bar empowers it.",
   "Rush to the enemy. A wall can cut the charge short.",
   "Block a frontal blow with your shield, then counter with a basic attack.",
   "Sweep the arc in front of you. Each hit adds protection.",
   "Stun the enemy and expose them to follow-up hits.",
   "Stop a cast to gain extra protection and Rage.",
   "Spend all Rage to strike nearby enemies. Exposed foes take more damage.",
   "Alternate with Strike on one target for a chain and a small guard.",
   "Use after a basic attack to extend the chain and expose the foe.",
   "Finish a chain to strengthen both the blow and the ward."
  },
  { // Mage — foundation 0–3, then advanced 8–14
   "Alternate fire with ice needles against the same target.",
   "Build Embers before releasing a heavy spell. Watch the cast bar.",
   "Step back from danger while keeping the enemy in sight.",
   "Raise a frost ward that slows attackers when struck.",
   "Freeze a group and leave a slowing field under it.",
   "Hit the target and nearby enemies. Keep still until release.",
   "Cast on the move. Interrupt a spell for an extra Ember.",
   "Slow or root foes first, then spend all Embers to scorch the area.",
   "Slow a foe and alternate with fire to extend your chain.",
   "Cast after a basic spell to build a chain and gain an Ember.",
   "Finish on a slowed or rooted foe to deal extra damage."
  },
  { // Scout — foundation 0–3, then advanced 8–14
   "Start a chain with a quick shot. Follow with Twin shot.",
   "Build Focus and hold your ground until the string releases.",
   "Retreat diagonally with A or D and queue a shot as you land.",
   "Dodge the next hit. The second one will still land.",
   "Fire a fan of arrows while moving to slow enemies ahead.",
   "Line up enemies behind a rooted target for a piercing shot.",
   "Interrupt a cast on the move to gain Focus and expose the foe.",
   "Spend full Focus. Keep more than six metres away at impact.",
   "Alternate your two basic shots on the same enemy.",
   "Root an enemy after a basic shot and extend the chain.",
   "End a chain on the move to refresh your retreat."
  },
  { // Priest — foundation 0–3, then advanced 8–14
   "Open with Radiance. Alternate with Votive spark on the same foe.",
   "Build Faith, then deliver an empowered blow.",
   "Step back without turning away from the enemy.",
   "Stand still to heal. Press again at a quarter mark for a brief shield.",
   "Expose nearby enemies and gain one ward for the cast.",
   "Consume exposure for extra damage and heal on contact.",
   "Interrupt a vulnerable cast to gain a ward.",
   "Spend full Faith for a shared blast, self-healing and a ward.",
   "Cast on the move and alternate with Radiance to build a chain.",
   "Follow a basic spell to extend the chain, expose and gain a ward.",
   "Finish a chain for healing and a ward. Each step strengthens both."
  }
 };
 const int row=school==C::Warrior?0:school==C::Mage?1:school==C::Scout?2:3;
 return tips[row][id<4?id:id-4];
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
 if(!rpg::ClassHealer(s.Class())) {
   const auto cost=rpg::ClassRecoveryCost(s.Class());
   return Number(s.RecoveryWard())+" barrier"+(cost>0?" / "+Number(cost)+" health cost":std::string{});
 }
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
std::array<float,10> BuildValues(const HudSnapshot& s,unsigned mask) {
 const auto stats=s.PreviewBuild(mask);
 const float recovery=rpg::ClassHealer(s.Class())?stats.mend:rpg::ClassRecoveryBarrier(s.Class())+
   (stats.mend-s.ClassInfo().healing)*.5f+
   (rpg::HasTalent(mask,rpg::Talent::Mercy) && s.Health()<=stats.health*.35f?10.f:0.f)+
   (rpg::HasTalent(mask,rpg::Talent::Overflow)?12.f:0.f);
 return {stats.health,stats.strike,stats.heavy,stats.armor,recovery,stats.dashCooldown,
   stats.mendCooldown,stats.basicCooldown,stats.heavyCooldown,stats.recoveryCast};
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
 // Use an outline for overlays. Frame also paints the opaque interior.
 void Outline(Rect a,Color color,float width=1) {
   RectFill({a.x,a.y,a.w,width},color);
   RectFill({a.x,a.y+a.h-width,a.w,width},color);
   RectFill({a.x,a.y+width,width,a.h-width*2},color);
   RectFill({a.x+a.w-width,a.y+width,width,a.h-width*2},color);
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
  // Align the opaque backing and the D3D viewport to the same physical
  // pixels. A fractional viewport can rasterize a sliver outside the HUD
  // triangle's top-left fill rule on targets at non-integer UI scales.
  const auto p=P(x-24,y-24);
  const float left=std::round(p.x*r.Width())/r.Width(),top=std::round(p.y*r.Height())/r.Height();
  const float width=std::round(48*layout.scale)/r.Width(),height=std::round(47*layout.scale)/r.Height();
  r.DrawHudGradient(left,top,width,height,{.16f,.20f,.22f,1},{.025f,.035f,.045f,1});
  const float modelScale=!enemy && friendly<0?visual::ModelScale(CharacterOutfit::From(s.Items(),s.Class(),s.Look()).model):1.f;
  PortraitIdentity identity;
  identity.school=int(s.Class());identity.friendly=friendly;
  if(enemy) {
    identity.enemy=int(enemy->kind);identity.costume=int(presentation::FrontierLook(*enemy));
  } else if(friendly<0) {
    identity.appearance=s.Look();
    for(int i=0;i<rpg::Inventory::gearCount;++i)identity.gear[i]=s.Items().Worn(rpg::GearSlot(i));
  }
  r.DrawHudPortrait(left,top,width,height,
    enemy && enemy->Beast()?.65f:1.f,modelScale,identity,[&] {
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
     outfit=CharacterOutfit::Resident(unsigned(friendly));outfit.weapon=false;outfit.helm=false;
    } else if(enemy) {outfit=CharacterOutfit::Trainer();outfit.weapon=false;}
    DrawCharacter(r,{0,0},0,0,{s.ClassInfo().color[0],s.ClassInfo().color[1],s.ClassInfo().color[2],1},0,0,outfit,animation::Idle(0));
   }
  });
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
 if(info.slot==rpg::GearSlot::None)return info.type;
 const std::string type=info.type;
 return type.substr(0,type.find(" / "))+"  /  "+rpg::QualityName(info.quality);
}
Color GradeColor(rpg::Quality q) {
 static constexpr Color palette[]={{.61f,.63f,.66f,1},{.96f,.95f,.91f,1},{.35f,.95f,.38f,1},
   {.30f,.66f,1.f,1},{.82f,.46f,1.f,1},{1.f,.53f,.11f,1}};
 static_assert(sizeof(palette)/sizeof(*palette)==int(rpg::Quality::Count));
 return palette[unsigned(q)<unsigned(rpg::Quality::Count)?int(q):0];
}
std::string GearLine(rpg::GearStats d) {
 std::string line;
 const auto plus=[&](const char* label,int value) {
   if(!value)return;
   if(!line.empty())line+="   /   ";
   line+=localization::Translate(label)+(value>0?" +":" ")+std::to_string(value);
 };
 plus("Basic",d.strike);plus("Heavy",d.heavy);plus("Armor",d.armor);
 return line;
}
Color RuneTint(rpg::Rune key) {
 return key==rpg::Rune::Ember?Color{1,.46f,.18f,1}:
        key==rpg::Rune::Storm?Color{.39f,.84f,1,1}:Color{1,.83f,.43f,1};
}
const char* RuneRule(rpg::Rune key) {
 return key==rpg::Rune::Ember?"Alternate attacks. The third hit burns the target and exposes it for 3 seconds.":
   key==rpg::Rune::Storm?"After a hit, move 2.5 m or switch foes. Your next hit calls lightning and slows for 2 seconds.":
   "Two hits raise a ward. Strike again to return twice the damage it absorbed.";
}
const char* InvocationRule(rpg::Rune key) {
 return key==rpg::Rune::Ember?"After 0.68 s a meteor hits a 3.6 m area and exposes survivors for 4 s.":
   key==rpg::Rune::Storm?"Three strikes. Jumps to a foe within 6 m deal 50% more damage.":
   "Three pulses hit foes and heal you inside the 3.25 m circle.";
}
std::string InvocationPower(rpg::Rune key,float heavy,float health) {
 using I=rpg::Invocation;
 const auto damage=std::to_string(I::Power(key,heavy));
 if(key==rpg::Rune::Bastion)return "3 x "+damage+"   /   +"+std::to_string(I::Mend(health))+" HP";
 return (key==rpg::Rune::Ember?damage:"3 x "+damage)+"   /   16 m";
}
// The same etched profiles are legible on the small unit frame and at the forge.
void RuneMedal(Canvas& c,float x,float y,float r,rpg::Rune key,float time,bool awake) {
 const Color tint=RuneTint(key);
 const float heat=awake?.86f+.14f*std::sin(4*time):.52f;
 const bool large=r>24;
 const auto tone=[&](float k,float alpha=1.f){return Color{tint.x*k,tint.y*k,tint.z*k,alpha};};
 c.Oval(x,y+2,r+2,r+2,{.02f,.016f,.014f,.94f});
 c.Ring(x,y,r,{.49f,.31f,.16f,1},large?4.f:1.8f);
 c.Ring(x,y-1,r-1,gold,1.f);
 for(int i=0;i<7;++i) {
   const float a=r*(.90f-.11f*i);
   c.Oval(x,y,a,a,tone(.08f+heat*i*.056f));
 }
 if(large) {
   c.Ring(x,y,r*.83f,tone(.65f),1.2f);
   c.Ring(x,y,r*.78f,tone(.35f));
   for(int i=0;i<32;++i) {
     const float a=i*.19634954f,dx=std::sin(a),dy=std::cos(a);
     if(i%4==0)c.Diamond(x+r*.9f*dx,y+r*.9f*dy,2,3,gold);
     else c.Line(x+r*.86f*dx,y+r*.86f*dy,x+r*.95f*dx,y+r*.95f*dy,1,tone(.8f));
   }
 }
 const auto stroke=[&](std::initializer_list<Point> points) {
   const float scale=r/40;
   for(int layer=0;layer<3;++layer) {
     auto p=*points.begin();
     for(auto i=points.begin()+1;i!=points.end();++i) {
       c.Line(x+p.x*scale,y+p.y*scale,x+i->x*scale,y+i->y*scale,
         std::max(1.f,(layer==0?9.f:layer==1?4.9f:1.8f)*scale),
         layer==0?tone(1,.16f):layer==1?tone(heat):Color{1,.97f,.81f,1});
       p=*i;
     }
   }
 };
 if(key==rpg::Rune::Ember) {
   stroke({{0,24},{-15,14},{-18,2},{-12,-11},{-9,1},{-2,-9},{-2,-24},{11,-9},{10,2},{17,-4},{16,11},{0,24}});
   stroke({{0,20},{-5,12},{2,3},{5,11},{0,20}});
 } else if(key==rpg::Rune::Storm) {
   stroke({{1,-23},{-16,4},{-2,4},{-8,24},{16,-5},{3,-5},{12,-23},{1,-23}});
   stroke({{-17,-9},{-11,-17}});stroke({{18,6},{11,15}});
 } else {
   stroke({{0,-23},{19,-14},{15,7},{0,24},{-15,7},{-19,-14},{0,-23}});
   stroke({{-10,-5},{0,-11},{10,-5}});stroke({{0,-10},{0,11}});
 }
 if(awake && large)for(int i=0;i<3;++i) {
   const float a=time*.8f+i*2.0943951f;
   c.Diamond(x+std::sin(a)*r*.79f,y+std::cos(a)*r*.79f,2.6f,4.5f,ink);
 }
}
void PaintedIcon(Canvas& c,Rect rect,int tile,float alpha=1) {
 if(tile<0 || tile>=25) return;
 c.Art(rect,Renderer::UiArt::Icons,IconUv(tile),{1,1,1,alpha});
}
void Icon(Canvas& c,Rect rect,Item item,float alpha=1,rpg::ClassId id=rpg::ClassId::Warrior) {
 if(item==Item::None) return;
 int tile=-1;
 const auto& info=rpg::DescribeItem(item);
 if(info.slot==rpg::GearSlot::Weapon) tile=int(rpg::WeaponFor(id).form);
 else {
   static constexpr Item portraits[]={Item::Starter,Item::Ward,Item::Trousers,Item::Boots,Item::Helm,
     Item::Shield,Item::Shoulders,Item::Gloves,Item::Belt,Item::Cloak};
   static_assert(sizeof(portraits)/sizeof(*portraits)==rpg::Inventory::gearCount);
   if(rpg::IsTrophy(item))item=portraits[int(info.slot)];
   if(item>=Item::Potion && item<=Item::Cloak)tile=11+int(item)-int(Item::Potion);
 }
 PaintedIcon(c,rect,tile,alpha);
}
constexpr Color trialTint[]={{.38f,.9f,.91f,1},{1,.71f,.38f,1}};
const char* TrialTemper(rpg::Temper choice) {
 return choice==rpg::Temper::None?"As equipped":rpg::TemperName(choice);
}
std::string TrialClock(int hundredths) {
 std::ostringstream out;
 out<<std::fixed<<std::setprecision(2)<<hundredths*.01;
 return out.str();
}
// Records are already rounded up to a tenth on victory. Applying ceil
// to a converted float again can turn a saved 381 into 38.2 seconds.
std::string RecordTime(int tenths) {
 return std::to_string(tenths/10)+"."+std::to_string(tenths%10)+"s";
}
template<class Button>
void DrawTrialKits(Canvas& c,const HudSnapshot& s,const Interface& ui,float time,const Button& button) {
 const auto& book=s.Trials();
 const auto& items=s.Items();
 const auto pieces=items.TrialPieces();
 c.Banner({373,88,534,43},"The proving forge",21);
 button({310,137,150,32},"Tab   Back",Action::CompareKits);
 c.FitText(476,145,491,"One fight, two loadouts. Change either side before entering.",15,ink);
 for(int tier=1;tier<=4;++tier) {
   const float x=310+166.f*(tier-1);
   button({x,180,162,35},std::to_string(tier)+"   "+localization::Translate(rpg::IronBell::Name(tier)),
     Action::EditKit,tier,book.Open(tier));
   if(tier==ui.pairTier) {
     c.Line(x+9,214,x+153,214,2,gold);
     c.Diamond(x+81,214,6,5,ink);
   }
 }
 const auto base=items.Stats();
 bool loan=false;
 for(int i=0;i<2;++i) {
   const float x=310.f+334*i;
   const auto tint=trialTint[i];
   const auto kit=ui.pairKits[i];
   loan|=kit.temper!=rpg::Temper::None;
   const auto delta=items.TrialOutfit(kit.temper).Stats()-base;
   c.Frame({x,227,326,217},dark,tint);
   c.Gradient({x+4,231,318,112},{.19f*tint.x,.16f*tint.y,.17f*tint.z,1},dark);
   c.Center(x+9,237,74,i?"B":"A",21,tint,true);
   c.Line(x+83,237,x+83,259,1,border);
   c.Center(x+90,240,221,kit.temper==rpg::Temper::None?"Current equipment":"Three tempered pieces",15,ink);
   if(kit.rune==rpg::Rune::None)c.Ring(x+46,308,29,border,2);
   else RuneMedal(c,x+46,308,30,kit.rune,time,true);
   const int key=5+2*i;
   button({x+91,268,221,35},std::to_string(key)+"    "+localization::Translate(TrialTemper(kit.temper)),Action::EditKit,key);
   button({x+91,308,221,35},std::to_string(key+1)+"    "+localization::Translate(rpg::RuneState::Name(kit.rune)),Action::EditKit,key+1);
   const auto stat=[&](int col,const char* text,float value,int diff) {
     const float sx=x+9+103.f*col;
     c.Center(sx,353,102,text,13,muted);
     c.Center(sx,372,102,Number(value+diff),19,tint);
   };
   stat(0,"Strike",s.StrikeDamage(),delta.strike);
   stat(1,"Heavy attack",s.HeavyDamage(),delta.heavy);
   stat(2,"Armor",s.DamageReduction(),delta.armor);
   c.Line(x+14,400,x+312,400,1,border);
   c.Center(x+10,411,306,kit.rune==rpg::Rune::None?"No engraving":
     localization::Translate(rpg::Invocation::Name(kit.rune))+"   /   T",14,kit.rune==rpg::Rune::None?muted:RuneTint(kit.rune));
 }
 const bool ready=!loan || pieces.back()!=Item::None;
 if(loan && ready) {
   for(int i=0;i<3;++i) {
     const float x=311.f+222*i;
     c.Frame({x,456,40,40},dark,border);
     Icon(c,{x+3,459,34,34},pieces[i],1,s.Class());
     c.FitText(x+48,467,163,s.ItemDefinition(pieces[i]).name,14,ink);
   }
 } else c.Center(313,467,654,ready?"Current equipment":"Equip at least three pieces before testing a temper.",15,gold);
 c.Center(313,506,654,loan?"A loan adds one grade to untempered gear. Existing grades stay the same.":
   "Compare runes without changing equipment.",14,muted);
 c.FitText(316,549,405,s.CanEnterTrial()?"Practice only. No records or ore.":
   "Leave combat and stand on safe ground to train.",14,gold);
 button({728,535,239,42},"Enter   Start with A",Action::StartPair,0,ready && s.CanEnterTrial());
}
void DrawTrialPace(Canvas& c,const rpg::GateDrill& round) {
 const auto& pair=round.pair;
 const int i=pair.side;
 const auto& mine=pair.runs[i];
 const auto& other=pair.runs[1-i];
 const auto tint=trialTint[i];
 const int last=mine.splits[1]?1:mine.splits[0]?0:-1;
 const bool comparable=last>=0 && other.splits[last]>0;
 const int diff=comparable?mine.Hundredths(mine.splits[last])-other.Hundredths(other.splits[last]):0;
 c.Frame({1016,420,250,62},dark,border);
 c.FitText(1029,428,222,std::string(i?"B    ":"A    ")+localization::Translate(TrialTemper(pair.kits[i].temper))+
   "   /   "+localization::Translate(rpg::RuneState::Name(pair.kits[i].rune)),14,tint);
 const std::string pace=comparable?localization::Translate("Checkpoint")+"   "+(diff>0?"+":"")+TrialClock(diff)+"s":
   localization::Translate("Elapsed")+"   "+TrialClock(mine.Hundredths(round.time))+"s";
 c.FitText(1029,454,161,pace,13,!comparable?ink:diff<=0?trialTint[0]:trialTint[1]);
 for(int k=0;k<3;++k)c.Diamond(1205.f+19*k,462,6,8,mine.splits[k]?tint:border);
}
std::string HuntClock(int ticks) {
 return std::to_string(ticks/600)+":"+(ticks%600<100?"0":"")+std::to_string(ticks%600/10)+"."+std::to_string(ticks%10);
}
void HuntMarks(Canvas& c,float x,float y,const char* label,rpg::TuskHunt::Result result) {
 c.FitText(x,y,94,label,14,muted);
 for(int i=0;i<3;++i) {
   const bool lit=(result.seals&(1u<<i))!=0;
   c.Diamond(x+101+15*i,y+8,6,8,lit?gold:border);
   if(lit)c.Diamond(x+101+15*i,y+7,3,4,ink);
 }
 c.FitText(x+149,y,69,result.seals?HuntClock(result.ticks):"--",14,ink);
}

void DrawSnare(Canvas& c,Rect box,const rpg::WolfRescue& w,rpg::Vec2 player,float height,float yaw) {
 using W=rpg::WolfRescue;
 using P=W::Phase;
 using H=rpg::TuskHunt;
 constexpr Color teal{.42f,1,.8f,1},cyan{.45f,.88f,1,1},scarlet{1,.39f,.22f,1};
 c.Frame(box,{.038f,.041f,.037f,.94f},border);
 c.FitText(1029,205,220,"Iskra in chains",18,gold);
 c.Line(1029,232,1254,232,1,border);
 if(!w.Active()) {
   c.Wrap(1029,243,222,"The trapper will shoot the wolf. Strike him before he fires or stand in the blue circle to turn the bolt.",15,ink,5);
   c.Line(1029,342,1252,342,1,border);
   c.FitText(1029,354,219,"Reward / Wolf companion",14,cyan);
   c.Center(1028,382,220,w.Cue(),17,teal);
   return;
 }
 const bool intercept=w.Aiming() && w.Blocking(player,height);
 const bool safe=w.phase==P::Blast && H::Distance(player,w.mark)>W::blastRadius;
 const bool danger=w.phase==P::Blast || w.phase==P::Bolt;
 const Color tone=intercept || safe?teal:danger?scarlet:w.Aiming()?cyan:gold;
 const char* action=intercept?"Hold the circle!":safe?"Stay clear of the mark":w.Cue();
 c.Frame({453,91,374,52},{.052f,.034f,.023f,.94f},tone);
 c.Center(460,99,360,action,16,tone);
 c.RectFill({466,128,348,5},border);
 c.RectFill({466,128,348*w.Fraction(),5},tone);
 const auto plot=[&](rpg::Vec2 p){
   const float x=(p.x-W::centre.x)*5.45f,z=(p.z-W::centre.z)*5.45f;
   return rpg::Vec2{1078+x*std::cos(yaw)-z*std::sin(yaw),291-x*std::sin(yaw)-z*std::cos(yaw)};
 };
 c.Ring(1078,291,49,border,1.5f);
 const auto foe=plot(w.Position()),hero=plot(player);
 if(w.Aiming()) {
   const auto guard=plot(w.Guard());
   c.Line(foe.x,foe.z,1078,291,1.6f,scarlet);
   c.Ring(guard.x,guard.z,6,intercept?teal:cyan,2.f);
 } else if(w.phase==P::Blast || w.phase==P::Mark) {
   const auto point=plot(w.phase==P::Blast?w.mark:player);
   c.Ring(point.x,point.z,W::blastRadius*5.45f,danger?scarlet:gold,1.8f);
 }
 c.Diamond(1078,291,4,5,cyan);
 c.Diamond(foe.x,foe.z,5,6,scarlet);
 c.Diamond(hero.x,hero.z,3,4,teal);
 c.FitText(1144,242,108,"Chains left",14,muted);
 for(unsigned i=0;i<3;++i)c.Diamond(1153+i*27.f,273,7,8,i<w.broken?border:gold);
 c.FitText(1144,288,105,"Iskra",14,cyan);
 for(unsigned i=0;i<2;++i) {
   const float x=1144+46.f*i;
   c.Frame({x,311,42,12},dark,border);
   if(i<2-w.wounds)c.RectFill({x+2,313,38,8},w.wounds?scarlet:teal);
 }
 c.Line(1028,348,1254,348,1,border);
 const char* hint=w.Aiming()?intercept?"Do not jump. Wait for the bolt to strike.":w.phase==P::Bolt?
    "Too late to interrupt. Step into the circle!":"Hit the trapper before release or cover the blue circle.":
    w.phase==P::Mark?"Wait for red, then run clear of the mark.":w.phase==P::Blast?
    "The red target stays where it was locked.":!w.Guarded()?"His ward has fallen. Attack while evading the blasts.":
    w.wounds?"One more wound and Iskra will flee.":"Break all three chains to drop his ward.";
 c.Wrap(1029,356,220,hint,14,ink,3);
}
void DrawHuntPanel(Canvas& c,Rect box,const rpg::TuskHunt& h,rpg::Vec2 player,float height,float yaw) {
 using H=rpg::TuskHunt;
 using Phase=H::Phase;
 constexpr Color brass{1,.74f,.31f,1},green{.36f,1,.76f,1},red{1,.36f,.21f,1},ice{.38f,.81f,1,1};
 c.Frame(box,{.045f,.036f,.028f,.94f},border);
 c.FitText(1029,205,h.Challenge()?151.f:220.f,h.Paid()?"Storm hunt":"Iron Tusker",18,h.Paid()?ice:gold);
 if(h.Challenge())c.FitText(1187,207,67,HuntClock(int(h.storm.elapsed*10)),15,ink);
 c.Line(1028,231,1254,231,1,border);
 if(h.Won()) {
   if(h.storm.best.seals) {
     HuntMarks(c,1029,248,"Last hunt",h.storm.last);
     HuntMarks(c,1029,276,"Best hunt",h.storm.best);
     c.FitText(1029,310,222,"Victory / Aim / Untouched",14,gold);
   } else c.Wrap(1029,245,222,"The tusks call a storm. Break three plates. Blue circles stop the wave. Jump when none remain.",14,ink,5);
   c.Line(1029,340,1252,340,1,border);
   c.FitText(1030,355,219,H::NearHorn(player)?"E   Challenge the storm":"Return to the tusks to retry",14,ice);
   c.FitText(1030,382,219,"F8   Return to Dawnwatch",16,green);
   return;
 }
 if(!h.Active()) {
   c.Wrap(1030,245,222,"Press E to blow the horn. Lure the tusker into two different stakes, then attack.",15,ink,5);
   c.Line(1029,340,1252,340,1,border);
   c.FitText(1030,355,219,"Hunting bounty",14,muted);
   c.FitText(1030,382,219,"70 XP   /   26 gold",16,brass);
   return;
 }
 const bool dodge=h.phase==Phase::Lock || h.phase==Phase::Charge;
 const bool stomp=h.phase==Phase::Stamp;
 const bool outside=stomp && !h.Pulse() && H::Distance(player,h.Position())>H::stomp;
 const bool shelter=h.Pulse() && h.Sheltered(player);
 const float eta=h.Pulse()?std::max(0.f,h.Arrival(player)):h.Remaining();
 const char* action=outside?"Outside the shockwave":h.Order();
 const char* help=dodge?"Move across the red lane. The tusker cannot turn.":
   stomp?(outside?"Stay outside the red circle.":"Jump before the two circles meet."):
   h.Armoured()?"Follow the gold arrows to an intact stake. Green means the charge is lined up.":"The plates are gone. All attacks now deal damage.";
 Color cue=outside?green:dodge || stomp?red:!h.Armoured() || h.Aligned()?green:brass;
 if(h.Pulse()) {
   if(h.Passed()) {
     const bool hit=h.storm.crossing==H::Crossing::Hit;
     action=hit?"Caught in the wave":h.storm.crossing==H::Crossing::Jump?"Wave cleared!":"Shelter held!";
     cue=hit?red:green;
     help=h.LastPulse()?"Close in for the kill.":h.broken==7?"The plates are gone. All attacks now deal damage.":
       "Stand in a gold ring for the next charge.";
   } else {
     if(shelter) {action="Sheltered. Hold your ground!";cue=green;}
     else if(eta<=.39f)action=height>=H::leap?"Above the wave":"SPACE   Jump now!";
     else cue=ice;
     help=shelter?"Stay inside until the wave passes.":h.broken==7?
       "Watch the time to contact. Jump when the marker turns red.":"Stand inside a blue circle or jump over the moving crest.";
   }
 }
 c.Frame({453,91,374,52},{.06f,.034f,.023f,.91f},cue);
 c.Center(460,99,360,action,16,cue);
 c.RectFill({466,128,348,5},border);
 const float fill=h.Pulse() && !h.Passed()?1-std::clamp(eta/2.5f,0.f,1.f):h.Fraction();
 c.RectFill({466,128,348*fill,5},cue);
 if(h.Pulse() && !h.Passed())c.Diamond(466+348*(1-.39f/2.5f),130,3,6,shelter?green:red);
 // The field diagram rotates with the view. The atlas stays north up.
 constexpr float cx=1079,cy=291,k=5.25f;
 const float cs=std::cos(yaw),sn=std::sin(yaw);
 const auto x=[&](rpg::Vec2 p){return cx+k*((p.x-H::centre.x)*cs-(p.z-H::centre.z)*sn);};
 const auto y=[&](rpg::Vec2 p){return cy-k*((p.x-H::centre.x)*sn+(p.z-H::centre.z)*cs);};
 c.Ring(cx,cy,H::rim*k,border,1.5f);
 if(h.Aiming() || h.phase==Phase::Charge)c.Line(cx,cy,x(h.End()),y(h.End()),3,cue);
 if(h.Pulse() && h.Front()>0) {
   for(int i=0;i<64;++i) {
     const auto a=H::Along(h.End(),i*.09817477f,h.Front()),b=H::Along(h.End(),(i+1)*.09817477f,h.Front());
     if(H::InField(a) && H::InField(b))c.Line(x(a),y(a),x(b),y(b),2,red);
   }
 }
 for(int j=0;j<3;++j) {
   const auto p=H::Stake(j),pad=H::Pad(j);
   c.Diamond(x(p),y(p),5,6,h.Broken(j)?border:brass);
   if(!h.Broken(j) && h.Armoured())c.Ring(x(pad),y(pad),h.Pulse()?6.f:4.f,h.Pulse()?ice:brass,1.5f);
 }
 c.Diamond(x(h.Position()),y(h.Position()),4,5,red);
 c.Diamond(x(player),y(player),3,4,green);
 c.FitText(1139,246,113,h.LastPulse()?"Last wave":"Armour",14,muted);
 const float span=108.f/h.Plates();
 for(int j=0;j<h.Plates();++j) {
   const float x0=1140+span*j;
   c.Frame({x0,266,span-5,12},dark,border);
   if(j>=h.Cracks())c.RectFill({x0+3,269,span-11,6},brass);
   else c.Line(x0+9,276,x0+span-13,267,2,red);
 }
 const bool timing=h.Pulse() && !h.Passed();
 c.FitText(1139,290,112,H::Distance(player,H::centre)>7?"Turn back!":timing?"Wave arrives":"Next move",13,ink);
 c.FitText(1139,310,110,Tenths(timing?eta:h.Remaining())+" s",16,cue);
 c.Wrap(1029,348,222,help,14,ink,3);
}
template<class Button>
void DrawTrialResults(Canvas& c,const rpg::GateDrill& round,HudLayout& layout,const Button& button) {
 const auto& pair=round.pair;
 const auto& trial=round.bell;
 const auto& a=pair.runs[0];
 const auto& b=pair.runs[1];
 const Rect panel{351,100,578,472};
 c.Frame(panel,dark,border);
 layout.regions.push_back({panel,{},false});
 c.Banner({395,85,490,41},rpg::IronBell::Name(trial.tier),19);
 const char* outcome=round.phase==rpg::GateDrill::Phase::Victory?"Victory":
    round.phase==rpg::GateDrill::Phase::Defeat?"Defeat":round.phase==rpg::GateDrill::Phase::Boundary?"Left the ring":"Time elapsed";
 c.FitText(372,142,176,std::string(pair.side?"B    /    ":"A    /    ")+localization::Translate(outcome),17,trialTint[pair.side]);
 c.FitText(372,167,176,"Stage time, seconds",13,muted);
 for(int i=0;i<2;++i) {
   const auto kit=pair.kits[i];
   const float x=550+181.f*i;
   const auto tint=trialTint[i];
   c.Gradient({x,129,177,62},{.18f*tint.x,.15f*tint.y,.15f*tint.z,1},dark);
   c.Center(x+4,139,169,std::string(i?"B   ":"A   ")+localization::Translate(TrialTemper(kit.temper)),16,tint);
   c.Center(x+4,164,169,rpg::RuneState::Name(kit.rune),14,ink);
 }
 const char* choirStages[]={"The two cantors","Crystals","Choirmaster Kair"};
 for(int j=0;j<3;++j) {
   const float y=193.f+j*29;
   c.FitText(373,y+2,169,trial.Choir()?choirStages[j]:rpg::IronBell::Wave(j+1),14,ink);
   const int longest=std::max(a.StageTime(j),b.StageTime(j));
   for(int i=0;i<2;++i) {
     const float x=555+181.f*i;
     const auto& run=pair.runs[i];
     c.RectFill({x,y+18,165,3},border);
     if(run.StageTime(j)>0)c.RectFill({x,y+18,165.f*run.StageTime(j)/longest,3},trialTint[i]);
     c.Center(x,y-1,165,run.splits[j]?TrialClock(run.StageTime(j)):"-",14,run.splits[j]?ink:muted);
   }
 }
 c.Gradient({367,281,546,30},{.19f,.15f,.08f,1},{.085f,.062f,.038f,1});
 c.FitText(374,286,165,"Finish",16,gold);
 for(int i=0;i<2;++i) {
   const auto& run=pair.runs[i];
   const auto finish=TrialClock(run.Hundredths(run.elapsed))+"s";
   c.Center(553+181.f*i,286,170,!run.elapsed?"-":run.Complete()?finish:
     localization::Translate("Stopped")+"  "+finish,16,trialTint[i]);
 }
 using Run=rpg::TrialPair::Result;
 const auto row=[&](int n,const char* title,auto value) {
   const float y=316.f+n*20;
   if(n%2)c.RectFill({367,y-1,546,20},{.13f,.10f,.063f,.66f});
   c.FitText(374,y,208,title,14,muted);
   for(int i=0;i<2;++i) {
     const auto& run=pair.runs[i];
     c.Center(570+181.f*i,y,136,run.elapsed?value(run):"-",14,ink);
   }
 };
 row(0,"Damage dealt",[](const Run& r){return Number(r.damage);});
 row(1,"Health lost",[](const Run& r){return Number(r.taken);});
 row(2,"Prevented by armour",[](const Run& r){return Number(r.armour);});
 row(3,"All shields / rune share",[](const Run& r){return Number(r.absorbed)+"  /  "+Number(r.runeBlocked);});
 row(4,"Rune damage / healing",[](const Run& r){return Number(r.runeDamage)+"  /  "+Number(r.restored);});
 row(5,"Mistakes / shield hits",[](const Run& r){return std::to_string(r.errors)+"  /  "+std::to_string(r.wardHits);});
 row(6,"Potions",[](const Run& r){return std::to_string(r.potions);});
 if(trial.Choir())row(7,"Duet",[](const Run& r){return r.duet?"Yes":"No";});
 const bool both=a.Complete() && b.Complete();
 const int difference=Run::Hundredths(a.elapsed)-Run::Hundredths(b.elapsed);
 const auto summary=both?(difference?localization::Translate(difference>0?"B is faster by":"A is faster by")+"   "+
   TrialClock(std::abs(difference))+"s":localization::Translate("Matching finish times")):
   localization::Translate("Only completed stages have a time.");
 c.Center(370,481,540,summary,15,gold);
 c.FitText(373,523,274,"F7   Retry     /     F6   Return",14,ink);
 button({650,510,254,42},pair.side?"Enter   Run A again":"Enter   Switch to B",Action::SwapKit);
}
#include "game/TrialReviewView.h"
#include "game/CadenceView.h"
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
Point MapPoint(Rect a,rpg::Vec2 p) { const float depth=rpg::WorldMap::atlasDepth,span=depth*a.w/a.h;
 return {a.x+(p.x+span*.5f)/span*a.w,a.y+(.5f-p.z/depth)*a.h}; }
// The offshore station sits right under the rim of the province survey.
// A harbour plan keeps the whole walkable platform and both approaches in sight.
const char* ReefOrders(const rpg::SaltCutters& a) {
 using P=rpg::SaltCutters::Stage;
 if(a.Offer())return a.ambush?
   "The runners trust the false light. Meet the pilot at the wheel and rig a boom across the reef.":
   "The fishing boats are clear. Start the pursuit at the north wheel before the runners scatter.";
 if(a.stage==P::Rig)return a.rig?"One end fast. Cross to the other gun.":"The false light bought us time. Fasten the boom at both guns.";
 if(a.stage==P::Ready)return "Signal the pilot from the north wheel. Captured boats stay in tow.";
 if(a.Running() && a.Flagship())return a.foremast?"Foremast down! Reload and lead the second mast.":
   "Korda flies two sails. Cut the foremast, then fire again at the mainmast.";
 if(a.Running())return a.Snare()?"Here they come. The boom will catch the first boat.":
   "Follow the gold lantern. The white notch predicts the mast at impact. Press E inside the green band.";
 if(a.stage==P::Board)return "Korda is coming ashore. Ring the boarding bell.";
 if(a.Fighting())return a.Shield()?"Jump the chain twice to tear off Korda's armour.":"Jump to stun Korda. Attack while the crew holds him.";
 if(a.stage==P::Report)return "Korda has fallen. Meet the pilot at the chart table.";
 return "The pilots have the channel back. The last hold carried a sealed tide ledger.";
}

void ReefSight(Canvas& c,const rpg::SaltCutters& a) {
 using R=rpg::SaltCutters;
 constexpr Color jade{.38f,.97f,.73f,1},steel{.18f,.23f,.27f,1};
 c.Frame({456,510,368,51},{.026f,.044f,.057f,.94f},border);
 c.RectFill({473,541,334,8},steel);
 if(a.Running()) {
   const bool green=a.CanFire() && a.Aligned() && a.here;
   const auto title=a.settle?"Cutter secured":a.Snare()?"Boom under tension":!a.here?
     (a.Side()?"Move to the east gun":"Move to the west gun"):a.ball?"Chain shot away!":a.cooldown?"Reloading":
     green?"E   FIRE CHAIN SHOT":"Lead the mast";
   c.Center(460,514,360,title,15,green?jade:gold);
   if(a.Snare() || a.settle) {
     c.RectFill({473,541,334*std::clamp(a.clock/a.Window(),0.f,1.f),8},jade);
   } else {
     const float k=166/(15.f+(a.Flagship()?R::spacing:0.f));
     c.RectFill({640-k*a.AimWidth(),541,2*k*a.AimWidth(),8},green?jade:Color{.16f,.51f,.37f,1});
     for(int i=-5;i<=5;++i)c.Line(640+i*k*3,541,640+i*k*3,545,1,muted);
     float lead=640+k*a.Lead();
     c.RectFill({lead-2,537,4,16},ink);
   }
 } else {
   const float eta=a.eta<0?a.eta+a.Period():a.eta;
   const bool resolved=a.crossing!=R::Crossing::Waiting;
   c.Center(460,514,360,resolved?(a.crossing==R::Crossing::Cleared?"Korda caught":"Chain hit"):
     a.JumpNow()?"SPACE   JUMP THE CHAIN":"Incoming chain",15,a.JumpNow()?jade:gold);
   if(!resolved) {
     c.RectFill({473,541,334*std::clamp(1-eta/4.f,0.f,1.f),8},a.JumpNow()?jade:gold);
     c.Line(763,537,763,553,2,ink);
   }
 }
}

void StationPlan(Canvas& c,const HudSnapshot& sim,Rect a,bool waypoint,rpg::Vec2 pin,const NavigationRoute& route) {
 using L=rpg::Lighthouse;
 const auto& job=sim.Watch().light;
 const auto centre=rpg::WorldMap::station;
 const float x=a.x+a.w*.5f,y=a.y+a.h*.5f,k=a.w/55.f;
 const auto pos=[&](rpg::Vec2 p){return Point{x+(p.x-centre.x)*k,y-(p.z-centre.z)*k};};
 constexpr Color aqua{.35f,.86f,1,1},brass{.82f,.61f,.28f,1},umber{.16f,.119f,.08f,1},sea{.12f,.22f,.241f,1},paper{.67f,.52f,.31f,1};
 c.Oval(x,y,a.w*.5f,a.h*.5f,sea);
 for(int i=0;i<10;++i) {
   for(float sign:{-1.f,1.f}) {
     float z=y+(i-4.5f)*10.f;
     float len=std::sqrt(a.w*a.w*.25f-(z-y)*(z-y))-53;
     c.Line(x+sign*51,z,x+sign*(51+len*.91f),z,1,{.31f,.454f,.43f,.61f});
   }
 }
 const float w=rpg::WorldMap::extent.x*k,h=rpg::WorldMap::extent.z*k;
 c.Frame({x-w-2,y-h-2,2*w+4,2*h+4},umber,brass);
 c.Gradient({x-w,y-h,2*w,2*h},paper,{.43f,.34f,.21f,1});
 for(int i=1;i<8;++i){
   c.Line(x-w,y-h+i*h*.25f,x+w,y-h+i*h*.25f,.75f,{.27f,.2f,.14f,.44f});
   c.Line(x-w+i*w*.25f,y-h,x-w+i*w*.25f,y+h,.75f,{.27f,.2f,.14f,.44f});
 }
 const auto tower=pos(L::tower),store=pos({40,151}),arena=pos(L::centre);
 c.Oval(tower.x,tower.y,9,9,umber);
 c.Ring(tower.x,tower.y,6,brass,1.6f);
 c.Frame({store.x-6,store.y-5,12,10},umber,brass);
 c.Ring(arena.x,arena.y,L::radius*k,umber,1.2f);
 auto mark=[&](rpg::Vec2 q,Color tint,float size){
   auto p=pos(q);
   c.Oval(p.x,p.y,size+1,size+1,umber);
   c.Oval(p.x,p.y,size,size,tint);
 };
 const auto& reef=sim.Watch().cutters;
 if(job.Paid() && !reef.Paid()) {
   for(auto gun:rpg::SaltCutters::guns)mark(gun,brass,2.8f);
   if(reef.Running())mark(reef.Hull(),{1,.34f,.14f,1},3);
   if(reef.Fighting()) {
     const auto cable=pos({51,reef.Line()});
     c.Line(x-w,cable.y,x+w,cable.y,1.5f,reef.JumpNow()?aqua:gold);
   } else if(!waypoint && (reef.Offer() || reef.Busy() || sim.Watch().tracking)) {
     const auto p=pos(reef.goal);c.Ring(p.x,p.y,5.6f,gold,1.7f);
   }
 }
 if(job.Guiding()) {
   float bx=x+std::tan(job.Beam())*48;
   c.Line(tower.x,tower.y,bx,y-52,1.75f,job.Aligned()?aqua:gold);
 }
 for(auto contact:L::crew)mark(contact,brass,2.25f);
 mark(L::wheel,gold,2.6f);
 if(job.stage>=L::Stage::Papers)mark(L::table,aqua,2.7f);
 if(job.Fighting()) {
   for(const auto& e:sim.Combatants())if(e.id==L::clerk)mark(e.position,{.94f,.215f,.12f,1},3.3f);
   const auto safe=pos(job.Safe());
   c.Ring(safe.x,safe.y,L::rune*k,gold,2);
 } else if(route.Status()==NavigationRoute::State::Travelling) {
   auto previous=pos(sim.Player());
   for(const auto point:route.Points()){
     const auto next=pos(point);
     c.Line(previous.x,previous.y,next.x,next.y,1.1f,waypoint?aqua:gold);
     previous=next;
   }
 }
 if(waypoint && sim.CanStand(pin) && rpg::WorldMap::Offshore(pin))mark(pin,aqua,3.2f);
 else if(job.Active() && sim.Watch().tracking && !job.Fighting()){
   const auto p=pos(job.goal);
   c.Ring(p.x,p.y,5.3f,gold,1.65f);
 }
 const auto me=pos(sim.Player());
 const float angle=sim.Facing();
 auto arrow=[&](float i,float j){return Point{me.x+std::cos(angle)*i-std::sin(angle)*j,me.y+std::sin(angle)*i+std::cos(angle)*j};};
 c.Oval(me.x,me.y,6,6,umber);
 c.Triangle(arrow(0,-6),arrow(-3.5f,4),arrow(3.5f,4),{.72f,.93f,1,1});
}
void Atlas(Canvas& c,const HudSnapshot& sim,Rect a,bool compact,bool waypoint,rpg::Vec2 pin,const NavigationRoute& route) {
 if(compact && rpg::WorldMap::Offshore(sim.Player())) {
   StationPlan(c,sim,a,waypoint,pin,route);return;
 }
 if (compact) {
  const auto p=c.P(a.x,a.y);
  c.r.DrawRoundMapArtwork(p.x,p.y,a.w*c.layout.scale/c.r.Width(),a.h*c.layout.scale/c.r.Height());
 } else {
 c.RectFill(a,{.88f,.80f,.63f,1});
 const float width=a.h*rpg::WorldMap::surveyWidth/rpg::WorldMap::atlasDepth;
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
  // Order the two margins north to south. Leaders end on real survey
  // coordinates, beneath all live markers. No text occupies the playable strip.
  const float margin=(a.w-a.h*rpg::WorldMap::surveyWidth/rpg::WorldMap::atlasDepth)*.5f;
  const auto note=[&](const char* name,rpg::Vec2 location,bool east,float row) {
   const auto p=MapPoint(a,location);
   const float edge=a.x+(east?a.w-margin:margin),w=margin-24;
   const float left=east?edge+11:a.x+13,mid=left+w*.5f,y=a.y+row;
   const auto lines=c.Lines(w,name,13);
   const Color rule{.36f,.25f,.12f,.69f};
   const float base=y+lines.size()*8+4;
   c.Line(mid-28,base,mid+28,base,.8f,rule);
   c.Diamond(mid,base,3,2,mapInk);
   c.Line(mid+(east?-28:28),base,edge,base,.8f,rule);
   c.Line(edge,base,p.x,p.y,.85f,rule);
   c.Ring(p.x,p.y,2.8f,mapInk,1);
   for(size_t j=0;j<lines.size();++j)
    c.Center(left,y-lines.size()*8+j*16,w,lines[j],13,mapInk,true);
  };
  note("THE ASHEN PASS",{0,77},false,55);
  note("THE SIGNAL HILLS",{-45,60},false,129);
  note("Astral dock",{(rpg::WorldMap::dockMin.x+rpg::WorldMap::dockMax.x)*.5f,
    (rpg::WorldMap::dockMin.z+rpg::WorldMap::dockMax.z)*.5f},false,216);
  note("DAWNWATCH VILLAGE",{0,-23},false,300);
  note("THE MISTWARD RIDGE",{-78,-113},false,383);
  note("THE EASTERN OBSERVATORY",{42,66},true,142);
  note("Training\ngrounds",rpg::WorldMap::trainingPost,true,208);
  note("THE WEATHERED HEATH",{12,-58},true,278);
  note("THE IRON COURT",{80,-122},true,350);
  note("THE BROKEN CARAVAN ROAD",{-30,-122},true,425);
  const float x=a.x+21,y=a.y+a.h-34,span=50*a.h/rpg::WorldMap::atlasDepth;
  c.Line(x,y,x+span,y,1,mapInk);
  for (float t : {0.f,.5f,1.f}) c.Line(x+span*t,y-3,x+span*t,y+3,.8f,mapInk);
  lettering(x,y+5,"0",11); lettering(x+span-14,y+5,"50 m",11);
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
 for(const auto& npc:rpg::WorldMap::residents)
  marker(npc.position,{.85f,.67f,.27f,1},compact?3.f:4.f);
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
     if(job.cargo.Done()) {
       const auto& v=sim.Watch().vigil;
       const auto& d=sim.Watch().wagon;
       if(d.Supplies())marker(rpg::DawnTrail::shelter,aqua,size+1);
       const auto& chime=sim.Watch().fever;
       const auto& quay=sim.Watch().quay;
       const auto& sluice=sim.Watch().mill;
       const auto& customs=sim.Watch().toll;
       const auto& ship=sim.Watch().harbour;
       const auto& light=sim.Watch().light;
       const auto& reef=sim.Watch().cutters;
       if(reef.Paid() && !sim.Watch().inquest.Paid()) {
         const auto& inquiry=sim.Watch().inquest;
         using T=rpg::TideLedger;
         if(inquiry.stage==T::Stage::Identify) {
           for(unsigned n=0;n<4;++n)if(!(inquiry.ruledOut&(1u<<n)))marker(T::stalls[n],gold,size);
         } else if(inquiry.stage==T::Stage::Verdict) {
           marker(T::verdict[0],gold,size);marker(T::verdict[1],aqua,size);
         } else marker(inquiry.goal,gold,size+1);
       }
       if(reef.Active())marker(reef.goal,gold,size+1);
       if(light.Active())marker(light.goal,gold,size+1);
       if(ship.Active()) {
         using H=rpg::Anchorage;
         if(ship.Fighting()) {
           for(int i=0;i<2;++i)if(!(ship.broken&(1<<i)))marker(H::anchors[i],gold,size);
         } else if(ship.stage==H::Stage::Holds || ship.Timed())for(auto p:H::doors)marker(p,aqua,size);
         marker(ship.goal,gold,size+1);
       }
       if(customs.Active()) {
         if(customs.Racing())for(unsigned b=0;b<2;++b)marker(rpg::Tollhouse::brakes[b],b<customs.catches?aqua:gold,size);
         marker(customs.goal,customs.Fighting()?aqua:gold,size+1);
       }
       if(sluice.Active()) {
         if(sluice.Search())for(auto p:rpg::SaltMill::bays)marker(p,gold,size);
         else if(sluice.Fighting())for(unsigned i=0;i<3;++i)
           marker(rpg::SaltMill::valves[i],i==sluice.Pad()?gold:aqua,size+(i==sluice.Pad()?2:0));
         else marker(sluice.goal,aqua,size+1);
       }
       if(quay.Active()) {
         if(quay.Crossing())for(unsigned i=0;i<3;++i)
           marker(rpg::DrownedQuay::stakes[i],i<quay.links?aqua:gold,size);
         if(quay.Fighting())marker({quay.Gap(),quay.Front()},aqua,size+1);
         marker(quay.goal,quay.Fighting()?gold:aqua,size+1);
       }
       if(chime.Active()) {
         if(chime.Tether())for(int i=0;i<3;++i) {
           if(!chime.Broken(i))marker(rpg::FeverWard::bell[i],i==chime.aligned?aqua:gold,size);
         }
         if(chime.locked)marker(chime.aim,{1,.21f,.1f,1},size+1);
         else marker(chime.goal,aqua,size+1);
       }
       if(d.Active()) {
         if(d.Escort()) {
           marker(d.Driver(),{1,.92f,.55f,1},size+1);
           if(d.Choosing())for(int i=0;i<2;++i)
             marker(rpg::DawnTrail::Pad(d.leg,i),d.NeedBrake(d.leg,i)?Color{1,.32f,.12f,1}:aqua,size);
           else marker(d.goal,aqua,size);
         } else if(d.Searching() && d.mirrors) {
           for(int i=0;i<2;++i)if(!(d.reads&(1u<<i)))marker(rpg::LastVigil::post[i],aqua,size+1);
         } else marker(d.goal,{1,.81f,.25f,1},size+1);
       } else if(v.Report())marker(v.goal,{1,.81f,.25f,1},size+1);
       else if(!v.Paid()) {
         if(!v.InField())marker(rpg::LastVigil::hearth,{1,.81f,.25f,1},size);
         for(int i=0;i<2;++i)
           marker(rpg::LastVigil::post[i],v.Lane()==i?(v.armed?aqua:Color{1,.24f,.08f,1}):
             v.light[i]?Color{1,.78f,.36f,1}:muted,size+(v.Lane()==i?2.f:0.f));
       }
     }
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
 if(!sim.Gate().Active() && !sim.ReplayActive()) {
   const auto& l=sim.Watch().lanterns;
   if(l.Active() || l.Offered())marker(l.Position(),l.Down()?Color{1,.24f,.09f,1}:Color{.18f,1,.86f,1},compact?3.5f:6.f);
   if(l.Incoming())marker(l.Guide(),{1,.73f,.13f,1},compact?3.f:6.f);
   if(!compact)for(unsigned i=0;i<3;++i)if(l.Lit(i))marker(l.posts[i],{1,.72f,.26f,1},3.5f);
   const auto& b=sim.Watch().bread;
   if(l.Paid() && !b.Delivered()) {
     marker(b.Cart(),{1,.66f,.15f,1},compact?3.f:6.f);
     if(b.Dropped() || b.Flying())marker(b.Landing(),{.27f,1,.74f,1},compact?4.f:7.f);
   }
   if(b.Delivered())marker(b.Oven(),{1,.52f,.14f,1},compact?3.5f:6.f);
   if(b.Delivered())for(int i=0;i<rpg::TrailCamp::count;++i) {
     const auto p=rpg::TrailCamp::sites[i].point;
     const bool lit=sim.Watch().camp.home==i;
     if(!compact || lit || rpg::LanternRun::Distance(p,sim.Player())<16)
       marker(p,lit?Color{1,.66f,.1f,1}:Color{.28f,.81f,.75f,1},compact?4.f:lit?7.f:5.f);
   }
 }
 if(!compact || rpg::TuskHunt::Distance(sim.Player(),rpg::TuskHunt::centre)<19.f)
   marker(rpg::TuskHunt::horn,sim.Watch().hunt.Paid()?Color{.3f,.77f,1,1}:Color{1,.37f,.13f,1},compact?4.f:6.f);
 if(sim.Watch().Posted()) {
   if(sim.Watch().CanRing())marker(rpg::GateWatch::bell,{1,.45f,.2f,1},compact?3.f:6.f);
   marker(rpg::GateWatch::ledger,{.64f,.94f,.65f,1},compact?3.f:5.f);
 }
 if (sim.Watch().tracking || sim.TrackedHunt()>=0 || sim.AnchorState()!=rpg::AnchorQuest::Complete || sim.FrontierCompleted()<rpg::frontierQuestCount) {
  const auto p=MapPoint(a,sim.ObjectivePosition());
  c.Ring(p.x,p.y,compact?5.f:15.f,mapInk,compact?2.5f:5.f);
  c.Ring(p.x,p.y,compact?5.f:15.f,{1,.85f,.30f,1},compact?1.f:2.5f);
 }
 if (waypoint) {
  const auto p=MapPoint(a,pin);
  const float pole=compact?12.f:p.y<a.y+27?-25.f:25.f;
  c.Line(p.x,p.y,p.x,p.y-pole,2,{.12f,.23f,.43f,1});
  c.Triangle({p.x,p.y-pole},{p.x+9,p.y-pole*.75f},{p.x,p.y-pole*.42f},{.14f,.44f,.81f,1});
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
 layoutResult.school=s.Class();layoutResult.level=s.Level();
 layoutResult.state=StateKey(); layoutResult.width=float(renderer.Width()); layoutResult.height=float(renderer.Height());
 const auto button=[&](Rect rect,const std::string& label,Action action,int value=0,bool enabled=true) {
  const bool hover=rect.Contains(drawMouseX,drawMouseY);
  c.Button(rect,enabled,false);
  if(hover && enabled) c.RectFill({rect.x+3,rect.y+3,rect.w-6,rect.h-6},
    {.85f,.63f,.27f,(pointerHeld_?.24f:.12f)*std::min(1.f,hoverTime_*8+.15f)});
  const float press=hover && enabled && pointerHeld_?1.f:0.f;
  c.Center(rect.x,rect.y+(rect.h-15)*.5f-2+press,rect.w,label,15,enabled?ink:Color{.52f,.50f,.45f,1});
  layoutResult.regions.push_back({rect,{action,value},enabled});
 };
 if(review.practice.Active() && review.practice.phase!=TrialReview::Practice::Phase::Live && review.Current()) {
   reviewview::PracticeCard(c,review,button);
   return finish();
 }
 if(panel==Panel::Review && review.Current() && s.Gate().Finished()) {
   reviewview::Draw(c,review,s.Gate().pair,layoutResult,button,drawMouseX,drawMouseY);
   return finish();
 }
 // Isolated previews may have no Engine loading phase.
 if (!PrepareMapArtwork(renderer,s.Map()))return false;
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
 const auto ratedColor=[&](Item item) {
   return item==Item::None || item==Item::Potion?ink:GradeColor(s.ItemDefinition(item).quality);
 };
 const auto ratedLabel=[&](const rpg::ItemInfo& info) {
   const auto finish=s.Items().Tempering(info.id);
   const auto label=ItemTypeLabel(info);
   if(!finish.steps)return label;
   return localization::Translate(label)+"   /   "+localization::Translate(rpg::TemperName(finish.temper))+" +"+std::to_string(finish.steps);
 };
 const auto& trophies=s.Trophies();
 int waiting=0,firstReward=-1,obtained=0;
 for(int i=0;i<rpg::trophyCount;++i) {
   if(!trophies[i].Earned())continue;
   const auto item=rpg::TrophyItem(i);
   if(s.Items().Count(item) || s.BuybackCount(item))++obtained;
   else {++waiting;firstReward=i;}
 }
 const bool editingSpells=EditingSpells();
 const auto drawMetrics=[&] {
  const auto& timing=renderer.WorldTiming();
  const auto ms=[](double value){return Number(float(std::round(value*10)*.1));};
  const auto label=[](const char* value){return localization::Translate(value);};
  const auto unit=label(" ms");
  const float x=editingSpells?712.f:24.f;
  const auto& gpu=timing.HitchGpu();
  const auto line=[&](float y,const std::string& text,float size,Color color) {
    c.FitText(x+14,y,345,text,size,color,true);
  };
  c.Frame({x,112,374,timing.Hitches()?(gpu.detailed?270.f:244.f):146.f});
  line(122,ms(timing.Fps())+" "+label("FPS")+"     "+label("Peak frame")+" "+ms(timing.Peak())+unit,16,gold);
  line(149,label("Draw calls")+" "+std::to_string(renderer.LastDrawCalls())+"   GPU "+ms(renderer.GpuMilliseconds())+unit,13,ink);
  line(169,label("Geometry")+" "+std::to_string(renderer.MeshBytes()/1024)+label(" KiB   F2 HUD   F3"),13,muted);
  const auto& detail=renderer.LastBodyLodCounts();
  line(189,label("Bodies near / mid / far")+"   "+std::to_string(detail[0])+" / "+std::to_string(detail[1])+" / "+std::to_string(detail[2]),13,muted);
  const auto& parts=renderer.LastAttachmentLodCounts();
  line(209,label("Parts simplified / omitted")+"   "+std::to_string(parts[0])+" / "+std::to_string(parts[1]),13,muted);
  line(229,label("Slow frames")+" (50"+unit+"+)   "+std::to_string(timing.Hitches()),14,ink);
  if(timing.Hitches()) {
    const auto& h=timing.LastHitch();
    line(253,label("Last slow frame")+"   "+ms(h.interval)+unit+"   ("+ms(h.x)+", "+ms(h.z)+")",15,gold);
    line(278,label("Update / sound / draw")+"   "+ms(h.update)+" / "+ms(h.audio)+" / "+ms(h.draw)+unit,14,ink);
    line(302,label("Present / GPU wait")+"   "+ms(h.present)+" / "+ms(h.capacity)+unit,14,ink);
    line(326,(h.capacityFrame?label("GPU in blocked slot"):label("GPU on this frame"))+"   "+(gpu.frame?ms(gpu.milliseconds)+unit:"..."),14,gold);
    if(gpu.detailed) {
      const auto& pass=gpu.passes;
      line(350,label("Shadows / opaque / sky / effects and HUD")+"   "+ms(pass[1]+pass[2])+" / "+ms(pass[3])+" / "+ms(pass[4])+" / "+ms(pass[5])+unit,13,ink);
    }
  }
 };
 if(editingSpells) {
   const auto window=buildlayout::BookWindow;
   plates.Reserve(window.x,window.y-9,window.w,window.h+9);
 }
 const bool drill=combatLayout && practice_.Visible(s) && !ReadWorldInteraction(s).Active() && worldInteraction_.Opacity()<=0;
 const int drillSlot=drill?PracticeSlot(s.Class()):-1;
 if(drill) {
   const auto panelArea=castTransform.Map(Rect{470,488,340,44});
   plates.Reserve(panelArea.x,panelArea.y,panelArea.w,panelArea.h);
 }
 const auto interactionPrompt=s.InteractionPrompt();
 const bool showInteractionPrompt=panel==Panel::None && !s.Watch().cutters.Busy() && !s.Watch().night.Active() && s.Health()>0 && !interactionPrompt.empty() &&
   (!nearbyCombat || s.Watch().wagon.atNet || s.Watch().defence.CanFire() || s.Watch().vigil.CanCounter() || s.Watch().vigil.CanRepair()) &&
   !s.Attacking() && !s.CastingRecovery();
 const auto quests=ReadQuestTracking(s);
 const bool showTracker=panel!=Panel::Build && (!inventoryOpen || panel!=Panel::None) &&
   !(panel==Panel::Dispatch && s.Watch().bread.Delivered());
 const float questTextHeight=std::min(120.f,float(c.Lines(231,s.Objective(),13).size())*17);
 unsigned otherQuests=0;for(unsigned i=0;i<quests.count;++i)otherQuests+=!quests.entries[i].selected;
 const auto& northern=s.Watch().north;
 const auto& lamps=s.Watch().lanterns;
 const auto& grain=s.Watch().bread;
 using Camp=rpg::TrailCamp;
 const auto& camp=s.Watch().camp;
 using Hunt=rpg::TuskHunt;
 const auto& tusker=s.Watch().hunt;
 const auto& snare=s.Watch().rescue;
 const bool showTusker=combatLayout && s.Health()>0 && !s.Gate().Active() && !s.ReplayActive() &&
   (tusker.Active() || Hunt::NearHorn(s.Player()) || (tusker.Won() && Hunt::InField(s.Player())));
 const int nearCamp=grain.Delivered()?Camp::Nearby(s.Player()):-1;
 const bool showBread=combatLayout && lamps.Paid() && s.Health()>0 && !s.Watch().defence.Assault() &&
   (grain.Delivered()?(grain.ByHeat(s.Player()) || nearCamp>=0):rpg::LanternRun::Distance(grain.Cart(),s.Player())<(grain.Started()?19.f:6.f));
 const bool showLamps=combatLayout && s.Health()>0 && lamps.Active() &&
   rpg::LanternRun::Distance(lamps.Position(),s.Player())<19 && !s.Watch().defence.Assault();
 const auto& convoy=s.Watch().convoy;
 const auto& night=s.Watch().night;
 const auto& raid=s.Watch().raid;
 const auto& defence=s.Watch().defence;
 const auto& after=s.Watch().after;
 const auto& vigil=s.Watch().vigil;
 const auto& wagon=s.Watch().wagon;
 const auto& fever=s.Watch().fever;
 const auto& quay=s.Watch().quay;
 const auto& mill=s.Watch().mill;
 const auto& toll=s.Watch().toll;
 const auto& harbour=s.Watch().harbour;
 const auto& lamp=s.Watch().light;
 const auto& cutters=s.Watch().cutters;
 const auto& ledger=s.Watch().inquest;
 const auto fieldMedicine=mill.doses+ledger.doses;
 const bool showLedger=cutters.Paid() && !ledger.Paid() && combatLayout && s.Health()>0 &&
   (ledger.Fighting() || s.Watch().tracking || (ledger.Offer() && (ledger.nearby || lamp.nearby || s.Watch().atVillage)));
 const bool showCutters=lamp.Paid() && !cutters.Paid() && combatLayout && s.Health()>0 &&
   (cutters.Busy() || s.Watch().tracking || (cutters.Offer() && cutters.nearby));
 // The island has no walking connection. Keep the HUD and atlas in sync
 // when the first mainland objective takes over after the final signal.
 const char* routeHint="No walkable route";
 if(navigation_.Status()==NavigationRoute::State::Unreachable && harbour.Paid() && !lamp.Busy() && !cutters.Busy()) {
   const bool toIsland=rpg::WorldMap::Offshore(navigation_.Destination());
   if(lamp.nearby && !toIsland)routeHint="F8   Return to Dawnwatch";
   else if(!lamp.nearby && toIsland && (harbour.nearby || toll.nearby || mill.atLea || s.Watch().atVillage || s.Watch().convoy.atCart))
     routeHint="F8   BOAT TO THE LIGHTHOUSE";
 }
 const bool showLight=harbour.Paid() && !lamp.Paid() && combatLayout && s.Health()>0 &&
   (lamp.Busy() || s.Watch().tracking || (lamp.Offer() && (harbour.nearby || toll.nearby || mill.atLea || s.Watch().atVillage || s.Watch().convoy.atCart)));
 const bool showShip=toll.Paid() && !harbour.Paid() && combatLayout && s.Health()>0 &&
   (harbour.Busy() || s.Watch().tracking || (harbour.Offer() && (toll.nearby || mill.atLea || s.Watch().atVillage || s.Watch().convoy.atCart)));
 const bool showToll=mill.Paid() && !toll.Paid() && combatLayout && s.Health()>0 &&
   (toll.Busy() || s.Watch().tracking || (toll.Offer() && (mill.atLea || s.Watch().atVillage || s.Watch().convoy.atCart)));
 const bool showMill=quay.Paid() && !mill.Paid() && combatLayout && s.Health()>0 &&
   (mill.Fighting() || s.Watch().tracking || (mill.Offer() && (mill.atLea || s.Watch().atVillage || s.Watch().convoy.atCart)));
 const bool showQuay=fever.Paid() && !quay.Paid() && combatLayout && s.Health()>0 &&
   (quay.Fighting() || s.Watch().tracking || (quay.Offer() && (quay.atLea || s.Watch().atVillage || s.Watch().convoy.atCart)));
 const bool showFever=wagon.Paid() && !fever.Paid() && combatLayout && s.Health()>0 &&
   (fever.Fighting() || s.Watch().tracking || (fever.Offer() && s.Watch().atVillage) || fever.atCot || fever.atDriver);
 const bool showWagon=vigil.Paid() && !wagon.Paid() && combatLayout && s.Health()>0 &&
   (wagon.Busy() || s.Watch().tracking || (wagon.Offer() && s.Watch().atVillage) || wagon.atGoal);
 const bool showVigil=after.cargo.Done() && !vigil.Paid() && combatLayout && s.Health()>0 &&
   (vigil.InField() || s.Watch().tracking || vigil.atHearth || s.Watch().atVillage);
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
 const Rect tracker{1016,194,250,(showTusker || showBread || showLamps || showLedger || showCutters || showLight || showShip || showToll || showMill || showQuay || showFever || showWagon || showVigil || showAfter || showDefence || showRaid || showNight || showConvoy || showNorth)?222.f:showWatchReceipt?150.f:(s.Gate().Active() || (combatLayout && s.Watch().Posted() && (s.Watch().tracking || s.Watch().atPass)))?222.f:72+questTextHeight+44*otherQuests+(s.SupplyChannelSite()>=0?22.f:0.f)};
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
 const bool bellFight=s.Gate().bell.Active();
 const bool showRehearsal=(s.ReplayActive() || s.ReplayReportTime()>0) && panel==Panel::None && !characterOpen;
 const auto anchors=editingSpells?CombatHudLayout{{16,562},{738,23}}:
   characterOpen?CombatHudLayout{{464,23},{726,23}}:
   showRehearsal?CombatHudLayout{{18,184},{18,334}}:CombatHudAnchors(!combatLayout);
 if(showRehearsal)plates.Reserve(20,24,360,148);
 if(characterOpen){
   const auto sheet=WindowBounds(Panel::Character);
   plates.Reserve(sheet.x,sheet.y,sheet.w,sheet.h);
 }
 plates.Reserve(anchors.player.x-9,anchors.player.y,252,combatLayout && s.Engraving().kind!=rpg::Rune::None?133.f:108.f);
 if(s.TargetActor() || s.FriendlyTarget()>=0)
   plates.Reserve(anchors.target.x,anchors.target.y,257,s.TargetActor()?142.f:70.f);
 const auto mapBounds=mapTransform.Map(Rect{1090,3,176,178});
 plates.Reserve(mapBounds.x,mapBounds.y,mapBounds.w,mapBounds.h);
 const bool dispatchButton=combatLayout && s.Health()>0 && !s.ReplayActive() && !s.Sparring() &&
   (!northern.paid || s.Watch().atPass || s.Watch().atVillage);
 if(showTracker)plates.Reserve(tracker.x,tracker.y,tracker.w,tracker.h+(dispatchButton?48.f:0.f));
 if(showTusker && (tusker.Active() || snare.Active()))plates.Reserve(453,91,374,52);
 if(showLamps && lamps.Incoming())plates.Reserve(452,78,376,78);
 if(showBread && grain.Flying())plates.Reserve(452,12,376,78);
 if(showBread && camp.Baking())plates.Reserve(420,12,440,116);
 if(inventoryOpen){
   const auto bag=WindowBounds(Panel::Inventory);
   plates.Reserve(bag.x,bag.y,bag.w,bag.h);
 }
 const auto dockBounds=actionTransform.Map(Rect{328,592,624,118});
 plates.Reserve(dockBounds.x,dockBounds.y,dockBounds.w,dockBounds.h);
 const bool upperPrompt=wagon.Active() || wagon.atDispensary || fever.Active() || quay.Active() ||
   mill.Active() || toll.Active() || harbour.Active() || lamp.Active();
 const bool castBusy=ReadPlayerCast(s).ability>=0 || castReceipt_.Opacity()>0 || releaseMeter_.Opacity()>0 ||
   ReadWorldInteraction(s).Active() || worldInteraction_.Opacity()>0 || ReadOpportunity(s).phase!=OpportunityView::Phase::None;
 const float promptY=upperPrompt?251.f:castBusy?castTransform.Y(506)-35:dockBounds.y-49;
 const float promptWidth=showInteractionPrompt?std::min(characterOpen?356.f:510.f,c.Width(interactionPrompt,14)+30):0;
 if(showInteractionPrompt)plates.Reserve(640-promptWidth/2,promptY,promptWidth,27);
 const bool showInvoke=combatLayout && s.Engraving().kind!=rpg::Rune::None &&
   !s.Gate().Finished() && !s.Sparring() && s.Health()>0;
 if(showInvoke) {
   const auto box=actionTransform.Map(invokeButton);
   plates.Reserve(box.x,box.y,box.w,box.h);
 }
 if(combatLayout && (ReadPlayerCast(s).ability>=0 || castReceipt_.Opacity()>0 || releaseMeter_.Opacity()>0 || ReadWorldInteraction(s).Active() || worldInteraction_.Opacity()>0)) {
  const auto meter=castTransform.Map(s.Class()==rpg::ClassId::Priest?Rect{438,506,384,52}:Rect{445,510,360,48});plates.Reserve(meter.x,meter.y,meter.w,meter.h);
 }
 if(combatLayout && ReadOpportunity(s).phase!=OpportunityView::Phase::None){
  const auto rail=castTransform.Map(Rect{475,559,330,31});plates.Reserve(rail.x,rail.y,rail.w,rail.h);
 }
 const float counterAlpha=counterReceipt_.Opacity();
 const float boardTop=s.Sparring() || s.SparringReportTime()>0?205.f:24.f;
 const float boardHeight=incoming.count?24+incoming.count*36.f:0.f;
 const float warningBottom=warningTransform.Y(boardTop+boardHeight+(counterAlpha>0?32.f:0.f));
 const bool doubleToll=s.Gate().bell.Peal() && s.Gate().bell.Warning();
 const auto& bell=s.Gate().bell;
 // A projectile already released keeps the committed target. Only
 // compare the contact clock while the ward can still return.
 const float impactDelay=(bell.Breached() || bell.Answering()) && !bell.phaseBroken &&
   s.Attacking() && s.AttackTargetId()==rpg::IronBell::regent ?
   (combat::Contact(s.HeavyAttack())-s.AttackSeconds())/s.AttackRate():-1.f;
 const Rect bellBanner{445,std::max(88.f,warningBottom+6),390,doubleToll?73.f:impactDelay>0?62.f:39.f};
 if(bellFight)plates.Reserve(bellBanner.x,bellBanner.y,bellBanner.w,bellBanner.h);
 if(combatLayout && (incoming.count || counterAlpha>0)) {
  const auto board=warningTransform.Map(Rect{438,boardTop,340,boardHeight+(counterAlpha>0?32.f:0.f)});
  plates.Reserve(board.x,board.y,board.w,board.h);
 }
 const auto& care=s.Care();
 const bool showSignal=showFever && fever.Fighting() && !incoming.count && !noticeCount && counterAlpha<=0;
 const bool showBreaker=showQuay && quay.Fighting() && !(quay.contacts&1) && !incoming.count && !noticeCount && counterAlpha<=0;
 const bool showHunt=!showTusker && !ledger.Fighting() && !cutters.Busy() && !lamp.Busy() && !harbour.Busy() && !toll.Busy() && !mill.Fighting() && !quay.Fighting() && combatLayout && s.Health()>0 && !fever.Fighting() && !s.Gate().Active() && !s.Sparring() && !s.ReplayActive() && !incoming.count &&
   counterAlpha<=0 && !noticeCount && (care.Threatened() || care.returning || care.wait>0 || care.active ||
   (s.Health()<s.MaxHealth() && !s.CastingRecovery() && !s.Attacking() && !ReadWorldInteraction(s).Active()));
 const Rect pursuitBoard{463,boardTop,290,45};
 if(showHunt || showSignal || showBreaker){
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
 if(combatLayout && !s.Gate().Active() && !s.ReplayActive() && !lamps.Paid() &&
    (lamps.Offered() || lamps.Down() || lamps.phase==rpg::LanternRun::Phase::Report || lamps.Waiting(s.Player()))) {
   const auto p=lamps.Position();
   DirectX::XMFLOAT2 screen;
   if(rpg::LanternRun::Distance(p,s.Player())<22 &&
      renderer.Project({p.x,rpg::WorldMap::Height(p)+(lamps.Down()?2.05f:2.82f),p.z},screen)) {
     const float x=c.layout.LocalX(screen.x*renderer.Width()),y=c.layout.LocalY(screen.y*renderer.Height());
     if(x>90 && x<1004 && y>85 && y<548)
       c.Center(x-87,y-12,174,lamps.Down()?"Iva / wounded":lamps.Offered()?"!   Iva":lamps.Waiting(s.Player())?"Iva":"?   Iva",
         16,lamps.Down()?Color{1,.49f,.27f,1}:gold);
   }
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
  const auto tint=ratedColor(item);
  const bool hover=rect.Contains(drawMouseX,drawMouseY);
  c.Frame(rect,{.03f,.065f,.065f,1},hover || selectedSlot?gold:tint);
  c.Gradient({rect.x+4,rect.y+4,rect.w-8,rect.h-8},{tint.x*.32f,tint.y*.32f,tint.z*.32f,1},{.025f,.045f,.06f,1});
  for (int i=0;i<5;++i) c.Line(rect.x+rect.w*.5f,rect.y+rect.h*.5f,rect.x+5+i*(rect.w-10)/4,rect.y+5,1,{.52f,.60f,.39f,.15f});
  Icon(c,{rect.x+3,rect.y+3,rect.w-6,rect.h-6},item,dragging_ && item==dragItem_?.35f:1.f,s.Class());
  if(item!=Item::Potion) {
    c.Outline({rect.x+2,rect.y+2,rect.w-4,rect.h-4},tint,1.5f);
    const auto steps=s.Items().Tempering(item).steps;
    if(steps) {
      c.RectFill({rect.x+4,rect.y+rect.h-13,5.f*steps+3,8},dark);
      for(int i=0;i<steps;++i)c.Diamond(rect.x+8+5*i,rect.y+rect.h-9,2,3,gold);
    }
    const auto gain=s.Items().Stats(item)-s.Items().Stats();
    if(bag>=0 && gain.strike>=0 && gain.heavy>=0 && gain.armor>=0 && (gain.strike || gain.heavy || gain.armor)) {
      const float x=rect.x+rect.w-9,y=rect.y+7;
      c.Oval(x,y+3,6,6,{.025f,.05f,.03f,.95f});
      for(float d:{-3.f,3.f})c.Line(x+d,y+4,x,y,2,{.44f,1,.34f,1});
    }
  }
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
 if(showBreaker) {
   HudSection section(c,layoutResult.regions,drawMouseX,drawMouseY,warningTransform);
   using Q=rpg::DrownedQuay;
   const float x=pursuitBoard.x,y=pursuitBoard.y;
   const float until=Q::warning+Q::travel*(Q::centre.z+10-s.Player().z)/20.f-quay.clock;
   const Color tone=quay.safe?Color{.41f,.96f,.96f,1}:Color{1,.47f,.22f,1};
   c.Gradient(pursuitBoard,{.045f,.127f,.165f,.97f},{.024f,.044f,.065f,.89f});
   c.Line(x,y,x+290,y,1,tone);
   c.FitText(x+10,y+4,218,quay.safe?"HOLD THE GAP":"ENTER THE BLUE LANE",16,tone);
   c.Center(x+224,y+4,60,Tenths(std::max(0.f,until)),16,ink);
   c.RectFill({x+9,y+30,272,6},{.24f,.19f,.16f,1});
   c.RectFill({x+9,y+30,272*std::clamp(until/(Q::warning+Q::travel),0.f,1.f),6},tone);
 }
 if(showSignal) {
   HudSection section(c,layoutResult.regions,drawMouseX,drawMouseY,warningTransform);
   const float x=pursuitBoard.x,y=pursuitBoard.y;
   const bool locked=fever.locked;
   const bool avoid=locked && fever.inside;
   const bool aligned=fever.aligned>=0;
   const Color tone=avoid?Color{1,.34f,.16f,1}:
     locked || aligned?Color{.47f,.91f,1.f,1}:gold;
   const float timeLeft=locked?fever.timer:fever.timer-fever.LockTime();
   const float duration=locked?fever.LockTime():fever.Period()-fever.LockTime();
   const char* label=avoid?(fever.Duel()?"LEAVE THE ECHO":"SIDESTEP NOW"):locked?"CLEAR OF THE STRIKE":
     fever.Duel()?"Echo gathering":aligned?"Bell aligned":"Aim through a bell";
   c.Gradient(pursuitBoard,{.113f,.083f,.104f,.96f},{.025f,.019f,.036f,.84f});
   c.Line(x,y,x+290,y,1,gold);
   c.FitText(x+9,y+5,211,label,16,tone);
   c.Center(x+224,y+5,60,Tenths(timeLeft),16,ink);
   c.RectFill({x+8,y+30,274,6},{.27f,.23f,.19f,1});
   const float width=274*std::clamp(timeLeft/duration,0.f,1.f);
   c.Gradient({x+8,y+30,width,6},tone,{tone.x*.58f,tone.y*.58f,tone.z*.58f,1});
   c.Line(x+8+width,y+27,x+8+width,y+39,2,ink);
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
 const auto& style=s.CombatStyleInfo();const auto& classColor=s.ClassInfo().color;
 const Color classAccent{classColor[0],classColor[1],classColor[2],1};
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
 if(s.Engraving().kind!=rpg::Rune::None && combatLayout) {
   const auto& rune=s.Engraving();
   const auto key=rune.kind;
   const auto tint=RuneTint(key);
   const bool storm=key==rpg::Rune::Storm;
   const bool ready=storm?rune.charges && rune.Moved(s.Player(),s.TargetActor()?s.TargetActor()->id:0):
     key==rpg::Rune::Ember?rune.charges==2:rune.retort>0;
   const Rect socket{ux+3,statusY-3,47,39};
   RuneMedal(c,ux+26,statusY+13,15,key,time,ready || rune.glow>0);
   if(rune.left>0) {
     const float fraction=rune.left/rpg::RuneState::window;
     c.RectFill({ux+7,statusY+31,39,3},dark);
     c.RectFill({ux+7,statusY+31,39*fraction,3},tint);
   }
   const auto label=ready && key==rpg::Rune::Ember?localization::Translate("Vary the strike"):
     ready && key==rpg::Rune::Bastion?localization::Translate("Retort")+" +"+Number(rune.retort):
     ready?localization::Translate("Strike now"):
     storm && rune.charges?Tenths(std::max(0.f,rpg::RuneState::stride-rune.Distance(s.Player())))+" m":
     rune.ward>0?"+"+Number(rune.ward):std::to_string(rune.charges)+" / "+(key==rpg::Rune::Ember?"3":"2");
   layoutResult.regions.push_back({socket,{Action::InspectStatus,int(statusTips.size())},false});
   statusTips.push_back({localization::Translate(rpg::RuneState::Name(key)),RuneRule(key),label+"   [F4]"});
   const float width=bellFight?235.f:113.f;
   const float left=bellFight?ux:ux-9;
   c.Gradient({left,statusY+36,width,24},{.02f,.016f,.014f,.93f},{.05f,.033f,.018f,.65f});
   c.Center(left+3,statusY+39,width-6,bellFight?localization::Translate(rpg::RuneState::Name(key))+"   /   "+label:label,13,ready?ink:tint);
   for(int j=0;j<(key==rpg::Rune::Ember?3:2);++j)
     c.Diamond(ux+19+7.f*j,statusY-3,3,3,ready || j<rune.charges?tint:border);
 }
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
  const std::string condition=target.id==rpg::WolfRescue::hunter?(snare.Guarded()?"Chain ward":"Ward shattered"):
    target.id==Hunt::id && tusker.Armoured()?(tusker.LastPulse()?"Last wave":
    tusker.Plates()-tusker.Cracks()==3?"Three armour plates":tusker.Plates()-tusker.Cracks()==2?"Two armour plates":"One plate left"):
    target.id==rpg::SaltMill::radek && mill.Shield()?"Pressure armour":
    target.id==rpg::FeverWard::miron && fever.Tether()?"Bound by the bells":
    s.CourtProtected(target)?"Court ward / break seals":target.stunned>0?"Stunned  "+Seconds(target.stunned)+"s":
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
  else if(target.id!=Hunt::id && targetCastReceipt_.actor==target.id && targetCastReceipt_.Opacity()>0) {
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
 if(!bellFight)Atlas(c,s,{1096,20,148,148},true,hasWaypoint,waypoint,navigation_);
 else {
   using B=rpg::IronBell;
   const auto& trial=s.Gate().bell;
   constexpr Color lava{1,.29f,.14f,1},jade{.28f,1,.83f,1};
   constexpr float k=59/B::boundary;
   const auto pin=[k](rpg::Vec2 p){return rpg::Vec2{1170+(p.x-B::centre.x)*k,94-(p.z-B::centre.z)*k};};
   c.Oval(1170,94,74,74,{.055f,.044f,.035f,1});
   for(int i=0;i<8;++i) {
     const float a=i*.78539816f;
     c.Line(1170,94,1170+59*std::cos(a),94+59*std::sin(a),.9f,{.45f,.36f,.28f,.42f});
   }
   c.Ring(1170,94,59,gold,1.5f);c.Ring(1170,94,30,border,1);
   if((trial.Choir() || trial.Peal()) && trial.wave==3 && !s.Gate().Finished()) {
     rpg::Vec2 destination;
     if(trial.Guide(s.Player(),destination)) {
       const auto spot=pin(destination);
       const bool setup=trial.beat==B::Beat::Aim || trial.beat==B::Beat::Exposed;
       c.Ring(spot.x,spot.z,6,setup?gold:jade,1.5f);
       c.Diamond(spot.x,spot.z,3,4,ink);
     }
     if(trial.Warning() || trial.beat==B::Beat::Aftershock) {
       if(trial.Storm())reviewview::StormMap(c,1170,94,k,trial.round,trial.MovingAxis(),trial.axis);
       const auto tone=trial.beat==B::Beat::Aim?(trial.Aligned()?jade:gold):lava;
       for(int j=0;j<trial.Lanes();++j) {
         const auto p=pin(trial.BeamAt(trial.echo?-B::boundary:0,0,j)),q=pin(trial.BeamAt(B::boundary,0,j));
         c.Line(p.x,p.z,q.x,q.z,2*k*B::lane,{tone.x,tone.y,tone.z,.29f});
         c.Line(p.x,p.z,q.x,q.z,1.7f,tone);
       }
     }
     if(!trial.Peal())for(int i=0;i<3;++i) {
       const auto socket=pin(B::Prism(i));
       const bool on=(trial.plates&(1<<i))!=0;
       c.Diamond(socket.x,socket.z,5,8,dark);
       c.Diamond(socket.x,socket.z,4,6,on?Color{.81f,.58f,1,1}:border);
       if(trial.Aligned()&(1<<i))c.Ring(socket.x,socket.z,9,jade,2);
     }
   }
   if(trial.beat==B::Beat::Surge)c.Ring(1170,94,std::max(1.f,k*trial.Radius()),lava,2.5f);
   if(trial.beat==B::Beat::Track || trial.beat==B::Beat::Locked || trial.beat==B::Beat::Refuge) {
     const bool safe=trial.beat==B::Beat::Refuge;
     const auto p=pin(trial.mark);
     const float rr=(safe?B::sanctuary:B::blast)*k;
     c.Oval(p.x,p.z,rr,rr,safe?Color{.12f,.68f,.58f,.49f}:Color{.84f,.19f,.06f,.38f});
     c.Ring(p.x,p.z,rr,safe?jade:lava,2);
   }
   for(const auto& e:s.Combatants())if(e.health>0) {
     const auto p=pin(e.position);
     c.Diamond(p.x,p.z,5,6,dark);c.Diamond(p.x,p.z,4,5,trial.Protected(e.id)?gold:lava);
   }
   const auto p=pin(s.Player());
   c.Line(p.x,p.z,p.x+10*std::sin(s.Facing()),p.z-10*std::cos(s.Facing()),2,ink);
   c.Oval(p.x,p.z,5,5,dark);c.Oval(p.x,p.z,3,3,ink);
 }
 c.Ring(1170,94,77,{.30f,.33f,.10f,1},5); c.Ring(1170,94,80,gold,1.5f); c.Ring(1170,94,74,gold,1);
 for (int i=0;i<16;++i) {
  const float a=i*6.2831853f/16;
  c.Line(1170+std::sin(a)*75,94+std::cos(a)*75,1170+std::sin(a)*79,94+std::cos(a)*79,1,gold);
 }
 c.Diamond(1170,17,6,9,{.39f,.51f,.16f,1}); c.Text(1164,23,"N",12);
 c.Banner({1057,3,209,25},bellFight?"The Bellfoundry":s.Map().AreaName(s.Player()),13);
 c.Banner({1118,158,104,23},"Atlas  [M]",12);
 layoutResult.regions.push_back({{1090,13,160,168},{Action::Map},true});
 }
 if(showTracker && showTusker) {
   layoutResult.regions.push_back({tracker,{},false});
   if(snare.Active() || (tusker.Won() && !snare.Saved() && rpg::WolfRescue::Near(s.Player())))
     DrawSnare(c,tracker,snare,s.Player(),s.Height(),cameraYaw);
   else DrawHuntPanel(c,tracker,tusker,s.Player(),s.Height(),cameraYaw);
 } else if(showTracker && showBread && grain.Delivered()) {
   const bool site=nearCamp>=0,home=site && nearCamp==camp.home;
   constexpr Color warm{1.f,.68f,.24f,1},teal{.45f,.94f,.78f,1},ash{.87f,.43f,.24f,1};
   c.Frame(tracker,{.045f,.036f,.028f,.94f},border);
   layoutResult.regions.push_back({tracker,{},false});
   c.FitText(1028,206,218,site?Camp::sites[nearCamp].name:"Trail bread",17,gold);
   for(int i=0;i<Camp::capacity;++i) {
     const float x=1029.f+i*76.f;
     const bool filled=i<camp.loaves;
     c.Frame({x,234,68,24},dark,filled?warm:border);
     c.Center(x,237,68,filled?"Loaf":"—",13,filled?warm:muted);
   }
   const char* title=site?(home?"Your camp":camp.kindling>=0?"Kindling":"Cold embers"):
     camp.Baking()?Camp::StepName(camp.stroke):"Hot bread";
   c.FitText(1029,268,221,title,15,home || camp.Baking()?teal:gold);
   const char* help=site?(!Camp::AtFire(nearCamp,s.Player())?"Walk around the canvas to the fire.":
     camp.kindling>=0?"Lighting the camp. Remain still.":!camp.loaves?"Refill your pack at the oven.":home?
     "Shift + Enter after a fall uses one loaf to return here.":"Press E and stand still to move your camp here."):
     camp.Baking()?"Press E once in each gold band. Moving stops the batch.":
     camp.loaves<Camp::capacity?"Stand still to heal. Press E to bake up to three loaves.":"Full pack. Mark a camp on F8 and walk there.";
   c.Wrap(1029,293,224,help,14,ink,3);
   const float progress=site?(home?1.f:camp.tending/Camp::lighting):camp.Baking()?camp.elapsed/camp.Interval():grain.warmth;
   c.RectFill({1029,361,222,5},border);c.RectFill({1029,361,222*progress,5},teal);
   c.FitText(1029,383,158,site?"Bread in pack":camp.Baking()?"Ready to pack":"Hearth healing / sec",13,muted);
   const int room=Camp::capacity-camp.loaves;
   c.Center(1190,382,60,site?std::to_string(camp.loaves)+" / 3":camp.Baking()?
     std::to_string(std::min(room,camp.FreshLoaves()))+" / "+std::to_string(room):
     "+"+std::to_string(grain.Healing()),14,teal);
   if(camp.Baking()) {
     c.Frame({420,12,440,116},{.044f,.029f,.02f,.97f},border);
     const auto accent=camp.pressed?(camp.Hit()?teal:ash):camp.InTime(grain)?teal:warm;
     c.FitText(438,22,260,Camp::StepName(camp.stroke),17,ink);
     for(int i=0;i<3;++i) {
       const auto hue=camp.good&(1<<i)?teal:i<camp.stroke || (i==camp.stroke && camp.pressed)?ash:i==camp.stroke?gold:muted;
       c.Diamond(743.f+i*42.f,34,7,8,hue);
     }
     const float x=440.f,span=400.f,mid=camp.Centre(grain),half=camp.Width(grain);
     c.Frame({x-4,51,span+8,30},dark,border);
     c.RectFill({x,55,span,22},{.28f,.11f,.052f,1});
     c.RectFill({x+span*(mid-half),55,span*half*2,22},{.81f,.5f,.12f,1});
     for(int i=1;i<20;++i)c.Line(x+20*i,55,x+20*i,i%5?59.f:64.f,1,ink);
     const float needle=x+span*camp.Cursor();
     c.RectFill({needle-2,50,4,32},ink);c.Diamond(needle,50,6,6,accent);
     c.Center(430,91,420,camp.pressed?(camp.Hit()?"Clean stroke":"Burned"):(camp.InTime(grain)?
       "E    NOW":camp.stroke==1?"Wait for the mark moving left":"Wait for the mark moving right"),16,accent);
   }
 } else if(showTracker && showBread) {
   const auto& b=grain;
   const auto p=s.Player(),q=b.Goal();
   constexpr Color fresh{.37f,.97f,.75f,1},loss{1,.55f,.28f,1};
   const bool in=b.canCatch;
   const auto tint=b.Dropped()?loss:b.Carrying() || in?fresh:gold;
   c.Frame(tracker,{.045f,.036f,.028f,.94f},border);
   layoutResult.regions.push_back({tracker,{},false});
   c.FitText(1028,204,181,"The grain cart",16,gold);
   c.Center(1210,204,46,std::to_string(b.Loaded())+" / 3",14,ink);
   for(unsigned k=0;k<3;++k) {
     const float x=1029+76.f*k;
     const auto color=k<b.Loaded()?((b.caught&(4u>>k))?fresh:loss):k==b.stop?gold:muted;
     c.Frame({x,232,69,24},dark,color);
     c.Center(x,235,69,k<b.Loaded()?((b.caught&(4u>>k))?"Intact":"Torn"):std::to_string(3-k),13,color);
   }
   const char* title=b.Choosing()?"Grain delivered":b.Moving()?(b.Waiting(p)?"Cart waiting":"On the road"):
     b.Carrying()?"To the cart":b.Dropped()?"Salvage the flour":b.Flying()?"Catch the sack":
     !b.Started()?"Darya needs a hand":b.Torn(lamps)?"Cracked lamp":"Steady lamp";
   const char* hint=
     b.Choosing()?"Open F8 in Dawnwatch. Choose where to build the oven.":
     b.Moving()?"Walk with the porter. He will wait if you fall behind.":
     b.Carrying()?"Press E at the cart. Stay close and avoid combat.":
     b.Dropped()?"Go to the spilled flour and press E to pick it up.":
     b.Flying()?"Run into the marked circle. Keep both hands free.":
     !b.Started()?"Open F8 to take the harvest back to the village.":
     b.Torn(lamps)?"Short throw. Press E at the cart, then run to the small ring.":
     "Press E beside the cart. Catch the sack in the gold ring.";
   c.FitText(1028,266,222,title,15,tint);
   c.Wrap(1028,290,223,hint,14,ink,3);
   {
     const float a=std::atan2(q.x-p.x,q.z-p.z)-cameraYaw;
     const auto turn=[&](float x,float y)->Point{return {1041+std::cos(a)*x-std::sin(a)*y,365+std::sin(a)*x+std::cos(a)*y};};
     c.Ring(1041,365,12,border,1.5f);
     if(in || b.Reachable(p))c.Diamond(1041,365,5,6,fresh);
     else c.Triangle(turn(0,-9),turn(5,6),turn(-5,6),tint);
     c.FitText(1063,355,121,b.Dropped() || b.Flying()?"Sack":"Grain cart",13,ink);
     c.FitText(1196,355,54,std::to_string(int(std::ceil(rpg::LanternRun::Distance(p,q))))+" m",13,tint);
   }
   c.FitText(1029,386,158,"Hearth healing / sec",13,muted);
   c.Center(1190,385,55,"+"+std::to_string(b.Healing()),14,fresh);
   if(b.Flying()) {
     const float left=b.Window(lamps)-b.elapsed;
     c.Frame({452,12,376,78},{.046f,.033f,.023f,.95f},border);
     c.FitText(465,21,279,in?"In position. Hold still!":"Run to the landing mark!",16,tint);
     c.Center(749,21,66,Tenths(left)+"s",15,ink);
     c.RectFill({464,48,352,6},border);
     c.RectFill({464,48,352*left/b.Window(lamps),6},tint);
     c.Center(465,61,350,b.Torn(lamps)?"Cracked lamp / short throw":"Steady lamp / wide catch",14,ink);
   }
 } else if(showTracker && showLamps) {
   using L=rpg::LanternRun;
   const auto& l=lamps;
   const bool report=l.phase==L::Phase::Report;
   constexpr Color frost{.33f,1,.85f,1},fire{1,.45f,.22f,1};
   const Color shade=l.Down()?fire:l.Reflected() || l.Ready() || report?frost:gold;
   c.Frame(tracker,{.036f,.04f,.034f,.94f},border);
   layoutResult.regions.push_back({tracker,{},false});
   c.FitText(1028,204,185,"Lights on the farm road",16,gold);
   c.Center(1215,204,42,std::to_string(l.post+1)+" / 3",13,ink);
   for(unsigned i=0;i<3;++i) {
     const float x=1062+i*79.f;
     if(i)c.Line(x-72,243,x-7,243,2,l.Lit(i-1)?frost:border);
     c.Diamond(x,243,8,10,l.Lit(i)?frost:l.post==i?shade:border);
     if(l.wounds&(1u<<i))c.Line(x-6,249,x+6,237,2,fire);
   }
   c.FitText(1028,264,221,l.Down()?"Iva is wounded":l.Incoming()?"The spire is firing":report?"All three lamps lit":
     l.Reflected()?"Bolt reflected":l.Waiting(s.Player())?"Iva is waiting":"Escort Iva",15,shade);
   c.Wrap(1028,289,222,l.aid>0?"DRESSING THE WOUND / STAND STILL":
     l.Down()?"Go to Iva. Press E and stay still to dress her wound.":
     l.Ready()?"Stay in the light until the bolt turns back.":l.Incoming()?l.Instruction():
     l.Reflected()?(l.Lit(2)?"All three lamps lit":"The seal reflected the bolt. Follow Iva."):
     report?"Talk to Iva by the last lantern.":l.Waiting(s.Player())?"Return to the light. Iva will wait for you.":
     "Stay close. Protect Iva when the gold seal appears.",14,ink,3);
   const auto p=s.Player(),q=l.Goal();
   const float a=std::atan2(q.x-p.x,q.z-p.z)-cameraYaw;
   const auto turn=[&](float x,float y)->Point{return {1041+std::cos(a)*x-std::sin(a)*y,365+std::sin(a)*x+std::cos(a)*y};};
   c.Ring(1041,365,12,border,1.5f);
   if(l.Incoming() && l.Conducts(p))c.Diamond(1041,365,5,6,frost);
   else c.Triangle(turn(0,-9),turn(5,6),turn(-5,6),shade);
   c.FitText(1062,355,126,l.Incoming()?"Seal":"Iva",13,ink);
   c.FitText(1197,355,54,std::to_string(int(std::ceil(l.Incoming() && l.Conducts(p)?0.f:L::Distance(p,q))))+" m",13,shade);
   if(l.aid>0) {
     c.FitText(1028,381,225,"Dressing the wound",13,frost);
     c.RectFill({1028,400,223*(1-l.aid/L::bandage),4},frost);
   } else {
     c.FitText(1028,386,130,"Escort pay",13,muted);
     c.FitText(1182,386,72,std::to_string(l.Reward())+" "+localization::Translate("gold"),13,gold);
   }
   if(l.Incoming()) {
     const float left=l.Remaining(),need=L::hold-l.charge;
     const bool late=need>left+.00001f;
     c.Frame({452,78,376,78},{.033f,.027f,.024f,.93f},border);
     c.FitText(464,87,275,late?"Get ready to help Iva":l.Ready()?"Shield up. Hold until impact!":l.charge>0?
       "Keep both feet on the seal":"Move to the gold seal",16,late?fire:shade);
     c.Center(748,87,68,Tenths(left)+"s",15,shade);
     c.RectFill({464,113,351,5},border);
     c.RectFill({464,113,351*left/l.Window(),5},fire);
     c.FitText(464,127,126,"Shield charge",13,ink);
     c.RectFill({594,134,221,5},border);
     if(l.charge>0)c.RectFill({594,134,221*l.charge/L::hold,5},frost);
   }
 } else if(showTracker && s.Gate().bell.Active()) {
   using B=rpg::IronBell;
   using Beat=B::Beat;
   using Phase=rpg::GateDrill::Phase;
   const auto& round=s.Gate();
   const auto& trial=round.bell;
   const bool finished=round.Finished(),won=round.phase==Phase::Victory;
   const bool approach=round.phase==Phase::Approach;
   constexpr Color mint{.46f,.98f,.83f,1},fire{1,.51f,.26f,1};
   const auto accent=trial.beat==Beat::Refuge || trial.beat==Beat::Exposed ||
     (trial.beat==Beat::Aim && trial.Aligned()) || (trial.beat==Beat::Aftershock && trial.success)?mint:fire;
   c.Frame(tracker,{.04f,.035f,.027f,.93f},border);
   layoutResult.regions.push_back({tracker,{},false});
   const auto heading=trial.Rehearsing()?trial.LessonName():B::Name(trial.tier);
   c.FitText(1029,204,161,heading,15,gold);
   c.Center(1194,204,58,Tenths(finished?round.time:std::max(0.f,B::Limit(trial.tier)-round.time))+"s",14,ink);
   const auto phase=trial.Choir()?(trial.wave==1?"1 / 2    ":"2 / 2    "):std::to_string(trial.wave)+" / 3    ";
   const bool duetLesson=trial.lesson==B::Lesson::Duet;
   const bool echoLesson=trial.lesson==B::Lesson::Echo;
   const int score=echoLesson?trial.dodged:trial.cleanBreaks;
   if(trial.Cadence() || trial.Crossfire()) {
     c.FitText(1029,228,224,std::to_string(trial.round+1)+" / 3    "+localization::Translate(trial.ActName()),14,ink);
   } else if(trial.Rehearsing()) {
     const auto label=duetLesson?localization::Translate("Loaned rune   /   Stormstep"):
       localization::Translate(echoLesson?"Echoes dodged":"Clean breaks")+"   "+std::to_string(score)+" / 3";
     c.FitText(1029,228,224,label,14,mint);
   } else c.FitText(1029,228,224,phase+localization::Translate(trial.ActName()),14,ink);
   for(int j=0;j<int(s.Combatants().size());++j) {
     const auto& unit=s.Combatants()[j];
     const Rect row{1026,251+j*37.f,230,35};
     const bool selectedFoe=s.TargetActor() && s.TargetActor()->id==unit.id;
     const bool shielded=trial.Protected(unit.id);
     if(selectedFoe || row.Contains(drawMouseX,drawMouseY))c.RectFill(row,{.26f,.18f,.085f,.84f});
     c.FitText(1032,row.y+2,144,unit.Name(),13,selectedFoe?gold:ink);
     c.Center(1176,row.y+3,75,unit.health<=0?"Fallen":shielded?"Shielded":unit.stunned>0?"Stunned":std::to_string(int(std::ceil(unit.health))),12,shielded?mint:ink);
     c.RectFill({1032,row.y+23,216,5},dark);
     if(unit.health>0)c.RectFill({1032,row.y+23,216*std::min(1.f,unit.health/unit.MaxHealth()),5},shielded?mint:fire);
     if(round.phase==Phase::Battle && unit.health>0)layoutResult.regions.push_back({row,{Action::GateTarget,int(unit.id)},true});
   }
   if(trial.Crossfire()) {
     for(int j=1;j<=2;++j)c.RectFill({1031.f+j*72,272,2,10},gold);
     const auto& enemy=s.Combatants().front();
     c.FitText(1032,291,150,"To next phase",14,gold);
     c.Center(1182,291,63,std::to_string(int(std::ceil(std::max(0.f,enemy.health-trial.HealthFloor(enemy.maximum))))),15,ink);
     for(int j=0;j<3;++j)c.RectFill({1033.f+j*73,315,68,4},j<trial.round || won?mint:j==trial.round?gold:border);
   } else if(trial.Cadence()) {
     c.FitText(1032,293,135,"Counters",14,gold);
     for(int j=0;j<3;++j) {
       const float x=1176.f+30*j;
       const auto& row=trial.tolls[j];
       c.Diamond(x,301,8,12,row.Returned()?mint:j<trial.round || finished?fire:border);
       if(j==trial.round && !finished)c.Ring(x,301,12,gold,1.6f);
     }
   } else if(trial.Peal()) {
     c.FitText(1032,293,135,"First-try seals",14,gold);
     for(int j=0;j<3;++j) {
       const float x=1180.f+28*j;
       const auto status=trial.openings[j];
       c.Diamond(x,301,8,12,status==B::Test::Clean?mint:status==B::Test::Pending?border:fire);
       if(j+1==trial.wave)c.Ring(x,301,12,gold,1.5f);
     }
   } else if(echoLesson) {
     c.FitText(1032,293,135,"Echo sequence",14,gold);
     for(int j=0;j<3;++j) {
       const float x=1180.f+28*j;
       c.Diamond(x,301,8,12,(trial.echoHistory&(1u<<j))?mint:j<trial.cycle?fire:border);
       if(!finished && j==trial.cycle)c.Ring(x,301,12,gold,1.5f);
     }
   } else if(trial.wave==3 && trial.Choir()) {
     c.FitText(1032,293,135,trial.plates?"Crystals":"Ward broken",14,trial.plates?gold:mint);
     for(int j=0;j<3;++j) {
       const float x=1180.f+28*j;
       const bool intact=(trial.plates&(1<<j))!=0;
       c.Diamond(x,301,8,12,intact?Color{.8f,.6f,1,1}:border);
       if(!intact)c.Line(x-6,301,x+5,301,2,dark);
       if(trial.Aligned()&(1<<j))c.Ring(x,301,13,mint,1.6f);
     }
   } else if(trial.wave==3) {
     c.Center(1028,296,108,"Jump",14,trial.plates&1?fire:mint);
     c.Center(1140,296,108,"Seal",14,trial.plates&2?fire:mint);
     for(int j=0;j<2;++j)c.RectFill({1033+111.f*j,317,101,2},trial.plates&(1<<j)?fire:mint);
   }
   const auto advice=[&]() -> const char* {
     if(trial.Crossfire()) {
       if(trial.Storm() && finished)return won?"The storm subsides":"The storm returns";
       if(trial.Storm() && approach)return trial.Rehearsing()?"Storm rehearsal":"Storm bell";
       if(finished)return won?"Crossed bells silenced":"Crossed bells ended";
       if(approach)return "Break three wards. Damage carries over.";
       if(trial.phaseBroken)return "Ward broken. Prepare for the next pattern.";
       return trial.Hint();
     }
     if(finished && trial.Rehearsing())return won?"Lesson complete":"Rehearsal ended";
     if(trial.Cadence() && trial.beat==Beat::Echo)return "Jump on the chime. Strike after landing.";
     if(trial.Cadence() && approach)return "Sidestep, jump, then hit Kair.";
     if(won)return trial.Peal()?"All three duels won.":trial.Choir()?"The last note fades. Kair has fallen.":"The forge is silent. The bell is yours.";
     if(finished)return "The trial is over.";
     if(duetLesson) {
       const auto& rune=s.Engraving();
       if(trial.duet || rune.call.pending || rune.call.cooldown>0)return trial.DuetReport();
       if(rune.call.Ready())return s.InvocationAim().targets==2?"Both in reach. Press T now.":"Hold V. Wait for two targets on T.";
       if(rune.charges)return s.TargetActor() && s.TargetActor()->id!=rune.foe?
         "Strike the second cantor now.":"Press Tab and strike the other cantor.";
       return "Hit a cantor to start Stormstep.";
     }
     if(trial.Choir() && trial.wave==1 && !trial.duet && s.Engraving().call.cooldown>0)return trial.DuetReport();
     if(trial.Rehearsing() && trial.Warning() && trial.beat!=Beat::Aim && !trial.InBeam(s.Player()))
       return "Clear. Stay outside until impact.";
     return trial.Hint();
   };
   c.Wrap(1030,333,218,advice(),13,won?mint:accent,3);
   c.FitText(1030,391,220,round.practice?"F7   Retry     /     Esc   Review":"F7   Retry     /     F6   Return",13,gold);
   if(round.practice && review.Current()) {
     const auto& d=review.practice;
     const auto& source=review.Current()->frames;
     const auto& target=source[d.event];
     const float duration=target.time-source[d.start].time;
     c.Frame({1016,419,249,83},dark,border);
     c.Center(1029,430,222,reviewview::EventName(*review.Current(),target),15,gold);
     c.RectFill({1031,454,218,5},border);
     c.RectFill({1031,454,218*std::clamp(d.elapsed/std::max(.001f,duration),0.f,1.f),5},mint);
     c.Center(1029,469,222,d.path?"Y   Hide trail":"Y   Show trail",14,ink);
   } else if(round.pair.Active() && !finished)DrawTrialPace(c,round);
   if(finished && !HasPanels() && review.runs[round.pair.Active()?round.pair.side:0])
     button({1023,424,234,39},"R   Battle review",Action::Review);
   if(finished && !HasPanels() && trial.Peal() && !trial.Storm())
     button({1023,468,234,36},s.Trials().Open(rpg::BellRecords::storm)?"8   Storm bell":"8   Storm rehearsal",
       Action::EnterTrial,rpg::BellRecords::storm);
   if(finished && round.pair.Active())DrawTrialResults(c,round,layoutResult,button);
   else if(finished) {
     const auto title=trial.Storm()?(won?"The storm subsides":"The storm returns"):
       trial.Crossfire()?(won?"Crossed bells silenced":"Crossed bells ended"):
       trial.Rehearsing()?(won?"Lesson complete":"Rehearsal ended"):
       won?(trial.Choir()?"The choir falls silent":"The bell falls silent"):round.phase==Phase::Defeat?"The forge claims another":
       round.phase==Phase::Boundary?"Left the ring":"Time elapsed";
     const Rect badge{424,126,432,221};
     c.Frame(badge,dark,won?gold:fire);
     c.Banner({455,113,370,37},title,20);
     c.Center(439,163,402,localization::Translate(heading)+"    /    "+Tenths(round.time)+"s",16,gold);
     const auto result=[&](float x,const char* name,int value) {
       c.Center(x,191,117,name,12,muted);c.Center(x,208,117,std::to_string(value),17,ink);
     };
     result(450,"Damage dealt",int(round.dealt));result(582,"Taken",int(round.taken));result(714,"Mistakes",trial.errors);
     if(trial.Crossfire()) {
       c.Center(438,239,404,localization::Translate("Wards broken")+"   "+std::to_string(won?3:trial.round)+
         " / 3     "+localization::Translate("Pulses")+"   "+std::to_string(trial.cycle),16,won?mint:gold);
       c.Center(438,262,404,round.phase==Phase::Boundary?"Stay inside the outer ring.":
         round.phase==Phase::Timeout?"Time elapsed":"Select a pattern or first hit to practise.",14,ink);
       if(trial.Storm() && !trial.Rehearsing()) {
         const int record=s.Trials().best[rpg::BellRecords::storm-1];
         if(record)c.Center(438,284,404,localization::Translate(trial.personalBest?"Personal best":"Best time")+"  "+
           RecordTime(record)+(won && !trial.errors?"   /   "+localization::Translate("Flawless"):""),14,gold);
         else c.Center(438,284,404,"Win to record your time",14,gold);
       } else c.Center(438,284,404,trial.Storm()?"Win the Last Peal to record your time.":"Practice only. No records or ore.",13,muted);
     } else if(trial.Cadence()) {
       c.Center(438,239,404,localization::Translate("Counters")+"   "+std::to_string(trial.Replies())+" / 3",17,won?mint:fire);
       const auto next=s.Trials().Open(rpg::BellRecords::peal)?"Three counters landed. Try the Last Peal.":
         s.Trials().Open(rpg::BellRecords::choir)?"Win the Night Choir next.":"Win the Copper bell next.";
       c.FitText(450,264,382,round.phase==Phase::Boundary?"Stay inside the outer ring.":
         won?next:"Break the ward and land a hit each round.",14,ink);
       c.Center(438,286,404,"Practice only. No records or ore.",13,muted);
     } else if(trial.Rehearsing()) {
       const char* reason=round.phase==Phase::Boundary?"Stay inside the outer ring.":
         round.phase==Phase::Timeout?"Time elapsed":duetLesson?trial.DuetReport():
         won?"Three clean moves. Try the full encounter.":echoLesson?"Leave the red strip before each beat.":"Wait for red, then dodge all three beams.";
       c.FitText(450,239,380,reason,15,won?mint:fire);
       if(!duetLesson)c.Center(438,267,404,localization::Translate(echoLesson?"Echoes dodged":"Clean breaks")+
         "    "+std::to_string(score)+" / 3",15,ink);
       c.Center(438,289,404,"Practice only. No records or ore.",13,muted);
     } else {
     if(won) {
       const auto reward=trial.Peal()?localization::Translate("First-try seals")+"   "+
          std::to_string((trial.openings[0]==B::Test::Clean)+(trial.openings[1]==B::Test::Clean)+(trial.openings[2]==B::Test::Clean))+"/3":
         trial.payout?localization::Translate("Ore")+"  +"+std::to_string(trial.payout):localization::Translate("Reward claimed");
       c.FitText(443,239,395,reward+"   /   "+localization::Translate(trial.personalBest?"Personal best":"Best time")+"  "+
         RecordTime(s.Trials().best[trial.tier-1])+(trial.errors?"":"   /   "+localization::Translate("Flawless")),14,mint);
     } else c.Center(437,239,406,round.phase==Phase::Boundary?"Stay inside the outer ring.":trial.Hint(),14,fire);
     c.Center(438,268,404,localization::Translate("Hits into shields")+"   "+std::to_string(trial.wardHits)+
       "      /      "+localization::Translate("Exposed time")+"   "+Tenths(trial.exposedTime)+"s",14,gold);
     if(trial.Choir())c.FitText(450,289,380,trial.duet?(won?"Duet completed":"Duet lost on defeat"):
       trial.DuetReport(),13,trial.duet && won?mint:muted);
     }
     c.Center(438,trial.Choir()?312.f:306.f,404,"F7   Retry     /     F6   Return",15,ink);
     layoutResult.regions.push_back({badge,{},false});
     if(trial.Peal() && !trial.Storm() && !trial.Cadence() && trial.wave==3 && trial.openings[trial.Crossfire()?0:2]!=B::Test::Pending)
       cadenceview::Comparison(c,kair,trial.Crossfire(),layoutResult);
     if(trial.Crossfire())cadenceview::CrossfireReport(c,trial,review,layoutResult,button,!HasPanels());
     else if(trial.Cadence()) {
       cadenceview::Results(c,trial,review,layoutResult,button,!HasPanels());
       if(!HasPanels()) {
         const bool unlocked=s.Trials().Open(rpg::BellRecords::peal);
         if(unlocked)button({335,550,295,34},"5   The Last Peal",Action::EnterTrial,rpg::BellRecords::peal);
         button({unlocked?638.f:487.f,550,307,34},"7   Crossed bells",Action::Rehearse,int(B::Lesson::Crossfire));
       }
     }
     else if(trial.Peal()) {
       const Rect table{424,351,432,154};
       c.Frame(table,dark,border);
       layoutResult.regions.push_back({table,{},false});
       c.FitText(440,363,110,"Duel",14,gold);
       c.Center(545,363,94,"First try",14,gold);
       c.Center(642,363,101,"No trail",14,gold);
       c.Center(745,363,96,"Next run",14,gold);
       const auto cell=[&](float x,float y,B::Test status) {
         using T=B::Test;
         const auto label=status==T::Pending?"-":status==T::Clean?"Clear":status==T::Shielded?"Blocked":
           status==T::Grounded?"No jump":status==T::Beam?"Beam":status==T::Both?"Both":"Hit";
         c.Center(x,y,94,label,14,status==T::Pending?muted:status==T::Clean?mint:fire);
       };
       for(int j=0;j<3;++j) {
         const auto& row=review.transfer.rows[j];
         const float y=390.f+26*j;
         c.Line(437,y-5,843,y-5,1,border);
         const auto label=j==0?"Roan":j==1?"Varg":"Kair";
         if(!HasPanels() && review.Current() && review.Current()->stages[j].opening>=0)
           button({435,y-4,107,25},label,Action::Review,j+1);
         else c.FitText(441,y,100,label,14,muted);
         cell(545,y,row.first);cell(646,y,row.unaided?B::Test::Clean:B::Test::Pending);cell(745,y,row.next);
       }
       c.FitText(439,476,402,"R   Review    /    E   Practise    /    Y   Hide trail",13,gold);
     } else if(s.Engraving().kind!=rpg::Rune::None) {
       const auto& rune=s.Engraving();
       const auto tint=RuneTint(rune.kind);
       const Rect extra{424,351,432,126};
       c.Frame(extra,dark,tint);
       RuneMedal(c,465,384,23,rune.kind,time,true);
       c.FitText(505,361,333,localization::Translate(rpg::RuneState::Name(rune.kind))+"  /  "+
          localization::Translate("Discharges")+"  "+std::to_string(rune.bursts),15,tint);
       c.FitText(505,386,333,localization::Translate("Extra damage")+"  "+Number(rune.dealt)+"    /    "+
          localization::Translate("Blocked")+"  "+Number(rune.blocked),14,ink);
       c.Line(443,413,837,413,1,border);
       c.Center(435,421,410,localization::Translate(rpg::Invocation::Name(rune.kind))+"   x "+std::to_string(rune.uses)+
          "     /     "+localization::Translate("Rune hits")+"   "+std::to_string(rune.contacts),15,tint);
       c.Center(435,445,410,localization::Translate("Damage dealt")+"   "+Number(rune.invoked)+
          "     /     "+localization::Translate("Health restored")+"   "+Number(rune.restored),14,ink);
       layoutResult.regions.push_back({extra,{},false});
     }
   } else if(doubleToll) {
     cadenceview::Warning(c,bellBanner,trial,s.Player(),s.Height());
     layoutResult.regions.push_back({bellBanner,{},false});
   } else if(trial.Breached() || trial.Answering()) {
     const bool late=impactDelay>0 && trial.LateContact(B::regent,impactDelay,0.f);
     c.Frame(bellBanner,dark,late?fire:mint);
     const float limit=trial.Answering()?B::replies[trial.round]:B::breaches[trial.round];
     const float left=std::max(0.f,limit-trial.AnswerAge());
     const auto prompt=late?"The ward will close first!":trial.phaseBroken?"Ward broken. Prepare for the next pattern.":
       trial.Answering()?"Strike Kair before the ward returns!":"Strike before the ward returns!";
     c.FitText(456,bellBanner.y+4,302,prompt,15,late?fire:mint);
     if(!trial.phaseBroken) {
       c.Center(760,bellBanner.y+4,65,cadenceview::Time(left),15,ink);
       c.RectFill({455,bellBanner.y+28,370,5},border);
       c.RectFill({455,bellBanner.y+28,370*left/limit,5},mint);
       if(impactDelay>0) {
         const auto hue=late?fire:gold;
         c.Diamond(455+370*std::min(1.f,impactDelay/limit),bellBanner.y+30,5,7,hue);
         c.FitText(457,bellBanner.y+38,184,localization::Translate("Impact in")+"   "+cadenceview::Time(impactDelay),14,ink);
         c.FitText(649,bellBanner.y+38,174,localization::Translate(late?"Late by":"Time spare")+"   "+
           cadenceview::Time(std::abs(left-impactDelay)),14,hue);
       }
     }
     layoutResult.regions.push_back({bellBanner,{},false});
   } else if(approach || (trial.duration>0 && trial.beat!=Beat::Break)) {
     c.Gradient(bellBanner,{.055f,.04f,.026f,.93f},{.03f,.027f,.02f,.76f});
     const bool incomingRing=trial.beat==Beat::Surge && !trial.crossed;
     const float until=incomingRing?trial.duration*B::Distance(s.Player(),B::centre)/B::boundary-trial.elapsed:trial.Remaining();
     const bool jump=(incomingRing || (trial.Peal() && trial.beat==Beat::Echo)) && until<=.39f;
     const bool sheltered=trial.beat==Beat::Refuge && B::Distance(s.Player(),trial.mark)<=B::sanctuary;
     const auto text=approach?trial.ActName():sheltered?"Hold the seal!":
       jump?"SPACE    Jump!" :trial.Hint();
     const float top=bellBanner.y;
     if(trial.Choir() || trial.Peal())c.FitText(456,top+4,315,trial.Rehearsing()?(approach?heading:advice()):text,15,jump?gold:ink);
     else c.Center(454,top+4,324,text,jump?18.f:15.f,jump?gold:sheltered?mint:ink);
     c.Center(785,top+4,42,Tenths(std::max(0.f,until)),15,accent);
     c.RectFill({455,top+28,370,5},dark);
     c.RectFill({455,top+28,370*std::clamp(until/(incomingRing?1.5f:trial.duration),0.f,1.f),5},approach || jump?gold:accent);
     layoutResult.regions.push_back({bellBanner,{},false});
   }
 } else if (showTracker && s.Gate().Active()) {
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
 } else if(showTracker && showLedger) {
  using T=rpg::TideLedger;
  using Step=T::Stage;
  constexpr Color jade{.4f,.94f,.82f,1},reel{.09f,.16f,.19f,.98f};
  c.Gradient(tracker,reel,{.04f,.035f,.04f,.97f});
  c.Line(1016,194,1266,194,1,gold);
  layoutResult.regions.push_back({tracker,{},false});
  c.FitText(1027,202,184,"THE TIDE LEDGER",16,gold);
  c.Center(1211,202,45,ledger.Fighting()?std::to_string(ledger.broken)+" / 2":ledger.nearby?
    std::to_string(int(std::ceil(ledger.distance)))+" m":"F8",13,jade);
  if(ledger.Fighting()) {
    for(const auto& e:s.Combatants())if(e.id==T::buyer) {
      const Rect row{1023,225,236,35};
      const auto focus=s.TargetActor();
      if(row.Contains(drawMouseX,drawMouseY) || (focus && focus->id==e.id))c.RectFill(row,{.39f,.23f,.10f,.82f});
      c.FitText(1028,229,161,e.Name(),14,ink);
      c.Center(1194,229,57,std::to_string(int(std::ceil(e.health)))+" HP",13,gold);
      c.RectFill({1028,251,225,5},border);
      c.RectFill({1028,251,225*e.health/e.MaxHealth(),5},ledger.Shield()?jade:Color{1,.41f,.24f,1});
      layoutResult.regions.push_back({row,{Action::WatchTarget,int(T::buyer)},true});
    }
    c.Center(1028,268,225,ledger.Shield()?"Debt shield":"Shield broken",16,ledger.Shield()?gold:jade);
    c.Paragraph({1028,303,224,92},ledger.Shield()?"Bait the fire, then stand on the lit seal. Each reflected bolt breaks a bond.":
      "Survive both tides. Strike when Sevran is stunned.",15,ink,3);
    const auto color=ledger.safe?jade:Color{1,.46f,.29f,1};
    c.Frame({431,498,418,52},reel,color);
    c.Center(439,503,347,ledger.Order(),17,ink);
    c.Center(793,503,49,Tenths(ledger.Remaining())+"s",16,color);
    c.RectFill({445,532,390,6},dark);
    c.RectFill({445,532,390*ledger.Remaining()/ledger.Duration(),6},color);
  } else {
    c.FitText(1027,230,224,ledger.nearby?(ledger.hold?"Cargo seals":"Fishers' testimony"):"F8   Passage to the quay",15,jade);
    c.Paragraph({1027,259,224,64},ledger.Order(),15,ink,2);
    if(ledger.stage==Step::Evidence || ledger.stage==Step::Identify) {
      for(unsigned i=0;i<2;++i) {
        const bool known=ledger.clues&(1u<<i);
        const float y=334+32.f*i;
        c.Diamond(1034,y+8,4,5,known?gold:border);
        c.FitText(1045,y,208,known?ledger.Clue(i):"Missing clue",15,known?gold:muted);
      }
    } else if(ledger.stage==Step::Verdict) {
      c.FitText(1028,334,224,localization::Translate("West   Court")+"   "+std::to_string(315-ledger.Fine())+" "+localization::Translate("gold"),15,gold,true);
      c.FitText(1028,365,224,localization::Translate("East   Fleet")+"   "+std::to_string(180-ledger.Fine())+" + "+localization::Translate("3 doses"),15,jade,true);
    } else c.FitText(1027,370,221,"F8   Pilot's log",14,gold);
  }
 } else if(showTracker && showCutters) {
  using R=rpg::SaltCutters;
  const auto& a=cutters;
  constexpr Color jade{.38f,.97f,.73f,1},sea{.091f,.162f,.196f,.98f};
  c.Gradient(tracker,sea,{.026f,.036f,.052f,.96f});
  c.Line(1016,194,1266,194,1,gold);
  layoutResult.regions.push_back({tracker,{},false});
  c.FitText(1027,202,174,"SALT CUTTERS",16,gold);
  c.Center(1201,202,56,!a.nearby?"F8":a.Fighting()?std::to_string(a.plates)+" / 2":std::to_string(int(std::ceil(a.distance)))+" m",13,jade);
  if(a.Fighting()) {
    for(const auto& e:s.Combatants())if(e.id==R::skipper && e.health>0) {
      const Rect row{1022,224,238,32};
      if(row.Contains(drawMouseX,drawMouseY) || (s.TargetActor() && s.TargetActor()->id==e.id))c.RectFill(row,{.38f,.2f,.1f,.8f});
      c.FitText(1027,226,162,e.Name(),14,ink);
      c.FitText(1194,226,61,std::to_string(int(std::ceil(e.health)))+" HP",12,ink);
      c.RectFill({1027,248,225,4},border);
      c.RectFill({1027,248,225*e.health/e.MaxHealth(),4},a.Shield()?jade:Color{1,.35f,.19f,1});
      layoutResult.regions.push_back({row,{Action::WatchTarget,int(e.id)},true});
    }
    c.FitText(1027,267,218,a.Shield()?"Armour clasps":"Exposed",15,a.Shield()?gold:jade);
  } else {
    c.FitText(1027,231,222,a.Running() && a.Flagship()?(a.foremast?"Mainmast   2 / 2":"Foremast   1 / 2"):a.ambush?"Reef ambush":"Open pursuit",15,jade);
    if(a.stage==R::Stage::Rig || a.Running()) {
      for(unsigned i=0;i<2;++i) {
        const bool lit=a.Running()?a.Side()==i:!(a.rig&(1u<<i));
        c.Frame({1027+115.f*i,257,108,28},lit?sea:dark,lit?gold:border);
        c.Center(1027+115.f*i,261,108,i?"East gun":"West gun",14,lit?gold:muted);
      }
    } else c.FitText(1027,264,218,"F8   Sailing orders",14,ink);
  }
  c.Wrap(1027,296,225,a.nearby?ReefOrders(a):"F8   BOAT TO THE LIGHTHOUSE",14,ink,5);
  if(!a.Fighting())for(unsigned i=0;i<3;++i)c.RectFill({1027+76.f*i,400,71,4},i<a.taken?jade:i==a.taken?gold:border);
  if(a.Busy() && panel==Panel::None)ReefSight(c,a);
 } else if(showTracker && showLight) {
  using L=rpg::Lighthouse;
  using P=L::Stage;
  const auto& a=lamp;
  constexpr Color cold{.35f,.94f,.93f,1},danger{1,.35f,.19f,1},back{.15f,.19f,.24f,1};
  c.Gradient(tracker,{.108f,.145f,.184f,.97f},{.026f,.036f,.052f,.94f});
  c.Line(1016,194,1266,194,1,gold);
  layoutResult.regions.push_back({tracker,{},false});
  c.FitText(1027,202,174,"THE GLASS LIGHT",15,gold);
  c.Center(1201,202,56,!a.nearby?"F8":std::to_string(int(std::ceil(a.distance)))+" m",13,cold);
  if(a.Fighting()) {
    const bool inside=a.distance<=L::rune;
    const Color cue=inside?cold:danger;
    for(const auto& e:s.Combatants())if(e.id==L::clerk && e.health>0) {
      const Rect row{1022,224,238,32};
      if(row.Contains(drawMouseX,drawMouseY) || (s.TargetActor() && s.TargetActor()->id==e.id))c.RectFill(row,{.38f,.2f,.1f,.8f});
      c.FitText(1027,226,165,e.Name(),14,ink);
      c.FitText(1194,226,61,std::to_string(int(std::ceil(e.health)))+" HP",12,ink);
      c.RectFill({1027,248,225,4},back);
      c.RectFill({1027,248,225*e.health/e.MaxHealth(),4},a.Shield()?cold:danger);
      layoutResult.regions.push_back({row,{Action::WatchTarget,int(e.id)},true});
    }
    c.FitText(1027,265,171,inside?"Hold the light":"Reach the gold circle",15,cue);
    c.Center(1200,265,55,Tenths(a.Remaining())+"s",15,ink);
    c.RectFill({1027,288,224,6},back);
    c.RectFill({1027,288,224*a.clock/a.Period(),6},cue);
    c.Frame({1027,305,99,99},{.04f,.076f,.089f,.96f},border);
    auto mark=[](rpg::Vec2 p){return rpg::Vec2{1076+(p.x-L::centre.x)*4.26f,354-(p.z-L::centre.z)*4.26f};};
    for(int j=0;j<4;++j){
      auto p=mark(L::Focus(j*L::pi*.5f));
      c.RectFill({p.x-3,p.z-3,6,6},muted);
    }
    auto p=mark(a.Safe()),hero=mark(s.Player()),beam=mark(L::Focus(a.Angle()));
    for(int j=0;j<24;++j) {
      float t=j*L::pi/12,u=(j+1)*L::pi/12;
      c.Line(p.x+9.84f*std::sin(t),p.z+9.84f*std::cos(t),p.x+9.84f*std::sin(u),p.z+9.84f*std::cos(u),2,gold);
    }
    c.Line(1076,354,beam.x,beam.z,2,cold);
    c.RectFill({hero.x-3,hero.z-3,6,6},ink);
    c.FitText(1136,307,115,a.Shield()?"Mirrors":"Exposed",14,cold);
    if(a.Shield())c.Center(1204,308,51,std::to_string(a.shards)+" / 2",13,ink);
    c.Wrap(1136,335,115,a.Shield()?"Catch two pulses in the light.":"Strike between pulses.",13,ink,4);
  } else if(a.Guiding()) {
    const bool moving=a.voyage>0;
    const auto hue=moving || a.Aligned()?cold:a.latch>0?danger:gold;
    c.FitText(1027,236,223,moving?"Pilot turning":a.latch>0?"Missed signal":a.Aligned()?"E   FLASH NOW":"Follow the beam",16,hue);
    for(unsigned i=0;i<3;++i) {
      const float x=1031+75.f*i;
      c.Frame({x,267,65,29},i<a.moored?Color{.16f,.33f,.31f,1}:back,i==a.moored?gold:border);
      c.Center(x,272,65,std::to_string(i+1),15,i<a.moored?cold:i==a.moored?gold:muted);
    }
    c.Wrap(1027,314,222,"Press E when the beam crosses the marked buoy. Guide the ship through three turns.",14,ink,5);
    if(panel==Panel::None) {
      c.Frame({445,519,390,52},{.028f,.05f,.07f,.91f},border);
      c.Center(451,522,378,moving?"Pilot turning":a.Aligned()?"E   FLASH NOW":"Follow the beam",14,hue);
      c.RectFill({461,548,358,12},back);
      if(moving)c.RectFill({461,548,358*a.voyage/L::transit,12},cold);
      else {
        const float scale=179/L::arc;
        for(int j=-8;j<=8;++j)c.Line(640+22.f*j,548,640+22.f*j,553,1,muted);
        c.RectFill({640+scale*(a.Bearing()-L::aperture),548,2*scale*L::aperture,12},a.Aligned()?cold:gold);
        c.RectFill({638+scale*a.Beam(),543,4,22},a.latch>0?danger:Color{1,1,1,1});
      }
    }
  } else {
    const auto hint=!a.nearby?"F8   BOAT TO THE LIGHTHOUSE":a.stage==P::Search?
      (a.witness?"Orsen named a relief crew. Count the lamps above each post.":"The keeper was taken. Use the court seal on his store west of the tower."):
      a.stage==P::Repair?(a.witness?"The relief keeper hands you the lens. Fit it on the east side.":"The seal opens the store. Fit the lens on the west side."):
      a.stage==P::Ready?"Light restored. Turn the wheel on the north parapet.":a.stage==P::Landing?
      "The ship made port. Sound the bell to confront the chart forger.":"Veyr fell. Read the true and forged charts on the eastern table.";
    c.FitText(1027,235,224,a.stage>=P::Ready?"Relief ship":a.witness?"Orsen's testimony":"Court cargo seal",15,cold);
    c.Wrap(1027,265,223,hint,14,ink,5);
    if(a.witness && a.stage==P::Search) {
      c.FitText(1027,365,160,"Lamp count",14,gold);
      c.Center(1200,359,50,std::to_string(a.signal+1),20,gold);
    } else c.FitText(1027,376,218,"F8   Sailing orders",13,gold);
  }
 } else if(showTracker && showShip) {
  using H=rpg::Anchorage;
  using P=H::Stage;
  const auto& a=harbour;
  constexpr Color cold{.31f,.94f,.95f,1},danger{1,.35f,.19f,1},back{.18f,.23f,.27f,1};
  c.Gradient(tracker,{.09f,.15f,.18f,.98f},{.035f,.036f,.052f,.94f});
  c.Line(1016,194,1266,194,1,gold);
  layoutResult.regions.push_back({tracker,{},false});
  c.FitText(1027,202,176,"BLACK SAIL",15,gold);
  c.Center(1200,202,56,a.Offer()?"F8":std::to_string(int(std::ceil(a.distance)))+" m",13,cold);
  if(a.Fighting()) {
    for(const auto& e:s.Combatants())if(e.id==H::captain && e.health>0) {
      const Rect row{1022,224,238,32};
      if(row.Contains(drawMouseX,drawMouseY) || (s.TargetActor() && s.TargetActor()->id==e.id))c.RectFill(row,{.38f,.2f,.1f,.8f});
      c.FitText(1027,226,165,e.Name(),14,ink);
      c.FitText(1194,226,61,std::to_string(int(std::ceil(e.health)))+" HP",12,ink);
      c.RectFill({1027,248,225,4},back);
      c.RectFill({1027,248,225*e.health/e.MaxHealth(),4},a.Shield()?cold:danger);
      layoutResult.regions.push_back({row,{Action::WatchTarget,int(e.id)},true});
    }
    const auto mark=a.Mark(s.Player());
    const bool aligned=a.OnChain(mark);
    const auto colour=a.locked?danger:aligned?cold:gold;
    c.FitText(1027,261,165,a.locked?"LOCKED. MOVE!":aligned?"Hold for lock":a.Shield()?"Aim at a chain":"Twin shells",14,colour);
    c.FitText(1200,261,55,Tenths(a.Boundary())+"s",14,ink);
    c.RectFill({1027,284,225,6},back);
    c.RectFill({1027,284,225*std::clamp(a.Boundary()/(a.locked?a.Interval()-a.Track():a.Track()),0.f,1.f),6},colour);
    c.Frame({1027,302,99,99},{.07f,.07f,.078f,.92f},border);
    const auto chart=[](rpg::Vec2 p){return rpg::Vec2{1076+(p.x-H::centre.x)*3.56f,351-(p.z-H::centre.z)*3.56f};};
    const auto ring=[&](rpg::Vec2 p){
      const auto centre=chart(p);
      const float radius=H::blast*3.56f;
      float x=centre.x+radius,y=centre.z;
      for(int i=1;i<=20;++i) {
        const float u=centre.x+radius*std::cos(i*.3141593f),v=centre.z+radius*std::sin(i*.3141593f);
        c.Line(x,y,u,v,1.65f,colour);x=u;y=v;
      }
    };
    for(int i=0;i<2;++i){
      const auto p=chart(H::anchors[i]);
      c.Frame({p.x-4,p.z-4,8,8},a.broken&(1<<i)?back:gold,back);
    }
    ring(mark);if(!a.Shield())ring(H::Mirror(mark));
    const auto hero=chart(s.Player());
    c.RectFill({hero.x-2.5f,hero.z-2.5f,5,5},ink);
    c.FitText(1135,304,112,a.Shield()?"Chains":"Guns ready",14,cold);
    if(a.Shield())c.Center(1210,305,42,std::to_string(H::Count(a.broken))+" / 2",13,ink);
    c.Wrap(1135,330,119,a.locked?"Get out of the red circle.":!a.Shield()?"Bait Runa into the blast.":aligned?
      "Stay until the circle turns red.":"Stand on a gold ring.",13,ink,5);
  } else if(a.Timed() || a.stage==P::Holds) {
    c.FitText(1027,231,221,a.Timed()?"Transfer in progress":"Court inventory",15,ink);
    if(a.Timed()){
      c.RectFill({1027,262,224,6},back);
      c.RectFill({1027,262,224*(1-a.clock/H::transfer),6},a.clock>H::transfer*.65f?danger:cold);
      c.Center(1027,280,224,Tenths(H::transfer-a.clock)+"s",21,ink);
    }
    for(unsigned i=0;i<3;++i) {
      const float x=1031+i*75.f,y=a.Timed()?318.f:271.f;
      const bool done=a.Timed()?i==1 || (a.freed&(i?2:1)):a.freed && i==a.manifest;
      const bool next=a.Timed()?!done:a.Hold()==i;
      c.Frame({x,y,65,33},next?Color{.24f,.16f,.07f,1}:back,next?gold:border);
      c.Center(x,y+6,65,done?"-":std::to_string(i+1),17,next?gold:muted);
    }
    c.Wrap(1027,a.Timed()?359.f:322.f,222,a.Timed()?"Cut the two outer ropes with E.":"Match the brass marks from west to east. Open the lit hold with E.",14,ink,a.Timed()?3:5);
  } else {
    c.FitText(1027,234,221,a.inside?"Orsen's password":"Court inventory",15,cold);
    c.Wrap(1027,268,221,a.Offer()?"F8   BOARD THE BLACK SAIL":a.stage==P::Board?
      (a.inside?"Give Orsen's password to the sentry on the right.":"Read the court inventory at the desk on the left."):
      a.stage==P::Rally?"Both gunners are free. Ring the ship's bell at the wheel.":"The deck is clear. Launch the rescue skiff at the bow.",14,ink,5);
    c.FitText(1027,381,222,"F8   Boarding orders",13,gold);
  }
 } else if(showTracker && showToll) {
  using H=rpg::Tollhouse;
  using P=H::Stage;
  const auto& t=toll;
  constexpr Color safe{.28f,.94f,1,1},danger{1,.34f,.19f,1},back{.2f,.23f,.27f,1};
  c.Gradient(tracker,{.18f,.122f,.103f,.97f},{.037f,.037f,.054f,.94f});
  c.Line(1016,194,1266,194,1,gold);
  layoutResult.regions.push_back({tracker,{},false});
  c.FitText(1027,202,176,"BLACK TOLLHOUSE",15,gold);
  c.Center(1200,202,56,t.Offer()?"F8":std::to_string(int(std::ceil(t.range)))+" m",13,safe);
  if(t.Fighting()) {
    for(const auto& e:s.Combatants())if(e.id==H::orsen && e.health>0) {
      const Rect row{1022,224,238,32};
      if(row.Contains(drawMouseX,drawMouseY) || (s.TargetActor() && s.TargetActor()->id==e.id))c.RectFill(row,{.38f,.2f,.1f,.8f});
      c.FitText(1027,226,165,e.Name(),14,ink);
      c.FitText(1194,226,61,std::to_string(int(std::ceil(e.health)))+" HP",12,ink);
      c.RectFill({1027,248,225,4},back);
      c.RectFill({1027,248,225*e.health/e.MaxHealth(),4},danger);
      layoutResult.regions.push_back({row,{Action::WatchTarget,int(e.id)},true});
    }
    const bool guard=!t.round && t.proof==H::Proof::Warrant;
    const auto hue=guard || t.covered?safe:danger;
    c.FitText(1027,261,161,t.covered?"In cover":guard?"Guard protection":"Exposed to fire",15,hue);
    c.FitText(1200,261,56,Tenths(t.Remaining())+"s",14,ink);
    c.RectFill({1027,284,225,7},back);
    c.RectFill({1027,284,225*t.Remaining()/t.Interval(),7},hue);
    // North-up plan of the actual tower, its occlusion cone and both actors.
    constexpr float k=3.26f;
    const auto px=[](rpg::Vec2 p){return 1076+3.26f*(p.x-H::centre.x);};
    const auto py=[](rpg::Vec2 p){return 352-3.26f*(p.z-H::centre.z);};
    c.Frame({1026,302,100,100},{.044f,.042f,.04f,1});
    for(int j=0;j<4;++j) {
      auto p=H::Local(j,H::tower-1,H::offset);
      c.RectFill({px(p)-3,py(p)-3,6,6},unsigned(j)==t.round%4?danger:back);
    }
    for(int j=-9;j<=6;++j) {
      auto a=H::Local(t.round,float(j),H::offset-H::Width(float(j)));
      auto b=H::Local(t.round,float(j),H::offset+H::Width(float(j)));
      c.Line(px(a),py(a),px(b),py(b),k,j==6?gold:Color{.089f,.46f,.52f,.81f});
    }
    for(const auto& e:s.Combatants())if(e.id==H::orsen)c.RectFill({px(e.position)-3,py(e.position)-3,6,6},danger);
    c.RectFill({px(s.Player())-3,py(s.Player())-3,6,6},ink);
    c.Wrap(1133,307,119,t.covered?"Keep Orsen outside the blue wedge.":"White is you. Reach blue before the shot.",13,ink,5);
  } else if(t.Racing()) {
    c.FitText(1028,233,166,"Brake levers",15,ink);
    c.Center(1190,233,65,std::to_string(t.catches)+" / 2",15,safe);
    c.RectFill({1028,269,222,8},back);
    c.RectFill({1028,269,222*t.Escape(),8},t.catches==2?safe:danger);
    for(float u:{7.f/18,13.f/18})c.RectFill({1026+222*u,264,4,18},gold);
    c.Center(1028,289,220,Tenths(H::limit-t.clock)+"s",21,t.catches==2?safe:ink);
    c.Wrap(1028,335,219,t.catches==0?"Sprint to the west brake and pull it with E.":t.catches==1?
      "Cross the rails. Pull the east brake with E.":"Both brakes set. Wait for the lift to stop.",14,gold,4);
  } else {
    c.FitText(1027,234,222,t.proof==H::Proof::Warrant?"Warrant":t.proof==H::Proof::Witness?"Keeper's testimony":"Freight ledger",15,safe);
    if(t.stage==P::Evidence && t.proof!=H::Proof::Warrant) {
      c.RectFill({1027,276,224,6},back);
      c.RectFill({1139+(t.Beam()-H::centre.x)*12-26,272,52,14},danger);
      c.RectFill({1136+(t.Source().x-H::centre.x)*12,266,6,26},ink);
    }
    c.Wrap(1027,t.stage==P::Evidence?308.f:271.f,221,t.Offer()?"F8   PURSUE ORSEN":
      t.stage==P::Evidence?(t.Lit()?"WAIT FOR DARKNESS":t.proof==H::Proof::Warrant?"E   SHOW THE WARRANT":
        t.proof==H::Proof::Witness?"E   ASK THE KEEPER":"E   COPY THE LEDGER"):
      t.stage==P::Ready?"Start the lift with E. Get ready to sprint.":t.stage==P::Sealed?"E   CHALLENGE ORSEN":
      t.stage==P::Arrest?"E   QUESTION ORSEN":"F8   PASS SENTENCE",14,t.Lit() && t.stage==P::Evidence?danger:ink,4);
    c.FitText(1027,386,222,"F8   /   Arrest order",13,gold);
  }
 } else if(showTracker && showMill) {
  using P=rpg::SaltMill::Stage;
  const auto& m=mill;
  constexpr Color sea{.36f,.91f,.97f,1},red{1,.45f,.22f,1},dim{.25f,.32f,.33f,1};
  c.Gradient(tracker,{.086f,.149f,.163f,.98f},{.033f,.043f,.052f,.98f});
  c.Line(1016,194,1266,194,1,gold);
  layoutResult.regions.push_back({tracker,{},false});
  c.FitText(1027,202,163,"SALT MILL",15,gold);
  c.Center(1190,202,66,m.Offer()?"F8":std::to_string(int(std::ceil(m.range)))+" m",13,sea);
  if(m.Fighting()) {
    for(const auto& e:s.Combatants())if(e.id==rpg::SaltMill::radek) {
      const Rect row{1022,224,238,32};
      if(row.Contains(drawMouseX,drawMouseY) || (s.TargetActor() && s.TargetActor()->id==e.id))c.RectFill(row,{.27f,.18f,.105f,.86f});
      c.FitText(1028,226,166,e.Name(),13,m.Shield()?gold:ink);
      c.FitText(1197,226,58,std::to_string(int(std::ceil(e.health)))+" HP",12,ink);
      c.RectFill({1027,247,225,4},dim);
      c.RectFill({1027,247,225*e.health/e.MaxHealth(),4},m.Shield()?gold:red);
      layoutResult.regions.push_back({row,{Action::WatchTarget,int(e.id)},true});
    }
    const auto color=m.Latched()?sea:m.inBlast?red:gold;
    c.FitText(1027,260,167,m.Shield()?"Pressure armour":"Crossing jets",14,ink);
    c.Center(1190,260,62,std::to_string(m.broken)+" / 2",13,sea);
    c.RectFill({1027,283,225,7},dim);
    c.RectFill({1027,283,225*m.Remaining()/m.Period(),7},color);
    c.FitText(1027,298,162,m.Latched()?"Valve locked":m.onPad?"Stand still":m.Pad()==0?"Southwest valve":m.Pad()==1?"North valve":"Southeast valve",14,color);
    c.FitText(1200,298,56,Seconds(m.Remaining())+"s",14,ink);
    c.RectFill({1027,320,225,6},dim);
    if(m.hold>0)c.RectFill({1027,320,225*m.hold/rpg::SaltMill::holdTime,6},sea);
    c.Wrap(1027,338,222,m.Latched()?"Pressure reversed. You may leave the ring.":
      m.Remaining()<rpg::SaltMill::holdTime-m.hold?"Clear the red lines now!":"Hold the gold valve until the lower bar fills.",13,ink,3);
  } else {
    c.FitText(1027,234,221,m.Offer()?"F8   FOLLOW THE EVIDENCE":m.Search()?(m.signals?"Bell order":"Notches on the seal"):
      m.stage==P::Primed?"E   OPEN THE SLUICE":m.stage==P::Vault?"E   READ THE RECEIPT":
      m.stage==P::Choice?"F8   CHOOSE THE CARGO":m.nearby?"F8   RETURN TO THE INFIRMARY":"E   REPORT TO LEA",15,sea);
    if(m.Search()) {
      for(unsigned i=0;i<3;++i) {
        const bool lit=m.signals?i==m.sequence:i+1==m.Mark();
        c.Frame({1027+i*77.f,268,69,32},lit?Color{.36f,.22f,.08f,1}:Color{.056f,.08f,.09f,1});
        const float x=1027+i*77.f;
        if(lit)c.RectFill({x+6,296,57,3},gold);
        const Color tone=lit?gold:m.signals && i<m.sequence?sea:muted;
        if(m.signals)c.Center(x,273,69,std::to_string(m.Reply(i)+1),16,tone);
        else for(unsigned k=0;k<=i;++k)
          c.RectFill({x+33+10*(float(k)-i*.5f),275,3,15},lit?gold:dim);
      }
      c.Wrap(1027,316,222,m.signals?"Ring the bells in order with E. Count from the west.":"Count the brass marks on the cases. Press E to open one.",13,ink,4);
    } else {
      c.Wrap(1027,269,222,m.Offer()?(m.signals?"Keeper's testimony":"Sealed log"):m.stage==P::Primed?"Reverse two jets. Stand on a lit valve until it turns blue.":
        m.stage==P::Vault?"Look under the wheel on the north bank.":m.stage==P::Choice?"One case. Two lives or one warrant.":m.HasMedicine()?"Two doses   /   80 HP each":"The seal is intact.",14,ink,4);
    }
    c.FitText(1027,387,221,"F8   /   Mill contract",13,gold);
  }
 } else if(showTracker && showQuay) {
  using Q=rpg::DrownedQuay;
  using P=Q::Stage;
  const auto& q=quay;
  constexpr Color sea{.36f,.91f,.97f,1},rust{1,.45f,.22f,1},dim{.25f,.32f,.33f,1};
  c.Gradient(tracker,{.083f,.158f,.188f,.98f},{.024f,.042f,.066f,.97f});
  c.Line(1016,194,1266,194,1,gold);
  layoutResult.regions.push_back({tracker,{},false});
  c.FitText(1027,202,160,"DROWNED QUAY",15,gold);
  c.Center(1190,202,66,q.Offer()?"F8":q.Fighting()?std::to_string(q.alive)+" / "+std::to_string(q.Crew()):Tenths(q.range)+"m",13,ink);
  if(q.Fighting()) {
    for(const auto& e:s.Combatants())if(Q::Member(e.id) && e.health>0) {
      const Rect row{1022,222+32.f*(e.id-Q::first),238,31};
      if((s.TargetActor() && s.TargetActor()->id==e.id) || row.Contains(drawMouseX,drawMouseY))
        c.RectFill(row,{.25f,.18f,.109f,.92f});
      c.FitText(1028,row.y+3,166,e.Name(),13,e.exposed>0?sea:ink);
      c.FitText(1197,row.y+3,58,std::to_string(int(std::ceil(e.health)))+" HP",12,ink);
      c.RectFill({1027,row.y+23,225,4},dim);
      c.RectFill({1027,row.y+23,225*e.health/e.MaxHealth(),4},e.exposed>0?sea:rust);
      layoutResult.regions.push_back({row,{Action::WatchTarget,int(e.id)},true});
    }
    // Read from west to east regardless of camera orbit. The marker
    // tracks the player's actual position up to the wave contact.
    const auto pos=[](float x){return 1139+11*(x-Q::centre.x);};
    c.RectFill({1029,297,220,12},dim);
    c.RectFill({pos(q.Gap()-Q::halfGap),297,22*Q::halfGap,12},sea);
    const float x=pos(s.Player().x);
    c.Line(x,291,x,315,3,ink);
    c.FitText(1027,319,224,(q.contacts&1)?"Breaker passed":q.safe?"Hold the blue lane":"Find the gap in the surf",15,q.safe?sea:gold);
    c.Wrap(1027,344,224,q.beacon?"The tower hits guards caught in the wave.":"Lead Veles into the crest to break his guard.",13,ink,2);
    c.FitText(1027,386,223,fever.thunder?"Thunder   /   Expose guards":"Refuge   /   Heal in the gap",13,sea);
  } else if(q.Crossing()) {
    c.FitText(1027,232,222,q.beacon?"Signal tower":"Tidal flats",16,sea);
    for(unsigned j=0;j<3;++j) {
      c.RectFill({1028+j*77.f,260,69,5},j<q.links?sea:j==q.links?gold:dim);
      c.Center(1028+j*77.f,269,69,std::to_string(j+1),13,j==q.links?gold:ink);
    }
    c.RectFill({1028,298,222,9},dim);
    if(q.beacon) {
      const auto gauge=[](float angle){return 1139+(angle+1.31f)*166;};
      c.RectFill({gauge(Q::Bearing(Q::stakes[q.links])-.139f),298,46,9},gold);
      const float beam=gauge(q.Sweep());
      c.Line(beam,292,beam,313,3,sea);
    } else {
      c.RectFill({1028,298,222*Q::ebb/Q::period,9},sea);
      const float tide=1028+222*q.tide/Q::period;
      c.Line(tide,292,tide,313,3,ink);
      c.Line(1028+222*Q::crest/Q::period,296,1028+222*Q::crest/Q::period,309,2,rust);
    }
    c.FitText(1027,320,222,q.beacon?(q.atTower?(q.Aligned()?"E   FLASH THE MIRROR":"WAIT FOR THE LIGHT"):"Reach the tower to the east"):
      q.Low()?"Low tide   /   Cut the chain":q.safe?"High tide   /   Sheltered":"High tide   /   Find a ring",14,q.safe || q.Aligned()?sea:gold);
    c.Wrap(1027,347,222,q.beacon?"Press E at the tower when the moving line enters the gold band.":
      "Follow the gold ring. Wait inside a ring before the white line reaches red.",13,ink,3);
  } else {
    c.FitText(1027,233,223,q.Offer()?"Lea's chart":q.stage==P::Survey?"The wreck":q.stage==P::Chart?"Two approaches":
      q.stage==P::Ready?"The capstan":q.stage==P::Rescue?"The cage":q.beacon?"Keeper's testimony":"Sealed log",15,sea);
    c.Wrap(1027,261,222,q.Offer()?"Open F8 at the infirmary or in Dawnwatch to take the northern road.":
      q.stage==P::Survey?"Look for the broken mast. Read the marks on the wreck with E.":
      q.stage==P::Chart?"Open F8 beside the wreck. Choose the chains or the tower.":
      q.stage==P::Ready?"Press E at the brass wheel. Stay within the outer ring and dodge each wave.":
      q.stage==P::Rescue?"Free the keeper with E at the cage on the north pier.":
      "Take the coach back in F8 and give Lea the evidence at the cot.",14,ink,5);
    c.FitText(1027,358,223,q.Report()?std::to_string(q.Reward())+" gold":"190 XP",14,gold);
    button({1023,383,237,24},"F8   Orders and travel",Action::Dispatch);
  }
 } else if(showTracker && showFever) {
  const auto& f=fever;
  using F=rpg::FeverWard;
  using Phase=F::Phase;
  constexpr Color blue{.47f,.91f,1,1},coral{1,.39f,.24f,1},quiet{.59f,.53f,.46f,1};
  c.Gradient(tracker,{.122f,.11f,.174f,.98f},{.028f,.031f,.063f,.96f});
  c.Line(1016,194,1266,194,1,gold);
  layoutResult.regions.push_back({tracker,{},false});
  c.FitText(1027,202,152,"FALSE CALL",15,gold);
  c.Center(1182,202,74,f.Fighting()?std::to_string(f.Count())+" / 3":f.Offer()?"F8":Tenths(f.range)+"m",13,ink);
  if(f.Fighting()) {
    float exposed=0;
    for(const auto& e:s.Combatants())if(e.id==F::miron) {
      exposed=e.exposed;
      const Rect row{1022,222,238,34};
      if((s.TargetActor() && s.TargetActor()->id==e.id) || row.Contains(drawMouseX,drawMouseY))
        c.RectFill(row,{.25f,.18f,.109f,.92f});
      c.FitText(1028,227,166,e.Name(),13,ink);
      c.FitText(1197,227,58,std::to_string(int(std::ceil(e.health)))+" HP",12,ink);
      c.RectFill({1027,247,225,5},quiet);
      c.RectFill({1027,247,225*e.health/e.MaxHealth(),5},f.Tether()?blue:coral);
      layoutResult.regions.push_back({row,{Action::WatchTarget,int(e.id)},true});
    }
    if(f.Duel()) {
      const Color accent=exposed>0?blue:gold;
      c.FitText(1027,261,183,exposed>0?"Miron exposed  +25%":"Draw him into the echo",13,accent);
      if(exposed>0)c.FitText(1217,261,38,Tenths(exposed),13,ink);
      c.RectFill({1027,281,225,4},quiet);
      if(exposed>0)c.RectFill({1027,281,225*std::min(1.f,exposed/4.5f),4},accent);
    } else for(int i=0;i<3;++i) {
      const float x=1027+76.f*i;
      const Color shade=f.Broken(i)?quiet:i==f.aligned?blue:gold;
      c.Center(x,263,72,i==0?"West":i==1?"North":"South",12,shade);
      c.RectFill({x,281,72,4},shade);
    }
    const Color signal=f.locked?(f.inside?coral:blue):f.aligned>=0?blue:gold;
    const char* hint=f.locked?(f.inside?(f.Duel()?"LEAVE THE ECHO":"SIDESTEP NOW"):"CLEAR OF THE STRIKE"):
      f.Duel()?"Echo gathering":f.aligned>=0?"Bell aligned":"Aim through a bell";
    if(showSignal) {
      c.FitText(1027,297,156,"Current bounty",14,gold);
      c.FitText(1188,297,66,std::to_string(f.Reward())+" gold",13,ink);
    } else {
      c.FitText(1027,297,186,hint,14,signal);
      c.FitText(1217,297,38,Tenths(f.timer),14,ink);
    }
    c.RectFill({1027,318,225,6},quiet);
    c.RectFill({1027,318,225*f.timer/f.Period(),6},signal);
    c.RectFill({1027+225*f.LockTime()/f.Period(),315,2,12},ink);
    c.Wrap(1027,335,222,f.locked && !f.inside?"Stay clear until impact.":
      f.Duel()?"Draw Miron into the echo. Leave the circle after it turns red.":
      f.locked?"The beam is fixed. Step out of its path before impact.":f.aligned>=0?
      "Keep still until the beam turns red. Then step aside.":"Stand in a gold ring beyond a bell. Attacks cannot pierce the ward.",13,ink,4);
    c.FitText(1027,393,224,f.thunder?"Thunder   /   42 damage":"Refuge   /   28 health",12,gold);
  } else {
    const char* heading=f.Offer()?"The missing signature":f.phase==Phase::Witness?"The driver's testimony":
      f.phase==Phase::Patient?"The fever ward":f.phase==Phase::Counsel?"The tuning fork":f.Report()?"Silence at last":"The western bell";
    c.FitText(1027,235,226,heading,15,blue);
    const char* tip=f.Offer()?"Read the manifest in F8. The driver remembers the false signal.":
      f.phase==Phase::Witness?"Find the rescued driver at the south barricade. Ask about the order with E.":
      f.phase==Phase::Patient?"Take the infirmary coach in F8. Talk to Lea at the cot east of the wagon.":
      f.phase==Phase::Counsel?"Choose Refuge or Thunder in F8 near the cot. You can retune before the fight.":
      f.Report()?"Return the tuning fork to Lea. Look for her at the cot.":"Walk east and press E inside the ring beyond the western bell.";
    c.Wrap(1027,266,222,tip,14,ink,5);
    c.FitText(1027,357,223,f.Report()?std::to_string(f.Reward())+" gold":"170 XP",14,gold);
    button({1023,383,237,24},"F8   Orders and travel",Action::Dispatch);
  }
 } else if(showTracker && showWagon) {
  using D=rpg::DawnTrail;
  const auto& d=wagon;
  constexpr Color clear{.45f,.91f,.88f,1},warn{1,.48f,.26f,1};
  c.Gradient(tracker,{.127f,.154f,.164f,.97f},{.041f,.035f,.031f,.97f});
  layoutResult.regions.push_back({tracker,{},false});
  c.Line(1016,194,1266,194,1,gold);
  c.FitText(1027,202,156,"DAWN TRAIL",15,gold);
  c.Center(1187,202,69,d.Offer()?"F8":Tenths(d.range)+"m",13,ink);
  if(d.Escort() || d.Report()) {
    c.FitText(1027,227,151,"Medicine cases",14,ink);
    c.FitText(1204,227,52,std::to_string(d.Stock())+" / 3",14,gold);
    for(unsigned i=0;i<D::forks;++i)
      c.RectFill({1027.f+float(i)*76.f,250,72,6},(d.broken&(1u<<i))?warn:i<d.leg?clear:Color{.41f,.34f,.23f,1});
    if(d.Report()) {
      c.Wrap(1027,271,222,"The driver is resting by the gate. Report to the scout for your pay.",14,ink,4);
      c.FitText(1027,357,225,std::to_string(d.Reward())+" gold",14,gold);
    } else if(d.Choosing()) {
      for(int i=0;i<2;++i) {
        const float x=1025+i*116.f;
        const Color tone=d.NeedBrake(d.leg,i)?warn:clear;
        if(d.pad==i)c.RectFill({x,264,111,45},{.27f,.23f,.16f,1});
        c.Center(x,265,111,i?"East plate":"West plate",13,ink);
        c.Center(x,287,111,d.NeedBrake(d.leg,i)?"Spring":"Clear lane",13,tone);
      }
      c.Wrap(1027,315,225,"Press E on either plate. On red, stay until the driver arrives.",13,ink,4);
    } else {
      const auto tone=d.Armed() && !d.Holding()?warn:clear;
      c.FitText(1027,268,168,d.leg==D::forks?"To the gate":"Driver approaching",14,ink);
      c.FitText(1209,268,49,Tenths(d.Duration()-d.elapsed),14,gold);
      c.RectFill({1027,290,224,6},{.26f,.2f,.14f,1});
      c.RectFill({1027,290,224*d.elapsed/d.Duration(),6},gold);
      if(d.Armed()) {
        c.FitText(1027,307,222,d.Holding()?"STAY ON THE PLATE":"RETURN TO THE PLATE",14,tone);
        c.RectFill({1027,331,224,6},{.26f,.14f,.12f,1});
        c.RectFill({1027,331,224*d.pressure/D::brakeTime,6},tone);
        c.FitText(1027,348,225,"The brake takes 0.85 s to lock",13,ink);
      } else c.Wrap(1027,311,222,"Clear path. Keep close to the driver.",14,clear,3);
    }
  } else if(d.Fighting()) {
    c.FitText(1027,227,223,"Pillagers at the wreck",14,warn);
    int index=0;
    for(const auto& a:s.Combatants())if(D::Member(a.id) && a.health>0) {
      const float y=256+index++*33.f;
      const Rect row{1022,y-4,238,31};
      if((s.TargetActor() && s.TargetActor()->id==a.id) || row.Contains(drawMouseX,drawMouseY))
        c.RectFill(row,{.24f,.19f,.11f,.91f});
      c.FitText(1027,y,162,a.Name(),13,ink);
      c.FitText(1194,y,60,std::to_string(int(std::ceil(a.health)))+" HP",12,ink);
      c.RectFill({1027,y+19,225*a.health/a.MaxHealth(),4},a.exposed>0?clear:warn);
      layoutResult.regions.push_back({row,{Action::WatchTarget,int(a.id)},true});
    }
    c.Wrap(1027,328,222,d.CanSpring()?"Pull the rope with E when a pillager enters the amber ring.":
      "Blue bars mark exposed enemies. Click a name to target.",13,clear,4);
  } else {
    const char* title=d.Offer()?"Missing at first light":d.Searching()?(d.mirrors?"Gate mirrors":"Wheel tracks"):
      d.phase==D::Phase::Found?"The hidden camp":"The wounded driver";
    c.FitText(1027,230,222,title,15,clear);
    const unsigned count=d.mirrors?2:3;
    if(d.Searching())for(unsigned i=0;i<count;++i) {
      const bool read=d.mirrors?(d.reads&(1u<<i))!=0:d.reads>i;
      c.RectFill({1027+i*(228.f/count),257,228.f/count-4,6},read?clear:Color{.37f,.27f,.17f,1});
    }
    c.Wrap(1027,277,224,d.Offer()?"The medicine wagon never arrived. Choose how to find it at the scout's table.":
      d.Searching()?(d.mirrors?"Use E at both mirrors. The beams will reveal the camp and blind the guards.":
        d.reads==0?"Check the ruts beyond the lamps. Press E at the red cloth.":
        d.reads==1?"Follow the ruts west. Examine the broken wheel with E.":"Find the leather satchel. Read the snare diagram with E."):
      d.phase==D::Phase::Found?"Approach the wreck. Watch for two pillagers.":"Stand beside the wounded driver and press E to lift him up.",14,ink,5);
  }
  button({1023,383,237,24},"F8   Orders and travel",Action::Dispatch);
 } else if(showTracker && showVigil) {
  using V=rpg::LastVigil;
  const auto& v=vigil;
  constexpr Color cold{.39f,.9f,1,1},hot{1,.38f,.17f,1};
  const Color signal=v.armed?cold:v.Open()?gold:hot;
  c.Gradient(tracker,{.094f,.127f,.17f,.97f},{.027f,.032f,.052f,.95f});
  layoutResult.regions.push_back({tracker,{},false});
  c.Line(1016,194,1266,194,1,gold);
  c.FitText(1027,202,156,"LAST VIGIL",15,gold);
  c.Center(1187,202,69,v.InField()?std::to_string(v.shots)+" / 7":v.Offer()?"F8":Tenths(v.range)+"m",13,ink);
  for(int i=0;i<2;++i) {
    const float x=1026+120.f*i;
    const auto col=v.Lane()==i?signal:v.light[i]?ink:muted;
    c.FitText(x,226,106,i?"East lamp":"West lamp",13,col);
    for(int k=0;k<V::full;++k)c.RectFill({x+36*k,245,33,6},k<v.light[i]?col:Color{.28f,.19f,.14f,1});
  }
  if(v.InField()) {
    const bool lull=v.phase==V::Phase::Lull;
    const char* hint=lull?"Regroup":!v.Incoming()?"Finish the raiders":v.armed?"Mirror locked":
      v.CanCounter()?"E   REFLECT THE SHELL":v.Lane()?"East under fire":"West under fire";
    c.FitText(1027,260,183,hint,14,v.Incoming()?signal:gold);
    if(v.remaining>0) {
      c.FitText(1215,260,40,Tenths(v.remaining),14,ink);
      const float len=225.f/(lull?V::rest:v.Interval());
      c.RectFill({1027,281,225,5},{.23f,.15f,.11f,1});
      c.RectFill({1027,281,len*v.remaining,5},lull?cold:signal);
      if(!lull)c.RectFill({1027+len*V::window,278,2,11},gold);
    }
    c.FitText(1027,292,88,"Oil charges",12,cold);
    c.FitText(1116,292,16,std::to_string(v.oil),13,cold);
    c.FitText(1142,292,90,"Repair kits",12,gold);
    c.FitText(1237,292,16,std::to_string(v.repairs),13,gold);
    unsigned rowIndex=0;
    for(const auto& a:s.Combatants())if(V::Member(a.id) && a.health>0) {
      const float y=316+30.f*rowIndex++;
      const Rect row{1022,y-3,238,28};
      if((s.TargetActor() && s.TargetActor()->id==a.id) || row.Contains(drawMouseX,drawMouseY))
        c.RectFill(row,{.24f,.19f,.11f,.91f});
      c.FitText(1027,y,154,a.Name(),12,ink);
      c.FitText(1185,y,70,std::to_string(int(std::ceil(a.health)))+" HP",12,ink);
      c.RectFill({1027,y+18,225*a.health/a.MaxHealth(),3},a.exposed>0?cold:hot);
      layoutResult.regions.push_back({row,{Action::WatchTarget,int(a.id)},true});
    }
    if(!rowIndex)c.Wrap(1027,317,222,lull?"Repair a damaged lamp with E before the captain arrives.":
      "The road is clear. Guard the lamps until the volley ends.",13,ink,3);
    c.FitText(1027,385,226,v.CanRepair()?"E   REBUILD THE LAMP":v.armed?"Mirror locked. Keep fighting.":
      v.Incoming()?"Gold ring   /   E to reflect":"Keep one flame alive",13,gold);
  } else {
    c.Wrap(1027,267,222,v.Offer()?"The last convoy rides at night. Choose provisions in F8. No crates are required.":
      v.Report()?"Both volleys are over. Report to the scout by the standard.":v.phase==V::Phase::Failed?
      "Fresh stores are ready. Light the brazier to retry or change supplies with F8.":
      "Light the brazier between the gateposts. Step into a marked ring and press E when it turns gold.",14,ink,5);
    c.FitText(1027,359,224,v.Report()?(v.atScout?"E   REPORT TO THE SCOUT":"Follow the gold mark"):
      v.Ready() && v.atHearth?"E   LIGHT THE BRAZIER":"Keep one flame alive",13,gold);
    button({1023,383,237,24},"F8   Orders and travel",Action::Dispatch);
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
    w.alarm>0 && w.lanterns.Paid() && !w.lanterns.diversionUsed?"Iva can prevent one alarm.":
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
  if(dispatchButton)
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
   const auto& scout=s.Watch().rescue.wolf;
   const bool leading=hasWaypoint && scout.guiding && navigation_.Status()==NavigationRoute::State::Travelling;
   c.FitText(1058,footer,196,leading?(scout.waiting?"Iskra is waiting":"Follow Iskra"):
     hasWaypoint?"Route to waypoint":"Route to objective",11,leading?Color{.43f,.91f,.81f,1}:tint);
   c.FitText(1058,footer+16,196,navigation_.Status()==NavigationRoute::State::Arrived?"Destination reached":
     navigation_.Status()==NavigationRoute::State::Unreachable?routeHint:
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
 if(showRehearsal) {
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
 const bool canPlace=editingSpells && s.Level()>=rpg::SpellLevel(selectedSpell) && FreeBinding(selectedSpell,s.Class())>=0;
 int pointedSpell=-1,offerSlot=-1,offerSpell=-1;
 const auto drawHotbars=[&]() {
 HudSection section(c,layoutResult.regions,drawMouseX,drawMouseY,actionTransform);
 // Gaps and ornament belong to the dock too: dropping between two cells
 // must not be mistaken for removing the spell into the world.
 layoutResult.regions.push_back({{328,592,624,118},{},false});
 c.Window({344,648,592,62}); c.Scroll(329,676,-1,1.5f); c.Scroll(951,676,1,1.5f);
 c.Window({344,592,592,57});
 if(showInvoke) {
   const auto& mark=s.Engraving();
   const auto& call=mark.call;
   const auto tint=RuneTint(mark.kind);
   const bool hover=invokeButton.Contains(drawMouseX,drawMouseY);
   const bool ready=!*s.InvocationStatus();
   const float x=invokeButton.x,y=invokeButton.y;
   c.Frame(invokeButton,dark,hover?gold:call.Ready()?tint:border);
   if(ready) {
     const float pulse=.5f+.5f*std::sin(time*5);
     c.Gradient({x+3,y+3,60,66},{tint.x,tint.y,tint.z,.18f+.27f*pulse},dark);
     for(int i=0;i<4;++i) {
       const float a=time*1.76f+i*1.5707963f;
       c.Diamond(x+33+27*std::cos(a),y+31+27*std::sin(a),2,3+pulse,tint);
     }
   }
   RuneMedal(c,x+33,y+31,22,mark.kind,time,ready || hover);
   if(call.cooldown>0) {
     c.Oval(x+33,y+31,21,21,{.01f,.01f,.02f,.77f});
     c.Center(x+9,y+21,48,Tenths(call.cooldown),16,ink);
   }
   c.Frame({x+2,y+2,16,18},dark,ready?gold:border);
   c.Center(x+2,y+2,16,"T",13,ready?gold:ink);
   if(call.pending) {
     // The first glow travels towards the next contact. Diamonds count
     // actual pulses still to come, independently of a newly banked charge.
     const auto interval=mark.kind==rpg::Rune::Ember?rpg::Invocation::fall:
       mark.kind==rpg::Rune::Storm?(call.count?rpg::Invocation::bolt:.12f):
       (call.count?rpg::Invocation::beat:.08f);
     for(int j=0;j<call.pending;++j)
       c.Diamond(x+33+11.f*(j-(call.pending-1)*.5f),y+58,3,3,tint);
     c.RectFill({x+6,y+65,54*(1-call.next/interval),3},tint);
   } else if(call.stored>0) {
     c.RectFill({x+6,y+65,54*call.stored/rpg::Invocation::bank,3},tint);
     c.Center(x+3,y+50,60,Tenths(call.stored)+"s",12,ready?ink:tint);
   } else c.Center(x+3,y+53,60,"F4",11,muted);
   layoutResult.regions.push_back({invokeButton,{Action::Invoke,int(statusTips.size())},ready});
   const auto& aim=s.InvocationAim();
   if(aim.valid) {
     c.Frame({x+39,y+2,25,18},dark,aim.targets>=2?gold:tint);
     c.Center(x+39,y+3,25,std::to_string(aim.targets),12,aim.targets>=2?gold:ink);
     c.Frame({x+3,y+34,16,16},dark,previewHeld?gold:border);
     c.Center(x+3,y+33,16,"V",12,previewHeld?gold:ink);
   }
   const auto action=aim.valid?localization::Translate("Targets now")+"  "+std::to_string(aim.targets)+
      ".  "+localization::Translate("Press T or click to invoke."):localization::Translate(s.InvocationStatus());
   statusTips.push_back({localization::Translate(rpg::Invocation::Name(mark.kind)),
     localization::Translate(InvocationRule(mark.kind))+" "+action+" "+localization::Translate("Hold V to preview."),
     InvocationPower(mark.kind,s.HeavyDamage(),s.MaxHealth())});
 }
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
  // Mark the actual bound slot that can spend the sequence. Utility buttons
  // and secondary damage never qualify, even when moved onto a numbered key.
  if(combatLayout && !dragging_ && ready && (i==0 || i==1 || i>=5) &&
     s.TargetActor() && !s.TargetActor()->warded) {
    const auto& mark=s.Engraving();
    const bool ember=mark.kind==rpg::Rune::Ember && mark.charges && i!=mark.previous;
    const bool storm=mark.kind==rpg::Rune::Storm && mark.charges && mark.Moved(s.Player(),s.TargetActor()->id);
    if(ember || storm || mark.retort>0) {
      auto tint=RuneTint(mark.kind);
      const bool spend=!ember || mark.charges==2;
      tint.w=spend?.82f+.15f*std::cos(7*time):.57f;
      if(spend)c.Outline({x+1,y+1,52,49},tint,1.8f);
      c.Diamond(x+46,y+9,6,7,dark);
      c.Diamond(x+46,y+9,4,5,tint);
      c.Diamond(x+46,y+9,1,3,ink);
    }
  }
  if(i==4) c.Center(x+32,y+32,18,std::to_string(s.Potions()+fieldMedicine),12,fieldMedicine?gold:ink);
  // A dark key plate keeps the binding legible over bright spell artwork.
  const float keyWidth=slotIndex<10?14.f:42.f;
  c.Gradient({x+3,y+2,keyWidth,13},{.015f,.014f,.012f,.94f},{.04f,.03f,.02f,.65f});
  c.Text(x+5,y+1,BindingLabel(slotIndex),slotIndex<10?13.f:11.f,{1,.94f,.76f,1});
  if(editingSpells && !dragging_) {
    if(rpg::ValidSpell(i) && s.Level()<rpg::SpellLevel(i)) {
      c.Gradient({x+3,y+29,48,18},{.03f,.02f,.01f,.77f},{.03f,.02f,.01f,.95f});
      c.Center(x+4,y+31,46,"Level "+std::to_string(rpg::SpellLevel(i)),12,ink);
    }
    if(i>=0 && i==pointedSpell) {
      c.Outline({x+1,y+1,52,49},{.40f,.93f,.83f,1},2);
      c.Line(x+6,y+48,x+48,y+48,2,{.65f,1,.91f,1});
    } else if(i<0 && slotIndex==offerSlot && offerSpell>=0) {
      AbilityArtwork(c,{x+10,y+14,34,34},offerSpell,s.Class(),.69f);
      c.Outline({x+1,y+1,52,49},gold,1.6f);
    } else if(i==selectedSpell) {
      c.Outline({x+1,y+1,52,49},gold,2);
      c.Line(x+4,y+48,x+50,y+48,2,gold);
    } else if(i<0 && canPlace) {
      c.Center(x+2,y+13,50,"+",21,hover?gold:muted);
      if(hover)c.Outline(rect,gold,2);
    }
  }
  if(dragging_ && dragSpell_>=0 && hover) {
    c.Outline({x+1,y+1,52,49},{.95f,.79f,.41f,1},2);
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
  layoutResult.regions.push_back({rect,{Action::Hotbar,slotIndex},editingSpells?(i>=0 || canPlace):
    ready || (!CapturesMovement() && s.CanBufferAttack(i))});

 }
 };
 if(!editingSpells)drawHotbars();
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
 if(waiting && panel==Panel::None && !inventoryOpen) {
   const auto tint=ratedColor(rpg::TrophyItem(firstReward));
   c.Oval(1090,674,10,10,dark); c.Ring(1090,674,10,tint);
   c.Center(1081,666,18,std::to_string(waiting),12,tint);
   layoutResult.regions.push_back({{1080,664,20,20},{Action::Trophies},true});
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
  c.FitText(x+14,y+31,w*.62f,std::string(receipt?"Searched remains: ":"Within reach: ")+std::to_string(shown.bodies),11,lootTint(muted));
  if(shown.ore)c.FitText(x+w*.68f,y+30,w*.32f-12,localization::Translate("Ore")+" +"+std::to_string(shown.ore),12,lootTint(gold));
  c.Oval(x+26,y+65,8,8,lootTint(gold));c.Ring(x+26,y+65,5,lootTint(border),1);
  c.FitText(x+42,y+57,w*.46f-42,(receipt?"+":"")+std::to_string(shown.gold)+" gold",13,lootTint(ink));
  Icon(c,{x+w*.48f,y+50,30,30},Item::Potion,alpha);
  c.FitText(x+w*.48f+36,y+57,w*.52f-48,(receipt?"+":"")+std::to_string(shown.potions)+" potions",13,lootTint(ink));
  layoutResult.regions.push_back({box,{},false});
  if(nearbyLoot.bodies) {
   button({x+12,y+91,w-24,27},receipt && shown.blocked?"Collect remaining spoils":"Collect all nearby spoils",Action::CollectLoot);
   if(receipt && shown.blocked)c.FitText(x+14,y+78,w-28,"Left on remains: "+std::to_string(shown.blocked),10,{1,.67f,.35f,1});
  } else if(shown.pending)c.FitText(x+14,y+96,w-28,"Bag full. Collect from I / Trophies.",12,lootTint(gold));
  else if(shown.equipment) {
    const auto q=lootTint(ratedColor(shown.best));
    Icon(c,{x+14,y+88,25,25},shown.best,alpha,s.Class());
    c.Outline({x+14,y+88,25,25},q);
    c.FitText(x+46,y+92,w-58,std::string(s.ItemDefinition(shown.best).name)+(shown.equipment>1?"  +"+std::to_string(shown.equipment-1):""),14,q);
  } else c.FitText(x+14,y+96,w-28,shown.blocked?"Unclaimed spoils remain":shown.gold || shown.potions?"Stored in your bag and purse":"No additional spoils",11,lootTint(muted));
 }
 c.Text(22,695,"WASD Move   LMB View   RMB Turn   F11 Display",11,muted);
 // The live hunt banner knows if the player has reached shelter or already
 // crossed the wave. Never echo the stale phase-start order below it.
 if (!characterOpen && panel!=Panel::Quest && panel!=Panel::Build &&
     !(showTracker && showTusker && ((tusker.Active() && s.Message()==tusker.Order()) ||
       (snare.Active() && s.Message()==snare.Cue()))))
   c.Wrap(22,614,std::min(385.f,actionTransform.X(328)-34),s.Message(),14,ink,3);
 if (panel==Panel::None && s.Health()>0) {
  if (showInteractionPrompt) {
   c.Frame({640-promptWidth/2,promptY,promptWidth,27});
   c.Center(648-promptWidth/2,promptY+5,promptWidth-16,interactionPrompt,14,gold);
  }
  if (s.Channeling()) {
    HudSection section(c,layoutResult.regions,drawMouseX,drawMouseY,castTransform);
    c.RectFill({470,586,340,3},border); c.RectFill({470,586,340*s.ChannelProgress(),3},blue);
  }
 }

 // Independent side windows: no world dimming, keyboard movement remains live.
 if (characterOpen) {
  HudSection sheet(c,layoutResult.regions,drawMouseX,drawMouseY,{1,0,sheetOffsetY});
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
  if(fitting.Trying(clothes.Worn(rpg::GearSlot::Head)))appearance.hideHelm=false;
  if(fitting.Trying(clothes.Worn(rpg::GearSlot::Back)))appearance.hideCloak=false;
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
  const auto remaining=s.Level()==rpg::levelCap?localization::Translate("Max level"):
    localization::Translate("XP left")+"  "+std::to_string(s.NextLevelExperience()-s.Experience());
  c.Center(310,469,120,remaining,14,ink,true);
  c.Line(314,490,426,490,1,border);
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
  if(panel==Panel::None) {
   button({1010,223,91,25},localization::Translate("Trophies")+(waiting?"  ("+std::to_string(waiting)+")":""),Action::Trophies);
   if(waiting)c.Diamond(1011,235,3,5,ratedColor(rpg::TrophyItem(firstReward)));
   button({1105,223,64,25},"Forge",Action::ForgeWindow,0,!s.Gate().pair.Active());
   if(forgeOpen || trophiesOpen)c.Line(forgeOpen?1110.f:1015.f,246,forgeOpen?1164.f:1096.f,246,2,gold);
  } else c.Text(1013,231,"BELONGINGS",11,gold);
  button({1173,223,79,25},"Sort",Action::InventoryChange,0,!s.Gate().pair.Active());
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
  c.FitText(1056,475,190,layoutResult.selected==Item::None?"Select an item":info.name,13,ratedColor(layoutResult.selected));
  c.FitText(1056,494,190,layoutResult.selected==Item::None?"Inspect your belongings":ratedLabel(info),11,muted);
  c.Line(1017,510,1247,510,1,{.37f,.40f,.24f,1});
  std::string detail=info.description;
  if(info.slot!=rpg::GearSlot::None) {
    const auto summary=SummarizeItem(s,layoutResult.selected);
    detail=summary.stats+"\n"+summary.comparison;
  }
  if(layoutResult.selected==Item::None) detail="Click a slot to inspect. Drag gear to equip or right-click to use.";
  if(s.Gate().pair.Active() && layoutResult.selected!=Item::Potion)detail="Loaned equipment is fixed until you leave.";
  c.Wrap(1018,518,230,detail,11,ink,3);
  const int count=layoutResult.selectedBag>=0?s.Items().Bag()[layoutResult.selectedBag].count:0;
  const bool split=count>1 && s.Items().UsedSlots()<rpg::Inventory::capacity && s.Health()>0 && !s.Gate().pair.Active();
  if (panel==Panel::Merchant) {
   const rpg::TradeCommand sale{rpg::TradeAction::Sell,layoutResult.selected,layoutResult.selectedBag};
   button({1011,574,132,27},s.Items().Invested(layoutResult.selected)?"Recover ore first":Equipped(s,layoutResult.selected)?"Unequip to sell":layoutResult.selectedBag<0?"Select bag item":"Sell one "+std::to_string(rpg::SellPrice(layoutResult.selected))+" g",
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

 if(inventoryOpen && forgeOpen && panel==Panel::None) {
   blockWindow(WindowBounds(Panel::Merchant));
   const auto& bag=s.Items();
   const auto item=layoutResult.selected;
   const auto budget=s.ForgeResources();
   const int spent=bag.TotalInvested();
   const auto info=s.ItemDefinition(item);
   const auto current=bag.Tempering(item);
   const bool gear=info.slot!=rpg::GearSlot::None;
   const auto plan=bag.Quote(item,forgeStyle,budget,forgeGrade);
   const bool retemper=plan.next.steps && plan.next.steps==current.steps;
   const auto refund=bag.Quote(item,rpg::Temper::None,budget);
   c.Banner({487,116,472,35},"Frontier forge",20);
   button({939,157,24,24},"X",Action::ForgeWindow);
   c.FitText(494,161,192,localization::Translate("Available ore")+"   "+std::to_string(budget.earned-spent)+" / "+std::to_string(budget.earned),15,gold);
   c.FitText(704,161,229,localization::Translate("Unlocked")+"   "+localization::Translate(rpg::QualityName(budget.limit)),14,GradeColor(budget.limit));
   for(int i=0;i<rpg::Inventory::gearCount;++i) {
     const auto worn=bag.Worn(rpg::GearSlot(i));
     slot({491+47.f*i,189,41,41},worn,worn!=Item::None && item==worn,-1,i);
   }
   c.Frame({490,238,466,52},dark);
   if(gear) {
     Icon(c,{498,244,40,40},item,1,s.Class());
     c.FitText(548,243,285,info.name,17,ratedColor(item));
     c.FitText(548,266,285,ratedLabel(info),12,ink);
     c.Center(834,246,112,Equipped(s,item)?"CURRENTLY EQUIPPED":"In bag",12,muted);
     c.Center(834,266,112,localization::Translate("Ore")+"   "+std::to_string(bag.Invested(item)),12,gold);
   } else c.Center(500,254,446,"Select a worn piece above or choose one in your bag.",14,ink);
   for(int i=0;i<int(rpg::Quality::Count);++i) {
     const float x=491+78.f*i;
     const auto q=rpg::Quality(i);
     const auto tint=GradeColor(q);
     const bool here=gear && q==info.quality;
     const bool selectable=gear && (q>info.quality || (here && (current.steps || q==rpg::Quality::Legendary)));
     const Rect tier{x,297,74,36};
     const bool focus=selectable && tier.Contains(drawMouseX,drawMouseY);
     const bool chosen=plan.next.steps && q==plan.result.quality;
     c.Gradient(tier,{tint.x*.27f,tint.y*.27f,tint.z*.27f,1},dark);
     c.Center(x+2,298,70,rpg::QualityName(q),12,tint);
     c.RectFill({x,331,74,2},tint);
     if(here)c.Diamond(x+37,332,4,4,tint);
     if(chosen || focus)c.Outline(tier,chosen?gold:ink,1.5f);
     if(selectable) {
       const auto price=bag.Quote(item,forgeStyle,budget,q).cost;
       const auto label=price?localization::Translate("Ore")+" "+std::to_string(price):localization::Translate("Reforge");
       c.Center(x+3,314,68,label,11,chosen || focus?gold:q<=budget.limit?ink:muted);
       layoutResult.regions.push_back({tier,{Action::ForgeGrade,i},true});
     } else if(here)c.Center(x+3,314,68,"Current",11,ink);
   }
   const auto fitted=bag.Stats(item);
   const auto attributeIcon=[&](float x,float y,int index) {
     const Rect icon{x,y,18,18};
     if(index==2)Icon(c,icon,Item::Shield,1,s.Class());
     else AbilityArtwork(c,icon,index,s.Class());
     c.Outline(icon,border,1);
   };
   for(int i=0;i<3;++i) {
     const auto path=rpg::Temper(i+1);
     const auto alt=bag.Quote(item,path,budget,forgeGrade);
     const Rect box{490+i*157.f,342,152,57};
     const bool active=forgeStyle==path;
     const bool hover=box.Contains(drawMouseX,drawMouseY);
     c.Button(box,gear,active);
     if(active || hover)c.Outline({box.x+2,box.y+2,148,53},active?gold:ink,1.5f);
     c.Center(box.x+5,348,142,rpg::TemperName(path),16,active?gold:ink);
     const auto change=alt.projected-fitted;
     const int bonus[]={change.strike,change.heavy,change.armor};
     const int count=int(change.strike!=0)+int(change.heavy!=0)+int(change.armor!=0);
     if(!count)c.Center(box.x+7,372,138,current.temper==path?"Applied":"--",12,active?ink:muted);
     float at=box.x+76-count*23.f;
     for(int k=0;k<3;++k)if(bonus[k]) {
       attributeIcon(at,370,k);
       c.Center(at+19,371,26,(bonus[k]>0?"+":"")+std::to_string(bonus[k]),14,
         bonus[k]>0?Color{.65f,.96f,.46f,1}:Color{1,.49f,.39f,1});
       at+=46;
     }
     layoutResult.regions.push_back({box,{Action::ForgeStyle,int(path)},gear});
   }
   const Rect reset{491,587,214,40};
   const bool restoring=refund.Ready() && reset.Contains(drawMouseX,drawMouseY);
   const auto& shown=restoring?refund:plan;
   c.Frame({490,411,466,85},dark);
   c.Center(500,417,446,restoring?"After returning ore and equipping":"After tempering and equipping, including sets",13,gold);
   const auto delta=shown.projected-bag.Stats();
   const auto stat=[&](float x,int index,const char* name,int value,int change) {
     const float left=x+59-std::min(112.f,c.Width(name,12))*.5f;
     attributeIcon(left,439,index);
     c.FitText(left+23,441,112,name,12,muted);
     c.Center(x,461,140,std::to_string(value)+"   >   "+std::to_string(value+change),17,
       change>0?Color{.55f,.95f,.43f,1}:change<0?Color{1,.54f,.42f,1}:ink);
   };
   stat(497,0,"Basic",int(s.StrikeDamage()),delta.strike);
   stat(653,1,"Heavy",int(s.HeavyDamage()),delta.heavy);
   stat(808,2,"Armor",int(s.DamageReduction()),delta.armor);
   if(!shown.Ready())c.Center(492,507,462,shown.blocked,14,{1,.68f,.42f,1});
   else if(restoring)c.Center(492,507,462,"Full refund. The original grade and properties return.",14,gold);
   else {
     const auto& next=shown.result;
     c.Center(492,507,462,localization::Translate(retemper?"Reforge":info.quality==next.quality?"Masterwork":"Next grade")+"   /   "+
       localization::Translate(rpg::QualityName(next.quality))+"   /   "+localization::Translate(rpg::TemperName(forgeStyle)),15,GradeColor(next.quality));
   }
   c.FitText(493,535,132,localization::Translate("Earned ore")+"   "+std::to_string(s.ForgeResources().earned),13,muted);
   button({631,528,158,27},"Runes   /   F4",Action::Runes);
   button({795,528,158,27},"Trials   /   F7",Action::Trials,0,!s.Gate().Active());
   c.Center(493,557,460,current.steps?"Return all ore to remove the upgrades and allow a sale.":"Pick a grade above. The price includes all steps.",13,muted);
   const auto action=[&](Rect rect,const std::string& label,const rpg::ForgeOffer& offer,rpg::Temper path) {
     button(rect,label,Action::InventoryChange,0,offer.Ready());
     layoutResult.regions.back().event.inventory={rpg::InventoryAction::Forge,bag.Find(item),-1,item,0,current,path,path==rpg::Temper::None?rpg::Quality::Count:offer.result.quality};
   };
   action(reset,localization::Translate("Return ore")+(refund.cost<0?"   +"+std::to_string(-refund.cost):""),refund,rpg::Temper::None);
   action({714,587,240,40},localization::Translate(retemper?"Reforge for free":"Temper")+(plan.cost?"   /   "+localization::Translate("Ore")+"  "+std::to_string(plan.cost):""),plan,forgeStyle);
 }

 if(inventoryOpen && trophiesOpen && panel==Panel::None) {
   // The collection is an inventory companion. It never releases items on hover.
   blockWindow(WindowBounds(Panel::Merchant));
   c.Banner({487,116,472,35},"Trophies of the frontier",20);
   button({939,157,24,24},"X",Action::Trophies);
   c.FitText(494,161,220,localization::Translate("Collected")+"   "+std::to_string(obtained)+" / "+std::to_string(rpg::trophyCount),14,ink);
   c.FitText(733,161,195,localization::Translate("Ready to collect")+"   "+std::to_string(waiting),14,waiting?gold:muted);
   const int focus=trophyIndex>=0 && trophyIndex<rpg::trophyCount?trophyIndex:std::max(firstReward,0);
   for(int i=0;i<rpg::trophyCount;++i) {
     const auto item=rpg::TrophyItem(i);
     const auto shade=ratedColor(item);
     const bool owned=s.Items().Count(item)>0,sold=s.BuybackCount(item)>0;
     const bool earned=trophies[i].Earned(),ready=earned && !owned && !sold;
     Rect tile{499+float(i%6)*77,191+float(i/6)*66,56,55};
     const bool hover=tile.Contains(drawMouseX,drawMouseY);
     const float opacity=earned || hover || focus==i?1.f:.48f;
     c.Frame(tile,dark,shade);
     Icon(c,{tile.x+4,tile.y+4,48,47},item,opacity,s.Class());
     c.Outline({tile.x+2,tile.y+2,52,51},shade,1.6f);
     if(hover || i==focus)c.Outline({tile.x-2,tile.y-2,60,59},i==focus?gold:ink,2);
     if(ready) {
       c.Diamond(tile.x+49,tile.y+5,7,9,dark);
       c.Diamond(tile.x+49,tile.y+5,5,6+std::sin(time*4),gold);
     } else if(owned || sold) {
       c.Oval(tile.x+49,tile.y+5,8,8,dark);
       if(sold)c.Oval(tile.x+49,tile.y+5,5,5,gold);
       else {
         c.Line(tile.x+45,tile.y+5,tile.x+48,tile.y+8,2,ink);
         c.Line(tile.x+48,tile.y+8,tile.x+54,tile.y+2,2,ink);
       }
     } else {
       c.RectFill({tile.x+5,tile.y+35,46,15},{.02f,.025f,.028f,.86f});
       c.Center(tile.x+5,tile.y+35,46,std::to_string(trophies[i].progress)+" / "+std::to_string(trophies[i].required),11,ink);
     }
     layoutResult.regions.push_back({tile,{Action::InspectTrophy,i},true});
   }
   // Jump to the next available piece without changing bag contents.
   if(waiting) {
     int next=(focus+1)%rpg::trophyCount;
     while(!trophies[next].Earned() || s.Items().Count(rpg::TrophyItem(next)) || s.BuybackCount(rpg::TrophyItem(next)))
       next=(next+1)%rpg::trophyCount;
     button({884,332,56,36},">",Action::InspectTrophy,next);
   }
   const auto item=rpg::TrophyItem(focus);
   const auto info=s.ItemDefinition(item);
   const auto tint=ratedColor(item);
   c.Frame({487,389,471,190},dark,tint);
   c.Gradient({492,394,461,48},{tint.x*.33f,tint.y*.33f,tint.z*.33f,.72f},{0,0,0,.14f});
   Icon(c,{500,399,42,42},item,1,s.Class());
   c.Outline({500,399,42,42},tint,1.5f);
   c.FitText(555,398,280,info.name,19,tint);
   c.FitText(555,422,285,ratedLabel(info),13,ink);
   c.Oval(864,418,6,6,gold);
   c.Text(878,409,std::to_string(rpg::SellPrice(item)),15,gold);
   const auto& entry=trophies[focus];
   c.FitText(501,449,367,entry.source,14,ink);
   c.Center(873,449,70,std::to_string(entry.progress)+" / "+std::to_string(entry.required),14,entry.Earned()?gold:muted);
   c.RectFill({501,470,442,3},{.23f,.18f,.11f,1});
   c.RectFill({501,470,442.f*entry.progress/entry.required,3},tint);
   const auto summary=SummarizeItem(s,item);
   c.FitText(501,480,442,summary.stats,13,ink);
   c.FitText(501,499,442,summary.comparison,13,summary.difference>0?Color{.52f,.92f,.46f,1}:summary.difference<0?Color{1,.53f,.38f,1}:muted);
   if(info.group!=rpg::GearSet::None) {
     const auto& set=rpg::DescribeSet(info.group);
     const auto worn=s.Items().SetPieces(info.group);
     const auto fittedCount=s.Items().SetPieces(info.group,item);
     c.FitText(501,523,442,std::string(set.name)+"    "+std::to_string(worn)+" / "+std::to_string(set.size)+
       (worn!=fittedCount?"    >    "+std::to_string(fittedCount)+" / "+std::to_string(set.size):""),14,tint);
     c.FitText(501,545,220,"2    "+GearLine(set.pair),12,fittedCount>=2?ink:muted);
     if(set.size>=3)c.FitText(730,545,210,"3    "+GearLine(set.trio),12,fittedCount>=3?ink:muted);
   } else c.Wrap(501,526,432,info.description,13,muted,2);
   const bool held=s.Items().Count(item)>0,sold=s.BuybackCount(item)>0;
   const bool space=s.Items().UsedSlots()<rpg::Inventory::capacity;
   const bool canClaim=space && entry.Earned() && !held && !sold && s.Health()>0 && !s.Sparring() && !s.ReplayActive() && !s.Gate().Active();
   const char* label=held?(Equipped(s,item)?"Currently equipped":"In your bag"):sold?"At the quartermaster / Buyback":
     !entry.Earned()?"Complete the objective":!space?"Make room in your bag":canClaim?"Collect trophy":"This trophy is unavailable.";
   button({493,589,461,37},label,Action::InventoryChange,0,canClaim);
   layoutResult.regions.back().event.inventory={rpg::InventoryAction::Claim,-1,-1,item};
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
   c.FitText(550,y+6,292,info.name,16,ratedColor(offer.item));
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
  button({790,413,166,25},trophyBuyback?"Supply shelf":"Trophies",Action::BuybackPage);
  c.FitText(580,418,202,heldItems?std::to_string(heldItems)+" held / hover to compare, click to reclaim":"Nothing sold yet / sold items appear below",12,muted);
  static_assert(rpg::trophyCount<=18 && rpg::originalItems<=18);
  for(int cell=0;cell<18;++cell) {
   const auto item=trophyBuyback?rpg::TrophyItem(cell):cell<rpg::originalItems?Item(cell):Item::None;
   const int count=s.BuybackCount(item);
   const Rect rect{490+(cell%9)*51.f,447+(cell/9)*66.f,43,45};
   if (count==0) { c.EmptySlot(rect); continue; }
   const bool available=std::string(s.TradeStatus({rpg::TradeAction::Buyback,item}))=="Available";
   c.Frame(rect,{.08f,.16f,.11f,1},rect.Contains(drawMouseX,drawMouseY)?gold:border);
   Icon(c,{rect.x+4,rect.y+4,35,37},item,available?1.f:.5f,s.Class());
   c.Outline({rect.x+2,rect.y+2,rect.w-4,rect.h-4},ratedColor(item),1.5f);
   if (count>1) c.Text(rect.x+28,rect.y+28,std::to_string(count),12,gold);
   c.Center(rect.x,rect.y+50,rect.w,std::to_string(rpg::SellPrice(item))+" g",12,gold);
   layoutResult.regions.push_back({rect,{Action::Buyback,int(item)},available});
  }
  c.Gradient({487,578,471,39},{.31f,.22f,.10f,.20f},{.05f,.04f,.025f,.12f});
  c.Wrap(496,583,451,merchantNotice.empty()?"Unequip gear before selling. Buyback is saved until reclaimed or R resets the expedition.":merchantNotice,12,ink,2);
  c.Text(490,624,"E or X closes trade. C opens your equipment.",12,muted);
 } else if(panel==Panel::Runes) {
   using Key=rpg::Rune;
   using R=rpg::RuneState;
   const auto& rune=s.Engraving();
   const auto& budget=s.ForgeResources();
   const bool known=budget.earned>=2;
   const bool safe=budget.safe && s.CanEnterTrial();
   const int rank=s.RuneRank();
   blockWindow(WindowBounds(Panel::Runes));
   c.Banner({379,33,522,44},"RUNES OF THE FOUNDRY",21);
   close({1011,59,24,24},Panel::Runes);
   c.Center(257,83,766,known?"One rune per hero. Change it freely out of combat. Each sequence lasts 6 seconds.":
     "Earn 2 ore or win the Copper bell to awaken all three runes.",15,known?ink:gold);
   c.Center(253,107,774,"T   Complete a sequence in combat. Spend the charge within 12 s. Cooldown 8 s.",14,gold);
   for(int i=0;i<3;++i) {
     const auto key=Key(i+1);
     const auto tint=RuneTint(key);
     const float x=252+261.f*i;
     const bool active=rune.kind==key;
     const Rect card{x,137,253,352};
     const bool hover=card.Contains(drawMouseX,drawMouseY);
     c.Frame(card,{.055f,.041f,.024f,.96f},active?tint:border);
     c.Gradient({x+6,143,241,93},{tint.x,tint.y,tint.z,active?.27f:hover?.18f:.11f},{.02f,.018f,.015f,.12f});
     for(float sign:{-1.f,1.f}) {
       c.Line(x+126+sign*34,182,x+126+sign*108,182,1.4f,tint);
       c.Diamond(x+126+sign*87,182,7,4,tint);
       c.Diamond(x+126+sign*87,182,4,2,dark);
     }
     RuneMedal(c,x+126,182,35,key,time,active || hover);
     c.Center(x+6,222,241,R::Name(key),18,tint);
     c.Wrap(x+14,248,226,RuneRule(key),13,ink,4);
     const int power=R::Power(key,rank,s.HeavyDamage(),s.MaxHealth());
     const auto stat=localization::Translate(key==Key::Bastion?"Shield capacity":"Extra damage");
     c.Center(x+10,313,233,stat+"   +"+std::to_string(power),14,tint);
     c.Inset({x+9,335,235,99},active?1.f:0.f,active);
     c.Center(x+10,339,233,"T   /   "+localization::Translate(rpg::Invocation::Name(key)),15,tint);
     c.Wrap(x+16,360,221,InvocationRule(key),13,ink,3);
     c.Center(x+10,412,233,InvocationPower(key,s.HeavyDamage(),s.MaxHealth()),13,gold);
     const int change=int(rune.kind)*4+(active?0:int(key));
     button({x+17,440,219,34},!known?"Sealed":active?"Equipped   /   Remove":"Engrave",Action::Inscribe,change,known && safe);
   }
   const char* ranks[]={"I   Two ore","II   Silver bell","III   Iron bell"};
   for(int i=0;i<3;++i) {
     const bool done=known && rank>i;
     const float x=254+261.f*i;
     c.Inset({x,499,248,30},done?1.f:0.f,done);
     c.Center(x+4,505,240,ranks[i],14,done?gold:muted);
   }
   const std::string status=!known?localization::Translate("Ore earned")+"   "+std::to_string(budget.earned)+" / 2":
     !safe?localization::Translate("Leave combat and training to change a rune."):
     localization::Translate("Current rune")+"   /   "+localization::Translate(R::Name(rune.kind));
   c.FitText(261,550,542,status,15,ink);
   button({826,541,193,36},"Trials   /   F7",Action::Trials,0,!s.Gate().Active());
 } else if(panel==Panel::Trials) {
   using B=rpg::IronBell;
   const auto& book=s.Trials();
   blockWindow(WindowBounds(Panel::Trials));
   close({960,113,25,24},Panel::Trials);
   if(pairPage)DrawTrialKits(c,s,*this,time,button);
   else {
   c.Banner({373,88,534,43},choirPage?B::Name(rpg::BellRecords::choir):"THE BELLFOUNDER'S TRIAL",21);
   if(choirPage) {
     constexpr int id=rpg::BellRecords::choir;
     constexpr Color ice{.39f,.96f,.90f,1},ruby{1,.33f,.22f,1},amethyst{.83f,.67f,1,1};
     const bool open=book.Open(id);
     button({310,138,184,31},"Three bells   /   Tab",Action::Trials);
     c.FitText(513,144,450,"Kair sings through the stones. Turn his voice against him.",15,gold);
     c.Frame({310,181,262,334},dark,border);
     c.Gradient({314,185,254,235},{.12f,.09f,.18f,1},{.022f,.035f,.044f,1});
     c.Center(316,192,250,"The conductor's circle",16,amethyst);
     // A looping lesson shows the three different decisions even before
     // Copper is complete. Use the same prism locations as the actual fight.
     constexpr float cx=441,cy=318,scale=9.45f;
     const float phase=std::fmod(time,6.f);
     const bool locked=phase>=3,clear=phase>=4.65f;
     const float turn=1.15f*std::max(0.f,1-phase*.49f);
     const float dx=std::sin(turn),dy=std::cos(turn);
     const bool aligned=dx*B::orbit<=B::lane;
     const auto tint=clear?ice:locked?ruby:aligned?ice:gold;
     c.Ring(cx,cy,B::boundary*scale,border,2);
     c.Ring(cx,cy,B::orbit*scale,{.49f,.41f,.54f,.7f},1);
     if(!clear) {
       c.Line(cx,cy,cx+dx*89,cy+dy*89,2*scale*B::lane,{tint.x,tint.y,tint.z,.25f});
       c.Line(cx,cy,cx+dx*89,cy+dy*89,2,tint);
     }
     for(int i=0;i<3;++i) {
       const auto p=B::Prism(i);
       const float x=cx+(p.x-B::centre.x)*scale,y=cy-(p.z-B::centre.z)*scale;
       if(!i && clear) {
         c.Ring(x,y,9+10*(phase-4.65f),ice,1.5f);
         continue;
       }
       c.Diamond(x,y,10,14,dark);
       c.Diamond(x,y,7,11,!i && aligned?ice:amethyst);
       c.Diamond(x,y,3,7,ink);
     }
     const float shift=std::clamp((phase-3.19f)*1.5f,0.f,1.f);
     const float px=cx+dx*30+41*shift,py=cy+dy*30;
     c.Oval(cx,cy,10,10,dark);c.Diamond(cx,cy,7,10,ruby);
     c.Oval(px,py,7,7,dark);c.Oval(px,py,4.5f,4.5f,ink);
     c.Center(318,421,245,clear?"Ward gained":locked?"Step to the side":aligned?
       "Wait for red":"Line up a crystal",16,tint);
     c.RectFill({331,450,220*phase/6.f,2},tint);
     c.Center(315,469,251,"White dot   /   Your hero",13,muted);
     const auto lesson=[&](float y,const char* heading,const char* body,Color color) {
       c.FitText(593,y,365,heading,16,color);
       c.Wrap(593,y+23,365,body,14,ink,3);
     };
     lesson(182,"I     The cantors","Defeat both. For a Duet, hit both with one invocation. Hold V to aim, press T to cast.",amethyst);
     lesson(265,"II    The three crystals","Guide the beam, then dodge when it turns red. Each clean break adds to your barrier.",ice);
     lesson(348,"III   The echo","Strike Kair while he is stunned. Dodge the echoes from the empty sockets.",gold);
     c.Line(589,420,964,420,1,border);
     c.FitText(592,427,199,book.best[3]?localization::Translate("Best time")+"   "+RecordTime(book.best[3]):
       localization::Translate("First victory bonus")+"   +"+std::to_string(rpg::BellRecords::choirOre)+" "+localization::Translate("Ore"),14,gold);
     c.FitText(592,450,199,book.duet?"Duet completed":"Duet   +3 ore",14,book.duet?ice:amethyst);
     c.FitText(592,476,199,book.clean&8?"Flawless":"Try a flawless run",13,muted);
     c.Center(792,428,174,std::to_string(int(B::Limit(id)))+"s",15,ink);
     button({790,456,177,44},open?"Enter   Fight":"Win Copper first",Action::EnterTrial,id,open && s.CanEnterTrial());
   } else {
   c.FitText(316,146,445,"Varg bound two brothers to his furnace. Silence his three bells.",16,gold);
   button({778,137,191,31},"Night Choir   /   Tab",Action::Trials,rpg::BellRecords::choir);
   const char* rules[]={
     "Weaken both brothers. After the first falls, the other can revive him.",
     "Lure the guards into the marked blast. Run out when the circle stops.",
     "Jump the ring. Run to the seal for a ward and a chance to strike."};
   for(int i=0;i<3;++i) {
     const float y=173+55.f*i;
     c.Gradient({310,y,660,51},{.21f,.16f,.08f,.92f},{.03f,.04f,.04f,.54f});
     c.Frame({317,y+4,43,43},dark);
     PaintedIcon(c,{321,y+8,35,35},i==0?0:i==1?12:16);
     c.FitText(373,y+4,556,std::to_string(i+1)+"   /   "+localization::Translate(B::Wave(i+1)),15,gold);
     c.FitText(373,y+27,586,rules[i],14,ink);
   }
   constexpr Color metals[]={{1,.64f,.37f,1},{.76f,.88f,1.f,1},{1,.79f,.38f,1}};
   for(int i=0;i<3;++i) {
     const int tier=i+1;
     const float x=310+222.f*i;
     const bool open=book.Open(tier);
     const auto tint=open?metals[i]:muted;
     const Rect card{x,350,216,165};
     c.Frame(card,dark,tint);
     c.Gradient({x+5,355,206,42},{tint.x*.27f,tint.y*.24f,tint.z*.21f,1},dark);
     c.Center(x+9,362,198,B::Name(tier),18,tint);
     c.Center(x+9,394,198,std::to_string(int(B::Limit(tier)))+"s    /    "+
       (book.best[i]?localization::Translate("Reward claimed"):localization::Translate("Ore")+"  +"+std::to_string(2*tier)),14,ink);
     if(book.best[i]) {
       c.Center(x+5,418,206,localization::Translate("Best time")+"  "+RecordTime(book.best[i]),14,gold);
       c.Center(x+5,439,206,book.clean&(1u<<i)?"Flawless":"Try a flawless run",13,{.42f,.93f,.77f,1});
     } else c.Center(x+6,426,204,open?"First victory bonus":"Win the previous trial",13,muted);
     button({x+10,465,196,37},std::to_string(tier)+"   "+localization::Translate(book.best[i]?"Try again":"Enter the ring"),
       Action::EnterTrial,tier,open && s.CanEnterTrial());
   }
   }
   if(choirPage) {
     c.FitText(316,530,150,"Rehearse",15,gold);
     const bool safe=s.CanEnterTrial();
     button({465,520,158,32},"1   Duet",Action::Rehearse,int(B::Lesson::Duet),safe);
     button({632,520,158,32},"2   Crystals",Action::Rehearse,int(B::Lesson::Prisms),safe);
     button({799,520,164,32},"3   Echo",Action::Rehearse,int(B::Lesson::Echo),safe);
     c.FitText(317,564,300,safe?"Practice only. No records or ore.":
       "Leave combat and stand on safe ground to train.",14,safe?muted:gold);
   } else {
   c.Center(311,532,658,s.CanEnterTrial()?"Fight with your own equipment. Health and supplies return when you leave.":
     "Leave combat and stand on safe ground to train.",14,s.CanEnterTrial()?ink:gold);
   c.FitText(317,564,300,"F7   Retry     /     F6   Return",14,muted);
   }
   button({625,556,196,31},"4   Compare loadouts",Action::CompareKits);
   button({828,556,135,31},"Runes   /   F4",Action::Runes);
   constexpr int trialId=rpg::BellRecords::peal;
   const bool unlocked=book.Open(trialId);
   const Rect footer{293,597,694,66};
   c.Frame(footer,dark,unlocked?gold:border);
   layoutResult.regions.push_back({footer,{},false});
   button({302,605,182,32},"5   The Last Peal",Action::EnterTrial,trialId,unlocked && s.CanEnterTrial());
   button({490,605,164,32},"6   Kair's cadence",Action::Rehearse,int(B::Lesson::Cadence),s.CanEnterTrial());
   button({660,605,205,32},"7   Crossed bells",Action::Rehearse,int(B::Lesson::Crossfire),s.CanEnterTrial());
   button({871,605,107,32},"8   Storm",Action::EnterTrial,rpg::BellRecords::storm,s.CanEnterTrial());
   c.FitText(306,640,book.best[4]?114.f:177.f,book.best[4]?localization::Translate(book.clean&16?"Flawless":"Best time")+"   "+RecordTime(book.best[4]):
     localization::Translate(unlocked?"Roan, Varg and Kair   /   120 s":"Win the Night Choir to unlock."),12,book.clean&16?trialTint[0]:unlocked?gold:muted);
   c.Center(490,640,164,"Practise the double toll",12,ink);
   c.Center(660,640,205,"Three patterns, one duel",12,gold);
   if(book.best[5])c.Center(871,640,107,RecordTime(book.best[5]),13,book.clean&32?trialTint[0]:gold);
   else c.Center(871,640,107,book.Open(rpg::BellRecords::storm)?"Ranked duel":"Rehearse",12,gold);
   if(book.best[4])for(int i=0;i<3;++i) {
     const float x=431.f+21*i;
     c.Ring(x,647,9,border,1.5f);c.Diamond(x,647,5,7,book.seals&(1u<<i)?trialTint[0]:muted);
   }
   }
 } else if(panel==Panel::Dispatch) {
  using O=rpg::WatchOrder;
  const auto& w=s.Watch();
  blockWindow(WindowBounds(Panel::Dispatch));
  close({429,121,24,24},Panel::Dispatch);
  if(w.atVillage && !lamps.Paid()) {
    const Rect invitation{16,548,450,42};
    blockWindow(invitation);
    if(lamps.Offered()) {
      c.FitText(32,560,211,"Farm road / up to 30 gold",14,gold);
      button({251,554,201,30},"Escort Iva",Action::WatchOrder,int(O::Lanterns),s.CanTakeCoach());
    } else c.FitText(32,560,414,lamps.Down()?"Go to Iva. Press E and stay still to dress her wound.":
      "Iva is on the farm road. Look for the turquoise mark.",14,ink);
  }
  if(lamps.Paid() || w.Paid()) {
    const auto& b=w.bread;
    const bool farm=rpg::BreadRun::AtFarm(s.Player());
    constexpr Color wax{.99f,.59f,.29f,1},jade{.43f,.91f,.69f,1},sepia{.215f,.125f,.06f,1};
    blockWindow({481,112,491,430});
    c.Banner({506,103,441,42},"The grain cart",20);
    c.Center(498,153,458,"GREYFIELD   /   DAWNWATCH",13,gold);
    for(unsigned j=0;j<3;++j) {
      const float x=500+j*153.f;
      const bool repaired=lamps.wounds&(1u<<j);
      const Color mark=!lamps.Lit(j)?muted:repaired?wax:jade;
      c.Frame({x,178,146,60},dark,mark);
      c.Diamond(x+13,194,5,7,mark);
      c.Center(x+21,185,120,j==0?"Village gate":j==1?"Road bend":"Farmstead",14,ink);
      c.Center(x+3,208,140,lamps.Lit(j)?(repaired?"Repaired":"Unbroken"):"Unlit",13,mark);
    }
    c.Parchment({498,248,457,123});
    c.Wrap(514,258,426,!lamps.Paid()?"Darya needs the three lamps before she can send grain.":
      b.Choosing()?"Both ovens bake travel bread. The pass adds a coach. Each intact sack widens the baking window.":
      b.Delivered()?(b.phase==rpg::BreadRun::Phase::Pass?"Darya's grain feeds the watch. The oven stands by the pass.":
        "Darya's grain feeds Dawnwatch. The oven stands at the village gate."):
      lamps.Losses()==0?"Darya kept all three crews. Every throw has a wide catch.":
      "Darya sent hands to mend the lamps. Expect shorter throws there.",14,sepia,2);
    c.Line(514,307,938,307,1,{.35f,.23f,.11f,.48f});
    c.Wrap(514,315,426,w.GateReport(),14,sepia,2);
    const bool ready=s.CanTakeCoach();
    if(!lamps.Paid()) {
      c.Wrap(508,400,432,"Meet Iva west of the keeper or take her order in Dawnwatch.",15,ink,3);
    } else if(!b.Started()) {
      c.Wrap(508,379,432,"Catch three sacks on the way home. Choose an oven and open the farm coach.",14,ink,3);
      button({504,448,444,39},w.atVillage?"Ride out for the harvest":"Start the grain run",Action::WatchOrder,int(O::Bread),ready && (w.atVillage || farm));
      c.Center(500,498,450,"Start in Dawnwatch or at Iva's last lamp",13,muted);
    } else if(b.Choosing()) {
      c.Wrap(508,379,431,"Choose once in Dawnwatch. Rest at the oven to heal. The watch needs a cleared pass.",14,ink,3);
      button({504,447,215,40},"Village oven",Action::WatchOrder,int(O::VillageOven),ready && w.atVillage);
      button({731,447,218,40},"Watch oven",Action::WatchOrder,int(O::GateOven),ready && w.atVillage && w.Paid());
    } else if(b.Delivered()) {
      blockWindow({984,190,284,394});
      c.Banner({1000,183,251,38},"Return fires",17);
      c.FitText(1003,231,168,"Bread in pack",14,ink);
      c.Center(1184,230,66,std::to_string(camp.loaves)+" / 3",15,gold);
      for(int i=0;i<Camp::count;++i) {
        const auto& site=Camp::sites[i];
        const float y=256.f+33*i;
        c.Diamond(1000,y+14,5,6,camp.home==i?gold:jade);
        button({1010,y,181,29},site.name,Action::CampTrail,i);
        c.FitText(1197,y+6,57,std::to_string(int(std::ceil(rpg::LanternRun::Distance(s.Player(),site.point))))+" m",13,ink);
      }
      c.Wrap(1003,524,248,camp.loaves?"Click to mark a camp. Light it with E. Gold marks your fire.":
        "Press E at your oven to bake. Click a camp to mark the path.",13,ink,3);
      button({504,374,444,34},b.phase==rpg::BreadRun::Phase::Pass?"Mark the watch oven":"Mark the village oven",Action::CampTrail,Camp::count);
      const bool pass=b.phase==rpg::BreadRun::Phase::Pass;
      c.Center(504,414,446,pass?"Farm and watch coaches":"Farm coach / both ways",14,ink);
      if(pass && w.atVillage) {
        button({504,447,215,40},"Ride to Greyfield",Action::WatchOrder,int(O::FarmCoach),ready);
        button({731,447,218,40},"Ride to the oven",Action::WatchOrder,int(O::Trail),ready);
      } else if(pass && w.atPass) {
        button({504,447,444,40},"Return to Dawnwatch",Action::WatchOrder,int(O::Home),ready);
      } else {
        button({504,447,444,40},farm?"Return to Dawnwatch":"Ride to Greyfield",Action::WatchOrder,int(farm?O::FarmHome:O::FarmCoach),ready && (farm || w.atVillage));
      }
    } else {
      c.Wrap(508,388,430,b.Carrying()?"Press E at the cart. Stay close and avoid combat.":b.Dropped()?
        "Go to the spilled flour and press E to pick it up.":"Follow the cart on the map. The porter waits for you.",15,ink,3);
      c.Center(503,452,444,std::to_string(b.Loaded())+" / 3",17,gold);
    }
    if(b.Started()) {
      c.FitText(511,499,295,"Hearth healing / sec",14,ink);
      c.Center(850,498,90,"+"+std::to_string(b.Healing()),15,jade);
    }
  }
  const bool field=Hunt::InField(s.Player());
  const bool huntSafe=s.CanTakeCoach() && !w.HuntConflict();
  const bool huntRide=field || w.atVillage || rpg::BreadRun::AtFarm(s.Player()) ||
     Hunt::Distance(s.Player(),Camp::sites[0].point)<=4.f;
  if(tusker.Won() && (huntRide || snare.Saved())) {
    // Keep the farm receipt, camp list and the original coach hit boxes.
    blockWindow({481,49,491,47});
    const bool found=snare.Saved(),following=snare.phase==rpg::WolfRescue::Phase::Follow;
    const Color mark=found?Color{.43f,.91f,.69f,1}:gold;
    c.Diamond(500,72,6,9,mark);
    c.FitText(516,62,201,found?(following?"Iskra / Scouting":"Iskra / Orchard"):"Iskra in chains",15,mark);
    button({717,56,241,33},found?(following?"Send to the orchard":"Call Iskra"):snare.Active()?"Rescue in progress":"Go to the trapped wolf",
      Action::WatchOrder,int(found?(following?O::RestWolf:O::CallWolf):O::Rescue),huntSafe);
  }
  if(!lamps.Paid() && !w.Paid() && (huntRide || tusker.Active())) {
    constexpr Color cocoa{.205f,.10f,.037f,1};
    blockWindow({481,112,491,430});
    c.Banner({506,103,441,42},tusker.Paid()?"Storm hunt":"Iron Tusker",20);
    c.Center(499,154,453,tusker.Paid()?"GREYFIELD   /   TROPHY CHALLENGE":"GREYFIELD   /   HUNTING BOUNTY",14,gold);
    c.Parchment({498,182,457,130});
    c.Paragraph({514,195,425,105},tusker.Paid()?
      "Darya heard thunder in the tusks. Press E at the rack to call the beast again. Break all three plates. The blue circles shield you from the wave. Jump the last one.":
      "The tusker tore through our fences like straw. We drove iron stakes into the clearing south of the orchard. Let him break his own armour on them.",16,cocoa,3);
    if(tusker.Paid()) {
      c.Inset({500,326,454,105});
      HuntMarks(c,514,343,"Last hunt",tusker.storm.last);
      HuntMarks(c,514,380,"Best hunt",tusker.storm.best);
      c.Line(742,334,742,421,1,border);
      for(int i=0;i<3;++i) {
        c.Diamond(758,350.f+i*27,5,7,gold);
        c.FitText(773,342.f+i*27,167,i==0?"Slay the tusker":i==1?"Three clean charges":"Avoid every hit",14,ink);
      }
    } else for(int i=0;i<3;++i) {
      const float y=330+32.f*i;
      c.Diamond(517,y+10,5,7,i<tusker.Cracks()?muted:gold);
      c.FitText(534,y,408,i==0?"Sound the horn. Stand in a gold ring.":i==1?
        "Sidestep when the lane turns red.":"Break two plates, then finish the beast.",15,ink);
    }
    button({504,447,444,40},field?"Return to Dawnwatch":tusker.Won()?"Ride to the storm":"Ride to the hunt",
      Action::WatchOrder,int(!field && tusker.Won()?O::Tempest:O::Hunt),huntSafe);
    c.Center(504,499,444,tusker.Paid()?"Personal records only. No second bounty.":"70 XP   /   26 gold",15,gold);
  } else if(huntRide) {
    blockWindow({481,548,491,42});
    if(tusker.storm.best.seals)HuntMarks(c,493,560,"Best hunt",tusker.storm.best);
    else c.FitText(497,560,197,tusker.Paid()?"Storm hunt":"Iron Tusker",14,gold);
    button({719,554,239,30},field?"Return to Dawnwatch":tusker.Won()?"Ride to the storm":"Ride to the hunt",
      Action::WatchOrder,int(!field && tusker.Won()?O::Tempest:O::Hunt),huntSafe);
  }
  const auto& caseFile=w.raid;
  const auto& wall=w.defence;
  const auto& job=w.after;
  if(cutters.Paid() && (ledger.nearby || (!ledger.Paid() &&
     (lamp.nearby || harbour.nearby || toll.nearby || w.atVillage || w.convoy.atCart || mill.atLea)))) {
    using T=rpg::TideLedger;
    const auto& a=ledger;
    constexpr Color inkBrown{.18f,.09f,.037f,1};
    c.Banner({44,103,378,42},"THE TIDE LEDGER",20);
    c.Center(29,153,423,a.hold?"The first hold":"The rescued crews",16,gold);
    c.Parchment({32,180,416,148});
    const char* passage=a.Paid()?a.Order():a.hold?
      "Pilot: We towed the first cutter in with the seals intact. The names have washed away. A stamp and a scrap of cloth can still tell us who ordered the seizure.":
      "Pilot: The warning got the fishers out alive. They saw the buyer at the scales. Find his stall before he collects the last debt.";
    c.Paragraph({46,190,386,86},passage,15,inkBrown,2);
    c.Line(46,285,432,285,1,inkBrown);
    c.FitText(47,294,379,a.Paid()?("375 XP   /   "+std::to_string(a.Reward())+" gold"):
      "375 XP   /   choose the fate of the boats",15,inkBrown);
    if(a.stage==T::Stage::Evidence || a.stage==T::Stage::Identify) {
      for(unsigned i=0;i<2;++i)c.FitText(48,340+29.f*i,372,(a.clues&(1u<<i))?a.Clue(i):"Missing clue",16,(a.clues&(1u<<i))?gold:muted);
    } else c.Paragraph({46,337,383,62},a.Paid()?"Reward received":a.Order(),15,ink,2);
    if(a.Active())button({37,405,402,31},w.tracking?"Track other quests":"Track the ledger",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace));
    const bool ready=s.CanTakeCoach();
    if(!a.nearby)button({37,446,402,32},"Sail to the drowned quay",Action::WatchOrder,int(O::TidePassage),
       ready && (lamp.nearby || harbour.nearby || toll.nearby || w.atVillage || w.convoy.atCart || mill.atLea));
    else button({37,446,402,32},"Return to Dawnwatch",Action::WatchOrder,int(O::Home),ready);
    if(!a.nearby && !w.atVillage)button({37,488,402,32},"Return to Dawnwatch",Action::WatchOrder,int(O::Home),ready);
    else if(w.atVillage)button({37,488,402,32},"Boat to the lighthouse",Action::WatchOrder,int(O::Lightship),ready);
  } else if(harbour.Paid() && !lamp.Offer() && (lamp.nearby || harbour.nearby || toll.nearby || w.atVillage || w.convoy.atCart || mill.atLea)) {
    using L=rpg::Lighthouse;
    using P=L::Stage;
    const bool ready=s.CanTakeCoach();
    const bool choose=lamp.stage==P::Papers && lamp.here;
    if(lamp.Paid()) {
      const auto& a=w.cutters;
      constexpr Color quill{.18f,.09f,.037f,1};
      c.Banner({44,103,378,42},"SALT CUTTERS",20);
      c.Center(29,153,423,a.ambush?"Reef ambush":"Open pursuit",15,gold);
      c.Parchment({32,180,416,148});
      c.Wrap(47,190,386,ReefOrders(a),14,quill,5);
      c.Line(46,289,432,289,1,quill);
      c.FitText(47,296,202,a.Paid()?"Reward received":"Bounty",14,quill);
      c.FitText(251,296,179,"340 XP   /   "+std::to_string(a.Reward())+" gold",14,quill);
      c.FitText(43,343,252,"Captured cutters",15,gold);
      c.Center(324,343,96,std::to_string(a.taken)+" / 3",15,ink);
      c.FitText(43,376,390,a.Paid()?"Passage secured":"Lost passes and trips cost ten gold each, up to forty.",13,muted);
      if(a.Active())button({37,411,402,31},w.tracking?"Track other quests":"Track the cutters",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace));
    } else {
      const auto& a=lamp;
      constexpr Color quill{.18f,.09f,.037f,1};
      c.Banner({44,103,378,42},"THE GLASS LIGHT",20);
      c.Center(29,153,423,a.stage==P::Papers?"Two charts, one channel":a.stage>=P::Landing?
        "The chart forger":a.stage>=P::Ready?"Relief ship":a.witness?"Orsen's testimony":"Court cargo seal",15,gold);
      c.Parchment({32,180,416,148});
      const char* body=a.stage==P::Papers?"Veyr moved the channel on paper. Publish the true chart and warn every ship, or send it privately and lure the smugglers out with the false signal.":
        a.stage>=P::Landing?"Veyr falsified the charts! Catch the light inside the gold circle twice to break his mirrors.":
        a.stage>=P::Ready?"Press E when the beam crosses the marked buoy. Guide the ship through three turns.":
        a.witness?"Orsen entrusted a spare lens to one relief keeper. Match the lamp count at the eastern posts and fit the lens on the east face of the tower.":
        "The court seal opens the western store. Take the missing lens, fit it on the west face and take the wheel above the shoals.";
      c.Wrap(47,190,386,body,14,quill,5);
      c.Line(46,289,432,289,1,quill);
      c.FitText(47,296,202,"Save the ship",14,quill);
      c.FitText(251,296,179,"310 XP   /   "+std::to_string(a.Reward())+" gold",14,quill);
      const bool count=a.stage==P::Search && a.witness;
      c.FitText(43,343,252,count?"Lamp count":"Buoys passed",15,gold);
      c.Center(324,343,96,count?std::to_string(a.signal+1):std::to_string(a.moored)+" / 3",15,ink);
      c.FitText(43,376,390,a.stage==P::Papers && !choose?"Open F8 at the chart table. Choose the fleet signal.":
        "Missed signals and pulses cost twelve gold each, up to thirty-six.",13,muted);
    }
    const auto& a=lamp;
    if(choose) {
      button({37,411,402,31},"Publish the chart",Action::WatchOrder,int(O::Publish),ready);
      button({37,450,402,31},"Send the decoy signal",Action::WatchOrder,int(O::Decoy),ready);
    } else {
      if(a.Active())button({37,411,402,31},w.tracking?"Track other quests":"Track the light",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace));
      if(!a.nearby)button({37,450,402,31},"Boat to the lighthouse",Action::WatchOrder,int(O::Lightship),ready);
      else button({37,450,402,31},"Field infirmary",Action::WatchOrder,int(O::Infirmary),ready);
    }
    if(!w.atVillage)button({37,488,402,32},"Return to Dawnwatch",Action::WatchOrder,int(O::Home),ready);
    else {
      button({37,488,130,32},"South gate",Action::WatchOrder,int(O::Road),ready);
      button({172,488,130,32},"Outpost",Action::WatchOrder,int(O::North),ready);
      button({307,488,132,32},"Sawmill",Action::WatchOrder,int(O::Sawmill),ready);
    }
  } else if(toll.Paid() && !harbour.Offer() && (harbour.nearby || toll.nearby || w.atVillage || w.convoy.atCart || mill.atLea)) {
    const auto& a=harbour;
    using P=rpg::Anchorage::Stage;
    const bool ready=s.CanTakeCoach();
    constexpr Color quill{.18f,.09f,.037f,1};
    c.Banner({44,103,378,42},"BLACK SAIL",20);
    c.Center(29,153,423,a.Paid()?"The lighthouse seal":a.stage>=P::Rally?"The captain's chains":
      a.inside?"Orsen's password":"Court inventory",15,gold);
    c.Parchment({32,180,416,148});
    const char* body=a.Paid()?(a.inside?"The gunners sail free. Orsen names the lighthouse keeper.":"The gunners sail free. The manifest bears the lighthouse seal."):
      a.stage==P::Rescued?"The deck is clear. Launch the rescue skiff at the bow.":
      a.stage>=P::Rally?"The mortar follows you. Stand by a chain and dodge when the circle turns red. Each freed gunner fires once. After both shots, Runa takes damage and the mortar fires in pairs.":
      a.inside?"The password buys 8.5 seconds. Cut the ropes at the two outer hatches in either order. If the sentry returns, speak to him again.":
      "Two gunners are locked below deck. Read the court inventory, then open the two holds in sequence. Count the brass marks on the hatches.";
    c.Wrap(47,190,386,body,14,quill,5);
    c.Line(46,289,432,289,1,quill);
    c.FitText(47,296,202,a.Paid()?"Reward received":"Rescue the gunners",14,quill);
    c.FitText(251,296,179,"285 XP   /   "+std::to_string(a.Reward())+" gold",14,quill);
    c.FitText(43,343,252,"Gunners freed",15,gold);
    c.Center(324,343,96,std::to_string(rpg::Anchorage::Count(a.freed))+" / 2",15,ink);
    c.FitText(43,376,390,a.Paid()?"Passage secured":"A failed diversion or mortar hit costs ten gold, up to thirty.",13,muted);
    if(a.Paid() && lamp.Offer())button({37,411,402,31},"Boat to the lighthouse",Action::WatchOrder,int(O::Lightship),ready);
    if(a.Active())button({37,411,402,31},w.tracking?"Track other quests":"Track the ship",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace));
    if(!a.nearby && a.Active())button({37,450,402,31},"Board the Black Sail",Action::WatchOrder,int(O::BlackSail),ready);
    else if(a.nearby || w.atVillage)button({37,450,402,31},"Field infirmary",Action::WatchOrder,int(O::Infirmary),ready);
    if(!w.atVillage)button({37,488,402,32},"Return to Dawnwatch",Action::WatchOrder,int(O::Home),ready);
    else {
      button({37,488,130,32},"South gate",Action::WatchOrder,int(O::Road),ready);
      button({172,488,130,32},"Outpost",Action::WatchOrder,int(O::North),ready);
      button({307,488,132,32},"Sawmill",Action::WatchOrder,int(O::Sawmill),ready);
    }
  } else if(mill.Paid() && !toll.Offer() && (toll.nearby || w.atVillage || w.convoy.atCart || mill.atLea)) {
    using H=rpg::Tollhouse;
    using P=H::Stage;
    const auto& t=toll;
    constexpr Color quill{.18f,.09f,.037f,1},sea{.42f,.88f,.99f,1};
    const bool ready=s.CanTakeCoach();
    c.Banner({44,103,378,42},"BLACK TOLLHOUSE",20);
    c.Center(29,153,423,t.Paid()?"The black sail":t.stage>=P::Arrest?"Orsen's bargain":t.Fighting()?"The four towers":
      t.stage==P::Evidence?"The customs barrier":"The last carriage",15,gold);
    c.Parchment({32,180,416,148});
    const char* body=t.Paid()?(t.Deal()?"Orsen gave up the smugglers' password. The watch will shadow him.":
      "The watch has Orsen and his ledger. A black sail is stamped on every page."):
      t.stage>=P::Arrest?"Orsen offers the password to the black ship in exchange for his freedom. Hand him over for trial or send him back as a marked informant.":
      t.stage>=P::Sealed?"The towers fire in turn. Hide in the blue shadow of the raised shield. If Orsen stands outside, the volley staggers him.":
      t.stage==P::Evidence?(t.proof==H::Proof::Warrant?"Show the warrant at the barrier. The garrison will stop one volley for you.":
        t.proof==H::Proof::Witness?"The keeper saw Orsen pay the guards. Speak to him west of the road while the light points away.":
        "Copy the ledger east of the road in darkness. Its numbers will prove Orsen bought the stolen medicine."):
      "Start the cable lift, then sprint ahead. Pull the west and east brakes in order before the carriage reaches the gate. Try again at the lever if it escapes.";
    c.Wrap(47,190,386,body,14,quill,5);
    c.Line(46,289,432,289,1,quill);
    c.FitText(47,296,213,t.Paid()?"Reward received":"Arrest order",14,quill);
    c.FitText(267,296,162,t.Paid()?"240 XP   /   "+std::to_string(t.Reward())+" gold":"240 XP",14,quill);
    if(t.stage==P::Terms) {
      button({37,336,196,37},"Send to trial",Action::WatchOrder,int(O::Trial),ready && t.here);
      button({242,336,197,37},"Recruit as informant",Action::WatchOrder,int(O::Informant),ready && t.here);
      c.Center(37,381,196,std::to_string(t.Bounty(false))+" gold",14,gold);
      c.Center(242,381,197,std::to_string(t.Bounty(true))+" gold",14,sea);
    } else {
      c.FitText(43,342,390,t.proof==H::Proof::Warrant?"Warrant":t.proof==H::Proof::Witness?"Keeper's testimony":"Freight ledger",15,sea);
      c.FitText(43,373,390,t.Paid()?(t.Deal()?"Informant under watch":"Prisoner in custody"):
        t.stage==P::Arrest?"E   QUESTION ORSEN":"A missed lift or volley costs five gold, up to fifteen.",13,ink);
    }
    if(t.Paid() && harbour.Offer())button({37,411,402,31},"Board the Black Sail",Action::WatchOrder,int(O::BlackSail),ready);
    if(t.Active())button({37,411,402,31},w.tracking?"Track other quests":"Track Orsen",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace));
    if(!t.nearby && t.Active())button({37,450,402,31},"Pursue Orsen",Action::WatchOrder,int(O::TollRoad),ready);
    else if(t.nearby || w.atVillage)button({37,450,402,31},"Field infirmary",Action::WatchOrder,int(O::Infirmary),ready);
    if(!w.atVillage)button({37,488,402,32},"Return to Dawnwatch",Action::WatchOrder,int(O::Home),ready);
    else {
      button({37,488,130,32},"South gate",Action::WatchOrder,int(O::Road),ready);
      button({172,488,130,32},"Outpost",Action::WatchOrder,int(O::North),ready);
      button({307,488,132,32},"Sawmill",Action::WatchOrder,int(O::Sawmill),ready);
    }
  } else if(quay.Paid() && (mill.nearby || w.atVillage || w.convoy.atCart || mill.atLea)) {
    using P=rpg::SaltMill::Stage;
    constexpr Color sepiaInk{.19f,.11f,.047f,1},sea{.41f,.9f,.98f,1};
    const auto& m=mill;
    const bool ready=s.CanTakeCoach();
    c.Banner({44,103,378,42},"SALT MILL",20);
    c.Center(29,153,423,m.Paid()?"The price of salt":m.stage>=P::Vault?"Orsen's order":
      m.Fighting()?"The pressure floor":m.signals?"Keeper's testimony":"Sealed log",15,gold);
    c.Parchment({32,180,416,148});
    const char* text=m.Offer() || m.Search()?
      (m.signals?"The miller expects an answer. Ring the bells from the keeper's account in order. Count the brass marks from west to east.":
      "Lea found fresh wax under the salt. Match the seal to the brass marks on one of the three cases. Leave the decoys shut."):
      m.stage==P::Vault?"A receipt is tucked inside the strongbox under the waterwheel. Read it to learn who bought the stolen medicine.":
      m.stage==P::Choice?"Orsen bought our medicine. Break his seal to save two doses, or keep the case intact as evidence for the watch. You cannot do both.":
      m.Report()?(m.HasMedicine()?"The wax crumbled. Bring the medicine to Lea before it spoils. She can prepare two strong doses for the road.":
        "The stamp matches Provost Orsen's ring. Deliver the sealed case to Lea so the watch can issue a warrant."):
      m.Paid()?(m.HasMedicine()?"Lea packed the medicine. Q uses these doses before ordinary potions. The watch will need another way to prove Orsen's guilt.":
        "The seal survived. Lea sent a warrant to the gate. Orsen has already left his home. Someone warned him."):
      "Open the wheel. Stand on the gold valve until it turns blue. Reverse two jets to break Radek's armour. Dodge the crossing jets or turn them against him.";
    c.Wrap(47,190,386,text,14,sepiaInk,5);
    c.Line(46,289,432,289,1,sepiaInk);
    c.FitText(47,296,215,m.Paid()?"Reward received":"Mill contract",14,sepiaInk);
    c.FitText(267,296,162,m.stage<P::Report?"220 XP":"220 XP   /   "+std::to_string(m.Reward())+" gold",14,sepiaInk);
    if(m.stage==P::Choice) {
      button({37,336,196,37},"Keep the seal",Action::WatchOrder,int(O::Warrant),ready && m.atDesk);
      button({242,336,197,37},"Save two doses",Action::WatchOrder,int(O::Medicine),ready && m.atDesk);
      c.Center(37,381,196,std::to_string(150-5*m.faults)+" gold",14,gold);
      c.Center(242,381,197,std::to_string(115-5*m.faults)+" gold",14,sea);
    } else if(m.Search() || m.Offer()) {
      c.FitText(43,341,391,m.signals?"Bell order":"Notches on the seal",15,sea);
      for(unsigned i=0;i<3;++i) {
        const int value=m.signals?int(m.Reply(i))+1:i+1;
        const bool lit=m.signals?i==m.sequence:i+1==m.Mark();
        c.Frame({43+135.f*i,367,119,31},lit?Color{.32f,.21f,.09f,1}:Color{.06f,.08f,.07f,1});
        const float x=43+135.f*i;
        if(lit)c.RectFill({x+7,394,105,3},gold);
        c.Center(x,371,119,std::to_string(value),17,lit?gold:m.signals && i<m.sequence?sea:muted);
      }
    } else {
      c.FitText(43,344,388,m.stage==P::Primed?"E   OPEN THE SLUICE":m.Fighting()?"Hold the glowing valve":
        m.stage==P::Vault?"E   READ THE RECEIPT":m.Paid()?"The trail leads to Orsen":"E   REPORT TO LEA",15,sea);
      if(m.HasMedicine())c.FitText(43,375,388,m.Paid()?"Field doses   /   "+std::to_string(m.doses):"Two doses   /   80 HP each",14,gold);
    }
    if(m.Paid() && toll.Offer())button({37,411,402,31},"Pursue Orsen",Action::WatchOrder,int(O::TollRoad),ready && !m.nearby);
    else if(m.Offer())button({37,411,402,31},"Travel to the salt mill",Action::WatchOrder,int(O::SaltRoad),ready && !m.nearby);
    else if(m.Active())button({37,411,402,31},w.tracking?"Track other quests":"Track the mill",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace));
    if(m.Active() && !m.nearby && !m.Report())
      button({37,450,402,31},"Travel to the salt mill",Action::WatchOrder,int(O::SaltRoad),ready);
    else if(!w.convoy.atCart && (w.atVillage || m.nearby))
      button({37,450,402,31},"Field infirmary",Action::WatchOrder,int(O::Infirmary),ready && (!m.nearby || m.Active()));
    else if(w.convoy.atCart)button({37,450,402,31},"Return to Dawnwatch",Action::WatchOrder,int(O::Home),ready);
    if(w.atVillage || w.convoy.atCart) {
      button({37,488,130,32},"South gate",Action::WatchOrder,int(O::Road),ready);
      button({172,488,130,32},"Outpost",Action::WatchOrder,int(O::North),ready);
      if(w.atVillage)button({307,488,132,32},"Sawmill",Action::WatchOrder,int(O::Sawmill),ready);
      else if(m.Active() && !m.Report())button({307,488,132,32},"Return to Dawnwatch",Action::WatchOrder,int(O::Home),ready);
    }
  } else if(fever.Paid() && !quay.Offer() && (quay.atShore || w.atVillage || w.convoy.atCart || quay.atLea)) {
    using P=rpg::DrownedQuay::Stage;
    const auto& q=quay;
    constexpr Color paper{.187f,.109f,.051f,1},sky{.43f,.91f,.98f,1};
    const bool ready=s.CanTakeCoach();
    c.Banner({44,103,378,42},"DROWNED QUAY",20);
    c.Center(29,153,423,q.Paid()?"The salt mill":q.Report()?(q.beacon?"Keeper's testimony":"Sealed log"):
      q.stage==P::Survey?"Lea's chart":q.stage==P::Chart?"Two approaches":q.beacon?"Signal tower":"Tidal flats",15,gold);
    c.Parchment({32,180,416,148});
    const char* report=q.stage==P::Survey?"Three notches mark the last ebb. Find the torn sail on the north shore and examine the keel with E.":
      q.stage==P::Chart?"Cut three chains at low tide to send the singer adrift. Or align three mirrors at the tower. Both guards will come, but the light will strike them in the surf.":
      q.Crossing()?(q.beacon?"Go east. Stand at the foot of the tower. Press E as the light reaches each gold mirror.":
        "Move from stake to stake. Cut the marked chain with E at low tide. Shelter in any ring until the water falls."):
      q.stage==P::Rescue?"A man is calling from the cage beyond the capstan. Free him with E.":
      q.Report()?(q.beacon?"I saw the miller flash our code from the salt mill. He knew the answer before we even lit the fire. Take me to Lea.":
        "I hid the log in the pitch barrel. The miller's seal is still intact. Only Lea knows how to open it."):
      q.Paid()?(q.beacon?"Lea repeats the keeper's signal. A light answers from under the salt mill. Someone down there still expects the stolen medicine.":
        "Lea breaks the seal. The last entry names a sluice under the salt mill. The next load goes through at dawn."):
      "Turn the capstan with E. Move into the gap as each breaker passes. Lure the guards into the foam to stun them.";
    c.Wrap(47,191,386,report,15,paper,5);
    c.Line(46,288,432,288,1,paper);
    c.FitText(47,296,246,q.Paid()?"Reward received":"Keeper's bounty",14,paper);
    c.FitText(315,296,114,std::to_string(q.Reward())+" gold",14,paper);
    if(q.stage==P::Chart) {
      button({37,337,196,36},"Tidal flats",Action::WatchOrder,int(O::Ford),ready && q.atWreck);
      button({242,337,197,36},"Signal tower",Action::WatchOrder,int(O::Beacon),ready && q.atWreck);
      c.FitText(42,381,392,q.atWreck?"The chosen route is final.":"Choose at the wreck.",13,gold);
    } else {
      c.FitText(42,344,393,fever.thunder?"Thunder   /   Expose guards":"Refuge   /   Heal in the gap",15,sky);
      c.FitText(42,377,393,q.Report()?"E   GIVE LEA THE EVIDENCE":q.Paid()?"190 XP":"190 XP   /   85 to 115 gold",14,gold);
    }
    if(q.Active())button({37,411,402,31},w.tracking?"Track other quests":"Track the quay",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace));
    if(q.Active() && !q.Report() && !q.atShore)
      button({37,450,402,31},"Follow Lea's chart",Action::WatchOrder,int(O::Chart),ready);
    else if(w.atVillage || (q.atShore && (q.Report() || q.atWreck)))
      button({37,450,402,31},"Field infirmary",Action::WatchOrder,int(O::Infirmary),ready);
    else if(w.convoy.atCart)button({37,450,402,31},"Return to Dawnwatch",Action::WatchOrder,int(O::Home),ready);
    if(w.atVillage || w.convoy.atCart) {
      button({37,488,130,32},"South gate",Action::WatchOrder,int(O::Road),ready);
      button({172,488,130,32},"Outpost",Action::WatchOrder,int(O::North),ready);
      if(w.atVillage || (q.Active() && !q.Report()))
        button({307,488,132,32},w.atVillage?"Sawmill":"Return to Dawnwatch",Action::WatchOrder,int(w.atVillage?O::Sawmill:O::Home),ready);
    }
  } else if(wagon.Paid() && !fever.Offer() && (w.atVillage || w.convoy.atCart || fever.atDriver || fever.atCot ||
    fever.Fighting() || (fever.Active() && fever.range<21 && !job.atMill))) {
    using Phase=rpg::FeverWard::Phase;
    const auto& f=fever;
    const bool ready=s.CanTakeCoach();
    const bool choose=f.phase==Phase::Counsel || (f.phase==Phase::Armed && f.atCot);
    const bool drive=f.phase==Phase::Patient && f.atDriver;
    constexpr Color paper{.194f,.104f,.045f,1},sky{.5f,.9f,.97f,1};
    c.Banner({44,103,378,42},"FALSE CALL",20);
    c.Center(29,153,423,f.phase==Phase::Witness?"Wagon manifest":f.phase==Phase::Patient?"The driver's testimony":
      f.Paid()?"Lea's message":f.Report()?"Silence at last":choose?"The tuning fork":"The bellkeeper",15,gold);
    c.Parchment({32,180,416,148});
    const char* letter=f.phase==Phase::Witness?
      "The order bears a watch seal, but no name. Someone sent the wagon south while the fever ward waited in the north. Ask the driver.":
      f.phase==Phase::Patient?
      "I knew that crooked M. Miron rang the distress call and sent us into the hollow. Only Lea heard the real signal. She lies at the field infirmary.":
      choose?"Lea whispers, 'My fork can send the sound into your wounds or back into his armour. Lead each beam through a bell. Move when it turns red.'":
      f.Paid()?"I can hear the river again. There was a chart inside the last bell. Someone has marked the drowned quay. Take it with you.":
      f.Report()?"The last bell has cracked. Carry Lea's tuning fork back to the cot at the infirmary.":
      f.Duel()?"Miron is vulnerable. The red echo will strike the spot where you stood. Lure him into it and leave before it bursts.":
      "Stand in a gold circle beyond a bell. When the beam turns red, dodge sideways. Shatter all three bells before attacking Miron.";
    c.Wrap(47,191,386,letter,15,paper,5);
    c.Line(46,288,432,288,1,paper);
    c.FitText(47,296,236,f.Paid()?"Reward received":f.Fighting()?"Bells shattered":"Wagon payment retained",14,paper);
    c.FitText(315,296,115,f.Fighting()?std::to_string(f.Count())+" / 3":std::to_string(f.Paid()?f.Reward():wagon.Reward())+" gold",14,paper);
    if(choose) {
      button({37,337,196,36},"Refuge",Action::WatchOrder,int(O::Refuge),f.atCot && ready);
      button({242,337,197,36},"Thunder",Action::WatchOrder,int(O::Thunder),f.atCot && ready);
      c.FitText(42,381,188,"28 health per bell",13,sky);
      c.FitText(248,381,188,"42 damage per bell",13,gold);
    } else {
      c.FitText(42,343,388,f.phase==Phase::Witness?"E   QUESTION THE DRIVER":drive?"Take the coach to Lea below.":f.phase==Phase::Patient?"E   SPEAK TO LEA":
        f.Report()?"E   RETURN THE TUNING FORK":f.Paid()?"The fever has lifted.":f.thunder?"Thunder   /   42 damage":"Refuge   /   28 health",15,sky);
      c.FitText(42,378,393,f.Paid()?"170 XP":"170 XP   /   66 to 90 gold",14,gold);
    }
    if(f.Paid() && quay.Offer())button({37,411,402,31},"Follow Lea's chart",Action::WatchOrder,int(O::Chart),ready && (quay.atLea || w.atVillage || w.convoy.atCart));
    if(f.Active())button({37,411,402,31},w.tracking?"Track other quests":"Track the false signal",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace));
    if(drive || w.atVillage)button({37,450,402,31},"Field infirmary",Action::WatchOrder,int(O::Infirmary),ready);
    else if(w.convoy.atCart)button({37,450,402,31},"Return to Dawnwatch",Action::WatchOrder,int(O::Home),ready);
    if(w.atVillage || w.convoy.atCart) {
      button({37,488,130,32},"South gate",Action::WatchOrder,int(O::Road),ready);
      button({172,488,130,32},"Outpost",Action::WatchOrder,int(O::North),ready);
      if(w.atVillage)button({307,488,132,32},"Sawmill",Action::WatchOrder,int(O::Sawmill),ready);
    } else if(!drive)c.FitText(42,464,386,f.atDriver?"E at the south gate   /   Draughts left":"F8   Orders and travel",13,muted);
    if(f.atDriver && !drive)c.FitText(400,464,34,std::to_string(wagon.Supplies()),13,gold);
  } else if(vigil.Paid() && (w.atVillage || wagon.Busy() || wagon.atDispensary || (wagon.Paid() && fever.atDriver) || (wagon.Active() && wagon.range<21 && !job.atMill))) {
    const auto& d=wagon;
    const bool two=vigil.light[0] && vigil.light[1],ready=s.CanTakeCoach();
    constexpr Color text{.215f,.125f,.06f,1},teal{.5f,.92f,.88f,1};
    c.Banner({44,103,378,42},"DAWN TRAIL",20);
    c.Center(29,153,423,d.Paid()?"The driver's account":d.Offer()?"Missing at first light":d.mirrors?"Gate mirrors":"Wheel tracks",15,gold);
    c.Parchment({32,180,416,148});
    c.Wrap(47,191,386,d.Paid()?"We brought the driver in alive. The apothecary counted what was left of the medicine. The cases are by the south gate.":
      d.Offer()?(two?"A wagon carrying fever medicine vanished before dawn. Cross the two beams to blind the guards, or read the wheel marks and turn their snare against them.":
      "A lamp went out. One bearing is not enough. The driver tied red cloth to a spoke. Follow the ruts past the gate and look for his satchel."):
      d.Escort()?"Call the driver with E on a plate. Stay on a red plate for the last 0.85 seconds of his walk or lose one case. Both final plates are armed.":
      d.Report()?"The driver is resting by the gate. Report to the scout for your pay.":
      "Free the driver. Guide him past three springs to the gate. Each intact case earns another fourteen gold.",15,text,5);
    c.Line(46,288,432,288,1,text);
    c.FitText(47,296,246,d.Offer()?"Night watch paid":"Medicine cases",14,text);
    c.FitText(311,296,118,d.Offer()?std::to_string(vigil.Reward())+" gold":std::to_string(d.Stock())+" / 3",14,text);
    if(d.Offer()) {
      button({37,337,196,36},"Cross the beams",Action::WatchOrder,int(O::Bearings),ready && two);
      button({242,337,197,36},"Follow the ruts",Action::WatchOrder,int(O::WheelTracks),ready);
      c.FitText(42,382,389,two?"Two mirrors ready":"One lamp lost. Follow the ruts.",14,teal);
    } else {
      c.FitText(42,343,247,d.Paid()?"Reward received":"Rescue bounty",15,teal);
      c.FitText(310,343,121,std::to_string(d.Reward())+" gold",15,gold);
      if(d.Active())button({37,372,402,35},w.tracking?"Track other quests":"Track the wagon",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace));
      else if(d.Supplies()) {
        c.FitText(42,379,332,"E at the south gate   /   Draughts left",14,teal);
        c.FitText(393,379,36,std::to_string(d.Supplies()),14,gold);
      } else c.FitText(42,379,390,"The driver is safe at the south gate.",14,ink);
    }
    c.FitText(41,415,103,"150 XP",14,gold);
    if(d.Paid() && fever.Offer())
      button({149,403,290,33},"Read the manifest",Action::WatchOrder,int(O::Manifest),ready);
    if(w.atVillage) {
      button({37,440,402,35},"Ride to the sawmill",Action::WatchOrder,int(O::Sawmill),ready);
      button({37,484,130,34},"South gate",Action::WatchOrder,int(O::Road),ready);
      button({172,484,130,34},"Outpost",Action::WatchOrder,int(O::North),ready);
      button({307,484,132,34},"Infirmary",Action::WatchOrder,int(O::Infirmary),ready);
    }
  } else if(job.cargo.Done() && (w.atVillage || vigil.atHearth || vigil.InField() ||
     (vigil.Active() && vigil.range<18 && !job.atMill))) {
    const auto& v=vigil;
    const unsigned crates=job.cargo.Count();
    const bool supply=v.Offer() || v.Ready();
    const bool ready=s.CanTakeCoach();
    constexpr Color paperInk{.215f,.125f,.06f,1},patina{.53f,.91f,.89f,1};
    c.Banner({44,103,378,42},"LAST VIGIL",20);
    c.Center(29,153,423,supply?"Night stores":v.InField()?"The south barricade":"Dawn report",15,gold);
    c.Parchment({32,180,416,148});
    c.Wrap(47,191,386,supply?(crates?
      "Guard both lamps for seven shots. Oil stops one hit automatically. E repairs an unmarked lamp with a kit. Press E in the gold ring to reflect a shot for free.":
      "We have no supplies. Guard the two lamps through seven shots. When the ring turns gold, press E inside it. A mirror can turn every shot back on the raiders."):
      v.InField()?"The red ring marks the next strike. Stand inside and press E when it turns gold. The reflection stuns raiders in sight. Keep one lamp burning and kill both patrols.":
      "At first light the last wagon rolled through the gate. We counted every fire on the road. Your share includes four gold per flame and three per reflection.",15,paperInk,5);
    c.Line(46,288,432,288,1,paperInk);
    c.FitText(47,296,184,supply?"Recovered crates":v.InField()?"Shells landed":"Shots reflected",14,paperInk);
    c.FitText(235,296,60,std::to_string(supply?crates:v.InField()?v.shots:v.counters)+(supply?" / 2":" / 7"),14,paperInk);
    c.FitText(300,296,131,std::to_string(supply?job.cargo.Fare():v.Reward())+" gold",14,paperInk);
    if(supply) {
      const bool assign=ready && (w.atVillage || v.atHearth);
      if(crates) {
        button({37,339,196,34},crates==1?"One oil charge":"Two oil charges",Action::WatchOrder,int(O::LampOil),assign);
        button({242,339,197,34},crates==1?"One repair kit":"Two repair kits",Action::WatchOrder,int(O::RepairKits),assign);
        if(crates==2)button({37,380,402,32},"One oil charge and one kit",Action::WatchOrder,int(O::SplitStores),assign);
      } else button({37,349,402,40},"Take the watch without supplies",Action::WatchOrder,int(O::LampOil),assign);
      c.FitText(39,417,400,v.Ready()?"E   Light the brazier just outside the gate":(w.atVillage || v.atHearth)?
        "Choose stores, then light the brazier with E.":"Return to the brazier to change supplies.",14,ink);
    } else {
      for(int i=0;i<2;++i) {
        const float x=44+204.f*i;
        c.FitText(x,343,183,i?"East lamp":"West lamp",14,ink);
        for(int k=0;k<rpg::LastVigil::full;++k)c.RectFill({x+k*62,366,56,7},v.light[i]>k?gold:muted);
      }
      c.FitText(42,391,390,v.Report()?"E   REPORT TO THE SCOUT":v.Paid()?"Reward received":"Gold ring   /   E to reflect",14,patina);
      c.FitText(42,414,389,v.InField()?"Keep one flame alive":"135 XP",14,gold);
    }
    if(v.InField() || (!w.atVillage && v.Active()))
      button({37,440,402,35},w.tracking?"Track other quests":"Track the lamps",Action::WatchOrder,int(w.tracking?O::Untrack:O::Trace));
    else button({37,440,402,35},"Ride to the sawmill",Action::WatchOrder,int(O::Sawmill),ready && w.atVillage);
    if(w.atVillage) {
      button({37,484,130,34},"South gate",Action::WatchOrder,int(O::Road),ready);
      button({172,484,130,34},"Outpost",Action::WatchOrder,int(O::North),ready);
      button({307,484,132,34},"Infirmary",Action::WatchOrder,int(O::Infirmary),ready);
    } else c.FitText(38,489,402,"F8   Orders and travel",14,muted);
  } else if(wall.Secured() && (job.Active() || w.atVillage || (job.Offer() && job.range<15) || (job.Paid() && job.atMill)) &&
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
  const char* info=lamps.Paid() && !lamps.diversionUsed && !w.cut && !w.rung?
      "Iva can prevent one alarm.":w.atVillage?"Choose an approach or travel on foot":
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
   c.FitText(100,512,334,s.ItemDefinition(quest.item).name,16,ratedColor(quest.item));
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
   if(editingSpells) {
     blockWindow(buildlayout::BookWindow);
     c.Banner({46,37,506,39},"Champion build",22);
     close(buildlayout::BookClose,Panel::Build);
   } else {
     renderer.DrawHudRect(0,0,1,1,{.023f,.016f,.011f,.28f});
     blockWindow(WindowBounds(Panel::Build));c.Banner({123,43,1003,39},"Champion build",23);
     close({1146,61,27,27},Panel::Build);
   }
   const bool book=rpg::ValidSpell(selectedSpell) && !confirmTalentReset;
   const auto tab=[&](Rect a,const char* title,bool active,Action action,int value=0) {
     const bool hover=a.Contains(drawMouseX,drawMouseY);
     c.Button(a,true,active || hover,active);
     if(active) {
       c.Gradient({a.x+7, a.y+6,a.w-14,a.h-12},{.16f,.39f,.33f,.92f},{.034f,.14f,.12f,.95f});
       c.Diamond(a.x+24,a.y+20,4,6,gold);
       if(action!=Action::SelectTalent || planningBuild || s.TalentPoints()==0)c.Diamond(a.x+a.w-24,a.y+20,4,6,gold);
     }
     c.Center(a.x+9,a.y+9,a.w-18,title,18,active?gold:hover?ink:muted);
     layoutResult.regions.push_back({a,{action,value},true});
   };
   const auto sectionTab=[&](int i,Rect full) {return editingSpells?buildlayout::CompactTabs[i]:full;};
   tab(sectionTab(0,buildlayout::BookTab),"Spellbook",!loadoutsPage && book,Action::Spellbook);
   tab(sectionTab(1,buildlayout::TreeTab),planningBuild?"Draft talents":"Talents",!loadoutsPage && !book,Action::SelectTalent,layoutResult.selectedTalent);
   tab(sectionTab(2,buildlayout::SetsTab),planningBuild?"Review draft":"Saved builds",loadoutsPage,Action::BuildPage);
   if(s.TalentPoints()>0 && !planningBuild) {
     const auto tree=sectionTab(1,buildlayout::TreeTab);
     c.Frame({tree.x+tree.w-45,tree.y+7,29,26},dark,gold);
     c.Center(tree.x+tree.w-45,tree.y+10,29,std::to_string(s.TalentPoints()),15,gold);
   }
   if(!editingSpells) {
     c.Center(850,98,306,s.ClassName(),17,ink);
     c.Center(850,120,306,"Level "+std::to_string(s.Level()),13,muted);
   }
   const char* labels[]={"Maximum health","Basic damage","Heavy damage","Damage reduction",
     rpg::ClassHealer(s.Class())?"Self healing":"Barrier capacity","Mobility cooldown",
     "Recovery cooldown","Basic cooldown","Heavy cooldown","Recovery cast"};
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
    c.Text(512,166,"BUILD PREVIEW",13,gold);
    c.FitText(512,188,616,name(previewBuild),19,ink);
    const unsigned mask=previewBuild<0?s.BuildMask():unsigned(previewBuild);
    const int cost=rpg::TalentCount(mask),earned=s.EarnedPoints();
    c.Text(512,220,cost>earned?"Requires "+std::to_string(cost)+" points / "+std::to_string(earned)+" earned":
      std::to_string(cost)+" of "+std::to_string(earned)+" earned points / "+std::to_string(earned-cost)+" unspent",12,muted);
    c.Text(796,249,"CURRENT",11,muted); c.Text(925,249,"PREVIEW",11,gold); c.Text(1060,249,"CHANGE",11,muted);
    const auto proposed=s.PreviewBuild(mask);
    const auto current=BuildValues(s,s.BuildMask()),next=BuildValues(s,mask);
    int changes=0;
    for(int i=0;i<10;++i)if(next[i]!=current[i])++changes;
    const float stride=std::min(33.f,175.f/(changes?changes:5));
    const float font=std::min(16.f,stride-4);
    int line=0;
    for (int i=0;i<10;++i) {
     const float delta=next[i]-current[i];
     if(changes?delta==0:i>=5)continue;
     const float y=273+line*stride; const std::string unit=i>=5?"s":"";
     if (line++%2==0) c.RectFill({505,y-2,632,stride},{.075f,.125f,.11f,1});
     c.FitText(512,y,270,labels[i],font,ink); c.Text(810,y,Number(current[i])+unit,font,muted);
     c.Text(940,y,Number(next[i])+unit,font,gold);
     c.Text(1071,y,delta==0?"--":std::string(delta>0?"+":"")+Number(delta)+unit,font,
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
   const auto& branches=s.ClassInfo().branches;
   const Color branchColors[]={{.95f,.67f,.37f,1},{.51f,.77f,.97f,1},{.53f,.88f,.73f,1}};
   const unsigned shownBuild=planningBuild && previewBuild>=0?unsigned(previewBuild):s.BuildMask();
   if(book) {
    c.Frame(buildlayout::Spells,{.075f,.06f,.045f,1});
    if(spellDetails) {
      const auto& current=s.Spell(selectedSpell);
      const bool link=rpg::AdvancedClass(s.Class()) && (selectedSpell==0 || selectedSpell==1 ||
        selectedSpell==5 || selectedSpell==7 || selectedSpell==12 || selectedSpell==13 || selectedSpell==14);
      c.Center(45,151,262,"Spell notes",18,gold);
      c.Line(53,178,298,178,1,border);
      c.Diamond(175,178,4,5,gold);
      if(selectedSpell==1) {
        // The exact benefit is class-specific. Keep changing resource values
        // out of the description so they never reflow the reader's text.
        c.Paragraph({48,190,254,101},current.description,16,ink,2);
        c.Inset({46,296,257,73});
        c.Center(51,299,247,localization::Translate(style.resource)+"   "+std::to_string(s.ClassResource())+" / "+
          std::to_string(style.capacity),15,s.EmpoweredReady()?gold:muted,true);
        c.Paragraph({55,318,239,47},style.payoff,14,ink,1);
      } else c.Paragraph({48,192,254,link?171.f:232.f},current.description,16,ink,3);
      if(link) {
        const auto sequence=ComboPractice::Example(selectedSpell);
        c.Line(53,376,298,376,1,border);
        c.Center(46,384,258,"Try this sequence",16,gold);
        for(int step=0;step<3;++step) {
          const int id=sequence[step];
          const float x=63+86.f*step;
          int key=-1;
          for(int k=0;k<hotbarSlots;++k)if(HotbarSpell(k,s.Class())==id){key=k;break;}
          const bool locked=s.Level()<rpg::SpellLevel(id);
          const Rect tile{x,408,53,48};
          const bool over=tile.Contains(drawMouseX,drawMouseY);
          c.Frame(tile,dark,id==selectedSpell || over?gold:border);
          AbilityArtwork(c,{x+6,411,41,41},id,s.Class(),locked?.52f:1);
          c.Center(x-10,458,73,locked?"Level "+std::to_string(rpg::SpellLevel(id)):key<0?"Unbound":BindingLabel(key),13,locked?muted:ink);
          if(step<2)c.Center(x+55,421,29,">",18,muted);
          if(over)pointedSpell=id;
          layoutResult.regions.push_back({tile,{Action::InspectChain,id},true});
        }
        c.Paragraph({48,480,254,38},"Hit the same target within five seconds of each contact.",14,muted,2);
      } else {
        c.Line(53,441,298,441,1,border);
        c.Center(47,454,256,s.ClassName(),17,ink);
        c.Center(47,482,256,"Level "+std::to_string(s.Level()),15,muted);
      }
    } else {
    const auto list=ListedSpells(s.Class(),s.Level());
    const int firstCard=list.PageStart(selectedSpell);
    const int lastCard=std::min(firstCard+buildlayout::rows,list.count);
    const int missing=ListedSpells(s.Class(),s.Level(),SpellFilter::Missing).count;
    const auto filter=[&](SpellFilter id,const char* label) {
      const auto area=buildlayout::Filter(id);
      const bool active=spellFilter==id,hover=area.Contains(drawMouseX,drawMouseY);
      const bool badge=id==SpellFilter::Missing && missing;
      c.Button(area,true,hover || active,active);
      if(active)c.Gradient({area.x+4,area.y+4,area.w-8,area.h-8},{.14f,.36f,.31f,.95f},{.04f,.16f,.14f,.93f});
      c.Center(area.x+4,area.y+6,area.w-(badge?31:8),label,14,active?gold:hover || badge?ink:muted);
      if(badge) {
        c.Inset({area.x+area.w-26,area.y+5,21,21},1);
        c.Center(area.x+area.w-26,area.y+6,21,std::to_string(missing),14,gold,true);
      }
      layoutResult.regions.push_back({area,{Action::FilterSpells,int(id)},true});
    };
    filter(SpellFilter::All,"All skills");
    filter(SpellFilter::Learned,"Learned skills");
    filter(SpellFilter::Missing,"Missing from bar");
    // Crossing a row and its matching key works in both directions even
    // when the action bar scale differs from the book's canvas scale.
    for(int k=0;k<hotbarSlots && !dragging_;++k) {
      const Rect key{350+(k%10)*58.f,k<10?653.f:597.f,54,51};
      if(actionTransform.Map(key).Contains(drawMouseX,drawMouseY)) {
        pointedSpell=HotbarSpell(k,s.Class());
        if(pointedSpell<0 && canPlace){offerSlot=k;offerSpell=selectedSpell;}
        break;
      }
    }
    for(int card=firstCard;card<lastCard;++card) {
      const auto row=buildlayout::Spell(card);
      const int id=list.ids[card];
      const bool hover=!dragging_ && row.Contains(drawMouseX,drawMouseY),chosen=id==selectedSpell;
      const bool locked=s.Level()<rpg::SpellLevel(id);
      if(hover)pointedSpell=id;
      const bool lit=id==pointedSpell;
      if(chosen || lit) {
        c.Gradient(row,{.12f,.36f,.30f,chosen?.92f:.60f},{.035f,.18f,.15f,.24f});
        c.Line(row.x+1,row.y+1,row.x+1,row.y+row.h-1,2,chosen?gold:ink);
      } else if(card%2)c.RectFill(row,{.015f,.012f,.01f,.24f});
      const Rect art{row.x+6,row.y+3,33,33};
      c.Frame({art.x-2,art.y-2,37,37},dark,chosen || lit?gold:locked?dark:border);
      AbilityArtwork(c,art,id,s.Class(),locked?.46f:1.f);
      const float remaining=s.Cooldown(id);
      if(remaining>0) {
        c.CooldownSweep(art,std::clamp(remaining/std::max(.01f,s.AbilityCooldown(id)),0.f,1.f));
        c.Center(art.x,art.y+8,art.w,Seconds(remaining),15,gold);
      }
      c.FitText(row.x+46,row.y+10,169,s.Spell(id).name,16,chosen?gold:locked?muted:ink);
      layoutResult.regions.push_back({row,{Action::SelectSpell,id},!locked});
      int first=-1,extra=0;
      for(int k=0;k<hotbarSlots;++k)if(HotbarSpell(k,s.Class())==id) {
        if(first<0)first=k;else ++extra;
      }
      if(locked) {
        c.Center(row.x+217,row.y+12,61,"Level "+std::to_string(rpg::SpellLevel(id)),13,muted);
      } else if(first>=0) {
        c.Inset({row.x+220,row.y+8,57,24},lit?1.f:0.f);
        c.Center(row.x+220,row.y+11,57,BindingLabel(first)+(extra?" +"+std::to_string(extra):""),14,lit?ink:gold,true);
      } else if(const int freeKey=FreeBinding(id,s.Class());freeKey>=0) {
        const auto badge=buildlayout::QuickBind(row);
        const bool over=badge.Contains(drawMouseX,drawMouseY);
        if(over) {offerSlot=freeKey;offerSpell=id;}
        c.Button(badge,true,over,true);
        c.Center(badge.x,badge.y+2,badge.w,"+",21,over?ink:gold);
        layoutResult.regions.push_back({badge,{Action::BindSpell,id},true});
      }
    }
    if(!list.count) {
      c.Diamond(175,261,6,9,gold);
      c.Center(44,287,262,"Every learned spell has a key.",17,ink);
      button({70,335,210,36},"Show all skills",Action::FilterSpells,int(SpellFilter::All));
    } else if(list.count>buildlayout::rows) {
      const int back=list.Turn(selectedSpell,-1),forward=list.Turn(selectedSpell,1);
      button(buildlayout::Previous,"<",Action::TurnBook,back,back>=0);
      button(buildlayout::Next,">",Action::TurnBook,forward,forward>=0);
      c.Center(86,499,178,std::to_string(firstCard+1)+" - "+std::to_string(lastCard)+"  /  "+std::to_string(list.count),15,ink,true);
    } else c.Center(41,499,272,"Drag to a key. Right-click to clear.",13,muted);
    }
   } else {
   const auto focus=rpg::Talent(layoutResult.selectedTalent);
   const auto required=s.TalentDefinition(layoutResult.selectedTalent).prerequisite;
   const auto highlight=rpg::PreviewTalentPath(shownBuild,focus);
   for (int branch=0;branch<3;++branch) {
    const auto field=buildlayout::Field(branch);
    c.Frame(field,{.17f,.085f,.055f,1});
    auto stripe=branchColors[branch];stripe.w=.16f;
    c.Gradient({field.x+7,field.y+7,field.w-14,31},stripe,{.04f,.03f,.02f,.1f});
    int learnedHere=0,totalHere=0;
    for(int i=branch;i<int(rpg::Talent::Count);i+=3) {
      ++totalHere;
      if(rpg::HasTalent(shownBuild,rpg::Talent(i)))++learnedHere;
    }
    c.Center(field.x+12,156,field.w-70,branches[branch],17,branchColors[branch]);
    c.Inset({field.x+field.w-56,156,43,21});
    c.Center(field.x+field.w-56,158,43,std::to_string(learnedHere)+"/"+std::to_string(totalHere),13,ink);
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
    if(!confirmTalentReset && layoutResult.selectedTalent%3==branch && rpg::ValidTalent(required)) {
      const auto from=buildlayout::Talent(int(required)),to=buildlayout::Talent(int(focus));
      const auto wire=rpg::HasTalent(shownBuild,required)?branchColors[branch]:gold;
      c.Line(from.x,from.y+27,field.x+8,from.y+27,2,wire);
      c.Line(field.x+8,from.y+27,field.x+8,to.y+27,2,wire);
      c.Line(field.x+8,to.y+27,to.x,to.y+27,2,wire);
    }
   }
   for (int i=0;i<int(rpg::Talent::Count);++i) {
    const auto talent=rpg::Talent(i); const auto& info=s.TalentDefinition(i);
    const bool learned=planningBuild?rpg::HasTalent(unsigned(std::max(0,previewBuild)),talent):s.HasTalent(talent);
    const bool available=planningBuild?rpg::PreviewTalentPath(shownBuild,talent).fits:std::string(s.TalentStatus(talent))=="Ready to learn";
    const bool onPath=planningBuild && !confirmTalentReset && rpg::HasTalent(highlight.changed,talent);
    const Rect rect=buildlayout::Talent(i);
    const bool hovered=rect.Contains(drawMouseX,drawMouseY),selectedNode=selectedSpell<0 && !confirmTalentReset && i==layoutResult.selectedTalent;
    const Color accent=learned?Color{.57f,.83f,.45f,1}:available?gold:border;
    c.Inset(rect,hovered?1.f:0.f,selectedNode);
    if(onPath)c.Gradient(rect,{.11f,.35f,.32f,.85f},{.05f,.15f,.13f,.46f});
    if(selectedNode || hovered)c.Gradient(rect,{.8f,.55f,.17f,selectedNode?.22f:.1f},{.42f,.28f,.07f,.04f});
    c.Frame({rect.x+5,rect.y+5,44,44},dark,accent);
    TalentIcon(c,{rect.x+8,rect.y+8,38,38},i,learned || available?1.f:.53f,s.Class());
    if(!confirmTalentReset && required==talent)c.Outline({rect.x+5,rect.y+5,44,44},learned?accent:gold,2);
    const std::string state=onPath?(learned?"Leaves the draft":"Required for this path"):
      planningBuild?(learned?"IN DRAFT":""):learned?"LEARNED":available?"Ready to learn":
      !planningBuild && s.Level()<info.level?"Level "+std::to_string(info.level):
      info.prerequisite!=rpg::Talent::Count && !rpg::HasTalent(shownBuild,info.prerequisite)?"Requires parent":"";
    c.FitText(rect.x+56,rect.y+(state.empty()?17.f:6.f),141,info.name,15,selectedNode?gold:learned || available?ink:muted);
    if(!state.empty())c.FitText(rect.x+56,rect.y+30,141,state,12,learned || available?accent:muted);
    if(learned || onPath || (!planningBuild && available))c.Diamond(rect.x-9,rect.y+27,4,4,accent);
    layoutResult.regions.push_back({rect,{Action::SelectTalent,i},true});
   }
   }
   c.Frame(book?buildlayout::Information:Rect{850,150,306,454},{.035f,.08f,.075f,1});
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
    c.Frame({346,149,57,57},dark,gold);
    AbilityArtwork(c,{350,153,49,49},selectedSpell,s.Class());
    c.FitText(412,154,165,spell.name,19,gold);
    std::string binding;
    int firstKey=-1;
    for(int k=0;k<hotbarSlots;++k)if(HotbarSpell(k,s.Class())==selectedSpell) {
      if(firstKey<0)firstKey=k;
      if(!binding.empty())binding+=" / ";
      binding+=BindingLabel(k);
    }
    const int level=rpg::SpellLevel(selectedSpell);
    c.FitText(412,181,165,s.Level()<level?"Requires level "+std::to_string(level):
      binding.empty()?"Unbound":"Key "+binding,14,muted);
    c.Line(349,216,574,216,1,border);
    c.Diamond(462,216,3,4,gold);
    if(!spellDetails) {
      const auto* advice=SpellTactic(s.Class(),selectedSpell);
      const auto effect=selectedSpell>=8?
        Number((selectedSpell==12?s.StrikeDamage():s.HeavyDamage())*rpg::AdvancedDamageMultiplier(s.Class(),selectedSpell))+" base damage":
        SpellEffect(s,selectedSpell);
      c.Paragraph({348,230,230,44},effect,17,ink,2);
      c.Paragraph({348,275,230,92},advice?advice:spell.description,16,muted,3);
      c.Inset({348,375,110,55});c.Inset({466,375,110,55});
      c.Center(350,379,106,"Cooldown",14,muted);
      c.Center(350,399,106,Number(s.AbilityCooldown(selectedSpell))+"s",18,gold);
      c.Center(468,379,106,"Range",14,muted);
      c.Center(468,399,106,spell.range>0?Number(spell.range)+" m":"self",18,ink);
    } else {
      c.Paragraph({348,222,230,36},s.Class()==rpg::ClassId::Mage && s.NormallySteadyAttack(selectedSpell) && !s.SteadyAttack(selectedSpell)?
        "Confluence allows movement":selectedSpell==1 && style.steadyHeavy?"Stand still until release":spell.targeting,15,ink,2);
      c.Paragraph({348,258,230,39},(selectedSpell<2 || selectedSpell>=5)?"Contact "+Number(spell.contact)+"s / recovery "+Number(spell.recovery)+"s":
        selectedSpell==2?Number(s.RetreatMobility()?style.retreatDistance:3.5f)+" m travel / "+Number(s.MobilityDuration())+"s burst":
        (spell.contact>0?Number(spell.contact)+"s stationary preparation":"Instant defense"),14,muted,2);
      c.Center(348,298,230,rpg::ValidTalent(spell.upgrades[0])?"RELATED TALENTS":"No related talents",14,gold);
      for(int i=0;i<3;++i)if(rpg::ValidTalent(spell.upgrades[i])) {
        const auto talent=spell.upgrades[i];
        button(buildlayout::Related(i),std::string(s.HasTalent(talent)?"* ":"")+s.TalentDefinition(int(talent)).name,
          Action::SelectTalent,int(talent));
      }
    }
    if(s.Level()<level) {
      c.Center(348,450,230,"Unlocks automatically",15,muted);
    } else if(canPlace) {
      const int freeKey=FreeBinding(selectedSpell,s.Class());
      if(buildlayout::Bind.Contains(drawMouseX,drawMouseY)){offerSlot=freeKey;offerSpell=selectedSpell;}
      button(buildlayout::Bind,localization::Translate("Add to bar")+"   ["+BindingLabel(freeKey)+"]",Action::BindSpell,selectedSpell);
    } else if(firstKey>=0) {
      button(buildlayout::Bind,localization::Translate("Remove from bar")+"   ["+BindingLabel(firstKey)+"]",Action::UnbindSpell,firstKey);
    } else c.Center(348,451,230,"Drag onto a key to replace it",14,muted);
    button(buildlayout::Details,spellDetails?"Back to skills":"Spell details and talents",Action::SpellDetails);
   } else {
   const auto talent=rpg::Talent(layoutResult.selectedTalent); const auto& info=s.TalentDefinition(layoutResult.selectedTalent);
   const bool learned=planningBuild?rpg::HasTalent(unsigned(std::max(0,previewBuild)),talent):s.HasTalent(talent);
   const auto path=rpg::PreviewTalentPath(shownBuild,talent);
   const bool editable=planningBuild && path.fits;
   const std::string status=planningBuild?(editable?"Live talents are unchanged.":"Over the five-point limit"):s.TalentStatus(talent);
   TalentIcon(c,{874,166,48,52},layoutResult.selectedTalent,1,s.Class());
   c.FitText(937,175,195,branches[layoutResult.selectedTalent%3],14,branchColors[layoutResult.selectedTalent%3]);
   c.FitText(937,199,195,layoutResult.selectedTalent>=9?"Advanced discipline":layoutResult.selectedTalent<3?"Foundation talent":layoutResult.selectedTalent<6?"Specialization / option A":"Specialization / option B",11,muted);
   c.Paragraph({874,232,258,44},info.name,20,gold,2);
   c.Paragraph({874,283,258,34},TalentEffect(s,layoutResult.selectedTalent),15,ink,2);
   const bool compare=path.fits && (planningBuild || (!learned && path.points==1));
   const auto current=BuildValues(s,shownBuild),plannedValues=compare?BuildValues(s,path.mask):current;
   int changes=0;
   for(int i=0;i<10;++i)if(current[i]!=plannedValues[i])++changes;
   if(changes) {
     c.FitText(874,324,258,planningBuild?(learned?"After removal":"After this path"):"After learning",14,gold);
     const float stride=std::min(24.f,76.f/changes);
     const float font=std::min(15.f,stride-1);
     int line=0;
     for(int i=0;i<10;++i)if(current[i]!=plannedValues[i]) {
       const float y=343+stride*line++;
       const std::string unit=i>=5?"s":"";
       c.FitText(874,y,147,labels[i],font,muted);
       c.Center(1022,y,42,Number(current[i])+unit,font,ink);
       c.Center(1065,y,16,">",font,muted);
       c.Center(1082,y,50,Number(plannedValues[i])+unit,font,gold);
     }
   } else c.Paragraph({874,326,258,91},info.description,14,muted,3);
   c.Line(874,423,1132,423,1,border);
   if(planningBuild) {
     c.FitText(874,432,210,learned?"Points returned":"Path cost",15,ink);
     c.Center(1086,430,44,std::to_string(path.points),18,path.fits?gold:Color{1,.5f,.35f,1});
   } else c.Text(874,436,"Requires level "+std::to_string(info.level),13,ink);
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
   button({874,546,258,37},planningBuild?(learned?(path.points>1?"Remove branch":"Remove from draft"):
     (path.points>1?"Add path to draft":"Add to draft")):learned?"Learned":"Learn / 1 point",
     planningBuild?Action::DraftTalent:Action::LearnTalent,layoutResult.selectedTalent,planningBuild?editable:status=="Ready to learn");
   }
   if(!book) {
    const int points=planningBuild?int(rpg::TalentCount(shownBuild)):s.TalentPoints();
    c.FitText(138,588,272,planningBuild?"Draft points "+std::to_string(points)+" / 5":
      std::to_string(points)+" talent point"+(points==1?"":"s")+" available",15,gold);
    if(!planningBuild){
      c.RectFill({138,612,265,5},dark);
      c.RectFill({138,612,265*xp,5},gold);
      c.FitText(138,619,270,s.Level()==rpg::levelCap?"Level cap reached":
        std::to_string(s.Experience())+" XP  /  "+std::to_string(s.NextLevelExperience())+" for next level",11,muted);
    } else c.FitText(138,612,271,"Live talents are unchanged.",13,muted);
    button(buildlayout::Plan,planningBuild?"Discard draft":"Plan a build",Action::PlanBuild);
    button({647,589,185,34},planningBuild?"Clear draft":"Reset talents",planningBuild?Action::DraftTalent:Action::ConfirmTalentReset,planningBuild?-1:0,
      planningBuild?previewBuild>0:std::string(s.TalentResetStatus())=="Ready to reset" && !confirmTalentReset);
   }
   if(book)drawHotbars();
   if(book && debug)drawMetrics();
   if(dragging_ && dragSpell_>=0) {
    if(!book)drawHotbars();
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
   const float depth=rpg::WorldMap::atlasDepth,span=depth*mapRect.w/mapRect.h;
   const rpg::Vec2 surveyed{(drawMouseX-mapRect.x)/mapRect.w*span-span*.5f,
     (.5f-(drawMouseY-mapRect.y)/mapRect.h)*depth};
   const bool accessible=surveying && s.CanStand(surveyed);
   const Color surveyInk=accessible?Color{.22f,.31f,.18f,1}:Color{.51f,.19f,.10f,1};
   c.Frame({151,82,653,32},{.07f,.06f,.04f,1});
   if(surveying) {
    // Only the nearest name is printed, on the survey strip. Hovering a
    // resident never changes the cursor-to-world conversion for a waypoint.
    float nearest=9;const char* resident=nullptr;
    const auto inspect=[&](rpg::Vec2 at,const char* name){
     const auto point=MapPoint(mapRect,at);
     const float distance=std::hypot(point.x-drawMouseX,point.y-drawMouseY);
     if(distance<nearest){nearest=distance;resident=name;}
    };
    inspect(rpg::WorldMap::questGiver,"Beacon keeper");
    inspect(rpg::WorldMap::quartermaster,"Quartermaster");
    for(const auto& npc:rpg::WorldMap::residents)inspect(npc.position,npc.name);
    const auto area=localization::Translate(s.Map().AreaName(surveyed));
    c.FitText(164,90,626,(resident?localization::Translate(resident)+" / "+area:area)+" / "+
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
   // Resolve the complete catalogue key before splitting its two display lines.
   const auto objective=localization::Translate(s.Objective());const auto firstLine=objective.find('\n');
   c.Wrap(840,157,272,s.Watch().tracking && firstLine!=std::string::npos?objective.substr(0,firstLine):assignment.title,18,ink,2);
   c.Line(840,204,1112,204,1,border);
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
     navigation_.Status()==NavigationRoute::State::Unreachable?routeHint:
     navigation_.Status()==NavigationRoute::State::Travelling?std::to_string(int(std::ceil(navigation_.Distance())))+" m on foot":
     "Click ground to mark / right-click to clear",11,muted);
   if (hasWaypoint) button({833,562,286,39},"Clear waypoint",Action::ClearWaypoint);
   if(s.Watch().rescue.phase==rpg::WolfRescue::Phase::Follow)
     c.FitText(156,619,945,"Mark a trail for Iskra. Follow her tracks on foot. Clear the marker to call her back.",13,muted);
   else c.Text(156,619,"Markers guide you; they do not move your character automatically.",13,muted);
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
  } else if(it->event.action==Action::InspectStatus || it->event.action==Action::Invoke) {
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
    c.FitText(wx+64,y+49,229,wornInfo.name,16,ratedColor(worn));
    c.FitText(wx+64,y+75,229,ratedLabel(wornInfo),11,muted);
    c.Line(wx+14,y+101,wx+295,y+101,1,border);
    c.FitText(wx+14,y+114,281,wornStats.stats,14,ink);
    c.Wrap(wx+14,y+145,281,wornInfo.description,12,muted,3);
    c.FitText(wx+14,y+218,281,"Equipping the inspected item replaces this slot",11,gold);
   }
   c.Window({x,y,309,246}); Icon(c,{x+13,y+12,34,38},item,1,s.Class());
   c.FitText(x+57,y+11,238,info.name,16,ratedColor(item)); c.FitText(x+57,y+37,238,ratedLabel(info),11,muted);
   c.RectFill({x+14,y+62,281,1},border);
   c.FitText(x+14,y+73,281,summary.stats,14,ink);
   const Color comparison=summary.difference>0?Color{.48f,.86f,.37f,1}:summary.difference<0?Color{1,.43f,.32f,1}:muted;
   c.Gradient({x+11,y+94,287,39},{comparison.x,comparison.y,comparison.z,.12f},{.02f,.025f,.02f,.15f});
   c.Wrap(x+14,y+99,281,summary.comparison,13,comparison,2);
   if(info.group!=rpg::GearSet::None) {
     const auto& set=rpg::DescribeSet(info.group);
     const int pieces=s.Items().SetPieces(info.group,item);
     c.FitText(x+14,y+138,281,std::string(set.name)+"   "+std::to_string(pieces)+" / "+std::to_string(set.size),12,ratedColor(item));
     c.FitText(x+14,y+156,281,"2    "+GearLine(set.pair),11,pieces>=2?ink:muted);
     if(set.size>=3)c.FitText(x+14,y+171,281,"3    "+GearLine(set.trio),11,pieces>=3?ink:muted);
   } else c.Wrap(x+14,y+142,281,info.description,12,muted,3);
   const std::string quantity=it->bag>=0?"Stack "+std::to_string(s.Items().Bag()[it->bag].count):"Owned "+std::to_string(s.Items().Count(item));
   c.FitText(x+14,y+198,281,purchase?"Price "+std::to_string(rpg::shopOffers[it->event.value].price)+" gold":buyback?
     "Reclaim "+std::to_string(rpg::SellPrice(item))+" gold / Held "+std::to_string(s.BuybackCount(item)):
     s.Gate().pair.Active()?"The proving forge":
     s.Items().Invested(item)?localization::Translate("Ore invested")+"   "+std::to_string(s.Items().Invested(item)):
     quantity+"   |   Sell "+std::to_string(rpg::SellPrice(item))+" gold each",12,gold);
   const std::string action=purchase?(it->enabled?"Click Buy to purchase one":s.PurchaseStatus(it->event.value)):
     buyback?(it->enabled?"Click to reclaim one into your bag":s.TradeStatus({rpg::TradeAction::Buyback,item})):
     s.Health()<=0?"Recover before using equipment/items":item==Item::Potion?(s.Health()>=s.MaxHealth()?"Health is full":s.PotionCooldown()>0?"Potion is cooling down":"Right-click: drink  /  Drag: move"):
     s.Gate().pair.Active()?"Loaned equipment is fixed until you leave.":
     Equipped(s,item)?"Right-click: remove  /  Drag: move":"Right-click: equip  /  Drag: move";
   c.FitText(x+14,y+221,281,action,12,ink);
  } else if (panel!=Panel::Merchant && it->event.action==Action::Hotbar && hoverTime_>.35f && !dragging_) {
   const int ability=HotbarSpell(it->event.value,s.Class());if(ability<0) break; const bool potion=ability==4;
   const std::string detail=potion?(fieldMedicine?"Field medicine restores up to 80 health.":"Restores up to 40 health."):SpellEffect(s,ability);
   const std::string status=potion?(s.Health()<=0?"DEFEATED":s.Potions()+fieldMedicine==0?"NO POTIONS":s.Health()>=s.MaxHealth()?"FULL HEALTH":s.PotionCooldown()>0?"COOLDOWN":"READY"):s.AbilityStatus(ability);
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
   c.FitText(x+61,top+13,253,potion?(fieldMedicine?"Lea's medicine":"Healing draught"):s.Spell(ability).name,18,gold);
   c.FitText(x+61,top+36,253,"KEY "+BindingLabel(it->event.value)+" / "+
     (potion?"CONSUMABLE":ability==6?"SIGNATURE":ability==5?"TECHNIQUE":ability==7?"SETUP":"CLASS ABILITY"),10,muted);
   c.Line(x+14,top+58,x+316,top+58,1,border);
   for(std::size_t row=0;row<detailLines.size();++row)c.Text(x+14,top+67+float(row)*18,detailLines[row],13,ink,true);
   for(std::size_t row=0;row<descriptionLines.size();++row)c.Text(x+14,top+71+detailHeight+float(row)*16,descriptionLines[row],11,muted,true);
   const float footer=top+77+detailHeight+descriptionHeight;
   const float remaining=potion?s.PotionCooldown():s.Cooldown(ability);
   c.FitText(x+14,footer,302,"Cooldown: "+Number(potion?3.f:s.AbilityCooldown(ability))+"s"+
     (potion?"  /  Stock: "+std::to_string(s.Potions()+fieldMedicine):ability!=3?"  /  "+std::string(ability==2 && s.RetreatMobility()?"Travel: ":"Range: ")+Number(s.Spell(ability).range)+" m":""),12,muted);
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
  const float top=inventoryOpen && (trophiesOpen || forgeOpen)?45.f:111.f;
  layoutResult.regions.push_back({{465,top,510,58},{},false});
  c.Frame({465,top,510,58},{.035f,.06f,.025f,.95f});
  c.Wrap(477,top+12,486,inventoryNotice,14,ink,2);
 }
 if (s.Health()<=0 && panel==Panel::None && !s.Gate().Active()) {
  if(camp.canReturn) {
    c.Window({460,265,510,190});c.Banner({481,256,468,37},"Choose where to recover",21);
    c.Center(460,309,510,"Enter    Dawnwatch, keep your bread",16,ink);
    c.Center(460,345,510,"Shift + Enter    Camp, spend one loaf",17,gold);
    c.Center(460,377,510,Camp::sites[camp.home].name,16,ink);
    c.Center(545,412,245,"Bread in pack",14,muted);c.Center(798,411,75,std::to_string(camp.loaves)+" / 3",15,gold);
  } else {
    c.Window({460,285,510,146}); c.Banner({481,276,468,37},"Return to Dawnwatch",23);
    c.Center(460,336,510,"Press Enter to recover with your progress intact.",17);
    c.Center(460,374,510,camp.home<0?"Quests, equipment and collected loot are retained.":
      camp.loaves?"Camp unavailable. Your bread is safe.":"No bread left. Bake more at your oven.",14,muted);
  }
 }
 if(debug)drawMetrics();
 return finish();
}
}
