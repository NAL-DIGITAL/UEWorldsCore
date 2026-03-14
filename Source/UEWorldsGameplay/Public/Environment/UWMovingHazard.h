// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "GameplayTagContainer.h"
#include "UWMovingHazard.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class USplineComponent;

UENUM(BlueprintType)
enum class EUWMovingHazardMode : uint8
{
	/** Moves between waypoints, reversing at endpoints */
	PingPong   UMETA(DisplayName = "Ping-Pong"),
	/** Moves between waypoints in a continuous loop */
	Loop       UMETA(DisplayName = "Loop"),
	/** Rotates in place continuously */
	Rotate     UMETA(DisplayName = "Rotate"),
	/** Swings back and forth like a pendulum */
	Pendulum   UMETA(DisplayName = "Pendulum")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWMovingHazardContactDelegate, AUWMovingHazard*, Hazard, AActor*, Actor, float, DamageDealt);

/**
 * UWMovingHazard - A hazard that moves along a path (spinning blade, swinging pendulum, etc.).
 * Combines movement patterns with contact damage and knockback.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWMovingHazard : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWMovingHazard();

	// ========== Components ==========

	/** Root scene component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> PivotRoot;

	/** Visual mesh for the hazard (blade, pendulum, etc.) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> HazardMesh;

	/** Damage collision zone */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> DamageZone;

	/** Optional spline path for PingPong/Loop modes */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USplineComponent> SplinePath;

	// ========== Movement ==========

	/** Movement mode for the hazard */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|MovingHazard|Movement")
	EUWMovingHazardMode MovementMode = EUWMovingHazardMode::PingPong;

	/** Movement speed in units per second (for PingPong/Loop modes) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|MovingHazard|Movement", meta = (ClampMin = "0.0"))
	float MoveSpeed = 200.0f;

	/** Rotation speed in degrees per second (for Rotate mode) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|MovingHazard|Movement", meta = (ClampMin = "0.0"))
	float RotationSpeed = 180.0f;

	/** Maximum swing angle in degrees (for Pendulum mode) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|MovingHazard|Movement", meta = (ClampMin = "1.0", ClampMax = "180.0"))
	float PendulumAngle = 90.0f;

	/** Waypoints for PingPong/Loop modes (relative to actor) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|MovingHazard|Movement", meta = (MakeEditWidget = true))
	TArray<FVector> Waypoints;

	// ========== Damage ==========

	/** Damage dealt on contact */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|MovingHazard|Damage", meta = (ClampMin = "0.0"))
	float ContactDamage = 50.0f;

	/** Knockback force applied on contact */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|MovingHazard|Damage", meta = (ClampMin = "0.0"))
	float KnockbackForce = 1000.0f;

	/** Damage type gameplay tag */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|MovingHazard|Damage")
	FGameplayTag DamageType;

	/** Per-actor cooldown between damage applications */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|MovingHazard|Damage", meta = (ClampMin = "0.0"))
	float DamageCooldown = 1.0f;

	// ========== Events ==========

	/** Fired when an actor is hit by the hazard */
	UPROPERTY(BlueprintAssignable, Category = "UW Environment|MovingHazard|Events")
	FUWMovingHazardContactDelegate OnContactDamage;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Blueprint event when an actor is hit */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Environment|MovingHazard|Events", meta = (DisplayName = "On Contact Damage"))
	void K2_OnContactDamage(AActor* HitActor, float DamageDealt);

private:
	/** Per-actor last damage timestamp */
	TMap<TWeakObjectPtr<AActor>, float> LastDamageTime;

	/** Current waypoint target index */
	int32 CurrentWaypointIndex = 0;

	/** Movement direction multiplier (1 or -1 for PingPong) */
	int32 MoveDirection = 1;

	/** Current pendulum angle in radians */
	float CurrentPendulumAngle = 0.0f;

	/** Pendulum angular velocity */
	float PendulumVelocity = 0.0f;

	/** Accumulated rotation for Rotate mode */
	float AccumulatedRotation = 0.0f;

	/** Progress along spline (0-1) */
	float SplineProgress = 0.0f;

	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/** Try to apply contact damage to an actor */
	void TryApplyContactDamage(AActor* TargetActor);

	/** Apply knockback to an actor */
	void ApplyKnockback(AActor* TargetActor) const;

	/** Update movement for PingPong/Loop using waypoints */
	void UpdateWaypointMovement(float DeltaTime);

	/** Update movement for Rotate mode */
	void UpdateRotation(float DeltaTime);

	/** Update movement for Pendulum mode */
	void UpdatePendulum(float DeltaTime);

	/** Get world location of a waypoint */
	FVector GetWaypointWorldLocation(int32 Index) const;
};
