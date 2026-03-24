// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWZone.h"
#include "GameplayTagContainer.h"
#include "UWPoisonCloud.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPoisonCloudDelegate, AUWPoisonCloud*, Cloud, AActor*, Actor);

/**
 * UWPoisonCloud - Area damage-over-time zone with visual Niagara effect.
 * Deals periodic poison damage to overlapping actors and applies a poison tag.
 * Can have a limited duration or be permanent.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWPoisonCloud : public AUWZone
{
	GENERATED_BODY()

public:
	AUWPoisonCloud();

	// ========== Components ==========

	/** Niagara VFX for the poison cloud */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNiagaraComponent> CloudVFX;

	// ========== Settings ==========

	/** Damage per second dealt to actors in the cloud */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PoisonCloud|Settings", meta = (ClampMin = "0.0"))
	float DamagePerSecond = 10.0f;

	/** Duration of the cloud in seconds (0 = permanent) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PoisonCloud|Settings", meta = (ClampMin = "0.0"))
	float Duration = 0.0f;

	/** Niagara system to use for the cloud visual */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PoisonCloud|Settings")
	TObjectPtr<UNiagaraSystem> NiagaraSystem;

	/** Gameplay tag to apply to poisoned actors */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PoisonCloud|Settings")
	FGameplayTag PoisonTag;

	/** Tick rate for damage application (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW PoisonCloud|Settings", meta = (ClampMin = "0.1"))
	float DamageTickInterval = 0.5f;

	// ========== State ==========

	/** Remaining duration (0 when permanent or expired) */
	UPROPERTY(BlueprintReadOnly, Category = "UW PoisonCloud|State", Replicated)
	float RemainingDuration = 0.0f;

	/** Is the cloud still active? */
	UFUNCTION(BlueprintPure, Category = "UW PoisonCloud|State")
	bool IsCloudActive() const;

	// ========== Events ==========

	/** Called when an actor starts taking poison damage */
	UPROPERTY(BlueprintAssignable, Category = "UW PoisonCloud|Events")
	FUWPoisonCloudDelegate OnActorPoisoned;

	/** Called when the cloud expires */
	UPROPERTY(BlueprintAssignable, Category = "UW PoisonCloud|Events")
	FUWPoisonCloudDelegate OnCloudExpired;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event when actor enters cloud */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW PoisonCloud|Events", meta = (DisplayName = "On Actor Poisoned"))
	void K2_OnActorPoisoned(AActor* Actor);

	/** Blueprint event when cloud expires */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW PoisonCloud|Events", meta = (DisplayName = "On Cloud Expired"))
	void K2_OnCloudExpired();

private:
	/** Actors currently being damaged and time of last damage tick */
	TMap<TWeakObjectPtr<AActor>, float> DamagedActors;

	/** Has the cloud expired? */
	bool bExpired = false;

	/** Called when an actor enters the zone */
	UFUNCTION()
	void HandleActorEntered(AUWZone* Zone, AActor* Actor);

	/** Called when an actor exits the zone */
	UFUNCTION()
	void HandleActorExited(AUWZone* Zone, AActor* Actor);

	/** Apply tick damage to all overlapping actors */
	void ApplyDamageTick(float DeltaTime);

	/** Expire the cloud */
	void ExpireCloud();
};
