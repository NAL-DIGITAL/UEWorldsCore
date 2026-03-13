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
			"VaRest",  // For HTTP API requests
			"Json",
			"JsonUtilities",
			"AIModule"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"NetCore",
			"NavigationSystem",
			"Niagara",
			"HTTP",
			"PakFile",
			"InputCore",
			"Slate",
			"SlateCore",
			"UMG",  // For nameplate widgets
			"LevelSequence",  // For UWCinematicTrigger
			"MovieScene",  // For UMovieSceneSequencePlayer
			"GeometryCollectionEngine",  // For UWDestructibleObject
			"CoreOnline",  // For FUniqueNetIdWrapper
			"OnlineSubsystem",
			"OnlineSubsystemUtils"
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
