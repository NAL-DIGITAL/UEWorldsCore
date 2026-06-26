// Copyright NALWorlds Team. All Rights Reserved.
//
// FUWTraitDef — permanent character trait definition (mutation, lineage, perk).
// Sprint 1 C5+C6: CDDA mutations are *traits* (permanent), distinct from Hediff-style
// Conditions (wounds/diseases/infections/addictions). See architecture spec section 6.5.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Engine/DataAsset.h"
#include "UWTraitDef.generated.h"

class UGameplayEffect;

/** A permanent character trait (mutation, lineage, perk). Not a Hediff. */
USTRUCT(BlueprintType)
struct UWBIO_API FUWTraitDef : public FTableRowBase
{
	GENERATED_BODY()

	/** Canonical trait tag, e.g. UW.Trait.Mutation.Bird.WINGS_BIRD. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Bio|Trait")
	FGameplayTag TraitTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Bio|Trait")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Bio|Trait", meta = (MultiLine = true))
	FText Description;

	/** CDDA "points" — positive = good, negative = bad. Helps random generators balance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Bio|Trait")
	int32 PointsCost = 0;

	/** Trait categories (e.g., UW.Trait.Mutation.Bird). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Bio|Trait")
	FGameplayTagContainer Categories;

	/** Tags granted by this trait (added to ASC owned tags). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Bio|Trait")
	FGameplayTagContainer GrantedTags;

	/** Optional permanent GameplayEffect applied while trait is active. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Bio|Trait")
	TSoftClassPtr<UGameplayEffect> PassiveEffect;

	/** Traits this one cancels (when added, those are removed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Bio|Trait")
	TArray<FGameplayTag> CancelsTraits;
};
