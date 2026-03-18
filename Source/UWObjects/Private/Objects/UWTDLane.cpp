// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWTDLane.h"
#include "Components/SplineComponent.h"
#include "UWObjects.h"

DEFINE_LOG_CATEGORY(LogUWTD);

AUWTDLane::AUWTDLane()
{
	PrimaryActorTick.bCanEverTick = false;

	LanePath = CreateDefaultSubobject<USplineComponent>(TEXT("LanePath"));
	RootComponent = LanePath;
	LanePath->SetClosedLoop(false);
}

FVector AUWTDLane::GetLocationAtDistance(float Distance) const
{
	if (!LanePath)
	{
		return GetActorLocation();
	}

	return LanePath->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
}

FRotator AUWTDLane::GetRotationAtDistance(float Distance) const
{
	if (!LanePath)
	{
		return GetActorRotation();
	}

	return LanePath->GetRotationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
}

float AUWTDLane::GetLaneLength() const
{
	return LanePath ? LanePath->GetSplineLength() : 0.0f;
}

FVector AUWTDLane::GetStartLocation() const
{
	if (!LanePath || LanePath->GetNumberOfSplinePoints() == 0)
	{
		return GetActorLocation();
	}

	return LanePath->GetLocationAtSplinePoint(0, ESplineCoordinateSpace::World);
}

FVector AUWTDLane::GetEndLocation() const
{
	if (!LanePath || LanePath->GetNumberOfSplinePoints() == 0)
	{
		return GetActorLocation();
	}

	return LanePath->GetLocationAtDistanceAlongSpline(LanePath->GetSplineLength(), ESplineCoordinateSpace::World);
}

bool AUWTDLane::IsAtEnd(float Distance) const
{
	const float LaneLength = GetLaneLength();
	if (LaneLength <= 0.0f)
	{
		return true;
	}

	static constexpr float EndThreshold = 50.0f;
	return Distance >= (LaneLength - EndThreshold);
}
