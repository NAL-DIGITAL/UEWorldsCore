// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWTests : ModuleRules
{
	public UWTests(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"GameplayAbilities",
			"GameplayTasks",
			"Json",
			"JsonUtilities",
			"HTTPServer",
			"NetCore",
			"EnhancedInput",
			"NavigationSystem",
			"SignificanceManager",
			"ALS",                 // Bridge tests reference ALS types
			"ALSXT",               // Bridge tests reference ALSXT types
			// All UEWorldsCore modules
			"UEWorldsCore",
			"UWCreator",
			"UWTaxonomy",
			"UWCharacter",
			"UWObjects",
			"UWEnvironment",
			"UWCombat",
			"UWInventory",
			"UWSocial",
			"UWAI",
			"UWProgression",
			"UWGameplay",
			"UWFlowNodes",
			"UWCommonUI",
			"UWAnimation",
			"UWAvatar",
			"ModularGameplayExperiences",
			"PCG",                 // PCG taxonomy tests
			"AIModule"             // EQS types (UEnvQueryGenerator, UEnvQueryContext)
		});
	}
}
