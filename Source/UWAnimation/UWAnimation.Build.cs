// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWAnimation : ModuleRules
{
	public UWAnimation(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"NNE",                   // Neural Network Engine (ONNX inference)
			"AnimGraphRuntime",      // Custom anim nodes
			"UEWorldsCore",
			"UWCharacter",
			"ALS"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"UWAI"                   // Personality/emotion access for style mapping
		});
	}
}
