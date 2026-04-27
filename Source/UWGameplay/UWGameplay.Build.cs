// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWGameplay : ModuleRules
{
	public UWGameplay(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// ── Public dependencies ──────────────────────────────────────
		// Only modules whose types appear in PUBLIC headers belong here.

		PublicDependencyModuleNames.AddRange(new string[]
		{
			// Engine core (needed everywhere)
			"Core",
			"CoreUObject",
			"Engine",

			// GAS — public headers expose TSubclassOf<UGameplayAbility>,
			// FGameplayAbilitySpecHandle (UWRoleTypes.h), FGameplayTag (many)
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",

			// NAL modules whose types appear in public headers
			"UEWorldsCore",        // Base primitives, signal system, core delegates
			"UWCharacter",         // Forward-declared AUWCharacter in mutator/save headers
			"UWInventory",         // UWSaveHelpers.h includes UWInventoryComponent.h
			"UWProgression",       // UWSaveHelpers.h includes UWQuestComponent.h
		});

		// ── Private dependencies ─────────────────────────────────────
		// Only referenced from .cpp files (Private/).

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// NAL sibling modules (private .cpp usage only)
			"UWCreator",                   // Housing subsystem + UWGameStateRouteProvider (IUWHttpRouteProvider)
			"UWObjects",                   // Game modes reference primitives (UWCheckpoint)
			"UWAI",                        // StarterKits reference AUWPetCompanion
			"UWSocial",                    // Event subsystem references moderation
			"LuaMachine",                  // StarterKits Lua template execution via UWLuaState

			// Networking / online (UWSessionSubsystem.cpp)
			"CoreOnline",
			"OnlineSubsystem",
			"OnlineSubsystemUtils",

			// Serialization (UWEventSubsystem.cpp JSON persist)
			"Json",
			"JsonUtilities",

			// Networking
			"NetCore",                     // PushModel (MARK_PROPERTY_DIRTY_FROM_NAME)


			// UI (UWScoreHUD — UUserWidget subclass)
			"Slate",
			"SlateCore",
			"UMG",

			// HTTP route provider (UWGameStateRouteProvider.cpp)
			"HTTP",
			"HTTPServer",

			// AI / navigation (UWGameStateRouteProvider player moveTo)
			"NavigationSystem",
			"AIModule",

			// Asset discovery (UWStarterKitSubsystem.cpp)
			"AssetRegistry",

			// Experience system (UWGameModeBase.cpp LoadExperience)
			"ModularGameplayExperiences",

			// Particles — only forward-declared in public header (TSoftObjectPtr<UNiagaraSystem>),
			// actual NiagaraComponent spawning is in FeedbackSubsystem.cpp
			"Niagara",
		});

		// NOTE: The following modules were previously listed but have NO actual
		// #include or symbol usage anywhere in UWGameplay source files. They have
		// been removed to reduce unnecessary coupling:
		//   - SignificanceManager  (was Public — zero references in .h/.cpp)
		//   - NetCore              (was Private — zero references in .h/.cpp)
		//   - OUURuntime           (was Private — zero references in .h/.cpp)
		//   - InputCore            (was Private — zero references in .h/.cpp)
		//   - PakFile              (was Private — zero references in .h/.cpp)
		//
		// If a future change needs any of these, add it back to Private.

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}
	}
}
