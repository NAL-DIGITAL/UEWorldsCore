// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "AbilitySystemComponent.h"
#include "UWEffectApplicationOrder.generated.h"

/**
 * A group of gameplay effects applied in a specific order.
 * Lower weight = applied first. Effects in the same group can be re-applied
 * selectively (e.g., recalculate only class effects on level-up).
 */
USTRUCT(BlueprintType)
struct UWCOMBAT_API FUWEffectGroup
{
	GENERATED_BODY()

	/** Display name for this group */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effects")
	FString GroupName;

	/** Weight determines application order (lower = first) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effects", meta = (ClampMin = "0"))
	int32 Weight = 0;

	/** Effects in this group */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effects")
	TArray<TSubclassOf<UGameplayEffect>> Effects;
};

/**
 * Ordered effect application set — ensures gameplay effects are applied
 * in a deterministic order across different sources.
 *
 * Pattern from OpenPF2's passive effect weight groups:
 * Ancestry (weight 0) → Background (weight 10) → Class (weight 20) → Boosts (weight 30)
 *
 * Use cases:
 * - Character creation: stats build up in layers
 * - Equipment: base stats → enchantments → set bonuses → buffs
 * - Game modes: mode rules → team rules → player rules
 */
UCLASS(BlueprintType)
class UWCOMBAT_API UUWEffectApplicationOrder : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Ordered groups of effects */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effects")
	TArray<FUWEffectGroup> Groups;

	/** Apply all effect groups in order to an ASC. Returns handles for later removal. */
	UFUNCTION(BlueprintCallable, Category = "UW|Effects")
	TArray<FActiveGameplayEffectHandle> ApplyAllGroups(UAbilitySystemComponent* ASC, int32 Level = 1) const;

	/** Apply only a specific group by name. Returns handles. */
	UFUNCTION(BlueprintCallable, Category = "UW|Effects")
	TArray<FActiveGameplayEffectHandle> ApplyGroup(UAbilitySystemComponent* ASC, const FString& GroupName, int32 Level = 1) const;

	/** Remove effects from a specific group. */
	UFUNCTION(BlueprintCallable, Category = "UW|Effects")
	static void RemoveEffectHandles(UAbilitySystemComponent* ASC, const TArray<FActiveGameplayEffectHandle>& Handles);
};
