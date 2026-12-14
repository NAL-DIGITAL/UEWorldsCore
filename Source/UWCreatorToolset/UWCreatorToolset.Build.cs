// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWCreatorToolset : ModuleRules
{
	public UWCreatorToolset(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"ToolsetRegistry",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"GameplayTags",
			"UnrealEd",
			"UEWorldsCore",
			"UWCreator",
		});
	}
}
