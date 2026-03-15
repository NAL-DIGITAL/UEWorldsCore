// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWCommonUI : ModuleRules
{
	public UWCommonUI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"Slate",
			"SlateCore",
			"UMG",
			"GameplayTags",
			"CommonUI",
			"CommonInput",

			// UEWorldsCore modules
			"UEWorldsCore",
			"UWCharacter",      // Character types, UWCharacter class
			"UWInventory",      // Inventory widget
			"UWProgression"     // Quest widget
		});

	}
}
