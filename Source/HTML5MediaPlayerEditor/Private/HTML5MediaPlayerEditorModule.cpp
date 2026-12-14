#include "Modules/ModuleInterface.h"
#include "Modules/ModuleManager.h"
#include "IMediaModule.h"
#include "IMediaPlayerFactory.h"
#include "HTML5MediaFactory.h"

#define LOCTEXT_NAMESPACE "FUnrealHTML5MediaPlayerEditorModule"

class FUnrealHTML5MediaPlayerEditorModule : public IModuleInterface
{
    void StartupModule() override
    {
    }

    void ShutdownModule() override
    {
    }

};

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUnrealHTML5MediaPlayerEditorModule, HTML5MediaPlayerEditor)