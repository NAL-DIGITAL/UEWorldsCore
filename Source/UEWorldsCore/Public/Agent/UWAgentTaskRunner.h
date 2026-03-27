// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Agent/UWAgentTypes.h"
#include "UWAgentTaskRunner.generated.h"

class UUWAgentControlSubsystem;

/**
 * UWAgentTaskRunner — Async multi-step task executor for composite agent commands.
 *
 * Composite commands (go_and_pickup, kill_target, etc.) need multiple frames to
 * complete because they involve NavMesh movement, attack animations, and wait
 * conditions.  Each composite command creates a Task with ordered Steps.
 * The runner ticks every frame, advancing each running task through its steps.
 *
 * Callers receive a task_id immediately and poll task.status for completion.
 */
UCLASS()
class UEWORLDSCORE_API UUWAgentTaskRunner : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	// --- Step definition ---

	/** A single step inside a task: an action to execute + an optional wait condition. */
	struct FAgentStep
	{
		/** Action to execute when this step starts. Returns success/failure of the action itself. */
		TFunction<FUWAgentResult(UWorld*)> Action;

		/** Optional predicate polled each tick after Action completes.
		 *  When it returns true (or is unset), the runner advances to the next step. */
		TFunction<bool(UWorld*)> WaitUntil;

		/** Per-step timeout in seconds. If the wait condition does not resolve
		 *  within this time, the task is marked failed. */
		float StepTimeoutSeconds = 10.f;

		/** Time accumulated waiting for WaitUntil after this step's Action executed. */
		float WaitElapsed = 0.f;

		/** Has the Action already been executed? */
		bool bActionExecuted = false;
	};

	// --- Task definition ---

	struct FAgentTask
	{
		FString TaskId;
		FString CommandName;
		TArray<FAgentStep> Steps;
		int32 CurrentStep = 0;
		bool bRunning = false;
		bool bCompleted = false;
		bool bFailed = false;
		FString FailReason;
		float TimeoutSeconds = 30.f;
		float ElapsedSeconds = 0.f;
		FDateTime StartedAt;
		FString LastStepMessage;
	};

	// --- Lifecycle ---

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// --- FTickableGameObject ---

	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual bool IsTickableInEditor() const override { return false; }
	virtual TStatId GetStatId() const override;

	// --- Task API ---

	/** Create a new multi-step task. Returns the task ID for status polling. */
	FString StartTask(const FString& CommandName, float TimeoutSeconds = 30.f);

	/** Append a step to a pending or running task. Steps execute in order.
	 *  @param TaskId       ID returned by StartTask.
	 *  @param Action       Lambda executed once when the step becomes current.
	 *  @param WaitUntil    Optional predicate polled each tick; step completes when true.
	 *  @param StepTimeout  Seconds before this step's wait is considered failed. */
	void AddStep(const FString& TaskId,
				 TFunction<FUWAgentResult(UWorld*)> Action,
				 TFunction<bool(UWorld*)> WaitUntil = nullptr,
				 float StepTimeout = 10.f);

	/** Get task status as an FUWAgentResult (Data = JSON with full status). */
	FUWAgentResult GetTaskStatus(const FString& TaskId) const;

	/** Cancel a running task. */
	void CancelTask(const FString& TaskId);

	/** Get all active (running or completed-within-60s) task IDs. */
	TArray<FString> GetActiveTaskIds() const;

	/** Execute an atomic command through the control subsystem. Convenience helper
	 *  so composite command lambdas don't have to look up the subsystem themselves. */
	FUWAgentResult ExecuteAtomic(const FString& CommandName, const FUWAgentParams& Params);

private:
	TMap<FString, TSharedPtr<FAgentTask>> Tasks;
	int32 NextTaskId = 1;

	/** Purge completed/failed tasks older than 60 seconds. */
	void PurgeOldTasks();

	/** Build JSON status string from task state. */
	static FString BuildTaskJson(const FAgentTask& Task);
};
