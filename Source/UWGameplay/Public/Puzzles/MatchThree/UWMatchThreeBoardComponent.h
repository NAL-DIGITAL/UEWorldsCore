// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Math/RandomStream.h"
#include "Puzzles/MatchThree/UWMatchThreeTypes.h"
#include "UWMatchThreeBoardComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWMatchThreeCellSwappedDelegate, FIntPoint, CellA, FIntPoint, CellB);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWMatchThreeMatchFoundDelegate, const FUWMatchThreeMatch&, Match);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWMatchThreeCascadeCompleteDelegate, int32, CascadeChainLength);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWMatchThreeGameOverDelegate);

/**
 * Match-3 board logic component (gravity-down grid).
 *
 *   - Grid is stored row-major (Cells[Y * GridWidth + X]).
 *   - Row 0 is the TOP of the board; row GridHeight-1 is the BOTTOM
 *     (gravity drops cells from low Y toward high Y).
 *   - InitializeBoard guarantees no initial matches.
 *   - SwapCells handles adjacency + match validation; if NoMatch the swap is reverted.
 *   - DetectCascades runs FindMatches + ApplyMatches + CollapseBoard in a loop
 *     until the board is stable, and bumps Score with cascade bonuses.
 */
UCLASS(ClassGroup = (UWPuzzle), BlueprintType, meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWMatchThreeBoardComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UUWMatchThreeBoardComponent();

    // ========== Configuration ==========

    /** Width of the board in cells. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MatchThree|Config", meta = (ClampMin = "3", ClampMax = "32"))
    int32 GridWidth = 8;

    /** Height of the board in cells. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MatchThree|Config", meta = (ClampMin = "3", ClampMax = "32"))
    int32 GridHeight = 8;

    /** Number of distinct gem types (colors). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MatchThree|Config", meta = (ClampMin = "3", ClampMax = "12"))
    int32 NumGemTypes = 6;

    /** Minimum matched run length to count as a match. Standard match-3 = 3. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MatchThree|Config", meta = (ClampMin = "3", ClampMax = "8"))
    int32 MinMatchSize = 3;

    /** Base score per gem cleared. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MatchThree|Config", meta = (ClampMin = "0"))
    int32 BaseScorePerGem = 10;

    /** Maximum cascade depth to prevent runaway loops (safety guard). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MatchThree|Config", meta = (ClampMin = "1", ClampMax = "64"))
    int32 MaxCascadeDepth = 32;

    // ========== State ==========

    /** Flat grid, row-major. Size = GridWidth * GridHeight. */
    UPROPERTY(BlueprintReadOnly, Category = "UW MatchThree|State")
    TArray<FUWMatchThreeCell> Cells;

    /** Accumulated score since last reset. */
    UPROPERTY(BlueprintReadOnly, Category = "UW MatchThree|State")
    int32 Score = 0;

    /** Total cascades triggered since last reset (telemetry). */
    UPROPERTY(BlueprintReadOnly, Category = "UW MatchThree|State")
    int32 TotalCascades = 0;

    // ========== Delegates ==========

    UPROPERTY(BlueprintAssignable, Category = "UW MatchThree|Events")
    FUWMatchThreeCellSwappedDelegate OnCellSwapped;

    UPROPERTY(BlueprintAssignable, Category = "UW MatchThree|Events")
    FUWMatchThreeMatchFoundDelegate OnMatchFound;

    UPROPERTY(BlueprintAssignable, Category = "UW MatchThree|Events")
    FUWMatchThreeCascadeCompleteDelegate OnCascadeComplete;

    UPROPERTY(BlueprintAssignable, Category = "UW MatchThree|Events")
    FUWMatchThreeGameOverDelegate OnGameOver;

    // ========== API ==========

    /** (Re)allocate the grid and fill with random gems guaranteed to contain no initial matches. */
    UFUNCTION(BlueprintCallable, Category = "UW MatchThree")
    void InitializeBoard(int32 Seed);

    /** Reset score / cascade counters and re-roll the board with the same seed. */
    UFUNCTION(BlueprintCallable, Category = "UW MatchThree")
    void ResetBoard(int32 Seed);

    /** Attempt to swap two cells. If non-adjacent, locked, or produces no match the swap is reverted.
     *  After a successful swap, cascades run automatically and Score is updated.
     *  Returns Invalid / NoMatch / Matched / Cascading.
     */
    UFUNCTION(BlueprintCallable, Category = "UW MatchThree")
    EUWMatchThreeMoveResult SwapCells(FIntPoint A, FIntPoint B);

    /** Find every horizontal / vertical run of >= MinMatchSize same-typed gems on the current grid. */
    UFUNCTION(BlueprintCallable, Category = "UW MatchThree")
    TArray<FUWMatchThreeMatch> FindMatches() const;

    /** Clear the cells inside Matches (sets GemType = -1) and add to Score (with CascadeLevel multiplier).
     *  Returns the number of cells cleared. */
    UFUNCTION(BlueprintCallable, Category = "UW MatchThree")
    int32 ApplyMatches(const TArray<FUWMatchThreeMatch>& Matches, int32 CascadeLevel = 1);

    /** Apply gravity (empty cells "fall" downward) and spawn new gems at the top to fill gaps.
     *  Returns the number of empty cells that were filled / shifted. */
    UFUNCTION(BlueprintCallable, Category = "UW MatchThree")
    int32 CollapseBoard();

    /** Repeatedly FindMatches + ApplyMatches + CollapseBoard until the board stabilises.
     *  Returns the cascade chain length (0 if no match in the very first iteration).
     *  Fires OnCascadeComplete at the end. */
    UFUNCTION(BlueprintCallable, Category = "UW MatchThree")
    int32 DetectCascades();

    /** Compute the score awarded for a match of MatchSize cells at the given CascadeLevel. */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW MatchThree")
    int32 CalculateScore(int32 MatchSize, int32 CascadeLevel) const;

    /** Check if any swap on the current grid would create a match (gameplay "shuffle when stuck" hook). */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW MatchThree")
    bool HasAnyValidMove() const;

    // --- Cell accessors -------------------------------------------------

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW MatchThree")
    bool IsValidCoord(FIntPoint Coord) const
    {
        return Coord.X >= 0 && Coord.X < GridWidth && Coord.Y >= 0 && Coord.Y < GridHeight;
    }

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW MatchThree")
    int32 CoordToIndex(FIntPoint Coord) const
    {
        return Coord.Y * GridWidth + Coord.X;
    }

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW MatchThree")
    FUWMatchThreeCell GetCell(FIntPoint Coord) const;

    UFUNCTION(BlueprintCallable, Category = "UW MatchThree")
    bool SetCell(FIntPoint Coord, const FUWMatchThreeCell& InCell);

    /** Last seed used to initialise the board (for re-rolls and persistence). */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW MatchThree")
    int32 GetLastSeed() const { return LastSeed; }

protected:
    /** Pick a random gem type that does NOT create a >=3 horizontal/vertical match
     *  when placed at (X,Y) given the current partial grid. */
    int32 PickNonMatchingGem(int32 X, int32 Y, FRandomStream& Stream) const;

    /** Allocate Cells array sized GridWidth * GridHeight (no fill). */
    void AllocateGrid();

    /** Return true iff |A.X - B.X| + |A.Y - B.Y| == 1. */
    static bool AreAdjacent(FIntPoint A, FIntPoint B);

private:
    /** Persistent RNG used for collapse refills, so DetectCascades stays deterministic per seed. */
    FRandomStream Rng;

    /** Seed last passed to InitializeBoard / ResetBoard. */
    int32 LastSeed = 0;
};
