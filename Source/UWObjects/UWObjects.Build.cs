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

		CircularlyReferencedDependentModules.Add("UWCharacter");

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"UWInventory",              // UWDoor key check
			"GameplayAbilities",        // UWEffectVolume applies GAS effects
			"PhysicsCore",              // UPhysicalMaterial (UWPhysicsObject)
			"Niagara",
			"LevelSequence",
			"MovieScene",
			"GeometryCollectionEngine",
			"NavigationSystem",
			"AIModule"                  // UWFogBank uses AIPerceptionComponent
		});
	}
}
