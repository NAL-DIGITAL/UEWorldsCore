// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

namespace UWAutoLabelReactions
{
    /** Compute reaction tags implied by a set of material tags. */
    UWAUTOLABEL_API FGameplayTagContainer ForMaterials(const FGameplayTagContainer& MaterialTags);
}
