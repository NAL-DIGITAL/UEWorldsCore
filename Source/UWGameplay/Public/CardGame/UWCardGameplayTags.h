// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * Native gameplay tags for the card / deckbuilder framework.
 *
 * Hierarchy:
 *   UW.Card.Type.<Spell|Creature|Equipment|Artifact>
 *   UW.Card.Element.<Fire|Water|Earth|Air|Void>
 *   UW.Card.Event.<Drawn|Played|Discarded|Exiled>
 *   UW.Card.Phase.<Untap|Upkeep|Draw|Main|Combat|End>
 */
namespace UWTags
{
    // --- Card Types ---
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Type_Spell;
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Type_Creature;
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Type_Equipment;
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Type_Artifact;

    // --- Card Elements ---
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Element_Fire;
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Element_Water;
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Element_Earth;
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Element_Air;
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Element_Void;

    // --- Card Events (for GameplayMessageSubsystem broadcasts) ---
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Event_Drawn;
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Event_Played;
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Event_Discarded;
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Event_Exiled;

    // --- Card Phases ---
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Phase_Untap;
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Phase_Upkeep;
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Phase_Draw;
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Phase_Main;
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Phase_Combat;
    extern UWGAMEPLAY_API FNativeGameplayTag Card_Phase_End;
}
