using UnrealBuildTool;

public class GFRemoteControl : ModuleRules
{
	public GFRemoteControl(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"UEWorldsCore",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"HTTPServer",
			"AIModule",
			"NavigationSystem",
			"RenderCore",
			"RHI",
			"ImageCore",
			"Json",
			"JsonUtilities",
			"UWGameplay",        // Replaces legacy UEWorldsGameplay
		});
	}
}
