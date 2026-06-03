// Copyright NALWorlds Team. All Rights Reserved.

#include "TagProfile/UWTagProfile.h"

bool FUWTagProfile::SetAxis(FName Axis, const FUWAxisProfile& NewProfile, FName Stage)
{
    const FUWAxisProfile* Existing = Axes.Find(Axis);
    if (Existing && Existing->bHumanOverride && !NewProfile.bHumanOverride)
    {
        return false;
    }
    if (Existing && !Existing->bHumanOverride && NewProfile.Confidence < Existing->Confidence)
    {
        return false;
    }
    Axes.Add(Axis, NewProfile);

    FUWStageProvenance Entry;
    Entry.Stage = Stage;
    Entry.Axis = Axis;
    Entry.Source = NewProfile.Source;
    Entry.Confidence = NewProfile.Confidence;
    Entry.Timestamp = FDateTime::UtcNow();
    Provenance.Add(Entry);

    LastUpdated = Entry.Timestamp;
    return true;
}

const FUWAxisProfile* FUWTagProfile::FindAxis(FName Axis) const
{
    return Axes.Find(Axis);
}

void FUWTagProfile::RecomputeReviewFlag(float ReviewThreshold)
{
    // An axis is "non-empty" if it has been recorded in the map at all (a stage wrote it).
    // Any such axis whose confidence is below the gate threshold flags the profile for review.
    for (const TPair<FName, FUWAxisProfile>& Pair : Axes)
    {
        if (Pair.Value.Confidence < ReviewThreshold)
        {
            bRequiresReview = true;
            return;
        }
    }
    bRequiresReview = false;
}

FGameplayTagContainer FUWTagProfile::GetAllTags() const
{
    FGameplayTagContainer Combined;
    for (const TPair<FName, FUWAxisProfile>& Pair : Axes)
    {
        Combined.AppendTags(Pair.Value.Tags);
    }
    return Combined;
}
