// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWZone.h"
#include "ActiveGameplayEffectHandle.h"
#include "GameplayTagContainer.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWEffectVolume.generated.h"

class UGameplayEffect;
class UAbilitySystemComponent;

/**
 * UWEffectVolume - Zone that applies GameplayEffects to characters while they overlap.
 * Handles tag-based filtering and tracks active effect handles for clean removal on exit.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWEffectVolume : public AUWZone
{
	GENERATED_BODY()

public:
	AUWEffectVolume();

	// ========== Network ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	// ========== Effect Settings ==========

	/** GameplayEffect classes to apply while actor is inside the volume */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW EffectVolume|Effects")
	TArray<TSubclassOf<UGameplayEffect>> EffectsToApply;

	/** Tags granted to actors while inside the volume */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW EffectVolume|Effects")
	FGameplayTagContainer GrantedTags;

	/** Only affect actors that have ALL of these tags */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW EffectVolume|Filtering")
	FGameplayTagContainer RequiredActorTags;

	/** If true, shows a visual boundary indicator */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW EffectVolume|Visual")
	bool bShowBoundary = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Blueprint event when effects are applied to an actor */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW EffectVolume|Events", meta = (DisplayName = "On Effects Applied"))
	void K2_OnEffectsApplied(AActor* Actor);

	/** Blueprint event when effects are removed from an actor */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW EffectVolume|Events", meta = (DisplayName = "On Effects Removed"))
	void K2_OnEffectsRemoved(AActor* Actor);

private:
	/** Tracking applied effects per actor */
	TMap<TWeakObjectPtr<AActor>, TArray<FActiveGameplayEffectHandle>> ActiveEffectHandles;

	/** Called when an actor enters the zone */
	UFUNCTION()
	void HandleActorEntered(AUWZone* Zone, AActor* Actor);

	/** Called when an actor exits the zone */
	UFUNCTION()
	void HandleActorExited(AUWZone* Zone, AActor* Actor);

	/** Check if actor passes the RequiredActorTags filter */
	bool PassesTagFilter(AActor* Actor) const;

	/** Get AbilitySystemComponent from actor */
	UAbilitySystemComponent* GetASCFromActor(AActor* Actor) const;

	/** Apply all effects to actor */
	void ApplyEffectsToActor(AActor* Actor);

	/** Remove all effects from actor */
	void RemoveEffectsFromActor(AActor* Actor);

	/** Remove all tracked effects from all actors */
	void RemoveAllEffects();
};
