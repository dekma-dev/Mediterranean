#pragma once
#include "engine/Audio.h"
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <stdexcept>
#include <fstream>
#include <filesystem>
#include <cstring>
namespace trailer {
using Microsoft::WRL::ComPtr;
inline void Check(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
inline void Hr(HRESULT hr){if(FAILED(hr))throw std::runtime_error("Trailer stream error "+std::to_string(unsigned(hr)));}
template<unsigned width,unsigned height,unsigned fps,unsigned bitrate> class Movie {
 static_assert(48000%fps==0);
 static constexpr unsigned samples=48000/fps,channelSamples=samples*2,blockBytes=channelSamples*sizeof(short);
 ComPtr<IMFSinkWriter> writer;ComPtr<IWICImagingFactory> images;DWORD stream=0,audioStream=0;unsigned frame=0;std::vector<short> audio;std::array<std::vector<short>,size_t(sound::Cue::Count)> effects;
public:
 explicit Movie(const std::filesystem::path& path){
  ComPtr<IMFAttributes> options;Hr(MFCreateAttributes(&options,1));Hr(options->SetUINT32(MF_SINK_WRITER_DISABLE_THROTTLING,TRUE));
  Hr(MFCreateSinkWriterFromURL(path.c_str(),nullptr,options.Get(),&writer));
  ComPtr<IMFMediaType> output,input;Hr(MFCreateMediaType(&output));Hr(output->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video));
  Hr(output->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_H264));Hr(output->SetUINT32(MF_MT_AVG_BITRATE,bitrate));
  Hr(output->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive));
  Hr(MFSetAttributeSize(output.Get(),MF_MT_FRAME_SIZE,width,height));Hr(MFSetAttributeRatio(output.Get(),MF_MT_FRAME_RATE,fps,1));
  Hr(MFSetAttributeRatio(output.Get(),MF_MT_PIXEL_ASPECT_RATIO,1,1));Hr(writer->AddStream(output.Get(),&stream));
  Hr(MFCreateMediaType(&input));Hr(input->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video));Hr(input->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_RGB32));
  Hr(input->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive));Hr(input->SetUINT32(MF_MT_DEFAULT_STRIDE,width*4));
  Hr(MFSetAttributeSize(input.Get(),MF_MT_FRAME_SIZE,width,height));Hr(MFSetAttributeRatio(input.Get(),MF_MT_FRAME_RATE,fps,1));
  Hr(MFSetAttributeRatio(input.Get(),MF_MT_PIXEL_ASPECT_RATIO,1,1));Hr(writer->SetInputMediaType(stream,input.Get(),nullptr));
  std::ifstream music(path.parent_path()/"music.pcm",std::ios::binary|std::ios::ate);Check(bool(music),"Missing soundtrack");
  audio.resize(size_t(music.tellg())/2);music.seekg(0);music.read(reinterpret_cast<char*>(audio.data()),audio.size()*2);
  ComPtr<IMFMediaType> ao,ai;Hr(MFCreateMediaType(&ao));Hr(ao->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Audio));Hr(ao->SetGUID(MF_MT_SUBTYPE,MFAudioFormat_AAC));
  Hr(ao->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS,2));Hr(ao->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,48000));Hr(ao->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE,16));Hr(ao->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND,24000));Hr(writer->AddStream(ao.Get(),&audioStream));
  Hr(MFCreateMediaType(&ai));Hr(ai->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Audio));Hr(ai->SetGUID(MF_MT_SUBTYPE,MFAudioFormat_PCM));
  Hr(ai->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS,2));Hr(ai->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,48000));Hr(ai->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE,16));Hr(ai->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT,4));Hr(ai->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND,192000));Hr(writer->SetInputMediaType(audioStream,ai.Get(),nullptr));Hr(writer->BeginWriting());
  Hr(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&images)));
 }
 void Effect(sound::Cue cue,float gain=.40f){
  auto& pcm=effects[size_t(cue)];if(pcm.empty())pcm=sound::Generate(cue);
  const size_t offset=size_t(frame)*samples*2;
  for(size_t i=0;i<pcm.size()*48000/22050 && offset+i*2+1<audio.size();++i){
   const float p=float(i)*22050/48000;const size_t k=size_t(p);const float f=p-k;
   const float v=(pcm[k]*(1-f)+pcm[std::min(k+1,pcm.size()-1)]*f)*gain;
   for(int c=0;c<2;++c)audio[offset+i*2+c]=short(std::clamp(float(audio[offset+i*2+c])+v,-31000.f,31000.f));
  }
 }
 void Write(const std::filesystem::path& path){
  ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> image;ComPtr<IWICFormatConverter> converter;
  Hr(images->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder));Hr(decoder->GetFrame(0,&image));
  Hr(images->CreateFormatConverter(&converter));Hr(converter->Initialize(image.Get(),GUID_WICPixelFormat32bppBGR,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
  std::vector<BYTE> pixels(width*height*4);
  Hr(converter->CopyPixels(nullptr,width*4,UINT(pixels.size()),pixels.data()));
  Write(pixels);
 }
 void Write(const std::vector<BYTE>& pixels) {
  Check(pixels.size()==width*height*4,"Invalid frame size");
  ComPtr<IMFMediaBuffer> buffer;ComPtr<IMFSample> sample;Hr(MFCreateMemoryBuffer(width*height*4,&buffer));
  BYTE* bytes=nullptr;Hr(buffer->Lock(&bytes,nullptr,nullptr));
  std::memcpy(bytes,pixels.data(),pixels.size());Hr(buffer->Unlock());
  Hr(buffer->SetCurrentLength(width*height*4));Hr(MFCreateSample(&sample));Hr(sample->AddBuffer(buffer.Get()));
  const LONGLONG time=LONGLONG(frame)*10000000/fps,next=LONGLONG(frame+1)*10000000/fps;
  Hr(sample->SetSampleTime(time));Hr(sample->SetSampleDuration(next-time));Hr(writer->WriteSample(stream,sample.Get()));
  Check((size_t(frame)+1)*channelSamples<=audio.size(),"Soundtrack shorter than movie");
  ComPtr<IMFMediaBuffer> ab;ComPtr<IMFSample> as;Hr(MFCreateMemoryBuffer(blockBytes,&ab));BYTE* dest=nullptr;Hr(ab->Lock(&dest,nullptr,nullptr));std::memcpy(dest,audio.data()+size_t(frame)*channelSamples,blockBytes);Hr(ab->Unlock());Hr(ab->SetCurrentLength(blockBytes));Hr(MFCreateSample(&as));Hr(as->AddBuffer(ab.Get()));Hr(as->SetSampleTime(time));Hr(as->SetSampleDuration(next-time));Hr(writer->WriteSample(audioStream,as.Get()));++frame;
 }
 void Finish(){Hr(writer->Finalize());writer.Reset();}
};
}
