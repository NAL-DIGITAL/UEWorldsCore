// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWGameplay : ModuleRules
{
	public UWGameplay(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"UEWorldsCore",
			"UWCharacter",
			"SignificanceManager"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"UWCombat",
			"CoreOnline",
			"OnlineSubsystem",
			"OnlineSubsystemUtils",
			"NetCore",
			"OUURuntime",
			"Json",
			"JsonUtilities",
			"InputCore",
			"Slate",
			"SlateCore",
			"UMG",
			"PakFile",
			"HTTP",
			"AssetRegistry"
		});

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}
	}
}
