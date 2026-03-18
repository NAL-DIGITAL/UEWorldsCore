// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWSwingPoint.generated.h"

class USphereComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSwingPointAttachDelegate, AUWSwingPoint*, SwingPoint, APawn*, AttachedPawn);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSwingPointDetachDelegate, AUWSwingPoint*, SwingPoint, APawn*, DetachedPawn);

/**
 * UWSwingPoint - Grapple/swing point that characters can attach to.
 * Only one actor at a time. Detach launches the pawn in its facing direction.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWSwingPoint : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWSwingPoint();

	// ========== Components ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	/** Center point of the swing */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> AttachPoint;

	/** Detection sphere for auto-grapple range */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> DetectionSphere;

	// ========== Settings ==========

	/** Maximum radius of the swing arc */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SwingPoint|Settings", meta = (ClampMin = "10.0"))
	float SwingRadius = 300.0f;

	/** Maximum swing angle in degrees from vertical */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SwingPoint|Settings", meta = (ClampMin = "1.0", ClampMax = "90.0"))
	float MaxSwingAngle = 60.0f;

	/** If true, automatically detach when pawn exceeds DetachSpeed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SwingPoint|Settings")
	bool bAutoDetach = false;

	/** Speed at which pawn is launched on detach */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SwingPoint|Settings", meta = (ClampMin = "0.0"))
	float DetachSpeed = 800.0f;

	/** Offset from attach point where the pawn is tethered */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SwingPoint|Settings")
	FVector AttachOffset = FVector::ZeroVector;

	/** Whether the point is currently occupied */
	UPROPERTY(BlueprintReadOnly, Category = "UW SwingPoint|State", ReplicatedUsing = OnRep_IsOccupied)
	bool bIsOccupied = false;

	// ========== Functions ==========

	/** Attempt to attach a pawn to this swing point */
	UFUNCTION(BlueprintCallable, Category = "UW SwingPoint|Control")
	bool TryAttach(APawn* InPawn);

	/** Detach the currently attached pawn, launching it in facing direction */
	UFUNCTION(BlueprintCallable, Category = "UW SwingPoint|Control")
	void Detach(APawn* InPawn);

	/** Is the swing point currently occupied? */
	UFUNCTION(BlueprintPure, Category = "UW SwingPoint|State")
	bool IsOccupied() const { return bIsOccupied; }

	/** Get the currently attached pawn */
	UFUNCTION(BlueprintPure, Category = "UW SwingPoint|State")
	APawn* GetAttachedPawn() const;

	// ========== Events ==========

	/** Called when a pawn attaches */
	UPROPERTY(BlueprintAssignable, Category = "UW SwingPoint|Events")
	FUWSwingPointAttachDelegate OnSwingAttached;

	/** Called when a pawn detaches */
	UPROPERTY(BlueprintAssignable, Category = "UW SwingPoint|Events")
	FUWSwingPointDetachDelegate OnSwingDetached;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event when pawn attaches */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW SwingPoint|Events", meta = (DisplayName = "On Swing Attached"))
	void K2_OnSwingAttached(APawn* InAttachedPawn);

	/** Blueprint event when pawn detaches */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW SwingPoint|Events", meta = (DisplayName = "On Swing Detached"))
	void K2_OnSwingDetached(APawn* DetachedPawn);

	UFUNCTION()
	void OnRep_IsOccupied();

private:
	/** The pawn currently attached to this swing point */
	UPROPERTY()
	TWeakObjectPtr<APawn> AttachedPawn;
};
