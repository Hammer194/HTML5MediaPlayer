using UnrealBuildTool;
using System.IO;

public class HTML5MediaPlayer : ModuleRules
{
    public HTML5MediaPlayer(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        // Enables the optional ALAudio integration for UHTML5MediaSoundComponent.
        //
        // When enabled, an ALAudio build with Procedural/RealTime audio support can use UHTML5MediaSoundComponent to play
        // media as 3D spatial audio. This implementation routes PCM audio through JavaScript -> UE -> JavaScript, which
        // introduces additional overhead and can cause audio buffer underruns.
        //
        // Keep disabled by default. For regular 2D media playback, prefer IMediaPlayer::SetNativeVolume() to control native
        // audio playback without routing PCM audio through UE.
        PublicDefinitions.Add("WITH_HTML5MEDIAPLAYER_AUDIO_IMPL=0");

        bool bIsWebGPU = false;
        if (bIsWebGPU)
        {
            PublicDefinitions.Add("WITH_HTML5MEDIAPLAYER_WEBGPU=1");
        }
        else // WebGL
        {
            PublicDefinitions.Add("WITH_HTML5MEDIAPLAYER_WEBGPU=0");

            PrivateDependencyModuleNames.AddRange(new string[] {
                "OpenGLDrv"
            });
        }

        PublicDependencyModuleNames.AddRange(new string[] {
            "Core", 
            "CoreUObject", 
            "Engine", 
            "Media", 
            "MediaAssets",
            "AudioMixer", 
            "MediaUtils", 
            "RenderCore",
            "RHI",
        });

        PrivateDependencyModuleNames.AddRange(new string[] {
            
        });

    }
}