using UnrealBuildTool;
using System.IO;

public class HTML5MediaPlayer : ModuleRules
{
    public HTML5MediaPlayer(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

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
            "MediaUtils", 
            "RenderCore",
            "RHI",
        });

        PrivateDependencyModuleNames.AddRange(new string[] {
            "HTML5MediaSound"
        });

    }
}