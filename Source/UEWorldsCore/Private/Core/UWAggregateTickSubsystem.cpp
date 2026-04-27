// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWAggregateTickSubsystem.h"

DECLARE_CYCLE_STAT(TEXT("UWAggregateTick"), STAT_UWAggregateTick, STATGROUP_Game);

void UUWAggregateTickSubsystem::RegisterTickable(UObject* Tickable)
{
	if (!Tickable) return;

	// Verify the object implements IUWAggregateTick
	if (!Cast<IUWAggregateTick>(Tickable))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWAggregateTickSubsystem::RegisterTickable — Object %s does not implement IUWAggregateTick"),
			*Tickable->GetName());
		return;
	}

	TWeakObjectPtr<UObject> WeakTickable(Tickable);

	if (bIsTicking)
	{
		PendingAdds.AddUnique(WeakTickable);
		return;
	}

	Tickables.AddUnique(WeakTickable);
}

void UUWAggregateTickSubsystem::UnregisterTickable(UObject* Tickable)
{
	if (!Tickable) return;

	TWeakObjectPtr<UObject> WeakTickable(Tickable);

	if (bIsTicking)
	{
		PendingRemoves.AddUnique(WeakTickable);
		return;
	}

	Tickables.Remove(WeakTickable);
}

void UUWAggregateTickSubsystem::Tick(float DeltaTime)
{
	SCOPE_CYCLE_COUNTER(STAT_UWAggregateTick);

	bIsTicking = true;

	// Iterate forward and tick valid entries. Collect stale indices for removal
	// after the loop to avoid RemoveAtSwap changing iteration order mid-loop.
	TArray<int32, TInlineAllocator<8>> StaleIndices;
	for (int32 i = 0; i < Tickables.Num(); ++i)
	{
		if (Tickables[i].IsValid())
		{
			if (IUWAggregateTick* TickInterface = Cast<IUWAggregateTick>(Tickables[i].Get()))
			{
				TickInterface->AggregateTick(DeltaTime);
			}
		}
		else
		{
			// Object was destroyed without unregistering — mark for removal
			StaleIndices.Add(i);
		}
	}

	// Remove stale entries in reverse order so indices remain valid
	for (int32 j = StaleIndices.Num() - 1; j >= 0; --j)
	{
		Tickables.RemoveAtSwap(StaleIndices[j], EAllowShrinking::No);
	}

	bIsTicking = false;

	// Process deferred adds/removes
	for (const TWeakObjectPtr<UObject>& Add : PendingAdds)
	{
		if (Add.IsValid())
		{
			Tickables.AddUnique(Add);
		}
	}
	PendingAdds.Empty();

	for (const TWeakObjectPtr<UObject>& Remove : PendingRemoves)
	{
		Tickables.Remove(Remove);
	}
	PendingRemoves.Empty();
}

TStatId UUWAggregateTickSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWAggregateTickSubsystem, STATGROUP_Game);
}
