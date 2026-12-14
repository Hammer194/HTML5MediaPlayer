#pragma once

#include "CoreMinimal.h"
#include "MediaSoundComponent.h"
#include "Sound/SoundGenerator.h"
#include "HAL/CriticalSection.h"

#include "HTML5MediaSoundComponent.generated.h"

/**
 * MediaSoundComponent with legacy Synth PCM generation support.
 *
 * Intended for legacy audio devices such as ALAudio.
 * Uses UE5's FMediaSoundGenerator internally.
 */
UCLASS(ClassGroup = Media, meta = (BlueprintSpawnableComponent))
class HTML5MEDIAPLAYER_API UHTML5MediaSoundComponent : public UMediaSoundComponent
{
    GENERATED_BODY()

public:
    explicit UHTML5MediaSoundComponent(const FObjectInitializer& ObjectInitializer);
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
    virtual void Deactivate() override;
    virtual void OnUnregister() override;

protected:

    // Legacy USynthComponent audio generation path.
    virtual bool Init(int32& SampleRate) override;

    virtual void OnBeginGenerate() override;

    virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;

private:

    /**
     * Creates the UE5 MediaSound generator if it doesn't exist. The returned shared
     * pointer keeps the generator alive while the legacy audio callback is using it.
     */
    ISoundGeneratorPtr GetOrCreateLegacyGenerator();

    void ResetLegacyGenerator();

private:

    FCriticalSection LegacyGeneratorCriticalSection;

    ISoundGeneratorPtr LegacySoundGenerator;

    int32 LegacySampleRate = 0;
#endif
};