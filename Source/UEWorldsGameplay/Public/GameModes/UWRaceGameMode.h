// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameModes/UWGameModeBase.h"
#include "UWRaceGameMode.generated.h"

class AUWCheckpoint;
class AUWPlayerState;

/**
 * Race countdown state
 */
UENUM(BlueprintType)
enum class EUWRaceCountdownState : uint8
{
	/** Not started yet */
	Waiting,
	/** Countdown active (3-2-1) */
	Counting,
	/** GO! Race in progress */
	Racing,
	/** Race complete */
	Finished
};

/**
 * Per-player race data (replicated via player state custom stats, stored on game mode)
 */
USTRUCT(BlueprintType)
struct FUWPlayerRaceData
{
	GENERATED_BODY()

	/** Current lap (1-based, 0 = not started) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Race")
	int32 CurrentLap = 0;

	/** Index of the last checkpoint reached */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Race")
	int32 CurrentCheckpoint = -1;

	/** Array of completed lap times (in seconds) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Race")
	TArray<float> LapTimes;

	/** Best lap time */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Race")
	float BestLapTime = 0.0f;

	/** Total race time (from GO to finish) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Race")
	float TotalRaceTime = 0.0f;

	/** Has this player finished the race? */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Race")
	bool bFinished = false;

	/** Finishing position (1st, 2nd, etc. 0 = not finished) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Race")
	int32 FinishPosition = 0;

	/** Time the current lap started */
	UPROPERTY()
	float CurrentLapStartTime = 0.0f;

	/** Number of checkpoints hit on the current lap */
	UPROPERTY()
	int32 CheckpointsHitThisLap = 0;
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWCheckpointReachedRaceDelegate, AUWPlayerState*, Player, int32, CheckpointIndex, int32, TotalCheckpoints);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWLapCompletedDelegate, AUWPlayerState*, Player, int32, LapNumber, float, LapTime);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWRaceFinishedDelegate, AUWPlayerState*, Player, int32, Position, float, TotalTime);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWPositionChangedDelegate, AUWPlayerState*, Player, int32, OldPosition, int32, NewPosition);

/**
 * UWRaceGameMode - Racing game mode with checkpoints, laps, and position tracking.
 * Features a countdown sequence, lap time tracking, and respawn at last checkpoint.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API AUWRaceGameMode : public AUWGameModeBase
{
	GENERATED_BODY()

public:
	AUWRaceGameMode();

	// ========== Configuration ==========

	/** Ordered array of checkpoints. The start/finish checkpoint should be included.
	 *  Use soft references so they can be placed in different streaming levels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Race")
	TArray<TSoftObjectPtr<AUWCheckpoint>> Checkpoints;

	/** Number of laps to complete */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Race", meta = (ClampMin = "1"))
	int32 TotalLaps = 3;

	/** Countdown duration before "GO" (seconds per count) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Race", meta = (ClampMin = "0.5"))
	float CountdownInterval = 1.0f;

	/** Number of countdown ticks (e.g. 3 = "3, 2, 1, GO!") */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Race", meta = (ClampMin = "1"))
	int32 CountdownCount = 3;

	/** Points awarded per checkpoint */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Race")
	int32 CheckpointPoints = 50;

	/** Points awarded per lap completed */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Race")
	int32 LapPoints = 200;

	/** Points awarded for finishing (base, reduced per position) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Race")
	int32 FinishBasePoints = 1000;

	/** Points reduction per position (e.g. 1st gets base, 2nd gets base - reduction, ...) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Race")
	int32 FinishPointsReductionPerPlace = 200;

	// ========== State Queries ==========

	/** Get countdown state */
	UFUNCTION(BlueprintPure, Category = "UW|Race")
	EUWRaceCountdownState GetCountdownState() const { return CountdownState; }

	/** Get current countdown number (3, 2, 1, 0=GO) */
	UFUNCTION(BlueprintPure, Category = "UW|Race")
	int32 GetCurrentCountdownNumber() const { return CurrentCountdownNumber; }

	/** Get race data for a player */
	UFUNCTION(BlueprintPure, Category = "UW|Race")
	FUWPlayerRaceData GetPlayerRaceData(AController* Player) const;

	/** Get player's current position in the race */
	UFUNCTION(BlueprintPure, Category = "UW|Race")
	int32 GetPlayerPosition(AController* Player) const;

	/** Get total number of checkpoints */
	UFUNCTION(BlueprintPure, Category = "UW|Race")
	int32 GetTotalCheckpoints() const;

	/** Get all players sorted by position */
	UFUNCTION(BlueprintPure, Category = "UW|Race")
	TArray<AUWPlayerState*> GetPlayersByPosition() const;

	/** Get best lap time across all players */
	UFUNCTION(BlueprintPure, Category = "UW|Race")
	float GetOverallBestLapTime() const;

	/** Get number of players who have finished */
	UFUNCTION(BlueprintPure, Category = "UW|Race")
	int32 GetFinishedPlayerCount() const;

	/** Has every player finished? */
	UFUNCTION(BlueprintPure, Category = "UW|Race")
	bool IsRaceComplete() const;

	// ========== Events ==========

	/** Called when a player reaches a checkpoint */
	UPROPERTY(BlueprintAssignable, Category = "UW|Race|Events")
	FUWCheckpointReachedRaceDelegate OnCheckpointReached;

	/** Called when a player completes a lap */
	UPROPERTY(BlueprintAssignable, Category = "UW|Race|Events")
	FUWLapCompletedDelegate OnLapCompleted;

	/** Called when a player finishes the race */
	UPROPERTY(BlueprintAssignable, Category = "UW|Race|Events")
	FUWRaceFinishedDelegate OnRaceFinished;

	/** Called when a player's position changes */
	UPROPERTY(BlueprintAssignable, Category = "UW|Race|Events")
	FUWPositionChangedDelegate OnPositionChanged;

protected:
	virtual void BeginPlay() override;
	virtual void InitGameState() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void StartMatch() override;
	virtual void OnPlayerDeath(AController* Player, AActor* Killer) override;

	/** Blueprint event: countdown tick */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|Race|Events", meta = (DisplayName = "On Countdown Tick"))
	void K2_OnCountdownTick(int32 Number);

	/** Blueprint event: race started (GO!) */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|Race|Events", meta = (DisplayName = "On Race Started"))
	void K2_OnRaceStarted();

	/** Blueprint event: player finished */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|Race|Events", meta = (DisplayName = "On Player Finished"))
	void K2_OnPlayerFinished(AUWPlayerState* Player, int32 Position);

private:
	/** Countdown state */
	EUWRaceCountdownState CountdownState = EUWRaceCountdownState::Waiting;

	/** Current countdown number */
	int32 CurrentCountdownNumber = 0;

	/** Timer for countdown */
	FTimerHandle CountdownTimerHandle;

	/** Per-player race data */
	TMap<TWeakObjectPtr<AController>, FUWPlayerRaceData> PlayerRaceDataMap;

	/** Resolved checkpoint actors (populated in BeginPlay) */
	TArray<TWeakObjectPtr<AUWCheckpoint>> ResolvedCheckpoints;

	/** Next finish position to assign */
	int32 NextFinishPosition = 1;

	/** Time when the race started (GO!) */
	float RaceStartTime = 0.0f;

	/** Previous positions for change detection */
	TMap<TWeakObjectPtr<AController>, int32> PreviousPositions;

	/** Begin the countdown sequence */
	void StartCountdown();

	/** Called each countdown tick */
	void OnCountdownTick();

	/** Called when countdown reaches GO */
	void OnCountdownComplete();

	/** Resolve soft checkpoint references */
	void ResolveCheckpoints();

	/** Initialize race data for all players */
	void InitializePlayerRaceData();

	/** Called when a checkpoint overlap is detected */
	UFUNCTION()
	void OnCheckpointOverlap(AUWCheckpoint* Checkpoint, AActor* Actor, int32 CheckpointIndex);

	/** Handle a player reaching a checkpoint */
	void HandleCheckpointReached(AController* Player, int32 CheckpointIndex);

	/** Handle a player completing a lap */
	void HandleLapCompleted(AController* Player);

	/** Handle a player finishing the race */
	void HandlePlayerFinished(AController* Player);

	/** Respawn player at their last checkpoint */
	void RespawnAtLastCheckpoint(AController* Player);

	/** Update all player positions and broadcast changes */
	void UpdatePositions();

	/** Calculate a sort key for a player (higher = further ahead) */
	int64 GetPlayerProgressKey(const FUWPlayerRaceData& Data) const;

	/** Get the world location of a resolved checkpoint by index */
	FTransform GetCheckpointTransform(int32 Index) const;
};
