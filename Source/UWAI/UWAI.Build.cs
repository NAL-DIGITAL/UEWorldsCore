// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWAI : ModuleRules
{
	public UWAI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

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
			"StructUtils"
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
			"ProceduralDungeon"      // UWDungeonGenerator pacing-aware room selection
		});
	}
}
