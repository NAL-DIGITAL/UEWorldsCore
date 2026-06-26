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
			// UWAI removed: village scenario moved to UWSimHarness; zero UWAI types remain in this module.
		});
	}
}
