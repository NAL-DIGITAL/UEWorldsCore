// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWCheckpoint.generated.h"

class UBoxComponent;
class UArrowComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWCheckpointReachedDelegate, AUWCheckpoint*, Checkpoint, AActor*, Actor, int32, CheckpointIndex);

/**
 * UWCheckpoint - Checkpoint actor for race and sequential game modes.
 * Has a box collision volume for detection, an arrow mesh showing direction,
 * and notifies the game mode when a player reaches it.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWCheckpoint : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWCheckpoint();

	// ========== Components ==========

	/** Box collision for overlap detection */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> CollisionBox;

	/** Arrow component showing checkpoint direction */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UArrowComponent> DirectionArrow;

	// ========== Configuration ==========

	/** Index of this checkpoint in the race sequence (0-based) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Checkpoint", meta = (ClampMin = "0"))
	int32 CheckpointIndex = 0;

	/** If true, this checkpoint is the start/finish line */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Checkpoint")
	bool bIsStartFinishLine = false;

	/** Extent of the collision box */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Checkpoint")
	FVector BoxExtent = FVector(200.0f, 500.0f, 200.0f);

	// ========== State ==========

	/** Get the checkpoint index */
	UFUNCTION(BlueprintPure, Category = "UW|Checkpoint")
	int32 GetCheckpointIndex() const { return CheckpointIndex; }

	/** Is this the start/finish line? */
	UFUNCTION(BlueprintPure, Category = "UW|Checkpoint")
	bool IsStartFinishLine() const { return bIsStartFinishLine; }

	/** Get the respawn transform (location + rotation of the checkpoint) */
	UFUNCTION(BlueprintPure, Category = "UW|Checkpoint")
	FTransform GetRespawnTransform() const;

	// ========== Events ==========

	/** Called when an actor reaches this checkpoint */
	UPROPERTY(BlueprintAssignable, Category = "UW|Checkpoint|Events")
	FUWCheckpointReachedDelegate OnCheckpointReached;

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Blueprint event for checkpoint reached */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|Checkpoint|Events", meta = (DisplayName = "On Checkpoint Reached"))
	void K2_OnCheckpointReached(AActor* Actor);

private:
	UFUNCTION()
	void OnBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
