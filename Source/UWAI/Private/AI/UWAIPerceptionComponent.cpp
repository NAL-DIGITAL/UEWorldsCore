// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWAIPerceptionComponent.h"
#include "UWAI.h"

UUWAIPerceptionComponent::UUWAIPerceptionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f; // 4 Hz is enough for cleanup
}

void UUWAIPerceptionComponent::ReceiveStimulus(const FUWAIStimulus& Stimulus)
{
	// Filter by accepted types (empty container = accept all)
	if (AcceptedStimulusTypes.Num() > 0 && !AcceptedStimulusTypes.HasTag(Stimulus.StimulusType))
	{
		return;
	}

	// Filter by strength threshold
	if (Stimulus.Strength < PerceptionThreshold)
	{
		return;
	}

	AActor* SourceActor = Stimulus.Source.Get();
	if (!SourceActor)
	{
		return;
	}

	// Don't perceive self
	if (SourceActor == GetOwner())
	{
		return;
	}

	const TWeakObjectPtr<AActor> WeakSource(SourceActor);
	const double CurrentTime = GetWorld()->GetTimeSeconds();

	FUWAIPerceivedActor* Existing = PerceivedActors.Find(WeakSource);
	if (Existing)
	{
		// Update existing perception
		Existing->ActiveSenses.AddTag(Stimulus.StimulusType);
		Existing->MaxStrength = FMath::Max(Existing->MaxStrength, Stimulus.Strength);
		Existing->LastPerceivedTime = CurrentTime;
		Existing->LastKnownLocation = Stimulus.Location;
	}
	else
	{
		// New perception
		FUWAIPerceivedActor NewEntry;
		NewEntry.Actor = WeakSource;
		NewEntry.ActiveSenses.AddTag(Stimulus.StimulusType);
		NewEntry.MaxStrength = Stimulus.Strength;
		NewEntry.FirstPerceivedTime = CurrentTime;
		NewEntry.LastPerceivedTime = CurrentTime;
		NewEntry.LastKnownLocation = Stimulus.Location;

		PerceivedActors.Add(WeakSource, NewEntry);

		UE_LOG(LogUWAI, Verbose, TEXT("UWAIPerception [%s]: Perceived new actor %s via %s"),
			*GetOwner()->GetName(), *SourceActor->GetName(), *Stimulus.StimulusType.ToString());

		OnActorPerceived.Broadcast(SourceActor, Stimulus);
	}
}

TArray<FUWAIPerceivedActor> UUWAIPerceptionComponent::GetPerceivedActors() const
{
	TArray<FUWAIPerceivedActor> Result;
	Result.Reserve(PerceivedActors.Num());

	for (const auto& Pair : PerceivedActors)
	{
		if (Pair.Key.IsValid())
		{
			Result.Add(Pair.Value);
		}
	}
	return Result;
}

bool UUWAIPerceptionComponent::IsActorPerceived(AActor* Actor) const
{
	if (!Actor) return false;
	const TWeakObjectPtr<AActor> Weak(Actor);
	return PerceivedActors.Contains(Weak) && Weak.IsValid();
}

bool UUWAIPerceptionComponent::GetPerceivedActorData(AActor* Actor, FUWAIPerceivedActor& OutData) const
{
	if (!Actor) return false;
	const TWeakObjectPtr<AActor> Weak(Actor);
	const FUWAIPerceivedActor* Found = PerceivedActors.Find(Weak);
	if (Found && Weak.IsValid())
	{
		OutData = *Found;
		return true;
	}
	return false;
}

AActor* UUWAIPerceptionComponent::GetNearestPerceivedActor(FGameplayTag SenseFilter) const
{
	const AActor* Owner = GetOwner();
	if (!Owner) return nullptr;

	const FVector OwnerLocation = Owner->GetActorLocation();
	AActor* Nearest = nullptr;
	float NearestDistSq = FLT_MAX;

	for (const auto& Pair : PerceivedActors)
	{
		AActor* Actor = Pair.Key.Get();
		if (!Actor) continue;

		// Filter by sense type if specified
		if (SenseFilter.IsValid() && !Pair.Value.ActiveSenses.HasTag(SenseFilter))
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(OwnerLocation, Actor->GetActorLocation());
		if (DistSq < NearestDistSq)
		{
			NearestDistSq = DistSq;
			Nearest = Actor;
		}
	}

	return Nearest;
}

void UUWAIPerceptionComponent::ForgetActor(AActor* Actor)
{
	if (!Actor) return;
	const TWeakObjectPtr<AActor> Weak(Actor);
	if (PerceivedActors.Remove(Weak) > 0)
	{
		UE_LOG(LogUWAI, Verbose, TEXT("UWAIPerception [%s]: Force-forgot actor %s"),
			*GetOwner()->GetName(), *Actor->GetName());
		OnActorForgotten.Broadcast(Actor);
	}
}

void UUWAIPerceptionComponent::ClearPerception()
{
	for (auto& Pair : PerceivedActors)
	{
		AActor* Actor = Pair.Key.Get();
		if (Actor)
		{
			OnActorForgotten.Broadcast(Actor);
		}
	}
	PerceivedActors.Empty();
}

void UUWAIPerceptionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	CleanupExpiredPerceptions();
}

void UUWAIPerceptionComponent::CleanupExpiredPerceptions()
{
	const double CurrentTime = GetWorld()->GetTimeSeconds();
	const double ForgetThreshold = CurrentTime - ForgetTime;

	TArray<TWeakObjectPtr<AActor>> ToRemove;

	for (auto& Pair : PerceivedActors)
	{
		if (!Pair.Key.IsValid() || Pair.Value.LastPerceivedTime < ForgetThreshold)
		{
			ToRemove.Add(Pair.Key);
		}
	}

	for (const auto& Key : ToRemove)
	{
		AActor* Actor = Key.Get();
		PerceivedActors.Remove(Key);

		if (Actor)
		{
			UE_LOG(LogUWAI, Verbose, TEXT("UWAIPerception [%s]: Forgot actor %s (expired)"),
				*GetOwner()->GetName(), *Actor->GetName());
			OnActorForgotten.Broadcast(Actor);
		}
	}
}
