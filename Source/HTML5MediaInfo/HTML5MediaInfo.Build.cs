// Copyright Epic Games, Inc. All Rights Reserved.

namespace UnrealBuildTool.Rules
{
	public class HTML5MediaInfo : ModuleRules
	{
		public HTML5MediaInfo(ReadOnlyTargetRules Target) : base(Target)
		{
			PublicDependencyModuleNames.Add("Core");
			PrivateDependencyModuleNames.Add("Media");
		}
	}
}
