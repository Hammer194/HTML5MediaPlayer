#include "HTML5MediaAudioSample.h"

#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL

void FHTML5MediaAudioSample::Initialize(TArray<float>&& InPCMData, uint32 InChannels, uint32 InSampleRate, FTimespan InTime)
{
	PCMData = MoveTemp(InPCMData);
	Channels = InChannels;
	SampleRate = InSampleRate;
	Time = InTime;
}

void FHTML5MediaAudioSample::SetData(const float* InPCMData, uint32 InNumSamples, uint32 InChannels, uint32 InSampleRate, FTimespan InTime)
{
    PCMData.SetNumUninitialized(InNumSamples, false);
    FMemory::Memcpy(PCMData.GetData(), InPCMData, InNumSamples * sizeof(float));
    Channels = InChannels;
    SampleRate = InSampleRate;
    Time = InTime;
}

void FHTML5MediaAudioSample::SetDataPlanar(const float* InLeftPCM, const float* InRightPCM, uint32 InNumSamples, uint32 InChannels, uint32 InSampleRate, FTimespan InTime)
{
    const uint32 TotalFloats = (InChannels == 2 && InRightPCM) ? (InNumSamples * 2) : InNumSamples;

    PCMData.SetNumUninitialized(TotalFloats, false);

    float* OutData = PCMData.GetData();

    // process interleaved data
    if (InChannels == 2 && InLeftPCM && InRightPCM)
    {
        // todo: optimize with SIMD enable
        for (uint32 i = 0; i < InNumSamples; ++i)
        {
            OutData[i * 2] = InLeftPCM[i];
            OutData[i * 2 + 1] = InRightPCM[i];
        }
    }
    else if (InLeftPCM)
    {
        FMemory::Memcpy(OutData, InLeftPCM, InNumSamples * sizeof(float));
    }

    // update meta data
    Channels = InChannels;
    SampleRate = InSampleRate;
    Time = InTime;
}

void FHTML5MediaAudioSample::InitializePoolable()
{
	PCMData.Empty(PCMData.Max());
	Channels = 0;
	SampleRate = 0;
	Time = FTimespan::Zero();
}

void FHTML5MediaAudioSample::ShutdownPoolable()
{
	PCMData.Empty(PCMData.Max());
}

bool FHTML5MediaAudioSample::IsReadyForReuse()
{
	return true;
}

#endif