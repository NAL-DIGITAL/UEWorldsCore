// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "UWRemoteObserverPawn.generated.h"

class UCameraComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

/**
 * Free-flying observer pawn for remote spectating and screenshots.
 * Uses FMath::VInterpTo for smooth flight, no collision.
 */
UCLASS()
class GFREMOTECONTROL_API AUWRemoteObserverPawn : public APawn
{
	GENERATED_BODY()

public:
	AUWRemoteObserverPawn();

	virtual void Tick(float DeltaTime) override;

	// ========== Movement ==========

	/** Fly to target location with smooth interpolation. */
	void MoveTo(const FVector& Target);

	/** Immediately look at target location. */
	void LookAt(const FVector& Target);

	/** Start orbiting around a center point. */
	void OrbitAround(const FVector& Center, float Radius, float Speed);

	/** Stop orbiting. */
	void StopOrbit();

	/** Is the pawn currently moving to a target? */
	bool IsMoving() const { return bIsMoving; }

	/** Is the pawn currently orbiting? */
	bool IsOrbiting() const { return bIsOrbiting; }

	// ========== Screenshot ==========

	/** Capture a screenshot and return PNG bytes. Resizes render target if needed. */
	TArray<uint8> CaptureScreenshot(int32 Width, int32 Height);

	// ========== Config ==========

	/** Flight speed in units/sec. */
	UPROPERTY(EditAnywhere, Category = "UW RemoteObserver")
	float FlySpeed = 1000.0f;

	/** Distance threshold to consider arrival at target. */
	UPROPERTY(EditAnywhere, Category = "UW RemoteObserver")
	float ArrivalThreshold = 50.0f;

protected:
	UPROPERTY(VisibleAnywhere, Category = "UW RemoteObserver")
	TObjectPtr<UCameraComponent> CameraComp;

	UPROPERTY(VisibleAnywhere, Category = "UW RemoteObserver")
	TObjectPtr<USceneCaptureComponent2D> SceneCaptureComp;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> RenderTarget;

private:
	/** Ensure render target exists and matches requested size. */
	void EnsureRenderTarget(int32 Width, int32 Height);

	// MoveTo state
	FVector MoveTarget;
	bool bIsMoving = false;

	// Orbit state
	FVector OrbitCenter;
	float OrbitRadius = 500.0f;
	float OrbitSpeed = 30.0f;
	float OrbitAngle = 0.0f;
	bool bIsOrbiting = false;
};
