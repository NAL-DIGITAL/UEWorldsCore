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
			"PCG"                  // Public: UWPCGTaxonomySource.h inherits UPCGSettings
		});

		// UWTaxonomy, UWCharacter, UWGameplay, UWProgression, UWInventory, NavigationSystem,
		// AIModule removed — route handlers moved to per-module IUWHttpRouteProvider implementations:
		//   UWGameplay/Routes/UWGameStateRouteProvider (game state, player, observer, quest routes)
		//   UWTaxonomy/Routes/UWTaxonomyRouteProvider  (taxonomy, vision routes)

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"OUURuntime",
			"Sockets",
			"UWInteraction"            // UWPlacementComponent ties Instigator/Target components
		});
	}
}
