// Copyright NALWorlds Team. All Rights Reserved.

#include "Puzzles/MatchThree/UWMatchThreeBoardComponent.h"

#include "UWGameplay.h"

namespace
{
    constexpr int32 GMaxGridDim = 32;
}

UUWMatchThreeBoardComponent::UUWMatchThreeBoardComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

// ===========================================================================
// Grid lifecycle
// ===========================================================================

void UUWMatchThreeBoardComponent::AllocateGrid()
{
    GridWidth  = FMath::Clamp(GridWidth, 3, GMaxGridDim);
    GridHeight = FMath::Clamp(GridHeight, 3, GMaxGridDim);

    Cells.SetNum(GridWidth * GridHeight);
    for (FUWMatchThreeCell& Cell : Cells)
    {
        Cell = FUWMatchThreeCell();
    }
}

void UUWMatchThreeBoardComponent::InitializeBoard(int32 Seed)
{
    LastSeed = Seed;
    Rng.Initialize(Seed);
    NumGemTypes = FMath::Clamp(NumGemTypes, 3, 12);
    MinMatchSize = FMath::Clamp(MinMatchSize, 3, 8);

    AllocateGrid();

    // Fill row by row, column by column, so PickNonMatchingGem can
    // look back at already-placed neighbours.
    for (int32 Y = 0; Y < GridHeight; ++Y)
    {
        for (int32 X = 0; X < GridWidth; ++X)
        {
            const int32 GemType = PickNonMatchingGem(X, Y, Rng);
            Cells[Y * GridWidth + X] = FUWMatchThreeCell(GemType);
        }
    }

    Score = 0;
    TotalCascades = 0;

    UE_LOG(LogUWGameplay, Verbose,
        TEXT("UWMatchThree: Initialized %dx%d board, seed=%d, gemTypes=%d"),
        GridWidth, GridHeight, Seed, NumGemTypes);
}

void UUWMatchThreeBoardComponent::ResetBoard(int32 Seed)
{
    InitializeBoard(Seed);
}

int32 UUWMatchThreeBoardComponent::PickNonMatchingGem(int32 X, int32 Y, FRandomStream& Stream) const
{
    // Try each gem type in a random order and pick the first one that
    // does NOT extend an existing run of 2 same-coloured gems to 3.
    TArray<int32, TInlineAllocator<12>> Candidates;
    Candidates.Reserve(NumGemTypes);
    for (int32 G = 0; G < NumGemTypes; ++G)
    {
        Candidates.Add(G);
    }

    // Fisher-Yates shuffle
    for (int32 i = Candidates.Num() - 1; i > 0; --i)
    {
        const int32 j = Stream.RandRange(0, i);
        Candidates.Swap(i, j);
    }

    auto WouldMatch = [this, X, Y](int32 GemType)
    {
        // Look two cells back along X
        if (X >= 2)
        {
            const int32 L1 = Cells[Y * GridWidth + (X - 1)].GemType;
            const int32 L2 = Cells[Y * GridWidth + (X - 2)].GemType;
            if (L1 == GemType && L2 == GemType)
            {
                return true;
            }
        }
        // Look two cells back along Y
        if (Y >= 2)
        {
            const int32 U1 = Cells[(Y - 1) * GridWidth + X].GemType;
            const int32 U2 = Cells[(Y - 2) * GridWidth + X].GemType;
            if (U1 == GemType && U2 == GemType)
            {
                return true;
            }
        }
        return false;
    };

    for (int32 Candidate : Candidates)
    {
        if (!WouldMatch(Candidate))
        {
            return Candidate;
        }
    }

    // Pathological fallback (only possible if NumGemTypes < 3) — just pick something.
    return Candidates.Num() > 0 ? Candidates[0] : 0;
}

// ===========================================================================
// Cell accessors
// ===========================================================================

FUWMatchThreeCell UUWMatchThreeBoardComponent::GetCell(FIntPoint Coord) const
{
    if (!IsValidCoord(Coord))
    {
        return FUWMatchThreeCell();
    }
    return Cells[CoordToIndex(Coord)];
}

bool UUWMatchThreeBoardComponent::SetCell(FIntPoint Coord, const FUWMatchThreeCell& InCell)
{
    if (!IsValidCoord(Coord))
    {
        return false;
    }
    Cells[CoordToIndex(Coord)] = InCell;
    return true;
}

bool UUWMatchThreeBoardComponent::AreAdjacent(FIntPoint A, FIntPoint B)
{
    return FMath::Abs(A.X - B.X) + FMath::Abs(A.Y - B.Y) == 1;
}

// ===========================================================================
// SwapCells
// ===========================================================================

EUWMatchThreeMoveResult UUWMatchThreeBoardComponent::SwapCells(FIntPoint A, FIntPoint B)
{
    if (!IsValidCoord(A) || !IsValidCoord(B))
    {
        return EUWMatchThreeMoveResult::Invalid;
    }
    if (!AreAdjacent(A, B))
    {
        return EUWMatchThreeMoveResult::Invalid;
    }

    const int32 IdxA = CoordToIndex(A);
    const int32 IdxB = CoordToIndex(B);

    FUWMatchThreeCell& CellA = Cells[IdxA];
    FUWMatchThreeCell& CellB = Cells[IdxB];

    if (CellA.bLocked || CellB.bLocked)
    {
        return EUWMatchThreeMoveResult::Invalid;
    }
    if (CellA.IsEmpty() || CellB.IsEmpty())
    {
        return EUWMatchThreeMoveResult::Invalid;
    }

    // Tentatively swap.
    Swap(CellA, CellB);

    OnCellSwapped.Broadcast(A, B);

    TArray<FUWMatchThreeMatch> Matches = FindMatches();
    if (Matches.Num() == 0)
    {
        // Revert — invalid move from a gameplay perspective.
        Swap(CellA, CellB);
        return EUWMatchThreeMoveResult::NoMatch;
    }

    // First-pass apply (cascade level 1)
    ApplyMatches(Matches, /*CascadeLevel=*/ 1);
    CollapseBoard();

    const int32 ChainLen = DetectCascades(); // returns extra cascade rounds (>=0)
    if (ChainLen > 0)
    {
        return EUWMatchThreeMoveResult::Cascading;
    }
    return EUWMatchThreeMoveResult::Matched;
}

// ===========================================================================
// FindMatches
// ===========================================================================

TArray<FUWMatchThreeMatch> UUWMatchThreeBoardComponent::FindMatches() const
{
    TArray<FUWMatchThreeMatch> Out;

    const int32 Min = FMath::Max(3, MinMatchSize);

    // Horizontal runs (scan each row)
    for (int32 Y = 0; Y < GridHeight; ++Y)
    {
        int32 RunStart = 0;
        int32 RunType = Cells[Y * GridWidth + 0].GemType;
        for (int32 X = 1; X <= GridWidth; ++X)
        {
            const int32 GemType = (X < GridWidth) ? Cells[Y * GridWidth + X].GemType : -2;
            if (GemType != RunType || X == GridWidth)
            {
                const int32 RunLen = X - RunStart;
                if (RunType >= 0 && RunLen >= Min)
                {
                    FUWMatchThreeMatch M;
                    M.GemType = RunType;
                    M.Cells.Reserve(RunLen);
                    for (int32 K = 0; K < RunLen; ++K)
                    {
                        M.Cells.Add(FIntPoint(RunStart + K, Y));
                    }
                    Out.Add(MoveTemp(M));
                }
                RunStart = X;
                RunType = GemType;
            }
        }
    }

    // Vertical runs (scan each column)
    for (int32 X = 0; X < GridWidth; ++X)
    {
        int32 RunStart = 0;
        int32 RunType = Cells[0 * GridWidth + X].GemType;
        for (int32 Y = 1; Y <= GridHeight; ++Y)
        {
            const int32 GemType = (Y < GridHeight) ? Cells[Y * GridWidth + X].GemType : -2;
            if (GemType != RunType || Y == GridHeight)
            {
                const int32 RunLen = Y - RunStart;
                if (RunType >= 0 && RunLen >= Min)
                {
                    FUWMatchThreeMatch M;
                    M.GemType = RunType;
                    M.Cells.Reserve(RunLen);
                    for (int32 K = 0; K < RunLen; ++K)
                    {
                        M.Cells.Add(FIntPoint(X, RunStart + K));
                    }
                    Out.Add(MoveTemp(M));
                }
                RunStart = Y;
                RunType = GemType;
            }
        }
    }

    return Out;
}

// ===========================================================================
// ApplyMatches
// ===========================================================================

int32 UUWMatchThreeBoardComponent::ApplyMatches(const TArray<FUWMatchThreeMatch>& Matches, int32 CascadeLevel)
{
    int32 ClearedCount = 0;
    for (const FUWMatchThreeMatch& Match : Matches)
    {
        for (const FIntPoint& Cell : Match.Cells)
        {
            if (!IsValidCoord(Cell))
            {
                continue;
            }
            const int32 Idx = CoordToIndex(Cell);
            if (Cells[Idx].bLocked)
            {
                continue; // jelly/ice obstacle — not cleared
            }
            if (!Cells[Idx].IsEmpty())
            {
                Cells[Idx].GemType = -1;
                Cells[Idx].bSpecial = false;
                Cells[Idx].SpecialType = EUWMatchThreeSpecialType::None;
                ++ClearedCount;
            }
        }

        Score += CalculateScore(Match.Cells.Num(), CascadeLevel);
        OnMatchFound.Broadcast(Match);
    }
    return ClearedCount;
}

// ===========================================================================
// CollapseBoard
// ===========================================================================

int32 UUWMatchThreeBoardComponent::CollapseBoard()
{
    int32 ShiftCount = 0;

    // Per column: shift non-empty cells downward (toward GridHeight-1),
    // then refill the empty cells at the top with random gems.
    for (int32 X = 0; X < GridWidth; ++X)
    {
        // Write pointer scans from bottom toward top.
        int32 WriteY = GridHeight - 1;
        for (int32 ReadY = GridHeight - 1; ReadY >= 0; --ReadY)
        {
            const int32 ReadIdx = ReadY * GridWidth + X;
            if (Cells[ReadIdx].bLocked)
            {
                // Locked cells stay in place — flush the write pointer above them.
                if (WriteY != ReadY)
                {
                    // Refill everything between WriteY (inclusive) and ReadY (exclusive) at top.
                    // We'll handle this naturally by continuing — locked cell terminates this column.
                    // For simplicity treat locked cells as walls: skip them and continue refill above.
                    // We'll just move WriteY to ReadY - 1 below.
                }
                WriteY = ReadY - 1;
                continue;
            }

            if (!Cells[ReadIdx].IsEmpty())
            {
                if (WriteY != ReadY)
                {
                    const int32 WriteIdx = WriteY * GridWidth + X;
                    Cells[WriteIdx] = Cells[ReadIdx];
                    Cells[ReadIdx] = FUWMatchThreeCell();
                    ++ShiftCount;
                }
                --WriteY;
            }
        }

        // Refill: every remaining empty (non-locked) cell from top down gets a new random gem.
        for (int32 Y = 0; Y < GridHeight; ++Y)
        {
            const int32 Idx = Y * GridWidth + X;
            if (Cells[Idx].IsEmpty() && !Cells[Idx].bLocked)
            {
                const int32 GemType = (NumGemTypes > 0) ? Rng.RandRange(0, NumGemTypes - 1) : 0;
                Cells[Idx] = FUWMatchThreeCell(GemType);
                ++ShiftCount;
            }
        }
    }

    return ShiftCount;
}

// ===========================================================================
// DetectCascades
// ===========================================================================

int32 UUWMatchThreeBoardComponent::DetectCascades()
{
    int32 ChainLen = 0;

    // Note: caller (SwapCells) already did cascade level 1, so cascade chain
    // counting here starts at 2.
    for (int32 i = 0; i < MaxCascadeDepth; ++i)
    {
        TArray<FUWMatchThreeMatch> Matches = FindMatches();
        if (Matches.Num() == 0)
        {
            break;
        }
        ApplyMatches(Matches, /*CascadeLevel=*/ ChainLen + 2);
        CollapseBoard();
        ++ChainLen;
    }

    if (ChainLen > 0)
    {
        ++TotalCascades;
    }

    OnCascadeComplete.Broadcast(ChainLen);

    if (!HasAnyValidMove())
    {
        OnGameOver.Broadcast();
    }

    return ChainLen;
}

// ===========================================================================
// Scoring
// ===========================================================================

int32 UUWMatchThreeBoardComponent::CalculateScore(int32 MatchSize, int32 CascadeLevel) const
{
    if (MatchSize < 3)
    {
        return 0;
    }
    // Bigger matches give >linear scores: size 3 = base*3, size 4 = base*5, size 5+ = base*8.
    const int32 SizeMul = (MatchSize == 3) ? 3
                       : (MatchSize == 4) ? 5
                       : 8 + (MatchSize - 5) * 2; // 5→8, 6→10, 7→12 ...
    const int32 CascadeMul = FMath::Max(1, CascadeLevel);
    return BaseScorePerGem * SizeMul * CascadeMul;
}

// ===========================================================================
// HasAnyValidMove
// ===========================================================================

bool UUWMatchThreeBoardComponent::HasAnyValidMove() const
{
    // Brute-force: for every cell, try swapping with right + down neighbour, check FindMatches.
    // (Cheap enough for 8x8 ≈ 112 trials.)
    UUWMatchThreeBoardComponent* Mutable = const_cast<UUWMatchThreeBoardComponent*>(this);

    for (int32 Y = 0; Y < GridHeight; ++Y)
    {
        for (int32 X = 0; X < GridWidth; ++X)
        {
            const FIntPoint A(X, Y);
            const TArray<FIntPoint, TInlineAllocator<2>> Neighbours = {
                FIntPoint(X + 1, Y),
                FIntPoint(X, Y + 1)
            };

            for (const FIntPoint& B : Neighbours)
            {
                if (!IsValidCoord(B))
                {
                    continue;
                }
                const int32 IdxA = CoordToIndex(A);
                const int32 IdxB = CoordToIndex(B);
                if (Mutable->Cells[IdxA].bLocked || Mutable->Cells[IdxB].bLocked)
                {
                    continue;
                }
                if (Mutable->Cells[IdxA].IsEmpty() || Mutable->Cells[IdxB].IsEmpty())
                {
                    continue;
                }

                Swap(Mutable->Cells[IdxA], Mutable->Cells[IdxB]);
                const bool bFound = FindMatches().Num() > 0;
                Swap(Mutable->Cells[IdxA], Mutable->Cells[IdxB]);

                if (bFound)
                {
                    return true;
                }
            }
        }
    }
    return false;
}
