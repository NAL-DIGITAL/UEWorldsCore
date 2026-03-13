// Copyright NALWorlds Team. All Rights Reserved.

#include "Quest/UWQuest.h"
#include "Character/UWCharacter.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWItem.h"

FPrimaryAssetId UUWQuest::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("UWQuest"), GetFName());
}

FUWQuestObjective UUWQuest::GetObjective(FName ObjectiveID) const
{
	for (const FUWQuestObjective& Objective : Objectives)
	{
		if (Objective.ObjectiveID == ObjectiveID)
		{
			return Objective;
		}
	}
	return FUWQuestObjective();
}

int32 UUWQuest::GetRequiredObjectiveCount() const
{
	int32 Count = 0;
	for (const FUWQuestObjective& Objective : Objectives)
	{
		if (!Objective.bOptional)
		{
			Count++;
		}
	}
	return Count;
}

bool UUWQuest::CanStart(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	AUWCharacter* Character = Cast<AUWCharacter>(Actor);

	// Check metric requirement
	if (!Requirements.RequiredMetric.IsNone() && Character)
	{
		const float CurrentValue = Character->GetMetricValue(Requirements.RequiredMetric);
		if (CurrentValue < Requirements.MinValue)
		{
			return false;
		}
	}

	// Check tag requirements
	if (Requirements.RequiredTags.Num() > 0)
	{
		FGameplayTagContainer ActorTags;
		if (IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Actor))
		{
			TagInterface->GetOwnedGameplayTags(ActorTags);
		}

		if (!ActorTags.HasAll(Requirements.RequiredTags))
		{
			return false;
		}
	}

	// Check required items
	if (Requirements.RequiredItems.Num() > 0 && Character)
	{
		if (UUWInventoryComponent* Inventory = Character->FindComponentByClass<UUWInventoryComponent>())
		{
			for (const TSoftObjectPtr<UUWItem>& ItemPtr : Requirements.RequiredItems)
			{
				if (UUWItem* Item = ItemPtr.Get())
				{
					if (!Inventory->HasItem(Item))
					{
						return false;
					}
				}
			}
		}
		else
		{
			return false;
		}
	}

	// Note: RequiredQuests check should be done by QuestComponent
	// as it tracks completed quests

	return true;
}

FText UUWQuest::GetCategoryName() const
{
	switch (Category)
	{
	case EUWQuestCategory::Main:
		return NSLOCTEXT("UWQuest", "Category_Main", "Main Quest");
	case EUWQuestCategory::Side:
		return NSLOCTEXT("UWQuest", "Category_Side", "Side Quest");
	case EUWQuestCategory::Daily:
		return NSLOCTEXT("UWQuest", "Category_Daily", "Daily Quest");
	case EUWQuestCategory::Weekly:
		return NSLOCTEXT("UWQuest", "Category_Weekly", "Weekly Quest");
	case EUWQuestCategory::Event:
		return NSLOCTEXT("UWQuest", "Category_Event", "Event Quest");
	case EUWQuestCategory::Hidden:
		return NSLOCTEXT("UWQuest", "Category_Hidden", "Hidden Quest");
	default:
		return NSLOCTEXT("UWQuest", "Category_Unknown", "Quest");
	}
}

FText UUWQuest::GetDifficultyText() const
{
	FString Stars;
	for (int32 i = 0; i < Difficulty; i++)
	{
		Stars += TEXT("*");
	}
	return FText::FromString(Stars);
}
