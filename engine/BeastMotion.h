#pragma once
#include "engine/AuthoredAssets.h"
#include "engine/QuadrupedRig.h"
#include <cmath>

namespace authored {
// Additive combat over the accepted wolf clips and the boar presentation rig.
// Bone indices follow the preserved Frostfang 30-joint export (neck 4,
// head 5, jaw 6, ears 7/8). No source mesh, clip, weight or bind pose is rebuilt.
inline void ApplyBeastCombat(visual::BodyPalette& palette,Asset asset,float attack,Gesture gesture) {
 using namespace DirectX;
 const auto unit=[](float value){return std::isfinite(value)?std::clamp(value,0.f,1.f):0.f;};
 // An authored strike already includes the lunge and skull arc.
 // Do not add the old procedural thrust to the same movement.
 const float collapse=unit(gesture.collapse);
 const bool performing=gesture.beast.Active() && (asset==Asset::Wolf)==(gesture.beast.role<bestiary::Role::Boar);
 if(performing)bestiary::Apply(palette,gesture.beast,collapse);
 const float strength=performing?0.f:unit(attack)*(1-collapse);
 const auto bounded=[](float v,float limit){return std::isfinite(v)?std::clamp(v,-limit,limit):0.f;};
 const bool wolf=asset==Asset::Wolf;
 // Transfer weight across the withers after touchdown. The skull
 // counter-rotates while looking ahead. Neither layer enters paw IK.
 const auto& clip=gesture.beast;
 const bool heavy=clip.role==bestiary::Role::Leader || clip.role==bestiary::Role::Matriarch;
 const float phase=bounded(clip.cycle,1.f)*XM_2PI;
 const float bound=unit(clip.bound)*(wolf?1-unit(clip.reverse):1.f);
 const float reaction=unit(clip.reaction.weight);
 const float moving=performing?unit(clip.moving)*(1-collapse)*(1-unit(clip.attack.weight))*(1-reaction):0.f;
 const float gallop=wolf?bound*moving:0.f;
 // The imported pelvis sinks through late propulsion. Return that
 // compression as extension before the next forefoot loads. Transport
 // the sacrum and brush together and ease the lift through the loin.
 const float recoil=unit(.5f+.5f*std::cos(phase-5.11f));
 const float launch=gallop*(.028f+.114f*recoil*recoil);
 const float tuck=gallop*(.5f+.5f*std::cos(phase-1.92f));
 // The fore pair load just after phase zero, the hind pair half a
 // stride later. The earlier, mirrored lead takes the first shoulder.
 const float cross=std::sin(phase-.45f)*(1-.62f*bound)*moving*(wolf && !heavy?-1.f:1.f);
 const float front=std::cos(phase-(heavy?.58f:.48f));
 const float impulse=std::cos(2*phase-(heavy?1.19f:.98f));
 const float settle=(std::sin(2*phase-.68f)*(1-bound)+
                     (wolf?.80f*impulse+.20f*front:std::sin(phase-1.17f))*bound)*moving;
 const float bank=(heavy?.053f:.039f)*cross*(wolf?1.f:.35f);
 const float nod=wolf?.022f*settle+.049f*front*gallop:.012f*settle;
 const float headAngle=-nod*.64f+(wolf?-.22f:.30f)*strength+bounded(gesture.headPitch,wolf?.22f:.52f)*(1-collapse);
 const auto headRotation=XMMatrixRotationX(headAngle)*XMMatrixRotationY(bounded(gesture.headYaw,wolf?.37f:.20f)*(1-collapse));
 const float neckHeight=wolf?.80f:1.f,neckForward=wolf?.29f:.45f;
 const auto head=XMMatrixTranslation(0,-neckHeight,-neckForward)*headRotation*
   XMMatrixTranslation(0,neckHeight,neckForward+(wolf?.10f:0.f)*strength);
 // Open from the hinge in skull space. The closing stroke crosses
 // the damage marker even when the viewer seeks directly to that key.
 float gape=unit(gesture.jaw)*.10f;
 if(wolf && performing) {
   gape=.158f*gallop*(1.f+.27f*std::cos(phase-1.09f));
   if(clip.attack.weight>0 && (clip.attack.action==bestiary::Action::Snap || clip.attack.action==bestiary::Action::Maul)) {
     const auto& marks=bestiary::Get(clip.role,clip.attack.action).marks;
     const float t=bounded(clip.attack.frame,120.f)/marks[1];
     const auto ramp=[&](float a,float b){const float u=unit((t-a)/(b-a));return u*u*(3-2*u);};
     const float open=ramp(.24f,.76f)*(1-ramp(heavy?.946f:.924f,heavy?1.129f:1.103f));
     gape+=(heavy?.514f:.565f)*open*unit(clip.attack.weight)*(1-reaction);
   }
 }
 const float jawAngle=gape*(1-collapse);
 const auto jawRotation=XMMatrixRotationX(jawAngle);
 const auto jaw=XMMatrixTranslation(0,-.846f,-.716f)*jawRotation*XMMatrixTranslation(0,.846f,.716f);
 const auto mandible=jaw*XMLoadFloat4x4(&palette.joints[5]);
 const auto mandibleRotation=jawRotation*XMLoadFloat4x4(&palette.normals[5]);
 const auto bodyRotation=XMMatrixRotationRollPitchYaw(bounded(gesture.pitch,.22f)+nod,
   bounded(gesture.yaw,.18f)+cross*.031f,bounded(gesture.roll,.18f)+bank);
 const auto body=XMMatrixTranslation(0,-.75f,0)*bodyRotation*XMMatrixTranslation(0,.75f+bounded(gesture.hip,.06f)-settle*(heavy?.014f:.009f),0);
 // The wolf solves the fold of the wrists and hocks in local space
 // first. Its support frame is composed in quadruped::Apply.
 const auto support=wolf?quadruped::Support{XMMatrixIdentity(),XMMatrixIdentity()}:
                         quadruped::SupportFrame(gesture,performing);
 // The Frostfang bind mesh has its crown at the level of the withers.
 // Lift from the thoracic inlet and turn the skull back at the actual
 // poll. Jaw, nose, ears and eyes must all inherit the same second arc.
 const bool alert=wolf && performing && collapse<1.f;
 XMMATRIX raise=XMMatrixIdentity(),liftNeck=raise,level=raise,levelHead=raise;
 float drive=0,catchLoad=0,earFold=0;
 if(alert) {
   const float bite=unit(clip.attack.weight)*(1-reaction)*(1-collapse);
   if(bite>0 && (clip.attack.action==bestiary::Action::Snap || clip.attack.action==bestiary::Action::Maul)) {
     const auto& m=bestiary::Get(clip.role,clip.attack.action).marks;
     const auto ramp=[](float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);};
     const float t=bounded(clip.attack.frame,120.f);
     const float out=(t-m[1])/float(m[2]-m[1]);
     drive=bite*ramp((t-.70f*m[0])/(m[1]-.70f*m[0]))*(1-ramp(out/.54f));
     catchLoad=bite*ramp(out/.19f)*(1-ramp((out-.19f)/.56f));
   }
   const float load=unit(clip.attack.weight)*(1-reaction)+reaction;
   const float carry=(1-collapse)*(1-.46f*load-moving*(.19f+.28f*bound));
   const auto pivot=XMVector3TransformCoord(XMVectorSet(0,.93f,.225f,1),XMLoadFloat4x4(&palette.joints[3]));
   const auto skull=XMLoadFloat4x4(&palette.joints[5])*head;
   const auto occiput=XMVectorSet(0,1.01f,.626f,1);
   const auto neck=XMVector3TransformCoord(occiput,skull)-pivot;
   // Let the chest take the landing. Adjust the actual cervical arc,
   // not just skull pitch, so the eyes can follow a shallower path.
   // During compression the head trails the plunging shoulders.
   const float rest=(heavy?.437f:.472f)*carry;
   const float elevation=std::atan2(XMVectorGetY(neck),XMVectorGetZ(neck));
   const float target=.651f-.463f*bound-.087f*std::cos(phase-.97f)*bound;
   const float angle=rest+moving*(.48f+.39f*bound)*(target-elevation-rest)+
                     .135f*catchLoad-.061f*drive;
   raise=XMMatrixRotationX(-angle);
   liftNeck=XMMatrixTranslationFromVector(-pivot)*raise*
       XMMatrixTranslationFromVector(pivot+XMVectorSet(0,.025f*carry,
           .077f*carry+gallop*(.037f-.018f*front),0));
   const auto poll=XMVector3TransformCoord(occiput,skull*liftNeck);
   // On a grade the animal looks towards its target, without tipping
   // the whole muzzle and chin back through the full slope angle.
   const float grade=bounded(gesture.supportPitch,.38f);
   const auto aim=XMVector3TransformNormal(skull.r[2],bodyRotation);
   const float pitch=std::atan2(XMVectorGetY(aim),XMVectorGetZ(aim));
   const float yaw=std::atan2(XMVectorGetX(aim),XMVectorGetZ(aim));
   const float steady=(.31f+.42f*bound)*moving+.46f*bite;
   const float slope=.54f*carry+(.21f+.23f*bound)*moving+.51f*bite;
   const float tip=.075f*carry-grade*slope+steady*(pitch+.087f)+.038f*drive;
   // Pull across the bite as the forequarters load. A shield stop
   // arrests the larger animal's head before it can turn through.
   const float pull=heavy?0.f:.102f*catchLoad-.032f*drive;
   level=XMMatrixRotationX(angle+tip)*XMMatrixRotationY(pull-yaw*(.43f*bite+.36f*gallop))*
         XMMatrixRotationZ(-.73f*pull);
   levelHead=XMMatrixTranslationFromVector(-poll)*level*XMMatrixTranslationFromVector(poll);
   earFold=moving*.048f+gallop*(.399f+.125f*std::cos(phase-1.28f))+
           bite*.172f+drive*.521f+catchLoad*.106f+reaction*.16f*(1-collapse);
 }
 // Counterbalance the stride with a held brush. Rotate the chain from
 // its posed sacral attachment, then let the two distal sections trail
 // it. Pivoting all three segments at the bind rump stretched the tip.
 XMMATRIX brush=XMMatrixIdentity(),brushRotation=brush;
 // Carry some of that load in the trot, too. Speed can change
 // abruptly while the four legs move through the blended gait.
 const float balance=.76f*moving+.12f*gallop+.72f*drive+.26f*catchLoad;
 const auto sacrum=XMVectorSet(0,.716f,-.651f,1);
 if(wolf && balance>0) {
   const auto root=XMVector3TransformCoord(sacrum,XMLoadFloat4x4(&palette.joints[19]));
   const auto tip=XMVector3TransformCoord(XMVectorSet(0,.17f,-1.05f,1),XMLoadFloat4x4(&palette.joints[21]));
   const auto direction=root-tip;
   const float droop=std::atan2(XMVectorGetY(direction),XMVectorGetZ(direction));
   const float sway=std::atan2(XMVectorGetX(direction),XMVectorGetZ(direction));
   const float trail=.43f-.257f*gallop-.098f*drive;
   brushRotation=XMMatrixRotationY(-.54f*balance*sway)*XMMatrixRotationX((.68f+.18f*gallop)*balance*(droop-trail));
   brush=XMMatrixTranslationFromVector(-root)*brushRotation*XMMatrixTranslationFromVector(root);
 }
 for(unsigned bone=0;bone<visual::paletteBones;++bone) {
  auto transform=XMLoadFloat4x4(&palette.joints[bone]);
  auto rotation=XMLoadFloat4x4(&palette.normals[bone]);
  if(!wolf && performing && bone<=1 && moving>0) {
    // Load the forequarters just after the front contact pair. The head
    // follows half a beat later. Control roll about the rib cage rather
    // than at ground level: a stiff neck cannot orbit the feet on a bank.
    const bool skull=bone==1;
    const float lead=heavy?1.f:-1.f;
    const float beat=phase-(heavy?.48f:.38f)-(skull?.46f:0.f);
    const float pitchLoad=std::cos(beat)*bound;
    const float vertical=std::cos(2*beat);
    const float pitch=skull?.087f+.006f*bound+.037f*pitchLoad:
                            .011f+.161f*pitchLoad+.014f*vertical*(1-bound);
    const float roll=lead*(skull?.031f:.047f)*std::sin(beat);
    const float swing=lead*(skull?-.047f:.021f)*std::cos(beat);
    const auto target=XMMatrixRotationRollPitchYaw(pitch,swing,roll);
    const auto anchor=skull?XMVectorSet(0,.78f,1.105f,0):XMVectorSet(0,.8f,0,0);
    const auto centre=XMVector3TransformCoord(anchor,transform);
    // A single suspension, following the hind push. Delay the snout
    // rather than coupling it to each little vertical step of the ribs.
    const float suspension=.5f+.5f*std::cos(phase-4.38f-(skull?.39f:0.f));
    const float compression=.5f+.5f*std::cos(beat);
    const float bodyY=(heavy?.745f:.757f)-.021f*bound-
                      (heavy?.022f:.017f)*vertical*(1-bound);
    const float arc=skull?bodyY-.039f-.066f*pitchLoad+.018f*bound*suspension:
                          bodyY+bound*(.115f*suspension*suspension-.035f*compression*compression);
    const float w=(skull?.73f:.78f)*moving;
    const auto pose=XMVectorSet(lead*(skull?.026f:.018f)*std::sin(beat),arc,
                               XMVectorGetZ(centre)+(skull?.038f*bound*std::sin(beat):0.f),1);
    rotation=XMMatrixRotationQuaternion(XMQuaternionSlerp(XMQuaternionRotationMatrix(rotation),
                                         XMQuaternionRotationMatrix(target),w));
    transform=XMMatrixTranslationFromVector(-anchor)*rotation*XMMatrixTranslationFromVector(XMVectorLerp(centre,pose,w));
  }
  if(wolf && bone==6) {
    transform=mandible;rotation=mandibleRotation;
  }
  if(wolf && (bone==7 || bone==8)) {
    const float side=bone==7?1.f:-1.f;
    const float twitch=bounded(gesture.ears,.15f)*(1-collapse);
    const float listen=twitch*(1.f+side*bounded(gesture.headYaw,.35f));
    const auto earRotation=XMMatrixRotationZ(side*listen)*XMMatrixRotationY(-side*listen*1.24f);
    const auto hinge=XMVector3TransformCoord(XMVectorSet(side*.098f,1.084f,.594f,1),transform);
    transform*=XMMatrixTranslationFromVector(-hinge)*earRotation*XMMatrixTranslationFromVector(hinge);
    rotation*=earRotation;
    if(earFold>0) {
      // Bend from the moving base of the pinna, never the bind origin.
      const auto ear=XMVector3TransformCoord(XMVectorSet(side*.098f,1.084f,.594f,1),transform);
      const auto fold=XMMatrixRotationX(-earFold*(1+side*.052f))*XMMatrixRotationZ(-side*earFold*.31f);
      transform*=XMMatrixTranslationFromVector(-ear)*fold*XMMatrixTranslationFromVector(ear);
      rotation*=fold;
    }
  }
  if(wolf && bone>=19 && bone<=21) {
    const float segment=float(bone-19);
    const float lag=std::sin(phase-1.28f-.43f*segment)*moving;
    const auto hinge=bone==19?sacrum:
                     bone==20?XMVectorSet(0,.57f,-.823f,1):XMVectorSet(0,.39f,-.966f,1);
    const auto pivot=XMVector3TransformCoord(hinge,transform*brush);
    const float follow=std::cos(phase-1.68f-.68f*segment)*moving;
    const auto tailRotation=XMMatrixRotationX(.010f*settle+(.048f+.052f*bound)*follow-.075f*catchLoad)*
                            XMMatrixRotationY((.065f+.014f*segment)*lag);
    brush*=XMMatrixTranslationFromVector(-pivot)*tailRotation*XMMatrixTranslationFromVector(pivot);
    brushRotation*=tailRotation;
    transform*=brush;
    rotation*=brushRotation;
    if(gesture.tail!=0) {
      const auto idle=XMMatrixRotationY(bounded(gesture.tail,.15f)*(1-collapse));
      transform*=XMMatrixTranslation(0,-.68f,.56f)*idle*XMMatrixTranslation(0,.68f,-.56f);
      rotation*=idle;
    }
  }
  if(wolf && bone>=1 && bone<=3) {
    const float section=float(bone)-2;
    const auto twist=XMMatrixRotationRollPitchYaw(section*.43f*nod,-section*.029f*cross,section*bank);
    transform*=XMMatrixTranslation(0,-.73f,0)*twist*XMMatrixTranslation(0,.73f,0);
    rotation*=twist;
    // The loins round as the hind feet advance, then flatten over
    // the extended stride. Keep both ends attached to their girdles.
    if(bone==2)transform*=XMMatrixTranslation(0,.014f*tuck-.015f*front*gallop+.012f*catchLoad,0);
  }
  if((wolf && bone>=4 && bone<=8) || (!wolf && bone==1)) {transform*=head;rotation*=headRotation;}
  if(alert && bone>=4 && bone<=8) {
    transform*=liftNeck;rotation*=raise;
    if(bone>=5) {transform*=levelHead;rotation*=level;}
  }
  // Recoil/banking affects the trunk and head; planted legs keep their clip pose.
  if((wolf && ((bone>=1 && bone<=8) || (bone>=19 && bone<=21))) || (!wolf && bone<=1)) {
    transform*=body;rotation*=bodyRotation;
  }
  if(gallop>0 && bone>0 && bone<=21) {
    const bool rear=bone==1 || bone>=19;
    const float settleBlade=.025f*gallop-.018f*gallop*front;
    // Rise through the loaded hind pair. Waiting for the airborne
    // peak folds the femur flat while the hock takes all of push-off.
    const float thrust=.5f+.5f*std::cos(phase-4.15f);
    const float rise=.078f*gallop*thrust*thrust;
    const float height=rear?launch+rise:bone==2?.66f*launch+.026f*tuck+.41f*rise:
                       bone==3 || bone>=9?.50f*launch+settleBlade:
                       .26f*launch+.012f*gallop;
    const float coil=rear?.008f*tuck-.12f*launch+.35f*rise:
                     bone==2?.01f*tuck:.185f*launch-.02f*tuck;
    transform*=XMMatrixTranslation(0,height,coil);
  }
  if(!wolf) {transform*=support.transform;rotation*=support.rotation;}
  // A boar cuts up and out. The inside tusk passes the leg as the
  // snout clears it, before the forelegs compress. Work in supported
  // space so a cross-slope cannot carry the whole head off its socket.
  if(!wolf && performing && bone<=1 && clip.attack.weight>0 &&
      (clip.attack.action==bestiary::Action::Maul || clip.attack.action==bestiary::Action::Snap)) {
    const auto& marks=bestiary::Get(clip.role,clip.attack.action).marks;
    const float t=bounded(clip.attack.frame,120.f)/marks[1];
    const auto smooth=[&](float a,float b){const float u=unit((t-a)/(b-a));return u*u*(3-2*u);};
    const float weight=unit(clip.attack.weight)*(1-collapse)*(1-reaction);
    const float side=heavy?-1.f:1.f;
    const float heave=smooth(.93f,1.18f)*(1-smooth(1.2f,1.46f));
    const auto nape=XMVectorSet(0,.93f,.48f,1);
    if(bone==0) {
      const float sweep=unit((t-.55f)/.9f);
      const float twist=side*weight*std::sin(XM_PI*sweep)*std::sin(XM_2PI*sweep);
      const auto socket=XMVector3TransformCoord(nape,transform);
      const auto hook=XMMatrixRotationRollPitchYaw(.035f*twist*side,.06f*twist,.091f*twist);
      transform*=XMMatrixTranslationFromVector(-socket)*hook*XMMatrixTranslationFromVector(socket);
      rotation*=hook;
      // Share the lift with the shoulders, keeping the pelvis seated.
      const auto hip=XMVector3TransformCoord(XMVectorSet(0,.82f,-.49f,1),transform);
      const auto rise=XMMatrixRotationX(-.096f*heave*weight);
      transform*=XMMatrixTranslationFromVector(-hip)*rise*XMMatrixTranslationFromVector(hip);
      rotation*=rise;
    } else {
      const float blend=weight*smooth(.54f,.88f)*(1-smooth(1.33f,1.71f));
      if(blend>0) {
        const auto base=XMVector3TransformCoord(nape,XMLoadFloat4x4(&palette.joints[0]));
        const float brake=smooth(1.02f,1.162f)*(1-smooth(1.22f,1.49f));
        // Once the cutter has passed, turn the snout away below the
        // sword hand. Withdraw about the base of the neck, not the feet.
        const float check=heavy?0.f:smooth(1.043f,1.208f)*(1-smooth(1.33f,1.56f));
        const float reach=(heavy?0.f:.026f*smooth(.84f,.99f)*(1-smooth(1.f,1.14f)))-.102f*brake-.043f*check;
        const auto socket=base+XMVectorSet(side*.044f*brake,.018f*heave-.042f*check,reach,0);
        const float cut=smooth(.876f,1.168f)*(1-smooth(1.182f,1.47f));
        const float grade=bounded(gesture.supportPitch,.38f);
        const float pitch=.48f+1.50f*grade-.92f*cut-(.48f+.42f*grade)*smooth(1.19f,1.51f)
                          +(heavy?0.f:.144f*heave)+.284f*check;
        const float pass=std::clamp((.366f-side*XMVectorGetX(socket))/.93f,-.12f,.52f);
        const float yaw=side*(pass+.252f*smooth(1.012f,1.21f)+.142f*check);
        const float roll=.18f*bounded(gesture.supportRoll,.30f)-side*.084f*cut;
        const auto target=XMQuaternionRotationRollPitchYaw(pitch,yaw,roll);
        const auto centre=XMVectorLerp(XMVector3TransformCoord(nape,transform),socket,blend);
        rotation=XMMatrixRotationQuaternion(XMQuaternionSlerp(XMQuaternionRotationMatrix(rotation),target,blend));
        transform=XMMatrixTranslationFromVector(-nape)*rotation*XMMatrixTranslationFromVector(centre);
      }
    }
  }
  XMStoreFloat4x4(&palette.joints[bone],transform);
  XMStoreFloat4x4(&palette.normals[bone],rotation);
 }
}
// Collapse happens after paw corrections, around the same supported ground
// plane. Otherwise an absolute foot target fights the fall and tears the limbs.
inline void ApplyBeastCollapse(visual::BodyPalette& palette,Asset asset,Gesture gesture) {
 using namespace DirectX;
 const auto bound=[](float v,float limit){return std::isfinite(v)?std::clamp(v,-limit,limit):0.f;};
 const float collapse=std::clamp(bound(gesture.collapse,1),0.f,1.f);if(collapse<=0)return;
 const float roll=collapse*XM_PIDIV2;
 const auto rotation=XMMatrixRotationZ(roll);
 // Use the same supporting flank at every distance. A decimated flank can
 // recede by 3 cm, so the old 15 mm padding left distant bodies floating.
 const auto& catalog=Metadata();
 const unsigned first=unsigned(asset)*lodCount;
 float flank=catalog[first].bounds.minimum.x;
 for(unsigned lod=1;lod<lodCount;++lod)flank=std::min(flank,catalog[first+lod].bounds.minimum.x);
 const auto fall=rotation*XMMatrixTranslation(0,-flank*std::sin(roll)+.005f*collapse,0);
 const auto groundRotation=XMMatrixRotationRollPitchYaw(bound(gesture.supportPitch,.38f),0,bound(gesture.supportRoll,.30f));
 const auto ground=groundRotation*XMMatrixTranslation(0,bound(gesture.supportLift,.18f),0);
 const auto transform=XMMatrixInverse(nullptr,ground)*fall*ground;
 const auto normals=XMMatrixTranspose(groundRotation)*rotation*groundRotation;
 for(unsigned b=0;b<visual::paletteBones;++b) {
   XMStoreFloat4x4(&palette.joints[b],XMLoadFloat4x4(&palette.joints[b])*transform);
   XMStoreFloat4x4(&palette.normals[b],XMLoadFloat4x4(&palette.normals[b])*normals);
 }
}
}
