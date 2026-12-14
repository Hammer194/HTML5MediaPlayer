#pragma once

#include "Modules/ModuleInterface.h"
#include "Modules/ModuleManager.h"
#include "IMediaModule.h"
#include "IMediaPlayerFactory.h"
#include "HTML5MediaFactory.h"

#if defined(__EMSCRIPTEN_PTHREADS__)
#define UE_HMP_GLCTX_ON_BROWSER_UI_THREAD PLATFORM_RHITHREAD_DEFAULT_BYPASS
#else
#define UE_HMP_GLCTX_ON_BROWSER_UI_THREAD 0
#endif

#if defined(__EMSCRIPTEN__)
#if UE_HMP_GLCTX_ON_BROWSER_UI_THREAD
// Glctx is in UI Thread
#define UE_EM_ASM_RUN_ON_GLCTX_THREAD(code, ...) MAIN_THREAD_ASYNC_EM_ASM(code, ##__VA_ARGS__)
#else
// Glctx is in Render Thread(Game Thread)
#define UE_EM_ASM_RUN_ON_GLCTX_THREAD(code, ...) EM_ASM(code, ##__VA_ARGS__)
#endif
#else
#define UE_EM_ASM_RUN_ON_GLCTX_THREAD(code, ...)
#endif

DECLARE_LOG_CATEGORY_EXTERN(LogHTML5MediaPlayer, Log, All);

class FHTML5MediaPlayerModule : public IModuleInterface
{
public:
    virtual void StartupModule() override;

    virtual void ShutdownModule() override;

    void TriggerRTHandshake();

    static FHTML5MediaPlayerModule* Get()
    {
        return FModuleManager::GetModulePtr<FHTML5MediaPlayerModule>(TEXT("HTML5MediaPlayer"));
    }

    // is running in chromium engine
    static bool IsChromiumEngine();
    static void SetIsChromiumEngine(bool InIsChromium);

private:
    TSharedPtr<IMediaPlayerFactory> Factory = MakeShared<FHTML5MediaFactory>();

    static bool bIsChromium;
};