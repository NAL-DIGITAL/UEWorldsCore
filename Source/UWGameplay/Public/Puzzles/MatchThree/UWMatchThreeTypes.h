// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWMatchThreeTypes.generated.h"

/**
 * Move result returned by UUWMatchThreeBoardComponent::SwapCells.
 */
UENUM(BlueprintType)
enum class EUWMatchThreeMoveResult : uint8
{
    /** Move was rejected (out of bounds, locked cell, non-adjacent, etc.) */
    Invalid,
    /** Move was applied but produced no matches — board will be reverted by caller. */
    NoMatch,
    /** Move produced at least one match on the initial swap. */
    Matched,
    /** Move produced a match and a cascade chain followed. */
    Cascading
};

/**
 * Optional special-piece kind created by larger matches or T/L shapes.
 * (Detection of complex shapes is left to gameplay code — base FindMatches only finds rows/cols.)
 */
UENUM(BlueprintType)
enum class EUWMatchThreeSpecialType : uint8
{
    None,
    /** 3x3 area-of-effect clear */
    Bomb,
    /** Clears the matched piece's row or column */
    Lightning,
    /** Clears a wider radius / rainbow effect */
    Rainbow,
    /** Clears every gem of one color */
    ColorBomb
};

/**
 * A single cell on the match-3 grid.
 *
 *   GemType:  -1 = empty, 0..NumGemTypes-1 = a color/gem index.
 *   bLocked:  true if the cell is immovable (jelly / ice obstacle).
 *   bSpecial: true if the cell holds a special piece (see SpecialType).
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWMatchThreeCell
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MatchThree")
    int32 GemType = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MatchThree")
    bool bLocked = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MatchThree")
    bool bSpecial = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MatchThree")
    EUWMatchThreeSpecialType SpecialType = EUWMatchThreeSpecialType::None;

    FUWMatchThreeCell() = default;

    explicit FUWMatchThreeCell(int32 InGemType)
        : GemType(InGemType)
    {
    }

    FORCEINLINE bool IsEmpty() const { return GemType < 0; }
};

/**
 * A contiguous set of matched cells (a "line" of 3+ of the same colour).
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWMatchThreeMatch
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MatchThree")
    TArray<FIntPoint> Cells;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MatchThree")
    int32 GemType = -1;

    FORCEINLINE int32 Size() const { return Cells.Num(); }
};
