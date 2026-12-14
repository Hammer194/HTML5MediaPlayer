#include "HTML5MediaSoundComponent.h"

#include "Misc/ScopeLock.h"

UHTML5MediaSoundComponent::UHTML5MediaSoundComponent(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
}
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
bool UHTML5MediaSoundComponent::Init(int32& SampleRate)
{
    if (!Super::Init(SampleRate))
    {
        return false;
    }

    // Super::Init() sets NumChannels according to Channels.
    LegacySampleRate = SampleRate;

    // Create the generator in advance instead of allocating it
    // on the first audio callback.
    GetOrCreateLegacyGenerator();

    return true;
}

ISoundGeneratorPtr UHTML5MediaSoundComponent::GetOrCreateLegacyGenerator()
{
    FScopeLock Lock(&LegacyGeneratorCriticalSection);

    if (!LegacySoundGenerator.IsValid())
    {
        if (LegacySampleRate <= 0 || NumChannels <= 0)
        {
            return nullptr;
        }

        FSoundGeneratorInitParams Params;

        Params.SampleRate = static_cast<float>(LegacySampleRate);
        Params.NumChannels = NumChannels;

        /*
         * Important:
         *
         * This calls UMediaSoundComponent::CreateSoundGenerator().
         *
         * In UE5.3, that function creates FMediaSoundGenerator and assigns it to the parent's MediaSoundGenerator.
         * Therefore UMediaSoundComponent::UpdatePlayer() can continue updating its SampleQueue normally.
         */
        LegacySoundGenerator = CreateSoundGenerator(Params);

        if (!LegacySoundGenerator.IsValid())
        {
            UE_LOG(LogTemp, Warning, TEXT("HTML5MediaSoundComponent: Failed to create MediaSoundGenerator."));
        }
    }

    return LegacySoundGenerator;
}

void UHTML5MediaSoundComponent::OnBeginGenerate()
{
    Super::OnBeginGenerate();

    // Also handles restarting after Deactivate().
    GetOrCreateLegacyGenerator();
}

int32 UHTML5MediaSoundComponent::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
    if (OutAudio == nullptr || NumSamples <= 0)
    {
        return 0;
    }

    // FMediaSoundGenerator can return NumSamples without writing
    // anything when no media samples are available.
    // Always initialize the output to silence first.
    FMemory::Memzero(OutAudio, NumSamples * sizeof(float));

    ISoundGeneratorPtr Generator = GetOrCreateLegacyGenerator();

    if (!Generator.IsValid())
    {
        // The requested samples are valid silence.
        return NumSamples;
    }

    const int32 GeneratedSamples = Generator->OnGenerateAudio(OutAudio, NumSamples);

    // Keep the remaining samples silent if the generator
    // returns fewer samples than requested.
    const int32 ClampedSamples = FMath::Clamp(GeneratedSamples, 0, NumSamples);

    if (ClampedSamples < NumSamples)
    {
        FMemory::Memzero(OutAudio + ClampedSamples, (NumSamples - ClampedSamples) * sizeof(float));
    }

    // Return a complete buffer, including any silent tail.
    return NumSamples;
}

void UHTML5MediaSoundComponent::ResetLegacyGenerator()
{
    FScopeLock Lock(&LegacyGeneratorCriticalSection);

    LegacySoundGenerator.Reset();
}

void UHTML5MediaSoundComponent::Deactivate()
{
    // Parent Deactivate() resets its SampleQueue and
    // MediaSoundGenerator members.
    Super::Deactivate();

    // Release our additional shared reference as well.
    ResetLegacyGenerator();
}

void UHTML5MediaSoundComponent::OnUnregister()
{
    Super::OnUnregister();

    ResetLegacyGenerator();
}
#endif