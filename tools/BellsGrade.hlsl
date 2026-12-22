// Offline 2.30:1 scope lens, title metalwork and bronze prologue.
// All time uniforms are deterministic film seconds. No history from the game.
Texture2D<float4> source : register(t0);
Texture2D<float4> lettering : register(t1);
Texture2D<float4> chart : register(t2);
SamplerState filtered : register(s0);
cbuffer Cut:register(b0) {
 float time,elapsed,u,mode;
 float duration,night,ash,flash;
 float shot,rain,pad0,pad1;
};
static const float pi=3.14159265;
static const float2 px=float2(1./1920,1./1080);
static const float3 fire=float3(1,.446,.116);
static const float3 frost=float3(.19,.61,.95);
float4 FullScreen(uint id:SV_VertexID):SV_POSITION {
 return float4(id==1?3:-1,id==2?-3:1,0,1);
}
float hash(float2 p){
 float3 q=frac(p.xyx*float3(.1031,.1030,.0973));
 q+=dot(q,q.yzx+33.33);
 return frac((q.x+q.y)*q.z);
}
float n2(float2 p) {
 float2 a=floor(p),f=frac(p);f=f*f*(3-2*f);
 return lerp(lerp(hash(a),hash(a+float2(1,0)),f.x),
   lerp(hash(a+float2(0,1)),hash(a+1),f.x),f.y);
}
float2 rot(float2 p,float a){float c=cos(a),s=sin(a);return float2(p.x*c-p.y*s,p.x*s+p.y*c);}
float mist(float2 p) {
 float n=0;
 [unroll]for(int i=0;i<5;++i){n+=n2(p)*exp2(-1.-i);p=mul(float2x2(1.64,-1.28,1.28,1.64),p)+.63;}
 return n;
}
float dust(float2 p) {
 float d=0;
 [unroll]for(int i=0;i<6;++i) {
   float k=i+1;
   float2 q=rot(p,.32+.18*sin(k))*(float2(12,8)/sqrt(k));
   q+=float2(sin(time*.23+k*6)*.65+time*.25,.47*time+k*175.37);
   float2 id=floor(q);
   float rnd=hash(id),size=.007+.042*pow(rnd,6);
   float2 f=frac(q)-.18-.64*float2(hash(id+17),hash(id-43));
   f.x+=.062*cos(time+3*rnd);
   f.y*=.5;
   d+=smoothstep(.71,.98,rnd)*saturate(.49+.68*sin(1.8*time+133*rnd))
       *(exp(-dot(f,f)/(size*size))+.17*exp(-length(f)*17));
 }
 return d;
}
float3 cloud(float2 p,float strength) {
 float w=mist(p*3+float2(11.9+time*.036,-time*.11));
 float m=mist(p*5.2+w*2.4+float2(-time*.13,-time*.067));
 float cool=saturate(.47-p.x)*(.16+1.64*m*m);
 float warm=saturate(.4+p.x)*(.17+1.52*w*m);
 return float3(.006,.014,.027)+strength*(float3(.112,.253,.32)*cool+float3(.43,.125,.034)*warm)*
      (.32+.68*smoothstep(.16,.61,w));
}
float shell(float y) {
 float a=saturate((y+.82)/1.58);
 return .49+.41*pow(1-a,3.4)-.063*a-.11*smoothstep(.62,.79,y);
}
float torus(float r,float y,float radius,float h,float thick) {return length(float2(r-radius,y-h))-thick;}
float bellDistance(float3 p) {
 float r=length(p.xz),y=p.y;
 float d=max(abs(r-shell(y))-.044,abs(y+.025)-.787)*.62;
 d=min(d,torus(r,y,.905,-.801,.069));
 d=min(d,torus(r,y,.793,-.60,.033));
 d=min(d,torus(r,y,.696,-.388,.019));
 d=min(d,torus(r,y,.507,.294,.027));
 d=min(d,torus(r,y,.503,.489,.036));
 d=min(d,max(r-.35,abs(y-.755)-.051));
 d=min(d,length(float2(length(p.xy-float2(0,.923))-.171,p.z))-.054);
 d=min(d,length(float2(length(p.zy-float2(0,1.26))-.217,p.x))-.042);
 d=min(d,max(r-.039,abs(y+.062)-.877));
 d=min(d,length(p+float3(0,.977,0))-.127);
 return d;
}
float3 bellNormal(float3 p) {
 const float2 e=float2(.001,0);
 return normalize(float3(bellDistance(p+e.xyy)-bellDistance(p-e.xyy),bellDistance(p+e.yxy)-bellDistance(p-e.yxy),
   bellDistance(p+e.yyx)-bellDistance(p-e.yyx)));
}
float bronzeBand(float2 uv) {
 float row=frac(uv.x*5.73);
 float f=abs(row-.5)*2;
 return abs(f+abs(uv.y+.489)*9.7-.84);
}
float3 bronze(float2 p) {
 bool cold=shot==20;
 float ringTime=abs(time-1)<abs(time-2.5)?time-1:time-2.5;
 if(time>3.62)ringTime=time-4.68;
 float attack=exp(-max(ringTime,0)*3)*step(0,ringTime);
 float a=.22*sin(time*3.67)*exp(-time*.16)+.051*sin(19*time)*attack;
 float3 eye=shot==0?lerp(float3(-.96,-.91,-1.22),float3(.22,-.62,-1.58),u):
   cold?float3(.87-.38*u,-1.49,-2.44-u*.6):float3(.1+1.23*u,-.81,-2.57-u*.89);
 float3 look=shot==0?float3(.47-.36*u,-.41,-.12):float3(.05,-.055,0);
 eye.xy=rot(eye.xy,a);look.xy=rot(look.xy,a);
 float3 front=normalize(look-eye),right=normalize(cross(float3(0,1,0),front)),up=cross(front,right);
 float3 dir=normalize(front*1.08+right*p.x-up*p.y);
 float travel=.015;
 [loop]for(int i=0;i<92;++i) {
   float h=bellDistance(eye+travel*dir);
   if(h<.00078 || travel>6)break;
   travel+=h*.88;
 }
 float3 sky=cloud(p,2.1);
 sky+=float3(.85,.29,.076)*exp(-length((p-float2(.43,.09))*float2(3,4)))*(.68+attack);
 if(travel<6) {
   float3 hit=eye+travel*dir;
   float3 n=bellNormal(hit);
   float2 uv=float2(atan2(hit.z,hit.x),hit.y);
   float grain=mist(uv*42),moss=mist(uv*6+grain*.59);
   float etch=1-smoothstep(.064,.128,bronzeBand(uv));
   float filigree=1-smoothstep(.008,.017,abs(uv.y-.388-.054*sin(32*uv.x)));
   float trim=etch+filigree+smoothstep(.954,.99,cos(uv.y*58.3+1.12))*step(.31,abs(uv.y));
   n=normalize(n+.098*float3(grain-.48,n2(uv*286)-.5,n2(uv*104)-.5));
   float3 albedo=lerp(float3(.34,.151,.042),float3(.025,.124,.13),smoothstep(.39,.74,moss));
   albedo=lerp(albedo,float3(.91,.53,.118),saturate(trim*.86));
   float3 ref=reflect(dir,n);
   float rim=pow(1-saturate(dot(-dir,n)),3.2);
   float3 left=normalize(float3(-1,.55,.13)),hot=normalize(float3(.93,-.04,-.31));
   float3 light=.13+.75*saturate(dot(n,hot))*fire+frost*.69*saturate(dot(n,left));
   float spec=pow(saturate(dot(ref,hot)),17+43*grain);
   float strip=exp(-abs(ref.x+.48)*17)*saturate(ref.y+.49);
   float3 col=albedo*light*(.42+1.19*grain)+spec*float3(1.4,.83,.36)+strip*float3(.54,.82,1.05);
   col+=rim*(.45+grain)*lerp(frost,fire,smoothstep(-.17,.11,n.x));
   col+=fire*(.073+attack*1.7)*trim;
   col*=.83+.28*n2(uv*577);
   sky=lerp(col,sky,.062);
 }
 if(cold)sky=dot(sky,float3(.27,.62,.11))*float3(.34,.76,.98);
 return sky+fire*attack*.127;
}
float fineLine(float distance,float width) {return 1-smoothstep(width,width+.0012,abs(distance));}
// An engraved navigator's rose with alternating long and short needles.
float rose(float2 p) {
 float r=length(p),a=atan2(p.y,p.x);
 float2 octant=rot(p,-round(a*4/pi)*(pi/4));
 float needle=abs(octant.y)*4.47+octant.x;
 float tip=.108+.046*cos(round(a*4/pi)*pi);
 float dark=step(needle,tip)*(.38+.55*step(0,octant.y));
 dark+=fineLine(needle-tip,.0011);
 dark+=fineLine(r-.092,.0018)+fineLine(r-.1,.0006);
 dark+=fineLine(r-.071,.0006)+fineLine(r-.126,.0013);
 dark+=fineLine(r-.119,.004+.004*pow(abs(cos(8*a)),16))*smoothstep(.79,.92,cos(96*a));
 dark+=fineLine(r-.026,.002)+1-smoothstep(.007,.011,r);
 return saturate(dark);
}
float3 parchment(float2 p) {
 // Continue one camera movement across the two cuts. The ink only moves
 // after the viewer has had a chance to read the cartouche.
 float wide=smoothstep(10.31,11.94,time);
 float follow=smoothstep(11.5,14,time);
 float2 q=rot(p,lerp(-.08,-.17,wide)+.23*follow);
 q.y*=.87;
 float scale=lerp(.687,.49,wide)-.085*follow;
 float2 uv=q*scale/(1.0-.31*q.y)+lerp(float2(.326,.444),float2(.51,.425),wide)+float2(-.043,.173)*follow;
 float2 outside=abs(uv-.5)-.5;
 float edge=max(outside.x,outside.y)+.003*mist(uv*130);
 float2 wood=uv*float2(13,200);
 float grain=mist(wood+.72*mist(wood*.39));
 float3 table=float3(.169,.077,.032)*(.49+grain)*(.38+.62*smoothstep(.0,.043,edge));
 float3 paper=chart.SampleLevel(filtered,uv,0).rgb;
 float2 margin=uv-float2(.043,.458);
 float clean=1-smoothstep(.212,.363,length(margin*float2(.99,.71)));
 paper=lerp(paper,float3(.93,.801,.595)*(.88+.21*mist(uv*21)),clean);
 float2 label=margin*float2(1.19,2.11)+float2(.5,-.071);
 float legend=lettering.SampleLevel(filtered,label,0).r*step(label.y,.32);
 float2 compass=(margin+float2(0,.036))*1.36;
 float radius=length(compass);
 float onRose=rose(compass);
 float lines=fineLine(margin.y-.123,.0009)*(1-smoothstep(.115,.16,abs(margin.x)));
 lines+=fineLine(abs(margin.x)+abs(margin.y-.123)-.006,.0013);
 float bearing=fineLine(sin(atan2(compass.y,compass.x)*12)*radius,.001);
 float mark=saturate((legend+onRose+lines)*(1-smoothstep(.56,.94,wide))+.12*bearing*(1-clean));
 paper=lerp(paper,float3(.162,.064,.023),mark*.96);
 // Extend the survey sheet out to the legend, over dark oak.
 edge=min(edge,length((uv-float2(.143,.421))*float2(.98,.62))-.365+.004*mist(uv*153));
 paper=lerp(paper,table,smoothstep(-.027,.0,edge));
 float2 path=uv-float2(.5,.5);
 float x=-path.y*.19+.009*sin(path.y*54);
 float ride=smoothstep(11.52,13.88,time)*.18;
 float2 end=float2(-ride*.19+.009*sin(ride*54),ride);
 float ink=abs(path.x-x);
 float trace=step(0,path.y)*step(path.y,ride)*step(.26,frac(55*path.y));
 float circle=abs(length(path-end)-.021-.002*sin(time*4));
 float3 col=paper*float3(1.26,1.08,.85)*(.82+.26*n2(uv*1450));
 col*=.88+.19*mist(uv*43)+.045*sin(9*time+uv.x*11);
 col*=1-.85*trace*(1-smoothstep(.002,.003,ink));
 col+=fire*(exp(-length(path-end)*74)*2.1+exp(-circle*1160)+trace*exp(-ink*141));
 col*=.84+.18*smoothstep(-.65,.4,p.x);
 col*=.39+.61*smoothstep(.001,.002,abs(length(path)-.009));
 col=lerp(col,float3(.28,.074,.018),.89*trace*(1-smoothstep(.001,.003,ink)));
 return col+fire*.028;
}

float textMask(float2 uv){return lettering.SampleLevel(filtered,uv,0).g;}
float3 title(float2 p) {
 float2 b=p*(1.035-.065*u);
 float2 uv=b*float2(.5625,1)+.5;
 float r=length(b),a=atan2(b.y,b.x);
 float3 bg=cloud(p,.93);
 float crack=mist(67*b);
 float arc=0;
 [unroll] for(int j=0;j<4;++j) {
   float rad=.31+j*.009;
   arc+=fineLine(r-rad,j==2?.00135:.0005)*(.42+.37*cos(4*a+u));
 }
 arc+=fineLine(r-.292,.006+.009*pow(abs(cos(8*a)),26))*smoothstep(.87,.98,cos(120*a+time*.13));
 arc+=fineLine(r-.275,.00074);
 float spike=pow(abs(cos(8*a)),31)*.087;
 arc+=fineLine(r-.259+spike,.0012);
 arc+=fineLine(r-.249+spike,.0004)*.6;
 float jewel=abs(b.x)+abs(b.y+.231)*.56;
 arc+=fineLine(jewel-.024,.0018)+fineLine(jewel-.031,.0008);
 arc*=smoothstep(.115,.206,abs(b.y))*(.39+crack);
 float lineY=abs(b.y-.108);
 float ruler=fineLine(lineY,.0007)*smoothstep(.29,.42,abs(b.x))*(1-smoothstep(.51,.63,abs(b.x)));
 ruler+=fineLine(abs(abs(b.x)-.411)+lineY-.008,.0015);
 bg+=float3(.49,.255,.089)*(arc*.62+ruler*1.51);
 float light=-1.18+2.5*smoothstep(.01,.86,u);
 float h=textMask(uv);
 float slope=0,halo=0;
 [unroll]for(int i=1;i<=5;++i) {
   float2 k=float2(.47,1)*i*px;
   slope+=(textMask(uv+k)-textMask(uv-k))*.20;
   halo+=textMask(uv+k*4)+textMask(uv-k*4);
 }
 float shine=exp(-abs(b.x-light+.41*b.y)*5.5);
 float y=uv.y<.545?(uv.y-.454)*10:(uv.y-.61)*22;
 float3 brass=lerp(float3(.44,.209,.075),float3(1,.915,.647),saturate(.53+.36*cos(y*5.19+1.56)+.25*crack));
 brass+=float3(.44,.39,.31)*slope+float3(.55,.55,.49)*shine;
 brass*=.74+.35*crack+.12*n2(b*740);
 float3 result=lerp(bg,brass,h)+fire*halo*(.009+.027*shine);
 result+=fire*.68*exp(-abs(b.y-.028)*41)*exp(-abs(b.x-light)*5.7);
 return lerp(bg*.52,result,smoothstep(0,.167,u));
}
float3 field(float2 uv,float2 p) {
 float2 v=uv;
 float shake=flash*.004;
 v+=shake*float2(sin(109*time),cos(76*time));
 float3 base=source.SampleLevel(filtered,v,0).rgb;
 float3 soft=0,glow=0;
 float nearEdge=smoothstep(.34,.94,length(p));
 float blur=(.33+nearEdge*4.86);
 [unroll]for(int i=0;i<14;++i) {
   float2 spiral=float2(cos(i*2.4),sin(i*2.4))*sqrt((i+1)/14.)*px;
   soft+=source.SampleLevel(filtered,v+spiral*blur,0).rgb;
   float3 c=source.SampleLevel(filtered,v+spiral*26,0).rgb;
   glow+=c*smoothstep(.55,1,dot(c,float3(.3,.52,.18)));
 }
 base=lerp(base,soft/14,nearEdge*.72);
 float l=dot(base,float3(.273,.64,.087));
 float3 c=lerp(l.xxx,base,.88);
 c=pow(max(c,0),float3(1.056,1.013,.983))*(1.11+night*.21);
 c+=float3(.004,.022,.041)*(1-smoothstep(.08,.37,l));
 c+=float3(.103,.036,-.032)*smoothstep(.37,.92,l);
 c+=glow*.019;
 c+=.028*cloud(p,.86);
 // Compress high whites without crushing dark armour and wood.
 c*=.82+.24*smoothstep(.04,.49,l);
 float3 shoulder=max(c-.65,0);
 c=min(c,.65)+shoulder/(1+shoulder*1.9);
 float farLight=smoothstep(.49,.91,l)*(1-smoothstep(-.24,.11,p.y));
 c*=1-float3(.35,.26,.18)*farLight*night;
 float haze=smoothstep(.18,.91,length(p*float2(1,1.5)))*.12;
 float3 fog=lerp(float3(.11,.21,.28),float3(.46,.32,.16),u);
 if(shot>=20)fog=float3(.045,.21,.346);
 return lerp(c,fog,haze);
}
float4 Grade(float4 pixel:SV_POSITION):SV_TARGET {
 float2 uv=pixel.xy*px;
 float2 p=(uv-.5)*float2(1.777778,1.);
 float3 col=0;
 [branch]if(mode==1)col=source.SampleLevel(filtered,uv,0).rgb;
 else {
   [branch]if(mode==2)col=bronze(p);
   else if(mode==3)col=parchment(p);
   else if(mode==4)col=title(p);
   else col=field(uv,p);
   float sparks=dust(p)*ash;
   col+=sparks*(shot==20 || shot==21?frost:fire)*1.14;
   col*=1-.43*smoothstep(.36,1.05,length(p*float2(.95,1.68)));
   col+=float3(.84,.79,.69)*flash*.81;
   col+=(hash(pixel.xy+frac(time)*71)-.5)*.026;
   // Let the aperture open to the full 16:9 interface without cutting
   // through any buttons. Hold scope for the narrative and closing card.
   float scope=1;
   if(shot==7)scope=smoothstep(0,.41,duration-elapsed);
   if(shot==11)scope=smoothstep(0,.41,elapsed);
   col*=smoothstep(.106*scope,.106*scope+.002,min(uv.y,1-uv.y));
 }
 float fade=smoothstep(.04,.87,time)*(1-smoothstep(64.91,65.97,time));
 if(shot==19)fade*=1-smoothstep(44.1,44.46,time);
 if(shot==20)fade*=smoothstep(44.6,46.36,time);
 if(shot==26)fade*=1-smoothstep(59.56,60,time);
 if(shot==27)fade*=smoothstep(59.98,60.55,time);
 return float4(saturate(col)*fade,1);
}
