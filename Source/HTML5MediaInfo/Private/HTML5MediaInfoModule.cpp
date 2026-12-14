// Copyright Epic Games, Inc. All Rights Reserved.

#include "IHTML5MediaInfoModule.h"
#include "Modules/ModuleManager.h"

#define LOCTEXT_NAMESPACE "HTML5MediaInfoModule"

#if HTML5_USE_LEGACY_MEDIA_INFO
#include "CoreTypes.h"
#include "IMediaModule.h"
#include "Misc/Guid.h"

DEFINE_LOG_CATEGORY(LogHTML5MediaInfo);


// ----------------------------------------------------------------------------------------------

/**
 * Implements the HTML5 Media Info module.
 */
class FHTML5MediaInfoModule : public IHTML5MediaInfoModule
{
public:
    //~ IMediaInfo interface
    virtual void Initialize(IMediaModule* MediaModule) override
    {
        if (!MediaModule)
        {
            UE_LOG(LogHTML5MediaInfo, Warning, TEXT("HTML5MediaInfoModule: MediaModule is null, cannot register platform"));
            return;
        }

        FGuid ExistingGuid = MediaModule->GetPlatformGuid(TEXT("HTML5"));
        if (ExistingGuid.IsValid())
        {
            UE_LOG(LogHTML5MediaInfo, Log, TEXT("HTML5MediaInfoModule: HTML5 platform already registered with GUID: %s"),
                *ExistingGuid.ToString());
            return;
        }

        const FGuid HTML5PlatformGuid(0x8a5b8c1d, 0x3e2f4a6b, 0x9c7d8e2f, 0x1a3b5c7d);
        MediaModule->RegisterPlatform(TEXT("HTML5"), HTML5PlatformGuid, this);

        FGuid VerifyGuid = MediaModule->GetPlatformGuid(TEXT("HTML5"));
        if (VerifyGuid.IsValid() && VerifyGuid == HTML5PlatformGuid)
        {
            UE_LOG(LogHTML5MediaInfo, Log, TEXT("HTML5MediaInfoModule: HTML5 platform registered successfully with GUID: %s"),
                *VerifyGuid.ToString());
        }
        else
        {
            UE_LOG(LogHTML5MediaInfo, Error, TEXT("HTML5MediaInfoModule: Failed to register HTML5 platform!"));
        }
    }
    //~ IMediaInfo interface
    
};

#else
class FHTML5MediaInfoModule : public IModuleInterface
{
};

#endif

IMPLEMENT_MODULE(FHTML5MediaInfoModule, HTML5MediaInfo);

#undef LOCTEXT_NAMESPACE