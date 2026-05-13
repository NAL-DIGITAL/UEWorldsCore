// Copyright NALWorlds Team. All Rights Reserved.

#include "VehicleAdvanced/UWAdvancedVehicleWheel.h"
#include "VehicleAdvanced/UWTireMath.h"
#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"

// CVar is owned by UWAdvancedVehicleComponent.cpp; gating happens at the
// vehicle level, so the wheel does not need direct access to it.

UUWAdvancedVehicleWheel::UUWAdvancedVehicleWheel()
{
	PrimaryComponentTick.bCanEverTick = false; // Driven by the vehicle component.
	SetIsReplicatedByDefault(false);            // Pure simulation, no need to replicate per-wheel state.
}

bool UUWAdvancedVehicleWheel::UpdateContact(UPrimitiveComponent* BodyComponent)
{
	if (!BodyComponent)
	{
		State.bGrounded = false;
		return false;
	}
	UWorld* World = BodyComponent->GetWorld();
	if (!World)
	{
		State.bGrounded = false;
		return false;
	}

	// Mount point in world space.
	const FTransform BodyTransform = BodyComponent->GetComponentTransform();
	const FVector WorldMount = BodyTransform.TransformPosition(LocalOffsetFromBody);
	State.LocalOffset = LocalOffsetFromBody;

	// Trace down along the body's local -Z (matches body orientation, not world).
	const FVector Down = -BodyTransform.GetUnitAxis(EAxis::Z);
	const float TraceDist = Suspension.MaxLength + WheelRadius;
	const FVector TraceEnd = WorldMount + Down * TraceDist;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(UWAdvancedVehicleWheel), false, BodyComponent->GetOwner());
	Params.bReturnPhysicalMaterial = true;

	FHitResult Hit;
	const bool bHit = World->LineTraceSingleByChannel(Hit, WorldMount, TraceEnd, ECC_Visibility, Params);

	if (bHit)
	{
		LastHit = Hit;
		const float HitDist = (Hit.ImpactPoint - WorldMount).Size();
		// Compressed suspension length = trace distance to surface - wheel radius.
		const float NewLength = FMath::Clamp(HitDist - WheelRadius, Suspension.MinLength, Suspension.MaxLength);
		PreviousLength = State.CurrentLength;
		State.CurrentLength = NewLength;
		ContactPoint = Hit.ImpactPoint;
		State.bGrounded = (HitDist <= Suspension.MaxLength + WheelRadius * 0.01f);
	}
	else
	{
		PreviousLength = State.CurrentLength;
		State.CurrentLength = Suspension.MaxLength;
		State.bGrounded = false;
		ContactPoint = TraceEnd;
	}

	return State.bGrounded;
}

void UUWAdvancedVehicleWheel::ApplyTireForce(
	float Throttle, float SteeringAngle, float Brake,
	bool bHandbrakeOn, float DeltaTime,
	UPrimitiveComponent* BodyComponent)
{
	if (!BodyComponent || DeltaTime <= 0.0f)
	{
		CachedSuspensionForce = 0.0f;
		CachedTireForce = FVector2D::ZeroVector;
		return;
	}

	if (!State.bGrounded)
	{
		// Airborne: spin down driven wheels via simple drag, zero forces.
		CachedSuspensionForce = 0.0f;
		CachedTireForce = FVector2D::ZeroVector;
		State.LastSlipRatio = 0.0f;
		State.LastSlipAngle = 0.0f;
		// Wheel still spins; bleed angular velocity for visual smoothness.
		State.AngularVel = FMath::FInterpTo(State.AngularVel, 0.0f, DeltaTime, 1.5f);
		return;
	}

	const FTransform BodyTransform = BodyComponent->GetComponentTransform();
	const FVector WorldMount = BodyTransform.TransformPosition(LocalOffsetFromBody);
	const FVector BodyUp = BodyTransform.GetUnitAxis(EAxis::Z);
	const FVector BodyForward = BodyTransform.GetUnitAxis(EAxis::X);
	const FVector BodyRight = BodyTransform.GetUnitAxis(EAxis::Y);

	// ----------------------------------------------------------------
	// 1) Suspension spring + damper force (along body up).
	// ----------------------------------------------------------------
	const float Compression = Suspension.RestLength - State.CurrentLength;       // cm
	const float CompressionM = Compression * 0.01f;                              // m
	const float SpringForce = Suspension.SpringStrength * CompressionM;          // N
	const float LengthVelocity = (PreviousLength - State.CurrentLength) * 0.01f / DeltaTime; // m/s (compress = positive)
	const float DamperForce = Suspension.DampingForce * LengthVelocity;          // N
	const float TotalSuspension = FMath::Max(0.0f, SpringForce + DamperForce);

	CachedSuspensionForce = TotalSuspension;

	if (TotalSuspension > 0.0f)
	{
		BodyComponent->AddForceAtLocation(BodyUp * TotalSuspension, WorldMount);
	}

	// ----------------------------------------------------------------
	// 2) Wheel local frame, accounting for steering.
	// ----------------------------------------------------------------
	FVector WheelForward = BodyForward;
	if (bIsSteering && !FMath::IsNearlyZero(SteeringAngle))
	{
		const FQuat SteerQuat(BodyUp, SteeringAngle);
		WheelForward = SteerQuat.RotateVector(BodyForward);
	}
	WheelForward.Normalize();
	FVector WheelRight = FVector::CrossProduct(BodyUp, WheelForward).GetSafeNormal();
	if (WheelRight.IsNearlyZero())
	{
		WheelRight = BodyRight;
	}

	// ----------------------------------------------------------------
	// 3) Contact velocity in m/s.
	// ----------------------------------------------------------------
	const FVector PointVelocityUUS = BodyComponent->GetPhysicsLinearVelocityAtPoint(WorldMount);
	const FVector PointVelocityMS = PointVelocityUUS * 0.01f; // cm/s -> m/s

	const float Vx = FVector::DotProduct(PointVelocityMS, WheelForward);
	const float Vy = FVector::DotProduct(PointVelocityMS, WheelRight);

	// ----------------------------------------------------------------
	// 4) Update wheel angular velocity from throttle / brake.
	// ----------------------------------------------------------------
	const float WheelRadiusM = FMath::Max(0.05f, WheelRadius * 0.01f);

	if (bIsDrive)
	{
		// Simple model: throttle drives the wheel up to free-rolling + a slip margin.
		const float TargetOmega = (Vx / WheelRadiusM) + Throttle * 25.0f; // 25 rad/s extra ≈ wheel spin headroom
		const float DriveRate = FMath::Lerp(2.0f, 8.0f, FMath::Abs(Throttle));
		State.AngularVel = FMath::FInterpTo(State.AngularVel, TargetOmega, DeltaTime, DriveRate);
	}
	else
	{
		// Free rolling tracks linear velocity / radius.
		State.AngularVel = Vx / WheelRadiusM;
	}

	// Brake decays angular velocity toward zero.
	const float EffectiveBrake = FMath::Clamp(Brake, 0.0f, 1.0f);
	if (EffectiveBrake > KINDA_SMALL_NUMBER || (bIsHandbrake && bHandbrakeOn))
	{
		const float BrakeRate = (bIsHandbrake && bHandbrakeOn) ? 12.0f : FMath::Lerp(2.0f, 10.0f, EffectiveBrake);
		State.AngularVel = FMath::FInterpTo(State.AngularVel, 0.0f, DeltaTime, BrakeRate);
	}

	// ----------------------------------------------------------------
	// 5) Slip ratio + slip angle.
	// ----------------------------------------------------------------
	const float SlipRatio = UUWTireMath::ComputeSlipRatio(State.AngularVel, WheelRadiusM, Vx);
	const float SlipAngle = UUWTireMath::ComputeSlipAngle(PointVelocityMS, WheelForward);
	State.LastSlipRatio = SlipRatio;
	State.LastSlipAngle = SlipAngle;

	// ----------------------------------------------------------------
	// 6) Pacejka forces, combined-slip scaling, surface friction.
	// ----------------------------------------------------------------
	const float Load = UUWTireMath::CalculateLoad(MassShare, TotalSuspension);
	const float FrictionMul = TireModel.Friction;

	float Fx = UUWTireMath::PacejkaLongitudinal(SlipRatio, Load, TireModel.LongCoefs) * FrictionMul;
	float Fy = UUWTireMath::PacejkaLateral(SlipAngle, Load, TireModel.LatCoefs) * FrictionMul;

	const float CombinedScale = UUWTireMath::CombinedSlipFriction(SlipRatio, SlipAngle);
	Fx *= CombinedScale;
	Fy *= CombinedScale;
	// Lateral force opposes slip direction → apply opposite sign.
	Fy = -Fy;

	CachedTireForce = FVector2D(Fx, Fy);

	// Final hard clamp to prevent runaway integration.
	const FVector TireForceWorld =
		WheelForward * FMath::Clamp(Fx, -Load * 2.0f, Load * 2.0f) +
		WheelRight * FMath::Clamp(Fy, -Load * 2.0f, Load * 2.0f);

	if (!TireForceWorld.ContainsNaN())
	{
		// Convert N → UE force units (cm/s² basis): UE AddForce treats input as
		// kg*cm/s², so multiply Newtons (kg*m/s²) by 100.
		BodyComponent->AddForceAtLocation(TireForceWorld * 100.0f, ContactPoint);
	}
}

void UUWAdvancedVehicleWheel::DrawDebugWheel(UPrimitiveComponent* BodyComponent) const
{
#if ENABLE_DRAW_DEBUG
	if (!BodyComponent)
	{
		return;
	}
	UWorld* World = BodyComponent->GetWorld();
	if (!World)
	{
		return;
	}

	const FTransform BodyTransform = BodyComponent->GetComponentTransform();
	const FVector WorldMount = BodyTransform.TransformPosition(LocalOffsetFromBody);
	const FColor Color = State.bGrounded ? FColor::Green : FColor::Red;

	// Mount to contact line.
	DrawDebugLine(World, WorldMount, ContactPoint, Color, false, -1.0f, 0, 1.5f);
	// Wheel circle at contact (simple sphere proxy).
	DrawDebugSphere(World, ContactPoint, WheelRadius, 8, Color, false, -1.0f, 0, 1.0f);
	// Force vector visualisation.
	const FVector BodyForward = BodyTransform.GetUnitAxis(EAxis::X);
	const FVector BodyRight = BodyTransform.GetUnitAxis(EAxis::Y);
	const FVector ForceWorld = BodyForward * CachedTireForce.X + BodyRight * CachedTireForce.Y;
	DrawDebugLine(World, ContactPoint, ContactPoint + ForceWorld * 0.05f, FColor::Yellow, false, -1.0f, 0, 2.0f);
#endif
}
