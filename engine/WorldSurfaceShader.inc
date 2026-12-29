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
     coverage*=smoothstep(-.92,-.11,grain+.42*(1-t));
     float streak=grain*(1-smoothstep(.035,.12,fwidth(u)));
     albedo=i.tint.rgb*lerp(float3(.95,.93,.90),1.23*lock.rgb,.54)*(.89+.115*t+.15*streak);
     roughness=.89-.14*t+.03*streak;
     slope*=.56;
   } else {
     // Split the ends of the longer guards. Keep the dense roots intact
     // and integrate the strands into the underlying pelt at distance.
     float comb=sin(filament*6.2831853+sin(t*8+23*seed)*.52);
     float fine=1-smoothstep(.043,.16,fwidth(u));
     float split=smoothstep(.2,.87,t)*fine;
     coverage*=lerp(1,smoothstep(-.86,.04,comb),split);
     float3 pigment=lerp(dye*lock.rgb,i.tint.rgb,.26);
     albedo=pigment*(.884+.142*t+.146*fine*comb);
     slope*=.72;
     roughness=.86-.084*t-.048*fine*comb;
   }
   clip(lerp(1,coverage,width)-.39);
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
   float patches=Noise(float2(p.z-p.x*.63,p.y+p.x*.32)*13.8);
   float mottling=(patches-.5)*.063+(coarse-.5)*.091;
   float h=p.y+mottling;
   if(wolf) {
     // Dark saddle, silver hackles, light throat and a short orbital stripe.
     float bib=(1-smoothstep(.61,.90,h))*smoothstep(.12,.46,p.z);
     float chest=smoothstep(.4,.81,p.z)*(1-smoothstep(.785,.912,h));
     float mantle=smoothstep(.69,1.06,h)*(1-smoothstep(.51,.95,p.z));
     float2 band=float2((p.z-.694)/.14,(p.y-.94+.084*(p.z-.694)+.23*mottling)/.048);
     float marking=(1-smoothstep(.34,1.13,length(band)))*smoothstep(.045,.082,abs(p.x));
     float crown=smoothstep(.87,.971,h)*smoothstep(.68,.84,p.z);
     float nose=smoothstep(.95,1.17,p.z);
     dye*=lerp(float3(1.09,1.075,1.015),float3(.65,.735,.83),mantle);
     dye*=max(.48,1-.47*marking-.21*crown-.48*nose);
     dye*=1+.25*max(bib,chest);
     dye*=1-.22*leg-.31*(1-smoothstep(.063,.177,p.y+mottling));
     dye*=lerp(float3(1,1,1),float3(.78,.81,.84),muzzle);
   } else {
     float ridge=smoothstep(.92,1.42,h);
     float temple=smoothstep(.72,.98,p.z)*smoothstep(.84,1.17,h);
     float mud=1-smoothstep(.07,.4,h);
     dye*=lerp(float3(1.21,1.31,1.46),float3(.76,.78,.83),ridge);
     dye*=1+.26*temple-.41*mud-.45*smoothstep(1.09,1.25,p.z);
   }
   // Strands on the short undercoat follow the long guards. Work in
   // undeformed coordinates so the roots cannot swim during a stride.
   float2 combUV=float2(a.x*236,a.y*31);
   float strands=Noise(combUV+swirl*34)-.5;
   float nap=1-smoothstep(.28,1.14,fwidth(combUV.x));
   float grain=strands*weights.x*nap;
   float hPile=grain*.00061;
   slope+=float2(ddx(hPile),ddy(hPile));
   dye*=.795+.253*coarse+.159*patches+.45*grain;
   if(wolf) dye*=1-.14*smoothstep(.87,1.03,h)*muzzle;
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
