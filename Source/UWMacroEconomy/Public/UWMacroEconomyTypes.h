// Copyright NALWorlds Team. All Rights Reserved.
//
// Data types for UWMacroEconomy — Vic3-style supply/demand markets with
// stratified pops and substitutable need baskets.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "UWMacroEconomyTypes.generated.h"

// =============================================================================
// FUWGoodDef — defines a tradable good and its market elasticities.
// =============================================================================
USTRUCT(BlueprintType)
struct UWMACROECONOMY_API FUWGoodDef : public FTableRowBase
{
	GENERATED_BODY()

	/** Good identity — UW.Goods.Food, UW.Goods.Luxury, etc. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Good")
	FGameplayTag GoodTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Good")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Good")
	float BasePrice = 1.0f;

	/** How much demand changes with price. Higher = more sensitive. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Good")
	float ElasticityOfDemand = 0.5f;

	/** How much supply changes with price (currently used as a damping coefficient). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Good")
	float ElasticityOfSupply = 0.5f;
};

// =============================================================================
// FUWNeedSubstitution — Vic3 substitution: one need, many possible goods.
// =============================================================================
USTRUCT(BlueprintType)
struct UWMACROECONOMY_API FUWNeedSubstitution
{
	GENERATED_BODY()

	/** The need being satisfied (e.g., UW.Goods.Food as a "food basket" need). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Substitution")
	FGameplayTag NeedTag;

	/** Goods that can satisfy this need (parallel array with Weights). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Substitution")
	TArray<FGameplayTag> GoodAlternatives;

	/** Per-good weight: how many "units of need" 1 unit of this good satisfies (parallel to GoodAlternatives). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Substitution")
	TArray<float> Weights;
};

// =============================================================================
// FUWStrataNeedDef — what a given social strata demands.
// =============================================================================
USTRUCT(BlueprintType)
struct UWMACROECONOMY_API FUWStrataNeedDef : public FTableRowBase
{
	GENERATED_BODY()

	/** Strata identity — UW.Strata.Worker, UW.Strata.Aristocrat, etc. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Strata")
	FGameplayTag StrataTag;

	/** Needs this strata buys each market tick. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Strata")
	TArray<FUWNeedSubstitution> Needs;
};

// =============================================================================
// FUWMarketSnapshot — read-only summary of a single good's market.
// =============================================================================
USTRUCT(BlueprintType)
struct UWMACROECONOMY_API FUWMarketSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Market")
	FGameplayTag GoodTag;

	UPROPERTY(BlueprintReadOnly, Category = "Market")
	float Supply = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Market")
	float Demand = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Market")
	float Price = 1.f;
};
