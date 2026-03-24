// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWCreator : ModuleRules
{
	public UWCreator(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"GameplayAbilities",
			"Json",
			"JsonUtilities",
			"HTTPServer",
			"UEWorldsCore",
			"UWTaxonomy",
			"UWCharacter",
			"UWGameplay",
			"UWProgression",
			"UWInventory",
			"PCG"                  // Public: UWPCGTaxonomySource.h inherits UPCGSettings
		});

		CircularlyReferencedDependentModules.Add("UWGameplay");

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"Sockets",
			"Networking",
			"NavigationSystem",
			"AIModule",
			"OUURuntime"
		});
	}
}
