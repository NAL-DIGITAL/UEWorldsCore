// Copyright NALWorlds Team. All Rights Reserved.

#include "Agent/UWAgentControlSubsystem.h"
#include "Agent/UWAgentTypes.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GameplayTagContainer.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UObjectIterator.h"

// Forward-declare inventory types — use FindComponentByClass to avoid hard module dependency
class UUWInventoryComponent;
class UUWCraftingComponent;
class UUWItem;

// ============================================================================
// Helper: Get the player pawn's inventory component via reflection
// ============================================================================

namespace AgentInventoryHelpers
{

static APawn* GetPlayerPawn(UWorld* World)
{
	APlayerController* PC = World->GetFirstPlayerController();
	return PC ? PC->GetPawn() : nullptr;
}

static UActorComponent* FindInventoryComponent(APawn* Pawn)
{
	if (!Pawn) return nullptr;

	static UClass* InvClass = nullptr;
	if (!InvClass)
	{
		InvClass = FindObject<UClass>(nullptr, TEXT("/Script/UWInventory.UWInventoryComponent"));
	}
	if (!InvClass) return nullptr;

	return Pawn->FindComponentByClass(InvClass);
}

static UActorComponent* FindCraftingComponent(APawn* Pawn)
{
	if (!Pawn) return nullptr;

	static UClass* CraftClass = nullptr;
	if (!CraftClass)
	{
		CraftClass = FindObject<UClass>(nullptr, TEXT("/Script/UWInventory.UWCraftingComponent"));
	}
	if (!CraftClass) return nullptr;

	return Pawn->FindComponentByClass(CraftClass);
}

static UObject* FindItemByID(const FString& ItemID)
{
	static UClass* ItemClass = nullptr;
	if (!ItemClass)
	{
		ItemClass = FindObject<UClass>(nullptr, TEXT("/Script/UWInventory.UWItem"));
	}
	if (!ItemClass) return nullptr;

	// Search all loaded UUWItem assets for matching ItemID
	for (TObjectIterator<UObject> It; It; ++It)
	{
		if (It->IsA(ItemClass))
		{
			FName FoundID;
			if (FProperty* Prop = ItemClass->FindPropertyByName(TEXT("ItemID")))
			{
				Prop->GetValue_InContainer(*It, &FoundID);
				if (FoundID.ToString() == ItemID)
				{
					return *It;
				}
			}
		}
	}
	return nullptr;
}

// Serialize an FJsonObject to FString
static FString JsonToString(const TSharedRef<FJsonObject>& Json)
{
	FString Output;
	auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Output);
	FJsonSerializer::Serialize(Json, Writer);
	return Output;
}

} // namespace AgentInventoryHelpers

// ============================================================================
// UUWAgentControlSubsystem::RegisterInventoryCommands
// ============================================================================

void UUWAgentControlSubsystem::RegisterInventoryCommands()
{
	using namespace AgentInventoryHelpers;

	// ---- inventory.add_item ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("inventory.add_item");
		Schema.Category = TEXT("inventory");
		Schema.Description = TEXT("Add item to player inventory by item ID");
		Schema.Params.Add({TEXT("item_id"), TEXT("string"), TEXT("Item asset ID"), true, TEXT("")});
		Schema.Params.Add({TEXT("amount"), TEXT("int"), TEXT("Number of items to add"), false, TEXT("1")});

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APawn* Pawn = GetPlayerPawn(World);
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn found"));
			}

			UActorComponent* InvComp = FindInventoryComponent(Pawn);
			if (!InvComp)
			{
				return FUWAgentResult::Fail(TEXT("Player has no inventory component"));
			}

			FString ItemID = Params.Get(TEXT("item_id"));
			if (ItemID.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("item_id is required"));
			}

			int32 Amount = Params.GetInt(TEXT("amount"), 1);
			if (Amount < 1)
			{
				return FUWAgentResult::Fail(TEXT("amount must be >= 1"));
			}

			UObject* ItemObj = FindItemByID(ItemID);
			if (!ItemObj)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Item '%s' not found in loaded assets"), *ItemID));
			}

			// Call AddItem(UUWItem*, int32, int32) via reflection
			UFunction* AddFunc = InvComp->GetClass()->FindFunctionByName(TEXT("AddItem"));
			if (!AddFunc)
			{
				return FUWAgentResult::Fail(TEXT("AddItem function not found on inventory component"));
			}

			struct FAddItemParams
			{
				UObject* Item;
				int32 Count;
				int32 PreferredSlot;
				bool ReturnValue;
			};
			FAddItemParams CallParams;
			CallParams.Item = ItemObj;
			CallParams.Count = Amount;
			CallParams.PreferredSlot = -1;
			CallParams.ReturnValue = false;

			InvComp->ProcessEvent(AddFunc, &CallParams);

			if (CallParams.ReturnValue)
			{
				return FUWAgentResult::Ok(FString::Printf(TEXT("Added %d of '%s' to inventory"), Amount, *ItemID));
			}
			return FUWAgentResult::Fail(FString::Printf(TEXT("Failed to add '%s' (inventory full or weight exceeded)"), *ItemID));
		});
	}

	// ---- inventory.remove_item ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("inventory.remove_item");
		Schema.Category = TEXT("inventory");
		Schema.Description = TEXT("Remove item from player inventory by item ID");
		Schema.Params.Add({TEXT("item_id"), TEXT("string"), TEXT("Item asset ID"), true, TEXT("")});
		Schema.Params.Add({TEXT("amount"), TEXT("int"), TEXT("Number to remove"), false, TEXT("1")});

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APawn* Pawn = GetPlayerPawn(World);
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn found"));
			}

			UActorComponent* InvComp = FindInventoryComponent(Pawn);
			if (!InvComp)
			{
				return FUWAgentResult::Fail(TEXT("Player has no inventory component"));
			}

			FString ItemID = Params.Get(TEXT("item_id"));
			if (ItemID.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("item_id is required"));
			}

			int32 Amount = Params.GetInt(TEXT("amount"), 1);
			if (Amount < 1)
			{
				return FUWAgentResult::Fail(TEXT("amount must be >= 1"));
			}

			UObject* ItemObj = FindItemByID(ItemID);
			if (!ItemObj)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Item '%s' not found"), *ItemID));
			}

			// Call RemoveItem(UUWItem*, int32)
			UFunction* RemoveFunc = InvComp->GetClass()->FindFunctionByName(TEXT("RemoveItem"));
			if (!RemoveFunc)
			{
				return FUWAgentResult::Fail(TEXT("RemoveItem function not found"));
			}

			struct FRemoveItemParams
			{
				UObject* Item;
				int32 Count;
				bool ReturnValue;
			};
			FRemoveItemParams CallParams;
			CallParams.Item = ItemObj;
			CallParams.Count = Amount;
			CallParams.ReturnValue = false;

			InvComp->ProcessEvent(RemoveFunc, &CallParams);

			if (CallParams.ReturnValue)
			{
				return FUWAgentResult::Ok(FString::Printf(TEXT("Removed %d of '%s'"), Amount, *ItemID));
			}
			return FUWAgentResult::Fail(FString::Printf(TEXT("Failed to remove '%s' (not enough in inventory)"), *ItemID));
		});
	}

	// ---- inventory.get_contents ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("inventory.get_contents");
		Schema.Category = TEXT("inventory");
		Schema.Description = TEXT("List all items in player inventory as JSON array");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APawn* Pawn = GetPlayerPawn(World);
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn found"));
			}

			UActorComponent* InvComp = FindInventoryComponent(Pawn);
			if (!InvComp)
			{
				return FUWAgentResult::Fail(TEXT("Player has no inventory component"));
			}

			// Get slots via GetSlots() — returns const TArray<FUWInventorySlot>&
			UFunction* GetSlotsFunc = InvComp->GetClass()->FindFunctionByName(TEXT("GetSlots"));

			// Access the Slots property via the InventorySize and iterate
			// Use reflection on the FUWInventorySlot array
			FArrayProperty* SlotsProp = CastField<FArrayProperty>(InvComp->GetClass()->FindPropertyByName(TEXT("Slots")));

			TArray<TSharedPtr<FJsonValue>> ItemsArray;

			if (SlotsProp)
			{
				FScriptArrayHelper ArrayHelper(SlotsProp, SlotsProp->ContainerPtrToValuePtr<void>(InvComp));
				UScriptStruct* SlotStruct = nullptr;

				// Get the inner struct type
				if (FStructProperty* InnerStruct = CastField<FStructProperty>(SlotsProp->Inner))
				{
					SlotStruct = InnerStruct->Struct;
				}

				for (int32 i = 0; i < ArrayHelper.Num(); i++)
				{
					const uint8* SlotData = ArrayHelper.GetRawPtr(i);
					if (!SlotStruct) continue;

					// Read ItemStack.Item
					FStructProperty* ItemStackProp = CastField<FStructProperty>(SlotStruct->FindPropertyByName(TEXT("ItemStack")));
					if (!ItemStackProp) continue;

					const uint8* StackData = ItemStackProp->ContainerPtrToValuePtr<uint8>(SlotData);
					UScriptStruct* StackStruct = ItemStackProp->Struct;

					// Read Count
					FIntProperty* CountProp = CastField<FIntProperty>(StackStruct->FindPropertyByName(TEXT("Count")));
					int32 Count = CountProp ? CountProp->GetPropertyValue(CountProp->ContainerPtrToValuePtr<void>(StackData)) : 0;

					if (Count <= 0) continue;

					// Read Item pointer
					FObjectProperty* ItemProp = CastField<FObjectProperty>(StackStruct->FindPropertyByName(TEXT("Item")));
					UObject* ItemObj = ItemProp ? ItemProp->GetObjectPropertyValue(ItemProp->ContainerPtrToValuePtr<void>(StackData)) : nullptr;
					if (!ItemObj) continue;

					auto ItemJson = MakeShared<FJsonObject>();
					ItemJson->SetNumberField(TEXT("slotIndex"), i);
					ItemJson->SetNumberField(TEXT("quantity"), Count);

					// Read ItemID from UUWItem
					UClass* ItemClass = ItemObj->GetClass();
					if (FProperty* IDProp = ItemClass->FindPropertyByName(TEXT("ItemID")))
					{
						FName ItemID;
						IDProp->GetValue_InContainer(ItemObj, &ItemID);
						ItemJson->SetStringField(TEXT("itemId"), ItemID.ToString());
					}

					// Read DisplayName
					if (FProperty* NameProp = ItemClass->FindPropertyByName(TEXT("DisplayName")))
					{
						FText DisplayName;
						NameProp->GetValue_InContainer(ItemObj, &DisplayName);
						ItemJson->SetStringField(TEXT("displayName"), DisplayName.ToString());
					}

					// Read Category
					if (FProperty* CatProp = ItemClass->FindPropertyByName(TEXT("Category")))
					{
						uint8 CatValue = 0;
						CatProp->GetValue_InContainer(ItemObj, &CatValue);
						static const TCHAR* CategoryNames[] = {
							TEXT("Generic"), TEXT("Weapon"), TEXT("Armor"), TEXT("Consumable"),
							TEXT("Quest"), TEXT("Material"), TEXT("Key"), TEXT("Currency"), TEXT("Misc")
						};
						ItemJson->SetStringField(TEXT("category"),
							(CatValue < UE_ARRAY_COUNT(CategoryNames)) ? CategoryNames[CatValue] : TEXT("Unknown"));
					}

					// Read Rarity
					if (FProperty* RarProp = ItemClass->FindPropertyByName(TEXT("Rarity")))
					{
						uint8 RarValue = 0;
						RarProp->GetValue_InContainer(ItemObj, &RarValue);
						static const TCHAR* RarityNames[] = {
							TEXT("Common"), TEXT("Uncommon"), TEXT("Rare"), TEXT("Epic"), TEXT("Legendary"), TEXT("Unique")
						};
						ItemJson->SetStringField(TEXT("rarity"),
							(RarValue < UE_ARRAY_COUNT(RarityNames)) ? RarityNames[RarValue] : TEXT("Unknown"));
					}

					ItemsArray.Add(MakeShared<FJsonValueObject>(ItemJson));
				}
			}

			// Also check equipped items
			FArrayProperty* EquipProp = CastField<FArrayProperty>(InvComp->GetClass()->FindPropertyByName(TEXT("EquippedItems")));
			TArray<TSharedPtr<FJsonValue>> EquippedArray;

			if (EquipProp)
			{
				FScriptArrayHelper ArrayHelper(EquipProp, EquipProp->ContainerPtrToValuePtr<void>(InvComp));
				if (FStructProperty* InnerStruct = CastField<FStructProperty>(EquipProp->Inner))
				{
					UScriptStruct* EntryStruct = InnerStruct->Struct;
					for (int32 i = 0; i < ArrayHelper.Num(); i++)
					{
						const uint8* EntryData = ArrayHelper.GetRawPtr(i);

						// Read SlotTag
						FStructProperty* TagProp = CastField<FStructProperty>(EntryStruct->FindPropertyByName(TEXT("SlotTag")));
						FString SlotTagStr;
						if (TagProp)
						{
							const FGameplayTag* Tag = TagProp->ContainerPtrToValuePtr<FGameplayTag>(EntryData);
							if (Tag && Tag->IsValid())
							{
								SlotTagStr = Tag->ToString();
							}
						}

						// Read ItemStack from entry
						FStructProperty* StackProp = CastField<FStructProperty>(EntryStruct->FindPropertyByName(TEXT("ItemStack")));
						if (!StackProp) continue;

						const uint8* StackData = StackProp->ContainerPtrToValuePtr<uint8>(EntryData);
						UScriptStruct* StackStruct = StackProp->Struct;

						FIntProperty* CountProp = CastField<FIntProperty>(StackStruct->FindPropertyByName(TEXT("Count")));
						int32 Count = CountProp ? CountProp->GetPropertyValue(CountProp->ContainerPtrToValuePtr<void>(StackData)) : 0;
						if (Count <= 0) continue;

						FObjectProperty* ItemProp = CastField<FObjectProperty>(StackStruct->FindPropertyByName(TEXT("Item")));
						UObject* ItemObj = ItemProp ? ItemProp->GetObjectPropertyValue(ItemProp->ContainerPtrToValuePtr<void>(StackData)) : nullptr;
						if (!ItemObj) continue;

						auto EntryJson = MakeShared<FJsonObject>();
						EntryJson->SetStringField(TEXT("slot"), SlotTagStr);

						if (FProperty* IDProp = ItemObj->GetClass()->FindPropertyByName(TEXT("ItemID")))
						{
							FName ItemID;
							IDProp->GetValue_InContainer(ItemObj, &ItemID);
							EntryJson->SetStringField(TEXT("itemId"), ItemID.ToString());
						}
						if (FProperty* NameProp = ItemObj->GetClass()->FindPropertyByName(TEXT("DisplayName")))
						{
							FText DisplayName;
							NameProp->GetValue_InContainer(ItemObj, &DisplayName);
							EntryJson->SetStringField(TEXT("displayName"), DisplayName.ToString());
						}

						EquippedArray.Add(MakeShared<FJsonValueObject>(EntryJson));
					}
				}
			}

			auto RootJson = MakeShared<FJsonObject>();
			RootJson->SetArrayField(TEXT("items"), ItemsArray);
			RootJson->SetArrayField(TEXT("equipped"), EquippedArray);
			RootJson->SetNumberField(TEXT("totalSlots"),
				InvComp->GetClass()->FindPropertyByName(TEXT("InventorySize"))
					? *InvComp->GetClass()->FindPropertyByName(TEXT("InventorySize"))->ContainerPtrToValuePtr<int32>(InvComp)
					: 0);

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("Inventory: %d item stacks, %d equipped"), ItemsArray.Num(), EquippedArray.Num()),
				JsonToString(RootJson));
		});
	}

	// ---- inventory.equip_slot ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("inventory.equip_slot");
		Schema.Category = TEXT("inventory");
		Schema.Description = TEXT("Equip an inventory item to an equipment slot by inventory slot index");
		Schema.Params.Add({TEXT("slot_index"), TEXT("int"), TEXT("Inventory slot index containing the item"), true, TEXT("")});

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APawn* Pawn = GetPlayerPawn(World);
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn found"));
			}

			UActorComponent* InvComp = FindInventoryComponent(Pawn);
			if (!InvComp)
			{
				return FUWAgentResult::Fail(TEXT("Player has no inventory component"));
			}

			if (!Params.Has(TEXT("slot_index")))
			{
				return FUWAgentResult::Fail(TEXT("slot_index is required"));
			}

			int32 SlotIndex = Params.GetInt(TEXT("slot_index"));

			// Call EquipItem(int32 InventorySlot) -> bool
			UFunction* EquipFunc = InvComp->GetClass()->FindFunctionByName(TEXT("EquipItem"));
			if (!EquipFunc)
			{
				return FUWAgentResult::Fail(TEXT("EquipItem function not found"));
			}

			struct FEquipParams
			{
				int32 InventorySlot;
				bool ReturnValue;
			};
			FEquipParams CallParams;
			CallParams.InventorySlot = SlotIndex;
			CallParams.ReturnValue = false;

			InvComp->ProcessEvent(EquipFunc, &CallParams);

			if (CallParams.ReturnValue)
			{
				return FUWAgentResult::Ok(FString::Printf(TEXT("Equipped item from slot %d"), SlotIndex));
			}
			return FUWAgentResult::Fail(FString::Printf(TEXT("Failed to equip from slot %d (empty, not equippable, or requirements not met)"), SlotIndex));
		});
	}

	// ---- inventory.craft ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("inventory.craft");
		Schema.Category = TEXT("inventory");
		Schema.Description = TEXT("Attempt to craft an item using the crafting component");
		Schema.Params.Add({TEXT("item_id"), TEXT("string"), TEXT("Item ID of the target item to craft"), true, TEXT("")});

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APawn* Pawn = GetPlayerPawn(World);
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn found"));
			}

			UActorComponent* CraftComp = FindCraftingComponent(Pawn);
			if (!CraftComp)
			{
				return FUWAgentResult::Fail(TEXT("Player has no crafting component"));
			}

			FString ItemID = Params.Get(TEXT("item_id"));
			if (ItemID.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("item_id is required"));
			}

			UObject* ItemObj = FindItemByID(ItemID);
			if (!ItemObj)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Item '%s' not found"), *ItemID));
			}

			// Call CraftItem(UUWItem*, int32) -> EUWCraftResult
			UFunction* CraftFunc = CraftComp->GetClass()->FindFunctionByName(TEXT("CraftItem"));
			if (!CraftFunc)
			{
				return FUWAgentResult::Fail(TEXT("CraftItem function not found"));
			}

			struct FCraftParams
			{
				UObject* TargetItem;
				int32 Count;
				uint8 ReturnValue; // EUWCraftResult
			};
			FCraftParams CallParams;
			CallParams.TargetItem = ItemObj;
			CallParams.Count = 1;
			CallParams.ReturnValue = 5; // Failed

			CraftComp->ProcessEvent(CraftFunc, &CallParams);

			static const TCHAR* CraftResultNames[] = {
				TEXT("Success"), TEXT("NotCraftable"), TEXT("MissingIngredients"),
				TEXT("InventoryFull"), TEXT("OnCooldown"), TEXT("Failed")
			};

			if (CallParams.ReturnValue == 0) // Success
			{
				return FUWAgentResult::Ok(FString::Printf(TEXT("Successfully crafted '%s'"), *ItemID));
			}

			FString Reason = (CallParams.ReturnValue < UE_ARRAY_COUNT(CraftResultNames))
				? CraftResultNames[CallParams.ReturnValue]
				: TEXT("Unknown");
			return FUWAgentResult::Fail(FString::Printf(TEXT("Crafting '%s' failed: %s"), *ItemID, *Reason));
		});
	}

	// ---- inventory.split_stack ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("inventory.split_stack");
		Schema.Category = TEXT("inventory");
		Schema.Description = TEXT("Split an item stack in the inventory");
		Schema.Params.Add({TEXT("slot_index"), TEXT("int"), TEXT("Source slot index"), true, TEXT("")});
		Schema.Params.Add({TEXT("amount"), TEXT("int"), TEXT("Number of items to split off"), true, TEXT("")});

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APawn* Pawn = GetPlayerPawn(World);
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn found"));
			}

			UActorComponent* InvComp = FindInventoryComponent(Pawn);
			if (!InvComp)
			{
				return FUWAgentResult::Fail(TEXT("Player has no inventory component"));
			}

			if (!Params.Has(TEXT("slot_index")) || !Params.Has(TEXT("amount")))
			{
				return FUWAgentResult::Fail(TEXT("slot_index and amount are required"));
			}

			int32 SlotIndex = Params.GetInt(TEXT("slot_index"));
			int32 Amount = Params.GetInt(TEXT("amount"));

			if (Amount < 1)
			{
				return FUWAgentResult::Fail(TEXT("amount must be >= 1"));
			}

			// Call SplitStack(int32 SlotIndex, int32 SplitCount, int32 TargetSlot) -> bool
			UFunction* SplitFunc = InvComp->GetClass()->FindFunctionByName(TEXT("SplitStack"));
			if (!SplitFunc)
			{
				return FUWAgentResult::Fail(TEXT("SplitStack function not found"));
			}

			struct FSplitParams
			{
				int32 SlotIndex;
				int32 SplitCount;
				int32 TargetSlot;
				bool ReturnValue;
			};
			FSplitParams CallParams;
			CallParams.SlotIndex = SlotIndex;
			CallParams.SplitCount = Amount;
			CallParams.TargetSlot = -1; // auto-find empty slot
			CallParams.ReturnValue = false;

			InvComp->ProcessEvent(SplitFunc, &CallParams);

			if (CallParams.ReturnValue)
			{
				return FUWAgentResult::Ok(FString::Printf(TEXT("Split %d items from slot %d"), Amount, SlotIndex));
			}
			return FUWAgentResult::Fail(FString::Printf(TEXT("Failed to split stack at slot %d (not enough items or no free slot)"), SlotIndex));
		});
	}
}
