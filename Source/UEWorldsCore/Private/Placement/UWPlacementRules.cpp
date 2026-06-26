// Copyright NALWorlds Team. All Rights Reserved.

#include "Placement/UWPlacementRules.h"

UUWPlacementRules::UUWPlacementRules()
{
	CategoryName = FName(TEXT("UWWorlds"));
	SectionName = FName(TEXT("Placement Rules"));
}

const UUWPlacementRules* UUWPlacementRules::Get()
{
	return GetDefault<UUWPlacementRules>();
}

void UUWPlacementRules::PostInitProperties()
{
	Super::PostInitProperties();
	bIsCacheBuilt = false;
	EnsureCacheBuilt();
}

void UUWPlacementRules::PostLoad()
{
	Super::PostLoad();
	bIsCacheBuilt = false;
	EnsureCacheBuilt();
}

#if WITH_EDITOR
void UUWPlacementRules::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	bIsCacheBuilt = false;
	BuildCache();
	bIsCacheBuilt = true;
}
#endif

void UUWPlacementRules::EnsureCacheBuilt() const
{
	if (!bIsCacheBuilt)
	{
		BuildCache();
		bIsCacheBuilt = true;
	}
}

void UUWPlacementRules::BuildCache() const
{
	RuleCache.PairBehaviors.Empty();
	ValidSurfacesCache.Empty();

	FGameplayTagContainer AllObjectTags;
	FGameplayTagContainer AllSurfaceTags;
	for (const FUWPlacementRuleSet& RuleSet : RuleSets)
	{
		AllObjectTags.AppendTags(RuleSet.ApplicableObjects);
		AllSurfaceTags.AppendTags(RuleSet.Rule.AllowedSurfaces);
	}

	for (auto ObjectIt = AllObjectTags.CreateConstIterator(); ObjectIt; ++ObjectIt)
	{
		const FGameplayTag& ObjectTag = *ObjectIt;
		FGameplayTagContainer& ValidSurfaces = ValidSurfacesCache.Add(ObjectTag);

		for (auto SurfaceIt = AllSurfaceTags.CreateConstIterator(); SurfaceIt; ++SurfaceIt)
		{
			const FGameplayTag& SurfaceTag = *SurfaceIt;

			const FUWPlacementRule* BestRule = nullptr;
			int32 HighestPriority = TNumericLimits<int32>::Lowest();

			for (const FUWPlacementRuleSet& RuleSet : RuleSets)
			{
				if (HasMatchingTag(ObjectTag, RuleSet.ApplicableObjects) &&
					HasMatchingTag(SurfaceTag, RuleSet.Rule.AllowedSurfaces) &&
					RuleSet.Rule.Priority > HighestPriority)
				{
					BestRule = &RuleSet.Rule;
					HighestPriority = RuleSet.Rule.Priority;
				}
			}

			if (!BestRule)
			{
				continue;
			}

			FUWPlacementBehavior Behavior;
			Behavior.bCanMove = BestRule->bCanMove;
			Behavior.bCanRotate = BestRule->bCanRotate;
			Behavior.bInvertRotation = BestRule->bInvertRotation;
			Behavior.bKeepZ = BestRule->bKeepZ;
			Behavior.bAttachToSocket = BestRule->bAttachToSocket;
			Behavior.bSnapToSurface = BestRule->bSnapToSurface;

			const FName PairKey = FUWPlacementRuleCache::GetPairKey(ObjectTag, SurfaceTag);
			RuleCache.PairBehaviors.Add(PairKey, Behavior);

			ValidSurfaces.AddTag(SurfaceTag);
		}
	}
}

bool UUWPlacementRules::HasMatchingTag(const FGameplayTag& Tag, const FGameplayTagContainer& Container)
{
	// HasTag is hierarchy-aware (parent tags match child); HasTagExact is strict.
	// We accept either to allow rules to be written at any hierarchy level.
	return Container.HasTagExact(Tag) || Container.HasTag(Tag);
}

bool UUWPlacementRules::GetBehavior(const FGameplayTag& ObjectTag, const FGameplayTag& SurfaceTag, FUWPlacementBehavior& OutBehavior) const
{
	EnsureCacheBuilt();
	const FName PairKey = FUWPlacementRuleCache::GetPairKey(ObjectTag, SurfaceTag);
	if (const FUWPlacementBehavior* Found = RuleCache.PairBehaviors.Find(PairKey))
	{
		OutBehavior = *Found;
		return true;
	}
	return false;
}

bool UUWPlacementRules::GetValidSurfacesForObject(const FGameplayTag& ObjectTag, TArray<FGameplayTag>& OutSurfaceTags) const
{
	EnsureCacheBuilt();
	if (const FGameplayTagContainer* Found = ValidSurfacesCache.Find(ObjectTag))
	{
		Found->GetGameplayTagArray(OutSurfaceTags);
		return true;
	}
	return false;
}

bool UUWPlacementRules::CanMove(const FGameplayTag& ObjectTag, const FGameplayTag& SurfaceTag) const
{
	FUWPlacementBehavior B;
	return GetBehavior(ObjectTag, SurfaceTag, B) && B.bCanMove;
}

bool UUWPlacementRules::CanRotate(const FGameplayTag& ObjectTag, const FGameplayTag& SurfaceTag) const
{
	FUWPlacementBehavior B;
	return GetBehavior(ObjectTag, SurfaceTag, B) && B.bCanRotate;
}

bool UUWPlacementRules::ShouldInvertRotation(const FGameplayTag& ObjectTag, const FGameplayTag& SurfaceTag) const
{
	FUWPlacementBehavior B;
	return GetBehavior(ObjectTag, SurfaceTag, B) && B.bInvertRotation;
}

bool UUWPlacementRules::ShouldSnapToSurface(const FGameplayTag& ObjectTag, const FGameplayTag& SurfaceTag) const
{
	FUWPlacementBehavior B;
	return GetBehavior(ObjectTag, SurfaceTag, B) && B.bSnapToSurface;
}

bool UUWPlacementRules::ShouldKeepZ(const FGameplayTag& ObjectTag, const FGameplayTag& SurfaceTag) const
{
	FUWPlacementBehavior B;
	return GetBehavior(ObjectTag, SurfaceTag, B) && B.bKeepZ;
}

bool UUWPlacementRules::ShouldAttachToSocket(const FGameplayTag& ObjectTag, const FGameplayTag& SurfaceTag) const
{
	FUWPlacementBehavior B;
	return GetBehavior(ObjectTag, SurfaceTag, B) && B.bAttachToSocket;
}
