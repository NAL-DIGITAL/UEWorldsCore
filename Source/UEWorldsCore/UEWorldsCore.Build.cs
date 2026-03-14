// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UEWorldsCore : ModuleRules
{
	public UEWorldsCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"NetCore",
			"Json",
			"JsonUtilities"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"HTTPServer",
			"Sockets",
			"Networking"
		});
	}
}
