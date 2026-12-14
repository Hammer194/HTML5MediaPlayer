#pragma once

#include "CoreMinimal.h"
#include "IMediaTextureSample.h"
#include "IMediaTextureSampleConverter.h"
#include "MediaObjectPool.h"

#if WITH_ENGINE
#include "RHI.h"
#include "RHIResources.h"
#endif

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

/**
 * Web Media Texture Sample
 */
class FHTML5MediaTextureSample
    : public IMediaTextureSample
    , public IMediaTextureSampleConverter
    , public IMediaPoolable
{
public:
    FHTML5MediaTextureSample();
    virtual ~FHTML5MediaTextureSample() override = default;

    void Initialize(int32 InPlayerId, uint32 InWidth, uint32 InHeight, FTimespan InTime = FTimespan::Zero());
    void SetVideoTexture(FTexture2DRHIRef InTexture);

    // =========================================================================
    // IMediaTextureSample interface
    // =========================================================================

    virtual const void* GetBuffer() override { return nullptr; }
    virtual FIntPoint GetDim() const override { return Dim; }
    virtual FTimespan GetDuration() const override { return FTimespan::Zero(); }
    virtual EMediaTextureSampleFormat GetFormat() const override { return EMediaTextureSampleFormat::CharRGBA; }
    virtual FIntPoint GetOutputDim() const override { return Dim; }
    virtual uint32 GetStride() const override { return Dim.X * 4; }

#if WITH_ENGINE
    virtual FRHITexture* GetTexture() const override { return VideoTextureRHI; }

    virtual IMediaTextureSampleConverter* GetMediaTextureSampleConverter() override
    {
        return this;
    }

    // =========================================================================
    // IMediaTextureSampleConverter interface 
    // =========================================================================

    virtual bool Convert(FTexture2DRHIRef& InDstTexture, const FConversionHints& Hints) override;
#endif // WITH_ENGINE
    virtual uint32 GetConverterInfoFlags() const override
    {
        return VideoTextureRHI.IsValid() ? ConverterInfoFlags_WillCreateOutputTexture : ConverterInfoFlags_Default;
    }

    virtual FMediaTimeStamp GetTime() const override { return FMediaTimeStamp(Time); }
    virtual bool IsCacheable() const override { return false; }
    virtual bool IsOutputSrgb() const override { return true; }

    // ~ IMediaPoolable interface
    virtual void InitializePoolable() override;
    virtual void ShutdownPoolable() override;
    virtual bool IsReadyForReuse() override;

    static FTexture2DRHIRef CreateVideoTexture(uint32 InWidth, uint32 InHeight, uint32& OutTextureHandle);

private:
    int32 PlayerId;
    FIntPoint Dim;
    FTimespan Time;

    FTexture2DRHIRef VideoTextureRHI;
};

class FHTML5MediaTextureSamplePool : public TMediaObjectPool<FHTML5MediaTextureSample> { };