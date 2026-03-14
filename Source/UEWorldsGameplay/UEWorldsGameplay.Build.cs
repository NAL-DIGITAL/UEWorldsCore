// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UEWorldsGameplay : ModuleRules
{
	public UEWorldsGameplay(ReadOnlyTargetRules Target) : base(Target)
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
			"ALS",  // For AAlsCharacter base class
			"SignificanceManager"  // For UWSignificanceComponent
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"NetCore",
			"NavigationSystem",
			"Niagara",              // For effects on primitives
			"InputCore",
			"Slate",
			"SlateCore",
			"LevelSequence",        // For UWCinematicTrigger
			"MovieScene",           // For UMovieSceneSequencePlayer
			"GeometryCollectionEngine",  // For UWDestructibleObject
			"CoreOnline",           // For FUniqueNetIdWrapper
			"OnlineSubsystem",
			"OnlineSubsystemUtils",
			"OUURuntime",           // Open Unreal Utilities
			"Json",                 // For JSON serialization in events
			"JsonUtilities",        // For JSON object helpers
			"UMG",                  // For UUserWidget (damage feedback, nameplates)
			"AIModule",             // For UBehaviorTree (AI subsystem, NPC data)
			"PakFile",              // For FPakPlatformFile (level loader)
			"HTTP"                  // For FHttpModule (level service)
		});

		// Editor-only dependencies for asset registry
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[]
			{
				"UnrealEd",
				"AssetRegistry"
			});
		}
		else
		{
			PrivateDependencyModuleNames.Add("AssetRegistry");
		}
	}
}
