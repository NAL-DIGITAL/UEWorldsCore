// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Core/UWTypes.h"
#include "UWTrigger.generated.h"

class AUWEvent;
class AUWZone;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTriggerFiredDelegate, AUWTrigger*, Trigger, AActor*, Instigator);

/**
 * UWTrigger - Condition-based trigger primitive.
 * Evaluates conditions and fires events when satisfied.
 * Declarative: describes WHAT should trigger, not HOW.
 */
UCLASS(Blueprintable)
class UEWORLDSCORE_API AUWTrigger : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWTrigger();

	// ========== Conditions ==========

	/** List of conditions to evaluate */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Trigger|Conditions")
	TArray<FUWTriggerConditionDef> Conditions;

	/** If true, ALL conditions must be met (AND). If false, ANY condition triggers (OR) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Trigger|Conditions")
	bool bRequireAllConditions = true;

	// ========== Behavior ==========

	/** How the trigger behaves after firing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Trigger|Behavior")
	EUWTriggerMode Mode = EUWTriggerMode::Repeatable;

	/** Cooldown time between triggers */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Trigger|Behavior", meta = (ClampMin = "0.0", EditCondition = "Mode == EUWTriggerMode::Repeatable"))
	float Cooldown = 0.0f;

	/** Delay before the trigger fires after conditions are met */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Trigger|Behavior", meta = (ClampMin = "0.0"))
	float Delay = 0.0f;

	// ========== Output ==========

	/** Event ID to broadcast when triggered */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Trigger|Output")
	FName OutputEventID;

	/** Linked events to execute when triggered */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Trigger|Output")
	TArray<TSoftObjectPtr<AUWEvent>> LinkedEvents;

	// ========== State ==========

	/** Has this trigger ever fired? */
	UPROPERTY(BlueprintReadOnly, Category = "UW Trigger|State")
	bool bHasTriggered = false;

	/** Is the trigger currently in toggle-on state? */
	UPROPERTY(BlueprintReadOnly, Category = "UW Trigger|State")
	bool bToggleState = false;

	/** Time when the trigger last fired */
	UPROPERTY(BlueprintReadOnly, Category = "UW Trigger|State")
	float LastTriggerTime = -9999.0f;

	/** Get the current trigger count */
	UFUNCTION(BlueprintPure, Category = "UW Trigger|State")
	int32 GetTriggerCount() const { return TriggerCount; }

	/** Check if the trigger can fire (respecting cooldown and mode) */
	UFUNCTION(BlueprintPure, Category = "UW Trigger|State")
	bool CanFire() const;

	/** Check if the trigger is on cooldown */
	UFUNCTION(BlueprintPure, Category = "UW Trigger|State")
	bool IsOnCooldown() const;

	// ========== Events ==========

	/** Called when the trigger fires */
	UPROPERTY(BlueprintAssignable, Category = "UW Trigger|Events")
	FUWTriggerFiredDelegate OnTriggerFired;

	// ========== Manual Control ==========

	/** Manually check and evaluate conditions */
	UFUNCTION(BlueprintCallable, Category = "UW Trigger|Control")
	bool EvaluateConditions(AActor* InstigatorActor = nullptr);

	/** Manually fire the trigger */
	UFUNCTION(BlueprintCallable, Category = "UW Trigger|Control")
	void Fire(AActor* InstigatorActor = nullptr);

	/** Reset the trigger to initial state */
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Called to evaluate a single condition */
	virtual bool EvaluateCondition(const FUWTriggerConditionDef& Condition, AActor* InstigatorActor);

	/** Blueprint event for trigger fired */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Trigger|Events", meta = (DisplayName = "On Trigger Fired"))
	void K2_OnTriggerFired(AActor* TriggerInstigator);

	/** Blueprint-implementable custom condition check */
	UFUNCTION(BlueprintNativeEvent, Category = "UW Trigger|Conditions")
	bool EvaluateCustomCondition(const FUWTriggerConditionDef& Condition, AActor* InstigatorActor);

private:
	/** Total number of times this trigger has fired */
	UPROPERTY()
	int32 TriggerCount = 0;

	/** Actors that have already triggered this (for OncePerActor mode) */
	UPROPERTY()
	TSet<TWeakObjectPtr<AActor>> TriggeredByActors;

	/** Timer handle for delayed trigger */
	FTimerHandle DelayedFireHandle;

	/** Pending instigator for delayed fire */
	TWeakObjectPtr<AActor> PendingInstigator;

	/** Internal fire implementation */
	void Internal_Fire(AActor* InstigatorActor);

	/** Zone event handlers */
	UFUNCTION()
	void OnZoneActorEntered(AUWZone* Zone, AActor* Actor);

	UFUNCTION()
	void OnZoneActorExited(AUWZone* Zone, AActor* Actor);

	/** Subscribe to zone events */
	void SubscribeToZones();

	/** Unsubscribe from zone events */
	void UnsubscribeFromZones();

	/** Cached zone subscriptions */
	TMap<TWeakObjectPtr<AUWZone>, FDelegateHandle> ZoneEnterHandles;
	TMap<TWeakObjectPtr<AUWZone>, FDelegateHandle> ZoneExitHandles;
};
