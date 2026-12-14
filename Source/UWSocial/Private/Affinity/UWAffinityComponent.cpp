// Copyright NALWorlds Team. All Rights Reserved.

#include "Affinity/UWAffinityComponent.h"

#include "Affinity/UWAffinityTags.h"
#include "Affinity/UWAffinitySubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/PlayerController.h"

UUWAffinityComponent::UUWAffinityComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

FName UUWAffinityComponent::GetNPCID() const
{
	if (!NPCID.IsNone())
	{
		return NPCID;
	}
	const AActor* Owner = GetOwner();
	return Owner ? Owner->GetFName() : NAME_None;
}

void UUWAffinityComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AffinityLevels.Num() == 0)
	{
		SetupDefaultLevels();
	}

	if (const UWorld* World = GetWorld())
	{
		if (UUWAggregateTickSubsystem* TickSubsystem = World->GetSubsystem<UUWAggregateTickSubsystem>())
		{
			TickSubsystem->RegisterTickable(this);
		}
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UUWAffinitySubsystem* Affinity = GI->GetSubsystem<UUWAffinitySubsystem>())
			{
				// Registering also hands over any state a load restored before
				// this NPC existed.
				Affinity->RegisterComponent(this);
			}
		}
	}
}

void UUWAffinityComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		if (UUWAggregateTickSubsystem* TickSubsystem = World->GetSubsystem<UUWAggregateTickSubsystem>())
		{
			TickSubsystem->UnregisterTickable(this);
		}
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UUWAffinitySubsystem* Affinity = GI->GetSubsystem<UUWAffinitySubsystem>())
			{
				// Hand the state back before disappearing, so an NPC that is
				// unloaded and re-streamed keeps its relationships.
				Affinity->UnregisterComponent(this);
			}
		}
	}

	Super::EndPlay(EndPlayReason);
}

void UUWAffinityComponent::AggregateTick(float DeltaTime)
{
	if (DecayRatePerSecond > 0.0f)
	{
		DecayInactivePlayers(DeltaTime, DecayRatePerSecond, DecayInactivityThreshold);
	}
}

void UUWAffinityComponent::SetupDefaultLevels()
{
	AffinityLevels.Reset();
	AffinityLevels.Add(FUWAffinityLevel(
		UWTags::Affinity_Level_Stranger.GetTag().GetTagName(),
		-1000, 9,
		NSLOCTEXT("UWAffinity", "Stranger", "Stranger")));
	AffinityLevels.Add(FUWAffinityLevel(
		UWTags::Affinity_Level_Acquaintance.GetTag().GetTagName(),
		10, 29,
		NSLOCTEXT("UWAffinity", "Acquaintance", "Acquaintance")));
	AffinityLevels.Add(FUWAffinityLevel(
		UWTags::Affinity_Level_Friend.GetTag().GetTagName(),
		30, 59,
		NSLOCTEXT("UWAffinity", "Friend", "Friend")));
	AffinityLevels.Add(FUWAffinityLevel(
		UWTags::Affinity_Level_CloseFriend.GetTag().GetTagName(),
		60, 79,
		NSLOCTEXT("UWAffinity", "CloseFriend", "Close Friend")));
	AffinityLevels.Add(FUWAffinityLevel(
		UWTags::Affinity_Level_Lover.GetTag().GetTagName(),
		80, 1000,
		NSLOCTEXT("UWAffinity", "Lover", "Lover")));
}

// ========================================================================
// Key resolution
// ========================================================================

FString UUWAffinityComponent::GetPlayerKey(AActor* Player) const
{
	if (!IsValid(Player))
	{
		return FString();
	}

	// Try PlayerState's unique ID first (stable across pawn respawn).
	APlayerState* PlayerState = nullptr;
	if (APawn* AsPawn = Cast<APawn>(Player))
	{
		PlayerState = AsPawn->GetPlayerState();
	}
	else if (APlayerController* AsPC = Cast<APlayerController>(Player))
	{
		PlayerState = AsPC->PlayerState;
	}
	else
	{
		PlayerState = Cast<APlayerState>(Player);
	}

	if (PlayerState)
	{
		const FUniqueNetIdRepl& NetId = PlayerState->GetUniqueId();
		if (NetId.IsValid())
		{
			return NetId.ToString();
		}
		return FString::Printf(TEXT("PS:%s"), *PlayerState->GetPlayerName());
	}

	// Fallback to actor's stable instance name.
	return FString::Printf(TEXT("Actor:%s"), *Player->GetName());
}

FUWAffinityLevel UUWAffinityComponent::ResolveLevel(int32 Value) const
{
	for (const FUWAffinityLevel& Level : AffinityLevels)
	{
		if (Level.Contains(Value))
		{
			return Level;
		}
	}
	return FUWAffinityLevel();
}

// ========================================================================
// Operations
// ========================================================================

void UUWAffinityComponent::AddAffinity(AActor* Player, int32 Delta, FName ActionTag, FText Description)
{
	if (!IsValid(Player) || Delta == 0)
	{
		return;
	}
	ApplyDelta(Player, Delta, ActionTag, Description);
}

void UUWAffinityComponent::RemoveAffinity(AActor* Player, int32 Delta, FName ActionTag, FText Description)
{
	if (!IsValid(Player) || Delta == 0)
	{
		return;
	}
	ApplyDelta(Player, -FMath::Abs(Delta), ActionTag, Description);
}

void UUWAffinityComponent::ApplyDelta(AActor* Player, int32 Delta, FName ActionTag, const FText& Description)
{
	const FString Key = GetPlayerKey(Player);
	const TWeakObjectPtr<AActor> WeakKey(Player);

	const bool bIsNewRecord = !Players.Contains(WeakKey);
	FAffinityRecord& Rec = Players.FindOrAdd(WeakKey);

	// First time we see this Pawn — restore from persistent store if any, otherwise seed.
	if (bIsNewRecord)
	{
		if (const FAffinityRecord* Persisted = PersistentByKey.Find(Key))
		{
			Rec = *Persisted;
		}
		else
		{
			Rec.Value = InitialValue;
		}
	}

	const int32 OldValue = Rec.Value;
	const FName OldLevelTag = Rec.CachedLevelTag.IsNone() ? ResolveLevel(OldValue).LevelTag : Rec.CachedLevelTag;

	int32 NewValue = FMath::Clamp(OldValue + Delta, DefaultMinValue, DefaultMaxValue);
	Rec.Value = NewValue;

	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;
	Rec.LastInteractionTime = Now;

	// Append history entry; trim if over cap.
	Rec.History.Add(FUWAffinityHistory(ActionTag, NewValue - OldValue, Now, Description));
	while (Rec.History.Num() > MaxHistoryEntries)
	{
		Rec.History.RemoveAt(0, EAllowShrinking::No);
	}

	const FUWAffinityLevel NewLevel = ResolveLevel(NewValue);
	Rec.CachedLevelTag = NewLevel.LevelTag;

	// Mirror into persistent store so the value survives the pawn being respawned.
	PersistentByKey.Add(Key, Rec);

	if (OldValue != NewValue)
	{
		OnAffinityChanged.Broadcast(this, Player, OldValue, NewValue);
	}
	if (OldLevelTag != NewLevel.LevelTag)
	{
		OnLevelChanged.Broadcast(this, Player, OldLevelTag, NewLevel.LevelTag);
	}
}

int32 UUWAffinityComponent::GetAffinity(AActor* Player) const
{
	if (!IsValid(Player))
	{
		return InitialValue;
	}
	if (const FAffinityRecord* Rec = Players.Find(TWeakObjectPtr<AActor>(Player)))
	{
		return Rec->Value;
	}
	const FString Key = GetPlayerKey(Player);
	if (const FAffinityRecord* Persisted = PersistentByKey.Find(Key))
	{
		return Persisted->Value;
	}
	return InitialValue;
}

FUWAffinityLevel UUWAffinityComponent::GetAffinityLevel(AActor* Player) const
{
	return ResolveLevel(GetAffinity(Player));
}

TArray<FUWAffinityHistory> UUWAffinityComponent::GetAffinityHistory(AActor* Player) const
{
	if (!IsValid(Player))
	{
		return {};
	}
	if (const FAffinityRecord* Rec = Players.Find(TWeakObjectPtr<AActor>(Player)))
	{
		return Rec->History;
	}
	const FString Key = GetPlayerKey(Player);
	if (const FAffinityRecord* Persisted = PersistentByKey.Find(Key))
	{
		return Persisted->History;
	}
	return {};
}

bool UUWAffinityComponent::HasReachedLevel(AActor* Player, FName LevelTag) const
{
	if (LevelTag.IsNone())
	{
		return false;
	}

	const int32 CurrentValue = GetAffinity(Player);

	// Find the requested bracket's lower bound.
	int32 RequiredMin = TNumericLimits<int32>::Max();
	bool bFound = false;
	for (const FUWAffinityLevel& Level : AffinityLevels)
	{
		if (Level.LevelTag == LevelTag)
		{
			RequiredMin = Level.MinValue;
			bFound = true;
			break;
		}
	}
	if (!bFound)
	{
		return false;
	}
	return CurrentValue >= RequiredMin;
}

void UUWAffinityComponent::DecayInactivePlayers(float DeltaTime, float DecayRate, float InactivityThreshold)
{
	if (DeltaTime <= 0.0f || DecayRate <= 0.0f)
	{
		return;
	}

	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;

	TArray<TWeakObjectPtr<AActor>> StaleKeys;

	for (auto& Pair : Players)
	{
		if (!Pair.Key.IsValid())
		{
			StaleKeys.Add(Pair.Key);
			continue;
		}

		FAffinityRecord& Rec = Pair.Value;
		const float Inactive = Now - Rec.LastInteractionTime;
		if (Inactive < InactivityThreshold)
		{
			continue;
		}

		const float DecayAmount = DecayRate * DeltaTime;
		if (DecayAmount <= 0.0f)
		{
			continue;
		}

		const int32 OldValue = Rec.Value;
		// Decay toward zero (positive values fall, negative values rise).
		const int32 Step = FMath::Max(1, FMath::FloorToInt(DecayAmount));
		int32 NewValue = OldValue;
		if (OldValue > 0)
		{
			NewValue = FMath::Max(0, OldValue - Step);
		}
		else if (OldValue < 0)
		{
			NewValue = FMath::Min(0, OldValue + Step);
		}
		NewValue = FMath::Clamp(NewValue, DefaultMinValue, DefaultMaxValue);

		if (NewValue == OldValue)
		{
			continue;
		}

		const FName OldLevelTag = Rec.CachedLevelTag.IsNone() ? ResolveLevel(OldValue).LevelTag : Rec.CachedLevelTag;
		Rec.Value = NewValue;
		const FUWAffinityLevel NewLevel = ResolveLevel(NewValue);
		Rec.CachedLevelTag = NewLevel.LevelTag;

		// Persist.
		PersistentByKey.Add(GetPlayerKey(Pair.Key.Get()), Rec);

		OnAffinityChanged.Broadcast(this, Pair.Key.Get(), OldValue, NewValue);
		if (OldLevelTag != NewLevel.LevelTag)
		{
			OnLevelChanged.Broadcast(this, Pair.Key.Get(), OldLevelTag, NewLevel.LevelTag);
		}
	}

	for (const TWeakObjectPtr<AActor>& Stale : StaleKeys)
	{
		Players.Remove(Stale);
	}
}

void UUWAffinityComponent::ResetPlayer(AActor* Player)
{
	if (!IsValid(Player))
	{
		return;
	}
	Players.Remove(TWeakObjectPtr<AActor>(Player));
	PersistentByKey.Remove(GetPlayerKey(Player));
}

// ========================================================================
// Save / Load
// ========================================================================

TArray<FUWAffinitySaveEntry> UUWAffinityComponent::SaveState() const
{
	TArray<FUWAffinitySaveEntry> Out;
	Out.Reserve(PersistentByKey.Num());

	for (const auto& Pair : PersistentByKey)
	{
		FUWAffinitySaveEntry Entry;
		Entry.PlayerKey = Pair.Key;
		Entry.Value = Pair.Value.Value;
		Entry.LastInteractionTime = Pair.Value.LastInteractionTime;
		Entry.History = Pair.Value.History;
		Out.Add(MoveTemp(Entry));
	}
	return Out;
}

void UUWAffinityComponent::LoadState(const TArray<FUWAffinitySaveEntry>& Entries)
{
	Players.Empty();
	PersistentByKey.Empty();

	for (const FUWAffinitySaveEntry& Entry : Entries)
	{
		FAffinityRecord Rec;
		Rec.Value = FMath::Clamp(Entry.Value, DefaultMinValue, DefaultMaxValue);
		Rec.LastInteractionTime = Entry.LastInteractionTime;
		Rec.History = Entry.History;
		Rec.CachedLevelTag = ResolveLevel(Rec.Value).LevelTag;
		PersistentByKey.Add(Entry.PlayerKey, MoveTemp(Rec));
	}
}
