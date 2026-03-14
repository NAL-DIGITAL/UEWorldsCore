// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "Inventory/UWItem.h"
#include "Inventory/UWInventoryComponent.h"
#include "UWFlowNode_Inventory.generated.h"

/**
 * Base class for UW Inventory flow nodes.
 */
UCLASS(Abstract)
class UWFLOWNODES_API UUWFlowNode_InventoryBase : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_InventoryBase();

protected:
	/** Find inventory component on the flow owner actor */
	UUWInventoryComponent* FindInventoryComponent() const;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/**
 * Add item to inventory
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Add Item"))
class UWFLOWNODES_API UUWFlowNode_AddItem : public UUWFlowNode_InventoryBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_AddItem();

protected:
	/** Item to add */
	UPROPERTY(EditAnywhere, Category = "UW Inventory")
	TSoftObjectPtr<UUWItem> Item;

	/** Quantity to add */
	UPROPERTY(EditAnywhere, Category = "UW Inventory", meta = (ClampMin = "1"))
	int32 Count = 1;

	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/**
 * Remove item from inventory
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Remove Item"))
class UWFLOWNODES_API UUWFlowNode_RemoveItem : public UUWFlowNode_InventoryBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_RemoveItem();

protected:
	/** Item to remove */
	UPROPERTY(EditAnywhere, Category = "UW Inventory")
	TSoftObjectPtr<UUWItem> Item;

	/** Quantity to remove */
	UPROPERTY(EditAnywhere, Category = "UW Inventory", meta = (ClampMin = "1"))
	int32 Count = 1;

	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/**
 * Check if inventory has item
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Has Item"))
class UWFLOWNODES_API UUWFlowNode_HasItem : public UUWFlowNode_InventoryBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_HasItem();

protected:
	/** Item to check */
	UPROPERTY(EditAnywhere, Category = "UW Inventory")
	TSoftObjectPtr<UUWItem> Item;

	/** Minimum quantity required */
	UPROPERTY(EditAnywhere, Category = "UW Inventory", meta = (ClampMin = "1"))
	int32 MinCount = 1;

	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/**
 * Use item from inventory
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Use Item"))
class UWFLOWNODES_API UUWFlowNode_UseItem : public UUWFlowNode_InventoryBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_UseItem();

protected:
	/** Item to use */
	UPROPERTY(EditAnywhere, Category = "UW Inventory")
	TSoftObjectPtr<UUWItem> Item;

	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/**
 * Equip item from inventory
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Equip Item"))
class UWFLOWNODES_API UUWFlowNode_EquipItem : public UUWFlowNode_InventoryBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_EquipItem();

protected:
	/** Inventory slot index */
	UPROPERTY(EditAnywhere, Category = "UW Inventory", meta = (ClampMin = "0"))
	int32 SlotIndex = 0;

	virtual void ExecuteInput(const FName& PinName) override;
};

/**
 * Clear inventory
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Clear Inventory"))
class UWFLOWNODES_API UUWFlowNode_ClearInventory : public UUWFlowNode_InventoryBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_ClearInventory();

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};
