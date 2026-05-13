// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Cooking/UWCookingTypes.h"
#include "UWCookingStationPrimitive.generated.h"

class UUWCookingRecipeLibrary;
class UUWItem;
class UUWInventoryComponent;
class AUWCookingStationPrimitive;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWCookingIngredientInsertedDelegate,
	AUWCookingStationPrimitive*, Station,
	AActor*, Player,
	FName, ItemID);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWCookingStartedDelegate,
	AUWCookingStationPrimitive*, Station,
	FName, RecipeID);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWCookingProgressDelegate,
	AUWCookingStationPrimitive*, Station,
	float, Progress01);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWCookingCompletedDelegate,
	AUWCookingStationPrimitive*, Station,
	EUWCookingResult, Result,
	FName, ResultItemID);

/**
 * UWCookingStationPrimitive — primitive that turns ingredients into recipes.
 *
 * Flow:
 *   1. Player inserts ingredients via InsertIngredient(player, itemID).
 *      Station auto-deducts the item from the player's UWInventoryComponent
 *      (if present) and pushes the ID onto InsertedIngredients.
 *   2. StartCooking() resolves the recipe from RecipeLibrary, kicks off Tick.
 *   3. TickComponent advances CurrentBatch.CookProgress until the recipe
 *      completes (Success), burns (Burned), or is cancelled (Failed).
 *   4. CollectResult(player) hands the cooked item to the player's inventory.
 *
 * Signal protocol:
 *   IN  "Insert"   payload.CustomStrings["ItemID"] -> simulates a player insertion
 *   OUT "OnCooked" payload.CustomStrings["ResultItemID"] when cooking completes
 */
UCLASS(Blueprintable)
class UWINVENTORY_API AUWCookingStationPrimitive : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWCookingStationPrimitive();

	// ========== Configuration ==========

	/** Station upgrade level. Recipes with RequiredStationLevel > this are hidden. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking|Config", meta = (ClampMin = "1", ClampMax = "5"))
	int32 StationLevel = 1;

	/** Heat tag this station emits ("UW.Cooking.Heat.Fire", ...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking|Config")
	FName HeatType;

	/** Recipe pool. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking|Config")
	TObjectPtr<UUWCookingRecipeLibrary> RecipeLibrary;

	/** Maximum ingredients that can be inserted at once. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Cooking|Config", meta = (ClampMin = "1"))
	int32 MaxIngredientSlots = 8;

	// ========== Runtime State ==========

	/** Current cooking batch state (replicated). */
	UPROPERTY(BlueprintReadOnly, Category = "UW Cooking|State", Replicated)
	FUWCookingStationState CurrentBatch;

	/** Item IDs inserted by the player(s). Replicated to all clients. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Cooking|State", Replicated)
	TArray<FName> InsertedIngredients;

	// ========== Operations ==========

	/**
	 * Insert one item into the station. Removes from the player's inventory
	 * if a UWInventoryComponent is present on the supplied Player.
	 * @return true if the item was accepted.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Cooking|Operations")
	bool InsertIngredient(AActor* Player, FName ItemID);

	/** Begin cooking with the currently-inserted ingredients. */
	UFUNCTION(BlueprintCallable, Category = "UW Cooking|Operations")
	bool StartCooking();

	/** Cancel an active cook and return ingredients to the requesting player's inventory. */
	UFUNCTION(BlueprintCallable, Category = "UW Cooking|Operations")
	void Cancel(AActor* Player);

	/** Hand the finished item to a player's inventory. Returns the actual outcome. */
	UFUNCTION(BlueprintCallable, Category = "UW Cooking|Operations")
	EUWCookingResult CollectResult(AActor* Player);

	/** Returns true once CookProgress >= 1.0. */
	UFUNCTION(BlueprintPure, Category = "UW Cooking|Query")
	bool IsResultReady() const;

	/** Returns Success/Burned/Pending/Failed without modifying state. */
	UFUNCTION(BlueprintPure, Category = "UW Cooking|Query")
	EUWCookingResult PeekResult() const;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW Cooking|Events")
	FUWCookingIngredientInsertedDelegate OnIngredientInserted;

	UPROPERTY(BlueprintAssignable, Category = "UW Cooking|Events")
	FUWCookingStartedDelegate OnCookingStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW Cooking|Events")
	FUWCookingProgressDelegate OnCookingProgress;

	UPROPERTY(BlueprintAssignable, Category = "UW Cooking|Events")
	FUWCookingCompletedDelegate OnCookingCompleted;

	// ========== Primitive Overrides ==========
	virtual void Tick(float DeltaSeconds) override;
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Resolve the active recipe definition from RecipeLibrary. */
	bool ResolveActiveRecipe(FUWCookingRecipe& OutRecipe) const;

	/** Grant items to the player's inventory; returns true if delivered. */
	bool GrantItemToPlayer(AActor* Player, FName ItemID, int32 Count, const TSoftObjectPtr<UUWItem>& OptionalAsset);

	/** Pop an item out of the player's inventory by FName. */
	bool ConsumeItemFromPlayer(AActor* Player, FName ItemID);

	/** Fire OnCookingCompleted + signal + clear batch on the server. */
	void FinishCooking(EUWCookingResult Result, FName ResultItemID);
};
