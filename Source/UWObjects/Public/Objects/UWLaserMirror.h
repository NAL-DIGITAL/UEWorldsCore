// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWLaserMirror.generated.h"

class UStaticMeshComponent;
class UArrowComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWLaserMirrorHitDelegate, AUWLaserMirror*, Mirror);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWLaserMirrorRotatedDelegate, AUWLaserMirror*, Mirror, float, NewAngle);

/**
 * UWLaserMirror - Reflects laser beams from AUWLaserEmitter.
 * Can be rotated in discrete steps around a configurable axis.
 * Uses the mirror mesh forward vector as the surface normal for reflection.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWLaserMirror : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWLaserMirror();

	// ========== Components ==========

	/** Visual mesh for the mirror */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> MirrorMesh;

	/** Arrow showing the reflection plane normal direction */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UArrowComponent> ReflectionPlane;

	// ========== Settings ==========

	/** If true, the mirror can be rotated by players or signals */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LaserMirror|Settings")
	bool bIsRotatable = true;

	/** Axis around which the mirror rotates */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LaserMirror|Settings")
	TEnumAsByte<EAxis::Type> RotationAxis = EAxis::Z;

	/** Rotation step in degrees for discrete rotation */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LaserMirror|Settings", meta = (ClampMin = "1.0", ClampMax = "180.0"))
	float RotationStep = 45.0f;

	/** Whether the mirror is currently being hit by a laser */
	UPROPERTY(BlueprintReadOnly, Category = "UW LaserMirror|State")
	bool bIsActivatedByLaser = false;

	// ========== Functions ==========

	/** Rotate the mirror by the given number of degrees around the rotation axis */
	UFUNCTION(BlueprintCallable, Category = "UW LaserMirror|Control")
	void Rotate(float Degrees);

	/** Set the mirror rotation to an absolute angle around the rotation axis */
	UFUNCTION(BlueprintCallable, Category = "UW LaserMirror|Control")
	void SetMirrorRotation(float Degrees);

	/** Rotate by one step in the positive direction */
	UFUNCTION(BlueprintCallable, Category = "UW LaserMirror|Control")
	void RotateStep();

	/** Rotate by one step in the negative direction */
	UFUNCTION(BlueprintCallable, Category = "UW LaserMirror|Control")
	void RotateStepReverse();

	/** Calculate the reflected direction of an incoming beam */
	UFUNCTION(BlueprintPure, Category = "UW LaserMirror|Reflection")
	FVector GetReflectionDirection(FVector InDirection) const;

	/** Get the mirror's surface normal (forward vector of mirror mesh) */
	UFUNCTION(BlueprintPure, Category = "UW LaserMirror|Reflection")
	FVector GetMirrorNormal() const;

	/** Get current rotation angle around the rotation axis */
	UFUNCTION(BlueprintPure, Category = "UW LaserMirror|State")
	float GetCurrentAngle() const { return CurrentAngle; }

	/** Set whether this mirror is being hit by a laser (called by emitter) */
	void SetLaserHit(bool bHit);

	// ========== Events ==========

	/** Called when a laser hits this mirror */
	UPROPERTY(BlueprintAssignable, Category = "UW LaserMirror|Events")
	FUWLaserMirrorHitDelegate OnLaserHit;

	/** Called when the mirror is rotated */
	UPROPERTY(BlueprintAssignable, Category = "UW LaserMirror|Events")
	FUWLaserMirrorRotatedDelegate OnMirrorRotated;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW LaserMirror|Events", meta = (DisplayName = "On Laser Hit"))
	void K2_OnLaserHit();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW LaserMirror|Events", meta = (DisplayName = "On Mirror Rotated"))
	void K2_OnMirrorRotated(float NewAngle);

private:
	/** Current rotation angle of the mirror (degrees) */
	float CurrentAngle = 0.0f;

	/** Initial rotation for reset */
	FRotator InitialRotation = FRotator::ZeroRotator;

	/** Apply rotation to the actor based on CurrentAngle and RotationAxis */
	void ApplyRotation();
};
