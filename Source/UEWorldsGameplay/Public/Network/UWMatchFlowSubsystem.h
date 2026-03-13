// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Network/UWMatchFlowConfig.h"
#include "UWMatchFlowSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWMatchPhaseChanged, EUWMatchPhase, OldPhase, EUWMatchPhase, NewPhase);

/**
 * Manages the lifecycle of a match: lobby, warmup, in-progress rounds, and post-match.
 * Driven by a UUWMatchFlowConfig data asset that defines durations and round settings.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWMatchFlowSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Set the active match configuration. Should be called before transitioning out of Lobby. */
	UFUNCTION(BlueprintCallable, Category = "UW|Match")
	void SetMatchConfig(UUWMatchFlowConfig* Config);

	/** Get the active match configuration. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Match")
	UUWMatchFlowConfig* GetMatchConfig() const { return ActiveConfig; }

	/** Transition to a new match phase. Validates the transition before applying. */
	UFUNCTION(BlueprintCallable, Category = "UW|Match")
	bool TransitionTo(EUWMatchPhase NewPhase);

	/** Get the current match phase. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Match")
	EUWMatchPhase GetCurrentPhase() const { return CurrentPhase; }

	/** Get seconds remaining in the current phase. Returns 0 if no timer is active. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Match")
	float GetPhaseTimeRemaining() const;

	/** Get the current round number (1-based). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Match")
	int32 GetCurrentRound() const { return CurrentRound; }

	/** Broadcast when the match phase changes. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Match")
	FUWMatchPhaseChanged OnPhaseChanged;

protected:
	UPROPERTY()
	TObjectPtr<UUWMatchFlowConfig> ActiveConfig;

	EUWMatchPhase CurrentPhase = EUWMatchPhase::Lobby;

	FTimerHandle PhaseTimerHandle;

	int32 CurrentRound = 0;

	/** Called when the phase timer expires. Advances to the next phase automatically. */
	void OnPhaseTimerExpired();

	/** Check whether a transition from one phase to another is valid. */
	bool ValidateTransition(EUWMatchPhase From, EUWMatchPhase To) const;

	/** Start a timer for the given duration that will call OnPhaseTimerExpired. */
	void StartPhaseTimer(float Duration);

	/** Clear any active phase timer. */
	void ClearPhaseTimer();
};
