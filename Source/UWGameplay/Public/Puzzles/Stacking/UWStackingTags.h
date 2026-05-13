// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * Native gameplay tags for the Stacking / Tetris-like puzzle subsystem.
 *
 * Hierarchy:
 *   UW.Puzzle.Stacking.Event.<Spawn|Move|Lock|LineClear|GameOver>
 *   UW.Puzzle.Stacking.Shape.<I|O|T|L|J|S|Z|Custom>
 */
namespace UWTags
{
    // --- Stacking events ---
    extern UWGAMEPLAY_API FNativeGameplayTag Stacking_Event_Spawn;
    extern UWGAMEPLAY_API FNativeGameplayTag Stacking_Event_Move;
    extern UWGAMEPLAY_API FNativeGameplayTag Stacking_Event_Lock;
    extern UWGAMEPLAY_API FNativeGameplayTag Stacking_Event_LineClear;
    extern UWGAMEPLAY_API FNativeGameplayTag Stacking_Event_GameOver;

    // --- Stacking shapes ---
    extern UWGAMEPLAY_API FNativeGameplayTag Stacking_Shape_I;
    extern UWGAMEPLAY_API FNativeGameplayTag Stacking_Shape_O;
    extern UWGAMEPLAY_API FNativeGameplayTag Stacking_Shape_T;
    extern UWGAMEPLAY_API FNativeGameplayTag Stacking_Shape_L;
    extern UWGAMEPLAY_API FNativeGameplayTag Stacking_Shape_J;
    extern UWGAMEPLAY_API FNativeGameplayTag Stacking_Shape_S;
    extern UWGAMEPLAY_API FNativeGameplayTag Stacking_Shape_Z;
    extern UWGAMEPLAY_API FNativeGameplayTag Stacking_Shape_Custom;
}
