// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWSimulation : ModuleRules
{
	public UWSimulation(ReadOnlyTargetRules Target) : base(Target)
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
			"GameplayMessageRuntime",
			"UEWorldsCore",
			"ThermoForge"      // direct UThermoForgeSubsystem queries — UWMaterial already depends on it
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"NetCore",
			"DeveloperSettings",  // UUWSimulationSettings extends UDeveloperSettings
			"Json",               // UUWHistorySubsystem SaveToJson / LoadFromJson
			"JsonUtilities",      // FJsonObjectConverter
			"UWAI"                // UUWPersonalityComponent + UUWOpinionComponent used by UWVillageScenario.
			                      // UWAI does NOT depend on UWSimulation (no cycle).
			                      // UWBio/UWPsych/UWMaterial are NOT listed here — they depend on
			                      // UWSimulation already and adding the reverse would be circular.
			                      // Those types are resolved at runtime via FindObject<UClass>.
		});
	}
}
