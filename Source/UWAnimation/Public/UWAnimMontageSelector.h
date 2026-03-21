// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Animation/AnimMontage.h"
#include "UWAnimMontageSelector.generated.h"

/**
 * A single montage option in a selection set.
 * Matches when the provided tags contain RequiredTags.
 */
USTRUCT(BlueprintType)
struct UWANIMATION_API FUWTaggedMontage
{
	GENERATED_BODY()

	/** The montage to play when this entry matches */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation")
	TSoftObjectPtr<UAnimMontage> Montage;

	/** Tags required for this montage to be selected. All must be present. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation")
	FGameplayTagContainer RequiredTags;

	/** Optional priority — higher priority entries are checked first */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation", meta = (ClampMin = "0"))
	int32 Priority = 0;

	/** Section name to start from (empty = default) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation")
	FName StartSection;
};

/**
 * A set of tag-based montage options for a single action (attack, hit react, etc.).
 * Returns the best-matching montage given a set of context tags.
 *
 * Pattern from EternalCrusadeResurrection's FECRAnimMontageSelectionSet:
 * Different skeleton types (heavy, light, alien) play different montages
 * for the same action, selected via cosmetic gameplay tags.
 *
 * Usage: Define a data asset with montage selection sets per action.
 * At runtime, pass the character's cosmetic tags to get the right montage.
 */
USTRUCT(BlueprintType)
struct UWANIMATION_API FUWMontageSelectionSet
{
	GENERATED_BODY()

	/** All montage options for this action */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation")
	TArray<FUWTaggedMontage> Entries;

	/** Default montage when no tags match */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation")
	TSoftObjectPtr<UAnimMontage> DefaultMontage;

	/**
	 * Select the best matching montage for the given context tags.
	 * Returns the montage with the most specific (most RequiredTags) match.
	 * Falls back to DefaultMontage if nothing matches.
	 */
	TSoftObjectPtr<UAnimMontage> SelectMontage(const FGameplayTagContainer& ContextTags) const;

	/** Select and resolve the montage (blocks on async load if needed) */
	UAnimMontage* SelectAndLoadMontage(const FGameplayTagContainer& ContextTags) const;
};

/**
 * Data asset containing montage selection sets for multiple actions.
 */
UCLASS(BlueprintType)
class UWANIMATION_API UUWAnimMontageData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Montage sets keyed by action tag (UW.Anim.Attack, UW.Anim.HitReact, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation")
	TMap<FGameplayTag, FUWMontageSelectionSet> MontageSets;

	/** Select a montage for a given action and context tags */
	UFUNCTION(BlueprintCallable, Category = "Animation")
	UAnimMontage* SelectMontage(FGameplayTag ActionTag, const FGameplayTagContainer& ContextTags) const;
};
