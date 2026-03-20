// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AttributeSet.h"
#include "UWAttributeSyncBridge.generated.h"

struct FOnAttributeChangeData;
class AUWCharacter;
class UAbilitySystemComponent;

/**
 * UUWAttributeSyncBridge -- one-way sync from GAS AttributeSets to UW Metrics.
 *
 * Registers attribute change delegates on Health, MaxHealth, Stamina, MaxStamina.
 * On change, calls ForceSetMetric() on the owning AUWCharacter.
 * Replaces the direct UpdateMetricFromGAS() path with bridge-mediated flow.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWCHARACTER_API UUWAttributeSyncBridge : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWAttributeSyncBridge();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void BindAttributeDelegates();
	void UnbindAttributeDelegates();

	void OnHealthChanged(const FOnAttributeChangeData& Data);
	void OnMaxHealthChanged(const FOnAttributeChangeData& Data);
	void OnStaminaChanged(const FOnAttributeChangeData& Data);
	void OnMaxStaminaChanged(const FOnAttributeChangeData& Data);

	void SyncAttributeToMetric(FName MetricName, float NewValue, bool bIsMaxAttribute);

	TWeakObjectPtr<AUWCharacter> CachedOwner;

	FDelegateHandle HealthHandle;
	FDelegateHandle MaxHealthHandle;
	FDelegateHandle StaminaHandle;
	FDelegateHandle MaxStaminaHandle;
};
