// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWLaserGridTrap.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

UENUM(BlueprintType)
enum class EUWLaserMovementPattern : uint8
{
	/** Beams are static */
	None,
	/** Beams move up and down */
	Vertical,
	/** Beams move left and right */
	Horizontal,
	/** Beams sweep in a wave pattern */
	Wave,
	/** Random movement */
	Random
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWLaserGridDelegate, AUWLaserGridTrap*, LaserGrid, AActor*, Actor);

/**
 * AUWLaserGridTrap - A grid of laser beams that detects and optionally damages actors.
 * Can be configured with static or moving beams in various patterns.
 * When a beam is broken, sends signals for alert/damage.
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWLaserGridTrap : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWLaserGridTrap();

	// ========== Components ==========

	/** Frame mesh (visual emitter housing) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> FrameMesh;

	/** Detection volume for the entire grid area */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> GridVolume;

	// ========== Settings ==========

	/** Width of the laser grid */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW LaserGrid|Settings", meta = (ClampMin = "50.0"))
	float GridWidth = 300.0f;

	/** Height of the laser grid */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW LaserGrid|Settings", meta = (ClampMin = "50.0"))
	float GridHeight = 250.0f;

	/** Number of beams in the grid */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW LaserGrid|Settings", meta = (ClampMin = "1", ClampMax = "20"))
	int32 BeamCount = 5;

	/** Spacing between beams (auto-calculated if 0) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW LaserGrid|Settings", meta = (ClampMin = "0.0"))
	float BeamSpacing = 0.0f;

	/** Whether beams move */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW LaserGrid|Settings")
	bool bMovingBeams = false;

	/** Movement pattern for moving beams */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW LaserGrid|Settings", meta = (EditCondition = "bMovingBeams"))
	EUWLaserMovementPattern MovementPattern = EUWLaserMovementPattern::Vertical;

	/** Speed of beam movement */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW LaserGrid|Settings", meta = (ClampMin = "10.0", EditCondition = "bMovingBeams"))
	float MovementSpeed = 100.0f;

	/** Damage applied when touching a beam (0 = no damage, detection only) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW LaserGrid|Settings", meta = (ClampMin = "0.0"))
	float DamageOnTouch = 10.0f;

	/** Whether breaking a beam sends an alert signal */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW LaserGrid|Settings")
	bool bAlertOnBreak = true;

	/** Beam detection thickness */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW LaserGrid|Settings", meta = (ClampMin = "1.0"))
	float BeamThickness = 5.0f;

	// ========== State ==========

	/** Whether the grid is currently active */
	UPROPERTY(ReplicatedUsing = OnRep_bIsActiveGrid, BlueprintReadOnly, Category = "UW LaserGrid|State")
	bool bIsActiveGrid = true;

	/** Indices of beams that have been broken */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW LaserGrid|State")
	TArray<int32> BrokenBeamIndices;

	/** Is a specific beam broken? */
	UFUNCTION(BlueprintPure, Category = "UW LaserGrid|State")
	bool IsBeamBroken(int32 BeamIndex) const;

	// ========== Functions ==========

	/** Activate the laser grid */
	UFUNCTION(BlueprintCallable, Category = "UW LaserGrid")
	void ActivateGrid();

	/** Deactivate the laser grid */
	UFUNCTION(BlueprintCallable, Category = "UW LaserGrid")
	void DeactivateGrid();

	/** Get beam positions for visual rendering */
	UFUNCTION(BlueprintCallable, Category = "UW LaserGrid")
	void GetBeamPositions(TArray<FVector>& OutStartPositions, TArray<FVector>& OutEndPositions) const;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW LaserGrid|Events")
	FUWLaserGridDelegate OnBeamBroken;

	UPROPERTY(BlueprintAssignable, Category = "UW LaserGrid|Events")
	FUWLaserGridDelegate OnGridTriggered;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW LaserGrid|Events", meta = (DisplayName = "On Beam Broken"))
	void K2_OnBeamBroken(int32 BeamIndex, AActor* Actor);

	UFUNCTION()
	void OnRep_bIsActiveGrid();

private:
	/** Current beam Y offsets for moving beams */
	TArray<float> BeamOffsets;

	/** Time accumulator for beam movement */
	float MovementTime = 0.0f;

	/** Calculate actual beam spacing */
	float GetEffectiveBeamSpacing() const;

	/** Update beam positions for moving beams */
	void UpdateBeamMovement(float DeltaTime);

	/** Check all beams for intersecting actors */
	void CheckBeamIntersections();

	/** Check if a single beam is intersected by any actor */
	AActor* CheckSingleBeam(int32 BeamIndex, FVector BeamStart, FVector BeamEnd) const;

	/** Apply damage to the actor */
	void ApplyBeamDamage(AActor* Actor, float DeltaTime);

	/** Send beam broken alert */
	void SendBeamBrokenAlert(int32 BeamIndex, AActor* Actor);

	/** Update the grid volume to match settings */
	void UpdateGridVolume();
};
