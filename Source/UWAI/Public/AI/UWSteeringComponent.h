// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWSteeringTypes.h"
#include "UWSteeringComponent.generated.h"

class UUWNPCLocomotionConfig;

/**
 * UWSteeringComponent — autonomous steering for flying and hybrid NPCs.
 *
 * Uses Craig Reynolds steering behaviors: Seek, Flee, Arrive, Wander,
 * Pursue, Evade, ObstacleAvoidance, AltitudeKeep, LeaderFollow.
 *
 * ComputeSteeringForce is static so Mass-layer processors can reuse
 * the exact same vector math without instantiating a component.
 *
 * Ground NPCs don't use this — they navigate via CharacterMovementComponent + NavMesh.
 */
UCLASS(ClassGroup = (UW), meta = (BlueprintSpawnableComponent))
class UWAI_API UUWSteeringComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWSteeringComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;

	/** Add a steering behavior */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Steering")
	void AddBehavior(const FUWSteeringWeight& Behavior);

	/** Remove all behaviors of a specific type */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Steering")
	void RemoveBehavior(EUWSteeringBehavior Type);

	/** Clear all active behaviors */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Steering")
	void ClearBehaviors();

	/** Initialize from LocomotionConfig DataAsset */
	void InitFromConfig(const UUWNPCLocomotionConfig* Config);

	/** Current velocity (public for AI controller reads) */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Steering")
	FVector GetSteeringVelocity() const { return Velocity; }

	/**
	 * Compute aggregate steering force — pure vector math, no side effects.
	 * Static so MassEntity processors can call it without a component instance.
	 */
	static FVector ComputeSteeringForce(
		const TArray<FUWSteeringWeight>& Behaviors,
		const FVector& CurrentVelocity,
		const FVector& CurrentLocation,
		float MaxSpeed, float MaxForce,
		UWorld* World, int32 AvoidanceRays,
		FRandomStream& Rng);

	UPROPERTY(EditAnywhere, Category = "UW|AI|Steering")
	float MaxSpeed = 600.0f;

	UPROPERTY(EditAnywhere, Category = "UW|AI|Steering")
	float MaxForce = 300.0f;

	UPROPERTY(EditAnywhere, Category = "UW|AI|Steering")
	float Mass = 1.0f;

	UPROPERTY(EditAnywhere, Category = "UW|AI|Steering")
	float BankingFactor = 0.0f;

	UPROPERTY(EditAnywhere, Category = "UW|AI|Steering")
	int32 AvoidanceRays = 5;

	/** Multiplier for obstacle avoidance force intensity. */
	UPROPERTY(EditAnywhere, Category = "UW|AI|Steering", meta = (ClampMin = "10.0"))
	float AvoidanceStrength = 500.0f;

private:
	TArray<FUWSteeringWeight> ActiveBehaviors;
	FVector Velocity = FVector::ZeroVector;
	FRandomStream SteeringRng;

	// Individual behavior calculations (static for Mass-layer reuse)
	static FVector CalcSeek(const FVector& Location, const FVector& Target, float InMaxSpeed);
	static FVector CalcFlee(const FVector& Location, const FVector& Threat, float InMaxSpeed);
	static FVector CalcArrive(const FVector& Location, const FVector& Target, float InMaxSpeed, float SlowRadius);
	static FVector CalcWander(const FVector& Forward, float Jitter, float Radius, FRandomStream& Rng);
	static FVector CalcPursue(const FVector& Location, const FVector& TargetLocation,
	                          const FVector& TargetVelocity, float InMaxSpeed);
	static FVector CalcEvade(const FVector& Location, const FVector& ThreatLocation,
	                         const FVector& ThreatVelocity, float InMaxSpeed);
	static FVector CalcObstacleAvoidance(const FVector& Location, const FVector& Forward,
	                                      float Speed, int32 NumRays, UWorld* World,
	                                      float InAvoidanceStrength = 500.0f);
	static FVector CalcAltitudeKeep(const FVector& Location, float MinAlt, float MaxAlt, UWorld* World);
	static FVector CalcLeaderFollow(const FVector& Location, const FVector& LeaderLocation,
	                                 const FVector& Offset, float InMaxSpeed);
};
