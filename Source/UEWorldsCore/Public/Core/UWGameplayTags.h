// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

// UE_DECLARE_GAMEPLAY_TAG_EXTERN does not include module API macro,
// which breaks cross-module linking on Windows. Use explicit declarations.
namespace UWTags
{
    // Character Life States (replaces EUWDeathState)
    extern UEWORLDSCORE_API FNativeGameplayTag State_Character_Alive;
    extern UEWORLDSCORE_API FNativeGameplayTag State_Character_Dying;
    extern UEWORLDSCORE_API FNativeGameplayTag State_Character_Dead;
    extern UEWORLDSCORE_API FNativeGameplayTag State_Character_Respawning;

    // Primitive States (replaces EUWPrimitiveState)
    extern UEWORLDSCORE_API FNativeGameplayTag State_Primitive_Inactive;
    extern UEWORLDSCORE_API FNativeGameplayTag State_Primitive_Active;
    extern UEWORLDSCORE_API FNativeGameplayTag State_Primitive_Disabled;

    // Score Event Types (replaces EUWScoreEvent)
    extern UEWORLDSCORE_API FNativeGameplayTag Score_Kill;
    extern UEWORLDSCORE_API FNativeGameplayTag Score_Assist;
    extern UEWORLDSCORE_API FNativeGameplayTag Score_Death;
    extern UEWORLDSCORE_API FNativeGameplayTag Score_Suicide;
    extern UEWORLDSCORE_API FNativeGameplayTag Score_Teamkill;
    extern UEWORLDSCORE_API FNativeGameplayTag Score_Headshot;
    extern UEWORLDSCORE_API FNativeGameplayTag Score_MultiKill;
    extern UEWORLDSCORE_API FNativeGameplayTag Score_KillStreak;
    extern UEWORLDSCORE_API FNativeGameplayTag Score_FirstBlood;
    extern UEWORLDSCORE_API FNativeGameplayTag Score_ObjectiveCapture;
    extern UEWORLDSCORE_API FNativeGameplayTag Score_ObjectiveDefend;
    extern UEWORLDSCORE_API FNativeGameplayTag Score_FlagCapture;
    extern UEWORLDSCORE_API FNativeGameplayTag Score_FlagReturn;
    extern UEWORLDSCORE_API FNativeGameplayTag Score_Objective;
    extern UEWORLDSCORE_API FNativeGameplayTag Score_Custom;

    // Score Context Tags (for ContextTags on FUWScoreEventData)
    extern UEWORLDSCORE_API FNativeGameplayTag Context_Kill_Headshot;
    extern UEWORLDSCORE_API FNativeGameplayTag Context_Kill_Teamkill;
    extern UEWORLDSCORE_API FNativeGameplayTag Context_Kill_FirstBlood;

    // Equipment Slots (replaces EUWEquipmentSlot)
    extern UEWORLDSCORE_API FNativeGameplayTag Slot_MainHand;
    extern UEWORLDSCORE_API FNativeGameplayTag Slot_OffHand;
    extern UEWORLDSCORE_API FNativeGameplayTag Slot_TwoHanded;
    extern UEWORLDSCORE_API FNativeGameplayTag Slot_Head;
    extern UEWORLDSCORE_API FNativeGameplayTag Slot_Chest;
    extern UEWORLDSCORE_API FNativeGameplayTag Slot_Hands;
    extern UEWORLDSCORE_API FNativeGameplayTag Slot_Legs;
    extern UEWORLDSCORE_API FNativeGameplayTag Slot_Feet;
    extern UEWORLDSCORE_API FNativeGameplayTag Slot_Accessory1;
    extern UEWORLDSCORE_API FNativeGameplayTag Slot_Accessory2;
    extern UEWORLDSCORE_API FNativeGameplayTag Slot_Back;

    // Damage Types
    extern UEWORLDSCORE_API FNativeGameplayTag Damage_Physical;
    extern UEWORLDSCORE_API FNativeGameplayTag Damage_Fire;
    extern UEWORLDSCORE_API FNativeGameplayTag Damage_Poison;
    extern UEWORLDSCORE_API FNativeGameplayTag Damage_Fall;
    extern UEWORLDSCORE_API FNativeGameplayTag Damage_Electric;
    extern UEWORLDSCORE_API FNativeGameplayTag Damage_Ice;
    extern UEWORLDSCORE_API FNativeGameplayTag Damage_Acid;
    extern UEWORLDSCORE_API FNativeGameplayTag Damage_Void;
    extern UEWORLDSCORE_API FNativeGameplayTag Damage_Environment;

    // SetByCaller magnitude tags
    extern UEWORLDSCORE_API FNativeGameplayTag Damage_Overflow;

    // Modifier Operations
    extern UEWORLDSCORE_API FNativeGameplayTag Modifier_Op_Additive;
    extern UEWORLDSCORE_API FNativeGameplayTag Modifier_Op_Multiplicative;
    extern UEWORLDSCORE_API FNativeGameplayTag Modifier_Op_Override;

    // Team IDs
    extern UEWORLDSCORE_API FNativeGameplayTag Team_None;
    extern UEWORLDSCORE_API FNativeGameplayTag Team_Spectator;

    // Spatial Regions (Phase 2 auto-labeling — Stage 4 SceneGraph)
    extern UEWORLDSCORE_API FNativeGameplayTag SpatialRegionRoom;
    extern UEWORLDSCORE_API FNativeGameplayTag SpatialRegionOutdoor;

    // Navigation Topology (Phase 2 auto-labeling — Stage 4 SceneGraph)
    extern UEWORLDSCORE_API FNativeGameplayTag NavigationCover;
    extern UEWORLDSCORE_API FNativeGameplayTag NavigationVantage;
    extern UEWORLDSCORE_API FNativeGameplayTag NavigationChoke;
    extern UEWORLDSCORE_API FNativeGameplayTag NavigationDeadEnd;
    extern UEWORLDSCORE_API FNativeGameplayTag NavigationLoop;

    // Lighting (Phase 2 auto-labeling — Stage 4 SceneGraph)
    extern UEWORLDSCORE_API FNativeGameplayTag LightingBright;
    extern UEWORLDSCORE_API FNativeGameplayTag LightingDark;
    extern UEWORLDSCORE_API FNativeGameplayTag LightingSwitchable;

    // Environment Reverb (Phase 2 auto-labeling — Stage 4 SceneGraph)
    extern UEWORLDSCORE_API FNativeGameplayTag EnvironmentReverbSmall;
    extern UEWORLDSCORE_API FNativeGameplayTag EnvironmentReverbMedium;
    extern UEWORLDSCORE_API FNativeGameplayTag EnvironmentReverbLarge;
}
