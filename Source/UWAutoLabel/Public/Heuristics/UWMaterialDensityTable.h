// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

namespace UWAutoLabelMaterials
{
    /** Density in kg/m^3 for a material tag. Defaults to 1000 if unknown. */
    UWAUTOLABEL_API float GetDensityKgPerM3(const FGameplayTag& MaterialTag);
}
