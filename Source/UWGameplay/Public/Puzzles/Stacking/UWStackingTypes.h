// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWStackingTypes.generated.h"

/**
 * Result of a single stacking-grid move attempt.
 */
UENUM(BlueprintType)
enum class EUWStackingMoveResult : uint8
{
    /** Move rejected (out of bounds, collision, no piece). */
    Invalid,
    /** Piece moved/rotated within the grid. */
    Moved,
    /** Piece could not move down and was locked into the grid. */
    Locked,
    /** Piece was locked AND at least one full line was cleared. */
    LineCleared,
    /** Piece spawned overlapping the grid — game over. */
    GameOver
};

/**
 * Canonical Tetris piece shapes (plus a custom-data fallback).
 */
UENUM(BlueprintType)
enum class EUWStackingPieceShape : uint8
{
    I,
    O,
    T,
    L,
    J,
    S,
    Z,
    Custom
};

/**
 * A falling piece, as a list of cell offsets relative to a pivot point.
 *
 *   CellOffsets are in piece-local space (X = column, Y = row).
 *   The piece's world position on the grid is added to each offset.
 *
 *   Rotation is stored in 90-degree increments; SRS-style rotation is
 *   computed at move-time, not baked into CellOffsets.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWStackingPiece
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Stacking")
    TArray<FIntPoint> CellOffsets;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Stacking")
    int32 ColorIndex = 0;

    /** Rotation as a Yaw in degrees (only 0/90/180/270 are used). Stored as FRotator for BP convenience. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Stacking")
    FRotator Rotation = FRotator::ZeroRotator;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Stacking")
    EUWStackingPieceShape Shape = EUWStackingPieceShape::Custom;

    FORCEINLINE int32 NumCells() const { return CellOffsets.Num(); }
};

/**
 * Cell of the locked / static stacking grid.
 *
 *   bFilled == false → empty (ColorIndex is undefined).
 *   bFilled == true  → settled block (ColorIndex describes the block colour).
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWStackingCell
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Stacking")
    bool bFilled = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Stacking")
    int32 ColorIndex = -1;
};
