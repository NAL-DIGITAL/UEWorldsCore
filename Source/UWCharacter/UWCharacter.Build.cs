// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWCharacter : ModuleRules
{
	public UWCharacter(ReadOnlyTargetRules Target) : base(Target)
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
			"ALS",
			"SignificanceManager"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"InputCore",
			"NavigationSystem",
			"Niagara",
			"Slate",
			"SlateCore",
			"UMG",
			"Json",                // Avatar UGC subsystem (JSON serialization)
			"JsonUtilities",
			"VRExpansionPlugin",   // VR hand provider (private — doesn't leak to dependents)
			"HeadMountedDisplay"   // HMD queries for VR detection
		});
	}
}
