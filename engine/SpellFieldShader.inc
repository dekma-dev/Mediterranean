R"(
struct SpellFieldData {float4 clock;float4 tint;float4 shape;float4 details;float4 cover0;float4 cover1;float4 cover2;float4 cover3;};
cbuffer SpellFields : register(b7) {SpellFieldData spellFields[12];};
float FieldLine(float distance,float width) {
 float aa=max(.0015,fwidth(distance));return 1-smoothstep(width,width+aa*1.5,abs(distance));
}
// Stable cells fracture along their shared edges; the reveal and cold veins
// move through them. No atlas image rotates beneath the player's feet.
float FieldFracture(float2 p) {
 float2 cell=floor(p),f=frac(p);float nearest=9,second=9;
 [unroll]for(int y=-1;y<=1;y++)[unroll]for(int x=-1;x<=1;x++){
  float2 q=float2(x,y),h=float2(Hash(cell+q),Hash(cell+q+19.71));
  float d=length(q+.2+h*.6-f);
  if(d<nearest){second=nearest;nearest=d;}else second=min(second,d);
 }
 return FieldLine(second-nearest,.022);
}
// Segment versus an obstacle footprint, both relative to the attack origin.
// Return a continuous mask at the near face, including nearly parallel rays.
float CoverMask(float2 ray,float4 box) {
 if(box.z<=box.x)return 1;
 float2 den=lerp(-1.0,1.0,step(0.0,ray))*max(abs(ray),.00001);
 float2 u=box.xy/den,v=box.zw/den;
 float2 lo=min(u,v),hi=max(u,v);
 float enter=max(0.0,max(lo.x,lo.y)),leave=min(hi.x,hi.y);
 return leave<enter?1:saturate((enter-1)*length(ray)*24+.5);
}
float4 AttackFieldRadiance(EffectOut i,SpellFieldData f) {
 float2 p=i.uv.xy*f.clock.z;
 float travel=f.details.z,along=dot(p,f.shape.xy);
 p-=f.shape.xy*travel;
 float radius=length(p),forward=along-travel,side=dot(p,float2(f.shape.y,-f.shape.x));
 float angle=abs(atan2(side,forward)),halfAngle=f.details.x;
 float cone=max(radius-f.clock.y,radius*sin(clamp(angle-halfAngle,-1.5707963,1.5707963)));
 if(halfAngle>3.1415)cone=radius-f.clock.y;
 float ring=f.shape.w>0?max(f.shape.z-radius,radius-f.shape.w):10000;
 float sd=min(cone,ring),aa=max(.008,fwidth(sd));
 float inside=1-smoothstep(-aa,aa,sd);
 float rim=1-smoothstep(.012,.012+aa*.65,abs(sd));
 float lip=1-smoothstep(.052,.052+aa*.65,abs(sd));
 // Stable engraved hatching inside the real danger shape. Only the softer
 // timing wave travels; the damage boundary is visible from the first frame.
 float hatch=FieldLine(sin((p.x+p.y)*8),.12)*inside;
 float phase=f.clock.x,front=lerp(.05,max(f.clock.y,f.shape.w),phase);
 float wave=exp2(-25*(radius-front)*(radius-front))*inside;
 float urgency=smoothstep(.55,1,phase),threat=f.details.y;
 float alpha=max(inside*(.10+hatch*.055+wave*.13+urgency*.035),lip*.26);
 alpha=max(alpha,rim*(.62+.20*threat));
 float3 ink=float3(.16,.055,.028),light=f.tint.rgb;
 float3 color=lerp(ink,light,saturate(rim+wave*.68+hatch*.24));
 color=lerp(color,float3(1,.87,.64)*light,rim*urgency*.32);
 // Keep a solid outer edge on the actual contact area. A separate,
 // feathered track shows where the hooves travel before contact.
 if(f.details.w>2.5) {
  // Paired violet fletching narrows toward the fixed firing line.
  float shaft=FieldLine(side,.025)*inside;
  float chevrons=FieldLine(sin(3.6*forward+abs(side)*5.5-phase*6.283),.12)*inside;
  float pulse=saturate(shaft*.85+chevrons*.77+wave*.48);
  alpha=max(alpha,pulse*(.59+urgency*.32));
  color=lerp(color,lerp(light,float3(1,.86,1),shaft),pulse);
 } else if(f.details.w>.5) {
  float bite=1-step(1.5,f.details.w);
  float edge=abs(side),sweep=saturate((phase-.63)*2.7);
  float narrow=FieldLine(edge-(.035+.26*(1-sweep)+.11*forward),.019);
  float prong=FieldLine(edge-(.07+.16*forward),.024);
  float sweepMark=lerp(prong,narrow,bite)*inside*smoothstep(0,.45,forward);
  float teeth=FieldLine(abs(sd)-.105,.014)*inside;
  float carving=max(sweepMark,teeth*.65);
  color=lerp(color,light*1.3,carving);
  alpha=max(alpha,.58*carving);
  if(travel>.001) {
   float lane=smoothstep(0,.11,along)*(1-smoothstep(-.09,0,forward));
   // Split hoof marks move along the approach. Narrow broken edges
   // distinguish the travel track from the filled tusk sector.
   float rails=FieldLine(edge-.36,.011)*(.39+.25*sin(along*18));
   float stepClock=(along-phase*1.7)/.61+step(0,side)*.50;
   float toe=(frac(stepClock)-.5)*.61;
   float split=abs(edge-.155-toe*.13);
   float hoof=length(float2((split-.033+toe*.055)/.025,toe/.094));
   float stamp=1-smoothstep(.70,1.18,hoof);
   float fibre=FieldLine(edge-.26+.12*abs(toe),.010)*(1-smoothstep(.12,.30,abs(toe)));
   float track=max(rails,max(fibre*.51,stamp*.93))*lane;
   color=lerp(color,light*1.26,track);
   alpha=max(alpha,track);
  }
  // The final wave warns of an imminent strike only on a threatening field.
  color=lerp(color,float3(1,.21,.055),threat*urgency*wave*.82);
  alpha=max(alpha,inside*(.13+wave*.2+.11*threat));
 }
 // Centre both strokes on the physical edge. The ink cuts through a flash
 // while the coloured core stays legible against dark soil and shadow.
 float pixel=min(aa,.08);
 float stroke=1-smoothstep(1.85*pixel,3*pixel,abs(sd));
 float core=1-smoothstep(.62*pixel,1.32*pixel,abs(sd));
 float3 edgeLight=lerp(light,float3(1,.95,.78),.27+.33*threat+.15*urgency);
 color=lerp(color,lerp(float3(.065,.018,.035),edgeLight,core),stroke);
 alpha=max(alpha,stroke*(.87+.13*threat));
 if(f.cover0.z>f.cover0.x) {
  alpha*=CoverMask(p,f.cover0)*CoverMask(p,f.cover1)*CoverMask(p,f.cover2)*CoverMask(p,f.cover3);
 }
 float z=effectSceneDepth.Load(int3((int2)i.p.xy,0));
 float depth=28/max(.0001,280-z*279.9);
 return float4(color,alpha*i.fog*saturate((depth-i.viewDepth)/.02));
}
float4 FieldRadiance(EffectOut i) {
 SpellFieldData f=spellFields[min(11u,(uint)round(i.uv.z)-64u)];
 float4 result=0;
 [branch] if(f.clock.w>3.5){result=AttackFieldRadiance(i,f);}else{
 float2 p=i.uv.xy;float radius=length(p),angle=atan2(p.y,p.x),age=f.clock.x,seed=f.clock.y*.013;
 float edge=1-smoothstep(.91,1,radius),birth=smoothstep(0,.22,age);
 float reveal=1-smoothstep(saturate(age*2.8)-.12,saturate(age*2.8)+.03,radius);
 float strength=0;float3 color=0;
 float noise=Noise(p*5+seed),mist=Noise(p*4+float2(age*.12,-age*.16));
 if(f.clock.w<.5){
  float veins=FieldFracture(p*4.2+seed);
  float arms=pow(saturate(.5+.5*cos(angle*6+sin(radius*18)*.18)),12);
  float branches=FieldLine(sin(angle*18+radius*24),.045)*arms;
  float pulse=pow(saturate(.5+.5*sin(radius*21-age*3.8+noise*3)),6);
  strength=(veins*(.26+.42*pulse)+arms*.12+branches*.30+mist*.07)*reveal;
  color=lerp(float3(.10,.34,.62),float3(.54,.86,1),saturate(veins*.65+pulse*.28));
 }else if(f.clock.w<1.5){
  float cracks=FieldFracture(p*3.8+seed),cooling=exp(-age*.50);
  float hot=saturate(mist*1.4-.30),flow=Noise(p*9+float2(age*.25,seed));
  strength=(cracks*(.32+.58*flow)+hot*.13)*cooling*reveal;
  color=lerp(float3(.75,.035,.006),float3(1,.58,.075),hot);
 }else if(f.clock.w<2.5){
  // Original interlaced, eight-lobed tracery. Opposed rings carry a light
  // chase while the central/open negative spaces preserve terrain contrast.
  float petal=.51+.22*cos(angle*8);
  float lace=FieldLine(radius-petal,.010)+FieldLine(radius-(.52-.18*cos(angle*8)),.007)*.65;
  float rings=FieldLine(radius-.86,.008)+FieldLine(radius-.79,.004)*.65+FieldLine(radius-.25,.006);
  float ray=pow(saturate(.5+.5*cos(angle*16)),26)*smoothstep(.66,.71,radius)*(1-smoothstep(.75,.79,radius));
  float chase=pow(saturate(.5+.5*cos(angle*2-age*1.6)),6);
  // Suppress the angular derivative singularity at the empty centre.
  lace*=smoothstep(.14,.23,radius);
  strength=(lace*.55+rings*(.38+.32*chase)+ray*.72+mist*.035)*reveal;
  color=lerp(float3(.85,.40,.07),float3(1,.93,.64),saturate(lace*.6+chase*.5));
 }else{
  float spiral=FieldLine(sin(angle*3-radius*12+age*.8),.05);
  float rings=FieldLine(radius-.72,.008)+FieldLine(radius-.87,.005);
  strength=(spiral*.38*smoothstep(.10,.22,radius)+rings*.40)*reveal;
  color=float3(.49,.31,1);
 }
 float z=effectSceneDepth.Load(int3((int2)i.p.xy,0)),farPlane=eyeAndHud.w<0?20:280;
 float depth=(.1*farPlane)/max(.0001,farPlane-z*(farPlane-.1));
 float soft=saturate((depth-i.viewDepth)/.025);
 result=float4(color*f.tint.rgb,saturate(strength)*edge*birth*f.tint.a*i.fog*soft);
 }
 return result;
}
)"
