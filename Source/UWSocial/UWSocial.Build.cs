// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWSocial : ModuleRules
{
	public UWSocial(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"GameplayAbilities",      // FSoftClassPath -> UGameplayEffect in UWSocialExchangeDef
			"UEWorldsCore",
			"UWCharacter",
			"Inkpot"                  // UWInkAdapter.h (Public) uses FInkpotValue
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"CoreOnline",
			"OnlineSubsystem",
			"OnlineSubsystemUtils",
			"UMG",
			"Slate",
			"SlateCore",
			"UWProgression",
			"UWInventory",
			"UWAI"
		});
	}
}
