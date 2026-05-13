// Copyright NALWorlds Team. All Rights Reserved.

#include "Asymmetric/UWAsymmetricGameState.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

AUWAsymmetricGameState::AUWAsymmetricGameState()
{
    bReplicates = true;
}

void AUWAsymmetricGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AUWAsymmetricGameState, Assignments);
    DOREPLIFETIME(AUWAsymmetricGameState, AsymmetricPhase);
}

void AUWAsymmetricGameState::SetAssignments(const TArray<FUWAsymmetricRoleAssignment>& InAssignments)
{
    if (!HasAuthority())
    {
        return;
    }
    Assignments = InAssignments;
    // Replication will fire OnRep on clients; manually invoke server-side so
    // BP/scripted listeners get a consistent callback timing.
    OnRep_Assignments();
}

void AUWAsymmetricGameState::SetAsymmetricPhase(EUWAsymmetricMatchPhase NewPhase)
{
    if (!HasAuthority())
    {
        return;
    }
    AsymmetricPhase = NewPhase;
    OnRep_AsymPhase();
}

FName AUWAsymmetricGameState::GetRoleForPlayer(int32 PlayerID) const
{
    for (const FUWAsymmetricRoleAssignment& A : Assignments)
    {
        if (A.PlayerID == PlayerID)
        {
            return A.RoleID;
        }
    }
    return NAME_None;
}

FName AUWAsymmetricGameState::GetLocalPlayerRole() const
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return NAME_None;
    }
    if (APlayerController* PC = World->GetFirstPlayerController())
    {
        if (PC->PlayerState)
        {
            const int32 PID = PC->PlayerState->GetPlayerId();
            return GetRoleForPlayer(PID);
        }
    }
    return NAME_None;
}

void AUWAsymmetricGameState::OnRep_Assignments()
{
    // No-op hook. Subclasses / Blueprint override to refresh UI.
}

void AUWAsymmetricGameState::OnRep_AsymPhase()
{
    // No-op hook. Subclasses override.
}
