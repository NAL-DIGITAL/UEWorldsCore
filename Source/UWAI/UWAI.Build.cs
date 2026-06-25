// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWAI : ModuleRules
{
	public UWAI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// UWAI is a heavy module (Mass + RPAI + ALSXT + AIModule).
		// Cap unity batch size so 32-bit cl.exe heap is not exhausted
		// during PCH creation on machines with smaller paging files.
		MinSourceFilesForUnityBuildOverride = 32;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"Json",
			"JsonUtilities",
			"UEWorldsCore",
			"UWCharacter",
			"MassEntity",
			"MassCore",               // UE5.8: FMassFragment/FMassElement/FTransformFragment + TStructTypeBitSet split out of MassEntity into MassCore
			"StructUtils",
			"OnlineSubsystem",       // FUniqueNetIdWrapper::ToString in pet save serialization
			"OnlineSubsystemUtils"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"AIModule",
			"NavigationSystem",
			"HTTP",
			"ALS",                   // AAlsCharacter (UWNPCCharacter → AUWCharacter → AAlsCharacter)
			"ALSXT",                 // AAlsxtCharacter virtuals (AUWCharacter → AAlsxtCharacterAdvanced → AAlsxtCharacter)
			"ReasonablePlanningAI",  // GOAP planner, composer, brain component
			"UWCombat",              // Combat-AI bridge (damage events, aggro)
			"SmartObjectsModule",    // Environment affordance queries (Task 7)
			"GameplayAbilities",     // GAS for CombatProfile ability refs
			"MassCommon",            // FTransformFragment, FAgentRadiusFragment
			"MassMovement",          // FMassVelocityFragment, FMassForceFragment
			"MassRepresentation",    // ISM rendering for Mass-layer NPCs
			"MassSignals",           // Inter-entity signal messaging
			"MassActors",            // Actor representation management
			"MassSpawner",           // Entity spawning and pooling
			"MassLOD",               // LOD management
			"MassSimulation",        // Core simulation framework
			"ProceduralDungeon",     // UWDungeonGenerator pacing-aware room selection
			"UWProgression"          // UUWMarketplaceSubsystem (pet trade listings)
		});
	}
}
