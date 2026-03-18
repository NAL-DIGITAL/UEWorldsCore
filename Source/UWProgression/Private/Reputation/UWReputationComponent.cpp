// Copyright NALWorlds Team. All Rights Reserved.

#include "Reputation/UWReputationComponent.h"
#include "Reputation/UWFactionDatabase.h"
#include "Net/UnrealNetwork.h"
#include "UWProgression.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

UUWReputationComponent::UUWReputationComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWReputationComponent::BeginPlay()
{
	Super::BeginPlay();

	// Initialize cached tiers for any pre-set reputations
	for (const FUWFactionRepEntry& Entry : Reputations)
	{
		CachedTiers.Add(Entry.FactionTag, UWReputation::GetTierForValue(Entry.Value));
	}
}

void UUWReputationComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWReputationComponent, Reputations);
}

// ========== Internal helpers ==========

static FUWFactionRepEntry* FindRepEntry(TArray<FUWFactionRepEntry>& Arr, const FGameplayTag& Tag)
{
	for (FUWFactionRepEntry& Entry : Arr)
	{
		if (Entry.FactionTag == Tag)
		{
			return &Entry;
		}
	}
	return nullptr;
}

static const FUWFactionRepEntry* FindRepEntryConst(const TArray<FUWFactionRepEntry>& Arr, const FGameplayTag& Tag)
{
	for (const FUWFactionRepEntry& Entry : Arr)
	{
		if (Entry.FactionTag == Tag)
		{
			return &Entry;
		}
	}
	return nullptr;
}

static FUWFactionRepEntry& FindOrAddRepEntry(TArray<FUWFactionRepEntry>& Arr, const FGameplayTag& Tag)
{
	if (FUWFactionRepEntry* Existing = FindRepEntry(Arr, Tag))
	{
		return *Existing;
	}
	FUWFactionRepEntry NewEntry;
	NewEntry.FactionTag = Tag;
	NewEntry.Value = 0.f;
	return Arr.Add_GetRef(NewEntry);
}

// ========== Queries ==========

float UUWReputationComponent::GetReputation(const FGameplayTag& FactionTag) const
{
	if (const FUWFactionRepEntry* Entry = FindRepEntryConst(Reputations, FactionTag))
	{
		return Entry->Value;
	}
	return 0.f;
}

EUWReputationTier UUWReputationComponent::GetTier(const FGameplayTag& FactionTag) const
{
	return UWReputation::GetTierForValue(GetReputation(FactionTag));
}

bool UUWReputationComponent::MeetsReputationRequirement(const FGameplayTag& FactionTag, EUWReputationTier MinTier) const
{
	const EUWReputationTier CurrentTier = GetTier(FactionTag);
	return static_cast<uint8>(CurrentTier) >= static_cast<uint8>(MinTier);
}

bool UUWReputationComponent::MeetsReputationValueRequirement(const FGameplayTag& FactionTag, float MinValue) const
{
	return GetReputation(FactionTag) >= MinValue;
}

TArray<FGameplayTag> UUWReputationComponent::GetTrackedFactions() const
{
	TArray<FGameplayTag> Tags;
	Tags.Reserve(Reputations.Num());
	for (const FUWFactionRepEntry& Entry : Reputations)
	{
		Tags.Add(Entry.FactionTag);
	}
	return Tags;
}

TArray<FUWReputationChange> UUWReputationComponent::GetHistoryForFaction(const FGameplayTag& FactionTag) const
{
	TArray<FUWReputationChange> Filtered;
	for (const FUWReputationChange& Entry : History)
	{
		if (Entry.FactionTag == FactionTag)
		{
			Filtered.Add(Entry);
		}
	}
	return Filtered;
}

// ========== Actions ==========

void UUWReputationComponent::ModifyReputation(const FGameplayTag& FactionTag, float Amount, const FString& Reason)
{
	if (!FactionTag.IsValid() || FMath::IsNearlyZero(Amount))
	{
		return;
	}

	const float OldValue = GetReputation(FactionTag);
	const float NewValue = UWReputation::ClampReputation(OldValue + Amount);
	FUWFactionRepEntry& Entry = FindOrAddRepEntry(Reputations, FactionTag);
	Entry.Value = NewValue;

	UE_LOG(LogUWProgression, Log, TEXT("UWReputation [%s]: %s %+.1f (%.1f -> %.1f) — %s"),
		*GetOwner()->GetName(), *FactionTag.ToString(), Amount, OldValue, NewValue, *Reason);

	// Broadcast value change
	OnReputationChanged.Broadcast(FactionTag, NewValue, OldValue, Reason);

	// Check for tier transition
	CheckTierTransition(FactionTag, OldValue, NewValue);

	// Record history
	AddHistoryEntry(FactionTag, Amount, Reason);
}

void UUWReputationComponent::SetReputation(const FGameplayTag& FactionTag, float Value)
{
	if (!FactionTag.IsValid())
	{
		return;
	}

	const float ClampedValue = UWReputation::ClampReputation(Value);
	const float OldValue = GetReputation(FactionTag);
	FUWFactionRepEntry& Entry = FindOrAddRepEntry(Reputations, FactionTag);
	Entry.Value = ClampedValue;

	// Update cached tier
	CachedTiers.Add(FactionTag, UWReputation::GetTierForValue(ClampedValue));

	UE_LOG(LogUWProgression, Log, TEXT("UWReputation [%s]: Set %s = %.1f (was %.1f)"),
		*GetOwner()->GetName(), *FactionTag.ToString(), ClampedValue, OldValue);
}

void UUWReputationComponent::InitializeFromDatabase(const UUWFactionDatabase* Database)
{
	if (!Database)
	{
		UE_LOG(LogUWProgression, Warning, TEXT("UWReputationComponent::InitializeFromDatabase — null database."));
		return;
	}

	for (const FUWFactionDefinition& Def : Database->Factions)
	{
		if (!Def.FactionTag.IsValid())
		{
			continue;
		}

		// Only set initial value if we don't already have a saved value for this faction
		if (!FindRepEntryConst(Reputations, Def.FactionTag))
		{
			const float Initial = UWReputation::ClampReputation(Def.InitialReputation);
			FUWFactionRepEntry NewEntry;
			NewEntry.FactionTag = Def.FactionTag;
			NewEntry.Value = Initial;
			Reputations.Add(NewEntry);
			CachedTiers.Add(Def.FactionTag, UWReputation::GetTierForValue(Initial));
		}
	}

	UE_LOG(LogUWProgression, Log, TEXT("UWReputationComponent [%s]: Initialized %d factions from database '%s'."),
		*GetOwner()->GetName(), Database->Factions.Num(), *Database->GetName());
}

void UUWReputationComponent::ResetAllReputations()
{
	Reputations.Empty();
	CachedTiers.Empty();
	History.Empty();

	UE_LOG(LogUWProgression, Log, TEXT("UWReputationComponent [%s]: All reputations reset."),
		*GetOwner()->GetName());
}

// ========== Serialization ==========

void UUWReputationComponent::SerializeToJson(TSharedRef<FJsonObject> OutJson) const
{
	// Serialize reputations
	TSharedRef<FJsonObject> RepsObj = MakeShared<FJsonObject>();
	for (const FUWFactionRepEntry& Entry : Reputations)
	{
		RepsObj->SetNumberField(Entry.FactionTag.ToString(), Entry.Value);
	}
	OutJson->SetObjectField(TEXT("reputations"), RepsObj);

	// Serialize history
	TArray<TSharedPtr<FJsonValue>> HistArray;
	for (const FUWReputationChange& HistEntry : History)
	{
		TSharedRef<FJsonObject> EntryObj = MakeShared<FJsonObject>();
		EntryObj->SetStringField(TEXT("faction"), HistEntry.FactionTag.ToString());
		EntryObj->SetNumberField(TEXT("amount"), HistEntry.Amount);
		EntryObj->SetStringField(TEXT("reason"), HistEntry.Reason);
		EntryObj->SetNumberField(TEXT("timestamp"), HistEntry.Timestamp);
		HistArray.Add(MakeShared<FJsonValueObject>(EntryObj));
	}
	OutJson->SetArrayField(TEXT("history"), HistArray);
}

void UUWReputationComponent::DeserializeFromJson(const TSharedRef<FJsonObject>& InJson)
{
	// Load reputations
	Reputations.Empty();
	CachedTiers.Empty();

	const TSharedPtr<FJsonObject>* RepsObjPtr = nullptr;
	if (InJson->TryGetObjectField(TEXT("reputations"), RepsObjPtr) && RepsObjPtr)
	{
		for (const auto& Pair : (*RepsObjPtr)->Values)
		{
			double Val = 0.0;
			if (Pair.Value->TryGetNumber(Val))
			{
				FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*Pair.Key), false);
				if (Tag.IsValid())
				{
					const float Clamped = UWReputation::ClampReputation(static_cast<float>(Val));
					FUWFactionRepEntry NewEntry;
					NewEntry.FactionTag = Tag;
					NewEntry.Value = Clamped;
					Reputations.Add(NewEntry);
					CachedTiers.Add(Tag, UWReputation::GetTierForValue(Clamped));
				}
			}
		}
	}

	// Load history
	History.Empty();
	const TArray<TSharedPtr<FJsonValue>>* HistArrayPtr = nullptr;
	if (InJson->TryGetArrayField(TEXT("history"), HistArrayPtr) && HistArrayPtr)
	{
		for (const TSharedPtr<FJsonValue>& JsonVal : *HistArrayPtr)
		{
			const TSharedPtr<FJsonObject>* EntryObjPtr = nullptr;
			if (JsonVal->TryGetObject(EntryObjPtr) && EntryObjPtr)
			{
				FUWReputationChange HistEntry;
				FString FactionStr;
				if ((*EntryObjPtr)->TryGetStringField(TEXT("faction"), FactionStr))
				{
					HistEntry.FactionTag = FGameplayTag::RequestGameplayTag(FName(*FactionStr), false);
				}
				double AmountVal = 0.0;
				if ((*EntryObjPtr)->TryGetNumberField(TEXT("amount"), AmountVal))
				{
					HistEntry.Amount = static_cast<float>(AmountVal);
				}
				(*EntryObjPtr)->TryGetStringField(TEXT("reason"), HistEntry.Reason);
				double Ts = 0.0;
				if ((*EntryObjPtr)->TryGetNumberField(TEXT("timestamp"), Ts))
				{
					HistEntry.Timestamp = static_cast<float>(Ts);
				}
				History.Add(HistEntry);
			}
		}
	}

	UE_LOG(LogUWProgression, Log, TEXT("UWReputationComponent: Deserialized %d factions, %d history entries."),
		Reputations.Num(), History.Num());
}

// ========== Private ==========

void UUWReputationComponent::OnRep_Reputations()
{
	// Client received updated reputations — rebuild cached tiers and check for transitions
	for (const FUWFactionRepEntry& Entry : Reputations)
	{
		const EUWReputationTier NewTier = UWReputation::GetTierForValue(Entry.Value);
		const EUWReputationTier* OldTierPtr = CachedTiers.Find(Entry.FactionTag);

		if (OldTierPtr && *OldTierPtr != NewTier)
		{
			const EUWReputationTier OldTier = *OldTierPtr;
			CachedTiers.Add(Entry.FactionTag, NewTier);
			OnTierChanged.Broadcast(Entry.FactionTag, NewTier, OldTier);
			K2_OnTierChanged(Entry.FactionTag, NewTier, OldTier);
		}
		else if (!OldTierPtr)
		{
			CachedTiers.Add(Entry.FactionTag, NewTier);
		}
	}
}

void UUWReputationComponent::CheckTierTransition(const FGameplayTag& FactionTag, float OldValue, float NewValue)
{
	const EUWReputationTier OldTier = UWReputation::GetTierForValue(OldValue);
	const EUWReputationTier NewTier = UWReputation::GetTierForValue(NewValue);

	CachedTiers.Add(FactionTag, NewTier);

	if (OldTier != NewTier)
	{
		UE_LOG(LogUWProgression, Log, TEXT("UWReputation [%s]: Tier change for %s: %s -> %s"),
			*GetOwner()->GetName(), *FactionTag.ToString(),
			*UWReputation::GetTierDisplayName(OldTier).ToString(),
			*UWReputation::GetTierDisplayName(NewTier).ToString());

		OnTierChanged.Broadcast(FactionTag, NewTier, OldTier);
		K2_OnTierChanged(FactionTag, NewTier, OldTier);
	}
}

void UUWReputationComponent::AddHistoryEntry(const FGameplayTag& FactionTag, float Amount, const FString& Reason)
{
	FUWReputationChange HistEntry;
	HistEntry.FactionTag = FactionTag;
	HistEntry.Amount = Amount;
	HistEntry.Reason = Reason;

	if (const UWorld* World = GetWorld())
	{
		HistEntry.Timestamp = World->GetTimeSeconds();
	}

	// Insert at front (most recent first)
	History.Insert(HistEntry, 0);

	// Trim history if needed
	if (MaxHistorySize > 0 && History.Num() > MaxHistorySize)
	{
		History.SetNum(MaxHistorySize);
	}
}
