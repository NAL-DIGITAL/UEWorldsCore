// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWInteractable.h"
#include "UWSlidingTilePuzzle.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSlidingTileSolvedDelegate, AUWSlidingTilePuzzle*, Puzzle, int32, MoveCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWSlidingTileMovedDelegate, AUWSlidingTilePuzzle*, Puzzle, int32, TileValue, int32, NewSlot);

/**
 * UWSlidingTilePuzzle - Grid-based sliding tile puzzle (15-puzzle).
 * One slot is empty. Adjacent tiles can be slid into the empty slot.
 * Solved when tiles match the SolutionOrder.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWSlidingTilePuzzle : public AUWPrimitive, public IUWInteractable
{
	GENERATED_BODY()

public:
	AUWSlidingTilePuzzle();

	// ========== Components ==========

	/** Root scene component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> PuzzleRoot;

	/** Interaction volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> InteractionBox;

	// ========== Settings ==========

	/** Grid width */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SlidingTilePuzzle|Settings", meta = (ClampMin = "2", ClampMax = "8"))
	int32 GridWidth = 4;

	/** Grid height */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SlidingTilePuzzle|Settings", meta = (ClampMin = "2", ClampMax = "8"))
	int32 GridHeight = 4;

	/** Initial tile arrangement (0 = empty slot). If empty, auto-generated as solved state. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SlidingTilePuzzle|Settings")
	TArray<int32> TileSet;

	/** Target arrangement. If empty, defaults to 1,2,3,...,N-1,0 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SlidingTilePuzzle|Settings")
	TArray<int32> SolutionOrder;

	/** Interaction prompt */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SlidingTilePuzzle|Settings")
	FText InteractionPrompt = FText::FromString(TEXT("Slide Tile"));

	// ========== State ==========

	/** Current tile layout (replicated) */
	UPROPERTY(BlueprintReadOnly, Category = "UW SlidingTilePuzzle|State", ReplicatedUsing = OnRep_CurrentLayout)
	TArray<int32> CurrentLayout;

	/** Index of the empty slot */
	UPROPERTY(BlueprintReadOnly, Category = "UW SlidingTilePuzzle|State", Replicated)
	int32 EmptySlot = 0;

	/** Number of moves made */
	UPROPERTY(BlueprintReadOnly, Category = "UW SlidingTilePuzzle|State", Replicated)
	int32 MoveCount = 0;

	/** Whether the puzzle has been solved */
	UPROPERTY(BlueprintReadOnly, Category = "UW SlidingTilePuzzle|State", Replicated)
	bool bIsSolved = false;

	/** Is the puzzle solved? */
	UFUNCTION(BlueprintPure, Category = "UW SlidingTilePuzzle|State")
	bool IsSolved() const { return bIsSolved; }

	/** Get number of moves */
	UFUNCTION(BlueprintPure, Category = "UW SlidingTilePuzzle|State")
	int32 GetMoveCount() const { return MoveCount; }

	// ========== Events ==========

	/** Called when puzzle is solved */
	UPROPERTY(BlueprintAssignable, Category = "UW SlidingTilePuzzle|Events")
	FUWSlidingTileSolvedDelegate OnPuzzleSolved;

	/** Called when a tile is moved */
	UPROPERTY(BlueprintAssignable, Category = "UW SlidingTilePuzzle|Events")
	FUWSlidingTileMovedDelegate OnTileMoved;

	// ========== Control ==========

	/** Try to move a tile at the given grid index */
	UFUNCTION(BlueprintCallable, Category = "UW SlidingTilePuzzle|Control")
	bool TryMoveTile(int32 TileIndex);

	/** Shuffle the puzzle to a random solvable state */
	UFUNCTION(BlueprintCallable, Category = "UW SlidingTilePuzzle|Control")
	void Shuffle(int32 NumMoves = 100);

	/** Check if current layout is solvable (parity validation) */
	UFUNCTION(BlueprintPure, Category = "UW SlidingTilePuzzle|Control")
	bool IsSolvable() const;

	// ========== IUWInteractable ==========
	virtual bool CanInteract_Implementation(AActor* InInstigator) const override;
	virtual bool Interact_Implementation(AActor* InInstigator) override;
	virtual FText GetInteractionText_Implementation() const override;
	virtual int32 GetInteractionPriority_Implementation() const override { return 10; }

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW SlidingTilePuzzle|Events", meta = (DisplayName = "On Tile Moved"))
	void K2_OnTileMoved(int32 TileValue, int32 NewSlot);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW SlidingTilePuzzle|Events", meta = (DisplayName = "On Puzzle Solved"))
	void K2_OnPuzzleSolved(int32 TotalMoves);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW SlidingTilePuzzle|Events", meta = (DisplayName = "On Puzzle Shuffled"))
	void K2_OnPuzzleShuffled();

	UFUNCTION()
	void OnRep_CurrentLayout();

private:
	/** Check if tile at given index is adjacent to empty slot */
	bool IsAdjacentToEmpty(int32 TileIndex) const;

	/** Check if current layout matches solution */
	bool CheckSolution() const;

	/** Initialize default layouts */
	void InitializeLayouts();

	/** Count inversions for solvability check */
	int32 CountInversions() const;

	/** Get row of a slot index (0-based from bottom) */
	int32 GetRow(int32 Index) const;

	/** Get column of a slot index */
	int32 GetCol(int32 Index) const;

	/** Last interacting actor (for tile selection heuristic) */
	TWeakObjectPtr<AActor> LastInteractor;
};
