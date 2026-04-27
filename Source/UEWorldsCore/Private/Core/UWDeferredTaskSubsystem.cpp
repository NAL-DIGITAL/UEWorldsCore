// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWDeferredTaskSubsystem.h"

DECLARE_CYCLE_STAT(TEXT("UWDeferredTaskSubsystem Tick"), STAT_UWDeferredTask, STATGROUP_Game);

int32 UUWDeferredTaskSubsystem::QueueTask(const FString& DebugName)
{
	// Blueprint-only version — use QueueBlueprintTask instead
	return -1;
}

int32 UUWDeferredTaskSubsystem::QueueTask(TFunction<void()>&& Task, const FString& DebugName)
{
	FDeferredTask NewTask;
	NewTask.Handle = NextHandle++;
	NewTask.DebugName = DebugName;
	NewTask.NativeTask = MoveTemp(Task);
	PendingTasks.Add(MoveTemp(NewTask));
	return NewTask.Handle;
}

int32 UUWDeferredTaskSubsystem::QueueBlueprintTask(FUWDeferredTaskDelegate Task, const FString& DebugName)
{
	FDeferredTask NewTask;
	NewTask.Handle = NextHandle++;
	NewTask.DebugName = DebugName;
	NewTask.BlueprintTask = Task;
	PendingTasks.Add(MoveTemp(NewTask));
	return NewTask.Handle;
}

bool UUWDeferredTaskSubsystem::CancelTask(int32 TaskHandle)
{
	for (FDeferredTask& Task : PendingTasks)
	{
		if (Task.Handle == TaskHandle && !Task.bCancelled)
		{
			Task.bCancelled = true;
			return true;
		}
	}
	return false;
}

int32 UUWDeferredTaskSubsystem::GetPendingTaskCount() const
{
	int32 Count = 0;
	for (const FDeferredTask& Task : PendingTasks)
	{
		if (!Task.bCancelled)
		{
			Count++;
		}
	}
	return Count;
}

void UUWDeferredTaskSubsystem::ClearAllTasks()
{
	PendingTasks.Empty();
}

void UUWDeferredTaskSubsystem::Tick(float DeltaTime)
{
	SCOPE_CYCLE_COUNTER(STAT_UWDeferredTask);

	if (PendingTasks.Num() == 0)
	{
		return;
	}

	const double StartTime = FPlatformTime::Seconds();
	const double BudgetSeconds = FrameBudgetMs / 1000.0;

	int32 ProcessedCount = 0;
	while (ProcessedCount < PendingTasks.Num())
	{
		FDeferredTask& Task = PendingTasks[ProcessedCount];
		ProcessedCount++;

		if (Task.bCancelled)
		{
			continue;
		}

		// Execute the task
		if (Task.NativeTask)
		{
			Task.NativeTask();
		}
		else if (Task.BlueprintTask.IsBound())
		{
			Task.BlueprintTask.Execute();
		}

		// Check budget
		const double ElapsedTime = FPlatformTime::Seconds() - StartTime;
		if (ElapsedTime >= BudgetSeconds)
		{
			break;
		}
	}

	// Remove all processed tasks in one O(N) batch instead of N × O(N) individual removes
	if (ProcessedCount > 0)
	{
		PendingTasks.RemoveAt(0, ProcessedCount, EAllowShrinking::No);
	}

	// Clean up empty array
	if (PendingTasks.Num() == 0)
	{
		PendingTasks.Shrink();
	}
}

TStatId UUWDeferredTaskSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWDeferredTaskSubsystem, STATGROUP_Game);
}
