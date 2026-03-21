// Copyright NALWorlds Team. All Rights Reserved.

#include "UWAnimMontageSelector.h"

TSoftObjectPtr<UAnimMontage> FUWMontageSelectionSet::SelectMontage(const FGameplayTagContainer& ContextTags) const
{
	// Sort by priority (descending), then by specificity (most tags)
	const FUWTaggedMontage* BestMatch = nullptr;
	int32 BestPriority = -1;
	int32 BestSpecificity = -1;

	for (const FUWTaggedMontage& Entry : Entries)
	{
		if (!Entry.Montage.IsNull() && ContextTags.HasAll(Entry.RequiredTags))
		{
			int32 Specificity = Entry.RequiredTags.Num();
			if (Entry.Priority > BestPriority ||
				(Entry.Priority == BestPriority && Specificity > BestSpecificity))
			{
				BestMatch = &Entry;
				BestPriority = Entry.Priority;
				BestSpecificity = Specificity;
			}
		}
	}

	if (BestMatch)
	{
		return BestMatch->Montage;
	}
	return DefaultMontage;
}

UAnimMontage* FUWMontageSelectionSet::SelectAndLoadMontage(const FGameplayTagContainer& ContextTags) const
{
	TSoftObjectPtr<UAnimMontage> Selected = SelectMontage(ContextTags);
	if (Selected.IsNull())
	{
		return nullptr;
	}

	// Synchronous load (use streaming load for production)
	return Selected.LoadSynchronous();
}

UAnimMontage* UUWAnimMontageData::SelectMontage(FGameplayTag ActionTag, const FGameplayTagContainer& ContextTags) const
{
	if (const FUWMontageSelectionSet* Set = MontageSets.Find(ActionTag))
	{
		return Set->SelectAndLoadMontage(ContextTags);
	}
	return nullptr;
}
