// Offline native game capture. The ordinary combat review plays at 60 Hz.
// No player profile writes, audio playback, external encoder or downloads.
#include "game/Game.h"
#include "game/AttackWarning.h"
#include "tests/CounterFixture.h"
#include "tests/EmberFixture.h"
#include "tests/ArrowFixture.h"
#include "tests/PrayerFixture.h"
#include "tests/HuntFixture.h"
#include "tests/GateFixture.h"
#include "tests/WatchFixture.h"
#include "tests/NorthFixture.h"
#include "tests/LighthouseFixture.h"
#include "game/RenderFrame.h"
#include "tests/FieldCombatFixture.h"
#include "game/SelectionFrame.h"
#include "game/WorldView.h"
#include "game/TerrainSurface.h"
#include "game/PreviewMotion.h"
#include "game/Portraits.h"
#include "game/StageMotion.h"
#include "game/AuthoredLocomotion.h"
#include "engine/Renderer.h"
#include "engine/Audio.h"
#include "platform/Win32Window.h"
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wincodec.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <cstring>
#include <memory>
#include <cmath>
#include <vector>
using Microsoft::WRL::ComPtr;
namespace {
constexpr unsigned width=1280,height=720,fps=60;
void Check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
void Hr(HRESULT value){if(FAILED(value)){std::cerr<<"HRESULT 0x"<<std::hex<<value<<std::dec<<'\n';throw std::runtime_error("Video encoder/decoder operation failed");}}
class Movie {
 ComPtr<IMFSinkWriter> writer;ComPtr<IWICImagingFactory> images;DWORD stream=0;unsigned frame=0;
 const unsigned rate;
 static constexpr unsigned hz=48000;
 DWORD audioStream=0;
 std::vector<std::int16_t> audio;
 std::array<unsigned,size_t(sound::Cue::Count)> sequence{};
 void AudioTrack(unsigned frames) {
  Check(hz%rate==0,"Audio needs whole samples per frame");
  audio.resize(size_t(frames)*(hz/rate)*2);
  ComPtr<IMFMediaType> output,input;
  Hr(MFCreateMediaType(&output));Hr(MFCreateMediaType(&input));
  for(auto* format:{output.Get(),input.Get()}) {
   Hr(format->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Audio));
   Hr(format->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS,2));
   Hr(format->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,hz));
   Hr(format->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE,16));
  }
  Hr(output->SetGUID(MF_MT_SUBTYPE,MFAudioFormat_AAC));
  Hr(output->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND,24000));
  Hr(writer->AddStream(output.Get(),&audioStream));
  Hr(input->SetGUID(MF_MT_SUBTYPE,MFAudioFormat_PCM));
  Hr(input->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT,4));
  Hr(input->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND,hz*4));
  Hr(writer->SetInputMediaType(audioStream,input.Get(),nullptr));
 }
 void WriteAudio(LONGLONG time,LONGLONG duration) {
  const unsigned samples=2*(hz/rate),bytes=samples*sizeof(std::int16_t);
  Check((size_t(frame)+1)*samples<=audio.size(),"Audio timeline overflow");
  ComPtr<IMFMediaBuffer> buffer;ComPtr<IMFSample> sample;
  Hr(MFCreateMemoryBuffer(bytes,&buffer));
  BYTE* dest=nullptr;Hr(buffer->Lock(&dest,nullptr,nullptr));
  std::memcpy(dest,audio.data()+size_t(frame)*samples,bytes);
  Hr(buffer->Unlock());Hr(buffer->SetCurrentLength(bytes));
  Hr(MFCreateSample(&sample));Hr(sample->AddBuffer(buffer.Get()));
  Hr(sample->SetSampleTime(time));Hr(sample->SetSampleDuration(duration));
  Hr(writer->WriteSample(audioStream,sample.Get()));
 }
public:
 explicit Movie(const std::filesystem::path& path,unsigned fpsOut=fps,unsigned soundFrames=0):rate(fpsOut){
  ComPtr<IMFAttributes> options;Hr(MFCreateAttributes(&options,1));Hr(options->SetUINT32(MF_SINK_WRITER_DISABLE_THROTTLING,TRUE));
  Hr(MFCreateSinkWriterFromURL(path.c_str(),nullptr,options.Get(),&writer));
  ComPtr<IMFMediaType> output,input;Hr(MFCreateMediaType(&output));Hr(output->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video));
  Hr(output->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_H264));Hr(output->SetUINT32(MF_MT_AVG_BITRATE,8000000));
  Hr(output->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive));
  Hr(MFSetAttributeSize(output.Get(),MF_MT_FRAME_SIZE,width,height));Hr(MFSetAttributeRatio(output.Get(),MF_MT_FRAME_RATE,rate,1));
  Hr(MFSetAttributeRatio(output.Get(),MF_MT_PIXEL_ASPECT_RATIO,1,1));Hr(writer->AddStream(output.Get(),&stream));
  Hr(MFCreateMediaType(&input));Hr(input->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video));Hr(input->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_RGB32));
  Hr(input->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive));Hr(input->SetUINT32(MF_MT_DEFAULT_STRIDE,width*4));
  Hr(MFSetAttributeSize(input.Get(),MF_MT_FRAME_SIZE,width,height));Hr(MFSetAttributeRatio(input.Get(),MF_MT_FRAME_RATE,rate,1));
  Hr(MFSetAttributeRatio(input.Get(),MF_MT_PIXEL_ASPECT_RATIO,1,1));Hr(writer->SetInputMediaType(stream,input.Get(),nullptr));
  if(soundFrames)AudioTrack(soundFrames);
  Hr(writer->BeginWriting());
  Hr(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&images)));
 }
 // Dry Foley for inspection. Schedule each cue on the first video frame
 // that shows the new support. Slow takes retain the native sample pitch.
 void Contact(sound::Cue cue,rpg::Vec2 source={}) {
  const unsigned n=sequence[size_t(cue)]++;
  const auto pcm=sound::Generate(cue,n%sound::EffectVariants(cue));
  Check(!pcm.empty(),"Missing contact cue");
  const double step=double(sound::sampleRate)*sound::EmitterPitch(cue,n,source)/hz;
  size_t offset=size_t(frame)*2*(hz/rate);
  for(double x=0;x+1<pcm.size() && offset+1<audio.size();x+=step,offset+=2) {
   const auto a=size_t(x);
   const float value=(pcm[a]+float(pcm[a+1]-pcm[a])*float(x-a))*sound::CueLevel(cue);
   audio[offset]=audio[offset+1]=std::int16_t(std::clamp(audio[offset]+value,-32000.f,32000.f));
  }
  std::cout<<"Contact at frame "<<frame<<" cue "<<int(cue)<<'\n';
 }
 void Write(const std::filesystem::path& path){
  ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> image;ComPtr<IWICFormatConverter> converter;
  Hr(images->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder));Hr(decoder->GetFrame(0,&image));
  Hr(images->CreateFormatConverter(&converter));Hr(converter->Initialize(image.Get(),GUID_WICPixelFormat32bppBGR,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
  ComPtr<IMFMediaBuffer> buffer;
  Hr(MFCreateMemoryBuffer(width*height*4,&buffer));
  BYTE* bytes=nullptr;Hr(buffer->Lock(&bytes,nullptr,nullptr));
  const HRESULT copied=converter->CopyPixels(nullptr,width*4,width*height*4,bytes);Hr(buffer->Unlock());Hr(copied);
  Submit(buffer.Get());
 }
 void WritePixels(const std::vector<std::uint8_t>& bgra) {
  Check(bgra.size()==width*height*4,"Unexpected video dimensions");
  ComPtr<IMFMediaBuffer> buffer;
  Hr(MFCreateMemoryBuffer(width*height*4,&buffer));
  BYTE* bytes=nullptr;Hr(buffer->Lock(&bytes,nullptr,nullptr));
  std::memcpy(bytes,bgra.data(),bgra.size());Hr(buffer->Unlock());
  Submit(buffer.Get());
 }
 private:
 void Submit(IMFMediaBuffer* buffer) {
  ComPtr<IMFSample> sample;
  Hr(buffer->SetCurrentLength(width*height*4));Hr(MFCreateSample(&sample));Hr(sample->AddBuffer(buffer));
  const LONGLONG time=LONGLONG(frame)*10000000/rate,next=LONGLONG(frame+1)*10000000/rate;
  Hr(sample->SetSampleTime(time));Hr(sample->SetSampleDuration(next-time));Hr(writer->WriteSample(stream,sample.Get()));
  if(!audio.empty())WriteAudio(time,next-time);
  ++frame;
 }
 public:
 void Finish(){Hr(writer->Finalize());writer.Reset();}
};
void HillsideReview(Renderer& renderer,const std::filesystem::path& out,bool stills,bool stationary) {
 using Id=rpg::ClassId;
 struct Take {Id id;bool female,down;float orbit,pitch,distance;};
 constexpr Take takes[]={
   {Id::Warrior,false,true,.94f,.32f,3.5f},
   {Id::Scout,true,true,.90f,.24f,3.75f},
   {Id::Mage,false,false,.62f,.045f,4.35f},
   {Id::Priest,true,true,-.48f,.32f,4.05f}
 };
 constexpr int frames=108;
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/(stationary?"standing.mp4":"hillside.mp4"),30,frames*unsigned(std::size(takes)));
 std::ofstream markers(out/"contacts.csv");
 markers<<"take,frame,event,index\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 for(unsigned k=0;k<std::size(takes);++k) {
   const auto& take=takes[k];
   fieldtest::Start(game,take.id,take.female,take.down);
   game.TakeSoundEvents();
   const float sign=take.down?1.f:-1.f;
   const float facing=sign*DirectX::XM_PIDIV2;
   const int first=36,second=first+int(std::ceil(game.State().Spell(0).recovery*120))+27;
   const bool blade=take.id==Id::Warrior;
   int hits=0,releases=0;
   for(int f=0;f<frames;++f) {
     bool impact=false,launch=false;
     for(int n=0;n<4;++n) {
       const int tick=f*4+n;
       rpg::Command command;
       command.facingYaw=facing;command.steerFacing=true;
       if(tick==first)command.ability=0;
       if(tick==second)command.ability=12;
       if(blade && tick==250)command.ability=1;
       const float side=stationary?0.f:blade?.22f:.63f;
       if(tick<second-22)command.movement.z=side*sign;
       else if(tick<second+60)command.movement.z=-side*sign;
       else if(!stationary && !blade && tick<second+128)command.movement.x=-sign*.69f;
       game.ExecuteCommand(command,1.f/120);
       const auto cues=game.TakeSoundEvents();
       if(movie)for(unsigned j=0;j<cues.count;++j)movie->Contact(cues.cues[j]);
       for(std::size_t j=0;j<game.State().VisualEventCount();++j) {
         const auto& e=game.State().VisualEvents()[j];
         using K=rpg::CombatVisualKind;
         if(e.kind==K::SpellCast || e.kind==K::Strike || e.kind==K::HeavyStrike) {
           launch=true;++releases;
         }
         if((e.kind==K::Hit || e.kind==K::HeavyHit) && e.primary && e.actor==100) {
           impact=true;++hits;
         }
       }
     }
     if(launch)markers<<k<<','<<k*frames+f<<",launch,"<<releases<<'\n';
     if(impact)markers<<k<<','<<k*frames+f<<",impact,"<<hits<<'\n';
     if(stills && !impact && !launch && f!=5 && f!=84)continue;
     const float u=float(f)/(frames-1);
     game.SetCameraOrbit(facing+take.orbit+.33f*(u-.5f),take.pitch+.04f*u,take.distance+.30f*u);
     Check(renderer.BeginFrame(),"Field frame");game.Render(renderer,false);
     const auto path=out/((impact||launch||f==5||f==84)?
       std::to_string(k)+(impact?"-impact-"+std::to_string(hits):launch?"-launch-"+std::to_string(releases):
         f==5?"-opening":"-recovery")+".png":"current.png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Field capture");
     if(movie)movie->Write(path);
   }
   std::cout<<"field take "<<k<<" casts "<<releases<<" primary hits "<<hits<<std::endl;
   Check(hits==(blade?3:2) && hits==releases,"Field combat did not connect");
 }
 if(movie)movie->Finish();
 markers.flush();
 Check(markers.good(),"Cannot write contact markers");
 Check(renderer.ValidateDebugMessages(),"Hillside diagnostics");
}
// Script the initial separation and camera only. Observe the existing
// warning, damage and release clocks to select the review frames.
// The only authored placement is the player's start. No opponents are
// spawned or moved by this camera. Navigation, casts, and the defence run live.
void HuntReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 using K=rpg::CombatVisualKind;
 constexpr int frames=21*30;
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"hunt.mp4",30,frames*unsigned(std::size(huntreview::roles)));
 std::ofstream csv(out/"hunt.csv");
 csv<<"take,frame,pose,health,maximum,x,z,altitude,selected,wolf,boar,hunting,searching,returning,aid,wraps,actual,blocked,stage\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 for(unsigned i=0;i<std::size(huntreview::roles);++i){
   const auto school=huntreview::roles[i];
   Check(game.RestoreSnapshot(huntreview::Start(school)),"Hunt snapshot");
   game.SetCameraOrbit(-1.54f,.45f,9.f);game.TakeSoundEvents();
   const auto& s=game.State();
   float restored=0,absorbed=0;
   int leaps=0,sweeps=0,search=0,home=0,rejoin=0;
   for(int f=0;f<frames;++f) {
     for(int n=0;n<4;++n) {
       game.ExecuteCommand(huntreview::Input(s,f*4+n,120),1.f/120);
       const auto audio=game.TakeSoundEvents();
       if(movie)for(unsigned j=0;j<audio.count;++j)movie->Contact(audio.cues[j]);
       for(unsigned k=0;k<s.VisualEventCount();++k){
         const auto& e=s.VisualEvents()[k];
         if(e.kind==K::WrapTick || e.kind==K::Mend)restored+=e.restored;
         if(e.kind==K::BarrierHit)absorbed+=e.absorbed;
         if(e.followUp && e.kind==K::BeastBite)++leaps;
         if(e.followUp && e.kind==K::BeastCharge)++sweeps;
       }
     }
     const auto& w=huntreview::Animal(s,huntreview::wolf);
     const auto& b=huntreview::Animal(s,huntreview::boar);
     const auto& care=s.Care();
     search+=care.searching>0;home+=care.returning>0;
     if(f>480 && w.state==rpg::EnemyState::Pursuing)++rejoin;
     const auto t=f/30.f;
     const auto ease=[t](float a,float b){const float u=std::clamp((t-a)/(b-a),0.f,1.f);return u*u*(3.f-2.f*u);};
     const float ridge=ease(4.5f,7.3f)-ease(16.1f,18.75f);
     const float close=ease(1.7f,3.8f)-ease(4.1f,5.25f);
     game.SetCameraOrbit(-1.54f+.54f*close+1.67f*ridge,.49f+.36f*ridge-.12f*close,8.5f-1.9f*ridge-2.2f*close);
     const char* pose=f==22?"open":f==43?"charge":f==72?"reply":f==105?"gather":f==118?"pounce":
       f==126?"claws":f==160?"sweep":f==173?"sidestep":f==185?"clear":f==207?"run":f==248?"cover":
       f==282?"trail":f==309?"turn":f==356?"rest":f==376?"wrap":f==431?"home":f==505?"downhill":
       f==553?"return":f==578?"rejoin":f==608?"counter":f==629?"end":"";
     const char* phase=care.active?"aid":care.hunting?"combat":care.searching?"search":
         care.wait>0?"breath":care.returning?"return":"safe";
     csv<<i<<','<<i*frames+f<<','<<pose<<','<<s.Health()<<','<<s.MaxHealth()<<','<<s.Player().x<<','<<s.Player().z
        <<','<<rpg::WorldMap::Height(s.Player())<<','<<(s.TargetActor()?s.TargetActor()->id:0)<<','<<w.health<<','<<b.health
        <<','<<care.hunting<<','<<care.searching<<','<<care.returning<<','<<care.active<<','<<care.ticks
        <<','<<restored<<','<<absorbed<<','<<phase<<'\n';
     if(stills && !*pose)continue;
     Check(renderer.BeginFrame(),"Hunt review begin");game.Render(renderer,true);
     const auto path=out/(!*pose?"current.png":std::to_string(i)+"-"+pose+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Hunt capture");
     if(movie)movie->Write(path);
   }
   std::cout<<"Hunt "<<i<<" leaps "<<leaps<<" sweeps "<<sweeps<<" search "<<search<<" return "<<home
            <<" rejoin "<<rejoin<<" healed "<<restored<<" absorbed "<<absorbed<<" health "<<s.Health()<<std::endl;
   Check(leaps && sweeps && search && home && rejoin && s.Health()>0,"Incomplete hunt sequence");
 }
 if(movie)movie->Finish();
}
void LighthouseReview(Renderer& renderer,const std::filesystem::path& out,bool film,bool keeper) {
 using namespace lighttest;
 constexpr int hz=24,frames=hz*100;
 std::unique_ptr<Movie> movie;
 if(film)movie=std::make_unique<Movie>(out/(keeper?"Glass-Light-keeper.mp4":"Glass-Light-docket.mp4"),hz,frames);
 std::ofstream csv(out/"lighthouse.csv");
 csv<<"frame,mark,stage,buoys,crossing,beam,bearing,shipX,shipZ,clock,mirrors,faults,health,gold\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;
 game.Initialize();Check(game.RestoreSnapshot(Released(keeper,true,keeper)),"No freed crew");
 game.TakeSoundEvents();
 const auto& s=game.State();
 const int initial=s.Gold();
 game.OpenPanel(ui::Panel::Dispatch);
 auto stage=PhaseL::Offer;
 int age=0;bool found[15]{};
 float yaw=.1f,pitch=.31f,zoom=7.4f;
 std::vector<std::uint8_t> pixels;
 bool choosing=false;
 for(int frame=0;frame<frames;++frame) {
   const auto before=s.Watch().light;
   if(before.stage!=stage) {
     age=0;stage=before.stage;
     if(stage==PhaseL::Search)yaw=keeper?.88f:-.58f;
     if(stage==PhaseL::Duel)yaw=3.14f;
     if(stage==PhaseL::Papers)yaw=.46f;
     if(before.Paid())game.OpenPanel(ui::Panel::Dispatch);
   }
   if(stage==PhaseL::Papers && !choosing && before.distance<1.2f && s.CanTakeCoach()) {
     game.ExecuteCommand(Use(),1.f/120);game.TakeSoundEvents();age=0;choosing=true;
   }
   int pause=before.Paid()?hz*4:stage==PhaseL::Offer?hz*3:stage==PhaseL::Search?hz*2:
     stage==PhaseL::Papers && choosing?hz*4:stage==PhaseL::Landing?hz*2:stage==PhaseL::Repair?hz:0;
   if(stage==PhaseL::Offer && age==pause)game.OpenPanel(ui::Panel::None);
   for(int sub=0;sub<5;++sub) {
     const auto current=s.Watch().light;
     rpg::Command c;
     if(current.stage==stage && age>=pause && !current.Paid()) {
       c=current.Fighting()?MirrorFight(s):Island(s,keeper);
       if(stage==PhaseL::Papers && !choosing && current.distance<1.3f)c=Go(s,Lamp::book);
       if(stage==PhaseL::Papers && choosing)game.OpenPanel(ui::Panel::None);
     }
     game.ExecuteCommand(c,1.f/120);
     const auto events=game.TakeSoundEvents();
     if(movie)for(unsigned j=0;j<events.count;++j)movie->Contact(events.cues[j],events.origins[j]);
   }
   const auto a=s.Watch().light;
   const bool approach=a.stage==PhaseL::Search || a.stage==PhaseL::Repair;
   float orbit=a.Offer()?.1f:a.stage==PhaseL::Search?(keeper?1.1f:-.68f):a.stage==PhaseL::Repair?(keeper?-.56f:.64f):
     a.Fighting()?3.14f+.22f*std::sin(frame*.009f):a.stage>=PhaseL::Papers?.32f:0;
   float view=a.Fighting()?.91f:approach?.27f:a.stage==PhaseL::Ready?.46f:a.stage>=PhaseL::Papers?.32f:.135f;
   float range=a.Fighting()?13.1f:approach?6.8f:a.stage==PhaseL::Ready?9.2f:a.stage>=PhaseL::Papers?6.15f:10.8f;
   yaw+=std::clamp(orbit-yaw,-.056f,.056f);
   pitch+=std::clamp(view-pitch,-.035f,.035f);
   zoom+=std::clamp(range-zoom,-.27f,.27f);
   game.SetCameraOrbit(yaw,pitch,zoom);
   const char* mark="";
   const auto take=[&](int i,bool when,const char* name){if(!*mark && when && !found[i]){mark=name;found[i]=true;}};
   take(0,a.Offer() && age==25,"orders");
   take(1,a.stage==PhaseL::Search && age==16,"pier");
   take(2,a.stage==PhaseL::Search && a.distance<3.3f,"clue");
   take(3,a.stage==PhaseL::Repair && a.distance<3.3f,"lens");
   take(4,a.stage==PhaseL::Ready && a.distance<6,"wheel");
   take(5,a.Guiding() && a.Aligned(),"beam");
   take(6,a.Guiding() && a.moored==1 && a.voyage>1.52f,"ship");
   take(7,a.stage==PhaseL::Landing && age>=25,"port");
   take(14,a.Fighting() && stage==PhaseL::Duel && age==0,"turn");
   take(8,a.Fighting() && !a.shards && a.clock>2.38f,"duel");
   take(9,a.Fighting() && a.shards==1 && a.flash>.28f && a.flash<.65f,"mirror");
   take(10,a.Fighting() && !a.Shield() && a.clock>.9f,"strike");
   take(11,a.stage==PhaseL::Papers && a.distance<4.75f && !choosing,"rescue");
   take(12,a.stage==PhaseL::Papers && choosing && age==43,"decision");
   take(13,a.Paid() && age==45,"receipt");
   csv<<frame<<','<<mark<<','<<int(a.stage)<<','<<a.moored<<','<<a.voyage<<','<<a.Beam()<<','<<a.Bearing()
      <<','<<a.Ship().x<<','<<a.Ship().z<<','<<a.clock<<','<<a.shards<<','<<a.faults<<','<<s.Health()<<','<<s.Gold()<<'\n';
   if(movie || *mark) {
     Check(renderer.BeginFrame(),"Light frame");game.Render(renderer,true);
     if(!renderer.Error().empty() || (*mark && !renderer.Capture((out/(std::string(mark)+".png")).wstring())) ||
       (movie && !renderer.CapturePixels(pixels))) {
       std::wcerr<<L"Lighthouse frame "<<frame<<L" failed: "<<renderer.Error()<<std::endl;
       Check(false,"Lighthouse capture");
     }
     Check(renderer.EndFrame(false),"Light frame end");
     if(movie)movie->WritePixels(pixels);
   }
   if(a.Paid() && stage==PhaseL::Paid && age>=pause)break;
   ++age;
 }
 if(movie)movie->Finish();
 const auto result=s.Watch().light;
 std::cout<<"Instance capacity "<<renderer.WorldInstanceCapacity()<<" Lighthouse "<<int(result.stage)<<" keeper "<<result.witness<<" buoys "<<result.moored<<" payment "<<s.Gold()-initial<<" hp "<<s.Health()<<std::endl;
 Check(result.Paid() && result.witness==keeper && result.moored==3 && (result.orders==Lamp::Orders::Decoy)==keeper &&
   !result.faults && s.Gold()==initial+result.Reward(),"Incomplete light");
 for(int i=0;i<15;++i)if(!found[i]){std::cerr<<"Missing checkpoint "<<i<<"\n";Check(false,"Light coverage");}
 Check(renderer.ValidateDebugMessages(),"Light renderer");
}

void AnchorageReview(Renderer& renderer,const std::filesystem::path& out,bool film,bool code) {
 using namespace anchortest;
 constexpr int hz=24,frames=hz*100;
 std::unique_ptr<Movie> movie;
 if(film)movie=std::make_unique<Movie>(out/(code?"Black-Sail-Password.mp4":"Black-Sail-Inventory.mp4"),hz,frames);
 std::ofstream csv(out/"boarding.csv");
 csv<<"frame,mark,stage,freed,clock,broken,locked,x,z,faults,health,gold\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;
 game.Initialize();Check(game.RestoreSnapshot(Verdict(code)),"No tollhouse verdict");
 game.TakeSoundEvents();
 const auto& s=game.State();
 const int initial=s.Gold();
 game.OpenPanel(ui::Panel::Dispatch);
 auto stage=LegA::Offer;
 int age=0;bool found[14]{};
 float yaw=-.74f,pitch=.39f,zoom=7.4f;
 std::vector<std::uint8_t> pixels;
 for(int frame=0;frame<frames;++frame) {
   const auto before=s.Watch().harbour;
   if(before.stage!=stage) {
     age=0;stage=before.stage;
     if(stage==LegA::Board)yaw=0;
     if(stage==LegA::Paid)game.OpenPanel(ui::Panel::Dispatch);
   }
   int pause=stage==LegA::Paid?hz*7:stage==LegA::Offer?hz*3:stage==LegA::Board?hz*2:
       stage==LegA::Holds?hz:stage==LegA::Rally?hz/2:0;
   if(stage==LegA::Offer && age==pause)game.OpenPanel(ui::Panel::None);
   for(int sub=0;sub<5;++sub) {
     const auto current=s.Watch().harbour;
     rpg::Command c;
     if(current.stage==stage && age>=pause && !current.Paid())
       c=current.Fighting()?Duel(s):Board(s);
     game.ExecuteCommand(c,1.f/120);
     const auto events=game.TakeSoundEvents();
     if(movie)for(unsigned j=0;j<events.count;++j)movie->Contact(events.cues[j],events.origins[j]);
   }
   const auto a=s.Watch().harbour;
   float orbit=a.Offer()?-.61f:a.stage==LegA::Board?(code?.36f:-.36f):
     a.Fighting()?.28f*std::sin(frame*.0071f):a.Paid()?-.092f:a.stage==LegA::Rescued?-.36f:0;
   float view=a.Fighting()?.83f:a.stage==LegA::Holds || a.Timed()?.66f:a.stage==LegA::Rally?.38f:a.Paid()?.31f:a.stage==LegA::Board?.155f:.29f;
   float range=a.Fighting()?12.24f:a.stage==LegA::Holds || a.Timed()?10.4f:a.Paid()?9.45f:a.stage==LegA::Rescued?6.35f:8.1f;
   yaw+=std::clamp(orbit-yaw,-.042f,.042f);
   pitch+=std::clamp(view-pitch,-.018f,.018f);
   zoom+=std::clamp(range-zoom,-.18f,.18f);
   game.SetCameraOrbit(yaw,pitch,zoom);
   const char* mark="";
   const auto take=[&](int i,bool when,const char* name){if(!*mark && when && !found[i]){mark=name;found[i]=true;}};
   take(0,a.Offer() && age==25,"orders");
   take(1,a.stage==LegA::Board && age==16,"pier");
   take(2,(a.Timed() || a.stage==LegA::Holds) && age>=16 && !a.freed,"hatches");
   take(3,a.freed>0 && a.freed<3,"rope");
   take(4,a.stage==LegA::Rally && a.distance<4,"bell");
   take(5,a.Fighting() && !a.broken && !a.locked && a.OnChain(s.Player()),"bait");
   take(6,a.Fighting() && !a.broken && a.locked && a.Boundary()<.32f,"shot");
   take(7,a.Fighting() && a.hit && a.Shield() && a.flash>.53f && a.flash<.78f,"gunner");
   take(8,a.Fighting() && a.Shield() && a.broken && a.locked,"second");
   take(9,a.Fighting() && !a.Shield() && a.hit && a.flash>.35f && a.flash<.62f,"barrage");
   take(10,a.Fighting() && !a.Shield() && a.locked && a.Boundary()<.42f,"twin");
   take(11,a.Fighting() && a.paired && a.flash>.5f && a.flash<.72f,"blast");
   take(12,a.stage==LegA::Rescued && a.distance<4,"rescue");
   take(13,a.Paid() && age==73,"receipt");
   csv<<frame<<','<<mark<<','<<int(a.stage)<<','<<a.freed<<','<<a.clock<<','<<a.broken<<','<<a.locked
      <<','<<a.aim.x<<','<<a.aim.z<<','<<a.faults<<','<<s.Health()<<','<<s.Gold()<<'\n';
   if(movie || *mark) {
     Check(renderer.BeginFrame(),"Boarding frame");game.Render(renderer,true);
     if(*mark)Check(renderer.Capture((out/(std::string(mark)+".png")).wstring()),"Boarding shot");
     if(movie)Check(renderer.CapturePixels(pixels),"Boarding movie");
     Check(renderer.EndFrame(false),"Boarding frame end");
     if(movie)movie->WritePixels(pixels);
   }
   if(a.Paid() && stage==LegA::Paid && age>=pause)break;
   ++age;
 }
 if(movie)movie->Finish();
 const auto result=s.Watch().harbour;
 std::cout<<"Anchor "<<int(result.stage)<<" password "<<result.inside<<" freed "<<result.freed<<" payment "<<s.Gold()-initial<<" hp "<<s.Health()<<std::endl;
 Check(result.Paid() && result.inside==code && s.Gold()==initial+result.Reward(),"Boarding incomplete");
 for(int i=0;i<14;++i)if(!found[i]){std::cerr<<"Missing checkpoint "<<i<<"\n";Check(false,"Boarding coverage");}
 Check(renderer.ValidateDebugMessages(),"Boarding renderer");
}
void TollReview(Renderer& renderer,const std::filesystem::path& out,bool film,int path) {
 using namespace tolltest;
 constexpr int hz=24,frames=hz*100;
 const bool witness=path==1,medicine=path!=0;
 std::unique_ptr<Movie> movie;
 if(film)movie=std::make_unique<Movie>(out/"Black-Tollhouse.mp4",hz,frames);
 std::ofstream csv(out/"tollhouse.csv");
 csv<<"frame,mark,stage,catches,clock,round,sheltered,blocked,faults,health,gold\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;
 game.Initialize();Check(game.RestoreSnapshot(Papers(witness,medicine)),"Missing warrant");
 game.TakeSoundEvents();
 const auto& s=game.State();
 std::vector<std::uint8_t> pixels;
 game.OpenPanel(ui::Panel::Dispatch);
 auto phase=LegT::Offer;
 int age=0;bool found[13]{};
 float yaw=-.9f,pitch=.43f,zoom=8.4f;
 const int initial=s.Gold();
 for(int frame=0;frame<frames;++frame) {
   const auto before=s.Watch().toll;
   if(before.stage!=phase) {
     phase=before.stage;age=0;
     if(phase==LegT::Terms || phase==LegT::Paid)game.OpenPanel(ui::Panel::Dispatch);
     if(phase==LegT::Evidence)yaw=0;
   }
   const bool reading=phase==LegT::Offer || phase==LegT::Terms || phase==LegT::Paid;
   const int pause=reading?hz*3:phase==LegT::Evidence?hz:phase==LegT::Sealed?hz/2:0;
   if(reading && age==pause && phase!=LegT::Paid)game.OpenPanel(ui::Panel::None);
   for(int i=0;i<5;++i) {
     rpg::Command input;
     const auto t=s.Watch().toll;
     if(phase==t.stage && age>=pause && !t.Paid())
       input=t.Fighting()?ShelteredDuel(s,witness):Intercept(s,witness);
     game.ExecuteCommand(input,1.f/120);
     const auto events=game.TakeSoundEvents();
     if(movie)for(unsigned j=0;j<events.count;++j)movie->Contact(events.cues[j],events.origins[j]);
   }
   const auto t=s.Watch().toll;
   const float aim=t.stage==LegT::Evidence?(path==0?0.f:witness?-.47f:.47f):
     t.stage>=LegT::Arrest?2.87f:t.Fighting()?.21f*std::sin(frame*.007f):0.f;
   yaw+=std::clamp(std::remainder(aim-yaw,6.2831853f),-.092f,.092f);
   pitch+=std::clamp((t.Fighting()?.79f:t.Racing()?.52f:t.stage>=LegT::Arrest?.34f:.36f)-pitch,-.019f,.019f);
   zoom+=std::clamp((t.Fighting()?12.f:t.Racing()?10.3f:t.stage>=LegT::Arrest?5.8f:8.f)-zoom,-.19f,.19f);
   game.SetCameraOrbit(yaw,pitch,zoom);
   const char* mark="";
   const auto take=[&](int i,bool when,const char* name){if(!*mark && when && !found[i]){mark=name;found[i]=true;}};
   take(0,t.Offer() && age==32,"orders");
   take(1,t.stage==LegT::Evidence && age==17,"post");
   take(2,t.stage==LegT::Evidence && t.range<3.5f,"proof");
   take(3,t.stage==LegT::Ready && t.range<3.9f,"lift");
   take(4,t.Racing() && t.catches==1,"chase");
   take(5,t.Racing() && t.catches==2 && t.clock>6,"brakes");
   take(6,t.stage==LegT::Sealed && t.here,"gate");
   take(7,t.Fighting() && t.clock>1.4f,"tower");
   take(8,t.Fighting() && t.flash>.46f && t.flash<.6f,"salvo");
   take(9,t.Fighting() && t.covered && t.round && t.Remaining()<1.51f,"shadow");
   take(10,t.stage==LegT::Arrest && t.range<3.2f,"arrest");
   take(11,t.stage==LegT::Terms && age==32,"terms");
   take(12,t.Paid() && age==34,"sentence");
   csv<<frame<<','<<mark<<','<<int(t.stage)<<','<<t.catches<<','<<t.clock<<','<<t.round<<','<<t.covered<<','<<t.blocked
     <<','<<t.faults<<','<<s.Health()<<','<<s.Gold()<<'\n';
   if(movie || *mark) {
     Check(renderer.BeginFrame(),"Toll frame");game.Render(renderer,true);
     if(*mark)Check(renderer.Capture((out/(std::string(mark)+".png")).wstring()),"Toll still");
     if(movie)Check(renderer.CapturePixels(pixels),"Toll movie");
     Check(renderer.EndFrame(false),"Toll frame end");
     if(movie)movie->WritePixels(pixels);
   }
   if(t.Paid() && age>=hz*3 && phase==LegT::Paid)break;
   ++age;
 }
 if(movie)movie->Finish();
 const auto result=s.Watch().toll;
 std::cout<<"Toll stage "<<int(result.stage)<<" verdict "<<int(result.verdict)<<" penalty "<<result.faults<<" payment "<<s.Gold()-initial<<"\n";
 Check(result.Paid() && result.Deal()==witness && s.Gold()==initial+result.Reward(),"Toll payment");
 for(int i=0;i<13;++i)if(!found[i]) {std::cerr<<"Missing still "<<i<<"\n";Check(false,"Toll coverage");}
 Check(renderer.ValidateDebugMessages(),"Toll renderer");
}
void MillReview(Renderer& renderer,const std::filesystem::path& out,bool bells,bool film) {
 using namespace milltest;
 auto owner=std::make_unique<Game>();auto& game=*owner;
 game.Initialize();Check(game.RestoreSnapshot(Evidence(bells,bells)),"Mill evidence");
 const auto& s=game.State();
 std::ofstream log(out/"mill.csv");
 log<<"frame,stage,sector,hold,pressure,armour,health,gold\n";
 bool saved[12]{};
 const auto snap=[&](int i,const wchar_t* name) {
   if(saved[i])return;
   saved[i]=true;
   Check(renderer.BeginFrame(),"Mill frame");
   game.Render(renderer,true);
   Check(renderer.Capture((out/name).wstring()) && renderer.EndFrame(false),"Mill capture");
 };
 constexpr int hz=24;
 std::unique_ptr<Movie> movie;
 if(film)movie=std::make_unique<Movie>(out/"Salt-Mill.mp4",hz,120*hz);
 std::vector<std::uint8_t> pixels;
 const auto record=[&]() {
   if(!movie)return;
   Check(renderer.BeginFrame(),"Mill movie frame");
   game.Render(renderer,true);
   Check(renderer.CapturePixels(pixels) && renderer.EndFrame(false),"Mill movie capture");
   movie->WritePixels(pixels);
 };
 const auto advance=[&](const rpg::Command& input) {
   game.ExecuteCommand(input,1.f/120);
   const auto events=game.TakeSoundEvents();
   if(movie)for(unsigned j=0;j<events.count;++j)movie->Contact(events.cues[j],events.origins[j]);
 };
 const auto read=[&](int seconds) {
   if(!movie)return;
   for(int f=0;f<seconds*hz;++f) {
     for(int i=0;i<5;++i)advance({});
     record();
   }
 };
 game.OpenPanel(ui::Panel::Dispatch);snap(0,L"offer.png");read(3);
 game.OpenPanel(ui::Panel::None);
 for(int frame=0;frame<hz*110 && !s.Watch().mill.Paid();++frame) {
   const auto m=s.Watch().mill;
   log<<frame<<','<<int(m.stage)<<','<<m.Pad()<<','<<m.hold<<','<<m.clock<<','<<m.broken<<','<<s.Health()<<','<<s.Gold()<<'\n';
   if(m.Search()) {
     if(s.Player().z>95.72f)snap(1,L"yard.png");
     if(m.bay>=0)snap(2,L"evidence.png");
   }
   if(m.stage==Step::Primed && m.atWheel)snap(3,L"wheel.png");
   if(m.Fighting()) {
     if(m.clock>.24f && m.Shield())snap(4,L"opening.png");
     if(m.hold>.46f && !m.Latched())snap(5,L"valve.png");
     if(m.Latched())snap(6,L"latched.png");
     if(m.spray>.55f)snap(7,L"steam.png");
     if(!m.Shield() && m.clock>1.2f)snap(8,L"cross.png");
   }
   if(m.stage==Step::Vault && m.atDesk)snap(9,L"desk.png");
   if(m.stage==Step::Choice) {
     game.OpenPanel(ui::Panel::Dispatch);snap(10,L"decision.png");read(3);
     game.OpenPanel(ui::Panel::None);
   }
   for(int i=0;i<5;++i) {
     const auto& live=s.Watch().mill;
     if(live.stage!=m.stage || (!saved[2] && live.Search() && live.bay>=0) ||
        (!saved[3] && live.stage==Step::Primed && live.atWheel) ||
        (!saved[9] && live.stage==Step::Vault && live.atDesk))break;
     const auto input=m.Fighting()?Pressure(s,bells):ApproachMill(s,bells);
     advance(input);
   }
   record();
 }
 game.OpenPanel(ui::Panel::Dispatch);snap(11,L"outcome.png");read(3);
 if(movie)movie->Finish();
 for(bool image:saved)Check(image,"Missing mill stage");
 Check(s.Watch().mill.Paid() && s.Watch().mill.HasMedicine()==bells && s.Watch().mill.faults==unsigned(bells),"Mill outcome");
 Check(renderer.ValidateDebugMessages(),"Mill renderer");
 std::cout<<"Mill passed. Gold "<<s.Watch().mill.Reward()<<" XP "<<Mill::xp<<" doses "<<s.FieldDoses()<<std::endl;
}
void QuayReview(Renderer& renderer,const std::filesystem::path& out,bool stills,bool beacon) {
 using namespace quaytest;
 constexpr int hz=24,frames=hz*100;
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"quay.mp4",hz,frames);
 std::ofstream csv(out/"quay.csv");
 csv<<"frame,mark,stage,links,tide,front,contacts,faults,health,gold\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;
 game.Initialize();Check(game.RestoreSnapshot(Chart(beacon)),"Lea's chart");
 game.TakeSoundEvents();
 const auto& s=game.State();
 game.OpenPanel(ui::Panel::Dispatch);
 bool marked[16]{};
 float yaw=0,pitch=.39f,zoom=8.4f;
 int age=0;
 auto phase=Leg::Offer;
 for(int frame=0;frame<frames;++frame) {
   if(phase!=s.Watch().quay.stage){age=0;phase=s.Watch().quay.stage;}
   const bool reading=phase==Leg::Offer || phase==Leg::Chart || phase==Leg::Report || phase==Leg::Paid;
   if(reading && age==hz*3 && phase!=Leg::Paid)game.OpenPanel(ui::Panel::None);
   for(int i=0;i<5;++i) {
     rpg::Command cmd;
     const auto& current=s.Watch().quay;
     if(current.stage==phase && (!reading || age>=hz*3))
       cmd=current.Fighting()?Breakers(s,beacon):Sail(s,beacon);
     game.ExecuteCommand(cmd,1.f/120);
     const auto events=game.TakeSoundEvents();
     if(movie)for(unsigned j=0;j<events.count;++j)movie->Contact(events.cues[j]);
   }
   const auto q=s.Watch().quay;
   float aim=q.atLea || q.Paid()?-1.07f:q.Crossing()?(beacon?(q.atTower?-1.39f:.72f):-.31f):0.f;
   if(q.stage==Leg::Ready)aim=beacon?-1.22f:1.94f;
   if(q.stage==Leg::Survey)yaw=0;
   yaw+=std::clamp(std::remainder(aim-yaw,6.2831853f),-.115f,.115f);
   pitch+=std::clamp((q.Fighting()?.74f:q.Crossing() || q.stage==Leg::Ready?.54f:.36f)-pitch,-.024f,.024f);
   zoom+=std::clamp((q.Fighting()?11.7f:q.Crossing()?9.1f:7.1f)-zoom,-.19f,.19f);
   game.SetCameraOrbit(yaw,pitch,zoom);
   const char* mark="";
   const auto take=[&](int i,bool when,const char* name){if(!*mark && when && !marked[i]){mark=name;marked[i]=true;}};
   take(0,frame==32,"chart");
   take(1,q.stage==Leg::Survey && age==7,"wreck");
   take(2,phase==Leg::Chart && age==32,"routes");
   take(3,q.Crossing() && (beacon?q.atTower && q.tide>4:q.links==1),beacon?"beam":"ford");
   take(4,q.Crossing() && q.links==2 && q.pulse>.44f,"signal");
   take(5,q.stage==Leg::Ready && q.range<4.2f,"wheel");
   take(6,q.Fighting() && q.clock>2.5f,"duel");
   take(7,q.Fighting() && q.clock>4.25f,"foam");
   take(8,q.Fighting() && q.hitFlash>.45f,"impact");
   take(9,q.stage==Leg::Rescue && q.range<4.8f,"cage");
   take(10,phase==Leg::Report && age==28,"witness");
   take(11,phase==Leg::Paid && age==34,"reward");
   csv<<frame<<','<<mark<<','<<int(q.stage)<<','<<q.links<<','<<q.tide<<','<<q.Front()<<','<<q.contacts
      <<','<<q.faults<<','<<s.Health()<<','<<s.Gold()<<'\n';
   if(!stills || *mark) {
     Check(renderer.BeginFrame(),"Quay frame");game.Render(renderer,true);
     const auto path=out/(std::string(*mark?mark:"current")+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Quay capture");
     if(movie)movie->Write(path);
   }
   if(phase==Leg::Paid && age>=hz*3)break;
   ++age;
 }
 if(movie)movie->Finish();
 Check(marked[3] && marked[7] && marked[9] && marked[11] && s.Watch().quay.Paid() &&
       s.Watch().quay.faults==unsigned(beacon),"Quay route");
 Check(renderer.ValidateDebugMessages(),"Quay renderer diagnostics");
}
void WardReview(Renderer& renderer,const std::filesystem::path& out,bool stills,bool refuge) {
 using namespace fevertest;
 constexpr int hz=24,frames=hz*100;
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"ward.mp4",hz,frames);
 std::ofstream csv(out/"ward.csv");
 csv<<"frame,mark,phase,mask,locked,remaining,misses,health,gold\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;
 game.Initialize();Check(game.RestoreSnapshot(Manifest(refuge?7:0)),"Wagon manifest");
 game.TakeSoundEvents();
 const auto& s=game.State();
 game.OpenPanel(ui::Panel::Dispatch);
 bool marked[16]{};
 float yaw=3.14f,pitch=.48f,zoom=7.8f;
 int age=0;
 auto phase=Stage::Offer;
 for(int frame=0;frame<frames;++frame) {
   if(phase!=s.Watch().fever.phase){age=0;phase=s.Watch().fever.phase;}
   const bool dialogue=phase==Stage::Offer || phase==Stage::Patient || phase==Stage::Counsel || phase==Stage::Paid;
   if(dialogue && age==hz*3 && phase!=Stage::Paid)game.OpenPanel(ui::Panel::None);
   for(int i=0;i<5;++i) {
     rpg::Command cmd;
     const auto& current=s.Watch().fever;
     if(current.phase==phase && (!dialogue || age>=hz*3))
       cmd=current.Fighting()?Fight(s,refuge):Approach(s,!refuge);
     game.ExecuteCommand(cmd,1.f/120);
     const auto events=game.TakeSoundEvents();
     if(movie)for(unsigned j=0;j<events.count;++j)movie->Contact(events.cues[j]);
   }
   const auto d=s.Watch().fever;
   float aim=d.atDriver || d.phase<=Stage::Witness?3.14f:d.Report() || d.Paid()?-1.62f:1.51f;
   if(d.phase==Stage::Counsel)aim=1.03f;
   if(d.Paid())aim=-1.09f;
   if(d.Fighting()) {
     const auto p=s.Player();
     aim=F::Distance(p,d.source)>1.35f?std::atan2(d.source.x-p.x,d.source.z-p.z):yaw;
   }
   yaw+=std::clamp(std::remainder(aim-yaw,6.2831853f),-.09f,.09f);
   pitch+=std::clamp((d.Tether()?.86f:d.Duel()?.69f:.43f)-pitch,-.024f,.024f);
   zoom+=std::clamp((d.Tether()?11.5f:d.Duel()?9.3f:7.5f)-zoom,-.19f,.19f);
   game.SetCameraOrbit(yaw,pitch,zoom);
   const char* mark="";
   const auto take=[&](int i,bool when,const char* name){if(!*mark && when && !marked[i]){mark=name;marked[i]=true;}};
   take(0,frame==30,"orders");
   take(1,phase==Stage::Patient && age==30,"driver");
   take(2,phase==Stage::Counsel && age==30,"cot");
   take(3,phase==Stage::Armed && d.range<4,"arena");
   take(4,d.Tether() && d.aligned>=0 && !d.locked && d.timer<2.6f,"beam");
   take(5,d.Tether() && d.locked && d.aligned>=0 && d.timer<1.08f,"lock");
   take(6,d.flash>.58f && d.flash<.78f && d.shattered>=0,"shatter");
   take(7,phase==Stage::Duel && age==39,"duel");
   take(8,d.Duel() && d.locked && d.timer<1.25f,"echo");
   take(9,d.Paid() && age==32,"reward");
   take(10,d.misses && d.flash>.47f,"miss");
   take(11,d.echoFlash && d.flash>.51f && d.flash<.72f,"blast");
   take(12,d.Tether() && d.mask==1 && d.locked && d.timer<.66f,"second");
   take(13,d.Duel() && d.shattered>=0 && d.flash>.52f && d.flash<.88f,"breach");
   csv<<frame<<','<<mark<<','<<int(d.phase)<<','<<d.mask<<','<<d.locked<<','<<d.timer<<','<<d.misses
      <<','<<s.Health()<<','<<s.Gold()<<'\n';
   if(!stills || *mark) {
     Check(renderer.BeginFrame(),"Ward frame");game.Render(renderer,true);
     const auto path=out/(std::string(*mark?mark:"current")+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Ward capture");
     if(movie)movie->Write(path);
   }
   if(phase==Stage::Paid && age>=hz*3)break;
   ++age;
 }
 if(movie)movie->Finish();
 Check(marked[5] && marked[6] && marked[8] && marked[9] && s.Watch().fever.mask==7 &&
       s.Watch().fever.Paid() && s.Watch().fever.misses==unsigned(refuge),"Incomplete bellkeeper fight");
 Check(renderer.ValidateDebugMessages(),"Ward renderer diagnostics");
}
void WagonReview(Renderer& renderer,const std::filesystem::path& out,bool stills,bool trail) {
 using namespace dawntest;
 constexpr int hz=24,frames=hz*75;
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"wagon.mp4",hz,frames);
 std::ofstream csv(out/"wagon.csv");
 csv<<"frame,mark,phase,clues,net,leg,lane,pressure,stock,health,gold\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;
 game.Initialize();Check(game.RestoreSnapshot(Dawn(trail?21:0)),"Dawn delivery");
 game.TakeSoundEvents();
 const auto& s=game.State();
 game.OpenPanel(ui::Panel::Dispatch);
 bool marked[16]{};
 float yaw=3.14f,pitch=.53f,zoom=8.3f;
 int rescued=-1,receipt=-1,arrived=-1;
 for(int f=0;f<frames;++f) {
   if(f==hz*3)game.OpenPanel(ui::Panel::None);
   for(int i=0;i<5;++i) {
     rpg::Command cmd;
     if(f==hz*3 && i==0)cmd=Order(trail?O::WheelTracks:O::Bearings);
     else if(f>=hz*3 && (rescued<0 || f>=rescued+hz*2) && (arrived<0 || f>=arrived+hz))
       cmd=Lead(s,trail?2:0);
     game.ExecuteCommand(cmd,1.f/120);
     const auto events=game.TakeSoundEvents();
     if(movie)for(unsigned j=0;j<events.count;++j)movie->Contact(events.cues[j]);
   }
   const auto d=s.Watch().wagon;
   if(d.phase==D::Phase::Rescue && rescued<0)rescued=f;
   if(d.Report() && arrived<0)arrived=f;
   if(d.Paid() && receipt<0)receipt=f;
   float aim=3.14f;
   if(d.Searching())aim=d.reads?(trail?3.66f:2.78f):3.16f;
   if(d.phase==D::Phase::Found || d.Fighting())aim=3.54f;
   if(rescued>=0)aim=d.Escort() && d.Walking()?1.39f:d.Report() || d.Paid()?.087f:.37f;
   yaw+=std::clamp(std::remainder(aim-yaw,6.2831853f),-.078f,.078f);
   const bool viewCamp=d.phase==D::Phase::Found || (d.Fighting() && d.flash>.25f);
   pitch+=std::clamp((viewCamp?.226f:d.Fighting()?.51f:d.Walking()?.49f:d.Escort()?.7f:.44f)-pitch,-.018f,.018f);
   zoom+=std::clamp((d.Escort()?10.5f:d.Fighting()?9.3f:7.2f)-zoom,-.13f,.13f);
   game.SetCameraOrbit(yaw,pitch,zoom);
   const char* mark="";
   const auto take=[&](int i,bool when,const char* name){if(!*mark && when && !marked[i]){mark=name;marked[i]=true;}};
   take(0,f==30,"orders");take(1,d.Searching() && (d.reads==1 || (d.mirrors && d.reads==2)) && d.flash<.64f,"clue");
   take(2,d.phase==D::Phase::Found && d.range<11,"camp");
   take(3,d.Fighting() && d.flash<.79f,"fight");take(4,d.net && d.flash>.29f && d.flash<.72f,"snare");
   take(5,rescued>=0 && f==rescued+8,"rescue");
   take(6,d.Choosing() && d.leg==0 && d.range<4.f,"paths");
   take(7,d.Walking() && !d.leg && d.elapsed>1.55f,"driver");
   take(8,d.Walking() && d.leg==2 && d.pressure>.68f,"brake");
   take(9,d.Walking() && d.leg==3 && d.elapsed>.65f,"gate");
   take(10,arrived>=0 && f==arrived+12,"shelter");
   take(11,receipt>=0 && f==receipt+30,"pay");
   take(12,d.Escort() && d.leg==2 && d.broken && d.flash>.32f && d.flash<.77f,"broken");
   take(13,d.Fighting() && s.TargetActor() && s.TargetActor()->health<s.TargetActor()->MaxHealth(),"strike");
   csv<<f<<','<<mark<<','<<int(d.phase)<<','<<d.reads<<','<<d.net<<','<<d.leg<<','<<d.lane<<','<<d.pressure
      <<','<<d.Stock()<<','<<s.Health()<<','<<s.Gold()<<'\n';
   if(!stills || *mark) {
     Check(renderer.BeginFrame(),"Wagon frame");game.Render(renderer,true);
     const auto path=out/(std::string(*mark?mark:"current")+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Wagon capture");
     if(movie)movie->Write(path);
   }
   if(receipt>=0 && f>=receipt+hz*3)break;
 }
 if(movie)movie->Finish();
 Check(marked[1] && marked[3] && marked[7] && marked[8] && marked[11] &&
       (!trail || (marked[4] && marked[12])) && s.Watch().wagon.Stock()==(trail?2u:3u),"Incomplete rescue");
 Check(renderer.ValidateDebugMessages(),"Wagon renderer diagnostics");
}
void VigilReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 using namespace vigiltest;
 constexpr int hz=24,frames=hz*70;
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"vigil.mp4",hz,frames);
 std::ofstream csv(out/"vigil.csv");
 csv<<"frame,mark,phase,shots,west,east,counters,remaining,lane,locked,health,gold\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;
 game.Initialize();Check(game.RestoreSnapshot(Delivery(3)),"Vigil delivery");
 game.TakeSoundEvents();
 const auto& s=game.State();
 game.OpenPanel(ui::Panel::Dispatch);
 bool marked[14]{};
 float yaw=3.14f,pitch=.53f,zoom=8.3f;
 int dawn=-1,receipt=-1;
 for(int f=0;f<frames;++f) {
   if(f==hz*3)game.OpenPanel(ui::Panel::None);
   for(int i=0;i<5;++i) {
     rpg::Command cmd;
     if(f==hz*3 && !i)cmd=Order(O::SplitStores);
     else if(f>=hz*3)cmd=vigiltest::Step(s,3);
     game.ExecuteCommand(cmd,1.f/120);
     const auto events=game.TakeSoundEvents();
     if(movie)for(unsigned j=0;j<events.count;++j)movie->Contact(events.cues[j]);
   }
   const auto v=s.Watch().vigil;
   if(v.Report() && dawn<0)dawn=f;
   if(v.Paid() && receipt<0)receipt=f;
   const float aim=dawn>=0?.09f:v.InField()?3.14f+.24f*std::sin(f*.017f):3.14f;
   yaw+=std::clamp(std::remainder(aim-yaw,6.2831853f),-.081f,.081f);
   pitch+=std::clamp((v.InField()?.78f:.51f)-pitch,-.019f,.019f);
   zoom+=std::clamp((v.InField()?11.45f:8.f)-zoom,-.14f,.14f);
   game.SetCameraOrbit(yaw,pitch,zoom);
   const char* mark="";
   const auto take=[&](int i,bool when,const char* tag){if(!*mark && when && !marked[i]){mark=tag;marked[i]=true;}};
   take(0,f==30,"stores");take(1,v.Ready(),"gate");
   take(2,v.Incoming() && v.shots==0 && v.remaining<.34f,"flight");
   take(3,v.pulse==V::Pulse::Shield && v.flash>.6f,"oil");
   take(4,v.pulse==V::Pulse::Hit && v.flash>.35f && v.flash<.69f,"hit");
   take(5,v.armed && v.remaining<.43f,"mirror");
   take(6,v.pulse==V::Pulse::Repair && v.flash>.41f,"repair");
   take(7,v.phase==P::Second && v.remaining<3.8f,"captain");
   take(8,v.phase==P::Second && v.pulse==V::Pulse::Return && v.flash<.93f && v.flash>.69f,"counter");
   take(9,v.Report(),"dawn");take(10,receipt>0 && f==receipt+30,"pay");
   take(11,v.phase==P::Second && v.Open(),"turn");
   csv<<f<<','<<mark<<','<<int(v.phase)<<','<<v.shots<<','<<v.light[0]<<','<<v.light[1]<<','<<v.counters
      <<','<<v.remaining<<','<<v.Lane()<<','<<v.armed<<','<<s.Health()<<','<<s.Gold()<<'\n';
   if(!stills || *mark) {
     Check(renderer.BeginFrame(),"Vigil frame");game.Render(renderer,true);
     const auto path=out/(std::string(*mark?mark:"current")+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Vigil capture");
     if(movie)movie->Write(path);
   }
   if(receipt>=0 && f>=receipt+hz*3)break;
 }
 if(movie)movie->Finish();
 Check(marked[3] && marked[4] && marked[5] && marked[6] && marked[8] && marked[10] &&
       s.Watch().vigil.counters==5,"Incomplete vigil");
 Check(renderer.ValidateDebugMessages(),"Vigil renderer diagnostics");
}
void BellReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 using B=rpg::AfterBell;
 using O=rpg::WatchOrder;
 constexpr int hz=24;
 constexpr int duration[]{51,36};
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"bell.mp4",hz,(duration[0]+duration[1])*hz);
 std::ofstream csv(out/"bell.csv");
 csv<<"take,frame,pose,phase,x,z,gate,wet,braced,tow,water,lit,focus,atMill,gold,xp,run,boxes,pulling,axleX,axleZ,travel\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 int frame=0;
 for(int i=0;i<2;++i) {
   Check(game.RestoreSnapshot(belltest::EndSiege(i==0)),"Siege receipt");
   game.TakeSoundEvents();
   const auto& s=game.State();
   game.OpenPanel(ui::Panel::Dispatch);
   bool marked[28]{};
   float yaw=3.12f,pitch=.45f,zoom=8.f;
   int paid=-1,delay=0;
   for(int f=0;f<duration[i]*hz;++f,++frame) {
     const int ride=paid<0?-1:f-paid;
     if(f==hz*2 || ride==hz*3 || ride==hz*7)game.OpenPanel(ui::Panel::None);
     if(ride==hz*5)game.OpenPanel(ui::Panel::Dispatch);
     if(!i && f==duration[i]*hz-38)game.OpenPanel(ui::Panel::Dispatch);
     for(int tick=0;tick<5;++tick) {
       rpg::Command cmd;
       if(f>=hz*2) {
         if(ride==hz*3 && tick==0)cmd=belltest::Order(O::Sawmill);
         else if(!i && ride>=hz*7) {
           cmd=belltest::Drive(s,3);
           if(cmd.interact && ++delay<=35)cmd={};
           else if(!cmd.interact)delay=0;
         }
         else if(ride==hz*7 && tick==0)cmd=belltest::Order(O::MillHome);
         else if(ride>hz*7)cmd=belltest::Go(s,{0,-16.2f});
         else if(paid<0) {
           cmd=belltest::Play(s);
           if(cmd.interact && ++delay<=41)cmd={};
           else if(!cmd.interact)delay=0;
         }
       }
       game.ExecuteCommand(cmd,1.f/120);
       const auto events=game.TakeSoundEvents();
       if(movie)for(unsigned j=0;j<events.count;++j)movie->Contact(events.cues[j]);
     }
     const auto w=s.Watch();
     const auto& b=w.after;
     if(paid<0 && b.Paid()){paid=f;delay=0;}
     const auto hero=s.Player();
     const auto& cart=b.cargo;
     const float desired=cart.pulling?(hero.x<4?.47f:hero.x<17?-.45f:-.19f):cart.Done()?3.15f:
       b.atMill?(i?1.09f:-.4f):b.Paid()?3.21f:b.Hauling()?1.02f:
       b.wood?(b.Report() || b.Offer()?3.74f:b.water?3.93f:b.wet<3?3.2f:3.25f):
       b.Report()?.22f:b.lit==1?2.35f:b.lit==3?2.49f:b.aiming?3.89f:3.13f;
     yaw+=std::clamp(std::remainder(desired-yaw,6.2831853f),-.064f,.064f);
     pitch+=std::clamp((b.aiming?.78f:b.Hauling()?.48f:b.wood && !b.Paid()?.64f:cart.pulling?.61f:b.Working()?.55f:.39f)-pitch,-.019f,.019f);
     zoom+=std::clamp((cart.pulling?7.3f:b.Busy()?6.2f:b.Paid()?7.6f:b.wood?6.28f:8.4f)-zoom,-.13f,.13f);
     game.SetCameraOrbit(yaw,pitch,zoom);
     const char* pose="";
     const auto mark=[&](int k,bool when,const char* name){if(!*pose && when && !marked[k]){pose=name;marked[k]=true;}};
     mark(0,f==17,"brief");
     mark(1,b.Offer() && b.atBoss && f>=hz*2,"orders");
     mark(2,b.Working() && b.atWater && b.wood,"well");
     mark(3,b.water && hero.z<-16.f,"water");
     mark(4,b.wet==1 && b.pulse>.22f && b.pulse<.68f,"steam");
     mark(5,b.wet==3 && b.braced==0 && !b.Hauling() && b.nearWreck>=0,"wreck");
     mark(6,b.Hauling() && hero.z>-25.6f,"haul");
     mark(7,b.braced==1,"brace");
     mark(8,b.Hauling() && b.tow==1 && hero.z>-25.3f,"return");
     mark(9,b.Working() && b.atLens && !b.lit,"lens");
     mark(10,b.focus>.5f,"focus");
     mark(11,b.lit==1 && b.pulse>0,"ray");
     mark(12,b.lit==1 && b.focus>.77f,"second");
     mark(13,b.lit==2 && b.focus>.6f,"third");
     mark(14,b.Working() && b.lit==3 && b.atLens,"chest");
     mark(15,b.Report(),"done");
     mark(16,b.Report() && b.atBoss,"report");
     mark(17,ride==hz,"receipt");
     mark(18,b.atMill && ride==hz*4+10,"mill");
     mark(19,b.atMill && ride==hz*6,"coach");
     mark(20,f==duration[i]*hz-6,"end");
     mark(21,cart.pulling && hero.x<22.5f,"cart");
     mark(22,cart.pulling && cart.Count()==1 && hero.x<17,"north");
     mark(23,cart.pulling && cart.Count()==2 && hero.x<8,"south");
     mark(24,cart.pulling && cart.nearDock,"gate");
     mark(25,cart.Done(),"unload");
     csv<<i<<','<<frame<<','<<pose<<','<<int(b.phase)<<','<<hero.x<<','<<hero.z<<','<<w.defence.wall<<','<<b.wet
        <<','<<b.braced<<','<<b.tow<<','<<b.water<<','<<b.lit<<','<<b.focus<<','<<b.atMill<<','<<s.Gold()<<','<<s.Experience()
        <<','<<int(cart.phase)<<','<<cart.boxes<<','<<cart.pulling<<','<<cart.cart.x<<','<<cart.cart.z<<','<<cart.odometer<<'\n';
     if(stills && !*pose)continue;
     Check(renderer.BeginFrame(),"Rebuild frame");game.Render(renderer,true);
     const auto path=out/(!*pose?"current.png":std::to_string(i)+"-"+pose+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Rebuild capture");
     if(movie)movie->Write(path);
   }
   std::cout<<"After the bell "<<i<<" paid "<<paid<<" wall "<<s.Watch().defence.wall<<std::endl;
   Check(marked[18] && marked[19] && !s.Watch().after.atMill && s.Watch().after.Paid() &&
       (i?(marked[10] && marked[13] && marked[14]):(marked[3] && marked[6] && marked[8] && marked[22] && marked[23] && marked[25])),"Incomplete reconstruction");
 }
 if(movie)movie->Finish();
 Check(renderer.ValidateDebugMessages(),"Rebuild diagnostics");
}

void DefenceReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 using D=rpg::VillageDefence;
 using O=rpg::WatchOrder;
 constexpr int hz=24;
 // Complete the hard route, then replay the approach with supplies and the
 // forged order. Keep real simulation ticks and sound event timing on both.
 constexpr int duration[]{75,23};
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"defence.mp4",hz,(duration[0]+duration[1])*hz);
 std::ofstream csv(out/"defence.csv");
 csv<<"take,frame,pose,phase,wave,x,z,hp,gate,powder,bolt,charge,ram,escorts,gold,xp\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 int frame=0;
 for(int i=0;i<2;++i) {
   Check(game.RestoreSnapshot(defencetest::AfterRaid(false,i!=0,i?3:0)),"Scout receipt");
   game.TakeSoundEvents();
   const auto& s=game.State();
   game.OpenPanel(ui::Panel::Dispatch);
   bool marked[24]{};
   float yaw=3.31f,pitch=.4f,zoom=7.8f;
   for(int f=0;f<duration[i]*hz;++f,++frame) {
     if(f==hz*2 || f==duration[i]*hz-21)game.OpenPanel(ui::Panel::None);
     for(int tick=0;tick<5;++tick) {
       const auto cmd=f<hz*2?rpg::Command{}:defencetest::Play(s,i?O::DivertBow:O::Muster);
       game.ExecuteCommand(cmd,1.f/120);
       const auto events=game.TakeSoundEvents();
       if(movie)for(unsigned j=0;j<events.count;++j)movie->Contact(events.cues[j]);
     }
     const auto d=s.Watch().defence;
     const auto hero=s.Player();
     const auto* ram=d.Assault()?watchtest::Find(s,d.Id(0)):nullptr;
     const auto* aim=ram && ram->health>0?ram:s.TargetActor();
     const auto desired=d.Report() || d.Secured()?.24f:d.Assault() && aim?
        std::atan2(aim->position.x-hero.x,aim->position.z-hero.z):3.13f;
     const float range=ram && ram->health>0?defencetest::Range(ram->position,hero):0.f;
     const float high=d.Assault()?.72f-.45f*std::clamp((range-3.f)/7.f,0.f,1.f):.4f;
     yaw+=std::clamp(std::remainder(desired-yaw,6.2831853f),-.059f,.059f);
     pitch+=std::clamp(high-pitch,-.019f,.019f);
     zoom+=std::clamp((d.Assault()?10.8f:d.Ready()?9.8f:6.9f)-zoom,-.12f,.12f);
     game.SetCameraOrbit(yaw,pitch,zoom);
     const char* pose="";
     const auto mark=[&](int k,bool when,const char* name){if(!*pose && when && !marked[k]){pose=name;marked[k]=true;}};
     mark(0,f==17,"brief");
     mark(1,d.Ready() && hero.z<-15,"horn");
     mark(2,d.Assault(),"vanguard");
     mark(3,d.bolt>.12f && d.bolt<.29f,"chain");
     mark(4,d.burst>.61f && d.burst<.88f,"hit");
     mark(5,d.fall>.42f && d.fall<.82f,"wreck");
     mark(6,d.wave==1 && d.Ready(),"rally");
     mark(7,d.wave==1 && d.Assault(),"second");
     mark(8,d.incendiary && d.bolt>.11f && d.bolt<.32f,"shell");
     mark(9,d.incendiary && d.burst>.56f && d.burst<.85f,"powder");
     mark(10,d.wave==2 && d.Assault(),"marshal");
     mark(11,d.charge>.87f,"danger");
     mark(12,d.impact>.5f && d.impact<.86f,"impact");
     mark(13,d.wall<100 && d.Assault() && !d.liveRam,"duel");
     mark(14,d.Report(),"victory");
     mark(15,d.Secured(),"receipt");
     mark(16,f==duration[i]*hz-6,"end");
     int escort=0;
     for(const auto& a:s.Combatants())if(D::Member(a.id) && !D::Ram(a.id))escort+=int(a.health);
     csv<<i<<','<<frame<<','<<pose<<','<<int(d.phase)<<','<<d.wave+1<<','<<hero.x<<','<<hero.z<<','<<s.Health()
        <<','<<d.wall<<','<<d.stock<<','<<d.bolt<<','<<d.charge<<','<<(ram?ram->health:0)<<','<<escort<<','<<s.Gold()<<','<<s.Experience()<<'\n';
     if(stills && !*pose)continue;
     Check(renderer.BeginFrame(),"Defence frame");game.Render(renderer,true);
     const auto path=out/(!*pose?"current.png":std::to_string(i)+"-"+pose+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Defence capture");
     if(movie)movie->Write(path);
   }
   const auto d=s.Watch().defence;
   std::cout<<"Defence "<<i<<" phase "<<int(d.phase)<<" wave "<<d.wave+1<<" gate "<<d.wall<<" powder "<<d.stock<<" hp "<<s.Health()<<std::endl;
   Check(i?(marked[9] && d.diverted==2):(d.Secured() && marked[11] && marked[12]),"Incomplete defence");
 }
 if(movie)movie->Finish();
 Check(renderer.ValidateDebugMessages(),"Defence diagnostics");
}

void SealReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 using R=rpg::BrokenSeal;
 constexpr int hz=24,seconds[]={32,34,33};
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"seal.mp4",hz,(seconds[0]+seconds[1]+seconds[2])*hz);
 std::ofstream csv(out/"seal.csv");
 csv<<"take,frame,pose,phase,x,z,hp,seal,tracks,wick,west,spent,saved,clock,enemies,gold,xp\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 int frame=0;
 for(int i=0;i<3;++i) {
   Check(game.RestoreSnapshot(sealtest::Village(i?3:0)),"Wounded scout save");
   game.TakeSoundEvents();
   const auto& s=game.State();
   sealtest::Play play(!i,i==1,i!=0,i==2?2u:3u);
   float yaw=.18f,pitch=.29f,zoom=7.f;
   bool marked[24]{};
   int wait=100,press=-1,brief=-1,plan=-1;
   for(int f=0;f<seconds[i]*hz;++f,++frame) {
     for(int tick=0;tick<5;++tick) {
       const auto r=s.Watch().raid;
       if(r.Searching() && brief<0){brief=f;wait=339;}
       else if(r.nearPress && press<0){press=f;game.OpenPanel(ui::Panel::Dispatch);wait=140;}
       else if(r.Searching() && (r.Seal() || (i==2 && r.wick)) && plan<0){plan=f;wait=228;}
       if(wait==1 && !(r.nearPress || (r.Searching() && plan>0)))game.OpenPanel(ui::Panel::None);
       const auto c=wait>0?(--wait,rpg::Command{}):play.Step(s,120);
       if(c.watchOrder==rpg::WatchOrder::WestRoad || c.watchOrder==rpg::WatchOrder::EastYard)game.OpenPanel(ui::Panel::None);
       game.ExecuteCommand(c,1.f/120);
       const auto cues=game.TakeSoundEvents();
       if(movie)for(unsigned j=0;j<cues.count;++j)movie->Contact(cues.cues[j]);
     }
     const auto r=s.Watch().raid;
     const auto hero=s.Player();
     const auto* foe=r.Fighting()?s.TargetActor():nullptr;
     const bool briefing=r.Searching() && r.nearScout && !r.tracks;
     float desired=r.Waiting() || briefing || r.Paid()?.35f:r.Report()?.04f:r.nearPress?-2.16f:
                   r.Searching() && i && !r.wick?1.97f:r.Searching()?-2.f:3.08f;
     if(i==2 && r.Fighting() && r.clock>4 && r.clock<6.4f)desired=-2.6f;
     else if(foe)desired=std::atan2(foe->position.x-hero.x,foe->position.z-hero.z);
     const float look=r.Fighting()?(i?.83f:.62f):r.Report() || r.Marching()?.88f:r.Waiting() || r.Paid() || briefing?.38f:.72f;
     yaw+=std::clamp(std::remainder(desired-yaw,6.2831853f),-.082f,.082f);
     pitch+=std::clamp(look-pitch,-.017f,.017f);
     zoom+=std::clamp((r.Fighting()?10.2f:r.nearPress?5.9f:r.Paid()?6.4f:8.2f)-zoom,-.12f,.12f);
     if(r.Paid() && f>seconds[i]*hz-28)game.OpenPanel(ui::Panel::None);
     game.SetCameraOrbit(yaw,pitch,zoom);
     const char* pose="";
     const auto mark=[&](int k,bool when,const char* name){if(!*pose && when && !marked[k]){pose=name;marked[k]=true;}};
     mark(0,f==12,"village");
     mark(1,brief>0 && f==brief+21,"brief");
     mark(2,r.Searching() && r.tracks==1,"soot");
     mark(3,r.Searching() && r.tracks==3 && !r.wick,"cache");
     mark(4,press>0 && f==press+24,"press");
     mark(5,r.nearPress && !r.ring[1],"notch");
     mark(6,plan>0 && f==plan+21,"order");
     mark(7,r.Marching(),"road");
     mark(8,r.Fighting(),"battle");
     mark(9,r.Fighting() && (r.west?r.spent!=0:r.clock>.83f),"trap");
     mark(10,r.Fighting() && r.saved==1,"wick");
     mark(11,r.Fighting() && r.saved==3,"safe");
     mark(12,r.Fighting() && foe && foe->health<foe->MaxHealth()*.73f,"strike");
     mark(13,r.Report(),"victory");
     mark(14,r.Paid(),"reward");
     mark(15,f==seconds[i]*hz-6,"home");
     mark(16,!r.west && r.Fighting() && r.spent && r.pulse[0]<.75f,"blast");
     mark(17,r.west && r.Fighting() && r.pulse[0]>.3f && r.pulse[0]<.6f,"caught");
     mark(18,r.Fighting() && r.saved==2,"long");
     int life=0;
     for(const auto& a:s.Combatants())if(R::Member(a.id))life+=int(std::max(a.health,0.f));
     csv<<i<<','<<frame<<','<<pose<<','<<int(r.phase)<<','<<hero.x<<','<<hero.z<<','<<s.Health()<<','<<r.Seal()<<','<<r.tracks
        <<','<<r.wick<<','<<r.west<<','<<r.spent<<','<<r.saved<<','<<r.clock<<','<<life<<','<<s.Gold()<<','<<s.Experience()<<'\n';
     if(stills && !*pose)continue;
     Check(renderer.BeginFrame(),"Seal frame");game.Render(renderer,true);
     const auto path=out/(!*pose?"current.png":std::to_string(i)+"-"+pose+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Seal capture");
     if(movie)movie->Write(path);
   }
   const auto r=s.Watch().raid;
   std::cout<<"Raid "<<i<<" paid "<<r.Paid()<<" traps "<<r.spent<<" saved "<<r.saved<<" hp "<<s.Health()<<" gold "<<s.Gold()<<std::endl;
   Check(r.Paid() && (i==2?r.saved==2 && r.spent==1:i==1?r.saved==3:r.spent>0),"Incomplete seal branch");
 }
 if(movie)movie->Finish();
 Check(renderer.ValidateDebugMessages(),"Seal diagnostics");
}

void CrossingReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 constexpr int hz=24,seconds[]={24,32};
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"crossing.mp4",hz,(seconds[0]+seconds[1])*hz);
 std::ofstream csv(out/"crossing.csv");
 csv<<"take,frame,pose,hp,route,light,breath,seen,first,second,alarm,standing,home,gold,xp\n";
 const auto start=nighttest::Hospital();
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 int frame=0;
 for(int i=0;i<2;++i) {
   Check(game.RestoreSnapshot(start),"Infirmary save");
   game.OpenPanel(ui::Panel::Dispatch);game.TakeSoundEvents();
   const auto& s=game.State();
   float yaw=1.59f,pitch=.29f;
   bool marked[16]{};
   for(int f=0;f<seconds[i]*hz;++f,++frame) {
     const int local=f-2*hz;
     if(!local)game.OpenPanel(ui::Panel::None);
     for(int tick=0;tick<5;++tick) {
       const int u=local*5+tick;
       game.ExecuteCommand(u<0?rpg::Command{}:u==0?convoytest::Order(rpg::WatchOrder::Night):nighttest::Lead(s,i?3:0),1.f/120);
       const auto cues=game.TakeSoundEvents();
       if(movie)for(unsigned j=0;j<cues.count;++j)movie->Contact(cues.cues[j]);
     }
     const auto n=s.Watch().night;
     const auto* target=n.Fighting()?s.TargetActor():nullptr;
     const auto hero=s.Player();
     float desired=1.1f;
     if(n.Active()) {
       desired=n.Heading()+(n.u<.52f?-.51f:.53f);
       if(target)desired=std::atan2(target->position.x-hero.x,target->position.z-hero.z);
     } else if(n.Home())desired=.53f;
     yaw+=std::clamp(std::remainder(desired-yaw,6.2831853f),-.061f,.061f);
     const float look=n.Active()?(target?.47f:n.u<.12f?.27f:.62f):.29f;
     pitch+=std::clamp(look-pitch,-.018f,.018f);
     game.SetCameraOrbit(yaw,pitch,n.Active()?10.1f:6.8f);
     const char* pose="";
     const auto mark=[&](int k,bool when,const char* name){if(!*pose && when && !marked[k]){pose=name;marked[k]=true;}};
     mark(0,f==18,"brief");
     mark(1,n.u>.053f,"lamp");
     mark(2,n.u>.17f,"path");
     mark(3,n.u>.27f,"first");
     mark(4,n.u>.38f,"road");
     mark(5,n.u>.51f,"bend");
     mark(6,n.u>.68f,"second");
     mark(7,n.u>.86f,"escape");
     mark(8,n.Escaped() && n.Active(),"coach");
     mark(9,n.Active() && !n.lit && n.light<.05f,"hidden");
     mark(10,n.exposure[0]>.57f,"seen");
     mark(11,n.Fighting() && s.Attacking() && n.alarm==1,"ambush");
     mark(12,n.Fighting() && s.Attacking() && n.alarm==3,"reaver");
     mark(13,f==hz*seconds[i]-2,"home");
     csv<<i<<','<<frame<<','<<pose<<','<<s.Health()<<','<<n.u<<','<<n.lit<<','<<n.breath<<','<<n.seen<<','<<n.exposure[0]<<','<<n.exposure[1]<<','<<n.alarm<<','<<n.standing<<','<<n.Home()<<','<<s.Gold()<<','<<s.Experience()<<'\n';
     if(stills && !*pose)continue;
     Check(renderer.BeginFrame(),"Night frame");game.Render(renderer,true);
     const auto path=out/(!*pose?"current.png":std::to_string(i)+"-"+pose+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Night capture");
     if(movie)movie->Write(path);
   }
   const auto n=s.Watch().night;
   std::cout<<"Night route "<<i<<" home "<<n.Home()<<" alarms "<<n.alarm<<" hp "<<s.Health()<<" xp "<<s.Experience()<<std::endl;
   Check(n.Home() && n.alarm==unsigned(i?3:0),"Night crossing incomplete");
 }
 if(movie)movie->Finish();
 Check(renderer.ValidateDebugMessages(),"Night diagnostics");
}

// Both runs start at the captured post. The first takes a bolt, the second
// deliberately loses an axle and recovers using ordinary field care and E.
void ConvoyReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 using C=rpg::ReliefConvoy;
 using P=C::Phase;
 constexpr int hz=24,seconds[]={45,70};
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"convoy.mp4",hz,(seconds[0]+seconds[1])*hz);
 std::ofstream csv(out/"convoy.csv");
 csv<<"take,frame,pose,x,z,hp,phase,route,range,ambush,cart,losses,guards,aim,flight,work,paid,gold,xp\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 int frame=0;
 for(int i=0;i<2;++i) {
   Check(game.RestoreSnapshot(convoytest::Signal(i)),"Outpost save");
   game.OpenPanel(ui::Panel::Dispatch);game.TakeSoundEvents();
   const auto& s=game.State();
   float yaw=i?.35f:1.9f;
   bool marked[18]{};
   for(int f=0;f<seconds[i]*hz;++f,++frame) {
     const int local=f-2*hz;
     if(!local)game.OpenPanel(ui::Panel::None);
     for(int tick=0;tick<5;++tick) {
       const int u=local*5+tick;
       game.ExecuteCommand(u<0?rpg::Command{}:u==0?convoytest::Order(i?rpg::WatchOrder::Ridge:rpg::WatchOrder::Hollow):convoytest::Play(s,i+1),1.f/120);
       const auto cues=game.TakeSoundEvents();
       if(movie)for(unsigned j=0;j<cues.count;++j)movie->Contact(cues.cues[j]);
     }
     const auto cart=s.Watch().convoy;
     if(local>=0) {
       const auto p=s.Player(),q=cart.Position();
       const bool line=cart.Defending() && (cart.aim>0 || cart.bolt>0);
       const bool fight=cart.Defending() && !line && s.TargetActor();
       auto dest=fight?s.TargetActor()->position:q;
       if(line)dest=cart.At(.28f);
       const auto face=std::atan2(dest.x-p.x,dest.z-p.z);
       const float desired=(!i && line && !cart.cleared)?1.78f:cart.Paid()?1.04f:
         cart.phase==P::March?cart.Heading()-.38f:face;
       yaw+=std::clamp(std::remainder(desired-yaw,6.2831853f),-.056f,.056f);
       const float pitch=(!i && line && !cart.cleared)?.59f:cart.Defending()?.47f:cart.phase==P::March?.26f:.24f;
       game.SetCameraOrbit(yaw,pitch,cart.Defending()?9.4f:7.35f);
     }
     const char* pose="";
     auto mark=[&](int k,bool when,const char* name){if(!*pose && when && !marked[k]){pose=name;marked[k]=true;}};
     mark(0,f==8,"orders");mark(1,local==9,"departure");mark(2,cart.progress>.17f,"road");
     mark(3,cart.aim>0 && cart.aim<2.1f,"aim");mark(4,cart.bolt>.28f && cart.bolt<.44f,"bolt");
     mark(5,cart.guard>.24f || cart.jolt>.30f,"contact");mark(6,cart.damage==3 && cart.jolt<.1f,"axle");
     mark(7,cart.Defending() && !cart.cleared && s.Attacking() && !cart.aim,"fight");
     mark(8,cart.phase==P::Rally && !cart.work,"rest");mark(9,cart.work>.17f && !cart.Paid(),"repair");
     mark(10,cart.progress>.48f,"bend");mark(11,cart.Defending() && cart.cleared==1,"flank");
     mark(12,cart.cleared==1 && cart.Defending() && s.Attacking() && !cart.aim,"counter");
     mark(13,cart.phase==P::Rally && cart.cleared==2,"clear");
     mark(14,cart.progress>.90f,"station");mark(15,cart.phase==P::Arrival && cart.work>.4f,"delivery");
     mark(16,cart.Paid(),"receipt");mark(17,f==seconds[i]*hz-2,"result");
     csv<<i<<','<<frame<<','<<pose<<','<<s.Player().x<<','<<s.Player().z<<','<<s.Health()<<','<<int(cart.phase)<<','
        <<cart.progress<<','<<cart.distance<<','<<cart.cleared<<','<<cart.Integrity()<<','<<cart.losses<<','<<cart.blocks<<','
        <<cart.aim<<','<<cart.bolt<<','<<cart.work<<','<<cart.Paid()<<','<<s.Gold()<<','<<s.Experience()<<'\n';
     if(stills && !*pose)continue;
     Check(renderer.BeginFrame(),"Convoy frame");game.Render(renderer,true);
     const auto path=out/(!*pose?"current.png":std::to_string(i)+"-"+pose+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Convoy capture");
     if(movie)movie->Write(path);
   }
   const auto c=s.Watch().convoy;
   std::cout<<"Convoy "<<i<<" paid "<<c.Paid()<<" losses "<<c.losses<<" blocks "<<c.blocks<<" hp "<<s.Health()<<" xp "<<s.Experience()<<std::endl;
   Check(c.Paid() && (i?c.losses==3:c.blocks>0 && !c.losses),"Convoy run failed");
 }
 if(movie)movie->Finish();
 Check(renderer.ValidateDebugMessages(),"Convoy diagnostics");
}

// A continuous run of each outcome, starting from a legitimately earned ledger.
void NorthReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 using N=rpg::NorthRoad;
 using P=N::Phase;
 constexpr int hz=24,seconds[]={24,34,40};
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"north.mp4",hz,(seconds[0]+seconds[1]+seconds[2])*hz);
 std::ofstream csv(out/"north.csv");
 csv<<"take,frame,pose,x,z,hp,courier,captain,phase,distance,notice,listen,signal,paid,gold,xp,clock,glance,windup,strike\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 int frame=0;
 for(int i=0;i<3;++i) {
   Check(game.RestoreSnapshot(northtest::Ledger(i==2)),"Ledger snapshot");
   game.OpenPanel(ui::Panel::Dispatch);game.TakeSoundEvents();
   const auto& s=game.State();
   const int intro=i?hz:2*hz;
   float yaw=-.675f;
   bool encounter=false,seen=false,lit=false,done=false,glance=false;
   for(int f=0;f<seconds[i]*hz;++f,++frame) {
     const int local=f-intro;
     if(!local)game.OpenPanel(ui::Panel::None);
     for(int tick=0;tick<5;++tick) {
       const int u=local*5+tick;
       game.ExecuteCommand(u<0?rpg::Command{}:u==0?northtest::Order(rpg::WatchOrder::North):northtest::Play(s,i),1.f/120);
       const auto cues=game.TakeSoundEvents();
       if(movie)for(unsigned j=0;j<cues.count;++j)movie->Contact(cues.cues[j]);
     }
     const auto n=s.Watch().north;
     const auto* runner=watchtest::Find(s,N::messenger);
     const auto* captain=watchtest::Find(s,N::officer);
     const auto dest=n.Clear()?N::signal:runner && runner->health>0?runner->position:N::captain;
     if(local>=0) {
       const auto p=s.Player();
       const float desired=n.paid?-.63f:std::atan2(dest.x-p.x,dest.z-p.z);
       yaw+=std::clamp(std::remainder(desired-yaw,6.2831853f),-.039f,.039f);
       const float orbitScale=std::clamp((northtest::Range(p,N::signal)-2.f)/4.f,0.f,1.f);
       game.SetCameraOrbit(yaw,n.Fight() && !n.Clear()?.27f:.065f+orbitScale*.065f,6.6f+orbitScale*2.1f);
     }
     const char* pose=f==7?"orders":local==3?"road":local==hz*2?"lantern":
       n.looking && !glance?"turn":n.phase==P::Running && !seen?"escape":
       n.Fight() && !encounter?"engage":local==5*hz?"pass":local==7*hz?"bend":
       local==10*hz?"chase":local==13*hz?"post":local==14*hz?"listen":
       local==16*hz?"watch":local==18*hz?"flank":local==20*hz?"hall":
       local==22*hz?"turning":local==24*hz?"counter":local==26*hz?"hit":
       local==29*hz?"strike":local==31*hz?"guard":local==33*hz?"return":
       n.raising>.1f && n.raising<1 && !lit?"fire":n.paid && !done?"victory":
       f==seconds[i]*hz-2?"result":"";
     if(*pose) {
       glance|=std::string(pose)=="turn";seen|=std::string(pose)=="escape";
       encounter|=std::string(pose)=="engage";lit|=std::string(pose)=="fire";done|=std::string(pose)=="victory";
     }
     csv<<i<<','<<frame<<','<<pose<<','<<s.Player().x<<','<<s.Player().z<<','<<s.Health()<<','
        <<(runner?std::max(0.f,runner->health):0)<<','<<(captain?std::max(0.f,captain->health):0)<<','<<int(n.phase)<<','
        <<n.range<<','<<n.suspicion<<','<<n.heard<<','<<n.raising<<','<<n.paid<<','<<s.Gold()<<','<<s.Experience()<<','
        <<n.clock<<','<<n.looking<<','<<(captain?captain->windup:0)<<','<<(captain?captain->bossAttack:0)<<'\n';
     if(stills && !*pose)continue;
     Check(renderer.BeginFrame(),"Northern road frame");game.Render(renderer,true);
     const auto path=out/(!*pose?"current.png":std::to_string(i)+"-"+pose+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Northern road capture");
     if(movie)movie->Write(path);
   }
   const auto n=s.Watch().north;
   std::cout<<"North "<<i<<" outcome "<<int(n.phase)<<" paid "<<n.paid<<" gold "<<s.Gold()<<" xp "<<s.Experience()<<std::endl;
   Check(n.paid && n.phase==(i==0?P::Password:i==1?P::Intercept:P::Exposed),"Northern contract outcome");
 }
 if(movie)movie->Finish();
 Check(renderer.ValidateDebugMessages(),"North diagnostics");
}

// Use normal gameplay commands and the same drill as F6.
void GateReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 constexpr int excerpt=8*30,extra=5*30;
 int frame=0;
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"gate.mp4",30,extra+excerpt*unsigned(std::size(gatetest::roles)));
 std::ofstream csv(out/"gate.csv");
 csv<<"take,frame,pose,health,maximum,x,z,selected,wraith,reaver,lance,cleave,dealt,taken,blocked,interrupts,dodges,cover\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 for(unsigned i=0;i<std::size(gatetest::roles);++i){
   rpg::Simulation seed;
   seed.CreateCharacter(gatetest::roles[i],"Raven");
   Check(game.RestoreSnapshot(seed.Save()) && game.SwitchGateDrill(),"Gate snapshot");
   game.TakeSoundEvents();
   const auto& s=game.State();
   const auto& round=s.Gate();
   int overlap=0;
   const int frames=excerpt+(i==0?extra:0);
   for(int f=0;f<frames;++f,++frame){
     for(int n=0;n<4;++n){
       game.ExecuteCommand(gatetest::Actions(s,i,4*f+n-240,120),1.f/120);
       const auto audio=game.TakeSoundEvents();
       if(movie)for(unsigned j=0;j<audio.count;++j)movie->Contact(audio.cues[j]);
     }
     const auto& w=s.Enemies()[0];const auto& m=s.Enemies()[1];
     overlap+=w.windup>0 && m.windup>0;
     const char* pose=f==15?"intro":f==80?"cross":f==98?"response":f==107?"cleave":f==110?"lance":
         f==120?"clear":f==151?"reply":f==175?"release":f==204?"counter":f==239?"end":f==310?"pursuit":f==386?"victory":"";
     csv<<i<<','<<frame<<','<<pose<<','<<s.Health()<<','<<s.MaxHealth()<<','<<s.Player().x<<','<<s.Player().z
        <<','<<(s.TargetActor()?s.TargetActor()->id:0)<<','<<w.health<<','<<m.health<<','<<w.windup<<','<<m.windup
        <<','<<round.dealt<<','<<round.taken<<','<<round.absorbed<<','<<round.interrupts<<','<<round.dodges<<','<<round.cover<<'\n';
     if(stills && !*pose)continue;
     Check(renderer.BeginFrame(),"Gate review begin");game.Render(renderer,true);
     const auto path=out/(!*pose?"current.png":std::to_string(i)+"-"+pose+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Gate capture");
     if(movie)movie->Write(path);
   }
   std::cout<<"Gate "<<i<<" overlap "<<overlap<<" dealt "<<round.dealt<<" blocked "<<round.absorbed
            <<" interrupts "<<round.interrupts<<" cover "<<round.cover<<" health "<<s.Health()<<std::endl;
   Check(round.Active() && overlap && round.dealt>0 && s.Health()>0,"Incomplete gate sequence");
   if(!i)Check(round.phase==rpg::GateDrill::Phase::Victory,"Gate victory");
   Check(game.SwitchGateDrill(),"Return from gate");
 }
 if(movie)movie->Finish();
 Check(renderer.ValidateDebugMessages(),"Gate diagnostics");
}
// Capture the same contract as F8, through the ordinary command pipeline.
// The camera only reframes the action. No actor, damage or timer is staged.
void WatchReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 constexpr int front=27*30,west=22*30;
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"watch.mp4",30,front+west);
 std::ofstream csv(out/"watch.csv");
 csv<<"take,frame,pose,x,z,hp,lookout,blade,reserve,alarm,delay,arrival,work,cut,rung,stage,gold,xp\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 for(int i=0;i<2;++i) {
   rpg::Simulation seed;seed.CreateCharacter(rpg::ClassId::Mage,"Raven");
   Check(game.RestoreSnapshot(seed.Save()),"Contract snapshot");
   game.OpenPanel(ui::Panel::Dispatch);
   const int intro=i?30:60;
   game.TakeSoundEvents();
   const auto& s=game.State();int bells=0,arrivals=0,cuts=0;
   for(int f=0;f<(i?west:front);++f) {
     const int local=f-intro;
     if(local==0)game.OpenPanel(ui::Panel::None);
     for(int n=0;n<4;++n) {
       const int tick=local*4+n;
       const auto command=tick<0?rpg::Command{}:tick==0?watchtest::Start(i==1):watchtest::Play(s,tick-1,120,i?1:2);
       game.ExecuteCommand(command,1.f/120);
       const auto audio=game.TakeSoundEvents();
       if(movie)for(unsigned j=0;j<audio.count;++j)movie->Contact(audio.cues[j]);
       for(unsigned k=0;k<s.VisualEventCount();++k) {
         const auto kind=s.VisualEvents()[k].kind;
         bells+=kind==rpg::CombatVisualKind::WatchAlarm;
         arrivals+=kind==rpg::CombatVisualKind::WatchArrival;
         cuts+=kind==rpg::CombatVisualKind::WatchCut;
       }
     }
     const auto w=s.Watch();
     const auto ease=[local](float a,float b) {
       const auto u=std::clamp((local/30.f-a)/(b-a),0.f,1.f);return u*u*(3-2*u);
     };
     if(local>=0) {
       const float westward=i?1-ease(1.55f,3.15f):0;
       const float signal=i?0:ease(2.35f,3.75f)-ease(5.f,6.5f);
       const float overview=ease(i?13.f:19.f,i?16.f:22.f);
       game.SetCameraOrbit(.02f+westward*.61f-signal*.25f,.52f-.14f*westward-.23f*signal+.24f*overview,
                           7.9f-2.65f*westward+.6f*signal-1.45f*overview);
     }
     const auto hp=[&](unsigned id){const auto* e=watchtest::Find(s,id);return e?e->health:0;};
     const char* pose=f==9?"orders":local==5?"approach":local==32?"rope":local==58?"wall":
        local==93?"alert":local==121?"bell":local==156?"road":local==198?"reserve":
        local==236?"combat":local==304?"recovery":local==385?"push":local==445?"return":
        local==501?"east":local==560?"advance":local==657?"last":local==691?"ledger":
        f==(i?west:front)-3?"result":"";
     csv<<i<<','<<(i?front:0)+f<<','<<pose<<','<<s.Player().x<<','<<s.Player().z<<','<<s.Health()<<','
        <<hp(110)<<','<<hp(111)<<','<<hp(112)<<','<<w.alarm<<','<<w.delay<<','<<w.arrival<<','<<w.work<<','
        <<w.cut<<','<<w.rung<<','<<int(w.stage)<<','<<s.Gold()<<','<<s.Experience()<<'\n';
     if(stills && !*pose)continue;
     Check(renderer.BeginFrame(),"Contract frame");game.Render(renderer,true);
     const auto path=out/(!*pose?"current.png":std::to_string(i)+"-"+pose+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Contract capture");
     if(movie)movie->Write(path);
   }
   std::cout<<"Route "<<i<<" bell "<<bells<<" reinforcements "<<arrivals<<" cuts "<<cuts
      <<" hp "<<s.Health()<<" gold "<<s.Gold()<<" xp "<<s.Experience()<<std::endl;
   Check(s.Watch().Paid() && s.Gold()==(i?25:15) && bells==1-i && arrivals==1-i && cuts==i,"Incomplete contract");
 }
 if(movie)movie->Finish();
 Check(renderer.ValidateDebugMessages(),"Contract diagnostics");
}
void PrayerReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 using K=rpg::CombatVisualKind;
 constexpr int frames=90;
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"prayer.mp4",30,frames*unsigned(std::size(prayertest::takes)));
 std::ofstream csv(out/"prayer.csv");
 csv<<"take,frame,pose,selected,spell,queued,health,ward,prayer,healed,absorbed,progress,blessing,flight,source\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 for(unsigned i=0;i<std::size(prayertest::takes);++i) {
   const bool close=prayertest::takes[i].close;
   const auto a=prayertest::Approach(i);
   Check(game.RestoreSnapshot(prayertest::Start(i)),"Prayer review snapshot");
   game.SetCameraOrbit(a.yaw+(close?1.38f:0),close?.23f:.45f,close?4.6f:10.f);
   game.TakeSoundEvents();
   const auto& s=game.State();
   float restored=0,absorbed=0;
   int heal=-1,fold=-1,cancel=-1,first=-1,second=-1,impact=-1,follow=-1,queue=-1,release=-1,reply=-1;
   unsigned source=0;
   for(int f=0;f<frames;++f) {
     for(int n=0;n<4;++n) {
       game.ExecuteCommand(prayertest::Input(i,f*4+n,120),1.f/120);
       if(s.QueuedAttack()>=0 && queue<0)queue=f;
       const auto audio=game.TakeSoundEvents();
       if(movie)for(unsigned j=0;j<audio.count;++j)movie->Contact(audio.cues[j]);
       for(unsigned k=0;k<s.VisualEventCount();++k) {
         const auto& e=s.VisualEvents()[k];
         if(e.kind==K::PrayerWard)fold=f;
         if(e.kind==K::Mend){heal=f;restored+=e.restored;}
         if(e.kind==K::CastCancelled)cancel=f;
         if(e.kind==K::BarrierHit){
           absorbed+=e.absorbed;source=e.target;
           (first<0?first:second)=f;
         }
         if(e.kind==K::SpellCast)(release<0?release:reply)=f;
         if(e.kind==K::Hit || e.kind==K::HeavyHit)(impact<0?impact:follow)=f;
       }
     }
     std::string pose=f==cancel?"cancel":f==first?"catch":f==second?"second":f==fold?"fold":
       f==heal?"heal":f==impact?"hit":f==follow?"follow":f==queue?"queue":
       f==release?"release":f==reply?"reply":f==25?"danger":f==34?"peak":f==39?"hold":
       f==49?"turn":f==57?"answer":f==frames-1?"settle":"";
     csv<<i<<','<<i*frames+f<<','<<pose<<','<<(s.TargetActor()?s.TargetActor()->id:0)
       <<','<<s.AttackTargetId()<<','<<s.QueuedAttack()<<','<<s.Health()<<','<<s.Barrier()
       <<','<<s.PrayerWard()<<','<<restored<<','<<absorbed<<','<<s.RecoveryProgress()
       <<','<<s.DisciplineSeconds()<<','<<s.ProjectileInFlight()<<','<<source<<'\n';
     if(stills && pose.empty())continue;
     Check(renderer.BeginFrame(),"Prayer review begin");game.Render(renderer,true);
     const auto path=out/(pose.empty()?"current.png":std::to_string(i)+"-"+pose+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Prayer capture");
     if(movie)movie->Write(path);
   }
   std::cout<<"Priest "<<i<<" heal "<<heal<<" ward "<<fold<<" cancel "<<cancel<<" hit "<<impact
            <<" restored "<<restored<<" absorbed "<<absorbed<<" health "<<s.Health()<<std::endl;
 }
 if(movie)movie->Finish();
}
void ProjectileReview(Renderer& renderer,const std::filesystem::path& out,bool stills,bool scout) {
 using K=rpg::CombatVisualKind;
 const int frames=scout?90:75;
 const unsigned takes=scout?arrowtest::pursuitRun+2:unsigned(std::size(embertest::takes));
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/(scout?"arrows.mp4":"ember.mp4"),30,frames*takes);
 std::ofstream csv(out/(scout?"arrows.csv":"ember.csv"));
 csv<<"take,frame,pose,selected,spell,queued,health,flight,speed,x,z";
 if(scout)csv<<",side,root,pursuit";
 csv<<"\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 for(unsigned i=0;i<takes;++i) {
   // Repeat one quarry escape at close range for the string and catch step.
   const bool close=scout && i==arrowtest::pursuitRun;
   const bool chain=scout && i==takes-1;
   const unsigned run=close?2:chain?arrowtest::pursuitRun:i;
   const auto mark=scout?arrowtest::Approach(run):packtest::Shot{};
   const auto target=scout?mark.wolf:embertest::takes[i].target;
   const auto next=scout?mark.boar:embertest::takes[i].next;
   const auto ability=chain?5:scout?arrowtest::runs[run].shot:embertest::takes[i].ability;
   const auto yaw=scout?mark.yaw:embertest::takes[i].yaw;
   Check(game.RestoreSnapshot(scout?arrowtest::Start(run):embertest::Start(i)),"Projectile review snapshot");
   game.SetCameraOrbit(close?yaw+1.45f:yaw,close?.21f:.45f,close?4.f:10.f);game.TakeSoundEvents();
   const auto& s=game.State();
   int release=-1,cancel=-1,hit=-1,dash=-1,landing=-1,follow=-1,second=-1,blocked=-1;
   int opening=-1,doubleShot=-1,finish=-1;
   for(int f=0;f<frames;++f) {
     bool commit=false,switched=false,queued=false;
     for(int n=0;n<4;++n) {
       const auto cmd=scout?arrowtest::Input(run,f*4+n,120):embertest::Input(i,f*4+n,120);
       commit|=cmd.ability==ability;switched|=cmd.selectActor!=0 && cmd.selectActor==next;
       game.ExecuteCommand(cmd,1.f/120);
       queued|=cmd.ability==2 && s.QueuedAttack()==2;
       const auto audio=game.TakeSoundEvents();
       if(movie)for(unsigned j=0;j<audio.count;++j)movie->Contact(audio.cues[j]);
       for(unsigned k=0;k<s.VisualEventCount();++k) {
         const auto& e=s.VisualEvents()[k];
         if(chain && e.ability!=5 && (e.target==target || e.ability==12)) {
           if(e.kind==K::Hit) {
             if(e.ability==0)opening=f;
             else if(e.actor==target)doubleShot=f;
             else if(e.actor==next)finish=f;
           }
           continue;
         }
         if(e.kind==K::SpellCast && e.target==target)release=f;
         if(e.kind==K::SpellCast && e.target==next)follow=f;
         if(e.kind==K::CastCancelled && e.target==target)cancel=f;
         if(e.kind==K::DashStart)dash=f;
         if(e.kind==K::DashStop)landing=f;
         if(e.kind==K::DashImpact)blocked=f;
         if(e.kind==K::Hit || e.kind==K::HeavyHit){
           if(hit<0){Check(e.actor==target,"Projectile redirected");hit=f;}
           else {Check(scout && second<0 && e.actor==next && e.discipline,"Wrong pursuit hit");second=f;}
         }
       }
     }
     const std::string pose=!f?"entry":commit?"cast":switched?"switch":queued?"queue":
       f==opening?"opening":f==doubleShot?"twin":f==finish?"finish":
       scout && f==landing?"landing":f==follow?"follow":f==second?"pursuit":scout && f==blocked?"blocked":
       f==cancel?"cancel":f==release?"release":f==hit?"hit":
       f==dash?(scout?"step":"blink"):release>=0 && f==release+(scout?2:4)?"flight":cancel>=0 && f==cancel+4?"fizzle":
       hit>=0 && f==hit+3?"impact":scout && dash>=0 && f==dash+5?"stride":dash>=0 && f==dash+12?"arrival":
       f==frames-1?"settle":"";
     csv<<i<<','<<i*frames+f<<','<<pose<<','<<(s.TargetActor()?s.TargetActor()->id:0)
       <<','<<s.AttackTargetId()<<','<<s.QueuedAttack()<<','<<s.Health()<<','<<s.ProjectileInFlight()
       <<','<<s.GroundMovementDistance()*120<<','<<s.Player().x<<','<<s.Player().z;
     if(scout) {
       float root=0;
       for(const auto& enemy:s.Combatants())if(enemy.id==target)root=enemy.rooted;
       csv<<','<<s.DodgeSide()<<','<<root<<','<<s.DisciplineSeconds();
     }
     csv<<'\n';
     if(stills && pose.empty())continue;
     Check(renderer.BeginFrame(),"Projectile review begin");game.Render(renderer,true);
     const auto path=out/(pose.empty()?"current.png":std::to_string(i)+"-"+pose+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Projectile capture");
     if(movie)movie->Write(path);
   }
   std::cout<<(scout?"Scout ":"Mage ")<<i<<" launch "<<release<<" escape "<<dash<<" contact "<<hit<<" cancel "<<cancel<<" hp "<<s.Health()<<std::endl;
   const bool cancelled=scout?(run==4 || run==6):(i==3 || i==4);
   Check(cancelled?cancel>0 && release<0 && hit<0 && dash<0:release>0 && hit>release && cancel<0,
     "Unexpected projectile sequence");
   if(scout) {
     const bool pair=chain || (run>=1 && run<=3);
     if(chain)Check(opening>=0 && doubleShot>opening && doubleShot<release && finish>second,"Broken five-shot sequence");
     Check(pair?(landing>dash && follow>landing && second>follow):second<0,"Unexpected scout follow-up");
     Check((blocked>=0)==(run==7),"Wrong dodge collision");
   }
 }
 if(movie)movie->Finish();
}
void CounterReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 using K=rpg::CombatVisualKind;
 constexpr int frames=80;
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"counter.mp4",30,frames*unsigned(std::size(countertest::takes)));
 std::ofstream csv(out/"counter.csv");
 csv<<"take,frame,pose,selected,weapon,shield,queued,health,barrier,guard,riposte,speed\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;
 game.Initialize();
 for(unsigned i=0;i<std::size(countertest::takes);++i) {
   const auto& take=countertest::takes[i];
   const auto& shot=packtest::shots[take.scene];
   Check(game.RestoreSnapshot(countertest::Start(i)),"Counter start");
   // Set the view once. Ordinary gameplay follows the moving defender.
   game.SetCameraOrbit(shot.yaw,.45f,10.f);
   game.TakeSoundEvents();
   const auto& s=game.State();
   int cut=-1,contact=-1,reply=-1,parry=-1,raised=-1;
   for(int f=0;f<frames;++f) {
     bool switched=false,commit=false,answer=false;
     for(int j=0;j<4;++j) {
       const auto command=countertest::Input(s,i,4*f+j,120);
       switched|=command.ability==3;commit|=command.ability==1;answer|=command.ability==0;
       game.ExecuteCommand(command,1.f/120);
       const auto audio=game.TakeSoundEvents();
       if(movie)for(unsigned n=0;n<audio.count;++n)movie->Contact(audio.cues[n]);
       for(unsigned k=0;k<s.VisualEventCount();++k) {
         const auto& e=s.VisualEvents()[k];
         if(e.kind==K::Interrupt && e.actor==shot.wolf)cut=f;
         if(e.kind==K::Mend)raised=f;
         if(e.kind==K::BeastCharge && e.actor==shot.boar)contact=f;
         if(e.kind==K::DisciplineReady && e.target==shot.boar)parry=f;
         if(e.kind==K::Hit && e.primary && e.discipline && e.actor==shot.boar)reply=f;
       }
     }
     const std::string pose=!f?"entry":f==cut?"interrupt":f==contact?"charge":f==reply?"counter":
       switched?"switch":commit?"commit":answer?"answer":f==raised?"guard":
       raised>=0 && f==raised+6?"turn":f==frames-1?"settle":"";
     if(!pose.empty())csv<<i<<','<<i*frames+f<<','<<pose<<','<<(s.TargetActor()?s.TargetActor()->id:0)
       <<','<<s.AttackTargetId()<<','<<s.ShieldThreat()<<','<<s.QueuedAttack()<<','<<s.Health()<<','
       <<s.Barrier()<<','<<s.GuardWindow()<<','<<s.DisciplineSeconds()<<','<<s.GroundMovementDistance()*120<<'\n';
     if(stills && pose.empty())continue;
     Check(renderer.BeginFrame(),"Counter begin");game.Render(renderer,true);
     const auto path=out/(pose.empty()?"current.png":std::to_string(i)+"-"+pose+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Counter capture");
     if(movie)movie->Write(path);
   }
   std::cout<<"Counter "<<i<<" interrupt "<<cut<<" collision "<<contact<<" parry "<<parry
            <<" reply "<<reply<<" hp "<<s.Health()<<std::endl;
   Check(cut>0 && contact>0 && (take.parry?(parry==contact && reply>contact):(parry<0 && reply<0)),
     "Unexpected counter sequence");
 }
 if(movie)movie->Finish();
}
void PackReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 using packtest::shots;
 constexpr int frames=126;
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"pack.mp4",30,frames*unsigned(std::size(shots)));
 std::ofstream csv(out/"pack.csv");csv<<"take,frame,pose,actor,result,health,barrier,threats\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;
 game.Initialize();
 for(unsigned i=0;i<std::size(shots);++i) {
   const auto& shot=shots[i];
   Check(game.RestoreSnapshot(packtest::Start(i)),"Pack start");
   int overlap=-1,wolf=-1,boar=-1,collision=-1;
   game.TakeSoundEvents();
   for(int f=0;f<frames;++f) {
     int source=0,outcome=0;
     const auto& s=game.State();
     for(int tick=0;tick<4;++tick) {
       game.ExecuteCommand(packtest::Input(i,4*f+tick,120),1.f/120);
       const auto audio=game.TakeSoundEvents();
       if(movie)for(unsigned n=0;n<audio.count;++n)movie->Contact(audio.cues[n]);
       for(unsigned j=0;j<s.VisualEventCount();++j) {
         const auto& e=s.VisualEvents()[j];
         if(e.kind==rpg::CombatVisualKind::BeastCollision && e.actor==shot.boar) {
           Check(collision<0,"Duplicate contact");collision=f;source=int(e.actor);continue;
         }
         if(!e.actor || e.beastOutcome==rpg::BeastOutcome::None)continue;
         if(e.actor==shot.wolf && wolf<0)wolf=f;
         else if(e.actor==shot.boar && boar<0)boar=f;
         else continue;
         outcome=int(e.beastOutcome);source=int(e.actor);
       }
     }
     const auto warnings=rpg::ReadAttackWarnings<8>(s);
     int danger=0;for(unsigned j=0;j<warnings.count;++j)danger+=warnings.rows[j].threatens;
     if(danger>=2 && overlap<0)overlap=f;
     const std::string pose=!f?"entry":f==collision?"stop":f==wolf?"wolf":f==boar?"boar":f==overlap?"pair":
       collision>=0 && f==collision+7?"recoil":f==29?"warning":f==78?"retreat":f==frames-1?"settle":"";
     if(!pose.empty())csv<<i<<','<<i*frames+f<<','<<pose<<','<<source<<','<<outcome<<','<<s.Health()<<','<<s.Barrier()<<','<<danger<<'\n';
     if(stills && pose.empty())continue;
     const float u=f/float(frames-1);
     // The side view keeps the snout and the cache visible at contact.
     if(!shot.wolf)game.SetCameraOrbit(shot.yaw+.84f+.18f*u,.60f-.09f*u,5.55f-.75f*u);
     else {
       const float orbit=shot.yaw+(i==2?-.38f:.27f)*(u-.45f);
       game.SetCameraOrbit(orbit,(shot.hud?.74f:.60f)-.12f*u,(shot.hud?7.45f:6.5f)-1.4f*u);
     }
     Check(renderer.BeginFrame(),"Pack begin");game.Render(renderer,shot.hud);
     const auto path=out/(pose.empty()?"current.png":std::to_string(i)+"-"+pose+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Pack capture");
     if(movie)movie->Write(path);
   }
   std::cout<<"Pack "<<i<<" overlap "<<overlap<<" wolf "<<wolf<<" boar "<<boar<<" hp "<<game.State().Health()<<std::endl;
   Check(shot.wolf?(overlap>0 && wolf>overlap && boar>overlap):(collision>0 && boar>collision),
         "Expected pack or cover encounter did not occur");
 }
 if(movie)movie->Finish();
 csv.flush();Check(csv.good()&&renderer.ValidateDebugMessages(),"Pack diagnostics");
}
void BeastReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 auto world=std::make_unique<WorldView>();
 constexpr unsigned count=unsigned(std::size(fieldtest::hunts));
 constexpr int frames=96;
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"hunt.mp4",30,frames*count);
 std::ofstream csv(out/"hunt.csv");csv<<"take,frame,pose,health,barrier,outcome\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 for(unsigned i=0;i<count;++i) {
   fieldtest::StartHunt(game,i);
   auto snapshot=std::make_unique<presentation::RenderFrame>();
   auto layout=std::make_unique<ui::HudLayout>();
   const auto& e=game.State().Beasts().front();
   int plant=-1,release=-1,load=-1;
   auto result=rpg::BeastOutcome::None;
   for(int f=0;f<frames;++f) {
     for(int tick=0;tick<4;++tick) {
       game.ExecuteCommand(fieldtest::HuntInput(game,i,!f&&!tick),1.f/120);
       const auto audio=game.TakeSoundEvents();
       if(movie)for(unsigned n=0;n<audio.count;++n)movie->Contact(audio.cues[n]);
       if(e.windup>0 && plant<0)plant=f;
       if(e.windup>0 && e.windup<=(fieldtest::hunts[i].wolf?.235f:.40f) && load<0)load=f;
       for(unsigned n=0;n<game.State().VisualEventCount();++n) {
         const auto& event=game.State().VisualEvents()[n];
         if(event.actor==e.id && event.beastOutcome!=rpg::BeastOutcome::None && release<0) {
           result=event.beastOutcome;release=f;
         }
       }
     }
     const std::string pose=!f?"entry":f==plant?"plant":f==load?"load":f==release?"impact":
       release>=0 && f==release+7?"catch":f==frames-1?"settle":"";
     if(!pose.empty())csv<<i<<','<<i*frames+f<<','<<pose<<','<<game.State().Health()<<','
       <<game.State().Barrier()<<','<<unsigned(result)<<'\n';
     if(stills && pose.empty())continue;
     const float u=float(f)/(frames-1);
     // Keep both subjects in frame after a dodge without changing player
     // facing, ordinary chase camera, collision, HUD, or simulation clocks.
     const auto player=game.State().Player();
     const float side=i==3?-1.f:i==4 || i%2?1.f:-1.f;
     const float angle=(i>=4?0:DirectX::XM_PIDIV2)+side*(1.02f+.59f*u);
     const float separation=std::hypot(e.position.x-player.x,e.position.z-player.z);
     const float distance=(i==4?3.26f:2.73f)+.54f*separation+.33f*(1-u);
     const float x=player.x*.54f+e.position.x*.46f,z=player.z*.54f+e.position.z*.46f;
     const float ground=.54f*rpg::WorldMap::Height(player)+.46f*rpg::WorldMap::Height(e.position);
     const float eyeX=x-std::sin(angle)*distance,eyeZ=z-std::cos(angle)*distance;
     const float eyeY=std::max(rpg::WorldMap::Height({eyeX,eyeZ})+.55f,
       ground+(fieldtest::hunts[i].defense==fieldtest::Defense::Dodge?2.95f:1.78f)-.57f*u);
     const presentation::RenderFrame::Camera lens{{eyeX,eyeY,eyeZ},{x,ground+.91f,z},angle};
     Check(renderer.BeginFrame() && game.CaptureRenderFrame(*snapshot,false) &&
           snapshot->Draw(renderer,*world,*layout,&lens),"Hunt frame");
     const auto path=out/(pose.empty()?"current.png":std::to_string(i)+"-"+pose+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Hunt capture");
     if(movie)movie->Write(path);
   }
   std::cout<<"Hunt "<<i<<" plant "<<plant<<" load "<<load<<" impact "<<release
     <<" outcome "<<unsigned(result)<<" hp "<<game.State().Health()<<std::endl;
   Check(plant>0 && load>plant && release>load && release+7<frames,"Incomplete hunt");
 }
 if(movie)movie->Finish();
 csv.flush();Check(csv.good() && renderer.ValidateDebugMessages(),"Hunt diagnostics");
}
void FrontierReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 constexpr unsigned count=unsigned(std::size(fieldtest::encounters));
 constexpr int frames=100;
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"frontier.mp4",30,frames*count);
 std::ofstream csv(out/"contacts.csv");
 csv<<"take,frame,warning,release,hp\n";
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 for(unsigned i=0;i<count;++i) {
   fieldtest::ApproachPlayer(game,i);
   int start=-1,impact=-1;
   const auto& enemy=game.State().Enemies().front();
   const float health=game.State().Health();
   for(int frame=0;frame<frames;++frame) {
     for(int tick=0;tick<4;++tick) {
       rpg::Command c;c.facingYaw=DirectX::XM_PIDIV2;c.steerFacing=true;
       if(!frame && !tick)c.selectActor=100;
       game.ExecuteCommand(c,1.f/120);
       const auto cues=game.TakeSoundEvents();
       if(movie)for(unsigned j=0;j<cues.count;++j)movie->Contact(cues.cues[j]);
       if(enemy.windup>0 && start<0)start=frame;
       using K=rpg::CombatVisualKind;
       for(unsigned j=0;j<game.State().VisualEventCount();++j) {
         const auto& e=game.State().VisualEvents()[j];
         if(e.actor==100 && (e.kind==K::EnemySwing || e.kind==K::EnemyLance) && impact<0)impact=frame;
       }
     }
     const std::string marker=frame==impact?"impact":impact>=0 && frame==impact+8?"follow":
       frame==start?"plant":!frame?"entry":enemy.windup>0 && enemy.windup<.30f && enemy.windup>=.30f-1.f/30?"wind":
       frame==frames-1?"settle":"";
     if(!marker.empty())csv<<i<<','<<i*frames+frame<<','<<start<<','<<impact<<','<<game.State().Health()<<'\n';
     if(stills && marker.empty())continue;
     const float u=float(frame)/(frames-1);
     const float angle=(i==1 || i==5 || i==6?-1.f:1.f)*(.71f+.38f*u);
     const float distance=(i>=3?4.65f:4.15f)-.65f*u;
     game.SetCameraOrbit(DirectX::XM_PIDIV2+angle,.29f-.095f*u,distance);
     Check(renderer.BeginFrame(),"Frontier frame");game.Render(renderer,false);
     const auto path=out/(marker.empty()?"current.png":std::to_string(i)+"-"+marker+".png");
     Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Frontier capture");
     if(movie)movie->Write(path);
   }
   std::cout<<"Frontier "<<i<<" plant "<<start<<" release "<<impact<<" damage "<<health-game.State().Health()<<std::endl;
   Check(start>=0 && impact>start && game.State().Health()<health,"Unconnected frontier take");
 }
 if(movie)movie->Finish();
 csv.flush();Check(csv.good() && renderer.ValidateDebugMessages(),"Frontier review diagnostics");
}
// The duel uses the tested simulation inputs and event bus. Only the
// portrait takes below are staged, using the editor's weapon binding.
void ClashReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 constexpr int fightFrames=72,faceFrames=76;
 constexpr rpg::ClassId ids[]={rpg::ClassId::Warrior,rpg::ClassId::Scout,rpg::ClassId::Mage,rpg::ClassId::Priest};
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"clash.mp4",30,2*fightFrames+int(std::size(ids))*faceFrames);
 const auto capture=[&](std::string name) {
   const auto path=out/((name.empty()?"current":name)+".png");
   Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Clash frame capture");
   if(movie)movie->Write(path);
 };
 auto owner=std::make_unique<Game>();auto& game=*owner;game.Initialize();
 for(int k=0;k<2;++k) {
   fieldtest::Challenge(game,k!=0);game.TakeSoundEvents();
   int blocks=0,returns=0;
   for(int f=0;f<fightFrames;++f) {
     std::string key;
     for(int n=0;n<4;++n) {
       game.ExecuteCommand(fieldtest::DuelInput(f*4+n,120,fieldtest::Exchange::Frontal,k?12:0),1.f/120);
       const auto cues=game.TakeSoundEvents();
       if(movie)for(unsigned j=0;j<cues.count;++j)movie->Contact(cues.cues[j]);
       for(std::size_t j=0;j<game.State().VisualEventCount();++j) {
         const auto& e=game.State().VisualEvents()[j];
         using K=rpg::CombatVisualKind;
         if(e.kind==K::DisciplineReady && e.target==100){++blocks;key="block";}
         if(e.kind==K::Hit && e.discipline && e.actor==100 && e.primary){++returns;key="return";}
       }
     }
     if(!key.empty())std::cout<<"Duel "<<k<<" "<<key<<" at "<<f<<std::endl;
     else if(f==12)key="raise";
     else if(f==22)key="rebound";
     else if(f==41)key="recoil";
     else if(f==62)key="finish";
     if(stills && key.empty())continue;
     const float u=float(f)/(fightFrames-1);
     game.SetCameraOrbit(DirectX::XM_PIDIV2+(k?-.96f:.95f)+.21f*(u-.5f),.28f,3.24f+.24f*u);
     Check(renderer.BeginFrame(),"Duel frame");game.Render(renderer,false);
     capture(key.empty()?key:std::to_string(k)+"-"+key);
   }
   Check(blocks==1 && returns==1,"Duel missing contact");
 }
 auto map=std::make_unique<rpg::WorldMap>();
 auto world=std::make_unique<WorldView>();
 Check(renderer.SetTerrainSurface(BuildTerrainSurface(*map),terrainSurfaceSize),"Portrait terrain");
 const auto p=rpg::WorldMap::spawn;
 const float base=rpg::WorldMap::Height(p);
 for(int k=0;k<int(std::size(ids));++k) {
   const auto id=ids[k];
   CharacterOutfit outfit;outfit.classId=id;
   outfit.armor=outfit.shoulders=outfit.gloves=true;
   outfit.shield=k==0;
   outfit.model=k%2?visual::BodyModel::Female:visual::BodyModel::Male;
   outfit.appearance.sex=k%2?rpg::Sex::Female:rpg::Sex::Male;
   outfit.appearance=rpg::portrait::Preset(outfit.appearance.sex,(k+3)%4).Apply(outfit.appearance);
   const auto& color=rpg::DescribeClass(id).color;
   const float height=visual::ModelScale(outfit.model);
   const ui::PreviewWeapon rig(id);
   animation::AuthoredWeaponController weapon;
   const auto& idle=hero::Get(rig.style,hero::Action::Idle);
   const int blink=int(std::max_element(idle.keys.begin(),idle.keys.end(),
     [](const auto& a,const auto& b){return a.expression.x<b.expression.x;})-idle.keys.begin());
   for(int i=0;i<faceFrames;++i) {
     const float t=i/30.f,u=float(i)/(faceFrames-1);
     auto pose=animation::Idle(t);
     rig.Apply(pose,weapon,t,true);
     pose.authoredBlend=1;
     pose.authoredClock=i/idle.Frames()*motion::tau/1.8f;
     // Isolate the authored lids from the secondary random blink.
     pose.face.blink=0;
     const bool sample=i==12 || i==blink || i==69;
     const auto prepared=PrepareCharacter(0,0,outfit,pose);
     if(i==blink)Check(prepared.pose.expression.blink>.99f,"Portrait missed the authored blink");
     if(stills && !sample)continue;
     Check(renderer.BeginFrame(),"Portrait frame");
     renderer.SetAtmosphereTime(1+k*2.5f+t);
     renderer.SetCamera({p.x+height*(.24f-.42f*u),base+1.72f*height,p.z+.76f*height},
                        {p.x,base+1.595f*height,p.z});
     renderer.SetShadowFocus({p.x,base+1,p.z});
     world->Draw(renderer,*map,1+k*2.5f+t,false,{},{},p);
     DrawPreparedCharacter(renderer,p,base,0,{color[0],color[1],color[2],1},outfit,prepared,1);
     capture(sample?"face-"+std::to_string(k)+"-"+std::to_string(i):"");
   }
 }
 if(movie)movie->Finish();
 Check(renderer.ValidateDebugMessages(),"Clash diagnostics");
}
// Play the actual editor controller outdoors. Only the camera and input
// sequence are scripted. One retained pose drives the body and equipment.
void HeroReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 using Id=rpg::ClassId;using M=ui::StageMotion::Mode;
 struct Take {Id id;M mode;bool female;float yaw,orbit;};
 constexpr Take shots[]={
   {Id::Warrior,M::Attack,false,-.66f,.28f},{Id::Warrior,M::Ward,true,.53f,-.06f},
   {Id::Scout,M::Dodge,false,.16f,.05f},{Id::Scout,M::Attack,true,-1.05f,.28f},
   {Id::Mage,M::Quick,false,.85f,-.18f},{Id::Mage,M::Attack,true,-.80f,.27f},
   {Id::Priest,M::Stagger,true,-.33f,.35f},{Id::Priest,M::Attack,false,1.01f,-.19f}
 };
 auto map=std::make_unique<rpg::WorldMap>();
 auto world=std::make_unique<WorldView>();
 Check(renderer.SetTerrainSurface(BuildTerrainSurface(*map),terrainSurfaceSize),"Hero terrain");
 constexpr int frames=72;
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"heroes.mp4",30,frames*unsigned(std::size(shots)));
 const auto p=rpg::WorldMap::spawn;
 for(unsigned k=0;k<std::size(shots);++k) {
   const auto shot=shots[k];
   CharacterOutfit outfit;outfit.classId=shot.id;
   outfit.armor=outfit.shoulders=outfit.gloves=true;
   outfit.shield=shot.id==Id::Warrior;
   outfit.model=shot.female?visual::BodyModel::Female:visual::BodyModel::Male;
   outfit.appearance.sex=shot.female?rpg::Sex::Female:rpg::Sex::Male;
   outfit.appearance.hairstyle=int(k%4);
   outfit.appearance.hair=int(k%3);
   const auto& color=rpg::DescribeClass(shot.id).color;
   ui::StageMotion motion;motion.Start(shot.mode,shot.id,true,outfit.model);
   const int moment=int(std::round(motion.Snapshot().moment*287/4));
   for(int i=0;i<frames;++i) {
     if(i)motion.Update(1.f/30,shot.id,true);
     const auto view=motion.Snapshot();
     if(movie) {
       const bool heavy=shot.mode==M::Attack;
       if(i==6 && (heavy || shot.mode==M::Quick))movie->Contact(shot.id==Id::Warrior?sound::Cue::WarriorEffort:sound::PreparationCue(shot.id,int(heavy)));
       if(i==moment)movie->Contact(shot.mode==M::Dodge?sound::Cue::ScoutEvasion:
         shot.mode==M::Ward?sound::Cue::ShieldBlock:shot.mode==M::Stagger?sound::Cue::Hurt:
         shot.id==Id::Warrior?sound::Cue::Heavy:sound::ReleaseCue(shot.id,int(heavy),heavy));
     }
     const bool sample=i==moment||i==moment-3||i==moment+8||i==58;
     if(stills && !sample)continue;
     const float u=float(i)/(frames-1),angle=shot.orbit+(k%2?1:-1)*(u-.5f)*.39f;
     const float distance=3.17f-.40f*u,base=rpg::WorldMap::Height(p);
     const rpg::Vec2 at{p.x+std::cos(shot.yaw)*view.side,p.z-std::sin(shot.yaw)*view.side};
     Check(renderer.BeginFrame(),"Hero frame");
     renderer.SetAtmosphereTime(1+k*2.4f+i/30.f);
     renderer.SetCamera({p.x+distance*std::sin(angle),base+1.11f+.18f*u,p.z+distance*std::cos(angle)},
                        {p.x+.33f*(at.x-p.x),base+.98f,p.z+.33f*(at.z-p.z)});
     renderer.SetShadowFocus({p.x,base+1,p.z});
     world->Draw(renderer,*map,1+k*2.4f+i/30.f,false,{},{},at);
     DrawCharacter(renderer,at,base+view.height,shot.yaw,{color[0],color[1],color[2],1},0,0,outfit,motion.Pose(),1);
     const auto path=out/(sample?std::to_string(k)+"-"+std::to_string(i-moment)+".png":"frame.png");
     Check(renderer.Capture(path.wstring())&&renderer.EndFrame(false),"Hero capture");
     if(movie)movie->Write(path);
   }
   std::cout<<"Hero take "<<k<<std::endl;
 }
 if(movie)movie->Finish();
 Check(renderer.ValidateDebugMessages(),"Hero review diagnostics");
}
// Walk west from the village across the trading platform. These cameras
// are only used in the offline review. Keep the route identical for comparisons.
void LandingReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 using namespace DirectX;
 auto map=std::make_unique<rpg::WorldMap>();
 auto world=std::make_unique<WorldView>();
 Check(renderer.SetTerrainSurface(BuildTerrainSurface(*map),terrainSurfaceSize),"Landing terrain upload");
 constexpr int frames=90;
 std::unique_ptr<Movie> movie;
 if(!stills)movie=std::make_unique<Movie>(out/"landing.mp4",30,4*frames);
 for(int take=0;take<4;++take) {
  CharacterOutfit outfit;outfit.classId=rpg::ClassId::Warrior;outfit.armor=outfit.shoulders=outfit.gloves=true;
  const ui::PreviewWeapon rig(outfit.classId);
  animation::State state;animation::FootPlacement feet;
  const float yaw=take==3?XM_PIDIV2:-XM_PIDIV2;
  const float speed=take==0?0.f:take==1?1.7f:take==2?1.05f:2.2f;
  rpg::Vec2 p{take==0?-8.55f:take==1?-7.1f:take==2?-8.65f:-14.7f,take==3?-.92f:-1.34f};
  // For the last pass use a real jump through the playable simulation.
  // Position the offline hero once, then drive the root only through input.
  std::unique_ptr<rpg::Simulation> jump;
  bool launched=false,landed=false;
  if(take==3) {
   jump=std::make_unique<rpg::Simulation>();
   auto save=jump->Save();
   const auto at=save.find('\n',save.find("PROFILE "))+1;
   save.replace(at,save.find(' ',save.find(' ',at)+1)-at,std::to_string(p.x)+" "+std::to_string(p.z));
   Check(jump->Load(save),"Jump approach");
  } else p.x-=std::sin(yaw)*.5f*speed;
  feet.Reset(p,yaw);
  constexpr float dt=1.f/120;
  for(int tick=-60;tick<frames*4;++tick) {
   const float t=tick*dt;
   float distance=speed*dt,travel=distance,height=0,vertical=0,impact=0,remainder=0;
   bool grounded=true,launch=false;
   if(jump) {
    rpg::Command input;
    if(tick>=0 && t<2.66f)input.movement={speed/4,0};
    input.jump=tick==64;
    const bool ready=jump->Grounded();
    jump->Update(dt,input);
    p=jump->Player();height=jump->Height();vertical=jump->VerticalSpeed();
    impact=jump->LandingSpeed();remainder=jump->LandingElapsed();
    distance=jump->MovementDistance();travel=jump->GroundMovementDistance();
    grounded=jump->Grounded();launch=ready && !grounded;
    if(launch)launched=!rpg::platform::Contains(p.x,p.z);
    if(impact>0)landed=launched && rpg::platform::Contains(p.x,p.z);
   } else p.x+=std::sin(yaw)*distance;
   state.Update(dt,height,vertical,distance,true,0,impact,remainder);
   state.locomotion.Update(dt,travel,distance>.000001f?1.f:0.f,0,0,grounded,vertical,height,true,remainder);
   state.SettleWeapon(dt,true);rig.Advance(state.authoredWeapon,dt,-1,false,true,1,1);
   rig.Apply(state.pose,state.authoredWeapon,t+.5f,true);
   animation::ApplyAuthoredLocomotion(state,dt,state.pose.authoredEquipment);
   const auto plant=feet.Update(dt,p,yaw,grounded,true,state.pose);
   if(tick<0)continue;
   if(movie) {
    if(impact>0)movie->Contact(sound::GroundCue(*map,p,true));
    else if(launch)movie->Contact(sound::Cue::Jump);
    else if(plant)movie->Contact(sound::GroundCue(*map,*plant));
   }
   if(tick%4)continue;
   const int frame=tick/4;
   const bool sample=frame==0||frame==23||frame==43||frame==70;
   if(stills && !sample)continue;
   XMFLOAT3 eye{},at{};
   if(take==0){eye={-3.6f-.3f*t,3.8f-.42f*t,-4.18f-.18f*t};at={-11.2f,1.63f-.06f*t,-.4f};}
   if(take==1){eye={p.x+1.85f,2.35f,p.z-3.05f};at={p.x-.85f,1,p.z};}
   if(take==2){eye={p.x-.10f,.61f,p.z-1.65f};at={p.x,.47f,p.z};}
   if(take==3){eye={p.x+2.35f,2.65f,p.z+2.35f};at={p.x+.05f,1.14f+.61f*height,p.z};}
   Check(renderer.BeginFrame(),"Landing review frame");
   renderer.SetAtmosphereTime(t+1);
   renderer.SetCamera(eye,at);renderer.SetShadowFocus({p.x,.8f,p.z});
   world->Draw(renderer,*map,t+1,false,{},{},p);
   DrawCharacter(renderer,p,map->Height(p)+height,yaw,{.25f,.32f,.44f,1},0,0,outfit,state.pose,1);
   const auto path=out/(sample?std::to_string(take)+"-"+std::to_string(frame)+".png":"frame.png");
   Check(renderer.Capture(path.wstring())&&renderer.EndFrame(false),"Landing review capture");
   if(movie)movie->Write(path);
  }
  if(jump)Check(landed,"Jump did not land on the boards");
  std::cout<<"Landing take "<<take<<std::endl;
 }
 if(movie)movie->Finish();
 Check(renderer.ValidateDebugMessages(),"Landing review diagnostics");
}
// Controlled paths on the actual highland surface. Reuse the gait clock,
// imported clips, contact solver, skinning and scene shadows from gameplay.
// The root path and camera are scripted. There are no profile or input writes.
void FootworkReview(Renderer& renderer,const std::filesystem::path& out,bool stills) {
 using Id=rpg::ClassId;using Model=visual::BodyModel;
 struct Take {Id id;Model model;rpg::Vec2 start;float yaw,speed;DirectX::XMFLOAT3 camera;float aim;};
 const Take takes[]={
   {Id::Warrior,Model::Male,{-36.2f,36},-DirectX::XM_PIDIV2,1.4f,{-.23f,.64f,-1.42f},.33f},
   {Id::Scout,Model::Female,{-41,36.5f},1.79f,1.65f,{.76f,1.23f,-2.55f},.86f},
   {Id::Mage,Model::Female,{-39.8f,34.5f},0,3.55f,{-1.86f,1.35f,-1.95f},.81f},
   {Id::Priest,Model::Male,{-41,37},-1.15f,0,{-2.65f,1.84f,-2.45f},1.29f}
 };
 auto map=std::make_unique<rpg::WorldMap>();
 auto world=std::make_unique<WorldView>();
 std::unique_ptr<Movie> movie;
 constexpr int takeFrames=90;
 if(!stills)movie=std::make_unique<Movie>(out/"footwork.mp4",30,takeFrames*unsigned(std::size(takes)));
 for(unsigned k=0;k<std::size(takes);++k) {
  const auto& take=takes[k];
  CharacterOutfit outfit;
  outfit.model=take.model;outfit.classId=take.id;outfit.shoulders=outfit.gloves=true;
  outfit.appearance.sex=take.model==Model::Female?rpg::Sex::Female:rpg::Sex::Male;
  outfit.cloak=k==1;outfit.armor=true;
  const auto& color=rpg::DescribeClass(take.id).color;
  const ui::PreviewWeapon rig(take.id);
  animation::State state;animation::FootPlacement feet;
  auto p=take.start;feet.Reset(p,take.yaw,outfit.model);
  constexpr float dt=1.f/120;
  float lastHeight=0;
  // Walking shots run at half speed to expose the rocker. Keep the jump
  // at real time so the viewer can see the compression and settling.
  const int interval=k<2?2:4;
  for(int tick=-54;tick<takeFrames*interval;++tick) {
   const float t=tick*dt;
   const float speed=take.speed*(1-animation::SmoothStep((t-(k==2?2.05f:1.15f))/.28f));
   p.x+=std::sin(take.yaw)*dt*speed;p.z+=std::cos(take.yaw)*dt*speed;
   float elevation=0,vertical=0;
   if(k==3 && t>.64f) {
     const float a=t-.64f;
     elevation=std::max(0.f,a*(motion::jumpSpeed-.5f*motion::gravity*a));
     if(elevation>0)vertical=motion::jumpSpeed-motion::gravity*a;
   }
   const float impact=lastHeight>0 && elevation==0?motion::jumpSpeed:0;
   const bool launch=elevation>0 && lastHeight==0;
   lastHeight=elevation;
   state.Update(dt,elevation,vertical,speed*dt,true,0,impact);
   state.locomotion.Update(dt,speed*dt,speed>0?1.f:0.f,0,0,elevation==0,vertical,elevation,true);
   state.SettleWeapon(dt,true);rig.Advance(state.authoredWeapon,dt,-1,false,true,1,1);
   rig.Apply(state.pose,state.authoredWeapon,t+.5f,true);
   animation::ApplyAuthoredLocomotion(state,dt,state.pose.authoredEquipment);
   if(k==3 && t<.64f)state.pose.landing=.5f*animation::SmoothStep((t-.32f)/.16f)*(1-animation::SmoothStep((t-.48f)/.16f));
   const auto plant=feet.Update(dt,p,take.yaw,elevation==0,true,state.pose,take.model);
   if(movie && tick>=0) {
    if(impact>0)movie->Contact(sound::GroundCue(*map,p,true));
    else if(launch)movie->Contact(sound::Cue::Jump);
    else if(plant && speed>0)movie->Contact(sound::GroundCue(*map,*plant));
   }
   if(tick<0 || tick%interval)continue;
   const int frame=tick/interval;
   const bool sample=frame==7 || frame==24 || frame==39 || frame==65;
   if(stills && !sample)continue;
   const float floor=map->Height(p);
   Check(renderer.BeginFrame(),"Footwork frame");
   const auto camera=take.camera;
   const float follow=elevation*.56f;
   renderer.SetCamera({p.x+camera.x,floor+camera.y+follow,p.z+camera.z},{p.x,floor+take.aim+follow,p.z});
   renderer.SetShadowFocus({p.x,floor+.8f,p.z});
   world->Draw(renderer,*map,t+1,false,{},{},p);
   DrawCharacter(renderer,p,floor+elevation,take.yaw,{color[0],color[1],color[2],1},0,0,outfit,state.pose,1);
   const auto path=out/(sample?std::to_string(k)+"-"+std::to_string(frame)+".png":"footwork-frame.png");
   Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Footwork capture");
   if(movie)movie->Write(path);
  }
  std::cout<<"Footwork take "<<k<<std::endl;
 }
 if(movie)movie->Finish();
 Check(renderer.ValidateDebugMessages(),"Footwork debug diagnostics");
}
// Drive the same input, immutable selection frames and portrait pass as the
// player. Only the offline writer sees a reduced sampling rate.
void PortraitReview(Renderer& renderer,const std::filesystem::path& out,bool fitCheck,bool combo,bool stills) {
 using C=ui::CharacterSelection::Control;
 std::unique_ptr<Movie> writer;
 if(!fitCheck && !combo)writer=std::make_unique<Movie>(out/"portrait-motion.mp4",30);
 auto world=fitCheck?std::make_unique<WorldView>():nullptr;
 auto map=fitCheck?std::make_unique<rpg::WorldMap>():nullptr;
 struct Take { C school,body,look,light,mode; int turns; bool helm,torso; };
 const Take takes[]={
   {C::Class0,C::Male,C::Preset0,C::LightHall,C::StudyExpression,0,false,false},
   {C::Class5,C::Female,C::Preset1,C::LightSky,C::StudyRun,3,false,false},
   {C::Class2,C::Male,C::Preset1,C::LightHall,C::StudyDodge,1,true,false},
   {C::Class3,C::Female,C::Preset4,C::LightSky,C::StudyJump,2,false,false},
   {C::Class5,C::Female,C::Preset2,C::LightSky,C::StudyAttack,3,true,true},
   {C::Class0,C::Male,C::Preset3,C::LightFire,C::StudyAttack,1,false,false}
 };
 const Take chain[]={
   {C::Class0,C::Male,C::Preset0,C::LightSky,C::StudyChain,1,false,false},
   {C::Class2,C::Female,C::Preset1,C::LightHall,C::StudyChain,2,false,false},
   {C::Class5,C::Female,C::Preset2,C::LightHall,C::StudyChain,2,false,false},
   {C::Class3,C::Male,C::Preset3,C::LightFire,C::StudyChain,2,false,false}
 };
 if(combo && !stills) {
   unsigned total=0;
   for(const auto& shot:chain) {
     ui::ComboTimeline seq;
     seq.Start(rpg::ClassId(int(shot.school)-int(C::Class0)));
     total+=(seq.length+3)/4;
   }
   writer=std::make_unique<Movie>(out/"combos.mp4",30,total);
 }
 const Take wardrobe[]={
   {C::Class5,C::Female,C::Preset1,C::LightSky,C::StudyRun,3,false,false},
   {C::Class5,C::Male,C::Preset0,C::LightHall,C::StudyJump,1,true,false},
   {C::Class3,C::Male,C::Preset0,C::LightHall,C::StudyRun,1,false,false},
   {C::Class3,C::Female,C::Preset4,C::LightSky,C::StudyJump,2,false,false},
   {C::Class0,C::Male,C::Preset0,C::LightHall,C::StudyExpression,0,false,false},
   {C::Class0,C::Female,C::Preset2,C::LightSky,C::StudyAttack,1,false,true},
   {C::Class2,C::Male,C::Preset3,C::LightSky,C::StudyDodge,1,false,false},
   {C::Class2,C::Female,C::Preset1,C::LightHall,C::StudyAttack,1,true,true}
 };
 const auto still=out/"portrait-frame.png";
 for(unsigned scene=0;scene<(combo?std::size(chain):fitCheck?std::size(wardrobe):std::size(takes));++scene) {
   const auto take=combo?chain[scene]:fitCheck?wardrobe[scene]:takes[scene];
   auto game=std::make_unique<Game>();game->Initialize();
   game->ChooseCharacter(out/"preview-only"/"draft.save");
   Input input;Input::Frame frame;
   frame.focused=true;frame.width=width;frame.height=height;
   const auto tick=[&](){input.Update(frame);game->Update(1./fps,input,0);};
   const auto click=[&](C control,float fraction=.5f) {
     const auto rect=ui::CharacterSelection::Bounds(control);
     Check(game->Selection().Enabled(control),"Missing editor control");
     frame.client={LONG(rect.x+rect.w*fraction),LONG(rect.y+rect.h*.5f)};
     frame.down[VK_LBUTTON]=true;tick();frame.down[VK_LBUTTON]=false;tick();
   };
   tick();click(C::Create);click(take.school);click(C::Next);click(take.body);
   click(take.look);click(take.light);click(C::Dress2);
   if(take.helm)click(C::StudyHelm);
   for(int i=0;i<take.turns;++i){click(C::Right);for(int j=0;j<12;++j)tick();}
   click(take.mode);if(take.torso)click(C::StudyTorso);
   click(C::StudySeek,0);for(int i=0;i<40;++i)tick();
   if(combo) {
     const auto snapshot=[&](){return game->Selection().PreviewStage().motion;};
     Check(snapshot().mode==ui::StageMotion::Mode::Chain,"Chain not active");
     const auto seq=snapshot().sequence;
     for(int n=0;n<3;++n) {
       click(C(int(C::Beat0)+n));
       Check(snapshot().held && snapshot().phase==seq.Marker(n),"Incorrect skill marker");
       frame.client={960,460};tick();
       Check(renderer.BeginFrame(),"Combo pose");game->Render(renderer);
       const auto path=out/(std::to_string(scene)+"-"+std::to_string(n)+".png");
       Check(renderer.Capture(path.wstring()) && renderer.EndFrame(false),"Combo capture");
     }
     if(stills)continue;
     click(C::StudySeek,0);
     click(C::StudyHold);frame.client={960,460};
     const auto advance=[&]() {
       tick();
       const auto& sound=game->Selection().PreviewAudio();
       for(unsigned k=0;k<sound.count;++k)writer->Contact(sound.cues[k]);
     };
     for(int i=0;i<seq.length;i+=4) {
       if(i){advance();advance();}
       Check(snapshot().sequence.tick==i,"Combo stage clock drift");
       Check(renderer.BeginFrame(),"Combo frame");game->Render(renderer);
       Check(renderer.Capture(still.wstring()) && renderer.EndFrame(false),"Combo frame capture");
       writer->Write(still);
     }
     std::cout<<"Captured combo "<<scene<<std::endl;continue;
   }
   click(C::StudyHold);frame.client={960,460};
   Check(!game->Selection().PreviewStage().motion.held,"Editor did not resume");
   if(fitCheck) {
     // Use one retained solve in both lighting environments. Do not advance
     // any clocks, reset the stance or change the outfit between the shots.
     constexpr int ticks[]={46,38,30,46,46,23,18,29};
     for(int i=0;i<ticks[scene];++i)tick();
     auto retained=std::make_unique<ui::SelectionFrame>();retained->Capture(game->Selection());
     const auto& stage=retained->PreviewStage();
     const auto save=[&](const char* label) {
       const auto name=out/(std::to_string(scene)+"-"+label+".png");
       Check(renderer.Capture(name.wstring()) && renderer.EndFrame(false),"Fitting capture");
     };
     Check(renderer.BeginFrame(),"Fitting stage");
     ui::SelectionLayout layout;Check(retained->Draw(renderer,layout),"Selection render");save("stage");
     Check(renderer.BeginFrame(),"Fitting road");
     const auto origin=rpg::WorldMap::spawn;
     const float ground=rpg::WorldMap::Height(origin),base=ground+stage.motion.height;
     renderer.SetCamera({origin.x,base+1.30f,origin.z+2.36f},{origin.x,base+.96f,origin.z});
     renderer.SetShadowFocus({origin.x,base+1,origin.z});
     world->Draw(renderer,*map,1.0f);
     const auto& color=rpg::DescribeClass(stage.school).color;
     DrawPreparedCharacter(renderer,origin,base,stage.yaw,{color[0],color[1],color[2],1},
                           stage.outfit,retained->Body(),1);
     save("road");std::cout<<"Wardrobe pair "<<scene<<std::endl;continue;
   }
   for(int i=0;i<72;++i) {
     Check(renderer.BeginFrame(),"Portrait frame");game->Render(renderer);
     Check(renderer.Capture(still.wstring()) && renderer.EndFrame(false),"Portrait capture");
     writer->Write(still);tick();tick();
   }
   std::cout<<"Captured editor mode "<<int(take.mode)-int(C::StudyRest)<<std::endl;
 }
 if(writer)writer->Finish();
 Check(renderer.ValidateDebugMessages(),"Portrait review warnings");
}
rpg::Simulation Hero(rpg::ClassId id,bool major){
 rpg::Simulation s;Check(s.Load("MEDITERRANEAN 3\n-4 5.2 50 0 3 90\n5 1 1 0\n4\n0 0 0 0\n"
 "100 -4 7 0 0 1 3 0 0\n101 4 9 0 0 1 3 0 0\n102 0 12 0 0 1 3 0 0\n"),"Review hero");
 auto save=s.Save();const auto p=save.find("PROFILE ");Check(p!=std::string::npos,"Profile record");
 save.replace(p,save.find('\n',p)-p,"PROFILE "+std::to_string(int(id))+(major?" \"Review\" 8 1 3":" \"Review\" 4 1 3"));Check(s.Load(save),"Review class");return s;
}
}
int wmain(int argc,wchar_t** argv){try{
 const bool longStills=argc==3 && std::wstring(argv[2])==L"--pursuit-stills";
 const bool pursuit=longStills || (argc==3 && std::wstring(argv[2])==L"--pursuit");
 const bool prayerStills=argc==3 && std::wstring(argv[2])==L"--prayer-stills";
 const bool prayers=prayerStills || (argc==3 && std::wstring(argv[2])==L"--prayer");
 const bool arrowStills=argc==3 && std::wstring(argv[2])==L"--arrows-stills";
 const bool arrows=arrowStills || (argc==3 && std::wstring(argv[2])==L"--arrows");
 const bool emberStills=argc==3 && std::wstring(argv[2])==L"--ember-stills";
 const bool ember=emberStills || (argc==3 && std::wstring(argv[2])==L"--ember");
 const bool counterStills=argc==3 && std::wstring(argv[2])==L"--counter-stills";
 const bool counter=counterStills || (argc==3 && std::wstring(argv[2])==L"--counter");
 const bool packStills=argc==3 && std::wstring(argv[2])==L"--pack-stills";
 const bool pack=packStills || (argc==3 && std::wstring(argv[2])==L"--pack");
 const bool towerStills=argc==3 && std::wstring(argv[2])==L"--tower-stills";
 const bool quayStills=argc==3 && std::wstring(argv[2])==L"--quay-stills";
 const std::wstring route=argc==3?argv[2]:L"";
 const bool lightFilm=route==L"--keeper-film" || route==L"--docket-film";
 const bool lighthouse=lightFilm || route==L"--keeper" || route==L"--docket";
 const bool shipFilm=route==L"--password-film" || route==L"--inventory-film";
 const bool boarding=shipFilm || route==L"--password" || route==L"--inventory";
 const bool tollFilm=argc==3 && std::wstring(argv[2])==L"--toll-film";
 const int customs=argc!=3?-1:std::wstring(argv[2])==L"--warrant"?0:
   tollFilm || std::wstring(argv[2])==L"--witness"?1:std::wstring(argv[2])==L"--ledger"?2:-1;
 const bool millFilm=argc==3 && std::wstring(argv[2])==L"--mill-film";
 const bool millBells=millFilm || (argc==3 && std::wstring(argv[2])==L"--mill-bells");
 const bool mill=millBells || (argc==3 && std::wstring(argv[2])==L"--mill-cargo");
 const bool quay=towerStills || quayStills || (argc==3 && std::wstring(argv[2])==L"--quay");
 const bool refugeStills=argc==3 && std::wstring(argv[2])==L"--refuge-stills";
 const bool wardStills=argc==3 && std::wstring(argv[2])==L"--ward-stills";
 const bool ward=refugeStills || wardStills || (argc==3 && std::wstring(argv[2])==L"--ward");
 const bool trailStills=argc==3 && std::wstring(argv[2])==L"--trail-stills";
 const bool wagonStills=argc==3 && std::wstring(argv[2])==L"--wagon-stills";
 const bool wagon=trailStills || wagonStills || (argc==3 && std::wstring(argv[2])==L"--wagon");
 const bool vigilStills=argc==3 && std::wstring(argv[2])==L"--vigil-stills";
 const bool vigil=vigilStills || (argc==3 && std::wstring(argv[2])==L"--vigil");
 const bool bellStills=argc==3 && std::wstring(argv[2])==L"--bell-stills";
 const bool bell=bellStills || (argc==3 && std::wstring(argv[2])==L"--bell");
 const bool defenceStills=argc==3 && std::wstring(argv[2])==L"--defence-stills";
 const bool defence=defenceStills || (argc==3 && std::wstring(argv[2])==L"--defence");
 const bool sealStills=argc==3 && std::wstring(argv[2])==L"--seal-stills";
 const bool seal=sealStills || (argc==3 && std::wstring(argv[2])==L"--seal");
 const bool crossingStills=argc==3 && std::wstring(argv[2])==L"--crossing-stills";
 const bool crossing=crossingStills || (argc==3 && std::wstring(argv[2])==L"--crossing");
 const bool convoyStills=argc==3 && std::wstring(argv[2])==L"--convoy-stills";
 const bool convoy=convoyStills || (argc==3 && std::wstring(argv[2])==L"--convoy");
 const bool northStills=argc==3 && std::wstring(argv[2])==L"--north-stills";
 const bool north=northStills || (argc==3 && std::wstring(argv[2])==L"--north");
 const bool watchStills=argc==3 && std::wstring(argv[2])==L"--watch-stills";
 const bool watch=watchStills || (argc==3 && std::wstring(argv[2])==L"--watch");
 const bool gateStills=argc==3 && std::wstring(argv[2])==L"--gate-stills";
 const bool gate=gateStills || (argc==3 && std::wstring(argv[2])==L"--gate");
 const bool huntStills=argc==3 && std::wstring(argv[2])==L"--hunt-stills";
 const bool hunt=huntStills || (argc==3 && std::wstring(argv[2])==L"--hunt");
 const bool frontierStills=argc==3 && std::wstring(argv[2])==L"--frontier-stills";
 const bool frontierReview=frontierStills || (argc==3 && std::wstring(argv[2])==L"--frontier");
 const bool clashStills=argc==3 && std::wstring(argv[2])==L"--clash-stills";
 const bool clash=clashStills || (argc==3 && std::wstring(argv[2])==L"--clash");
 const bool hillStills=argc==3 && std::wstring(argv[2])==L"--hillside-stills";
 const bool standing=argc==3 && std::wstring(argv[2])==L"--hillside-standing";
 const bool hillside=hillStills || standing || (argc==3 && std::wstring(argv[2])==L"--hillside");
 const bool heroStills=argc==3 && std::wstring(argv[2])==L"--heroes-stills";
 const bool heroes=heroStills || (argc==3 && std::wstring(argv[2])==L"--heroes");
 const bool landingStills=argc==3 && std::wstring(argv[2])==L"--landing-stills";
 const bool landing=landingStills || (argc==3 && std::wstring(argv[2])==L"--landing");
 const bool footStills=argc==3 && std::wstring(argv[2])==L"--footwork-stills";
 const bool footwork=footStills || (argc==3 && std::wstring(argv[2])==L"--footwork");
 const bool fitCheck=argc==3 && std::wstring(argv[2])==L"--wardrobe";
 const bool comboStills=argc==3 && std::wstring(argv[2])==L"--combo-stills";
 const bool combo=comboStills || (argc==3 && std::wstring(argv[2])==L"--combo");
 const bool portraits=combo || fitCheck || (argc==3 && std::wstring(argv[2])==L"--portraits");
 if(argc<2 || argc>4 || (!lighthouse && !boarding && customs<0 && !mill && !quay && !ward && !wagon && !vigil && !bell && !defence && !seal && !crossing && !convoy && !north && !watch && !gate && !pursuit && !prayers && !arrows && !ember && !counter && !pack && !hunt && !frontierReview && !clash && !hillside && !heroes && !portraits && !footwork && !landing && argc>=3 && std::wstring(argv[2])!=L"--major" && std::wstring(argv[2])!=L"--fields" && std::wstring(argv[2])!=L"--moving" && std::wstring(argv[2])!=L"--crowded" && std::wstring(argv[2])!=L"--crowded-far" && std::wstring(argv[2])!=L"--signatures" && std::wstring(argv[2])!=L"--invocations" && std::wstring(argv[2])!=L"--opportunities" && std::wstring(argv[2])!=L"--chains" && std::wstring(argv[2])!=L"--priest") || (argc==4 && std::wstring(argv[3])!=L"--check-events")){std::cerr<<"Usage: SpellMotionReview <output-directory> [--keeper|--docket|--keeper-film|--docket-film|--password|--inventory|--password-film|--inventory-film|--warrant|--witness|--ledger|--toll-film|--mill-cargo|--mill-bells|--mill-film|--quay|--quay-stills|--tower-stills|--ward|--ward-stills|--refuge-stills|--wagon|--wagon-stills|--trail-stills|--vigil|--vigil-stills|--bell|--bell-stills|--defence|--defence-stills|--seal|--seal-stills|--crossing|--crossing-stills|--convoy|--convoy-stills|--north|--north-stills|--watch|--watch-stills|--gate|--gate-stills|--pursuit|--pursuit-stills|--prayer|--prayer-stills|--arrows|--arrows-stills|--ember|--ember-stills|--counter|--counter-stills|--pack|--pack-stills|--hunt|--hunt-stills|--frontier|--frontier-stills|--clash|--clash-stills|--hillside|--hillside-standing|--hillside-stills|--combo|--combo-stills|--heroes|--heroes-stills|--portraits|--wardrobe|--footwork|--footwork-stills|--landing|--landing-stills|--major|--fields|--moving|--crowded|--crowded-far|--signatures|--invocations|--opportunities|--chains|--priest] [--check-events]\n";return 2;}
 const bool fields=argc>=3 && std::wstring(argv[2])==L"--fields",moving=argc>=3 && std::wstring(argv[2])==L"--moving";
 const bool farView=argc>=3 && std::wstring(argv[2])==L"--crowded-far";
 const bool crowded=farView || (argc>=3 && std::wstring(argv[2])==L"--crowded");
 const bool signatures=argc>=3 && std::wstring(argv[2])==L"--signatures";
 const bool invocations=argc>=3 && std::wstring(argv[2])==L"--invocations";
 const bool opportunities=argc>=3 && std::wstring(argv[2])==L"--opportunities",checkOnly=argc==4;
 const bool chains=argc>=3 && std::wstring(argv[2])==L"--chains",priest=argc>=3 && std::wstring(argv[2])==L"--priest";
 const bool major=argc>=3 && !moving;const int duration=opportunities || chains?9:fields || crowded?7:moving || signatures || invocations?5:major?4:3;
 Hr(CoInitializeEx(nullptr,COINIT_MULTITHREADED));Hr(MFStartup(MF_VERSION));
 const auto out=std::filesystem::absolute(argv[1]);std::filesystem::create_directories(out);
 Win32Window window;Renderer r;if(!checkOnly){Check(window.Create(GetModuleHandleW(nullptr),width,height,L"Native spell motion review",false),"Window");
 Check(r.Initialize(window.GetHandle(),width,height),"Renderer");}
 if(lighthouse){LighthouseReview(r,out,lightFilm,route==L"--keeper" || route==L"--keeper-film");MFShutdown();return 0;}
 if(boarding){AnchorageReview(r,out,shipFilm,route==L"--password" || route==L"--password-film");MFShutdown();return 0;}
 if(customs>=0){TollReview(r,out,tollFilm,customs);MFShutdown();return 0;}
 if(mill){MillReview(r,out,millBells,millFilm);MFShutdown();return 0;}
 if(quay){QuayReview(r,out,quayStills || towerStills,towerStills);MFShutdown();return 0;}
 if(ward){WardReview(r,out,wardStills || refugeStills,refugeStills);MFShutdown();return 0;}
 if(wagon){WagonReview(r,out,wagonStills || trailStills,trailStills);MFShutdown();return 0;}
 if(vigil){VigilReview(r,out,vigilStills);MFShutdown();return 0;}
 if(bell){BellReview(r,out,bellStills);MFShutdown();return 0;}
 if(defence){DefenceReview(r,out,defenceStills);MFShutdown();return 0;}
 if(seal){SealReview(r,out,sealStills);MFShutdown();return 0;}
 if(crossing){CrossingReview(r,out,crossingStills);MFShutdown();return 0;}
 if(convoy){ConvoyReview(r,out,convoyStills);MFShutdown();return 0;}
 if(north){NorthReview(r,out,northStills);MFShutdown();return 0;}
 if(watch){WatchReview(r,out,watchStills);MFShutdown();return 0;}
 if(gate){GateReview(r,out,gateStills);MFShutdown();return 0;}
 if(pursuit){HuntReview(r,out,longStills);MFShutdown();return 0;}
 if(prayers){PrayerReview(r,out,prayerStills);MFShutdown();return 0;}
 if(ember || arrows){ProjectileReview(r,out,emberStills || arrowStills,arrows);MFShutdown();return 0;}
 if(counter){CounterReview(r,out,counterStills);MFShutdown();return 0;}
 if(pack){PackReview(r,out,packStills);MFShutdown();return 0;}
 if(hunt){BeastReview(r,out,huntStills);MFShutdown();return 0;}
 if(frontierReview){FrontierReview(r,out,frontierStills);MFShutdown();return 0;}
 if(clash){ClashReview(r,out,clashStills);MFShutdown();return 0;}
 if(hillside){HillsideReview(r,out,hillStills,standing);MFShutdown();return 0;}
 if(heroes){HeroReview(r,out,heroStills);MFShutdown();return 0;}
 if(landing){LandingReview(r,out,landingStills);MFShutdown();return 0;}
 if(footwork){FootworkReview(r,out,footStills);MFShutdown();return 0;}
 if(portraits){PortraitReview(r,out,fitCheck,combo,comboStills);MFShutdown();return 0;}
 struct Scene{rpg::ClassId school;int ability;const char* name;};
 const std::vector<Scene> scenes=chains?std::vector<Scene>{{rpg::ClassId::Warrior,14,"crossing-steel"},{rpg::ClassId::Scout,14,"crossfire"},
  {rpg::ClassId::Mage,14,"thermal-rupture"},{rpg::ClassId::Priest,14,"final-verdict"}}:
  priest?std::vector<Scene>{{rpg::ClassId::Priest,8,"consecration"},{rpg::ClassId::Priest,9,"judgment"},
  {rpg::ClassId::Priest,10,"hushed-bell"},{rpg::ClassId::Priest,11,"ascension"}}:
  opportunities?std::vector<Scene>{{rpg::ClassId::Warrior,0,"riposte"},{rpg::ClassId::Scout,0,"pursuit"},
  {rpg::ClassId::Mage,14,"confluence"},{rpg::ClassId::Priest,1,"benediction"}}:
  invocations?std::vector<Scene>{{rpg::ClassId::Warrior,9,"steel-load"},{rpg::ClassId::Scout,9,"bow-draw"},
  {rpg::ClassId::Mage,8,"frost-gather"},{rpg::ClassId::Mage,13,"arcane-weave"},{rpg::ClassId::Priest,6,"invocation"},{rpg::ClassId::Priest,3,"greater-heal"}}:
  signatures?std::vector<Scene>{{rpg::ClassId::Warrior,8,"steel-cleave"},{rpg::ClassId::Scout,9,"piercing-arrow"},
  {rpg::ClassId::Mage,9,"falling-star"},{rpg::ClassId::Priest,6,"sanctuary"}}:crowded?std::vector<Scene>{{rpg::ClassId::Warrior,8,"warrior-crowded"},{rpg::ClassId::Mage,8,"frost-crowded"},
  {rpg::ClassId::Scout,8,"arrows-crowded"},{rpg::ClassId::Priest,6,"sanctuary-crowded"}}:moving?std::vector<Scene>{{rpg::ClassId::Warrior,0,"warrior-moving"},{rpg::ClassId::Mage,0,"fire-moving"},
  {rpg::ClassId::Scout,1,"arrow-moving"},{rpg::ClassId::Priest,1,"holy-moving"}}:fields?std::vector<Scene>{{rpg::ClassId::Mage,8,"frost-field"},{rpg::ClassId::Mage,9,"ember-ground"},
  {rpg::ClassId::Priest,6,"holy-ground"},{rpg::ClassId::Mage,13,"arcane-ground"}}:major?std::vector<Scene>{{rpg::ClassId::Mage,0,"fire"},{rpg::ClassId::Mage,1,"heavy-fire"},
  {rpg::ClassId::Mage,8,"frost-bloom"},{rpg::ClassId::Mage,9,"meteor"},{rpg::ClassId::Mage,11,"sun-storm"},
  {rpg::ClassId::Mage,14,"thermal"},{rpg::ClassId::Priest,5,"absolution"},{rpg::ClassId::Priest,6,"sanctuary"}}:
  std::vector<Scene>{{rpg::ClassId::Mage,0,"fire"},{rpg::ClassId::Mage,1,"heavy-fire"},{rpg::ClassId::Mage,5,"frost"},
  {rpg::ClassId::Mage,13,"arcane"},{rpg::ClassId::Mage,14,"thermal"},{rpg::ClassId::Priest,1,"holy"}};
 std::ofstream manifest(out/"events.csv");manifest<<"scene,frame,seconds,event\n";
 std::ofstream budgets(out/"budgets.csv");budgets<<"scene,max_effect_vertices,max_lights,max_draw_calls,max_spell_volumes,max_pressure_waves,max_pressure_passes,pressure_bytes\n";
 std::unique_ptr<Movie> movie;if(!checkOnly)movie=std::make_unique<Movie>(out/"combat-motion.mp4");unsigned sceneIndex=0;
 for(const auto& scene:scenes){
  Game game;game.Initialize();Check(game.RestoreSnapshot(Hero(scene.school,major).Save()),"Review snapshot");
  auto& enemy=const_cast<rpg::Enemy&>(game.State().Enemies()[0]);enemy.position={-4,11.5f};enemy.home=enemy.position;
  enemy.kind=rpg::EnemyKind::Raider;enemy.health=enemy.MaxHealth();enemy.attackCooldown=100;enemy.rooted=100;enemy.state=rpg::EnemyState::Idle;
  if((signatures || invocations || chains) && scene.school==rpg::ClassId::Warrior)enemy.position=enemy.home={-4,7.4f};
  if(chains || priest){enemy.rank=20;enemy.health=enemy.MaxHealth();}
  if(moving){enemy.position=enemy.home={-4,scene.school==rpg::ClassId::Warrior?7.2f:11.5f};enemy.rooted=0;enemy.state=rpg::EnemyState::Pursuing;enemy.attackCooldown=.8f;}
  game.SetCameraOrbit(.35f,.55f,11);
  if(farView)game.SetCameraOrbit(.70f,.65f,17);
  if(scene.ability==6 || scene.ability==11){
   // Earn the real resource using accepted opening attacks, before recording.
   // No fabricated reserve/contact events or private gameplay field writes.
   for(int tick=0;tick<1200 && !game.State().EmpoweredReady();++tick){rpg::Command warm;
    if(tick%120==0){enemy.health=enemy.MaxHealth();warm.selectActor=100;warm.ability=7;}game.ExecuteCommand(warm,1.f/fps);}
   Check(game.State().EmpoweredReady(),"Review could not earn signature reserve");
   for(int tick=0;tick<120;++tick)game.ExecuteCommand({},1.f/fps);
   enemy.health=enemy.MaxHealth();
  }
  if(crowded){
   for(unsigned i=0;i<3;++i){auto& foe=const_cast<rpg::Enemy&>(game.State().Enemies()[i]);
    foe.kind=i==0?rpg::EnemyKind::Raider:i==1?rpg::EnemyKind::Wraith:rpg::EnemyKind::Captain;
    foe.rank=1;foe.health=foe.MaxHealth();foe.rooted=foe.stunned=foe.snared=foe.windup=0;
    foe.position=foe.home={-4.f+(i==1?2.2f:i==2?-2.2f:0.f),(scene.school==rpg::ClassId::Warrior?7.2f:11.5f)+(i?.5f:0.f)};
    foe.state=rpg::EnemyState::Pursuing;foe.attackCooldown=.3f+i*.3f;foe.path.clear();
   }
  }
  if(opportunities){
   // Training props render at authored map positions. Use a real presented
   // enemy here, rather than moving only the simulation half of a dummy.
   enemy.position=enemy.home={-4,8.2f};enemy.rank=20;enemy.health=enemy.MaxHealth();
   if(scene.school==rpg::ClassId::Warrior){enemy.position=enemy.home={-4,6.5f};enemy.rank=9;enemy.health=enemy.MaxHealth();
    enemy.rooted=0;enemy.facing=3.14159265f;enemy.state=rpg::EnemyState::Pursuing;enemy.attackCooldown=0;}
   game.SetCameraOrbit(.35f,.55f,11);
  }
  bool released=false,contact=false,prepared=false,chainSpent=false;int releaseFrame=-1,hitFrame=-1;
  bool readyCaptured=false,opportunityReady=false,opportunitySpent=false;
  int rotationStep=0,nextCastFrame=20,readyFrame=-1;
  unsigned peakVertices=0,peakLights=0,peakDraws=0,peakVolumes=0,peakPressure=0,peakPressurePasses=0;std::size_t pressureBytes=0;
  for(int frame=0;frame<duration*fps;++frame){
   rpg::Command command;if(frame==20 && !opportunities && !chains){command.selectActor=100;command.ability=scene.ability;}
   if(priest && scene.ability==10 && frame==20){enemy.kind=rpg::EnemyKind::Wraith;enemy.windup=enemy.WindupDuration();enemy.facing=3.14159265f;}
   if(chains){
    constexpr int rotation[]={0,12,13,14};command.selectActor=100;
    if(rotationStep<4 && frame>=nextCastFrame && !game.State().Attacking() && game.State().Cooldown(rotation[rotationStep])==0)
      command.ability=rotation[rotationStep];
   }
   if(opportunities){
    command.selectActor=100;
    if(frame==20 && scene.school!=rpg::ClassId::Mage)command.ability=scene.school==rpg::ClassId::Warrior || scene.school==rpg::ClassId::Priest?3:
      scene.school==rpg::ClassId::Scout?2:0;
    if(scene.school==rpg::ClassId::Mage){
     static constexpr int rotation[]={0,12,13,14};
     if(rotationStep<4 && frame>=nextCastFrame && !game.State().Attacking() &&
       (rotationStep<3 || (readyFrame>=0 && frame>=readyFrame+36)))command.ability=rotation[rotationStep];
     if(rotationStep>=3 && readyFrame>=0 && frame>=readyFrame+24 && frame<readyFrame+105)command.movement={.15f,0};
    }else{
     if(frame==(scene.school==rpg::ClassId::Priest?180:130))command.ability=scene.ability;
     if(scene.school!=rpg::ClassId::Warrior && frame>=70 && frame<110 && !game.State().CastingRecovery())command.movement={.2f,0};
    }
   }
   if(moving && frame>100 && scene.school!=rpg::ClassId::Warrior)command.movement={.6f,-.6f};
   if(moving && frame==120){command.selectActor=100;command.ability=0;}
   if(crowded && frame>150 && frame<280)command.movement={.8f,-.4f};
   if(crowded && frame==150){command.selectActor=100;command.ability=0;}
   game.ExecuteCommand(command,1.f/fps);
   if(chains && command.ability>=0 && game.State().Attacking() && game.State().AttackAbility()==command.ability){++rotationStep;nextCastFrame=frame+12;}
   if(opportunities && scene.school==rpg::ClassId::Mage && command.ability>=0 && game.State().Attacking() && game.State().AttackAbility()==command.ability){++rotationStep;nextCastFrame=frame+12;}
   if(opportunities && readyFrame<0 && game.State().DisciplineSeconds()>0)readyFrame=frame;
   if(fields)game.SetCameraOrbit(.35f+.8f*combat::Smooth((frame/float(fps)-2.f)/3.f),.55f,11);
   for(std::size_t i=0;i<game.State().VisualEventCount();++i){const auto kind=game.State().VisualEvents()[i].kind;
    if(chains && game.State().VisualEvents()[i].chain){Check(game.State().VisualEvents()[i].chain==3 && game.State().VisualEvents()[i].ability==14,"Review chain was not earned through three actual contacts");
     Check(!chainSpent,"Duplicate chain payoff");chainSpent=true;manifest<<scene.name<<','<<frame<<','<<(sceneIndex*duration+frame/60.f)<<",three-step-payoff\n";}
    if(opportunities && (kind==rpg::CombatVisualKind::DisciplineReady || kind==rpg::CombatVisualKind::DisciplineSpent)){
     opportunityReady|=kind==rpg::CombatVisualKind::DisciplineReady;opportunitySpent|=kind==rpg::CombatVisualKind::DisciplineSpent;
     manifest<<scene.name<<','<<frame<<','<<(sceneIndex*duration+frame/60.f)<<','<<(kind==rpg::CombatVisualKind::DisciplineReady?"opportunity-ready":"opportunity-spent")<<'\n';
    }
    if(scene.ability==3 && kind==rpg::CombatVisualKind::Mend){released=contact=true;releaseFrame=hitFrame=frame;manifest<<scene.name<<','<<frame<<','<<(sceneIndex*duration+frame/60.f)<<",healed\n";}
    if(kind==rpg::CombatVisualKind::SpellCast || kind==rpg::CombatVisualKind::Strike || kind==rpg::CombatVisualKind::HeavyStrike){released=true;releaseFrame=frame;manifest<<scene.name<<','<<frame<<','<<(sceneIndex*duration+frame/60.f)<<",release\n";}
    if(kind==rpg::CombatVisualKind::Hit || kind==rpg::CombatVisualKind::HeavyHit){contact=true;hitFrame=frame;manifest<<scene.name<<','<<frame<<','<<(sceneIndex*duration+frame/60.f)<<",contact\n";}
   }
   if(checkOnly)continue;
   r.BeginFrame();game.Render(r);
   const auto image=out/L"frame.png";Check(r.Capture(image.wstring()) && r.EndFrame(false),"Motion capture");movie->Write(image);
   if(r.EffectVertices()>peakVertices){peakVertices=r.EffectVertices();std::filesystem::copy_file(image,out/(std::string(scene.name)+"-dense.png"),std::filesystem::copy_options::overwrite_existing);}
   peakLights=std::max(peakLights,r.CombatLightCount());peakDraws=std::max(peakDraws,r.LastDrawCalls());
   peakVolumes=std::max(peakVolumes,r.SpellVolumeCount());
   peakPressure=std::max(peakPressure,r.PressureWaveCount());peakPressurePasses=std::max(peakPressurePasses,r.PressurePasses());pressureBytes=std::max(pressureBytes,r.PressureBytes());
   if(opportunities && !readyCaptured && game.State().DisciplineSeconds()>0 && readyFrame>=0 && frame>=readyFrame+15){readyCaptured=true;
    std::filesystem::copy_file(image,out/(std::string(scene.name)+"-ready.png"),std::filesystem::copy_options::overwrite_existing);}
   if(opportunities && scene.school==rpg::ClassId::Mage && frame==130)
    std::filesystem::copy_file(image,out/"confluence-elements.png",std::filesystem::copy_options::overwrite_existing);
   if(!prepared && ((game.State().Attacking() && game.State().AttackSeconds()/combat::StrokeStart(game.State().HeavyAttack())>.70f) ||
       (game.State().CastingRecovery() && game.State().RecoveryProgress()>.70f))){
    prepared=true;std::filesystem::copy_file(image,out/(std::string(scene.name)+"-prepare.png"),std::filesystem::copy_options::overwrite_existing);}
   if(frame==releaseFrame+3 && released)std::filesystem::copy_file(image,out/(std::string(scene.name)+"-flight.png"),std::filesystem::copy_options::overwrite_existing);
   if(frame==releaseFrame+8 && released)std::filesystem::copy_file(image,out/(std::string(scene.name)+"-travel.png"),std::filesystem::copy_options::overwrite_existing);
   if(frame==hitFrame+5 && contact)std::filesystem::copy_file(image,out/(std::string(scene.name)+"-contact.png"),std::filesystem::copy_options::overwrite_existing);
   if(frame==hitFrame+12 && contact)std::filesystem::copy_file(image,out/(std::string(scene.name)+"-pressure.png"),std::filesystem::copy_options::overwrite_existing);
   if(frame==hitFrame+48 && contact)std::filesystem::copy_file(image,out/(std::string(scene.name)+"-aftermath.png"),std::filesystem::copy_options::overwrite_existing);
   if(fields && frame==hitFrame+75 && contact)std::filesystem::copy_file(image,out/(std::string(scene.name)+"-sustain.png"),std::filesystem::copy_options::overwrite_existing);
  }
  Check(released && contact,"Review spell did not produce real release/contact");
  if(opportunities)Check(opportunityReady && opportunitySpent,"Review did not earn and consume a real class opportunity");
  if(chains)Check(rotationStep==4 && chainSpent,"Review missed its four-action chain");
  Check(peakVertices<=Renderer::maxEffectVertices && peakLights<=4 && peakVolumes<=24 && peakPressure<=8 && peakPressurePasses<=1,"Review exceeded effects budgets");
  budgets<<scene.name<<','<<peakVertices<<','<<peakLights<<','<<peakDraws<<','<<peakVolumes<<','<<peakPressure<<','<<peakPressurePasses<<','<<pressureBytes<<'\n';
  std::cout<<scene.name<<": real release/contact recorded at 60 Hz\n"<<std::flush;++sceneIndex;
 }
 if(movie){movie->Finish();Check(r.ValidateDebugMessages(),"DirectX review warnings");}MFShutdown();
 std::cout<<"PASS: "<<scenes.size()*duration<<(checkOnly?"-second event preflight; no rendering.":"-second 720p60 native combat movie; no profile writes or synthetic contact events.")<<'\n';
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
