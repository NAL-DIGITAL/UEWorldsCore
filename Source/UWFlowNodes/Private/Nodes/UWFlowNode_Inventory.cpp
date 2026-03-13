// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_Inventory.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWItem.h"
#include "UWFlowNodes.h"

// ========== Base ==========

UUWFlowNode_InventoryBase::UUWFlowNode_InventoryBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW Inventory");
#endif
}

UUWInventoryComponent* UUWFlowNode_InventoryBase::FindInventoryComponent() const
{
	if (AActor* Owner = TryGetRootFlowActorOwner())
	{
		return Owner->FindComponentByClass<UUWInventoryComponent>();
	}

	// If no direct owner, try to find player pawn
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				return Pawn->FindComponentByClass<UUWInventoryComponent>();
			}
		}
	}

	return nullptr;
}

#if WITH_EDITOR
FString UUWFlowNode_InventoryBase::GetNodeDescription() const
{
	return TEXT("");
}
#endif

// ========== Add Item ==========

UUWFlowNode_AddItem::UUWFlowNode_AddItem(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Success")),
		FFlowPin(TEXT("Failed")),
		FFlowPin(TEXT("NoComponent"))
	};
}

void UUWFlowNode_AddItem::ExecuteInput(const FName& PinName)
{
	UUWInventoryComponent* Inventory = FindInventoryComponent();
	if (!Inventory)
	{
		TriggerOutput(TEXT("NoComponent"), true);
		return;
	}

	UUWItem* ItemAsset = Item.LoadSynchronous();
	if (!ItemAsset)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("AddItem: Item asset not set"));
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	if (Inventory->AddItem(ItemAsset, Count))
	{
		TriggerOutput(TEXT("Success"), true);
	}
	else
	{
		TriggerOutput(TEXT("Failed"), true);
	}
}

#if WITH_EDITOR
FString UUWFlowNode_AddItem::GetNodeDescription() const
{
	if (!Item.IsNull())
	{
		return FString::Printf(TEXT("%s x%d"), *Item.GetAssetName(), Count);
	}
	return TEXT("No Item");
}
#endif

// ========== Remove Item ==========

UUWFlowNode_RemoveItem::UUWFlowNode_RemoveItem(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Success")),
		FFlowPin(TEXT("Failed")),
		FFlowPin(TEXT("NoComponent"))
	};
}

void UUWFlowNode_RemoveItem::ExecuteInput(const FName& PinName)
{
	UUWInventoryComponent* Inventory = FindInventoryComponent();
	if (!Inventory)
	{
		TriggerOutput(TEXT("NoComponent"), true);
		return;
	}

	UUWItem* ItemAsset = Item.LoadSynchronous();
	if (!ItemAsset)
	{
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	if (Inventory->RemoveItem(ItemAsset, Count))
	{
		TriggerOutput(TEXT("Success"), true);
	}
	else
	{
		TriggerOutput(TEXT("Failed"), true);
	}
}

#if WITH_EDITOR
FString UUWFlowNode_RemoveItem::GetNodeDescription() const
{
	if (!Item.IsNull())
	{
		return FString::Printf(TEXT("%s x%d"), *Item.GetAssetName(), Count);
	}
	return TEXT("No Item");
}
#endif

// ========== Has Item ==========

UUWFlowNode_HasItem::UUWFlowNode_HasItem(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Yes")),
		FFlowPin(TEXT("No")),
		FFlowPin(TEXT("NoComponent"))
	};
}

void UUWFlowNode_HasItem::ExecuteInput(const FName& PinName)
{
	UUWInventoryComponent* Inventory = FindInventoryComponent();
	if (!Inventory)
	{
		TriggerOutput(TEXT("NoComponent"), true);
		return;
	}

	UUWItem* ItemAsset = Item.LoadSynchronous();
	if (!ItemAsset)
	{
		TriggerOutput(TEXT("No"), true);
		return;
	}

	if (Inventory->HasItem(ItemAsset, MinCount))
	{
		TriggerOutput(TEXT("Yes"), true);
	}
	else
	{
		TriggerOutput(TEXT("No"), true);
	}
}

#if WITH_EDITOR
FString UUWFlowNode_HasItem::GetNodeDescription() const
{
	if (!Item.IsNull())
	{
		return FString::Printf(TEXT("%s >= %d"), *Item.GetAssetName(), MinCount);
	}
	return TEXT("No Item");
}
#endif

// ========== Use Item ==========

UUWFlowNode_UseItem::UUWFlowNode_UseItem(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Success")),
		FFlowPin(TEXT("Failed")),
		FFlowPin(TEXT("NoComponent"))
	};
}

void UUWFlowNode_UseItem::ExecuteInput(const FName& PinName)
{
	UUWInventoryComponent* Inventory = FindInventoryComponent();
	if (!Inventory)
	{
		TriggerOutput(TEXT("NoComponent"), true);
		return;
	}

	UUWItem* ItemAsset = Item.LoadSynchronous();
	if (!ItemAsset)
	{
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	if (Inventory->UseItemByType(ItemAsset))
	{
		TriggerOutput(TEXT("Success"), true);
	}
	else
	{
		TriggerOutput(TEXT("Failed"), true);
	}
}

#if WITH_EDITOR
FString UUWFlowNode_UseItem::GetNodeDescription() const
{
	if (!Item.IsNull())
	{
		return Item.GetAssetName();
	}
	return TEXT("No Item");
}
#endif

// ========== Equip Item ==========

UUWFlowNode_EquipItem::UUWFlowNode_EquipItem(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Success")),
		FFlowPin(TEXT("Failed")),
		FFlowPin(TEXT("NoComponent"))
	};
}

void UUWFlowNode_EquipItem::ExecuteInput(const FName& PinName)
{
	UUWInventoryComponent* Inventory = FindInventoryComponent();
	if (!Inventory)
	{
		TriggerOutput(TEXT("NoComponent"), true);
		return;
	}

	if (Inventory->EquipItem(SlotIndex))
	{
		TriggerOutput(TEXT("Success"), true);
	}
	else
	{
		TriggerOutput(TEXT("Failed"), true);
	}
}

// ========== Clear Inventory ==========

UUWFlowNode_ClearInventory::UUWFlowNode_ClearInventory(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Success")),
		FFlowPin(TEXT("NoComponent"))
	};
}

void UUWFlowNode_ClearInventory::ExecuteInput(const FName& PinName)
{
	UUWInventoryComponent* Inventory = FindInventoryComponent();
	if (!Inventory)
	{
		TriggerOutput(TEXT("NoComponent"), true);
		return;
	}

	Inventory->ClearAll();
	TriggerOutput(TEXT("Success"), true);
}
