// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWRope.generated.h"

class UPhysicsConstraintComponent;
class UStaticMeshComponent;
class USplineComponent;
class USphereComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWRopeBrokenDelegate, AUWRope*, Rope);

/**
 * UWRope - Visual rope primitive with physics constraint chain.
 * Connects two actors (or fixed world points) with a physics-simulated rope.
 * Supports breakable ropes, swing mechanics, and dynamic length adjustment.
 * Uses a chain of small physics bodies connected by constraints for simulation,
 * with a spline for visual rendering.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWRope : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWRope();

	// ========== Components ==========

	/** Spline component for visual rope path */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USplineComponent> RopeSpline;

	// ========== Rope Settings ==========

	/** Actor attached to the start of the rope (null = use StartPoint) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Rope|Settings")
	TSoftObjectPtr<AActor> StartActor;

	/** Actor attached to the end of the rope (null = use EndPoint) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Rope|Settings")
	TSoftObjectPtr<AActor> EndActor;

	/** World-space start point (used if StartActor is null) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Rope|Settings", meta = (EditCondition = "StartActor == nullptr"))
	FVector StartPoint = FVector::ZeroVector;

	/** World-space end point (used if EndActor is null) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Rope|Settings", meta = (EditCondition = "EndActor == nullptr"))
	FVector EndPoint = FVector(500.0f, 0.0f, 0.0f);

	/** Total length of the rope in cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Rope|Settings", meta = (ClampMin = "10.0"))
	float RopeLength = 500.0f;

	/** Number of simulation segments (more = smoother but more expensive) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Rope|Settings", meta = (ClampMin = "2", ClampMax = "50"))
	int32 NumSegments = 10;

	/** Visual width of the rope in cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Rope|Settings", meta = (ClampMin = "0.1"))
	float RopeWidth = 2.0f;

	// ========== Breakable Settings ==========

	/** Whether the rope can be broken */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Rope|Breaking")
	bool bBreakable = false;

	/** Force required to break the rope (only used if bBreakable) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Rope|Breaking", meta = (ClampMin = "0.0", EditCondition = "bBreakable"))
	float BreakForce = 10000.0f;

	// ========== Swing Settings ==========

	/** Whether players can grab and swing on this rope */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Rope|Swing")
	bool bSwingable = false;

	// ========== State ==========

	/** Whether the rope has been broken */
	UPROPERTY(BlueprintReadOnly, Category = "UW Rope|State", ReplicatedUsing = OnRep_IsBroken)
	bool bIsBroken = false;

	/** Current effective rope length (may change via Extend/Retract) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Rope|State", Replicated)
	float CurrentLength;

	/** Is the rope broken? */
	UFUNCTION(BlueprintPure, Category = "UW Rope|State")
	bool IsBroken() const { return bIsBroken; }

	// ========== Functions ==========

	/** Cut / break the rope */
	UFUNCTION(BlueprintCallable, Category = "UW Rope|Control")
	void CutRope();

	/** Repair a broken rope */
	UFUNCTION(BlueprintCallable, Category = "UW Rope|Control")
	void RepairRope();

	/** Extend the rope by a specified amount */
	UFUNCTION(BlueprintCallable, Category = "UW Rope|Control")
	void ExtendRope(float Amount);

	/** Retract the rope by a specified amount */
	UFUNCTION(BlueprintCallable, Category = "UW Rope|Control")
	void RetractRope(float Amount);

	// ========== Events ==========

	/** Called when the rope breaks */
	UPROPERTY(BlueprintAssignable, Category = "UW Rope|Events")
	FUWRopeBrokenDelegate OnRopeBroken;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event on rope broken */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Rope|Events", meta = (DisplayName = "On Rope Broken"))
	void K2_OnRopeBroken();

	/** Blueprint event on rope repaired */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Rope|Events", meta = (DisplayName = "On Rope Repaired"))
	void K2_OnRopeRepaired();

	UFUNCTION()
	void OnRep_IsBroken();

private:
	/** Physics bodies for each rope segment */
	UPROPERTY()
	TArray<TObjectPtr<USphereComponent>> SegmentBodies;

	/** Constraints connecting segments */
	UPROPERTY()
	TArray<TObjectPtr<UPhysicsConstraintComponent>> SegmentConstraints;

	/** Constraint connecting start to first segment */
	UPROPERTY()
	TObjectPtr<UPhysicsConstraintComponent> StartConstraint;

	/** Constraint connecting last segment to end */
	UPROPERTY()
	TObjectPtr<UPhysicsConstraintComponent> EndConstraint;

	/** Original rope length for reset */
	float OriginalLength = 500.0f;

	/** Build the rope segment chain */
	void BuildRopeChain();

	/** Destroy all rope segments and constraints */
	void DestroyRopeChain();

	/** Update the visual spline to match segment positions */
	void UpdateRopeVisual();

	/** Create a constraint between two components */
	UPhysicsConstraintComponent* CreateSegmentConstraint(UPrimitiveComponent* Comp1, UPrimitiveComponent* Comp2, float SegmentLength);

	/** Called when any segment constraint breaks */
	UFUNCTION()
	void OnSegmentConstraintBroken(int32 ConstraintIndex);

	/** Get the world-space start position (from actor or point) */
	FVector GetStartPosition() const;

	/** Get the world-space end position (from actor or point) */
	FVector GetEndPosition() const;
};
