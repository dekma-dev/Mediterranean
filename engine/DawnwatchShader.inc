R"(
// One 1K layer contains four repeating surfaces with 16 texel gutters.
// Compute LOD before wrapping so seams do not look like distant pixels.
// Fade to the original material before any sample reaches a neighbouring tile.
void SettlementFinish(VOut i,inout float3 albedo,inout float roughness,inout float2 slope) {
 bool deck=i.creator.x==19;
 bool wood=i.material==3,stone=i.material==2;
 bool house=i.creator.x==25 || i.creator.x==26;
 float2 origin=wood?float2(0,0):stone?float2(.5,0):float2(0,.5);
 float3 axis=abs(i.tn);
 float2 uv=axis.x>max(axis.z,axis.y)?i.tp.zy:axis.y>axis.z?i.tp.xz:i.tp.xy;
 float seed=i.creator.y;
 float2 q=uv*(stone?.74:.52);
 if(house && wood) {
   // Long grain along the rails, upright grain on posts and doors.
   if(i.creator.z==1)uv=uv.yx;
   q=uv*float2(1.42,.83);
   q.x+=.28;
 }
 if(deck) {
  // Orient the split grain along each board, including the mitred courses.
  float2 outer=float2(1.80,2.225)-abs(i.tp.xz);
  bool end=outer.x<.5 && outer.x<outer.y;
  uv=end?i.tp.zx:i.tp.xz;
  q=uv.yx*float2(.91,.42);
  q.y+=i.tint.r*3;
 } else q+=float2(seed,seed*.45);
 float2 dx=ddx(q),dy=ddy(q);
 float lod=log2(max(.001,max(length(dx),length(dy))*480));
 float weight=1-smoothstep(3.4,5.25,lod);
 float3 atlas=float3(origin+(16+480*frac(q))/1024,2);
 float4 sampleColor=surfaceColorSmall.SampleLevel(surfaceSampler,atlas,clamp(lod,0,4));
 float3 n=surfaceNormalSmall.SampleLevel(surfaceSampler,atlas,clamp(lod,0,4)).xyz*2-1;
 float2 grain=float2(-n.x,n.y)/max(.4,n.z);
 float2 gradient=float2(dot(grain,dx),dot(grain,dy));
 float3 base=sampleColor.rgb;
 float strength=.78;
 if(wood) {
  float damp=1-smoothstep(.04,.65,i.tp.y);
  float exposed=Noise(i.wp.xz*1.6+i.wp.y*.3);
  base*=deck?i.tint.rgb*float3(.88,.96,1.14):float3(.68,.56,.45);
  if(deck) {
   float wear=1-smoothstep(.14,.79,abs(i.tp.z+.22));
   base=lerp(base,base*float3(1.18,1.24,1.29),wear*exposed);
   base*=.88+.12*exposed;
  } else base*=1-.29*damp;
  if(house) {
    float cut=Noise(uv*float2(11.3,1.32)+seed*17);
    float silver=smoothstep(.41,.91,cut*.65+.35*exposed);
    base*=lerp(float3(.84,.73,.71),float3(1.16,1.25,1.34),silver);
    base*=clamp(i.tint.r*2.85,.76,1.16);
    base*=.81+.23*cut;
  }
  strength=deck?.96:house?.55:.71;
 } else if(stone) {
  float soak=1-smoothstep(.01,.65,i.tp.y);
  base*=lerp(float3(.94,.92,.89),float3(.55,.61,.55),soak);
  if(house || i.creator.x==27) {
   float patch=Noise(uv*2.2+seed*31);
   float efflorescence=smoothstep(.61,.82,patch+.13*soak);
   base*=.83+.25*patch;
   base=lerp(base,float3(.56,.56,.407),efflorescence*.43);
  }
  strength=house || i.creator.x==27?.43:.62;
 } else {
  base*=float3(.87,.86,.82);
  if(house) {
   float rain=Noise(uv*float2(12,.73)+seed*11);
   float wash=Noise(uv*1.7+.21*rain);
   float fresh=smoothstep(.36,.72,.65*wash+.35*rain);
   base=lerp(base,albedo*float3(1.06,1,.85),fresh*.68);
   base*=lerp(float3(.78,.73,.63),float3(1.09,1.055,.98),rain);
  }
  strength=house?.62:.69;
 }
 float blend=weight*strength;
 albedo=lerp(albedo,base,blend);
 slope=lerp(slope,gradient,blend);
 roughness=lerp(roughness,max(.45,sampleColor.a),blend);
}
)"
