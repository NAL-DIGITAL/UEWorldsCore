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
			"NNE"              // ML/UWOnnxModel.h — shared ONNX inference wrapper
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"DeveloperSettings", // UUWEconomySettings extends UDeveloperSettings
			"HTTP",            // UWPaymentClient HTTP requests
			"Json",            // JSON serialization for payment payloads
			"JsonUtilities",
			"LuaMachine",       // Lua scripting via rdeioris/LuaMachine
			"NavigationSystem", // Agent commands: NavMesh movement
			"UMG"              // Agent testing: CreateWidget, AddToViewport
		});
	}
}
