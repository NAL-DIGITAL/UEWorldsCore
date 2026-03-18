// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWSteeringTypes.generated.h"

/** Individual steering behavior type. */
UENUM(BlueprintType)
enum class EUWSteeringBehavior : uint8
{
	Seek              UMETA(DisplayName = "Seek"),
	Flee              UMETA(DisplayName = "Flee"),
	Arrive            UMETA(DisplayName = "Arrive"),
	Wander            UMETA(DisplayName = "Wander"),
	Pursue            UMETA(DisplayName = "Pursue"),
	Evade             UMETA(DisplayName = "Evade"),
	ObstacleAvoidance UMETA(DisplayName = "Obstacle Avoidance"),
	AltitudeKeep      UMETA(DisplayName = "Altitude Keep"),
	LeaderFollow      UMETA(DisplayName = "Leader Follow")
};

/**
 * FUWSteeringWeight — a single active steering behavior with parameters.
 *
 * Multiple behaviors are blended by weight in UWSteeringComponent.
 * Obstacle avoidance gets priority truncation (always applied first).
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWSteeringWeight
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering")
	EUWSteeringBehavior Behavior = EUWSteeringBehavior::Seek;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering")
	float Weight = 1.0f;

	/** Target location for Seek/Flee/Arrive */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering")
	FVector TargetLocation = FVector::ZeroVector;

	/** Target actor for Pursue/Evade (uses actor's velocity for prediction) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering")
	TWeakObjectPtr<AActor> TargetActor;

	/** Arrive: distance at which to start slowing down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering")
	float ArriveSlowRadius = 200.0f;

	/** Wander: jitter amount per tick */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering")
	float WanderJitter = 80.0f;

	/** Wander: circle radius for target projection */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering")
	float WanderRadius = 200.0f;

	/** AltitudeKeep: minimum altitude above ground */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering")
	float AltitudeMin = 300.0f;

	/** AltitudeKeep: maximum altitude above ground */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering")
	float AltitudeMax = 800.0f;

	/** LeaderFollow: offset from leader position */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering")
	FVector LeaderOffset = FVector::ZeroVector;
};
