#pragma once

#include "CoreMinimal.h"
#include "MediaSource.h"
#include "BaseMediaSource.h"
#include "HTML5MediaSource.generated.h"

UCLASS(BlueprintType)
class HTML5MEDIAPLAYER_API UHTML5MediaSource : public UBaseMediaSource
{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="HTML5 Media")
    FString FilePath;

    virtual FString GetUrl() const override
    {
        // Return the file path directly, without adding the file:// prefix
        return FilePath;
    }

    virtual bool Validate() const override
    {
        // Return true directly on the HTML5 platform without checking whether the file exists,
        // because files are packed into .data and FPaths::FileExists is unreliable
        return !FilePath.IsEmpty();
    }
};