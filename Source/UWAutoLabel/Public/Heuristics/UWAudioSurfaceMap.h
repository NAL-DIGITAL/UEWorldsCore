// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

namespace UWAutoLabelAudio
{
    /** Map material tag -> audio surface tag. Returns empty tag if no mapping. */
    UWAUTOLABEL_API FGameplayTag GetSurfaceTag(const FGameplayTag& MaterialTag);
}
