// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "UWAbilitySystemComponent.generated.h"

UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWCHARACTER_API UUWAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UUWAbilitySystemComponent();

	/** Grant an ability at runtime (used by GFP GameFeatureActions) */
	UFUNCTION(BlueprintCallable, Category = "UW|GAS")
	FGameplayAbilitySpecHandle GrantAbilityOfType(TSubclassOf<UGameplayAbility> AbilityClass, int32 Level = 1);

	/** Remove a previously granted ability */
	UFUNCTION(BlueprintCallable, Category = "UW|GAS")
	void RemoveGrantedAbility(FGameplayAbilitySpecHandle Handle);

	/** Try to activate an ability by tag (preferred cross-genre method) */
	UFUNCTION(BlueprintCallable, Category = "UW|GAS")
	bool TryActivateAbilityByTag(FGameplayTag AbilityTag);

	/** Called by GFP deactivation to clean up all abilities from a module */
	void RemoveAbilitiesFromModule(FName ModuleName);
	void TrackAbilityForModule(FName ModuleName, FGameplayAbilitySpecHandle Handle);

	/**
	 * Input bridge — called when an ability-bound input is pressed.
	 * Finds abilities whose DynamicSpecSourceTags match and activates them.
	 */
	void AbilityInputTagPressed(const FGameplayTag& InputTag);

	/** Input bridge — called when an ability-bound input is released. */
	void AbilityInputTagReleased(const FGameplayTag& InputTag);

	/** Process queued ability input (call in Tick or after input) */
	void ProcessAbilityInput();

protected:
	/** Tracks abilities granted by GFPs for cleanup on deactivation */
	TMap<FName, TArray<FGameplayAbilitySpecHandle>> GFPGrantedAbilities;

	/** Queued ability activations from input (processed next frame) */
	TArray<FGameplayAbilitySpecHandle> InputPressedSpecHandles;
	TArray<FGameplayAbilitySpecHandle> InputReleasedSpecHandles;
	TArray<FGameplayAbilitySpecHandle> InputHeldSpecHandles;
};
