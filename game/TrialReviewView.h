#pragma once
// Canvas helpers local to Interface.cpp. Positions are world metres in the
// same north-up projection as the atlas. Do not query the live encounter.
namespace reviewview {
using T=TrialTape;
using M=T::Moment;
using B=T::Bell;
using Beat=B::Beat;
constexpr Color cyan{.33f,.94f,1,1},mint{.49f,.94f,.68f,1},red{1,.38f,.23f,1},amber{1,.75f,.35f,1};
constexpr float cx=409,cy=281,scale=16,R=B::boundary*scale;
Point Project(rpg::Vec2 p){return {cx+(p.x-B::centre.x)*scale,cy-(p.z-B::centre.z)*scale};}
void StormMap(Canvas& c,float x,float y,float k,int stage,rpg::Vec2 moving,rpg::Vec2 axis) {
 if(stage) {
   const float limit=k*(stage==1?B::innerLimit:B::outerLimit);
   const Color heat{.96f,.22f,.05f,.24f};
   if(stage==2)c.Oval(x,y,limit,limit,heat);
   else for(int j=0;j<32;++j) {
     const auto at=[&](int i,float radius) {
       const auto u=CirclePoints<32>()[i];return Point{x+radius*u.x,y+radius*u.y};
     };
     const auto a=at(j,limit),b=at(j+1,limit),p=at(j,k*B::boundary),q=at(j+1,k*B::boundary);
     c.Triangle(a,p,q,heat);c.Triangle(a,q,b,heat);
   }
   c.Ring(x,y,limit,gold,2);
 }
 if(B::Distance(moving,axis)>.01f)for(int j=0;j<=stage;++j) {
   const auto dir=B::LaneAxis(moving,stage+1,j);
   const float u=k*B::boundary*dir.x,v=k*B::boundary*dir.z;
   c.Line(x-u,y+v,x+u,y-v,2,amber);
 }
}
void Fan(Canvas& c,Point origin,float facing,float half,float inner,float outer,Color color) {
 // Clip each radial slice to the arena rim. A guard near the boundary
 // may be aiming almost directly outwards.
 const float x=origin.x-cx,y=origin.y-cy;
 Point a{},b{};
 const int slices=int(half*18)+6;
 for(int i=0;i<=slices;++i) {
   const float angle=facing-half+2*half*i/slices;
   const float dx=std::sin(angle),dy=-std::cos(angle),dot=x*dx+y*dy;
   const float limit=std::max(0.f,std::sqrt(std::max(0.f,dot*dot+R*R-x*x-y*y))-dot);
   const auto p=[&](float d){const float r=std::min(limit,d*scale);return Point{origin.x+dx*r,origin.y+dy*r};};
   const auto u=p(inner),v=p(outer);
   if(i) {
     Color wash=color;wash.w=.26f;
     c.Triangle(a,b,v,wash);c.Triangle(a,v,u,wash);
     c.Line(b.x,b.y,v.x,v.y,1.6f,color);
     if(inner)c.Line(a.x,a.y,u.x,u.y,1.4f,color);
   }
   if(!i || i==slices)c.Line(u.x,u.y,v.x,v.y,1.3f,color);
   a=u;b=v;
 }
}
void Arena(Canvas& c,const T& tape,std::size_t index,float cursor) {
 const auto& f=tape.frames[index];
 c.Inset({211,99,396,386});
 c.Oval(cx,cy,R+9,R+9,{.022f,.04f,.048f,1});
 c.Ring(cx,cy,R+6,border,2);
 for(int i=1;i<4;++i)c.Ring(cx,cy,R*.25f*i,{.26f,.4f,.38f,.45f},1);
 for(int i=0;i<48;++i) {
   const auto d=CirclePoints<48>()[i];
   const float r=i%6?R-5:R-13;
   if(i%6==0)c.Line(cx,cy,cx+r*d.x,cy+r*d.y,1,{.22f,.34f,.34f,.42f});
   c.Line(cx+r*d.x,cy+r*d.y,cx+R*d.x,cy+R*d.y,i%6?1.f:2.f,i%6?border:gold);
 }
 if((tape.Choir() && f.stage>0) || (tape.Peal() && (tape.cadence || tape.crossfire || f.stage==2))) {
   if(f.beat==Beat::Aim || f.beat==Beat::Echo || f.beat==Beat::Chant) {
     if(tape.Storm())StormMap(c,cx,cy,scale,f.stage,f.moving,f.axis);
     const auto tint=f.beat==Beat::Aim?amber:red;
     B beam;beam.echo=tape.Peal() || f.beat==Beat::Echo;
     for(int j=0;j<f.lanes;++j) {
       beam.axis=B::LaneAxis(f.axis,f.lanes,j);
       const auto from=Project(beam.BeamAt(beam.echo?-B::boundary:0)),to=Project(beam.BeamAt(B::boundary));
       c.Line(from.x,from.y,to.x,to.y,2*scale*B::lane,{tint.x,tint.y,tint.z,.29f});
       for(float offset:{-B::lane,B::lane}) {
         const auto a=Project(beam.BeamAt(beam.echo?-B::boundary:0,offset)),b=Project(beam.BeamAt(B::boundary,offset));
         c.Line(a.x,a.y,b.x,b.y,2,tint);
       }
     }
   }
   const auto correction=f.AimCorrection();
   if(correction.socket>=0) {
     const auto goal=Project(B::Prism(correction.socket));
     for(int i=1;i<9;i+=2) {
       const auto u=i*.1f,v=(i+1)*.1f;
       c.Line(cx+(goal.x-cx)*u,cy+(goal.y-cy)*u,cx+(goal.x-cx)*v,cy+(goal.y-cy)*v,2,mint);
     }
     c.Ring(goal.x,goal.y,18,mint,2);
     c.FitText(224,110,105,"Turn at least",13,muted);
     c.FitText(224,128,102,std::to_string(int(std::ceil(correction.degrees)))+" "+localization::Translate("deg"),16,mint);
   }
   if(!tape.Peal())for(int i=0;i<3;++i) {
     const auto p=Project(B::Prism(i));
     c.Ring(p.x,p.y,13,border);
     if(f.crystals&(1<<i)) {
       c.Oval(p.x,p.y,14,14,{.62f,.33f,1,.34f});
       c.Diamond(p.x,p.y,7,11,{.8f,.6f,1,1});c.Diamond(p.x,p.y-2,3,5,ink);
     }
   }
 } else if(f.beat==Beat::Locked || f.beat==Beat::Track || f.beat==Beat::Refuge) {
   const bool safe=f.beat==Beat::Refuge;
   const auto p=Project(f.mark);
   Fan(c,p,0,3.14159265f,0,safe?B::sanctuary:B::blast,safe?mint:f.beat==Beat::Track?amber:red);
 } else if(f.beat==Beat::Surge)c.Ring(cx,cy,std::clamp(f.radius*scale,1.f,R),red,4);
 for(int i=0;i<2;++i)if(f.windups[i].seconds>0) {
   const auto& cast=f.windups[i];
   const auto p=Project(f.enemy[i]);
   Fan(c,p,cast.facing,cast.half,0,cast.reach,amber);
   if(cast.ring)Fan(c,p,0,3.14159265f,rpg::Enemy::shockInner,rpg::Enemy::shockOuter,amber);
 }
 for(const auto& hit:f.strikes)if(hit.id) {
   const auto p=Project(hit.origin);
   const auto tint=hit.connected?red:amber;
   Fan(c,p,hit.facing,hit.halfAngle,0,hit.reach,tint);
   if(hit.ring)Fan(c,p,0,3.14159265f,rpg::Enemy::shockInner,rpg::Enemy::shockOuter,tint);
 }
 c.Ring(cx,cy,R,f.moment==M::Finish && tape.result==T::Phase::Boundary?red:gold,2);
 for(std::size_t j=index;j && cursor-tape.frames[j-1].time<=3;--j) {
   const auto a=Project(tape.frames[j-1].player),b=Project(tape.frames[j].player);
   const float fade=1-(cursor-tape.frames[j-1].time)/3;
   c.Line(a.x,a.y,b.x,b.y,6,{.12f,.73f,.86f,.25f*fade});
   c.Line(a.x,a.y,b.x,b.y,2,{.44f,.96f,1,fade});
 }
 for(int i=0;i<2;++i)if(f.alive&(1u<<i)) {
   const auto p=Project(f.enemy[i]);
   if(f.wards&(1u<<i))c.Ring(p.x,p.y,14,{.84f,.62f,1,1},2);
   c.Diamond(p.x,p.y,11,13,dark);c.Diamond(p.x,p.y,8,10,red);
   c.Diamond(p.x,p.y-2,4,5,amber);
 }
 auto p=Project(f.player);
 const bool offRing=tape.Storm() && B::RingMargin(f.player,f.stage)<0;
 const bool correction=tape.crossfire && f.moment==M::Echo && (offRing || B::Clearance(f.player,f.axis,f.lanes)<=0);
 if(correction) {
   const auto safe=tape.Storm()?B::StormGap(f.player,f.axis,f.stage):B::DodgePoint(f.player,f.axis,f.lanes);
   const auto q=Project(safe);
   c.Line(p.x,p.y,q.x,q.y,5,dark);
   c.Line(p.x,p.y,q.x,q.y,2,mint);
   c.Oval(q.x,q.y,7,7,dark);c.Ring(q.x,q.y,7,mint,2);
   c.Diamond(q.x,q.y,3,4,mint);
   c.FitText(224,408,107,"Safe step",13,mint);
   c.FitText(224,426,102,TrialClock(int(std::lround(B::Distance(f.player,safe)*100)))+" m",16,mint);
 }
 if(index+1<tape.frames.size()) {
   const auto& next=tape.frames[index+1];
   const float mix=std::clamp((cursor-f.time)/std::max(.0001f,next.time-f.time),0.f,1.f);
   const auto q=Project(next.player);p.x+=(q.x-p.x)*mix;p.y+=(q.y-p.y)*mix;
 }
 c.Oval(p.x,p.y,16,16,{.18f,.84f,1,.23f});
 c.Oval(p.x,p.y,9,9,dark);c.Ring(p.x,p.y,10,f.Bad()?red:cyan,2.5f);c.Oval(p.x,p.y,6,6,cyan);
 c.Oval(p.x-1,p.y-2,3,3,ink);
 if(f.beat==Beat::Surge || (tape.Peal() && f.beat==Beat::Echo)) {
   c.FitText(224,110,102,"Jump height",13,muted);
   c.FitText(224,128,90,TrialClock(int(std::lround(f.height*100)))+" m",16,f.height>=B::jumpClearance?mint:amber);
   if(tape.Peal() && f.beat==Beat::Echo) {
     const float side=offRing?B::RingMargin(f.player,f.stage):B::Clearance(f.player,f.axis,f.lanes);
     c.FitText(496,110,104,offRing?"Burning floor":side>0?"Past edge":"Inside lane",13,muted);
     c.FitText(496,128,95,TrialClock(int(std::lround(std::abs(side)*100)))+" m",16,side>0?mint:red);
   }
 }
 c.Oval(246,463,5,5,cyan);c.FitText(258,454,79,"Hero",14,ink);
 c.Diamond(350,463,6,8,red);c.FitText(362,454,95,"Enemy",14,ink);
 c.Ring(475,463,7,{.84f,.62f,1,1},2);c.FitText(489,454,103,"Shielded",14,ink);
}
const char* EventName(const T& tape,const T::Frame& f) {
 switch(f.moment) {
 case M::Return:return "Brother revived";
 case M::Blast:return "Crucible burst";
 case M::Wave:return "Shock wave";
 case M::Seal:return "Sanctuary";
 case M::Prism:return "Prism beam";
 case M::Echo:return tape.Storm()?"Storm surge":tape.Peal()?"Double toll":"Echo";
 case M::Counter:return "Counterattack";
 case M::Duet:return "Duet";
 case M::Potion:return "Potion";
 case M::Strike:{
   if(f.strikes[1].id)return "Simultaneous attacks";
   rpg::Enemy foe;foe.id=f.strikes[0].id;return foe.Name();
 }
 case M::Finish:return tape.result==T::Phase::Boundary?"Left the ring":tape.result==T::Phase::Timeout?"Time elapsed":
   tape.result==T::Phase::Victory?"Victory":"Defeat";
 default:return f.Warning()?"Enemy windup":tape.Section(f.stage);
 }
}
const char* Lesson(const T& tape,const T::Frame& f) {
 if(f.lateShot)return "The ward closed while your shot was travelling. Fire earlier.";
 if(tape.Storm() && f.moment==M::Echo && B::RingMargin(f.player,f.stage)<0)
   return f.stage==1?"The outer floor burned. Step inside the gold circle before jumping.":
     "The centre burned. Move beyond the gold circle before jumping.";
 if(f.moment==M::Counter)return f.errors?"No hit before the ward returned. Close in as you land.":"You struck Kair during the opening.";
 if(f.moment==M::Return)return "Bring both brothers low before finishing the first.";
 if(f.moment==M::Blast)return f.errors?"Lock the circle over both guards, then run clear.":"A shell broke and you escaped the blast.";
 if(f.moment==M::Wave)return f.errors?"Jump just before the expanding rim reaches you.":"You cleared the wave in mid-air.";
 if(f.moment==M::Seal)return f.errors?"Stay on the green seal until the pulse.":"You caught the pulse inside the seal.";
 if(f.moment==M::Prism) {
   if(!f.errors)return "Clean break. The crystal granted a shield.";
   B beam;beam.axis=f.axis;
   return beam.InBeam(f.player)?"Step sideways once the beam locks.":
    "The beam missed every crystal. Line one up behind you.";
 }
 if(tape.cadence && f.moment==M::Echo) {
   const auto& attempt=tape.stages[f.stage].timing;
   if(attempt.verdict==B::Test::Grounded)return attempt.jump<0?
     "You stayed on the ground. Press Space on the chime.":attempt.jump>B::apex?
     "You landed before the hit. Wait for the chime.":"You were still rising. Jump a little earlier.";
   if(attempt.verdict==B::Test::Beam && attempt.exit>=0)
     return "You crossed back into the beam. Stay on the far side until impact.";
 }
 if(tape.Peal() && f.moment==M::Echo) {
   const auto result=B::Pulse(B::Clearance(f.player,f.axis,f.lanes)<=0,f.height);
   if(f.lanes>1 && (result==B::Test::Beam || result==B::Test::Both))
     return tape.crossfire?"The green marker shows a safe gap. Step there, then jump.":
       "Near the centre the beams overlap. Move out between two spokes, then jump.";
   return result==B::Test::Clean?"Clear of the beam and above the pulse.":
     result==B::Test::Grounded?"Lane clear. Jump at the pulse!":
     result==B::Test::Beam?"Jump cleared. Leave the lane!":"Hit twice. Sidestep, then jump.";
 }
 if(f.moment==M::Echo)return f.errors?"Cross the edge of the red strip before the echo.":"You stepped clear of the echo.";
 if(f.moment==M::Duet)return "One invocation struck both cantors.";
 if(f.moment==M::Strike) {
   if(!f.strikes[0].connected && !f.strikes[1].connected)return "The attack missed. You took no damage.";
   if(!f.lost)return f.blocked?"Your shields absorbed the entire hit.":"You evaded the attack.";
   for(const auto& h:f.strikes)if(h.taken && h.ring)return "Avoid the outer ring and the frontal sweep.";
   return "Step across the edge of the attack or move beyond its reach.";
 }
 if(f.moment==M::Finish && tape.result==T::Phase::Boundary)return "Stay inside the outer ring.";
 if(tape.cadence)return "Follow the blue jump arc. Clear the gold line when the beam strikes.";
 if(tape.Storm() && f.beat==Beat::Echo)return "The thin line turns. The red lanes show the final strike.";
 if(tape.crossfire && (f.beat==Beat::Aim || f.beat==Beat::Echo))return "Wait for red. The beams track you.";
 if(tape.crossfire && f.beat==Beat::Exposed)return "Strike before the ward returns!";
 if(f.Warning())return "The enemy has committed to the amber area. You can still move.";
 return "Select a mark on the health line to inspect a contact.";
}

void Timeline(Canvas& c,const T& t,const TrialReview& review,HudLayout& layout,float mouseX,float mouseY) {
 const auto r=Interface::reviewClock;
 const float length=std::max(.001f,t.Duration());
 const auto x=[&](float time){return r.x+r.w*time/length;};
 const auto y=[&](float hp){return r.y+r.h-6-(r.h-14)*hp/t.maximum;};
 c.Inset(r);
 for(int i=0;i<3;++i) {
   const auto& a=t.stages[i];
   if(a.start<0)continue;
   c.RectFill({x(a.start),r.y,x(a.end)-x(a.start),r.h},i%2?Color{.28f,.19f,.08f,.45f}:Color{.04f,.20f,.24f,.28f});
   if(i)c.Line(x(a.start),r.y,x(a.start),r.y+r.h,1,gold);
 }
 if(t.cadence || t.crossfire) {
   constexpr float peak=motion::jumpSpeed*B::apex*.5f;
   const auto height=[&](float h){return r.y+r.h-5-(r.h-19)*std::clamp(h/peak,0.f,1.f);};
   const float required=height(B::jumpClearance);
   c.Line(r.x,required,r.x+r.w,required,1,gold);
   if(t.cadence)for(const auto& a:t.stages) {
     if(a.cueAt>=0)c.Line(x(a.cueAt),r.y+11,x(a.cueAt),r.y+r.h,2,amber);
     if(a.opening>=0) {
       const float impact=x(a.opening);
       const auto tint=a.timing.Clean()?mint:red;
       c.Line(impact,r.y+5,impact,r.y+r.h,2,tint);
       c.Diamond(impact,r.y+5,4,5,tint);
     }
     if(a.reply>=0) {
       const auto tint=a.timing.Returned()?mint:red;
       c.RectFill({x(a.opening),r.y+3,x(a.reply)-x(a.opening),4},tint);
       c.Diamond(x(a.reply),r.y+5,5,6,tint);
     }
   }
   for(std::size_t j=1;j<t.frames.size();++j) {
     const auto& a=t.frames[j-1];const auto& b=t.frames[j];
     if(a.after==Beat::Echo) {
       const auto tint=(B::Clearance(a.player,a.axis,a.lanes)<=0 || (t.Storm() && B::RingMargin(a.player,a.stage)<0))?red:mint;
       c.RectFill({x(a.time),r.y+3,x(b.time)-x(a.time),4},tint);
     }
     c.Line(x(a.time),height(a.height),x(b.time),height(b.height),2,cyan);
   }
   if(t.crossfire)for(const auto& event:t.frames) {
     if(event.moment==M::Echo)c.Line(x(event.time),r.y+6,x(event.time),r.y+r.h,1.5f,event.errors?red:mint);
     if(event.moment==M::Counter)c.Diamond(x(event.time),r.y+6,5,6,event.errors?red:gold);
   }
 } else {
   float px=r.x,py=y(t.frames.front().hp);
   for(const auto& f:t.frames) {
     const float tx=x(f.time),ty=y(f.hp);
     if(tx>=px+1 || py!=ty || f.time==t.Duration()) {
       c.Line(px,py,tx,ty,2,ty>py?red:mint);
       px=tx;py=ty;
     }
     if(f.Bad())c.Diamond(tx,r.y+4,f.errors?5.f:2.f,f.errors?6.f:3.f,red);
     else if(f.blocked || f.moment==M::Duet || f.moment==M::Prism || f.moment==M::Echo)
       c.Diamond(tx,r.y+4,3,4,f.blocked?cyan:gold);
   }
 }
 if(r.Contains(mouseX,mouseY)) {
   c.Line(mouseX,r.y,mouseX,r.y+r.h,1,ink);
   c.Center(std::clamp(mouseX-31,r.x,r.x+r.w-62),r.y+r.h-19,62,Tenths((mouseX-r.x)*length/r.w),14,ink);
 }
 const float play=x(review.cursor);
 c.Line(play,r.y-3,play,r.y+r.h+3,2,amber);c.Diamond(play,r.y+r.h,6,6,amber);
 layout.regions.push_back({r,{Action::ReviewSeek},true});
}
using Drill=TrialReview::Practice;
const char* Objective(const T::Frame& f) {
 if(f.moment==M::Echo && f.lanes>1)return "Find a gap away from the centre. Jump at the pulse!";
 switch(f.moment) {
 case M::Strike:return "Leave the attack area or interrupt the windup. Absorbing a hit still counts as contact.";
 case M::Return:return "Finish the surviving brother before the fallen one gets back up.";
 case M::Blast:return "Lock the circle over both guards, then run clear.";
 case M::Wave:return "Jump just before the expanding rim reaches you.";
 case M::Seal:return "Stay on the green seal until the pulse.";
 case M::Prism:return "Aim through a crystal. Once the beam locks, step sideways out of its path.";
 case M::Echo:return "Cross the edge of the red strip before the echo.";
 case M::Counter:return "Hit Kair before his ward returns. Account for cast and travel time.";
 default:return "Stay inside the outer ring.";
 }
}
const char* Verdict(Drill::Verdict outcome) {
 using V=Drill::Verdict;
 switch(outcome) {
 case V::Evaded:return "Attack avoided";
 case V::Interrupted:return "Attack stopped";
 case V::Shielded:return "Shield took the hit";
 case V::Hit:return "The attack connected";
 case V::Clean:return "Mechanic cleared";
 case V::Missed:return "Mechanic missed";
 case V::Defeat:return "Defeat";
 case V::Boundary:return "Left the ring";
 case V::Timeout:return "Time elapsed";
 default:return "Practise this moment";
 }
}
const char* Coaching(const Drill& d,const T::Frame& f) {
 using H=Drill::Hint;
 if(f.moment==M::Counter)return d.Passed()?"You struck Kair during the opening.":"No hit before the ward returned. Close in as you land.";
 if(d.Passed())return d.usedTrail?"Repeat without the trail to test your timing. The original result is safe.":
   "Cleared without the trail. Try to repeat the dodge on your next run.";
 if(d.verdict==Drill::Verdict::Boundary)return "Stay inside the outer ring.";
 switch(d.hint) {
 case H::TooFar:return "Move inside the ring!";
 case H::TooClose:return "Move outside the ring!";
 case H::JumpEarlier:return "Still rising at impact. Jump a little earlier.";
 case H::JumpLater:return "Already coming down. Jump closer to the wave.";
 case H::NoJump:return "Feet on the ground. Jump just before the wave.";
 case H::OutsideSeal:return "The pulse caught you outside the green seal.";
 case H::MissedShell:return "No shell broke. Lure the guards into the circle.";
 case H::InsideBlast:return "A shell broke. Leave the circle sooner.";
 case H::MissedCrystal:return "The beam missed every crystal. Line one up behind you.";
 case H::InBeam:return "Still inside the beam. Take a longer sidestep.";
 case H::DoubleFault:return "Hit twice. Sidestep, then jump.";
 case H::Ring:return "Avoid the outer ring and the frontal sweep.";
 case H::Cone:return "Step across the edge of the attack or move beyond its reach.";
 default:return Objective(f);
 }
}
template<class Button>
void PracticeCard(Canvas& c,const TrialReview& review,const Button& button) {
 const auto& d=review.practice;
 const auto& tape=*review.Current();
 const auto& f=tape.frames[d.event];
 if(d.phase==Drill::Phase::Loading) {
   c.Frame({438,283,404,117},dark,border);
   c.Center(450,300,380,"Restoring the encounter",18,gold);
   c.RectFill({466,338,348,5},dark);
   c.RectFill({466,338,348*d.progress,5},cyan);
   c.Center(450,361,380,"Esc   Back to review",15,ink);
   return;
 }
 const bool result=d.phase==Drill::Phase::Result;
 const auto hue=result?(d.Passed()?mint:red):gold;
 const auto tr=[](const char* s){return localization::Translate(s);};
 const auto length=f.time-tape.frames[d.start].time;
 c.Frame({870,113,383,490},dark,border);
 c.Banner({889,96,345,43},Verdict(d.verdict),19);
 c.Center(892,151,337,EventName(tape,f),18,hue);
 c.Center(892,179,337,tr(tape.Section(f.stage))+"    /    "+TrialClock(int(std::round(f.time*100)))+"s",14,muted);
 c.Inset({890,209,342,91},.45f,true);
 const auto task=tape.Storm() && f.moment==M::Echo?(f.stage==1?"Step inside the ring. Dodge the cross and jump.":
   f.stage==2?"Get outside the ring. Jump between the spokes.":"The blades turn to the violet marks. Jump at the pulse."):
   tape.Peal() && f.moment==M::Echo && f.lanes==1?"Leave the red strip. Jump at the pulse.":
   tape.Peal() && f.moment==M::Strike && f.stage==0 && tape.stages[0].opening==f.time?
   "Bait Roan's swing, then leave his arc.":Objective(f);
 c.Wrap(904,220,310,result?Coaching(d,f):task,16,ink,d.shortfall>0?2:3);
 if(d.shortfall>0)c.Center(897,265,323,tr("Short by")+"   "+
   std::to_string(int(std::ceil(100*d.shortfall)))+" "+tr("cm"),15,amber);
 const auto readout=[&](float y,const char* name,float loss,Color tint) {
   c.FitText(897,y,205,name,14,muted);
   c.Center(1120,y-2,101,Number(loss),17,tint);
   const float fraction=loss/std::max({1.f,d.originalLoss,d.loss});
   c.RectFill({898,y+22,324,4},border);
   if(fraction>0)c.RectFill({898,y+22,324*fraction,4},tint);
 };
 if(result) {
   readout(313,"Original health lost",d.originalLoss,amber);
   readout(349,"Practice health lost",d.loss,d.loss>0?red:mint);
   c.Center(895,389,331,tr("All shields")+"   "+Number(d.blocked),14,cyan);
 } else {
   c.Center(895,312,331,tr("Time to original impact")+"    "+TrialClock(int(std::round(100*std::max(0.f,length-d.elapsed))))+"s",16,amber);
   c.Wrap(904,344,310,d.path?"Blue shows your old route. The gold mark is your old position at impact.":
     "The old route is hidden. Watch the enemy and the ground.",15,muted,3);
 }
 c.Center(893,423,335,tr("Clean attempts")+"   "+std::to_string(d.clears)+" / "+std::to_string(d.attempt-(result?0:1)),15,ink);
 button({892,456,338,42},result?"Enter   Try again":d.elapsed?"Enter   Resume":"Enter   Begin",result?Action::PracticeAgain:Action::PracticeBegin);
 button({892,505,153,34},d.path?"Y   Hide trail":"Y   Show trail",Action::PracticePath);
 button({1051,505,179,34},"Esc   Back to review",Action::PracticeBack);
 if(result && review.NextMistake()>=0)
   button({892,546,338,38},"E   Next mistake",Action::PracticeNext);
 else c.Center(896,556,330,"No rewards. Your original result is safe.",14,muted);
}
template<class Button>
void Draw(Canvas& c,const TrialReview& review,const rpg::TrialPair& pair,HudLayout& layout,
          const Button& button,float mx,float my) {
 const auto& t=*review.Current();
 const auto index=t.Index(review.cursor);
 const auto& f=t.frames[index];
 const int stage=f.stage;
 const auto stamp=[](float sec){return TrialClock(rpg::TrialPair::Result::Hundredths(sec));};
 const auto tr=[](const char* label){return localization::Translate(label);};
 const auto tint=trialTint[review.side];
 c.RectFill({-4096,-4096,9472,8912},{.003f,.008f,.013f,.55f});
 c.Frame(Interface::WindowBounds(Panel::Review),dark,border);
 c.Banner({427,37,426,42},tr("Battle review")+"   /   "+tr(t.cadence?"Kair's cadence":t.Storm()?"Storm bell":t.crossfire?"Crossed bells":B::Name(t.tier)),20);
 const bool playable=t.Anchor(index)>=0;
 button({209,57,208,37},"E   Practise this moment",Action::PracticeMoment,0,playable);
 c.Center(871,68,192,stamp(review.cursor)+"   /   "+stamp(t.Duration()),17,ink);
 Arena(c,t,index,review.cursor);
 for(int i=0;i<3;++i) {
   const auto& section=t.stages[i];
   const Rect tab{620.f+i*150,99,147,38};
   button(tab,t.Section(i),Action::ReviewStage,i,section.start>=0);
   if(i==stage)c.RectFill({tab.x+5,tab.y+tab.h-4,tab.w-10,2},tint);
 }
 c.Inset({619,145,449,137},.6f,true);
 const auto accent=f.Bad()?red:f.blocked?cyan:mint;
 c.FitText(635,155,313,EventName(t,f),18,accent);
 c.Center(956,156,93,f.Warning() && !f.Important()?"-"+stamp(std::max(0.f,f.Warning()+f.time-review.cursor)):stamp(f.time),16,gold);
 c.Wrap(635,182,416,Lesson(t,f),15,ink,2);
 const auto metric=[&](float x,const char* title,float value,Color color){
   c.Center(x,228,137,title,13,muted);c.Center(x,246,137,Number(value),18,color);
 };
 if(t.cadence) {
   const auto& toll=t.stages[stage].timing;
   const auto stat=[&](float x,const char* title,float seconds,Color color){
     c.Center(x,228,137,title,13,muted);
     c.Center(x,246,137,seconds<0?"-":stamp(seconds)+"s",18,color);
   };
   stat(629,"Locked beam",toll.lock>0?toll.lock:-1,amber);
   const auto& section=t.stages[stage];
   stat(775,"Jump cue",section.cueAt>=0 && section.opening>=0?section.opening-section.cueAt:-1,gold);
   stat(918,"Time to strike",toll.Clean()?B::replies[stage]:-1,mint);
 } else if(t.crossfire) {
   const auto& a=t.stages[stage];
   metric(629,"Damage dealt",a.dealt,mint);
   metric(775,"Health lost",a.arena,red);
   c.Center(918,228,137,"Time to strike",13,muted);
   c.Center(918,246,137,stamp(B::breaches[stage])+"s",18,gold);
 } else {
   metric(629,"Health lost",f.lost,red);
   metric(775,"All shields",f.blocked,cyan);
   metric(918,"Rune share",f.rune,gold);
 }
 c.FitText(625,294,221,"Stage breakdown",17,gold);
 c.Inset({619,321,449,133});
 const bool both=bool(review.runs[1-review.side]);
 const auto column=[&](int i){return both?856+103.f*i:915.f;};
 const float span=both?99.f:140.f;
 for(int i=0;i<2;++i)if(review.runs[i]) {
   const auto& a=review.runs[i]->stages[stage];
   const std::string name=pair.Active()?(i?"B   ":"A   "):"";
   c.Center(column(i),294,span,name+(a.start<0?"-":stamp(a.end-a.start)+"s"),16,trialTint[i]);
 }
 const auto row=[&](int n,const char* label,auto value) {
   const float y=326+n*24.f;
   if(n%2)c.RectFill({624,y-1,439,23},{.16f,.13f,.09f,.55f});
   c.FitText(635,y,both?218.f:269.f,label,15,muted);
   for(int i=0;i<2;++i)if(review.runs[i]) {
     const auto& a=review.runs[i]->stages[stage];
     c.Center(column(i),y,span,a.start<0?"-":value(a),15,both?trialTint[i]:ink);
   }
 };
 if(t.cadence) {
   const auto& v=t.stages[stage].timing;
   const auto measured=[&](float sec){return sec<0?std::string("-"):stamp(sec)+"s";};
   const auto distance=[&](float m){
     if(v.verdict==B::Test::Pending)return std::string("-");
     // Match the centimetre precision of the arena inset. Rounding up
     // would turn a displayed 1.11 m into 112 cm in the adjacent panel.
     const auto cm=std::lround(std::abs(m)*100);
     return (!cm && m!=0?std::string("<1"):std::to_string(cm))+" "+tr("cm");
   };
   row(0,"Exit after lock",[&](const T::Stage& a){return measured(a.timing.exit);});
   row(1,v.edge>0?"Beyond beam edge":"Still inside beam",[&](const T::Stage& a){return distance(a.timing.edge);});
   row(2,"Takeoff before impact",[&](const T::Stage& a){return measured(a.timing.jump);});
   row(3,v.height>=B::jumpClearance?"Above pulse":"Below pulse",
     [&](const T::Stage& a){return distance(a.timing.height-B::jumpClearance);});
   row(4,"Hit after impact",[&](const T::Stage& a){return measured(a.timing.counter);});
 } else if(t.crossfire) {
   row(0,"Pulses",[](const T::Stage& a){return std::to_string(a.pulses);});
   row(1,"Clean dodges",[](const T::Stage& a){return std::to_string(a.breaches);});
   row(2,"Counters",[](const T::Stage& a){return std::to_string(a.counters);});
   row(3,"Unanswered openings",[](const T::Stage& a){return std::to_string(a.breaches-a.counters);});
   row(4,"Mistakes",[](const T::Stage& a){return std::to_string(a.errors);});
 } else {
   row(0,"Hits / attacks",[](const T::Stage& a){return std::to_string(a.contacts)+" / "+std::to_string(a.attacks);});
   row(1,"Health lost to enemies",[](const T::Stage& a){return Number(a.enemy);});
   row(2,"Health lost to the arena",[](const T::Stage& a){return Number(a.arena);});
   row(3,"All shields / rune share",[](const T::Stage& a){return Number(a.blocked)+" / "+Number(a.rune);});
   row(4,"Mistakes / potions",[](const T::Stage& a){return std::to_string(a.errors)+" / "+std::to_string(a.potions);});
 }
 if(pair.Active()) {
   const auto& kit=pair.kits[review.side];
   c.FitText(625,462,441,std::string(review.side?"B    ":"A    ")+tr(TrialTemper(kit.temper))+"    /    "+
     tr(rpg::RuneState::Name(kit.rune)),16,tint);
 } else c.Center(625,462,435,t.Choir() && t.stages[0].duet?"Duet":"Practice record",15,tint);
 if(t.cadence) {
   c.FitText(217,490,210,"Jump height",15,cyan);
   c.FitText(432,491,259,"Jump on the gold mark",14,amber);
   c.FitText(711,491,347,"Diamonds mark impact and counterattack",14,muted);
 } else if(t.crossfire) {
   c.FitText(217,490,204,"Jump height",15,cyan);
   c.FitText(430,491,625,"Lines mark pulses. Diamonds mark counters. Red means a miss.",14,muted);
 } else {
   c.FitText(217,490,250,tr("Health")+"   "+Number(f.hp)+" / "+Number(t.maximum),15,mint);
   c.FitText(488,491,571,"Red marks show damage or mistakes. Blue marks show absorption.",14,muted);
 }
 Timeline(c,t,review,layout,mx,my);
 button({216,584,107,36},"<   Previous",Action::ReviewStep,-1);
 button({330,584,162,36},review.playing?"Space   Pause":"Space   Play",Action::ReviewPlay);
 button({499,584,107,36},"Next   >",Action::ReviewStep,1);
 button({613,584,pair.Active()?135.f:260.f,36},review.stopAt>=0?"V   Return":"V   Replay 3s",Action::ReviewLeadIn,0,review.cursor>0 || review.stopAt>=0);
 if(pair.Active())button({755,584,134,36},review.side?"Tab   View A":"Tab   View B",Action::ReviewSwap,0,bool(review.runs[1-review.side]));
 button({896,584,168,36},"Esc   Results",Action::Close);
 c.Center(215,625,850,review.unavailable?"Could not restore this warning. Select another contact.":
   "Arrows   Events      Shift + arrows   Damage and mistakes      Drag the graph to rewind",14,review.unavailable?red:muted);
}
}
