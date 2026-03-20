// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWAffordanceEnvQuery.h"
#include "EnvironmentQuery/EnvQueryTypes.h"
#include "EnvironmentQuery/Contexts/EnvQueryContext_Querier.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_Actor.h"
#include "GameplayTagAssetInterface.h"
#include "EngineUtils.h"

UUWAffordanceEnvQuery::UUWAffordanceEnvQuery()
{
	ItemType = UEnvQueryItemType_Actor::StaticClass();
	SearchCenter = UEnvQueryContext_Querier::StaticClass();
}

void UUWAffordanceEnvQuery::GenerateItems(FEnvQueryInstance& QueryInstance) const
{
	UObject* QuerierObj = QueryInstance.Owner.Get();
	if (!QuerierObj)
	{
		return;
	}

	UWorld* World = GEngine->GetWorldFromContextObject(QuerierObj, EGetWorldErrorMode::LogAndReturnNull);
	if (!World)
	{
		return;
	}

	// Get search center location
	TArray<FVector> CenterLocations;
	QueryInstance.PrepareContext(SearchCenter, CenterLocations);
	if (CenterLocations.Num() == 0)
	{
		return;
	}
	const FVector Center = CenterLocations[0];
	const float RadiusSq = SearchRadius * SearchRadius;

	// Iterate world actors and filter by affordance tags
	TArray<AActor*> MatchingActors;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor || Actor->IsPendingKillPending())
		{
			continue;
		}

		// Distance check
		const float DistSq = FVector::DistSquared(Actor->GetActorLocation(), Center);
		if (DistSq > RadiusSq)
		{
			continue;
		}

		// Must implement IGameplayTagAssetInterface
		const IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Actor);
		if (!TagInterface)
		{
			continue;
		}

		FGameplayTagContainer ActorTags;
		TagInterface->GetOwnedGameplayTags(ActorTags);

		// Must have ALL required affordances
		if (RequiredAffordances.Num() > 0 && !ActorTags.HasAll(RequiredAffordances))
		{
			continue;
		}

		// Must NOT have any excluded tags
		if (ExcludedTags.Num() > 0 && ActorTags.HasAny(ExcludedTags))
		{
			continue;
		}

		MatchingActors.Add(Actor);
	}

	// Add matching actors to the query instance
	for (AActor* Actor : MatchingActors)
	{
		QueryInstance.AddItemData<UEnvQueryItemType_Actor>(Actor);
	}
}

FText UUWAffordanceEnvQuery::GetDescriptionTitle() const
{
	return FText::FromString(FString::Printf(TEXT("UW Affordance: %s"),
		RequiredAffordances.Num() > 0 ? *RequiredAffordances.ToStringSimple() : TEXT("(any)")));
}

FText UUWAffordanceEnvQuery::GetDescriptionDetails() const
{
	return FText::FromString(FString::Printf(TEXT("Radius: %.0f"), SearchRadius));
}
