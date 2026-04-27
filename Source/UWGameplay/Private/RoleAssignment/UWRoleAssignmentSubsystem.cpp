// Copyright NALWorlds Team. All Rights Reserved.

#include "RoleAssignment/UWRoleAssignmentSubsystem.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "UWGameplay.h"

// ============================================================================
// Lifecycle
// ============================================================================

void UUWRoleAssignmentSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogUWGameplay, Log, TEXT("UWRoleAssignmentSubsystem initialized."));
}

void UUWRoleAssignmentSubsystem::Deinitialize()
{
	ResetRoles();
	Super::Deinitialize();
}

bool UUWRoleAssignmentSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	// Only create on game worlds (not editor preview)
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
}

// ============================================================================
// Configuration
// ============================================================================

void UUWRoleAssignmentSubsystem::SetRolePool(const TArray<FUWRoleDefinition>& Roles)
{
	RolePool = Roles;
	UE_LOG(LogUWGameplay, Log, TEXT("UWRoleAssignment: Role pool set with %d role definitions."), RolePool.Num());
}

// ============================================================================
// Assignment
// ============================================================================

bool UUWRoleAssignmentSubsystem::AssignRoles(const TArray<APlayerController*>& Players, int32 RandomSeed)
{
	if (Players.Num() == 0)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWRoleAssignment: AssignRoles called with no players."));
		return false;
	}

	if (bRolesAssigned)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWRoleAssignment: Roles already assigned. Call ResetRoles() first."));
		return false;
	}

	// Initialise random stream
	FRandomStream RNG;
	if (RandomSeed != 0)
	{
		RNG.Initialize(RandomSeed);
	}
	else
	{
		RNG.Initialize(FMath::Rand());
	}

	const int32 PlayerCount = Players.Num();

	// ----- Build sorted eligible role list -----
	// Sort by priority descending so high-priority roles (Impostor) are assigned first.
	TArray<FUWRoleDefinition> SortedPool = RolePool;
	SortedPool.Sort([](const FUWRoleDefinition& A, const FUWRoleDefinition& B)
	{
		return A.AssignmentPriority > B.AssignmentPriority;
	});

	// ----- Build assignment queue -----
	// For each role definition, determine how many instances to create.
	TArray<FUWRoleDefinition> RolesToAssign;
	for (const FUWRoleDefinition& RoleDef : SortedPool)
	{
		// Skip roles that require more players than we have
		if (RoleDef.MinPlayers > PlayerCount)
		{
			continue;
		}

		// Add up to MaxCount instances
		for (int32 i = 0; i < RoleDef.MaxCount; ++i)
		{
			// Don't create more special roles than players available
			if (RolesToAssign.Num() >= PlayerCount)
			{
				break;
			}
			RolesToAssign.Add(RoleDef);
		}

		if (RolesToAssign.Num() >= PlayerCount)
		{
			break;
		}
	}

	// Fill remaining slots with default Innocent role
	const FUWRoleDefinition DefaultRole = MakeDefaultInnocentRole();
	while (RolesToAssign.Num() < PlayerCount)
	{
		RolesToAssign.Add(DefaultRole);
	}

	// ----- Shuffle and assign -----
	// Shuffle the player list so assignment is random
	TArray<APlayerController*> ShuffledPlayers = Players;
	for (int32 i = ShuffledPlayers.Num() - 1; i > 0; --i)
	{
		const int32 j = RNG.RandRange(0, i);
		ShuffledPlayers.Swap(i, j);
	}

	Assignments.Reset();
	Assignments.Reserve(PlayerCount);

	for (int32 i = 0; i < PlayerCount; ++i)
	{
		FUWRoleAssignment& NewAssignment = Assignments.AddDefaulted_GetRef();
		NewAssignment.Player = ShuffledPlayers[i];
		NewAssignment.Role = RolesToAssign[i];
		NewAssignment.bAlive = true;
		NewAssignment.bRevealed = false;

		// Grant role-specific GAS abilities
		GrantRoleAbilities(NewAssignment);

		UE_LOG(LogUWGameplay, Log, TEXT("UWRoleAssignment: Assigned role '%s' (Team: %d) to player '%s'."),
			*NewAssignment.Role.RoleID.ToString(),
			static_cast<int32>(NewAssignment.Role.Team),
			*ShuffledPlayers[i]->GetName());
	}

	bRolesAssigned = true;
	bMatchDecided = false;

	OnRolesAssigned.Broadcast();

	UE_LOG(LogUWGameplay, Log, TEXT("UWRoleAssignment: Assigned %d roles to %d players."),
		Assignments.Num(), PlayerCount);

	return true;
}

// ============================================================================
// Queries
// ============================================================================

bool UUWRoleAssignmentSubsystem::GetPlayerRole(APlayerController* Player, FUWRoleDefinition& OutRole) const
{
	const FUWRoleAssignment* Assignment = FindAssignment(Player);
	if (!Assignment)
	{
		return false;
	}

	OutRole = Assignment->Role;
	return true;
}

FUWRoleDefinition UUWRoleAssignmentSubsystem::GetVisibleRoleForPlayer(
	APlayerController* Viewer,
	APlayerController* Target) const
{
	if (!Viewer || !Target)
	{
		return MakeUnknownRole();
	}

	const FUWRoleAssignment* TargetAssignment = FindAssignment(Target);
	if (!TargetAssignment)
	{
		return MakeUnknownRole();
	}

	// Rule 1: You always see your own role
	if (Viewer == Target)
	{
		return TargetAssignment->Role;
	}

	// Rule 2: Publicly revealed roles are visible to everyone
	if (TargetAssignment->bRevealed)
	{
		return TargetAssignment->Role;
	}

	// Rule 3: Impostors with bSeesOtherImpostors see fellow impostors
	const FUWRoleAssignment* ViewerAssignment = FindAssignment(Viewer);
	if (ViewerAssignment
		&& ViewerAssignment->Role.bSeesOtherImpostors
		&& ViewerAssignment->Role.Team == EUWRoleTeam::Impostor
		&& TargetAssignment->Role.Team == EUWRoleTeam::Impostor)
	{
		return TargetAssignment->Role;
	}

	// Default: hidden
	return MakeUnknownRole();
}

const FUWRoleAssignment* UUWRoleAssignmentSubsystem::GetAssignment(APlayerController* Player) const
{
	return FindAssignment(Player);
}

// ============================================================================
// State Changes
// ============================================================================

void UUWRoleAssignmentSubsystem::EliminatePlayer(APlayerController* Player, bool bRevealRole)
{
	FUWRoleAssignment* Assignment = FindAssignment(Player);
	if (!Assignment)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWRoleAssignment: EliminatePlayer — no assignment for player '%s'."),
			Player ? *Player->GetName() : TEXT("null"));
		return;
	}

	if (!Assignment->bAlive)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWRoleAssignment: Player '%s' already eliminated."),
			Player ? *Player->GetName() : TEXT("null"));
		return;
	}

	Assignment->bAlive = false;

	if (bRevealRole)
	{
		Assignment->bRevealed = true;
	}

	// Remove GAS abilities that were granted with this role
	RemoveRoleAbilities(*Assignment);

	UE_LOG(LogUWGameplay, Log, TEXT("UWRoleAssignment: Eliminated player '%s' (Role: %s, Revealed: %s)."),
		*Player->GetName(),
		*Assignment->Role.RoleID.ToString(),
		bRevealRole ? TEXT("Yes") : TEXT("No"));

	OnPlayerEliminated.Broadcast(Player, Assignment->Role, bRevealRole);

	if (bRevealRole)
	{
		OnRoleRevealed.Broadcast(Player, Assignment->Role);
	}

	// Check win conditions after every elimination
	CheckWinConditions();
}

void UUWRoleAssignmentSubsystem::RevealRole(APlayerController* Player)
{
	FUWRoleAssignment* Assignment = FindAssignment(Player);
	if (!Assignment)
	{
		return;
	}

	if (Assignment->bRevealed)
	{
		return; // Already revealed
	}

	Assignment->bRevealed = true;

	UE_LOG(LogUWGameplay, Log, TEXT("UWRoleAssignment: Revealed role '%s' for player '%s'."),
		*Assignment->Role.RoleID.ToString(),
		*Player->GetName());

	OnRoleRevealed.Broadcast(Player, Assignment->Role);
}

void UUWRoleAssignmentSubsystem::RevealAllRoles()
{
	for (FUWRoleAssignment& Assignment : Assignments)
	{
		APlayerController* PC = Assignment.Player.Get();
		if (PC && !Assignment.bRevealed)
		{
			Assignment.bRevealed = true;
			OnRoleRevealed.Broadcast(PC, Assignment.Role);
		}
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWRoleAssignment: All roles revealed."));
}

// ============================================================================
// Win Conditions
// ============================================================================

EUWRoleTeam UUWRoleAssignmentSubsystem::CheckWinConditions()
{
	if (bMatchDecided)
	{
		return EUWRoleTeam::Spectator;
	}

	const int32 AliveInnocents = GetAlivePlayerCount(EUWRoleTeam::Innocent);
	const int32 AliveImpostors = GetAlivePlayerCount(EUWRoleTeam::Impostor);

	// Draw: both sides eliminated simultaneously (e.g., last impostor and last innocent
	// die in the same tick). Without this case, the function would return Spectator and
	// the match would deadlock indefinitely waiting for a non-existent winner.
	if (AliveImpostors == 0 && AliveInnocents == 0)
	{
		bMatchDecided = true;
		UE_LOG(LogUWGameplay, Log, TEXT("UWRoleAssignment: DRAW (no players left on either team)."));
		OnTeamWins.Broadcast(EUWRoleTeam::Undecided);
		return EUWRoleTeam::Undecided;
	}

	// Innocents win: all Impostors eliminated
	if (AliveImpostors == 0 && AliveInnocents > 0)
	{
		bMatchDecided = true;
		UE_LOG(LogUWGameplay, Log, TEXT("UWRoleAssignment: INNOCENT team wins! (0 impostors remain, %d innocents alive)"),
			AliveInnocents);
		OnTeamWins.Broadcast(EUWRoleTeam::Innocent);
		return EUWRoleTeam::Innocent;
	}

	// Impostors win: alive impostors >= alive innocents
	if (AliveImpostors > 0 && AliveImpostors >= AliveInnocents)
	{
		bMatchDecided = true;
		UE_LOG(LogUWGameplay, Log, TEXT("UWRoleAssignment: IMPOSTOR team wins! (%d impostors >= %d innocents)"),
			AliveImpostors, AliveInnocents);
		OnTeamWins.Broadcast(EUWRoleTeam::Impostor);
		return EUWRoleTeam::Impostor;
	}

	// No winner yet — return Spectator as a "no decision yet" sentinel.
	return EUWRoleTeam::Spectator;
}

int32 UUWRoleAssignmentSubsystem::GetAlivePlayerCount(EUWRoleTeam Team) const
{
	int32 Count = 0;
	for (const FUWRoleAssignment& Assignment : Assignments)
	{
		if (Assignment.bAlive && Assignment.Role.Team == Team && Assignment.Player.IsValid())
		{
			++Count;
		}
	}
	return Count;
}

int32 UUWRoleAssignmentSubsystem::GetTotalAlivePlayerCount() const
{
	int32 Count = 0;
	for (const FUWRoleAssignment& Assignment : Assignments)
	{
		if (Assignment.bAlive && Assignment.Player.IsValid())
		{
			++Count;
		}
	}
	return Count;
}

bool UUWRoleAssignmentSubsystem::IsPlayerAlive(APlayerController* Player) const
{
	const FUWRoleAssignment* Assignment = FindAssignment(Player);
	return Assignment && Assignment->bAlive;
}

// ============================================================================
// Reset
// ============================================================================

void UUWRoleAssignmentSubsystem::ResetRoles()
{
	// Remove any lingering GAS abilities
	for (FUWRoleAssignment& Assignment : Assignments)
	{
		if (Assignment.bAlive)
		{
			RemoveRoleAbilities(Assignment);
		}
	}

	Assignments.Reset();
	bRolesAssigned = false;
	bMatchDecided = false;

	UE_LOG(LogUWGameplay, Log, TEXT("UWRoleAssignment: All roles reset."));
}

// ============================================================================
// Internal Helpers
// ============================================================================

FUWRoleAssignment* UUWRoleAssignmentSubsystem::FindAssignment(APlayerController* Player)
{
	if (!Player)
	{
		return nullptr;
	}

	for (FUWRoleAssignment& Assignment : Assignments)
	{
		if (Assignment.Player.Get() == Player)
		{
			return &Assignment;
		}
	}
	return nullptr;
}

const FUWRoleAssignment* UUWRoleAssignmentSubsystem::FindAssignment(APlayerController* Player) const
{
	if (!Player)
	{
		return nullptr;
	}

	for (const FUWRoleAssignment& Assignment : Assignments)
	{
		if (Assignment.Player.Get() == Player)
		{
			return &Assignment;
		}
	}
	return nullptr;
}

void UUWRoleAssignmentSubsystem::GrantRoleAbilities(FUWRoleAssignment& Assignment)
{
	APlayerController* PC = Assignment.Player.Get();
	if (!PC)
	{
		return;
	}

	UAbilitySystemComponent* ASC = GetASCForPlayer(PC);
	if (!ASC)
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWRoleAssignment: No ASC found for player '%s', skipping ability grant."),
			*PC->GetName());
		return;
	}

	for (const TSubclassOf<UGameplayAbility>& AbilityClass : Assignment.Role.Abilities)
	{
		if (!AbilityClass)
		{
			continue;
		}

		FGameplayAbilitySpec Spec(AbilityClass, 1, INDEX_NONE, PC);
		FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(Spec);
		if (Handle.IsValid())
		{
			Assignment.GrantedAbilityHandles.Add(Handle);
			UE_LOG(LogUWGameplay, Verbose, TEXT("UWRoleAssignment: Granted ability '%s' to '%s'."),
				*AbilityClass->GetName(), *PC->GetName());
		}
	}
}

void UUWRoleAssignmentSubsystem::RemoveRoleAbilities(FUWRoleAssignment& Assignment)
{
	APlayerController* PC = Assignment.Player.Get();
	if (!PC)
	{
		Assignment.GrantedAbilityHandles.Reset();
		return;
	}

	UAbilitySystemComponent* ASC = GetASCForPlayer(PC);
	if (!ASC)
	{
		Assignment.GrantedAbilityHandles.Reset();
		return;
	}

	for (const FGameplayAbilitySpecHandle& Handle : Assignment.GrantedAbilityHandles)
	{
		if (Handle.IsValid())
		{
			ASC->ClearAbility(Handle);
		}
	}

	Assignment.GrantedAbilityHandles.Reset();
}

UAbilitySystemComponent* UUWRoleAssignmentSubsystem::GetASCForPlayer(APlayerController* PC) const
{
	if (!PC)
	{
		return nullptr;
	}

	// First try the pawn
	APawn* Pawn = PC->GetPawn();
	if (Pawn)
	{
		UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
		if (ASC)
		{
			return ASC;
		}
	}

	// Fallback: try the player state
	if (PC->PlayerState)
	{
		UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(PC->PlayerState);
		if (ASC)
		{
			return ASC;
		}
	}

	return nullptr;
}

FUWRoleDefinition UUWRoleAssignmentSubsystem::MakeDefaultInnocentRole()
{
	FUWRoleDefinition Role;
	Role.RoleID = FName(TEXT("Innocent"));
	Role.DisplayName = FText::FromString(TEXT("Innocent"));
	Role.Description = FText::FromString(TEXT("Find and vote out the impostors to win."));
	Role.Team = EUWRoleTeam::Innocent;
	Role.bCanVote = true;
	Role.bCanBeVoted = true;
	Role.bCanKill = false;
	Role.bSeesOtherImpostors = false;
	return Role;
}

FUWRoleDefinition UUWRoleAssignmentSubsystem::MakeUnknownRole()
{
	FUWRoleDefinition Role;
	Role.RoleID = NAME_None;
	Role.DisplayName = FText::FromString(TEXT("Unknown"));
	Role.Description = FText::GetEmpty();
	Role.Team = EUWRoleTeam::Innocent; // Default appearance to avoid leaking info
	return Role;
}
