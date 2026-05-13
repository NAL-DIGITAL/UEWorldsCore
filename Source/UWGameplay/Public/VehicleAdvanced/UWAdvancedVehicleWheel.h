// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/HitResult.h"
#include "VehicleAdvanced/UWVehiclePhysicsTypes.h"
#include "UWAdvancedVehicleWheel.generated.h"

class UPrimitiveComponent;

/**
 * UUWAdvancedVehicleWheel — a single suspension+tire instance.
 *
 * Mount one of these per wheel as a child component of the vehicle pawn.
 * The owning UUWAdvancedVehicleComponent gathers all wheels each tick,
 * traces the suspension, computes Pacejka slip forces, and applies them via
 * AddForceAtLocation on the vehicle's primary primitive component.
 *
 * Wheels do not tick on their own — the vehicle subsystem drives them so we
 * keep call ordering deterministic and avoid component-tick races.
 */
UCLASS(ClassGroup = (UW), meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWAdvancedVehicleWheel : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWAdvancedVehicleWheel();

	// ========== Static config ==========

	/** Mount offset relative to the vehicle body root (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	FVector LocalOffsetFromBody = FVector::ZeroVector;

	/** Wheel radius in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "1.0"))
	float WheelRadius = 35.0f;

	/** Tire model coefficients. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	FUWTireModel TireModel;

	/** Suspension config. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	FUWSuspensionConfig Suspension;

	/** Driven by the engine. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	bool bIsDrive = true;

	/** Responds to steering input. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	bool bIsSteering = false;

	/** Affected by handbrake. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	bool bIsHandbrake = false;

	/** Mass share for this corner in kg.  Used by load calculations when
	 *  the suspension isn't producing force yet (first tick, airborne, etc.). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "1.0"))
	float MassShare = 350.0f;

	// ========== Live state ==========

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wheel|State")
	FUWWheelState State;

	/** Last computed suspension force (N).  Cached for the vehicle comp / debug. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wheel|State")
	float CachedSuspensionForce = 0.0f;

	/** Last applied tire forces in body local space (X = long, Y = lat).  Newtons. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wheel|State")
	FVector2D CachedTireForce = FVector2D::ZeroVector;

	// ========== API (called by UUWAdvancedVehicleComponent) ==========

	/**
	 * Trace down from the suspension mount and update the contact state.
	 * Returns true if the wheel found ground.
	 *
	 * @param BodyComponent  Vehicle primitive component (root).  Required for
	 *                       transform + AddForceAtLocation.
	 */
	bool UpdateContact(UPrimitiveComponent* BodyComponent);

	/**
	 * Compute and apply spring + damper + tire forces to the body.
	 *
	 * @param Throttle        [-1, 1] driving force scalar.
	 * @param SteeringAngle   Wheel steer angle in radians (signed).
	 * @param Brake           [0, 1].
	 * @param bHandbrakeOn    True if handbrake is engaged.
	 * @param DeltaTime       Tick delta.
	 * @param BodyComponent   Vehicle root primitive.
	 */
	void ApplyTireForce(
		float Throttle, float SteeringAngle, float Brake,
		bool bHandbrakeOn, float DeltaTime,
		UPrimitiveComponent* BodyComponent);

	/** Debug visualisation gated by CVar uw.Vehicle.DebugDraw. */
	void DrawDebugWheel(UPrimitiveComponent* BodyComponent) const;

	/** Currently grounded (last trace). */
	UFUNCTION(BlueprintPure, Category = "UW|Vehicle")
	bool IsGrounded() const { return State.bGrounded; }

private:
	/** Cached contact hit from the most recent trace. */
	FHitResult LastHit;
	/** World-space wheel position at contact (suspension end + radius down). */
	FVector ContactPoint = FVector::ZeroVector;
	/** Previous compressed length, used for damping velocity. */
	float PreviousLength = 30.0f;
};
