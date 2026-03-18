// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWMovableBlock.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWMovableBlockPushedDelegate, AUWMovableBlock*, Block, AActor*, Pusher, FVector, Direction);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWMovableBlockSnappedDelegate, AUWMovableBlock*, Block);

/**
 * UWMovableBlock - Pushable/pullable physics block for Sokoban-style puzzles.
 * Grid-based movement with line trace collision checks and smooth interpolation.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWMovableBlock : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWMovableBlock();

	// ========== Components ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	/** Visual mesh for the block */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> BlockMesh;

	/** Snap detection collision */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> SnapCollision;

	// ========== Settings ==========

	/** If true, block snaps to grid positions */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MovableBlock|Settings")
	bool bSnapToGrid = true;

	/** Size of the grid in units */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MovableBlock|Settings", meta = (ClampMin = "10.0"))
	float GridSize = 100.0f;

	/** Speed at which the block slides to its target position */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MovableBlock|Settings", meta = (ClampMin = "10.0"))
	float PushSpeed = 200.0f;

	/** If true, block can be pulled as well as pushed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MovableBlock|Settings")
	bool bCanBePulled = false;

	/** Maximum distance the block can be pushed from its start (0 = unlimited) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MovableBlock|Settings", meta = (ClampMin = "0.0"))
	float MaxPushDistance = 0.0f;

	/** Whether the block is currently being moved */
	UPROPERTY(BlueprintReadOnly, Category = "UW MovableBlock|State", ReplicatedUsing = OnRep_IsBeingMoved)
	bool bIsBeingMoved = false;

	// ========== Functions ==========

	/** Try to push the block in a direction. Returns true if push succeeds. */
	UFUNCTION(BlueprintCallable, Category = "UW MovableBlock|Control")
	bool TryPush(AActor* Pusher, FVector Direction);

	/** Try to pull the block toward the puller. Returns true if pull succeeds. */
	UFUNCTION(BlueprintCallable, Category = "UW MovableBlock|Control")
	bool TryPull(AActor* Puller);

	/** Snap the block to the nearest grid position */
	UFUNCTION(BlueprintCallable, Category = "UW MovableBlock|Control")
	void SnapToGrid();

	/** Get the block's current position in grid coordinates */
	UFUNCTION(BlueprintPure, Category = "UW MovableBlock|State")
	FIntVector GetGridPosition() const;

	/** Is the block currently sliding to a target? */
	UFUNCTION(BlueprintPure, Category = "UW MovableBlock|State")
	bool IsMoving() const { return bIsBeingMoved; }

	// ========== Events ==========

	/** Called when the block is pushed */
	UPROPERTY(BlueprintAssignable, Category = "UW MovableBlock|Events")
	FUWMovableBlockPushedDelegate OnBlockPushed;

	/** Called when the block snaps to a grid position */
	UPROPERTY(BlueprintAssignable, Category = "UW MovableBlock|Events")
	FUWMovableBlockSnappedDelegate OnBlockSnapped;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW MovableBlock|Events", meta = (DisplayName = "On Block Pushed"))
	void K2_OnBlockPushed(AActor* Pusher, FVector Direction);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW MovableBlock|Events", meta = (DisplayName = "On Block Snapped"))
	void K2_OnBlockSnapped();

	UFUNCTION()
	void OnRep_IsBeingMoved();

private:
	/** Original location for reset and max distance check */
	FVector OriginalLocation = FVector::ZeroVector;

	/** Target position the block is sliding toward */
	FVector TargetPosition = FVector::ZeroVector;

	/** Whether we have a pending target to slide to */
	bool bHasTarget = false;

	/** Normalize a push direction to one of 4 cardinal directions (XY plane) */
	FVector NormalizeToCardinal(const FVector& Direction) const;

	/** Check if the block can move in a direction via line trace */
	bool CanMoveInDirection(const FVector& Direction) const;

	/** Check if block would exceed max push distance at given position */
	bool WouldExceedMaxDistance(const FVector& NewPosition) const;

	/** Update smooth interpolation toward target */
	void UpdateMovement(float DeltaTime);
};
