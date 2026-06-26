// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWCharacter : ModuleRules
{
	public UWCharacter(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"EnhancedInput",       // Enhanced Input System (public — UWInputComponent.h exposes it)
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"UEWorldsCore",
			"ALS",
			"ALSXT",               // AAlsxtCharacterAdvanced base class
			"SignificanceManager"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"InputCore",
			"CommonInput",         // Platform detection (ECommonInputType)
			"NavigationSystem",
			"Niagara",
			"Slate",
			"SlateCore",
			"UMG",
			"HTTP",                // Avatar UGC subsystem (FHttpModule::Get)
			"Json",                // Avatar UGC subsystem (JSON serialization)
			"JsonUtilities",
			"VRExpansionPlugin",   // VR hand provider (private — doesn't leak to dependents)
			"HeadMountedDisplay",  // HMD queries for VR detection
			"IKRig",               // UIKRetargeter (VRMRetargeter property)
			"NetCore",             // PushModel (MarkPropertyDirty)
			"CableComponent"       // UCableComponent for grapple hook visual cable
			// UWObjects intentionally NOT a dependency:
			// AUWWater calls AUWCharacter::EnterWater (one-way: UWObjects depends on UWCharacter).
			// To prevent a cyclic DLL import that Windows cannot resolve at editor startup,
			// AUWCharacter's water-interaction API takes AActor* instead of AUWWater*.
			// Runtime type is still AUWWater* — the caller (AUWWater itself) supplies `this`.
		});
	}
}
