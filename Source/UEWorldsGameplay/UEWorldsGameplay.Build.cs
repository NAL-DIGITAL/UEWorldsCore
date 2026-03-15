// Copyright NALWorlds Team. All Rights Reserved.
// LEGACY MODULE — kept for backward compatibility. All code moved to domain modules.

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
			"UEWorldsCore"
		});
	}
}
