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
			"UEWorldsCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Niagara",
			"LevelSequence",
			"MovieScene",
			"GeometryCollectionEngine",
			"NavigationSystem"
		});
	}
}
