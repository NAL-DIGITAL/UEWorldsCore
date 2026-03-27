// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "UWPlaylistTypes.generated.h"

/**
 * The current phase of a minigame playlist session.
 */
UENUM(BlueprintType)
enum class EUWPlaylistState : uint8
{
	/** No playlist active. */
	None,
	/** Waiting for enough players to join before starting. */
	WaitingForPlayers,
	/** Between games: showing scores, countdown to next game. */
	Intermission,
	/** Transitioning to the next minigame (map/mode change in progress). */
	LoadingGame,
	/** A minigame is currently in progress. */
	Playing,
	/** Individual game just ended -- showing per-game results. */
	GameResults,
	/** All games finished -- showing cumulative final standings. */
	FinalResults,
	/** Playlist session is complete. */
	Finished
};

/**
 * A single entry in a minigame playlist.
 * Defines which game mode to play, optional map, time limit, scoring, and elimination rules.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWPlaylistEntry
{
	GENERATED_BODY()

	/** Unique identifier for this game within the playlist. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist")
	FName GameID;

	/** Localized display name shown to players. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist")
	FText DisplayName;

	/** Localized description of the minigame rules. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist")
	FText Description;

	/** Game mode class to activate for this minigame. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist")
	TSubclassOf<AGameModeBase> GameModeClass;

	/** Optional map to load for this game. If null, stays on the current map. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist")
	TSoftObjectPtr<UWorld> MapAsset;

	/** Time limit for this minigame in seconds. 0 = no time limit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist", meta = (ClampMin = "0"))
	float TimeLimitSeconds = 120.f;

	/** Multiplier applied to scores earned in this game (e.g., 2x for bonus rounds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist", meta = (ClampMin = "1"))
	int32 ScoreMultiplier = 1;

	/** If true, bottom players are eliminated after this round. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist")
	bool bEliminationRound = false;

	/** How many players to eliminate. 0 = auto-calculate based on remaining player count. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist", meta = (ClampMin = "0", EditCondition = "bEliminationRound"))
	int32 EliminateCount = 0;
};

/**
 * Per-player cumulative score tracker across the playlist.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWPlaylistPlayerScore
{
	GENERATED_BODY()

	/** The player controller (weak ref to avoid preventing GC). */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Playlist")
	TWeakObjectPtr<APlayerController> Player;

	/** Cumulative score across all games played. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Playlist")
	int32 TotalScore = 0;

	/** Score earned in each individual game (index = game index). */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Playlist")
	TArray<int32> PerGameScores;

	/** Current overall placement (1 = first place). Updated after each game. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Playlist")
	int32 Placement = 0;

	/** Whether this player has been eliminated from the playlist. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Playlist")
	bool bEliminated = false;

	/** The game index at which this player was eliminated (-1 = still active). */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Playlist")
	int32 EliminatedAtGame = -1;
};

/**
 * Top-level configuration for an entire minigame playlist session.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWPlaylistConfig
{
	GENERATED_BODY()

	/** Ordered list of games in the playlist. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist")
	TArray<FUWPlaylistEntry> Games;

	/** Duration of the intermission phase between games (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist", meta = (ClampMin = "0"))
	float IntermissionDuration = 10.f;

	/** Duration of the per-game results screen (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist", meta = (ClampMin = "0"))
	float ResultsDuration = 8.f;

	/** Minimum number of players required to start the playlist. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist", meta = (ClampMin = "1"))
	int32 MinPlayers = 2;

	/** If true, the game order is shuffled when the playlist starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist")
	bool bRandomizeOrder = false;

	/** If true, eliminated players can continue watching as spectators. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist")
	bool bAllowEliminatedSpectate = true;

	/** Minimum players remaining to run the final round. If fewer remain, skip to final results. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist", meta = (ClampMin = "1"))
	int32 FinalRoundMinPlayers = 2;

	/** Duration of the final results screen before the playlist is marked Finished (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Playlist", meta = (ClampMin = "0"))
	float FinalResultsDuration = 12.f;
};
