// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWInventory : ModuleRules
{
	public UWInventory(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"UEWorldsCore",
			"UWCharacter"
		});
	}
}
