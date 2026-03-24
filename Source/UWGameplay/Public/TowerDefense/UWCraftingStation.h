// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWInteractable.h"
#include "GameplayTagContainer.h"
#include "UWCraftingStation.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class UUWItem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWCraftingStationDelegate, AUWCraftingStation*, Station, AActor*, Crafter, UUWItem*, Item);

/**
 * AUWCraftingStation - A world-placed crafting station primitive.
 * Players interact to open crafting UI with the station's available recipes.
 * Different station types (Forge, Workbench, etc.) offer different recipe sets.
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWCraftingStation : public AUWPrimitive, public IUWInteractable
{
	GENERATED_BODY()

public:
	AUWCraftingStation();

	// ========== Components ==========

	/** Station visual mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> StationMesh;

	/** Interaction volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> InteractionBox;

	// ========== Settings ==========

	/** Tag identifying the station type (e.g. UW.Crafting.Forge, UW.Crafting.Workbench) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW CraftingStation|Settings")
	FGameplayTag StationType;

	/** Recipes available at this station */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW CraftingStation|Settings")
	TArray<TObjectPtr<UUWItem>> AvailableRecipes;

	/** Crafting speed multiplier (higher = faster crafts) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW CraftingStation|Settings", meta = (ClampMin = "0.1"))
	float CraftSpeedMultiplier = 1.0f;

	/** Whether this station requires fuel to operate */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW CraftingStation|Settings")
	bool bRequiresFuel = false;

	/** Current fuel amount (consumed per craft) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW CraftingStation|Settings",
		meta = (ClampMin = "0.0", EditCondition = "bRequiresFuel"))
	float CurrentFuel = 100.0f;

	/** Maximum fuel capacity */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW CraftingStation|Settings",
		meta = (ClampMin = "1.0", EditCondition = "bRequiresFuel"))
	float MaxFuel = 100.0f;

	/** Fuel consumed per crafting operation */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW CraftingStation|Settings",
		meta = (ClampMin = "0.1", EditCondition = "bRequiresFuel"))
	float FuelPerCraft = 5.0f;

	/** Interaction prompt */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW CraftingStation|Settings")
	FText InteractionPrompt = FText::FromString(TEXT("Use Crafting Station"));

	// ========== State ==========

	/** The actor currently using the station */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW CraftingStation|State")
	TObjectPtr<AActor> CurrentUser;

	/** Is the station currently in use? */
	UFUNCTION(BlueprintPure, Category = "UW CraftingStation|State")
	bool IsInUse() const { return IsValid(CurrentUser); }

	/** Has enough fuel? */
	UFUNCTION(BlueprintPure, Category = "UW CraftingStation|State")
	bool HasFuel() const { return !bRequiresFuel || CurrentFuel >= FuelPerCraft; }

	// ========== Functions ==========

	/** Begin using the station (called on interact) */
	UFUNCTION(BlueprintCallable, Category = "UW CraftingStation")
	bool StartUsing(AActor* User);

	/** Stop using the station */
	UFUNCTION(BlueprintCallable, Category = "UW CraftingStation")
	void StopUsing(AActor* User);

	/** Attempt to craft an item at this station. Consumes fuel if required. */
	UFUNCTION(BlueprintCallable, Category = "UW CraftingStation")
	bool CraftItem(AActor* Crafter, UUWItem* Recipe);

	/** Add fuel to the station */
	UFUNCTION(BlueprintCallable, Category = "UW CraftingStation")
	void AddFuel(float Amount);

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW CraftingStation|Events")
	FUWCraftingStationDelegate OnItemCrafted;

	// ========== IUWInteractable ==========
	virtual bool CanInteract_Implementation(AActor* InInstigator) const override;
	virtual bool Interact_Implementation(AActor* InInstigator) override;
	virtual FText GetInteractionText_Implementation() const override;
	virtual int32 GetInteractionPriority_Implementation() const override { return 10; }

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW CraftingStation|Events", meta = (DisplayName = "On Item Crafted"))
	void K2_OnItemCrafted(AActor* Crafter, UUWItem* Item);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW CraftingStation|Events", meta = (DisplayName = "On Station Opened"))
	void K2_OnStationOpened(AActor* User);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW CraftingStation|Events", meta = (DisplayName = "On Station Closed"))
	void K2_OnStationClosed(AActor* User);

private:
	/** Try to consume fuel for one craft */
	bool ConsumeFuel();
};
