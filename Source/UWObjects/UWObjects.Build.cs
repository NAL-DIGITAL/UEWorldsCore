// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWObjects : ModuleRules
{
	public UWObjects(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"UEWorldsCore",
			"UWCharacter"       // UWCinematicTrigger references AUWCharacter
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"UWInventory",              // UWDoor key check
			"GameplayAbilities",        // UWEffectVolume applies GAS effects
			"Niagara",
			"LevelSequence",
			"MovieScene",
			"GeometryCollectionEngine",
			"NavigationSystem"
		});
	}
}
