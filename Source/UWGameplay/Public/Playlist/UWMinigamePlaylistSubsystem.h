// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Playlist/UWPlaylistTypes.h"
#include "UWMinigamePlaylistSubsystem.generated.h"

// ============================================================================
// Delegates
// ============================================================================

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPlaylistStateChanged, EUWPlaylistState, OldState, EUWPlaylistState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPlaylistGameStarting, int32, GameIndex, const FUWPlaylistEntry&, Entry);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPlaylistGameEnded, int32, GameIndex, const TArray<FUWPlaylistPlayerScore>&, Standings);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPlaylistPlayerEliminated, APlayerController*, Player, int32, FinalPlacement);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWPlaylistCompleted, const TArray<FUWPlaylistPlayerScore>&, FinalStandings);

/**
 * UWMinigamePlaylistSubsystem
 *
 * Orchestrates a sequence of minigames (existing game modes) within a single session.
 * Manages intermission screens, cumulative scoring, per-round elimination, and final standings.
 *
 * Pattern: Fall Guys / Mario Party / Stumble Guys -- party game playlist flow.
 *
 * Lifetime: UWorldSubsystem -- one per world, created automatically. Call StartPlaylist()
 * to kick off a session.
 *
 * The subsystem does NOT own the game mode. It coordinates the lifecycle:
 *   WaitingForPlayers -> Intermission -> LoadingGame -> Playing -> GameResults
 *   -> (loop) -> FinalResults -> Finished
 */
UCLASS()
class UWGAMEPLAY_API UUWMinigamePlaylistSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// ========== Lifecycle ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	// ========== Playlist Control ==========

	/**
	 * Start a playlist with the given configuration.
	 * Initializes player scores, optionally randomizes game order, and transitions to WaitingForPlayers.
	 * @param InConfig  The playlist configuration to use.
	 * @return True if the playlist was started successfully.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Playlist")
	bool StartPlaylist(const FUWPlaylistConfig& InConfig);

	/**
	 * Advance to the next game in the playlist.
	 * Transitions through Intermission -> LoadingGame -> Playing.
	 * Called automatically after GameResults, or can be called manually to skip.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Playlist")
	void AdvanceToNextGame();

	/**
	 * Signal that the current minigame has ended.
	 * Collects scores, processes eliminations, and transitions to GameResults.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Playlist")
	void EndCurrentGame();

	/**
	 * Skip directly to the final results, ending the playlist early.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Playlist")
	void SkipToFinalResults();

	/**
	 * Cancel the current playlist entirely, resetting to None state.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Playlist")
	void CancelPlaylist();

	// ========== Scoring ==========

	/**
	 * Record a score for a player in the current game.
	 * The score is multiplied by the current game's ScoreMultiplier and added to the cumulative total.
	 * @param Player  The player controller.
	 * @param Score   Raw score to record (before multiplier).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Playlist")
	void RecordGameScore(APlayerController* Player, int32 Score);

	/**
	 * Record placement-based scores for all active players at once.
	 * Awards points based on finish order: 1st gets most, last gets least.
	 * @param RankedPlayers  Players sorted by their finish order (best first).
	 * @param FirstPlaceScore  Score awarded to 1st place. Decremented for each subsequent place.
	 * @param ScoreDecrement  How much to subtract per placement tier.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Playlist")
	void RecordPlacementScores(const TArray<APlayerController*>& RankedPlayers, int32 FirstPlaceScore = 100, int32 ScoreDecrement = 10);

	// ========== Queries ==========

	/** Get current playlist state. */
	UFUNCTION(BlueprintPure, Category = "UW|Playlist")
	EUWPlaylistState GetPlaylistState() const { return State; }

	/** Get whether a playlist is currently active (any state except None and Finished). */
	UFUNCTION(BlueprintPure, Category = "UW|Playlist")
	bool IsPlaylistActive() const { return State != EUWPlaylistState::None && State != EUWPlaylistState::Finished; }

	/** Get current standings sorted by total score (best first). */
	UFUNCTION(BlueprintCallable, Category = "UW|Playlist")
	TArray<FUWPlaylistPlayerScore> GetStandings() const;

	/** Get standings for only active (non-eliminated) players. */
	UFUNCTION(BlueprintCallable, Category = "UW|Playlist")
	TArray<FUWPlaylistPlayerScore> GetActiveStandings() const;

	/** Check if a player has been eliminated. */
	UFUNCTION(BlueprintPure, Category = "UW|Playlist")
	bool IsPlayerEliminated(APlayerController* Player) const;

	/** Get the current game entry. Returns false if no game is active. */
	UFUNCTION(BlueprintCallable, Category = "UW|Playlist")
	bool GetCurrentGame(FUWPlaylistEntry& OutEntry) const;

	/** Get the current game index (0-based). Returns -1 if no game is active. */
	UFUNCTION(BlueprintPure, Category = "UW|Playlist")
	int32 GetCurrentGameIndex() const { return CurrentGameIndex; }

	/** Get the total number of games in the playlist. */
	UFUNCTION(BlueprintPure, Category = "UW|Playlist")
	int32 GetTotalGameCount() const { return Config.Games.Num(); }

	/** Get the number of remaining (non-eliminated) players. */
	UFUNCTION(BlueprintPure, Category = "UW|Playlist")
	int32 GetRemainingPlayerCount() const;

	/** Get the score data for a specific player. Returns false if player not found. */
	UFUNCTION(BlueprintCallable, Category = "UW|Playlist")
	bool GetPlayerScore(APlayerController* Player, FUWPlaylistPlayerScore& OutScore) const;

	/** Get seconds remaining in the current phase timer. Returns 0 if no timer is active. */
	UFUNCTION(BlueprintPure, Category = "UW|Playlist")
	float GetPhaseTimeRemaining() const;

	/** Get the playlist configuration. */
	UFUNCTION(BlueprintPure, Category = "UW|Playlist")
	const FUWPlaylistConfig& GetConfig() const { return Config; }

	// ========== Player Management ==========

	/**
	 * Register a player for the playlist. Called automatically for players present at start,
	 * but can be called manually for late joiners (during WaitingForPlayers or Intermission).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Playlist")
	void RegisterPlayer(APlayerController* Player);

	/**
	 * Remove a player from the playlist (disconnect, quit, etc.).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Playlist")
	void UnregisterPlayer(APlayerController* Player);

	// ========== Delegates ==========

	/** Broadcast when the playlist state changes. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Playlist|Events")
	FUWPlaylistStateChanged OnPlaylistStateChanged;

	/** Broadcast when a game is about to start. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Playlist|Events")
	FUWPlaylistGameStarting OnGameStarting;

	/** Broadcast when a game ends with current standings. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Playlist|Events")
	FUWPlaylistGameEnded OnGameEnded;

	/** Broadcast when a player is eliminated. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Playlist|Events")
	FUWPlaylistPlayerEliminated OnPlayerEliminated;

	/** Broadcast when the entire playlist is completed with final standings. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Playlist|Events")
	FUWPlaylistCompleted OnPlaylistCompleted;

protected:
	/** Current playlist state. */
	EUWPlaylistState State = EUWPlaylistState::None;

	/** Active playlist configuration. */
	FUWPlaylistConfig Config;

	/** Per-player score tracking. */
	UPROPERTY()
	TArray<FUWPlaylistPlayerScore> PlayerScores;

	/** Index into Config.Games for the current or next game. */
	int32 CurrentGameIndex = -1;

	/** Timer handle for phase durations (intermission, results, etc.). */
	FTimerHandle PhaseTimerHandle;

	// ---- Internal state transitions ----

	/** Transition to a new playlist state. Validates and fires delegates. */
	void SetState(EUWPlaylistState NewState);

	/** Called when the phase timer expires. Drives automatic state progression. */
	void OnPhaseTimerExpired();

	/** Start a timer that calls OnPhaseTimerExpired after the given duration. */
	void StartPhaseTimer(float Duration);

	/** Clear any active phase timer. */
	void ClearPhaseTimer();

	// ---- Scoring helpers ----

	/** Recalculate placements for all players based on total score. */
	void RecalculatePlacements();

	/** Sort the standings array by total score descending. Returns a sorted copy. */
	TArray<FUWPlaylistPlayerScore> BuildSortedStandings() const;

	// ---- Elimination ----

	/**
	 * Process eliminations for the current game (if it's an elimination round).
	 * Eliminates the bottom N players by per-game score for this round.
	 */
	void ProcessEliminations();

	/**
	 * Calculate how many players to eliminate for the current round.
	 * If EliminateCount is 0, auto-calculates based on remaining players and games left.
	 */
	int32 CalculateEliminationCount() const;

	// ---- Player helpers ----

	/** Find the score entry for a player. Returns nullptr if not found. */
	FUWPlaylistPlayerScore* FindPlayerScore(APlayerController* Player);
	const FUWPlaylistPlayerScore* FindPlayerScore(APlayerController* Player) const;

	/** Collect all current PlayerControllers from the world. */
	void GatherCurrentPlayers();

	/** Ensure all registered players have enough PerGameScores entries. */
	void PadPerGameScores();

	// ---- Game flow helpers ----

	/** Begin the intermission phase before the next game. */
	void BeginIntermission();

	/** Begin loading/activating the current game. */
	void BeginLoadingGame();

	/** Start the current game (transition to Playing). */
	void BeginPlaying();

	/** Show per-game results. */
	void ShowGameResults();

	/** Show final results and finish the playlist. */
	void ShowFinalResults();

	/** Check if we have enough players to continue. */
	bool HasEnoughPlayersForNextRound() const;
};
