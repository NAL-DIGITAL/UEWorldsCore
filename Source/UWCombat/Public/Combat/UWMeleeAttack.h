// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWMeleeAttack.generated.h"

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWOnMeleeHit, AActor*, HitActor, const FHitResult&, HitResult, int32, ComboIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FUWOnMeleeDamageDealt, AActor*, DamagedActor, float, DamageAmount, const FGameplayTag&, DamageType, AActor*, Instigator);

/**
 * UWMeleeAttack - Melee combat component for melee-focused characters.
 * Performs sphere sweeps, tracks combo state, and applies damage
 * through the IUWDamageable interface.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWCOMBAT_API UUWMeleeAttack : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWMeleeAttack();

	// ========== Melee Properties ==========

	/** How far the sweep extends from the owner (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Melee", meta = (ClampMin = "0.0"))
	float AttackRange = 200.0f;

	/** Radius of the sphere sweep (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Melee", meta = (ClampMin = "0.0"))
	float AttackRadius = 50.0f;

	/** Base damage per swing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Melee", meta = (ClampMin = "0.0"))
	float Damage = 30.0f;

	/** Maximum attacks per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Melee", meta = (ClampMin = "0.01"))
	float AttackRate = 2.0f;

	/** Impulse applied to hit actors along the swing direction */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Melee", meta = (ClampMin = "0.0"))
	float KnockbackForce = 500.0f;

	/** Damage type tag applied by melee swings */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Melee")
	FGameplayTag DamageType;

	/** Maximum number of hits in a combo chain */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Combo", meta = (ClampMin = "1"))
	int32 ComboMaxCount = 3;

	/** Time in seconds after the last swing before the combo resets */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Combo", meta = (ClampMin = "0.0"))
	float ComboResetTime = 1.0f;

	/** Per-combo-hit damage multipliers. Index corresponds to ComboIndex (0-based).
	 *  If fewer entries than ComboMaxCount, remaining hits use 1.0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Combo")
	TArray<float> ComboDamageMultipliers;

	// ========== Public Functions ==========

	/** Start a melee attack. Respects attack rate cooldown. */
	UFUNCTION(BlueprintCallable, Category = "UW Combat|Melee")
	void StartAttack();

	/** Get the current combo index (0-based, wraps at ComboMaxCount). */
	UFUNCTION(BlueprintPure, Category = "UW Combat|Melee")
	int32 GetComboCount() const { return CurrentComboIndex; }

	/** Manually reset the combo chain to 0. */
	UFUNCTION(BlueprintCallable, Category = "UW Combat|Melee")
	void ResetCombo();

	// ========== Events ==========

	/** Broadcast each time a melee swing hits an actor */
	UPROPERTY(BlueprintAssignable, Category = "UW Combat|Events")
	FUWOnMeleeHit OnMeleeHit;

	/** Broadcast when melee damage is successfully applied to an actor */
	UPROPERTY(BlueprintAssignable, Category = "UW Combat|Events")
	FUWOnMeleeDamageDealt OnDamageDealt;

	/** Blueprint override for melee hit logic */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Combat|Events", meta = (DisplayName = "On Melee Hit"))
	void K2_OnMeleeHit(AActor* HitActor, const FHitResult& HitResult);

protected:
	virtual void BeginPlay() override;

	/** Perform the actual sphere sweep and damage application */
	void PerformSwing();

	/** Timer callback that resets the combo after ComboResetTime */
	void OnComboResetTimer();

private:
	/** Current combo index (0-based) */
	int32 CurrentComboIndex = 0;

	/** World time of the last attack */
	float LastAttackTime = 0.0f;

	/** Timer handle for combo reset */
	FTimerHandle ComboResetTimerHandle;

	/** Get the damage multiplier for the current combo index */
	float GetCurrentComboDamageMultiplier() const;
};
