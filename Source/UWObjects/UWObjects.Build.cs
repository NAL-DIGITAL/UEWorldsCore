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
			"FieldSystemEngine",        // UWCollapsibleStructure: anchor/strain fields for Chaos collapse
			"GeometryFramework",        // UWBreachableWall: UDynamicMeshComponent
			"GeometryScriptingCore",    // UWBreachableWall: ApplyMeshBoolean (runtime hole cutting)
			"NavigationSystem",
			"AIModule",                 // UWFogBank uses AIPerceptionComponent
			"NetCore",                  // PushModel (MARK_PROPERTY_DIRTY_FROM_NAME)
			"UWCharacter",              // UWWater.cpp (AUWCharacter::ModifyMetric, EnterWater, etc.)
			"UWInventory",              // UWDoor key check, UWChest loot, UWShopDisplay, UWExtractionZone
			"UWProgression"             // UWPurchasePad uses UWEconomySubsystem
			// UWGameplay removed — IUWOfflineTickable moved to UEWorldsCore/Core/UWOfflineTickable.h
			// to break the UWObjects ↔ UWGameplay cyclic DLL import.
		});

		// Circular deps from UWObjects' side.
		// (UWGameplay no longer circular: interface moved to UEWorldsCore — see comment above.)
		CircularlyReferencedDependentModules.AddRange(new string[]
		{
			"UWCharacter",
			"UWInventory"
		});
	}
}
