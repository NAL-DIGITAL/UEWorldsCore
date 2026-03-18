// Copyright NALWorlds Team. All Rights Reserved.

#include "Reputation/UWFactionSubsystem.h"
#include "Reputation/UWFactionDatabase.h"
#include "Reputation/UWReputationComponent.h"
#include "UWProgression.h"

void UUWFactionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UE_LOG(LogUWProgression, Log, TEXT("UWFactionSubsystem initialized."));
}

void UUWFactionSubsystem::Deinitialize()
{
	ActiveDatabase = nullptr;
	FactionIndexCache.Empty();

	UE_LOG(LogUWProgression, Log, TEXT("UWFactionSubsystem deinitialized."));
	Super::Deinitialize();
}

// ===== Database Management =====

void UUWFactionSubsystem::RegisterFactionDatabase(UUWFactionDatabase* Database)
{
	if (!Database)
	{
		UE_LOG(LogUWProgression, Warning, TEXT("UWFactionSubsystem::RegisterFactionDatabase — null database."));
		return;
	}

	ActiveDatabase = Database;
	RebuildCache();

#if WITH_EDITOR
	Database->ValidateData();
#endif

	UE_LOG(LogUWProgression, Log, TEXT("UWFactionSubsystem: Registered database '%s' with %d factions."),
		*Database->GetName(), Database->Factions.Num());
}

// ===== Faction Queries =====

bool UUWFactionSubsystem::GetFactionInfo(const FGameplayTag& FactionTag, FUWFactionDefinition& OutDefinition) const
{
	if (!ActiveDatabase)
	{
		return false;
	}

	const int32* IndexPtr = FactionIndexCache.Find(FactionTag);
	if (!IndexPtr)
	{
		return false;
	}

	if (ActiveDatabase->Factions.IsValidIndex(*IndexPtr))
	{
		OutDefinition = ActiveDatabase->Factions[*IndexPtr];
		return true;
	}

	return false;
}

TArray<FGameplayTag> UUWFactionSubsystem::GetAllFactions() const
{
	if (!ActiveDatabase)
	{
		return {};
	}
	return ActiveDatabase->GetAllFactionTags();
}

float UUWFactionSubsystem::GetFactionRelationshipModifier(const FGameplayTag& FactionA, const FGameplayTag& FactionB) const
{
	if (!ActiveDatabase)
	{
		return 0.f;
	}
	return ActiveDatabase->GetRelationshipModifier(FactionA, FactionB);
}

bool UUWFactionSubsystem::IsFactionHostileTo(const FGameplayTag& FactionA, const FGameplayTag& FactionB) const
{
	return GetFactionRelationshipModifier(FactionA, FactionB) <= -0.3f;
}

bool UUWFactionSubsystem::IsFactionAlliedWith(const FGameplayTag& FactionA, const FGameplayTag& FactionB) const
{
	return GetFactionRelationshipModifier(FactionA, FactionB) >= 0.3f;
}

TArray<FGameplayTag> UUWFactionSubsystem::GetAlliedFactions(const FGameplayTag& FactionTag) const
{
	TArray<FGameplayTag> Result;
	if (!ActiveDatabase)
	{
		return Result;
	}

	const FUWFactionDefinition* Def = ActiveDatabase->FindFaction(FactionTag);
	if (!Def)
	{
		return Result;
	}

	for (const FUWFactionRelationship& Rel : Def->Relationships)
	{
		if (Rel.Modifier >= 0.3f && Rel.OtherFaction.IsValid())
		{
			Result.Add(Rel.OtherFaction);
		}
	}

	return Result;
}

TArray<FGameplayTag> UUWFactionSubsystem::GetHostileFactions(const FGameplayTag& FactionTag) const
{
	TArray<FGameplayTag> Result;
	if (!ActiveDatabase)
	{
		return Result;
	}

	const FUWFactionDefinition* Def = ActiveDatabase->FindFaction(FactionTag);
	if (!Def)
	{
		return Result;
	}

	for (const FUWFactionRelationship& Rel : Def->Relationships)
	{
		if (Rel.Modifier <= -0.3f && Rel.OtherFaction.IsValid())
		{
			Result.Add(Rel.OtherFaction);
		}
	}

	return Result;
}

// ===== Reputation Operations =====

void UUWFactionSubsystem::ApplyReputationWithRelationships(UUWReputationComponent* ReputationComp,
	const FGameplayTag& FactionTag, float Amount, const FString& Reason)
{
	if (!ReputationComp)
	{
		UE_LOG(LogUWProgression, Warning, TEXT("UWFactionSubsystem::ApplyReputationWithRelationships — null component."));
		return;
	}

	if (!FactionTag.IsValid() || FMath::IsNearlyZero(Amount))
	{
		return;
	}

	// Apply the primary reputation change
	ReputationComp->ModifyReputation(FactionTag, Amount, Reason);

	// Cascade to related factions
	if (ActiveDatabase)
	{
		const FUWFactionDefinition* Def = ActiveDatabase->FindFaction(FactionTag);
		if (Def)
		{
			for (const FUWFactionRelationship& Rel : Def->Relationships)
			{
				if (!Rel.OtherFaction.IsValid() || FMath::IsNearlyZero(Rel.Modifier))
				{
					continue;
				}

				const float CascadeAmount = Amount * Rel.Modifier;
				FString CascadeReason = FString::Printf(TEXT("Cascade from %s: %s (x%.2f)"),
					*FactionTag.ToString(), *Reason, Rel.Modifier);

				ReputationComp->ModifyReputation(Rel.OtherFaction, CascadeAmount, CascadeReason);

				UE_LOG(LogUWProgression, Verbose,
					TEXT("UWFactionSubsystem: Cascade %s %+.1f -> %s %+.1f (modifier: %.2f)"),
					*FactionTag.ToString(), Amount,
					*Rel.OtherFaction.ToString(), CascadeAmount, Rel.Modifier);
			}
		}
	}
}

FText UUWFactionSubsystem::GetTierDisplayName(EUWReputationTier Tier)
{
	return UWReputation::GetTierDisplayName(Tier);
}

TArray<FUWReputationTierInfo> UUWFactionSubsystem::GetAllTierInfos()
{
	return UWReputation::GetAllTierInfos();
}

// ===== Private =====

void UUWFactionSubsystem::RebuildCache()
{
	FactionIndexCache.Empty();

	if (!ActiveDatabase)
	{
		return;
	}

	for (int32 i = 0; i < ActiveDatabase->Factions.Num(); ++i)
	{
		const FGameplayTag& Tag = ActiveDatabase->Factions[i].FactionTag;
		if (Tag.IsValid())
		{
			FactionIndexCache.Add(Tag, i);
		}
	}
}
