// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWTurnTypes.h"
#include "UWTurnManagerSubsystem.generated.h"

class APlayerController;

// --- Delegates ---

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnTurnStarted, const FUWTurnParticipant&, ActivePlayer, int32, Round);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnTurnEnded, const FUWTurnParticipant&, ActivePlayer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnPhaseChanged, EUWTurnPhase, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnRoundCompleted, int32, RoundNumber);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnActionSubmitted, const FUWActionRequest&, Action);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnActionResolved, const FUWActionRequest&, Action, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnParticipantEliminated, const FUWTurnParticipant&, Participant);

/**
 * UWTurnManagerSubsystem — orchestrates turn-based game flow.
 *
 * Supports:
 * - Sequential turns (card games, board games, strategy)
 * - Simultaneous resolution (auto-battlers: everyone submits, then resolve)
 * - Phase-based turns (PreTurn -> Main -> Combat -> PostTurn -> Intermission)
 * - Turn timers with auto-advance
 * - Participant elimination, skip, and reordering
 *
 * Usage:
 *   1. Call StartGame() with participants
 *   2. Listen to OnTurnStarted / OnPhaseChanged
 *   3. Player submits actions via SubmitAction()
 *   4. Call UseAction() to consume action points, or EndTurn() to advance
 *   5. For auto-battlers: all players SubmitAction() during Main, then ResolveActions() in Combat
 */
UCLASS()
class UWGAMEPLAY_API UUWTurnManagerSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// ========== Game Flow ==========

	/** Initialize and start the game with the given participants. Sets turn order and begins round 1. */
	UFUNCTION(BlueprintCallable, Category = "UW|TurnBased")
	void StartGame(const TArray<FUWTurnParticipant>& Players);

	/** End the current participant's turn and advance to the next eligible participant. */
	UFUNCTION(BlueprintCallable, Category = "UW|TurnBased")
	void EndTurn();

	/** Manually advance to the next phase in the turn sequence. */
	UFUNCTION(BlueprintCallable, Category = "UW|TurnBased")
	void AdvancePhase();

	/** Current player passes their turn (equivalent to EndTurn but semantically different). */
	UFUNCTION(BlueprintCallable, Category = "UW|TurnBased")
	void SkipTurn();

	// ========== Actions ==========

	/** Submit an action request. Validates it's the submitter's turn and queues it. */
	UFUNCTION(BlueprintCallable, Category = "UW|TurnBased")
	bool SubmitAction(const FUWActionRequest& Action);

	/** Process all queued actions (for simultaneous resolution in Combat phase). */
	UFUNCTION(BlueprintCallable, Category = "UW|TurnBased")
	void ResolveActions();

	/** Consume one action point. If ActionsRemaining reaches 0, auto-ends the turn. */
	UFUNCTION(BlueprintCallable, Category = "UW|TurnBased")
	void UseAction();

	// ========== Participants ==========

	/** Eliminate a participant by ID. They will be permanently skipped. */
	UFUNCTION(BlueprintCallable, Category = "UW|TurnBased")
	void EliminateParticipant(FName ParticipantID);

	/** Get the participant whose turn it currently is. Returns false if no game is active. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|TurnBased")
	bool GetCurrentParticipant(FUWTurnParticipant& OutParticipant) const;

	/** Get all participants sorted by TurnOrder. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|TurnBased")
	TArray<FUWTurnParticipant> GetParticipantsInOrder() const;

	/** Manually set turn order from an ordered array of ParticipantIDs. */
	UFUNCTION(BlueprintCallable, Category = "UW|TurnBased")
	void SetTurnOrder(const TArray<FName>& OrderedIDs);

	/** Randomize the turn order. */
	UFUNCTION(BlueprintCallable, Category = "UW|TurnBased")
	void ShuffleTurnOrder();

	/** Convenience: check if it's this player controller's turn. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|TurnBased")
	bool IsMyTurn(APlayerController* PC) const;

	// ========== Queries ==========

	/** Get the current round number. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|TurnBased")
	int32 GetCurrentRound() const { return CurrentRound; }

	/** Get the current turn phase. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|TurnBased")
	EUWTurnPhase GetCurrentPhase() const { return CurrentPhase; }

	/** Get remaining time for the current turn (0 if unlimited). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|TurnBased")
	float GetTurnTimeRemaining() const { return TurnTimeRemaining; }

	/** Is a game currently in progress? */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|TurnBased")
	bool IsGameActive() const { return bGameActive; }

	/** Get the number of non-eliminated participants remaining. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|TurnBased")
	int32 GetAliveParticipantCount() const;

	// ========== Configuration ==========

	/** Time limit per turn in seconds (0 = unlimited). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TurnBased", meta = (ClampMin = "0.0"))
	float TurnTimeLimit = 0.f;

	/** If true, phases auto-advance through the sequence. If false, call AdvancePhase() manually. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TurnBased")
	bool bAutoAdvancePhases = true;

	// ========== Delegates ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|TurnBased|Events")
	FUWOnTurnStarted OnTurnStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW|TurnBased|Events")
	FUWOnTurnEnded OnTurnEnded;

	UPROPERTY(BlueprintAssignable, Category = "UW|TurnBased|Events")
	FUWOnPhaseChanged OnPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|TurnBased|Events")
	FUWOnRoundCompleted OnRoundCompleted;

	UPROPERTY(BlueprintAssignable, Category = "UW|TurnBased|Events")
	FUWOnActionSubmitted OnActionSubmitted;

	UPROPERTY(BlueprintAssignable, Category = "UW|TurnBased|Events")
	FUWOnActionResolved OnActionResolved;

	UPROPERTY(BlueprintAssignable, Category = "UW|TurnBased|Events")
	FUWOnParticipantEliminated OnParticipantEliminated;

protected:
	/** All registered participants. */
	UPROPERTY()
	TArray<FUWTurnParticipant> Participants;

	/** Index into sorted Participants array for the current turn. */
	int32 CurrentTurnIndex = 0;

	/** Current round number (1-based). */
	int32 CurrentRound = 0;

	/** Current phase within the active turn. */
	EUWTurnPhase CurrentPhase = EUWTurnPhase::None;

	/** Remaining time for the current turn. */
	float TurnTimeRemaining = 0.f;

	/** Whether a game is currently running. */
	bool bGameActive = false;

	/** Queue of actions submitted during this turn/phase (for batch resolution). */
	TArray<FUWActionRequest> ActionQueue;

private:
	/** Sort participants by TurnOrder. */
	void SortParticipants();

	/** Begin the turn for the participant at CurrentTurnIndex. */
	void BeginCurrentTurn();

	/** Advance CurrentTurnIndex to the next eligible participant. Returns false if round is over. */
	bool AdvanceToNextParticipant();

	/** Start a new round, resetting per-round state. */
	void BeginNewRound();

	/** Set the current phase and broadcast. */
	void SetPhase(EUWTurnPhase NewPhase);

	/** Get the next phase in the standard sequence. */
	static EUWTurnPhase GetNextPhase(EUWTurnPhase Phase);

	/** Find a participant by ID. Returns nullptr if not found. */
	FUWTurnParticipant* FindParticipant(FName ParticipantID);
	const FUWTurnParticipant* FindParticipant(FName ParticipantID) const;
};
