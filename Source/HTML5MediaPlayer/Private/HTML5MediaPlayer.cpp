#include "HTML5MediaPlayer.h"
#include "IMediaOptions.h"
#include "Misc/Guid.h"
#include "HTML5MediaAudioSample.h"
#include "HTML5MediaTextureSample.h"
#include "Async/Async.h"
#include "RenderingThread.h"
#include "HTML5MediaPlayerModule.h"

#ifdef __EMSCRIPTEN__
extern "C" {
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
EMSCRIPTEN_KEEPALIVE
void UE_HMP_PushAudioPCMData(uint32 InPlayerId, const float* LeftPCM, const float* RightPCM, int32 NumSamples, int32 Channels, int32 SampleRate, double Time)
{
    if (!LeftPCM || NumSamples <= 0)
    {
        return;
    }

    auto Player = FHTML5MediaPlayer::FindPlayer(InPlayerId);
    if (Player.IsValid())
    {
        Player->EnqueueAudioPCM(LeftPCM, RightPCM, NumSamples, Channels, SampleRate, Time);
    }
    else
    {
        UE_LOG(LogHTML5MediaPlayer, Warning, TEXT("UE_HMP_PushAudioPCMData: VideoId not found: %d"), InPlayerId);
    }
}
#endif

// function for javascript to call
EMSCRIPTEN_KEEPALIVE
void UE_HMP_OnMediaOpened(uint32 InPlayerId, bool bSuccess, int32 Width, int32 Height, double DurationSeconds)
{
    auto Player = FHTML5MediaPlayer::FindPlayer(InPlayerId);
    if (Player.IsValid())
    {
        Player->HandleMediaOpened(bSuccess, Width, Height, DurationSeconds);
    }
    else
    {
        UE_LOG(LogHTML5MediaPlayer, Warning, TEXT("UE_HMP_OnMediaOpened: VideoId not found: %d"), InPlayerId);
    }
}

EMSCRIPTEN_KEEPALIVE
void UE_HMP_OnMediaTimeUpdated(uint32 InPlayerId, double CurrentTimeSeconds)
{
    auto Player = FHTML5MediaPlayer::FindPlayer(InPlayerId);
    if (Player.IsValid())
    {
        Player->SetLatestVideoTime(CurrentTimeSeconds);
    }
}

EMSCRIPTEN_KEEPALIVE
void UE_HMP_OnSeekCompleted(int32 PlayerId, double NewTimeSeconds)
{
    auto Player = FHTML5MediaPlayer::FindPlayer(PlayerId);
    if (Player.IsValid())
    {
        Player->HandleSeekCompleted(NewTimeSeconds);
    }
}

EMSCRIPTEN_KEEPALIVE
void UE_HMP_OnMediaPaused(uint32 InPlayerId, double CurrentTimeSeconds)
{
    auto Player = FHTML5MediaPlayer::FindPlayer(InPlayerId);
    if (Player.IsValid())
    {
        Player->NotifyPlayerPaused(CurrentTimeSeconds);
    }
}

EMSCRIPTEN_KEEPALIVE
void UE_HMP_OnMediaResumed(uint32 InPlayerId, double CurrentTimeSeconds)
{
    auto Player = FHTML5MediaPlayer::FindPlayer(InPlayerId);
    if (Player.IsValid())
    {
        Player->NotifyPlayerResumed(CurrentTimeSeconds);
    }
}

EMSCRIPTEN_KEEPALIVE
void UE_HMP_OnMediaEnded(uint32 InPlayerId)
{
    FHTML5MediaPlayerPtr Player = FHTML5MediaPlayer::FindPlayer(InPlayerId);
    if (Player.IsValid())
    {
        Player->HandlePlaybackEnded();
    }
}

}
#endif

uint32 FHTML5MediaPlayer::PlayerIdCounter = kInvalidPlayerId;

FHTML5MediaPlayer::FHTML5MediaPlayer(IMediaEventSink& InEventSink)
    : EventSink(InEventSink)
    , PlayerId(kInvalidPlayerId)
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
    , AudioSamplePool(MakeUnique<FHTML5MediaAudioSamplePool>())
#endif
    , TextureSamplePool(MakeUnique<FHTML5MediaTextureSamplePool>())
{
    LatestVideoTimeSeconds.store(0);
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
    ReanchorVideoTimeSeconds.store(0);
    // resverse default pool size
    AudioSamplePool->Reset(8);
#endif
    TextureSamplePool->Reset(3);
}

FHTML5MediaPlayer::~FHTML5MediaPlayer()
{
    Close();
}

void FHTML5MediaPlayer::Close()
{
    if (CurrentState == EMediaState::Closed)
    {
        return;
    }

    FHTML5MediaPlayer::UnregisterPlayer(PlayerId);

#if defined(__EMSCRIPTEN__)
    MAIN_THREAD_EM_ASM(({
        var vId = $0;
        if (window.UEVideos && window.UEVideos[vId]) {
            var v = window.UEVideos[vId];

            // Stop audio callbacks
            if (v.ueAudioNodes) {
                v.ueAudioNodes.processor.onaudioprocess = null;
                v.ueAudioNodes.source.disconnect();
                v.ueAudioNodes.processor.disconnect();
                v.ueAudioNodes.silentGain.disconnect();
                delete v.ueAudioNodes;
            }

            if (v.ueAudioWasmPtr && Module._free) {
                Module._free(v.ueAudioWasmPtr);
                v.ueAudioWasmPtr = null;
            }

            // stop video
            v.pause();
            v.removeAttribute('src');
            v.load();

            if (v.parentNode) {
                v.parentNode.removeChild(v);
            }

            delete window.UEVideos[vId];
            delete window.UEVideoStates[vId];
        }
    }), PlayerId);
#endif

    auto LocalPlayerId = PlayerId;
#if defined(__EMSCRIPTEN__)
    // running on glctx thread
    UE_EM_ASM_RUN_ON_GLCTX_THREAD(({
        var vId = $0;
        if (self.UEVideoFrames && self.UEVideoFrames[vId]) {
            var frame = self.UEVideoFrames[vId];
            delete self.UEVideoFrames[vId];
            if (frame&& typeof frame.close === 'function') {
                frame.close(); // VideoFrame / ImageBitmap
            }
        }
    }), LocalPlayerId);
#endif

    CurrentState = EMediaState::Closed;
    CurrentSample.Reset();
    EventSink.ReceiveMediaEvent(EMediaEvent::MediaClosed);
}

bool FHTML5MediaPlayer::GetPlayerFeatureFlag(EFeatureFlag flag) const
{
    // v1
    return false;
}

bool FHTML5MediaPlayer::SetNativeVolume(float Volume)
{
#if !WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
    float ClampedVolume = FMath::Clamp(Volume, 0.0f, 1.0f);
#if defined(__EMSCRIPTEN__)
    MAIN_THREAD_ASYNC_EM_ASM({
        var playerId = $0;
        var vol = $1;

        if (window.UEVideos && window.UEVideos[playerId]) {
            var video = window.UEVideos[playerId];
            video.volume = vol;

            // toggle mute when volume is nearly zero
            video.muted = (vol <= 0.0001);
        }
        }, PlayerId, ClampedVolume);
    return true;
#endif
#endif
    return false;
}

bool FHTML5MediaPlayer::Open(const FString& Url, const IMediaOptions* Options)
{
    Close();

    CurrentUrl = Url;
    if (Url.StartsWith(TEXT("file://")))
    {
        CurrentUrl = Url.RightChop(7);
    }
    
    if (PlayerId == kInvalidPlayerId)
    {
        PlayerId = ++PlayerIdCounter;
        if (PlayerId == kInvalidPlayerId) PlayerId = ++PlayerIdCounter;
    }
    CurrentState = EMediaState::Preparing;

    static bool bIsRegisterRTWorker = false;
    if (!bIsRegisterRTWorker)
    {
        auto Module = FHTML5MediaPlayerModule::Get();
        if (Module)
        {
            Module->TriggerRTHandshake();
            bIsRegisterRTWorker = true;
        }
        else
        {
            UE_LOG(LogHTML5MediaPlayer, Warning, TEXT("FHTML5MediaPlayer: Failed to TriggerRTHandshake"));
        }
    }

#if defined(__EMSCRIPTEN__)
    Utf8CurrentUrl = TCHAR_TO_UTF8(*CurrentUrl);

    // running on Worker thread(UE render thread) that the glctx is valid
    // NOTE: This code works only under the following conditions: pthread is disabled, or GT and RT are the same thread.
    // if RT is dedicated thread, and RT ownes the glctx, it will not fire the message listener.
#if !UE_HMP_GLCTX_ON_BROWSER_UI_THREAD
    ENQUEUE_RENDER_COMMAND(FHTML5MediaPlayer_InitWorkerListener)(
        [this](FRHICommandListImmediate& RHICmdList)
        {
            UE_LOG(LogHTML5MediaPlayer, Verbose, TEXT("FHTML5MediaPlayer: InitWorkerListener threadId:%d"), FPlatformTLS::GetCurrentThreadId());
            EM_ASM(({
                if (!self.UEVideoFrames) {
                    console.debug('[HTML5MediaPlayer] Initializing global UEVideoFrames message listener');
                    self.UEVideoFrames = {};
                    self.addEventListener('message', function(e) {
                        if (e.data&& e.data.type === 'UE_VIDEO_FRAME') {
                            var vId = e.data.id;

                            if (self.UEVideoFrames[vId]) {
                                var old = self.UEVideoFrames[vId];
                                if (old&& typeof old.close === 'function') {
                                    old.close();
                                }
                            }
                            self.UEVideoFrames[vId] = e.data.frame;
                            if (Module._UE_HMP_OnMediaTimeUpdated)
                            {
                                Module._UE_HMP_OnMediaTimeUpdated(vId, e.data.time);
                            }
                        }
                    });
                }
            }));
        }
    );
#endif

// Video frames are always produced on UIT(Browser UI Thread)
// ST(Single-threaded): GLCtx/WgpuDevice runs on GT/RT/UIT -> no need to send frame to rt
// MT(Multi-threaded): 
//  UseOffscreenCanvas enabled:  GLCtx/WgpuDevice runs on RT(Worker) -> need to send frame to rt
//  UseOffscreenCanvas disabled: 
//      WebGL:  GLCtx runs on UIT -> no need to send frame to rt
//      WebGPU: Device runs on RT(worker) -> need to send frame to rt (??? untested)
// NOTE: MT + UseOffscreenCanvas disabled  is not working properly in UE
    bool bSendFrameToRT = false;
#if defined(__EMSCRIPTEN_PTHREADS__)
#if !PLATFORM_RHITHREAD_DEFAULT_BYPASS // PLATFORM_RHITHREAD_DEFAULT_BYPASS=1 means UseOffscreenCanvas is disabled. 
    bSendFrameToRT = true;
#endif
#endif

#if defined(__wasm64__)
    const bool bIsWasm64 = true;
#else
    const bool bIsWasm64 = false;
#endif

    // Use MAIN_THREAD_ASYNC_EM_ASM instead of MAIN_THREAD_EM_ASM
    MAIN_THREAD_ASYNC_EM_ASM(({
        var vId = $0;
        var vUrl = UTF8ToString($1);
        var enableAudioImpl = Boolean($2);
        var isSendFrameToRT = Boolean($3);
        var isWasm64 = Boolean($4);

        console.debug('Async UIT, vid:', vId, ' url:', vUrl);

        if (!window.UEVideos) window.UEVideos = {};
        if (!window.UEVideoStates) window.UEVideoStates = {};
        var currentToken = Date.now() + '_' + Math.random();

        var video = document.createElement('video');
        video.src = vUrl;
        video.crossOrigin = 'anonymous';
        video.loop = true;
        video.muted = false;
        video.playsInline = true;

        window.UEVideos[vId] = video;
        window.UEVideoStates[vId] = { lastMediaTime: -1, token : currentToken };

        window.UEVideoHelpers = window.UEVideoHelpers || {};

        // function for extracting audio
        window.UEVideoHelpers.initAudioExtractor = function(v) {
            if (!enableAudioImpl) return;

            if (!v) return;

            // prevent double init
            if (v.ueAudioNodes) {
                return;
            }

            try {
                // create shared audio context
                if (!window.UESharedAudioCtx) {
                    var AudioCtxClass = window.AudioContext || window.webkitAudioContext;
                    window.UESharedAudioCtx = new AudioCtxClass();
                }
                var audioCtx = window.UESharedAudioCtx;

                // resume audio context if suspended
                if (audioCtx.state === 'suspended') {
                    audioCtx.resume().catch (function() {});
                }

                var BUFFER_SIZE = 2048;
                var CHANNELS = 2;

                // create webaudio node
                var source = audioCtx.createMediaElementSource(v);
                var processor = audioCtx.createScriptProcessor(BUFFER_SIZE, CHANNELS, CHANNELS);
                var silentGain = audioCtx.createGain();
                silentGain.gain.value = 0.0; // muting DOM audio

                // asscociate nodes with video
                v.ueAudioNodes = {
                    source: source,
                    processor : processor,
                    silentGain : silentGain
                };

                // allocate WASM memory for float audio buffer
                var allocBytes = BUFFER_SIZE * CHANNELS * 4;
                if (Module._malloc) {
                    var rawPtr = Module._malloc(isWasm64 ? BigInt(allocBytes) : allocBytes);
                    v.ueAudioWasmPtr = isWasm64 ? BigInt(rawPtr) : rawPtr;
                }

                // register audio processor
                processor.onaudioprocess = function(e) {
                    var video = window.UEVideos[vId];

                    // skip silence audio when video not playing
                    if (!video || video.paused || video.ended || video.readyState < 3 || !v.ueAudioWasmPtr){
                        return;
                    }
                    // we need HEAPF32 in EXPORTED_RUNTIME_METHODS
                    var heapF32 = Module.HEAPF32 || (typeof HEAPF32 !== 'undefined' ? HEAPF32 : null);
                    if (!heapF32)
                    {
                        console.warn('FHTML5MediaPlayer onaudioprocess: Module.HEAPF32 not found');
                        return;
                    }

                    var audioTime = video.currentTime;
                    var inputBuffer = e.inputBuffer;
                    var numSamples = inputBuffer.length;
                    var channels = inputBuffer.numberOfChannels;

                    var basePtr = v.ueAudioWasmPtr;
                    if (basePtr === 0 || (typeof BigInt !== 'undefined' && basePtr === BigInt(0))) {
                        console.warn('FHTML5MediaPlayer onaudioprocess: v.ueAudioWasmPtr <= 0');
                        return;
                    }

                    var leftOffset = isWasm64 ? Number(basePtr / BigInt(4)) : Math.floor(basePtr / 4); // float32 index ofset

                    // write left channel
                    var leftChannel = e.inputBuffer.getChannelData(0);
                    heapF32.set(leftChannel, leftOffset);

                    // write right channel
                    var rightPtr = isWasm64 ? BigInt(0) : 0;
                    if (channels > 1) {
                        var rightChannel = inputBuffer.getChannelData(1);
                        heapF32.set(rightChannel, leftOffset + numSamples);
                        rightPtr = isWasm64 ? basePtr + BigInt(numSamples * 4) : basePtr + numSamples * 4;
                    }

                    // push audio buffer into C++
                    if (Module._UE_HMP_PushAudioPCMData) {
                        Module._UE_HMP_PushAudioPCMData(
                            vId,
                            basePtr,
                            rightPtr,
                            numSamples,
                            channels,
                            inputBuffer.sampleRate,
                            audioTime
                        );
                    }
                };

                // connect the node：Source -> Processor -> SilentGain -> Destination
                source.connect(processor);
                processor.connect(silentGain);
                silentGain.connect(audioCtx.destination);

            }
            catch (err) {
                console.error('UE Audio Extractor setup failed:', err);
            }
        };

        window.UEVideoHelpers.unlockAudioAndUnmute = function() {
            // unmute video
            if (video) {
                video.muted = false;
            }
            // activate audio timing
            if (window.UESharedAudioCtx&& window.UESharedAudioCtx.state === 'suspended') {
                window.UESharedAudioCtx.resume().then(function() {
                    console.debug('[HTML5MediaPlayer] Audio successfully unlocked via user gesture!');
                });
            }
            // remove event listeners
            var unlockAudioAndUnmute = window.UEVideoHelpers.unlockAudioAndUnmute;
            document.removeEventListener('click', unlockAudioAndUnmute);
            document.removeEventListener('keydown', unlockAudioAndUnmute);
            document.removeEventListener('pointerdown', unlockAudioAndUnmute);
        };

        var onMetadataLoaded = function() {
            video.removeEventListener('loadedmetadata', onMetadataLoaded);
            var state = window.UEVideoStates[vId];
            if (!state || state.token !== currentToken || !window.UEVideos[vId])
            {
                console.warn('[HTML5MediaPlayer] Ignore stale metadata callback for ID:', vId);
                return;
            }

            if (Module._UE_HMP_OnMediaOpened) {
                Module._UE_HMP_OnMediaOpened(vId, true, video.videoWidth, video.videoHeight, video.duration);
            }
        };

        video.addEventListener('loadedmetadata', onMetadataLoaded);

        video.onerror = function() {
            var errCode = video.error ? video.error.code : 0;
            console.error('[HTML5MediaPlayer] Failed to load video ID:', vId, 'Error code:', errCode);

            if (Module._UE_HMP_OnMediaOpened) {
                Module._UE_HMP_OnMediaOpened(vId, false, 0, 0, 0);
            }
        };

        video.onended = function() {
            console.debug('[HTML5MediaPlayer] Playback reached end for ID:', vId);
            if (Module._UE_HMP_OnMediaEnded) {
                Module._UE_HMP_OnMediaEnded(vId);
            }
        };

        video.addEventListener('seeked', function() {
            console.debug('[HTML5MediaPlayer] seeked vId:', vId, ' time:' + video.currentTime);
            if (Module._UE_HMP_OnSeekCompleted) {
                Module._UE_HMP_OnSeekCompleted(vId, video.currentTime);
            }
        });

        video.addEventListener('pause', function() {
            console.debug('[HTML5MediaPlayer] pause vId:', vId, ' time:' + video.currentTime);
            // reanchor the video time for backup, in case of EnqueueAudioPCM is caalled before video.onplay
            if (Module._UE_HMP_OnMediaPaused)
            {
                // note: The currentTime in onpause may not be the same as in onplay
                Module._UE_HMP_OnMediaPaused(vId, video.currentTime);
            }
        });

        video.addEventListener('play', function() {
            // reanchor the video time, so that UE can get the latest video time
            console.debug('[HTML5MediaPlayer] play vId:', vId, ' time:' + video.currentTime);
            if (Module._UE_HMP_OnMediaResumed)
            {
                Module._UE_HMP_OnMediaResumed(vId, video.currentTime);
            }
        });

        // load the video
        video.src = vUrl;
        video.load();

        // the readyState >= 1 (HAVE_METADATA) if the video is coming from cache.
        // and the loadedmetadata will not be triggered, we need to manually trigger it.
        if (video.readyState >= 1) {
            onMetadataLoaded();
        }

        function closeFrame(frame) {
            if (frame && typeof frame.close === 'function') {
                frame.close();
            }
        }

        function sendFrameToRT(vId, frame, mediaTime) {
            if (!window.UERenderThreadWorker) {
                console.warn('[HTML5MediaPlayer] RT Worker unavailable (recreating?), skipping frame.');
                closeFrame(frame);
                return;
            }

            try {
                window.UERenderThreadWorker.postMessage({ type: 'UE_VIDEO_FRAME', id : vId, frame : frame, time : mediaTime }, [frame]);
                return true;
            }
            catch (e) {
                console.error('[HTML5MediaPlayer] Failed to transfer frame:', vId, e);
                closeFrame(frame);
                return false;
            }
        }

        self.UEVideoFrames = self.UEVideoFrames || Object.create(null);
        self.UEVideoFrameDirty = self.UEVideoFrameDirty || Object.create(null);

        function publishFrame(vId, frame, mediaTime) {
            if (isSendFrameToRT) {
                sendFrameToRT(vId, frame, mediaTime);
                return;
            }

            // Release the previous ImageBitmap if it was not consumed.
            var oldFrame = self.UEVideoFrames[vId];

            if (oldFrame !== frame) {
                closeFrame(oldFrame);
            }

            self.UEVideoFrames[vId] = frame;
            self.UEVideoFrameDirty[vId] = true;

            if (Module._UE_HMP_OnMediaTimeUpdated) {
                Module._UE_HMP_OnMediaTimeUpdated(vId, mediaTime);
            }
        }

        function pumpFrame(now, metadata) {
            if (!window.UEVideos[vId]) return;

            // rVFC is one-shot: re-register before any early return can skip it.
            if ('requestVideoFrameCallback' in video) {
                video.requestVideoFrameCallback(pumpFrame);
            }
            else {
                requestAnimationFrame(function() { pumpFrame(); });
            }

            var mediaTime = metadata ? metadata.mediaTime : video.currentTime;
            var state = window.UEVideoStates[vId];

            if (state && mediaTime !== state.lastMediaTime && video.readyState >= 2 && !video.paused) {
                
                state.lastMediaTime = mediaTime;
                
                // video locally, VideoFrame when using RT Worker.
                var frame = isSendFrameToRT ? new VideoFrame(video) : video;

                publishFrame(vId, frame, mediaTime);
            }       
        }

        if ('requestVideoFrameCallback' in video) {
            video.requestVideoFrameCallback(pumpFrame);
        }
        else {
            requestAnimationFrame(function() { pumpFrame(); });
        }
    }), PlayerId, Utf8CurrentUrl.c_str(), bEnableAudioImpl, bSendFrameToRT, bIsWasm64);
#endif

    FHTML5MediaPlayer::RegisterPlayer(PlayerId, AsShared());

    return true;
}

void FHTML5MediaPlayer::TickFetch(FTimespan DeltaTime, FTimespan Timecode)
{
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
    if (AudioSamplePool.IsValid())
    {
        AudioSamplePool->Tick();
    }
#endif
    if (TextureSamplePool.IsValid())
    {
        TextureSamplePool->Tick();
    }

    if (CurrentState != EMediaState::Playing)
    {
        return;
    }

    auto TmpTimeSecs = LatestVideoTimeSeconds.load(std::memory_order_relaxed);
    CurrentTime = FTimespan::FromSeconds(TmpTimeSecs);
    
    CurrentSample = TextureSamplePool->AcquireShared();
    CurrentSample->Initialize(PlayerId, Width, Height, CurrentTime);
    CurrentSample->SetVideoTexture(VideoTextureRHI);
}

bool FHTML5MediaPlayer::Seek(const FTimespan& Time)
{
    // Check state: if the media is not open yet or is in an error state, reject the seek
    if (CurrentState == EMediaState::Closed || CurrentState == EMediaState::Error || CurrentState == EMediaState::Preparing)
    {
        return false;
    }

    // Convert FTimespan to seconds (double)
    double TargetTimeSeconds = Time.GetTotalSeconds();

    // Clamp the range to [0, Duration] to prevent out-of-bounds values
    double TotalDurationSeconds = Duration.GetTotalSeconds();
    if (TotalDurationSeconds > 0.0)
    {
        TargetTimeSeconds = FMath::Clamp(TargetTimeSeconds, 0.0, TotalDurationSeconds);
    }
    else
    {
        TargetTimeSeconds = FMath::Max(0.0, TargetTimeSeconds);
    }

    // Notify the JS side to perform the seek on the `<video>` element
#if defined(__EMSCRIPTEN__)
    MAIN_THREAD_ASYNC_EM_ASM({
        var playerId = $0;
        var seekTime = $1;

        // Get the DOM <video> object corresponding to this PlayerId
        if (window.UEVideos && window.UEVideos[playerId]) {
            var video = window.UEVideos[playerId];
            video.currentTime = seekTime; // Trigger the seek on the JS side

            var state = window.UEVideoStates[playerId];
            state.lastMediaTime = -1;

            //console.log('[HTML5MediaPlayer] Seeking to:', seekTime, ' for ID:', playerId, ' curTime:' + video.currentTime);
        }
    }, PlayerId, TargetTimeSeconds);
#endif

    // Return true to indicate that the seek operation was successfully initiated
    return true;
}

bool FHTML5MediaPlayer::SetLooping(bool Looping)
{
    bLooping = Looping;

#if defined(__EMSCRIPTEN__)
    MAIN_THREAD_ASYNC_EM_ASM(({
        var vId = $0;
        var isLoop = Boolean($1);

        if (window.UEVideos && window.UEVideos[vId]) {
            window.UEVideos[vId].loop = isLoop;
            //console.log('[HTML5MediaPlayer] SetLooping:', isLoop, 'for ID:', vId);
        }
        }), PlayerId, Looping);
#endif

    return true;
}

bool FHTML5MediaPlayer::SetRate(float Rate)
{
    // The HTML5 <video> spec does not natively support negative-rate reverse playback, so return false directly to inform the engine
    if (Rate < 0.0f)
    {
        UE_LOG(LogHTML5MediaPlayer, Warning, TEXT("[HTML5MediaPlayer] Reverse playback (Rate < 0.0) is not supported by HTML5 Video."));
        return false;
    }

    // Clamp the playback rate to the reasonable range supported by browsers (0.0625x ~ 16.0x)
    float TargetRate = (Rate == 0.0f) ? 0.0f : FMath::Clamp(Rate, 0.0625f, 16.0f);
    PendingRate = TargetRate;

#if defined(__EMSCRIPTEN__)
    MAIN_THREAD_ASYNC_EM_ASM(({
        var vId = $0;
        var targetRate = $1;

        var startPlayback = function() {
            // deferred audio extraction
            if (window.UEVideoHelpers && window.UEVideoHelpers.initAudioExtractor) {
                window.UEVideoHelpers.initAudioExtractor(video);
            }

            // play with unmuted first
            video.muted = false;
            var playPromise = video.play();

            if (playPromise !== undefined) {
                playPromise.then(function() {
                    //console.log('[HTML5MediaPlayer] Unmuted Autoplay succeeded directly!');
                    if (window.UESharedAudioCtx&& window.UESharedAudioCtx.state === 'suspended') {
                        window.UESharedAudioCtx.resume();
                    }
                }).catch (function(err) {
                    if (err.name === 'NotAllowedError') {
                        console.warn('[HTML5MediaPlayer] Unmuted autoplay blocked. Downgrading to Muted Autoplay...');
                        video.muted = true;
                        video.play().catch (function(e) {
                            console.error('[HTML5MediaPlayer] Muted play also failed:', e);
                        });

                        // Bind interaction handlers to unlock audio and unmute
                        var unlockAudioAndUnmute = window.UEVideoHelpers.unlockAudioAndUnmute;
                        document.addEventListener('click', unlockAudioAndUnmute);
                        document.addEventListener('keydown', unlockAudioAndUnmute);
                        document.addEventListener('pointerdown', unlockAudioAndUnmute);
                    }
                    else {
                        console.warn('[HTML5MediaPlayer] Play error (Non-autoplay issue):', err);
                    }
                });
            }
        };

        if (window.UEVideos && window.UEVideos[vId]) {
            var video = window.UEVideos[vId];

            if (targetRate === 0.0) {
                // Pause when the rate is 0
                video.pause();
            }
            else {
                // Set the playback rate
                video.playbackRate = targetRate;
                // reset lastMediaTime
                var state = window.UEVideoStates[vId];
                if (state)
                    state.lastMediaTime = -1;

                startPlayback();
            }
        }
        }), PlayerId, TargetRate);
#endif

    return true;
}

bool FHTML5MediaPlayer::FetchAudio(TRange<FTimespan> TimeRange, TSharedPtr<IMediaAudioSample, ESPMode::ThreadSafe>& OutSample)
{
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
    if (AudioQueue.IsEmpty())
    {
        return false;
    }

    if (bPreCacheAudioBuffer)
    {
        const int32 MaxPreCacheAudioBuffer = 3;
        if (PreCacheAudioBuffer.Num() < MaxPreCacheAudioBuffer)
        {
            FHTML5MediaAudioSamplePtr Chunk;
            while (AudioQueue.Dequeue(Chunk))
            {
                PreCacheAudioBuffer.Add(MoveTemp(Chunk));
            }
            return false;
        }
        bPreCacheAudioBuffer = false;
        return false;
    }

    if (PreCacheAudioBuffer.Num() > 0)
    {
        auto& TmpSample = PreCacheAudioBuffer[0];

        OutSample = MoveTemp(TmpSample);

        PreCacheAudioBuffer.RemoveAt(0, 1, false);

        UE_LOG(LogHTML5MediaPlayer, Verbose, TEXT("FHTML5MediaPlayer: FetchAudio: use PreCacheAudioBuffer"));
        return true;
    }

    FHTML5MediaAudioSamplePtr Chunk;
    if (AudioQueue.Dequeue(Chunk))
    {
        OutSample = MoveTemp(Chunk);

        return true;
    }
    return false;
#else
    return false;
#endif
}

bool FHTML5MediaPlayer::FetchVideo(TRange<FTimespan> TimeRange, TSharedPtr<IMediaTextureSample, ESPMode::ThreadSafe>& OutSample)
{
    if (CurrentSample.IsValid())
    {
        OutSample = CurrentSample;
        CurrentSample.Reset();
        return true;
    }
    return false;
}

bool FHTML5MediaPlayer::FetchVideo(TRange<FMediaTimeStamp> TimeRange, TSharedPtr<IMediaTextureSample, ESPMode::ThreadSafe>& OutSample)
{
    if (CurrentSample.IsValid())
    {
        OutSample = CurrentSample;
        CurrentSample.Reset();
        return true;
    }
    return false;
}

bool FHTML5MediaPlayer::PeekVideoSampleTime(FMediaTimeStamp& TimeStamp)
{
    if (CurrentSample.IsValid())
    {
        TimeStamp = CurrentSample->GetTime();
        return true;
    }
    return false;
}

void FHTML5MediaPlayer::BroadcastMediaEvent_WebUIThread(EMediaEvent Event)
{
#ifdef __EMSCRIPTEN_PTHREADS__
    if (IsInGameThread())
    {
        EventSink.ReceiveMediaEvent(Event);
    }
    else
    {
        TWeakPtr<FHTML5MediaPlayer, ESPMode::ThreadSafe> WeakSelf = AsShared();
        AsyncTask(ENamedThreads::GameThread, [WeakSelf, Event]()
        {
            auto Self = WeakSelf.Pin();
            if (!Self.IsValid() || Self->CurrentState == EMediaState::Closed)
            {
                return;
            }
            Self->EventSink.ReceiveMediaEvent(Event);
        });
    }
#else
    check(IsInGameThread());
    EventSink.ReceiveMediaEvent(Event);
#endif
}

void FHTML5MediaPlayer::ExecuteOnGameThread_WebUIThread(TUniqueFunction<void()> Function)
{
#ifdef __EMSCRIPTEN_PTHREADS__
    if (IsInGameThread())
    {
        Function();
    }
    else
    {
        AsyncTask(ENamedThreads::GameThread, MoveTemp(Function));
    }
#else
    check(IsInGameThread());
    Function();
#endif
}

TMap<uint32, FHTML5MediaPlayerPtr> FHTML5MediaPlayer::ActivePlayerMap;
FCriticalSection FHTML5MediaPlayer::PlayerMapLock;

void FHTML5MediaPlayer::RegisterPlayer(uint32 InId, FHTML5MediaPlayerPtr InPlayer)
{
    FScopeLock Lock(&PlayerMapLock);
    ActivePlayerMap.Add(InId, InPlayer);
}

void FHTML5MediaPlayer::UnregisterPlayer(uint32 InId)
{
    FScopeLock Lock(&PlayerMapLock);
    ActivePlayerMap.Remove(InId);
}

FHTML5MediaPlayerPtr FHTML5MediaPlayer::FindPlayer(uint32 InId)
{
    FScopeLock Lock(&PlayerMapLock);
    auto Found = ActivePlayerMap.Find(InId);
    return (Found && Found->IsValid()) ? *Found : nullptr;
}

TMap<uint32, FHTML5MediaPlayerPtr> FHTML5MediaPlayer::GetActivePlayerMap()
{
    FScopeLock Lock(&PlayerMapLock);
    return ActivePlayerMap;
}

#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
void FHTML5MediaPlayer::EnqueueAudioPCM(const float* LeftPCM, const float* RightPCM, int32 NumSamples, int32 Channels, int32 SampleRate, double AudioTime)
{
    if (!LeftPCM || NumSamples <= 0 || Channels <= 0 || SampleRate <= 0 || CurrentState != EMediaState::Playing)
    {
        return;
    }

    if (bNeedsAudioReanchor)
    {
        bNeedsAudioReanchor = false;
        bPreCacheAudioBuffer = true;
        auto TmVideoTime = LatestVideoTimeSeconds.load(std::memory_order_relaxed);
        auto TmpRenchorTime = ReanchorVideoTimeSeconds.load(std::memory_order_relaxed);
        TotalAudioFramesPushed = TmpRenchorTime * SampleRate;
        UE_LOG(LogHTML5MediaPlayer, Verbose, TEXT("FHTML5MediaPlayer: EnqueueAudioPCM:ReanchorTime audioTime:%.17f videoTime:%.17f playTime:%.17f"), AudioTime, TmVideoTime, TmpRenchorTime);
    }

    double TimeInSeconds = ((double)TotalAudioFramesPushed / (double)SampleRate);
    TotalAudioFramesPushed += (NumSamples / Channels);

    auto TmpSample = AudioSamplePool->AcquireShared();
    TmpSample->SetDataPlanar(LeftPCM, RightPCM, NumSamples, Channels, SampleRate, FTimespan::FromSeconds(TimeInSeconds));
    AudioQueue.Enqueue(MoveTemp(TmpSample));

}
#endif

void FHTML5MediaPlayer::HandleMediaOpened(bool bSuccess, int32 InWidth, int32 InHeight, double InDurationSeconds)
{
    UE_LOG(LogHTML5MediaPlayer, Verbose, TEXT("FHTML5MediaPlayer: HandleMediaOpened vid:%d Width:%d Height:%d Duration:%f"), PlayerId, InWidth, InHeight, InDurationSeconds);
    Width = InWidth;
    Height = InHeight;
    Duration = FTimespan::FromSeconds(InDurationSeconds);
    if (bSuccess)
    {
        TWeakPtr<FHTML5MediaPlayer, ESPMode::ThreadSafe> WeakSelf = AsShared();
        ExecuteOnGameThread_WebUIThread([WeakSelf]() {
            auto Self = WeakSelf.Pin();
            if (!Self.IsValid() || Self->CurrentState == EMediaState::Closed)
            {
                return;
            }

            uint32 TmpVideoTextureHandle = -1;
            Self->VideoTextureRHI = FHTML5MediaTextureSample::CreateVideoTexture(Self->Width, Self->Height, TmpVideoTextureHandle);

            Self->EventSink.ReceiveMediaEvent(EMediaEvent::MediaOpened);
        });
    }
    else
    {
        BroadcastMediaEvent_WebUIThread(EMediaEvent::MediaOpenFailed);
    }
}

// called on render thread
void FHTML5MediaPlayer::SetLatestVideoTime(double InTime)
{
    LatestVideoTimeSeconds.store(InTime, std::memory_order_relaxed);
}

void FHTML5MediaPlayer::HandleSeekCompleted(double NewTimeSeconds)
{
    LatestVideoTimeSeconds.store(NewTimeSeconds, std::memory_order_relaxed);
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
    ReanchorVideoTimeSeconds.store(NewTimeSeconds, std::memory_order_relaxed);
#endif

    BroadcastMediaEvent_WebUIThread(EMediaEvent::SeekCompleted);
}

void FHTML5MediaPlayer::NotifyPlayerPaused(double InCurrentTimeSeconds)
{
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
    ReanchorVideoTimeSeconds.store(InCurrentTimeSeconds, std::memory_order_relaxed);
#endif

    // recalibrate video time
    LatestVideoTimeSeconds.store(InCurrentTimeSeconds, std::memory_order_relaxed);

    TWeakPtr<FHTML5MediaPlayer, ESPMode::ThreadSafe> WeakSelf = AsShared();
    ExecuteOnGameThread_WebUIThread([WeakSelf]()
    {
        auto Self = WeakSelf.Pin();
        if (!Self.IsValid() || Self->CurrentState == EMediaState::Closed)
        {
            return;
        }

        if (Self->PendingRate.IsSet())
        {
            Self->CurrentRate = Self->PendingRate.GetValue();
        }

        if (Self->CurrentState != EMediaState::Paused)
        {
            Self->CurrentState = EMediaState::Paused;
            Self->bIsPlaying = false;
            Self->EventSink.ReceiveMediaEvent(EMediaEvent::PlaybackSuspended);
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
            // Hack: force the FMediaPlayerFacade flush, this is the only way to flush audio samples when not using PlaybackTimingV2
            Self->EventSink.ReceiveMediaEvent(EMediaEvent::SeekCompleted);
#endif
        }
    });
}

void FHTML5MediaPlayer::NotifyPlayerResumed(double InCurrentTimeSeconds)
{
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
    ReanchorVideoTimeSeconds.store(InCurrentTimeSeconds, std::memory_order_relaxed);
#endif

    TWeakPtr<FHTML5MediaPlayer, ESPMode::ThreadSafe> WeakSelf = AsShared();
    ExecuteOnGameThread_WebUIThread([WeakSelf]()
    {
        auto Self = WeakSelf.Pin();
        if (!Self.IsValid() || Self->CurrentState == EMediaState::Closed)
        {
            return;
        }

        if (Self->PendingRate.IsSet())
        {
            Self->CurrentRate = Self->PendingRate.GetValue();
        }

        bool bWasPaused = (Self->CurrentState == EMediaState::Paused);
        Self->CurrentState = EMediaState::Playing;
        Self->bIsPlaying = true;

        if (bWasPaused)
        {
#if WITH_HTML5MEDIAPLAYER_AUDIO_IMPL
            Self->bNeedsAudioReanchor = true;
#endif
            Self->EventSink.ReceiveMediaEvent(EMediaEvent::PlaybackResumed);
        }
    });
}

void FHTML5MediaPlayer::HandlePlaybackEnded()
{
    BroadcastMediaEvent_WebUIThread(EMediaEvent::PlaybackEndReached);
}
