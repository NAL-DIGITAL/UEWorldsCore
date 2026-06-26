// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWMaterial : ModuleRules
{
	public UWMaterial(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// ── Public dependencies ──────────────────────────────────────
		// Modules whose types appear in our PUBLIC headers (FGameplayTag,
		// UDataAsset, UActorComponent, UGameInstanceSubsystem, etc.).

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"GameplayAbilities",        // FUWReactionMessage uses GAS-adjacent types
			"UEWorldsCore",             // UWSimulationTags + core delegates
			"UWSimulation",             // FUWReactionMessage payload struct
			"ThermoForge",              // UThermoForgeSubsystem queried from Thermal bridge
		});

		// ── Private dependencies ─────────────────────────────────────
		// Referenced only from .cpp files.

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"GameplayMessageRuntime",   // UGameplayMessageSubsystem::BroadcastMessage
			"NetCore",                  // Replicated MaterialTag (push model / lifetime)
			"AssetRegistry",            // ScanAndRegisterAllMaterials via FAssetRegistryModule
		});
	}
}
