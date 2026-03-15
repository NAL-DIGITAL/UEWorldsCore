// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWAIMemoryComponent.h"
#include "UWAI.h"

UUWAIMemoryComponent::UUWAIMemoryComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 1.0f; // 1 Hz cleanup is sufficient
}

void UUWAIMemoryComponent::Remember(AActor* Subject, FGameplayTag InfoTag, FVector Location, float Value, float Lifetime)
{
	if (!InfoTag.IsValid())
	{
		UE_LOG(LogUWAI, Warning, TEXT("UWAIMemory [%s]: Remember called with invalid InfoTag"), *GetOwner()->GetName());
		return;
	}

	const double CurrentTime = GetWorld()->GetTimeSeconds();
	const float ActualLifetime = (Lifetime > 0.0f) ? Lifetime : DefaultLifetime;

	// Check for existing entry to refresh
	const int32 ExistingIdx = FindEntryIndex(Subject, InfoTag);
	if (ExistingIdx != INDEX_NONE)
	{
		FUWAIMemoryEntry& Entry = Entries[ExistingIdx];
		Entry.Location = Location;
		Entry.Value = Value;
		Entry.Timestamp = CurrentTime;
		Entry.Lifetime = ActualLifetime;
		return;
	}

	// Enforce capacity before adding
	if (Entries.Num() >= MaxEntries)
	{
		Cleanup();

		// If still at capacity after cleanup, evict the weakest entry
		if (Entries.Num() >= MaxEntries)
		{
			float WeakestStrength = FLT_MAX;
			int32 WeakestIdx = 0;
			for (int32 i = 0; i < Entries.Num(); ++i)
			{
				const float Strength = Entries[i].GetCurrentStrength(CurrentTime);
				if (Strength < WeakestStrength)
				{
					WeakestStrength = Strength;
					WeakestIdx = i;
				}
			}
			Entries.RemoveAtSwap(WeakestIdx);
		}
	}

	FUWAIMemoryEntry NewEntry;
	NewEntry.Subject = TWeakObjectPtr<AActor>(Subject);
	NewEntry.InfoTag = InfoTag;
	NewEntry.Location = Location;
	NewEntry.Value = Value;
	NewEntry.Timestamp = CurrentTime;
	NewEntry.Lifetime = ActualLifetime;

	Entries.Add(MoveTemp(NewEntry));

	UE_LOG(LogUWAI, Verbose, TEXT("UWAIMemory [%s]: Remembered %s about %s (value: %.1f, lifetime: %.0fs)"),
		*GetOwner()->GetName(), *InfoTag.ToString(),
		Subject ? *Subject->GetName() : TEXT("(null)"),
		Value, ActualLifetime);
}

bool UUWAIMemoryComponent::Recall(AActor* Subject, FGameplayTag InfoTag, FUWAIMemoryEntry& OutEntry) const
{
	const double CurrentTime = GetWorld()->GetTimeSeconds();
	const int32 Idx = FindEntryIndex(Subject, InfoTag);
	if (Idx != INDEX_NONE && !Entries[Idx].IsExpired(CurrentTime))
	{
		OutEntry = Entries[Idx];
		return true;
	}
	return false;
}

TArray<FUWAIMemoryEntry> UUWAIMemoryComponent::RecallAll(AActor* Subject) const
{
	TArray<FUWAIMemoryEntry> Result;
	if (!Subject) return Result;

	const double CurrentTime = GetWorld()->GetTimeSeconds();
	const TWeakObjectPtr<AActor> Weak(Subject);

	for (const FUWAIMemoryEntry& Entry : Entries)
	{
		if (Entry.Subject == Weak && !Entry.IsExpired(CurrentTime))
		{
			Result.Add(Entry);
		}
	}
	return Result;
}

TArray<FUWAIMemoryEntry> UUWAIMemoryComponent::RecallByTag(FGameplayTag InfoTag) const
{
	TArray<FUWAIMemoryEntry> Result;
	if (!InfoTag.IsValid()) return Result;

	const double CurrentTime = GetWorld()->GetTimeSeconds();
	for (const FUWAIMemoryEntry& Entry : Entries)
	{
		if (Entry.InfoTag == InfoTag && !Entry.IsExpired(CurrentTime))
		{
			Result.Add(Entry);
		}
	}
	return Result;
}

void UUWAIMemoryComponent::Forget(AActor* Subject)
{
	if (!Subject) return;
	const TWeakObjectPtr<AActor> Weak(Subject);

	Entries.RemoveAll([&Weak](const FUWAIMemoryEntry& Entry)
	{
		return Entry.Subject == Weak;
	});
}

void UUWAIMemoryComponent::ForgetAll()
{
	Entries.Empty();
}

int32 UUWAIMemoryComponent::GetActiveMemoryCount() const
{
	const double CurrentTime = GetWorld()->GetTimeSeconds();
	int32 Count = 0;
	for (const FUWAIMemoryEntry& Entry : Entries)
	{
		if (!Entry.IsExpired(CurrentTime))
		{
			++Count;
		}
	}
	return Count;
}

void UUWAIMemoryComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Cleanup();
}

int32 UUWAIMemoryComponent::FindEntryIndex(AActor* Subject, FGameplayTag InfoTag) const
{
	const TWeakObjectPtr<AActor> Weak(Subject);
	for (int32 i = 0; i < Entries.Num(); ++i)
	{
		if (Entries[i].Subject == Weak && Entries[i].InfoTag == InfoTag)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

void UUWAIMemoryComponent::Cleanup()
{
	const double CurrentTime = GetWorld()->GetTimeSeconds();
	Entries.RemoveAll([CurrentTime](const FUWAIMemoryEntry& Entry)
	{
		return Entry.IsExpired(CurrentTime) || !Entry.Subject.IsValid();
	});
}
