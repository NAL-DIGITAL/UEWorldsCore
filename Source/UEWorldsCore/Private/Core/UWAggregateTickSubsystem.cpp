// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWAggregateTickSubsystem.h"

DECLARE_CYCLE_STAT(TEXT("UWAggregateTick"), STAT_UWAggregateTick, STATGROUP_Game);

void UUWAggregateTickSubsystem::RegisterTickable(IUWAggregateTick* Tickable)
{
	if (!Tickable) return;

	if (bIsTicking)
	{
		PendingAdds.AddUnique(Tickable);
		return;
	}

	Tickables.AddUnique(Tickable);
}

void UUWAggregateTickSubsystem::UnregisterTickable(IUWAggregateTick* Tickable)
{
	if (!Tickable) return;

	if (bIsTicking)
	{
		PendingRemoves.AddUnique(Tickable);
		return;
	}

	Tickables.Remove(Tickable);
}

void UUWAggregateTickSubsystem::Tick(float DeltaTime)
{
	SCOPE_CYCLE_COUNTER(STAT_UWAggregateTick);

	bIsTicking = true;

	for (IUWAggregateTick* Tickable : Tickables)
	{
		if (Tickable)
		{
			Tickable->AggregateTick(DeltaTime);
		}
	}

	bIsTicking = false;

	// Process deferred adds/removes
	for (IUWAggregateTick* Add : PendingAdds)
	{
		Tickables.AddUnique(Add);
	}
	PendingAdds.Empty();

	for (IUWAggregateTick* Remove : PendingRemoves)
	{
		Tickables.Remove(Remove);
	}
	PendingRemoves.Empty();
}

TStatId UUWAggregateTickSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWAggregateTickSubsystem, STATGROUP_Game);
}
