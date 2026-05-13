// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Math/RandomStream.h"
#include "Puzzles/Stacking/UWStackingTypes.h"
#include "UWStackingGridComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWStackingPieceSpawnedDelegate, EUWStackingPieceShape, Shape);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWStackingPieceLockedDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWStackingLinesClearedDelegate, int32, Count);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWStackingGameOverDelegate);

/**
 * Stacking / Tetris-like grid component.
 *
 *   - Cells are stored row-major (Cells[Y * GridWidth + X]).
 *   - Y=0 is the TOP of the grid; gravity moves pieces toward Y=GridHeight-1.
 *   - Standard 7-tetromino bag-based randomiser, SRS-style rotation.
 *   - One active "current" piece floats above the locked cells until LockPiece()
 *     fuses it into the grid (after which a new piece spawns).
 */
UCLASS(ClassGroup = (UWPuzzle), BlueprintType, meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWStackingGridComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UUWStackingGridComponent();

    // ========== Configuration ==========

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Stacking|Config", meta = (ClampMin = "4", ClampMax = "32"))
    int32 GridWidth = 10;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Stacking|Config", meta = (ClampMin = "8", ClampMax = "64"))
    int32 GridHeight = 20;

    /** Seconds between automatic 1-step downward falls at level 1. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Stacking|Config", meta = (ClampMin = "0.05", ClampMax = "10.0"))
    float BaseFallInterval = 1.0f;

    /** Multiplier applied per level above 1. Final interval = BaseFallInterval * pow(LevelSpeedMul, Level - 1). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Stacking|Config", meta = (ClampMin = "0.1", ClampMax = "1.0"))
    float LevelSpeedMul = 0.85f;

    /** Lines required per level-up. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Stacking|Config", meta = (ClampMin = "1"))
    int32 LinesPerLevel = 10;

    // ========== State (read-only at runtime) ==========

    UPROPERTY(BlueprintReadOnly, Category = "UW Stacking|State")
    TArray<FUWStackingCell> Cells;

    UPROPERTY(BlueprintReadOnly, Category = "UW Stacking|State")
    FUWStackingPiece CurrentPiece;

    UPROPERTY(BlueprintReadOnly, Category = "UW Stacking|State")
    FIntPoint CurrentPosition = FIntPoint::ZeroValue;

    UPROPERTY(BlueprintReadOnly, Category = "UW Stacking|State")
    bool bHasActivePiece = false;

    UPROPERTY(BlueprintReadOnly, Category = "UW Stacking|State")
    bool bGameOver = false;

    UPROPERTY(BlueprintReadOnly, Category = "UW Stacking|State")
    int32 Score = 0;

    UPROPERTY(BlueprintReadOnly, Category = "UW Stacking|State")
    int32 Lines = 0;

    UPROPERTY(BlueprintReadOnly, Category = "UW Stacking|State")
    int32 Level = 1;

    /** Held piece (Hold mechanic). Shape == Custom + 0 offsets when slot is empty. */
    UPROPERTY(BlueprintReadOnly, Category = "UW Stacking|State")
    FUWStackingPiece HeldPiece;

    UPROPERTY(BlueprintReadOnly, Category = "UW Stacking|State")
    bool bHasHeldPiece = false;

    /** Has the player used Hold for the current piece? (Resets when a new piece spawns.) */
    UPROPERTY(BlueprintReadOnly, Category = "UW Stacking|State")
    bool bHoldUsedThisPiece = false;

    // ========== Delegates ==========

    UPROPERTY(BlueprintAssignable, Category = "UW Stacking|Events")
    FUWStackingPieceSpawnedDelegate OnPieceSpawned;

    UPROPERTY(BlueprintAssignable, Category = "UW Stacking|Events")
    FUWStackingPieceLockedDelegate OnPieceLocked;

    UPROPERTY(BlueprintAssignable, Category = "UW Stacking|Events")
    FUWStackingLinesClearedDelegate OnLinesCleared;

    UPROPERTY(BlueprintAssignable, Category = "UW Stacking|Events")
    FUWStackingGameOverDelegate OnGameOver;

    // ========== API ==========

    UFUNCTION(BlueprintCallable, Category = "UW Stacking")
    void InitializeGrid(int32 Seed);

    UFUNCTION(BlueprintCallable, Category = "UW Stacking")
    void ResetGrid(int32 Seed);

    /** Spawn a random piece at the top of the grid. Sets bGameOver if it overlaps. */
    UFUNCTION(BlueprintCallable, Category = "UW Stacking")
    EUWStackingMoveResult SpawnRandomPiece(int32 Seed);

    /** Move the current piece by (DX, DY). DY positive == down. */
    UFUNCTION(BlueprintCallable, Category = "UW Stacking")
    EUWStackingMoveResult MovePiece(int32 DX, int32 DY);

    /** Rotate the current piece in 90-degree steps. */
    UFUNCTION(BlueprintCallable, Category = "UW Stacking")
    EUWStackingMoveResult RotatePiece(bool bClockwise);

    /** Hard-drop: instantly move the piece down until it would collide, then lock. */
    UFUNCTION(BlueprintCallable, Category = "UW Stacking")
    EUWStackingMoveResult DropPiece();

    /** Lock the current piece into the grid, clear lines, score, then spawn a new piece. */
    UFUNCTION(BlueprintCallable, Category = "UW Stacking")
    EUWStackingMoveResult LockPiece();

    /** Scan for full rows, clear them and gravity-shift everything above downward.
     *  Returns the number of lines cleared. */
    UFUNCTION(BlueprintCallable, Category = "UW Stacking")
    int32 ClearLines();

    /** Swap current piece with held piece (or stash current if hold is empty).
     *  Returns false if Hold is unavailable (already used this drop or no active piece). */
    UFUNCTION(BlueprintCallable, Category = "UW Stacking")
    bool HoldPiece();

    /** Advance internal "auto-fall" timer by Delta seconds. When it exceeds the
     *  level-adjusted interval, the current piece falls one row (or locks). */
    UFUNCTION(BlueprintCallable, Category = "UW Stacking")
    void TickFallTime(float Delta);

    /** Compute score for clearing N lines at a given level.  Classic Tetris values:
     *  1 = 100*Level, 2 = 300*Level, 3 = 500*Level, 4 = 800*Level (= "Tetris"). */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Stacking")
    int32 CalculateScore(int32 LinesCleared, int32 LevelIn) const;

    /** Will the current piece collide with the grid boundary or filled cells
     *  if shifted by (DX,DY) with the given rotation override? */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Stacking")
    bool WouldCollide(int32 DX, int32 DY, int32 RotationStepsCW) const;

    /** Helper: get the world cells that the current piece occupies given an
     *  optional position / rotation override. */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Stacking")
    TArray<FIntPoint> GetCurrentPieceCells() const;

    /** Auto-fall interval based on current level. */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Stacking")
    float GetCurrentFallInterval() const;

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Stacking")
    bool IsValidCoord(FIntPoint C) const
    {
        return C.X >= 0 && C.X < GridWidth && C.Y >= 0 && C.Y < GridHeight;
    }

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Stacking")
    int32 CoordToIndex(FIntPoint C) const { return C.Y * GridWidth + C.X; }

    /** Build the canonical CellOffsets for a built-in tetromino shape. */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Stacking")
    static FUWStackingPiece MakeShape(EUWStackingPieceShape Shape, int32 ColorIndex);

protected:
    /** Apply the current piece into the locked grid (no clearing). */
    void FuseCurrentPieceIntoGrid();

    /** Refill the 7-bag if it is empty. */
    void RefillBag();

    /** Pull next piece shape out of the bag. */
    EUWStackingPieceShape DrawNextShape();

    /** Allocate Cells array. */
    void AllocateGrid();

    /** Rotate a piece by N (0..3) 90-degree clockwise steps and return the rotated copy. */
    static FUWStackingPiece RotatedCopy(const FUWStackingPiece& In, int32 RotationStepsCW);

private:
    FRandomStream Rng;
    int32 LastSeed = 0;

    /** 7-piece bag (Tetris randomiser). */
    TArray<EUWStackingPieceShape> Bag;

    /** Accumulator for auto-fall. */
    float FallTimer = 0.0f;
};
