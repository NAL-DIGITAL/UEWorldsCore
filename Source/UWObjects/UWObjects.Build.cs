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
			"GameplayAbilities"         // UWEffectVolume.h exposes FActiveGameplayEffectHandle
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"PhysicsCore",              // UPhysicalMaterial (UWPhysicsObject)
			"Niagara",
			"LevelSequence",
			"MovieScene",
			"GeometryCollectionEngine",
			"NavigationSystem",
			"AIModule",                 // UWFogBank uses AIPerceptionComponent
			"NetCore",                  // PushModel (MARK_PROPERTY_DIRTY_FROM_NAME)
			"UWCharacter",              // UWWater.cpp (AUWCharacter::ModifyMetric, EnterWater, etc.)
			"UWInventory",              // UWDoor key check, UWChest loot, UWShopDisplay, UWExtractionZone
			"UWGameplay",               // UWDropper implements IUWOfflineTickable
			"UWProgression"             // UWPurchasePad uses UWEconomySubsystem
		});

		// Break circular dependency: UWCharacter <-> UWObjects and UWInventory chain.
		// UWGameplay also depends on UWObjects (game modes, starter kits) so it must be circular.
		CircularlyReferencedDependentModules.AddRange(new string[]
		{
			"UWCharacter",
			"UWInventory",
			"UWGameplay"
		});
	}
}
