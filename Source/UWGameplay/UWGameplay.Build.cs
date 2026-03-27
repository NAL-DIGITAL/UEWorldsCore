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

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"UWCreator",         // Housing subsystem + UWGameStateRouteProvider (IUWHttpRouteProvider)
			"UWObjects",         // Game modes reference primitives (UWCheckpoint)
			"UWAI",              // StarterKits reference AUWPetCompanion
			"UWSocial",          // Event subsystem references moderation
			"LuaMachine",        // StarterKits Lua template execution via UWLuaState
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
			"HTTPServer",        // UWGameStateRouteProvider route handler types
			"NavigationSystem",  // UWGameStateRouteProvider player moveTo
			"AIModule",          // UWGameStateRouteProvider player moveTo (SimpleMoveToLocation)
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
