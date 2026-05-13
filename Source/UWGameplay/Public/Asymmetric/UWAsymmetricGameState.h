// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameModes/UWGameStateBase.h"
#include "Asymmetric/UWAsymmetricRoleTypes.h"
#include "UWAsymmetricGameState.generated.h"

class ULocalPlayer;

/**
 * AUWAsymmetricGameState — Replicates role assignments and current phase so
 * clients can drive role-specific UI without polling the server.
 *
 * The GameMode owns the authoritative array and pushes copies here.
 */
UCLASS()
class UWGAMEPLAY_API AUWAsymmetricGameState : public AUWGameStateBase
{
    GENERATED_BODY()

public:
    AUWAsymmetricGameState();

    /** Replicated role assignments. Updated server-side by AUWAsymmetricGameMode::SyncAssignmentsToGameState. */
    UPROPERTY(ReplicatedUsing = OnRep_Assignments, BlueprintReadOnly, Category = "Asymmetric|State")
    TArray<FUWAsymmetricRoleAssignment> Assignments;

    /** Replicated match phase. */
    UPROPERTY(ReplicatedUsing = OnRep_AsymPhase, BlueprintReadOnly, Category = "Asymmetric|State")
    EUWAsymmetricMatchPhase AsymmetricPhase = EUWAsymmetricMatchPhase::Lobby;

    /** Server setter (GameMode calls this). */
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Asymmetric|State")
    void SetAssignments(const TArray<FUWAsymmetricRoleAssignment>& InAssignments);

    /** Server setter for phase. */
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Asymmetric|State")
    void SetAsymmetricPhase(EUWAsymmetricMatchPhase NewPhase);

    /** Look up the RoleID for a specific PlayerID. NAME_None if not assigned. */
    UFUNCTION(BlueprintPure, Category = "Asymmetric|Query")
    FName GetRoleForPlayer(int32 PlayerID) const;

    /** Resolve the local player's role. NAME_None if unassigned or no local player exists. */
    UFUNCTION(BlueprintPure, Category = "Asymmetric|Query")
    FName GetLocalPlayerRole() const;

protected:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UFUNCTION()
    void OnRep_Assignments();

    UFUNCTION()
    void OnRep_AsymPhase();
};
