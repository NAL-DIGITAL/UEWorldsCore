// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWProgression : ModuleRules
{
	public UWProgression(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"UEWorldsCore",
			"UWCharacter",
			"UWInventory"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Json",
			"JsonUtilities",
			"CoreOnline",               // FUniqueNetIdWrapper::ToString
			"OnlineSubsystem"
		});
	}
}
