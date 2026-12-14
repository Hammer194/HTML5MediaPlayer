#include "HTML5MediaPlayerModule.h"
#include "Misc/CoreDelegates.h"
#include "RenderingThread.h"

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

DEFINE_LOG_CATEGORY(LogHTML5MediaPlayer);
#define LOCTEXT_NAMESPACE "FUnrealHTMLPlayer"

bool FHTML5MediaPlayerModule::bIsChromium = false;

#if defined(__EMSCRIPTEN__)
EMSCRIPTEN_KEEPALIVE
extern "C" void UE_HMP_SetIsChromiumEngine(bool bIsChromiumEngine)
{
    FHTML5MediaPlayerModule::SetIsChromiumEngine(bIsChromiumEngine);
}
#endif

void FHTML5MediaPlayerModule::StartupModule()
{
    // register media player info
    auto MediaModule = FModuleManager::LoadModulePtr<IMediaModule>("Media");

    if (MediaModule != nullptr)
    {
        MediaModule->RegisterPlayerFactory(*Factory);
    }

#if defined(__EMSCRIPTEN__) && !UE_HMP_GLCTX_ON_BROWSER_UI_THREAD
    // register RT Worker listener on UI main thread
    MAIN_THREAD_ASYNC_EM_ASM(({
        window.UE_InstallRTWorkerListeners = function() {
            if (typeof PThread !== 'undefined' && PThread.runningWorkers) {
                PThread.runningWorkers.forEach(function(worker) {
                    if (!worker.__ue_rt_listener_installed) {
                        worker.__ue_rt_listener_installed = true;
                        worker.addEventListener('message', function(e) {
                            if (e.data&& e.data.type === 'UE_REGISTER_RT_WORKER') {
                                console.debug('[HTML5MediaPlayer] Successfully locked RT Worker:', worker);
                                window.UERenderThreadWorker = worker;
                            }
                        });
                    }
                });
            }
        };
        // execute immediately. we don't worry if the RT is created yet
        // because this code is works only when GT and RT is the same thread.
        window.UE_InstallRTWorkerListeners();
    }));
#endif

#if defined(__EMSCRIPTEN__)
    MAIN_THREAD_ASYNC_EM_ASM({
        var ua = navigator.userAgent;

        var isChromium = /Chrome|Chromium|Edg|OPR/i.test(ua) && !/Firefox|FxiOS/i.test(ua);

        var isSafari = /Safari/i.test(ua) && !/Chrome/i.test(ua);

        var result = (isChromium && !isSafari);
        // store result in global var
        window.UE_isChromiumEngine = result;

        if (Module._UE_HMP_SetIsChromiumEngine)
        {
            Module._UE_HMP_SetIsChromiumEngine(result);
            console.debug('[HTML5MediaPlayer] Chromium engine detected:', result);
        }
        else
        {
            console.error('[HTML5MediaPlayer] Failed to set Chromium engine:', result);
        }
    });
#endif

}

void FHTML5MediaPlayerModule::ShutdownModule()
{
    // unregister player factory
    auto MediaModule = FModuleManager::GetModulePtr<IMediaModule>("Media");

    if (MediaModule != nullptr)
    {
        MediaModule->UnregisterPlayerFactory(*Factory);
    }
}

void FHTML5MediaPlayerModule::TriggerRTHandshake()
{
#if defined(__EMSCRIPTEN__) && !UE_HMP_GLCTX_ON_BROWSER_UI_THREAD
    // this code should be executed on thread that has glctx
    ENQUEUE_RENDER_COMMAND(HTML5MediaPlayer_RegisterRTWorker)(
        [](FRHICommandListImmediate& RHICmdList)
        {
            EM_ASM(({
                console.debug('[HTML5MediaPlayer] Sending RT Worker registration request...');
                postMessage({ type: 'UE_REGISTER_RT_WORKER' });
            }));
        }
    );
#endif
}

bool FHTML5MediaPlayerModule::IsChromiumEngine()
{
    return bIsChromium;
}

void FHTML5MediaPlayerModule::SetIsChromiumEngine(bool InIsChromium)
{
    // do once flag
    static bool bIsSet = false;
    if (!bIsSet)
    {
        bIsChromium = InIsChromium;
        bIsSet = true;
    }
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FHTML5MediaPlayerModule, HTML5MediaPlayer)