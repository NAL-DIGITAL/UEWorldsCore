// Copyright NALWorlds Team. All Rights Reserved.

#include "UWBiomeComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Core/UWSimulationTags.h"

TMap<TWeakObjectPtr<UWorld>, TArray<TWeakObjectPtr<UUWBiomeComponent>>> UUWBiomeComponent::Registry;

UUWBiomeComponent::UUWBiomeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWBiomeComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UWorld* World = GetWorld())
	{
		Registry.FindOrAdd(World).Add(this);
	}
}

void UUWBiomeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (TArray<TWeakObjectPtr<UUWBiomeComponent>>* List = Registry.Find(World))
		{
			List->RemoveAll([this](const TWeakObjectPtr<UUWBiomeComponent>& Ptr)
			{
				return !Ptr.IsValid() || Ptr.Get() == this;
			});
			if (List->Num() == 0)
			{
				Registry.Remove(World);
			}
		}
	}

	Super::EndPlay(EndPlayReason);
}

FGameplayTag UUWBiomeComponent::GetBiomeAt(const UObject* WorldContextObject, const FVector& Location)
{
	const FGameplayTag DefaultBiome = UWTags::Biome_Grassland.GetTag();

	if (!WorldContextObject)
	{
		return DefaultBiome;
	}

	UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return DefaultBiome;
	}

	const TArray<TWeakObjectPtr<UUWBiomeComponent>>* List = Registry.Find(World);
	if (!List || List->Num() == 0)
	{
		return DefaultBiome;
	}

	float BestDistSq = TNumericLimits<float>::Max();
	FGameplayTag BestTag = DefaultBiome;
	bool bAnyHit = false;

	for (const TWeakObjectPtr<UUWBiomeComponent>& WeakComp : *List)
	{
		const UUWBiomeComponent* Comp = WeakComp.Get();
		if (!Comp)
		{
			continue;
		}

		const AActor* Owner = Comp->GetOwner();
		if (!Owner)
		{
			continue;
		}

		const FVector ActorLoc = Owner->GetActorLocation();
		const float DistSq = FVector::DistSquared(ActorLoc, Location);
		const float RadSq = Comp->RadiusCm * Comp->RadiusCm;
		if (DistSq <= RadSq && DistSq < BestDistSq && Comp->BiomeTag.IsValid())
		{
			BestDistSq = DistSq;
			BestTag = Comp->BiomeTag;
			bAnyHit = true;
		}
	}

	return bAnyHit ? BestTag : DefaultBiome;
}
