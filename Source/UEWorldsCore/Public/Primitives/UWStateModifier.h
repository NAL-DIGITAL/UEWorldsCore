// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWStateModifier.generated.h"

UENUM(BlueprintType)
enum class EUWModifierType : uint8
{
	/** Add value to current metric */
	Additive,
	/** Multiply current metric by value */
	Multiplicative,
	/** Override metric with value */
	Override,
	/** Clamp metric between min and max */
	Clamp
};

UENUM(BlueprintType)
enum class EUWStackPolicy : uint8
{
	/** Multiple instances stack their effects */
	Stack,
	/** New instance refreshes duration of existing */
	Refresh,
	/** New instance replaces existing */
	Replace,
	/** New instance is ignored if one exists */
	Ignore
};

UENUM(BlueprintType)
enum class EUWModifierTarget : uint8
{
	/** Affects world state */
	World,
	/** Affects specific actor */
	Actor,
	/** Affects all players */
	AllPlayers,
	/** Affects actors in zone */
	Zone
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWModifierAppliedDelegate, AUWStateModifier*, Modifier, AActor*, Target);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWModifierRemovedDelegate, AUWStateModifier*, Modifier, AActor*, Target);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWModifierTickedDelegate, AUWStateModifier*, Modifier, AActor*, Target, float, DeltaTime);

/**
 * UWStateModifier - Long-term effect primitive.
 * Applies sustained modifications to metrics over time.
 * Examples: Poison, Speed boost, Shield, Regeneration.
 */
UCLASS(Blueprintable)
class UEWORLDSCORE_API AUWStateModifier : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWStateModifier();

	// ========== Target ==========

	/** What this modifier affects */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Modifier|Target")
	EUWModifierTarget TargetType = EUWModifierTarget::Actor;

	/** Metric key to modify */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Modifier|Target")
	FName AffectedMetric;

	/** Zone for Zone target type */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Modifier|Target", meta = (EditCondition = "TargetType == EUWModifierTarget::Zone"))
	TSoftObjectPtr<AActor> TargetZone;

	// ========== Modification ==========

	/** How the modification is applied */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Modifier|Modification")
	EUWModifierType ModifierType = EUWModifierType::Additive;

	/** Value to apply */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Modifier|Modification")
	float Value = 0.0f;

	/** Minimum clamp value (for Clamp type) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Modifier|Modification", meta = (EditCondition = "ModifierType == EUWModifierType::Clamp"))
	float ClampMin = 0.0f;

	/** Maximum clamp value (for Clamp type) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Modifier|Modification", meta = (EditCondition = "ModifierType == EUWModifierType::Clamp"))
	float ClampMax = 100.0f;

	// ========== Duration ==========

	/** Duration of the effect (0 = infinite until removed) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Modifier|Duration", meta = (ClampMin = "0.0"))
	float Duration = 0.0f;

	/** If true, effect is applied periodically */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Modifier|Duration")
	bool bPeriodic = false;

	/** Period between applications (for periodic effects) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Modifier|Duration", meta = (EditCondition = "bPeriodic", ClampMin = "0.01"))
	float Period = 1.0f;

	/** If true, effect is applied immediately when added */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Modifier|Duration")
	bool bApplyOnStart = true;

	// ========== Stacking ==========

	/** How multiple instances of this modifier behave */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Modifier|Stacking")
	EUWStackPolicy StackPolicy = EUWStackPolicy::Stack;

	/** Maximum number of stacks (for Stack policy) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Modifier|Stacking", meta = (EditCondition = "StackPolicy == EUWStackPolicy::Stack", ClampMin = "1"))
	int32 MaxStacks = 1;

	/** Unique identifier for stacking (modifiers with same ID stack together) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Modifier|Stacking")
	FName StackID;

	// ========== State ==========

	/** Get current stack count on target */
	UFUNCTION(BlueprintPure, Category = "UW Modifier|State")
	int32 GetStackCount(AActor* Target) const;

	/** Get remaining duration on target */
	UFUNCTION(BlueprintPure, Category = "UW Modifier|State")
	float GetRemainingDuration(AActor* Target) const;

	/** Check if modifier is active on target */
	UFUNCTION(BlueprintPure, Category = "UW Modifier|State")
	bool IsActiveOn(AActor* Target) const;

	/** Get all targets this modifier is active on */
	UFUNCTION(BlueprintPure, Category = "UW Modifier|State")
	TArray<AActor*> GetActiveTargets() const;

	// ========== Events ==========

	/** Called when modifier is applied to a target */
	UPROPERTY(BlueprintAssignable, Category = "UW Modifier|Events")
	FUWModifierAppliedDelegate OnModifierApplied;

	/** Called when modifier is removed from a target */
	UPROPERTY(BlueprintAssignable, Category = "UW Modifier|Events")
	FUWModifierRemovedDelegate OnModifierRemoved;

	/** Called each tick while modifier is active (for periodic effects) */
	UPROPERTY(BlueprintAssignable, Category = "UW Modifier|Events")
	FUWModifierTickedDelegate OnModifierTicked;

	// ========== Control ==========

	/** Apply modifier to target */
	UFUNCTION(BlueprintCallable, Category = "UW Modifier|Control")
	bool Apply(AActor* Target);

	/** Remove modifier from target */
	UFUNCTION(BlueprintCallable, Category = "UW Modifier|Control")
	bool Remove(AActor* Target);

	/** Remove modifier from all targets */
	UFUNCTION(BlueprintCallable, Category = "UW Modifier|Control")
	void RemoveAll();

	/** Reset the modifier */
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;

	/** Apply the modification to a metric value */
	virtual float ApplyModification(float CurrentValue) const;

	/** Blueprint event for modifier applied */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Modifier|Events", meta = (DisplayName = "On Modifier Applied"))
	void K2_OnModifierApplied(AActor* Target);

	/** Blueprint event for modifier removed */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Modifier|Events", meta = (DisplayName = "On Modifier Removed"))
	void K2_OnModifierRemoved(AActor* Target);

	/** Blueprint event for modifier tick */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Modifier|Events", meta = (DisplayName = "On Modifier Tick"))
	void K2_OnModifierTick(AActor* Target, float DeltaTime);

private:
	/** Active modifier instance data */
	struct FUWModifierInstanceData
	{
		float StartTime = 0.0f;
		float LastTickTime = 0.0f;
		int32 StackCount = 1;
	};

	/** Active modifier instances per target (non-reflected) */
	TMap<TWeakObjectPtr<AActor>, FUWModifierInstanceData> ActiveInstances;

	/** Internal apply implementation */
	void Internal_Apply(AActor* Target);

	/** Internal remove implementation */
	void Internal_Remove(AActor* Target, bool bExpired);

	/** Internal tick for a single target */
	void Internal_Tick(AActor* Target, FUWModifierInstanceData& Instance, float DeltaTime);

	/** Apply the effect value to target */
	void ApplyEffect(AActor* Target);
};
