// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Inventory/UWInventoryTypes.h"
#include "UWCraftingComponent.generated.h"

class UUWItem;
class UUWInventoryComponent;

/**
 * Result of a crafting attempt
 */
UENUM(BlueprintType)
enum class EUWCraftResult : uint8
{
	Success,
	NotCraftable,
	MissingIngredients,
	InventoryFull,
	OnCooldown,
	Failed
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWOnCraftCompleted, UUWItem*, CraftedItem, int32, Count, EUWCraftResult, Result);

/**
 * UWCraftingComponent - Validates and executes item crafting recipes.
 * Reads recipe definitions from UUWItem::CraftingRecipe.
 * Requires a sibling UWInventoryComponent for ingredient consumption and result delivery.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWINVENTORY_API UUWCraftingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWCraftingComponent();

	/** Cooldown between crafts in seconds (0 = no cooldown) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Inventory|Crafting", meta = (ClampMin = "0.0"))
	float CraftCooldown = 0.5f;

	// ========== Queries ==========

	/** Check if the owner has all ingredients to craft the target item */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Crafting")
	bool CanCraft(UUWItem* TargetItem, int32 Count = 1) const;

	/** Get missing ingredients for a recipe (returns item → missing count) */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Crafting")
	TMap<UUWItem*, int32> GetMissingIngredients(UUWItem* TargetItem, int32 Count = 1) const;

	/** Get all craftable items the owner currently has ingredients for */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Crafting")
	TArray<UUWItem*> GetCraftableItems() const;

	// ========== Actions ==========

	/** Attempt to craft an item. Consumes ingredients and adds result to inventory. */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Crafting")
	EUWCraftResult CraftItem(UUWItem* TargetItem, int32 Count = 1);

	// ========== Events ==========

	/** Broadcast when a craft attempt completes (success or failure) */
	UPROPERTY(BlueprintAssignable, Category = "UW Inventory|Crafting")
	FUWOnCraftCompleted OnCraftCompleted;

	/** Blueprint override for craft completion */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Inventory|Crafting", meta = (DisplayName = "On Craft Completed"))
	void K2_OnCraftCompleted(UUWItem* CraftedItem, int32 Count, EUWCraftResult Result);

	/** Set a list of known recipes (filters GetCraftableItems). Empty = all craftable items are available. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Inventory|Crafting")
	TArray<TObjectPtr<UUWItem>> KnownRecipes;

protected:
	virtual void BeginPlay() override;

private:
	/** Cached inventory reference */
	UPROPERTY()
	TObjectPtr<UUWInventoryComponent> InventoryComp;

	/** Timestamp of last craft */
	float LastCraftTime = 0.0f;

	/** Check cooldown */
	bool IsCooldownReady() const;
};
