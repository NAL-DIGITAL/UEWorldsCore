// Copyright NALWorlds Team. All Rights Reserved.

#include "Puzzles/Stacking/UWStackingGridComponent.h"

#include "UWGameplay.h"

// ===========================================================================
// Helpers
// ===========================================================================

namespace
{
    /** Canonical "spawn" rotation offsets for each tetromino, in piece-local space.
     *  Pivot is roughly at (1,1) for 3x3 pieces and (1.5,1.5) for the I/O piece. */
    void FillCanonicalShape(EUWStackingPieceShape Shape, TArray<FIntPoint>& OutCells)
    {
        OutCells.Reset();
        switch (Shape)
        {
        case EUWStackingPieceShape::I:
            OutCells = { {0,1}, {1,1}, {2,1}, {3,1} };
            break;
        case EUWStackingPieceShape::O:
            OutCells = { {0,0}, {1,0}, {0,1}, {1,1} };
            break;
        case EUWStackingPieceShape::T:
            OutCells = { {0,1}, {1,1}, {2,1}, {1,0} };
            break;
        case EUWStackingPieceShape::L:
            OutCells = { {0,1}, {1,1}, {2,1}, {2,0} };
            break;
        case EUWStackingPieceShape::J:
            OutCells = { {0,1}, {1,1}, {2,1}, {0,0} };
            break;
        case EUWStackingPieceShape::S:
            OutCells = { {1,0}, {2,0}, {0,1}, {1,1} };
            break;
        case EUWStackingPieceShape::Z:
            OutCells = { {0,0}, {1,0}, {1,1}, {2,1} };
            break;
        case EUWStackingPieceShape::Custom:
        default:
            // Single block fallback
            OutCells = { {0,0} };
            break;
        }
    }

    /** Pivot point each shape rotates around (piece-local space). */
    FVector2D PivotFor(EUWStackingPieceShape Shape)
    {
        switch (Shape)
        {
        case EUWStackingPieceShape::I:  return FVector2D(1.5f, 1.5f);
        case EUWStackingPieceShape::O:  return FVector2D(0.5f, 0.5f);
        default:                        return FVector2D(1.0f, 1.0f);
        }
    }
}

// ===========================================================================
// Construction & lifecycle
// ===========================================================================

UUWStackingGridComponent::UUWStackingGridComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UUWStackingGridComponent::AllocateGrid()
{
    GridWidth  = FMath::Clamp(GridWidth, 4, 32);
    GridHeight = FMath::Clamp(GridHeight, 8, 64);
    Cells.SetNum(GridWidth * GridHeight);
    for (FUWStackingCell& C : Cells)
    {
        C = FUWStackingCell();
    }
}

void UUWStackingGridComponent::InitializeGrid(int32 Seed)
{
    LastSeed = Seed;
    Rng.Initialize(Seed);
    AllocateGrid();

    Score = 0;
    Lines = 0;
    Level = 1;
    bGameOver = false;
    bHasActivePiece = false;
    bHasHeldPiece = false;
    bHoldUsedThisPiece = false;
    HeldPiece = FUWStackingPiece();
    Bag.Reset();
    FallTimer = 0.0f;

    SpawnRandomPiece(Seed);
}

void UUWStackingGridComponent::ResetGrid(int32 Seed)
{
    InitializeGrid(Seed);
}

// ===========================================================================
// Bag / shape factory
// ===========================================================================

FUWStackingPiece UUWStackingGridComponent::MakeShape(EUWStackingPieceShape Shape, int32 ColorIndex)
{
    FUWStackingPiece P;
    P.Shape = Shape;
    P.ColorIndex = ColorIndex;
    P.Rotation = FRotator::ZeroRotator;
    FillCanonicalShape(Shape, P.CellOffsets);
    return P;
}

void UUWStackingGridComponent::RefillBag()
{
    if (Bag.Num() > 0)
    {
        return;
    }
    Bag = {
        EUWStackingPieceShape::I,
        EUWStackingPieceShape::O,
        EUWStackingPieceShape::T,
        EUWStackingPieceShape::L,
        EUWStackingPieceShape::J,
        EUWStackingPieceShape::S,
        EUWStackingPieceShape::Z,
    };
    // Fisher-Yates shuffle
    for (int32 i = Bag.Num() - 1; i > 0; --i)
    {
        const int32 j = Rng.RandRange(0, i);
        Bag.Swap(i, j);
    }
}

EUWStackingPieceShape UUWStackingGridComponent::DrawNextShape()
{
    RefillBag();
    EUWStackingPieceShape S = Bag.Last();
    Bag.Pop(EAllowShrinking::No);
    return S;
}

// ===========================================================================
// Spawning
// ===========================================================================

EUWStackingMoveResult UUWStackingGridComponent::SpawnRandomPiece(int32 Seed)
{
    if (bGameOver)
    {
        return EUWStackingMoveResult::GameOver;
    }

    // Allow callers to reseed mid-game (mostly for tests). 0 = keep current Rng.
    if (Seed != 0)
    {
        LastSeed = Seed;
        Rng.Initialize(Seed);
        Bag.Reset();
    }

    const EUWStackingPieceShape Shape = DrawNextShape();
    CurrentPiece = MakeShape(Shape, static_cast<int32>(Shape));
    bHoldUsedThisPiece = false;

    // Spawn near the top-centre. Piece-local coords roughly [0..3]; shift so it sits at top.
    CurrentPosition = FIntPoint(GridWidth / 2 - 2, 0);
    bHasActivePiece = true;

    OnPieceSpawned.Broadcast(Shape);

    // If the new piece immediately collides with locked cells → game over.
    if (WouldCollide(0, 0, 0))
    {
        bGameOver = true;
        bHasActivePiece = false;
        OnGameOver.Broadcast();
        return EUWStackingMoveResult::GameOver;
    }

    return EUWStackingMoveResult::Moved;
}

// ===========================================================================
// Rotation
// ===========================================================================

FUWStackingPiece UUWStackingGridComponent::RotatedCopy(const FUWStackingPiece& In, int32 RotationStepsCW)
{
    FUWStackingPiece Out = In;
    const int32 N = ((RotationStepsCW % 4) + 4) % 4;
    if (N == 0 || In.Shape == EUWStackingPieceShape::O)
    {
        return Out;
    }

    const FVector2D Pivot = PivotFor(In.Shape);
    Out.CellOffsets.Reset(In.CellOffsets.Num());
    for (const FIntPoint& Off : In.CellOffsets)
    {
        // Use half-grid offsets for pivots so rotation stays on the integer grid.
        FVector2D V(static_cast<float>(Off.X) - Pivot.X, static_cast<float>(Off.Y) - Pivot.Y);
        for (int32 i = 0; i < N; ++i)
        {
            // 90 degrees CW in (X right, Y down) space: (x,y) -> (-y, x)
            const FVector2D R(-V.Y, V.X);
            V = R;
        }
        const float NewXf = V.X + Pivot.X;
        const float NewYf = V.Y + Pivot.Y;
        Out.CellOffsets.Add(FIntPoint(FMath::RoundToInt(NewXf), FMath::RoundToInt(NewYf)));
    }
    Out.Rotation.Yaw = FMath::Fmod(In.Rotation.Yaw + 90.0f * N, 360.0f);
    return Out;
}

// ===========================================================================
// Cells
// ===========================================================================

TArray<FIntPoint> UUWStackingGridComponent::GetCurrentPieceCells() const
{
    TArray<FIntPoint> Out;
    if (!bHasActivePiece)
    {
        return Out;
    }
    Out.Reserve(CurrentPiece.CellOffsets.Num());
    for (const FIntPoint& Off : CurrentPiece.CellOffsets)
    {
        Out.Add(FIntPoint(CurrentPosition.X + Off.X, CurrentPosition.Y + Off.Y));
    }
    return Out;
}

bool UUWStackingGridComponent::WouldCollide(int32 DX, int32 DY, int32 RotationStepsCW) const
{
    if (!bHasActivePiece)
    {
        return true;
    }
    const FUWStackingPiece Rotated = RotatedCopy(CurrentPiece, RotationStepsCW);
    for (const FIntPoint& Off : Rotated.CellOffsets)
    {
        const FIntPoint World(CurrentPosition.X + Off.X + DX, CurrentPosition.Y + Off.Y + DY);
        // Out-of-bounds horizontally or below grid → collide.
        if (World.X < 0 || World.X >= GridWidth || World.Y >= GridHeight)
        {
            return true;
        }
        // Above the top: that's fine for the active piece (it can be partially above).
        if (World.Y < 0)
        {
            continue;
        }
        if (Cells[World.Y * GridWidth + World.X].bFilled)
        {
            return true;
        }
    }
    return false;
}

// ===========================================================================
// Moves
// ===========================================================================

EUWStackingMoveResult UUWStackingGridComponent::MovePiece(int32 DX, int32 DY)
{
    if (bGameOver || !bHasActivePiece)
    {
        return EUWStackingMoveResult::Invalid;
    }

    if (WouldCollide(DX, DY, 0))
    {
        // Failed downward move ⇒ lock.
        if (DY > 0 && DX == 0)
        {
            return LockPiece();
        }
        return EUWStackingMoveResult::Invalid;
    }

    CurrentPosition.X += DX;
    CurrentPosition.Y += DY;
    return EUWStackingMoveResult::Moved;
}

EUWStackingMoveResult UUWStackingGridComponent::RotatePiece(bool bClockwise)
{
    if (bGameOver || !bHasActivePiece)
    {
        return EUWStackingMoveResult::Invalid;
    }
    const int32 Steps = bClockwise ? 1 : 3; // -1 mod 4 == 3

    // SRS-lite wall kicks: try centre, then left, right, up by 1.
    static const FIntPoint Kicks[] = {
        FIntPoint(0, 0),
        FIntPoint(-1, 0),
        FIntPoint(1, 0),
        FIntPoint(0, -1),
        FIntPoint(-2, 0),
        FIntPoint(2, 0),
    };

    for (const FIntPoint& Kick : Kicks)
    {
        if (!WouldCollide(Kick.X, Kick.Y, Steps))
        {
            CurrentPosition.X += Kick.X;
            CurrentPosition.Y += Kick.Y;
            CurrentPiece = RotatedCopy(CurrentPiece, Steps);
            return EUWStackingMoveResult::Moved;
        }
    }
    return EUWStackingMoveResult::Invalid;
}

EUWStackingMoveResult UUWStackingGridComponent::DropPiece()
{
    if (bGameOver || !bHasActivePiece)
    {
        return EUWStackingMoveResult::Invalid;
    }
    int32 DropDist = 0;
    while (!WouldCollide(0, DropDist + 1, 0))
    {
        ++DropDist;
        if (DropDist > GridHeight)
        {
            break; // safety
        }
    }
    CurrentPosition.Y += DropDist;
    return LockPiece();
}

EUWStackingMoveResult UUWStackingGridComponent::LockPiece()
{
    if (!bHasActivePiece)
    {
        return EUWStackingMoveResult::Invalid;
    }

    FuseCurrentPieceIntoGrid();
    bHasActivePiece = false;
    OnPieceLocked.Broadcast();

    const int32 Cleared = ClearLines();
    if (Cleared > 0)
    {
        Score += CalculateScore(Cleared, Level);
        Lines += Cleared;
        Level = 1 + (Lines / FMath::Max(1, LinesPerLevel));
        OnLinesCleared.Broadcast(Cleared);
    }

    // Spawn the next piece (uses bag, Seed=0 keeps current Rng).
    const EUWStackingMoveResult Spawn = SpawnRandomPiece(0);
    if (Spawn == EUWStackingMoveResult::GameOver)
    {
        return EUWStackingMoveResult::GameOver;
    }
    return (Cleared > 0) ? EUWStackingMoveResult::LineCleared : EUWStackingMoveResult::Locked;
}

void UUWStackingGridComponent::FuseCurrentPieceIntoGrid()
{
    for (const FIntPoint& Cell : GetCurrentPieceCells())
    {
        if (!IsValidCoord(Cell))
        {
            continue; // pieces are allowed to extend above the grid; ignore.
        }
        FUWStackingCell& Slot = Cells[CoordToIndex(Cell)];
        Slot.bFilled = true;
        Slot.ColorIndex = CurrentPiece.ColorIndex;
    }
}

// ===========================================================================
// Line clearing
// ===========================================================================

int32 UUWStackingGridComponent::ClearLines()
{
    int32 ClearedCount = 0;
    // Scan bottom → top; whenever a full row is found, shift everything above it down by 1.
    for (int32 Y = GridHeight - 1; Y >= 0; --Y)
    {
        bool bFull = true;
        for (int32 X = 0; X < GridWidth; ++X)
        {
            if (!Cells[Y * GridWidth + X].bFilled)
            {
                bFull = false;
                break;
            }
        }
        if (!bFull)
        {
            continue;
        }

        // Shift everything above Y down by 1, clear top row.
        for (int32 SrcY = Y - 1; SrcY >= 0; --SrcY)
        {
            for (int32 X = 0; X < GridWidth; ++X)
            {
                Cells[(SrcY + 1) * GridWidth + X] = Cells[SrcY * GridWidth + X];
            }
        }
        for (int32 X = 0; X < GridWidth; ++X)
        {
            Cells[X] = FUWStackingCell();
        }
        ++ClearedCount;
        ++Y; // re-test this row since contents shifted down into it.
    }
    return ClearedCount;
}

// ===========================================================================
// Hold
// ===========================================================================

bool UUWStackingGridComponent::HoldPiece()
{
    if (bGameOver || !bHasActivePiece || bHoldUsedThisPiece)
    {
        return false;
    }

    if (!bHasHeldPiece)
    {
        // Stash current, spawn a fresh next.
        HeldPiece = MakeShape(CurrentPiece.Shape, CurrentPiece.ColorIndex);
        bHasHeldPiece = true;
        bHoldUsedThisPiece = true;
        bHasActivePiece = false;
        const EUWStackingMoveResult Spawn = SpawnRandomPiece(0);
        return Spawn != EUWStackingMoveResult::GameOver;
    }

    // Swap held ↔ current. New current spawns at top using held shape.
    FUWStackingPiece Tmp = HeldPiece;
    HeldPiece = MakeShape(CurrentPiece.Shape, CurrentPiece.ColorIndex);
    CurrentPiece = Tmp;
    CurrentPiece.Rotation = FRotator::ZeroRotator;
    FillCanonicalShape(CurrentPiece.Shape, CurrentPiece.CellOffsets);
    CurrentPosition = FIntPoint(GridWidth / 2 - 2, 0);
    bHoldUsedThisPiece = true;

    if (WouldCollide(0, 0, 0))
    {
        bGameOver = true;
        bHasActivePiece = false;
        OnGameOver.Broadcast();
        return false;
    }
    return true;
}

// ===========================================================================
// Tick / scoring
// ===========================================================================

void UUWStackingGridComponent::TickFallTime(float Delta)
{
    if (bGameOver || !bHasActivePiece || Delta <= 0.0f)
    {
        return;
    }
    FallTimer += Delta;
    const float Interval = GetCurrentFallInterval();
    while (FallTimer >= Interval && bHasActivePiece && !bGameOver)
    {
        FallTimer -= Interval;
        MovePiece(0, 1); // will lock if it can't go further down
    }
}

float UUWStackingGridComponent::GetCurrentFallInterval() const
{
    const int32 Lv = FMath::Max(1, Level);
    return BaseFallInterval * FMath::Pow(LevelSpeedMul, static_cast<float>(Lv - 1));
}

int32 UUWStackingGridComponent::CalculateScore(int32 LinesCleared, int32 LevelIn) const
{
    const int32 Lv = FMath::Max(1, LevelIn);
    switch (LinesCleared)
    {
    case 0:  return 0;
    case 1:  return 100 * Lv;
    case 2:  return 300 * Lv;
    case 3:  return 500 * Lv;
    case 4:  return 800 * Lv;          // "Tetris"
    default: return (800 + (LinesCleared - 4) * 400) * Lv;
    }
}
