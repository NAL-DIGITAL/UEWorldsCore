// Copyright NALWorlds Team. All Rights Reserved.

#include "Combat/UWEffectApplicationOrder.h"

TArray<FActiveGameplayEffectHandle> UUWEffectApplicationOrder::ApplyAllGroups(UAbilitySystemComponent* ASC, int32 Level) const
{
	TArray<FActiveGameplayEffectHandle> AllHandles;
	if (!ASC) return AllHandles;

	// Sort groups by weight
	TArray<int32> SortedIndices;
	for (int32 i = 0; i < Groups.Num(); i++)
	{
		SortedIndices.Add(i);
	}
	SortedIndices.Sort([this](int32 A, int32 B)
	{
		return Groups[A].Weight < Groups[B].Weight;
	});

	// Apply in order
	for (int32 Index : SortedIndices)
	{
		const FUWEffectGroup& Group = Groups[Index];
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
