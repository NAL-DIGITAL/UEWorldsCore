// Copyright NALWorlds Team. All Rights Reserved.

#include "MOBA/UWLanePath.h"
#include "MOBA/UWMinion.h"

#include "Components/SplineComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

AUWLanePath::AUWLanePath()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	WaypointSpline = CreateDefaultSubobject<USplineComponent>(TEXT("WaypointSpline"));
	if (WaypointSpline)
	{
		RootComponent = WaypointSpline;
	}
}

void AUWLanePath::BeginPlay()
{
	Super::BeginPlay();

	// Subsystem-driven start.  We do NOT auto-start here — UWMOBASubsystem::StartMatch()
	// calls StartSpawning() on every registered lane.
}

void AUWLanePath::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopSpawning();
	Super::EndPlay(EndPlayReason);
}

void AUWLanePath::StartSpawning()
{
	if (!HasAuthority())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// First wave fires immediately, then on interval.
	SpawnWave();
	World->GetTimerManager().SetTimer(WaveTimerHandle, this, &AUWLanePath::SpawnWave, MinionSpawnInterval, true);
}

void AUWLanePath::StopSpawning()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WaveTimerHandle);
	}
}

void AUWLanePath::SpawnWave()
{
	if (!HasAuthority())
	{
		return;
	}
	if (!MinionClass || !WaypointSpline)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float StartDistance = (SpawnSide == EUWLaneSide::TeamA) ? 0.f : WaypointSpline->GetSplineLength();

	const FVector SpawnLocation = WaypointSpline->GetLocationAtDistanceAlongSpline(StartDistance, ESplineCoordinateSpace::World);
	const FRotator SpawnRotation = WaypointSpline->GetRotationAtDistanceAlongSpline(StartDistance, ESplineCoordinateSpace::World);

	for (int32 i = 0; i < WaveSize; ++i)
	{
		// Stagger minions slightly along the spline so they do not pile on top of each other.
		const float Offset = (SpawnSide == EUWLaneSide::TeamA) ? (float)i * 100.f : -(float)i * 100.f;
		const float DistanceForThisMinion = FMath::Clamp(StartDistance + Offset, 0.f, WaypointSpline->GetSplineLength());
		const FVector MinionLocation = WaypointSpline->GetLocationAtDistanceAlongSpline(DistanceForThisMinion, ESplineCoordinateSpace::World);

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		Params.Owner = this;

		AUWMinion* Minion = World->SpawnActor<AUWMinion>(MinionClass, MinionLocation, SpawnRotation, Params);
		if (Minion)
		{
			Minion->LanePath = this;
			Minion->DistanceAlongLane = DistanceForThisMinion;
			Minion->TeamID = (SpawnSide == EUWLaneSide::TeamA) ? 0 : 1;
		}
	}
}
