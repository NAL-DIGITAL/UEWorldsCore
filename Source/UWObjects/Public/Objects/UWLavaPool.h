// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWZone.h"
#include "GameplayTagContainer.h"
#include "UWLavaPool.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWLavaPoolDelegate, AUWLavaPool*, Pool, AActor*, Actor);

/**
 * UWLavaPool - Lethal or high-damage surface zone.
 * Deals massive damage to overlapping actors with optional instant kill.
 * Provides buoyancy force to push actors upward.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWLavaPool : public AUWZone
{
	GENERATED_BODY()

public:
	AUWLavaPool();

	// ========== Components ==========

	/** Niagara VFX for the lava surface */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNiagaraComponent> LavaVFX;

	// ========== Settings ==========

	/** Damage per second dealt to actors in the lava */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LavaPool|Settings", meta = (ClampMin = "0.0"))
	float DamagePerSecond = 100.0f;

	/** If true, actors die instantly on contact */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LavaPool|Settings")
	bool bInstantKill = false;

	/** Upward buoyancy force applied to actors in the lava */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LavaPool|Settings", meta = (ClampMin = "0.0"))
	float BuoyancyForce = 300.0f;

	/** Niagara system for lava VFX */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LavaPool|Settings")
	TObjectPtr<UNiagaraSystem> NiagaraSystem;

	/** Damage type tag for lava damage */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LavaPool|Settings")
	FGameplayTag LavaDamageTag;

	/** Tick rate for damage application (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LavaPool|Settings", meta = (ClampMin = "0.1"))
	float DamageTickInterval = 0.25f;

	// ========== Events ==========

	/** Called when an actor enters the lava */
	UPROPERTY(BlueprintAssignable, Category = "UW LavaPool|Events")
	FUWLavaPoolDelegate OnActorEnteredLava;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Blueprint event when actor enters lava */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW LavaPool|Events", meta = (DisplayName = "On Actor Entered Lava"))
	void K2_OnActorEnteredLava(AActor* Actor);

	/** Blueprint event for splash VFX on entry */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW LavaPool|Events", meta = (DisplayName = "On Lava Splash"))
	void K2_OnLavaSplash(AActor* Actor, FVector Location);

private:
	/** Actors in lava with last damage tick time */
	TMap<TWeakObjectPtr<AActor>, float> ActorsInLava;

	UFUNCTION()
	void HandleActorEntered(AUWZone* Zone, AActor* Actor);

	UFUNCTION()
	void HandleActorExited(AUWZone* Zone, AActor* Actor);

	/** Apply damage and buoyancy to all overlapping actors */
	void ApplyLavaEffects(float DeltaTime);

	/** Deal damage to a single actor */
	void DealDamage(AActor* Actor, float DamageAmount);

	/** Apply buoyancy force to an actor */
	void ApplyBuoyancy(AActor* Actor, float DeltaTime);
};
