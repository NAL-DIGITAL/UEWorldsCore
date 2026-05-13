// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameModes/UWGameModeBase.h"
#include "Asymmetric/UWAsymmetricRoleTypes.h"
#include "UWAsymmetricGameMode.generated.h"

class APlayerController;
class APawn;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnAsymmetricRoleAssigned, int32, PlayerID, FName, RoleID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnAsymmetricPhaseChanged, EUWAsymmetricMatchPhase, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnAsymmetricMatchEnded, FName, WinningRoleID);

/**
 * AUWAsymmetricGameMode — Base class for "1 vs N" / "Leader+Followers" modes.
 *
 * Extends AUWGameModeBase (which itself extends AGameModeBase) so we keep the
 * team/scoring/HUD plumbing. Adds:
 *   - AvailableRoles[]       : designer-edited per-mode roster.
 *   - AssignRoles()          : random distribution honoring MaxPlayers per role.
 *   - SpawnPlayerWithRole()  : spawns the role-specific pawn class.
 *   - WinConditionCheck()    : pure virtual hook for subclasses.
 *
 * Two ready-made subclasses (in this file): HunterVsSurvivors and AsymmetricCoop.
 * They define their own win-condition shape and AvailableRoles preset in C++.
 *
 * HandleStartingNewPlayer is overridden so that players who connect before
 * RoleAssign are NOT auto-spawned at their PlayerStart. We hold them in
 * spectator-equivalent state until AssignRoles runs.
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWAsymmetricGameMode : public AUWGameModeBase
{
    GENERATED_BODY()

public:
    AUWAsymmetricGameMode();

    // ========== Configuration ==========

    /** Roles available in this match. Designer-edited in BP defaults. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Asymmetric|Roles")
    TArray<FUWAsymmetricRole> AvailableRoles;

    /** True once AssignRoles has run for this match. */
    UPROPERTY(BlueprintReadOnly, Category = "Asymmetric|State")
    bool bRolesAssigned = false;

    /** Current phase. Drives spawning policy in HandleStartingNewPlayer. */
    UPROPERTY(BlueprintReadOnly, Category = "Asymmetric|State")
    EUWAsymmetricMatchPhase CurrentPhase = EUWAsymmetricMatchPhase::Lobby;

    // ========== Flow ==========

    /** Phase setter. Broadcasts OnPhaseChanged. Server only. */
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Asymmetric|Flow")
    virtual void SetPhase(EUWAsymmetricMatchPhase NewPhase);

    /** Run role distribution. Honors MaxPlayers per role. Random shuffle. */
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Asymmetric|Flow")
    virtual void AssignRoles();

    /** Spawn a controller's pawn using the resolved PawnClass for RoleID. */
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Asymmetric|Flow")
    virtual APawn* SpawnPlayerWithRole(AController* Controller, FName RoleID);

    /** Subclass-defined win condition. Default does nothing — override to call EndMatchWithWinner. */
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Asymmetric|Flow")
    virtual void WinConditionCheck();

    /** Helper for subclasses: end the match with a winning role and broadcast. */
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Asymmetric|Flow")
    virtual void EndMatchWithWinner(FName WinningRoleID);

    // ========== Queries ==========

    /** Get every controller currently assigned to RoleID. */
    UFUNCTION(BlueprintCallable, Category = "Asymmetric|Query")
    TArray<APlayerController*> GetPlayersByRole(FName RoleID) const;

    /** Resolve the role for a specific controller. Returns NAME_None if unassigned. */
    UFUNCTION(BlueprintCallable, Category = "Asymmetric|Query")
    FName GetRoleForController(AController* Controller) const;

    /** Find a role descriptor by ID. */
    const FUWAsymmetricRole* FindRoleData(FName RoleID) const;

    /** Read all role assignments (used by GameState replication helpers). */
    UFUNCTION(BlueprintPure, Category = "Asymmetric|Query")
    const TArray<FUWAsymmetricRoleAssignment>& GetAssignments() const { return Assignments; }

    // ========== Delegates ==========

    UPROPERTY(BlueprintAssignable, Category = "Asymmetric|Events")
    FUWOnAsymmetricRoleAssigned OnRoleAssigned;

    UPROPERTY(BlueprintAssignable, Category = "Asymmetric|Events")
    FUWOnAsymmetricPhaseChanged OnPhaseChanged;

    UPROPERTY(BlueprintAssignable, Category = "Asymmetric|Events")
    FUWOnAsymmetricMatchEnded OnMatchEnded;

protected:
    virtual void BeginPlay() override;

    /** Hold players in waiting until RoleAssign phase, then spawn through SpawnPlayerWithRole. */
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

    /** All current role assignments. Replicated to clients by the GameState. */
    UPROPERTY(BlueprintReadOnly, Category = "Asymmetric|State")
    TArray<FUWAsymmetricRoleAssignment> Assignments;

    /** Push current Assignments to the GameState for replication. Server only. */
    void SyncAssignmentsToGameState();

private:
    /** Get-or-create the assignment record for a player ID. */
    FUWAsymmetricRoleAssignment& FindOrAddAssignment(int32 PlayerID);
};


// =====================================================================================
// Scenario 1: HunterVsSurvivors
// =====================================================================================

/**
 * 1 antagonist (Hunter) vs N survivors. Match ends when either:
 *   - All survivors dead (Hunter wins), OR
 *   - All survivors escaped (Survivors win — set via EndMatchWithWinner).
 *
 * Subclasses can override OnSurvivorDied / OnSurvivorEscaped to implement
 * objective progression beyond the bare win check.
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWHunterVsSurvivorsGameMode : public AUWAsymmetricGameMode
{
    GENERATED_BODY()

public:
    AUWHunterVsSurvivorsGameMode();

    /** Track survivors killed. Subclasses or external hooks should call this. */
    UFUNCTION(BlueprintCallable, Category = "Asymmetric|HvS")
    void NotifySurvivorDied(int32 PlayerID);

    /** Track survivors escaped. */
    UFUNCTION(BlueprintCallable, Category = "Asymmetric|HvS")
    void NotifySurvivorEscaped(int32 PlayerID);

    virtual void WinConditionCheck() override;

protected:
    /** Cached survivor count at match start — used to compute "all dead" / "all escaped". */
    UPROPERTY(BlueprintReadOnly, Category = "Asymmetric|HvS")
    int32 InitialSurvivorCount = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Asymmetric|HvS")
    int32 SurvivorsDead = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Asymmetric|HvS")
    int32 SurvivorsEscaped = 0;

    virtual void AssignRoles() override;
};


// =====================================================================================
// Scenario 2: AsymmetricCoop
// =====================================================================================

/**
 * 1 leader, N followers. Cooperative — leader has unique abilities/info.
 * Win condition is delegated entirely to subclasses (objective-based). The base
 * class only provides role distribution and a Lose-on-leader-death helper.
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWAsymmetricCoopGameMode : public AUWAsymmetricGameMode
{
    GENERATED_BODY()

public:
    AUWAsymmetricCoopGameMode();

    /** Call this from gameplay code when the leader dies. Default behavior:
     *  immediately end the match with no winner (all players lose). */
    UFUNCTION(BlueprintCallable, Category = "Asymmetric|Coop")
    void NotifyLeaderDied();

    /** Subclasses call this on objective completion to declare team victory. */
    UFUNCTION(BlueprintCallable, Category = "Asymmetric|Coop")
    void NotifyObjectiveCompleted();

    virtual void WinConditionCheck() override;

protected:
    virtual void AssignRoles() override;

    UPROPERTY(BlueprintReadOnly, Category = "Asymmetric|Coop")
    bool bLeaderDead = false;

    UPROPERTY(BlueprintReadOnly, Category = "Asymmetric|Coop")
    bool bObjectiveDone = false;
};
