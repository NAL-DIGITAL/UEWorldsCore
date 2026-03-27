// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "GameModes/UWScoreTypes.h"
#include "UWGameStateBase.generated.h"

class AUWPlayerState;

/**
 * Match state
 */
UENUM(BlueprintType)
enum class EUWMatchState : uint8
{
	/** Waiting for players */
	WaitingToStart,
	/** Warmup period */
	Warmup,
	/** Match in progress */
	InProgress,
	/** Match ended, showing results */
	PostMatch,
	/** Transitioning to next map */
	Transitioning
};

/**
 * UWGameStateBase - Game state with team and scoring support.
 */
UCLASS()
class UWGAMEPLAY_API AUWGameStateBase : public AGameStateBase
{
	GENERATED_BODY()

public:
	AUWGameStateBase();

	// ========== Match State ==========

	/** Get current match state */
	UFUNCTION(BlueprintPure, Category = "UW|Match")
	EUWMatchState GetMatchState() const { return MatchState; }

	/** Set match state (server only) */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Match")
	void SetMatchState(EUWMatchState NewState);

	/** Is match in progress? */
	UFUNCTION(BlueprintPure, Category = "UW|Match")
	bool IsMatchInProgress() const { return MatchState == EUWMatchState::InProgress; }

	/** Get elapsed match time */
	UFUNCTION(BlueprintPure, Category = "UW|Match")
	float GetElapsedMatchTime() const;

	/** Get remaining match time (if time limited) */
	UFUNCTION(BlueprintPure, Category = "UW|Match")
	float GetRemainingMatchTime() const;

	// ========== Teams ==========

	/** Is team-based game? */
	UFUNCTION(BlueprintPure, Category = "UW|Teams")
	bool IsTeamGame() const { return bTeamGame; }

	/** Get number of teams */
	UFUNCTION(BlueprintPure, Category = "UW|Teams")
	int32 GetNumTeams() const { return NumTeams; }

	/** Get team stats */
	UFUNCTION(BlueprintPure, Category = "UW|Teams")
	FUWTeamStats GetTeamStats(int32 TeamId) const;

	/** Get team score */
	UFUNCTION(BlueprintPure, Category = "UW|Teams")
	int32 GetTeamScore(int32 TeamId) const;

	/** Add team score (server only) */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Teams")
	void AddTeamScore(int32 TeamId, int32 Amount);

	/** Get players on team */
	UFUNCTION(BlueprintPure, Category = "UW|Teams")
	TArray<AUWPlayerState*> GetPlayersOnTeam(int32 TeamId) const;

	/** Get player count on team */
	UFUNCTION(BlueprintPure, Category = "UW|Teams")
	int32 GetPlayerCountOnTeam(int32 TeamId) const;

	/** Get best team by score */
	UFUNCTION(BlueprintPure, Category = "UW|Teams")
	int32 GetLeadingTeam() const;

	// ========== Players ==========

	/** Get all UW player states */
	UFUNCTION(BlueprintPure, Category = "UW|Players")
	TArray<AUWPlayerState*> GetAllUWPlayerStates() const;

	/** Get player with highest score */
	UFUNCTION(BlueprintPure, Category = "UW|Players")
	AUWPlayerState* GetLeadingPlayer() const;

	/** Get players sorted by score */
	UFUNCTION(BlueprintPure, Category = "UW|Players")
	TArray<AUWPlayerState*> GetPlayersByScore() const;

	// ========== Score Events ==========

	/** Process a kill event */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Score")
	void ProcessKill(AUWPlayerState* Killer, AUWPlayerState* Victim, bool bHeadshot = false);

	/** Notify first blood */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Score")
	void NotifyFirstBlood(AUWPlayerState* Killer);

	/**
	 * Request a debounced win condition check. Multiple calls within the same frame
	 * are coalesced into a single CheckWinConditions() call in Tick.
	 * Call this from score change events instead of checking every tick.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Match")
	void RequestWinConditionCheck();

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWTeamScoreChangedDelegate OnTeamScoreChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWKillDelegate OnKill;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWMatchStateChangedDelegate, EUWMatchState, NewState);
	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWMatchStateChangedDelegate OnMatchStateChanged;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWFirstBloodDelegate, AUWPlayerState*, Killer);
	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWFirstBloodDelegate OnFirstBlood;

	// ========== Configuration ==========

	/** Score configuration */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Config")
	FUWScoreConfig ScoreConfig;

	/** Match time limit (0 = no limit) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Replicated, Category = "UW|Config")
	float MatchTimeLimit = 600.0f; // 10 minutes

	/** Score limit to win (0 = no limit) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Replicated, Category = "UW|Config")
	int32 ScoreLimit = 0;

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION()
	void OnRep_MatchState();

	UFUNCTION()
	void OnRep_TeamStats();

	/** Initialize team stats */
	void InitializeTeams(int32 InNumTeams);

	/** Check win conditions */
	virtual void CheckWinConditions();

	/** Is team-based game? */
	UPROPERTY(Replicated)
	bool bTeamGame = false;

	/** Number of teams */
	UPROPERTY(Replicated)
	int32 NumTeams = 0;

	/** Current match state */
	UPROPERTY(ReplicatedUsing = OnRep_MatchState)
	EUWMatchState MatchState = EUWMatchState::WaitingToStart;

	/** Team stats */
	UPROPERTY(ReplicatedUsing = OnRep_TeamStats)
	TArray<FUWTeamStats> TeamStats;

	/** Match start time (server time) */
	UPROPERTY(Replicated)
	float MatchStartTime = 0.0f;

	/** Has first blood occurred? */
	UPROPERTY(Replicated)
	bool bFirstBloodOccurred = false;

	/** When true, CheckWinConditions() will be called once in Tick and then reset.
	 *  Set by RequestWinConditionCheck(). Coalesces multiple requests per frame. */
	bool bWinCheckPending = false;

	/** Timer handle for time-limit expiry check */
	FTimerHandle TimeLimitTimerHandle;

	/** Called when the time-limit timer fires */
	void OnTimeLimitExpired();

	friend class AUWGameModeBase;
};
