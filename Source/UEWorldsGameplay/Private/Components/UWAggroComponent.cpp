// Copyright NALWorlds Team. All Rights Reserved.

#include "Components/UWAggroComponent.h"
#include "GameFramework/Actor.h"

UUWAggroComponent::UUWAggroComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UUWAggroComponent::AddThreat(AActor* Source, float Amount)
{
	if (!Source || Amount <= 0.0f)
	{
		return;
	}

	TWeakObjectPtr<AActor> WeakSource(Source);
	float& CurrentThreat = ThreatTable.FindOrAdd(WeakSource, 0.0f);
	CurrentThreat += Amount;
}

AActor* UUWAggroComponent::GetHighestThreatTarget() const
{
	// If a taunt is active, return the taunt source unconditionally
	if (TauntSource.IsValid())
	{
		return TauntSource.Get();
	}

	AActor* BestTarget = nullptr;
	float HighestThreat = 0.0f;

	for (const auto& Entry : ThreatTable)
	{
		if (!Entry.Key.IsValid())
		{
			continue;
		}

		if (Entry.Value > HighestThreat)
		{
			HighestThreat = Entry.Value;
			BestTarget = Entry.Key.Get();
		}
	}

	return BestTarget;
}

void UUWAggroComponent::ClearThreatTable()
{
	ThreatTable.Empty();
	TauntSource = nullptr;
}

float UUWAggroComponent::GetThreatForActor(AActor* Source) const
{
	if (!Source)
	{
		return 0.0f;
	}

	const TWeakObjectPtr<AActor> WeakSource(Source);
	const float* Found = ThreatTable.Find(WeakSource);
	return Found ? *Found : 0.0f;
}

void UUWAggroComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (ThreatTable.Num() == 0)
	{
		return;
	}

	const AActor* Owner = GetOwner();
	const FVector OwnerLocation = Owner ? Owner->GetActorLocation() : FVector::ZeroVector;
	const float AggroRadiusSq = AggroRadius * AggroRadius;
	const float DecayThisFrame = ThreatDecayRate * DeltaTime;

	// Collect keys to remove after iteration
	TArray<TWeakObjectPtr<AActor>> ToRemove;

	for (auto& Entry : ThreatTable)
	{
		// Remove stale (destroyed) actors
		if (!Entry.Key.IsValid())
		{
			ToRemove.Add(Entry.Key);
			continue;
		}

		// Remove actors outside aggro radius
		if (Owner)
		{
			const float DistSq = FVector::DistSquared(OwnerLocation, Entry.Key->GetActorLocation());
			if (DistSq > AggroRadiusSq)
			{
				ToRemove.Add(Entry.Key);
				continue;
			}
		}

		// Decay threat
		Entry.Value -= DecayThisFrame;
		if (Entry.Value <= 0.0f)
		{
			ToRemove.Add(Entry.Key);
		}
	}

	for (const auto& Key : ToRemove)
	{
		ThreatTable.Remove(Key);
	}
}
