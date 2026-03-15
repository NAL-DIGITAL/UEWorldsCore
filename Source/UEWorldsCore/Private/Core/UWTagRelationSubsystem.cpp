// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWTagRelationSubsystem.h"
#include "UEWorldsCore.h"
#include "Engine/DataTable.h"

UUWTagRelationSubsystem* UUWTagRelationSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
	if (!World)
	{
		return nullptr;
	}

	UGameInstance* GI = World->GetGameInstance();
	return GI ? GI->GetSubsystem<UUWTagRelationSubsystem>() : nullptr;
}

void UUWTagRelationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogUEWorldsCore, Log, TEXT("UWTagRelationSubsystem initialized"));
}

void UUWTagRelationSubsystem::Deinitialize()
{
	ImpliesIndex.Empty();
	ReactsIndex.Empty();
	SatisfiesByNeedIndex.Empty();
	SatisfiesByAffordanceIndex.Empty();
	AllRelations.Empty();

	Super::Deinitialize();
	UE_LOG(LogUEWorldsCore, Log, TEXT("UWTagRelationSubsystem deinitialized"));
}

bool UUWTagRelationSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return true;
}

// ========== Registration ==========

void UUWTagRelationSubsystem::RegisterRelation(const FUWTagRelation& Relation)
{
	if (!Relation.SourceTag.IsValid() || !Relation.TargetTag.IsValid())
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("UWTagRelationSubsystem: Skipping relation with invalid tags"));
		return;
	}

	AllRelations.Add(Relation);
	IndexRelation(Relation);
}

void UUWTagRelationSubsystem::LoadRelationsFromDataTable(UDataTable* DataTable)
{
	if (!DataTable)
	{
		return;
	}

	const FString ContextString(TEXT("UWTagRelationSubsystem::LoadRelationsFromDataTable"));
	TArray<FUWTagRelation*> RowArray;
	DataTable->GetAllRows<FUWTagRelation>(ContextString, RowArray);

	for (const FUWTagRelation* Row : RowArray)
	{
		if (Row)
		{
			RegisterRelation(*Row);
		}
	}

	UE_LOG(LogUEWorldsCore, Log, TEXT("Loaded %d tag relations from DataTable '%s'"),
		RowArray.Num(), *DataTable->GetName());
}

void UUWTagRelationSubsystem::UnregisterRelationsBySource(FGameplayTag SourceTag)
{
	AllRelations.RemoveAll([&SourceTag](const FUWTagRelation& R) { return R.SourceTag == SourceTag; });

	ImpliesIndex.Remove(SourceTag);
	ReactsIndex.Remove(SourceTag);
	SatisfiesByAffordanceIndex.Remove(SourceTag);

	// Rebuild need index (no efficient partial removal for TMultiMap by value)
	SatisfiesByNeedIndex.Empty();
	for (const FUWTagRelation& R : AllRelations)
	{
		if (R.RelationType == EUWRelationType::SATISFIES)
		{
			SatisfiesByNeedIndex.Add(R.TargetTag, R);
		}
	}
}

void UUWTagRelationSubsystem::ClearAllRelations()
{
	ImpliesIndex.Empty();
	ReactsIndex.Empty();
	SatisfiesByNeedIndex.Empty();
	SatisfiesByAffordanceIndex.Empty();
	AllRelations.Empty();
}

// ========== IMPLIES ==========

int32 UUWTagRelationSubsystem::ExpandImplications(FGameplayTagContainer& InOutTags) const
{
	int32 Added = 0;
	FGameplayTagContainer ToProcess = InOutTags;
	FGameplayTagContainer AlreadyProcessed;

	// Iterate until no new tags are discovered (handles transitive implications)
	while (ToProcess.Num() > 0)
	{
		FGameplayTagContainer NewlyDiscovered;

		for (const FGameplayTag& Tag : ToProcess)
		{
			if (AlreadyProcessed.HasTagExact(Tag))
			{
				continue;
			}
			AlreadyProcessed.AddTag(Tag);

			TArray<FUWTagRelation> Found;
			ImpliesIndex.MultiFind(Tag, Found);

			for (const FUWTagRelation& Relation : Found)
			{
				if (!InOutTags.HasTagExact(Relation.TargetTag))
				{
					InOutTags.AddTag(Relation.TargetTag);
					NewlyDiscovered.AddTag(Relation.TargetTag);
					Added++;
				}
			}
		}

		ToProcess = NewlyDiscovered;
	}

	return Added;
}

FGameplayTagContainer UUWTagRelationSubsystem::GetImpliedTags(FGameplayTag SourceTag) const
{
	FGameplayTagContainer Result;

	TArray<FUWTagRelation> Found;
	ImpliesIndex.MultiFind(SourceTag, Found);

	for (const FUWTagRelation& Relation : Found)
	{
		Result.AddTag(Relation.TargetTag);
	}

	return Result;
}

// ========== REACTS ==========

FUWReactionResult UUWTagRelationSubsystem::EvaluateReactions(FGameplayTag SignalTag, const FGameplayTagContainer& ObjectTags) const
{
	FUWReactionResult Result;

	TArray<FUWTagRelation> Found;
	ReactsIndex.MultiFind(SignalTag, Found);

	for (const FUWTagRelation& Relation : Found)
	{
		// If a condition is specified, check that the object has it
		if (Relation.ConditionTag.IsValid() && !ObjectTags.HasTag(Relation.ConditionTag))
		{
			continue;
		}

		// Weight 0 means explicitly no reaction
		if (Relation.Weight <= 0.0f)
		{
			continue;
		}

		Result.MatchedRelations.Add(Relation);

		if (Relation.bRemoveTarget)
		{
			Result.TagsToRemove.AddTag(Relation.TargetTag);
		}
		else
		{
			Result.TagsToAdd.AddTag(Relation.TargetTag);
		}
	}

	return Result;
}

// ========== SATISFIES ==========

TArray<FUWTagRelation> UUWTagRelationSubsystem::QuerySatisfiers(FGameplayTag NeedTag) const
{
	TArray<FUWTagRelation> Result;
	SatisfiesByNeedIndex.MultiFind(NeedTag, Result);

	// Sort by weight descending — best satisfiers first
	Result.Sort([](const FUWTagRelation& A, const FUWTagRelation& B) { return A.Weight > B.Weight; });

	return Result;
}

TArray<FUWTagRelation> UUWTagRelationSubsystem::QueryNeedsSatisfiedBy(FGameplayTag AffordanceTag) const
{
	TArray<FUWTagRelation> Result;
	SatisfiesByAffordanceIndex.MultiFind(AffordanceTag, Result);

	Result.Sort([](const FUWTagRelation& A, const FUWTagRelation& B) { return A.Weight > B.Weight; });

	return Result;
}

// ========== Debug / Query ==========

int32 UUWTagRelationSubsystem::GetRelationCount() const
{
	return AllRelations.Num();
}

TArray<FUWTagRelation> UUWTagRelationSubsystem::GetRelationsByType(EUWRelationType Type) const
{
	return AllRelations.FilterByPredicate([Type](const FUWTagRelation& R) { return R.RelationType == Type; });
}

// ========== Private ==========

void UUWTagRelationSubsystem::IndexRelation(const FUWTagRelation& Relation)
{
	switch (Relation.RelationType)
	{
	case EUWRelationType::IMPLIES:
		ImpliesIndex.Add(Relation.SourceTag, Relation);
		break;

	case EUWRelationType::REACTS:
		ReactsIndex.Add(Relation.SourceTag, Relation);
		break;

	case EUWRelationType::SATISFIES:
		SatisfiesByNeedIndex.Add(Relation.TargetTag, Relation);
		SatisfiesByAffordanceIndex.Add(Relation.SourceTag, Relation);
		break;
	}
}
