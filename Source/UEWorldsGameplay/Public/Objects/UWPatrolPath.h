// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "UWPatrolPath.generated.h"

class USplineComponent;

USTRUCT(BlueprintType)
struct FUWPatrolWaypoint
{
	GENERATED_BODY()

	/** Time to wait at this waypoint before moving to the next */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waypoint", meta = (ClampMin = "0.0"))
	float WaitTime = 0.0f;

	/** Speed multiplier at this waypoint (1.0 = normal speed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waypoint", meta = (ClampMin = "0.1"))
	float SpeedMultiplier = 1.0f;

	/** Gameplay action to perform at this waypoint */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waypoint")
	FGameplayTag ActionAtWaypoint;
};

UENUM(BlueprintType)
enum class EUWPatrolLoopMode : uint8
{
	/** Loop back to start after reaching the last waypoint */
	Loop,
	/** Reverse direction at each end */
	PingPong,
	/** Play once and stop at the last waypoint */
	Once
};

/**
 * UWPatrolPath - Spline-based patrol path for AI navigation.
 * Defines a series of waypoints along a spline with per-waypoint settings
 * for wait times, speed, and gameplay actions.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWPatrolPath : public AActor
{
	GENERATED_BODY()

public:
	AUWPatrolPath();

	// ========== Components ==========

	/** Spline component defining the path */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USplineComponent> SplinePath;

	// ========== Path Settings ==========

	/** Waypoint configuration for each spline point */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PatrolPath|Waypoints")
	TArray<FUWPatrolWaypoint> Waypoints;

	/** How the path loops */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PatrolPath|Settings")
	EUWPatrolLoopMode LoopMode = EUWPatrolLoopMode::Loop;

	// ========== Queries ==========

	/** Get world location for a waypoint index */
	UFUNCTION(BlueprintPure, Category = "UW PatrolPath")
	FVector GetWaypointLocation(int32 Index) const;

	/** Get next waypoint index respecting the loop mode */
	UFUNCTION(BlueprintPure, Category = "UW PatrolPath")
	int32 GetNextWaypointIndex(int32 CurrentIndex, bool bReversing) const;

	/** Get the waypoint data for a given index */
	UFUNCTION(BlueprintPure, Category = "UW PatrolPath")
	FUWPatrolWaypoint GetWaypoint(int32 Index) const;

	/** Get total number of waypoints */
	UFUNCTION(BlueprintPure, Category = "UW PatrolPath")
	int32 GetNumWaypoints() const;

	/** Get the spline length */
	UFUNCTION(BlueprintPure, Category = "UW PatrolPath")
	float GetPathLength() const;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
