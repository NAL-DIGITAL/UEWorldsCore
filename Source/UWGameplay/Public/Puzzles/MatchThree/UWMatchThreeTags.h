// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * Native gameplay tags for the Match-3 puzzle subsystem.
 *
 * Hierarchy:
 *   UW.Puzzle.MatchThree.Event.<Swapped|Matched|Cascaded|GameOver>
 *   UW.Puzzle.MatchThree.Special.<None|Bomb|Lightning|Rainbow|ColorBomb>
 */
namespace UWTags
{
    // --- Match-3 events (for GameplayMessageSubsystem broadcasts) ---
    extern UWGAMEPLAY_API FNativeGameplayTag MatchThree_Event_Swapped;
    extern UWGAMEPLAY_API FNativeGameplayTag MatchThree_Event_Matched;
    extern UWGAMEPLAY_API FNativeGameplayTag MatchThree_Event_Cascaded;
    extern UWGAMEPLAY_API FNativeGameplayTag MatchThree_Event_GameOver;

    // --- Match-3 special pieces ---
    extern UWGAMEPLAY_API FNativeGameplayTag MatchThree_Special_Bomb;
    extern UWGAMEPLAY_API FNativeGameplayTag MatchThree_Special_Lightning;
    extern UWGAMEPLAY_API FNativeGameplayTag MatchThree_Special_Rainbow;
    extern UWGAMEPLAY_API FNativeGameplayTag MatchThree_Special_ColorBomb;
}
