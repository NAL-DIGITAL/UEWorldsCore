// Copyright NALWorlds Team. All Rights Reserved.

#include "Asymmetric/UWAsymmetricGameMode.h"
#include "Asymmetric/UWAsymmetricGameState.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "Engine/EngineTypes.h"

AUWAsymmetricGameMode::AUWAsymmetricGameMode()
{
    // Subclasses that need replicated role state should set GameStateClass = AUWAsymmetricGameState
    // in their constructor. We don't force it here so non-replicated derivatives stay light.
    GameStateClass = AUWAsymmetricGameState::StaticClass();
}

void AUWAsymmetricGameMode::BeginPlay()
{
    Super::BeginPlay();
    SetPhase(EUWAsymmetricMatchPhase::Lobby);
}

void AUWAsymmetricGameMode::SetPhase(EUWAsymmetricMatchPhase NewPhase)
{
    if (!HasAuthority())
    {
        return;
    }
    if (CurrentPhase == NewPhase)
    {
        return;
    }
    CurrentPhase = NewPhase;

    if (AUWAsymmetricGameState* GS = GetGameState<AUWAsymmetricGameState>())
    {
        GS->SetAsymmetricPhase(NewPhase);
    }

    OnPhaseChanged.Broadcast(NewPhase);
}

const FUWAsymmetricRole* AUWAsymmetricGameMode::FindRoleData(FName RoleID) const
{
    for (const FUWAsymmetricRole& R : AvailableRoles)
    {
        if (R.RoleID == RoleID)
        {
            return &R;
        }
    }
    return nullptr;
}

FUWAsymmetricRoleAssignment& AUWAsymmetricGameMode::FindOrAddAssignment(int32 PlayerID)
{
    for (FUWAsymmetricRoleAssignment& A : Assignments)
    {
        if (A.PlayerID == PlayerID)
        {
            return A;
        }
    }
    FUWAsymmetricRoleAssignment Fresh;
    Fresh.PlayerID = PlayerID;
    Fresh.RoleID = NAME_None;
    const int32 Idx = Assignments.Add(Fresh);
    return Assignments[Idx];
}

void AUWAsymmetricGameMode::SyncAssignmentsToGameState()
{
    if (AUWAsymmetricGameState* GS = GetGameState<AUWAsymmetricGameState>())
    {
        GS->SetAssignments(Assignments);
    }
}

void AUWAsymmetricGameMode::AssignRoles()
{
    if (!HasAuthority())
    {
        return;
    }

    // Collect all connected player controllers with a valid PlayerState.
    TArray<APlayerController*> Players;
    if (UWorld* World = GetWorld())
    {
        for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
        {
            if (APlayerController* PC = It->Get())
            {
                if (PC->PlayerState)
                {
                    Players.Add(PC);
                }
            }
        }
    }

    if (Players.Num() == 0 || AvailableRoles.Num() == 0)
    {
        bRolesAssigned = false;
        return;
    }

    // Shuffle the player list so role assignment is random.
    for (int32 i = Players.Num() - 1; i > 0; --i)
    {
        const int32 Swap = FMath::RandRange(0, i);
        Players.Swap(i, Swap);
    }

    // Per-role fill counters.
    TMap<FName, int32> RoleFill;
    for (const FUWAsymmetricRole& R : AvailableRoles)
    {
        RoleFill.Add(R.RoleID, 0);
    }

    Assignments.Reset();
    Assignments.Reserve(Players.Num());

    for (APlayerController* PC : Players)
    {
        if (!PC || !PC->PlayerState)
        {
            continue;
        }
        const int32 PID = PC->PlayerState->GetPlayerId();

        // Pick the first role with remaining slots. Roles are tried in declared order,
        // but the player order is randomized — yielding randomized assignment overall
        // while still respecting MaxPlayers caps.
        FName ChosenRole = NAME_None;
        for (const FUWAsymmetricRole& R : AvailableRoles)
        {
            const int32 Current = RoleFill.FindRef(R.RoleID);
            if (R.MaxPlayers <= 0 || Current < R.MaxPlayers)
            {
                ChosenRole = R.RoleID;
                RoleFill[R.RoleID] = Current + 1;
                break;
            }
        }

        FUWAsymmetricRoleAssignment& A = FindOrAddAssignment(PID);
        A.RoleID = ChosenRole;

        OnRoleAssigned.Broadcast(PID, ChosenRole);

        // Now actually spawn that controller's pawn.
        if (!ChosenRole.IsNone())
        {
            SpawnPlayerWithRole(PC, ChosenRole);
        }
    }

    bRolesAssigned = true;
    SyncAssignmentsToGameState();
}

APawn* AUWAsymmetricGameMode::SpawnPlayerWithRole(AController* Controller, FName RoleID)
{
    if (!Controller || !HasAuthority())
    {
        return nullptr;
    }
    const FUWAsymmetricRole* RoleData = FindRoleData(RoleID);
    if (!RoleData)
    {
        return nullptr;
    }

    // Resolve the pawn class. TSoftClassPtr → LoadSynchronous (acceptable here:
    // role assignment is a single one-time event per player, not per-frame).
    UClass* PawnClass = RoleData->PawnClass.LoadSynchronous();
    if (!PawnClass)
    {
        // No pawn class set — leave the controller in spectator-like state.
        return nullptr;
    }

    // Use the default game-mode spawn flow so we get the standard PlayerStart logic.
    AActor* StartSpot = FindPlayerStart(Controller);
    if (!StartSpot)
    {
        return nullptr;
    }

    // Swap the default pawn class temporarily so RestartPlayerAtPlayerStart spawns ours.
    TSubclassOf<APawn> SavedDefault = DefaultPawnClass;
    DefaultPawnClass = PawnClass;
    RestartPlayerAtPlayerStart(Controller, StartSpot);
    DefaultPawnClass = SavedDefault;

    return Controller->GetPawn();
}

void AUWAsymmetricGameMode::WinConditionCheck()
{
    // Base does nothing. Subclasses implement scenario-specific win logic.
}

void AUWAsymmetricGameMode::EndMatchWithWinner(FName WinningRoleID)
{
    if (!HasAuthority())
    {
        return;
    }
    SetPhase(EUWAsymmetricMatchPhase::Endgame);
    OnMatchEnded.Broadcast(WinningRoleID);
    EndMatch();
}

TArray<APlayerController*> AUWAsymmetricGameMode::GetPlayersByRole(FName RoleID) const
{
    TArray<APlayerController*> Result;
    if (UWorld* World = GetWorld())
    {
        for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
        {
            APlayerController* PC = It->Get();
            if (!PC || !PC->PlayerState) { continue; }
            const int32 PID = PC->PlayerState->GetPlayerId();
            for (const FUWAsymmetricRoleAssignment& A : Assignments)
            {
                if (A.PlayerID == PID && A.RoleID == RoleID)
                {
                    Result.Add(PC);
                    break;
                }
            }
        }
    }
    return Result;
}

FName AUWAsymmetricGameMode::GetRoleForController(AController* Controller) const
{
    if (!Controller || !Controller->PlayerState)
    {
        return NAME_None;
    }
    const int32 PID = Controller->PlayerState->GetPlayerId();
    for (const FUWAsymmetricRoleAssignment& A : Assignments)
    {
        if (A.PlayerID == PID)
        {
            return A.RoleID;
        }
    }
    return NAME_None;
}

void AUWAsymmetricGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
    // Until roles are assigned, do NOT auto-spawn the player at their PlayerStart.
    // We hold them in a controller-only / spectator-equivalent state.
    if (CurrentPhase == EUWAsymmetricMatchPhase::Lobby ||
        CurrentPhase == EUWAsymmetricMatchPhase::RoleAssign ||
        !bRolesAssigned)
    {
        // Spawn-suppressing fall-through: do nothing. Subclasses can show a
        // "waiting for roles" widget client-side.
        return;
    }

    // If the match is already in progress and a late-joiner arrives, default-spawn
    // them so they can spectate via the camera component on a default pawn.
    Super::HandleStartingNewPlayer_Implementation(NewPlayer);
}

// =====================================================================================
// HunterVsSurvivors
// =====================================================================================

AUWHunterVsSurvivorsGameMode::AUWHunterVsSurvivorsGameMode()
{
    FUWAsymmetricRole Hunter;
    Hunter.RoleID = FName(TEXT("Hunter"));
    Hunter.DisplayName = FName(TEXT("Hunter"));
    Hunter.MaxPlayers = 1;
    Hunter.bIsAntagonist = true;
    AvailableRoles.Add(Hunter);

    FUWAsymmetricRole Survivor;
    Survivor.RoleID = FName(TEXT("Survivor"));
    Survivor.DisplayName = FName(TEXT("Survivor"));
    Survivor.MaxPlayers = 7;       // up to 7 survivors fits 1+7=8 players (DBD-style cap)
    Survivor.bIsAntagonist = false;
    AvailableRoles.Add(Survivor);

    MinPlayersToStart = 2;
}

void AUWHunterVsSurvivorsGameMode::AssignRoles()
{
    Super::AssignRoles();

    // Cache the survivor count for the win check.
    InitialSurvivorCount = 0;
    for (const FUWAsymmetricRoleAssignment& A : Assignments)
    {
        if (A.RoleID == FName(TEXT("Survivor")))
        {
            ++InitialSurvivorCount;
        }
    }
    SurvivorsDead = 0;
    SurvivorsEscaped = 0;
}

void AUWHunterVsSurvivorsGameMode::NotifySurvivorDied(int32 PlayerID)
{
    ++SurvivorsDead;
    WinConditionCheck();
}

void AUWHunterVsSurvivorsGameMode::NotifySurvivorEscaped(int32 PlayerID)
{
    ++SurvivorsEscaped;
    WinConditionCheck();
}

void AUWHunterVsSurvivorsGameMode::WinConditionCheck()
{
    if (CurrentPhase == EUWAsymmetricMatchPhase::Endgame)
    {
        return;
    }
    // Hunter wins if every survivor is dead.
    if (InitialSurvivorCount > 0 && SurvivorsDead >= InitialSurvivorCount)
    {
        EndMatchWithWinner(FName(TEXT("Hunter")));
        return;
    }
    // Survivors win when none are left to chase (all dead+escaped, but at least
    // one escaped so they "won" rather than wiped).
    if (InitialSurvivorCount > 0
        && (SurvivorsDead + SurvivorsEscaped) >= InitialSurvivorCount
        && SurvivorsEscaped > 0)
    {
        EndMatchWithWinner(FName(TEXT("Survivor")));
    }
}

// =====================================================================================
// AsymmetricCoop
// =====================================================================================

AUWAsymmetricCoopGameMode::AUWAsymmetricCoopGameMode()
{
    FUWAsymmetricRole Leader;
    Leader.RoleID = FName(TEXT("Leader"));
    Leader.DisplayName = FName(TEXT("Leader"));
    Leader.MaxPlayers = 1;
    Leader.bIsAntagonist = false;
    AvailableRoles.Add(Leader);

    FUWAsymmetricRole Follower;
    Follower.RoleID = FName(TEXT("Follower"));
    Follower.DisplayName = FName(TEXT("Follower"));
    Follower.MaxPlayers = 7;
    Follower.bIsAntagonist = false;
    AvailableRoles.Add(Follower);

    MinPlayersToStart = 2;
}

void AUWAsymmetricCoopGameMode::AssignRoles()
{
    Super::AssignRoles();
    bLeaderDead = false;
    bObjectiveDone = false;
}

void AUWAsymmetricCoopGameMode::NotifyLeaderDied()
{
    if (bLeaderDead) { return; }
    bLeaderDead = true;
    WinConditionCheck();
}

void AUWAsymmetricCoopGameMode::NotifyObjectiveCompleted()
{
    if (bObjectiveDone) { return; }
    bObjectiveDone = true;
    WinConditionCheck();
}

void AUWAsymmetricCoopGameMode::WinConditionCheck()
{
    if (CurrentPhase == EUWAsymmetricMatchPhase::Endgame)
    {
        return;
    }
    if (bObjectiveDone)
    {
        // Team wins — broadcast a synthetic "Team" winner.
        EndMatchWithWinner(FName(TEXT("Team")));
        return;
    }
    if (bLeaderDead)
    {
        // Team loses — use NAME_None as "no winner".
        EndMatchWithWinner(NAME_None);
    }
}
