// Copyright NALWorlds Team. All Rights Reserved.

#include "Heuristics/UWReactionRules.h"

namespace UWAutoLabelReactions
{
    FGameplayTagContainer ForMaterials(const FGameplayTagContainer& MaterialTags)
    {
        FGameplayTagContainer Out;
        const auto Add = [&Out](const TCHAR* Tag)
        {
            const FGameplayTag T = FGameplayTag::RequestGameplayTag(FName(Tag), false);
            if (T.IsValid()) { Out.AddTag(T); }
        };
        const FGameplayTag Wood   = FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Material.Wood"),   false);
        const FGameplayTag Fabric = FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Material.Fabric"), false);
        const FGameplayTag Metal  = FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Material.Metal"),  false);
        const FGameplayTag Glass  = FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Material.Glass"),  false);
        const FGameplayTag Ice    = FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Material.Ice"),    false);

        if (MaterialTags.HasTagExact(Wood) || MaterialTags.HasTagExact(Fabric))
        {
            Add(TEXT("UW.Reaction.Flammable"));
        }
        if (MaterialTags.HasTagExact(Metal))
        {
            Add(TEXT("UW.Reaction.Conductive"));
        }
        if (MaterialTags.HasTagExact(Glass))
        {
            Add(TEXT("UW.Reaction.Brittle"));
        }
        if (MaterialTags.HasTagExact(Ice))
        {
            Add(TEXT("UW.Reaction.Slippery"));
        }
        return Out;
    }
}
