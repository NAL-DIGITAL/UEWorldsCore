// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWZone.h"
#include "GameplayTagContainer.h"
#include "UWFireTrap.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWFireTrapDelegate, AUWFireTrap*, Trap, AActor*, Actor);

/**
 * UWFireTrap - Fire hazard zone primitive.
 * Deals damage-over-time to overlapping actors and applies a burn DOT
 * that continues for a duration after leaving the zone.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWFireTrap : public AUWZone
{
	GENERATED_BODY()

public:
	AUWFireTrap();

	// ========== Components ==========

	/** Niagara VFX for the fire */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNiagaraComponent> FireVFX;

	// ========== Settings ==========

	/** Damage per second dealt to actors in the fire */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FireTrap|Settings", meta = (ClampMin = "0.0"))
	float DamagePerSecond = 15.0f;

	/** Duration of burn DOT after leaving the zone (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FireTrap|Settings", meta = (ClampMin = "0.0"))
	float BurnDuration = 3.0f;

	/** Burn DOT damage per second (while burning outside the zone) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FireTrap|Settings", meta = (ClampMin = "0.0"))
	float BurnDamagePerSecond = 5.0f;

	/** Niagara system to use for the fire visual */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FireTrap|Settings")
	TObjectPtr<UNiagaraSystem> NiagaraSystem;

	/** Damage type tag for fire damage */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FireTrap|Settings")
	FGameplayTag FireDamageTag;

	/** Tick rate for damage application (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW FireTrap|Settings", meta = (ClampMin = "0.1"))
	float DamageTickInterval = 0.5f;

	// ========== Events ==========

	/** Called when an actor starts burning */
	UPROPERTY(BlueprintAssignable, Category = "UW FireTrap|Events")
	FUWFireTrapDelegate OnActorIgnited;

	/** Called when an actor's burn ends */
	UPROPERTY(BlueprintAssignable, Category = "UW FireTrap|Events")
	FUWFireTrapDelegate OnActorBurnEnded;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Blueprint event when actor ignites */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW FireTrap|Events", meta = (DisplayName = "On Actor Ignited"))
	void K2_OnActorIgnited(AActor* Actor);

	/** Blueprint event when burn ends */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW FireTrap|Events", meta = (DisplayName = "On Actor Burn Ended"))
	void K2_OnActorBurnEnded(AActor* Actor);

private:
	/** Tracking actors in the zone with last damage tick time */
	TMap<TWeakObjectPtr<AActor>, float> InZoneActors;

	/** Tracking burning actors (outside zone) with remaining burn time */
	struct FBurnState
	{
		float RemainingTime = 0.0f;
		float LastTickTime = 0.0f;
	};
	TMap<TWeakObjectPtr<AActor>, FBurnState> BurningActors;

	UFUNCTION()
	void HandleActorEntered(AUWZone* Zone, AActor* Actor);

	UFUNCTION()
	void HandleActorExited(AUWZone* Zone, AActor* Actor);

	/** Apply damage to actors inside the zone */
	void ApplyZoneDamage(float DeltaTime);

	/** Update burn DOT for actors that have left the zone */
	void UpdateBurnDOT(float DeltaTime);

	/** Apply damage to a single actor */
	void DealDamage(AActor* Actor, float DamageAmount);
};
