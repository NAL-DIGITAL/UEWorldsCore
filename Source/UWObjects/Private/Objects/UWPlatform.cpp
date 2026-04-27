// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWPlatform.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SplineComponent.h"
#include "UWObjects.h"

AUWPlatform::AUWPlatform()
{
	PrimaryActorTick.bCanEverTick = true;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::MediumFrequency;

	PlatformMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlatformMesh"));
	RootComponent = PlatformMesh;
	PlatformMesh->SetMobility(EComponentMobility::Movable);

	SplinePath = CreateDefaultSubobject<USplineComponent>(TEXT("SplinePath"));
	SplinePath->SetupAttachment(RootComponent);
}

void AUWPlatform::ReceiveSignal(AUWPrimitive* Source, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Source, SignalName, Payload);

	if (SignalName == FName("Stop") || SignalName == FName("Deactivated"))
	{
		StopMoving();
	}
	else if (SignalName == FName("Reverse"))
	{
		Reverse();
	}
	else
	{
		// Default: start/resume movement on any signal (Activated, Triggered, etc.)
		if (PlatformState == EUWPlatformState::Idle || PlatformState == EUWPlatformState::Stopped)
		{
			StartMoving();
		}
	}
}

void AUWPlatform::BeginPlay()
{
	Super::BeginPlay();

	InitialTransform = GetActorTransform();
	PreviousLocation = GetActorLocation();

	// Auto-start for Loop and PingPong modes
	if (MovementMode == EUWPlatformMode::Loop || MovementMode == EUWPlatformMode::PingPong)
	{
		if (Waypoints.Num() > 1)
		{
			StartMoving();
		}
	}
}

void AUWPlatform::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!IsActive() || PlatformState == EUWPlatformState::Stopped || PlatformState == EUWPlatformState::Idle)
	{
		return;
	}

	// Handle waiting
	if (PlatformState == EUWPlatformState::Waiting)
	{
		WaitTimer -= DeltaTime;
		if (WaitTimer <= 0.0f)
		{
			PlatformState = EUWPlatformState::Moving;
		}
		return;
	}

	// Store previous location for passenger movement
	PreviousLocation = GetActorLocation();

	// Update movement based on mode
	if (MovementMode == EUWPlatformMode::Spline)
	{
		UpdateSplineMovement(DeltaTime);
	}
	else
	{
		UpdateWaypointMovement(DeltaTime);
	}

	// Move passengers
	if (bCarryPassengers)
	{
		const FVector DeltaMove = GetActorLocation() - PreviousLocation;
		UpdatePassengers(DeltaMove);
	}
}

TArray<AActor*> AUWPlatform::GetPassengers() const
{
	TArray<AActor*> Result;
	for (const TWeakObjectPtr<AActor>& Passenger : Passengers)
	{
		if (AActor* Actor = Passenger.Get())
		{
			Result.Add(Actor);
		}
	}
	return Result;
}

void AUWPlatform::StartMoving()
{
	if (Waypoints.Num() < 2 && MovementMode != EUWPlatformMode::Spline)
	{
		return;
	}

	PlatformState = EUWPlatformState::Moving;
	CurrentSpeed = 0.0f;

	UE_LOG(LogUWObjects, Verbose, TEXT("Platform %s: Started moving"), *GetName());
}

void AUWPlatform::StopMoving()
{
	PlatformState = EUWPlatformState::Stopped;
	CurrentSpeed = 0.0f;

	UE_LOG(LogUWObjects, Verbose, TEXT("Platform %s: Stopped"), *GetName());
}

void AUWPlatform::MoveToWaypoint(int32 WaypointIndex)
{
	if (WaypointIndex >= 0 && WaypointIndex < Waypoints.Num())
	{
		CurrentWaypointIndex = WaypointIndex;
		PlatformState = EUWPlatformState::Moving;
	}
}

void AUWPlatform::Reverse()
{
	MoveDirection *= -1;
}

void AUWPlatform::Activate()
{
	Super::Activate();

	if (MovementMode == EUWPlatformMode::Triggered && bStartOnActivate)
	{
		StartMoving();
	}
}

void AUWPlatform::Deactivate()
{
	Super::Deactivate();

	if (MovementMode == EUWPlatformMode::Triggered && bReturnOnDeactivate)
	{
		MoveToWaypoint(0);
	}
}

void AUWPlatform::UpdateWaypointMovement(float DeltaTime)
{
	if (Waypoints.Num() < 2)
	{
		return;
	}

	const FVector CurrentLocation = GetActorLocation();
	const FVector TargetLocation = GetWaypointWorldLocation(CurrentWaypointIndex);
	const FVector Direction = (TargetLocation - CurrentLocation).GetSafeNormal();
	const float Distance = FVector::Distance(CurrentLocation, TargetLocation);

	// Calculate speed with acceleration
	float TargetSpeed = MoveSpeed;
	const FUWPlatformWaypoint& Waypoint = Waypoints[CurrentWaypointIndex];
	if (Waypoint.SpeedOverride > 0.0f)
	{
		TargetSpeed = Waypoint.SpeedOverride;
	}

	if (bSmoothMovement)
	{
		CurrentSpeed = FMath::FInterpTo(CurrentSpeed, TargetSpeed, DeltaTime, Acceleration / 100.0f);
	}
	else
	{
		CurrentSpeed = TargetSpeed;
	}

	// Move towards target
	const float MoveDistance = CurrentSpeed * DeltaTime;

	if (MoveDistance >= Distance)
	{
		// Reached waypoint
		SetActorLocation(TargetLocation);

		// Fire event
		OnWaypointReached.Broadcast(this, CurrentWaypointIndex);
		K2_OnWaypointReached(CurrentWaypointIndex);

		// Handle wait time
		if (Waypoint.WaitTime > 0.0f)
		{
			PlatformState = EUWPlatformState::Waiting;
			WaitTimer = Waypoint.WaitTime;
		}

		// Move to next waypoint
		switch (MovementMode)
		{
		case EUWPlatformMode::Loop:
			CurrentWaypointIndex = (CurrentWaypointIndex + 1) % Waypoints.Num();
			break;

		case EUWPlatformMode::PingPong:
			CurrentWaypointIndex += MoveDirection;
			if (CurrentWaypointIndex >= Waypoints.Num() - 1)
			{
				CurrentWaypointIndex = Waypoints.Num() - 1;
				MoveDirection = -1;
			}
			else if (CurrentWaypointIndex <= 0)
			{
				CurrentWaypointIndex = 0;
				MoveDirection = 1;
			}
			break;

		case EUWPlatformMode::OneShot:
			if (CurrentWaypointIndex >= Waypoints.Num() - 1)
			{
				PlatformState = EUWPlatformState::Stopped;
			}
			else
			{
				CurrentWaypointIndex++;
			}
			break;

		case EUWPlatformMode::Triggered:
			if (CurrentWaypointIndex >= Waypoints.Num() - 1)
			{
				PlatformState = EUWPlatformState::Idle;
			}
			else
			{
				CurrentWaypointIndex++;
			}
			break;

		default:
			break;
		}
	}
	else
	{
		SetActorLocation(CurrentLocation + Direction * MoveDistance);
	}
}

void AUWPlatform::UpdateSplineMovement(float DeltaTime)
{
	if (!SplinePath || SplinePath->GetSplineLength() <= 0.0f)
	{
		return;
	}

	const float SplineLength = SplinePath->GetSplineLength();
	const float SpeedNormalized = MoveSpeed / SplineLength;

	SplineProgress += SpeedNormalized * DeltaTime * MoveDirection;

	// Handle loop/ping-pong
	if (SplineProgress >= 1.0f)
	{
		if (MovementMode == EUWPlatformMode::Loop)
		{
			SplineProgress = FMath::Fmod(SplineProgress, 1.0f);
		}
		else if (MovementMode == EUWPlatformMode::PingPong)
		{
			SplineProgress = 1.0f;
			MoveDirection = -1;
		}
		else
		{
			SplineProgress = 1.0f;
			PlatformState = EUWPlatformState::Stopped;
		}
	}
	else if (SplineProgress <= 0.0f)
	{
		if (MovementMode == EUWPlatformMode::PingPong)
		{
			SplineProgress = 0.0f;
			MoveDirection = 1;
		}
	}

	const float Distance = SplineProgress * SplineLength;
	const FVector NewLocation = SplinePath->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
	SetActorLocation(NewLocation);

	if (bRotateToMovement)
	{
		const FRotator SplineRotation = SplinePath->GetRotationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), SplineRotation, DeltaTime, RotationSpeed));
	}
}

void AUWPlatform::UpdatePassengers(const FVector& DeltaMove)
{
	if (DeltaMove.IsNearlyZero())
	{
		return;
	}

	// Clean up invalid references
	Passengers.RemoveAll([](const TWeakObjectPtr<AActor>& P) { return !P.IsValid(); });

	for (const TWeakObjectPtr<AActor>& Passenger : Passengers)
	{
		if (AActor* Actor = Passenger.Get())
		{
			// Use sweep (bSweep=true) so passengers don't get pushed through walls
			FHitResult SweepHit;
			Actor->AddActorWorldOffset(DeltaMove, true, &SweepHit, ETeleportType::None);
		}
	}
}

void AUWPlatform::AddPassenger(AActor* Passenger)
{
	if (!Passenger)
	{
		return;
	}

	if (MaxPassengers > 0 && Passengers.Num() >= MaxPassengers)
	{
		return;
	}

	Passengers.AddUnique(Passenger);
	OnPassengerChanged.Broadcast(this);
}

void AUWPlatform::RemovePassenger(AActor* Passenger)
{
	if (Passengers.Remove(Passenger) > 0)
	{
		OnPassengerChanged.Broadcast(this);
	}
}

FVector AUWPlatform::GetWaypointWorldLocation(int32 Index) const
{
	if (Index >= 0 && Index < Waypoints.Num())
	{
		return InitialTransform.TransformPosition(Waypoints[Index].Location);
	}
	return GetActorLocation();
}
