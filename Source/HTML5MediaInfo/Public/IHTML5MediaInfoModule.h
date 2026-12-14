// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once
#include "Runtime/Launch/Resources/Version.h"

#if ENGINE_MAJOR_VERSION < 5 || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION <= 2)
#define HTML5_USE_LEGACY_MEDIA_INFO 1
#else    
#define HTML5_USE_LEGACY_MEDIA_INFO 0 // UE5.3+
#endif

#if HTML5_USE_LEGACY_MEDIA_INFO
#include "IMediaInfo.h"

DECLARE_LOG_CATEGORY_EXTERN(LogHTML5MediaInfo, Log, All);

/**
 * Interface for the HTML5 Media Info module.
 * This module registers HTML5 platform with the Media module.
 */
class IHTML5MediaInfoModule : public IMediaInfo
{
public:
    virtual ~IHTML5MediaInfoModule() { }

    /**
     * Initialize the module with the given Media module.
     *
     * @param MediaModule The Media module to register with.
     */
    virtual void Initialize(IMediaModule* MediaModule) = 0;
};
#endif