// Development-only fixture generator. Uses the documented Windows H.264 encoder.
#include <NoLimit/Core/Windows.hpp>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <filesystem>
#include <iostream>
#include <cstring>
using namespace nolimit;
int wmain(int argc,wchar_t** argv) {
    try {
        if(argc!=2) return 2;
        ComApartment apartment;
        check(MFStartup(MF_VERSION),"MFStartup");
        struct Shutdown { ~Shutdown() {MFShutdown();} } shutdown;
        ComPtr<IMFSinkWriter> writer;
        check(MFCreateSinkWriterFromURL(argv[1],nullptr,nullptr,&writer),"MF writer");
        ComPtr<IMFMediaType> output;
        check(MFCreateMediaType(&output),"output type");
        check(output->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video),"major type");
        check(output->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_H264),"H264");
        check(output->SetUINT32(MF_MT_AVG_BITRATE,400000),"bitrate");
        check(output->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive),"progressive");
        check(MFSetAttributeSize(output.Get(),MF_MT_FRAME_SIZE,64,48),"size");
        check(MFSetAttributeRatio(output.Get(),MF_MT_FRAME_RATE,30,1),"rate");
        check(MFSetAttributeRatio(output.Get(),MF_MT_PIXEL_ASPECT_RATIO,1,1),"aspect");
        DWORD stream{};check(writer->AddStream(output.Get(),&stream),"AddStream");
        ComPtr<IMFMediaType> input;
        check(MFCreateMediaType(&input),"input type");
        check(input->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video),"input major");
        check(input->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_RGB32),"RGB32");
        check(input->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive),"interlace");
        check(MFSetAttributeSize(input.Get(),MF_MT_FRAME_SIZE,64,48),"input size");
        check(MFSetAttributeRatio(input.Get(),MF_MT_FRAME_RATE,30,1),"input rate");
        check(MFSetAttributeRatio(input.Get(),MF_MT_PIXEL_ASPECT_RATIO,1,1),"input aspect");
        check(writer->SetInputMediaType(stream,input.Get(),nullptr),"input format");
        check(writer->BeginWriting(),"BeginWriting");
        for(int index=0;index<12;++index) {
            ComPtr<IMFMediaBuffer> buffer;
            check(MFCreateMemoryBuffer(64*48*4,&buffer),"buffer");
            BYTE* bytes{};check(buffer->Lock(&bytes,nullptr,nullptr),"Lock");
            for(int i=0;i<64*48*4;i+=4) {
                bytes[i]=40;bytes[i+1]=100;bytes[i+2]=static_cast<BYTE>(200-index*5);bytes[i+3]=255;
            }
            check(buffer->Unlock(),"Unlock");check(buffer->SetCurrentLength(64*48*4),"length");
            ComPtr<IMFSample> sample;check(MFCreateSample(&sample),"sample");
            check(sample->AddBuffer(buffer.Get()),"AddBuffer");
            check(sample->SetSampleTime(index*333333LL),"time");
            check(sample->SetSampleDuration(333333),"duration");
            check(writer->WriteSample(stream,sample.Get()),"WriteSample");
        }
        check(writer->Finalize(),"Finalize");
        return 0;
    } catch(const std::exception& error) {std::cerr<<error.what()<<'\n';return 1;}
}
