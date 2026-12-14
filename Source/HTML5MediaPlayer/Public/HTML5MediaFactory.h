#pragma once

#include "IMediaPlayerFactory.h"
#include "HTML5MediaPlayer.h"

class FHTML5MediaFactory : public IMediaPlayerFactory
{

public:
    FHTML5MediaFactory()
    {
    }

    virtual bool CanPlayUrl(const FString& Url, const IMediaOptions* Options, TArray<FText>* OutWarnings, TArray<FText>* OutErrors) const override
    {
#if defined(__EMSCRIPTEN__)
        return Url.StartsWith(TEXT("http://")) ||
            Url.StartsWith(TEXT("https://")) ||
            Url.StartsWith(TEXT("./")) ||
            Url.StartsWith(TEXT("/")) ||
            Url.StartsWith(TEXT("file://"));
#else
        return false;
#endif
    }

    virtual TSharedPtr<IMediaPlayer, ESPMode::ThreadSafe> CreatePlayer(IMediaEventSink& EventSink) override
    {
        return MakeShared<FHTML5MediaPlayer, ESPMode::ThreadSafe>(EventSink);
    }

    virtual FText GetDisplayName() const override
    {
        return NSLOCTEXT("HTML5Media", "DisplayName", "HTML5 Player");
    }

    virtual FName GetPlayerName() const override
    {
        static FName PlayerName(TEXT("HTML5MediaPlayer"));
        return PlayerName;
    }

    virtual FGuid GetPlayerPluginGUID() const override
    {
        return HTML5_MEDIA_PLAYER_PLUGIN_GUID;
    }

    virtual const TArray<FString>& GetSupportedPlatforms() const override
    {
        static TArray<FString> SupportedPlatforms = { TEXT("HTML5") };
        return SupportedPlatforms;
    }

    virtual bool SupportsFeature(EMediaFeature Feature) const override
    {
        switch (Feature)
        {
        case EMediaFeature::VideoSamples:
        case EMediaFeature::VideoTracks:
            return true;

        case EMediaFeature::AudioSamples:
        case EMediaFeature::AudioTracks:
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
            return true;
#else
            return false;
#endif

        case EMediaFeature::CaptionTracks:
        case EMediaFeature::SubtitleTracks:
            return false;

        default:
            return false;
        }
    }
};