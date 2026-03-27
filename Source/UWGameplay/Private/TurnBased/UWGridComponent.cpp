// Copyright NALWorlds Team. All Rights Reserved.

#include "TurnBased/UWGridComponent.h"
#include "UWGameplay.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"

// ========== A* Internal Types ==========

namespace UWGridPathfinding
{
	struct FPathNode
	{
		FIntPoint Cell;
		int32 GCost = TNumericLimits<int32>::Max();  // Cost from start
		int32 HCost = 0;                              // Heuristic to end
		int32 FCost() const { return GCost + HCost; }
		FIntPoint Parent = FIntPoint(-1, -1);
		bool bOpen = false;
		bool bClosed = false;
	};

	static int32 ManhattanDistance(FIntPoint A, FIntPoint B)
	{
		return FMath::Abs(A.X - B.X) + FMath::Abs(A.Y - B.Y);
	}

	/** Chebyshev distance — used when diagonals are allowed (cost 1 for diagonal). */
	static int32 ChebyshevDistance(FIntPoint A, FIntPoint B)
	{
		return FMath::Max(FMath::Abs(A.X - B.X), FMath::Abs(A.Y - B.Y));
	}
}

// ========== Constructor ==========

UUWGridComponent::UUWGridComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.0f; // Only used for debug drawing
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

// ========== Lifecycle ==========

void UUWGridComponent::BeginPlay()
{
	Super::BeginPlay();

	InitializeGrid();

	// Enable tick only if debug drawing is requested
	PrimaryComponentTick.SetTickFunctionEnable(bDrawDebugGrid);
}

void UUWGridComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bDrawDebugGrid)
	{
		DrawDebugVisualization();
	}
	else
	{
		// Disable tick if debug drawing was turned off at runtime
		PrimaryComponentTick.SetTickFunctionEnable(false);
	}
}

// ========== Initialization ==========

void UUWGridComponent::InitializeGrid()
{
	Rows = FMath::Max(Rows, 1);
	Columns = FMath::Max(Columns, 1);

	const int32 TotalCells = Rows * Columns;
	Cells.Empty(TotalCells);
	Cells.SetNum(TotalCells);

	for (int32 R = 0; R < Rows; ++R)
	{
		for (int32 C = 0; C < Columns; ++C)
		{
			const int32 Idx = R * Columns + C;
			Cells[Idx].Row = R;
			Cells[Idx].Column = C;
			Cells[Idx].OccupyingActor = nullptr;
			Cells[Idx].bBlocked = false;
			Cells[Idx].CellType = NAME_None;
			Cells[Idx].Properties.Empty();
		}
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWGridComponent: Initialized %dx%d grid (%d cells, CellSize=%.1f) on '%s'."),
		Rows, Columns, TotalCells, CellSize,
		GetOwner() ? *GetOwner()->GetName() : TEXT("None"));
}

// ========== Coordinate Conversion ==========

FIntPoint UUWGridComponent::WorldToCell(FVector WorldPos) const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FIntPoint(-1, -1);
	}

	// Transform world position to local space relative to owner
	const FVector LocalPos = Owner->GetActorTransform().InverseTransformPosition(WorldPos);

	// Grid origin is at (0,0) local; Row along X, Column along Y
	const int32 Row = FMath::FloorToInt(LocalPos.X / CellSize);
	const int32 Col = FMath::FloorToInt(LocalPos.Y / CellSize);

	if (Row < 0 || Row >= Rows || Col < 0 || Col >= Columns)
	{
		return FIntPoint(-1, -1);
	}

	return FIntPoint(Row, Col);
}

FVector UUWGridComponent::CellToWorld(FIntPoint Cell) const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FVector::ZeroVector;
	}

	// Cell center in local space
	const FVector LocalCenter(
		(static_cast<float>(Cell.X) + 0.5f) * CellSize,
		(static_cast<float>(Cell.Y) + 0.5f) * CellSize,
		0.f
	);

	return Owner->GetActorTransform().TransformPosition(LocalCenter);
}

// ========== Cell Access ==========

FUWGridCell UUWGridComponent::GetCell(int32 Row, int32 Col) const
{
	const int32 Idx = CellIndex(Row, Col);
	if (Idx < 0)
	{
		return FUWGridCell();
	}
	return Cells[Idx];
}

void UUWGridComponent::SetCellOccupant(FIntPoint Cell, AActor* Actor)
{
	const int32 Idx = CellIndex(Cell);
	if (Idx < 0)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWGridComponent: SetCellOccupant — cell (%d,%d) out of bounds."),
			Cell.X, Cell.Y);
		return;
	}

	Cells[Idx].OccupyingActor = Actor;
}

void UUWGridComponent::ClearCell(FIntPoint Cell)
{
	const int32 Idx = CellIndex(Cell);
	if (Idx < 0)
	{
		return;
	}

	Cells[Idx].OccupyingActor = nullptr;
}

bool UUWGridComponent::IsCellOccupied(FIntPoint Cell) const
{
	const int32 Idx = CellIndex(Cell);
	if (Idx < 0)
	{
		return false;
	}

	return Cells[Idx].OccupyingActor.IsValid();
}

bool UUWGridComponent::IsCellBlocked(FIntPoint Cell) const
{
	const int32 Idx = CellIndex(Cell);
	if (Idx < 0)
	{
		return true; // Out of bounds is treated as blocked
	}

	return Cells[Idx].bBlocked;
}

AActor* UUWGridComponent::GetOccupant(FIntPoint Cell) const
{
	const int32 Idx = CellIndex(Cell);
	if (Idx < 0)
	{
		return nullptr;
	}

	return Cells[Idx].OccupyingActor.Get();
}

bool UUWGridComponent::MoveOccupant(FIntPoint From, FIntPoint To)
{
	const int32 FromIdx = CellIndex(From);
	const int32 ToIdx = CellIndex(To);

	if (FromIdx < 0 || ToIdx < 0)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWGridComponent: MoveOccupant — invalid coordinates (from (%d,%d) to (%d,%d))."),
			From.X, From.Y, To.X, To.Y);
		return false;
	}

	if (Cells[ToIdx].bBlocked)
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWGridComponent: MoveOccupant — target (%d,%d) is blocked."),
			To.X, To.Y);
		return false;
	}

	if (Cells[ToIdx].OccupyingActor.IsValid())
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWGridComponent: MoveOccupant — target (%d,%d) is occupied."),
			To.X, To.Y);
		return false;
	}

	Cells[ToIdx].OccupyingActor = Cells[FromIdx].OccupyingActor;
	Cells[FromIdx].OccupyingActor = nullptr;

	return true;
}

void UUWGridComponent::SetCellType(FIntPoint Cell, FName Type)
{
	const int32 Idx = CellIndex(Cell);
	if (Idx < 0)
	{
		return;
	}

	Cells[Idx].CellType = Type;
}

void UUWGridComponent::ClearAllOccupants()
{
	for (FUWGridCell& Cell : Cells)
	{
		Cell.OccupyingActor = nullptr;
	}
}

// ========== Queries ==========

TArray<FIntPoint> UUWGridComponent::GetAdjacentCells(FIntPoint Cell, bool bIncludeDiagonals) const
{
	TArray<FIntPoint> Result;

	// Cardinal directions
	static const FIntPoint Cardinals[] = {
		FIntPoint(-1,  0),  // Up
		FIntPoint( 1,  0),  // Down
		FIntPoint( 0, -1),  // Left
		FIntPoint( 0,  1)   // Right
	};

	// Diagonal directions
	static const FIntPoint Diagonals[] = {
		FIntPoint(-1, -1),  // Up-Left
		FIntPoint(-1,  1),  // Up-Right
		FIntPoint( 1, -1),  // Down-Left
		FIntPoint( 1,  1)   // Down-Right
	};

	for (const FIntPoint& Dir : Cardinals)
	{
		const FIntPoint Neighbor(Cell.X + Dir.X, Cell.Y + Dir.Y);
		if (IsValidCell(Neighbor))
		{
			Result.Add(Neighbor);
		}
	}

	if (bIncludeDiagonals)
	{
		for (const FIntPoint& Dir : Diagonals)
		{
			const FIntPoint Neighbor(Cell.X + Dir.X, Cell.Y + Dir.Y);
			if (IsValidCell(Neighbor))
			{
				Result.Add(Neighbor);
			}
		}
	}

	return Result;
}

TArray<FIntPoint> UUWGridComponent::GetCellsInRange(FIntPoint Center, int32 Range) const
{
	TArray<FIntPoint> Result;

	if (Range < 0)
	{
		return Result;
	}

	const int32 MinRow = FMath::Max(Center.X - Range, 0);
	const int32 MaxRow = FMath::Min(Center.X + Range, Rows - 1);
	const int32 MinCol = FMath::Max(Center.Y - Range, 0);
	const int32 MaxCol = FMath::Min(Center.Y + Range, Columns - 1);

	for (int32 R = MinRow; R <= MaxRow; ++R)
	{
		for (int32 C = MinCol; C <= MaxCol; ++C)
		{
			const int32 Distance = FMath::Abs(R - Center.X) + FMath::Abs(C - Center.Y);
			if (Distance <= Range)
			{
				Result.Add(FIntPoint(R, C));
			}
		}
	}

	return Result;
}

TArray<FIntPoint> UUWGridComponent::GetAllOccupiedCells() const
{
	TArray<FIntPoint> Result;

	for (const FUWGridCell& Cell : Cells)
	{
		if (Cell.OccupyingActor.IsValid())
		{
			Result.Add(FIntPoint(Cell.Row, Cell.Column));
		}
	}

	return Result;
}

TArray<FIntPoint> UUWGridComponent::GetCellsOfType(FName Type) const
{
	TArray<FIntPoint> Result;

	for (const FUWGridCell& Cell : Cells)
	{
		if (Cell.CellType == Type)
		{
			Result.Add(FIntPoint(Cell.Row, Cell.Column));
		}
	}

	return Result;
}

// ========== A* Pathfinding ==========

TArray<FIntPoint> UUWGridComponent::FindPath(FIntPoint Start, FIntPoint End, bool bAvoidOccupied, bool bAllowDiagonals) const
{
	TArray<FIntPoint> Path;

	// Validate input
	if (!IsValidCell(Start) || !IsValidCell(End))
	{
		return Path;
	}

	if (Start == End)
	{
		Path.Add(Start);
		return Path;
	}

	// Check if destination is reachable
	const int32 EndIdx = CellIndex(End);
	if (Cells[EndIdx].bBlocked)
	{
		return Path;
	}

	const int32 TotalCells = Rows * Columns;

	// Node map — flat array indexed by CellIndex
	TArray<UWGridPathfinding::FPathNode> Nodes;
	Nodes.SetNum(TotalCells);

	for (int32 R = 0; R < Rows; ++R)
	{
		for (int32 C = 0; C < Columns; ++C)
		{
			const int32 Idx = R * Columns + C;
			Nodes[Idx].Cell = FIntPoint(R, C);
		}
	}

	// Initialize start node
	const int32 StartIdx = CellIndex(Start);
	Nodes[StartIdx].GCost = 0;
	Nodes[StartIdx].HCost = bAllowDiagonals
		? UWGridPathfinding::ChebyshevDistance(Start, End)
		: UWGridPathfinding::ManhattanDistance(Start, End);
	Nodes[StartIdx].bOpen = true;

	// Open set — use a simple priority approach with a TArray.
	// For grids up to 256x256 (65536 cells), this is fast enough.
	TArray<int32> OpenSet;
	OpenSet.Add(StartIdx);

	bool bPathFound = false;

	while (OpenSet.Num() > 0)
	{
		// Find node in open set with lowest FCost
		int32 BestOpenIdx = 0;
		int32 BestFCost = Nodes[OpenSet[0]].FCost();

		for (int32 i = 1; i < OpenSet.Num(); ++i)
		{
			const int32 F = Nodes[OpenSet[i]].FCost();
			if (F < BestFCost || (F == BestFCost && Nodes[OpenSet[i]].HCost < Nodes[OpenSet[BestOpenIdx]].HCost))
			{
				BestFCost = F;
				BestOpenIdx = i;
			}
		}

		const int32 CurrentIdx = OpenSet[BestOpenIdx];
		OpenSet.RemoveAtSwap(BestOpenIdx);

		UWGridPathfinding::FPathNode& CurrentNode = Nodes[CurrentIdx];
		CurrentNode.bOpen = false;
		CurrentNode.bClosed = true;

		// Check if we reached the destination
		if (CurrentNode.Cell == End)
		{
			bPathFound = true;
			break;
		}

		// Expand neighbors
		TArray<FIntPoint> Neighbors = GetAdjacentCells(CurrentNode.Cell, bAllowDiagonals);

		for (const FIntPoint& NeighborCell : Neighbors)
		{
			const int32 NeighborIdx = CellIndex(NeighborCell);
			if (NeighborIdx < 0)
			{
				continue;
			}

			UWGridPathfinding::FPathNode& NeighborNode = Nodes[NeighborIdx];

			// Skip closed nodes
			if (NeighborNode.bClosed)
			{
				continue;
			}

			// Skip blocked cells
			if (Cells[NeighborIdx].bBlocked)
			{
				NeighborNode.bClosed = true;
				continue;
			}

			// Skip occupied cells (except the destination, which may be the target we want to reach)
			if (bAvoidOccupied && NeighborCell != End && Cells[NeighborIdx].OccupyingActor.IsValid())
			{
				NeighborNode.bClosed = true;
				continue;
			}

			// Calculate movement cost (1 for cardinal, 1 for diagonal — uniform grid)
			const int32 MoveCost = 1;
			const int32 NewGCost = CurrentNode.GCost + MoveCost;

			if (NewGCost < NeighborNode.GCost)
			{
				NeighborNode.GCost = NewGCost;
				NeighborNode.HCost = bAllowDiagonals
					? UWGridPathfinding::ChebyshevDistance(NeighborCell, End)
					: UWGridPathfinding::ManhattanDistance(NeighborCell, End);
				NeighborNode.Parent = CurrentNode.Cell;

				if (!NeighborNode.bOpen)
				{
					NeighborNode.bOpen = true;
					OpenSet.Add(NeighborIdx);
				}
			}
		}
	}

	if (!bPathFound)
	{
		return Path; // Empty — no path exists
	}

	// Reconstruct path by walking parents from End to Start
	FIntPoint Current = End;
	constexpr int32 MaxPathLength = 65536; // Safety limit (max grid size)
	int32 Safety = 0;

	while (Current != Start && Safety < MaxPathLength)
	{
		Path.Add(Current);

		const int32 Idx = CellIndex(Current);
		if (Idx < 0)
		{
			// Should never happen — defensive guard
			Path.Empty();
			return Path;
		}

		Current = Nodes[Idx].Parent;
		if (Current == FIntPoint(-1, -1))
		{
			// Broken chain — should not happen if bPathFound is true
			Path.Empty();
			return Path;
		}

		++Safety;
	}

	Path.Add(Start);

	// Reverse so path goes Start -> End
	Algo::Reverse(Path);

	return Path;
}

// ========== Private Helpers ==========

bool UUWGridComponent::IsValidCell(FIntPoint Cell) const
{
	return Cell.X >= 0 && Cell.X < Rows && Cell.Y >= 0 && Cell.Y < Columns;
}

int32 UUWGridComponent::CellIndex(FIntPoint Cell) const
{
	return CellIndex(Cell.X, Cell.Y);
}

int32 UUWGridComponent::CellIndex(int32 Row, int32 Col) const
{
	if (Row < 0 || Row >= Rows || Col < 0 || Col >= Columns)
	{
		return -1;
	}
	return Row * Columns + Col;
}

void UUWGridComponent::DrawDebugVisualization() const
{
	const UWorld* World = GetWorld();
	const AActor* Owner = GetOwner();
	if (!World || !Owner)
	{
		return;
	}

	const FTransform& OwnerTransform = Owner->GetActorTransform();
	const float DebugZ = 5.f; // Slight offset above surface to avoid z-fighting

	for (int32 R = 0; R <= Rows; ++R)
	{
		// Horizontal lines (along columns)
		const FVector LineStart = OwnerTransform.TransformPosition(FVector(R * CellSize, 0.f, DebugZ));
		const FVector LineEnd = OwnerTransform.TransformPosition(FVector(R * CellSize, Columns * CellSize, DebugZ));
		DrawDebugLine(World, LineStart, LineEnd, FColor::Cyan, false, -1.f, 0, 1.f);
	}

	for (int32 C = 0; C <= Columns; ++C)
	{
		// Vertical lines (along rows)
		const FVector LineStart = OwnerTransform.TransformPosition(FVector(0.f, C * CellSize, DebugZ));
		const FVector LineEnd = OwnerTransform.TransformPosition(FVector(Rows * CellSize, C * CellSize, DebugZ));
		DrawDebugLine(World, LineStart, LineEnd, FColor::Cyan, false, -1.f, 0, 1.f);
	}

	// Draw cell states
	for (const FUWGridCell& Cell : Cells)
	{
		const FVector Center = CellToWorld(FIntPoint(Cell.Row, Cell.Column));

		if (Cell.bBlocked)
		{
			// Red X for blocked cells
			const float HalfSize = CellSize * 0.3f;
			const FVector Offset1 = OwnerTransform.TransformVector(FVector(HalfSize, HalfSize, 0.f));
			const FVector Offset2 = OwnerTransform.TransformVector(FVector(HalfSize, -HalfSize, 0.f));
			const FVector CenterZ(Center.X, Center.Y, Center.Z + DebugZ);
			DrawDebugLine(World, CenterZ - Offset1, CenterZ + Offset1, FColor::Red, false, -1.f, 0, 2.f);
			DrawDebugLine(World, CenterZ - Offset2, CenterZ + Offset2, FColor::Red, false, -1.f, 0, 2.f);
		}
		else if (Cell.OccupyingActor.IsValid())
		{
			// Green dot for occupied cells
			DrawDebugPoint(World, FVector(Center.X, Center.Y, Center.Z + DebugZ), 8.f, FColor::Green, false, -1.f);
		}
	}
}
