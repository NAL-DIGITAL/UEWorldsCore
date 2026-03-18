// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWConveyorBelt.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWConveyorBeltActivatedDelegate, AUWConveyorBelt*, ConveyorBelt);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWConveyorBeltDeactivatedDelegate, AUWConveyorBelt*, ConveyorBelt);

/**
 * UWConveyorBelt - Moves any overlapping actor in a configurable direction.
 * Applies movement input to characters and forces to physics bodies.
 * Can be activated/deactivated via signals.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWConveyorBelt : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWConveyorBelt();

	// ========== Components ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	/** Visual mesh for the belt */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> BeltMesh;

	/** Volume that applies conveyor movement to overlapping actors */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> ConveyorVolume;

	// ========== Settings ==========

	/** Direction of conveyor movement (local space, auto-normalized) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ConveyorBelt|Settings")
	FVector ConveyorDirection = FVector(1.0f, 0.0f, 0.0f);

	/** Speed of the conveyor in units per second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ConveyorBelt|Settings", meta = (ClampMin = "0.0"))
	float Speed = 300.0f;

	/** If true, applies force to physics-simulating bodies */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ConveyorBelt|Settings")
	bool bAffectPhysics = true;

	/** If true, applies movement input to characters */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ConveyorBelt|Settings")
	bool bAffectCharacters = true;

	/** Whether the conveyor is currently running */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ConveyorBelt|State", ReplicatedUsing = OnRep_IsConveyorActive)
	bool bIsConveyorActive = true;

	// ========== Functions ==========

	/** Set the conveyor active state */
	UFUNCTION(BlueprintCallable, Category = "UW ConveyorBelt|Control")
	void SetConveyorActive(bool bNewActive);

	/** Set the conveyor speed */
	UFUNCTION(BlueprintCallable, Category = "UW ConveyorBelt|Control")
	void SetSpeed(float NewSpeed);

	/** Reverse the conveyor direction */
	UFUNCTION(BlueprintCallable, Category = "UW ConveyorBelt|Control")
	void ReverseDirection();

	/** Get world-space conveyor direction */
	UFUNCTION(BlueprintPure, Category = "UW ConveyorBelt|State")
	FVector GetWorldConveyorDirection() const;

	// ========== Events ==========

	/** Called when the conveyor is activated */
	UPROPERTY(BlueprintAssignable, Category = "UW ConveyorBelt|Events")
	FUWConveyorBeltActivatedDelegate OnConveyorActivated;

	/** Called when the conveyor is deactivated */
	UPROPERTY(BlueprintAssignable, Category = "UW ConveyorBelt|Events")
	FUWConveyorBeltDeactivatedDelegate OnConveyorDeactivated;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW ConveyorBelt|Events", meta = (DisplayName = "On Conveyor Activated"))
	void K2_OnConveyorActivated();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW ConveyorBelt|Events", meta = (DisplayName = "On Conveyor Deactivated"))
	void K2_OnConveyorDeactivated();

	UFUNCTION()
	void OnRep_IsConveyorActive();

private:
	/** Cached default active state for reset */
	bool bDefaultActive = true;

	/** Cached default speed for reset */
	float DefaultSpeed = 300.0f;

	/** Cached default direction for reset */
	FVector DefaultDirection = FVector(1.0f, 0.0f, 0.0f);

	/** Apply conveyor force/movement to all overlapping actors */
	void ApplyConveyorForces(float DeltaTime);
};
