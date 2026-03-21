// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWDeferredTaskSubsystem.generated.h"

/**
 * Frame-budget-aware deferred task queue.
 * Inspired by ActionRoguelike's RogueDeferredTaskSystem.
 *
 * Use for operations that can be spread across frames:
 * - Pool prewarming
 * - HTTP API batch operations
 * - World serialization chunks
 * - AI initialization waves
 *
 * Tasks are executed in FIFO order with a configurable per-frame time budget.
 */
UCLASS()
class UEWORLDSCORE_API UUWDeferredTaskSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// --- API ---

	/** Queue a task for deferred execution. Returns a handle for cancellation. */
	UFUNCTION(BlueprintCallable, Category = "UW|DeferredTask")
	int32 QueueTask(const FString& DebugName);

	/** Queue a native C++ task (lambda). */
	int32 QueueTask(TFunction<void()>&& Task, const FString& DebugName = TEXT(""));

	/** Cancel a queued task by handle. Returns true if cancelled. */
	UFUNCTION(BlueprintCallable, Category = "UW|DeferredTask")
	bool CancelTask(int32 TaskHandle);

	/** Get number of pending tasks. */
	UFUNCTION(BlueprintPure, Category = "UW|DeferredTask")
	int32 GetPendingTaskCount() const;

	/** Clear all pending tasks. */
	UFUNCTION(BlueprintCallable, Category = "UW|DeferredTask")
	void ClearAllTasks();

	/** Per-frame time budget in milliseconds (default 2ms). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|DeferredTask")
	float FrameBudgetMs = 2.0f;

	// --- TickableWorldSubsystem ---
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableInEditor() const override { return false; }

	/** Blueprint-assignable delegate for tasks (called when their turn comes). */
	DECLARE_DYNAMIC_DELEGATE(FUWDeferredTaskDelegate);

	/** Queue a Blueprint delegate as a deferred task. */
	UFUNCTION(BlueprintCallable, Category = "UW|DeferredTask")
	int32 QueueBlueprintTask(FUWDeferredTaskDelegate Task, const FString& DebugName = TEXT("Blueprint Task"));

private:
	struct FDeferredTask
	{
		int32 Handle = 0;
		FString DebugName;
		TFunction<void()> NativeTask;
		FUWDeferredTaskDelegate BlueprintTask;
		bool bCancelled = false;
	};

	TArray<FDeferredTask> PendingTasks;
	int32 NextHandle = 1;
};
