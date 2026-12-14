#pragma once

#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL

#include "IMediaAudioSample.h"
#include "MediaObjectPool.h"

class FHTML5MediaAudioSample : public IMediaAudioSample, public IMediaPoolable
{
public:
    FHTML5MediaAudioSample() = default;

    void Initialize(TArray<float>&& InPCMData, uint32 InChannels, uint32 InSampleRate, FTimespan InTime);
    /** Initialize with memory copy */
    void SetData(const float* InPCMData, uint32 InNumSamples, uint32 InChannels, uint32 InSampleRate, FTimespan InTime);
    /** interleaved PCM data for two channels */
    void SetDataPlanar(const float* InLeftPCM, const float* InRightPCM, uint32 InNumSamples, uint32 InChannels, uint32 InSampleRate, FTimespan InTime);

    // ~ IMediaAudioSample interface
    virtual const void* GetBuffer() override { return PCMData.GetData(); }
    virtual uint32 GetChannels() const override { return Channels; }
    virtual EMediaAudioSampleFormat GetFormat() const override { return EMediaAudioSampleFormat::Float; } // 32-bit PCM
    virtual uint32 GetFrames() const override { return PCMData.Num() / Channels; }
    virtual uint32 GetSampleRate() const override { return SampleRate; }
    virtual FMediaTimeStamp GetTime() const override { return Time; }
    virtual FTimespan GetDuration() const override 
    { 
        return FTimespan::FromSeconds((double)GetFrames() / (double)SampleRate); 
    }

    // ~ IMediaPoolable interface
    virtual void InitializePoolable() override;
    virtual void ShutdownPoolable() override;
    virtual bool IsReadyForReuse() override;

private:
    TArray<float> PCMData;
    uint32 Channels;
    uint32 SampleRate;
    FTimespan Time;
};

class FHTML5MediaAudioSamplePool : public TMediaObjectPool<FHTML5MediaAudioSample> { };
#endif