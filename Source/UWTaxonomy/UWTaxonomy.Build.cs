// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWTaxonomy : ModuleRules
{
	public UWTaxonomy(ReadOnlyTargetRules Target) : base(Target)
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
			"HTTP",
			"HTTPServer",        // UWTaxonomyRouteProvider route handler types
			"UWCreator",         // UWTaxonomyRouteProvider (IUWHttpRouteProvider)
			"ImageWrapper",
			"Json",
			"JsonUtilities",
			"RenderCore",
			"RHI"
		});
	}
}
