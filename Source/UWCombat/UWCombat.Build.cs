// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWCombat : ModuleRules
{
	public UWCombat(ReadOnlyTargetRules Target) : base(Target)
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
			"UWCharacter"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Niagara",
			"UMG",
			"ALSXT"                // UUWCombatReactionBridge → ALSXTImpactReactionComponent
		});
	}
}
