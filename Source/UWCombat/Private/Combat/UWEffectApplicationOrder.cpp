// Copyright NALWorlds Team. All Rights Reserved.

#include "Combat/UWEffectApplicationOrder.h"

TArray<FActiveGameplayEffectHandle> UUWEffectApplicationOrder::ApplyAllGroups(UAbilitySystemComponent* ASC, int32 Level) const
{
	TArray<FActiveGameplayEffectHandle> AllHandles;
	if (!ASC) return AllHandles;

	// Sort groups by weight
	TArray<const FUWEffectGroup*> SortedGroups;
	for (const FUWEffectGroup& Group : Groups)
	{
		SortedGroups.Add(&Group);
	}
	SortedGroups.Sort([](const FUWEffectGroup* A, const FUWEffectGroup* B)
	{
		return A->Weight < B->Weight;
	});

	// Apply in order
	for (const FUWEffectGroup* Group : SortedGroups)
	{
		for (const TSubclassOf<UGameplayEffect>& EffectClass : Group->Effects)
		{
			if (EffectClass)
			{
				FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
				Context.AddSourceObject(this);
				FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec(EffectClass, Level, Context);
				if (Spec.IsValid())
				{
					FActiveGameplayEffectHandle Handle = ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
					if (Handle.IsValid())
					{
						AllHandles.Add(Handle);
					}
				}
			}
		}
	}

	return AllHandles;
}

TArray<FActiveGameplayEffectHandle> UUWEffectApplicationOrder::ApplyGroup(UAbilitySystemComponent* ASC, const FString& GroupName, int32 Level) const
{
	TArray<FActiveGameplayEffectHandle> Handles;
	if (!ASC) return Handles;

	for (const FUWEffectGroup& Group : Groups)
	{
		if (Group.GroupName == GroupName)
		{
			for (const TSubclassOf<UGameplayEffect>& EffectClass : Group.Effects)
			{
				if (EffectClass)
				{
					FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
					Context.AddSourceObject(this);
					FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec(EffectClass, Level, Context);
					if (Spec.IsValid())
					{
						FActiveGameplayEffectHandle Handle = ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
						if (Handle.IsValid())
						{
							Handles.Add(Handle);
						}
					}
				}
			}
			break;
		}
	}

	return Handles;
}

void UUWEffectApplicationOrder::RemoveEffectHandles(UAbilitySystemComponent* ASC, const TArray<FActiveGameplayEffectHandle>& Handles)
{
	if (!ASC) return;

	for (const FActiveGameplayEffectHandle& Handle : Handles)
	{
		if (Handle.IsValid())
		{
			ASC->RemoveActiveGameplayEffect(Handle);
		}
	}
}
