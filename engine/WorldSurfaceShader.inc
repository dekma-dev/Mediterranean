R"(
// Surface normals store slopes in metres. Project the sampled slopes through
// the very same coordinates as their pigments, including changes in direction.
float2 FieldSlope(float3 encoded,float2 metres) {
 float3 n=encoded*2-1;
 float2 g=-n.xy/max(.3,n.z);
 return float2(dot(g,ddx(metres)),dot(g,ddy(metres)));
}

void Slate(VOut i,out float3 albedo,out float roughness,out float2 slope) {
 // Mesh slates already overlap. Unfold both roof pitches about the ridge
 // along Z, so that the stone beds continue uninterrupted down each pitch.
 float2 metres=float2(i.tp.z,(i.tp.y-abs(i.tp.x))*.707107);
 float seed=i.creator.y;
 float repaired=i.creator.z;
 float2 uv=metres/1.18+float2(seed,.6*seed)+float2(.456,.31)*repaired;
 float4 c=surfaceColorSmall.Sample(surfaceSampler,float3(uv,0));
 float3 n=surfaceNormalSmall.Sample(surfaceSampler,float3(uv,0)).xyz;
 float mineral=Noise(metres*.89+seed*13);
 float runoff=Noise(metres*float2(6,.84)+.1*mineral);
 float damp=smoothstep(.38,.82,.47*runoff+.53*mineral);
 // Grey slate with copper-green and iron-stained batches from the mesh.
 float pigment=saturate((i.tint.g-.35)*5.8);
 float3 stone=lerp(c.rgb,dot(c.rgb,float3(.23,.68,.09)).xxx,.43);
 stone*=lerp(float3(.904,.909,.931),float3(.838,.96,.95),pigment);
 float lichen=smoothstep(.015,.09,c.g-c.b)*smoothstep(.36,.57,c.g);
 float3 patina=lerp(float3(.279,.304,.204),float3(.52,.53,.415),runoff);
 float overlap=.69+.31*smoothstep(.04,.65,i.tn.y);
 albedo=lerp(stone*(.89+.19*mineral)*(1-.23*damp),patina,lichen*.76);
 albedo*=overlap*(1-.16*repaired);
 roughness=clamp(c.a-.105*damp+.15*lichen,.49,.96);
 slope=FieldSlope(n,metres)*1.18;
}

// Markings are sampled on both the short hide and the groom guides in
// the same rest frame. They follow the muzzle when the head turns.
float3 PackMark(float3 p,bool wolf) {
 float noise=Noise(p.zy*17+p.x*float2(-7,11))-.5;
 float h=p.y+.058*noise;
 float cheek=abs(p.x)+noise*.021;
 float3 mark=1;
 if(wolf) {
   float saddle=smoothstep(.62,1.03,h)*(1-smoothstep(.46,.74,p.z));
   float blaze=1-smoothstep(.019,.06,cheek);
   float mask=smoothstep(.51,.71,p.z)*(1-smoothstep(.8,.96,p.z))*
              smoothstep(.907,1.036,h)*(1-smoothstep(1.06,1.18,h));
   // Silver guard hairs on the old wolf's ruff surround a narrower
   // charcoal saddle. The dark band carries through the orbit to the ear.
   float ruff=smoothstep(.04,.32,p.z)*(1-smoothstep(.43,.653,p.z));
   float neck=smoothstep(.64,.88,h)*(1-smoothstep(1.02,1.16,h));
   float shoulder=neck*ruff*smoothstep(.073,.174,cheek);
   mark=lerp(float3(1.047,1.08,1.122),float3(.49,.588,.716),saddle)*
          (1-.15*mask*(1-blaze)+.064*blaze*smoothstep(.75,.93,p.z));
   mark+=float3(.39,.394,.385)*shoulder;
 } else {
   float brow=smoothstep(.72,.94,p.z)*(1-smoothstep(1.04,1.19,p.z));
   float jaw=brow*smoothstep(.13,.19,cheek)*(1-smoothstep(.83,1.01,h));
   float ridge=smoothstep(.91,1.28,h);
   mark=lerp(float3(.69,.735,.79),float3(.52,.594,.645),ridge)+jaw*float3(.63,.65,.68);
 }
 return mark;
}
// Both the close fibres and the backing hide sample the same field.
// Avoid shading two different coats when a lock lifts away from the body.
float3 AnimalDye(float3 p,float3 dye,bool wolf,bool elder) {
 float coarse=Noise(float2(p.z+.41*p.x,p.y-.24*p.x)*5.1)-.5;
 float grain=Noise(float2(p.z-p.x*.63,p.y+p.x*.32)*19.8)-.5;
 float h=p.y+.035*grain+.084*coarse;
 float flank=abs(p.x);
 float wisp=Noise(float2(p.z*.78+p.y*.23,p.y-.46*p.z+.18*flank)*float2(26,92))-.5;
 if(wolf) {
   float saddle=smoothstep(.61,1.08,h)*(1-smoothstep(.48,.9,p.z));
   float bib=(1-smoothstep(.56,.865,h))*smoothstep(.14,.57,p.z);
   float face=smoothstep(.46,.89,p.z);
   float brow=length(float2((p.z-.704)/.129,(p.y+.015*grain-1.031+.119*(p.z-.7))/.051));
   float stripe=(1-smoothstep(.28,1.14,brow))*smoothstep(.05,.094,abs(p.x));
   float lip=smoothstep(.82,.955,p.z)*smoothstep(.865,.956,h);
   float paw=1-smoothstep(.041,.203,h);
   dye*=lerp(float3(1.10,1.112,1.14),float3(.77,.851,.952),saddle);
   float throat=smoothstep(.39,.65,p.z)*(1-smoothstep(.53,.72,h));
   float cap=smoothstep(.89,1.04,h)*(1-smoothstep(.58,.89,p.z));
   float temple=smoothstep(.11,.16,abs(p.x))*smoothstep(1.00,1.16,h);
   // Buff guard hair under the cheek and a pale supraorbital arc. Break the
   // dark saddle up along the shoulder and carry it down the outer tail.
   float cheek=smoothstep(.092,.15,abs(p.x))*smoothstep(.44,.63,p.z)*(1-smoothstep(.726,.86,p.z));
   float ruff=cheek*(1-smoothstep(.034,.126,abs(h-.948-.16*(p.z-.66))));
   float eyebrow=1-smoothstep(.015,.049,abs(h-1.08+.16*(p.z-.7)));
   float cape=smoothstep(.68,.96,h+.168*coarse+.11*grain-.16*abs(p.z-.13))*(1-smoothstep(.23,.563,p.z));
   dye*=1+.181*ruff+.21*eyebrow*cheek-.184*cape;
   dye*=1+.114*bib-.139*stripe-.18*lip-.14*paw-.108*throat-.087*cap;
   dye*=lerp(float3(1,1,1),float3(1.05,.86,.78),temple);
   dye*=lerp(float3(1,1,1),float3(.84,.866,.90),face);
   // Tawny shoulders, pale lower jaw, and a dark commissure. Sample
   // both sides independently so the mask never mirrors strand for strand.
   float mantleBand=smoothstep(.44,.71,h)*(1-smoothstep(.79,.986,h+.042*wisp));
   float tawny=mantleBand*(1-smoothstep(.25,.575,p.z))*smoothstep(.06,.186,flank);
   float throatEdge=p.y+.024*grain+.009*wisp;
   float jaw=smoothstep(.44,.70,p.z)*(1-smoothstep(.852,.963,throatEdge+.08*(p.z-.72)));
   float bridge=smoothstep(.704,.895,p.z)*(1-smoothstep(.041,.126,flank));
   float socket=length(float2((p.z-.711)/.16,(p.y-1.043+.24*(p.z-.711))/.054));
   float liner=(1-smoothstep(.22,1.05,socket+.116*wisp))*smoothstep(.049,.115,flank);
   float crest=exp(-abs(p.y-1.098+.20*(p.z-.698)+.015*grain)*34)*smoothstep(.50,.708,p.z);
   dye*=1+.21*jaw+.104*crest-.18*liner;
   dye*=lerp(float3(1,1,1),float3(1.15,1.054,.923),tawny*(elder?.42:1));
   dye*=lerp(float3(1,1,1),float3(.78,.80,.79),bridge*smoothstep(.903,.987,p.y));
   // A broken stripe leads back from the corner of the eye. Split the
   // ivory cheeks from the ochre ruff and the warmer backs of the ears.
   // A band of shorter sable hair links the central forehead to
   // the bridge. Let the warm undercoat show at the temples.
   float forehead=smoothstep(.939,1.107,h+.054*wisp)*smoothstep(.39,.66,p.z);
   float centre=1-smoothstep(.016,.156,flank+.021*wisp);
   float browFade=smoothstep(.859,1.02,h+.09*grain)*smoothstep(.59,.715,p.z);
   float arch=forehead*(.41+.59*centre)+.31*centre*browFade;
   float3 sable=lerp(float3(.35,.279,.208),float3(.229,.218,.206),elder?1:0);
   dye=lerp(dye,sable*(1+.23*wisp+.23*coarse),saturate(.72*arch));
   float orbit=(1-smoothstep(.49,1.5,socket+.22*wisp))*smoothstep(.08,.167,flank);
   dye+=orbit*float3(.046,.033,.016)*(1+.4*grain);
   float tear=abs(p.y-1.026-.47*(p.z-.703)+.013*wisp+.022*grain);
   float track=(1-smoothstep(.009,.050,tear))*cheek;
   float bibEdge=abs(h-.88+.20*(p.z-.38)+.055*grain);
   float coarseEdge=smoothstep(.047,.16,flank)*(1-smoothstep(.58,.74,p.z));
   float mane=coarseEdge* smoothstep(.10,.36,p.z)*(1-smoothstep(.04,.22,bibEdge));
   float ear=smoothstep(1.102,1.20,p.y)*smoothstep(.078,.138,flank);
   float shin=(1-smoothstep(.30,.537,h))*smoothstep(.01,.30,h);
   float sock=shin*smoothstep(.085,.162,flank);
   dye*=1-.34*track+.12*mane-.105*ear+.20*sock;
   dye*=lerp(float3(1,1,1),float3(1.165,.976,.863),ear+.52*mane);
   dye*=lerp(float3(1,1,1),float3(.83,.86,.93),.64*cap+.39*stripe);
   // Break up the transition from the short muzzle to the cheek ruff.
   // Longer, pale guard hairs frame a darker band behind each eye.
   float slopeLine=p.y-.986-.39*(p.z-.714)+.013*wisp+.009*grain;
   float flankMask=smoothstep(.075,.143,flank)*smoothstep(.35,.58,p.z);
   float cheekTuft=flankMask*(1-smoothstep(.012,.076,abs(slopeLine+.035)));
   float guardMask=(1-smoothstep(.015,.054,abs(slopeLine-.027)))*flankMask;
   float3 ruffTone=elder?float3(.645,.64,.61):float3(.842,.768,.626);
   dye=lerp(dye,ruffTone*(.99+.16*wisp),.36*cheekTuft);
   dye*=1-.26*guardMask;
   float saddleFlow=p.y-.986-.137*p.z+.091*coarse+.096*wisp+.15*flank;
   float hackles=smoothstep(-.032,.081,saddleFlow)*(1-smoothstep(.125,.427,p.z));
   dye*=lerp(float3(1,1,1),elder?float3(.78,.84,.887):float3(.77,.726,.703),hackles);
 } else {
   float ridge=smoothstep(.82,1.32,h);
   float mud=1-smoothstep(.054,.413,h);
   float brow=smoothstep(.72,.98,p.z)*smoothstep(.84,1.15,h);
   dye*=lerp(float3(1.21,1.27,1.37),float3(.91,.93,.97),ridge);
   float grizzle=smoothstep(.73,1.05,h)*(1-smoothstep(.33,.83,p.z));
   dye*=1+.125*brow-.244*mud-.35*smoothstep(1.08,1.26,p.z)+grizzle*(.054+.21*grain);
   float ear=smoothstep(.26,.369,abs(p.x))*smoothstep(1.01,1.17,p.y)*smoothstep(.39,.61,p.z);
   dye=lerp(dye,dot(dye,float3(.29,.53,.18)).xxx,.49*ear);
   // A grizzled cheek wedge breaks into the darker jaw shield. Keep
   // the long crest distinct from the short hair around the wet snout.
   float jawLine=h+.044*wisp+.165*(p.z-.79);
   float jaw=smoothstep(.52,.722,p.z)*(1-smoothstep(.93,1.18,p.z));
   float whisker=jaw*smoothstep(.575,.686,jawLine)*(1-smoothstep(.726,.928,jawLine));
   float collar=smoothstep(.05,.263,p.z)*(1-smoothstep(.36,.52,p.z))*smoothstep(.77,1.21,h);
   float pads=1-smoothstep(.126,.316,h);
   dye*=lerp(float3(1,1,1),float3(1.294,1.324,1.351),whisker);
   dye*=1-.29*collar-.18*pads+.21*ridge+.147*wisp;
   // Coarse winter guard hairs grow pale at the temples. A dark line of
   // short bristles runs from the eye towards the moist root of the snout.
   float temple=jaw*smoothstep(.125,.228,flank)*smoothstep(.75,1.04,h);
   float cheekLine=abs(h-.915+.33*(p.z-.84)+.032*grain);
   float band=(1-smoothstep(.014,.086,cheekLine))*smoothstep(.67,.93,p.z);
   float hackle=smoothstep(1.017,1.385,h+.15*wisp)*(1-smoothstep(.019,.246,flank));
   dye*=1+.24*temple-.35*band-.23*hackle;
   dye=lerp(dye,dot(dye,float3(.33,.51,.16)).xxx,.39*temple+.22*ridge);
   // Coarse ruff behind the cheek, broken with the nap instead of
   // projecting a smooth band across the entire side of the face.
   float socket=length(float2(p.z-.94,p.y-.931+.31*(p.z-.94)));
   float browRim=(1-smoothstep(.012,.047,abs(socket-.063+.023*wisp)))*
                  smoothstep(.8,.94,p.y)*smoothstep(.16,.187,flank);
   float nape=exp(-abs(p.z-.305-.41*(p.y-.831)+.144*coarse+.102*wisp)*6.5);
   float heel=smoothstep(.072,.323,p.y);
   dye*=1+.49*browRim;
   dye=lerp(dye,elder?float3(.29,.272,.236):float3(.455,.403,.318),
            .37*nape*smoothstep(.56,.98,h));
   dye*=lerp(float3(.824,.719,.648),float3(1,1,1),heel);
 }
 if(elder)dye*=PackMark(p,wolf);
 return dye*(1+.168*coarse+.095*grain);
}

)" R"(
// Two scales of short hair, integrated to their average when unresolved.
// A soft bend sweeps a group of neighbours without breaking their tips.
float Nap(float2 uv,float frequency) {
 float bend=.0036*(Noise(uv*float2(37,18))-.5);
 float2 q=float2(uv.x+bend,uv.y*.135)*frequency;
 float px=fwidth(q.x);
 float a=(Noise(q)-.5)*(1-smoothstep(.38,1.32,px));
 float b=(Noise(q*float2(2.43,1.64)+41.3)-.5)*(1-smoothstep(.154,.60,px));
 return a+.75*b;
}
void Pelt(VOut i,float3 weights,inout float3 albedo,inout float roughness,inout float2 slope) {
 bool wolf=i.creator.z==1,boar=i.creator.z==2,mantle=i.creator.z==5;
 float3 p=i.tp;
 if((wolf || boar || mantle) && i.hair.z>0) {
   // A strip tapers in geometry. Lay its fibres root to tip, split the
   // outline into a few wisps up close and converge to solid coverage
   // when the tuft is narrower than two pixels.
   float u=i.hair.x,t=i.hair.y,seed=i.hair.z;
   float width=1-smoothstep(.084,.54,fwidth(u));
   float filament=u*(mantle?4.5:5.45)+.17*sin(t*6+seed*17)+seed*83;
   float reach=.72+.28*frac(floor(filament)*.618+seed*71);
   float edge=smoothstep(0,.108,min(u,1-u));
   float coverage=smoothstep(-.11,.095,reach-t)*edge;
   float2 uv=float2(u*.067+.004*sin(t*5+seed*14),.284*t)+float2(seed,frac(seed*12.73));
   float4 lock=surfaceColorSmall.Sample(surfaceSampler,float3(uv,1));
   float3 n=surfaceNormalSmall.Sample(surfaceSampler,float3(uv,1)).xyz;
   slope=FieldSlope(n,uv*.35)*.63;
   float tip=.88+.19*smoothstep(.06,.92,t);
   float3 dye=i.tint.rgb*(boar?float3(1.18,1.23,1.31):float3(1.22,1.24,1.29));
   albedo=dye*lock.rgb*tip;
   roughness=lerp(.88,lock.a,t);
   if(mantle) {
     // Guard hairs over a dense, matte undercoat. Resolve narrow streaks
     // only while the projected width of a tuft can actually carry them.
     float grain=sin(6.2831853*filament+.48*sin(13*t+63*seed));
     float split=smoothstep(.14,.79,t);
     float barb=sin(17.31*filament+1.77*sin(seed*11+7*t));
     // The creator and the dressed residents share a cut. Keep the
     // original nap and tip coverage on the player's dyed mantle.
     float worn=smoothstep(-.93,-.11,grain+.33*barb*split+.42*(1-t));
     worn*=1-smoothstep(.48,.56,abs(u-.5)+.076*barb*split);
     coverage*=i.hero?smoothstep(-.92,-.11,grain+.42*(1-t)):worn;
     float streak=grain*(1-smoothstep(.035,.12,fwidth(u)));
     float value=i.hero?(.89+.115*t+.15*streak):(.77+.247*t+.15*streak+.057*barb*width);
     albedo=i.tint.rgb*lerp(float3(.95,.93,.90),1.23*lock.rgb,.54)*value;
     roughness=.89-.14*t+.03*streak;
     slope*=.56;
   } else {
     // The thin near fibres carry their own profile. Subdivide only the
     // wider field ribbons in the shader, with a different tip per tuft.
     float comb=sin(filament*6.2831853+sin(t*8+23*seed)*.52);
     float fine=1-smoothstep(.05,.18,fwidth(u));
     coverage*=lerp(1,smoothstep(-.86,.04,comb),smoothstep(.22,.87,t)*fine);
     float pale=smoothstep(.38,.68,t+.215*(seed-.5));
     float guard=frac(seed*27.41);
     float darkTip=smoothstep(.71,.995,t)*smoothstep(.49,.93,guard);
     float3 pigment=AnimalDye(p,i.tint.rgb,wolf,i.creator.w>.5);
     // Suppress isolated hot tips where the foreshortened fibre occupies
     // a fraction of one pixel. Keep the larger tufts coherent at distance.
     float detail=1-smoothstep(.65,2.6,fwidth(u));
     pigment*=lerp(.967,1.0,detail);
     // Band each hair along its own shaft. Pale tips and a dark distal
     // ring change in length across a patch of coat, never with time.
     float guardBand=smoothstep(.16,.62,guard);
     float lightEnd=smoothstep(.44,.856,t+.22*(guard-.5));
     float band=lerp(.893,1.062,pale)-(wolf?.244:.13)*darkTip;
     float paleEnds=wolf?.17+.18*smoothstep(.72,1.05,p.y):.42+.79*smoothstep(.79,1.29,p.y);
     band+=lightEnd*guardBand*paleEnds*lerp(.38,1,detail);
     float3 undercoat=lerp(float3(1,1,1),lock.rgb*1.30,.18);
     float follicle=smoothstep(.06,.51,t);
     float speck=frac(seed*67.73);
     float ash=lightEnd*smoothstep(.49,.88,speck)*(boar?.44:.27);
     float3 shaft=pigment*undercoat*band*(1+.148*fine*comb);
     float3 silver=dot(shaft,float3(.34,.53,.13))*float3(1.28,1.23,1.12);
     // Attenuate occlusion on exposed short roots. A dark root across a
     // wide field ribbon reads as a bar on the cheek.
     float longCoat=boar?1:1-smoothstep(.16,.575,p.z);
     albedo=lerp(shaft,silver,ash)*lerp(.985-.095*longCoat,1,follicle);
     slope*=.23*fine;
     roughness=.87-.094*t-.034*fine*comb;
   }
   // Only the unexpanded guides and yoke still use a cutout. The near
   // coat has continuous alpha and physical taper encoded per vertex.
   if(mantle || i.hairDirection.x<=0)clip(lerp(1,coverage,width)-.39);
   return;
 }
 float leg=1-smoothstep(.26,.59,p.y);
 float muzzle=smoothstep(.52,1.08,p.z);
 float coarse=Noise(float2(p.z+.41*p.x,p.y-.24*p.x)*5.1);
 float swirl=(coarse-.5)*.024;
 // The pile runs from neck to tail on the saddle, down and back along
 // the flanks and vertically down the legs. Coordinates precede skinning.
 float2 flank=float2(p.y-.38*p.z,-p.z-.38*p.y);
 flank=lerp(flank,float2(-p.z,-p.y),leg);
 float2 back=float2(p.x,-p.z);
 float2 end=float2(p.x,-p.y);
 if(!wolf && !boar) {flank=float2(p.z,-p.y);back.y=-back.y;}
 float repeat=boar?2.75:3.08;
 float2 a=flank+float2(swirl,.024*coarse);
 float2 b=back+float2(swirl,0);
 float2 c=end+float2(.5*swirl,0);
 float4 hair=surfaceColorSmall.Sample(surfaceSampler,float3(a*repeat,1))*weights.x
            +surfaceColorSmall.Sample(surfaceSampler,float3(b*repeat,1))*weights.y
            +surfaceColorSmall.Sample(surfaceSampler,float3(c*repeat,1))*weights.z;
 float3 ax=surfaceNormalSmall.Sample(surfaceSampler,float3(a*repeat,1)).rgb;
 float3 ay=surfaceNormalSmall.Sample(surfaceSampler,float3(b*repeat,1)).rgb;
 float3 az=surfaceNormalSmall.Sample(surfaceSampler,float3(c*repeat,1)).rgb;
 slope=FieldSlope(ax,a)*weights.x+FieldSlope(ay,b)*weights.y+FieldSlope(az,c)*weights.z;
 float3 dye=i.tint.rgb;
 if(wolf || boar) {
   // Project in bind space. Fade between fields, never between coordinates
   // with different orientations (which would pinch the hair at the knee).
   float2 side=float2(p.y-.42*p.z,-p.z-.42*p.y);
   float2 lower=float2(p.z-.084*p.y,-p.y);
   float frequency=wolf?288:251;
   float grain=lerp(Nap(side,frequency),Nap(lower,frequency),leg)*weights.x+
               Nap(b,frequency)*weights.y+Nap(c,frequency)*weights.z;
   float pile=grain*(wolf?.00063:.00073);
   slope=slope*.56+float2(ddx(pile),ddy(pile));
   dye=AnimalDye(p,dye,wolf,i.creator.w>.5);
   albedo=dye*lerp(float3(1,1,1),hair.rgb*1.32,.44)*(1+.535*grain);
   roughness=clamp(hair.a+.047*muzzle-.081*grain,.72,.97);
   return;
 }
 albedo=dye*hair.rgb*(boar?1.39:1.31);
 roughness=clamp(hair.a+.04*muzzle,.63,.97);
 slope*=lerp(1.12,.69,muzzle);
}

// Material 16 in the small procedural array is reserved for canopy masks.
// Fallback LODs carry coarser authored green instead of individual card UVs.
void Canopy(VOut i,inout float3 albedo,inout float roughness,inout float2 slope) {
 bool pine=i.creator.x==22;
 float h=i.tp.y*i.creator.w;
 float sunward=Noise(i.tp.xz*1.3+i.tp.y*.41+i.creator.y*37);
 float sunlit=saturate((pine?(h-.42)/3.2:(h-1.63)/1.59)*.66+.44*sunward);
 float tone=sunward;
 float cuticle=.76;
 float accent=1;
 if(i.tint.r<0) {
   float2 uv=float2(-i.tint.r,i.tint.g);
   tone=i.tint.b;
   float4 card=LeafMask(float3(uv,tone),pine);
   accent=pine?card.b*1.41:card.g*1.39;
   float relief=(pine?.0021:.00067)*accent;
   slope=float2(ddx(relief),ddy(relief));
   cuticle=card.a;
 } else {
   tone=saturate((i.tint.g-.33)*4.8+.36*sunward);
 }
 float3 deep=pine?float3(.091,.174,.142):float3(.124,.209,.107);
 float3 fresh=pine?float3(.353,.451,.34):float3(.45,.516,.247);
 float growth=.52*tone+.48*sunlit;
 albedo=lerp(deep,fresh,growth)*accent;
 albedo*=lerp(float3(.73,.79,.87),float3(1.11,1.09,1.03),sunlit);
 float age=smoothstep(.78,.98,tone)*sunward;
 albedo*=lerp(float3(1,1,1),float3(1.35,.9,.71),age);
 roughness=lerp(.68,.9,cuticle);
}
)" R"(
void Heartwood(VOut i,float3 normal,inout float3 albedo,inout float roughness,inout float2 slope) {
 float3 p=i.tp;
 float h=p.y*i.creator.w;
 float seed=i.creator.y;
 float2 w=float2(p.x+p.z*.73,p.y+p.z*.36)+seed*11;
 float broad=Noise(w*1.67);
 float fleck=Noise(w*26.4+.5*broad);
 float luma=dot(albedo,float3(.21,.72,.07));
 float dead=i.creator.x>=23?1:0;
 float pine=i.creator.x==22?1:0;
 // Weathered fissures, silver dry grain and grey-green crust at splash height.
 float ash=lerp(.42,.84,dead);
 float3 timber=lerp(albedo,luma.xxx,ash)*lerp(float3(.97,.91,.83),float3(.79,.71,.68),pine);
 timber*=lerp(.78,1.12,broad);
 float light=saturate((luma-.29)*3.6);
 float water=1-smoothstep(.045,.56+.45*broad,h);
 float crust=Noise(w*8.3+fleck*.44)*.58+fleck*.25+broad*.17+.20*water;
 float moss=smoothstep(.60,.73,crust)*(.52+.48*light);
 float3 green=lerp(float3(.195,.236,.103),float3(.46,.508,.278),light*fleck);
 float lichen=smoothstep(.80,.9,crust-.14*water+.16*light);
 albedo=lerp(timber*(1-.35*water),green,moss*.83);
 albedo=lerp(albedo,float3(.61,.642,.515),lichen*.7);
 roughness=clamp(roughness-.16*water+.15*moss,.61,.98);
 slope*=lerp(1.18,.76,moss);
 float dh=.0016*moss+.0007*lichen;
 slope+=float2(ddx(dh),ddy(dh));
 if(i.creator.x==24 && normal.y>.51 && h>.46) {
   // Saw-cut end grain is orthogonal to the trunk, not strips of bark.
   float2 q=p.xz+float2(.014,-.021);
   float radius=length(q)+.008*broad+.002*fleck;
   float ring=radius*76+1.8*Noise(q*8);
   float fade=1-smoothstep(.16,.71,fwidth(ring));
   float latewood=pow(.5+.5*cos(ring*6.283185),5)*fade;
   float split=1-smoothstep(.0006,.0035,abs(q.y-.31*q.x+.003*fleck));
   float cut=smoothstep(.51,.82,normal.y);
   float3 heart=lerp(float3(.43,.284,.154),float3(.67,.511,.33),broad);
   heart*=.81+.24*fleck-.27*latewood-.59*split;
   albedo=lerp(albedo,heart,cut);
   float relief=-latewood*.0008-.002*split;
   slope=lerp(slope,slope*.23+float2(ddx(relief),ddy(relief)),cut);
 }
}

// Overlaid plate, leather and cloth use the bind position of the parent skin.
// Edge burnishing follows convexity; oxidation favours shallow sheltered pits.
)" R"(
// Mantle sewing pattern in metres. The field, worn trim and the two rows
// of stitches travel with the undeformed cloth on both body sizes.
float ThreadLine(float d,float halfWidth,float px) {
 return saturate(.5+(halfWidth-abs(d))/px)*saturate(2*halfWidth/px);
}
void MantleEmbroidery(VOut i,float detail,float pixel,inout float3 albedo,
                      inout float roughness,inout float2 slope) {
 bool guard=i.creator.y==1,scout=i.creator.y==2,mage=i.creator.y==3;
 float2 p=float2(abs(i.tp.x),-i.tp.y);
 float t=saturate(p.y/(guard?.88:.82));
 float side=(guard?.11:.14)*t+.22-p.x;
 // Distance to the actual cut, including darts and the turned return.
 // Interpolate it on the deformed triangle so the stitches cannot swim.
 float border=i.hair.x;
 float acrossHem=smoothstep(.032,.072,side);
 float outside=1-smoothstep(-.18,.20,i.tn.z);
 float wear=Noise(i.tp.xy*13+Noise(i.tp.xy*37)*.36);
 float fibre=Noise(i.tp.xy*138);
 float coarse=1-smoothstep(.001,.008,pixel);
 float seam=ThreadLine(border-.019,.0031,pixel)+.7*ThreadLine(border-.027,.0016,pixel);
 float stitch=ThreadLine(border-.009,.0012,pixel)*coarse*
              smoothstep(-.8,.15,lerp(sin(p.y*864),sin(i.tp.x*864),acrossHem));
 float motif=0,underlay=0,applique=0;
 if(guard) {
   // An ogival frame surrounding a pointed cross and a split lower ray.
   float2 q=p-float2(0,.356);float y=abs(q.y);
   float arch=p.x-.124*(1-pow(saturate(y/.208),1.57));
   float inset=p.x-.094*(1-pow(saturate(y/.165),1.35));
   float outer=ThreadLine(arch,.0045,pixel)*(1-smoothstep(.205,.213,y));
   float inner=ThreadLine(inset,.0018,pixel)*(1-smoothstep(.16,.167,y));
   float spear=ThreadLine(p.x+.11*y-.017,.004,pixel)*(1-smoothstep(.124,.151,y));
   float bar=ThreadLine(y+.39*p.x-.027,.0038,pixel)*(1-smoothstep(.056,.074,p.x));
   float boss=abs(p.x)+y*.78;
   float jewel=ThreadLine(boss-.028,.004,pixel);
   float bud=ThreadLine(p.x+.52*abs(y-.182)-.014,.003,pixel);
   motif=max(max(outer,inner),max(max(spear,bar),max(jewel,bud)));
   underlay=(1-smoothstep(-.015,-.004,arch))*(1-smoothstep(.176,.21,y));
   // Four lobes radiate from the same boss as the watch shield. A
   // dark inset separates the wool from the worn couched thread.
   float2 local=abs(q);
   float r=length(local);
   float fluting=4*local.x*local.y/max(.00001,dot(local,local))-1;
   float relief=r-.066+.014*fluting;
   float lobes=ThreadLine(relief,.0028,pixel);
   float retainer=ThreadLine(relief-.006,.0012,pixel);
   float leaf=ThreadLine(abs(p.x-.045)+.39*abs(y-.095)-.019,.0022,pixel);
   float tracer=ThreadLine(arch+.012,.0017,pixel)*(1-smoothstep(.182,.197,y));
   float tail=saturate((p.y-.511)/.136);
   float finial=ThreadLine(p.x-.053*(1-tail)*(1-.79*tail),.0031*(1-.47*tail),pixel)*
     smoothstep(.503,.529,p.y)*(1-smoothstep(.627,.648,p.y));
   motif=max(motif,max(max(lobes,.68*retainer),max(leaf,max(tracer,finial))));
   applique=(1-smoothstep(-.004,.002,relief))+.42*underlay;
 } else if(scout) {
   // Split yew branches and a bodkin down the centre of the back.
   float y=p.y-.376;
   float shaft=ThreadLine(p.x,.0035,pixel)*(1-smoothstep(.141,.15,abs(y)));
   float head=ThreadLine(p.x-.34*(y+.18),.004,pixel)*(1-smoothstep(-.10,-.09,y));
   float limb=0;
   [unroll] for(int k=0;k<3;++k) {
     float h=y-k*.059;
     float d=h+1.23*p.x-.116+2.4*p.x*p.x;
     limb=max(limb,ThreadLine(d,.0048,pixel)*(1-smoothstep(.071-.01*k,.112-.014*k,p.x)));
   }
   motif=max(max(head,shaft),limb);
 } else {
   // A lobed rose window in silver thread or an elongated reliquary.
   float2 q=p-float2(0,.376);
   float r=max(.0001,length(q)),angle=atan2(q.y,q.x+.00001);
   float flute=cos(angle*(mage?8:6));
   float rim=ThreadLine(r-.090-.016*flute,.0038,pixel);
   float flower=ThreadLine(r-.039-.028*flute,.0032,pixel);
   float arch=ThreadLine(p.x+.72*abs(q.y)-.135,.0035,pixel);
   float bud=ThreadLine(p.x+.58*abs(abs(q.y)-.161)-.016,.0028,pixel);
   float crossbar=ThreadLine(min(abs(q.y),p.x),.004,pixel)*(1-smoothstep(.082,.105,r));
   motif=max(max(rim,flower),mage?ThreadLine(r-.119,.0025,pixel):max(max(arch,bud),crossbar));
   underlay=1-smoothstep(.085,.125,r);
 }
 // Two inset gore seams and a couched chevron running along the binding.
 // Filter the tight yarns by pixel footprint before the cloth leaves close LOD.
 float gore=p.x-(.113+.113*t+.011*sin(5*t+sign(i.tp.x)));
 float join=ThreadLine(gore,.0022,pixel);
 float beside=ThreadLine(abs(gore)-.004,.0012,pixel)*coarse;
 // A double row of couched thread on the leather facing. Leave a little
 // variation in the spacing, with a dark recess inside each lancet.
 float2 rib=abs(frac(float2(p.y,i.tp.x)*14+.13*wear)-.5)*2;
 float cusp=lerp(rib.x,rib.y,acrossHem);
 float archDist=border-.038-.014*cusp*cusp;
 float chevron=ThreadLine(archDist,.0018,pixel)*(.39+.61*coarse);
 float pip=ThreadLine(abs(border-.045)+.032*cusp-.0047,.0021,pixel);
 float facing=(1-smoothstep(.002,.010,archDist));
 float lining=1-smoothstep(.019,.032,border);
 float3 wool=guard?float3(.294,.074,.061):scout?float3(.096,.151,.109):
             mage?float3(.083,.097,.185):float3(.232,.071,.061);
 wool*=1-.21*lining-.15*t+.12*underlay-.22*join+.19*beside;
 wool=lerp(wool,float3(.107,.064,.049)*(.66+.51*wear),saturate(applique));
 wool=lerp(float3(.139,.10,.081)*(.90+.21*wear-.16*join),wool,outside);
 wool=lerp(wool,float3(.133,.087,.068)*(.79+.33*wear),.84*facing);
 // Polished ridges and darker valleys follow the grain even when the
 // cloak twists. A long, irregular tide mark runs into the lower binding.
 float ridges=.5+.5*sin(57*i.tp.x+4*t+sin(13*i.tp.x-3*t)+.44*wear);
 float dirt=smoothstep(.63,.89,t+.19*(wear-.5)+.078*(ridges-.5));
 wool*=1+.12*(ridges-.5)-.21*dirt;
 wool=lerp(wool,float3(.244,.154,.104),.36*smoothstep(.61,.95,t+.17*(wear-.5)));
 float stain=smoothstep(.655,.99,t+.21*(wear-.5)+.042*(fibre-.5));
 float scuff=(1-smoothstep(.002,.013,border))*smoothstep(.38,.84,wear+.20*fibre);
 wool*=1-.30*stain;
 wool=lerp(wool,float3(.30,.212,.143),.55*scuff);
 // A longer mended rent on the left gore. Stagger the cross stitches
 // and fade them together once a pixel covers more than a thread.
 float slit=i.tp.x+.162+.23*(p.y-.62)+.004*sin(61*p.y);
 float repair=smoothstep(.57,.59,p.y)*(1-smoothstep(.689,.706,p.y));
 float rent=ThreadLine(slit,.0025,pixel)*repair;
 float tack=ThreadLine((frac((p.y+.002*sin(87*p.y)+.27*slit)*97)-.5)/97,.00135,pixel)*
            (1-smoothstep(.007,.012,abs(slit)))*repair*coarse;
 wool*=1-.51*rent;
 float thread=saturate(max(motif*outside,seam)+stitch+.76*chevron+.62*pip*outside);
 float patina=saturate(.57+.42*wear+.36*(fibre-.5)*coarse);
 float3 braid=lerp(float3(.291,.163,.094),float3(.655,.497,.299),patina);
 if(mage)braid=lerp(float3(.205,.23,.265),float3(.56,.65,.72),patina);
 if(scout)braid*=float3(.76,.84,.77);
 thread*=(.58+.42*smoothstep(.16,.61,fibre*.4+wear*.6))*(1-.48*stain-.32*scuff);
 float nap=coarse*sin((i.tp.y+.38*abs(i.tp.x))*1460+4*wear);
 float pile=Noise(i.tp.xy*float2(44,21)+.16*fibre);
 float worn=smoothstep(.51,.87,wear+.36*(pile-.5)+.24*(fibre-.5)+.11*dirt);
 thread*=1-.67*worn;
 float3 felt=wool*(.65+.33*wear+.10*fibre+.30*pile+.054*nap);
 felt=lerp(felt,float3(.32,.23,.164),.10*worn+.55*tack);
 albedo=lerp(felt,braid,thread)*(.58+.53*detail);
 float rise=.00103*thread+.00024*lining+.00012*fibre*coarse-.00064*join+.00026*beside+.00007*nap+
            .00057*applique*outside+.0004*facing+.00073*tack-.00084*rent;
 slope+=float2(ddx(rise),ddy(rise));
 roughness=lerp(.86+.09*pile-.11*facing,.53+.17*wear,thread);
}

void CampaignWear(VOut i,inout float3 albedo,inout float roughness,inout float2 slope) {
 bool plate=i.material==13 || i.material==18 || i.material==21;
 bool hide=i.material==14 || i.material==19;
 float3 p=i.tp;
 float3 axis=abs(i.tn);
 float2 q=axis.z>=max(axis.x,axis.y)?p.xy:axis.x>axis.y?p.zy:p.xz;
 float2 uv=q*1.74+float2(.13,.47);
 float4 grain=surfaceColorSmall.Sample(surfaceSampler,float3(uv,0));
 float3 relief=surfaceNormalSmall.Sample(surfaceSampler,float3(uv,0)).rgb;
 float oxide=Noise(q*8+grain.r*.36);
 float dust=1-smoothstep(.04,.68,p.y+.1*oxide);
 float mottled=grain.g-.46;
 float edge=saturate((length(ddx(i.tn))+length(ddy(i.tn)))*.009/
                     max(.0001,length(ddx(p))+length(ddy(p))));
 if(plate) {
   float corrosion=smoothstep(.57,.81,oxide-mottled*.66)*(1-edge);
   float polish=edge*smoothstep(.2,.69,grain.g);
   albedo*=1.07+.91*mottled;
   albedo=lerp(albedo,float3(.354,.205,.114)*(.66+grain.r),(i.hero?.26:.59)*corrosion);
   albedo=lerp(albedo,float3(.65,.625,.57),.53*polish);
   roughness=clamp(roughness+.25*corrosion+.065*oxide-.16*polish,.325,.92);
   if(i.creator.z==3 && (i.material==18 || i.material==21)) {
     // Scattered hammer marks and longitudinal polishing on exposed metal.
     // Integrate each detail away as it becomes subpixel.
     float pixel=max(length(ddx(p)),length(ddy(p)));
     float ripple=Noise(q*42+grain.g*.43)-.5;
     float spot=Noise(q*124+.7*ripple);
     float pore=smoothstep(.69,.92,spot)*(1-smoothstep(.001,.006,pixel));
     float polishLine=(Noise(q*float2(373,31)+.72*ripple)-.5)*(1-smoothstep(.0008,.0036,pixel));
     float hammered=(ripple*.00155-.00066*pore+.00023*polishLine)*(1-smoothstep(.004,.015,pixel));
     slope+=float2(ddx(hammered),ddy(hammered));
     albedo*=1.03+.127*ripple-.325*pore+.066*polishLine;
     roughness=clamp(roughness+.078+.127*pore+.059*ripple+.082*polishLine,.416,.89);
   }
   // Short paired scores in bind space. Their width is in metres. Fade
   // out before a cut or its polished lip can shimmer on a moving limb.
   float pixel=max(length(ddx(q)),length(ddy(q)));
   [branch] if(pixel<.0036) {
     float2 cell=q*14.0;
     float seed=Hash(floor(cell));
     float2 local=(frac(cell)-.5)/14.0;
     float2 along=normalize(float2(.61,frac(seed*17.1)*2-1));
     float2 uvCut=float2(dot(local,along),dot(local,float2(-along.y,along.x)));
     float u=uvCut.x,v=uvCut.y+.011*(frac(seed*7.59)-.5)+u*u*2.2;
     float aa=max(.00026,pixel*.72);
     float width=.00065*(1-smoothstep(.006,.022,abs(u)));
     float cut=max(0,1-abs(v)/(.0001+aa+width));
     float lip=max(0,1-abs(v-.00115)/(.0001+aa+width));
     float second=max(0,1-abs(v+.0033-u*.061)/(.00035+aa))*(1-smoothstep(.002,.010,abs(u+.005)));
     float strength=smoothstep(.62,.89,seed)*(1-smoothstep(.00075,.0036,pixel))*
                    saturate(width/aa)*(1-.48*corrosion);
     albedo*=1-strength*(.29*cut+.14*second);
     albedo+=float3(.125,.112,.085)*(lip*strength);
     roughness=max(.29,roughness-.14*strength*lip);
   }
 } else {
   if(i.creator.z==6 || i.creator.z==3) {
     float attenuation=1-smoothstep(.0008,.0048,max(length(ddx(q)),length(ddy(q))));
     float nap=Noise(q*float2(289,186)+.61*grain.r)-.5;
     float weft=sin(q.x*2080)*sin(q.y*2780)*.28;
     float tooth=(hide?nap:nap*.7+weft)*attenuation;
     albedo*=.97+.22*tooth;
     float rise=tooth*(hide?.00046:.00025);
     slope+=float2(ddx(rise),ddy(rise));
   }
   float fading=hide?.28:.17;
   albedo*=1.09+.94*mottled;
   albedo=lerp(albedo,float3(.59,.445,.275),fading*smoothstep(.49,.87,oxide+mottled+edge*.22));
   roughness=clamp(roughness+.09*mottled-(hide?.16*edge:0),.51,.98);
 }
 albedo=lerp(albedo,float3(.28,.207,.127)*(.49+grain.g),dust*(i.hero?.16:.43));
 slope+=FieldSlope(relief,q)*(plate?.33:hide?.53:.25);
}
)"
