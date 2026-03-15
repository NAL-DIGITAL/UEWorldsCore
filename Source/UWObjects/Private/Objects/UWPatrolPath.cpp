// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWPatrolPath.h"
#include "Components/SplineComponent.h"
#include "UEWorldsGameplay.h"

AUWPatrolPath::AUWPatrolPath()
{
	PrimaryActorTick.bCanEverTick = false;

	SplinePath = CreateDefaultSubobject<USplineComponent>(TEXT("SplinePath"));
	RootComponent = SplinePath;
	SplinePath->SetClosedLoop(false);
}

FVector AUWPatrolPath::GetWaypointLocation(int32 Index) const
{
	if (!SplinePath)
	{
		return GetActorLocation();
	}

	const int32 NumPoints = SplinePath->GetNumberOfSplinePoints();
	if (NumPoints == 0)
	{
		return GetActorLocation();
	}

	Index = FMath::Clamp(Index, 0, NumPoints - 1);
	return SplinePath->GetLocationAtSplinePoint(Index, ESplineCoordinateSpace::World);
}

int32 AUWPatrolPath::GetNextWaypointIndex(int32 CurrentIndex, bool bReversing) const
{
	const int32 NumPoints = SplinePath ? SplinePath->GetNumberOfSplinePoints() : 0;
	if (NumPoints <= 1)
	{
		return 0;
	}

	switch (LoopMode)
	{
	case EUWPatrolLoopMode::Loop:
		{
			return (CurrentIndex + 1) % NumPoints;
		}

	case EUWPatrolLoopMode::PingPong:
		{
			if (bReversing)
			{
				const int32 NextIndex = CurrentIndex - 1;
				// If we've reached or passed the start, the caller should flip bReversing
				return FMath::Max(NextIndex, 0);
			}
			else
			{
				const int32 NextIndex = CurrentIndex + 1;
				// If we've reached or passed the end, the caller should flip bReversing
				return FMath::Min(NextIndex, NumPoints - 1);
			}
		}

	case EUWPatrolLoopMode::Once:
		{
			if (bReversing)
			{
				return FMath::Max(CurrentIndex - 1, 0);
			}
			else
			{
				return FMath::Min(CurrentIndex + 1, NumPoints - 1);
			}
		}

	default:
		return CurrentIndex;
	}
}

FUWPatrolWaypoint AUWPatrolPath::GetWaypoint(int32 Index) const
{
	if (Waypoints.IsValidIndex(Index))
	{
		return Waypoints[Index];
	}

	return FUWPatrolWaypoint();
}

int32 AUWPatrolPath::GetNumWaypoints() const
{
	return SplinePath ? SplinePath->GetNumberOfSplinePoints() : 0;
}

float AUWPatrolPath::GetPathLength() const
{
	return SplinePath ? SplinePath->GetSplineLength() : 0.0f;
}

#if WITH_EDITOR
void AUWPatrolPath::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	// Sync waypoints array size with spline points
	if (SplinePath)
	{
		const int32 NumPoints = SplinePath->GetNumberOfSplinePoints();
		if (Waypoints.Num() != NumPoints)
		{
			Waypoints.SetNum(NumPoints);
		}
	}
}
#endif
