// Copyright NALWorlds Team. All Rights Reserved.

#include "Reputation/UWFactionDatabase.h"
#include "UWProgression.h"

const FUWFactionDefinition* UUWFactionDatabase::FindFaction(const FGameplayTag& FactionTag) const
{
	for (const FUWFactionDefinition& Def : Factions)
	{
		if (Def.FactionTag == FactionTag)
		{
			return &Def;
		}
	}
	return nullptr;
}

float UUWFactionDatabase::GetRelationshipModifier(const FGameplayTag& FactionA, const FGameplayTag& FactionB) const
{
	const FUWFactionDefinition* DefA = FindFaction(FactionA);
	if (!DefA)
	{
		return 0.f;
	}

	for (const FUWFactionRelationship& Rel : DefA->Relationships)
	{
		if (Rel.OtherFaction == FactionB)
		{
			return Rel.Modifier;
		}
	}

	return 0.f;
}

bool UUWFactionDatabase::AreFactionsMutuallyHostile(const FGameplayTag& FactionA, const FGameplayTag& FactionB) const
{
	const float ModAB = GetRelationshipModifier(FactionA, FactionB);
	const float ModBA = GetRelationshipModifier(FactionB, FactionA);

	// Mutual hostility requires both directions to be negative
	return ModAB < -0.3f && ModBA < -0.3f;
}

TArray<FGameplayTag> UUWFactionDatabase::GetAllFactionTags() const
{
	TArray<FGameplayTag> Tags;
	Tags.Reserve(Factions.Num());
	for (const FUWFactionDefinition& Def : Factions)
	{
		if (Def.FactionTag.IsValid())
		{
			Tags.Add(Def.FactionTag);
		}
	}
	return Tags;
}

#if WITH_EDITOR
void UUWFactionDatabase::ValidateData() const
{
	TSet<FGameplayTag> SeenTags;
	for (int32 i = 0; i < Factions.Num(); ++i)
	{
		const FUWFactionDefinition& Def = Factions[i];

		if (!Def.FactionTag.IsValid())
		{
			UE_LOG(LogUWProgression, Warning, TEXT("FactionDatabase [%s]: Faction at index %d has an invalid tag."),
				*GetName(), i);
			continue;
		}

		if (SeenTags.Contains(Def.FactionTag))
		{
			UE_LOG(LogUWProgression, Warning, TEXT("FactionDatabase [%s]: Duplicate faction tag '%s' at index %d."),
				*GetName(), *Def.FactionTag.ToString(), i);
		}
		else
		{
			SeenTags.Add(Def.FactionTag);
		}

		// Validate relationships
		for (int32 j = 0; j < Def.Relationships.Num(); ++j)
		{
			const FUWFactionRelationship& Rel = Def.Relationships[j];
			if (!Rel.OtherFaction.IsValid())
			{
				UE_LOG(LogUWProgression, Warning,
					TEXT("FactionDatabase [%s]: Faction '%s' has an invalid relationship target at index %d."),
					*GetName(), *Def.FactionTag.ToString(), j);
			}
			if (Rel.OtherFaction == Def.FactionTag)
			{
				UE_LOG(LogUWProgression, Warning,
					TEXT("FactionDatabase [%s]: Faction '%s' has a self-referencing relationship at index %d."),
					*GetName(), *Def.FactionTag.ToString(), j);
			}
		}
	}
}
#endif
