#include "HTML5MediaTextureSample.h"
#include "HTML5MediaPlayerModule.h"

#if !WITH_HTML5MEDIAPLAYER_WEBGPU
#include "IOpenGLDynamicRHI.h"
#ifdef __EMSCRIPTEN__
#include <GLES3/gl31.h>
#endif
#endif
#include "DynamicRHI.h"

#if defined(__EMSCRIPTEN__) && WITH_HTML5MEDIAPLAYER_WEBGPU

EM_JS(int, HTML5_WebGPUUploadVideoFrame_Copy, (void* DeviceHandle, void* TextureHandle, int PlayerId, int Width, int Height),
    {
        // Get UE's existing WebGPU objects.
        const device = WebGPU.getJsObject(DeviceHandle);
        const texture = WebGPU.getJsObject(TextureHandle);

        if (!device || !texture)
        {
            console.error("[HTML5MediaPlayer] Invalid WebGPU RHI objects");
            return 0;
        }

        if (!self.UEVideoFrames)
        {
            return 1;
        }

        const frame = self.UEVideoFrames[PlayerId];

        // No new frame. Keep displaying the previous texture contents.
        if (!frame)
        {
            return 1;
        }

        if (self.UEVideoFrameDirty && !self.UEVideoFrameDirty[PlayerId])
        {
            return 1;
        }

        try
        {
            // Source dimensions.
            const SourceWidth = frame.displayWidth || frame.videoWidth || Width;
            const SourceHeight = frame.displayHeight || frame.videoHeight || Height;

            if (SourceWidth < Width || SourceHeight < Height)
            {
                throw new Error("Video frame is smaller than destination texture");
            }

            // Copy external image directly into UE's GPUTexture.
            device.queue.copyExternalImageToTexture(
                {
                    source: frame,
                    flipY : false
                },
                {
                    texture: texture,
                    mipLevel : 0,
                    origin : { x: 0, y : 0, z : 0 },
                    colorSpace : "srgb",
                    premultipliedAlpha : false
                },
                {
                    width: Width,
                    height : Height,
                    depthOrArrayLayers : 1
                }
            );

            if (self.UEVideoFrameDirty)
            {
                self.UEVideoFrameDirty[PlayerId] = false;
            }

            return 1;
        }
        catch (e)
        {
            console.error("[HTML5MediaPlayer] WebGPU upload failed:", e);
            return 0;
        }
        finally
        {
            // copyExternalImageToTexture captures the source when issued. The frame can be released after the call.
            if (frame&& typeof frame.close === "function")
            {
                frame.close();
                if (self.UEVideoFrames[PlayerId] === frame)
                {
                    self.UEVideoFrames[PlayerId] = null;
                }
            }
        }
    });

// Render a VideoFrame into UE's WebGPU texture using a fullscreen triangle. This uses GPUExternalTexture 
// so Firefox can consume VideoFrame directly, without the createImageBitmap() conversion path.
EM_JS(int, HTML5_WebGPUUploadVideoFrame_Pass, (void* DeviceHandle, void* TextureHandle, int PlayerId, int Width, int Height),
    {
        const device = WebGPU.getJsObject(DeviceHandle);
        const texture = WebGPU.getJsObject(TextureHandle);

        if (!device || !texture)
        {
            console.error("[HTML5MediaPlayer] Invalid WebGPU RHI objects");
            return 0;
        }

        if (typeof device.importExternalTexture !== "function")
        {
            console.error("[HTML5MediaPlayer] GPUDevice.importExternalTexture() is not supported");
            return 0;
        }

        if (!self.UEVideoFrames)
        {
            return 1;
        }

        const frame = self.UEVideoFrames[PlayerId];

        // No new frame. Keep displaying the previous texture contents.
        if (!frame)
        {
            return 1;
        }

        if (self.UEVideoFrameDirty && !self.UEVideoFrameDirty[PlayerId])
        {
            return 1;
        }

        try
        {
            const sourceWidth = frame.displayWidth || frame.videoWidth || frame.width || Width;
            const sourceHeight = frame.displayHeight || frame.videoHeight || frame.height || Height;

            if (sourceWidth <= 0 || sourceHeight <= 0)
            {
                throw new Error("Video frame has invalid dimensions");
            }

            // The fullscreen pass renders directly into UE's texture, so it must
            // have been created with TexCreate_RenderTargetable / RENDER_ATTACHMENT.
            const RENDER_ATTACHMENT = 0x10;
            if ((texture.usage & RENDER_ATTACHMENT) === 0)
            {
                throw new Error("UE video texture is missing GPUTextureUsage.RENDER_ATTACHMENT");
            }

            if (texture.sampleCount !== 1)
            {
                throw new Error("Video copy pass currently requires a single-sample UE texture");
            }

            // Cache the pipeline per Device + target format. The pipeline and
            // sampler are reused; only the external texture and bind group change per frame.
            let deviceCaches = self.__HTML5MediaWebGPUVideoPassCache;
            if (!deviceCaches)
            {
                deviceCaches = self.__HTML5MediaWebGPUVideoPassCache = new WeakMap();
            }

            let formatCaches = deviceCaches.get(device);
            if (!formatCaches)
            {
                formatCaches = new Map();
                deviceCaches.set(device, formatCaches);
            }

            const cacheKey = texture.format + ":" + texture.sampleCount;
            let videoPass = formatCaches.get(cacheKey);

            if (!videoPass)
            {
                const shaderModule = device.createShaderModule({
                    label: "HTML5 Media Video Copy Shader",
                    code : `
                        struct VertexOutput
                        {
                            @builtin(position) Position : vec4<f32>,
                            @location(0) UV : vec2<f32>,
                        };

                        @group(0) @binding(0)
                        var VideoTexture : texture_external;

                        @group(0) @binding(1)
                        var VideoSampler : sampler;

                        @vertex
                        fn MainVS(@builtin(vertex_index) Index : u32) -> VertexOutput
                        {
                            var Positions = array<vec2<f32>, 3>(
                                vec2<f32>(-1.0, -1.0),
                                vec2<f32>(3.0, -1.0),
                                vec2<f32>(-1.0,  3.0)
                            );

                            var UVs = array<vec2<f32>, 3>(
                                vec2<f32>(0.0, 1.0),
                                vec2<f32>(2.0, 1.0),
                                vec2<f32>(0.0, -1.0)
                            );

                            var Out : VertexOutput;
                            Out.Position = vec4<f32>(Positions[Index], 0.0, 1.0);
                            Out.UV = UVs[Index];
                            return Out;
                        }

                        @fragment
                        fn MainPS(In : VertexOutput) -> @location(0) vec4<f32>
                        {
                            return textureSampleBaseClampToEdge(
                                VideoTexture,
                                VideoSampler,
                                In.UV
                            );
                        }
                    `
                });

                const bindGroupLayout = device.createBindGroupLayout({
                    label: "HTML5 Media External Video Bind Group Layout",
                    entries : [
                        {
                            binding: 0,
                            visibility : GPUShaderStage.FRAGMENT,
                            externalTexture : {}
                        },
                        {
                            binding: 1,
                            visibility : GPUShaderStage.FRAGMENT,
                            sampler : { type: "filtering" }
                        }
                    ]
                });

                const pipelineLayout = device.createPipelineLayout({
                    bindGroupLayouts: [bindGroupLayout]
                });

                const pipeline = device.createRenderPipeline({
                    label: "HTML5 Media Fullscreen Video Copy Pipeline",
                    layout : pipelineLayout,
                    vertex : {
                        "module": shaderModule,
                        entryPoint : "MainVS"
                    },
                    fragment : {
                        "module": shaderModule,
                        entryPoint : "MainPS",
                        targets : [{ format: texture.format }]
                    },
                    primitive : {
                        topology: "triangle-list",
                        cullMode : "none"
                    },
                    multisample : {
                        count: 1
                    }
                });

                const sampler = device.createSampler({
                    magFilter: "linear",
                    minFilter : "linear",
                    mipmapFilter : "linear",
                    addressModeU : "clamp-to-edge",
                    addressModeV : "clamp-to-edge"
                });

                videoPass = {
                    pipeline: pipeline,
                    bindGroupLayout : bindGroupLayout,
                    sampler : sampler
                };

                formatCaches.set(cacheKey, videoPass);
            }

            // VideoFrame-backed GPUExternalTexture stays valid until frame.close().
            // Import, encode and submit synchronously in this call before releasing it.
            const externalTexture = device.importExternalTexture({
                source: frame,
                colorSpace : "srgb"
            });

            const bindGroup = device.createBindGroup({
                layout: videoPass.bindGroupLayout,
                entries : [
                    { binding: 0, resource : externalTexture },
                    { binding: 1, resource : videoPass.sampler }
                ]
            });

            const commandEncoder = device.createCommandEncoder({
                label: "HTML5 Media Video Copy Encoder"
            });

            const renderPass = commandEncoder.beginRenderPass({
                colorAttachments: [{
                    view: texture.createView(),
                    clearValue : { r: 0.0, g : 0.0, b : 0.0, a : 1.0 },
                    loadOp : "clear",
                    storeOp : "store"
                }]
            });

            renderPass.setPipeline(videoPass.pipeline);
            renderPass.setBindGroup(0, bindGroup);
            renderPass.draw(3, 1, 0, 0);
            renderPass.end();

            device.queue.submit([commandEncoder.finish()]);

            if (self.UEVideoFrameDirty)
            {
                self.UEVideoFrameDirty[PlayerId] = false;
            }

            return 1;
        }
        catch (e)
        {
            console.error("[HTML5MediaPlayer] WebGPU video render pass failed:", e);
            return 0;
        }
        finally
        {
            // The command buffer has been submitted. Release the transferred VideoFrame.
            if (frame&& typeof frame.close === "function")
            {
                frame.close();
                if (self.UEVideoFrames[PlayerId] === frame)
                {
                    self.UEVideoFrames[PlayerId] = null;
                }
            }
        }
    });

#endif

FHTML5MediaTextureSample::FHTML5MediaTextureSample()
    : PlayerId(-1)
{
}

void FHTML5MediaTextureSample::Initialize(int32 InPlayerId, uint32 InWidth, uint32 InHeight, FTimespan InTime)
{
    PlayerId = InPlayerId;
    Dim = FIntPoint(InWidth, InHeight);
    Time = InTime;
}

void FHTML5MediaTextureSample::SetVideoTexture(FTexture2DRHIRef InTexture)
{
    VideoTextureRHI = InTexture;
}

#if WITH_ENGINE
// called by render thread
bool FHTML5MediaTextureSample::Convert(FTexture2DRHIRef& InDstTexture, const FConversionHints& Hints)
{
#if defined(__EMSCRIPTEN__)

    if (VideoTextureRHI.IsValid())
    {
        InDstTexture = VideoTextureRHI;
    }

    if (!InDstTexture.IsValid())
    {
        UE_LOG(LogHTML5MediaPlayer, Error, TEXT("FHTML5MediaTextureSample::Convert. InDstTexture is invalid"));
        return false;
    }


#if WITH_HTML5MEDIAPLAYER_WEBGPU
    void* NativeDevice = GDynamicRHI->RHIGetNativeDevice();
    void* NativeTexture = InDstTexture->GetNativeResource();
    if (!NativeDevice || !NativeTexture)
    {
        UE_LOG(LogHTML5MediaPlayer, Error, TEXT("FHTML5MediaTextureSample::Convert WebGPU Native Resources is invalid"));
        return false;
    }

    if (FHTML5MediaPlayerModule::IsChromiumEngine())
    {
        // Chrome / Edge: Keep the original upload path.
        return HTML5_WebGPUUploadVideoFrame_Copy(NativeDevice, NativeTexture, PlayerId, Dim.X, Dim.Y) != 0;
    }
    else
    {
        // Firefox: Use GPUExternalTexture + fullscreen render pass.
        return HTML5_WebGPUUploadVideoFrame_Pass(NativeDevice, NativeTexture, PlayerId, Dim.X, Dim.Y) != 0;
    }

#else // WebGL
    // acwuire WebGL Native handle from FTexture2DRHIRef 
    uint32 NativeTextureId = *reinterpret_cast<uint32*>(InDstTexture->GetNativeResource());
    if (NativeTextureId == 0)
    {
        UE_LOG(LogHTML5MediaPlayer, Error, TEXT("FHTML5MediaTextureSample::Convert. NativeGLTexture is invalid"));
        return false;
    }

    // convert video frame to mediatexture
    UE_EM_ASM_RUN_ON_GLCTX_THREAD(({
        var vId = $0;
        var texHandle = $1;
        var isChromium = $2;

        if (!self.UEVideoFrames)
        {
            console.warn('UEVideoFrames is not defined');
            return;
        }
        var frameOrVideo = self.UEVideoFrames[vId];
        if (!frameOrVideo)
        {
            return; // skip when frame is not ready
        }

        if (self.UEVideoFrameDirty)
        {
            if (!self.UEVideoFrameDirty[vId]) return;
            self.UEVideoFrameDirty[vId] = false;
        }

        var gl = GLctx || (typeof Module !== 'undefined' ? Module.ctx : null);
        if (!gl || typeof GL === 'undefined' || !GL.textures)
        {
            console.warn('Cannot access GLctx');
            return;
        }

        var tex = GL.textures[texHandle];
        if (!tex)
        {
            console.warn('Cannot access GL.textures');
            return;
        }

        // Save WebGL state before uploading video.
        var oldTexture = gl.getParameter(gl.TEXTURE_BINDING_2D);
        var oldPremultiply = gl.getParameter(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL);

        try
        {
            gl.bindTexture(gl.TEXTURE_2D, tex);

            // WebGL gpu copy
            if (!isChromium) // firefox、safari ...
            {
                gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, true);
                gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, gl.RGBA, gl.UNSIGNED_BYTE, frameOrVideo);
            }
            else // chrome、edge ...
            {
                gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, frameOrVideo);
            }
        }
        finally
        {
            // Restore the original WebGL state.
            gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, oldPremultiply);

            gl.bindTexture(gl.TEXTURE_2D, oldTexture);
        }

        // release frame
        if (frameOrVideo&& typeof frameOrVideo.close === 'function') {
            frameOrVideo.close();
            self.UEVideoFrames[vId] = null;
        }
    }), PlayerId, NativeTextureId, (int32)FHTML5MediaPlayerModule::IsChromiumEngine());

    return true;
#endif
#endif

    return false;
}
#endif // WITH_ENGINE

void FHTML5MediaTextureSample::InitializePoolable()
{
    PlayerId = -1;
}

void FHTML5MediaTextureSample::ShutdownPoolable()
{
    PlayerId = -1;
}

bool FHTML5MediaTextureSample::IsReadyForReuse()
{
    return true;
}

// WebGL2 compatibility workaround:
// Chrome-based browsers can play the video normally, but updating UE-created immutable textures with glTexImage2D() triggers GL_INVALID_OPERATION
// (Texture is immutable) in the video texture update path. To avoid this error, manually create a mutable GL texture and wrap it as an RHI texture.
//
// WebGPU does not require this workaround and uses the engine's normal texture creation path.
FTexture2DRHIRef FHTML5MediaTextureSample::CreateVideoTexture(uint32 InWidth, uint32 InHeight, uint32& OutTextureHandle)
{
    check(IsInRenderingThread());
#if !WITH_HTML5MEDIAPLAYER_WEBGPU
#if defined(__EMSCRIPTEN__)
    // Save WebGL state
    GLint PreviousTexture = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &PreviousTexture);
    GLint PreviousPBO = 0;
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&PreviousPBO);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);

    GLuint TextureId = 0;
    glGenTextures(1, &TextureId);
    glBindTexture(GL_TEXTURE_2D, TextureId);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // Allocate mutable storage.
    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        InWidth,
        InHeight,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        nullptr);

    // Restore WebGL state
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, PreviousPBO);
    glBindTexture(GL_TEXTURE_2D, PreviousTexture);

    // Wrap existing GL texture as RHI texture.
    auto* GLRHI = static_cast<IOpenGLDynamicRHI*>(GDynamicRHI);

    auto OutVideoTextureRHI =
        GLRHI->RHICreateTexture2DFromResource(
            PF_R8G8B8A8,
            InWidth,
            InHeight,
            1,
            1,
            0,
            FClearValueBinding::None,
            TextureId,
            TexCreate_ShaderResource
        );

    if (!OutVideoTextureRHI)
    {
        glDeleteTextures(1, &TextureId);
        return nullptr;
    }

    OutTextureHandle = TextureId;
    return OutVideoTextureRHI;
#endif
#endif
    return nullptr;
}
