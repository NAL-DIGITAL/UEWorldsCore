// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UEWorldsCore : ModuleRules
{
	public UEWorldsCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"NetCore",
			"Json",
			"JsonUtilities",
			"OUURuntime",           // Open Unreal Utilities: frame scheduler, containers, entitlements
			"SignificanceManager"   // UE built-in: LOD/tick significance
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"HTTPServer",
			"Sockets",
			"Networking"
		});
	}
}
