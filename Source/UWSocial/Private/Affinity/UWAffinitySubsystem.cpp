// Copyright NALWorlds Team. All Rights Reserved.

#include "Affinity/UWAffinitySubsystem.h"

#include "Affinity/UWAffinityComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace UWAffinitySave
{
	/** Bumped when the row layout changes; an older file is refused, not misread. */
	static constexpr int32 Version = 1;

	static void SerializeEntry(FArchive& Ar, FUWAffinitySaveEntry& Entry)
	{
		Ar << Entry.PlayerKey;
		Ar << Entry.Value;
		Ar << Entry.LastInteractionTime;

		int32 HistoryCount = Entry.History.Num();
		Ar << HistoryCount;
		if (Ar.IsLoading())
		{
			Entry.History.SetNum(HistoryCount);
		}
		for (int32 i = 0; i < HistoryCount; ++i)
		{
			FUWAffinityHistory& H = Entry.History[i];
			Ar << H.ActionTag;
			Ar << H.ValueDelta;
			Ar << H.Timestamp;

			// Written as plain text: the description is a record of what the
			// player did, and a save should not depend on a localization key
			// that a later build may have renamed.
			FString Description = Ar.IsLoading() ? FString() : H.Description.ToString();
			Ar << Description;
			if (Ar.IsLoading())
			{
				H.Description = FText::FromString(Description);
			}
		}
	}
}

// ===========================================================================
// Access
// ===========================================================================

UUWAffinityComponent* UUWAffinitySubsystem::FindFor(AActor* NPC)
{
	return IsValid(NPC) ? NPC->FindComponentByClass<UUWAffinityComponent>() : nullptr;
}

UUWAffinityComponent* UUWAffinitySubsystem::FindOrCreateFor(AActor* NPC)
{
	if (!IsValid(NPC))
	{
		return nullptr;
	}

	if (UUWAffinityComponent* Existing = NPC->FindComponentByClass<UUWAffinityComponent>())
	{
		return Existing;
	}

	// The FindOrCreate pattern the AI layer already uses for brain components:
	// NPCs do not carry a relationship meter until something wants one.
	UUWAffinityComponent* Created = NewObject<UUWAffinityComponent>(NPC);
	Created->RegisterComponent();

	// RegisterComponent runs BeginPlay only once the world has begun play. When
	// it did not, register with the subsystem here so the meter is reachable and
	// saveable immediately.
	if (const UWorld* World = NPC->GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UUWAffinitySubsystem* Subsystem = GI->GetSubsystem<UUWAffinitySubsystem>())
			{
				Subsystem->RegisterComponent(Created);
			}
		}
	}

	return Created;
}

UUWAffinityComponent* UUWAffinitySubsystem::FindByNPCID(FName InNPCID) const
{
	if (const TWeakObjectPtr<UUWAffinityComponent>* Found = Registered.Find(InNPCID))
	{
		return Found->Get();
	}
	return nullptr;
}

TArray<FName> UUWAffinitySubsystem::GetRegisteredNPCIDs() const
{
	TArray<FName> Out;
	Out.Reserve(Registered.Num());
	for (const TPair<FName, TWeakObjectPtr<UUWAffinityComponent>>& Pair : Registered)
	{
		if (Pair.Value.IsValid())
		{
			Out.Add(Pair.Key);
		}
	}
	return Out;
}

// ===========================================================================
// Registration
// ===========================================================================

void UUWAffinitySubsystem::RegisterComponent(UUWAffinityComponent* Component)
{
	if (!IsValid(Component))
	{
		return;
	}

	const FName Id = Component->GetNPCID();
	if (Id.IsNone())
	{
		// Without a stable id the meter cannot be saved or looked up, and a
		// silently unsaveable relationship is worse than a loud one.
		UE_LOG(LogTemp, Warning,
			TEXT("[UWAffinity] Component on '%s' has no NPCID and no named owner; ")
			TEXT("it will work at run time but cannot be persisted."),
			*GetNameSafe(Component->GetOwner()));
		return;
	}

	Registered.Add(Id, Component);

	// State restored (or snapshotted) while this NPC was absent now has an owner.
	if (const TArray<FUWAffinitySaveEntry>* Pending = Detached.Find(Id))
	{
		Component->LoadState(*Pending);
		Detached.Remove(Id);
	}
}

void UUWAffinitySubsystem::UnregisterComponent(UUWAffinityComponent* Component)
{
	if (!IsValid(Component))
	{
		return;
	}

	const FName Id = Component->GetNPCID();
	if (Id.IsNone())
	{
		return;
	}

	const TWeakObjectPtr<UUWAffinityComponent>* Found = Registered.Find(Id);
	if (!Found || Found->Get() != Component)
	{
		// A different component owns this id now; leave it alone.
		return;
	}

	Detached.Add(Id, Component->SaveState());
	Registered.Remove(Id);
}

void UUWAffinitySubsystem::Deinitialize()
{
	Registered.Reset();
	Detached.Reset();
	Super::Deinitialize();
}

// ===========================================================================
// Persistence
// ===========================================================================

void UUWAffinitySubsystem::WriteSaveData(FMemoryWriter& Ar)
{
	int32 Version = UWAffinitySave::Version;
	Ar << Version;

	// Live components first, then anything detached, so an NPC that was
	// streamed out mid-session is saved just like one that is still loaded.
	TMap<FName, TArray<FUWAffinitySaveEntry>> Rows = Detached;
	for (const TPair<FName, TWeakObjectPtr<UUWAffinityComponent>>& Pair : Registered)
	{
		if (const UUWAffinityComponent* Component = Pair.Value.Get())
		{
			Rows.Add(Pair.Key, Component->SaveState());
		}
	}

	int32 NPCCount = Rows.Num();
	Ar << NPCCount;
	for (TPair<FName, TArray<FUWAffinitySaveEntry>>& Pair : Rows)
	{
		FName Id = Pair.Key;
		Ar << Id;

		int32 EntryCount = Pair.Value.Num();
		Ar << EntryCount;
		for (FUWAffinitySaveEntry& Entry : Pair.Value)
		{
			UWAffinitySave::SerializeEntry(Ar, Entry);
		}
	}
}

void UUWAffinitySubsystem::ReadSaveData(FMemoryReader& Ar)
{
	int32 Version = 0;
	Ar << Version;
	if (Version != UWAffinitySave::Version)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[UWAffinity] Save data version %d does not match %d; relationships were not restored."),
			Version, UWAffinitySave::Version);
		return;
	}

	int32 NPCCount = 0;
	Ar << NPCCount;

	for (int32 i = 0; i < NPCCount; ++i)
	{
		FName Id;
		Ar << Id;

		int32 EntryCount = 0;
		Ar << EntryCount;

		TArray<FUWAffinitySaveEntry> Entries;
		Entries.SetNum(EntryCount);
		for (FUWAffinitySaveEntry& Entry : Entries)
		{
			UWAffinitySave::SerializeEntry(Ar, Entry);
		}

		if (UUWAffinityComponent* Component = FindByNPCID(Id))
		{
			Component->LoadState(Entries);
		}
		else
		{
			// The NPC has not spawned yet. Hold the rows; RegisterComponent
			// hands them over when it does. Restoring a save before the world
			// is populated is the normal case, not the exception.
			Detached.Add(Id, MoveTemp(Entries));
		}
	}
}
