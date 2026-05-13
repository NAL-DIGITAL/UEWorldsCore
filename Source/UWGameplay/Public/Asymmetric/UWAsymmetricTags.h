// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * Native gameplay tags for the asymmetric multiplayer framework.
 *
 * Hierarchy:
 *   UW.Asymmetric.Role.<Antagonist|Survivor|Leader|Follower>
 *   UW.Asymmetric.Phase.<Lobby|RoleAssign|Hunt|Endgame>
 *
 * These complement the existing UW.Role.* hierarchy (RoleAssignment module) —
 * we keep them under a distinct .Asymmetric. subnamespace so the Mafia/social-
 * deduction framework and the hunter-vs-survivors framework don't accidentally
 * tag-match each other.
 */
namespace UWTags
{
    // --- Roles ---
    extern UWGAMEPLAY_API FNativeGameplayTag Asymmetric_Role_Antagonist;
    extern UWGAMEPLAY_API FNativeGameplayTag Asymmetric_Role_Survivor;
    extern UWGAMEPLAY_API FNativeGameplayTag Asymmetric_Role_Leader;
    extern UWGAMEPLAY_API FNativeGameplayTag Asymmetric_Role_Follower;

    // --- Phases ---
    extern UWGAMEPLAY_API FNativeGameplayTag Asymmetric_Phase_Lobby;
    extern UWGAMEPLAY_API FNativeGameplayTag Asymmetric_Phase_RoleAssign;
    extern UWGAMEPLAY_API FNativeGameplayTag Asymmetric_Phase_Hunt;
    extern UWGAMEPLAY_API FNativeGameplayTag Asymmetric_Phase_Endgame;
}
