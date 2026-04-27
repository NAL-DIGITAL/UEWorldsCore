// Copyright NALWorlds Team. All Rights Reserved.

#include "Save/UWSaveHelpers.h"
#include "Character/UWCharacter.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWItem.h"
#include "Quest/UWQuestComponent.h"
#include "Quest/UWQuest.h"

FUWSavedCharacter UUWSaveHelpers::SaveCharacterData(AUWCharacter* Character)
{
	FUWSavedCharacter SavedData;

	if (!Character)
	{
		return SavedData;
	}

	SavedData.CharacterClass = FSoftClassPath(Character->GetClass());
	SavedData.Transform = Character->GetActorTransform();
	SavedData.Tags = Character->CharacterTags;

	if (UWorld* World = Character->GetWorld())
	{
		SavedData.LevelName = *World->GetMapName();
	}

	// Save metrics
	auto SaveMetric = [&SavedData](const FUWCharacterMetric& Metric)
	{
		FUWSavedMetric Saved;
		Saved.MetricName = Metric.MetricName;
		Saved.CurrentValue = Metric.CurrentValue;
		Saved.MaxValue = Metric.MaxValue;
		SavedData.Metrics.Add(Saved);
	};

	SaveMetric(Character->Health);
	SaveMetric(Character->Stamina);

	for (const FUWCharacterMetric& Metric : Character->CustomMetrics)
	{
		SaveMetric(Metric);
	}

	// Save inventory if present
	if (UUWInventoryComponent* Inventory = Character->FindComponentByClass<UUWInventoryComponent>())
	{
		SavedData.Inventory = SaveInventoryData(Inventory);
	}

	// Save quests if present
	if (UUWQuestComponent* Quests = Character->FindComponentByClass<UUWQuestComponent>())
	{
		SavedData.Quests = SaveQuestData(Quests);
	}

	return SavedData;
}

bool UUWSaveHelpers::LoadCharacterData(AUWCharacter* Character, const FUWSavedCharacter& SavedData)
{
	if (!Character)
	{
		return false;
	}

	Character->CharacterTags = SavedData.Tags;
	Character->SetActorTransform(SavedData.Transform);

	// Load metrics
	for (const FUWSavedMetric& Saved : SavedData.Metrics)
	{
		if (Saved.MetricName == Character->Health.MetricName)
		{
			Character->Health.CurrentValue = Saved.CurrentValue;
			Character->Health.MaxValue = Saved.MaxValue;
		}
		else if (Saved.MetricName == Character->Stamina.MetricName)
		{
			Character->Stamina.CurrentValue = Saved.CurrentValue;
			Character->Stamina.MaxValue = Saved.MaxValue;
		}
		else
		{
			for (FUWCharacterMetric& Metric : Character->CustomMetrics)
			{
				if (Metric.MetricName == Saved.MetricName)
				{
					Metric.CurrentValue = Saved.CurrentValue;
					Metric.MaxValue = Saved.MaxValue;
					break;
				}
			}
		}
	}

	// Load inventory if present
	if (UUWInventoryComponent* Inventory = Character->FindComponentByClass<UUWInventoryComponent>())
	{
		LoadInventoryData(Inventory, SavedData.Inventory);
	}

	// Load quests if present
	if (UUWQuestComponent* Quests = Character->FindComponentByClass<UUWQuestComponent>())
	{
		LoadQuestData(Quests, SavedData.Quests);
	}

	return true;
}

FUWSavedInventory UUWSaveHelpers::SaveInventoryData(UUWInventoryComponent* Inventory)
{
	FUWSavedInventory SavedData;

	if (!Inventory)
	{
		return SavedData;
	}

	SavedData.CurrentWeight = Inventory->GetCurrentWeight();

	// Save slots
	const TArray<FUWInventorySlot>& Slots = Inventory->GetSlots();
	for (const FUWInventorySlot& Slot : Slots)
	{
		FUWSavedInventorySlot SavedSlot;
		SavedSlot.SlotIndex = Slot.SlotIndex;
		SavedSlot.bLocked = Slot.bLocked;

		if (Slot.ItemStack.Item)
		{
			SavedSlot.ItemStack.ItemPath = FSoftObjectPath(Slot.ItemStack.Item);
			SavedSlot.ItemStack.Count = Slot.ItemStack.Count;
			SavedSlot.ItemStack.InstanceID = Slot.ItemStack.InstanceID;
			SavedSlot.ItemStack.Durability = Slot.ItemStack.Durability;
			SavedSlot.ItemStack.CustomData = Slot.ItemStack.CustomData;
		}

		SavedData.Slots.Add(SavedSlot);
	}

	// Save equipment — iterate actual equipped entries (tag-based, no enum)
	for (const FUWEquipmentEntry& Entry : Inventory->GetEquippedItems())
	{
		if (Entry.ItemStack.Item)
		{
			FUWSavedEquipment SavedEquip;
			SavedEquip.SlotTag = Entry.SlotTag;
			SavedEquip.ItemStack.ItemPath = FSoftObjectPath(Entry.ItemStack.Item);
			SavedEquip.ItemStack.Count = Entry.ItemStack.Count;
			SavedEquip.ItemStack.InstanceID = Entry.ItemStack.InstanceID;
			SavedEquip.ItemStack.Durability = Entry.ItemStack.Durability;
			SavedEquip.ItemStack.CustomData = Entry.ItemStack.CustomData;
			SavedData.Equipment.Add(SavedEquip);
		}
	}

	return SavedData;
}

bool UUWSaveHelpers::LoadInventoryData(UUWInventoryComponent* Inventory, const FUWSavedInventory& SavedData)
{
	if (!Inventory)
	{
		return false;
	}

	Inventory->ClearAll();

	// Load slots
	for (const FUWSavedInventorySlot& SavedSlot : SavedData.Slots)
	{
		if (SavedSlot.ItemStack.ItemPath.IsValid())
		{
			if (UUWItem* Item = Cast<UUWItem>(SavedSlot.ItemStack.ItemPath.TryLoad()))
			{
				FUWItemStack Stack;
				Stack.Item = Item;
				Stack.Count = SavedSlot.ItemStack.Count;
				Stack.InstanceID = SavedSlot.ItemStack.InstanceID;
				Stack.Durability = SavedSlot.ItemStack.Durability;
				Stack.CustomData = SavedSlot.ItemStack.CustomData;

				Inventory->AddItemStack(Stack, SavedSlot.SlotIndex);
			}
		}
	}

	// Load equipment
	for (const FUWSavedEquipment& SavedEquip : SavedData.Equipment)
	{
		if (SavedEquip.ItemStack.ItemPath.IsValid())
		{
			if (UUWItem* Item = Cast<UUWItem>(SavedEquip.ItemStack.ItemPath.TryLoad()))
			{
				// Find the item in inventory and equip it
				int32 SlotIndex = Inventory->FindItemSlot(Item);
				if (SlotIndex >= 0)
				{
					Inventory->EquipItem(SlotIndex);
				}
			}
		}
	}

	return true;
}

FUWSavedQuestData UUWSaveHelpers::SaveQuestData(UUWQuestComponent* QuestComponent)
{
	FUWSavedQuestData SavedData;

	if (!QuestComponent)
	{
		return SavedData;
	}

	// Save active quests
	for (const FUWQuestInstance& Instance : QuestComponent->GetActiveQuests())
	{
		if (!Instance.Quest)
		{
			continue;
		}

		FUWSavedQuest SavedQuest;
		SavedQuest.QuestPath = FSoftObjectPath(Instance.Quest);
		SavedQuest.State = static_cast<uint8>(Instance.State);
		SavedQuest.ElapsedTime = Instance.StartTime;
		SavedQuest.TimeRemaining = Instance.TimeRemaining;
		SavedQuest.CurrentStage = Instance.CurrentStage;

		for (const FUWObjectiveProgress& Obj : Instance.Objectives)
		{
			FUWSavedObjective SavedObj;
			SavedObj.ObjectiveID = Obj.ObjectiveID;
			SavedObj.CurrentCount = Obj.CurrentCount;
			SavedObj.bCompleted = Obj.bCompleted;
			SavedObj.bFailed = Obj.bFailed;
			SavedObj.bDiscovered = Obj.bDiscovered;
			SavedObj.TimeRemaining = Obj.TimeRemaining;
			SavedQuest.Objectives.Add(SavedObj);
		}

		SavedData.ActiveQuests.Add(SavedQuest);
	}

	// Save completed quest IDs directly (FName is trivially serializable)
	for (const FName& QuestID : QuestComponent->GetCompletedQuestIDs())
	{
		SavedData.CompletedQuestIDs.Add(QuestID);
	}

	// Save failed quest IDs
	for (const FName& QuestID : QuestComponent->GetFailedQuestIDs())
	{
		SavedData.FailedQuestIDs.Add(QuestID);
	}

	return SavedData;
}

bool UUWSaveHelpers::LoadQuestData(UUWQuestComponent* QuestComponent, const FUWSavedQuestData& SavedData)
{
	if (!QuestComponent)
	{
		return false;
	}

	// Migrate legacy CompletedQuests (FSoftObjectPath) to CompletedQuestIDs (FName) if needed
	TArray<FName> MergedCompletedIDs = SavedData.CompletedQuestIDs;
	if (MergedCompletedIDs.Num() == 0 && SavedData.CompletedQuests.Num() > 0)
	{
		for (const FSoftObjectPath& QuestPath : SavedData.CompletedQuests)
		{
			if (QuestPath.IsValid())
			{
				// Extract quest ID from the asset name (last segment of the path)
				FName QuestID = *FPaths::GetBaseFilename(QuestPath.GetAssetPathString());
				MergedCompletedIDs.AddUnique(QuestID);
			}
		}
	}

	TArray<FName> MergedFailedIDs = SavedData.FailedQuestIDs;
	if (MergedFailedIDs.Num() == 0 && SavedData.FailedQuests.Num() > 0)
	{
		for (const FSoftObjectPath& QuestPath : SavedData.FailedQuests)
		{
			if (QuestPath.IsValid())
			{
				FName QuestID = *FPaths::GetBaseFilename(QuestPath.GetAssetPathString());
				MergedFailedIDs.AddUnique(QuestID);
			}
		}
	}

	// Restore completed quest IDs first (so CanAcceptQuest works for non-repeatable quests)
	QuestComponent->RestoreCompletedQuestIDs(MergedCompletedIDs);
	QuestComponent->RestoreFailedQuestIDs(MergedFailedIDs);

	// Restore active quests
	for (const FUWSavedQuest& SavedQuest : SavedData.ActiveQuests)
	{
		if (SavedQuest.QuestPath.IsValid())
		{
			if (UUWQuest* Quest = Cast<UUWQuest>(SavedQuest.QuestPath.TryLoad()))
			{
				// Accept the quest to recreate the instance
				if (QuestComponent->AcceptQuest(Quest))
				{
					// Restore objective progress
					for (const FUWSavedObjective& SavedObj : SavedQuest.Objectives)
					{
						if (SavedObj.bCompleted)
						{
							QuestComponent->CompleteObjective(Quest, SavedObj.ObjectiveID);
						}
						else
						{
							QuestComponent->SetObjectiveProgress(Quest, SavedObj.ObjectiveID, SavedObj.CurrentCount);
						}
					}
				}
			}
		}
	}

	return true;
}
