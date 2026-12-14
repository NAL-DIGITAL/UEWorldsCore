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
			"LGUI",             // 3D UI framework (raycaster source base class)

			// UEWorldsCore modules
			"UEWorldsCore",
			"UWCharacter",      // Character types, UWCharacter class, GAS attributes
			"UWInventory",      // Inventory widget
			"UWProgression",    // Quest widget
			"UWSocial",         // Dialogue widget (UWDialogueComponent/Subsystem/Tree)
			"GameplayAbilities" // GAS attribute change delegates
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"UWCombat"          // Shield attribute display (UWOverlayWidgetController.cpp only)
		});
	}
}
