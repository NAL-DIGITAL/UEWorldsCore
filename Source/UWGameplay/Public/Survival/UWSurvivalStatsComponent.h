// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWSurvivalStatsComponent.generated.h"

/**
 * Types of survival stats tracked by UUWSurvivalStatsComponent.
 */
UENUM(BlueprintType)
enum class EUWSurvivalStatType : uint8
{
	Hunger,
	Thirst,
	Temperature,
	Stamina_Regen,
	Oxygen
};

/**
 * Data for a single survival stat (hunger, thirst, etc.).
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWSurvivalStat
{
	GENERATED_BODY()

	/** Current value of this stat */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival")
	float Current = 100.0f;

	/** Maximum value of this stat */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "1.0"))
	float Max = 100.0f;

	/** Rate of decay per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0.0"))
	float DecayRate = 0.5f;

	/** Value at which the stat is considered critical */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0.0"))
	float CriticalThreshold = 10.0f;

	/** Get the stat as a 0-1 percentage */
	float GetPercent() const
	{
		return (Max > 0.0f) ? FMath::Clamp(Current / Max, 0.0f, 1.0f) : 0.0f;
	}

	/** Is this stat at or below its critical threshold? */
	bool IsCritical() const
	{
		return Current <= CriticalThreshold;
	}
};

// Delegates
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWHungerChangedDelegate, float, NewHunger, float, OldHunger);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWThirstChangedDelegate, float, NewThirst, float, OldThirst);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTemperatureChangedDelegate, float, NewTemp, float, OldTemp);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOxygenChangedDelegate, float, NewOxygen, float, OldOxygen);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWStatCriticalDelegate, EUWSurvivalStatType, StatType);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWStarvationDamageDelegate, float, DamageAmount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWDehydrationDamageDelegate, float, DamageAmount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWDrowningDamageDelegate, float, DamageAmount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWDrowningStateDelegate);

/**
 * Tracks hunger, thirst, and temperature for survival gameplay.
 * Timer-based stat decay; critical states deal damage to the owner.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWSurvivalStatsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWSurvivalStatsComponent();

	// ========== Stats ==========

	/** Hunger stat */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival")
	FUWSurvivalStat Hunger;

	/** Thirst stat */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival")
	FUWSurvivalStat Thirst;

	// ========== Oxygen ==========

	/** Maximum oxygen capacity */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "1.0"))
	float MaxOxygen = 100.0f;

	/** Current oxygen level (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_OxygenCurrent, BlueprintReadOnly, Category = "UW|Survival")
	float CurrentOxygen = 100.0f;

	/** Rate at which oxygen drains per second when underwater (default, can be overridden by water volume) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0.0"))
	float OxygenDrainRate = 2.0f;

	/** Rate at which oxygen recovers per second when above water */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0.0"))
	float OxygenRecoveryRate = 10.0f;

	/** Whether the owner is currently drowning (oxygen = 0) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Survival")
	bool bIsDrowning = false;

	/** Damage per second when drowning (oxygen depleted) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0.0"))
	float DrowningDamageRate = 10.0f;

	// ========== Temperature ==========

	/** Current temperature of the character */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentTemperature, BlueprintReadOnly, Category = "UW|Survival")
	float CurrentTemperature = 20.0f;

	/** Minimum comfortable temperature (below = freezing) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival")
	float ComfortTempMin = 15.0f;

	/** Maximum comfortable temperature (above = overheating) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival")
	float ComfortTempMax = 35.0f;

	/** Absolute minimum temperature */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival")
	float MinTemperature = -50.0f;

	/** Absolute maximum temperature */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival")
	float MaxTemperature = 50.0f;

	// ========== Damage Settings ==========

	/** Whether to apply damage when stats are critical */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival")
	bool bApplyEffectsWhenCritical = true;

	/** Damage per second when starving */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0.0"))
	float HungerDamageRate = 2.0f;

	/** Damage per second when dehydrated */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0.0"))
	float ThirstDamageRate = 3.0f;

	/** Damage per second when at extreme temperatures */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0.0"))
	float TemperatureDamageRate = 1.5f;

	/** Interval between stat update ticks */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0.1"))
	float UpdateInterval = 1.0f;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWHungerChangedDelegate OnHungerChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWThirstChangedDelegate OnThirstChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWTemperatureChangedDelegate OnTemperatureChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWStatCriticalDelegate OnStatCritical;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWOxygenChangedDelegate OnOxygenChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWStarvationDamageDelegate OnStarvationDamage;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWDehydrationDamageDelegate OnDehydrationDamage;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWDrowningDamageDelegate OnDrowningDamage;

	/** Fired when the owner starts drowning (oxygen reached 0) */
	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWDrowningStateDelegate OnDrowningStarted;

	/** Fired when the owner stops drowning (oxygen recovered above 0) */
	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWDrowningStateDelegate OnDrowningEnded;

	// ========== Functions ==========

	/** Modify hunger by Amount (positive = feed, negative = starve) */
	UFUNCTION(BlueprintCallable, Category = "UW|Survival")
	void ModifyHunger(float Amount);

	/** Modify thirst by Amount (positive = hydrate, negative = dehydrate) */
	UFUNCTION(BlueprintCallable, Category = "UW|Survival")
	void ModifyThirst(float Amount);

	/** Set the current temperature directly */
	UFUNCTION(BlueprintCallable, Category = "UW|Survival")
	void SetTemperature(float NewTemperature);

	/** Get current hunger value */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	float GetHunger() const;

	/** Get current thirst value */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	float GetThirst() const;

	/** Get current temperature */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	float GetTemperature() const;

	/** Get hunger as a 0-1 percentage */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	float GetHungerPercent() const;

	/** Get thirst as a 0-1 percentage */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	float GetThirstPercent() const;

	/** Is the owner hungry (below critical threshold)? */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	bool IsHungry() const;

	/** Is the owner thirsty (below critical threshold)? */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	bool IsThirsty() const;

	/** Is the owner freezing (below comfort minimum)? */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	bool IsFreezing() const;

	/** Is the owner overheating (above comfort maximum)? */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	bool IsOverheating() const;

	/** Consume food: restores NutritionValue to hunger */
	UFUNCTION(BlueprintCallable, Category = "UW|Survival")
	void ConsumeFood(float NutritionValue);

	/** Consume water: restores HydrationValue to thirst */
	UFUNCTION(BlueprintCallable, Category = "UW|Survival")
	void ConsumeWater(float HydrationValue);

	/** Drain oxygen by Amount (called by water volume or swimming logic) */
	UFUNCTION(BlueprintCallable, Category = "UW|Survival")
	void DrainOxygen(float Amount);

	/** Recover oxygen by Amount (called when character is above water) */
	UFUNCTION(BlueprintCallable, Category = "UW|Survival")
	void RecoverOxygen(float Amount);

	/** Get current oxygen value */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	float GetOxygen() const;

	/** Get oxygen as a 0-1 percentage */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	float GetOxygenPercent() const;

	/** Is the owner currently drowning (oxygen depleted)? */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	bool IsDrowning() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Replicated hunger/thirst current values */
	UPROPERTY(ReplicatedUsing = OnRep_HungerCurrent)
	float ReplicatedHunger = 100.0f;

	UPROPERTY(ReplicatedUsing = OnRep_ThirstCurrent)
	float ReplicatedThirst = 100.0f;

	/** Timer handle for periodic updates */
	FTimerHandle UpdateTimerHandle;

	/** Periodic update callback */
	void UpdateStats();

	/** Apply damage to the owner actor (searches for health attribute or calls TakeDamage) */
	void ApplyEnvironmentDamage(float DamageAmount);

	/** Whether we have already fired critical events for each stat type this cycle */
	bool bHungerCriticalFired = false;
	bool bThirstCriticalFired = false;
	bool bTemperatureCriticalFired = false;

	UFUNCTION()
	void OnRep_HungerCurrent();

	UFUNCTION()
	void OnRep_ThirstCurrent();

	UFUNCTION()
	void OnRep_CurrentTemperature();

	UFUNCTION()
	void OnRep_OxygenCurrent();

	/** Previous values for client-side change detection */
	float PrevHunger = 100.0f;
	float PrevThirst = 100.0f;
	float PrevTemperature = 20.0f;
	float PrevOxygen = 100.0f;
};
