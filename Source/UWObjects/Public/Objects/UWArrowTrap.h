// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWArrowTrap.generated.h"

class UStaticMeshComponent;
class UArrowComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWArrowTrapFiredDelegate, AUWArrowTrap*, Trap, AActor*, Projectile);

/**
 * UWArrowTrap - Projectile launcher trap primitive.
 * Fires projectiles at a configurable interval and direction.
 * Can fire a limited number of times or indefinitely.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWArrowTrap : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWArrowTrap();

	// ========== Components ==========

	/** Visual mesh for the trap */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> TrapMesh;

	/** Arrow component showing launch direction */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UArrowComponent> LaunchDirectionArrow;

	// ========== Settings ==========

	/** Projectile class to spawn */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ArrowTrap|Settings")
	TSubclassOf<AActor> ProjectileClass;

	/** Interval between shots (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ArrowTrap|Settings", meta = (ClampMin = "0.1"))
	float FireInterval = 2.0f;

	/** Number of shots to fire (-1 = infinite) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ArrowTrap|Settings", meta = (ClampMin = "-1"))
	int32 FireCount = -1;

	/** Projectile speed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ArrowTrap|Settings", meta = (ClampMin = "100.0"))
	float ProjectileSpeed = 2000.0f;

	/** Damage per projectile */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ArrowTrap|Settings", meta = (ClampMin = "0.0"))
	float Damage = 20.0f;

	/** Launch direction (local space, defaults to forward) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ArrowTrap|Settings")
	FVector LaunchDirection = FVector::ForwardVector;

	/** If true, starts firing automatically on BeginPlay */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ArrowTrap|Settings")
	bool bAutoStart = false;

	// ========== State ==========

	/** Number of projectiles fired so far */
	UPROPERTY(BlueprintReadOnly, Category = "UW ArrowTrap|State", Replicated)
	int32 FiredCount = 0;

	/** Is the trap currently firing? */
	UPROPERTY(BlueprintReadOnly, Category = "UW ArrowTrap|State", ReplicatedUsing = OnRep_IsFiring)
	bool bIsFiring = false;

	/** Is the trap firing? */
	UFUNCTION(BlueprintPure, Category = "UW ArrowTrap|State")
	bool IsFiring() const { return bIsFiring; }

	// ========== Events ==========

	/** Called when a projectile is fired */
	UPROPERTY(BlueprintAssignable, Category = "UW ArrowTrap|Events")
	FUWArrowTrapFiredDelegate OnProjectileFired;

	// ========== Control ==========

	/** Start firing */
	UFUNCTION(BlueprintCallable, Category = "UW ArrowTrap|Control")
	void StartFiring();

	/** Stop firing */
	UFUNCTION(BlueprintCallable, Category = "UW ArrowTrap|Control")
	void StopFiring();

	/** Fire a single projectile */
	UFUNCTION(BlueprintCallable, Category = "UW ArrowTrap|Control")
	AActor* FireOnce();

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event when projectile fires */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW ArrowTrap|Events", meta = (DisplayName = "On Projectile Fired"))
	void K2_OnProjectileFired(AActor* Projectile);

	UFUNCTION()
	void OnRep_IsFiring();

private:
	/** Timer handle for firing interval */
	FTimerHandle FireTimerHandle;

	/** Handle fire timer */
	void HandleFireTimer();

	/** Spawn and launch a projectile, return the spawned actor */
	AActor* SpawnProjectile();
};
