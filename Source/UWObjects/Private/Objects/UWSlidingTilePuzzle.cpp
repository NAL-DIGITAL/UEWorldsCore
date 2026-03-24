// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWSlidingTilePuzzle.h"
#include "Components/BoxComponent.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWSlidingTilePuzzle::AUWSlidingTilePuzzle()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	PuzzleRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PuzzleRoot"));
	RootComponent = PuzzleRoot;

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(PuzzleRoot);
	InteractionBox->SetBoxExtent(FVector(150.0f, 150.0f, 100.0f));
	InteractionBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	InteractionBox->SetGenerateOverlapEvents(true);
}

void AUWSlidingTilePuzzle::BeginPlay()
{
	Super::BeginPlay();

	InitializeLayouts();

	if (HasAuthority() && !bIsSolved)
	{
		// If TileSet was provided, use it; otherwise start solved and require shuffle
		if (TileSet.Num() == GridWidth * GridHeight)
		{
			CurrentLayout = TileSet;
			// Find empty slot
			EmptySlot = CurrentLayout.IndexOfByKey(0);
			if (EmptySlot == INDEX_NONE)
			{
				EmptySlot = CurrentLayout.Num() - 1;
				CurrentLayout[EmptySlot] = 0;
			}
		}
	}
}

void AUWSlidingTilePuzzle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWSlidingTilePuzzle, CurrentLayout);
	DOREPLIFETIME(AUWSlidingTilePuzzle, EmptySlot);
	DOREPLIFETIME(AUWSlidingTilePuzzle, MoveCount);
	DOREPLIFETIME(AUWSlidingTilePuzzle, bIsSolved);
}

void AUWSlidingTilePuzzle::OnRep_CurrentLayout()
{
	// Clients can update their visual representation
}

void AUWSlidingTilePuzzle::InitializeLayouts()
{
	const int32 TotalTiles = GridWidth * GridHeight;

	// Initialize solution order if not set
	if (SolutionOrder.Num() != TotalTiles)
	{
		SolutionOrder.SetNum(TotalTiles);
		for (int32 i = 0; i < TotalTiles - 1; ++i)
		{
			SolutionOrder[i] = i + 1;
		}
		SolutionOrder[TotalTiles - 1] = 0; // Empty slot at end
	}

	// Initialize current layout if not set
	if (CurrentLayout.Num() != TotalTiles)
	{
		CurrentLayout = SolutionOrder;
		EmptySlot = CurrentLayout.IndexOfByKey(0);
		if (EmptySlot == INDEX_NONE)
		{
			EmptySlot = TotalTiles - 1;
		}
	}
}

bool AUWSlidingTilePuzzle::TryMoveTile(int32 TileIndex)
{
	if (bIsSolved)
	{
		return false;
	}

	if (!HasAuthority())
	{
		return false;
	}

	if (!CurrentLayout.IsValidIndex(TileIndex))
	{
		return false;
	}

	if (TileIndex == EmptySlot)
	{
		return false;
	}

	if (!IsAdjacentToEmpty(TileIndex))
	{
		return false;
	}

	// Swap tile with empty slot
	const int32 TileValue = CurrentLayout[TileIndex];
	CurrentLayout[EmptySlot] = TileValue;
	CurrentLayout[TileIndex] = 0;
	EmptySlot = TileIndex;
	MoveCount++;

	// Fire events
	OnTileMoved.Broadcast(this, TileValue, EmptySlot);
	K2_OnTileMoved(TileValue, EmptySlot);

	UE_LOG(LogUWObjects, Verbose, TEXT("SlidingTilePuzzle %s: Moved tile %d to slot %d (move #%d)"),
		*GetName(), TileValue, EmptySlot, MoveCount);

	// Check solution
	if (CheckSolution())
	{
		bIsSolved = true;

		OnPuzzleSolved.Broadcast(this, MoveCount);
		K2_OnPuzzleSolved(MoveCount);

		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("Solved"));
		Payload.bBoolValue = true;
		Payload.Value = static_cast<float>(MoveCount);
		Payload.RelatedActor = this;
		SendSignal(FName(TEXT("Solved")), Payload);

		UE_LOG(LogUWObjects, Log, TEXT("SlidingTilePuzzle %s: SOLVED in %d moves!"), *GetName(), MoveCount);
	}

	return true;
}

void AUWSlidingTilePuzzle::Shuffle(int32 NumMoves)
{
	if (!HasAuthority())
	{
		return;
	}

	InitializeLayouts();
	bIsSolved = false;
	MoveCount = 0;

	// Perform random valid moves to ensure solvability
	int32 PrevEmpty = -1;
	for (int32 i = 0; i < NumMoves; ++i)
	{
		// Get all valid tiles adjacent to empty
		TArray<int32> ValidMoves;
		const int32 EmptyRow = GetRow(EmptySlot);
		const int32 EmptyCol = GetCol(EmptySlot);

		// Up
		if (EmptyRow > 0)
		{
			const int32 Idx = (EmptyRow - 1) * GridWidth + EmptyCol;
			if (Idx != PrevEmpty)
			{
				ValidMoves.Add(Idx);
			}
		}
		// Down
		if (EmptyRow < GridHeight - 1)
		{
			const int32 Idx = (EmptyRow + 1) * GridWidth + EmptyCol;
			if (Idx != PrevEmpty)
			{
				ValidMoves.Add(Idx);
			}
		}
		// Left
		if (EmptyCol > 0)
		{
			const int32 Idx = EmptyRow * GridWidth + (EmptyCol - 1);
			if (Idx != PrevEmpty)
			{
				ValidMoves.Add(Idx);
			}
		}
		// Right
		if (EmptyCol < GridWidth - 1)
		{
			const int32 Idx = EmptyRow * GridWidth + (EmptyCol + 1);
			if (Idx != PrevEmpty)
			{
				ValidMoves.Add(Idx);
			}
		}

		if (ValidMoves.Num() > 0)
		{
			PrevEmpty = EmptySlot;
			const int32 ChosenIdx = ValidMoves[FMath::RandRange(0, ValidMoves.Num() - 1)];
			// Swap directly (don't use TryMoveTile to avoid event spam)
			CurrentLayout[EmptySlot] = CurrentLayout[ChosenIdx];
			CurrentLayout[ChosenIdx] = 0;
			EmptySlot = ChosenIdx;
		}
	}

	K2_OnPuzzleShuffled();

	UE_LOG(LogUWObjects, Verbose, TEXT("SlidingTilePuzzle %s: Shuffled with %d moves"), *GetName(), NumMoves);
}

bool AUWSlidingTilePuzzle::IsSolvable() const
{
	if (CurrentLayout.Num() != GridWidth * GridHeight)
	{
		return false;
	}

	const int32 Inversions = CountInversions();
	const int32 EmptyRow = GetRow(EmptySlot);

	if (GridWidth % 2 != 0)
	{
		// Odd-width grid: solvable if inversions even
		return (Inversions % 2) == 0;
	}
	else
	{
		// Even-width grid: solvable if (inversions + empty row from bottom) is odd
		const int32 EmptyRowFromBottom = GridHeight - 1 - EmptyRow;
		return ((Inversions + EmptyRowFromBottom) % 2) != 0;
	}
}

int32 AUWSlidingTilePuzzle::CountInversions() const
{
	int32 Inversions = 0;
	const int32 Total = CurrentLayout.Num();

	for (int32 i = 0; i < Total; ++i)
	{
		if (CurrentLayout[i] == 0)
		{
			continue;
		}

		for (int32 j = i + 1; j < Total; ++j)
		{
			if (CurrentLayout[j] == 0)
			{
				continue;
			}

			// Find the target positions in the solution
			int32 PosI = SolutionOrder.IndexOfByKey(CurrentLayout[i]);
			int32 PosJ = SolutionOrder.IndexOfByKey(CurrentLayout[j]);

			if (PosI > PosJ)
			{
				Inversions++;
			}
		}
	}

	return Inversions;
}

bool AUWSlidingTilePuzzle::IsAdjacentToEmpty(int32 TileIndex) const
{
	const int32 TileRow = GetRow(TileIndex);
	const int32 TileCol = GetCol(TileIndex);
	const int32 EmptyRow = GetRow(EmptySlot);
	const int32 EmptyCol = GetCol(EmptySlot);

	const int32 RowDiff = FMath::Abs(TileRow - EmptyRow);
	const int32 ColDiff = FMath::Abs(TileCol - EmptyCol);

	// Must be exactly one step away in either row or column (not diagonal)
	return (RowDiff + ColDiff) == 1;
}

bool AUWSlidingTilePuzzle::CheckSolution() const
{
	if (CurrentLayout.Num() != SolutionOrder.Num())
	{
		return false;
	}

	for (int32 i = 0; i < CurrentLayout.Num(); ++i)
	{
		if (CurrentLayout[i] != SolutionOrder[i])
		{
			return false;
		}
	}

	return true;
}

int32 AUWSlidingTilePuzzle::GetRow(int32 Index) const
{
	return Index / GridWidth;
}

int32 AUWSlidingTilePuzzle::GetCol(int32 Index) const
{
	return Index % GridWidth;
}

bool AUWSlidingTilePuzzle::CanInteract_Implementation(AActor* InInstigator) const
{
	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	if (bIsSolved)
	{
		return false;
	}

	return true;
}

bool AUWSlidingTilePuzzle::Interact_Implementation(AActor* InInstigator)
{
	if (!CanInteract_Implementation(InInstigator))
	{
		return false;
	}

	// Find the closest tile adjacent to the empty slot and move it
	// In a 3D world, we pick the first valid adjacent tile
	const int32 EmptyRow = GetRow(EmptySlot);
	const int32 EmptyCol = GetCol(EmptySlot);

	// Try to find a tile to move based on direction from last interactor
	TArray<int32> AdjacentTiles;

	// Up
	if (EmptyRow > 0)
	{
		AdjacentTiles.Add((EmptyRow - 1) * GridWidth + EmptyCol);
	}
	// Down
	if (EmptyRow < GridHeight - 1)
	{
		AdjacentTiles.Add((EmptyRow + 1) * GridWidth + EmptyCol);
	}
	// Left
	if (EmptyCol > 0)
	{
		AdjacentTiles.Add(EmptyRow * GridWidth + (EmptyCol - 1));
	}
	// Right
	if (EmptyCol < GridWidth - 1)
	{
		AdjacentTiles.Add(EmptyRow * GridWidth + (EmptyCol + 1));
	}

	// Cycle through adjacent tiles on repeated interactions
	if (AdjacentTiles.Num() > 0)
	{
		// Use a simple cycling approach: pick the next adjacent tile each interaction
		static int32 CycleIndex = 0;
		const int32 TileToMove = AdjacentTiles[CycleIndex % AdjacentTiles.Num()];
		CycleIndex++;
		return TryMoveTile(TileToMove);
	}

	return false;
}

FText AUWSlidingTilePuzzle::GetInteractionText_Implementation() const
{
	if (bIsSolved)
	{
		return FText::FromString(TEXT("(Solved)"));
	}
	return InteractionPrompt;
}

void AUWSlidingTilePuzzle::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("MoveTile")))
	{
		TryMoveTile(static_cast<int32>(Payload.Value));
	}
	else if (SignalName == FName(TEXT("Shuffle")))
	{
		Shuffle(static_cast<int32>(Payload.Value) > 0 ? static_cast<int32>(Payload.Value) : 100);
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		Reset();
	}
}

void AUWSlidingTilePuzzle::Reset()
{
	Super::Reset();

	bIsSolved = false;
	MoveCount = 0;

	InitializeLayouts();
	CurrentLayout = SolutionOrder;
	EmptySlot = CurrentLayout.IndexOfByKey(0);
	if (EmptySlot == INDEX_NONE)
	{
		EmptySlot = CurrentLayout.Num() - 1;
	}
}
