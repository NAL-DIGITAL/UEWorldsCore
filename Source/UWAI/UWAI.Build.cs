// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWAI : ModuleRules
{
	public UWAI(ReadOnlyTargetRules Target) : base(Target)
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

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"AIModule",
			"NavigationSystem",
			"ReasonablePlanningAI",  // GOAP planner, composer, brain component
			"UWCombat"               // Combat-AI bridge (damage events, aggro)
		});
	}
}
