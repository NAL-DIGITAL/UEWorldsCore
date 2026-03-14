// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "GameplayTagContainer.h"
#include "UWHazardVolume.generated.h"

class UBoxComponent;
class UNiagaraComponent;

UENUM(BlueprintType)
enum class EUWHazardType : uint8
{
	Fire     UMETA(DisplayName = "Fire"),
	Poison   UMETA(DisplayName = "Poison"),
	Electric UMETA(DisplayName = "Electric"),
	Ice      UMETA(DisplayName = "Ice"),
	Lava     UMETA(DisplayName = "Lava"),
	Spikes   UMETA(DisplayName = "Spikes"),
	Acid     UMETA(DisplayName = "Acid"),
	Void     UMETA(DisplayName = "Void (Instant Kill)"),
	Custom   UMETA(DisplayName = "Custom")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWHazardActorDelegate, AUWHazardVolume*, Hazard, AActor*, Actor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWHazardDamageDelegate, AUWHazardVolume*, Hazard, AActor*, Actor, float, DamageDealt);

/**
 * UWHazardVolume - Environmental hazard that damages actors inside its volume.
 * Supports multiple hazard types, periodic damage, entry damage, slow effects,
 * and instant-kill zones. Uses the signal system for connected primitives.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWHazardVolume : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWHazardVolume();

	// ========== Components ==========

	/** Collision box for hazard detection */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> HazardBox;

	/** VFX component (fire, poison gas, etc.) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNiagaraComponent> HazardVFX;

	// ========== Configuration ==========

	/** Type of hazard */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Hazard")
	EUWHazardType HazardType = EUWHazardType::Fire;

	/** Damage dealt per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Hazard", meta = (ClampMin = "0.0"))
	float DamagePerSecond = 10.0f;

	/** Interval between damage ticks in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Hazard", meta = (ClampMin = "0.05"))
	float DamageInterval = 0.5f;

	/** Gameplay tag for damage type (auto-set from HazardType but overridable) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Hazard")
	FGameplayTag DamageTag;

	/** Movement speed multiplier while inside (1.0 = no slow, 0.5 = half speed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Hazard", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float SlowMultiplier = 1.0f;

	/** If true, actors die instantly on entering the volume */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Hazard")
	bool bInstantKill = false;

	/** If true, damage is applied immediately on entry */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Hazard")
	bool bDamageOnEnter = true;

	/** One-time damage applied on entry (in addition to periodic) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|Hazard", meta = (ClampMin = "0.0"))
	float EntryDamage = 0.0f;

	// ========== Events ==========

	/** Fired when an actor enters the hazard */
	UPROPERTY(BlueprintAssignable, Category = "UW Environment|Hazard|Events")
	FUWHazardActorDelegate OnActorEnteredHazard;

	/** Fired when an actor takes damage inside the hazard */
	UPROPERTY(BlueprintAssignable, Category = "UW Environment|Hazard|Events")
	FUWHazardDamageDelegate OnActorDamagedInHazard;

	// ========== Functions ==========

	/** Get all actors currently inside the hazard */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Hazard")
	TArray<AActor*> GetActorsInHazard() const;

	/** Get the number of actors inside the hazard */
	UFUNCTION(BlueprintPure, Category = "UW Environment|Hazard")
	int32 GetActorCount() const { return DamageTimers.Num(); }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Blueprint event when an actor enters the hazard */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Environment|Hazard|Events", meta = (DisplayName = "On Actor Entered Hazard"))
	void K2_OnActorEnteredHazard(AActor* Actor);

	/** Blueprint event when an actor takes damage */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Environment|Hazard|Events", meta = (DisplayName = "On Actor Damaged"))
	void K2_OnActorDamaged(AActor* Actor, float DamageDealt);

private:
	/** Per-actor damage timer handles */
	UPROPERTY()
	TMap<TWeakObjectPtr<AActor>, FTimerHandle> DamageTimers;

	/** Per-actor original walk speed (for restoring after slow) */
	TMap<TWeakObjectPtr<AActor>, float> OriginalSpeeds;

	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	/** Apply damage to an actor */
	void ApplyDamageToActor(AActor* TargetActor);

	/** Apply slow effect to actor */
	void ApplySlowToActor(AActor* TargetActor);

	/** Remove slow effect from actor */
	void RemoveSlowFromActor(AActor* TargetActor);

	/** Get the gameplay tag for the current hazard type */
	FGameplayTag GetDamageTagForHazardType() const;

	/** Clear all active damage timers */
	void ClearAllTimers();
};
