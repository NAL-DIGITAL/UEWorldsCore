// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

namespace UWTags
{
    // === UW.Physics.Mass — coarse mass class for simulation defaults ===
    extern UEWORLDSCORE_API FNativeGameplayTag Physics_Mass_Light;     // < 1 kg
    extern UEWORLDSCORE_API FNativeGameplayTag Physics_Mass_Medium;    // 1-25 kg
    extern UEWORLDSCORE_API FNativeGameplayTag Physics_Mass_Heavy;     // 25-250 kg
    extern UEWORLDSCORE_API FNativeGameplayTag Physics_Mass_Massive;   // > 250 kg

    // === UW.Physics.Damping — friction / damping defaults ===
    extern UEWORLDSCORE_API FNativeGameplayTag Physics_Damping_Low;
    extern UEWORLDSCORE_API FNativeGameplayTag Physics_Damping_Medium;
    extern UEWORLDSCORE_API FNativeGameplayTag Physics_Damping_High;
}
