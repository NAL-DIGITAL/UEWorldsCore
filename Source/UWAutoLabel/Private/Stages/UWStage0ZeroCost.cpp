// Copyright NALWorlds Team. All Rights Reserved.

#include "Stages/UWStage0ZeroCost.h"
#include "TagProfile/UWAxisDefinitions.h"
#include "GameplayTagsManager.h"
#include "Engine/StaticMesh.h"

namespace
{
    struct FKeywordRule
    {
        const TCHAR* Keyword;
        const TCHAR* TagStr;
        float Confidence;
    };

    static const FKeywordRule TaxonomyRules[] = {
        { TEXT("chair"),   TEXT("UW.Taxonomy.Category.Furniture.Chair"),                 0.6f },
        { TEXT("table"),   TEXT("UW.Taxonomy.Category.Furniture.Table"),                 0.6f },
        { TEXT("bed"),     TEXT("UW.Taxonomy.Category.Furniture.Bed"),                   0.6f },
        { TEXT("shelf"),   TEXT("UW.Taxonomy.Category.Furniture.Shelf"),                 0.6f },
        { TEXT("crate"),   TEXT("UW.Taxonomy.Category.Prop.Crate"),                      0.7f },
        { TEXT("barrel"),  TEXT("UW.Taxonomy.Category.Prop.Barrel"),                     0.7f },
        { TEXT("pot"),     TEXT("UW.Taxonomy.Category.Prop.Pot"),                        0.6f },
        { TEXT("lantern"), TEXT("UW.Taxonomy.Category.Prop.Lantern"),                    0.7f },
        { TEXT("torch"),   TEXT("UW.Taxonomy.Category.Lighting.Torch"),                  0.7f },
        { TEXT("lamp"),    TEXT("UW.Taxonomy.Category.Lighting.Lamp"),                   0.7f },
        { TEXT("door"),    TEXT("UW.Taxonomy.Category.Structure.Door"),                  0.7f },
        { TEXT("window"),  TEXT("UW.Taxonomy.Category.Structure.Window"),                0.7f },
        { TEXT("wall"),    TEXT("UW.Taxonomy.Category.Structure.Wall"),                  0.6f },
        { TEXT("floor"),   TEXT("UW.Taxonomy.Category.Structure.Floor"),                 0.6f },
        { TEXT("rock"),    TEXT("UW.Taxonomy.Category.Natural.Rock.Boulder"),            0.6f },
        { TEXT("boulder"), TEXT("UW.Taxonomy.Category.Natural.Rock.Boulder"),            0.7f },
        { TEXT("tree"),    TEXT("UW.Taxonomy.Category.Natural.Vegetation.Tree"),         0.7f },
        { TEXT("bush"),    TEXT("UW.Taxonomy.Category.Natural.Vegetation.Bush"),         0.7f },
        { TEXT("pine"),    TEXT("UW.Taxonomy.Category.Natural.Vegetation.Tree"),         0.6f },
        { TEXT("oak"),     TEXT("UW.Taxonomy.Category.Natural.Vegetation.Tree"),         0.6f }
    };

    static const FKeywordRule MaterialRules[] = {
        { TEXT("wood"),    TEXT("UW.Taxonomy.Material.Wood"),    0.6f },
        { TEXT("wooden"),  TEXT("UW.Taxonomy.Material.Wood"),    0.7f },
        { TEXT("metal"),   TEXT("UW.Taxonomy.Material.Metal"),   0.6f },
        { TEXT("steel"),   TEXT("UW.Taxonomy.Material.Metal"),   0.7f },
        { TEXT("iron"),    TEXT("UW.Taxonomy.Material.Metal"),   0.7f },
        { TEXT("brass"),   TEXT("UW.Taxonomy.Material.Metal"),   0.7f },
        { TEXT("stone"),   TEXT("UW.Taxonomy.Material.Stone"),   0.7f },
        { TEXT("glass"),   TEXT("UW.Taxonomy.Material.Glass"),   0.8f },
        { TEXT("fabric"),  TEXT("UW.Taxonomy.Material.Fabric"),  0.7f }
    };

    struct FPathPrior
    {
        const TCHAR* Segment;
        const TCHAR* TagStr;
        float Confidence;
    };

    static const FPathPrior PathPriors[] = {
        { TEXT("/Furniture/"), TEXT("UW.Taxonomy.Category.Furniture.Chair"), 0.2f }, // weak prior
        { TEXT("/Foliage/"),   TEXT("UW.Taxonomy.Category.Natural.Vegetation.Tree"), 0.3f },
        { TEXT("/Trees/"),     TEXT("UW.Taxonomy.Category.Natural.Vegetation.Tree"), 0.5f },
        { TEXT("/Rocks/"),     TEXT("UW.Taxonomy.Category.Natural.Rock.Boulder"), 0.4f },
        { TEXT("/Lighting/"),  TEXT("UW.Taxonomy.Category.Lighting.Lamp"), 0.4f }
    };

    static bool ContainsCI(const FString& In, const TCHAR* Sub)
    {
        return In.Contains(Sub, ESearchCase::IgnoreCase);
    }

    static void Apply(FUWTagProfile& Profile, FName Axis,
        const TCHAR* TagStr, float Confidence)
    {
        const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(TagStr), false);
        if (!Tag.IsValid()) return;
        FUWAxisProfile A = Profile.FindAxis(Axis) ? *Profile.FindAxis(Axis) : FUWAxisProfile{};
        A.Tags.AddTag(Tag);
        A.Confidence = FMath::Max(A.Confidence, Confidence);
        A.Source = TEXT("rule");
        Profile.SetAxis(Axis, A, TEXT("Stage0_ZeroCost"));
    }
}

FUWStageResult UUWStage0ZeroCost::Run(FUWTagProfile& InOutProfile, const FUWStageContext& Context)
{
    const FString& Path = InOutProfile.AssetPath;
    const FString Name = FPaths::GetBaseFilename(Path);
    const FString Lower = Name.ToLower();

    bool bChanged = false;

    for (const FKeywordRule& R : TaxonomyRules)
    {
        if (ContainsCI(Lower, R.Keyword))
        {
            Apply(InOutProfile, UWAutoLabelAxes::Taxonomy, R.TagStr, R.Confidence);
            bChanged = true;
        }
    }
    for (const FKeywordRule& R : MaterialRules)
    {
        if (ContainsCI(Lower, R.Keyword))
        {
            Apply(InOutProfile, UWAutoLabelAxes::Material, R.TagStr, R.Confidence);
            bChanged = true;
        }
    }
    for (const FPathPrior& P : PathPriors)
    {
        if (ContainsCI(Path, P.Segment))
        {
            Apply(InOutProfile, UWAutoLabelAxes::Taxonomy, P.TagStr, P.Confidence);
            bChanged = true;
        }
    }

    if (UStaticMesh* Mesh = Context.Mesh.Get())
    {
        const FBoxSphereBounds Bounds = Mesh->GetBounds();
        const FVector Extent = Bounds.BoxExtent;
        // Future: bbox-based size axis. Phase 1 leaves Spatial empty.
        (void)Extent;
    }

    FUWStageResult Result;
    Result.Status = bChanged ? EUWStageStatus::Updated : EUWStageStatus::NoChange;
    return Result;
}
