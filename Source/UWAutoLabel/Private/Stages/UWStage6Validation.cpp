// Copyright NALWorlds Team. All Rights Reserved.

#include "Stages/UWStage6Validation.h"
#include "TagProfile/UWAxisDefinitions.h"

namespace
{
    struct FConflictRule
    {
        FName MaterialTag;
        FName ConflictingReactionTag;
    };
    static const FConflictRule Conflicts[] = {
        { FName(TEXT("UW.Taxonomy.Material.Glass")), FName(TEXT("UW.Reaction.Flammable")) },
        { FName(TEXT("UW.Taxonomy.Material.Stone")), FName(TEXT("UW.Reaction.Flammable")) },
        { FName(TEXT("UW.Taxonomy.Material.Metal")), FName(TEXT("UW.Reaction.Flammable")) }
    };
}

FUWStageResult UUWStage6Validation::Run(FUWTagProfile& InOutProfile, const FUWStageContext& Context)
{
    // Conflict resolution: material vs reaction.
    // Note: we mutate the Reaction axis in-place via Axes[].Tags rewrite because the
    // canonical FUWTagProfile::SetAxis() merge rule (Task 5) rejects writes whose
    // confidence is less-than-or-equal to existing — and we deliberately want to keep
    // the existing confidence number while shrinking the tag set.
    const FUWAxisProfile* MaterialAxis = InOutProfile.FindAxis(UWAutoLabelAxes::Material);
    FUWAxisProfile* ReactionAxisMutable = InOutProfile.Axes.Find(UWAutoLabelAxes::Reaction);
    if (MaterialAxis && ReactionAxisMutable)
    {
        FGameplayTagContainer Updated = ReactionAxisMutable->Tags;
        for (const FConflictRule& Rule : Conflicts)
        {
            const FGameplayTag MaterialTag = FGameplayTag::RequestGameplayTag(Rule.MaterialTag, false);
            const FGameplayTag ReactionTag = FGameplayTag::RequestGameplayTag(Rule.ConflictingReactionTag, false);
            if (MaterialTag.IsValid() && ReactionTag.IsValid()
                && MaterialAxis->Tags.HasTagExact(MaterialTag)
                && Updated.HasTagExact(ReactionTag))
            {
                Updated.RemoveTag(ReactionTag);
            }
        }
        if (Updated.Num() != ReactionAxisMutable->Tags.Num())
        {
            ReactionAxisMutable->Tags = Updated;
        }
    }

    InOutProfile.RecomputeReviewFlag(ReviewThreshold);

    FUWStageResult R; R.Status = EUWStageStatus::Updated; return R;
}
