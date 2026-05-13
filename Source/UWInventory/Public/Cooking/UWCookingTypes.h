// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWCookingTypes.generated.h"

class UUWItem;

/** Final outcome of one cooking attempt. */
UENUM(BlueprintType)
enum class EUWCookingResult : uint8
{
	/** Recipe complete, result item granted. */
	Success,
	/** Cooked too long, burned variant produced (or nothing). */
	Burned,
	/** Recipe never matched — invalid ingredient combo. */
	Failed,
	/** Currently cooking, no result yet. */
	Pending
};

/**
 * One ingredient slot in a recipe. Items can be required by exact ID
 * ("RawBeef") OR by tag category ("UW.Cooking.Ingredient.Vegetable") so
 * recipes can be flexible. Either ItemID or RequiredTag may be set.
 */
USTRUCT(BlueprintType)
struct UWINVENTORY_API FUWCookingIngredient
{
	GENERATED_BODY()

	/** Exact item identifier required (use NAME_None to require by tag instead). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking")
	FName ItemID;

	/** Number of items needed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking", meta = (ClampMin = "1"))
	int32 Count = 1;

	/** Consume the ingredient on use (false = catalyst / reusable). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking")
	bool bConsumed = true;

	/**
	 * Optional tag the ingredient must carry (e.g. "UW.Cooking.Ingredient.Vegetable").
	 * If set and ItemID is NAME_None, the recipe matches any item with this tag.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking")
	FName RequiredTag;
};

/**
 * Recipe definition. Entered into UUWCookingRecipeLibrary.
 *
 * Matching is order-insensitive: the station compares the multiset of
 * inserted ingredient IDs against the recipe's Ingredients.
 */
USTRUCT(BlueprintType)
struct UWINVENTORY_API FUWCookingRecipe
{
	GENERATED_BODY()

	/** Unique identifier (e.g. "StewOfPlenty"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking")
	FName RecipeID;

	/** Player-facing display name. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking")
	FText DisplayName;

	/** Ingredient list (order does not matter). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking")
	TArray<FUWCookingIngredient> Ingredients;

	/** Resulting item ID. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking")
	FName ResultItemID;

	/** Optional direct asset reference to the result UUWItem (used by station to grant inventory). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking")
	TSoftObjectPtr<UUWItem> ResultItem;

	/** Quantity of the result item produced. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking", meta = (ClampMin = "1"))
	int32 ResultCount = 1;

	/** Seconds the station spends cooking once StartCooking() is called. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking", meta = (ClampMin = "0.01"))
	float CookTime = 10.0f;

	/** Minimum station upgrade level required to use this recipe. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking", meta = (ClampMin = "1"))
	int32 RequiredStationLevel = 1;

	/** Heat source tag the station must provide ("UW.Cooking.Heat.Fire", ...). NAME_None = any. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking")
	FName RequiredHeatTag;

	/** XP granted to the cooking player on success. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking", meta = (ClampMin = "0"))
	int32 XPReward = 5;

	/** Burn the result if left cooking longer than CookTime * BurnMultiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking", meta = (ClampMin = "1.0"))
	float BurnMultiplier = 2.0f;
};

/**
 * Runtime per-batch state on the cooking station. Replicated to clients.
 */
USTRUCT(BlueprintType)
struct UWINVENTORY_API FUWCookingStationState
{
	GENERATED_BODY()

	/** Station upgrade level (1..5). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking|State", meta = (ClampMin = "1", ClampMax = "5"))
	int32 StationLevel = 1;

	/** Current heat output (0..1). 0 = cold, 1 = full burner. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking|State", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CurrentHeat = 0.0f;

	/** True while StartCooking has been called and CollectResult hasn't fired. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Cooking|State")
	bool bIsCooking = false;

	/** ID of the recipe currently in progress. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Cooking|State")
	FName ActiveRecipeID;

	/** Progress through CookTime (0..1). 1+ flips into Burn range. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Cooking|State", meta = (ClampMin = "0.0"))
	float CookProgress = 0.0f;
};
