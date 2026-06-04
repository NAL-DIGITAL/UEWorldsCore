// Copyright NALWorlds Team. All Rights Reserved.

#include "Stages/UWVisionLocalAdapter.h"
#include "TagProfile/UWTagProfile.h"
#include "TagProfile/UWAxisDefinitions.h"
#include "GameplayTagContainer.h"

namespace
{
    /** CLIP-style label → canonical taxonomy tag name.
     *  Only entries whose target tag is registered in UWTaxonomyTags will succeed
     *  at runtime via FGameplayTag::RequestGameplayTag(..., bErrorIfNotFound=false). */
    static const TMap<FString, FString>& GetLabelToTagMap()
    {
        static const TMap<FString, FString> Map = {
            { TEXT("chair"),      TEXT("UW.Taxonomy.Category.Furniture.Chair") },
            { TEXT("table"),      TEXT("UW.Taxonomy.Category.Furniture.Table") },
            { TEXT("lamp"),       TEXT("UW.Taxonomy.Category.Lighting.Lamp") },
            { TEXT("crate"),      TEXT("UW.Taxonomy.Category.Prop.Crate") },
            { TEXT("barrel"),     TEXT("UW.Taxonomy.Category.Prop.Barrel") },
            { TEXT("rock"),       TEXT("UW.Taxonomy.Category.Natural.Rock.Boulder") },
            { TEXT("bookshelf"),  TEXT("UW.Taxonomy.Category.Furniture.Shelf") },
            { TEXT("shelf"),      TEXT("UW.Taxonomy.Category.Furniture.Shelf") },
            { TEXT("streetlamp"), TEXT("UW.Taxonomy.Category.Lighting.Lamp") },
        };
        return Map;
    }
}

bool FUWVisionLocalAdapter::ApplyToProfile(const FUWVisionLocalResult& R, FUWTagProfile& P)
{
    const FString Lower = R.Label.ToLower();
    const FString* TagName = GetLabelToTagMap().Find(Lower);
    if (!TagName)
    {
        return false;
    }
    const FGameplayTag T = FGameplayTag::RequestGameplayTag(FName(**TagName), false);
    if (!T.IsValid())
    {
        return false;
    }

    FUWAxisProfile Axis;
    Axis.Confidence = R.Score;
    Axis.Source = FName(TEXT("siglip-local"));
    Axis.Tags.AddTag(T);
    P.SetAxis(UWAutoLabelAxes::Taxonomy, Axis, FName(TEXT("Stage1_WholeMeshVision")));
    return true;
}
