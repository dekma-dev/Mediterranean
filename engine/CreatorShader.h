// Included between scene-shader literals. Compact, shared by color and shadows.
R"(
StructuredBuffer<uint3> creatorDeltas : register(t21);
Texture2D<float4> creatorColor : register(t22);
Texture2D<float4> creatorNormal : register(t23);
Texture2D<float4> creatorExpression : register(t24);
cbuffer CreatorWeights : register(b1) { float4 creatorWeights[384]; };
void MorphIdentity(inout float3 p,inout float3 n,float vertex,float slot,float count) {
 if(slot<1 || slot>32 || vertex<1)return;
 uint3 row=creatorDeltas[(uint)vertex-1];
 uint identity=((uint)slot-1)*12;
 [loop] for(uint j=0;j<(uint)clamp(count,0,41);++j) {
   float encoded=creatorWeights[identity+j/4][j%4];
   uint k=(uint)(encoded*.25);float weight=encoded-k*4-2;
   uint bits=k<32?row.y:row.z,flag=1u<<(k&31);
   if((bits&flag)==0)continue;
   uint offset=row.x+countbits(bits&(flag-1u))+(k>=32?countbits(row.y):0u);
   uint3 packed=creatorDeltas[offset];
     float3 d=float3(f16tof32(packed.x&65535),f16tof32(packed.x>>16),f16tof32(packed.y&65535));
     float3 dn=float3(f16tof32(packed.y>>16),f16tof32(packed.z&65535),f16tof32(packed.z>>16));
     p+=d*weight;n+=dn*weight;
 }
 n=normalize(n);
}
float2 CreatorUV(float2 uv,uint layer) {
 float4 r=layer==0?float4(0,0,1024,1024):layer<=4?float4(1024+(layer-1)*256,0,256,512):
   layer<=7?float4(1024+(layer-5)*256,512,256,256):layer==8?float4(1024,768,1024,256):float4(1792,512,256,256);
 return (r.xy+2.5+saturate(float2(uv.x,1-uv.y))*(r.zw-5))/float2(2048,1024);
}
float CreatorHairCoverage(float3 hair) {
 if(hair.z>.8)return 1;
 return creatorColor.Sample(fontSampler,CreatorUV(hair.xy,8)).a;
}
float3 CreatorMappedNormal(float3 n,float3 wp,float2 uv,float3 map,float strength) {
 float3 a=ddx(wp),b=ddy(wp);float2 u=ddx(uv),v=ddy(uv);float det=u.x*v.y-u.y*v.x;
 if(abs(det)<1e-12)return n;
 float3 t=(a*v.y-b*u.y)/det,bt=(b*u.x-a*v.x)/det;
 t=normalize(t-n*dot(t,n));bt=normalize(bt-n*dot(bt,n));
 return normalize(n+strength*(t*(map.x*2-1)+bt*(map.y*2-1)));
}
)"
