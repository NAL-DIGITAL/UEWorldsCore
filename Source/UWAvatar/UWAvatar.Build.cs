// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWAvatar : ModuleRules
{
	public UWAvatar(ReadOnlyTargetRules Target) : base(Target)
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
			"StructUtils",
			"UEWorldsCore",
			"UWCharacter"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"VRM4U",
			"VRM4ULoader",
			"IKRig",
			"UWInventory",
			"HTTP"
		});
	}
}
