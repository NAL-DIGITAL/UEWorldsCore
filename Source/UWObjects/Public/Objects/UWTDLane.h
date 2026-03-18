// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UWTDLane.generated.h"

class USplineComponent;

DECLARE_LOG_CATEGORY_EXTERN(LogUWTD, Log, All);

/**
 * AUWTDLane - Spline-based path that Tower Defense enemies follow.
 * Place in a level and edit the spline to define the enemy path from spawn to base.
 * Multiple lanes can coexist for multi-lane TD maps.
 */
UCLASS(BlueprintType, Blueprintable)
class UWOBJECTS_API AUWTDLane : public AActor
{
	GENERATED_BODY()

public:
	AUWTDLane();

	// ========== Components ==========

	/** Spline component defining the lane path */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USplineComponent> LanePath;

	// ========== Lane Settings ==========

	/** Index for multi-lane maps (0-based) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW TDLane|Settings")
	int32 LaneIndex = 0;

	/** Default movement speed for enemies on this lane (units/sec) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW TDLane|Settings", meta = (ClampMin = "10.0"))
	float DefaultMoveSpeed = 400.0f;

	// ========== Queries ==========

	/** Get world-space location at a given distance along the spline */
	UFUNCTION(BlueprintPure, Category = "UW TDLane")
	FVector GetLocationAtDistance(float Distance) const;

	/** Get world-space rotation at a given distance along the spline */
	UFUNCTION(BlueprintPure, Category = "UW TDLane")
	FRotator GetRotationAtDistance(float Distance) const;

	/** Get total spline length */
	UFUNCTION(BlueprintPure, Category = "UW TDLane")
	float GetLaneLength() const;

	/** Get the start location of the lane */
	UFUNCTION(BlueprintPure, Category = "UW TDLane")
	FVector GetStartLocation() const;

	/** Get the end location of the lane (the base/exit point) */
	UFUNCTION(BlueprintPure, Category = "UW TDLane")
	FVector GetEndLocation() const;

	/** Check if a given distance is at or past the end of the lane (within threshold) */
	UFUNCTION(BlueprintPure, Category = "UW TDLane")
	bool IsAtEnd(float Distance) const;
};
