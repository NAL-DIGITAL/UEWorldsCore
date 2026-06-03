// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWAutoLabel : ModuleRules
{
    public UWAutoLabel(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "GameplayTags",
            "DeveloperSettings",
            "UEWorldsCore",
            "UWTaxonomy"
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "HTTP",
            "Json",
            "JsonUtilities",
            "ImageWrapper",
            "RenderCore",
            "RHI",
            "UWVisionTagger"
        });
    }
}
