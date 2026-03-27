// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RoleAssignment/UWRoleTypes.h"
#include "UWVotingSubsystem.generated.h"

class APlayerController;
class UUWRoleAssignmentSubsystem;

// ============================================================================
// Delegates
// ============================================================================

/** Broadcast when the voting phase changes (Discussion -> Voting -> Results -> Execution -> None). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FUWOnVotingPhaseChanged,
	EUWVotingPhase, NewPhase);

/** Broadcast when a player casts a vote (only if bAnonymousVoting is false). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FUWOnVoteCast,
	APlayerController*, Voter,
	APlayerController*, Target);

/**
 * Broadcast when tallying completes.
 * @param Results       Sorted vote counts per target.
 * @param EjectedPlayer The player ejected (nullptr if tie / all skips).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FUWOnVotingResults,
	const TArray<FUWVoteResult>&, Results,
	APlayerController*, EjectedPlayer);

/** Broadcast when a discussion phase begins (convenience for UI). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWOnDiscussionStarted);

// ============================================================================
// Vote Status (for UI)
// ============================================================================

/** Per-player voting status, returned by GetVoteStatus() for HUD rendering. */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWPlayerVoteStatus
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "UW|Roles|Voting")
	TWeakObjectPtr<APlayerController> Player;

	/** True if this player has cast a vote (or skipped) this round. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Roles|Voting")
	bool bHasVoted = false;
};

// ============================================================================
// Subsystem
// ============================================================================

/**
 * Manages the voting mechanic for social-deduction game modes.
 *
 * Voting flow:
 *   Emergency button / Body report
 *     -> StartVotingRound()
 *       -> Discussion phase (timer)
 *       -> Voting phase (timer)
 *       -> TallyVotes()
 *       -> Results phase (timer)
 *       -> Execution phase (timer) if someone ejected
 *       -> None (resume gameplay)
 *
 * All state is server-authoritative. Phase transitions broadcast delegates
 * so that clients can drive UI from replication or RPC.
 *
 * Integrates with UUWRoleAssignmentSubsystem: only alive, vote-eligible
 * players may cast votes, and ejected players are eliminated through
 * the role assignment subsystem.
 */
UCLASS()
class UWGAMEPLAY_API UUWVotingSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// ========== Lifecycle ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	// ========== Configuration ==========

	/** Duration of the discussion phase in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles|Voting|Config", meta = (ClampMin = "0.0"))
	float DiscussionDuration = 30.0f;

	/** Duration of the voting phase in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles|Voting|Config", meta = (ClampMin = "5.0"))
	float VotingDuration = 15.0f;

	/** Duration of the results display phase in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles|Voting|Config", meta = (ClampMin = "1.0"))
	float ResultsDuration = 5.0f;

	/** Duration of the execution/reveal phase in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles|Voting|Config", meta = (ClampMin = "1.0"))
	float ExecutionDuration = 3.0f;

	/** If true, vote targets are hidden from other players until results are shown. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles|Voting|Config")
	bool bAnonymousVoting = false;

	/** If true, the ejected player's role is revealed on ejection. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles|Voting|Config")
	bool bRevealRoleOnEject = true;

	/** Minimum number of alive players required to start a vote. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles|Voting|Config", meta = (ClampMin = "2"))
	int32 MinPlayersForVote = 3;

	/** Maximum emergency meetings allowed per player per match (0 = unlimited). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles|Voting|Config", meta = (ClampMin = "0"))
	int32 MaxEmergencyMeetingsPerPlayer = 1;

	// ========== State Queries ==========

	/** Get the current voting phase. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Roles|Voting")
	EUWVotingPhase GetCurrentPhase() const { return CurrentPhase; }

	/** Get the remaining time for the current phase. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Roles|Voting")
	float GetPhaseTimeRemaining() const { return PhaseTimeRemaining; }

	/** Get the voting status for all eligible players (who has/hasn't voted). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Roles|Voting")
	TArray<FUWPlayerVoteStatus> GetVoteStatus() const;

	/** Get the tally results from the most recent completed vote. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Roles|Voting")
	const TArray<FUWVoteResult>& GetLastResults() const { return LastResults; }

	/** Is a voting round currently active (any phase other than None)? */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Roles|Voting")
	bool IsVotingActive() const { return CurrentPhase != EUWVotingPhase::None; }

	/** How many emergency meetings has a specific player called this match? */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Roles|Voting")
	int32 GetEmergencyMeetingsUsed(APlayerController* Player) const;

	/** Can a specific player call an emergency meeting right now? */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Roles|Voting")
	bool CanCallEmergencyMeeting(APlayerController* Player) const;

	// ========== Actions ==========

	/**
	 * Begin a voting round. Transitions to Discussion phase.
	 * Only works if no round is currently active.
	 *
	 * @param Caller Optional: the player who called the meeting (for meeting-limit tracking).
	 * @return true if the voting round started successfully.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Roles|Voting")
	bool StartVotingRound(APlayerController* Caller = nullptr);

	/**
	 * Cast a vote against a target player.
	 * Only valid during the Voting phase.
	 * A player can change their vote before the phase ends.
	 *
	 * @param Voter  The player casting the vote.
	 * @param Target The player being voted for. Pass nullptr to skip.
	 * @return true if the vote was accepted.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Roles|Voting")
	bool CastVote(APlayerController* Voter, APlayerController* Target);

	/**
	 * Explicitly skip your vote (equivalent to CastVote(Voter, nullptr)).
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Roles|Voting")
	bool SkipVote(APlayerController* Voter);

	/**
	 * Force-advance to the next phase immediately.
	 * Useful for admin/debug. Calls TallyVotes() if advancing from Voting.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Roles|Voting")
	void ForceAdvancePhase();

	/**
	 * Abort the current voting round entirely and return to None.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Roles|Voting")
	void CancelVotingRound();

	/**
	 * Reset per-match state (emergency meeting counts, last results).
	 * Call between matches alongside UUWRoleAssignmentSubsystem::ResetRoles().
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Roles|Voting")
	void ResetVotingState();

	// ========== Delegates ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Roles|Voting|Events")
	FUWOnVotingPhaseChanged OnVotingPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|Roles|Voting|Events")
	FUWOnVoteCast OnVoteCast;

	UPROPERTY(BlueprintAssignable, Category = "UW|Roles|Voting|Events")
	FUWOnVotingResults OnVotingResults;

	UPROPERTY(BlueprintAssignable, Category = "UW|Roles|Voting|Events")
	FUWOnDiscussionStarted OnDiscussionStarted;

protected:
	/** Current phase of the voting round. */
	EUWVotingPhase CurrentPhase = EUWVotingPhase::None;

	/** Countdown for the current phase. */
	float PhaseTimeRemaining = 0.0f;

	/** Map of Voter -> Target. A null/invalid Target means "skip". */
	TMap<TWeakObjectPtr<APlayerController>, TWeakObjectPtr<APlayerController>> Votes;

	/** Cached reference to the role assignment subsystem. */
	UPROPERTY()
	TObjectPtr<UUWRoleAssignmentSubsystem> RoleSubsystem;

	/** Results from the most recent tally. */
	TArray<FUWVoteResult> LastResults;

	/** The player ejected in the most recent vote (nullptr if none). */
	TWeakObjectPtr<APlayerController> LastEjectedPlayer;

	/** Emergency meeting count per player (persistent across rounds within a match). */
	TMap<TWeakObjectPtr<APlayerController>, int32> EmergencyMeetingsUsed;

private:
	/**
	 * Tally all cast votes and determine the ejection target.
	 * Handles tie-breaking (no ejection on tie) and skip votes.
	 */
	void TallyVotes();

	/** Transition to a new phase, broadcasting the delegate and setting the timer. */
	void SetPhase(EUWVotingPhase NewPhase);

	/** Called when the current phase timer expires. */
	void OnPhaseTimerExpired();

	/** Advance from the current phase to the next logical phase. */
	void AdvancePhase();

	/** Get all alive players that are eligible to vote. */
	TArray<APlayerController*> GetEligibleVoters() const;

	/** Check if all eligible voters have cast their votes (allows early phase advance). */
	bool HaveAllEligibleVotersCast() const;

	/** Execute the ejection: eliminate the player through the role subsystem. */
	void ExecuteEjection();
};
