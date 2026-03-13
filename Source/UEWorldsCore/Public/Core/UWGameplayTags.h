// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

namespace UWTags
{
    // Character Life States (replaces EUWDeathState)
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Character_Alive);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Character_Dying);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Character_Dead);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Character_Respawning);

    // Primitive States (replaces EUWPrimitiveState)
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Primitive_Inactive);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Primitive_Active);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Primitive_Disabled);

    // Score Event Types (replaces EUWScoreEvent)
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Score_Kill);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Score_Assist);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Score_Death);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Score_Suicide);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Score_Teamkill);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Score_Headshot);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Score_MultiKill);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Score_KillStreak);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Score_FirstBlood);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Score_ObjectiveCapture);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Score_ObjectiveDefend);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Score_FlagCapture);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Score_FlagReturn);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Score_Objective);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Score_Custom);

    // Score Context Tags (for ContextTags on FUWScoreEventData)
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Context_Kill_Headshot);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Context_Kill_Teamkill);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Context_Kill_FirstBlood);

    // Equipment Slots (replaces EUWEquipmentSlot)
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Slot_MainHand);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Slot_OffHand);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Slot_TwoHanded);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Slot_Head);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Slot_Chest);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Slot_Hands);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Slot_Legs);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Slot_Feet);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Slot_Accessory1);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Slot_Accessory2);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Slot_Back);

    // Damage Types
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Physical);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Fire);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Poison);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Fall);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Environment);

    // Modifier Operations
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Modifier_Op_Additive);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Modifier_Op_Multiplicative);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Modifier_Op_Override);

    // Team IDs
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Team_None);
    UE_DECLARE_GAMEPLAY_TAG_EXTERN(Team_Spectator);
}
