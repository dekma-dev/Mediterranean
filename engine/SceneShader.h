#pragma once
#include "engine/SkinPaletteLayout.h"
#define RPG_SHADER_TEXT_INNER(value) #value
#define RPG_SHADER_TEXT(value) RPG_SHADER_TEXT_INNER(value)
// Keep each raw literal below MSVC's 16 KiB token limit. Adjacent literals
// concatenate into the same shader source, without runtime loading or copies.
inline constexpr char sceneShader[] =
"#define RPG_SKIN_ROWS " RPG_SHADER_TEXT(RPG_SKIN_ROWS) "\n"
"#define RPG_SKIN_JOINT_ROWS " RPG_SHADER_TEXT(RPG_SKIN_JOINT_ROWS) "\n"
"#define RPG_SKIN_NORMAL_ROW " RPG_SHADER_TEXT(RPG_SKIN_NORMAL_ROW) "\n"
"#define RPG_SKIN_COLOR_ROW " RPG_SHADER_TEXT(RPG_SKIN_COLOR_ROW) "\n"
"#define RPG_SKIN_VOLUME_ROW " RPG_SHADER_TEXT(RPG_SKIN_VOLUME_ROW) "\n"
"#define RPG_SKIN_VOLUME_ROWS " RPG_SHADER_TEXT(RPG_SKIN_VOLUME_ROWS) "\n"
"#define RPG_SKIN_DEFORMATION_ROW " RPG_SHADER_TEXT(RPG_SKIN_DEFORMATION_ROW) "\n"
"#define RPG_SKIN_CONTACT_ROW " RPG_SHADER_TEXT(RPG_SKIN_CONTACT_ROW) "\n"
"#define RPG_SKIN_DRAPE_ROW " RPG_SHADER_TEXT(RPG_SKIN_DRAPE_ROW) "\n"
"#define RPG_SKIN_DRAPE_COUNT " RPG_SHADER_TEXT(RPG_SKIN_DRAPE_COUNT) "\n"
"#define RPG_SKIN_DRAPE_WIDTH " RPG_SHADER_TEXT(RPG_SKIN_DRAPE_WIDTH) "\n"
"#define RPG_SKIN_CLOAK_LEG_ROW " RPG_SHADER_TEXT(RPG_SKIN_CLOAK_LEG_ROW) "\n"
R"(
cbuffer Scene : register(b0) {
 matrix world; matrix wvp; matrix normalWorld; matrix shadowVP[2];
 float4 color; float4 eyeAndHud;
 float4 sun; float4 atmosphere;
};
Texture2DArray materials : register(t0);
Texture2DArray<float> shadowMap : register(t1);
Texture2D<float> fontAtlas : register(t2);
Texture2D<float4> mapArtwork : register(t3);
Texture2D<float4> terrainSurface : register(t4);
Texture2D<float4> uiFrame : register(t5);
Texture2D<float4> uiHall : register(t6);
Texture2D<float4> uiIcons : register(t7);
Texture2D<float> cloudLightField : register(t8);
// t9 is the body palette, including pixel-stage clothing-region lookup.
Texture2D<float4> combatSpells : register(t13);
Texture2D<float4> classSpells : register(t12);
Texture2D<float4> priestSpells : register(t17);
Texture2D<float4> effectArtwork : register(t14);
Texture2D<float> effectSceneDepth : register(t15);
Texture2DArray surfaceColor : register(t10);
Texture2DArray surfaceNormal : register(t11);
Texture2DArray surfaceColorSmall : register(t19);
Texture2DArray surfaceNormalSmall : register(t20);
// x = texture half extent in metres, y = east/west/south limit,
// z = north limit. Zero extent selects the analytic reference.
cbuffer CloudField : register(b3) { float4 cloudField; };
struct CombatLight { float4 positionRadius; float4 colorPower; };
struct SearchBeam { float4 originRadius; float4 axis; };
cbuffer CombatLights : register(b4) {
 float4 combatLightCount;
 CombatLight combatLights[4];
 float4 canopyPlayer,canopyOpponent;
 SearchBeam searchBeams[2];
 float4 soleContacts[16];
};
struct SpellVolume { float4 centerKind; float4 rightRadius; float4 upRadius; float4 axisRadius; float4 clock; float4 tint; };
cbuffer SpellVolumes : register(b5) { SpellVolume spellVolumes[24]; };
SamplerState fontSampler : register(s2);
SamplerState surfaceSampler : register(s0);
SamplerComparisonState shadowSampler : register(s1);
)"
#include "engine/CreatorShader.h"
R"(
struct VIn { float3 p : POSITION; float3 n : NORMAL; float4 tint : COLOR; };
struct InstanceIn {
 float3 p : POSITION; float3 n : NORMAL; float4 tint : COLOR;
 float4 w0 : WORLD0; float4 w1 : WORLD1; float4 w2 : WORLD2; float4 w3 : WORLD3;
 float4 n0 : INORMAL0; float4 n1 : INORMAL1; float4 n2 : INORMAL2; float4 n3 : INORMAL3;
 float4 paint : PAINT; float4 surface : SURFACE;
};
struct VOut {
 float4 p : SV_POSITION; float3 n : NORMAL; float3 wp : TEXCOORD0;
 float4 tint : COLOR; float4 shadow : TEXCOORD1; nointerpolation float material : TEXCOORD2;
 float4 detailShadow : TEXCOORD3;
 float3 tp : TEXCOORD4; float3 tn : TEXCOORD5;
 float cloudLight : TEXCOORD6;
 nointerpolation float receiverPlane : TEXCOORD7;
 nointerpolation uint bodyStyle : TEXCOORD8;
 float3 hair : TEXCOORD9;
 float3 hairDirection : TEXCOORD10;
 nointerpolation float4 creator : TEXCOORD11;
 nointerpolation uint hero : TEXCOORD12;
 nointerpolation float4 complexion : TEXCOORD13;
 nointerpolation float2 portraitDetail : TEXCOORD14;
};
float CloudSunlight(float3 position);
float SurfaceCloudSunlight(float3 position);
// The HUD buffer is already in clip space. It never consumes scene constants.
struct HudOut { float4 p:SV_POSITION; float3 wp:TEXCOORD0; float4 tint:COLOR; };
HudOut VSMain(VIn i) {
 HudOut o; o.p=float4(i.p,1); o.wp=i.n; o.tint=i.tint; return o;
}
StructuredBuffer<float4> bodyRows : register(t9);
// Uniform cubic B-spline in the undeformed pattern. Two continuous
// derivatives keep a rolled pleat from kinking across a guide line.
float3 DrapeRow(uint base,float u,out float3 du) {
 const int last=RPG_SKIN_DRAPE_WIDTH-1;
 float x=saturate(.5+.5*u)*last;
 int i=min((int)x,last-1);
 float t=x-i;
 float3 a=bodyRows[base+max(0,i-1)].xyz,b=bodyRows[base+i].xyz;
 float3 c=bodyRows[base+i+1].xyz,d=bodyRows[base+min(i+2,last)].xyz;
 // A repeated endpoint halves the tangent, then overshoots it one
 // stitch inwards. Extend the free binding along its last segment.
 if(i==0)a=2*b-c;
 if(i==last-1)d=2*c-b;
 float3 first=.5*(c-a),second=.5*(a-2*b+c),third=(d-a+3*(b-c))/6;
 du=(first+t*(2*second+3*t*third))*(.5*last);
 // The turned corners project a few millimetres outside the backing
 // where a torn hem cuts across the flare. Continue along the end
 // tangent there. Clamping just the position crushed the last stitch.
 return (a+4*b+c)/6+t*(first+t*(second+t*third))+du*(u-clamp(u,-1,1));
}
// Drop and half-width gain of the two patterns in BuildMesh.
float2 CloakPattern(float cut) {
 return abs(cut)==1?float2(.88,.11):float2(.82,.14);
}
float3 DrapeOffset(float3 p,uint actor,float cut,out float3 dx,out float3 dy) {
 const int last=RPG_SKIN_DRAPE_COUNT-1;
 uint base=actor*RPG_SKIN_ROWS+RPG_SKIN_DRAPE_ROW;
 // Keep the last sample at the actual binding on both cloak patterns.
 float2 size=CloakPattern(cut);
 float t=saturate(-p.y/size.x),span=.22+size.y*t,u=p.x/span;
 float v=t*last;
 int j=min((int)v,last-1);
 float q=v-j,q2=q*q,q3=q*q2;
 float3 da,db,dc,dd;
 float3 a=DrapeRow(base+RPG_SKIN_DRAPE_WIDTH*max(j-1,0),u,da);
 float3 b=DrapeRow(base+RPG_SKIN_DRAPE_WIDTH*j,u,db);
 float3 c=DrapeRow(base+RPG_SKIN_DRAPE_WIDTH*(j+1),u,dc);
 float3 d=DrapeRow(base+RPG_SKIN_DRAPE_WIDTH*min(j+2,last),u,dd);
 if(j==0){a=2*b-c;da=2*db-dc;}
 if(j==last-1){d=2*c-b;dd=2*dc-db;}
 float4 w=float4(1-3*q+3*q2-q3,4-6*q2+3*q3,1+3*q+3*q2-3*q3,q3)/6;
 float4 dw=.5*float4(-1+2*q-q2,-4*q+3*q2,1+2*q-3*q2,q2);
 dx=(w.x*da+w.y*db+w.z*dc+w.w*dd)/span;
 dy=(size.y*u*dx-last*(dw.x*a+dw.y*b+dw.z*c+dw.w*d))/size.x;
 return w.x*a+w.y*b+w.z*c+w.w*d;
}
// The projected sheet carries the broad motion. Transport the sculpted
// pleats and lining around its tangent plane. A constant Z displacement
// shears the weave as the lower corners swing away from the back.
void FittedCloak(inout float3 p,inout float3 n,uint actor,float4 ripple,float flutter) {
 float3 du,dv;
 float3 offset=DrapeOffset(p,actor,ripple.w,du,dv);
 float2 size=CloakPattern(ripple.w);
 float t=saturate(-p.y/size.x),span=.22+size.y*t,u=p.x/span;
 float bow=abs(ripple.w)==1?.04:0;
 float z=-.025-.115*t*t-.035*u*u-bow*sin(3.14159265*t);
 float sx=-.070*u/span;
 float sy=(.23*t+bow*3.14159265*cos(3.14159265*t)+sx*size.y*u)/size.x;
 float3 tx=float3(1,0,sx),ty=float3(0,1,sy);
 float3 rest=normalize(cross(tx,ty));
 float3 moved=normalize(cross(tx+du,ty+dv));
 float3 axis=cross(rest,moved);
 float3 turn=cross(axis,float3(0,0,1));
 turn+=cross(axis,turn)/max(.001,1+dot(rest,moved));
 float3 dz=float3(0,0,1)+turn;
 float3 dx=float3(1,0,0)+du-turn*sx;
 float3 dy=float3(0,1,0)+dv-turn*sy;
 // Short waves ripple across the broad moving folds. Include their
 // derivative so raking light reaches the lining and the outer wool alike.
 float phase=ripple.x-3.3*t+(12.56637+8*ripple.y*t)*u;
 float amp=.065*flutter*t*t;
 float sn=sin(phase),cs=cos(phase);
 float across=amp*cs*(12.56637+8*ripple.y*t)/span;
 float along=(.13*flutter*t*sn+amp*cs*(-3.3+8*ripple.y*u)-across*size.y*u)/size.x;
 dx-=dz*across;
 dy+=dz*along;
 p+=offset+turn*(p.z-z)-dz*(amp*sn);
 n=n.x*cross(dy,dz)+n.y*cross(dz,dx)+n.z*cross(dx,dy);
 if(ripple.w<0) {
  float lateral=abs(p.x-(.165-.395*t));
  float strap=(1-smoothstep(.063,.177,lateral))*smoothstep(0,.12,t)*(1-smoothstep(.49,.79,t));
  float clearance=-.067-.012*t+.005*sin(p.x*43+5*t);
  float gap=max(.014-abs(clearance-p.z),0)/.014;
  p.z=lerp(p.z,max(p.z,clearance)+.0035*gap*gap,strap);
 }
}
// Unsimulated previews and actors without a player cloth palette.
float3 CloakPoint(float3 p,float4 surface,float4 hem,float4 ripple) {
 float2 size=surface.y>1.5?CloakPattern(ripple.w):float2(.88,.12);
 float drop=size.x,flare=size.y;
 float t=saturate(-p.y/drop),t2=t*t,t3=t2*t;
 float2 mid=float2(surface.z,surface.w-.001);
 float2 edge=hem.xy;
 float2 bend=(8*mid-edge)*t2+(2*edge-8*mid)*t3;
 // Advect folds down the hanging fabric. The free edges flutter independently
 // while the pinned shoulder band retains its position and normal.
 float freeHem=t2*(.25+.75*t),u=p.x/(.22+flare*t);
 // Roll the two outer corners over the shoulders. Only the upper seam of
 // the player cloak needs fitting, the simulated hem keeps its full sweep.
 if(surface.y>1.5) {
  float seam=1-smoothstep(0,.335,t);
  float edgeFit=seam*u*u*(1.36-.36*u*u);
  p.z+=.063*edgeFit;
  p.y-=.046*edgeFit;
  p.x*=1-.202*seam;
 }
 // The controller wraps at 2 pi. Integer harmonics keep both displacement
 // and velocity continuous at that boundary. Delay the outside folds as
 // the pinned cloth twists, with most of the billow at the free corners.
 float3 rest=p;
 float phase=ripple.x-6.3*t+8*ripple.y*u*t;
 float fine=surface.y>1.5?.078:.36;
 float wave=hem.z*freeHem*(.76+.24*u*u)*(sin(phase+(surface.y>1.5?1.42:2.7)*u)
   +(surface.y>1.5?.125:.36)*sin(2*phase-4*u+1.3*t));
 wave+=hem.z*fine*freeHem*sin(4*3.14159265*u+phase+3*t);
 p.x+=bend.x+ripple.y*t2*sin(5*p.x);
 p.z-=max(0,bend.y)+wave+ripple.y*t2*p.x;
 p.y+=hem.z*.18*t2*sin(ripple.x-5*t+8*p.x);
 // The hem rises along an arc as it trails; horizontal displacement must not
 // stretch a hanging sheet to a longer length. Keep a smooth back envelope
 // around the torso/hips while preserving the pinned shoulder seam.
 p.y+=(drop-sqrt(max(.34,drop*drop-dot(edge,edge))))*t2;
 if(surface.y>1.5) {
  // Carry the depth of each pleat around the local tangent of the
  // centre seam. Pushing the folded surface straight back lengthens
  // the outside of every ridge. Under load the folds close across the
  // width and the weighted binding lifts as it draws in.
  float neutral=-.025-.115*t*t-.035*u*u-(abs(ripple.w)==1?.04*sin(3.14159265*t):0);
  float pleat=rest.z-neutral;
  float slope=(2*(8*mid.y-edge.y)*t+3*(2*edge.y-8*mid.y)*t2)/drop;
  float angle=atan(slope)*.53*smoothstep(.08,.37,t);
  float moving=smoothstep(.045,.28,length(edge)+.15*abs(ripple.z));
  p.y+=.013*moving*smoothstep(.27,.79,t)-pleat*sin(angle);
  p.z+=pleat*(cos(angle)-1-.19*moving*smoothstep(.27,.92,t));
  p.x*=1-.041*moving*smoothstep(.315,.96,t);
 }
 if(surface.y>1.5) {
  // The shoulder seam follows the clavicles. Let the free fabric hang
  // towards gravity and trail in the direction of travel during a cut.
  float release=smoothstep(.10,1,t);
  float pitch=-hem.w*(.66*release);
  float yaw=release*(1.12*ripple.y-.40*ripple.z);
  float2 sc=float2(sin(pitch),cos(pitch));
  p.yz=p.yz*sc.y+float2(-p.z,p.y)*sc.x;
  sc=float2(sin(yaw),cos(yaw));
  p.xz=p.xz*sc.y+float2(p.z,-p.x)*sc.x;
 }
 if(surface.y>1.5) {
  // The free sheet peels away where the rolled yoke ends (t=.335).
  // Limit extension after adding chest rotation and inertia. Measure each
  // vertex from its own stitch, including the raised back of the guard cut.
  float3 anchor=float3((.22+.24*flare)*u,-.24*drop,-.032-.035*u*u-(abs(ripple.w)==1?.027:0));
  float3 arm=p-anchor,pattern=rest-anchor;
  float extension=1-sqrt(dot(pattern,pattern)/max(.0001,dot(arm,arm)));
  // Round the transition to tension so the normals remain continuous.
  float soft=max(.018-abs(extension),0);
  float pull=max(extension,0)+soft*soft*(.25/.018);
  p-=arm*(pull*smoothstep(.225,.78,t));
 }
 float envelope=-.025-.070*sin(t*3.14159265)-.025*t2;
 float clear=max(.006-abs(p.z-envelope),0)/.006;
 float outside=min(p.z,envelope)-.0015*clear*clear;
 // Below the belt the two articulated leg supports take over. A flat
 // back plane running to the hem pins one corner during a cross-body cut.
 float back=surface.y>1.5?1-smoothstep(.48,.92,t):1;
 p.z=lerp(p.z,outside,smoothstep(0,.20,t)*(1-smoothstep(.18,.34,abs(p.x)))*back);
 // The fitted scout case rests on two saddles. Constrain cloth inside the
 // diagonal footprint, then progressively release it below the iron shoe.
 if(ripple.w<0 && surface.y>1.5) {
  float lateral=abs(p.x-(.165-.395*t));
  float strap=(1-smoothstep(.063,.177,lateral))*smoothstep(0,.12,t)*(1-smoothstep(.49,.79,t));
  float clearance=-.067-.012*t+.005*sin(p.x*43+5*t);
  float gap=max(.014-abs(clearance-p.z),0)/.014;
  p.z=lerp(p.z,max(p.z,clearance)+.0035*gap*gap,strap);
 }
 return p;
}
// A tapered band swept along a solved limb, seen from behind the cloak.
// Maximise depth over the whole segment. Projecting just onto XY misses
// the upturned heel when the shin points directly back at the viewer.
float3 ClothSupport(float3 p,float4 a,float4 b) {
 float4 d=b-a;
 float k=5.1;
 float t=saturate((dot(p.xy-a.xy,d.xy)+(d.w-d.z)/ (2*k))/max(.000001,dot(d.xy,d.xy)));
 float4 c=a+t*d;
 float2 offset=p.xy-c.xy;
 return float3(p.z-c.z+c.w-k*dot(offset,offset),-2*k*offset);
}
float3 JoinSupport(float3 a,float3 b) {
 // Round the contact at a knee or the gap between the legs. YZ carry
 // the surface gradient, so lighting follows the same rounded profile.
 const float width=.024;
 float t=saturate(.5+.5*(b.x-a.x)/width);
 return lerp(a,b,t)+float3(width*t*(1-t),0,0);
}
void FitCloakLegs(inout float3 p,inout float3 n,uint actor) {
 [branch] if(p.y>-.24)return;
 uint start=actor*RPG_SKIN_ROWS+RPG_SKIN_CLOAK_LEG_ROW;
 float3 contact=float3(-1,0,0);
 [unroll] for(uint k=0;k<2;k++) {
  uint i=start+k*4;
  float4 hip=bodyRows[i],knee=bodyRows[i+1],ankle=bodyRows[i+2],heel=bodyRows[i+3];
  float3 leg=JoinSupport(ClothSupport(p,hip,knee),ClothSupport(p,knee,ankle));
  contact=JoinSupport(contact,JoinSupport(leg,ClothSupport(p,ankle,heel)));
 }
 [branch] if(contact.x<=0)return;
 // Ease into contact over 18 mm. Leave a small amount of through-
 // thickness compliance to keep the front and lining distinct.
 float t=saturate(contact.x/.018);
 float depth=.98*t*(contact.x-.009*t);
 float slope=.98*t;
 float q=saturate((-p.y-.24)/.19);
 float blend=q*q*(3-2*q);
 float2 gradient=contact.yz*(slope*blend);
 gradient.y-=depth*(6/.19)*q*(1-q);
 n.xy=n.xy*(1-slope*blend)+n.z*gradient;
 p.z-=depth*blend;
}
// Player-specific motion in head metres. Moustache and beard sample
// the same patch after identity morphs, including in the depth pass.
float3 MouthMotion(float3 q,float expression) {
 float2 d=(float2(abs(q.x),q.y)-float2(.026,1.700))/float2(.019,.019);
 float corner=exp(-dot(d,d));
 float2 c=(float2(abs(q.x),q.y)-float2(.046,1.737))/float2(.028,.026);
 float cheek=exp(-dot(c,c));
 float jaw=(1-smoothstep(1.672,1.701,q.y))*(1-smoothstep(.040,.092,abs(q.x)));
 float smile=max(0,expression),pain=max(0,-expression);
 float side=clamp(q.x/.013,-1,1);
 return smoothstep(.054,.091,q.z)*float3(
   side*(corner*.0042*expression+cheek*.0016*smile),
   corner*.0068*expression+cheek*.0048*smile-jaw*.004*pain,
   cheek*.003*smile-corner*.002*smile+jaw*.001*pain);
}
float3 FaceDisplacement(float3 p,float blink,float expression,float player,float eyeOffset) {
 // Express the fitted facial regions in metres, independent of the taller
 // normalized neck envelope used by the exported mesh.
 float3 q=p*float3(.265,.42,.26)+float3(0,1.71,.012);
 float ex=(abs(q.x)-eyeOffset-.04203)/.017225,ey=(q.y-1.78325)/.0279;
 float mx=(abs(q.x)-.019875)/.0212,my=(q.y-1.699)/.020;
 // Explicit products avoid pow's undefined negative-base case on SM5 GPUs.
 float eye=exp(-(ex*ex)*(ex*ex))*smoothstep(.0744,.1004,q.z);
 float upper=smoothstep(1.7786,1.78356,q.y);
 float lid=lerp(.0031,-.01333,upper)*exp(-ey*ey);
 // Keep the player's blink local to the eyelids and adjacent brow. Infinite
 // Gaussian tails became visible on the refined forehead through skin bump
 // derivatives. Preserve the established NPC expression field exactly.
 lid*=lerp(1,1-smoothstep(.032,.050,abs(q.y-1.78325)),player);
 float mouth=exp(-mx*mx-my*my)*smoothstep(.0744,.0952,q.z);
 float dy=blink*eye*lid+(1-player)*expression*.00372*mouth;
 // Follow the eyeball surface as the upper lid closes. A purely vertical
 // translation leaves the iris sticking through the skin at full closure.
 float2 orbital=float2((abs(q.x)-eyeOffset-.04205)/.01535,(q.y+dy-1.78241)/.013875);
 float sphere=sqrt(saturate(1-dot(orbital,orbital)));
 float cover=.09406+.0133*sphere+.0025;
 float closure=(abs(q.x)-eyeOffset-.04205)/.023;
 float orbitMask=1-smoothstep(1.0,1.35,dot(orbital,orbital));
 float dz=blink*orbitMask*exp(-closure*closure*closure*closure)*smoothstep(.075,.085,q.z)*max(0,cover-q.z);
 float3 delta=float3(0,dy,dz);
 if(player>0 && expression!=0)delta+=MouthMotion(q,expression);
 return delta/float3(.265,.42,.26);
}
)" R"(
void DeformCloth(inout float3 p,inout float3 n,float4 surface,float partMaterial,float4 bend,float4 ripple) {
 // The handcart axle is worn iron. The timber rims and spokes sit outside
 // the uprights at all three LODs. Transform normals and shadow vertices too.
 [branch] if(surface.w==0 && surface.z==-30 && (abs(p.x)>.73 || partMaterial==13)) {
   float2x2 wheel=float2x2(ripple.x,-ripple.y,ripple.y,ripple.x);
   float2 hub=float2(.51,.16);
   p.yz=hub+mul(wheel,p.yz-hub);
   n.yz=mul(wheel,n.yz);
   return;
 }
 [branch] if(surface.w==0 && surface.z==-20) {
  // A pair of fabric waves travels across the unsupported span. Both
  // crossbars and side seams stay pinned in the shadow and colour passes.
  float2 envelope=max(0,1-4*p.xz*p.xz);
  float phase=atmosphere.x;
  float a=8*p.x+3*p.z+736*phase,b=13*p.x-6*p.z-1152*phase;
  float wave=.021*sin(a)+.008*sin(b);
  float2 rate=.021*cos(a)*float2(8,3)+.008*cos(b)*float2(13,-6);
  float2 gradient=rate*envelope.x*envelope.y-8*p.xz*envelope.yx*wave;
  p.y+=wave*envelope.x*envelope.y;
  n.xz-=n.y*gradient;
  n=normalize(n);
 }
 [branch] if(surface.w==-6) {
  float t=saturate(p.y+.5),k=surface.z;
  float u=t<k?t/k:(1-t)/(1-k),direction=t<k?1/k:-1/(1-k);
  float weight=u*u*(3-2*u),derivative=6*u*(1-u)*direction;
  n.y-=dot(n,bend.xyz)*derivative;p+=bend.xyz*weight;
 }
 [branch] if(surface.w<-2 && surface.w>-3) {
  float halfSpan=bend.x>.1?bend.x:.64;
  float draw=saturate(surface.z),height=saturate(abs(p.y)/halfSpan);
  float pull=clamp(bend.y,-.07,.85);
  float3 nockOffset=float3(bend.z,bend.w,-pull);
  if(partMaterial==6) {
   // Arrow parts have their own material tag in the authored bow mesh.
   float visible=saturate((-surface.w-2.1)/.8);
   float3 nock=float3(0,.035,-.07)+nockOffset;
   float3 axis=float3(0,.035,0)-nock;
   axis=dot(axis,axis)>.000001?normalize(axis):float3(0,0,1);
   float3 across=cross(float3(0,1,0),axis);
   across=dot(across,across)>.00001?normalize(across):float3(1,0,0);
   float3 rise=cross(axis,across),local=p-float3(0,.035,-.07);
   p=nock+(across*local.x+rise*local.y+axis*local.z)*visible;
   n=across*n.x+rise*n.y+axis*n.z;
  } else if(partMaterial==15) {
   // Each straight string half joins the real nock and the deformed tip.
   // A shared .64 m normalization detached the shorter bow's string and
   // treated the off-centre arrow nock as the middle of the bow.
   float side=p.y>=.035?1:-1,span=max(.1,halfSpan-side*.035);
   float along=saturate(abs(p.y-.035)/span);
   float3 tipOffset=float3(0,0,-.08*draw),difference=nockOffset-tipOffset;
   p+=lerp(nockOffset,tipOffset,along);
   n.y=(n.y+side/span*(difference.x*n.x+difference.z*n.z))/max(.05,1-side/span*difference.y);
  } else {
   p.z-=draw*.08*height*height;
   n.y+=draw*.16*p.y/(halfSpan*halfSpan)*n.z;
  }
 }
 [branch] if((surface.w<=-3 && surface.w>=-5)||(surface.w<=-11 && surface.w>=-13)) {
  float blink=saturate(surface.z),expression=clamp(-surface.w-(surface.w<-10?12:4),-1,1);
  float e=.001,player=surface.w<-10?1:0;
  // Follow the same socket as the cornea, including the shadow pass.
  float eyeOffset=player>0 && ripple.x>0?bend.z:0;
  float3 dx=float3(1,0,0)+(FaceDisplacement(p+float3(e,0,0),blink,expression,player,eyeOffset)-FaceDisplacement(p-float3(e,0,0),blink,expression,player,eyeOffset))/(2*e);
  float3 dy=float3(0,1,0)+(FaceDisplacement(p+float3(0,e,0),blink,expression,player,eyeOffset)-FaceDisplacement(p-float3(0,e,0),blink,expression,player,eyeOffset))/(2*e);
  float3 dz=float3(0,0,1)+(FaceDisplacement(p+float3(0,0,e),blink,expression,player,eyeOffset)-FaceDisplacement(p-float3(0,0,e),blink,expression,player,eyeOffset))/(2*e);
  n=n.x*cross(dy,dz)+n.y*cross(dz,dx)+n.z*cross(dx,dy);
  p+=FaceDisplacement(p,blink,expression,player,eyeOffset);
  if(player>0) {
   // The lower boundary of the head and the top cap of the torso overlap.
   // Recess the hidden cut edge and light both sides as the same neck.
   float3 q=p*float3(.265,.42,.26)+float3(0,1.71,.012);
   float root=(1-smoothstep(1.618,1.648,q.y))*smoothstep(.028,.054,length(q.xz));
   float3 radial=float3(q.x,.004,q.z)*float3(.265,.42,.26);
   n=lerp(n,normalize(radial)*length(n),root*.93);
   p.xz-=root*q.xz*float2(.082/.265,.082/.26);
  }
 }
 [branch] if (surface.w>0) {
  float e=.0005;
  uint id=(uint)surface.w;
  [branch] if(id>0) {
   FittedCloak(p,n,id-1,ripple,bend.z);
   FitCloakLegs(p,n,id-1);
   return;
  }
  float3 dx=(CloakPoint(p+float3(e,0,0),surface,bend,ripple)-CloakPoint(p-float3(e,0,0),surface,bend,ripple))/(2*e);
  float3 dy=(CloakPoint(p+float3(0,e,0),surface,bend,ripple)-CloakPoint(p-float3(0,e,0),surface,bend,ripple))/(2*e);
  float3 dz=(CloakPoint(p+float3(0,0,e),surface,bend,ripple)-CloakPoint(p-float3(0,0,e),surface,bend,ripple))/(2*e);
  n=n.x*cross(dy,dz)+n.y*cross(dz,dx)+n.z*cross(dx,dy);
  p=CloakPoint(p,surface,bend,ripple);
 }
}
// Bodies and hands arrive fully posed from their skinning functions.
// Head morphs, cloaks, awnings, carts and bows use the unskinned stream.
float4 ProjectShadow(InstanceIn i) {
 float4x4 object=float4x4(i.w0,i.w1,i.w2,i.w3);
 return mul(mul(float4(i.p,1),object),wvp);
}
float4 VSShadow(InstanceIn i) : SV_POSITION {
 if(i.surface.w<=-11 && i.surface.w>=-13)MorphIdentity(i.p,i.n,i.tint.w,i.n0.w,i.n3.w);
 DeformCloth(i.p,i.n,i.surface,i.tint.w,i.n3,float4(i.n0.w,i.n1.w,i.n2.w,i.paint.a));
 return ProjectShadow(i);
}
float4 VSRigidShadow(InstanceIn i) : SV_POSITION { return ProjectShadow(i); }
// Player hair stores card UV and a constant clump seed in vertex RGB. The
// under-scalp uses seed 1. NPC hair keeps its original albedo vertex colors.
struct HairShadowOut { float4 p:SV_POSITION; float3 hair:TEXCOORD9; nointerpolation float creator:TEXCOORD11; };
)" R"(
void BendHair(inout InstanceIn i) {
 if(i.surface.w==-16 && i.surface.z<0) {
   if(i.tint.w>1)MorphIdentity(i.p,i.n,i.tint.w,i.n0.w,i.n3.w);
   float3 scale=float3(.265,.42,.26);
   if(i.n1.w!=0)i.p+=MouthMotion(i.p*scale+float3(0,1.71,.012),i.n1.w)/scale;
   return;
 }
 if(i.surface.w!=-16)return;
 const float3 metric=float3(.265,.42,.26);
 float3 local=i.p*metric;
 // The normal matrix's spare element encodes Renderer::HairFit. Work
 // relative to the ear socket, before head pitch, stature and actor scale.
 float lining=abs(i.n3.w);
 bool covered=lining>1.5;
 float opening=smoothstep(-.015,.062,local.z);
 if(covered) {
   bool steel=lining>2.5 && lining<3.5;
   bool hood=lining<2.5;
   // The helmet falls away towards the nape. Only compress hair *above*
   // the local rim, otherwise short cuts vanish into the neck at the back.
   float rim=.088+.46*local.z;
   float band=smoothstep(rim-.004,rim+.046,local.y);
   float front=smoothstep(.018,.076,local.z);
   // A cowl has headroom. Limit the outermost locks at the fabric instead
   // of scaling the scalp and opening a bald patch above the temple.
   float contact=max(smoothstep(.115,.146,abs(local.x)),smoothstep(.117,.167,-local.z));
   float crown=smoothstep(.184,.232,local.y);
   float3 cloth=float3(1-.10*contact,1-.12*crown,1-.09*contact);
   float3 fit=hood?lerp(float3(1,1,1),cloth,smoothstep(-.110,.036,local.y)*(1-front)):
                   lerp(float3(1,1,1),float3(.92,.74,.86),band);
   float3 pivot=float3(0,.119,-.008);
   local=(local-pivot)*fit+pivot;
   if(!hood) {
     // Comb the exposed fringe along the rounded brow. Keep the sideburns
     // against the temples and never drag a lock across the eyes.
     float fringe=front*smoothstep(.081,.127,local.y)*(1-smoothstep(.162,.210,local.y));
     local.y-=fringe*(steel?.016:.009);
     float brow=1-smoothstep(.053,.079,abs(local.x));
     float sight=brow*smoothstep(.050,.086,local.z)*smoothstep(.045,.098,local.y);
     float low=.108-local.y;
     local.y+=sight*.5*(low+sqrt(low*low+.000018));
     float r=max(.0001,length(local.xz));
     float radius=.115-.013*abs(local.x)/r-.014*smoothstep(.106,.150,local.y);
     local.xz*=1+fringe*max(0,radius-r)/r;
     if(i.surface.z>0) {
       // Turn face-framing locks behind the cheek guards. Roll the lock
       // around the skull, then release it smoothly below the earlobe.
       // The cheek pieces span 43..120 mm above the attachment. The
       // rolled bottom edge lies closer to the ear than the centre plate.
       float side=smoothstep(.052,.076,abs(local.x));
       float cuff=side*smoothstep(-.137,.031,local.y)*(1-smoothstep(.100,.155,local.y));
       float edge=.045+.007*smoothstep(.037,.080,local.y);
       float d=local.z-edge;
       float radius2=dot(local.xz,local.xz);
       local.z-=cuff*.5*(d+sqrt(d*d+.00028));
       float width=sqrt(max(0,radius2-local.z*local.z));
       // Ease into the side of the lining instead of clipping the tips
       // flat. Loose ends regain their original spread below the jaw.
       float excess=width-.122;
       local.x=sign(local.x)*(width-cuff*.41*(excess+sqrt(excess*excess+.00010)));
     }
   }
   i.p=local/metric;
   i.n/=fit;
 }
 if(i.surface.z<=0 || i.tint.z>.999)return;
 // Both exported plaits stop a few millimetres short of the gathered
 // locks. Tuck the first crossing under the socket on both LODs. The
 // derivative of the same offset corrects the normals around the join.
 if(i.tint.z>.8) {
  float s=saturate((local.y-.012)/.05);
  // Translate an entire cross-section together. Clamping each vertex to the
  // same depth collapses the braid to a thread when viewed from the side.
  float3 tuck=float3(0,.008,covered?.011:.019)/metric;
  if(covered && lining>2.5) {
   float pull=saturate((local.y+.079)/.105);
   float travel=.031/metric.z;
   i.p.z+=travel*pull*pull*(3-2*pull);
   i.n.y-=i.n.z*travel*6*pull*(1-pull)*metric.y/.105;
  }
  i.p+=tuck*(s*s*(3-2*s));
  float rate=6*s*(1-s)*metric.y/.05;
  i.n.y-=dot(i.n,tuck)*rate/(1+tuck.y*rate);
 }
 // Preserve the fitted cap, roots, hairline and brow sockets. The tied
 // styles use the same displacement for the solid plait and the loose ends.
 float extent=i.surface.z;
 float u=saturate((.055-local.y)/extent);
 float3 mid=float3(i.n0.w,i.n1.w,i.n2.w),tip=i.n3.xyz;
 float3 offset=(2*(1-u)*mid+u*tip)*u*u;
 float3 slope=(mid*(4-6*u)+tip*(3*u))*u;
 // Loose side locks have less inward clearance than the rear braid.
 float flank=smoothstep(.035,.085,abs(local.x));
 float3 freedom=float3(1-.70*flank,1,1-.40*flank);
 // Fabric traps the back of the hair. Ends beside the cheeks can
 // swing, but with much less travel than in an uncovered hairstyle.
 if(covered)freedom*=lerp(float3(.08,.16,.05),float3(.42,.64,.36),max(opening,1-smoothstep(-.065,.024,local.y)));
 float3 movement=freedom/metric*(extent/.215);
 i.p+=movement*offset;
 i.n.y+=dot(i.n,movement*slope)*metric.y/extent;
}
HairShadowOut VSHairShadow(InstanceIn i) {
 HairShadowOut o;
 BendHair(i);
 o.p=mul(mul(float4(i.p,1),float4x4(i.w0,i.w1,i.w2,i.w3)),wvp);
 o.hair=i.tint.rgb;o.creator=i.surface.w==-16?1:0;
 if((i.surface.z==-22 || i.surface.z==-21) && i.surface.w==0) {
   o.creator=i.tint.w==8 && i.tint.x<0?(i.surface.z==-22?-1:-3):-2;
   o.hair.x=-i.tint.x;
 }
 return o;
}
// Close foliage and its shadow share coverage. Blend back to the solid
// spray before subpixel needles start opening holes across the crown.
float4 LeafMask(float3 card,bool pine) {
 float2 uv=card.xy;
 uv.x+=sin(uv.y*6+card.z*11)*(.009+.025*card.z);
 uv.y+=sin(uv.x*6+card.z*7)*(.014+.012*card.z);
 uv=clamp(uv,.007,.993);
 float4 field=materials.Sample(surfaceSampler,float3(uv,16));
 float footprint=max(length(ddx(uv)),length(ddy(uv)));
 float fade=pine?smoothstep(.085,.39,footprint):smoothstep(.025,.19,footprint);
 clip(lerp(pine?field.r:field.g,.56,fade)-(pine?.342:.32));
 field.g=lerp(field.g,.69,fade);
 return field;
}
float HairPhase(float3 hair) {
 hair.z=round(hair.z*255)/255;
 return hair.x*(8+floor(hair.z*5))*6.2831853+.20*sin(hair.y*9+hair.z*31)+hair.z*91;
}
float HairCoverage(float3 hair) {
 if(hair.z>.999)return 1;
 hair.z=round(hair.z*255)/255;
 float phase=HairPhase(hair),strand=floor(phase/6.2831853);
 float end=.90+.10*frac(sin(strand*12.9898+hair.z*78.233)*43758.5453);
 float tip=1-smoothstep(end-.055,end,hair.y);
 float edge=smoothstep(0,.09,hair.x)*(1-smoothstep(.91,1,hair.x));
 float resolved=1-smoothstep(1.2,5.0,fwidth(phase));
 float fiber=smoothstep(-.50,.20,sin(phase));
 // When subpixel, converge to area coverage instead of flickering wires.
 float root=smoothstep(0,.07,hair.y+.035*frac(strand*.6180339));
 return root*edge*tip*lerp(.77,fiber,resolved)*(1-smoothstep(.97,1,hair.y));
}
// The old and new grooms run in opposite UV directions. Taper the last
// millimetres at both ends of the eight atlas strips, leaving the solid cap,
// plait, brows, moustache and beard untouched. The phase lives on the card.
float HairEnds(float3 hair) {
 if(hair.z>.30)return 1;
 float across=frac(hair.x*8);
 float edge=abs(2*across-1);
 float filaments=.5+.5*sin(hair.x*543+.85*sin(hair.x*121));
 float reach=.016+.093*edge*edge+.035*filaments;
 float tip=min(hair.y,1-hair.y);
 return smoothstep(reach-.024,reach+.05,tip)* (1-smoothstep(.83,1,edge));
}
void PSHairShadow(HairShadowOut i) {
 if(i.creator<0) {
   if(i.creator!=-2)LeafMask(i.hair,i.creator==-1);
   return;
 }
 clip((i.creator>0?CreatorHairCoverage(i.hair)*HairEnds(i.hair):HairCoverage(i.hair))-.40);
}
VOut WorldVertex(InstanceIn i,bool skipDeformation) {
 if(!skipDeformation)BendHair(i);
 VOut o;
 o.hero=i.surface.y>1.5?1:0;
 o.hair=(i.surface.w==-14 || i.surface.w==-16)?i.tint.rgb:float3(0,0,0);
 o.hairDirection=0;o.creator=0;o.complexion=0;o.portraitDetail=0;
 if(!skipDeformation && i.surface.w<=-11 && i.surface.w>=-13 && i.n0.w>0 && i.n0.w<=32) {
   o.creator=float4(i.n1.w,i.n2.w,i.n3.xy);
   o.complexion=creatorWeights[(uint)i.n0.w*12-1];
   o.portraitDetail=creatorWeights[(uint)i.n0.w*12-2].yz;
 }
 if(i.surface.w==-15)o.creator.xy=float2(i.n0.w,i.n1.w);
 if(i.surface.w==-16)o.creator.xy=float2(1,i.surface.z<0?2:i.n3.w<0?1:0);
 o.bodyStyle=i.surface.w<=-3 && i.surface.w>=-5?0xffffffff:i.surface.w==-7?0xfffffffe:
   i.surface.w<=-11 && i.surface.w>=-13?0xfffffffd:(i.surface.w==-14 || i.surface.w==-16)?0xfffffffc:i.surface.w==-15?0xfffffffb:0;
 float4x4 object=float4x4(i.w0,i.w1,i.w2,i.w3);
 float4x4 normals=float4x4(i.n0,i.n1,i.n2,i.n3);
 float3 undeformed=i.p,undeformedNormal=i.n;
 if(!skipDeformation) {
   if(i.surface.w<=-11 && i.surface.w>=-13)MorphIdentity(i.p,i.n,i.tint.w,i.n0.w,i.n3.w);
   DeformCloth(i.p,i.n,i.surface,i.tint.w,i.n3,float4(i.n0.w,i.n1.w,i.n2.w,i.paint.a));
 }
 float4 position=mul(float4(i.p,1),object);
 o.wp=position.xyz; o.p=mul(position,wvp);
 o.n=normalize(mul(float4(i.n,0),normals).xyz);
 // Hair sheets are exported with separate, correctly wound backs. Lighting
 // follows the surrounding hair volume on either face of a sheet; otherwise
 // overlapping backs form dark rectangular patches through the coverage.
 if((i.surface.w==-14 || i.surface.w==-16) && dot(i.n,float3(i.p.x,max(0,i.p.y-.125),i.p.z))<0)o.n=-o.n;
 if(i.surface.w==-16) {
  // Blend the roots into the fitted cap's normal field. Leave the free ends
  // and braid on their authored normals, and exclude the eyebrow strips.
  float3 radial=i.p*float3(.265,.42,.26)-float3(0,.088,-.008);
  // New locks have differently oriented sheets on top of each other. A
  // continuous ellipsoidal normal field prevents alternating black/white facets.
  if(o.creator.y==1)radial.y=max(-.015,radial.y*.70);
  float strength=smoothstep(.116,.153,i.p.y*.42)*(1-smoothstep(.15,.24,length(radial)));
  float3 volume=normalize(mul(float4(radial/float3(.265,.42,.26),0),object).xyz);
  if(o.creator.y==1) {
    if(dot(o.n,volume)<0)o.n=-o.n;
    o.n=normalize(lerp(o.n,volume,.89));
  }else if(o.creator.y==0)o.n=normalize(lerp(o.n,volume,.78*strength));
 }
 o.receiverPlane=i.surface.w<0?0:1;
 float4 receiver=position;
 bool authoredSkin=i.surface.x==22 && i.tint.w==9;
 // The detailed cascade covers 20 m: a face is only a few shadow texels wide.
 // A local normal offset prevents curved skin/scalp self-shadow striping while
 // leaving the caster silhouette and every other world receiver unchanged.
 if (i.surface.w<0) receiver.xyz+=o.n*((i.surface.w<=-3 && i.surface.w>=-5) || (i.surface.w<=-11 && i.surface.w>=-14) || i.surface.w==-16 || i.surface.w==-7?.0200:i.surface.w<-1?.0007:.0025);
 else if(authoredSkin) {receiver.xyz+=o.n*.0200;o.receiverPlane=0;}
 // Millimetre cloth folds are smaller than the cascade filter footprint.
 // Keep their caster geometry, but receive shadows on the smooth outer shell
 // instead of extrapolating tiny fold triangles across neighbouring folds.
 bool tailoredCloth=i.surface.x==15 || i.surface.x==20 || (i.surface.x==22 && (i.tint.w==15 || i.tint.w==14 || i.tint.w==19 || i.tint.w==20));
 if(tailoredCloth) {receiver.xyz+=o.n*.012;o.receiverPlane=0;}
 // The raised hero plates have small, curved triangles. Receiver-plane bias
 // amplifies their individual slopes into visible diagonal self-shadow bands.
 bool forgedPlate=i.surface.x==18 || i.surface.x==21 || (i.surface.x==22 && (i.tint.w==18 || i.tint.w==21));
 if(forgedPlate) {receiver.xyz+=o.n*.020;o.receiverPlane=0;}
 // Stage texels are much smaller than the landscape cascade. Use the actual
 // footprint at this zoom, including on skinned clothing and alpha hair.
 if(eyeAndHud.w < -1.5) {
   receiver.xyz=position.xyz+o.n*atmosphere.z*(1.3-.65*saturate(dot(o.n,normalize(sun.xyz))));
 }
 o.tint=i.tint*i.paint; o.shadow=mul(receiver,shadowVP[0]);
 if((i.surface.w==-14 || i.surface.w==-16))o.tint=i.paint;
 if(i.surface.w<=-11 && i.surface.w>=-13)o.tint.a=i.paint.a;
 o.detailShadow=mul(receiver,shadowVP[1]); o.material=i.surface.x;
 // Authored vertices carry a validated native material ID in alpha.
 // The special instance material leaves ordinary tint/opacity unchanged.
 if (i.surface.x==22) {
  o.material=i.tint.w;o.tint.a=abs(i.paint.a);
  if(i.paint.a<0)o.tint.rgb=i.tint.rgb*((i.tint.w==15 || i.tint.w==20)?i.paint.rgb:float3(1,1,1));
 }
 // Metric object coordinates follow animated parts instead of sliding through
 // a world-space texture. Projection weights account for nonuniform scaling.
 float3 size=float3(length(i.w0.xyz),length(i.w1.xyz),length(i.w2.xyz));
 if(i.surface.w==0 && i.surface.z<=-18) {
  // Static instances carry a material family, a stable patch offset and
  // the inverse vertical scale for features at authored sill/eave heights.
  o.creator=float4(-i.surface.z,frac(i.w3.x*.37+i.w3.z*.13),0,1/max(.0001,size.y));
  if(i.surface.z==-30)o.creator.xy=float2(18,.47);
  if(i.surface.z==-31){o.tint=i.paint;o.material=23;}
  if(o.creator.x==25 || o.creator.x==26) {
    bool pitch=undeformed.y>(o.creator.x==25?1.72:2.34);
    // The old archive classifies alternate slates as worn metal. Keep the
    // door ironwork and window shutters separate from both roof pitches.
    if(pitch && o.material==13 && i.tint.b>i.tint.r*1.22){o.material=5;o.creator.z=1;}
    if(!pitch && o.material==5)o.material=13;
    if(o.material==3 && i.tint.r<0){o.tint.r=-o.tint.r;o.creator.z=1;}
  }
 }
 if(i.surface.x==20 && i.surface.w==0 && i.surface.z==0)o.creator.x=-9;
 o.tp=undeformed*size; o.tn=normalize(undeformedNormal/max(size,.00001));
 if(i.surface.w>0)o.tint.a=1; // The opaque cloak stores binding distance in vertex alpha.
 if(o.hero && i.surface.w>0 && o.material==15) {
   // Cloak coordinates before wind, articulation and actor stature. Reuse
   // the otherwise idle attachment channels to keep the instance layout.
   o.tp=undeformed;
   o.hair.x=i.tint.w;
   o.creator.y=abs(i.paint.a);
   o.creator.z=4;
   o.tint=float4(i.paint.rgb,1);
 }
 if(i.surface.w<=-11 && i.surface.w>=-13) {
  // Creator decals are authored in head-native metres, independent of stature,
  // portrait zoom and the parent's world scale.
  o.tp=undeformed*float3(.265,.42,.26);o.tn=normalize(undeformedNormal/float3(.265,.42,.26));
 }
 if((i.surface.w==-14 || i.surface.w==-16)) {
  float3 volume=o.tn;
  if(dot(undeformedNormal,float3(i.p.x,max(0,i.p.y-.125),i.p.z))<0)volume=-volume;
  float3 comb=float3(.26,-1,.12);
  float3 tangent=comb-volume*dot(comb,volume);
  // A continuous root-to-tip comb field for these swept, unbraided grooms.
  // Interpolating it avoids screen-derivative spikes where cards overlap.
  o.hairDirection=mul(float4(tangent/max(size,.00001),0),object).xyz;
  if(i.surface.w==-16) {
   float3 sweep=mul(float4(comb/max(size,.00001),0),object).xyz;
   o.hairDirection=sweep-o.n*dot(sweep,o.n);
  }
 }
 if(i.surface.w==-15) {
  // Canonical globe coordinates keep the same iris proportion at both statures.
  o.tp=undeformed*float3(.0307,.02775,.0266);o.tp.xy-=i.n3.xy;
  float3 sight=eyeAndHud.xyz-position.xyz;
  o.hairDirection=float3(dot(sight,i.w0.xyz/max(size.x,.00001)),dot(sight,i.w1.xyz/max(size.y,.00001)),dot(sight,i.w2.xyz/max(size.z,.00001)));
 }
 // The cloud footprint spans hundreds of metres. Interpolating this slow field
 // avoids a volume integration in every opaque pixel, including overdraw.
 o.cloudLight=1;
 [branch] if (eyeAndHud.w>=0) o.cloudLight=SurfaceCloudSunlight(position.xyz);
 return o;
}
VOut VSWorld(InstanceIn i) { return WorldVertex(i,false); }
// CPU verifies the complete batch, including the moving cart and canopy
// exceptions. Fold the verified zero into the shared lighting/material code.
VOut VSRigid(InstanceIn i) { i.surface.w=0; return WorldVertex(i,true); }
)" R"(
// A shared palette is reused by color, both shadow cascades and portraits.
// Float4 elements avoid the SM5 2048-byte structured-element limit.
)"
#include "engine/WardrobeShader.inc"
R"(
matrix BodyMatrix(uint actor,uint joint,bool normal) {
 uint base=actor*RPG_SKIN_ROWS+(normal?RPG_SKIN_NORMAL_ROW:0)+joint*RPG_SKIN_JOINT_ROWS;
 return transpose(matrix(bodyRows[base],bodyRows[base+1],bodyRows[base+2],bodyRows[base+3]));
}
StructuredBuffer<float4> blendWeights : register(t25);
struct SkinIn { InstanceIn object; uint4 bones : BLENDINDICES; uint weightIndex : BLENDWEIGHT; };
void GarmentLag(inout InstanceIn i) {
 [branch] if(i.surface.w==-8) {
  float length=max(.2,1-i.n3.z),t=saturate((1-i.p.y)/length);
  float2 drag=i.n3.xy;
  i.p.x+=drag.x*t*t;i.p.z-=drag.y*t*t;
  i.n.y+=2*t/length*(drag.x*i.n.x-drag.y*i.n.z);
 }
}
float3 CoveredBodyPoint(float3 p,float fittedWarrior) {
 // A continuous under-layer fit avoids seams between material-region IDs.
 // It is enabled only beneath the three layered class outfits. Neck, exposed
 // arms and lower legs retain the authored anatomy, as does the unequipped body.
 float torso=smoothstep(1.00,1.08,p.y)*(1-smoothstep(1.42,1.50,p.y))*(1-smoothstep(.18,.25,abs(p.x)));
 float hips=smoothstep(.64,.73,p.y)*(1-smoothstep(.97,1.06,p.y))*(1-smoothstep(.26,.32,abs(p.x)));
 // The upper anatomy is refitted; the retained waist/skirt meshes still use
 // their original under-layer clearance. Do not widen hips beneath them.
 p.x*=1-max(.08*torso,.17*hips);p.z*=1-max(.12*torso,.24*hips);
 // The anatomical neck cap has arm influences; beneath the fitted collar it
 // needs clearance during shoulder motion. This affects only the hidden body
 // under-layer, never the separately drawn head, hair, eyes or facial shader.
 float collar=fittedWarrior*smoothstep(1.43,1.51,p.y)*(1-smoothstep(.12,.21,abs(p.x)));
 p.x*=1-.28*collar;p.z*=1-.28*collar;p.y-=.02*collar;return p;
}
float3 VolumeRotate(float4 q,float3 p) {
 return p+2*cross(q.xyz,cross(q.xyz,p)+q.w*p);
}
float3 VolumeTranslation(float4 q,float4 d) {
 return 2*(q.w*d.xyz-d.w*q.xyz+cross(q.xyz,d.xyz));
}
// The rigid bracer rolls with the elbow, while the sleeve also inherits
// palm twist. Ease the lining under the rim after the final skin blend.
void FitCuff(inout float3 p,inout float3 n,uint actor,bool second,bool upper,float weight) {
 uint row=actor*RPG_SKIN_ROWS+RPG_SKIN_NORMAL_ROW+RPG_SKIN_CONTACT_ROW+(second?2:0)+(upper?RPG_SKIN_JOINT_ROWS:0);
 float4 wrist=bodyRows[row],elbow=bodyRows[row+1];
 if(wrist.w<=0 || elbow.w<=0)return;
 float3 axis=normalize(elbow.xyz-wrist.xyz);
 float t=dot(p-wrist.xyz,axis);
 float3 radial=p-wrist.xyz-axis*t;
 float r=length(radial);
 float radius=wrist.w*(1+.49*saturate(t/elbow.w));
 float blend=smoothstep(-.029,.004,t)*(1-smoothstep(elbow.w-.005,elbow.w+.046,t));
 // Ease out below the shoulder. A few residual bicep weights on the
 // chest must never drag the breastplate onto the upper arm.
 if(upper)blend*=smoothstep(.06,.64,weight)*(1-smoothstep(.115,.157,r));
 float excess=max(0,r-radius);
 float3 outward=radial/max(.0001,r);
 p-=outward*(blend*excess);
 float3 lining=outward-axis*(.49*wrist.w/elbow.w);
 n=normalize(lerp(n,lining,smoothstep(0,.009,excess)*blend*saturate(dot(outward,n))));
}
void SkinBody(inout InstanceIn i,uint4 joints,float4 weights) {
 // The same mesh is inspectable without an actor in the equipment gallery.
 // Do not fetch an absent/unrelated body palette for a bind-pose preview.
 if(i.surface.w==-9)return;
 float3 bind=i.p;
 [branch] if(i.surface.w==-17 && i.n3.x>.0001)BendBoot(i.p,i.n,i.n3.xyz);
 GarmentLag(i);
 uint actor=(uint)i.surface.z;
 // Seat the mail in the leather welt in bind space, before either thigh
 // rotates. The long coats and the gorget use different garment cuts.
 if(i.surface.w==-8 && i.n3.z<.79 && i.tint.w==21) {
  i.p.y+=.023;
  i.p.z-=.010;
 }
 [branch] if(i.surface.x==22 && i.surface.w==0 && i.n0.w==5 && i.tint.w>17 && i.tint.w<18) {
  // Same actor, simulation clock and turn impulse as the free cape. Keep
  // both sides of each strip together and its sewn root exactly fixed.
  uint code=(uint)round(frac(i.tint.w)*1024);
  float t=(code&7)/6.0;
  float4 flow=bodyRows[actor*RPG_SKIN_ROWS+RPG_SKIN_CONTACT_ROW+3];
  float delay=1.6*t+.12*(code>>4);
  float lift=flow.x*(flow.y*cos(delay)-flow.z*sin(delay));
  float wind=flow.x*.22+.14*lift;
  i.p+=t*t*float3(.19*flow.w+.056*lift,.16*lift,-wind);
  i.n=normalize(i.n+t*float3(1.8*flow.w,2.7*lift,-3*wind));
 }
 [branch] if(i.surface.w==-8 && i.n3.z>=.79) {
  float4 fit=bodyRows[actor*RPG_SKIN_ROWS+RPG_SKIN_DEFORMATION_ROW];
  if(fit.z>0 && i.n3.w>1.5) {
   // The original buckle sits behind the skirt. Fit the strap and its
   // hardware together, tapering to the existing quiver socket above it.
   float waist=1-smoothstep(.974,1.0,bind.y);
   float2 scale=1+waist*float2(.083,.182+.024*fit.w);
   i.p.xz*=scale;i.n.xz/=scale;
   i.p.z+=.004*waist;
   // Keep the clasp pinned. Loose hip pockets lag behind a turn and swing
   // from their straps instead of following the motion of the knee.
   float4 flow=bodyRows[actor*RPG_SKIN_ROWS+RPG_SKIN_CONTACT_ROW+3];
   float loose=smoothstep(.15,.21,abs(bind.x))*(1-smoothstep(.73,.92,bind.y));
   float offset=flow.w*(bind.x<0?-1:1)+flow.x*flow.y;
   i.p.z+=loose*offset*.41;
   i.p.y+=loose*abs(offset)*.12;
  } else if(fit.z>0) {
   // Fold the old upright fabric inside the new collar lining. Leave the
   // clavicles, shoulder caps and undershirt outside this small region.
   float fold=smoothstep(1.468,1.526,bind.y)*(1-smoothstep(.125,.165,abs(bind.x)));
   i.p.xz*=1-.21*fold;i.p.y-=.022*fold;
   // The legacy jacket remains visible on the arms and below the armour.
   // Compress only the lining inside the new breast and stomach panels.
   float lining=smoothstep(.911,.969,bind.y)*(1-smoothstep(1.407,1.49,bind.y));
   lining*=1-smoothstep(.171,.248,abs(bind.x));
   float2 inset=1-lining*float2(.135,.14+.17*smoothstep(-.075,.085,bind.z));
   i.p.xz*=inset;i.n.xz/=inset;
  }
 }
 if(i.surface.x==14 && i.surface.y>1.5) {
  float r=length(bind.xz);
  float neck=smoothstep(1.492,1.534,bind.y)*smoothstep(.022,.052,r)*(1-smoothstep(.09,.12,r));
  i.n=lerp(i.n,normalize(float3(bind.x,.004,bind.z)),neck*.94);
  // Turn the last ring inward into the rigid neck. Without this, the cap
  // protrudes through the lower jaw like a flat shelf in three-quarter view.
  float cap=smoothstep(1.516,1.544,bind.y)*(1-smoothstep(.082,.108,abs(bind.x)));
  i.p.xz*=1-.21*cap;
  i.p.z-=max(0,i.p.z-.046)*.86*cap;
 }
 if(i.surface.x==14 && bodyRows[actor*RPG_SKIN_ROWS+RPG_SKIN_COLOR_ROW].w==15) {
  float fitted=bodyRows[actor*RPG_SKIN_ROWS+RPG_SKIN_DEFORMATION_ROW].y;
  float3 p=CoveredBodyPoint(i.p,fitted);float e=.0005;
  float3 dx=(CoveredBodyPoint(i.p+float3(e,0,0),fitted)-CoveredBodyPoint(i.p-float3(e,0,0),fitted))/(2*e);
  float3 dy=(CoveredBodyPoint(i.p+float3(0,e,0),fitted)-CoveredBodyPoint(i.p-float3(0,e,0),fitted))/(2*e);
  float3 dz=(CoveredBodyPoint(i.p+float3(0,0,e),fitted)-CoveredBodyPoint(i.p-float3(0,0,e),fitted))/(2*e);
  i.n=i.n.x*cross(dy,dz)+i.n.y*cross(dz,dx)+i.n.z*cross(dx,dy);i.p=p;
 }
 // Sweep the lid margins around the cornea in bind space. The upper
 // lid travels farther than the lower one. Leave the corners anchored.
 [branch] if(i.surface.x==22 && i.surface.w==0 && (i.n0.w==1 || i.n0.w==2) &&
              i.n2.w>0 && (i.tint.w==14 || i.tint.w==0)) {
   bool dog=i.n0.w==1;
   float3 eye=float3(abs(bind.x),bind.yz)-(dog?float3(.1321,1.0406,.7171):float3(.1938,.9288,.9392));
   if(dot(eye,eye)<.0016) {
     float2 dir=dog?float2(.792,.61):float2(.846,.534);
     float u=dot(eye.xz,float2(dir.y,-dir.x));
     dir.x*=sign(bind.x);
     float y=eye.y-(dog?.36:.26)*u;
     float arc=saturate(1-u*u/(dog?.00057:.00084));
     float weight=i.n2.w*arc*(1-smoothstep(.012,.025,abs(y)));
     if(i.tint.w==14) {
       float upper=smoothstep(-.005,.005,y);
       i.p.y+=weight*lerp(.0085,-.0146,upper);
       i.p.xz+=dir*weight*lerp(.0047,.0036,upper);
     } else {
       // The wet eye recedes slightly as the lids pass over its apex.
       i.p.xz-=dir*(.0037*weight);
     }
   }
 }
 // A tucked knee rolls into the flank. Redistribute the outer quadriceps
 // in bind space before skinning. The inverse transpose of this rank-one
 // displacement keeps the folds lit continuously across the transition.
 [branch] if(i.surface.x==22 && i.surface.w==0 && i.n0.w==1 && bind.z<.05 && bind.y>.24) {
   float2 flex=bodyRows[actor*RPG_SKIN_ROWS+RPG_SKIN_DEFORMATION_ROW].zw;
   float side=bind.x>0?1:-1;
   float3 radii=float3(.184,.262,.282);
   float3 q=(bind-float3(.186*side,.566,-.289))/radii;
   float cap=saturate(1-dot(q,q));
   float3 offset=float3(.012*side,.011,.068)*(side>0?flex.x:flex.y);
   float3 grad=-4*cap*q/radii;
   i.p+=offset*cap*cap;
   i.n-=grad*(dot(offset,i.n)/max(.1,1+dot(offset,grad)));
 }
 float3 p=0,n=0;
 [unroll] for(uint k=0;k<2;++k) {
  p+=mul(float4(i.p,1),BodyMatrix(actor,joints[k],false)).xyz*weights[k];
  n+=mul(float4(i.n,0),BodyMatrix(actor,joints[k],true)).xyz*weights[k];
 }
 // Entire armour panels and rigid locks have no third or fourth joint.
 // Keep the original accumulation order for every nonzero contribution.
 [branch] if(any(weights.zw!=0)) {
  [unroll] for(uint k=2;k<4;++k) {
   p+=mul(float4(i.p,1),BodyMatrix(actor,joints[k],false)).xyz*weights[k];
   n+=mul(float4(i.n,0),BodyMatrix(actor,joints[k],true)).xyz*weights[k];
  }
 }
 [branch] if(bodyRows[actor*RPG_SKIN_ROWS+RPG_SKIN_DEFORMATION_ROW].x>0) {
  uint reference=0;
  [unroll] for(uint r=1;r<4;++r)if(weights[r]>weights[reference])reference=r;
  float4 anchor=bodyRows[actor*RPG_SKIN_ROWS+RPG_SKIN_VOLUME_ROW+joints[reference]*RPG_SKIN_VOLUME_ROWS],real=0,dual=0;
  [unroll] for(uint k=0;k<4;++k){
   uint base=actor*RPG_SKIN_ROWS+RPG_SKIN_VOLUME_ROW+joints[k]*RPG_SKIN_VOLUME_ROWS;
   float4 q=bodyRows[base],d=bodyRows[base+1];
   float sign=dot(q,anchor)<0?-1:1;
   real+=q*(weights[k]*sign);dual+=d*(weights[k]*sign);
  }
  float magnitude=length(real);
  if(magnitude>1e-6){
   real/=magnitude;dual/=magnitude;
   p+=VolumeRotate(real,i.p)+VolumeTranslation(real,dual);
   n+=VolumeRotate(real,i.n);
  }
 }
 i.p=p; i.n=normalize(n);
 [branch] if((i.surface.w==-8 && i.n3.z>=.79 && i.n3.w<1.5) || (i.surface.x==14 && i.surface.y>1.5)) {
  float2 arm=0,sleeve=0;
  [unroll] for(uint j=0;j<4;++j) {
   if(joints[j]==6)sleeve.x+=weights[j];
   if(joints[j]==8)sleeve.y+=weights[j];
   if(joints[j]==7 || joints[j]==17)arm.x+=weights[j];
   if(joints[j]==9 || joints[j]==18)arm.y+=weights[j];
  }
  [branch] if(max(sleeve.x,sleeve.y)>.06)FitCuff(i.p,i.n,actor,sleeve.y>sleeve.x,true,max(sleeve.x,sleeve.y));
  [branch] if(max(arm.x,arm.y)>.02)FitCuff(i.p,i.n,actor,arm.y>arm.x,false,1);
 }
 [branch] if(i.surface.w==-8 && i.n3.z<.79) {
  float4 cut=bodyRows[actor*RPG_SKIN_ROWS+RPG_SKIN_DEFORMATION_ROW];
  if(cut.z>0)DrapeOverLegs(i.p,i.n,bind,actor,i.n3.z,cut);
 }
 if(i.surface.x!=22) {
  float4 style=bodyRows[actor*RPG_SKIN_ROWS+RPG_SKIN_COLOR_ROW+(uint)i.tint.w];
  i.tint=float4(style.rgb,1); i.surface.x=style.w;
 }
}
VOut VSBody(SkinIn v) {
 float3 bindPosition=v.object.p,bindNormal=v.object.n;
 uint bodyStyle=v.object.surface.x==14?(uint)v.object.surface.z+1:0;
 SkinBody(v.object,v.bones,blendWeights[v.weightIndex]);
 VOut o=WorldVertex(v.object,true); o.tp=bindPosition; o.tn=bindNormal; o.bodyStyle=bodyStyle;
 if(v.object.surface.x==22 && o.material>17 && o.material<18) {
   // MapLocks stores side, distance from root and the lock's stable seed.
   uint packedLock=(uint)round(frac(o.material)*524288);
   uint bits=packedLock>>9;
   o.hairDirection.x=(packedLock&255)/255.0;
   o.material=17;
   o.hair=float3((bits>>3)&1,(bits&7)/6.0,(bits>>4)/64.0);
 }
 if(v.object.surface.x==22 && v.object.surface.w==0 && v.object.n0.w>0) {
   o.creator.z=v.object.n0.w;
   // The export split the very same pelt into Hair (front) and Fur (rear).
   if(o.creator.z<=2) {
       o.creator.w=v.object.n1.w;
       o.creator.y=v.object.n2.w;
       if(o.material==12) {
         o.material=17;
         o.hair=float3(0,-1,0); // unexpanded hairs, including the muzzle whiskers
       }
     }
   if(o.creator.z==5 && o.material!=17)o.creator.z=0;
 }
 if(v.object.surface.w==-17)
   o.creator.xyz=float3(-5,v.object.n3.x,v.object.n3.w-1);
 if(v.object.surface.w==-8 && v.object.n3.w<1.5) {
   uint actor=(uint)v.object.surface.z;
   o.creator.xy=float2(-bodyRows[actor*RPG_SKIN_ROWS+RPG_SKIN_DEFORMATION_ROW].z,v.object.n3.z);
 }
 return o;
}
// Evaluate garment seams in metric bind space. A vertex-region ID alone makes
// sleeves and shorts follow triangle diagonals and change shape at each LOD.
uint BodyRegion(float3 p) {
 float x=abs(p.x);
 if(p.y>1.465 && dot(p.xz/float2(.106,.098),p.xz/float2(.106,.098))<1) return 5;
 float sleeve=dot(float2(x-.225,p.y-1.43),float2(.123,-.2505))/.07787925;
 if(x>.245 && p.y>.72) return sleeve>.85?2:1;
 if(p.y<1.01) return p.y>.79?6:(p.y<.53?4:3);
 return 0;
}
float4 VSBodyShadow(SkinIn v) : SV_POSITION {
 SkinBody(v.object,v.bones,blendWeights[v.weightIndex]); return ProjectShadow(v.object);
}
// Finger palettes contain rigid transforms only, shared by color and shadows.
cbuffer Hands : register(b2) { matrix handJoints[1024]; };
void SkinHand(inout InstanceIn i,uint4 joints,float4 weights) {
 uint base=(uint)i.surface.z*16;
 float3 p=0,n=0;
 [unroll] for(uint k=0;k<4;++k) {
  p+=mul(float4(i.p,1),handJoints[base+joints[k]]).xyz*weights[k];
  n+=mul(float4(i.n,0),handJoints[base+joints[k]]).xyz*weights[k];
 }
 i.p=p; i.n=normalize(n);
}
VOut VSHand(SkinIn v) {
 float3 bindPosition=v.object.p,bindNormal=v.object.n;
 SkinHand(v.object,v.bones,blendWeights[v.weightIndex]);
 VOut o=WorldVertex(v.object,true); o.tp=bindPosition; o.tn=bindNormal; return o;
}
float4 VSHandShadow(SkinIn v) : SV_POSITION {
 SkinHand(v.object,v.bones,blendWeights[v.weightIndex]); return ProjectShadow(v.object);
}
)" R"(
float Hash(float2 p) { float3 q=frac(float3(p.xyx)*.1031); q+=dot(q,q.yzx+33.33); return frac((q.x+q.y)*q.z); }
float Noise(float2 p) {
 float2 cell=floor(p),f=frac(p); f=f*f*(3-2*f);
 return lerp(lerp(Hash(cell),Hash(cell+float2(1,0)),f.x),lerp(Hash(cell+float2(0,1)),Hash(cell+1),f.x),f.y);
}
)"
#include "engine/DawnwatchShader.inc"
#include "engine/WorldSurfaceShader.inc"
R"(
// Ground-level daylight approximation: wavelength-dependent extinction, Rayleigh
// phase and forward Mie scattering. Curvature bounds the horizon optical path.
float3 SunDirection() { return normalize(sun.xyz); }
float3 AirMass(float elevation) {
 float mu=max(elevation,0);
 return float3(8000*rsqrt(mu*mu+.0008),1200*rsqrt(mu*mu+.00012),0);
}
float3 SunTransmission() {
 float3 path=AirMass(SunDirection().y);
 return exp(-float3(5.8,13.5,33.1)*.000001*path.x-.000004*path.y);
}
float3 Daylight() { return float3(2.5,2.44,2.30)*SunTransmission(); }
float3 SkyRadiance(float3 ray) {
 float3 light=SunDirection();
 float cosine=clamp(dot(ray,light),-1,1);
 float3 path=AirMass(ray.y);
 float3 rayDepth=float3(5.8,13.5,33.1)*.000001*path.x;
 float mieDepth=.000004*path.y;
 float3 extinction=rayDepth+mieDepth;
 float rayPhase=.0596831*(1+cosine*cosine);
 const float g=.76;
 float miePhase=.0795775*(1-g*g)/pow(max(1+g*g-2*g*cosine,.001),1.5);
 const float forwardG=.94;
 float forwardPhase=.0795775*(1-forwardG*forwardG)/pow(max(1+forwardG*forwardG-2*forwardG*cosine,.0001),1.5);
 miePhase=lerp(miePhase,forwardPhase,.15);
 float3 scatter=(1-exp(-extinction))*(rayDepth*rayPhase+mieDepth*miePhase)/max(extinction,.00001);
 float3 radiance=scatter*SunTransmission()*15.5;
 radiance+=float3(.018,.035,.065)*(1-exp(-path.x/18000));
 // Keep the floating island's lower hemisphere cool and deep rather than a white void.
 radiance*=lerp(.72,1,smoothstep(0,.22,ray.y));
 return lerp(float3(.065,.105,.16),radiance,smoothstep(-.45,.02,ray.y));
}
float3 DisplayDaylight(float3 radiance) {
 float3 x=max(radiance,0)*atmosphere.y;
 // Fitted filmic shoulder; sky, sun, surfaces and aerial perspective share it.
 float3 mapped=saturate((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14));
 return pow(mapped,1/2.2);
}
float2 CloudDrift() { return float2(cos(atmosphere.x)-1,sin(atmosphere.x))*.65; }
float CloudOctave(float2 p,float frequency,float offset,float footprint) {
 float weight=1-smoothstep(.35,.8,footprint*frequency);
 return lerp(.5,Noise(p*frequency+offset),weight);
}
float3 CloudPoint(float3 ray,float height) {
 // A bounded curved deck: height is distance through its base/top, not screen UV.
 float2 p=ray.xz/(max(ray.y,0)+.20)*2.7*(1+height*.32);
 return float3(p.x,height,p.y)+float3(4.9+CloudDrift().x,0,1.2+CloudDrift().y);
}
float CloudBillow(float3 p,float footprint) {
 float layer=floor(p.y),fraction=frac(p.y); fraction=fraction*fraction*(3-2*fraction);
 return lerp(CloudOctave(p.xz,1,layer*19.17,footprint),
   CloudOctave(p.xz,1,(layer+1)*19.17,footprint),fraction);
}
float CloudVolume(float3 p,float footprint,bool detail) {
 float h=p.y;
 float profile=smoothstep(0,.20,h)*(1-smoothstep(.60,1,h));
 float3 q=float3(p.x,h*1.6,p.z);
 float shape=CloudBillow(q,footprint)*.38+
   CloudBillow(q*2.03+7.1,footprint*2.03)*.29+
   CloudBillow(q*4.11-3.7,footprint*4.11)*.21+
   CloudBillow(q*8.23+13.6,footprint*8.23)*.12;
 // Broader at the base, with narrowing rounded tops and a soft condensation floor.
 float threshold=atmosphere.w+.12*smoothstep(.35,1,h)-.030;
 float erosion=.5;
 if (detail) {
  erosion=CloudBillow(q*8.23+13.6,footprint*8.23)*.65+
    CloudBillow(q*16.47-19.1,footprint*16.47)*.35;
 }
 float density=max(0,(shape-threshold)*12-(1-erosion)*.65);
 return density*profile*3;
}
float CloudSunlight(float3 position) {
 // Broad cloud attenuation is evaluated per world vertex. Twelve samples avoid
 // missing thin cloud lobes and leave fine erosion to the sky pass.
 float3 light=SunDirection();
 float opticalDepth=0;
 [loop] for (int j=0;j<12;++j) {
  float3 p=CloudPoint(light,(j+.5)/12.0); p.xz+=position.xz*.0005;
  opticalDepth+=CloudVolume(p,0,false);
 }
 return exp(-opticalDepth*(.50/(light.y+.20))*13/12);
}
float SurfaceCloudSunlight(float3 position) {
 float value=1;
 [branch] if (cloudField.x>0 && abs(position.x)<=cloudField.y &&
              position.z>=-cloudField.y && position.z<=cloudField.z)
  value=cloudLightField.SampleLevel(fontSampler,position.xz/(2*cloudField.x)+.5,0);
 // Preserve lighting for geometry outside the bounded field, too.
 else value=CloudSunlight(position);
 return value;
}
float4 CloudRadiance(float3 ray,float footprint,float sampleOffset) {
 if (ray.y<=.015) return float4(0,0,0,1);
 float3 light=SunDirection(),sky=SkyRadiance(float3(0,1,0)),day=Daylight();
 float transmission=1; float3 scattered=0;
 float horizon=smoothstep(.015,.11,ray.y);
 float stepLength=.50/(max(ray.y,0)+.20)/48;
 // Also filter noise along a march segment, not only across a screen pixel.
 footprint=max(footprint,length(float3(ray.xz*.864/(ray.y+.20),1.6))/48*.55);
 float forward=pow(saturate(dot(ray,light)),10);
 // Integrate a shallow volume front to back; explicit footprint is computed before
 // branches, so density and light taps never evaluate derivatives in divergent flow.
 [loop] for (int j=0;j<48;++j) {
  float h=(j+sampleOffset)/48.0;
  float3 p=CloudPoint(ray,h);
  float density=CloudVolume(p,footprint,true)*horizon;
  [branch] if (density>.001) {
   float shadow=CloudVolume(p+light*.20,footprint,false)*.20+
     CloudVolume(p+light*.50,footprint,false)*.30;
   float direct=exp(-shadow*13);
   float multiple=.24*exp(-shadow*1.5);
   float3 illumination=sky*lerp(.42,.85,h)+day*(.08+direct*(.62+forward*.85)+multiple);
   float opacity=1-exp(-density*stepLength*13);
   scattered+=transmission*opacity*illumination;
   transmission*=1-opacity;
  }
  if (transmission<.0001) { transmission=0; break; }
 }
 // Distant cloud banks merge into the horizon air instead of ending in a cutout.
 float haze=1-exp(-.055/(max(ray.y,0)+.08));
 scattered=lerp(scattered,SkyRadiance(ray)*(1-transmission),haze);
 return float4(scattered,transmission);
}
float RegionalMist(float3 p) {
 float2 ridge=(p.xz-float2(-86,-91))/float2(25,29);
 float2 court=(p.xz-float2(93,-109))/float2(24,22);
 return (.022*exp(-dot(ridge,ridge)*2)+.009*exp(-dot(court,court)*2))*exp(-max(0,p.y-19)*.12);
}
float AirTransmission(float3 from,float3 to) {
 float distance=max(0,length(to-from)-8);
 float density=atmosphere.z*exp(-max(0,(from.y+to.y)*.5)*.035);
 // Three bounded samples soften the transition when the camera enters a hollow.
 // World surfaces and additive warnings use the same transmission function.
 density+=(RegionalMist(from)+4*RegionalMist((from+to)*.5)+RegionalMist(to))/6;
 return exp(-distance*density);
}

float3 ShadowCoordinate(float4 position) {
 float3 projected=position.xyz/position.w;
 float2 uv=projected.xy*float2(.5,-.5)+.5;
 return float3(uv,projected.z);
}
)"
R"(
float2 ShadowGradient(float3 coordinate) {
 // Derivatives must be evaluated before the per-pixel coverage branch. Fit the
 // receiver plane in shadow UV space so adjacent PCF taps compare at its depth,
 // instead of compensating for every slope with a detached, oversized bias.
 float3 dx=ddx(coordinate),dy=ddy(coordinate);
 float determinant=dx.x*dy.y-dx.y*dy.x;
 float2 gradient=0;
 if (abs(determinant)>max(length(dx.xy)*length(dy.xy),1e-20)*.0001)
  gradient=float2(dy.y*dx.z-dx.y*dy.z,dx.x*dy.z-dy.x*dx.z)/determinant;
 return gradient;
}
float4 ShadowWeights(float fraction) {
 // Cubic B-spline weights: continuous first/second derivatives at texel
 // boundaries, with a tighter central lobe than the old linear tent.
 float f2=fraction*fraction,f3=f2*fraction;
 float inv=1-fraction;
 return float4(inv*inv*inv,3*f3-6*f2+4,-3*f3+3*f2+3*fraction+1,f3)/6;
}
float ShadowFilter(float3 coordinate,float2 gradient,float sunFacing,uint layer) {
 float2 uv=coordinate.xy;
 if (any(uv<0) || any(uv>1) || coordinate.z<0 || coordinate.z>1) return 1;
 uint width,height,layers; shadowMap.GetDimensions(width,height,layers);
 float2 size=float2(width,height);
 // Bound ill-conditioned grazing planes. Compare at each actual texel center:
 // one comparison depth for a hardware bilinear footprint produces scalloped
 // edges on wall trim, even with a receiver-plane correction between taps.
 // Keep the larger valid slope range exposed by linear-light shading at dawn
 // angles, while still bounding near-singular receiver planes.
 float2 depthStep=clamp(gradient/size,-.02,.02);
 float2 texel=uv*size-.5,base=floor(texel),fraction=texel-base;
 float grazing=1-sunFacing;
 float bias=.000025+.00015*grazing*grazing;
 // Sixteen point comparisons retain a separate receiver-plane depth per tap.
 // Cubic weights reduce filtering-induced speed changes as edges cross texels.
 float4 wx=ShadowWeights(fraction.x),wy=ShadowWeights(fraction.y);
 float sum=0;
 [unroll] for (int y=0;y<4;++y) [unroll] for (int x=0;x<4;++x) {
  float2 tap=base+float2(x-1,y-1);
  sum+=wx[x]*wy[y]*shadowMap.SampleCmpLevelZero(shadowSampler,float3((tap+.5)/size,layer),
    saturate(coordinate.z+dot(depthStep,tap-texel)-bias));
 }
 return sum;
}
float Shadow(float4 widePosition,float4 detailPosition,float sunFacing,float receiverPlane) {
 float3 wide=ShadowCoordinate(widePosition),detail=ShadowCoordinate(detailPosition);
 // Compute both receiver planes before any cascade-dependent branch; derivatives
 // inside a divergent selection can introduce stripes at the blend boundary.
 float2 wideGradient=ShadowGradient(wide)*receiverPlane,detailGradient=ShadowGradient(detail)*receiverPlane;
 float margin=min(min(detail.x,1-detail.x),min(detail.y,1-detail.y));
 // Fade over 5.4 m of the 20 m detail map, retaining full detail in its central
 // 8 m. The old 2.4 m band made thin shadows visibly pop under bright daylight.
 float weight=smoothstep(.03,.30,margin);
 if (detail.z<0 || detail.z>1) weight=0;
 float nearValue=1,farValue=1;
 [branch] if (weight>0) nearValue=ShadowFilter(detail,detailGradient,sunFacing,1);
 [branch] if (weight<1) farValue=ShadowFilter(wide,wideGradient,sunFacing,0);
 return lerp(farValue,nearValue,weight);
}
)" R"(
// Screen-stable coverage shared by all overlapping leaf cards. An
// independent threshold per layer would make a dense pine opaque again.
// Only the colour pass sees this opening. Shadow maps keep the whole tree.
float CanopyOpening(float3 delta,float4 subject) {
 if(subject.w<=0)return 0;
 float3 axis=subject.xyz-eyeAndHud.xyz;
 float distance2=max(.001,dot(axis,axis));
 float u=dot(delta,axis)/distance2;
 if(u<=0 || u>=1)return 0;
 float3 radial=delta-u*axis;
 float radius=max(.04,u*subject.w);
 float spread=dot(radial,radial)/(radius*radius);
 float front=smoothstep(.06,.4,(1-u)*sqrt(distance2));
 return (1-smoothstep(.42,1.65,spread))*front;
}
)" R"(
float4 PSHud(HudOut i) : SV_TARGET {
  float4 result=i.tint;
  if (i.wp.z>7.5) result*=priestSpells.Sample(fontSampler,i.wp.xy);
  else if (i.wp.z>6.5) result*=classSpells.Sample(fontSampler,i.wp.xy);
  else if (i.wp.z>5.5) result*=combatSpells.Sample(fontSampler,i.wp.xy);
  else if (i.wp.z>4.5) result*=uiIcons.Sample(fontSampler,i.wp.xy);
  else if (i.wp.z>3.5) result*=uiHall.Sample(fontSampler,i.wp.xy);
  else if (i.wp.z>2.5) result*=uiFrame.Sample(fontSampler,i.wp.xy);
  else if (i.wp.z>1.5) result*=mapArtwork.Sample(fontSampler,i.wp.xy);
  else if (i.wp.z>.5) result.a*=fontAtlas.Sample(fontSampler,i.wp.xy);
  return result;
}
)" R"(
float4 ShadeSurface(VOut i);
float4 PSMain(VOut i) : SV_TARGET {
 // Estuary. Both crosswinds repeat on the atmosphere clock's wrap.
 [branch] if(i.material==23) {
   float2 p=i.wp.xz, basin=(p-i.tint.xy)*i.tint.zw;
   float sea=smoothstep(127.7,130.6,p.y);
   float edge=dot(basin,basin)*(1-sea);
   float grain=Noise(p*.87)+.34*Noise(p*4.1);
   float shoal=edge+.055*(grain-.66);
   clip(1-shoal);
   float t=atmosphere.x;
   float2 swell=float2(cos(127*t),sin(127*t));
   float turbulence=Noise(p*.69+swell*.77);
   float lace=Noise(p*float2(4.2,7.1)-swell*1.9);
   float a=dot(p,float2(1.12,5.4))+t*706+turbulence*5.15;
   float b=dot(p,float2(-3.91,9.73))+t*986+lace*2.24;
   float scallop=sin(a)*.62+sin(b)*.31+lace*.32;
   float3 n=normalize(float3(.092*cos(a)-.081*cos(b),1,.175*cos(a)+.115*cos(b)));
   float3 v=normalize(eyeAndHud.xyz-i.wp);
   float fresnel=pow(1-saturate(dot(n,v)),4);
   float glint=pow(saturate(dot(reflect(-v,n),normalize(float3(.18,.51,.79)))),105);
   float3 water=lerp(float3(.036,.093,.121),float3(.096,.225,.223),saturate(edge*.69+turbulence*.52));
   water+=float3(.18,.24,.27)*(fresnel+scallop*.132)+glint*float3(.39,.32,.21)*(.32+lace*lace);
   float wash=shoal+.036*scallop+.047*lace;
   float foam=smoothstep(.93,1.02,wash)*(.33+.64*lace)+.24*smoothstep(.72,1,scallop)*smoothstep(.3,.68,lace);
   foam+=.29*smoothstep(.83,.94,wash)*(1-smoothstep(.94,.963,wash))*lace;
   float3 gravel=lerp(float3(.109,.105,.089),float3(.249,.227,.17),saturate(grain*lace));
   water=lerp(water,gravel,smoothstep(.69,1,shoal)*.89);
   water=lerp(water,float3(.64,.76,.77),saturate(foam));
   // Both the quay and the offshore pilot see this surface. Extinguish
   // small ripples by sight distance, independent of the world northing.
   float range=length(eyeAndHud.xyz-i.wp);
   float offshoreNight=sea*combatLightCount.y;
   float3 mist=lerp(float3(.49,.57,.59),float3(.105,.172,.255),offshoreNight);
   float reflection=pow(saturate(dot(reflect(-v,n),normalize(float3(-.22,.24,.87)))),68);
   float3 moon=water*float3(.32,.52,.72)+reflection*float3(.64,.78,.89)*(.5+.5*lace);
   water=lerp(water,moon,offshoreNight);
   return float4(lerp(water,mist,sea*smoothstep(25,116,range)),1);
 }
)" R"(
 return ShadeSurface(i);
}
float4 ShadeSurface(VOut i) {
 [branch] if(eyeAndHud.w==0 && (i.creator.x==21 || i.creator.x==22) && canopyPlayer.w>0) {
   float3 delta=i.wp-eyeAndHud.xyz;
   float opening=max(CanopyOpening(delta,canopyPlayer),CanopyOpening(delta,canopyOpponent));
   // Fixed interleaved threshold in pixel space, independent of frame time.
   float threshold=frac(52.982*frac(dot(floor(i.p.xy),float2(.06711056,.00583715))));
   clip(threshold-opening);
 }
 float strandOpacity=1;
 if(i.bodyStyle==0xfffffffc) {
  float coverage=i.creator.x>0?CreatorHairCoverage(i.hair):HairCoverage(i.hair);
  if(eyeAndHud.w < -1.5 && i.creator.x>0) {
   // The groom atlas has eight narrow UV strips. At portrait distance
   // individual brow filaments can be well below one screen pixel.
   float footprint=min(.022,fwidth(i.hair.x)*.32);
   if(i.hair.z<.8 && footprint>.001) {
    float2 uv=i.hair.xy;
    float lo=floor(uv.x*8)*.125+.0025;
    float2 a=float2(max(lo,uv.x-footprint),uv.y);
    float2 b=float2(min(lo+.120,uv.x+footprint),uv.y);
    coverage=(coverage+creatorColor.SampleLevel(fontSampler,CreatorUV(a,8),0).a+
                        creatorColor.SampleLevel(fontSampler,CreatorUV(b,8),0).a)/3;
   }
   coverage*=HairEnds(i.hair);
   // Complementary ranges. Opaque roots draw once, never in the fringe.
   if(eyeAndHud.w < -2.5) {
    if(coverage<.025 || coverage>=.72)discard;
    strandOpacity=smoothstep(.015,.72,coverage);
   } else clip(coverage-.72);
  } else clip(coverage*(i.creator.x>0?HairEnds(i.hair):1)-.40);
 }
 [branch] if(i.bodyStyle && i.bodyStyle<0xfffffffb) {
  float4 style=bodyRows[(i.bodyStyle-1)*RPG_SKIN_ROWS+RPG_SKIN_COLOR_ROW+BodyRegion(i.tp)];
  i.tint=float4(style.rgb,1);i.material=style.w;
 }
 float3 geometric=normalize(i.n),n=geometric;
 float3 hairTangent=0;
 float3 weights=pow(abs(normalize(i.tn)),4); weights/=max(dot(weights,1),.00001);
 float scale=i.material==1?1.4:i.material==3?.8:i.material==5?1.1:(i.material==15 || i.material==20)?12:i.material==18?3:i.material==19?7:i.material==21?5:i.material==6 || i.material==12?3:(i.material==11 || i.material==14)?2: .6;
 float4 mx=materials.Sample(surfaceSampler,float3(i.tp.zy*scale,i.material));
 float4 my=materials.Sample(surfaceSampler,float3(i.tp.xz*scale,i.material));
 float4 mz=materials.Sample(surfaceSampler,float3(i.tp.xy*scale,i.material));
 float4 surface=mx*weights.x+my*weights.y+mz*weights.z;
 float detail=surface.r,roughness=surface.a;
 float2 gx=(mx.gb*255-128)/32,gy=(my.gb*255-128)/32,gz=(mz.gb*255-128)/32;
 float3 slope=weights.x*float3(0,gx.y,gx.x)+weights.y*float3(gy.x,0,gy.y)+weights.z*float3(gz.x,gz.y,0);
 float2 heightDerivative=float2(dot(slope,ddx(i.tp)),dot(slope,ddy(i.tp)))*scale;
 float3 albedo=i.tint.rgb*detail;
 // Woven wool on rigid resident fittings. The body, creator and cloak
 // materials reach this shader through a different instance family.
 [branch] if(i.creator.x==-9 && i.material==20) {
   float2 plane=float2(i.tp.x+.33*i.tp.z,i.tp.y-.65*i.tp.z);
   float k=Noise(plane*float2(28,68)+Noise(plane*6));
   float wool=Noise((plane+.0022*k)*float2(149,342));
   float fade=1-smoothstep(.13,.74,length(fwidth(plane*112)));
   float thread=sin((plane.x*1.6+plane.y+k*.0027)*1370);
   float mottle=.34*(k-.5)+(.46*(wool-.5)+.122*thread)*fade;
   albedo=i.tint.rgb*(.815+mottle);
   float nap=.00102*mottle;
   heightDerivative=heightDerivative*.31+float2(ddx(nap),ddy(nap));
   roughness=.897-.054*wool;
 }
 float stitchPixel=clamp(max(length(ddx(i.tp)),length(ddy(i.tp))),.00045,.035);
 [branch] if(i.bodyStyle==0 && i.creator.x==-5)
 {
   if(i.hero) {
     BootLeather(albedo,roughness,i.tp,i.creator.y,i.creator.z,stitchPixel);
   } else {
     // The fitted town last has a turned sole and a separate piece of
     // leather over the toes. Stay in bind metres across toe roll and LOD.
     float h=i.tp.y,z=i.tp.z*(1+.075*i.creator.z);
     float x=abs(i.tp.x)-.18;
     float grain=Noise(i.tp.xy*136+z*63);
     float close=1-smoothstep(.002,.009,stitchPixel);
     float sole=1-smoothstep(.016-stitchPixel,.021+stitchPixel,h);
     float welt=BraidLine(h-.023,.0032,stitchPixel);
     float vamp=smoothstep(.058,.081,z)*(1-smoothstep(.092,.119,h))*smoothstep(.022,.041,h);
     float edge=z-.122+4*x*x+.0011*(grain-.5);
     float cap=smoothstep(-.005,.006,edge)*vamp;
     float seam=BraidLine(edge,.0024,stitchPixel)*vamp;
     float stepAlong=(x+10.67*x*x*x)*94+.09*grain;
     float thread=close*smoothstep(.12,.24,abs(frac(stepAlong)-.5))*
                  BraidLine(edge-.006,.0011,stitchPixel)*vamp;
     float keep=h-.156+.14*z+.055*x;
     float strap=BraidLine(keep,.017,stitchPixel);
     float rolled=BraidLine(abs(keep)-.014,.0019,stitchPixel);
     float crease=sin(237*h+22*z+2*grain)*BraidLine(h-.212,.045,stitchPixel);
     float fold=BraidLine(z-.087+.23*abs(x),.021,stitchPixel)*vamp*
                sin(344*z+57*abs(x)+1.7*grain);
     albedo*=(.96+.18*grain+.08*crease+.08*fold)*(1-.64*sole-.17*cap-.34*strap);
     albedo*=1-.52*seam;
     albedo=lerp(albedo,float3(.39,.241,.134),.56*max(welt,rolled));
     albedo=lerp(albedo,float3(.59,.422,.251),.84*thread);
     roughness=clamp(roughness-.088*strap-.11*cap+.16*sole+.08*grain,.46,.95);
     float relief=.00145*welt-.0016*seam+.00074*thread+.0019*strap+.00056*fold;
     heightDerivative+=float2(ddx(relief),ddy(relief));
   }
   // A broken dust line just above the sole and rubbed leather at the toe.
   float grit=Noise(i.tp.xz*47+i.tp.y*21);
   float dirt=(1-smoothstep(.017,.048+.036*grit,i.tp.y))*(.07+.17*grit);
   float toe=smoothstep(.118,.196,i.tp.z)*(1-smoothstep(.05,.11,i.tp.y));
   float rub=toe*smoothstep(.51,.81,grit);
   albedo=lerp(albedo,float3(.31,.215,.13),dirt+.105*rub);
   roughness=clamp(roughness+.22*dirt-.074*rub,.38,.98);
 }
 else if(i.bodyStyle==0 && i.creator.x<0 && i.creator.x!=-9) {
   // A slit can open across a large angle. Inside faces show a turned
   // lining, and crossing stitches fade on overstretched triangles.
   float area=length(cross(ddx(i.wp),ddy(i.wp)));
   float bindArea=max(1e-9,length(cross(ddx(i.tp),ddy(i.tp))));
   float outer=smoothstep(-.1,.45,dot(i.tn.xz,i.tp.xz)/max(.01,length(i.tp.xz)));
   float stitch=outer*(1-smoothstep(1.65,3.8,area/bindArea));
   TailoredBorder(albedo,roughness,i.tp,-i.creator.x,i.creator.y,stitchPixel,stitch);
 }
 // Dedicated high resolution surfaces leave skin, scalp and all facial
 // expression paths on their frozen original material layers.
 int surfaceLayer=i.material==2?0:i.material==3?1:i.material==4?2:i.material==16?3:-1;
 [branch] if(i.material==17) {
   Pelt(i,weights,albedo,roughness,heightDerivative);
   if((i.creator.z==1 || i.creator.z==2) && i.hair.z>0 && i.hairDirection.x>0) {
     // Intersect the hair interval with the pixel's footprint measured
     // across the ribbon. Both distances are in interpolated strip UV.
     float2 gradient=float2(ddx(i.hair.x),ddy(i.hair.x));
     float pixel=max(.085,length(gradient));
     float centre=abs(i.hair.x-.5);
     float radius=.5*i.hairDirection.x;
     float overlap=min(2*radius,min(pixel,max(0,radius+.5*pixel-centre)));
     // A diffuse undercoat shows through near the tips. Staggering the
     // fade in lock space avoids a paintbrush edge across neighbouring tufts.
     float tip=smoothstep(.42+.27*i.hair.z,1,i.hair.y);
     float soft=1-smoothstep(.18,.5,centre);
     strandOpacity=saturate(overlap/pixel)*(.66+.21*soft)*(1-.63*tip);
   } else if((i.creator.z==1 || i.creator.z==2) && i.hair.z>0) {
     float footprint=max(.0001,fwidth(i.hair.x));
     float edge=min(i.hair.x,1-i.hair.x);
     float opacity=clamp(.5+edge/footprint,.45,1)*clamp(1.12/footprint,.32,1);
     // Keep long guards visible on the neck, flanks and brush. A softer
     // edge works better on the short hair around the eyes and ankles.
     float neck=smoothstep(.35,.76,i.tp.y);
     float shortHair=smoothstep(.49,.76,i.tp.z);
     float pile=max(neck*(1-shortHair),1-smoothstep(-.78,-.54,i.tp.z));
     strandOpacity=lerp(opacity,1,.17+.54*pile+.14*(1-smoothstep(.06,.76,i.hair.y)));
   }
   if(i.hair.z>0 && (i.creator.z==1 || i.creator.z==2)) {
     // Soft roots blend into the pigmented skin. The coarse guide and
     // its close fibres share the same fade in their own arc coordinates.
     float ruff=smoothstep(.22,.55,i.tp.z)*smoothstep(.47,.85,i.tp.y);
     float fade=smoothstep(.015,.33+.09*i.hair.z,i.hair.y);
     strandOpacity*=lerp(.49-.365*ruff,1,fade);
   }
 }
 else if(i.material==5)Slate(i,albedo,roughness,heightDerivative);
 else if(surfaceLayer>=0) {
  // Poly Haven measured coverage. Offset repeating patches per instance.
  float repeat=i.material==16?1:i.material==2?1/1.8:.5;
  float3 q=i.tp*repeat;
  if(i.creator.x>=21)q+=float3(.95,.59,.78)*i.creator.y;
  if(i.material==16 && i.creator.x>=21) {
    // Carry bark ridges outwards as the limbs diverge from the trunk.
    float limb=smoothstep(.14,.73,length(i.tp.xz));
    q.xz-=i.tp.xz*limb*.28;
    q.y+=limb*length(i.tp.xz)*.53;
  }
  bool rail=i.material==3 && i.creator.z==1;
  float2 sideUV=rail?q.yz:q.zy,frontUV=rail?q.yx:q.xy;
  float4 cx=surfaceColor.Sample(surfaceSampler,float3(sideUV,surfaceLayer));
  float4 cy=surfaceColor.Sample(surfaceSampler,float3(q.xz,surfaceLayer));
  float4 cz=surfaceColor.Sample(surfaceSampler,float3(frontUV,surfaceLayer));
  float3 nx=surfaceNormal.Sample(surfaceSampler,float3(sideUV,surfaceLayer)).xyz;
  float3 ny=surfaceNormal.Sample(surfaceSampler,float3(q.xz,surfaceLayer)).xyz;
  float3 nz=surfaceNormal.Sample(surfaceSampler,float3(frontUV,surfaceLayer)).xyz;
  float4 tex=cx*weights.x+cy*weights.y+cz*weights.z;
  heightDerivative=(weights.x*FieldSlope(nx,sideUV)+weights.y*FieldSlope(ny,q.xz)+weights.z*FieldSlope(nz,frontUV))/repeat;
  albedo=tex.rgb;
  roughness=max(.66,tex.a);
  [branch] if(i.material==16 && i.creator.x>=21 && i.creator.x<=24)
    Heartwood(i,geometric,albedo,roughness,heightDerivative);
 }
)" R"(
 [branch] if(i.bodyStyle==0xffffffff) {
  // Local metric masks follow the head, retaining the selected complexion.
  // Identity-specific skin coloration (including stubble) comes from the mesh.
  // Shared microdetail must not paint a beard onto every face.
  float3 q=i.tp;
  float grain=Noise(q.xy*850);
  float mottling=Noise(q.xy*73+q.z*17);
  albedo*=.96+.08*mottling;roughness=max(roughness,.70+.06*grain);
 }
)" R"(
 [branch] if(i.material==9 && i.bodyStyle!=0xffffffff) {
  // The player's adult sculpt has its own skin treatment. NPC identities keep
  // their existing complexion, microdetail and expression shading unchanged.
  bool portraitSkin=i.bodyStyle==0xfffffffd;
  bool refinedSkin=portraitSkin || (i.bodyStyle>0 && i.bodyStyle<0xfffffffb);
  float3 q=i.tp+(portraitSkin?float3(0,1.71,.012):float3(0,0,0));
  float front=smoothstep(.025,.090,q.z);
  float resolved=1-smoothstep(.001,.003,length(fwidth(q)));
  float3 projection=pow(abs(i.tn),4);projection/=max(dot(projection,1),.0001);
  float pore=dot(projection,float3(Noise(q.yz*1450),Noise(q.xz*1450+13),Noise(q.xy*1450+31)));
  float creaseGrain=Noise(q.yz*780+q.x*510);
  float relief=((pore-.5)*(refinedSkin?.000075:.00011)+(creaseGrain-.5)*(refinedSkin?.000025:.00004))*resolved;
  heightDerivative+=float2(ddx(relief),ddy(relief));
  float patch=Noise(q.xy*81+q.z*39);
  float flush=Noise(q.yz*39+q.x*57);
  albedo*=float3(.94+.075*patch,.925+.07*patch-.018*flush,.92+.07*patch-.025*flush);
  float nose=portraitSkin?exp(-pow(q.x/.023,2)-pow((q.y-1.758)/.041,2))*front:0;
  float cheek=portraitSkin?exp(-pow((abs(q.x)-.06)/.027,2)-pow((q.y-1.746)/.035,2))*front:0;
  float forehead=portraitSkin?exp(-pow(q.x/.065,2)-pow((q.y-1.835)/.028,2))*front:0;
  // Regional oil/dryness, with filtered pores. Very rough uniform skin reads
  // as clay; a bounded broad lobe preserves skin without a varnish highlight.
  roughness=refinedSkin?clamp(.56+.10*creaseGrain-.12*nose-.055*forehead+.045*cheek,.42,.72):clamp(.67+.12*creaseGrain-.12*nose,.53,.84);
  if(portraitSkin && i.creator.y>0) {
    float2 uv=float2(q.x/.24+.5,(q.y-1.607)/.303);
    float old=saturate((i.creator.x-.45)/.55),young=saturate((.45-i.creator.x)/.45);
    albedo*=1+(pore-.5)*i.portraitDetail.y*.14*resolved;
    roughness=clamp(roughness+(creaseGrain-.4)*.13*i.portraitDetail.y*resolved,.38,.82);
    if(old>0) {
      float4 tone=creatorColor.Sample(fontSampler,CreatorUV(uv,0)),relief=creatorNormal.Sample(fontSampler,CreatorUV(uv,0));
      albedo=lerp(albedo,tone.rgb,old*tone.a*front*.75);roughness=lerp(roughness,relief.a,old*front);
      n=CreatorMappedNormal(n,i.wp,uv,relief.rgb,old*front*.55);
    }
    if(young>0) {
      float3 yn=creatorNormal.Sample(fontSampler,CreatorUV(uv,9)).rgb;
      n=CreatorMappedNormal(n,i.wp,uv,yn,young*front*.22);
    }
    // The authored relief map is in bind space. Keep the pigment and
    // fine furrows attached while expressions, ancestry and jaw shape change.
    [branch] if(any(i.complexion>0)) {
      float2 st=float2(q.x/.224+.5,1-(q.y-1.662)/.224);
      float3 relief=creatorExpression.Sample(fontSampler,saturate(st)).rgb;
      float gate=front*smoothstep(.0,.035,min(st.y,1-st.y));
      float lines=i.complexion.x*gate*(.33+.67*old);
      float lips=exp(-pow(abs(q.x)/.036,4)-pow(abs(q.y-1.703)/.010,2))*gate;
      float warm=saturate(cheek+.52*nose);
      // Jitter one sun spot inside each cell in face space. The filter covers
      // its projected edge and fades subpixel marks without a square grid.
      float2 freckleUV=q.xy*163+float2(31,17),cell=floor(freckleUV);
      float seed=Hash(cell+26);
      float2 center=.28+.44*float2(Hash(cell),Hash(cell-7));
      float r=.046+.115*seed;
      float aa=clamp(length(fwidth(freckleUV))*.42,.026,.16);
      float spots=1-smoothstep(r-aa,r+aa,length(frac(freckleUV)-center));
      float specks=spots*smoothstep(.28,.76,seed)*warm*resolved;
      albedo*=1-relief.g*lines*.48-specks*i.complexion.y*.50;
      albedo*=lerp(1,float3(1.07,.68,.60),warm*i.complexion.z);
      albedo*=lerp(1,float3(1.02,.41,.44)*(.91+.16*relief.b),lips*i.complexion.w);
      float height=(relief.r-.48)*lines*.00065+relief.b*lips*i.complexion.w*.000045;
      float3 dx=ddx(i.wp),dy=ddy(i.wp),sx=cross(dy,n),sy=cross(n,dx);
      float det=dot(dx,sx);
      n=normalize(n-sign(det)*(ddx(height)*sx+ddy(height)*sy)/max(abs(det),1e-10));
      roughness=clamp(roughness+lines*.09-lips*i.complexion.w*.10,.36,.82);
    }
    [unroll] for(uint site=0;site<2;++site) {
      float strength=site==0?i.creator.z:i.creator.w;
      [branch] if(strength>0) {
        float2 scarUV=site==0?float2((q.x-.055)/.034+.5,(q.y-1.730)/.065+.5):float2((q.x+.044)/.035+.5,(q.y-1.830)/.047+.5);
        float inside=all(scarUV>=0) && all(scarUV<=1)?1:0;
        uint scar=(uint)clamp(site==1 && i.portraitDetail.x>0?i.portraitDetail.x:i.creator.y,1,4);
        float4 sc=creatorColor.Sample(fontSampler,CreatorUV(scarUV,scar)),sn=creatorNormal.Sample(fontSampler,CreatorUV(scarUV,scar));
        float amount=strength*sc.a*front*inside;
        albedo=lerp(albedo,sc.rgb,amount);roughness=lerp(roughness,sn.a,amount);
        n=CreatorMappedNormal(n,i.wp,scarUV,sn.rgb,amount*.65);
      }
    }
  }
 }
 [branch] if(i.bodyStyle==0xfffffffe) {
  // Fine fibers follow the fitted scalp instead of projecting cloth/noise onto
  // a helmet shape. Derivative filtering fades subpixel strands at distance.
  float3 q=i.tp-float3(0,.105,-.010);
  float theta=atan2(q.x,q.z),latitude=atan2(q.y,max(length(q.xz),.001));
  float phase=theta*175+latitude*65+3*sin(latitude*3+theta);
  float resolved=1-smoothstep(.6,2.8,fwidth(phase));
  float fiber=sin(phase)*resolved;
  albedo*=.88+.10*fiber;
  float relief=.00012*fiber;
  heightDerivative+=float2(ddx(relief),ddy(relief));
  roughness=.66+.10*(.5-.5*fiber);
 }
 [branch] if(i.bodyStyle==0xfffffffc) {
  float phase=HairPhase(i.hair),resolved=1-smoothstep(1.2,5.0,fwidth(phase));
  float clump=.5+.5*sin(round(i.hair.z*255)/255*61),fiber=sin(phase)*resolved;
  // UVs follow the authored roots and tips, including side-swept locks.
  float root=i.hair.z>.999?1:0;
  albedo=i.tint.rgb*(.74+.07*clump+.17*fiber)*lerp(.72,1,smoothstep(0,.25,i.hair.y));
  albedo*=lerp(1,.56,root);
  // The old triplanar hair layer encodes coarse relief for solid NPC scalps.
  // It must not bend card normals across unrelated UV seams.
  // Hair uses volume normals, deliberately different from the card plane.
  // A surface-height gradient on those normals produces rectangular glints.
  heightDerivative=0;
  roughness=lerp(.48+.16*clump,.96,root);
  if(i.creator.x>0) {
    float4 c=creatorColor.Sample(fontSampler,CreatorUV(i.hair.xy,8)),nm=creatorNormal.Sample(fontSampler,CreatorUV(i.hair.xy,8));
    // The cap is visible between locks, especially above the forehead.
    // Carry the same filtered comb texture and broad highlight across it.
    float2 combUV=float2(i.hair.x*14+.11*sin(i.hair.y*6+i.hair.x*19),1-i.hair.y);
    float combPhase=combUV.x*40;
    float groove=sin(combPhase)*(1-smoothstep(.7,3.4,fwidth(combPhase)));
    float lightness=lerp(.43+.56*c.r+.08*fiber,.67+.17*groove,root);
    float lockVariation=(clump-.5)*.24+.045*fiber;
    float rootShade=lerp(.68,1,smoothstep(.01,.56,i.hair.y));
    float3 pigment=i.tint.rgb;
    if(i.creator.y!=2) {
      // The silver slider controls coverage. Anchor the selection to the
      // lock and texture strip so strands stay put when the camera moves.
      float silver=1-i.tint.a;
      float seed=frac(round(i.hair.z*255)*.618034+floor(i.hair.x*8)*.381966);
      float rank=.09+.82*seed;
      float wire=sin(i.hair.x*692+.34*sin(9*i.hair.y))*(1-smoothstep(.6,3.2,fwidth(i.hair.x)*692));
      float grey=smoothstep(rank-.082,rank+.082,silver+wire*.06*silver*(1-silver));
      float dye=lerp(silver,grey,.62*(1-root));
      pigment=lerp(pigment,float3(.62,.63,.61),dye);
      lockVariation+=.075*wire+.054*sin(i.hair.x*71+i.hair.y*2.8);
    }
    albedo=pigment*pow(max(.001,lightness),1/2.2)*lerp(rootShade*(1+lockVariation),.72,root);
    roughness=lerp(clamp(nm.a+.17,.45,.96),.70,root);
    if(i.creator.y>0) {
      // Sample along the actual comb rather than the projected screen.
      // Atlas X measures distance across a lock. The fine band rolls
      // off at one pixel, keeping the roots quiet while the head moves.
      float comb=i.hair.x*890+sin(i.hair.y*12+i.hair.z*8)*.38;
      float detailBand=sin(comb)*(1-smoothstep(.65,3.1,fwidth(comb)));
      float variation=.24*(clump-.5)+.085*detailBand;
      albedo*=1+(1-root)*variation;
      if(i.creator.y==2)albedo*=.86;
    }
    if(root<.5 && i.creator.y==0)n=CreatorMappedNormal(n,i.wp,i.hair.xy,nm.rgb,.10);
  }
  hairTangent=i.hairDirection;
  if(i.creator.x>0 && i.creator.y!=2 && root<.5) {
    // Reconstruct the longitudinal tangent from constant-U curves. Fade
    // back to the smooth comb field on subpixel and edge-on ribbons.
    float2 du=float2(ddx(i.hair.x),ddy(i.hair.x));
    float3 strand=ddy(i.wp)*du.x-ddx(i.wp)*du.y;
    float q=dot(strand,strand);
    strand*=rsqrt(max(1e-18,q));
    float weight=.78*smoothstep(1e-17,1e-14,q)*(1-smoothstep(.045,.17,length(du)));
    hairTangent=lerp(hairTangent,strand*(dot(hairTangent,strand)<0?-1:1),weight);
  }
  hairTangent=dot(hairTangent,hairTangent)>1e-20?normalize(hairTangent):normalize(cross(geometric,float3(1,.001,0)));
 }
 [branch] if(i.bodyStyle==0xfffffffb) {
  // A recessed iris is viewed through the fitted corneal bulge. Refraction
  // uses canonical eye coordinates, so stature never changes iris size.
  float3 localView=normalize(i.hairDirection);
  float3 localNormal=normalize(i.tp/float3(.01535,.013875,.0133));
  float3 ray=refract(-localView,localNormal,1/1.376);
  float depth=max(0,i.tp.z-.0102);
  float2 irisPoint=i.tp.xy+ray.xy*(depth/max(.25,-ray.z));
  float radius=length(irisPoint)/.0060,angle=atan2(irisPoint.y,irisPoint.x);
  float iris=(1-smoothstep(.96,1.04,radius))*smoothstep(.005,.010,i.tp.z);
  float edge=max(.006,fwidth(radius)*.8);
  float pupilSize=i.creator.y>0?i.creator.y:.32;
  float pupil=1-smoothstep(pupilSize-edge,pupilSize+edge,radius);
  float phase=angle*109+3*sin(radius*24+angle*11);
  float filtered=1-smoothstep(.8,3.5,fwidth(phase));
  float fibers=.81+.23*sin(phase)*filtered+.19*Noise(float2(angle*13,radius*24));
  float collarette=exp(-pow((radius-.49-.035*sin(angle*17))/.065,2));
  float crypts=Noise(float2(angle*19,radius*35));
  float limbus=1-.68*smoothstep(.84,1.02,radius);
  float3 irisColor=i.tint.rgb*fibers*limbus;
  irisColor=lerp(irisColor,irisColor*float3(1.30,1.12,.72),collarette*.55);
  irisColor*=1-.24*collarette*smoothstep(.55,.77,crypts);
  if(i.creator.x>0) {
    float2 uv=irisPoint/.012+.5;uint pattern=(uint)clamp(i.creator.x-1,0,2)+5;
    float4 c=creatorColor.Sample(fontSampler,CreatorUV(uv,pattern)),nm=creatorNormal.Sample(fontSampler,CreatorUV(uv,pattern));
    irisColor=i.tint.rgb*(.45+1.25*c.r)*limbus;
    n=CreatorMappedNormal(n,i.wp,uv,nm.rgb,iris*.10);
  }
  irisColor=lerp(irisColor,float3(.004,.005,.004),pupil);
  float corner=saturate(length(i.tp.xy)/.015);
  float veinWave=sin(angle*21+sin(radius*9)*1.3);
  float vein=(1-smoothstep(.015,.09,abs(veinWave)))*smoothstep(1.05,1.75,radius);
  vein*=1-smoothstep(.001,.003,length(fwidth(i.tp)));
  float3 sclera=lerp(float3(.76,.74,.69),float3(.64,.43,.39),corner*corner*.48);
  sclera=lerp(sclera,float3(.52,.25,.23),vein*.13);
  float upperShade=smoothstep(-.002,.011,i.tp.y);
  albedo=lerp(sclera,irisColor,iris)*(1-.30*upperShade);roughness=.19;
  heightDerivative=0;
 }
)" R"(
 [branch] if(i.creator.x>=18 && i.bodyStyle==0 && i.material>=2 && i.material<=4)
  SettlementFinish(i,albedo,roughness,heightDerivative);
 [branch] if(i.bodyStyle==0 && i.creator.x==0 && i.creator.z==4 && i.material==15)
  MantleEmbroidery(i,detail,stitchPixel,albedo,roughness,heightDerivative);
 [branch] if(i.bodyStyle==0 && i.creator.x==0 &&
             (((i.creator.z==3 || (i.creator.z==6 && i.material!=14)) && ((i.material>=13 && i.material<=15) || (i.material>=18 && i.material<=21))) ||
              (i.hero && i.creator.z==0 && (i.material==13 || i.material==18 || i.material==19))))
  CampaignWear(i,albedo,roughness,heightDerivative);
 // Rhinarium on the fitted muzzle. The relief follows the skin in its
 // local frame. Keep nostril recesses dark and exclude lips and claws.
 [branch] if(i.bodyStyle==0 && i.creator.x==0 && i.material==14 && (i.creator.z==1 || i.creator.z==2)) {
   bool canine=i.creator.z==1;
   float nose=canine?smoothstep(.901,.948,i.tp.z)*smoothstep(.854,.881,i.tp.y):smoothstep(1.203,1.286,i.tp.z);
   float2 st=i.tp.xy+i.tp.z*float2(.49,-.69);
   float2 uv=st*(canine?387:310);
   float fine=1-smoothstep(.49,1.56,max(fwidth(uv.x),fwidth(uv.y)));
   float pebble=Noise(uv+Noise(uv*.43)*.78)-.5;
   float pores=smoothstep(.12,.4,pebble);
   float crack=Noise(st*float2(94,73)+.26*pebble)-.5;
   float relief=(pebble*.00063-.00042*pores)*fine+.00036*crack;
   heightDerivative=lerp(heightDerivative,float2(ddx(relief),ddy(relief)),nose);
   float3 hide=i.tint.rgb*(canine?float3(.905,.998,1.072):float3(.977,.919,.916));
   // A thin damp rim around the nostril, broken where the boar has been rooting.
   float pad=canine?smoothstep(.941,.984,i.tp.z):smoothstep(1.277,1.344,i.tp.z);
   float wet=pad*smoothstep(.042,.19,dot(hide,float3(.27,.61,.12))+.091*crack);
   float soil=canine?0:pad*(1-smoothstep(.572,.672,i.tp.y+.12*crack+.043*pebble));
   hide=lerp(hide,float3(.252,.184,.135),soil*.63);
   hide*=1+(.33*pebble-.096*pores)*fine+.18*crack;
   albedo=lerp(albedo,hide,nose);
   roughness=lerp(roughness,clamp(.49-.144*pebble+.19*crack-.172*wet+.16*soil,.235,.76),nose);
 }
 float3 cornealSky=0;
 // Pigmented iris and a small corneal catchlight on the authored eyes.
 // Bound the effect to the two orbital sockets, leaving teeth and claws matte.
 [branch] if(i.bodyStyle==0 && i.creator.x==0 && i.material==0 && (i.creator.z==1 || i.creator.z==2)) {
   bool canine=i.creator.z==1;
   // Project onto each animal's own corneal plane in the undeformed mesh.
   // The globe on the boar is set farther out and points more to the side.
   float3 local=float3(abs(i.tp.x),i.tp.yz)-(canine?float3(.1321,1.0406,.7171):float3(.1938,.9288,.9392));
   if(length(local)<(canine?.022:.028)) {
     float2 plane=float2(dot(local.xz,canine?float2(.61,-.792):float2(.534,-.846)),local.y);
     float2 uv=plane/(canine?float2(.01363,.01186):float2(.01264,.01095));
     float r=length(uv);
     float blur=clamp(fwidth(r),.024,.39);
     float edge=1-smoothstep(.91-blur,1.09+blur,r);
     float pupil=1-smoothstep(.399-blur*.46,.527+blur*.46,r);
     float spokes=Noise(uv/max(.035,r)*26.8+.38*r)-.5;
     float lid=smoothstep(-.003,.008,local.y-.0026*uv.x+.011*i.creator.y);
     float3 ring=canine?float3(.464,.371,.231):float3(.319,.248,.173);
     ring*=.69+.328*smoothstep(.46,1.16,1.0-local.y*74)+.31*spokes*(1-smoothstep(.11,.34,blur));
     ring*=1-.53*smoothstep(.71,1.024,r);
     albedo=lerp(float3(.018,.014,.012),ring,edge);
     albedo=lerp(albedo,float3(.006,.006,.005),pupil)*(1-.54*lid);
     float3 ray=normalize(eyeAndHud.xyz-i.wp);
     float sky=saturate(dot(geometric,normalize(ray+float3(-.26,.78,.26))));
     float film=smoothstep(-.39,.43,uv.y)*(1-lid);
     // A single view-dependent glint under the upper lid. Its projected
     // width grows as the globe falls below a few pixels.
     float reflection=pow(sky,lerp(103,35,blur))*(1-.69*lid)*(1-.42*blur);
     float horizon=exp(-abs(uv.y-.145+.226*uv.x*uv.x)*7.6)*edge;
     float lower=smoothstep(.13,.8,-uv.y)*edge*(1-pupil);
     // Corneal reflection is lit by the sky, including on the shadowed
     // side. Occlude it under the lid at the same rate as the aperture.
     cornealSky=(float3(.69,.715,.765)*reflection+float3(.075,.09,.12)*(film+.68*horizon))*
                (1-smoothstep(.49,.96,i.creator.y))*(1-.48*blur);
     albedo+=float3(.077,.049,.023)*lower;
     albedo+=ring*.144*edge*(1-pupil)*(1-.61*lid);
     albedo*=1-.89*smoothstep(.6,.975,i.creator.y);
     heightDerivative=0;
     roughness=.19+.48*i.creator.y;
   } else if(!canine && i.tp.y>.528 && i.tp.y<.842 && i.tp.z>.925 && abs(i.tp.x)>.067) {
     // Follow the curve of the lower canine, with dentine at the gum,
     // longitudinal scoring and a smoother, ivory-coloured working edge.
     float3 p=float3(abs(i.tp.x),i.tp.y,i.tp.z);
     float u=length(float2(p.y-.757,p.z-1.056));
     float phase=p.x+.21*p.z-.29*u;
     float aa=1-smoothstep(.0011,.0063,fwidth(phase));
     float grain=Noise(float2(phase*317,p.y*27))-.5;
     float fine=(Noise(float2(phase*743,p.z*54))-.5)*aa;
     float wear=smoothstep(.151,.258,p.x+.19*(p.y-.631)+.014*grain);
     float collar=1-smoothstep(.108,.191,p.x+.061*grain);
     float3 ivory=lerp(float3(.351,.284,.213),float3(.791,.758,.674),wear);
     albedo=lerp(i.tint.rgb,ivory,.61)*(1-.32*collar+.086*grain+.097*fine);
     float score=.00031*grain+.00021*fine;
     heightDerivative=float2(ddx(score),ddy(score));
     roughness=.66-.245*wear+.06*grain;
   }
 }
 bool facade=i.creator.x==25 || i.creator.x==26;
 [branch] if(facade && i.material==0 && i.tint.b>i.tint.r && i.tint.r<.15) {
  // Old glass behind wooden mullions. Wavering panes pick up the overcast sky.
  float2 pane=float2(i.tp.x+i.tp.z,i.tp.y);
  float dirt=Noise(pane*21)*.4+Noise(pane*5)*.6;
  float reflected=saturate(reflect(normalize(i.wp-eyeAndHud.xyz),geometric).y+.7*dirt);
  albedo=lerp(float3(.122,.132,.114),float3(.287,.376,.425),reflected)*(.73+.43*dirt);
  roughness=.26+.33*dirt;
  float relief=.00076*dirt;
  heightDerivative=float2(ddx(relief),ddy(relief));
 }
 float cavity=1;
 if (i.material==1) {
  float broad=Noise(i.wp.xz*.16),fine=Noise(i.wp.xz*1.7);
  // Broad heath/earth patches break the uniform lawn without new textures.
  float heath=Noise(i.wp.xz*.075+float2(17,3));
  float exposed=smoothstep(.42,.68,heath*.7+broad*.3);
  float groundDetail=lerp(1,detail,.55);
  float3 grass=lerp(float3(.19,.235,.155),float3(.30,.31,.205),broad);
  float3 earth=lerp(float3(.255,.235,.20),float3(.36,.315,.245),fine);
  albedo=lerp(grass,earth,exposed*.82)*groundDetail;
  // The 256-square weight map shares authored routes with the atlas and cover.
  // WorldMap survey bounds: 240 x 256 m playable land, plus a 4 m paper gutter.
  float2 groundUV=float2((i.wp.x+124)/248,(132-i.wp.z)/264);
  float4 groundWeights=terrainSurface.Sample(fontSampler,groundUV);
  float2 routes=groundWeights.rg;
  routes*=all(groundUV>=0) && all(groundUV<=1);
  float woodland=groundWeights.a*(1-routes.x-routes.y);
  // Shared canopy coverage makes trunks grow out of litter and moss rather
  // than the same lawn as an open meadow. The mask is baked once on the CPU.
  float3 litter=lerp(float3(.22,.205,.15),float3(.27,.285,.19),fine)*groundDetail;
  albedo=lerp(albedo,litter,woodland*.82);
  float3 soil=float3(.34,.285,.225)*(.87+fine*.18)*groundDetail;
  float2 tile=i.wp.xz*float2(2.2,3.3);
  tile+=.10*sin(tile.yx*float2(2.9,3.7));
  tile.x+=floor(tile.y)*.5;
  float2 cell=floor(tile),fraction=frac(tile);
  // Rounded, chipped corners keep the path from reading as a perfect brick grid.
  float2 edgeDistance=abs(fraction-.5);
  float joint=.5-pow(pow(edgeDistance.x,6)+pow(edgeDistance.y,6),1.0/6);
  float chips=Noise(i.wp.xz*17);
  joint-=(chips-.5)*.055;
  float smoothing=max(max(fwidth(tile.x),fwidth(tile.y)),.012);
  float mortar=smoothstep(.035-smoothing,.075+smoothing,joint);
  float stoneVariation=Hash(cell);
  float3 stoneColor=lerp(float3(.30,.325,.33),float3(.46,.435,.375),stoneVariation);
  float moss=(1-mortar)*smoothstep(.35,.7,fine);
  float3 jointColor=lerp(float3(.19,.18,.15),float3(.19,.25,.12),moss);
  float3 paving=lerp(jointColor,stoneColor*(.92+.12*chips),mortar)*detail;
  // Scuffed gravel at wheel height gives footpaths a broken shoulder.
  // Keep the baked road width and leave the centre of paved streets intact.
  float grit=Noise(i.wp.xz*13.7);
  float roadEdge=routes.x*(1-routes.x)*4;
  float wheel=saturate(routes.x+(grit-.5)*roadEdge*.72);
  wheel=min(wheel,1-routes.y);
  float grain=smoothstep(.43,.88,grit*.64+fine*.36);
  soil*=lerp(float3(1,.96,.89),float3(1.34,1.26,1.12),grain);
  float3 shoulder=lerp(albedo,soil,wheel);
  albedo=lerp(shoulder,paving,routes.y);
  // A band of salt-stained gravel carries on above the high-water line.
  float2 coast=(i.wp.xz-float2(-21,122))/float2(15.5,16);
  float beach=dot(coast,coast)+(broad-.5)*.42+(fine-.5)*.17;
  float3 shingle=lerp(float3(.235,.216,.174),float3(.55,.49,.36),smoothstep(.91,1.32,beach));
  albedo=lerp(albedo,shingle*(.62+.38*grit+.17*chips)*detail,(1-smoothstep(1.35,2.17,beach))*(1-routes.y));
  float rut=wheel*(grit*.009+fine*.012);
  heightDerivative+=float2(ddx(rut),ddy(rut));
  // Shallow stone bevels shade the paving without changing the collision floor.
  float relief=routes.y*(.042*mortar*(.7+stoneVariation*.3)+.002*chips*mortar);
  heightDerivative+=float2(ddx(relief),ddy(relief));
  roughness=lerp(.96,lerp(.93,.68+.14*stoneVariation,mortar),routes.y);
  cavity=lerp(1,lerp(.65,1,mortar),routes.y)*(1-groundWeights.b)*(1-woodland*.22);
  // Traversable banks never reach the old 39-degree rock threshold. Expose
  // broken strata on their actual grades, leaving worn routes continuous.
  float grade=length(geometric.xz)/max(geometric.y,.1);
  float escarpment=smoothstep(.16,.44,grade)*smoothstep(.28,.66,broad)*(1-routes.x-routes.y);
  float strata=.5+.5*sin(i.wp.y*8+Noise(i.wp.xz*.85)*3);
  float3 bank=lerp(float3(.255,.25,.205),float3(.40,.385,.33),fine*.65+strata*.35)*groundDetail;
  albedo=lerp(albedo,bank,escarpment*.85);
  float bankRelief=escarpment*strata*.009;
  heightDerivative+=float2(ddx(bankRelief),ddy(bankRelief));
  heightDerivative*=.58;
 }
 [branch] if (i.material==8 && (i.creator.x==21 || i.creator.x==22))
  Canopy(i,albedo,roughness,heightDerivative);
 else if (i.material==8) {
  float age=Noise(i.wp.xz*.32);
  float luminance=dot(albedo,float3(.2126,.7152,.0722));
  albedo=lerp(luminance.xxx,albedo,.72)*lerp(float3(.80,.88,.78),float3(.92,.91,.77),age);
  roughness=max(roughness,.86);
 }
 if (i.material==4) {
  // Weathering starts at the local footing even on hills and rotated walls.
  float3 wallPoint=facade?i.tp:i.wp;
  float wash=Noise(wallPoint.xz*.65+wallPoint.y*.12);
  float streak=Noise(float2((wallPoint.x+wallPoint.z)*5.3,wallPoint.y*.32));
  float stain=(1-smoothstep(.12,1.65,wallPoint.y))*(.35+.65*streak);
  albedo*=lerp(.89,1.035,wash);
  albedo=lerp(dot(albedo,float3(.2126,.7152,.0722)).xxx,albedo,.70)*.91;
  albedo=lerp(albedo,albedo*float3(.63,.66,.53),stain*.65);
  albedo*=1-.065*smoothstep(.55,.85,streak);
  // Broken limewash exposes rough masonry near damp foundations. Project on
  // the dominant wall plane, with derivative-filtered joints at distant LODs.
  float3 wallNormal=facade?i.tn:geometric;
  float2 wall=float2(abs(wallNormal.x)>abs(wallNormal.z)?wallPoint.z:wallPoint.x,wallPoint.y);
  float erosion=Noise(wall*2.7+float2(13,4)+i.creator.y*23);
  float peeled=(1-smoothstep(.25,1.35,wallPoint.y))*smoothstep(.42,.64,erosion);
  float2 courses=wall*float2(2.4,4.8);
  courses.x+=floor(courses.y)*.5;
  float2 cell=frac(courses);
  float joint=min(min(cell.x,1-cell.x),min(cell.y,1-cell.y));
  float filter=max(max(fwidth(courses.x),fwidth(courses.y)),.018);
  float face=smoothstep(.045-filter,.08+filter,joint);
  float variation=Hash(floor(courses));
  float3 masonry=lerp(float3(.20,.205,.18),lerp(float3(.31,.32,.29),float3(.44,.42,.36),variation),face);
  albedo=lerp(albedo,masonry,peeled*.85);
  float wearHeight=peeled*(face*.007-.01);
  heightDerivative+=float2(ddx(wearHeight),ddy(wearHeight));
  roughness=max(roughness,.91);
  cavity*=1-peeled*(1-face)*.22;
 }
)" R"(
 // Convert the texture height derivative into a world-space surface gradient.
 // This works for rotated/nonuniform parts without stored tangent vertices.
 float3 dpdx=ddx(i.wp),dpdy=ddy(i.wp);
 float3 rx=cross(dpdy,n),ry=cross(n,dpdx);
 float determinant=dot(dpdx,rx);
 if (abs(determinant)>1e-12) {
  float3 gradient=(rx*heightDerivative.x+ry*heightDerivative.y)/determinant;
  gradient*=min(1,.7/max(length(gradient),.00001));
  n=normalize(n-gradient);
 }
 bool stage=eyeAndHud.w < -1.5;
 float3 lightDir=normalize(eyeAndHud.w<0 && !stage?float3(-.3,.6,1):sun.xyz);
 float diffuse=saturate(dot(n,lightDir));
 float visibility=1;
 [branch] if(stage && atmosphere.z>0) {
  float3 uv=ShadowCoordinate(i.detailShadow);
  float margin=min(min(uv.x,1-uv.x),min(uv.y,1-uv.y));
  float shade=ShadowFilter(uv,0,saturate(dot(geometric,lightDir)),1);
  visibility=lerp(1,shade,smoothstep(.005,.06,margin));
 } else if(eyeAndHud.w>=0)visibility=Shadow(i.shadow,i.detailShadow,saturate(dot(geometric,lightDir)),i.receiverPlane);
 if (eyeAndHud.w>=0) visibility*=saturate(i.cloudLight);
 // Within the groom, neighbouring fibres transmit and scatter light into
 // a shadowed strand. Keep the projected fringe shadow on skin untouched.
 if(stage && i.bodyStyle==0xfffffffc && i.creator.x>0)
   visibility=lerp(visibility,1,i.creator.y==2?.38:.54);
 float hemisphere=lerp(.20,.58,n.y*.5+.5);
 // A small transmitted-light term keeps the backs of opaque leaves readable.
 if (i.material==8) {
  bool tree=i.creator.x==21 || i.creator.x==22;
  hemisphere=max(hemisphere,tree?.62:.48);
  diffuse+=saturate(dot(-n,lightDir))*(tree?.53:.32);
  if(tree)visibility=lerp(visibility,1,.14);
 }
 // Neighbouring fibres fill the gaps between a coat's overlapping locks.
 bool animalCoat=i.material==17 && (i.creator.z==1 || i.creator.z==2);
 if (animalCoat) {
   // Let the broad skull and shoulder normals carry the form. Individual
   // fibres keep their perturbed normals for specular highlights.
   float3 coatNormal=lerp(geometric,n,.58);
   hemisphere=max(.385,.463+.164*coatNormal.y);
   diffuse=saturate((dot(coatNormal,lightDir)+.305)/1.305);
   visibility=lerp(visibility,1,.076);
 } else if (i.material==17) {
   hemisphere=max(hemisphere,.49);
   diffuse=saturate((dot(n,lightDir)+.35)/1.35);
   visibility=lerp(visibility,1,.095);
 }
 float3 base=pow(saturate(albedo),2.2);
 float metal=i.material==18?.94:i.material==21?.88:i.material==7?.8:i.material==13?.62:0;
 float3 view=normalize(eyeAndHud.xyz-i.wp),halfVector=normalize(lightDir+view);
 // GGX microfacets: roughness controls highlight width, while masking keeps
 // grazing highlights bounded. Derivative variance damps distant sparkle.
 float3 ndx=ddx(n),ndy=ddy(n);
 roughness=sqrt(saturate(roughness*roughness+.25*(dot(ndx,ndx)+dot(ndy,ndy))));
 roughness=clamp(roughness,.18,1);
 float nv=max(.001,saturate(dot(n,view))),nh=saturate(dot(n,halfVector));
 float alpha=roughness*roughness,alpha2=alpha*alpha;
 float denominator=nh*nh*(alpha2-1)+1;
 float distribution=alpha2/max(.00001,3.14159265*denominator*denominator);
 float k=(roughness+1)*(roughness+1)*.125;
 float masking=(nv/(nv*(1-k)+k))*(diffuse/(diffuse*(1-k)+k));
 float3 fresnel=lerp(.035,base,metal);
 fresnel+=(1-fresnel)*pow(1-saturate(dot(view,halfVector)),5);
 float3 skyFill=eyeAndHud.w<0?float3(.52,.68,.91):SkyRadiance(float3(0,1,0))*1.4+float3(.12,.13,.14);
 float3 ambient=lerp(float3(.29,.23,.16),skyFill,n.y*.5+.5)*hemisphere;
 float3 sunlight=eyeAndHud.w<0?float3(1,.88,.70)*2.15:Daylight();
 float3 stageRim=0;
 [branch] if(stage) {
  float3 weights=float3(1-atmosphere.x-atmosphere.y,atmosphere.xy);
  sunlight=float3(2.48,2.04,1.63)*weights.x+float3(2.68,2.78,3.02)*weights.y+float3(3.48,1.46,.56)*weights.z;
  skyFill=float3(.63,.75,1.02)*weights.x+float3(.88,1.08,1.30)*weights.y+float3(.31,.39,.68)*weights.z;
  float3 floorLight=float3(.50,.32,.23)*weights.x+float3(.46,.43,.38)*weights.y+float3(.51,.22,.11)*weights.z;
  float bounce=saturate(dot(n,normalize(float3(-lightDir.x,-.14,.58))));
  ambient=lerp(floorLight,skyFill,n.y*.5+.5)*(.34+.19*bounce);
  // Broad backlight from the opening behind the figure. The grazing term
  // follows the actual normal and view, including the moving hair silhouette.
  float3 rimColor=float3(1,.64,.32)*weights.x+float3(.76,.88,1)*weights.y+float3(.42,.62,1)*weights.z;
  float rim=saturate(dot(n,normalize(float3(.38,.48,-.8))))*pow(1-nv,1.65);
  stageRim=rimColor*rim*(.22+.66*metal);
  // Back surfaces of a double-sided lock can face the lamp directly.
  // Confine the rim to the silhouette and let pigment absorb transmitted light.
  if(i.bodyStyle==0xfffffffc)
   stageRim=rimColor*rim*smoothstep(-.18,.22,dot(n,view))*(.095+.42*sqrt(base));
  if(i.bodyStyle==0xfffffffc && i.creator.y==1) {
   float rimBand=pow(saturate(1-abs(dot(n,view))),2.1);
   stageRim+=rimColor*rimBand*(.022+.32*sqrt(base))*smoothstep(-.26,.63,n.y);
  }
 }
 float3 specular=fresnel*distribution*masking/max(.004,4*nv*max(diffuse,.001));
 if(i.material==9 && (i.bodyStyle==0xfffffffd || (i.bodyStyle>0 && i.bodyStyle<0xfffffffb))) {
  // A low-energy wider lobe represents the rough skin layer, retaining the
  // region-specific oily lobe. Both share Fresnel; no extra energy source.
  float broadAlpha=.72*.72,broadAlpha2=broadAlpha*broadAlpha;
  float broadDenominator=nh*nh*(broadAlpha2-1)+1;
  float broadDistribution=broadAlpha2/max(.00001,3.14159265*broadDenominator*broadDenominator);
  specular=fresnel*lerp(broadDistribution,distribution,.64)*masking/max(.004,4*nv*max(diffuse,.001));
 }
 if(i.bodyStyle==0xfffffffc) {
  // Bounded longitudinal lobes follow strand direction rather than producing
  // the circular highlight of a polished plastic scalp. Coverage is shared
  // with the depth pass; this is not a full multiple-scattering hair model.
  float th=dot(hairTangent,halfVector);
  float longitudinal=pow(saturate(1-(th+.12)*(th+.12)),44);
  float secondary=pow(saturate(1-(th-.18)*(th-.18)),14);
  float root=i.hair.z>.999?1:0;
  float sheen=i.creator.x>0?lerp(.48,.14,root):1-.94*root;
  if(i.creator.y==2)sheen=.09;
  specular=(specular*.04+fresnel*(longitudinal*.55+secondary*.25)*sqrt(saturate(nv)))*sheen;
 }
 // Follow constant-U curves of the deformed coat in screen space.
 // The two-sided cylinder lobe is insensitive to ribbon winding.
 [branch] if(animalCoat) {
   specular*=.27;
   if(i.hair.z>0) {
     float3 axis=ddx(i.wp)*ddy(i.hair.x)-ddy(i.wp)*ddx(i.hair.x);
     float q=dot(axis,axis);
     float th=dot(halfVector,axis)*rsqrt(max(1e-18,q));
     float glint=pow(saturate(1-th*th),i.creator.z==1?17:26);
     float fade=smoothstep(1e-17,1e-14,q)*smoothstep(.03,.83,i.hair.y);
     float sheen=(i.creator.z==1?.128:.174)*fade;
     specular+=float3(.034,.033,.031)*glint*sheen*sqrt(nv);
   }
 }
 float3 diffuseWeight=(1-fresnel)*(1-metal);
 float3 diffuseLight=diffuse;
 if (i.material==9) {
  // A shallow, shadow-respecting diffusion approximation softens skin's
  // terminator. It is not screen-space SSS or a thickness/transmission model.
  float wrapped=saturate((dot(n,lightDir)+.28)/1.28)/1.28;
  diffuseLight=lerp(diffuse.xxx,wrapped.xxx,float3(.28,.16,.09));
 }
 float clothSheen=i.material==17?(animalCoat?0:.29*pow(1-nv,3)):(i.material==6 || i.material==15 || i.material==20)?.22*pow(1-nv,5):0;
 diffuseWeight*=1-clothSheen;
 float3 result=base*diffuseWeight*(ambient*cavity+sunlight*diffuseLight*visibility);
 result+=cornealSky*skyFill;
 if(animalCoat) {
   // Diffuse skylight catches the exposed side of a lock in shadow.
   // A dark, coarse leg still receives bounce from the ground.
   float up=saturate(.53+.47*geometric.y);
   float outside=1-saturate(dot(geometric,lightDir)*visibility);
   float foot=(1-smoothstep(.19,.61,i.tp.y))*smoothstep(.018,.149,i.tp.y);
   float facing=saturate(.3+.7*dot(geometric,normalize(float3(-lightDir.x,.46,-lightDir.z))));
   float coarse=i.creator.z==2?1:0;
   float brisket=1-smoothstep(.19,.44,abs(i.tp.x));
   float reflected=.022+.066*facing+(.058+.102*coarse)*foot;
   // Deep occlusion under the ribcage, open sky on the outer flank.
   reflected*=1-.29*brisket*saturate(-geometric.y);
   result+=sqrt(base)*skyFill*cavity*outside*reflected*(.59+.41*up);
   result+=base*float3(.154,.132,.103)*outside*(.46+coarse*.54)*cavity;
 }
 // Backlit guard hairs transmit light towards the viewer, while their
 // roots remain shaded. Keep the response off the opaque hide.
 if(i.material==17 && (i.creator.z==1 || i.creator.z==2) && i.hair.z>0) {
   float back=saturate(-dot(view,lightDir));
   float shaft=smoothstep(.31,.975,i.hair.y)*(1-nv)*(1-nv);
   float3 scatter=lerp(base,sqrt(base),.29);
   result+=scatter*sunlight*visibility*shaft*(.046+.293*back*back);
 }
 result+=specular*sunlight*diffuse*visibility*3.14159265;
 // Soft fiber grazing response distinguishes cloth from coated leather/metal.
 // Diffuse is attenuated as the sheen increases; no extra texture fetch.
 result+=sqrt(base)*clothSheen*(ambient*cavity+sunlight*diffuse*visibility)*.45;
 // Low-frequency sky/ground reflection supplies metal in shadow without
 // pretending the diffuse term is reflected light. No extra texture fetch.
 float reflectedUp=saturate(reflect(-view,n).y*.5+.5);
 float3 environment=lerp(float3(.29,.23,.16),skyFill,lerp(reflectedUp,.5,roughness*roughness));
 result+=fresnel*environment*lerp(.38,.16,roughness)*cavity*(i.bodyStyle==0xfffffffc?.4:1);
 result+=stageRim;
 [branch] if(i.hero && eyeAndHud.w==0) {
  // Diffuse bounce from the ground and broad reflection of the sky in
  // shaded steel. Preserve the direct sun and its real contact shadows.
  float up=saturate(n.y*.5+.5);
  float3 bounce=lerp(float3(.29,.215,.15),skyFill,.2+.68*up);
  float shade=1-diffuse*visibility;
  float grazing=(1-nv)*(1-nv);
  float skyEdge=grazing*up*(.32+.68*saturate(dot(n,lightDir)));
  // Wide reflected sky from the opposite azimuth. Lift the shaded side of
  // the silhouette without washing out the sunlit threads or metal edges.
  float facingSky=saturate(dot(n,normalize(float3(-lightDir.x,.72,-lightDir.z))));
  float3 skylight=lerp(float3(.42,.46,.54),skyFill,.45);
  float3 reflected=skylight*shade*(.12+.54*facingSky)*smoothstep(-.84,.2,n.y);
  result+=cavity*(base*(1-metal)*reflected+fresnel*metal*reflected*.56);
  result+=cavity*(base*(1-metal)*bounce*(.36+.52*shade)
     +fresnel*environment*(.24+.35*reflectedUp)*metal
     +skyFill*skyEdge*(.08+.13*metal));
 }
 if(i.bodyStyle==0xfffffffb) {
  // Corneal environment reflection uses a world-space upper hemisphere,
  // separate from the recessed iris diffuse layer; it follows gaze/camera.
  float3 reflected=reflect(-view,n);
  float skylight=smoothstep(.04,.22,reflected.y)*(1-smoothstep(.64,.95,reflected.y));
  float horizon=smoothstep(-.35,.2,reflected.z);
  result+=float3(.62,.73,.86)*skylight*horizon*.10*(.35+.65*visibility);
  float window=pow(saturate(dot(reflected,normalize(float3(-.22,.15,1)))),110);
  result+=float3(.88,.94,1)*window*.42*(.35+.65*visibility);
 }
 // Night affects only the world light. Lanterns, fire, spells and portraits
 // keep their own radiance. Count.y is the scene's nocturnal light weight.
 float night=eyeAndHud.w==0?combatLightCount.y:0;
 result*=lerp(float3(1,1,1),float3(.17,.305,.56),night);
 [branch] if(night>0) {
   float rim=pow(1-saturate(dot(view,n)),3);
   result+=night*(.013+.024*rim)*float3(.54,.74,1.0)*(.5+.5*saturate(n.y));
   [unroll] for(uint beamIndex=0;beamIndex<2;beamIndex++) {
     SearchBeam beam=searchBeams[beamIndex];
     float3 toLamp=beam.originRadius.xyz-i.wp;
     float reach=beam.originRadius.w;
     float distanceXZ=length(toLamp.xz);
     [branch] if(reach>0 && distanceXZ<reach+.35 && toLamp.y>-.55) {
       float alignment=dot(-toLamp.xz,beam.axis.xy)/max(.001,distanceXZ);
       float lateral=(alignment-beam.axis.z)*max(.6,distanceXZ);
       float margin=min(reach-distanceXZ,lateral);
       float footprint=smoothstep(-.23,.25,margin)*smoothstep(.15,1.2,distanceXZ);
       float boundary=(1-smoothstep(.0,.082,abs(margin)))*smoothstep(-.1,.1,lateral+.06);
       float3 amber=lerp(float3(1,.52,.16),float3(1,.115,.028),beam.axis.w);
       float3 incident=toLamp*rsqrt(max(.001,dot(toLamp,toLamp)));
       float incidence=.32+.68*saturate(dot(n,incident));
       float intensity=footprint*(1.8+1.2*beam.axis.w)/(1+.053*dot(toLamp,toLamp));
       result+=night*amber*(intensity*incidence*(base+.082)+.22*boundary);
     }
   }
 }
 // Bounded local spell light, before atmospheric extinction and tone mapping.
 // Face/head, skin, eyes and hair keep the frozen appearance. Portraits are
 // explicitly isolated; effects do not change UI or the sun/shadow solution.
 [branch] if(eyeAndHud.w==0 && i.bodyStyle<0xfffffffb && i.material!=0 && i.material!=9 && i.material!=12 && i.material!=10) {
  [loop] for(uint j=0;j<(uint)combatLightCount.x;j++) {
   float3 delta=combatLights[j].positionRadius.xyz-i.wp;
   float d2=dot(delta,delta),radius=combatLights[j].positionRadius.w;
   [branch] if(d2<radius*radius) {
    float3 direction=delta*rsqrt(max(d2,.0001));
    float nl=saturate(dot(n,direction)),edge=saturate(1-d2/(radius*radius));
    float attenuation=edge*edge/(1+.30*d2);
    float3 halfLight=normalize(direction+view+float3(0,.00001,0));
    float shine=pow(saturate(dot(n,halfLight)),lerp(128,8,roughness));
    float3 reflected=base*(1-metal)*nl+lerp(.035,base,metal)*shine*nl*(1.5-.5*roughness);
    result+=reflected*combatLights[j].colorPower.rgb*combatLights[j].colorPower.w*attenuation;
   }
  }
 }
 // Local occlusion from the articulated sole on upward-facing ground,
 // paving and floorboards. Fade above the surface as the foot rises.
 [branch] if(combatLightCount.z>0 && geometric.y>.56 &&
             (i.material==1 || i.material==2 || i.material==3)) {
   float occlusion=0;
   [loop] for(uint foot=0;foot<(uint)combatLightCount.z;foot++) {
     float4 heel=soleContacts[2*foot];
     float3 axis=soleContacts[2*foot+1].xyz-heel.xyz;
     float3 offset=i.wp-heel.xyz;
     [branch] if(dot(offset,offset)<.24) {
       float along=saturate(dot(offset.xz,axis.xz)/max(.001,dot(axis.xz,axis.xz)));
       float3 d=offset-along*axis;
       float height=abs(d.y);
       float radius=.085+.017*along+.29*height;
       float r2=dot(d.xz,d.xz)/(radius*radius);
       float proximity=(1-smoothstep(.016,.154,height))*heel.w;
       occlusion=max(occlusion,proximity*(.55*exp2(-1.15*r2)+.319*exp2(-.28*r2)));
     }
   }
   result*=1-occlusion*smoothstep(.56,.93,geometric.y);
 }
 if (i.material==10) result=base*2.3;
 if (eyeAndHud.w<0) return float4(pow(max(0,result/(1+result)),1/2.2),strandOpacity);
 // Extinction and in-scattered sky light mix before tone mapping, not in display RGB.
 float transmission=AirTransmission(eyeAndHud.xyz,i.wp);
 float3 sight=normalize(i.wp-eyeAndHud.xyz);
 float3 haze=SkyRadiance(normalize(float3(sight.x,max(sight.y,.035),sight.z)));
 haze=lerp(haze,float3(.029,.049,.103),night);
 result=lerp(haze,result,lerp(transmission,transmission*transmission,night));
 return float4(DisplayDaylight(result),strandOpacity);
}
)" R"(
// The same material equations serve every pass. For rigid instance groups
// the renderer has already checked the inputs emitted by VSWorld. Compiling
// with these constants lets the shader compiler omit the entire character
// surface pipeline. Only ground has no discard path and may force early Z.
[earlydepthstencil]
float4 PSGround(VOut i) : SV_TARGET {
 i.material=1;i.bodyStyle=0;i.creator=0;
 return ShadeSurface(i);
}
float4 PSScenery(VOut i) : SV_TARGET {
 i.bodyStyle=0;
 return ShadeSurface(i);
}
struct EffectOut { float4 p : SV_POSITION; float3 uv : TEXCOORD0; float4 tint : COLOR; float fog : TEXCOORD1; float viewDepth : TEXCOORD2; float3 wp : TEXCOORD3; };
EffectOut VSEffect(VIn i) {
 EffectOut o; o.p=mul(float4(i.p,1),wvp); o.uv=i.n; o.tint=i.tint;
 o.fog=eyeAndHud.w<0?1:AirTransmission(eyeAndHud.xyz,i.p);o.viewDepth=o.p.w;o.wp=i.p; return o;
}
)"
#include "engine/SpellVolumeShader.inc"
#include "engine/SpellFieldShader.inc"
R"(
float4 EffectColor(EffectOut i) {
 float4 result=0;
 [branch] if(i.uv.z>=63.5) result=FieldRadiance(i);
 else if(i.uv.z>=31.5) result=SpellRadiance(i);
 else if(i.uv.z>=7.5) {
  uint tile=(uint)round(i.uv.z)-8u;
  float2 local=saturate(i.uv.xy),cell=float2(tile&3u,tile>>2);
  float2 uv=(cell+lerp(float2(.008,.008),float2(.992,.992),local))/float2(4,2);
  float4 texel=effectArtwork.Sample(fontSampler,uv);
  float border=smoothstep(0,.055,min(min(local.x,1-local.x),min(local.y,1-local.y)));
  float z=effectSceneDepth.Load(int3((int2)i.p.xy,0));
  // Match the active projection, including the opt-in 0.1 / 20 m stage.
  float farPlane=eyeAndHud.w<0?20.0:280.0;
  float sceneDistance=(.1*farPlane)/max(.0001,farPlane-z*(farPlane-.1));
  float soft=saturate((sceneDistance-i.viewDepth)/(tile==1 || tile==2?.24:.065));
  result=float4(texel.rgb*i.tint.rgb,saturate(texel.a*i.tint.a)*border*soft*i.fog);
 } else if(i.uv.z>=5.5) {
  // Continuous rolling dust/condensation, alpha blended rather than luminous.
  // U is measured along the whole world ribbon and advected by accepted age.
  float x=i.uv.x,y=i.uv.y;
  float curl=sin(x*3.2+y*5)*.17;
  float n=Noise(float2(x*2.4+curl,y*4.1-x*.3));
  float detail=Noise(float2(x*6.2-y*2,y*8.7));
  float body=pow(saturate(sin(y*3.14159265)),.75);
  float mask=smoothstep(.22,.66,n*.7+detail*.3)*body;
  float z=effectSceneDepth.Load(int3((int2)i.p.xy,0)),farPlane=eyeAndHud.w<0?20:280;
  float sceneDepth=(.1*farPlane)/max(.0001,farPlane-z*(farPlane-.1));
  result=float4(i.tint.rgb*(.58+.65*n),mask*i.tint.a*saturate((sceneDepth-i.viewDepth)/.18)*i.fog);
 } else if(i.uv.z>=4.5) {
  // Continuous silver/gold strands inside a broad, translucent wake. The
  // material flows along a world-space curve, independently of tessellation.
  float x=i.uv.x,y=i.uv.y*2-1;
  float wave=sin(x*2.3)*.15+sin(x*5.7)*.04;
  float a=y-wave,b=y+.37+sin(x*3.1+2)*.10,c=y-.40+sin(x*2.7)*.09;
  float strands=exp2(-110*a*a)+.58*exp2(-160*b*b)+.42*exp2(-140*c*c);
  float mist=exp2(-4*y*y)*(.30+.30*Noise(float2(x*1.3,y*5)));
  float edge=1-smoothstep(.62,1,abs(y));
  float z=effectSceneDepth.Load(int3((int2)i.p.xy,0)),farPlane=eyeAndHud.w<0?20:280;
  float sceneDepth=(.1*farPlane)/max(.0001,farPlane-z*(farPlane-.1));
  result=float4(i.tint.rgb*(.65+strands*.8),saturate((mist+strands*.72)*i.tint.a)*edge*
    saturate((sceneDepth-i.viewDepth)/.08)*i.fog);
 } else if(i.uv.z>=3.5) {
  // Advected, torn flame sheets. U is continuous along the whole curve, so
  // material motion and tongues cross joins instead of repeating each quad.
  float x=i.uv.x,y=i.uv.y*2-1;
  float n=Noise(float2(x*.85,y*1.7)),fine=Noise(float2(x*2.2+17,y*3.8));
  float curl=sin(x*2.1+n*3.2)*.16;
  float edge=.40+n*.40+fine*.13-abs(y+curl);
  float aa=max(.025,fwidth(edge));
  float mask=smoothstep(-aa,aa,edge)*saturate(1-y*y);
  float heat=saturate(1-abs(y+curl)*1.6+(n-.5)*.60);
  float3 flame=lerp(float3(.85,.035,.004),float3(1,.40,.025),smoothstep(.10,.65,heat));
  flame=lerp(flame,float3(1,.86,.38),smoothstep(.70,.98,heat));
  float z=effectSceneDepth.Load(int3((int2)i.p.xy,0)),farPlane=eyeAndHud.w<0?20:280;
  float sceneDepth=(.1*farPlane)/max(.0001,farPlane-z*(farPlane-.1));
  result=float4(flame*i.tint.rgb,mask*saturate(i.tint.a)*saturate((sceneDepth-i.viewDepth)/.08)*i.fog);
 } else {
 float2 p=i.uv.xy*2-1;
 float radius=length(p),edge=saturate(1-abs(p.y)),mask=0,core=0;
 if (i.uv.z<.5) {
  core=pow(edge,8); mask=.60*edge*edge+.40*pow(edge,4);
 } else if (i.uv.z<1.5) {
  core=pow(saturate(1-dot(p,p)),16);
  mask=.28*pow(saturate(1-dot(p,p)),2)+.72*core;
 } else if (i.uv.z<2.5) {
  // Analytic shock ring, with a narrow core and a wider halo. Derivative-aware
  // width keeps the edge stable when the impact is small or seen at a distance.
  float distance=abs(radius-.72),width=max(.035,fwidth(radius));
  core=1-smoothstep(width,width*2,distance);
  mask=core*.72+pow(saturate(1-distance/.22),2)*.28;
 } else {
  float ends=pow(saturate(1-p.x*p.x),2);
  core=pow(edge,8)*ends; mask=(.28*edge*edge+.72*pow(edge,4))*ends;
 }
 // Preserve the school hue in thin cores. A forced ivory core made fire,
 // nature and mind effects converge to the same white wire in daylight.
 // Contact flashes can still request a pale tint explicitly.
 float3 hot=min(float3(1,1,1),i.tint.rgb*1.25+.04);
 float3 luminous=lerp(i.tint.rgb,hot,core*(i.uv.z<.5?.30:.55));
 result=float4(luminous,saturate(i.tint.a)*mask*i.fog);
 }
 return result;
}
float4 PSEffect(EffectOut i) : SV_TARGET {return EffectColor(i);}
struct SkyOut { float4 p : SV_POSITION; float2 uv : TEXCOORD0; };
SkyOut VSSky(uint id : SV_VertexID) {
 SkyOut o; o.uv=float2((id<<1)&2,id&2); o.p=float4(o.uv*float2(2,-2)+float2(-1,1),1,1); return o;
}
float PSCloudLight(SkyOut i) : SV_TARGET {
 // Absolute pixel centres keep the grid anchored to world space even
 // when the lighting viewport covers only part of the texture.
 float2 position=i.p.xy*2-cloudField.x;
 return CloudSunlight(float3(position.x,0,position.y));
}
[earlydepthstencil]
float4 PSSky(SkyOut i) : SV_TARGET {
 // The sky pass uses the existing world matrix slot for inverse view-projection.
 // Direction changes with orbit/pitch/aspect, but ignores camera translation.
 float4 farPosition=mul(float4(i.uv*float2(2,-2)+float2(-1,1),1,1),world);
 float3 ray=normalize(farPosition.xyz/farPosition.w-eyeAndHud.xyz);
 float3 light=SunDirection();
 float3 radiance=SkyRadiance(ray);
 float angle=length(ray-light),width=max(fwidth(angle),.0001);
 float disc=1-smoothstep(max(0,sun.w-width),sun.w+width,angle);
 // A small optical aureole surrounds the real angular disc. Both are attenuated
 // by cloud transmittance and rendered behind scene depth, so neither leaks through roofs.
 float glow=1.8*exp(-angle*angle/.00065)+.24*exp(-angle*angle/.0064);
 float3 solar=SunTransmission()*(disc*180+glow);
 float3 deck=CloudPoint(ray,0);
 float footprint=max(length(ddx(deck.xz)),length(ddy(deck.xz)))*1.32;
 // Static sub-step dither breaks slice contours without frame-varying noise.
 float sampleOffset=.15+.70*Hash(floor(i.p.xy));
 float4 clouds=CloudRadiance(ray,footprint,sampleOffset);
 radiance=clouds.rgb+(radiance+solar)*clouds.a;
 // Sparse high-altitude ice streaks, softened by the same pixel footprint.
 float2 high=ray.xz/(max(ray.y,0)+.35)*float2(3.5,13)+CloudDrift()*.4;
 float highFootprint=max(length(ddx(high)),length(ddy(high)));
 float veil=smoothstep(.64,.84,CloudOctave(high,1,0,highFootprint)*.7+
   CloudOctave(high,2.1,7.3,highFootprint)*.3)*smoothstep(.02,.18,ray.y)*.055;
 radiance=lerp(radiance,SkyRadiance(float3(0,1,0))*.6+Daylight()*.45,veil*clouds.a);
 [branch] if(color.x>0) {
   // World-anchored stars disappear in cloud or haze. Draw the moon on
   // the existing light axis to preserve the shadow direction.
   float up=saturate(ray.y);
   float3 dusk=lerp(float3(.029,.049,.103),float3(.002,.005,.022),sqrt(up));
   float2 st=ray.xz/(1.12+ray.y)*154;
   float seed=Hash(floor(st));
   float star=smoothstep(.989,1,seed)*(1-smoothstep(.04,.165,length(frac(st)-.5)));
   float lunar=1-smoothstep(.021,.021+width,angle);
   dusk+=float3(.59,.76,1.0)*(2.8*lunar+.25*exp(-angle*angle*135)+star*smoothstep(.04,.34,up));
   float3 cloudNight=clouds.rgb*float3(.025,.053,.115)+.012*(1-clouds.a);
   radiance=lerp(radiance,cloudNight+dusk*clouds.a,color.x);
 }
 return float4(DisplayDaylight(radiance),1);
}
)"
#include "engine/SpellGlowShader.inc"
#include "engine/PressureShader.inc"
;
#undef RPG_SHADER_TEXT
#undef RPG_SHADER_TEXT_INNER
