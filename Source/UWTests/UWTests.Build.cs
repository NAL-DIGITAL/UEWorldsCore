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
			"UWAutoLabel",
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
			"UWSimulation",
			"UWMaterial",
			"UWBio",
			"UWPsych",
			"UWLimb",
			"UWJankYardUI",
			"UMG",                 // UDragDropOperation base
			"ModularGameplayExperiences",
			"PCG",                 // PCG taxonomy tests
			"AIModule"             // EQS types (UEnvQueryGenerator, UEnvQueryContext)
		});
	}
}
