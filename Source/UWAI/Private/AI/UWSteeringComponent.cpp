// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWSteeringComponent.h"
#include "AI/UWNPCLocomotionConfig.h"
#include "DrawDebugHelpers.h"

UUWSteeringComponent::UUWSteeringComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	SteeringRng.Initialize(FMath::Rand());
}

void UUWSteeringComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                          FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (ActiveBehaviors.Num() == 0 || !GetOwner())
	{
		return;
	}

	const FVector Location = GetOwner()->GetActorLocation();
	const FVector SteeringForce = ComputeSteeringForce(
		ActiveBehaviors, Velocity, Location,
		MaxSpeed, MaxForce, GetWorld(), AvoidanceRays, SteeringRng);

	// Apply steering force: acceleration = force / mass
	const FVector Acceleration = SteeringForce / FMath::Max(Mass, 0.1f);
	Velocity += Acceleration * DeltaTime;

	// Clamp to max speed
	if (Velocity.SizeSquared() > MaxSpeed * MaxSpeed)
	{
		Velocity = Velocity.GetSafeNormal() * MaxSpeed;
	}

	// Move actor
	const FVector NewLocation = Location + Velocity * DeltaTime;
	GetOwner()->SetActorLocation(NewLocation, true);

	// Orient to velocity
	if (Velocity.SizeSquared() > 1.0f)
	{
		FRotator DesiredRotation = Velocity.Rotation();

		// Apply banking on turns
		if (BankingFactor > 0.0f)
		{
			const FVector Right = FVector::CrossProduct(FVector::UpVector, Velocity.GetSafeNormal());
			const float TurnRate = FVector::DotProduct(SteeringForce.GetSafeNormal(), Right);
			DesiredRotation.Roll = TurnRate * BankingFactor * -45.0f;
		}

		GetOwner()->SetActorRotation(
			FMath::RInterpTo(GetOwner()->GetActorRotation(), DesiredRotation, DeltaTime, 5.0f));
	}
}

void UUWSteeringComponent::AddBehavior(const FUWSteeringWeight& Behavior)
{
	ActiveBehaviors.Add(Behavior);
}

void UUWSteeringComponent::RemoveBehavior(EUWSteeringBehavior Type)
{
	ActiveBehaviors.RemoveAll([Type](const FUWSteeringWeight& B) { return B.Behavior == Type; });
}

void UUWSteeringComponent::ClearBehaviors()
{
	ActiveBehaviors.Empty();
}

void UUWSteeringComponent::InitFromConfig(const UUWNPCLocomotionConfig* Config)
{
	if (!Config)
	{
		return;
	}
	MaxSpeed = Config->MaxSpeed;
	MaxForce = Config->MaxForce;
	Mass = Config->Mass;
	BankingFactor = Config->BankingFactor;
	AvoidanceRays = Config->AvoidanceRays;
}

FVector UUWSteeringComponent::ComputeSteeringForce(
	const TArray<FUWSteeringWeight>& Behaviors,
	const FVector& CurrentVelocity,
	const FVector& CurrentLocation,
	float InMaxSpeed, float InMaxForce,
	UWorld* World, int32 InAvoidanceRays,
	FRandomStream& Rng)
{
	FVector TotalForce = FVector::ZeroVector;
	float RemainingForce = InMaxForce;

	const FVector Forward = CurrentVelocity.SizeSquared() > 1.0f
		? CurrentVelocity.GetSafeNormal()
		: FVector::ForwardVector;
	const float Speed = CurrentVelocity.Size();

	// Priority truncation: obstacle avoidance always comes first
	for (const FUWSteeringWeight& B : Behaviors)
	{
		if (B.Behavior != EUWSteeringBehavior::ObstacleAvoidance)
		{
			continue;
		}
		FVector Force = CalcObstacleAvoidance(CurrentLocation, Forward, Speed, InAvoidanceRays, World) * B.Weight;
		const float ForceMag = Force.Size();
		if (ForceMag > RemainingForce)
		{
			Force = Force.GetSafeNormal() * RemainingForce;
		}
		TotalForce += Force;
		RemainingForce -= FMath::Min(ForceMag, RemainingForce);
		if (RemainingForce <= 0.0f)
		{
			return TotalForce;
		}
	}

	// Then all other behaviors, weighted blend
	for (const FUWSteeringWeight& B : Behaviors)
	{
		FVector Force = FVector::ZeroVector;

		switch (B.Behavior)
		{
		case EUWSteeringBehavior::Seek:
			Force = CalcSeek(CurrentLocation, B.TargetLocation, InMaxSpeed);
			break;
		case EUWSteeringBehavior::Flee:
			Force = CalcFlee(CurrentLocation, B.TargetLocation, InMaxSpeed);
			break;
		case EUWSteeringBehavior::Arrive:
			Force = CalcArrive(CurrentLocation, B.TargetLocation, InMaxSpeed, B.ArriveSlowRadius);
			break;
		case EUWSteeringBehavior::Wander:
			Force = CalcWander(Forward, B.WanderJitter, B.WanderRadius, Rng);
			break;
		case EUWSteeringBehavior::Pursue:
		{
			FVector TargetVel = FVector::ZeroVector;
			FVector TargetLoc = B.TargetLocation;
			if (B.TargetActor.IsValid())
			{
				TargetLoc = B.TargetActor->GetActorLocation();
				TargetVel = B.TargetActor->GetVelocity();
			}
			Force = CalcPursue(CurrentLocation, TargetLoc, TargetVel, InMaxSpeed);
			break;
		}
		case EUWSteeringBehavior::Evade:
		{
			FVector ThreatVel = FVector::ZeroVector;
			FVector ThreatLoc = B.TargetLocation;
			if (B.TargetActor.IsValid())
			{
				ThreatLoc = B.TargetActor->GetActorLocation();
				ThreatVel = B.TargetActor->GetVelocity();
			}
			Force = CalcEvade(CurrentLocation, ThreatLoc, ThreatVel, InMaxSpeed);
			break;
		}
		case EUWSteeringBehavior::AltitudeKeep:
			Force = CalcAltitudeKeep(CurrentLocation, B.AltitudeMin, B.AltitudeMax, World);
			break;
		case EUWSteeringBehavior::LeaderFollow:
		{
			FVector LeaderLoc = B.TargetLocation;
			if (B.TargetActor.IsValid())
			{
				LeaderLoc = B.TargetActor->GetActorLocation();
			}
			Force = CalcLeaderFollow(CurrentLocation, LeaderLoc, B.LeaderOffset, InMaxSpeed);
			break;
		}
		case EUWSteeringBehavior::ObstacleAvoidance:
			// Already handled above
			continue;
		}

		Force *= B.Weight;
		const float ForceMag = Force.Size();
		if (ForceMag > RemainingForce)
		{
			Force = Force.GetSafeNormal() * RemainingForce;
		}
		TotalForce += Force;
		RemainingForce -= FMath::Min(ForceMag, RemainingForce);
		if (RemainingForce <= 0.0f)
		{
			break;
		}
	}

	return TotalForce;
}

// ─── Individual Behavior Math ────────────────────────────────────────

FVector UUWSteeringComponent::CalcSeek(const FVector& Location, const FVector& Target, float InMaxSpeed)
{
	const FVector Desired = (Target - Location).GetSafeNormal() * InMaxSpeed;
	return Desired;
}

FVector UUWSteeringComponent::CalcFlee(const FVector& Location, const FVector& Threat, float InMaxSpeed)
{
	const FVector Desired = (Location - Threat).GetSafeNormal() * InMaxSpeed;
	return Desired;
}

FVector UUWSteeringComponent::CalcArrive(const FVector& Location, const FVector& Target,
                                          float InMaxSpeed, float SlowRadius)
{
	const FVector ToTarget = Target - Location;
	const float Distance = ToTarget.Size();

	if (Distance < 1.0f)
	{
		return FVector::ZeroVector;
	}

	const float Speed = (Distance < SlowRadius)
		? InMaxSpeed * (Distance / SlowRadius)
		: InMaxSpeed;

	return ToTarget.GetSafeNormal() * Speed;
}

FVector UUWSteeringComponent::CalcWander(const FVector& Forward, float Jitter, float Radius,
                                          FRandomStream& Rng)
{
	// Project a circle ahead, pick random point on it
	const FVector WanderTarget = Forward * Radius
		+ FVector(Rng.FRandRange(-Jitter, Jitter),
		          Rng.FRandRange(-Jitter, Jitter),
		          Rng.FRandRange(-Jitter, Jitter));
	return WanderTarget.GetSafeNormal() * Radius;
}

FVector UUWSteeringComponent::CalcPursue(const FVector& Location, const FVector& TargetLocation,
                                          const FVector& TargetVelocity, float InMaxSpeed)
{
	const FVector ToTarget = TargetLocation - Location;
	const float Distance = ToTarget.Size();

	// Predict where target will be
	const float LookAhead = FMath::Clamp(Distance / FMath::Max(InMaxSpeed, 1.0f), 0.0f, 2.0f);
	const FVector PredictedPos = TargetLocation + TargetVelocity * LookAhead;

	return CalcSeek(Location, PredictedPos, InMaxSpeed);
}

FVector UUWSteeringComponent::CalcEvade(const FVector& Location, const FVector& ThreatLocation,
                                         const FVector& ThreatVelocity, float InMaxSpeed)
{
	const FVector ToThreat = ThreatLocation - Location;
	const float Distance = ToThreat.Size();

	const float LookAhead = FMath::Clamp(Distance / FMath::Max(InMaxSpeed, 1.0f), 0.0f, 2.0f);
	const FVector PredictedPos = ThreatLocation + ThreatVelocity * LookAhead;

	return CalcFlee(Location, PredictedPos, InMaxSpeed);
}

FVector UUWSteeringComponent::CalcObstacleAvoidance(const FVector& Location, const FVector& Forward,
                                                      float Speed, int32 NumRays, UWorld* World,
                                                      float InAvoidanceStrength)
{
	if (!World || NumRays < 1)
	{
		return FVector::ZeroVector;
	}

	const float DetectionLength = FMath::Max(Speed * 0.5f, 200.0f);
	const float SpreadAngle = 30.0f; // degrees
	FVector AvoidForce = FVector::ZeroVector;

	// Build ray directions in a cone around forward
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();
	const FVector Up = FVector::CrossProduct(Forward, Right);

	for (int32 i = 0; i < NumRays; ++i)
	{
		// Spread rays evenly across the cone
		const float Fraction = (NumRays > 1) ? (static_cast<float>(i) / (NumRays - 1)) - 0.5f : 0.0f;
		const float AngleH = Fraction * SpreadAngle * 2.0f;
		const float AngleV = Fraction * SpreadAngle; // less vertical spread

		const FVector RayDir = (Forward
			+ Right * FMath::DegreesToRadians(AngleH)
			+ Up * FMath::DegreesToRadians(AngleV)).GetSafeNormal();

		FHitResult Hit;
		FCollisionQueryParams Params;
		Params.AddIgnoredActor(nullptr); // will be populated per-actor at runtime

		if (World->LineTraceSingleByChannel(Hit, Location, Location + RayDir * DetectionLength,
		                                     ECC_WorldStatic, Params))
		{
			// Steer away from hit normal, weighted by proximity
			const float Weight = 1.0f - (Hit.Distance / DetectionLength);
			AvoidForce += Hit.Normal * Weight * InAvoidanceStrength;
		}
	}

	return AvoidForce;
}

FVector UUWSteeringComponent::CalcAltitudeKeep(const FVector& Location, float MinAlt, float MaxAlt,
                                                UWorld* World)
{
	if (!World)
	{
		return FVector::ZeroVector;
	}

	// Trace down to find ground
	FHitResult Hit;
	const FVector TraceStart = Location;
	const FVector TraceEnd = Location - FVector(0, 0, MaxAlt + 500.0f);

	if (World->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_WorldStatic))
	{
		const float CurrentAlt = Location.Z - Hit.Location.Z;
		const float MidAlt = (MinAlt + MaxAlt) * 0.5f;

		if (CurrentAlt < MinAlt)
		{
			// Too low — push up
			return FVector(0, 0, (MinAlt - CurrentAlt) * 2.0f);
		}
		else if (CurrentAlt > MaxAlt)
		{
			// Too high — push down
			return FVector(0, 0, (MaxAlt - CurrentAlt) * 2.0f);
		}
		else
		{
			// Gently pull toward mid-altitude
			return FVector(0, 0, (MidAlt - CurrentAlt) * 0.5f);
		}
	}

	return FVector::ZeroVector;
}

FVector UUWSteeringComponent::CalcLeaderFollow(const FVector& Location, const FVector& LeaderLocation,
                                                const FVector& Offset, float InMaxSpeed)
{
	const FVector TargetPos = LeaderLocation + Offset;
	return CalcArrive(Location, TargetPos, InMaxSpeed, 150.0f);
}
