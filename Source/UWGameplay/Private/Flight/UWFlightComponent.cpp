// Copyright NALWorlds Team. All Rights Reserved.

#include "Flight/UWFlightComponent.h"
#include "UWGameplay.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "CollisionQueryParams.h"

UUWFlightComponent::UUWFlightComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	SetIsReplicatedByDefault(true);
}

void UUWFlightComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UUWFlightComponent, State);
}

void UUWFlightComponent::BeginPlay()
{
	Super::BeginPlay();
	EnsureTargetPrimitive();
}

void UUWFlightComponent::EnsureTargetPrimitive()
{
	if (TargetPrimitive.IsValid()) return;
	if (!bAutoBindRootPrimitive) return;

	if (AActor* Owner = GetOwner())
	{
		if (UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Owner->GetRootComponent()))
		{
			TargetPrimitive = Root;
		}
	}
}

void UUWFlightComponent::SetTargetPrimitive(UPrimitiveComponent* InPrimitive)
{
	TargetPrimitive = InPrimitive;
}

bool UUWFlightComponent::HasAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

// =========================================================================
// Input — client-side entry points
// =========================================================================

void UUWFlightComponent::SetThrottle(float NewThrottle)
{
	const float Clamped = FMath::Clamp(NewThrottle, 0.0f, Config.MaxThrottle);
	if (HasAuthority())
	{
		TargetThrottle = Clamped;
	}
	else
	{
		Server_SetThrottle(Clamped);
	}
}

void UUWFlightComponent::SetYaw(float YawInput)
{
	const float Clamped = FMath::Clamp(YawInput, -1.0f, 1.0f);
	if (HasAuthority())
	{
		YawIntent = Clamped;
	}
	else
	{
		Server_SetYaw(Clamped);
	}
}

void UUWFlightComponent::SetPitch(float PitchInput)
{
	const float Clamped = FMath::Clamp(PitchInput, -1.0f, 1.0f);
	if (HasAuthority())
	{
		PitchIntent = Clamped;
	}
	else
	{
		Server_SetPitch(Clamped);
	}
}

void UUWFlightComponent::SetRoll(float RollInput)
{
	const float Clamped = FMath::Clamp(RollInput, -1.0f, 1.0f);
	if (HasAuthority())
	{
		RollIntent = Clamped;
	}
	else
	{
		Server_SetRoll(Clamped);
	}
}

void UUWFlightComponent::EngageBoost()
{
	if (HasAuthority()) SetBoosting(true);
	else                Server_SetBoost(true);
}

void UUWFlightComponent::DisengageBoost()
{
	if (HasAuthority()) SetBoosting(false);
	else                Server_SetBoost(false);
}

void UUWFlightComponent::SetFlightMode(EUWFlightMode NewMode)
{
	if (HasAuthority())
	{
		if (Mode != NewMode)
		{
			Mode = NewMode;
			OnFlightModeChanged.Broadcast(NewMode);
		}
	}
	else
	{
		Server_SetFlightMode(NewMode);
	}
}

// Server RPCs
void UUWFlightComponent::Server_SetThrottle_Implementation(float NewThrottle)
{
	TargetThrottle = FMath::Clamp(NewThrottle, 0.0f, Config.MaxThrottle);
}
void UUWFlightComponent::Server_SetYaw_Implementation(float YawInput)
{
	YawIntent = FMath::Clamp(YawInput, -1.0f, 1.0f);
}
void UUWFlightComponent::Server_SetPitch_Implementation(float PitchInput)
{
	PitchIntent = FMath::Clamp(PitchInput, -1.0f, 1.0f);
}
void UUWFlightComponent::Server_SetRoll_Implementation(float RollInput)
{
	RollIntent = FMath::Clamp(RollInput, -1.0f, 1.0f);
}
void UUWFlightComponent::Server_SetBoost_Implementation(bool bEnable)
{
	SetBoosting(bEnable);
}
void UUWFlightComponent::Server_SetFlightMode_Implementation(EUWFlightMode NewMode)
{
	SetFlightMode(NewMode);
}

void UUWFlightComponent::OnRep_State()
{
	// Hook for derived classes / Blueprints.
}

// =========================================================================
// Tick — physics integration (authority only)
// =========================================================================

void UUWFlightComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!HasAuthority())
	{
		// Clients: refresh derived state from local physics (interpolated by engine).
		RefreshStateFromPhysics();
		return;
	}

	EnsureTargetPrimitive();
	if (!TargetPrimitive.IsValid() || !TargetPrimitive->IsSimulatingPhysics())
	{
		return;
	}

	IntegrateThrottle(DeltaTime);

	switch (Mode)
	{
		case EUWFlightMode::Atmospheric:
			ApplyThrust();
			ApplyRotationalInputs(DeltaTime);
			ApplyAerodynamics(DeltaTime);
			break;

		case EUWFlightMode::Space:
			ApplyThrust();
			ApplyRotationalInputs(DeltaTime);
			// Space: only drag (typically near zero). No lift, no gravity counter.
			if (Config.Drag > 0.0f)
			{
				const FVector V = TargetPrimitive->GetPhysicsLinearVelocity();
				TargetPrimitive->AddForce(-V * Config.Drag * TargetPrimitive->GetMass());
			}
			break;

		case EUWFlightMode::Hover:
			ApplyRotationalInputs(DeltaTime);
			ApplyHover(DeltaTime);
			break;
	}

	UpdateStallState();
	RefreshStateFromPhysics();
}

void UUWFlightComponent::IntegrateThrottle(float DeltaTime)
{
	const float Diff = TargetThrottle - State.CurrentThrottle;
	const float Step = Config.ThrottleAccel * DeltaTime;
	if (FMath::Abs(Diff) <= Step)
	{
		State.CurrentThrottle = TargetThrottle;
	}
	else
	{
		State.CurrentThrottle += FMath::Sign(Diff) * Step;
	}
	State.CurrentThrottle = FMath::Clamp(State.CurrentThrottle, 0.0f, Config.MaxThrottle);
}

void UUWFlightComponent::ApplyThrust()
{
	UPrimitiveComponent* P = TargetPrimitive.Get();
	if (!P) return;

	const float BoostMul = State.bIsBoosting ? Config.BoostMultiplier : 1.0f;
	const float Effective = State.bIsStalled ? 0.25f : 1.0f;
	const float ForceMag = State.CurrentThrottle * Config.ThrustToForceScalar * BoostMul * Effective;
	if (ForceMag <= KINDA_SMALL_NUMBER) return;

	const FVector Forward = P->GetForwardVector();
	// Force in UE units (cm/s² * mass = mass * acceleration_in_cm); engine treats AddForce as
	// raw force, so we multiply by mass for intuitive acceleration units (cm/s²) when needed.
	P->AddForce(Forward * ForceMag * 100.0f /* m → cm */, NAME_None, /*bAccelChange=*/false);
}

void UUWFlightComponent::ApplyRotationalInputs(float DeltaTime)
{
	UPrimitiveComponent* P = TargetPrimitive.Get();
	if (!P) return;

	// Damp/replace existing angular velocity toward intent target.
	const FVector DesiredAngVelDeg(
		RollIntent  * Config.MaxRollRate,
		PitchIntent * Config.MaxPitchRate,
		YawIntent   * Config.MaxYawRate);

	const FVector DesiredAngVelRad = FVector(
		FMath::DegreesToRadians(DesiredAngVelDeg.X),
		FMath::DegreesToRadians(DesiredAngVelDeg.Y),
		FMath::DegreesToRadians(DesiredAngVelDeg.Z));

	// Convert from world-space request to component-space torque application.
	// Use Set rather than Add for snappy arcade-style controls; underlying
	// physics damping will smooth visual motion.
	const FQuat Rot = P->GetComponentQuat();
	const FVector AngVelWorld = Rot.RotateVector(DesiredAngVelRad);

	// Apply via torque so collisions still influence rotation.
	// Newton-meters → UE wants Newton-cm; multiply by 100.
	const float Stallish = State.bIsStalled ? 0.4f : 1.0f;
	const FVector Torque = AngVelWorld * Config.RotationTorqueScalar * Stallish * DeltaTime * 100.0f;
	P->AddTorqueInRadians(Torque, NAME_None, /*bAccelChange=*/false);
}

void UUWFlightComponent::ApplyAerodynamics(float DeltaTime)
{
	UPrimitiveComponent* P = TargetPrimitive.Get();
	if (!P) return;

	const FVector V = P->GetPhysicsLinearVelocity();
	const float Speed = V.Size();
	if (Speed < KINDA_SMALL_NUMBER) return;

	const float Mass = FMath::Max(P->GetMass(), 1.0f);
	const FVector Forward = P->GetForwardVector();
	const FVector Up = P->GetUpVector();

	// Drag — anisotropic via AtmosphericDensityFactor.
	const FVector DragVec = -V * Config.Drag;
	const FVector DragWeighted(
		DragVec.X * Config.AtmosphericDensityFactor.X,
		DragVec.Y * Config.AtmosphericDensityFactor.Y,
		DragVec.Z * Config.AtmosphericDensityFactor.Z);
	P->AddForce(DragWeighted * Mass, NAME_None, false);

	// Lift — only when LiftCoefficient is configured.
	if (Config.LiftCoefficient > 0.0f)
	{
		const float ForwardComponent = FVector::DotProduct(V, Forward); // signed
		const float ForwardSpeed = FMath::Max(ForwardComponent, 0.0f);
		const float LiftMag = Config.LiftCoefficient * ForwardSpeed * ForwardSpeed
			* Config.AtmosphericDensityFactor.Z;
		// Stall halves lift.
		const float StallFactor = State.bIsStalled ? 0.3f : 1.0f;
		P->AddForce(Up * LiftMag * StallFactor * Mass, NAME_None, false);
	}
}

void UUWFlightComponent::ApplyHover(float DeltaTime)
{
	UPrimitiveComponent* P = TargetPrimitive.Get();
	if (!P) return;

	const float Mass = FMath::Max(P->GetMass(), 1.0f);

	// Counter gravity exactly so neutral throttle = hover.
	const FVector AntiGravity(0.0f, 0.0f, GravityAcceleration * Mass);
	P->AddForce(AntiGravity, NAME_None, false);

	// Throttle drives horizontal thrust along forward vector.
	const float BoostMul = State.bIsBoosting ? Config.BoostMultiplier : 1.0f;
	const float ForceMag = State.CurrentThrottle * Config.ThrustToForceScalar * BoostMul;
	FVector Forward = P->GetForwardVector();
	Forward.Z = 0.0f;
	if (!Forward.Normalize()) return;
	P->AddForce(Forward * ForceMag * 100.0f, NAME_None, false);

	// Horizontal drag.
	if (Config.Drag > 0.0f)
	{
		FVector V = P->GetPhysicsLinearVelocity();
		V.Z = 0.0f;
		P->AddForce(-V * Config.Drag * Mass, NAME_None, false);
	}
}

void UUWFlightComponent::UpdateStallState()
{
	const float AoA = GetAngleOfAttack();
	const bool bShouldStall =
		(Mode == EUWFlightMode::Atmospheric) &&
		(AoA > Config.StallAngle) &&
		(GetCurrentSpeed() > 100.0f); // No stall at near-stationary speeds.

	SetStalled(bShouldStall);
}

void UUWFlightComponent::SetStalled(bool bNewStalled)
{
	if (State.bIsStalled == bNewStalled) return;
	State.bIsStalled = bNewStalled;
	if (bNewStalled) OnStallEntered.Broadcast(true);
	else             OnStallExited.Broadcast(false);
}

void UUWFlightComponent::SetBoosting(bool bNewBoosting)
{
	if (State.bIsBoosting == bNewBoosting) return;
	State.bIsBoosting = bNewBoosting;
	if (bNewBoosting) OnBoostEngaged.Broadcast(true);
	else              OnBoostDisengaged.Broadcast(false);
}

void UUWFlightComponent::RefreshStateFromPhysics()
{
	UPrimitiveComponent* P = TargetPrimitive.Get();
	if (!P) return;

	State.CurrentVelocity = P->GetPhysicsLinearVelocity();
	const FVector AngRad = P->GetPhysicsAngularVelocityInRadians();
	State.CurrentAngularVelocity = FVector(
		FMath::RadiansToDegrees(AngRad.X),
		FMath::RadiansToDegrees(AngRad.Y),
		FMath::RadiansToDegrees(AngRad.Z));
	State.CurrentAltitude = P->GetComponentLocation().Z;
}

// =========================================================================
// Queries
// =========================================================================

float UUWFlightComponent::GetAngleOfAttack() const
{
	const FVector V = State.CurrentVelocity;
	const float Speed = V.Size();
	if (Speed < 10.0f) return 0.0f;

	UPrimitiveComponent* P = TargetPrimitive.Get();
	if (!P) return 0.0f;

	const FVector Forward = P->GetForwardVector();
	const FVector NormV = V / Speed;
	const float Dot = FMath::Clamp(FVector::DotProduct(Forward, NormV), -1.0f, 1.0f);
	return FMath::RadiansToDegrees(FMath::Acos(Dot));
}

bool UUWFlightComponent::TraceForCollision(float Distance, FHitResult& OutHit) const
{
	OutHit = FHitResult();
	UPrimitiveComponent* P = TargetPrimitive.Get();
	if (!P) return false;

	const UWorld* World = GetWorld();
	if (!World) return false;

	const float TraceDist = Distance > 0.0f ? Distance : DefaultTraceDistance;
	const FVector Start = P->GetComponentLocation();
	const FVector End = Start + P->GetForwardVector() * TraceDist;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(UWFlightTrace), /*bTraceComplex=*/false);
	Params.AddIgnoredActor(GetOwner());

	return World->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, Params);
}
