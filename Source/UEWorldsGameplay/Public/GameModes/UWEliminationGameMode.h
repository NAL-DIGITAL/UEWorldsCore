// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameModes/UWGameModeBase.h"
#include "UWEliminationGameMode.generated.h"

class AUWPlayerState;

/**
 * Elimination variant
 */
UENUM(BlueprintType)
enum class EUWEliminationType : uint8
{
	/** Free-for-all last man standing */
	FFA,
	/** Team-based elimination */
	Team
};

/**
 * Elimination round state
 */
UENUM(BlueprintType)
enum class EUWRoundState : uint8
{
	/** Before the round starts */
	PreRound,
	/** Round in progress */
	Active,
	/** Round ended, showing results */
	PostRound,
	/** Match is over */
	MatchOver
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWRoundStartDelegate, int32, RoundNumber, int32, TotalRounds);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWRoundEndDelegate, int32, RoundNumber, int32, WinningTeamOrPlayerId, bool, bTimerExpired);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWPlayerEliminatedDelegate, AUWPlayerState*, EliminatedPlayer, AUWPlayerState*, Killer, int32, RemainingPlayers);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWMatchWinnerDelegate, int32, WinningTeamOrPlayerId, int32, TotalRoundWins);

/**
 * UWEliminationGameMode - Round-based last man standing game mode.
 * No respawns during a round. Configurable lives per round.
 * Supports both FFA and Team variants.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API AUWEliminationGameMode : public AUWGameModeBase
{
	GENERATED_BODY()

public:
	AUWEliminationGameMode();

	// ========== Configuration ==========

	/** Elimination variant */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Elimination")
	EUWEliminationType EliminationType = EUWEliminationType::Team;

	/** Rounds required to win the match */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Elimination", meta = (ClampMin = "1"))
	int32 RoundsToWin = 5;

	/** Maximum total rounds (0 = no max, play until someone wins) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Elimination")
	int32 MaxRounds = 0;

	/** Lives per player per round */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Elimination", meta = (ClampMin = "1"))
	int32 LivesPerRound = 1;

	/** Round time limit in seconds (0 = no limit) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Elimination", meta = (ClampMin = "0.0"))
	float RoundTimeLimit = 120.0f;

	/** Inter-round break time in seconds */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Elimination", meta = (ClampMin = "1.0"))
	float InterRoundBreakTime = 10.0f;

	/** Points awarded for an elimination */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Elimination")
	int32 EliminationPoints = 100;

	/** Points awarded for winning a round */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Elimination")
	int32 RoundWinPoints = 500;

	// ========== State Queries ==========

	/** Get current round number (1-based) */
	UFUNCTION(BlueprintPure, Category = "UW|Elimination")
	int32 GetCurrentRound() const { return CurrentRound; }

	/** Get current round state */
	UFUNCTION(BlueprintPure, Category = "UW|Elimination")
	EUWRoundState GetRoundState() const { return RoundState; }

	/** Get remaining lives for a player in the current round */
	UFUNCTION(BlueprintPure, Category = "UW|Elimination")
	int32 GetPlayerLives(AController* Player) const;

	/** Is the player alive (has lives remaining) this round? */
	UFUNCTION(BlueprintPure, Category = "UW|Elimination")
	bool IsPlayerAlive(AController* Player) const;

	/** Get number of alive players on a team */
	UFUNCTION(BlueprintPure, Category = "UW|Elimination")
	int32 GetAlivePlayersOnTeam(int32 TeamId) const;

	/** Get total alive players (for FFA) */
	UFUNCTION(BlueprintPure, Category = "UW|Elimination")
	int32 GetTotalAlivePlayers() const;

	/** Get round wins for a team */
	UFUNCTION(BlueprintPure, Category = "UW|Elimination")
	int32 GetRoundWins(int32 TeamId) const;

	/** Get remaining round time */
	UFUNCTION(BlueprintPure, Category = "UW|Elimination")
	float GetRemainingRoundTime() const;

	// ========== Events ==========

	/** Called when a round starts */
	UPROPERTY(BlueprintAssignable, Category = "UW|Elimination|Events")
	FUWRoundStartDelegate OnRoundStart;

	/** Called when a round ends */
	UPROPERTY(BlueprintAssignable, Category = "UW|Elimination|Events")
	FUWRoundEndDelegate OnRoundEnd;

	/** Called when a player is eliminated */
	UPROPERTY(BlueprintAssignable, Category = "UW|Elimination|Events")
	FUWPlayerEliminatedDelegate OnPlayerEliminated;

	/** Called when the match winner is determined */
	UPROPERTY(BlueprintAssignable, Category = "UW|Elimination|Events")
	FUWMatchWinnerDelegate OnMatchWinner;

protected:
	virtual void BeginPlay() override;
	virtual void InitGameState() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnPlayerDeath(AController* Player, AActor* Killer) override;
	virtual void OnGameEvent(const FUWScoreEventData& Event) override;
	virtual void StartMatch() override;

	/** Blueprint event: round start */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|Elimination|Events", meta = (DisplayName = "On Round Start"))
	void K2_OnRoundStart(int32 RoundNumber);

	/** Blueprint event: round end */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|Elimination|Events", meta = (DisplayName = "On Round End"))
	void K2_OnRoundEnd(int32 RoundNumber, int32 WinningTeamOrPlayerId);

	/** Blueprint event: player eliminated */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|Elimination|Events", meta = (DisplayName = "On Player Eliminated"))
	void K2_OnPlayerEliminated(AUWPlayerState* EliminatedPlayer, AUWPlayerState* Killer);

	/** Blueprint event: match winner */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|Elimination|Events", meta = (DisplayName = "On Match Winner"))
	void K2_OnMatchWinner(int32 WinningTeamOrPlayerId);

private:
	/** Current round number (1-based) */
	int32 CurrentRound = 0;

	/** Current round state */
	EUWRoundState RoundState = EUWRoundState::PreRound;

	/** Remaining lives per player (Controller -> lives remaining) */
	TMap<TWeakObjectPtr<AController>, int32> PlayerLivesMap;

	/** Round wins per team (TeamId -> wins). For FFA, uses pseudo team IDs from player index */
	TMap<int32, int32> RoundWinsMap;

	/** Time the current round started (server time) */
	float RoundStartTime = 0.0f;

	/** Timer for inter-round break */
	FTimerHandle InterRoundTimerHandle;

	/** Timer for round time limit */
	FTimerHandle RoundTimerHandle;

	/** Begin a new round */
	void StartNewRound();

	/** End the current round */
	void EndRound(int32 WinningTeamOrPlayerId, bool bTimerExpired);

	/** Reset all player lives for a new round */
	void ResetPlayerLives();

	/** Respawn all players for a new round */
	void RespawnAllPlayers();

	/** Check if the round should end */
	void CheckRoundEndConditions();

	/** Check if the match is over */
	bool CheckMatchWinConditions();

	/** Called when round timer expires */
	void OnRoundTimerExpired();

	/** Determine round winner when timer expires (team with most alive, or most kills) */
	int32 DetermineTimerExpiredWinner() const;

	/** Get the unique identifier for a player in FFA (uses PlayerState UniqueId index) */
	int32 GetFFAPlayerId(AController* Player) const;
};
