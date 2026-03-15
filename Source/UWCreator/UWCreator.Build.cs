// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWCreator : ModuleRules
{
	public UWCreator(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"Json",
			"JsonUtilities",
			"HTTPServer",
			"UEWorldsCore",
			"UWTaxonomy"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"Sockets",
			"Networking",
			"OUURuntime"
		});
	}
}
