// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWAvatarUI : ModuleRules
{
	public UWAvatarUI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"UMG",
			"Slate",
			"SlateCore",
			"UWAvatar",
			"UWCommonUI",
			"CommonUI",
			"CommonGame"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"InputCore",
			"GameplayTags",
			"RenderCore",
			"UEWorldsCore"
		});
	}
}
