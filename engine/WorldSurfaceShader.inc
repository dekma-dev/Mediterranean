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

// A common pigment field for the hide, the opaque field groom and individual
// guard hairs. All coordinates in this section are unposed metres, +Z forward.
float3 WildColour(float3 p,float3 tint,bool wolf,bool elder) {
 float x=abs(p.x),y=p.y,z=p.z;
 float2 flow=float2(z+.32*p.x,y-.41*z+.14*x);
 float patch=Noise(flow*5.8)-.5;
 float2 footprint=fwidth(flow);
 float fleck=(Noise(flow*float2(19,43))-.5)*(1-smoothstep(.47,1.24,dot(footprint,float2(19,43))));
 float hair=(Noise(flow*float2(32,159))-.5)*(1-smoothstep(.47,1.24,dot(footprint,float2(32,159))));
 float broken=.064*patch+.037*fleck+.016*hair;
 float h=y+broken;
 float3 colour;
 if(wolf) {
   // Split agouti saddle, brindled forelegs and a charcoal brush tip.
   float cape=smoothstep(.685,.993,h+broken-.205*x-.087*abs(z+.09))*(1-smoothstep(.29,.62,z));
   float buff=smoothstep(.48,.78,h)*(1-smoothstep(.77,1.16,h))*smoothstep(.07,.24,x);
   float3 straw=elder?float3(.45,.447,.428):float3(.541,.516,.469);
   float3 charcoal=elder?float3(.114,.124,.133):float3(.155,.161,.164);
   colour=lerp(straw,charcoal,cape);
   colour+=buff*float3(.042,.021,.008);
   float belly=(1-smoothstep(.535,.83,h))*smoothstep(-.58,-.29,z);
   float tail=1-smoothstep(-1.15,-.90,z+.082*patch);
   float boot=1-smoothstep(.032,.199,h);
   float stripe=smoothstep(.16,.27,h)*(1-smoothstep(.38,.64,h))*smoothstep(.137,.205,x+broken);
   float instep=1-smoothstep(.29,.53,y);
   colour*=1-.46*tail-.24*boot-.137*stripe+.144*belly*(1-.57*instep);
   // The pale side of the muzzle runs into the ruff, leaving the
   // under-eye triangle and a narrow furrow on the nasal bridge darker.
   float face=smoothstep(.32,.64,z+.086*patch)*smoothstep(.485,.758,h);
   float side=smoothstep(.036,.127,x+.015*fleck);
   float lineY=y-.936-.25*(z-.71)+.46*broken;
   float cheek=(1-smoothstep(-.036,.095,lineY))*side;
   float crown=smoothstep(.952,1.158,h-.22*x);
   float3 mask=lerp(straw*.86,charcoal,crown);
   float3 ivory=elder?float3(.611,.604,.574):float3(.677,.64,.576);
   mask=lerp(mask,ivory,saturate(cheek+.31*(1-smoothstep(.814,.953,h))));
   float2 delta=float2(z-.717,y-1.041);
   float eye=delta.y+.35*delta.x+.20*broken;
   float lid=length(float2(delta.x/.095,eye/.045));
   float liner=1-smoothstep(.31,1.12,lid);
   float brow=length(float2((delta.x+.016)/.085,(eye-.046)/.031));
   float arch=1-smoothstep(.18,1.32,brow);
   float runnel=abs(delta.y-.57*delta.x+.4*broken);
   float trace=(1-smoothstep(.004,.035,runnel))*(1-smoothstep(.024,.144,abs(delta.x)));
   mask=lerp(mask,ivory,.24*arch*side);
   mask=lerp(mask,colour*.35,side*saturate(.83*liner+.51*trace));
   float bridge=smoothstep(.72,.92,z)*(1-smoothstep(.012,.097,x+.008*hair))*smoothstep(.854,.967,h);
   mask=lerp(mask,straw*float3(.63,.58,.52),bridge);
   float noseRoot=smoothstep(.868,.988,z+.018*hair)*smoothstep(.827,.902,y)*.66;
   mask*=1-noseRoot;
   float ear=smoothstep(1.107,1.176,y+.19*broken)*smoothstep(.047,.11,x);
   mask=lerp(mask,tint*float3(1.018,1.04,1.075),ear);
   float seam=.822+.021*smoothstep(.815,.935,z)+.0018*hair;
   float lip=(1-smoothstep(.002,.017,abs(y-seam)))*smoothstep(.732,.79,z)*
             (1-smoothstep(.938,.982,z))*smoothstep(.038,.067,x);
   mask*=1-.46*lip;
   // Sparse follicle pits on the sides of the whisker pad.
   float2 pad=float2(z,y-.138*z)*float2(57,64);
   float2 cell=floor(pad),offset=frac(pad)-.5;
   offset+=.42*(float2(Hash(cell),Hash(cell+53))-.5);
   float pits=(1-smoothstep(.027,.176,length(offset)))*smoothstep(.37,.78,Hash(cell+3));
   float beard=smoothstep(.776,.88,z)*(1-smoothstep(.931,.989,z))*
               (1-smoothstep(.017,.045,abs(y-.843+.18*(z-.892))))*smoothstep(.034,.067,x);
   mask*=1-.58*pits*beard;
   colour=lerp(colour,mask,face);
 } else {
   // Iron-black legs and neck shield, lighter broken tips at the shoulder,
   // tawny eye stripe and cheek. Keep the underside of the jowl dirty.
   float ridge=smoothstep(.88,1.49,h-.46*x);
   float neck=1-smoothstep(.053,.407,abs(z-.26-.31*(h-.74)+.13*patch));
   float brindle=smoothstep(.64,1.22,h)*neck;
   float3 umber=elder?float3(.192,.186,.179):float3(.263,.249,.231);
   float3 ash=elder?float3(.427,.415,.397):float3(.472,.445,.409);
   colour=lerp(umber,ash,.53*brindle+.26*ridge);
   float hoof=1-smoothstep(.24,.61,h);
   // Charcoal stockings have a paler outer nap around the carpus.
   // The foot itself stays dark even in direct sunlight.
   float wrist=smoothstep(.085,.247,h)*(1-smoothstep(.34,.52,h));
   colour*=1-.105*neck-.354*hoof-.137*ridge;
   colour+=float3(.056,.055,.054)*wrist*(.76+.48*patch+.42*hair);
   float2 delta=float2(z-.939,y-.929);
   float eye=delta.y+.383*delta.x+.37*broken;
   float socket=1-smoothstep(.31,1.21,length(float2(delta.x/.113,eye/.064)));
   float rim=1-smoothstep(.008,.059,abs(eye-.063));
   float jowl=(1-smoothstep(.008,.10,abs(eye+.129+.23*delta.x)))*smoothstep(.58,.86,z);
   float ashTip=lerp(.48,.79,smoothstep(.17,.31,x));
   colour=lerp(colour,ash,saturate(jowl+rim*smoothstep(.62,.85,z))*ashTip);
   colour*=1-.54*socket-.46*smoothstep(1.021,1.238,z+.36*broken);
   float ear=smoothstep(1.043,1.21,h)*smoothstep(.59,.661,z)*smoothstep(.165,.255,x);
   colour=lerp(colour,float3(.276,.223,.188)*(.48+2.2*tint.g),ear);
   colour*=1-.21*smoothstep(1.156,1.32,z+.2*broken);
 }
 // Retain local occlusion, follicles and sparse patches from the painted mesh.
 float3 base=lerp(colour,tint,wolf?.214:.239)*(1+.157*patch+.148*fleck+.113*hair);
 if(wolf) {
   // Below the dark dorsal guard hairs a silver band gives way to buff
   // on the lower half of the brush. Do not inherit the leg markings.
   float brush=1-smoothstep(-.84,-.65,z);
   float crest=smoothstep(.52,.8,y-.69*(z+.946)+broken);
   float end=1-smoothstep(-1.22,-.957,z+.07*patch);
   float3 root=lerp(float3(.54,.496,.441),float3(.182,.17,.164),crest);
   root=lerp(root,dot(root,float3(.25,.65,.10)).xxx,elder?.78:.2);
   base=lerp(base,root*(1-.64*end)*(1+.28*fleck+.211*hair),brush*.874);
 }
 return base;
}

)" R"(
// The main sweep follows the flank, turning under the belly and over
// the shoulders. A separate transverse chart covers the brisket.
float3 FlankMarkings(float3 p,bool wolf,bool elder,float3 dye,out float mantle) {
 float x=abs(p.x),y=p.y,z=p.z;
 float axis=wolf?.817:.919;
 float around=atan2(x+.001,y-axis)*.31831;
 float2 arc=float2(.532+z*(wolf?.691:.52)+.053*p.x,
                    .35*around+.65*(.471+(axis-y)*(wolf?1.46:1.04)));
 float2 breast=float2(.806+p.x*(wolf?.676:.45),.491+(.822-y)*(wolf?1.01:.96));
 float brisket=smoothstep(wolf?.313:.44,wolf?.553:.719,z)*smoothstep(.053,.238,breast.y)*
               (1-smoothstep(wolf?.037:.082,wolf?.208:.33,x));
 float2 offset=elder?float2(.031,-.019):float2(-.015,.016);
 float3 lateral=float3(clamp(arc+offset,.017,.98),5);
 float3 chest=float3(clamp(breast+offset,.017,.98),5);
 float3 a,b;
 if(wolf) {
   a=surfaceColorSmall.Sample(surfaceSampler,lateral).rgb;
   b=surfaceColorSmall.Sample(surfaceSampler,chest).rgb;
 } else {
   a=surfaceNormalSmall.Sample(surfaceSampler,lateral).rgb;
   b=surfaceNormalSmall.Sample(surfaceSampler,chest).rgb;
 }
 float3 coat=lerp(a,b,brisket);
 float3 grey=dot(coat,float3(.26,.63,.11)).xxx;
 coat=lerp(coat,grey,elder?.54:.12)*(elder?.842:.98);
 float top=1-smoothstep(.841,.996,max(arc.y,1-arc.y));
 float end=smoothstep(.024,.148,arc.x)*(1-smoothstep(.864,1.019,arc.x));
 mantle=lerp(top*end,1,brisket)*smoothstep(.24,.61,y)*
        (1-smoothstep(wolf?1.051:1.008,wolf?1.154:1.141,y)*smoothstep(.384,.566,z))*
        (1-smoothstep(wolf?.471:.606,wolf?.763:.887,z));
 // Taper the long flank chart over the elbow and stifle. In particular
 // never extend one horizontal row of the belly onto a swinging leg.
 float hind=1-smoothstep(wolf?-.346:-.40,wolf?-.10:-.15,z);
 float fore=smoothstep(wolf?.051:.104,wolf?.226:.311,z);
 float limb=max(fore,hind)*smoothstep(wolf?.057:.096,wolf?.126:.213,x);
 mantle*=1-limb*(1-smoothstep(wolf?.452:.502,wolf?.685:.763,y));
 float3 toned=lerp(dye,coat*lerp(.89,1.01,smoothstep(.5,.872,y)),mantle*(wolf?.59:.54));
 // The pale guard band below the black saddle follows a coarse wave
 // around the rib cage. Keep the tips and roots in the same colour field.
 float current=Noise(float2(z*4.7+p.x,y*6.1-1.85*z))-.5;
 float ends=Noise(float2(22*z-9*y,53*y-12*z)+current*1.65)-.5;
 float h=y+.093*current+.041*ends;
 if(wolf) {
   float saddle=smoothstep(.648,.957,h-.41*x-.146*abs(z+.102));
   float ruff=smoothstep(.09,.34,z)*smoothstep(.61,.994,h-.21*x);
   float bib=1-smoothstep(.49,.768,h-.08*z);
   float throat=smoothstep(.042,.322,z)*(1-smoothstep(.48,.636,z))*
                (1-smoothstep(.61,.90,h))*(1-smoothstep(.061,.206,x));
   float3 soot=elder?float3(.598,.616,.641):float3(.571,.576,.59);
   toned*=lerp(1,soot,saturate(.65*saddle+.36*ruff));
   float3 cream=elder?float3(.66,.641,.598):float3(.805,.751,.645);
   // The pale flank rises behind the elbow. The darker shoulder blade
   // cuts into this band, and the buff ruff leads up to the cheek.
   float ribs=1-smoothstep(.529,.754,h-.065*cos(z*6.3+1.2)+.21*x);
   float blade=smoothstep(.03,.245,z)*(1-smoothstep(.22,.37,z+.094*current));
   float buff=smoothstep(.251,.402,z)*(1-smoothstep(.53,.663,z))*
              smoothstep(.493,.665,h)*(1-smoothstep(.796,1.004,h));
   toned*=1-.156*blade*smoothstep(.479,.763,h);
   toned+=buff*(elder?float3(.05,.043,.037):float3(.111,.069,.029));
   // Keep the pale belly inside the crease. The outside of the
   // folded thigh carries the darker ticking down from the rump.
   float thigh=hind*smoothstep(.067,.163,x)*smoothstep(.267,.488,h);
   float clean=max(throat,max(bib,ribs)*smoothstep(-.61,-.45,z)*(1-.89*thigh));
   toned=lerp(toned,cream*(.993+.157*ends+.105*current),clean*(elder?.438:.574));
   toned*=1-thigh*(1-smoothstep(.532,.824,h))*(.197-.096*ends);
 } else {
   // Coarse winter bristles are grey at the tips. The lower foreleg
   // and the protective shoulder remain dark below that silver band.
   // Broken, swept locks radiate back over the shoulder. Keep their
   // centres in rest space so the markings turn with the skin.
   float u=z-.61*(y-.83)+.22*(y-.88)*(y-.88)+.096*current-.052*x;
   float rake=Noise(float2(19*u+1.63*ends,4*h+3*z))-.5;
   float silver=smoothstep(.657,1.285,h-.29*x+.12*rake);
   float shield=1-smoothstep(.035,.449,abs(z-.32+.23*(h-.861)+.099*current));
   float3 graphite=dot(toned,float3(.299,.595,.106))*float3(1.008,1.009,1.032);
   toned=lerp(toned,graphite,.39+.25*silver);
   float shoulder=smoothstep(.57,.835,h)*(1-smoothstep(1.19,1.40,h))*smoothstep(-.87,-.52,z);
   float grouping=1-smoothstep(-.38,.061,rake+.23*current);
   toned*=1-.086*shield+.073*silver+.094*current-.216*grouping*shoulder;
   toned+=silver*float3(.044,.044,.041)*(.71+.54*ends);
   toned+=shoulder*float3(.064,.061,.056)*smoothstep(.058,.39,rake);
   // Overlapping bundles lie back over the ribs. A soft dark root
   // and a narrower silver point share the same broken centreline.
   float2 locks=float2(79*(u-.108*current+.013*ends-.019*rake),13*y+4.1*z);
   float detail=1-smoothstep(.43,1.16,fwidth(locks.x));
   float clump=Noise(locks);
   float tip=smoothstep(.62,.87,clump)*smoothstep(-.23,.26,ends+.38*current);
   float coat=detail*shoulder*smoothstep(.14,.295,x);
   toned*=1-.088*coat*(1-smoothstep(.17,.51,clump));
   toned+=float3(.046,.042,.037)*tip*coat;
 }
 float trunk=smoothstep(.283,.495,y)*(1-smoothstep(wolf?.345:.485,wolf?.632:.801,z))*
             smoothstep(wolf?-.824:-1.023,wolf?-.592:-.763,z);
 return lerp(dye,toned,trunk);
}

// Two pigment charts per species, registered on the outer corners of the
// orbits in the rest pose. The moving head, dense fibres and lower detail
// surfaces sample the same field. Never project pupils, teeth or nostrils.
float3 HeadMarkings(float3 p,bool wolf,bool elder,float3 dye,out float coverage) {
 float x=abs(p.x),y=p.y,z=p.z;
 float3 eye=wolf?float3(.1321,1.0406,.7171):float3(.1938,.9288,.9392);
 float3 d=float3(x,y,z)-eye;
 float brow=wolf?.435:.404;
 float spread=wolf?.133:.158;
 float2 front=float2((wolf?.517:.522)+(p.x/eye.x)*spread,
                     brow-d.y*(wolf?1.72:1.12)+d.z*(wolf?.43:.25));
 // Unwrap from the brow to the nasal bridge, where the contour runs
 // almost parallel to the front projection. Keep a wide overlap at the cheek.
 float sideEye=wolf?.608:.513;
 float2 side=float2(sideEye+d.z*(wolf?1.17:.871),
                  (wolf?.445:.413)-d.y*(wolf?1.49:.96)+d.z*(wolf?.33:.112));
 float ahead=smoothstep(.0,wolf?.101:.144,d.z);
 float jaw=smoothstep(wolf?.072:.115,wolf?.136:.197,x+ahead*(wolf?.033:.063));
 float temple=smoothstep(.016,wolf?.108:.164,-d.z);
 float turn=max(jaw,temple);
 float bottom=wolf?.812:.915;
 float reach=wolf?smoothstep(.225,.477,z):smoothstep(.428,.635,z);
 float back=wolf?1-smoothstep(.213,.26,x):1-smoothstep(.312,.379,x);
 float pinna=wolf?smoothstep(1.109,1.158,y)*smoothstep(.061,.106,x):
                  smoothstep(1.019,1.125,y)*smoothstep(.162,.213,x);
 float central=1-smoothstep(wolf?.049:.071,wolf?.085:.124,x);
 float variation=Noise(p.zy*float2(29,84)+p.x*37)-.5;
 float bridge=1-smoothstep(wolf?.862:.951,wolf?.952:1.294,z+.045*variation);
 float maxY=wolf?1.181:1.217;
 float face=reach*back*(1-pinna)*bridge*(1-smoothstep(maxY-.059,maxY,y));
 face*=smoothstep(wolf?.743:.505,wolf?.813:.611,y);
 // Keep the forehead chart on the crown, even where the nose tapers.
 turn*=1-central*smoothstep(wolf?.9:.768,wolf?1.01:.899,y);
 float2 f=clamp(front,float2(.075,.114),float2(.929,.875));
 float2 s=clamp(side,float2(.017,.159),float2(.937,.883));
 float2 fp=float2(.5*f.x,f.y),sp=float2(.5+.5*s.x,s.y);
 float3 a,b;
 if(wolf) {
   a=surfaceColorSmall.Sample(surfaceSampler,float3(fp,4)).rgb;
   b=surfaceColorSmall.Sample(surfaceSampler,float3(sp,4)).rgb;
 } else {
   a=surfaceNormalSmall.Sample(surfaceSampler,float3(fp,4)).rgb;
   b=surfaceNormalSmall.Sample(surfaceSampler,float3(sp,4)).rgb;
 }
 // Feather away the silhouette of the projection and the photographed
 // eye socket. Only the mesh supplies the inner lids and the globe.
 float orbit=length(float3(d.x*.82,d.y*1.14,d.z*.85));
 float2 ofront=float2(abs(f.x-(wolf?.517:.522))-spread,f.y-brow);
 float2 oside=s-float2(sideEye,wolf?.445:.413);
 float fa=smoothstep(.032,.053,length(ofront));
 float sb=smoothstep(.028,.051,length(oside));
 fa*=smoothstep(.12,.221,front.y)*(1-smoothstep(.53,.676,f.y)*central);
 sb*=smoothstep(.164,.251,side.y);
 sb*=1-smoothstep(bottom-.047,bottom+.044,s.y);
 sb*=smoothstep(.048,.121,side.x);
 // The boar has mobile ivory cutters. Keep the texture out of their bed.
 if(wolf) {
   sb*=smoothstep(.83,1.31,length((side-float2(.345,.12))/float2(.15,.205)));
   // The lips have their own moving border. Stop at the whisker pad
   // and exclude the dark nostril corners on both sides of the nose.
   fa*=1-smoothstep(.584,.68,front.y)*(1-smoothstep(.097,.144,abs(front.x-.525)));
   sb*=1-smoothstep(.68,.766,side.y-.163*(side.x-.53))*smoothstep(.434,.589,side.x);
 } else {
   float tusk=length((s-float2(.718,.725))*float2(1,.65));
   sb*=smoothstep(.062,.104,tusk);
   sb*=smoothstep(.87,1.31,length((side-float2(.293,.20))/float2(.125,.205)));
   fa*=1-smoothstep(.565,.713,f.y);
 }
 float3 photo=lerp(a*fa,b*sb,turn)/max(.001,lerp(fa,sb,turn));
 photo=lerp(photo,dot(photo,float3(.28,.58,.14)).xxx,elder?.57:(wolf?.095:.36));
 float3 grade=wolf?(elder?float3(.819,.866,.921):float3(.968,.942,.899)):
                  (elder?float3(.81,.847,.889):float3(.997,1.014,1.012));
 coverage=face*smoothstep(.014,.036,orbit)*lerp(fa,sb,turn);
 float3 pigment=min(photo*grade,.878);
 float3 base=lerp(dye,pigment,coverage*(wolf?.884:.69));
 if(wolf) {
   // Above the lip the pale whisker bed ends under the orbit. Keep
   // the nose bridge and the tear line distinct from the lower cheek.
   float bed=smoothstep(.553,.752,z)*(1-smoothstep(.924,.983,z))*
       smoothstep(.062,.098,x)*(1-smoothstep(.898,.982,y-.35*(z-.73)+.039*variation));
   float ridge=smoothstep(.69,.88,z)*(1-smoothstep(.93,1.011,z))*
       smoothstep(.852,.97,y+.29*(z-.801))*(1-smoothstep(.019,.098,x+.017*variation));
   float duct=abs(y-1.002+.485*(z-.733)+.018*variation);
   float tear=(1-smoothstep(.003,.024,duct))*smoothstep(.696,.766,z)*(1-smoothstep(.765,.857,z));
   float browTuft=length(float2((d.z+.012)/.108,(d.y-.055+.29*d.z+.024*variation)/.058));
   base=lerp(base,dye*.72,.48*(1-smoothstep(.32,1.23,browTuft))*smoothstep(.046,.112,x));
   base*=1-.19*bed-.42*ridge-.34*tear;
   base+=bed*float3(.062,.053,.037);
 }
 // Keep the nap on the cupped ears in their own frame, shading the
 // cartilage with the mesh colour. The ear behind the cup is darker.
 // Include depth on the folded edge, where a frontal projection has
 // almost no width and turns individual light hairs into stripes.
 float2 ear=wolf?float2(.747+(x-.133)*.79+.28*(y-1.22),.171-(y-1.22)*.81):
                 float2(.782+(x-.334)*.49+.073*(y-1.174),.214-(y-1.174)*.691);
 ear+=float2(-.53,.31)*(z-(wolf?.543:.713))+.011*variation;
 float2 uv=clamp(ear,wolf?float2(.655,.044):float2(.657,.074),
                     wolf?float2(.84,.329):float2(.921,.354));
 float3 roots=wolf?surfaceColorSmall.Sample(surfaceSampler,float3(uv.x*.5,uv.y,4)).rgb:
                   surfaceNormalSmall.Sample(surfaceSampler,float3(uv.x*.5,uv.y,4)).rgb;
 float earBase=pinna*smoothstep(wolf?.427:.588,wolf?.514:.65,z);
 float inCup=wolf?smoothstep(.531,.588,z):smoothstep(.667,.769,z);
 float2 bowl=wolf?float2((x-(p.x>0?.136:.116))/.057,(y-1.222)/.077):
                   float2((x-.319-.34*(y-1.17))/.092,(y-1.183)/.121);
 float hollow=(1-smoothstep(.48,1.2,length(bowl)+.17*variation))*inCup;
 return lerp(base,roots*(.52+.63*saturate(2*dye.g)),earBase*(.11+.255*inCup))*(1-.46*hollow*earBase);
}

)" R"(
// Mix two offset areas across the edges of the swatch. Use the continuous
// coordinate for sampling so a change of tile never changes the mip level.
float CoatWeave(float2 uv,bool wolf) {
 float2 border=abs(frac(uv)-.5);
 float2 fade=smoothstep(.39,.496,border);
 float3 q=float3(uv,3),r=float3(uv+float2(.43,.37),3);
 float3 a,b;
 if(wolf) {
   a=surfaceColorSmall.Sample(surfaceSampler,q).rgb;
   b=surfaceColorSmall.Sample(surfaceSampler,r).rgb;
 } else {
   a=surfaceNormalSmall.Sample(surfaceSampler,q).rgb;
   b=surfaceNormalSmall.Sample(surfaceSampler,r).rgb;
 }
 float3 sampleTone=lerp(a,b,max(fade.x,fade.y));
 return dot(sampleTone,float3(.29,.55,.16))-(wolf?.459:.31);
}
void WinterCoat(VOut i,bool wolf,inout float3 albedo,inout float roughness,inout float2 slope) {
 float3 p=i.tp;
 float3 dye=WildColour(p,i.tint.rgb,wolf,i.creator.w>.5);
 float head,mantle;
 dye=FlankMarkings(p,wolf,i.creator.w>.5,dye,mantle);
 dye=HeadMarkings(p,wolf,i.creator.w>.5,dye,head);
 if(wolf) {
   // Carry the shoulder ticking down the outside of the radius.
   // The chest and inner leg keep the paler winter undercoat.
   float patch=Noise(float2(p.z+.33*abs(p.x),p.y*.61)*21)-.5;
   float grain=Noise(float2(p.z-.14*p.y,p.y*.43)*95)-.5;
   float h=p.y+.076*patch+.022*grain;
   float fore=smoothstep(.058,.226,p.z)*(1-smoothstep(.47,.568,p.z));
   float outside=smoothstep(.036,.164,abs(p.x)+.026*patch);
   float foreleg=fore*(1-smoothstep(.484,.77,h))*(.58+.42*outside);
   float hock=(1-smoothstep(.18,.42,h))*(1-smoothstep(-.29,-.046,p.z))*smoothstep(-.924,-.672,p.z);
   float heel=smoothstep(.083,.278,h)*(1-smoothstep(.36,.576,h));
   float blade=smoothstep(.246,.481,h)*(1-smoothstep(.54,.76,h));
   dye*=1-(foreleg+.72*hock)*(float3(.162,.194,.223)+.098*blade+.078*heel+.113*patch+.116*grain);
 }
 // The Blender fitting contains real tapered whiskers, separate from
 // the colour of the short coat underneath.
 if(i.hair.y<0 && p.z>(wolf?.726:1.031)) {
   float amount=smoothstep(wolf?.726:1.031,wolf?.78:1.097,p.z);
   // A vibrissa is translucent against the pale jowl. The smallest
   // hairs resolve to a fraction of a pixel in the hunting camera.
   float3 fibre=wolf?max(i.tint.rgb,float3(.202,.168,.132)):i.tint.rgb*1.43;
   albedo=lerp(dye,fibre,amount*(wolf?.79:1));
   slope=0;
   roughness=.63;
   return;
 }
 if(i.hair.z>0) {
   float u=i.hair.x,t=i.hair.y,seed=i.hair.z;
   float guard=frac(seed*42.47),shade=frac(seed*73.321);
   float distal=smoothstep(.39,.89,t+.19*(guard-.5));
   float tip=smoothstep(.74,.99,t+.094*(guard-.5));
   float body=smoothstep(.27,.65,p.y)*(1-smoothstep(wolf?.53:.8,wolf?.81:1.1,p.z));
   float pale=smoothstep(.52,.935,shade);
   // The pale band sits below the black tip on a wolf. On a boar
   // isolated pale ends sit against a much darker, longer shaft.
   float saddle=body*smoothstep(.664,1.07,p.y-.17*abs(p.x));
   float band=lerp(.816,1.051,distal)+pale*distal*(wolf?.405:.414);
   band-=smoothstep(.4,.88,guard)*tip*(wolf?.39+.24*saddle:.17);
   if(!wolf)band=lerp(1,band,.47+.31*body);
   // Only unexpanded ribbons need alpha cutouts and multiple shafts.
   float width=fwidth(u);
   float filaments=1-smoothstep(.047,.23,width);
   float phase=u*6.56+seed*53+.21*sin(t*6+seed*31);
   float strand=sin(phase*6.283185+.32*sin(12*t+9*seed));
   if(i.hairDirection.x<=0) {
     float finish=.64+.36*frac(floor(phase)*.618+seed*71);
     float profile=smoothstep(-.123,.11,finish-t)*smoothstep(0,.127,min(u,1-u));
     profile*=lerp(1,smoothstep(-.83,.03,strand),smoothstep(.24,.86,t)*filaments);
     clip(lerp(1,profile,1-smoothstep(.083,.54,width))-.39);
   }
   float root=smoothstep(.04,.41,t);
   float value=(.842+.306*guard)*lerp(1,band,.64+.36*body)*(1+.17*strand*filaments);
   float3 endColour=dye+min(wolf?.148:.104,dye*.47)*pale*distal*(1-.79*head);
   if(!wolf) {
     float guardTip=smoothstep(.42,.946,guard+.18*shade)*smoothstep(.49,.921,t);
     float neck=smoothstep(.582,1.20,p.y)*(1-smoothstep(.524,.932,p.z));
     endColour+=float3(.221,.21,.189)*guardTip*neck;
   }
   albedo=endColour*value*lerp(.9-.12*body,1,root);
   roughness=lerp(.91,wolf?.72:.65,distal)+.046*(shade-.5);
   slope=0;
   return;
 }
 // Separate charts for flanks, skull, back, legs and frontal surfaces.
 // Blend samples, never UVs. V runs down the shaft, U across it.
 float side=abs(p.x);
 float z=p.z,y=p.y;
 float3 a=abs(normalize(i.tn));
 float brow=smoothstep(wolf?.396:.385,wolf?.633:.714,z);
 float shin=(1-smoothstep(.31,.642,y))*smoothstep(-.84,-.56,z);
 float2 warp=p.zy+p.x*float2(.26,-.16);
 float bend=(Noise(warp*8.4)-.5)*.018+(Noise(warp*28.4)-.5)*.003;
 float flankAngle=atan2(side+.003,y-(wolf?.846:.91));
 float2 flank=float2((wolf?.234:.361)*flankAngle+.321*z-.08*y+bend,-z-.321*y);
 float2 leg=float2(z+.54*p.x-.12*y+1.54*bend,-y+.32*p.x+.11*z+.74*bend);
 float2 front=float2(p.x+.32*bend,-y-.31*z);
 float2 back=float2(p.x+bend,-z-.19*y);
 // Unroll the face around its tapering axis. On the bridge a lateral
 // projection would be edge-on and stretch hairs horizontally across it.
 float centre=wolf?.94-.26*(z-.661):.904-.45*(z-.84);
 float angle=atan2(side+.001,y-centre);
 float radius=wolf?.139:.193;
 float2 cheek=float2(radius*angle+.61*bend+.17*side+(wolf?.45:.80)*z,-z+.18*y+.19*side);
 // Lay short hairs across each ear's own cartilage plane. Projecting
 // the side of the head onto a thin folded rim creates contour bands.
 float pinna=smoothstep(wolf?1.098:1.072,wolf?1.169:1.176,y)*
             smoothstep(wolf?.056:.156,wolf?.112:.228,side)*smoothstep(wolf?.375:.587,wolf?.534:.65,z);
 float3 q=float3(side,y,z);
 float2 ear=wolf?float2(dot(q,float3(.86,-.41,-.30)),dot(q,float3(.37,.91,-.19))):
   (p.x<0?float2(dot(q,float3(.69,-.43,-.58)),dot(q,float3(.60,.79,.14))):
          float2(dot(q,float3(.73,-.13,-.67)),dot(q,float3(.44,.83,.33))));
 float flankNap=CoatWeave(flank*(wolf?2.32:1.94),wolf);
 float skullNap=CoatWeave(cheek*(wolf?3.31:2.8),wolf);
 float earNap=CoatWeave(ear*4.98+.41*bend,wolf)*(wolf?.49:.24);
 float legNap=CoatWeave(leg*float2(5.12,2.75),wolf);
 float topNap=CoatWeave(back*(wolf?2.87:2.17),wolf);
 float frontNap=CoatWeave(front*3.57,wolf);
 float top=smoothstep(.684,.96,a.y)*.81;
 float end=smoothstep(.377,.86,a.z);
 float bodyNap=lerp(lerp(flankNap,topNap,top),frontNap,end);
 float ankle=max(shin,(1-smoothstep(.31,wolf?.634:.713,y))*smoothstep(.068,.157,side)*
                 (1-smoothstep(.66,.852,z)));
 float grain=lerp(lerp(bodyNap,skullNap,brow),lerp(legNap,frontNap,.37*end),ankle);
 grain=lerp(grain,earNap,pinna);
 // Wrap the nap down the instep and over the toe knuckles.
 float pad=wolf?(1-smoothstep(.089,.169,y))*shin:0;
 float padNap=CoatWeave(float2(p.x+.23*bend,z-y)*5.47,wolf);
 grain=lerp(grain,.76*padNap,pad);
 float height=dot(dye,float3(.281,.594,.125));
 float pile=grain*lerp(wolf?.00112:.00135,.00043,brow)+(head*.00068+mantle*.00095)*height;
 slope=float2(ddx(pile),ddy(pile));
 float bright=smoothstep(.051,.42,grain);
 float painted=max(head,.73*mantle);
 float3 exposed=dye+bright*min(.086,dye*.22)*(1-.93*painted);
 // Damp, broken staining around the bearing edge, up the back of
 // the hock and between the toes, in rest space through the stride.
 float silt=Noise(p.xz*39+float2(y*4,y*21));
 float soilHeight=y-(wolf?.024:.054)*silt-.023*grain-.019*Noise(p.zy*91);
 float mud=ankle*(1-smoothstep(.018,wolf?.076:.167,soilHeight))*(wolf?.32+.42*silt:.82);
 exposed=lerp(exposed,exposed*float3(.68,.619,.566)+float3(.04,.033,.025),mud);
 if(!wolf) {
   // Short, downward-growing fibres follow the flexors. Discard the
   // transverse bands of the long body coat above the split hooves.
   float cuff=ankle*smoothstep(.064,.164,side)*smoothstep(.061,.152,abs(z))*
              (1-smoothstep(.562,.746,z))*smoothstep(.077,.147,y+.032*legNap);
   float tendon=z-(z>0?.428-.166*y:-.475-.164*y)+.024*bend;
   float edge=1-smoothstep(.009,.054,abs(tendon-.018));
   float salt=smoothstep(-.21,.37,legNap+.42*frontNap+.28*grain);
   float3 guard=lerp(float3(.135,.122,.109),float3(.324,.308,.282),salt);
   float3 nap=guard*(.91+.145*edge+.14*Noise(leg*float2(57,10))-.15*mud);
   exposed=lerp(exposed,nap,.71*cuff);
   // Short bristles taper to the rooting disc. Break up the abrupt
   // transition from the long hairs on the cheek to the upper snout.
   float muzzle=smoothstep(.894,1.114,z)*(1-smoothstep(1.231,1.353,z+.053*skullNap));
   float crown=smoothstep(.54,.798,y+.38*(z-1.12));
   float hair=smoothstep(-.046,.33,skullNap);
   float3 bridge=lerp(float3(.143,.126,.109),float3(.334,.299,.258),hair);
   exposed=lerp(exposed,bridge,crown*muzzle*.61);
   float browHair=smoothstep(.72,.923,y)*head*(1-pinna);
   exposed*=1+.17*browHair;
 }
 albedo=exposed*clamp(1+grain*lerp(wolf?1.39:1.12,.43,painted)*(1-.42*ankle),.58,1.35);
 roughness=clamp((wolf?.858:.826)-.36*grain,.63,.96);
}


)" R"(
void Pelt(VOut i,float3 weights,inout float3 albedo,inout float roughness,inout float2 slope) {
 if(i.creator.z==1 || i.creator.z==2) {
   WinterCoat(i,i.creator.z==1,albedo,roughness,slope);
   return;
 }
 float3 p=i.tp;
 if(i.creator.z==5 && i.hair.z>0) {
   // A strip tapers in geometry. Lay its fibres root to tip, split the
   // outline into a few wisps up close and converge to solid coverage
   // when the tuft is narrower than two pixels.
   float u=i.hair.x,t=i.hair.y,seed=i.hair.z;
   float width=1-smoothstep(.084,.54,fwidth(u));
   float filament=u*4.5+.17*sin(t*6+seed*17)+seed*83;
   float reach=.72+.28*frac(floor(filament)*.618+seed*71);
   float edge=smoothstep(0,.108,min(u,1-u));
   float coverage=smoothstep(-.11,.095,reach-t)*edge;
   float2 uv=float2(u*.067+.004*sin(t*5+seed*14),.284*t)+float2(seed,frac(seed*12.73));
   float4 lock=surfaceColorSmall.Sample(surfaceSampler,float3(uv,1));
   float3 n=surfaceNormalSmall.Sample(surfaceSampler,float3(uv,1)).xyz;
   slope=FieldSlope(n,uv*.35)*.63;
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
   clip(lerp(1,coverage,width)-.39);
   return;
 }
 float muzzle=smoothstep(.52,1.08,p.z);
 float coarse=Noise(float2(p.z+.41*p.x,p.y-.24*p.x)*5.1);
 float swirl=(coarse-.5)*.024;
 float2 flank=float2(p.z,-p.y);
 float2 back=float2(p.x,p.z);
 float2 end=float2(p.x,-p.y);
 float repeat=3.08;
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
 albedo=dye*hair.rgb*1.31;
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
