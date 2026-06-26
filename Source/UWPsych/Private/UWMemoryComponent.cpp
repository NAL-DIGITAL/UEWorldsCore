// Copyright NALWorlds Team. All Rights Reserved.

#include "UWMemoryComponent.h"

#include "Core/UWSimulationTags.h"
#include "UWSimulationTypes.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "TimerManager.h"

UUWMemoryComponent::UUWMemoryComponent()
{
	// Decay runs on a slow timer (DecayTickIntervalSec), not per frame.
	PrimaryComponentTick.bCanEverTick = false;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(false);
}

void UUWMemoryComponent::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Auto-record any UW.Event.* whose Target is this component's owner.
	// PartialMatch on the root tag UW.Event catches every sub-event without us
	// having to enumerate Damage/Death/GiftGiven/... individually.
	//
	// We use the lambda overload of RegisterListener (the member-function
	// overload does not accept a MatchType).  TWeakObjectPtr keeps the
	// callback safe if the component is GC'd before unregister.
	if (UGameInstance* GI = World->GetGameInstance())
	{
		if (UGameplayMessageSubsystem* Bus = GI->GetSubsystem<UGameplayMessageSubsystem>())
		{
			// Root channel: UW.Event — partial match catches the whole hierarchy.
			const FGameplayTag EventRoot = FGameplayTag::RequestGameplayTag(
				FName(TEXT("UW.Event")), /*ErrorIfNotFound*/ false);
			if (EventRoot.IsValid())
			{
				TWeakObjectPtr<UUWMemoryComponent> WeakSelf(this);
				EventListenerHandle = Bus->RegisterListener<FUWReactionMessage>(
					EventRoot,
					[WeakSelf](FGameplayTag Channel, const FUWReactionMessage& Message)
					{
						if (UUWMemoryComponent* Strong = WeakSelf.Get())
						{
							Strong->HandleEventMessage(Channel, Message);
						}
					},
					EGameplayMessageMatch::PartialMatch);
			}
		}
	}

	// Schedule periodic decay.
	if (DecayTickIntervalSec > 0.0f)
	{
		World->GetTimerManager().SetTimer(
			DecayTimer,
			this,
			&UUWMemoryComponent::DecayStep,
			DecayTickIntervalSec,
			/*bLoop*/ true);
	}
}

void UUWMemoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UWorld* World = GetWorld();

	if (EventListenerHandle.IsValid())
	{
		if (World)
		{
			if (UGameInstance* GI = World->GetGameInstance())
			{
				if (UGameplayMessageSubsystem* Bus = GI->GetSubsystem<UGameplayMessageSubsystem>())
				{
					Bus->UnregisterListener(EventListenerHandle);
				}
			}
		}
		EventListenerHandle = FGameplayMessageListenerHandle();
	}

	if (World)
	{
		World->GetTimerManager().ClearTimer(DecayTimer);
	}

	Super::EndPlay(EndPlayReason);
}

void UUWMemoryComponent::RememberEvent(FGameplayTag EventTag, AActor* Instigator, AActor* Target,
                                       const FVector& Location, float EmotionalValence,
                                       const FGameplayTagContainer& ContextTags)
{
	if (!EventTag.IsValid())
	{
		return;
	}

	// Evict before append so we never exceed Capacity.
	if (Capacity > 0 && Memories.Num() >= Capacity)
	{
		EvictWeakest();
	}

	FUWMemoryRecord Record;
	Record.Timestamp        = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	Record.EventTag         = EventTag;
	Record.Instigator       = Instigator;
	Record.InstigatorName   = Instigator ? Instigator->GetFName() : NAME_None;
	Record.Target           = Target;
	Record.TargetName       = Target ? Target->GetFName() : NAME_None;
	Record.Location         = Location;
	Record.EmotionalValence = FMath::Clamp(EmotionalValence, -1.0f, 1.0f);
	Record.Weight           = 1.0f;
	Record.ContextTags      = ContextTags;

	Memories.Add(Record);

	OnMemoryAdded.Broadcast(Record);
}

bool UUWMemoryComponent::Remembers(FGameplayTag EventTag, FName InstigatorName) const
{
	if (!EventTag.IsValid())
	{
		return false;
	}

	// Weight floor: a record at 0.05 is effectively a faded memory; don't
	// claim to remember things you can barely recall.
	constexpr float MinRecallWeight = 0.05f;

	for (const FUWMemoryRecord& Rec : Memories)
	{
		if (Rec.Weight <= MinRecallWeight)
		{
			continue;
		}
		if (!Rec.EventTag.MatchesTag(EventTag))
		{
			continue;
		}
		const bool bNameOk =
			InstigatorName == NAME_None ||
			Rec.InstigatorName == InstigatorName ||
			Rec.TargetName == InstigatorName;
		if (bNameOk)
		{
			return true;
		}
	}
	return false;
}

void UUWMemoryComponent::Recall(FGameplayTagContainer QueryTags, int32 MaxResults,
                                TArray<FUWMemoryRecord>& OutMemories) const
{
	OutMemories.Reset();
	if (MaxResults <= 0)
	{
		return;
	}

	// Empty query degrades to "give me everything" — useful for "tell me your
	// strongest N memories of anything" calls from Lua / debug.
	const bool bMatchAll = QueryTags.IsEmpty();

	for (const FUWMemoryRecord& Rec : Memories)
	{
		if (Rec.Weight <= 0.0f)
		{
			continue;
		}
		const bool bMatch =
			bMatchAll ||
			Rec.EventTag.MatchesAny(QueryTags) ||
			Rec.ContextTags.HasAny(QueryTags);
		if (bMatch)
		{
			OutMemories.Add(Rec);
		}
	}

	// Sort descending by Weight * (1 + |Valence|): vivid > faded, charged > neutral.
	OutMemories.Sort([](const FUWMemoryRecord& A, const FUWMemoryRecord& B)
	{
		const float ScoreA = A.Weight * (1.0f + FMath::Abs(A.EmotionalValence));
		const float ScoreB = B.Weight * (1.0f + FMath::Abs(B.EmotionalValence));
		return ScoreA > ScoreB;
	});

	if (OutMemories.Num() > MaxResults)
	{
		OutMemories.SetNum(MaxResults);
	}
}

int32 UUWMemoryComponent::Forget(FGameplayTag EventTag)
{
	if (!EventTag.IsValid())
	{
		return 0;
	}
	return Memories.RemoveAll([&EventTag](const FUWMemoryRecord& Rec)
	{
		return Rec.EventTag.MatchesTag(EventTag);
	});
}

void UUWMemoryComponent::DecayStep()
{
	// Timer path: decay for exactly one interval. Behaviour is byte-for-byte
	// identical to the original DecayStep() — the seconds-core simply receives
	// DecayTickIntervalSec, so the DecayTickIntervalSec<=0 guard inside it matches
	// the original early-out.
	DecayStepSeconds(DecayTickIntervalSec);
}

void UUWMemoryComponent::DecayStepSeconds(float DeltaSeconds)
{
	if (Memories.Num() == 0 || BaseDecayPerHour <= 0.0f || DeltaSeconds <= 0.0f)
	{
		return;
	}

	// Convert the elapsed slice (seconds) into game-hours so the per-hour
	// decay rate stays intuitive in the editor.
	const float HoursElapsed = DeltaSeconds / 3600.0f;

	for (FUWMemoryRecord& Rec : Memories)
	{
		const float Mult  = DecayMultiplierFor(Rec.EmotionalValence);
		const float Delta = BaseDecayPerHour * Mult * HoursElapsed;
		Rec.Weight = FMath::Max(0.0f, Rec.Weight - Delta);
	}

	// Sweep faded entries.  RemoveAll preserves relative order of survivors,
	// which is what we want for tie-breaking in EvictWeakest().
	Memories.RemoveAll([](const FUWMemoryRecord& Rec)
	{
		return Rec.Weight <= 0.0f;
	});
}

float UUWMemoryComponent::DecayMultiplierFor(float Valence) const
{
	// |V|=0 -> 1.0 (normal); |V|=1 -> 0.2 (sticky).
	const float AbsV = FMath::Min(FMath::Abs(Valence), 1.0f);
	return 1.0f - 0.8f * AbsV;
}

void UUWMemoryComponent::EvictWeakest()
{
	if (Memories.Num() == 0)
	{
		return;
	}
	int32 WeakestIdx = 0;
	float WeakestWeight = Memories[0].Weight;
	for (int32 i = 1; i < Memories.Num(); ++i)
	{
		if (Memories[i].Weight < WeakestWeight)
		{
			WeakestWeight = Memories[i].Weight;
			WeakestIdx = i;
		}
	}
	Memories.RemoveAt(WeakestIdx);
}

void UUWMemoryComponent::HandleEventMessage(FGameplayTag Channel, const FUWReactionMessage& Message)
{
	(void)Channel; // EventTag carried in payload — that's what we record.

	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Only remember events involving us.  We check both Target (we were the
	// victim / recipient) and Instigator (we did something) so memory captures
	// our actions as well as things done to us — gift-giving, kind acts, and
	// crimes are all useful to recall regardless of perspective.
	const AActor* Tgt = Message.Target.Get();
	const AActor* Src = Message.Source.Get();
	const bool bWeAreTarget     = Tgt && Tgt == Owner;
	const bool bWeAreInstigator = Src && Src == Owner;
	if (!bWeAreTarget && !bWeAreInstigator)
	{
		return;
	}

	// Valence convention:
	//   - If we're the target, the Magnitude field directly represents the
	//     signed impact on us (positive = good for us, negative = bad).
	//   - If we did it to someone else, the impact on us is roughly the
	//     opposite sign (an act we committed that harmed a friend can be
	//     emotionally negative for us; reversing the sign is the simplest
	//     defensible default and Lua callers can always override via
	//     RememberEvent directly).
	float Valence = Message.Magnitude;
	if (!bWeAreTarget && bWeAreInstigator)
	{
		Valence = -Valence;
	}

	// Hand off to the canonical recording path so OnMemoryAdded and capacity
	// management run identically for manual and auto-captured memories.
	RememberEvent(
		Message.EventTag,
		const_cast<AActor*>(Src),
		const_cast<AActor*>(Tgt),
		Message.Location,
		Valence,
		Message.ContextTags);
}
