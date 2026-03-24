// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWClimbableSurface.generated.h"

class UBoxComponent;
class USplineComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWClimbDelegate, AUWClimbableSurface*, Surface, AActor*, Climber);

/**
 * AUWClimbableSurface - A surface that characters can climb.
 * When a character overlaps the climb zone, they can enter climb mode and
 * move along the surface until they reach the top or jump off.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWClimbableSurface : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWClimbableSurface();

	// ========== Components ==========

	/** Static mesh representing the climbable surface */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> SurfaceMesh;

	/** Overlap volume that enables climbing */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> ClimbZone;

	/** Optional spline for guided climbing path */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USplineComponent> ClimbPath;

	// ========== Settings ==========

	/** Speed of climbing movement (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Climbable|Settings", meta = (ClampMin = "50.0"))
	float ClimbSpeed = 200.0f;

	/** Whether the character can jump off while climbing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Climbable|Settings")
	bool bCanJumpOff = true;

	/** Whether climbing drains stamina */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Climbable|Settings")
	bool bRequiresStamina = false;

	/** Stamina drain per second while climbing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Climbable|Settings", meta = (ClampMin = "0.0", EditCondition = "bRequiresStamina"))
	float StaminaDrainRate = 5.0f;

	/** Force applied when jumping off the surface */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Climbable|Settings")
	FVector JumpOffForce = FVector(400.0f, 0.0f, 500.0f);

	// ========== State ==========

	/** Actors currently climbing this surface */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Climbable|State")
	TArray<TObjectPtr<AActor>> ActiveClimbers;

	/** Is the given actor currently climbing? */
	UFUNCTION(BlueprintPure, Category = "UW Climbable|State")
	bool IsClimbing(AActor* Actor) const;

	// ========== Functions ==========

	/** Start climbing (called when character enters the zone and triggers climb) */
	UFUNCTION(BlueprintCallable, Category = "UW Climbable")
	bool StartClimbing(AActor* Climber);

	/** Stop climbing (jump off or reach top) */
	UFUNCTION(BlueprintCallable, Category = "UW Climbable")
	void StopClimbing(AActor* Climber, bool bJumpOff = false);

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW Climbable|Events")
	FUWClimbDelegate OnClimberAttached;

	UPROPERTY(BlueprintAssignable, Category = "UW Climbable|Events")
	FUWClimbDelegate OnClimberDetached;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Climbable|Events", meta = (DisplayName = "On Climber Attached"))
	void K2_OnClimberAttached(AActor* Climber);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Climbable|Events", meta = (DisplayName = "On Climber Detached"))
	void K2_OnClimberDetached(AActor* Climber);

private:
	/** Per-climber tracking state */
	struct FClimberState
	{
		TWeakObjectPtr<AActor> Actor;
		float SplineProgress = 0.0f; // 0 to 1 if using spline, or distance if not
	};

	TArray<FClimberState> ClimberStates;

	UFUNCTION()
	void OnClimbZoneBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnClimbZoneEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	/** Move climbers along the surface/spline */
	void UpdateClimbers(float DeltaTime);

	/** Drain stamina from a climber */
	void DrainClimberStamina(AActor* Climber, float DeltaTime);

	/** Check if a climber has reached the top */
	bool HasReachedTop(const FClimberState& State) const;
};
