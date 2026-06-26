// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWConditionComponent — per-actor active-condition manager.
// See docs/architecture/universal-simulation-architecture.md section 6.5.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "GameplayTagContainer.h"
#include "UWConditionDef.h"
#include "UWConditionComponent.generated.h"

/** Runtime instance of a UUWConditionDef applied to an actor. */
USTRUCT(BlueprintType)
struct UWBIO_API FUWActiveCondition
{
	GENERATED_BODY()

	/** Soft pointer back to the data asset (may be unloaded after a save/load roundtrip). */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Bio|Condition")
	TSoftObjectPtr<UUWConditionDef> Def;

	/** Cached tag for fast HasCondition() / RemoveCondition() lookup. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Bio|Condition")
	FGameplayTag ConditionTag;

	/** Current severity (0..Def->MaxSeverity). */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Bio|Condition")
	float Severity = 0.0f;

	/** Game-time hours elapsed since application. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Bio|Condition")
	float ElapsedHours = 0.0f;

	/** Cached stage index (matches Def->Stages). -1 = below first stage. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Bio|Condition")
	int32 ActiveStageIndex = -1;

	/** Optional body part this condition was applied to. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Bio|Condition")
	FGameplayTag BodyPartTag;
};

UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWBIO_API UUWConditionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWConditionComponent();

	// =========================================================================
	// Mutators
	// =========================================================================

	/**
	 * Apply a new condition (or re-apply, summing severity into the existing entry).
	 * Broadcasts OnConditionAdded and a UW.Event.ConditionApplied gameplay message.
	 */
	UFUNCTION(BlueprintCallable, Category = "Condition")
	void AddCondition(UUWConditionDef* Def, float InitialSeverity = 0.1f, FGameplayTag BodyPart = FGameplayTag());

	/** Remove the first condition matching ConditionTag. No-op if not present. */
	UFUNCTION(BlueprintCallable, Category = "Condition")
	void RemoveCondition(FGameplayTag ConditionTag);

	/** Add or subtract from the current severity of a named condition. */
	UFUNCTION(BlueprintCallable, Category = "Condition")
	void ModifyConditionSeverity(FGameplayTag ConditionTag, float Delta);

	// =========================================================================
	// Queries
	// =========================================================================

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Condition")
	bool HasCondition(FGameplayTag ConditionTag) const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Condition")
	float GetConditionSeverity(FGameplayTag ConditionTag) const;

	/** Copy all active conditions (for UI / inspection). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Condition")
	void GetActiveConditions(TArray<FUWActiveCondition>& OutConditions) const;

	// =========================================================================
	// Tuning
	// =========================================================================

	/**
	 * Game-day duration in seconds of real time. Default 3600s = 1 in-game day per real hour.
	 * SeverityPerDay / SeverityHealPerDay are normalised against this value.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition|Tuning", meta = (ClampMin = "1.0"))
	float GameDayDurationSec = 3600.0f;

	// =========================================================================
	// Delegates
	// =========================================================================

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnConditionAdded, FGameplayTag, ConditionTag, float, Severity);
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnConditionRemoved, FGameplayTag, ConditionTag);
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnStageChanged, FGameplayTag, ConditionTag, int32, OldStage, int32, NewStage);

	UPROPERTY(BlueprintAssignable, Category = "Condition")
	FOnConditionAdded OnConditionAdded;

	UPROPERTY(BlueprintAssignable, Category = "Condition")
	FOnConditionRemoved OnConditionRemoved;

	UPROPERTY(BlueprintAssignable, Category = "Condition")
	FOnStageChanged OnStageChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 1 Hz tick — advances severity, checks stage transitions, removes naturally-healed conditions. */
	void UpdateConditions();

	/** Broadcasts UW.Event.ConditionApplied through UUWGameplayMessageSubsystem. */
	void BroadcastConditionApplied(const FUWActiveCondition& Condition) const;

private:
	/** Replicated array of currently-active conditions. */
	UPROPERTY(Replicated)
	TArray<FUWActiveCondition> ActiveConditions;

	FTimerHandle UpdateTimer;
};
