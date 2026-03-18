// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWEpisodicMemoryComponent.h"
#include "UWAI.h"

UUWEpisodicMemoryComponent::UUWEpisodicMemoryComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 5.0f; // 0.2 Hz — cleanup only
}

void UUWEpisodicMemoryComponent::RecordEpisode(FGameplayTag EventTag,
	const TArray<AActor*>& InActors, FVector Location, float EmotionalImpact, FGameplayTag Outcome)
{
	if (!EventTag.IsValid())
	{
		return;
	}

	// Evict oldest if at capacity
	while (Episodes.Num() >= MaxEpisodes)
	{
		Episodes.RemoveAt(0);
	}

	FUWEpisode Episode;
	Episode.EventTag = EventTag;
	Episode.Location = Location;
	Episode.EmotionalImpact = FMath::Clamp(EmotionalImpact, 0.0f, 1.0f);
	Episode.Outcome = Outcome;
	Episode.Timestamp = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	Episode.Lifetime = DefaultLifetime;

	for (AActor* Actor : InActors)
	{
		if (Actor)
		{
			Episode.Actors.Add(Actor);
		}
	}

	Episodes.Add(Episode);
	OnEpisodeRecorded.Broadcast(Episode);

	UE_LOG(LogUWAI, Verbose, TEXT("EpisodicMemory [%s]: Recorded episode %s (impact=%.2f, actors=%d)"),
		*GetOwner()->GetName(), *EventTag.ToString(), EmotionalImpact, InActors.Num());
}

TArray<FUWEpisode> UUWEpisodicMemoryComponent::RecallByTag(FGameplayTag EventTag) const
{
	TArray<FUWEpisode> Result;
	const double CurrentTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	for (const FUWEpisode& Ep : Episodes)
	{
		if (!Ep.IsExpired(CurrentTime) && Ep.EventTag.MatchesTag(EventTag))
		{
			Result.Add(Ep);
		}
	}
	return Result;
}

TArray<FUWEpisode> UUWEpisodicMemoryComponent::RecallByActor(AActor* Actor) const
{
	TArray<FUWEpisode> Result;
	if (!Actor)
	{
		return Result;
	}

	const double CurrentTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	for (const FUWEpisode& Ep : Episodes)
	{
		if (Ep.IsExpired(CurrentTime))
		{
			continue;
		}
		for (const auto& EpActor : Ep.Actors)
		{
			if (EpActor == Actor)
			{
				Result.Add(Ep);
				break;
			}
		}
	}
	return Result;
}

TArray<FUWEpisode> UUWEpisodicMemoryComponent::GetRecentEpisodes(int32 Count) const
{
	TArray<FUWEpisode> Result;
	const double CurrentTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	// Iterate backwards (most recent first)
	for (int32 i = Episodes.Num() - 1; i >= 0 && Result.Num() < Count; --i)
	{
		if (!Episodes[i].IsExpired(CurrentTime))
		{
			Result.Add(Episodes[i]);
		}
	}
	return Result;
}

TArray<FUWEpisode> UUWEpisodicMemoryComponent::GetMostImpactful(int32 Count) const
{
	TArray<FUWEpisode> Valid;
	const double CurrentTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	for (const FUWEpisode& Ep : Episodes)
	{
		if (!Ep.IsExpired(CurrentTime))
		{
			Valid.Add(Ep);
		}
	}

	// Sort by emotional impact descending
	Valid.Sort([](const FUWEpisode& A, const FUWEpisode& B) {
		return A.EmotionalImpact > B.EmotionalImpact;
	});

	if (Valid.Num() > Count)
	{
		Valid.SetNum(Count);
	}
	return Valid;
}

void UUWEpisodicMemoryComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Cleanup expired episodes
	const double CurrentTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	Episodes.RemoveAll([CurrentTime](const FUWEpisode& Ep) {
		return Ep.IsExpired(CurrentTime);
	});
}
