#pragma once
// Included beside TrialReviewView in the HUD translation unit.
namespace cadenceview {
using B=rpg::IronBell;
constexpr Color clear{.42f,.98f,.80f,1},danger{1,.43f,.25f,1},warning{1,.78f,.34f,1};
std::string Time(float seconds) {
 return seconds<0?"-":TrialClock(int(std::lround(seconds*100)))+"s";
}
void Checkmark(Canvas& c,float x,float y,bool passed,Color tint) {
 c.Ring(x,y,8,tint,1.5f);
 if(passed) {
   c.Line(x-4,y,x-1,y+3,1.8f,tint);
   c.Line(x-1,y+3,x+4,y-3,1.8f,tint);
 } else {
   c.Line(x,y-4,x,y+1,2,tint);
   c.Oval(x,y+4,1,1,tint);
 }
}
// The banner is screen anchored. A low orbit can hide the far rim of
// the cage, but cannot cover the two independently evaluated conditions.
void Warning(Canvas& c,const Rect& box,const B& b,rpg::Vec2 hero,float height) {
 const float y=box.y,left=std::max(0.f,b.Remaining());
 const bool locked=b.beat==B::Beat::Echo;
 const bool ring=b.OnSafeFloor(hero);
 const bool outside=!b.InBeam(hero) && ring,above=height>=B::jumpClearance;
 const bool ready=locked && left<=B::cueLead;
 const Color glow=locked?(outside?clear:danger):warning;
 c.Frame(box,{.031f,.024f,.019f,.96f},glow);
 c.Gradient({448,y+3,384,24},{.20f,.116f,.044f,.85f},{.04f,.03f,.025f,.4f});
 const auto title=!ring?(b.round==1?"Move inside the ring!":"Move outside the ring!"):
   !locked?"Wait for the lock":b.Storm() && b.elapsed<B::turnTime?
   (outside?"Hold this gap":"Leave the red paths!") :!outside?(b.Lanes()>1?"Move between beams!":"Sidestep now!"):ready && !above?
   "SPACE    Jump!":ready?"Hold clear!":"Prepare to jump";
 c.FitText(460,y+5,287,title,17,ready?warning:ink);
 c.Center(756,y+5,65,Time(left),16,gold);
 const float x=458,w=364;
 c.RectFill({x,y+31,w,6},border);
 const float progress=std::clamp(b.Fraction(),0.f,1.f);
 c.RectFill({x,y+31,w*progress,6},glow);
 if(locked) {
   const float gate=x+w*(1-B::cueLead/b.duration);
   const float aim=x+w*(1-B::apex/b.duration);
   c.RectFill({gate,y+31,x+w-gate,6},ready?warning:Color{.65f,.42f,.13f,1});
   c.Diamond(aim,y+34,4,6,ink);
 }
 c.Line(x+w*progress,y+27,x+w*progress,y+41,2,ink);
 const float mid=y+55;
 Checkmark(c,466,mid,locked && outside,glow);
 c.FitText(482,mid-8,147,!ring?"Burning floor":!locked?"Tracking":outside?(b.Storm()?"Safe position":b.Lanes()>1?"Clear of all beams":"Lane clear"):"Inside lane",14,glow);
 const auto feet=above?clear:ready?warning:muted;
 Checkmark(c,650,mid,above,feet);
 c.FitText(667,mid-8,149,above?"Above the pulse":ready?"Jump now!":"On the ground",14,feet);
}
void Comparison(Canvas& c,const KairStudy& study,bool crossfire,HudLayout& layout) {
 const auto& live=crossfire?study.crossed:study.scored;
 const auto& guided=study.guided;
 if(!KairStudy::Seen(guided) || !KairStudy::Seen(live))return;
 const Rect card{335,509,610,77};
 c.Frame(card,dark,border);
 layout.regions.push_back({card,{},false});
 c.FitText(351,514,170,"First double toll",14,gold);
 c.Center(530,514,85,"Step out",13,gold);
 c.Center(620,514,85,"Jump lead",13,gold);
 c.Center(708,514,115,"First hit",13,gold);
 c.Center(823,514,110,"Double toll",13,gold);
 const auto row=[&](float y,const char* title,const B::Toll& v) {
   c.FitText(351,y,173,title,14,ink);
   c.Center(530,y,85,Time(v.exit),14,v.edge>0?ink:danger);
   c.Center(620,y,85,Time(v.jump),14,v.height>=B::jumpClearance?ink:danger);
   c.Center(708,y,115,Time(v.counter),14,v.Returned()?clear:muted);
   c.Center(823,y,110,v.Clean()?"Clear":"Missed",14,v.Clean()?clear:danger);
 };
 row(536,"Fight pace",guided);
 row(558,crossfire?"Crossed bells":"The Last Peal",live);
}

template<class Button>
void CrossfireReport(Canvas& c,const B& b,const TrialReview& review,HudLayout& layout,const Button& button,bool interactive) {
 const Rect card{335,351,610,154};
 c.Frame(card,dark,border);
 layout.regions.push_back({card,{},false});
 c.Center(348,360,170,"Pattern",14,gold);
 c.Center(522,360,90,"Pulses",14,gold);
 c.Center(614,360,160,"First dodge",14,gold);
 c.Center(785,360,146,"First hit",14,gold);
 for(int j=0;j<3;++j) {
   const auto* a=review.Current()?&review.Current()->stages[j]:nullptr;
   const float y=382+36.f*j;
   c.Line(347,y-2,932,y-2,1,border);
   const auto name=b.Storm()?B::StormPhase(j):B::Pattern(j);
   if(interactive && a && a->opening>=0)button({348,y,170,31},name,Action::Review,1+j);
   else c.Center(348,y+7,170,name,14,muted);
   if(!b.pulses[j] || !a)continue;
   c.Center(522,y+7,90,std::to_string(b.pulses[j]),14,ink);
   c.Center(614,y+7,160,a->timing.Fault(),14,a->timing.Clean()?clear:danger);
   if(a->reply<0){c.Center(785,y+7,146,"-",14,muted);continue;}
   const auto reply=a->timing.Returned()?Time(a->timing.counter):localization::Translate(a->timing.lateShot?"In flight":"Too late");
   if(interactive)button({785,y,146,31},reply,Action::Review,4+j);
   else c.Center(785,y+7,146,reply,14,ink);
 }
}

template<class Button>
void Results(Canvas& c,const B& b,const TrialReview& review,HudLayout& layout,const Button& button,bool interactive) {
 const Rect bounds{335,350,610,196};
 c.Frame(bounds,dark,border);
 layout.regions.push_back({bounds,{},false});
 const auto tr=[](const char* s){return localization::Translate(s);};
 c.Center(347,361,124,"Tempo",14,gold);
 c.Center(474,361,88,"Step out",14,gold);
 c.Center(566,361,95,"Jump lead",14,gold);
 c.Center(663,361,134,"Double toll",14,gold);
 c.Center(801,361,132,"Counterattack",14,gold);
 for(int i=0;i<3;++i) {
   const auto& v=b.tolls[i];
   const float y=385.f+36*i;
   c.Line(347,y-2,932,y-2,1,border);
   if(i%2)c.RectFill({347,y,586,32},{.12f,.09f,.066f,.67f});
   const auto* stage=interactive && review.Current()?&review.Current()->stages[i]:nullptr;
   if(stage && stage->opening>=0)button({347,y+1,124,29},B::Tempo(i),Action::Review,1+i);
   else c.Center(347,y+7,124,B::Tempo(i),14,muted);
   if(v.verdict==B::Test::Pending){c.Center(664,y+7,132,"-",15,muted);continue;}
   c.Center(474,y+7,88,Time(v.exit),14,v.edge>0?ink:danger);
   c.Center(566,y+7,95,Time(v.jump),14,v.height>=B::jumpClearance?ink:danger);
   c.Center(663,y+7,134,v.Fault(),14,v.Clean()?clear:danger);
   const std::string reply=v.Returned()?Time(v.counter):v.Clean()?tr("Too late"):"-";
   if(stage && stage->reply>=0)button({801,y+1,132,29},reply,Action::Review,4+i);
   else c.Center(801,y+7,132,reply,14,muted);
 }
 c.Line(348,494,932,494,1,border);
 c.FitText(351,501,578,"Step out is measured from lock. Jump lead is time before impact.",13,muted);
 c.FitText(351,521,578,"Select a tempo or counterattack, then press E to practise.",14,gold);
}
}
