// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWPsych : ModuleRules
{
	public UWPsych(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// ── Public dependencies ──────────────────────────────────────
		// Modules whose types appear in our PUBLIC headers (FGameplayAttributeData,
		// UAttributeSet, FGameplayTag, UWSimulationTags namespace, FUWReactionMessage).

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayAbilities",        // UAttributeSet, FGameplayAttributeData
			"GameplayTags",             // FGameplayTag, FNativeGameplayTag
			"GameplayTasks",            // GAS task dependency
			"UEWorldsCore",             // UWTags namespace (Personality_*, Emotion_*, Goal_*)
			"UWSimulation",             // FUWReactionMessage payload struct
		});

		// ── Private dependencies ─────────────────────────────────────
		// Referenced only from .cpp files.

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"NetCore",                  // DOREPLIFETIME / push-model replication helpers
			"GameplayMessageRuntime",   // UGameplayMessageSubsystem::RegisterListener / BroadcastMessage
		});
	}
}
