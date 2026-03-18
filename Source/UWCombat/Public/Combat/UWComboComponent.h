// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Combat/UWComboData.h"
#include "UWComboComponent.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogUWCombo, Log, All);

class UUWComboData;
class UAnimMontage;
class UAnimInstance;

// ========== Delegates ==========

/** Broadcast when a combo step is executed */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnComboStepExecuted, int32, StepIndex, const FUWComboStep&, Step);

/** Broadcast when the full combo chain completes */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnComboCompleted, int32, TotalHits, float, TotalDamage);

/** Broadcast when the combo resets (timeout or manual) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWOnComboReset);

/** Broadcast when the combo branches (to heavy or back) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnComboBranched, bool, bToHeavy);

/**
 * UUWComboComponent -- Manages combo state on a character.
 *
 * Tracks the current position in a combo chain defined by UUWComboData,
 * handles input window timing, branching between light/heavy chains,
 * montage playback, damage calculation with chain bonuses, knockback,
 * and status effect application.
 *
 * Attach to any actor with a skeletal mesh (typically ACharacter) to
 * enable the combo system. Feed input tags via TryAdvanceCombo().
 */
UCLASS(ClassGroup = (UW), meta = (BlueprintSpawnableComponent))
class UWCOMBAT_API UUWComboComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWComboComponent();

	// ========== Configuration ==========

	/** The active combo data asset defining available chains */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combo|Config")
	TObjectPtr<UUWComboData> ActiveComboData;

	/** Base damage value used as the foundation for combo damage calculations */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combo|Config", meta = (ClampMin = "0.0"))
	float BaseDamage = 30.0f;

	// ========== State (Read-Only) ==========

	/** Current step index in the active chain. -1 means no combo active. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Combo|State")
	int32 CurrentStepIndex = -1;

	/** True while a combo chain is in progress */
	UPROPERTY(BlueprintReadOnly, Category = "UW Combo|State")
	bool bInCombo = false;

	/** True when the player has branched into the heavy attack chain */
	UPROPERTY(BlueprintReadOnly, Category = "UW Combo|State")
	bool bInHeavyBranch = false;

	/** True while the input window for the next step is open */
	UPROPERTY(BlueprintReadOnly, Category = "UW Combo|State")
	bool bInputWindowOpen = false;

	/** Consecutive hits landed in the current combo (for scoring) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Combo|State")
	int32 ComboHitCount = 0;

	// ========== Public Functions ==========

	/** Replace the active combo data at runtime */
	UFUNCTION(BlueprintCallable, Category = "UW Combo|Config")
	void SetComboData(UUWComboData* NewComboData);

	/**
	 * Attempt to advance the combo with the given input tag.
	 * If no combo is active, starts at step 0 if the tag matches LightChain[0].
	 * If mid-combo, checks the input window and advances or branches accordingly.
	 * @return true if a combo step was executed.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Combo|Actions")
	bool TryAdvanceCombo(FGameplayTag InputTag);

	/** Reset the combo to idle state */
	UFUNCTION(BlueprintCallable, Category = "UW Combo|Actions")
	void ResetCombo();

	/** Get the current step index (-1 if no combo) */
	UFUNCTION(BlueprintPure, Category = "UW Combo|Query")
	int32 GetCurrentComboStep() const;

	/** True if a combo chain is currently active */
	UFUNCTION(BlueprintPure, Category = "UW Combo|Query")
	bool IsInCombo() const;

	/** True if the input window for the next step is currently open */
	UFUNCTION(BlueprintPure, Category = "UW Combo|Query")
	bool IsInputWindowOpen() const;

	/**
	 * Calculate damage for a given combo step.
	 * BaseDamage * Step.DamageMultiplier * chain bonus (if applicable).
	 */
	UFUNCTION(BlueprintPure, Category = "UW Combo|Query")
	float CalculateCurrentDamage(const FUWComboStep& Step) const;

	// ========== Events ==========

	/** Fires each time a combo step is executed */
	UPROPERTY(BlueprintAssignable, Category = "UW Combo|Events")
	FUWOnComboStepExecuted OnComboStepExecuted;

	/** Fires when the full combo chain is completed */
	UPROPERTY(BlueprintAssignable, Category = "UW Combo|Events")
	FUWOnComboCompleted OnComboCompleted;

	/** Fires when the combo resets */
	UPROPERTY(BlueprintAssignable, Category = "UW Combo|Events")
	FUWOnComboReset OnComboReset;

	/** Fires when the combo branches between light/heavy chains */
	UPROPERTY(BlueprintAssignable, Category = "UW Combo|Events")
	FUWOnComboBranched OnComboBranched;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/**
	 * Execute a single combo step: play montage, calculate damage, apply knockback,
	 * roll status effects, fire delegates.
	 */
	void ExecuteComboStep(const FUWComboStep& Step);

private:
	/** Seconds elapsed since the current step started */
	float TimeSinceLastStep = 0.0f;

	/** World time when the current step began */
	float CurrentStepStartTime = 0.0f;

	/** Accumulated damage across all steps in the current combo */
	float AccumulatedComboDamage = 0.0f;

	/** Whether we have already buffered an input during the current step's window */
	bool bHasBufferedInput = false;

	/** Buffered input tag received during the input window */
	FGameplayTag BufferedInputTag;

	/** Get the active chain (light or heavy) based on current branch state */
	const TArray<FUWComboStep>& GetActiveChain() const;

	/** Get the AnimInstance from the owning actor's skeletal mesh */
	UAnimInstance* GetOwnerAnimInstance() const;

	/** Apply knockback to the target based on the step's knockback settings */
	void ApplyKnockback(const FUWComboStep& Step) const;

	/** Roll and apply the status effect defined in the step, if any */
	void TryApplyStatusEffect(const FUWComboStep& Step) const;

	/** Handle the combo timing logic: open/close windows, reset on timeout */
	void UpdateComboTiming(float DeltaTime);

	/** Complete the combo chain (fires OnComboCompleted) */
	void CompleteCombo();
};
