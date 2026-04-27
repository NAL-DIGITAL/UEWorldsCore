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
			"CableComponent",      // UCableComponent for grapple hook visual cable
			"UWObjects"            // UWWater.h included in UWCharacter.cpp only (private, not public)
		});

		// Break circular dependency: UWCharacter <-> UWObjects
		CircularlyReferencedDependentModules.AddRange(new string[]
		{
			"UWObjects"
		});
	}
}
