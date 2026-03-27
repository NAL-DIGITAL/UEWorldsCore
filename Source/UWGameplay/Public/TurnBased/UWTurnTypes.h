// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWTurnTypes.generated.h"

/**
 * Phase of a single turn in the turn-based loop.
 * Order: PreTurn -> Main -> Combat -> PostTurn -> (next player or Intermission if round end)
 */
UENUM(BlueprintType)
enum class EUWTurnPhase : uint8
{
	None,
	PreTurn,      // Before active player acts (draw card, buff tick, upkeep)
	Main,         // Active player's action phase (play cards, move units)
	Combat,       // Auto-resolve combat (for auto-battlers, simultaneous resolution)
	PostTurn,     // End-of-turn effects (burn damage, cooldown ticks)
	Intermission  // Between rounds (shop phase for auto-battlers, draft phase)
};

/**
 * A participant in a turn-based game. Can be a human player or an AI slot.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWTurnParticipant
{
	GENERATED_BODY()

	/** The player controller owning this participant (null for AI-only slots). */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased")
	TWeakObjectPtr<APlayerController> Player;

	/** Unique identifier for this participant. */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased")
	FName ParticipantID;

	/** Position in turn order (lower = earlier). */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased")
	int32 TurnOrder = 0;

	/** How many actions this participant can still take this turn. */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased")
	int32 ActionsRemaining = 1;

	/** If true, this participant has been eliminated and is skipped permanently. */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased")
	bool bEliminated = false;

	/** If true, this participant's next turn is skipped (then reset to false). */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased")
	bool bSkipNextTurn = false;
};

/**
 * A single cell on a 2D game grid.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWGridCell
{
	GENERATED_BODY()

	/** Row index (0-based). */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased|Grid")
	int32 Row = 0;

	/** Column index (0-based). */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased|Grid")
	int32 Column = 0;

	/** The actor currently occupying this cell (null if empty). */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased|Grid")
	TWeakObjectPtr<AActor> OccupyingActor;

	/** If true, this cell is impassable (wall, obstacle). */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased|Grid")
	bool bBlocked = false;

	/** Terrain type identifier (e.g. "Water", "Lava", "Forest"). */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased|Grid")
	FName CellType = NAME_None;

	/** Extensible metadata — movement cost, elevation, buffs, etc. */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased|Grid")
	TMap<FName, float> Properties;
};

/**
 * A request to perform a game action during a turn.
 * Queued and resolved by the TurnManagerSubsystem.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWActionRequest
{
	GENERATED_BODY()

	/** Action type identifier: "Move", "Attack", "UseCard", "Place", or custom. */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased")
	FName ActionType;

	/** Participant or actor ID performing the action. */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased")
	FName SourceID;

	/** Target participant or actor ID. */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased")
	FName TargetID;

	/** Source grid cell (if grid-based). */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased")
	FIntPoint SourceCell = FIntPoint(-1, -1);

	/** Target grid cell (if grid-based). */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased")
	FIntPoint TargetCell = FIntPoint(-1, -1);

	/** Extensible parameters — card ID, ability name, amount, etc. */
	UPROPERTY(BlueprintReadWrite, Category = "TurnBased")
	TMap<FName, FString> Parameters;
};
