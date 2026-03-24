// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWInteractable.h"
#include "UWRotatingRingPuzzle.generated.h"

class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWRingSolvedDelegate, AUWRotatingRingPuzzle*, Puzzle, int32, RingIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWPuzzleResetDelegate, AUWRotatingRingPuzzle*, Puzzle);

/**
 * UWRotatingRingPuzzle - Concentric rings that must be aligned to solve.
 * Players interact to rotate the currently selected ring by AngleStep degrees.
 * When all rings match their SolutionAngles within tolerance, the puzzle is solved.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWRotatingRingPuzzle : public AUWPrimitive, public IUWInteractable
{
	GENERATED_BODY()

public:
	AUWRotatingRingPuzzle();

	// ========== Components ==========

	/** Root scene component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> PuzzleRoot;

	// ========== Settings ==========

	/** Number of concentric rings */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW RotatingRingPuzzle|Settings", meta = (ClampMin = "1", ClampMax = "10"))
	int32 NumRings = 3;

	/** Target angles for each ring (degrees). Array size should match NumRings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW RotatingRingPuzzle|Settings")
	TArray<float> SolutionAngles;

	/** Degrees rotated per interaction */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW RotatingRingPuzzle|Settings", meta = (ClampMin = "1.0"))
	float AngleStep = 45.0f;

	/** Tolerance in degrees for matching solution */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW RotatingRingPuzzle|Settings", meta = (ClampMin = "0.1"))
	float AngleTolerance = 5.0f;

	/** If true, resets all rings on incorrect submission */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW RotatingRingPuzzle|Settings")
	bool bResetOnFail = false;

	/** Mesh to use for each ring (optional, set in Blueprint for variety) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW RotatingRingPuzzle|Settings")
	TObjectPtr<UStaticMesh> RingMesh;

	/** Interaction prompt text */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW RotatingRingPuzzle|Settings")
	FText InteractionPrompt = FText::FromString(TEXT("Rotate Ring"));

	// ========== State ==========

	/** Current angle of each ring (degrees) */
	UPROPERTY(BlueprintReadOnly, Category = "UW RotatingRingPuzzle|State", ReplicatedUsing = OnRep_CurrentAngles)
	TArray<float> CurrentAngles;

	/** Index of the currently selected ring */
	UPROPERTY(BlueprintReadOnly, Category = "UW RotatingRingPuzzle|State", ReplicatedUsing = OnRep_SelectedRing)
	int32 SelectedRing = 0;

	/** Whether the puzzle has been solved */
	UPROPERTY(BlueprintReadOnly, Category = "UW RotatingRingPuzzle|State", Replicated)
	bool bIsSolved = false;

	/** Is the puzzle solved? */
	UFUNCTION(BlueprintPure, Category = "UW RotatingRingPuzzle|State")
	bool IsSolved() const { return bIsSolved; }

	/** Get the currently selected ring index */
	UFUNCTION(BlueprintPure, Category = "UW RotatingRingPuzzle|State")
	int32 GetSelectedRing() const { return SelectedRing; }

	// ========== Events ==========

	/** Called when the puzzle is solved */
	UPROPERTY(BlueprintAssignable, Category = "UW RotatingRingPuzzle|Events")
	FUWRingSolvedDelegate OnRingSolved;

	/** Called when the puzzle is reset */
	UPROPERTY(BlueprintAssignable, Category = "UW RotatingRingPuzzle|Events")
	FUWPuzzleResetDelegate OnPuzzleReset;

	// ========== Control ==========

	/** Rotate the selected ring by AngleStep */
	UFUNCTION(BlueprintCallable, Category = "UW RotatingRingPuzzle|Control")
	void RotateSelectedRing();

	/** Select the next ring */
	UFUNCTION(BlueprintCallable, Category = "UW RotatingRingPuzzle|Control")
	void SelectNextRing();

	/** Select a specific ring */
	UFUNCTION(BlueprintCallable, Category = "UW RotatingRingPuzzle|Control")
	void SelectRing(int32 RingIndex);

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

	UFUNCTION(BlueprintImplementableEvent, Category = "UW RotatingRingPuzzle|Events", meta = (DisplayName = "On Ring Rotated"))
	void K2_OnRingRotated(int32 RingIndex, float NewAngle);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW RotatingRingPuzzle|Events", meta = (DisplayName = "On Puzzle Solved"))
	void K2_OnPuzzleSolved();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW RotatingRingPuzzle|Events", meta = (DisplayName = "On Puzzle Reset"))
	void K2_OnPuzzleReset();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW RotatingRingPuzzle|Events", meta = (DisplayName = "On Puzzle Failed"))
	void K2_OnPuzzleFailed();

	UFUNCTION()
	void OnRep_CurrentAngles();

	UFUNCTION()
	void OnRep_SelectedRing();

private:
	/** Spawned ring mesh components */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> RingMeshComponents;

	/** Check if all rings match the solution */
	bool CheckSolution() const;

	/** Update visual rotation of ring meshes */
	void UpdateRingVisuals();

	/** Initialize solution angles array if needed */
	void EnsureSolutionAngles();
};
