using UnrealBuildTool;
using System.IO;

public class HTML5MediaPlayerEditor : ModuleRules
{
    public HTML5MediaPlayerEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[] { 
            "Core", 
            "CoreUObject", 
            "Engine", 
            "HTML5MediaPlayer", 
        });

        PrivateDependencyModuleNames.AddRange(new string[] { 
            
        });

        PrivateDependencyModuleNames.AddRange(new string[] {
            "UnrealEd",
            "AssetTools"
        });

    }
}