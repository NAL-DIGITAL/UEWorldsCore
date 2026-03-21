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
			"NetCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"LuaMachine"       // Lua scripting via rdeioris/LuaMachine
		});
	}
}
