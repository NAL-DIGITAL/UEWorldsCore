// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWTests : ModuleRules
{
	public UWTests(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// BCrypt CNG for SHA-256 in E2E artifact tests (Win Vista+, always available)
		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			PublicSystemLibraries.Add("Bcrypt.lib");
		}

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"GameplayAbilities",
			"GameplayTasks",
			"Json",
			"JsonUtilities",
			"HTTPServer",
			"NetCore",
			"EnhancedInput",
			"NavigationSystem",
			"GeometryCore",            // FDynamicMesh3, FDynamicMeshAABBTree3 (BreachableWall raycast tests)
			"GeometryFramework",       // UDynamicMeshComponent::ProcessMesh
			"GeometryScriptingCore",   // AppendBox to build a known test wall
			"SignificanceManager",
			"ALS",                 // Bridge tests reference ALS types
			"ALSXT",               // Bridge tests reference ALSXT types
			"LuaMachine",          // the Lua extension seam tests run real script through UWLuaState
			// All UEWorldsCore modules
			"UEWorldsCore",
			"UWCreator",
			"UWTaxonomy",
			"UWAutoLabel",
			"UWCharacter",
			"UWObjects",
			"UWEnvironment",
			"UWCombat",
			"UWInventory",
			"UWSocial",
			"UWAI",
			"UWProgression",
			"UWGameplay",
			"UWFlowNodes",
			"Flow",                // UFlowNode/UFlowAsset, for the dialogue flow-node probes
			"UWCommonUI",
			"UWAnimation",
			"UWAvatar",
			"UWAvatarUI",
			"UWSimulation",
			"UWSimHarness",
			"UWMaterial",
			"UWBio",
			"UWPsych",
			"UWEcoSim",
			"UWMacroEconomy",
			"UMG",                 // UDragDropOperation base
			"CommonUI",            // UCommonActivatableWidget base, for the dialogue widget probe
			"CommonInput",
			"ModularGameplayExperiences",
			"PCG",                 // PCG taxonomy tests
			"AIModule"             // EQS types (UEnvQueryGenerator, UEnvQueryContext)
		});
	}
}
