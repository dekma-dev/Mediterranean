R"(
// One 1K layer contains four repeating surfaces with 16 texel gutters.
// Compute LOD before wrapping so seams do not look like distant pixels.
// Fade to the original material before any sample reaches a neighbouring tile.
void SettlementFinish(VOut i,inout float3 albedo,inout float roughness,inout float2 slope) {
 bool deck=i.creator.x==19;
 bool wood=i.material==3,roof=i.material==5,stone=i.material==2;
 float2 origin=wood?float2(0,0):stone?float2(.5,0):roof?float2(.5,.5):float2(0,.5);
 float3 axis=abs(i.tn);
 float2 uv=axis.x>max(axis.z,axis.y)?i.tp.zy:axis.y>axis.z?i.tp.xz:i.tp.xy;
 float seed=i.creator.y;
 float2 q=uv*(roof?.68:stone?.74:.52);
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
  strength=deck?.96:.71;
 } else if(roof) {
  // Stagger the fired tile courses on both pitches.
  float2 row=float2(uv.x*3.6,(abs(i.tp.y)*.71+abs(i.tp.z)*.71)*3.25);
  row.x+=floor(row.y)*.5;
  float2 f=frac(row);
  float tile=Hash(floor(row));
  float width=min(.18,max(.016,max(length(dx),length(dy))*4));
  float bevel=smoothstep(.018-width,.075+width,min(f.x,1-f.x));
  float lip=smoothstep(.01-width,.085+width,f.y);
  float mask=lerp(1,bevel*lip,1-smoothstep(2.6,4.7,lod));
  float warm=smoothstep(.04,.35,i.tint.r-i.tint.b+.12);
  float3 pigment=lerp(float3(.45,.55,.72),float3(1,.51,.34),warm);
  base*=pigment*(.76+tile*.36)*(.65+.35*mask);
  float height=.004*(mask-.4*f.y);
  gradient+=float2(ddx(height),ddy(height));
 } else if(stone) {
  base*=lerp(float3(.64,.67,.67),float3(.94,.92,.89),smoothstep(.01,.65,i.tp.y));
  strength=.62;
 } else {
  base*=float3(.87,.86,.82);
  strength=.69;
 }
 float blend=weight*strength;
 albedo=lerp(albedo,base,blend);
 slope=lerp(slope,gradient,blend);
 roughness=lerp(roughness,max(.45,sampleColor.a),blend);
}
)"
