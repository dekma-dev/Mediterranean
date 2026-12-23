R"(
// Forefoot bends in bind space before the ankle/calf skin blend. The
// visible mesh, both cascades and CPU contact probes use one circular arc.
void BendBoot(inout float3 p,inout float3 n,float3 curve) {
 float z=p.z-curve.y;
 if(z<=0)return;
 float along=min(z,curve.z),tip=z-along,radius=curve.z/curve.x;
 float s,c;sincos(along/radius,s,c);
 // The curved section compresses the leather across its upper surface.
 // Apply the inverse transpose of that stretch before rotating the normal.
 float nz=z<curve.z?n.z/max(.12,1-p.y/radius):n.z;
 n.yz=float2(n.y*c+nz*s,nz*c-n.y*s);
 p.yz=float2(radius*s*s/(1+c)+p.y*c+tip*s,curve.y+(radius-p.y)*s+tip*c);
}

// A tilted leg can already be on the far side of the fabric after skinning.
// Project along the OUTSIDE of the original panel, not the shortest path back
// into the leg. In the plane perpendicular to this direction the tapered
// thigh/shin is a segment. Its nearest point provides a rounded support.
float PanelSupport(float3 p,float3 axis,float4 a,float4 b) {
 float3 delta=b.xyz-a.xyz;
 float3 planeDelta=delta-axis*dot(delta,axis);
 float3 offset=p-a.xyz;
 float t=saturate((dot(offset,planeDelta)+.0004*dot(offset,delta))/
                 max(1e-6,dot(planeDelta,planeDelta)+.0004*dot(delta,delta)));
 float4 center=lerp(a,b,t);
 float3 rel=p-center.xyz;
 float along=dot(rel,axis);
 float3 transverse=rel-axis*along;
 float r=center.w+.012;
 float d2=dot(transverse,transverse)/(r*r);
 // A sloping fabric bridge extends beyond the tangent rather than snapping
 // between a cylindrical contact and zero displacement at its silhouette.
 float crown=r*(1-.46*min(d2,1.5));
 return max(0,crown-along)*(1-smoothstep(.86,2.5,d2));
}
void DrapeOverLegs(inout float3 p,inout float3 normal,float3 bind,
                   uint actor,float hem,float4 cut) {
 float freedom=1-smoothstep(.78,.968,bind.y);
 if(freedom<=0)return;
 // Bias the centre panels toward the fore/aft direction. Side vents follow
 // the outside of the corresponding thigh even on a cross-step.
 float2 radial=bind.xz*float2(lerp(.52,.59,cut.w),1);
 float3 axis=float3(radial.x,0,radial.y)*rsqrt(max(1e-6,dot(radial,radial)));
 float push=0;
 [unroll] for(uint side=0;side<2;side++) {
  uint start=actor*RPG_SKIN_ROWS+RPG_SKIN_CONTACT_ROW+side*4;
  float4 hip=bodyRows[start],knee=bodyRows[start+1],ankle=bodyRows[start+2];
  float weight=smoothstep(-.14,.015,bind.x*(side==0?-1:1));
  float thigh=PanelSupport(p,axis,hip,knee);
  float shin=hem<.5?PanelSupport(p,axis,knee,ankle):0;
  push=max(push,weight*max(thigh,shin));
 }
 float fall=saturate((.98-bind.y)/(.98-hem));
 float longCoat=hem<.5?1:0;
 float4 flow=bodyRows[actor*RPG_SKIN_ROWS+RPG_SKIN_CONTACT_ROW+3];
 float phase=fall*5+bind.x*19-bind.z*11;
 float wave=flow.x*(flow.y*cos(phase)-flow.z*sin(phase));
 float response=(.22+longCoat*.42)*fall*fall;
 float twist=flow.w*response;
 float crease=bind.x*73+bind.z*27+fall*1.7+twist*25;
 float pleat=sin(crease);
 float release=(.009+.021*longCoat+(cut.z==4?.012:0))*fall*fall;
 // The waistband stays sewn. Fold the two hanging gores around a
 // rising knee instead of pulling the whole embroidered edge taut.
 // Use rest coordinates so the same folds cast their own shadows.
 float strain=smoothstep(.006,.108,push);
 float dart=abs(bind.x)-(.096+.065*fall+.013*bind.z);
 float feed=freedom*fall*smoothstep(.025,.115,abs(bind.x));
 float gathered=feed*(.48+.52*strain);
 float ridge=exp(-510*dart*dart);
 float returnFold=exp(-880*(dart-.058)*(dart-.058));
 float relief=gathered*(.011*ridge-.007*returnFold);
 float bias=freedom*(release+(.003+.004*longCoat)*pleat*fall+wave*response)+relief;
 float lift=min(push,.185)*freedom;
 float3 tangent=float3(axis.z,0,-axis.x);
 p+=axis*(lift+bias)+tangent*twist;
 p.y+=lift*(.19+.16*fall)+abs(wave)*response*.54;
 // Rotate the crease toward its support while keeping the two faces of the
 // lined hem oppositely lit. A pressed fold relaxes as contact is released.
 float facing=dot(normal,axis);
 float foldSlope=(12.32*(dart-.058)*returnFold-11.22*dart*ridge)*gathered;
 normal=normalize(normal+axis*facing*lift*4-
     tangent*facing*(fall*(cos(crease)*.23+wave*3.4)+foldSlope*axis.z*sign(bind.x)));
 // When the cuisse swings up it supports the skirt from underneath.
 // A horizontal projection alone leaves the braid inside the upper rim
 // or stretches the front into a shelf. Lift the front along the worn
 // plate's inclined face. Keep the rear vents and the waistband free.
 [branch] if(cut.z==1 && hem>.5 && bind.z>0) {
  float front=smoothstep(0,.082,bind.z)*freedom;
  [unroll] for(uint leg=0;leg<2;leg++) {
   uint base=actor*RPG_SKIN_ROWS+RPG_SKIN_CONTACT_ROW+leg*4;
   float4 root=bodyRows[base],joint=bodyRows[base+1];
   float2 along=joint.yz-root.yz;
   float len=max(.001,length(along));
   along/=len;
   float rising=smoothstep(.28,.73,along.y);
   float2 face=float2(along.y,-along.x);
   float2 q=p.yz-root.yz;
   float span=dot(q,along)/len;
   float4 centre=lerp(root,joint,saturate(span));
   float dx=(p.x-centre.x)/max(.001,centre.w);
   float edge=1-smoothstep(.55,1.15,abs(dx));
   float extent=smoothstep(-.05,.22,span)*(1-smoothstep(.95,1.32,span));
   float clearance=centre.w*(1-.34*dx*dx)+.014;
   float depth=clamp(clearance-dot(q,face),0,.15);
   float amount=front*rising*extent*edge;
   float press=amount*smoothstep(0,.026,depth);
   p.yz+=face*press*depth;
   float3 support=float3(.54*dx,face);
   normal=normalize(normal+support*(dot(normal,support)*press/max(.001,dot(support,support))));
  }
  // The thigh pushes from inside. The two leaves of the suspended
  // defence provide the opposite stop. Project only the fabric under
  // their curved footprint, letting the loose centre and side vents move.
  [unroll] for(uint panel=0;panel<2;panel++) {
   uint row=actor*RPG_SKIN_ROWS+RPG_SKIN_NORMAL_ROW+RPG_SKIN_DRAPE_ROW+panel*4;
   float4 socket=bodyRows[row];
   [branch] if(socket.w>0) {
    float4 pin=bodyRows[row+1];
    float3 upper=bodyRows[row+2].xyz,lower=bodyRows[row+3].xyz;
    float3 down=cross(pin.xyz,upper);
    float3 relative=p-socket.xyz;
    float along=dot(relative,down);
    float across=abs(dot(relative,pin.xyz))/socket.w;
    float bottom=smoothstep(pin.w-.023,pin.w+.015,along);
    float3 face=normalize(lerp(upper,lower,bottom));
    float3 offset=relative-down*pin.w;
    float coverage=(1-smoothstep(.94,1.34,across))*smoothstep(-.018,.012,along)*
                   (1-smoothstep(.224,.275,along))*smoothstep(0,.06,bind.z);
    // Soft backing between the braid and metal, including the overlap
    // under the rolled lip. Preserve the opposite normal on the lining.
    float depth=clamp(dot(offset,face)+.012+.006*saturate(across*across),0,.104);
    float contact=coverage*smoothstep(0,.01,depth);
    p-=face*(depth*contact);
    normal=normalize(normal+face*(dot(normal,face)*contact*.66));
   }
  }
 }
}

// Bind-space border, twin couched threads and woven lozenges. Use the same
// coordinates on both garment LODs and fade the stitch before it aliases.
float BraidLine(float d,float band,float pixel) {
 return 1-smoothstep(band-pixel,band+pixel,abs(d));
}
// A turned welt, stitched toe cap, crossed lacing and rolled shaft.
// Work in the original last so the details stay fixed on the flexing vamp.
void BootLeather(inout float3 base,inout float rough,float3 p,float bend,float petite,float pixel) {
 float z=p.z*(1+.075*petite);
 float h=p.y;
 // Align the centre seam with the fitted sole below the stationary cuff.
 float x=abs(p.x)-lerp(.18,.173-.29*z+.003*petite,smoothstep(.088,.157,h));
 float u=abs(x);
 float resolved=1-smoothstep(.003,.009,pixel);
 float angle=atan2(x,z-.02);
 float welt=1-smoothstep(.019-pixel,.022+pixel,h);
 float groove=BraidLine(h-.012,.002,pixel);
 float stitch=BraidLine(h-.024,.0016,pixel)*smoothstep(.25,.42,abs(frac(angle*19)-.5));
 float crown=smoothstep(.026,.055,h);
 float cap=z-.117+4*x*x;
 float seam=BraidLine(cap,.002,pixel)*crown;
 float lip=h-.25+z*.13;
 float top=BraidLine(lip,.024,pixel);
 float strap=BraidLine(h-.151+.16*z,.014,pixel);
 float piping=max(BraidLine(abs(lip)-.017,.002,pixel),BraidLine(h-.159+.16*z,.002,pixel));
 float front=smoothstep(.005,.042,z)*(1-smoothstep(.097,.113,z))*smoothstep(.082,.109,h);
 float tab=front*(1-smoothstep(.025,.034,u));
 float eyelet=frac((z-.01)*40);
 float ring=length(float2(u-.021,(eyelet-.5)*.025));
 float studs=BraidLine(ring-.004,.0017,pixel)*front;
 float lace=tab*BraidLine(abs(eyelet-.5)*.044+u*.51-.017,.0026,pixel);
 float crease=(.5+.5*sin(z*280+u*22))*smoothstep(.033,.070,h)*BraidLine(z-.091,.026,pixel);
 float3 tan=float3(.49,.295,.141);
 base*=lerp(1,.36,welt)*(1-.55*groove-.42*seam)*(1-bend*.52*crease);
 base*=1-.38*max(top,max(strap,tab));
 base=lerp(base,tan*.50,BraidLine(h-.019,.0018,pixel));
 base=lerp(base,tan, resolved*max(max(piping,stitch),max(lace,studs)));
 base=lerp(base,float3(.69,.45,.20),resolved*studs);
 rough=lerp(rough,.35,saturate(.52*crown+.32*top+.38*studs));
 // Burnished calf seam, hand-sewn welt and oblique keeper. Keep both
 // sides registered in the native boot frame through heel roll.
 [branch] if(h>.266) {
  float lateral=abs(p.x)-lerp(.174,.179,petite);
  float depth=p.z+.023-petite*(p.x>0?0:.006);
  float side=atan2(lateral,depth);
  float edge=.391+.011*cos(side)+.004*sin(side)+.0025*cos(3*side-.45)-h;
  float joint=h-.312-.008*sin(side-.32)+.004*cos(2*side);
  float band=BraidLine(joint-.007,.011,pixel);
  float back=BraidLine(lateral,.007,pixel)*(1-smoothstep(-.032,0,depth));
  float scored=max(BraidLine(abs(joint-.007)-.008,.0015,pixel),BraidLine(edge-.014,.0014,pixel));
  float sewn=BraidLine(edge-.009,.0011,pixel)*smoothstep(.12,.31,abs(frac(side*8)-.5));
  float stud=length(float2((side-1.08)*.064,joint-.007));
  base*=1-.38*band-.24*back;
  base=lerp(base,float3(.37,.218,.102),.73*resolved*max(scored,sewn));
  base=lerp(base,float3(.58,.378,.156),resolved*(1-smoothstep(.002,.004+pixel,stud)));
  rough=lerp(rough,.61,.58*band);
 }
}

void Doublet(inout float3 base,inout float rough,float3 q,float cut,float pixel) {
 // Draw the needlework across the posed surcoat, never the sleeves, cuff or
 // pouches. The centre motif sits between the independently worn shoulders.
 float chest=smoothstep(.058,.115,q.z)*(1-smoothstep(.158,.21,abs(q.x)))*
             smoothstep(.979,1.035,q.y)*(1-smoothstep(1.469,1.53,q.y));
 float x=abs(q.x),y=q.y-1.30;
 float thin=1-smoothstep(.0025,.011,pixel);
 bool stole=cut==4, guard=cut==1, hunt=cut==2;
 float seam=stole?x-(.079+.15*y):guard?abs(x-.107)-.20*y:
            hunt?q.x-.76*y:x-.047-.37*y;
 float w=stole?.044:guard?.025:hunt?.033:.019;
 float band=BraidLine(seam,w,pixel);
 float gold=BraidLine(abs(seam)-w*.82,.0028,pixel);
 float braid=abs(frac(y*(hunt?13:18)+.5)-.5);
 gold=max(gold,thin*BraidLine(abs(seam)+braid*w*1.56-w*.62,.0019,pixel)*band);
 // A sunrise for the priest, a faceted compass and inner cabochon for
 // the mage. Use finite radii at the centre and soften at distance.
 float2 uv=float2(q.x,y-(guard?.074:.016));
 float radius=length(uv);
 float angle=atan2(uv.y,uv.x+.000001);
 float edge=guard?abs(uv.x)+abs(uv.y*.81):stole?radius:abs(uv.x)+abs(uv.y)*.72;
 float disc=hunt?0:BraidLine(edge,.046,pixel);
 float bezel=BraidLine(edge-.042,.004,pixel)+BraidLine(edge-.018,.003,pixel);
 float rays=stole?cos(angle*12):cos(angle*8);
 float filigree=smoothstep(.63,.88,rays)*(1-smoothstep(.033,.042,edge));
 float clasp=hunt?0:max(saturate(bezel),max(thin*filigree,1-smoothstep(.009,.013,radius)));
 float3 facing=stole?float3(.05,.117,.18):guard?float3(.22,.078,.036):
               hunt?float3(.16,.075,.036):float3(.087,.055,.156);
 float3 wire=stole?float3(1,.666,.208):guard?float3(.68,.41,.177):
             hunt?float3(.68,.52,.28):float3(.56,.75,.92);
 float weave=dot(base,float3(.25,.6,.15));
 // The scout has two small canvas pockets. A folded leather flap, inset
 // seam and brass stud follow each pocket below the diagonal baldric.
 if(hunt) {
  float2 pouch=float2(x-.103,q.y-1.278);
  float2 bounds=abs(pouch)-float2(.044,.054);
  float outline=max(max(bounds.x,bounds.y),abs(pouch.x)-pouch.y-.082);
  float cover=chest*(1-smoothstep(-pixel,pixel,outline));
  float flap=pouch.y-.009-.38*abs(pouch.x);
  float lid=smoothstep(-pixel,pixel,flap);
  float seamEdge=BraidLine(outline+.006,.0015,pixel);
  float stitch=max(seamEdge,BraidLine(flap-.005,.0016,pixel))*thin;
  float rivet=BraidLine(length(pouch-float2(0,.020)),.0065,pixel);
  float3 leather=lerp(base*.75,float3(.28,.142,.068)*(.52+weave),lid);
  leather*=1-.58*BraidLine(flap+.003,.003,pixel);
  base=lerp(base,lerp(leather,wire,max(stitch*.68,rivet)),cover);
  rough=lerp(rough,.26,cover*rivet);
 }
 float metal=lerp(gold,clasp,disc)*chest;
 base=lerp(base,facing*(.73+weave),band*chest);
 base=lerp(base,float3(.025,.04,.065),disc*chest);
 base=lerp(base,wire*(.78+weave),metal);
 rough=lerp(rough,.30,metal);
}
void TailoredBorder(inout float3 base,inout float rough,float3 q,float cut,float hem,float pixel,float stitch) {
 if(hem>.79) {Doublet(base,rough,q,cut,pixel);return;}
 bool stole=cut==4, arcane=cut==3;
 float2 circumference=q.xz*float2(.76,1);
 float a=atan2(circumference.x,circumference.y+.000001);
 float h=q.y-hem;
 float depth=stole?.108:arcane?.086:.046;
 float center=h-depth*.52;
 float front=smoothstep(.04,.13,q.z);
 float width=stole?.057:arcane?.031:.014;
 float seam=abs(q.x)-(.062+.025*saturate(h));
 float trim=max(BraidLine(center,depth*.5,pixel),front*BraidLine(seam,width,pixel));
 float edging=max(BraidLine(abs(center)-depth*.40,.0035,pixel),
                  front*BraidLine(abs(seam)-width*.82,.003,pixel));
 float thread=1-smoothstep(.003,.016,pixel);
 float repeat=abs(frac(a*(stole?14:18)/3.14159265+.5)-.5);
 float brocade=BraidLine(abs(center)+repeat*depth*.68-depth*.245,.0026,pixel);
 float inlay=BraidLine(abs(seam)+abs(frac(h*10)-.5)*.091-width*.65,.003,pixel)*front;
 float gold=max(edging*(.28+.72*stitch),max(brocade,inlay)*thread*trim*stitch);
 float3 facing=stole?float3(.075,.145,.20):arcane?float3(.11,.08,.19):
              cut==2?float3(.085,.13,.095):float3(.205,.073,.04);
 float3 wire=stole?float3(.95,.65,.21):arcane?float3(.54,.72,.84):float3(.66,.39,.145);
 float weave=dot(base,float3(.25,.6,.15));
 base=lerp(base,facing*(.7+weave*1.8),trim*.90);
 // Tarnished couching, patched twill and a recessed double welt.
 // Both frayed sections and knots are tied to the unposed panel.
 float patina=sin(17*a+q.y*35)+.54*sin(51*a-81*h)+.26*cos(123*a+h*47);
 float rubbed=smoothstep(.06,1.32,patina);
 float ridge=abs(center)-depth*.40;
 float channel=BraidLine(ridge+.0045,.0024,pixel)*trim;
 float brink=BraidLine(h-.004,.0027,pixel);
 float cutEdge=smoothstep(.001,.017,h);
 float nap=thread*.5*(sin(h*433+4*sin(9*a))+.63*sin(a*87+53*h));
 float whip=thread*BraidLine(ridge-.0015,.0014,pixel)*
    smoothstep(.14,.32,abs(frac(a*142/3.14159265+ridge*73)-.5));
 float soot=(1-smoothstep(.01,.14,h))*(.16+.25*rubbed);
 base*=1-.42*channel-.32*brink-soot+.085*nap;
 float intact=lerp(.88,.43,rubbed);
 float3 aged=wire*float3(.74,.69,.61)*(.71+weave+.13*nap);
 base=lerp(base,aged,gold*intact*cutEdge);
 base+=wire*(.24*whip*stitch+.10*brink*rubbed);
 rough=lerp(rough,.46+.22*rubbed,gold);
}
)"
