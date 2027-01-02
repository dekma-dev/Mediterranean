#include "engine/Audio.h"
#include "engine/AcousticDesign.h"
#include "engine/RecordedAudio.h"
#include <algorithm>
#include <cmath>

namespace sound {
namespace {
constexpr float pi=3.14159265359f;
float Tone(float hz,float t) { return std::sin(2*pi*hz*t); }
std::int16_t Pcm(float value) { return std::int16_t(std::clamp(value,-.95f,.95f)*32767); }
}
float Sweep(float from,float to,float duration,float t) {
  // Integrate frequency so falling and rising sweeps have continuous phase.
  return std::sin(2*pi*(from*t+.5f*(to-from)*t*t/duration));
}
float Decay(float t,float attack,float rate) {
  return t<0?0:std::min(t/attack,1.f)*std::exp(-rate*t);
}
float Bell(float hz,float t) {
  if(t<0) return 0;
  return Decay(t,.006f,5.f)*(Tone(hz,t)+.28f*Tone(hz*2.01f,t)+.09f*Tone(hz*3.98f,t));
}
float Metal(float hz,float t) {
  if(t<0) return 0;
  // Inharmonic modes with separately damped partials: a short metal contact,
  // distinct from the musical bell stack reserved for magic.
  return Decay(t,.002f,18.f)*(Tone(hz,t)+.45f*Tone(hz*1.47f,t)*std::exp(-12*t)+
    .22f*Tone(hz*2.09f,t)*std::exp(-30*t));
}
bool IsStep(Cue cue) {return cue==Cue::Step || (cue>=Cue::StepGrass && cue<=Cue::StepWood) || (cue>=Cue::PawGrass && cue<=Cue::HoofWood);}
bool IsLanding(Cue cue) {return cue==Cue::Land || (cue>=Cue::LandGrass && cue<=Cue::LandWood);}
Cue GroundCue(const rpg::WorldMap& map,rpg::Vec2 p,bool landing) {
  if(!std::isfinite(p.x) || !std::isfinite(p.z)) return landing?Cue::LandGrass:Cue::StepGrass;
  if(rpg::platform::Contains(p.x,p.z))
    return landing?Cue::LandWood:Cue::StepWood;
  const auto surface=map.SurfaceAt(p);
  if(surface.paving>=.5f) return landing?Cue::Land:Cue::Step;
  if(surface.dirt>=.5f) return landing?Cue::LandDirt:Cue::StepDirt;
  return landing?Cue::LandGrass:Cue::StepGrass;
}
float CueLevel(Cue cue) {
  // A full cart produces a contact every half-turn. Leave speech, combat
  // warnings and the two manual hammer blows above that rolling rhythm.
  if(cue==Cue::Axle)return .27f;
  if(cue==Cue::ForkAccord || cue==Cue::ForkClash)return .72f;
  if(cue==Cue::BellFracture || cue==Cue::EchoWarning)return .82f;
  if(cue==Cue::FocusingGlass)return .46f;
  if(cue==Cue::FillPail || cue==Cue::Quench || cue==Cue::HammerBrace)return .69f;
  if(cue==Cue::WarriorEffort)return .48f;
  if(cue==Cue::BowDraw || cue==Cue::FireGather || cue==Cue::FrostGather || cue==Cue::ArcaneGather || cue==Cue::HolyGather)return .55f;
  return cue>=Cue::PawGrass && cue<=Cue::HoofWood?.23f:cue==Cue::UiClick?.35f:IsStep(cue)?.35f:cue==Cue::Jump?.55f:IsLanding(cue)?.75f:1.f;
}
unsigned CuePriority(Cue cue) {
  if(cue==Cue::ForkAccord || cue==Cue::ForkClash || cue==Cue::EchoWarning)return 5;
  if(cue==Cue::BellFracture)return 4;
  if(IsStep(cue) || cue==Cue::UiClick)return 1;
  if(IsPreparation(cue) || cue==Cue::WarriorEffort || cue==Cue::Jump)return 2;
  if(cue==Cue::RamBrace || cue==Cue::BossPrepare || cue==Cue::EnemyPrepare || cue==Cue::Interrupt || cue==Cue::Hurt)return 5;
  if(cue==Cue::GateImpact || cue==Cue::Hit || cue==Cue::HeavyHit || cue==Cue::ArrowImpact || cue==Cue::ArrowPierce || cue==Cue::ArrowPin ||
     cue==Cue::FireImpact || cue==Cue::FrostImpact || cue==Cue::ArcaneImpact || cue==Cue::HolyImpact ||
     cue==Cue::MeteorImpact || cue==Cue::FirestormImpact || cue==Cue::HolySanctuary || cue==Cue::ShieldBlock)return 4;
  return 3;
}
unsigned EffectVariants(Cue cue) {
  // Cache short physical takes in threes; long spell composites alternate two
  // takes to keep the normal effect/ambience bank below its six-MiB budget.
  switch(cue) {
    case Cue::BowTwin:case Cue::BowVolley:case Cue::BowDeadeye:case Cue::WarriorFinisher:return 3;
    case Cue::ArrowPierce:case Cue::MeteorFall:case Cue::MeteorImpact:case Cue::FirestormImpact:
    case Cue::HolyJudgment:case Cue::HolySanctuary:return 2;
    default:return std::max(1u,RecordingVariants(cue));
  }
}
int SelectVoice(const std::array<unsigned,12>& priorities,unsigned incoming) {
  const auto victim=std::min_element(priorities.begin(),priorities.end());
  return *victim<incoming?int(victim-priorities.begin()):-1;
}
Cue CreatureGroundCue(const rpg::WorldMap& map,rpg::Vec2 position,bool hoof) {
 const auto surface=GroundCue(map,position);
 const int offset=surface==Cue::StepDirt?1:surface==Cue::Step?2:surface==Cue::StepWood?3:0;
 return Cue(int(hoof?Cue::HoofGrass:Cue::PawGrass)+offset);
}
float CuePitch(Cue cue,unsigned sequence) {
  constexpr float offsets[]={-.65f,.35f,-.2f,.8f,0.f,-.4f,.55f};
  const float range=cue==Cue::Mend || cue==Cue::Potion || cue==Cue::Interrupt || cue==Cue::Song || cue==Cue::Holy || cue==Cue::HolyJudgment || cue==Cue::HolySanctuary?.012f:
    IsStep(cue)?.085f:.045f;
  return 1+offsets[sequence%7]*range;
}
float EmitterPitch(Cue cue,unsigned sequence,rpg::Vec2 source) {
  // Bronze bells have fixed pitches. The same note must survive repeats,
  // save/load and other intervening sounds. Reuse the existing struck rim.
  if(cue==Cue::WatchBell) {
    constexpr float ratios[3]={4.f/3,1,.75f};
    for(int i=0;i<3;++i)
      if(rpg::SaltMill::Distance(source,rpg::SaltMill::bays[i])<.05f)return ratios[i];
  }
  return CuePitch(cue,sequence);
}
float MixGain(float previous,float peakLoad,float seconds) {
  const float target=std::min(.85f,.70f/std::max(.0001f,peakLoad));
  // Attenuate immediately before voices start; recover over 180 ms as tails
  // finish, avoiding sudden upward gain jumps when a buffer leaves the pool.
  const float dt=std::isfinite(seconds)?std::clamp(seconds,0.f,.1f):0;
  return previous>=target?target:previous+(target-previous)*-std::expm1(-dt/.18f);
}
Placement Place(rpg::Vec2 offset,float cameraYaw) {
  return Place3D({offset.x,0,offset.z},cameraYaw);
}
Placement Place3D(AcousticPoint offset,float cameraYaw) {
  if(!particles::Finite(offset) || !std::isfinite(cameraYaw)) return {0,0,0};
  const float distance=std::hypot(std::hypot(offset.x,offset.z),offset.y);
  // Preserve nearby warning readability; soften the edge of the 18 m range.
  const float fade=std::clamp((18.f-distance)/4.f,0.f,1.f);
  const float gain=fade*fade*(3-2*fade)/(1+.025f*distance*distance);
  const float pan=std::clamp((offset.x*std::cos(cameraYaw)-offset.z*std::sin(cameraYaw))/std::max(1.f,distance),-1.f,1.f);
  const float angle=(pan+1)*pi*.25f;
  return {gain,std::cos(angle),std::sin(angle)};
}
static std::vector<std::int16_t> FullEffect(Cue cue,unsigned variant);
std::vector<std::int16_t> Generate(Cue cue,unsigned variant) {
  // Composite layers use their complete recordings. Only the final voice
  // can release a tail that stays below -60 dBFS through the last sample.
  auto pcm=FullEffect(cue,variant);
  size_t end=pcm.size();
  while(end && std::abs(int(pcm[end-1]))<=32)--end;
  constexpr size_t fade=sampleRate/100;
  if(end && pcm.size()-end>fade) {
    for(size_t n=0;n<fade;++n)pcm[end+n]=std::int16_t(int(pcm[end+n])*int(fade-1-n)/int(fade));
    pcm.resize(end+fade);
    pcm.shrink_to_fit();
  }
  return pcm;
}
static std::vector<std::int16_t> FullEffect(Cue cue,unsigned variant) {
  auto recorded=RecordedEffect(cue,variant);if(!recorded.empty())return recorded;
  if(cue>=Cue::BowTwin && cue<Cue::Count) {
    // Compose from the same physical recordings / acoustic palette. Secondary
    // transients describe the ability; peak normalization keeps headroom fixed.
    std::vector<float> mix;unsigned layerIndex=0;
    const auto layer=[&](Cue source,float delay,float gain,float rate=1.f) {
      const auto pcm=FullEffect(source,(variant+layerIndex++)%3);const size_t start=size_t(delay*sampleRate);
      const size_t length=size_t(pcm.size()/rate);mix.resize(std::max(mix.size(),start+length));
      for(size_t n=0;n<length;++n){const float at=float(n)*rate;const auto i=size_t(at);
        const float value=pcm[i]+(pcm[std::min(i+1,pcm.size()-1)]-pcm[i])*(at-float(i));
        mix[start+n]+=value*gain;}
    };
    switch(cue) {
      case Cue::BowTwin:layer(Cue::Bow,0,1);layer(Cue::Bow,.063f,.80f,1.07f);break;
      case Cue::BowVolley:layer(Cue::BowHeavy,0,1);layer(Cue::Bow,.035f,.65f,1.12f);layer(Cue::Bow,.075f,.5f,.94f);break;
      case Cue::ArrowPierce:layer(Cue::ArrowImpact,0,1,.78f);layer(Cue::Bow,.018f,.28f,1.3f);break;
      case Cue::FrostShatter:layer(Cue::FrostRelease,0,1,.86f);layer(Cue::FrostImpact,.045f,.7f,1.12f);layer(Cue::FrostImpact,.12f,.35f,.72f);break;
      case Cue::ArcaneSurge:layer(Cue::ArcaneRelease,0,1,.8f);layer(Cue::ArcaneImpact,.035f,.8f);layer(Cue::ArcaneImpact,.15f,.35f,1.18f);break;
      case Cue::HolyJudgment:layer(Cue::Holy,0,1,.89f);layer(Cue::HolyImpact,.045f,.7f);break;
      case Cue::MeteorFall:layer(Cue::FireGather,0,.7f,.80f);layer(Cue::Fire,.04f,.55f,.65f);break;
      case Cue::MeteorImpact:layer(Cue::FireImpact,0,1,.68f);layer(Cue::LandDirt,.025f,.60f,.70f);layer(Cue::FireImpact,.12f,.35f,1.15f);break;
      case Cue::FirestormImpact:layer(Cue::FireImpact,0,1,.80f);layer(Cue::Fire,.08f,.60f,.90f);layer(Cue::FireImpact,.18f,.42f,1.12f);break;
      case Cue::HolySanctuary:layer(Cue::HolyImpact,0,1,.75f);layer(Cue::HolyMend,.045f,.55f,.90f);break;
      case Cue::BowDeadeye:layer(Cue::BowHeavy,0,1,.82f);layer(Cue::ArrowImpact,.016f,.22f,1.15f);break;
      case Cue::WarriorFinisher:layer(Cue::Heavy,0,1);layer(Cue::WarriorEffort,.012f,.48f,.95f);break;
      case Cue::ShieldReady:layer(Cue::BowDraw,0,.45f,.8f);layer(Cue::Hit,.07f,.62f,.72f);break;
      case Cue::ShieldBlock:layer(Cue::HeavyHit,0,1,1.18f);layer(Cue::ArrowImpact,.012f,.65f,.70f);break;
      case Cue::ArrowPin:
        // Impact first, two short wooden contacts as the tether catches.
        layer(Cue::ArrowImpact,0,1,.93f);layer(Cue::StepWood,.052f,.52f,1.42f);
        layer(Cue::StepWood,.096f,.39f,1.14f);layer(Cue::BowDraw,.076f,.32f,1.55f);break;
      case Cue::Pounce:
        layer(Cue::LandDirt,0,.82f,1.14f);layer(Cue::WolfBite,.033f,.96f,.86f);
        layer(Cue::PawGrass,.14f,.38f,1.32f);break;
      case Cue::TuskSweep:
        layer(Cue::BoarRush,0,.86f,.83f);layer(Cue::HoofDirt,.075f,.70f,.75f);
        layer(Cue::HoofDirt,.16f,.53f,1.14f);break;
      case Cue::MusterHorn: {
        // Lip attack into the open fifth, with two much quieter reflections
        // off the palisade. Bend the partials together to keep phase continuous.
        mix.resize(size_t(1.018f*sampleRate));
        for(size_t n=0;n<mix.size();++n) {
          const float time=float(n)/sampleRate;
          for(float delay:{0.f,.089f,.224f}) {
            const float t=time-delay;
            if(t<0)continue;
            const float envelope=std::min(1.f,t/.094f)*std::exp(-std::max(0.f,t-.445f)*10.5f);
            const float phase=2*pi*(110*t-.35f*(1-std::exp(-17*t))+.021f*std::sin(t*27));
            const float edge=.42f+.58f*std::min(1.f,t/.22f);
            const float body=.62f*std::sin(phase)+.69f*std::sin(phase*2)+.46f*std::sin(phase*3);
            const float bite=edge*(.22f*std::sin(phase*4)+.16f*std::sin(phase*5)+.073f*std::sin(phase*7));
            mix[n]+=envelope*(body+bite)*std::exp(-11.f*delay);
          }
        }
        break;
      }
      case Cue::FillPail: case Cue::Quench: case Cue::Axle: case Cue::HammerBrace: case Cue::FocusingGlass: {
        // Filtered water, intermittent wheel contacts and freely decaying
        // resonators. Keep all timing in seconds, independent of render rate.
        const bool steam=cue==Cue::Quench;
        const float span=steam?.69f:cue==Cue::FillPail?.47f:cue==Cue::Axle?.206f:cue==Cue::HammerBrace?.427f:.69f;
        mix.resize(size_t(sampleRate*span));
        unsigned seed=0x5e11011u+variant*97531u;
        auto random=[&](){seed=1664525u*seed+1013904223u;return (seed>>8)*(1.f/16777216.f);};
        const float tune=1.f+.025f*(int(variant%3)-1);
        float bass=0,air=0;
        for(size_t n=0;n<mix.size();++n) {
          const float t=float(n)/sampleRate,noise=2*random()-1;
          bass+=.042f*(noise-bass);air+=.36f*(noise-air);
          if(cue==Cue::FocusingGlass) {
            const float f=534.f*tune;
            const float beat=Tone(f,t)+.7f*Tone(f*1.004f,t)+.53f*Tone(f*2.39f,t);
            mix[n]=.35f*beat*Decay(t,.069f,3.8f)+.21f*Metal(f*3,t)
              +.12f*(air-bass)*Decay(t,.028f,12.f);
            if(t>.137f)mix[n]+=.28f*Tone(f*1.498f,t-.137f)*Decay(t-.137f,.018f,2.95f);
          } else if(cue==Cue::Axle || cue==Cue::HammerBrace) {
            const bool wheel=cue==Cue::Axle;
            const float pitch=(wheel?98.f:166.f)*tune;
            for(float offset:{0.f,wheel?.103f:.231f}) {
              const float u=t-offset;
              if(u<0)continue;
              const float strike=offset==0?1.f:wheel?.37f:.83f;
              mix[n]+=strike*((Tone(pitch,u)+.56f*Tone(pitch*1.78f,u)+bass)*Decay(u,.003f,wheel?39:28)
                +1.19f*(air-bass)*Decay(u,.001f,94.f)+.24f*Metal(pitch*6,u));
            }
            if(wheel)mix[n]+=.21f*Tone(269*tune+38*std::sin(t*16),t)*Decay(t,.065f,10.f)+.38f*bass*Decay(t,.023f,7.f);
            else mix[n]+=.25f*Tone(841*tune,t)*Decay(t,.004f,6.f);
          } else {
            const float flow=.79f+.18f*Tone(9.73f,t)+.1f*Tone(13.13f,t);
            mix[n]=flow*(1.9f*bass+.47f*air)*Decay(t,.039f,steam?8.f:6.f);
            if(steam && t>.052f)mix[n]+=.65f*(noise-air+.58f*(air-bass))*Decay(t-.052f,.13f,3.86f);
            if(!steam)mix[n]+=.15f*Metal(672*tune,t)+.13f*Tone(131+77*t,t)*Decay(t,.04f,6.4f);
          }
        }
        // Entrained bubbles have short, pitched attacks at staggered times.
        if(steam || cue==Cue::FillPail)for(int j=0;j<68;++j) {
          const float q=random(),start=.38f*q*q,f=360+2140*random();
          const float gain=(.045f+.14f*random())*(1-start);
          for(size_t k=size_t(sampleRate*start);k<mix.size();++k) {
            const float u=float(k)/sampleRate-start;
            if(u<0)continue;
            if(u>.08f)break;
            mix[k]+=gain*Tone(f*(1+u*1.6f),u)*Decay(u,.001f,96.f);
          }
        }
        break;
      }
      case Cue::Ballista:
        layer(Cue::Bow,0,1,.62f);layer(Cue::LandWood,.013f,.74f,.84f);
        for(int k=0;k<4;++k)layer(Cue::ShieldBlock,.024f+.041f*k,.32f-.068f*k,1.48f-.12f*k);
        break;
      case Cue::RamBrace:
        // The ratchet accelerates as the suspended beam is hauled back.
        layer(Cue::BowDraw,0,.85f,.52f);
        for(float at:{.012f,.114f,.19f,.244f})layer(Cue::HoofWood,at,.66f,1.24f-1.46f*at);
        break;
      case Cue::GateImpact:
        layer(Cue::LandWood,0,1,.59f);layer(Cue::HeavyHit,.018f,.6f,.71f);
        layer(Cue::HoofWood,.113f,.56f,.81f);layer(Cue::StepWood,.26f,.42f,.83f);
        layer(Cue::ShieldBlock,.198f,.22f,.78f);
        for(size_t n=0;n<mix.size();++n) {
          const float t=float(n)/sampleRate;
          mix[n]+=.51f*Tone(64,t)*Decay(t,.008f,11.8f)+.28f*Tone(114,t)*Decay(t,.007f,9);
        }
        break;
      case Cue::ForkAccord:case Cue::ForkClash:case Cue::EchoWarning: {
        // The two prongs respond in a fifth on a good line. A close,
        // beating pair means the beam missed a bell. A falling answer warns
        // of the circular strike even when the caster is off camera.
        const bool echo=cue==Cue::EchoWarning;
        const float root=echo?196.f:329.63f;
        const float answer=echo?146.83f:cue==Cue::ForkAccord?root*1.5f:root-14.1f;
        // Keep these dry. The world reverb supplies the tail and the
        // warning must clear before the impact, even on a slow sidestep.
        mix.resize(size_t(sampleRate*(echo?.39f:.219f)));
        for(size_t i=0;i<mix.size();++i) {
          const float t=float(i)/sampleRate;
          auto prong=[](float pitch,float u){
            return (Tone(pitch,u)+.33f*Tone(pitch*2.008f,u))*Decay(u,.004f,9.2f)+
                   .24f*Metal(3.41f*pitch,u)+.22f*Tone(6.21f*pitch,u)*Decay(u,.002f,17.f);
          };
          mix[i]=.84f*prong(root,t)+prong(answer,t-(echo?.096f:.037f));
          if(echo)mix[i]+=.65f*prong(answer*.75f,t-.191f)+
            .55f*Sweep(112.f,56.f,.39f,t)*Decay(t,.062f,5.3f);
        }
        break;
      }
      case Cue::BellFracture: {
        mix.resize(size_t(sampleRate*.316f));
        // A split bronze rim loses its low mode abruptly. Loose fragments
        // make separate, progressively lighter contacts with the stone.
        for(size_t i=0;i<mix.size();++i) {
          const float t=float(i)/sampleRate;
          mix[i]=(.68f*Tone(118.6f,t)+.42f*Tone(237.8f,t))*Decay(t,.003f,9.2f)+
                 (.49f*Tone(303.f,t)+.31f*Tone(310.2f,t)+.22f*Tone(510.f,t))*Decay(t,.001f,9.4f)+
                 .51f*Metal(1146.f,t)+.34f*Metal(713.f,t-.067f)+.24f*Metal(941.f,t-.132f)+
                 .18f*Metal(1698.f,t-.194f)+.09f*Metal(1502.f,t-.236f);
        }
        break;
      }
      case Cue::WatchBell: {
        // A swung bronze bell gives two contacts. The partials drift apart
        // during decay. Keep the wooden clapper much shorter than the rim.
        mix.resize(size_t(sampleRate*2.35f));
        const float hz=174.f+float(variant%3)*1.8f;
        for(size_t i=0;i<mix.size();++i) {
          const float t=float(i)/sampleRate;
          for(unsigned strike=0;strike<2;++strike) {
            const float u=t-strike*.61f;
            if(u<0)continue;
            const float hum=Tone(hz,u)*.48f+Tone(hz*2.016f,u)*.35f+Tone(hz*2.023f,u)*.26f;
            const float body=Tone(hz*2.394f,u)*.47f+Tone(hz*3.014f,u)*.25f+Tone(hz*4.061f,u)*.23f;
            const float edge=Tone(hz*5.39f,u)*.28f+Tone(hz*6.89f,u)*.21f;
            mix[i]+=(strike?.82f:1.f)*(hum*Decay(u,.015f,1.85f)+body*Decay(u,.004f,2.6f)+
              edge*Decay(u,.002f,5.4f)+.38f*Metal(1280.f,u)+.6f*Tone(94.f,u)*Decay(u,.002f,28.f));
          }
        }
        break;
      }
      case Cue::RopeSnap:
        layer(Cue::BowDraw,0,.45f,1.35f);layer(Cue::Bow,.09f,.64f,.66f);
        layer(Cue::StepWood,.17f,.37f,1.27f);break;
      case Cue::Bandage:
        layer(Cue::StepGrass,0,.6f,.68f);layer(Cue::BowDraw,.025f,.24f,1.52f);
        layer(Cue::StepGrass,.128f,.51f,1.09f);break;
      case Cue::BowLetDown:
        layer(Cue::BowDraw,0,.68f,1.4f);layer(Cue::StepDirt,.042f,.18f,1.6f);
        mix.resize(std::min(mix.size(),size_t(sampleRate*.19f)));break;
      case Cue::ScoutEvasion:layer(Cue::StepDirt,0,.8f,.82f);layer(Cue::BowDraw,.018f,.48f,1.14f);break;
      default:break;
    }
    if(cue>=Cue::MeteorFall && cue<Cue::MusterHorn && cue!=Cue::WatchBell)mix.resize(std::min(mix.size(),size_t(sampleRate*(cue==Cue::HolySanctuary?1.8f:1.5f))));
    if(cue>=Cue::ShieldReady && cue<Cue::MusterHorn && cue!=Cue::WatchBell)mix.resize(std::min(mix.size(),size_t(sampleRate*(cue==Cue::ShieldBlock?.32f:.52f))));
    if(cue==Cue::Ballista || cue==Cue::RamBrace || cue==Cue::GateImpact)
      mix.resize(std::min(mix.size(),size_t(sampleRate*(cue==Cue::Ballista?.247f:cue==Cue::RamBrace?.316f:.432f))));
    // Keep the new contacts percussive. The final 25 ms fade below also
    // applies to the shortened tails, including the cloth pull.
    if(cue==Cue::Pounce || cue==Cue::TuskSweep || cue==Cue::Bandage) {
      const float seconds=cue==Cue::Pounce?.28f:cue==Cue::TuskSweep?.32f:.24f;
      mix.resize(std::min(mix.size(),size_t(sampleRate*seconds)));
    }
    float peak=1;for(float x:mix)peak=std::max(peak,std::abs(x));const float gain=26000.f/peak;
    std::vector<std::int16_t> pcm(mix.size());
    for(size_t n=0;n<mix.size();++n){const float edge=std::min({1.f,float(n)/(sampleRate*.002f),float(mix.size()-1-n)/(sampleRate*.025f)});pcm[n]=std::int16_t(mix[n]*gain*edge);}
    return pcm;
  }
  if(HasAcousticDesign(cue))return AcousticEffect(cue);
  const bool healing=cue==Cue::Mend || cue==Cue::Potion;
  const bool mystical=(cue>=Cue::Holy && cue<=Cue::Ward) || cue==Cue::Cast || cue==Cue::Mend || cue==Cue::Interrupt;
  const float duration=(cue>=Cue::PawGrass && cue<=Cue::HoofWood)?.12f:
    (cue==Cue::WolfThreat || cue==Cue::BoarThreat)?.4f:cue==Cue::WolfBite?.24f:cue==Cue::BoarRush?.38f:
    cue==Cue::EnemyPrepare?.32f:cue==Cue::BossPrepare?.48f:cue==Cue::ReserveReady?.65f:cue==Cue::CastCancelled?.22f:cue==Cue::UiClick?.12f:cue==Cue::Mend?1.65f:healing?.95f:cue==Cue::Interrupt?.85f:
    mystical?1.05f:cue==Cue::HeavyHit?.7f:IsStep(cue)?.18f:IsLanding(cue)?.38f:cue==Cue::Jump?.3f:cue==Cue::SpellHit?.28f:.48f;
  std::vector<std::int16_t> result(size_t(duration*sampleRate));
  std::uint32_t seed=12345+unsigned(cue)*713;
  float low=0,body=0;
  for (size_t i=0;i<result.size();++i) {
    const float t=float(i)/sampleRate;
    seed^=seed<<13; seed^=seed>>17; seed^=seed<<5;
    const float noise=float(seed&65535)/32767.5f-1;
    low+=.22f*(noise-low); body+=.035f*(noise-body);
    const float air=noise-low;
    float value=0;
    switch(cue) {
    case Cue::PawGrass:case Cue::PawDirt:case Cue::PawStone:case Cue::PawWood:
    case Cue::HoofGrass:case Cue::HoofDirt:case Cue::HoofStone:case Cue::HoofWood: {
      const bool hoof=cue>=Cue::HoofGrass;
      const int material=(int(cue)-int(Cue::PawGrass))%4;
      const float attack=hoof?.0025f:.009f,rate=hoof?40.f:30.f;
      value=(hoof?.42f:.27f)*low*Decay(t,attack,rate)+.14f*body*Decay(t,attack,27.f);
      value+=(material==0?.10f:material==1?.16f:.05f)*air*Decay(t-.012f,.006f,38.f);
      if(hoof)value+=.13f*Sweep(material==2?210.f:135.f,55.f,duration,t)*Decay(t,.002f,48.f);
      if(material==3)value+=(.12f*Tone(177,t)+.06f*Tone(306,t))*Decay(t,attack,35.f);
      if(material==2)value+=(hoof?.16f:.045f)*Metal(780,t);
      break;
    }
    case Cue::WolfThreat:case Cue::BoarThreat: {
      const bool boar=cue==Cue::BoarThreat;
      const float pulse=.55f+.45f*Tone(boar?31.f:47.f,t);
      value=(.45f*body+.17f*low)*pulse*Decay(t,.045f,boar?7.f:5.f);
      value+=.08f*Tone(boar?73.f:109.f,t)*Decay(t,.065f,6.f);
      value+=.10f*air*Decay(t-(boar?.12f:.23f),.015f,24.f);break;
    }
    case Cue::WolfBite:
      value=.29f*low*Decay(t,.003f,32.f)+.16f*air*Decay(t,.002f,65.f);
      value+=.20f*body*Decay(t-.025f,.015f,18.f);break;
    case Cue::BoarRush:
      value=.42f*body*Decay(t,.012f,12.f)+.24f*low*Decay(t,.008f,17.f);
      value+=.11f*air*Decay(t-.035f,.012f,19.f)+.12f*Sweep(110,42,duration,t)*Decay(t,.01f,16.f);break;
    case Cue::EnemyPrepare:
      // Cloth/armor tension before the swing, distinct from its impact.
      value=.20f*body*Decay(t,.035f,12.f)+.09f*Metal(310,t-.025f);
      value+=.055f*Sweep(130,205,duration,t)*Decay(t,.04f,10.f);break;
    case Cue::BossPrepare:
      // Low resonant load with a restrained metallic rattle; no impact transient.
      value=.18f*Sweep(75,115,duration,t)*Decay(t,.055f,7.f);
      value+=.11f*Metal(185,t-.045f)+.15f*body*Decay(t,.045f,9.f);break;
    case Cue::ReserveReady:
      value=.12f*Bell(293.665f,t)+.07f*Bell(440.f,t-.045f)+.045f*body*Decay(t,.01f,14.f);break;
    case Cue::CastCancelled:
      value=.18f*body*Decay(t,.008f,24.f)+.04f*air*Decay(t,.01f,32.f);break;
    case Cue::UiClick:
      value=.20f*body*Decay(t,.001f,60.f)+.12f*Metal(430,t)+.055f*air*Decay(t,.002f,95.f);
      break;
    case Cue::Holy:
      value=.18f*Bell(783.99f,t)+.11f*Bell(1174.66f,t-.024f)+.09f*low*Decay(t,.018f,18.f);
      break;
    case Cue::Fire:
      value=.55f*low*Decay(t,.012f,11.f)+.18f*air*Decay(t,.008f,18.f);
      value+=.17f*Sweep(180,55,duration,t)*Decay(t,.012f,12.f);
      break;
    case Cue::Thorn:
      value=.36f*air*Decay(t,.002f,45.f)+.18f*Sweep(920,160,duration,t)*Decay(t,.005f,25.f);
      value+=.10f*Bell(587.33f,t-.065f);
      break;
    case Cue::Soul:
      value=.16f*Sweep(240,420,duration,t)*Decay(t,.035f,8.f)+.12f*Sweep(244,414,duration,t)*Decay(t,.045f,9.f);
      value+=.16f*low*Decay(t,.04f,12.f);
      break;
    case Cue::Mind:
      value=.15f*Sweep(740,300,duration,t)*Decay(t,.015f,13.f)+.12f*Sweep(375,690,duration,t)*Decay(t,.02f,12.f);
      value+=.06f*Bell(1567.98f,t-.04f);
      break;
    case Cue::Song:
      for(int n=0;n<3;++n) value+=.14f*Bell(n==0?659.25f:n==1?783.99f:987.77f,t-n*.035f);
      break;
    case Cue::Rend:
      value=.35f*air*Decay(t,.012f,15.f)+.22f*Sweep(210,65,duration,t)*Decay(t,.015f,12.f);
      value+=.075f*Metal(370,t-.025f);
      break;
    case Cue::Ward:
      value=.16f*Bell(1046.5f,t)+.10f*Bell(1396.91f,t-.02f)+.14f*body*Decay(t,.002f,25.f);
      break;
    case Cue::SpellHit:
      value=.26f*Sweep(140,50,duration,t)*Decay(t,.003f,26.f)+.28f*low*Decay(t,.003f,30.f);
      value+=.12f*air*Decay(t,.002f,45.f);
      break;
    case Cue::Bow:
      value=.22f*Sweep(460,140,duration,t)*Decay(t,.002f,22.f);
      value+=.14f*Tone(840,t)*Decay(t,.003f,38.f)+.27f*air*Decay(t,.002f,65.f);
      break;
    case Cue::Pistol:
      value=.58f*air*Decay(t,.002f,80.f)+.65f*low*Decay(t,.002f,36.f);
      value+=.22f*Sweep(155,55,duration,t)*Decay(t,.003f,24.f)+.065f*Metal(1150,t-.035f);
      break;
    case Cue::Cast:
      value=.10f*Sweep(165,440,duration,t)*Decay(t,.08f,6.f);
      value+=.08f*Bell(659.25f,t-.09f)+.18f*body*Decay(t,.08f,6.f);
      break;
    case Cue::Mend:
      // Ascending triad and quiet reflections baked into the sample.
      for(int n=0;n<3;++n) {
        const float hz=n==0?523.25f:n==1?659.25f:783.99f;
        value+=.16f*Bell(hz,t-n*.12f)+.045f*Bell(hz,t-n*.12f-.19f);
      }
      value+=.08f*low*Decay(t,.09f,6.f);
      break;
    case Cue::Potion:
      value=.16f*Bell(1450,t)+.13f*body*Decay(t,.002f,30.f);
      for(int n=0;n<4;++n) {
        const float local=t-.09f-n*.12f;
        if(local>=0) value+=.19f*Sweep(420.f+n*45,170.f,.12f,local)*Decay(local,.008f,32.f);
      }
      value+=.09f*Bell(1046.5f,t-.48f);
      break;
    case Cue::Strike: case Cue::Heavy: case Cue::Enemy: case Cue::Dash: {
      const bool heavy=cue==Cue::Heavy,dash=cue==Cue::Dash;
      const float swell=std::pow(std::sin(pi*std::min(t/(heavy?.38f:.28f),1.f)),2.f);
      value=swell*((dash?.28f:.18f)*air+(heavy?1.1f:.65f)*low);
      value+=.12f*Sweep(heavy?210.f:450.f,dash?90.f:140.f,duration,t)*Decay(t,.025f,10.f);
      if(!dash) value+=.08f*Metal(cue==Cue::Enemy?620.f:heavy?780.f:1250.f,t-.07f);
      break;
    }
    case Cue::Hit: case Cue::HeavyHit: case Cue::Hurt: {
      const bool heavy=cue==Cue::HeavyHit,hurt=cue==Cue::Hurt;
      value=.44f*Sweep(heavy?125.f:190.f,heavy?38.f:65.f,duration,t)*Decay(t,.003f,heavy?12.f:23.f);
      value+=.26f*air*Decay(t,.0015f,65.f)+.65f*body*Decay(t,.004f,19.f);
      if(!hurt) value+=.18f*Metal(heavy?430.f:1180.f,t)+.07f*Metal(heavy?647.f:1777.f,t-.018f);
      break;
    }
    case Cue::Interrupt:
      value=.18f*Bell(1174.66f,t)+.14f*Bell(1567.98f,t-.045f)+.11f*Bell(2093,t-.09f);
      value+=.25f*air*Decay(t,.002f,35.f);
      break;
    case Cue::StepGrass: case Cue::LandGrass: {
      const bool land=IsLanding(cue);
      value=.22f*body*Decay(t,.006f,land?18.f:35.f)+.28f*low*Decay(t,.004f,land?23.f:40.f);
      value+=.14f*air*Decay(t-.018f,.012f,land?22.f:32.f);
      value+=.10f*Sweep(90,45,duration,t)*Decay(t,.006f,land?24.f:48.f);
      break;
    }
    case Cue::StepDirt: case Cue::LandDirt: {
      const bool land=IsLanding(cue);
      value=.38f*low*Decay(t,.003f,land?21.f:40.f)+.21f*air*Decay(t,.003f,land?25.f:42.f);
      value+=.18f*Sweep(120,50,duration,t)*Decay(t,.004f,land?25.f:45.f);
      value+=.10f*air*Decay(t-.035f,.005f,48.f);
      break;
    }
    case Cue::StepWood: case Cue::LandWood: {
      const bool land=IsLanding(cue);
      value=(.23f*Tone(165,t)+.11f*Tone(291,t)+.06f*Tone(457,t))*Decay(t,.002f,land?17.f:32.f);
      value+=.35f*low*Decay(t,.002f,land?28.f:55.f)+.10f*air*Decay(t,.002f,70.f);
      break;
    }
    case Cue::Step: case Cue::Land: {
      const bool land=IsLanding(cue);
      value=.34f*Sweep(land?105.f:155.f,55.f,duration,t)*Decay(t,.003f,land?23.f:48.f);
      value+=.65f*low*Decay(t,.002f,land?22.f:42.f);
      value+=.12f*air*Decay(t-.025f,.006f,45.f);
      break;
    }
    case Cue::Jump:
      // Cloth and boot push-off, rather than a rising electronic jump tone.
      value=.48f*low*Decay(t,.013f,22.f)+.12f*body*Decay(t,.025f,15.f);
      value+=.065f*Sweep(95,48,duration,t)*Decay(t,.008f,24.f);
      break;
    default:break;
    }
    if(mystical) {
      // Dark fundamental below the readable attack, with a slower resonant
      // bloom. Pitch families retain holy/nature/arcane identity.
      const float root=cue==Cue::Holy || cue==Cue::Ward?146.83f:cue==Cue::Thorn?130.81f:
        cue==Cue::Song?164.81f:cue==Cue::Fire || cue==Cue::Rend?73.42f:110.f;
      value=.70f*value+.09f*Decay(t,.07f,4.8f)*(Tone(root,t)+.35f*Tone(root*1.5f,t));
      value+=.13f*body*Decay(t,.04f,6.f);
      // Inharmonic low resonances and a soft airy onset replace a pure-tone beep.
      value+=.035f*Tone(root*2.013f,t)*Decay(t,.035f,7.f);
      value+=.035f*Tone(root*3.927f,t)*Decay(t,.02f,12.f);
      value+=.055f*air*Decay(t,.012f,28.f);
      // Quiet, dark reflections are baked once, never processed in the mixer.
      for(const auto tap:{std::pair<float,float>{.097f,.13f},{.173f,.09f},{.271f,.06f}}) {
        const size_t delay=size_t(tap.first*sampleRate);
        if(i>=delay) value+=float(result[i-delay])/32767.f*tap.second;
      }
    } else if(cue==Cue::Hit || cue==Cue::HeavyHit || cue==Cue::Enemy) {
      value=.86f*value+.13f*Sweep(cue==Cue::HeavyHit?88.f:125.f,42.f,duration,t)*Decay(t,.004f,18.f);
    }
    const float edge=std::min({1.f,t/.002f,(duration-t)/.055f});
    result[i]=Pcm(value*edge);
  }
  result.front()=result.back()=0;
  return result;
}
std::vector<std::int16_t> GenerateMusic() {return ComposeScore(false);}
std::vector<std::int16_t> GenerateMenuMusic() {return ComposeScore(true);}
Cue ClassRecoveryCue(rpg::ClassId school) {
  using C=rpg::ClassId;
  switch(school) {
    case C::Paladin:return Cue::Holy;case C::Priest:return Cue::HolyMend;
    case C::Warrior:return Cue::ShieldReady;case C::Scout:return Cue::ScoutEvasion;
    case C::Mage:return Cue::FrostImpact;case C::Engineer:return Cue::Ward;
    case C::Psionic:return Cue::Mind;
    case C::Bard:return Cue::Song;
    case C::Necromancer:case C::Demonologist:return Cue::Soul;
    default:return Cue::Mend;
  }
}
float MusicGain(float previous,float target,float seconds) {
  previous=std::isfinite(previous)?std::clamp(previous,0.f,1.f):0;
  target=std::isfinite(target)?std::clamp(target,0.f,1.f):0;
  const float dt=std::isfinite(seconds)?std::clamp(seconds,0.f,.1f):0;
  return previous+(target-previous)*-std::expm1(-dt/.08f);
}
void MusicIntensity::Update(bool threat,float seconds) {
  const float dt=std::isfinite(seconds)?std::clamp(seconds,0.f,.1f):0;
  if(threat) hold=3.f;
  const float held=std::min(hold,dt);
  if(threat || held>0) value+=(1-value)*-std::expm1(-(threat?dt:held)/1.2f);
  if(!threat) {
    hold=std::max(0.f,hold-dt);
    value*=std::exp(-(dt-held)/3.f);
  }
}
bool CombatThreat(const rpg::Simulation& state) {presentation::SceneSnapshot scene;scene.Capture(state,0);return CombatThreat(scene);}

bool CombatThreat(const presentation::SceneSnapshot& scene) {
  const auto& p=scene.Player();if(p.health<=0)return false;if(p.attacking)return true;
  const auto threat=[&](const presentation::ActorFrame& e){return e.health>0 && e.state==rpg::EnemyState::Pursuing &&
    std::hypot(e.position.x-p.position.x,e.position.z-p.position.z)<18;};
  for(const auto& e:scene.Combatants())if(threat(e))return true;
  return scene.Sparring() && threat(scene.Trainer());
}

std::array<float,3> AmbientWeights(rpg::Vec2 p) {
  if(!std::isfinite(p.x) || !std::isfinite(p.z)) return {};
  const auto proximity=[&](rpg::Vec2 center,float radius) {
    const float t=std::clamp(1-std::hypot(p.x-center.x,p.z-center.z)/radius,0.f,1.f);
    return t*t*(3-2*t);
  };
  float village=proximity({0,-10},13),astral=std::max(proximity(rpg::WorldMap::astralAnchor,11),proximity({0,27},9));
  const float sum=village+astral;if(sum>1) {village/=sum;astral/=sum;}
  return {std::max(0.f,1-village-astral),village,astral};
}
void AmbientMix::Update(rpg::Vec2 p,float combat,float seconds) {
  const float dt=std::isfinite(seconds)?std::clamp(seconds,0.f,.1f):0;
  const float duck=1-.5f*(std::isfinite(combat)?std::clamp(combat,0.f,1.f):0);
  const auto target=AmbientWeights(p);
  for(size_t i=0;i<levels.size();++i) levels[i]+=(target[i]*duck-levels[i])*-std::expm1(-dt/1.5f);
}
std::vector<std::int16_t> GenerateAmbience(Ambience kind) {
  std::vector<std::int16_t> result(ambienceRate*6);
  // Match the original wind decay in seconds and noise power per Hz.
  constexpr float ratio=float(sampleRate)/ambienceRate;
  const float slowRate=1-std::pow(1-.008f,ratio),softRate=1-std::pow(1-.045f,ratio);
  const float gain=1/std::sqrt(ratio);
  std::uint32_t seed=0x57494e44+unsigned(kind)*1237;float slow=0,soft=0;
  for(size_t i=0;i<result.size();++i) {
    const float t=float(i)/ambienceRate;
    seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
    const float noise=gain*(float(seed&65535)/32767.5f-1);
    slow+=slowRate*(noise-slow);soft+=softRate*(noise-soft);
    const float gust=.65f+.25f*Tone(1.f/6,t)+.10f*Tone(.5f,t);
    float value=.24f*slow*gust+.045f*soft;
    if(kind==Ambience::Village) {
      value*=.65f;
      for(float onset:{.7f,3.4f}) {
        const float local=t-onset;
        if(local>=0) value+=.024f*Metal(210,local)+.035f*soft*Decay(local,.01f,7.f);
      }
      value+=.017f*Bell(587.33f,t-1.8f);
    } else if(kind==Ambience::Astral) {
      value=.10f*slow+.025f*gust*(Tone(146.832f,t)+.38f*Tone(220,t)+.2f*Tone(293.665f,t));
      value+=.025f*Bell(880,t-1.f)+.018f*Bell(1174.66f,t-3.7f);
    } else {
      for(float onset:{1.2f,1.48f,4.1f}) {
        const float local=t-onset;
        if(local>=0 && local<.16f) value+=.022f*Sweep(1700,2100,.16f,local)*std::pow(std::sin(pi*local/.16f),2.f);
      }
    }
    value*=std::min({1.f,t/.25f,(6.f-t)/.35f});result[i]=Pcm(value);
  }
  result.front()=result.back()=0;return result;
}
std::vector<std::int16_t> GenerateCombatLayer() {
  // Two bars at the score's 80 BPM. Unpitched frame drums and low strikes
  // remain compatible with every harmony in the 48-second main phrase.
  std::vector<std::int16_t> result(sampleRate*6);
  std::uint32_t seed=0x4452554d;float low=0;
  for(size_t i=0;i<result.size();++i) {
    const float t=float(i)/sampleRate;
    seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
    const float noise=float(seed&65535)/32767.5f-1;low+=.08f*(noise-low);
    float value=0;
    for(int beat=0;beat<8;++beat) {
      constexpr float accents[]={1.f,.28f,.50f,.37f,.86f,.24f,.55f,.42f};
      const float local=t-beat*.75f-(beat%2?.012f:0);if(local<0 || local>.65f) continue;
      const bool strong=beat%4==0;
      value+=accents[beat]*(.18f*Sweep(strong?82.f:125.f,38.f,.65f,local)*Decay(local,.006f,strong?10.f:18.f)+
        .12f*low*Decay(local,.004f,22.f));
      if(beat==3 || beat==7) value+=.018f*(noise-low)*Decay(local,.003f,34.f);
    }
    value*=std::min({1.f,t/.004f,(6.f-t)/.04f});result[i]=Pcm(value);
  }
  result.front()=result.back()=0;return result;
}
Cue ClassReleaseCue(rpg::ClassId school) {
  using C=rpg::ClassId;
  switch(school) {
    case C::Scout:return Cue::Bow;case C::Engineer:return Cue::Pistol;
    case C::Paladin:case C::Priest:return Cue::Holy;case C::Mage:return Cue::Fire;
    case C::Druid:return Cue::Thorn;case C::Necromancer:return Cue::Soul;
    case C::Psionic:return Cue::Mind;case C::Bard:return Cue::Song;
    case C::Demonologist:return Cue::Rend;default:return Cue::Cast;
  }
}
Cue PreparationCue(rpg::ClassId school,int ability){
 if(school==rpg::ClassId::Scout)return Cue::BowDraw;
 if(school==rpg::ClassId::Priest)return Cue::HolyGather;
 if(school==rpg::ClassId::Mage){const auto element=rpg::ClassDiscipline::Element(ability);return element==2?Cue::FrostGather:element==4?Cue::ArcaneGather:Cue::FireGather;}
 return Cue::Cast;
}
bool IsPreparation(Cue cue){return cue==Cue::Cast || cue==Cue::BowDraw || cue==Cue::FireGather || cue==Cue::FrostGather || cue==Cue::ArcaneGather || cue==Cue::HolyGather;}
bool Preparing(const presentation::PlayerFrame& p){return p.health>0 && (p.recovery || (p.attacking && p.attackSeconds<combat::StrokeStart(p.heavy)));}
bool Preparing(const rpg::Simulation& state){return state.Health()>0 && (state.CastingRecovery() || (state.Attacking() && state.AttackSeconds()<combat::StrokeStart(state.HeavyAttack())));}
Cue ReleaseCue(rpg::ClassId school,int ability,bool heavy){
 if(school==rpg::ClassId::Scout)return ability==9 || ability==11?Cue::BowDeadeye:ability==12?Cue::BowTwin:(ability==8 || ability==14)?Cue::BowVolley:heavy?Cue::BowHeavy:Cue::Bow;
 if(school==rpg::ClassId::Priest && heavy)return Cue::HolyJudgment;
 if(school==rpg::ClassId::Mage){if(ability==9)return Cue::MeteorFall;const auto element=rpg::ClassDiscipline::Element(ability);return element==2?(heavy?Cue::FrostShatter:Cue::FrostRelease):element==4?(heavy?Cue::ArcaneSurge:Cue::ArcaneRelease):heavy?Cue::FireHeavy:Cue::Fire;}
 return ClassReleaseCue(school);
}
Cue ContactCue(rpg::ClassId school,int ability,bool heavy){
 if(school==rpg::ClassId::Scout)return ability==9?Cue::ArrowPierce:Cue::ArrowImpact;
 if(school==rpg::ClassId::Priest)return ability==6 || ability==8 || ability==11?Cue::HolySanctuary:
   ability==9 || ability==14?Cue::HolyJudgment:Cue::HolyImpact;
 if(school==rpg::ClassId::Mage){if(ability==9)return Cue::MeteorImpact;if(ability==11)return Cue::FirestormImpact;const auto element=rpg::ClassDiscipline::Element(ability);return element==2?Cue::FrostImpact:element==4?Cue::ArcaneImpact:Cue::FireImpact;}
 return rpg::DescribeClass(school).range>3 && school!=rpg::ClassId::Engineer?Cue::SpellHit:heavy?Cue::HeavyHit:Cue::Hit;
}
bool Events::Preview(const Audition& audition) {
  count=0;
  const bool reset=auditionRevision!=audition.revision;
  if(reset || auditionSequence!=audition.sequence) {
    for(unsigned i=0;i<std::min<unsigned>(audition.count,unsigned(audition.cues.size()));++i)
      if(unsigned(audition.cues[i])<unsigned(Cue::Count)) {
        origins[count]={};spatial[count]=environmental[count]=false;heights[count]=0;
        attachedActors[count]=~0u;emitterIdentities[count]={};preparationTokens[count]=IsPreparation(audition.cues[i])?++preparationSerial:0;cues[count++]=audition.cues[i];
      }
  }
  auditionRevision=audition.revision;auditionSequence=audition.sequence;
  return reset;
}
void Events::Update(const rpg::Simulation& state,const presentation::CreatureContacts* contacts,const rpg::StepEvents* accepted) {
  presentation::SceneSnapshot scene;scene.Capture(state,0);
  rpg::StepEvents events;if(accepted)events=*accepted;else {
    events.count=std::min(state.VisualEventCount(),events.values.size());
    std::copy_n(state.VisualEvents().begin(),events.count,events.values.begin());
  }
  // Simulation-only callers have no presentation rig. Keep their distance
  // clock separate so it can never double a live ankle contact.
  const auto& p=scene.Player();
  std::optional<rpg::Vec2> footfall;
  if(p.health>0 && p.grounded && p.groundMovementDistance>0) {
    stepDistance+=p.groundMovementDistance;
    if(stepDistance>=1.35f){stepDistance=std::fmod(stepDistance,1.35f);footfall=p.position;}
  } else stepDistance=0;
  Update(scene,state.Map(),contacts,events,footfall);
}
void Events::Update(const presentation::SceneSnapshot& state,const rpg::WorldMap& map,const presentation::CreatureContacts* contacts,const rpg::StepEvents& accepted,
                    std::optional<rpg::Vec2> footfall) {
  count=dropped=0;
  rpg::Vec2 origin=state.Player().position;bool placed=false;float height=state.Player().worldHeight+1.25f;
  rpg::EntityId attached=0;
  const auto add=[&](Cue cue) {
    if(count==cues.size()) {
      ++dropped;unsigned lowest=0;
      for(unsigned i=1;i<count;++i)if(CuePriority(cues[i])<CuePriority(cues[lowest]))lowest=i;
      if(CuePriority(cue)<=CuePriority(cues[lowest]))return;
      for(unsigned i=lowest;i+1<count;++i) {
        cues[i]=cues[i+1];origins[i]=origins[i+1];spatial[i]=spatial[i+1];heights[i]=heights[i+1];
        attachedActors[i]=attachedActors[i+1];environmental[i]=environmental[i+1];preparationTokens[i]=preparationTokens[i+1];emitterIdentities[i]=emitterIdentities[i+1];
      }
      --count;
    }
    origins[count]=origin;spatial[count]=placed;heights[count]=height;attachedActors[count]=attached;
    environmental[count]=cue!=Cue::UiClick&&cue!=Cue::ReserveReady&&cue!=Cue::CastCancelled;
    emitterIdentities[count]={};
    if(const auto* actor=state.FindActor(attached))emitterIdentities[count]={actor->kind,actor->rank,actor->home,true};
    else if(attached && attached!=~0u)attachedActors[count]=~0u;
    preparationTokens[count]=IsPreparation(cue)?preparationSerial:0;cues[count++]=cue;
  };
  using K=rpg::CombatVisualKind;
  for(size_t i=0;i<std::min(accepted.count,accepted.values.size());++i) {
    const auto& event=accepted.values[i];
    const auto p=state.Player().position;
    if(std::hypot(event.position.x-p.x,event.position.z-p.z)>18) continue;
    origin=event.position;
    height=std::max(event.height,map.Height(origin)+.08f);attached=~0u;
    placed=event.kind==K::RunePulse || event.kind==K::FillPail || event.kind==K::Quench || event.kind==K::Axle ||
      event.kind==K::HammerBrace || event.kind==K::FocusingGlass || event.kind==K::MusterHorn || event.kind==K::BallistaShot || event.kind==K::RamBrace || event.kind==K::GateImpact ||
      event.kind==K::ConvoyShot || event.kind==K::ConvoyHit || event.kind==K::ConvoyBlock || event.kind==K::WatchAlarm || event.kind==K::WatchCut || event.kind==K::WatchArrival || event.kind==K::SpellMiss || event.kind==K::BeastCollision || event.kind==K::BeastBite || event.kind==K::BeastCharge || event.kind==K::EnemyPrepare || event.kind==K::BossPrepare || event.kind==K::EnemySwing || event.kind==K::EnemyLance || event.kind==K::EnemyQuake || event.kind==K::EnemyTempest || event.kind==K::EnemyExecution || event.kind==K::Hit || event.kind==K::HeavyHit || event.kind==K::Interrupt;
    if(event.kind==K::EnemyPrepare||event.kind==K::BossPrepare||event.kind==K::EnemySwing||event.kind==K::BeastBite||event.kind==K::BeastCharge)
      attached=event.actor;
    if(!placed){attached=0;height=state.Player().worldHeight+1.25f;}
    switch(event.kind) {
    case K::Strike:
      add(event.school==rpg::ClassId::Demonologist?Cue::Rend:Cue::Strike);
      if(event.school==rpg::ClassId::Warrior && ++warriorSwings%3==0)add(Cue::WarriorEffort);
      break;
    case K::HeavyStrike:
      if(event.school==rpg::ClassId::Warrior && (event.ability==6 || event.ability==9 || event.ability==11 || event.ability==14))add(Cue::WarriorFinisher);
      else {add(event.school==rpg::ClassId::Warrior?Cue::Heavy:ClassReleaseCue(event.school));if(event.school==rpg::ClassId::Warrior)add(Cue::WarriorEffort);}break;
    case K::UiClick:add(Cue::UiClick);break;
      case K::DisciplineReady:case K::ReserveReady:add(Cue::ReserveReady);break;
    case K::SpellMiss:
      if(event.castFailure!=rpg::CastFailure::Lost)
        add(event.school==rpg::ClassId::Scout?Cue::StepWood:Cue::CastCancelled);
      break;
    case K::CastCancelled:add(event.school==rpg::ClassId::Scout?Cue::BowLetDown:Cue::CastCancelled);break;
    case K::CastStart:++preparationSerial;add(PreparationCue(event.school,event.ability));break;
    case K::EnemyPrepare: {
      auto cue=Cue::EnemyPrepare;
      for(const auto& actor:state.Combatants())if(actor.id==event.actor) {
        if(actor.kind==rpg::EnemyKind::Wolf)cue=Cue::WolfThreat;
        if(actor.kind==rpg::EnemyKind::Boar)cue=Cue::BoarThreat;
        break;
      }
      add(cue);break;
    }
    case K::BossPrepare:add(Cue::BossPrepare);break;
    case K::SpellCast:add(ReleaseCue(event.school,event.ability,event.heavy));break;
    case K::FillPail:add(Cue::FillPail);break;
    case K::Quench:add(Cue::Quench);break;
    case K::Axle:add(Cue::Axle);break;
    case K::HammerBrace:add(Cue::HammerBrace);break;
    case K::FocusingGlass:add(Cue::FocusingGlass);break;
    case K::RuneCast:
      add(event.discharge==rpg::Rune::Ember?Cue::MeteorFall:
          event.discharge==rpg::Rune::Storm?Cue::ArcaneGather:Cue::HolySanctuary);
      break;
    case K::RunePulse:
      add(event.discharge==rpg::Rune::Ember?Cue::MeteorImpact:
          event.discharge==rpg::Rune::Storm?Cue::ArcaneImpact:Cue::HolyMend);
      break;
    case K::MusterHorn:add(Cue::MusterHorn);break;
    case K::BallistaShot:add(Cue::Ballista);break;
    case K::RamBrace:add(Cue::RamBrace);break;
    case K::GateImpact:add(Cue::GateImpact);break;
    case K::ConvoyShot:add(Cue::Fire);break;
    case K::ConvoyHit:add(Cue::FireImpact);add(Cue::LandWood);break;
    case K::ConvoyBlock:
      if(event.actor==rpg::FeverWard::miron) {
        add(Cue::BellFracture);
        if(state.World().watch.fever.Duel())add(Cue::WatchBell);
      } else add(Cue::ShieldBlock);
      break;
    case K::TollCue:add(Cue::EchoWarning);break;
    case K::WatchAlarm: {
      const auto& f=state.World().watch.fever;
      if(event.actor!=rpg::FeverWard::miron)add(Cue::WatchBell);
      else if(f.Duel())add(Cue::EchoWarning);
      else add(f.Aligned(event.position)>=0?Cue::ForkAccord:Cue::ForkClash);
      break;
    }
    case K::WatchCut:add(Cue::RopeSnap);break;
    case K::WatchArrival:add(Cue::WarriorEffort);break;
    case K::WatchPaid:add(Cue::ReserveReady);break;
    case K::WrapStart:case K::WrapTick:add(Cue::Bandage);break;
    case K::BeastBite:add(event.followUp?Cue::Pounce:Cue::WolfBite);break;
    case K::BeastCollision:
      height=map.Height(origin)+.32f;
      add(Cue::LandDirt);add(Cue::HoofWood);break;
    case K::BeastCharge:
      if(event.beastOutcome!=rpg::BeastOutcome::Obstructed)add(event.followUp?Cue::TuskSweep:Cue::BoarRush);
      break;
    case K::EnemySwing:add(Cue::Enemy);break;
    case K::EnemyLance:add(Cue::Mind);break;
    case K::EnemyQuake:add(Cue::HeavyHit);break;
    case K::EnemyTempest:add(Cue::HeavyHit);break;
    case K::EnemyExecution:add(Cue::Fire);break;
    case K::Hit:case K::HeavyHit:
      // A single area spell owns one large acoustic transient. Additional
      // victims retain spatial local contacts rather than stacking explosions.
      add(event.pinned?Cue::ArrowPin:ContactCue(event.school,event.primary?event.ability:(event.school==rpg::ClassId::Mage && event.ability==8?5:0),event.kind==K::HeavyHit));
      // The weapon supplies the initial impact. Layer a single existing
      // spatial tail at its source, with lower priority than cast warnings.
      if(event.primary && event.discharge!=rpg::Rune::None)
        add(event.discharge==rpg::Rune::Ember?Cue::Quench:
            event.discharge==rpg::Rune::Storm?Cue::ArcaneSurge:Cue::HammerBrace);
      break;
    case K::Hurt:add(Cue::Hurt);break;
    case K::PrayerWard:add(Cue::HolySanctuary);break;
    case K::BarrierHit:
      placed=true;
      if(event.prayerContact){add(event.prayerBroken?Cue::HolyJudgment:Cue::HolyImpact);break;}
      add(event.actor!=0?Cue::Ward:event.school==rpg::ClassId::Warrior?Cue::ShieldBlock:
        event.school==rpg::ClassId::Mage?Cue::FrostImpact:event.school==rpg::ClassId::Priest?Cue::HolyImpact:
        event.school==rpg::ClassId::Scout?Cue::ScoutEvasion:Cue::Ward);break;
    case K::Interrupt:add(Cue::Interrupt);break; case K::Mend:add(ClassRecoveryCue(event.school));break;
    case K::Potion:add(Cue::Potion);break;
    // Dash activation already has its authoritative one-shot cue below.
    case K::DashStart: case K::DashStop: case K::DashImpact: break;
    }
  }
  placed=false;origin=state.Player().position;height=state.Player().worldHeight+.08f;attached=0;
  if(state.Player().health>0) {
    if(state.Player().jumped) add(Cue::Jump);
    if(state.Player().landingSpeed>0) add(GroundCue(map,state.Player().position,true));
    if(state.Player().dashed) add(Cue::Dash);
    const auto& p=state.Player();
    if(footfall && p.grounded && p.groundMovementDistance>0 && !p.jumped &&
       !p.dashed && !p.dashing && p.landingSpeed<=0) {
      // Leave the sound at the plant, including on a material boundary.
      origin=*footfall;height=map.Height(origin)+.03f;placed=true;attached=~0u;
      add(GroundCue(map,origin));
    }
  }
  if(contacts && state.Player().health>0) {
    // At most three nearby ground sounds per frame; combat/player cues already
    // occupy their slots. Stable nearest-first selection avoids distant spam.
    std::array<unsigned,presentation::CreatureContacts::capacity> order{};
    const auto n=std::min<unsigned>(contacts->count,unsigned(order.size()));
    for(unsigned i=0;i<n;++i)order[i]=i;
    const auto distance=[&](unsigned i){const auto& p=contacts->events[i].position;return std::hypot(p.x-state.Player().position.x,p.z-state.Player().position.z);};
    std::sort(order.begin(),order.begin()+n,[&](unsigned a,unsigned b){
      const auto da=distance(a),db=distance(b);return da==db?a<b:da<db;
    });
    unsigned emittedSteps=0;
    for(unsigned j=0;j<n && emittedSteps<3;++j) {
      const auto i=order[j];const auto& e=contacts->events[i];
      // Habitat roaming is only .65 m/s; boar contacts must remain audible
      // there too, rather than appearing only after pursuit accelerates them.
      if(distance(i)>12 || e.strength<.15f)continue;
      origin={e.position.x,e.position.z};height=e.position.y+.08f;placed=true;attached=~0u;
      add(CreatureGroundCue(map,origin,e.hoof));++emittedSteps;
    }
  }
}
}
Audio::~Audio() {
  if(engine_)engine_->StopEngine();
  for(auto* voice:ambience_) if(voice) voice->DestroyVoice();
  for(auto* voice:voices_) if(voice) voice->DestroyVoice();
  if(music_) music_->DestroyVoice();
  if(menuMusic_) menuMusic_->DestroyVoice();
  if(combatMusic_) combatMusic_->DestroyVoice();
  room_.Shutdown();
  if(master_) master_->DestroyVoice();
  if(engine_) engine_->Release();
  if(ownsCom_) CoUninitialize();
}
XAUDIO2_PERFORMANCE_DATA Audio::TakePerformanceData()const{
  XAUDIO2_PERFORMANCE_DATA data{};
  if(engine_)engine_->GetPerformanceData(&data);
  return data;
}
bool Audio::Initialize(bool muteOutput) {
  // One owner, one initialization attempt. Re-entry used to overwrite raw
  // XAudio2/voice pointers and the COM ownership flag, losing their releases.
  if(initializationAttempted_)return false;
  initializationAttempted_=true;
  attachedActors_.fill(~0u);
  const HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
  ownsCom_=SUCCEEDED(com);
  if(FAILED(com) && com!=RPC_E_CHANGED_MODE) return false;
  if(FAILED(XAudio2Create(&engine_,0,XAUDIO2_DEFAULT_PROCESSOR)) || FAILED(engine_->CreateMasteringVoice(&master_))) return false;
  if(muteOutput && FAILED(master_->SetVolume(0))) return false;
  XAUDIO2_VOICE_DETAILS details{};master_->GetVoiceDetails(&details);outputChannels_=details.InputChannels;
  // Reverb is optional: a missing native effect must not silence the game.
  room_.Initialize(engine_,master_);
  acousticWorld_=std::make_unique<sound::AcousticWorld>(rpg::WorldMap{});
  WAVEFORMATEX format{}; format.wFormatTag=WAVE_FORMAT_PCM; format.nChannels=1;
  format.nSamplesPerSec=sound::sampleRate; format.wBitsPerSample=16;
  format.nBlockAlign=2; format.nAvgBytesPerSec=sound::sampleRate*2;
  for(size_t i=0;i<samples_.size();++i) samples_[i]=sound::Generate(sound::Cue(i));
  for(size_t i=0;i<samples_.size();++i){
    envelopes_[i][0].Build(samples_[i]);
    for(unsigned v=1;v<sound::EffectVariants(sound::Cue(i));++v){
      effectVariants_[i][v-1]=sound::Generate(sound::Cue(i),v);
      envelopes_[i][v].Build(effectVariants_[i][v-1]);
      for(auto value:effectVariants_[i][v-1])peaks_[i]=std::max(peaks_[i],std::abs(int(value))/32767.f);
    }
    for(auto value:samples_[i]) peaks_[i]=std::max(peaks_[i],std::abs(int(value))/32767.f);
  }
  sound::WaveView menuTrack,worldTrack,combatTrack;
  recordedMusic_=sound::MusicRecording(0,menuTrack) && sound::MusicRecording(1,worldTrack) && sound::MusicRecording(2,combatTrack);
  if(!recordedMusic_){score_=sound::GenerateMusic();menuScore_=sound::GenerateMenuMusic();combatScore_=sound::GenerateCombatLayer();}
  XAUDIO2_SEND_DESCRIPTOR routes[]={{0,master_},{0,room_.Voice()}};
  XAUDIO2_VOICE_SENDS sends{room_.Voice()?2u:1u,routes};
  for(auto*& voice:voices_) if(FAILED(engine_->CreateSourceVoice(&voice,&format,XAUDIO2_VOICE_USEFILTER,XAUDIO2_DEFAULT_FREQ_RATIO,nullptr,&sends))) return false;
  if(FAILED(engine_->CreateSourceVoice(&music_,recordedMusic_?&worldTrack.format.wfx:&format))) return false;
  if(FAILED(engine_->CreateSourceVoice(&menuMusic_,recordedMusic_?&menuTrack.format.wfx:&format))) return false;
  if(FAILED(engine_->CreateSourceVoice(&combatMusic_,recordedMusic_?&combatTrack.format.wfx:&format))) return false;
  XAUDIO2_BUFFER buffer{}; buffer.AudioBytes=recordedMusic_?worldTrack.bytes:UINT32(score_.size()*2);
  buffer.pAudioData=recordedMusic_?worldTrack.data:reinterpret_cast<const BYTE*>(score_.data());
  buffer.LoopCount=XAUDIO2_LOOP_INFINITE;
  music_->SetVolume(0);
  if(FAILED(music_->SubmitSourceBuffer(&buffer))) return false;
  buffer.AudioBytes=recordedMusic_?menuTrack.bytes:UINT32(menuScore_.size()*2);buffer.pAudioData=recordedMusic_?menuTrack.data:reinterpret_cast<const BYTE*>(menuScore_.data());
  menuMusic_->SetVolume(0);
  if(FAILED(menuMusic_->SubmitSourceBuffer(&buffer)))return false;
  buffer.AudioBytes=recordedMusic_?combatTrack.bytes:UINT32(combatScore_.size()*2);buffer.pAudioData=recordedMusic_?combatTrack.data:reinterpret_cast<const BYTE*>(combatScore_.data());
  combatMusic_->SetVolume(0);
  if(FAILED(combatMusic_->SubmitSourceBuffer(&buffer))) return false;
  auto windFormat=format;
  windFormat.nSamplesPerSec=sound::ambienceRate;
  windFormat.nAvgBytesPerSec=windFormat.nSamplesPerSec*windFormat.nBlockAlign;
  for(size_t i=0;i<ambience_.size();++i) {
    ambienceSamples_[i]=sound::GenerateAmbience(sound::Ambience(i));
    if(FAILED(engine_->CreateSourceVoice(&ambience_[i],&windFormat))) return false;
    buffer.AudioBytes=UINT32(ambienceSamples_[i].size()*2);
    buffer.pAudioData=reinterpret_cast<const BYTE*>(ambienceSamples_[i].data());
    ambience_[i]->SetVolume(0);
    if(FAILED(ambience_[i]->SubmitSourceBuffer(&buffer))) return false;
  }
  // Buffers stay queued throughout the session. The first frame starts only
  // the audible loops. Stop/Start retains each cursor and needs no resubmit.
  return true;
}
void Audio::UpdateLoops(float effectsVolume,bool menu) {
  const float world=musicGain_*(1-menuBlend_);
  const float ambient=menu?0:std::clamp(effectsVolume,0.f,1.f)*.35f;
  const std::array<float,6> gains{
    world*(recordedMusic_?.62f*(1-intensity_.value):.38f),
    musicGain_*(recordedMusic_?.62f:.38f)*menuBlend_,
    world*(recordedMusic_?.60f:.30f)*intensity_.value,
    ambient*ambientMix_.levels[0],ambient*ambientMix_.levels[1],ambient*ambientMix_.levels[2]};
  std::array<IXAudio2SourceVoice*,6> sources{
    music_,menuMusic_,combatMusic_,ambience_[0],ambience_[1],ambience_[2]};
  // Exponential fades never quite reach zero. Hysteresis well below a
  // 16-bit sample prevents repeated starts at a region boundary.
  constexpr UINT32 operation=2;
  auto next=loops_;
  unsigned starts=0,stops=0;
  bool pending=false;
  for(size_t i=0;i<sources.size();++i){
    // The procedural fallback has a drum stem locked to its world score.
    // They must start and stop together even at zero combat intensity.
    const float gate=!recordedMusic_ && (i==0 || i==2)?std::max(gains[0],gains[2]):gains[i];
    const bool play=gate>(loops_[i].playing?.000003f:.00001f);
    auto* source=sources[i];
    if(!play && !loops_[i].playing)continue;
    if(!play){
      if(FAILED(source->Stop(0,operation))){++spatialUpdateErrors_;continue;}
      next[i].playing=false;++stops;pending=true;
      continue;
    }
    if(!loops_[i].playing || gains[i]!=loops_[i].gain){
      if(FAILED(source->SetVolume(gains[i],operation))){++spatialUpdateErrors_;continue;}
      next[i].gain=gains[i];pending=true;
    }
    if(!loops_[i].playing){
      if(FAILED(source->Start(0,operation))){++spatialUpdateErrors_;continue;}
      next[i].playing=true;++starts;
    }
  }
  if(!pending)return;
  if(FAILED(engine_->CommitChanges(operation))){++spatialUpdateErrors_;return;}
  loops_=next;
  stats_.loopStarts+=starts;stats_.loopStops+=stops;++stats_.loopCommits;
}
void Audio::ClearEffects() {
  if(!effectsDirty_ && !roomDirty_)return;
  // Reset the shared delay lines only while their processing thread is stopped.
  // The dirty flag avoids a stop/restart on every muted/menu frame.
  const bool resetRoom=roomDirty_&&room_.Voice();
  const bool restart=resetRoom && !suspended_ && !muted_;
  if(restart)engine_->StopEngine();
  for(size_t i=0;i<voices_.size();++i)if(voiceLevels_[i]>0){
    voices_[i]->Stop();voices_[i]->FlushSourceBuffers();++stats_.effectFlushes;
  }
  if(resetRoom){
    room_.Reset();
    if(FAILED(room_.Voice()->DisableEffect(0)))++spatialUpdateErrors_;
  }
  if(restart && FAILED(engine_->StartEngine()))++spatialUpdateErrors_;
  effectsDirty_=false;activeSpatialVoices_=0;
  roomDirty_=false;acousticClock_=0;enclosureTarget_=0;acousticResponses_={};obstructionTargets_.fill(0);
  environmental_.fill(false);attachedActors_.fill(~0u);attachments_={};preparationTokens_.fill(0);preparation_.fill(false);preparationGain_.fill(0);
  voiceLevels_.fill(0); voicePeaks_.fill(0); voicePriorities_.fill(0); spatial_.fill(false); voiceEnvelopes_.fill(nullptr); effectGain_=.85f;
}
void Audio::Suspend(bool value) {
  if(!engine_ || value==suspended_) return;
  suspended_=value;
  if(value) {
    if(!muted_)engine_->StopEngine();
    ClearEffects();events_.Reset();intensity_.Reset();ambientMix_.Reset();
    musicGain_=0;generation_=~0u;
    UpdateLoops(0,true);
  } else if(!muted_ && FAILED(engine_->StartEngine()))++spatialUpdateErrors_;
}
void Audio::Update(const rpg::Simulation& state,unsigned generation,float musicVolume,float effectsVolume,float seconds,float cameraYaw,const presentation::CreatureContacts* contacts,bool menu,const sound::Audition* audition,const sound::Events* accepted) {
  presentation::SceneSnapshot scene;scene.Capture(state,0);legacyFrame_.Capture(scene);
  if(generation!=legacyGeneration_){legacyEvents_.Reset();legacyGeneration_=generation;}
  if(accepted)legacyFrame_.events=*accepted;else {legacyEvents_.Update(state,contacts);legacyFrame_.events=legacyEvents_;}
  legacyFrame_.preparationToken=accepted?accepted->preparationSerial:legacyEvents_.preparationSerial;
  legacyFrame_.sequence=lastFrame_+1;legacyFrame_.generation=generation;
  legacyFrame_.musicVolume=musicVolume;legacyFrame_.effectsVolume=effectsVolume;
  legacyFrame_.seconds=std::isfinite(seconds)?std::clamp(seconds,0.f,.1f):seconds;legacyFrame_.cameraYaw=cameraYaw;
  legacyFrame_.menu=menu;legacyFrame_.hasAudition=audition!=nullptr;legacyFrame_.audition=audition?*audition:sound::Audition{};
  Update(legacyFrame_);
}
std::array<Audio::VoiceView,12> Audio::Voices()const{
  std::array<VoiceView,12> result{};for(unsigned i=0;i<result.size();++i)
    result[i]={attachedActors_[i],{origins_[i].x,heights_[i],origins_[i].z},attachments_[i].orphaned,preparation_[i],preparationGain_[i],preparationTokens_[i]};
  return result;
}
void Audio::Update(const sound::Frame& frame) {
  if(!frame.Valid() || frame.sequence<=lastFrame_){++stats_.rejected;return;}
  lastFrame_=frame.sequence;++stats_.frames;
  const auto generation=frame.generation;const auto musicVolume=frame.musicVolume,effectsVolume=frame.effectsVolume,seconds=frame.seconds,cameraYaw=frame.cameraYaw;
  const bool menu=frame.menu;const auto* audition=frame.hasAudition?&frame.audition:nullptr;

  const bool hadEffects=activeSpatialVoices_!=0;
  activeSpatialVoices_=0;
  if(!music_ || suspended_) return;
  musicGain_=sound::MusicGain(musicGain_,musicVolume,seconds);
  const float dt=std::isfinite(seconds)?std::clamp(seconds,0.f,.1f):0;
  if(generation_==~0u)menuBlend_=float(menu);
  menuBlend_+=(float(menu)-menuBlend_)*-std::expm1(-dt/1.25f);
  if(menu!=wasMenu_ || generation!=generation_) {
    if(generation!=generation_)variations_.fill(0);
    generation_=generation;wasMenu_=menu;
    ClearEffects();events_.Reset();intensity_.Reset();ambientMix_.Reset();
  }
  if(menu || !frame.alive) intensity_.Reset();
  else intensity_.Update(frame.threat,seconds);
  ambientMix_.Update(frame.player,intensity_.value,seconds);
  // Keep focus suspension independent of both volume controls. Consume
  // audition identities even while muted so unmuting cannot replay a cast.
  const bool silent=effectsVolume<=0 && musicVolume<=0 && musicGain_<=.000003f;
  if(muted_ && !silent){
    if(FAILED(engine_->StartEngine())){++spatialUpdateErrors_;return;}
    muted_=false;
  }
  if(!muted_)UpdateLoops(effectsVolume,menu);
  if(silent){
    if(!muted_){engine_->StopEngine();muted_=true;ClearEffects();}
    if(audition && menu)events_.Preview(*audition);
    ++stats_.mutedFrames;
    return;
  }
  if(menu) {
    if(!audition){ClearEffects();return;}
    if(events_.Preview(*audition))ClearEffects();
  } else events_=frame.events;
  const auto preparationToken=menu?events_.preparationSerial:frame.preparationToken;
  if(effectsVolume<=0) { ClearEffects(); return; }
  const float roomGain=std::clamp(effectsVolume,0.f,1.f);
  if(room_.Voice() && roomGain!=roomGain_){
    if(SUCCEEDED(room_.Voice()->SetVolume(roomGain)))roomGain_=roomGain;
    else ++spatialUpdateErrors_;
  }
  if(!events_.count && !hadEffects){
    acousticClock_=0;
    effectGain_=sound::MixGain(effectGain_,0,dt);
    return;
  }
  // Apply the voice changes as one XAudio2 operation set so a new effect never
  // starts with the preceding frame's louder sparse-mix gain.
  constexpr UINT32 mixOperation=1;
  bool queued=false;
  const auto player=frame.player;
  const sound::AcousticPoint listener{player.x,frame.worldHeight+1.55f,player.z};
  acousticClock_-=dt;const bool traceAcoustics=!menu&&acousticClock_<=0;
  if(traceAcoustics){acousticClock_=.05f;enclosureTarget_=acousticWorld_->Enclosure(listener);}
  // Poll each live cursor once. Reuse it for both stealing priority and
  // headroom so the two decisions refer to the same point in the tail.
  std::array<XAUDIO2_VOICE_STATE,12> cursors{};
  const auto retire=[&](size_t v,bool flush){
    voices_[v]->Stop();
    if(flush){voices_[v]->FlushSourceBuffers();++stats_.effectFlushes;}
    voiceLevels_[v]=voicePeaks_[v]=0;voicePriorities_[v]=0;
    attachedActors_[v]=~0u;voiceEnvelopes_[v]=nullptr;
    preparation_[v]=false;preparationTokens_[v]=0;preparationGain_[v]=0;
  };
  for(size_t v=0;v<voices_.size();++v)if(voiceLevels_[v]>0){
    auto& status=cursors[v];voices_[v]->GetState(&status);
    if(!status.BuffersQueued){retire(v,false);continue;}
    if(voiceEnvelopes_[v])voicePriorities_[v]=sound::TailPriority(voicePriorities_[v],voiceEnvelopes_[v]->Peak(status.SamplesPlayed));
    sound::AcousticPoint point;
    if(attachments_[v].Resolve(frame,point)){origins_[v]={point.x,point.z};heights_[v]=point.y;}
  }
  for(unsigned i=0;i<events_.count;++i) {
    const auto cue=events_.cues[i]; const auto index=size_t(cue);
    const unsigned priority=sound::CuePriority(cue);const int chosen=sound::SelectVoice(voicePriorities_,priority);
    if(chosen<0)continue;
    const size_t v=size_t(chosen);auto* voice=voices_[v];
    const unsigned sequence=variations_[index]++;
    const unsigned variant=sequence%sound::EffectVariants(cue);
    const auto& alternative=effectVariants_[index][variant?variant-1:0];
    const auto& pcm=variant && !alternative.empty()?alternative:samples_[index];
    auto& previous=cursors[v];
    if(!voiceLevels_[v])voice->GetState(&previous);
    if(previous.BuffersQueued)retire(v,true);
    // EOS resets SamplesPlayed. Only an idle, reset voice has an unambiguous
    // per-buffer cursor; preempted voices use the conservative full-file peak.
    voiceEnvelopes_[v]=!previous.BuffersQueued && previous.SamplesPlayed==0?&envelopes_[index][variant]:nullptr;
    voice->SetFrequencyRatio(sound::EmitterPitch(cue,sequence,events_.origins[i]),mixOperation);
    queued=true;
    XAUDIO2_BUFFER buffer{}; buffer.Flags=XAUDIO2_END_OF_STREAM;
    buffer.AudioBytes=UINT32(pcm.size()*2); buffer.pAudioData=reinterpret_cast<const BYTE*>(pcm.data());
    if(SUCCEEDED(voice->SubmitSourceBuffer(&buffer))) {
      effectsDirty_=true;
      nativeMix_[v]={};
      voice->GetState(&previous);
      voiceLevels_[v]=sound::CueLevel(cue); voicePeaks_[v]=peaks_[index];
      voicePriorities_[v]=priority;
      preparation_[v]=sound::IsPreparation(cue);preparationGain_[v]=1;
      origins_[v]=events_.origins[i];spatial_[v]=events_.spatial[i];
      environmental_[v]=!menu&&events_.environmental[i];heights_[v]=events_.heights[i];attachedActors_[v]=events_.attachedActors[i];
      attachments_[v].Bind(attachedActors_[v],frame,events_.emitterIdentities[i]);
      sound::AcousticPoint point;
      if(environmental_[v] && attachments_[v].Resolve(frame,point)){origins_[v]={point.x,point.z};heights_[v]=point.y;}
      preparationTokens_[v]=events_.preparationTokens[i];++stats_.submitted;
      obstructionTargets_[v]=environmental_[v]&&spatial_[v]?acousticWorld_->Obstruction({origins_[v].x,heights_[v],origins_[v].z},listener):0;
      // Initialize before Start: the first transient cannot leak through a wall.
      acousticResponses_[v]={obstructionTargets_[v],environmental_[v]?enclosureTarget_:0};
      voice->Start(0,mixOperation);
    }
  }
  float peakLoad=0;
  std::array<float,12> levels{};
  for(size_t v=0;v<voices_.size();++v) {
    if(!voiceLevels_[v])continue;
    const auto& status=cursors[v];
    // A release or cancelled channel fades its preparation once; a later cast
    // cannot revive the previous tail. Physical impacts retain their full tail.
    if(preparation_[v] && (!(menu?audition->preparing:frame.preparing) || preparationTokens_[v]!=preparationToken || preparationGain_[v]<1)) {
      preparationGain_[v]*=std::exp(-dt/.035f);
      if(preparationGain_[v]<.005f){retire(v,true);continue;}
    }
    ++activeSpatialVoices_;
    const auto place=spatial_[v]?sound::Place3D({origins_[v].x-player.x,heights_[v]-listener.y,origins_[v].z-player.z},cameraYaw):sound::Placement{};
    if(traceAcoustics&&status.BuffersQueued)
      obstructionTargets_[v]=environmental_[v]&&spatial_[v]?acousticWorld_->Obstruction({origins_[v].x,heights_[v],origins_[v].z},listener):0;
    acousticResponses_[v].Update(obstructionTargets_[v],environmental_[v]?enclosureTarget_:0,dt);
    const auto& response=acousticResponses_[v];
    auto& mix=nativeMix_[v];
    const XAUDIO2_FILTER_PARAMETERS filter{LowPassOnePoleFilter,response.FilterCoefficient(),1};
    if(mix.filter!=filter.Frequency){
      if(FAILED(voices_[v]->SetFilterParameters(&filter,mixOperation)))++spatialUpdateErrors_;
      else {mix.filter=filter.Frequency;queued=true;}
    }
    levels[v]=voiceLevels_[v]*place.gain*(preparation_[v]?preparationGain_[v]:1.f)*response.DirectGain();
    const auto route=[&](IXAudio2Voice* output,std::array<float,2>& last,float gain){
      const std::array<float,2> matrix{place.left*gain,place.right*gain};
      if(matrix==last)return;
      if(FAILED(voices_[v]->SetOutputMatrix(output,1,2,matrix.data(),mixOperation)))++spatialUpdateErrors_;
      else {last=matrix;queued=true;}
    };
    if(room_.Voice()){
      if(environmental_[v] && !roomDirty_){
        if(FAILED(room_.Voice()->EnableEffect(0,mixOperation)))++spatialUpdateErrors_;
        else {roomDirty_=true;queued=true;}
      }
      route(room_.Voice(),mix.wet,environmental_[v]&&roomDirty_?response.WetSend():0);
    }
    if(outputChannels_==2)route(master_,mix.dry,1);
    // Mono and surround endpoints retain XAudio2's native routing; attenuation
    // still applies. Stereo gets equal-power pan, including already-playing tails.
    const float peak=voiceEnvelopes_[v]?voiceEnvelopes_[v]->Peak(status.SamplesPlayed):voicePeaks_[v];
    // Reserve headroom for the wet bus, including already-decaying reflections.
    peakLoad+=levels[v]*peak*(environmental_[v]&&room_.Voice()?1.25f:1.f);
  }
  effectGain_=sound::MixGain(effectGain_,peakLoad,seconds);
  for(size_t v=0;v<voices_.size();++v)if(voiceLevels_[v]>0){
    const float volume=roomGain*effectGain_*levels[v];
    if(volume==nativeMix_[v].volume)continue;
    if(FAILED(voices_[v]->SetVolume(volume,mixOperation)))++spatialUpdateErrors_;
    else {nativeMix_[v].volume=volume;queued=true;}
  }
  if(queued && FAILED(engine_->CommitChanges(mixOperation))){
    nativeMix_={};++spatialUpdateErrors_;
  }
}
