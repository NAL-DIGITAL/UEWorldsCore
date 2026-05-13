// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/SoftObjectPtr.h"
#include "UWAsymmetricRoleTypes.generated.h"

class APawn;

/**
 * Asymmetric multiplayer types.
 *
 * Scenarios this framework targets:
 *   - Hunter vs Survivors (1 antagonist, N survivors) — Dead by Daylight / Friday 13th.
 *   - Asymmetric Coop (1 leader, N followers) — Keep Talking And Nobody Explodes.
 *
 * Each match has a fixed roster of Roles. Each role has:
 *   - MaxPlayers      (how many slots — antagonist usually has MaxPlayers=1)
 *   - bIsAntagonist   (flag for win-condition checks)
 *   - AbilityIDs      (gameplay-ability tags granted on spawn)
 *   - Tags            (loose classification + UI filtering)
 *   - PawnClass       (TSoftClassPtr to avoid pulling heavy pawn assets into memory
 *                      until role is actually assigned).
 *
 * Distinct from RoleAssignmentSubsystem (Mafia/Among-Us style) — that framework
 * is built around voting rounds and identity hiding; this one is built around
 * "1 vs N" persistent role enforcement and team-based win conditions.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWAsymmetricRole
{
    GENERATED_BODY()

    /** Unique role identifier (e.g. "Hunter", "Survivor", "Leader"). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Asymmetric|Role")
    FName RoleID;

    /** UI-facing name. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Asymmetric|Role")
    FName DisplayName;

    /** Maximum players that can be assigned to this role. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Asymmetric|Role", meta = (ClampMin = "0"))
    int32 MaxPlayers = 1;

    /** True if this role is the antagonist (its team wins different conditions). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Asymmetric|Role")
    bool bIsAntagonist = false;

    /** Gameplay-ability IDs granted to players on spawn (resolved by AbilitySystem). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Asymmetric|Role")
    TArray<FName> AbilityIDs;

    /** Loose tags. Subscribers can filter by UW.Asymmetric.Role.*. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Asymmetric|Role")
    FGameplayTagContainer Tags;

    /** Pawn class to spawn for players with this role. Soft so unselected roles stay unloaded. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Asymmetric|Role")
    TSoftClassPtr<APawn> PawnClass;
};

/** Phase of an asymmetric match. */
UENUM(BlueprintType)
enum class EUWAsymmetricMatchPhase : uint8
{
    /** Waiting for players to ready up. */
    Lobby,
    /** Roles are being assigned (random or designer-picked). */
    RoleAssign,
    /** Main play phase — hunt / chase / objective. */
    Hunt,
    /** Match-decided window for cinematics / score screen / loot. */
    Endgame
};

/** Single player-to-role binding. */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWAsymmetricRoleAssignment
{
    GENERATED_BODY()

    /** Backend player ID. Maps to PlayerState::PlayerId / Controller. */
    UPROPERTY(BlueprintReadWrite, Category = "Asymmetric|Assignment")
    int32 PlayerID = INDEX_NONE;

    /** Assigned role's stable ID. NAME_None if unassigned. */
    UPROPERTY(BlueprintReadWrite, Category = "Asymmetric|Assignment")
    FName RoleID;
};
