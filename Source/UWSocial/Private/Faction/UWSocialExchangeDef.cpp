// Copyright NALWorlds Team. All Rights Reserved.

#include "Faction/UWSocialExchangeDef.h"

bool UUWSocialExchangeDef::CanExchange(const FGameplayTagContainer& InitiatorTags,
                                       const FGameplayTagContainer& TargetTags,
                                       int32 ReputationBetween) const
{
    if (ReputationBetween < MinReputation || ReputationBetween > MaxReputation)
    {
        return false;
    }
    // An empty query matches by default — designers can leave the query
    // blank when they don't care about the participant's tag state.
    if (!InitiatorQuery.IsEmpty() && !InitiatorQuery.Matches(InitiatorTags))
    {
        return false;
    }
    if (!TargetQuery.IsEmpty() && !TargetQuery.Matches(TargetTags))
    {
        return false;
    }
    return true;
}
