#pragma once

#include "CoreMinimal.h"
#include "IMediaPlayer.h"
#include "IMediaControls.h"
#include "IMediaTracks.h"
#include "IMediaSamples.h"
#include "IMediaCache.h"
#include "IMediaView.h"
#include "IMediaEventSink.h"
#include "Containers/Queue.h"
#include "Async/Async.h"
#include <string>
#include <atomic>
#include "HAL/ThreadSafeBool.h"
#include "RHIResources.h"

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#include <emscripten/html5.h>
#endif

// Enable audio implementation(play audio via UMediaSoundComponent), Otherwise play 2d audio by video element
#ifndef WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
#define WITH_HTML5MEDIAPLAYER_AUDIO_IMPL 0
#endif

#define HTML5_MEDIA_PLAYER_PLUGIN_GUID FGuid(0xA3B8C12D, 0x94E54F10, 0xB28C73F9, 0xE41A0625)

class FHTML5MediaTextureSample;

using FHTML5MediaPlayerPtr = TSharedPtr<class FHTML5MediaPlayer, ESPMode::ThreadSafe>;
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
using FHTML5MediaAudioSamplePtr = TSharedPtr<class FHTML5MediaAudioSample, ESPMode::ThreadSafe>;
#endif

/**
 * H5 Player
 */
class FHTML5MediaPlayer
    : public IMediaPlayer
    , public IMediaControls
    , public IMediaTracks
    , public IMediaSamples
    , public IMediaCache
    , public IMediaView
    , public TSharedFromThis<FHTML5MediaPlayer, ESPMode::ThreadSafe>
{
public:
    FHTML5MediaPlayer(IMediaEventSink& InEventSink);
    virtual ~FHTML5MediaPlayer() override;

    // =========================================================================
    // IMediaPlayer interface
    // =========================================================================

    virtual void Close() override;
    virtual IMediaCache& GetCache() override { return *this; }
    virtual IMediaControls& GetControls() override { return *this; }
    virtual FString GetInfo() const override { return TEXT("HTML5 Web Video Player Plugin"); }
    virtual FGuid GetPlayerPluginGUID() const override { return HTML5_MEDIA_PLAYER_PLUGIN_GUID; }
    virtual IMediaSamples& GetSamples() override { return *this; }
    virtual FString GetStats() const override { return FString(); }
    virtual IMediaTracks& GetTracks() override { return *this; }
    virtual FString GetUrl() const override { return CurrentUrl; }
    virtual IMediaView& GetView() override { return *this; }
    virtual bool GetPlayerFeatureFlag(EFeatureFlag flag) const override;
    virtual bool SetNativeVolume(float Volume) override;

    virtual bool Open(const FString& Url, const IMediaOptions* Options) override;
    virtual bool Open(const TSharedRef<FArchive, ESPMode::ThreadSafe>& Archive, const FString& OriginalUrl, const IMediaOptions* Options) override { return false; }

    virtual void TickFetch(FTimespan DeltaTime, FTimespan Timecode) override;

    // =========================================================================
    // IMediaControls interface
    // =========================================================================

    virtual bool CanControl(EMediaControl Control) const override { return true; }
    virtual EMediaState GetState() const override { return CurrentState; }
    virtual EMediaStatus GetStatus() const override { return EMediaStatus::None; }
    virtual FTimespan GetTime() const override { return CurrentTime; }
    virtual FTimespan GetDuration() const override { return Duration; }
    virtual float GetRate() const override { return bIsPlaying ? CurrentRate : 0.0f; }
    virtual bool IsLooping() const override { return bLooping; }
    virtual bool Seek(const FTimespan& Time) override;
    virtual bool SetLooping(bool Looping) override;
    virtual bool SetRate(float Rate) override;

    virtual TRangeSet<float> GetSupportedRates(EMediaRateThinning Thinning) const override
    {
        TRangeSet<float> Result;
        Result.Add(TRange<float>(1.0f));
        return Result;
    }

    // =========================================================================
    // IMediaTracks interface
    // =========================================================================

    virtual int32 GetNumTracks(EMediaTrackType TrackType) const override
    {
        if (TrackType == EMediaTrackType::Video)
            return 1;
        else if (TrackType == EMediaTrackType::Audio)
        {
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
            return 1;
#else
            return 0;
#endif
        }
        return 0;
    }

    virtual int32 GetNumTrackFormats(EMediaTrackType TrackType, int32 TrackIndex) const override
    {
        return ((TrackType == EMediaTrackType::Video || TrackType == EMediaTrackType::Audio) && TrackIndex == 0) ? 1 : 0;
    }

    virtual int32 GetSelectedTrack(EMediaTrackType TrackType) const override
    {
        if (TrackType == EMediaTrackType::Video)
            return 0;
        else if (TrackType == EMediaTrackType::Audio)
        {
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
            return 0;
#else
            return INDEX_NONE;
#endif
        }
        return INDEX_NONE;
    }

    virtual FText GetTrackDisplayName(EMediaTrackType TrackType, int32 TrackIndex) const override
    {
        if (TrackIndex == 0)
        {
            if (TrackType == EMediaTrackType::Video) return FText::FromString(TEXT("Web Video Track"));
            if (TrackType == EMediaTrackType::Audio) return FText::FromString(TEXT("Web Audio Track"));
        }
        return FText::GetEmpty();
    }

    virtual int32 GetTrackFormat(EMediaTrackType TrackType, int32 TrackIndex) const override
    {
        return 0;
    }

    virtual FString GetTrackLanguage(EMediaTrackType TrackType, int32 TrackIndex) const override
    {
        return TEXT("und");
    }

    virtual FString GetTrackName(EMediaTrackType TrackType, int32 TrackIndex) const override
    {
        if (TrackIndex == 0)
        {
            if (TrackType == EMediaTrackType::Video) return TEXT("VideoTrack");
            if (TrackType == EMediaTrackType::Audio) return TEXT("AudioTrack");
        }
        return FString();
    }

    virtual bool SelectTrack(EMediaTrackType TrackType, int32 TrackIndex) override
    {
        if (TrackIndex != 0)
            return false;

        if (TrackType == EMediaTrackType::Video)
            return true;
        else if (TrackType == EMediaTrackType::Audio)
        {
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
            return true;
#else
            return false;
#endif
        }
        return false;
    }

    virtual bool GetAudioTrackFormat(int32 TrackIndex, int32 FormatIndex, FMediaAudioTrackFormat& OutFormat) const override
    {
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
        if (TrackIndex == 0 && FormatIndex == 0)
        {
            OutFormat.BitsPerSample = 32;      // Float32 PCM
            OutFormat.NumChannels = 2;         // 2 channels by default
            OutFormat.SampleRate = 48000;      // Default sample rate for WebAudio/Standard H5: 48 kHz
            OutFormat.TypeName = TEXT("PCM (Float32)");
            return true;
        }
#endif
        return false;
    }

    virtual bool GetVideoTrackFormat(int32 TrackIndex, int32 FormatIndex, FMediaVideoTrackFormat& OutFormat) const override
    {
        if (TrackIndex == 0 && FormatIndex == 0)
        {
            OutFormat.Dim = FIntPoint(1280, 720);
            OutFormat.FrameRate = 30.0f;
            OutFormat.FrameRates = TRange<float>(1.0f, 60.0f);
            OutFormat.TypeName = TEXT("H264/VP9");
            return true;
        }
        return false;
    }

    virtual bool SetTrackFormat(EMediaTrackType TrackType, int32 TrackIndex, int32 FormatIndex) override
    {
        return (TrackType == EMediaTrackType::Video && TrackIndex == 0 && FormatIndex == 0);
    }

    // =========================================================================
    // IMediaSamples interface
    // =========================================================================

    virtual bool FetchAudio(TRange<FTimespan> TimeRange, TSharedPtr<IMediaAudioSample, ESPMode::ThreadSafe>& OutSample) override;
    virtual bool FetchVideo(TRange<FTimespan> TimeRange, TSharedPtr<IMediaTextureSample, ESPMode::ThreadSafe>& OutSample) override;
    virtual bool FetchVideo(TRange<FMediaTimeStamp> TimeRange, TSharedPtr<IMediaTextureSample, ESPMode::ThreadSafe>& OutSample) override;
    virtual bool PeekVideoSampleTime(FMediaTimeStamp& TimeStamp) override;
    virtual void FlushSamples() override 
    { 
        // clear video Sample
        CurrentSample.Reset();

#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
        // flush audio queue
        AudioQueue.Empty();
        TotalAudioFramesPushed = 0;
        bNeedsAudioReanchor = true;
#endif

    }

protected:
    // call from WebBrowser UIThread
    void BroadcastMediaEvent_WebUIThread(EMediaEvent Event);

    void ExecuteOnGameThread_WebUIThread(TUniqueFunction<void()> Function);

private:
    IMediaEventSink& EventSink;
    FString CurrentUrl;
    uint32 PlayerId;

    std::string Utf8CurrentUrl;

    EMediaState CurrentState = EMediaState::Closed;
    FTimespan CurrentTime = FTimespan::Zero();
    FTimespan Duration = FTimespan::Zero();
    bool bIsPlaying = false;
    bool bLooping = false;
    float CurrentRate = 1.0f;
    TOptional<float> PendingRate;

    int32 Width = 1280;
    int32 Height = 720;

    TSharedPtr<FHTML5MediaTextureSample, ESPMode::ThreadSafe> CurrentSample;
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
    FThreadSafeBool bNeedsAudioReanchor = false;
    FThreadSafeBool bPreCacheAudioBuffer = true;
    TArray<FHTML5MediaAudioSamplePtr> PreCacheAudioBuffer;

    TQueue<FHTML5MediaAudioSamplePtr, EQueueMode::Mpsc> AudioQueue;
    // Cumulative frames/time pushed into the queue so far (used to compute smoothed timestamps)
    int64 TotalAudioFramesPushed = 0;

    /** for audio sync */
    std::atomic<double> ReanchorVideoTimeSeconds;

    // pooling
    TUniquePtr<class FHTML5MediaAudioSamplePool> AudioSamplePool;
#endif
    TUniquePtr<class FHTML5MediaTextureSamplePool> TextureSamplePool;

private:
    static constexpr uint32 kInvalidPlayerId = 0;
    static uint32 PlayerIdCounter;
    // Static player registry (supports multiple instances)
    static TMap<uint32, FHTML5MediaPlayerPtr> ActivePlayerMap;
    static FCriticalSection PlayerMapLock;

    /** video time from js */
    std::atomic<double> LatestVideoTimeSeconds;

    FTexture2DRHIRef VideoTextureRHI;

#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
    const bool bEnableAudioImpl = true;
#else
    const bool bEnableAudioImpl = false;
#endif

protected:
    static void RegisterPlayer(uint32 InId, FHTML5MediaPlayerPtr InPlayer);
    static void UnregisterPlayer(uint32 InId);
public:
    static FHTML5MediaPlayerPtr FindPlayer(uint32 InId);
    static TMap<uint32, FHTML5MediaPlayerPtr> GetActivePlayerMap();

#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
    // Write PCM data to the current instance's queue
    void EnqueueAudioPCM(const float* LeftPCM, const float* RightPCM, int32 NumSamples, int32 Channels, int32 SampleRate, double AudioTime);
#endif
    void HandleMediaOpened(bool bSuccess, int32 InWidth, int32 InHeight, double InDurationSeconds);
    void SetLatestVideoTime(double InTime);
    void HandleSeekCompleted(double NewTimeSeconds);
    void NotifyPlayerPaused(double InCurrentTimeSeconds);
    void NotifyPlayerResumed(double InCurrentTimeSeconds);
    void HandlePlaybackEnded();

};