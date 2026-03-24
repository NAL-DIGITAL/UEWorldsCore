// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWGameplay : ModuleRules
{
	public UWGameplay(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"UEWorldsCore",
			"UWCharacter",
			"UWInventory",       // Save helpers (public header) expose inventory types
			"UWProgression",     // Save helpers (public header) expose quest types
			"SignificanceManager"
		});

		CircularlyReferencedDependentModules.Add("UWCreator");

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"UWCreator",         // Housing subsystem uses UWWorldSerializer
			"UWCombat",
			"UWObjects",         // Game modes reference primitives (UWCheckpoint)
			"UWSocial",          // Event subsystem references moderation
			"CoreOnline",
			"OnlineSubsystem",
			"OnlineSubsystemUtils",
			"NetCore",
			"OUURuntime",
			"Json",
			"JsonUtilities",
			"InputCore",
			"Slate",
			"SlateCore",
			"UMG",
			"PakFile",
			"HTTP",
			"AssetRegistry",
			"ModularGameplayExperiences",
			"Niagara"                    // FUWFeedbackEffect references UNiagaraSystem
		});

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}
	}
}
