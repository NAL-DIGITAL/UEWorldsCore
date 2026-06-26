// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWSimHarness : ModuleRules
{
	public UWSimHarness(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Top-level harness module. It deliberately sits ABOVE the cognitive
		// substrate modules so it can drive them with concrete, typed dependencies:
		//   UWBio      — UUWNeedsAttributeSet
		//   UWPsych    — UUWMemoryComponent, UUWPsychEmotionComponent
		//   UWAI       — UUWOpinionComponent, UUWPersonalityComponent (+ controller/adapter)
		//   UWMaterial — UUWMaterialComponent / UUWMaterialDef
		// UWBio/UWPsych/UWMaterial/UWAI all depend on UWSimulation (not on this
		// module), so depending on all of them here introduces NO cycle.
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"GameplayAbilities",
			"GameplayMessageRuntime",
			"Json",
			"JsonUtilities",
			"UEWorldsCore",
			"UWSimulation",
		});

		// Substrate modules are only used inside UWVillageScenario.cpp; no public
		// header of UWSimHarness exposes their types, so Private is correct.
		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"UWBio",      // UUWNeedsAttributeSet
			"UWPsych",    // UUWMemoryComponent, UUWPsychEmotionComponent
			"UWAI",       // UUWOpinionComponent, UUWPersonalityComponent
			"UWMaterial", // UUWMaterialComponent / UUWMaterialDef / UUWThermalMaterialComponent
			"ThermoForge",// UThermoForgeSourceComponent — deterministic heat source for the crate
		});
	}
}
