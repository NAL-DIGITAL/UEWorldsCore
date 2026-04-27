// Copyright NALWorlds Team. All Rights Reserved.

#include "RoleAssignment/UWVotingSubsystem.h"
#include "RoleAssignment/UWRoleAssignmentSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "UWGameplay.h"

// ============================================================================
// Lifecycle
// ============================================================================

void UUWVotingSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Ensure role assignment subsystem is initialized first
	Collection.InitializeDependency<UUWRoleAssignmentSubsystem>();

	RoleSubsystem = GetWorld()->GetSubsystem<UUWRoleAssignmentSubsystem>();

	UE_LOG(LogUWGameplay, Log, TEXT("UWVotingSubsystem initialized."));
}

void UUWVotingSubsystem::Deinitialize()
{
	CancelVotingRound();
	RoleSubsystem = nullptr;
	Super::Deinitialize();
}

void UUWVotingSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (CurrentPhase == EUWVotingPhase::None)
	{
		return;
	}

	// Tick down the phase timer
	PhaseTimeRemaining -= DeltaTime;

	// During the Voting phase, allow early advance when everyone has voted
	if (CurrentPhase == EUWVotingPhase::Voting && HaveAllEligibleVotersCast())
	{
		PhaseTimeRemaining = 0.0f;
	}

	// Advance when timer expires
	if (PhaseTimeRemaining <= 0.0f)
	{
		PhaseTimeRemaining = 0.0f;
		OnPhaseTimerExpired();
	}
}

TStatId UUWVotingSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWVotingSubsystem, STATGROUP_Tickables);
}

bool UUWVotingSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
}

// ============================================================================
// State Queries
// ============================================================================

TArray<FUWPlayerVoteStatus> UUWVotingSubsystem::GetVoteStatus() const
{
	TArray<FUWPlayerVoteStatus> StatusArray;

	if (!RoleSubsystem)
	{
		return StatusArray;
	}

	const TArray<FUWRoleAssignment>& Assignments = RoleSubsystem->GetAllAssignments();
	for (const FUWRoleAssignment& Assignment : Assignments)
	{
		APlayerController* PC = Assignment.Player.Get();
		if (!PC || !Assignment.bAlive || !Assignment.Role.bCanVote)
		{
			continue;
		}

		FUWPlayerVoteStatus Status;
		Status.Player = PC;

		// Check if they've cast a vote
		for (const auto& VotePair : Votes)
		{
			if (VotePair.Key.Get() == PC)
			{
				Status.bHasVoted = true;
				break;
			}
		}

		StatusArray.Add(Status);
	}

	return StatusArray;
}

int32 UUWVotingSubsystem::GetEmergencyMeetingsUsed(APlayerController* Player) const
{
	if (!Player)
	{
		return 0;
	}

	for (const auto& Pair : EmergencyMeetingsUsed)
	{
		if (Pair.Key.Get() == Player)
		{
			return Pair.Value;
		}
	}

	return 0;
}

bool UUWVotingSubsystem::CanCallEmergencyMeeting(APlayerController* Player) const
{
	if (!Player || !RoleSubsystem)
	{
		return false;
	}

	// Must not be in a voting round already
	if (IsVotingActive())
	{
		return false;
	}

	// Must be alive
	if (!RoleSubsystem->IsPlayerAlive(Player))
	{
		return false;
	}

	// Must have enough alive players
	if (RoleSubsystem->GetTotalAlivePlayerCount() < MinPlayersForVote)
	{
		return false;
	}

	// Check meeting limit
	if (MaxEmergencyMeetingsPerPlayer > 0)
	{
		const int32 Used = GetEmergencyMeetingsUsed(Player);
		if (Used >= MaxEmergencyMeetingsPerPlayer)
		{
			return false;
		}
	}

	return true;
}

// ============================================================================
// Actions
// ============================================================================

bool UUWVotingSubsystem::StartVotingRound(APlayerController* Caller)
{
	if (CurrentPhase != EUWVotingPhase::None)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWVoting: Cannot start voting round — already in phase %d."),
			static_cast<int32>(CurrentPhase));
		return false;
	}

	if (!RoleSubsystem || !RoleSubsystem->AreRolesAssigned())
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWVoting: Cannot start voting — roles not assigned."));
		return false;
	}

	// Check minimum player count
	if (RoleSubsystem->GetTotalAlivePlayerCount() < MinPlayersForVote)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWVoting: Not enough alive players (%d) to start voting (min: %d)."),
			RoleSubsystem->GetTotalAlivePlayerCount(), MinPlayersForVote);
		return false;
	}

	// Track emergency meeting usage if a player called it
	if (Caller)
	{
		if (!CanCallEmergencyMeeting(Caller))
		{
			UE_LOG(LogUWGameplay, Warning, TEXT("UWVoting: Player '%s' cannot call an emergency meeting."),
				*Caller->GetName());
			return false;
		}

		// Increment the counter — find or add
		bool bFound = false;
		for (auto& Pair : EmergencyMeetingsUsed)
		{
			if (Pair.Key.Get() == Caller)
			{
				Pair.Value++;
				bFound = true;
				break;
			}
		}
		if (!bFound)
		{
			EmergencyMeetingsUsed.Add(TWeakObjectPtr<APlayerController>(Caller), 1);
		}
	}

	// Clear previous vote state
	Votes.Reset();
	LastResults.Reset();
	LastEjectedPlayer.Reset();

	// Begin discussion phase
	SetPhase(EUWVotingPhase::Discussion);
	OnDiscussionStarted.Broadcast();

	UE_LOG(LogUWGameplay, Log, TEXT("UWVoting: Voting round started (Discussion: %.0fs). Caller: %s"),
		DiscussionDuration,
		Caller ? *Caller->GetName() : TEXT("System"));

	return true;
}

bool UUWVotingSubsystem::CastVote(APlayerController* Voter, APlayerController* Target)
{
	if (CurrentPhase != EUWVotingPhase::Voting)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWVoting: CastVote — not in voting phase (current: %d)."),
			static_cast<int32>(CurrentPhase));
		return false;
	}

	if (!Voter)
	{
		return false;
	}

	// Verify voter is alive and can vote
	if (!RoleSubsystem)
	{
		return false;
	}

	const FUWRoleAssignment* VoterAssignment = RoleSubsystem->GetAssignment(Voter);
	if (!VoterAssignment || !VoterAssignment->bAlive || !VoterAssignment->Role.bCanVote)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWVoting: Player '%s' is not eligible to vote."),
			*Voter->GetName());
		return false;
	}

	// If voting for a target, verify target is alive and can be voted
	if (Target)
	{
		const FUWRoleAssignment* TargetAssignment = RoleSubsystem->GetAssignment(Target);
		if (!TargetAssignment || !TargetAssignment->bAlive || !TargetAssignment->Role.bCanBeVoted)
		{
			UE_LOG(LogUWGameplay, Warning, TEXT("UWVoting: Target '%s' is not a valid vote target."),
				*Target->GetName());
			return false;
		}
	}

	// Record / update the vote.
	// We search by voter identity to allow vote changes.
	bool bFoundExisting = false;
	for (auto& VotePair : Votes)
	{
		if (VotePair.Key.Get() == Voter)
		{
			VotePair.Value = Target; // null = skip
			bFoundExisting = true;
			break;
		}
	}
	if (!bFoundExisting)
	{
		Votes.Add(TWeakObjectPtr<APlayerController>(Voter), TWeakObjectPtr<APlayerController>(Target));
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWVoting: '%s' voted for '%s'."),
		*Voter->GetName(),
		Target ? *Target->GetName() : TEXT("SKIP"));

	// Broadcast if not anonymous
	if (!bAnonymousVoting)
	{
		OnVoteCast.Broadcast(Voter, Target);
	}

	return true;
}

bool UUWVotingSubsystem::SkipVote(APlayerController* Voter)
{
	return CastVote(Voter, nullptr);
}

void UUWVotingSubsystem::ForceAdvancePhase()
{
	if (CurrentPhase == EUWVotingPhase::None)
	{
		return;
	}

	PhaseTimeRemaining = 0.0f;
	OnPhaseTimerExpired();
}

void UUWVotingSubsystem::CancelVotingRound()
{
	if (CurrentPhase == EUWVotingPhase::None)
	{
		return;
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWVoting: Voting round cancelled from phase %d."),
		static_cast<int32>(CurrentPhase));

	Votes.Reset();
	LastResults.Reset();
	LastEjectedPlayer.Reset();

	SetPhase(EUWVotingPhase::None);
}

void UUWVotingSubsystem::ResetVotingState()
{
	CancelVotingRound();
	EmergencyMeetingsUsed.Reset();
	LastResults.Reset();
	LastEjectedPlayer.Reset();

	UE_LOG(LogUWGameplay, Log, TEXT("UWVoting: All voting state reset."));
}

// ============================================================================
// Internal — Phase Machine
// ============================================================================

void UUWVotingSubsystem::SetPhase(EUWVotingPhase NewPhase)
{
	if (CurrentPhase == NewPhase)
	{
		return;
	}

	const EUWVotingPhase OldPhase = CurrentPhase;
	CurrentPhase = NewPhase;

	// Set the appropriate timer for the new phase
	switch (NewPhase)
	{
	case EUWVotingPhase::Discussion:
		PhaseTimeRemaining = DiscussionDuration;
		break;
	case EUWVotingPhase::Voting:
		PhaseTimeRemaining = VotingDuration;
		break;
	case EUWVotingPhase::Results:
		PhaseTimeRemaining = ResultsDuration;
		break;
	case EUWVotingPhase::Execution:
		PhaseTimeRemaining = ExecutionDuration;
		break;
	case EUWVotingPhase::None:
	default:
		PhaseTimeRemaining = 0.0f;
		break;
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWVoting: Phase changed %d -> %d (timer: %.1fs)."),
		static_cast<int32>(OldPhase), static_cast<int32>(NewPhase), PhaseTimeRemaining);

	OnVotingPhaseChanged.Broadcast(NewPhase);
}

void UUWVotingSubsystem::OnPhaseTimerExpired()
{
	AdvancePhase();
}

void UUWVotingSubsystem::AdvancePhase()
{
	switch (CurrentPhase)
	{
	case EUWVotingPhase::Discussion:
		// Discussion over -> open voting
		SetPhase(EUWVotingPhase::Voting);
		break;

	case EUWVotingPhase::Voting:
		// Voting over -> tally and show results
		TallyVotes();
		SetPhase(EUWVotingPhase::Results);
		break;

	case EUWVotingPhase::Results:
		// Results shown -> execute ejection if there is one
		if (LastEjectedPlayer.IsValid())
		{
			SetPhase(EUWVotingPhase::Execution);
		}
		else
		{
			// No ejection (tie or all skips) -> back to gameplay
			SetPhase(EUWVotingPhase::None);
		}
		break;

	case EUWVotingPhase::Execution:
		// Execute the ejection, then back to gameplay
		ExecuteEjection();
		SetPhase(EUWVotingPhase::None);
		break;

	case EUWVotingPhase::None:
	default:
		break;
	}
}

// ============================================================================
// Internal — Vote Tallying
// ============================================================================

void UUWVotingSubsystem::TallyVotes()
{
	// Count votes per target. Null target = skip.
	// We use a map from raw APlayerController* to vote count.
	TMap<APlayerController*, int32> VoteCounts;
	int32 SkipCount = 0;

	for (const auto& VotePair : Votes)
	{
		APlayerController* Voter = VotePair.Key.Get();
		if (!Voter)
		{
			continue;
		}

		APlayerController* Target = VotePair.Value.Get();
		if (Target)
		{
			int32& Count = VoteCounts.FindOrAdd(Target);
			Count++;
		}
		else
		{
			SkipCount++;
		}
	}

	// Build results array
	LastResults.Reset();

	// Add skip votes as a result entry with null target
	if (SkipCount > 0)
	{
		FUWVoteResult SkipResult;
		SkipResult.Target = nullptr;
		SkipResult.VoteCount = SkipCount;
		SkipResult.bEjected = false;
		LastResults.Add(SkipResult);
	}

	for (const auto& Pair : VoteCounts)
	{
		FUWVoteResult Result;
		Result.Target = Pair.Key;
		Result.VoteCount = Pair.Value;
		Result.bEjected = false;
		LastResults.Add(Result);
	}

	// Sort by vote count descending
	LastResults.Sort([](const FUWVoteResult& A, const FUWVoteResult& B)
	{
		return A.VoteCount > B.VoteCount;
	});

	// Determine ejection: highest non-skip vote count wins, but no ejection on tie
	LastEjectedPlayer.Reset();

	if (LastResults.Num() > 0)
	{
		// Find the highest vote count among actual targets (not skip).
		// A tie only exists when a *different* target also reaches HighestVoteCount —
		// the very first iteration shouldn't flag itself as tied with itself.
		int32 HighestVoteCount = 0;
		APlayerController* HighestTarget = nullptr;
		bool bTied = false;

		for (const FUWVoteResult& Result : LastResults)
		{
			APlayerController* Target = Result.Target.Get();
			if (!Target)
			{
				continue; // Skip votes
			}

			if (Result.VoteCount > HighestVoteCount)
			{
				HighestVoteCount = Result.VoteCount;
				HighestTarget = Target;
				bTied = false;
			}
			else if (Result.VoteCount == HighestVoteCount
				&& HighestVoteCount > 0
				&& Target != HighestTarget)
			{
				bTied = true;
			}
		}

		// Skip semantics: a skip-vote majority *strictly greater* than any target's
		// count means "no ejection — players collectively chose to skip". An equal
		// count means a tie between skip and the highest-voted player; per the
		// classic Mafia/Among Us rule, that also yields no ejection, but we
		// represent it as a tie rather than overloading "skip wins".
		if (SkipCount > HighestVoteCount)
		{
			bTied = true; // Skip wins outright → no ejection.
		}
		else if (SkipCount == HighestVoteCount && HighestVoteCount > 0)
		{
			bTied = true; // Skip ties with the leading target → no ejection.
		}

		// Eject if there's a clear winner (no tie)
		if (!bTied && HighestTarget && HighestVoteCount > 0)
		{
			LastEjectedPlayer = HighestTarget;

			// Mark the result entry
			for (FUWVoteResult& Result : LastResults)
			{
				if (Result.Target.Get() == HighestTarget)
				{
					Result.bEjected = true;
					break;
				}
			}

			UE_LOG(LogUWGameplay, Log, TEXT("UWVoting: Tally complete. '%s' ejected with %d votes."),
				*HighestTarget->GetName(), HighestVoteCount);
		}
		else
		{
			UE_LOG(LogUWGameplay, Log, TEXT("UWVoting: Tally complete. No ejection (tie or majority skip). "
				"Highest: %d votes, Skip: %d, Tied: %s"),
				HighestVoteCount, SkipCount, bTied ? TEXT("Yes") : TEXT("No"));
		}
	}

	// Broadcast results
	OnVotingResults.Broadcast(LastResults, LastEjectedPlayer.Get());
}

// ============================================================================
// Internal — Ejection Execution
// ============================================================================

void UUWVotingSubsystem::ExecuteEjection()
{
	APlayerController* Ejected = LastEjectedPlayer.Get();
	if (!Ejected || !RoleSubsystem)
	{
		return;
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWVoting: Executing ejection of '%s' (reveal role: %s)."),
		*Ejected->GetName(), bRevealRoleOnEject ? TEXT("Yes") : TEXT("No"));

	RoleSubsystem->EliminatePlayer(Ejected, bRevealRoleOnEject);
}

// ============================================================================
// Internal — Helpers
// ============================================================================

TArray<APlayerController*> UUWVotingSubsystem::GetEligibleVoters() const
{
	TArray<APlayerController*> Eligible;

	if (!RoleSubsystem)
	{
		return Eligible;
	}

	const TArray<FUWRoleAssignment>& Assignments = RoleSubsystem->GetAllAssignments();
	for (const FUWRoleAssignment& Assignment : Assignments)
	{
		APlayerController* PC = Assignment.Player.Get();
		if (PC && Assignment.bAlive && Assignment.Role.bCanVote)
		{
			Eligible.Add(PC);
		}
	}

	return Eligible;
}

bool UUWVotingSubsystem::HaveAllEligibleVotersCast() const
{
	const TArray<APlayerController*> Eligible = GetEligibleVoters();
	if (Eligible.Num() == 0)
	{
		return true;
	}

	for (APlayerController* PC : Eligible)
	{
		bool bHasVoted = false;
		for (const auto& VotePair : Votes)
		{
			if (VotePair.Key.Get() == PC)
			{
				bHasVoted = true;
				break;
			}
		}

		if (!bHasVoted)
		{
			return false;
		}
	}

	return true;
}
