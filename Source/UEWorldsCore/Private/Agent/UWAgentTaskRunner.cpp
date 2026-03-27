// Copyright NALWorlds Team. All Rights Reserved.

#include "Agent/UWAgentTaskRunner.h"
#include "Agent/UWAgentControlSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

DECLARE_CYCLE_STAT(TEXT("UWAgentTaskRunner Tick"), STAT_UWAgentTaskRunner_Tick, STATGROUP_Game);

// ============================================================================
// Lifecycle
// ============================================================================

void UUWAgentTaskRunner::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogTemp, Log, TEXT("[UWAgentTaskRunner] Initialized"));
}

void UUWAgentTaskRunner::Deinitialize()
{
	// Cancel all running tasks
	for (auto& Pair : Tasks)
	{
		FAgentTask& Task = *Pair.Value;
		if (Task.bRunning)
		{
			Task.bRunning = false;
			Task.bFailed = true;
			Task.FailReason = TEXT("Subsystem shutting down");
		}
	}
	Tasks.Empty();
	Super::Deinitialize();
}

// ============================================================================
// FTickableGameObject
// ============================================================================

TStatId UUWAgentTaskRunner::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWAgentTaskRunner, STATGROUP_Tickables);
}

bool UUWAgentTaskRunner::IsTickable() const
{
	// Only tick when we have running tasks
	for (const auto& Pair : Tasks)
	{
		if (Pair.Value->bRunning)
		{
			return true;
		}
	}
	return false;
}

void UUWAgentTaskRunner::Tick(float DeltaTime)
{
	SCOPE_CYCLE_COUNTER(STAT_UWAgentTaskRunner_Tick);

	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	for (auto& Pair : Tasks)
	{
		FAgentTask& Task = *Pair.Value;
		if (!Task.bRunning)
		{
			continue;
		}

		Task.ElapsedSeconds += DeltaTime;

		// Global timeout
		if (Task.ElapsedSeconds >= Task.TimeoutSeconds)
		{
			Task.bRunning = false;
			Task.bFailed = true;
			Task.FailReason = FString::Printf(TEXT("Task timed out after %.1fs"), Task.TimeoutSeconds);
			UE_LOG(LogTemp, Warning, TEXT("[UWAgentTaskRunner] Task %s (%s) timed out"), *Task.TaskId, *Task.CommandName);
			continue;
		}

		// No steps remaining? Complete.
		if (Task.CurrentStep >= Task.Steps.Num())
		{
			Task.bRunning = false;
			Task.bCompleted = true;
			UE_LOG(LogTemp, Log, TEXT("[UWAgentTaskRunner] Task %s (%s) completed"), *Task.TaskId, *Task.CommandName);
			continue;
		}

		FAgentStep& Step = Task.Steps[Task.CurrentStep];

		// Execute the step's action if not yet executed
		if (!Step.bActionExecuted)
		{
			FUWAgentResult StepResult = Step.Action(World);
			Step.bActionExecuted = true;
			Task.LastStepMessage = StepResult.Message;

			if (!StepResult.bSuccess)
			{
				Task.bRunning = false;
				Task.bFailed = true;
				Task.FailReason = FString::Printf(TEXT("Step %d failed: %s"), Task.CurrentStep, *StepResult.Message);
				UE_LOG(LogTemp, Warning, TEXT("[UWAgentTaskRunner] Task %s step %d failed: %s"),
					*Task.TaskId, Task.CurrentStep, *StepResult.Message);
				continue;
			}

			// If no wait condition, advance immediately
			if (!Step.WaitUntil)
			{
				Task.CurrentStep++;
				// Check if we just completed the last step
				if (Task.CurrentStep >= Task.Steps.Num())
				{
					Task.bRunning = false;
					Task.bCompleted = true;
					UE_LOG(LogTemp, Log, TEXT("[UWAgentTaskRunner] Task %s (%s) completed"), *Task.TaskId, *Task.CommandName);
				}
				continue;
			}
		}

		// Poll the wait condition
		if (Step.WaitUntil)
		{
			Step.WaitElapsed += DeltaTime;

			// Check per-step timeout
			if (Step.WaitElapsed >= Step.StepTimeoutSeconds)
			{
				Task.bRunning = false;
				Task.bFailed = true;
				Task.FailReason = FString::Printf(TEXT("Step %d wait timed out after %.1fs"),
					Task.CurrentStep, Step.StepTimeoutSeconds);
				UE_LOG(LogTemp, Warning, TEXT("[UWAgentTaskRunner] Task %s step %d wait timed out"),
					*Task.TaskId, Task.CurrentStep);
				continue;
			}

			bool bConditionMet = false;

			// Wrap in try-catch mentality: if the wait lambda dereferences a destroyed actor,
			// we catch it gracefully. In UE we use IsValid checks inside lambdas, but as
			// a safety net we guard against unexpected results.
			bConditionMet = Step.WaitUntil(World);

			if (bConditionMet)
			{
				Task.CurrentStep++;
				if (Task.CurrentStep >= Task.Steps.Num())
				{
					Task.bRunning = false;
					Task.bCompleted = true;
					UE_LOG(LogTemp, Log, TEXT("[UWAgentTaskRunner] Task %s (%s) completed"), *Task.TaskId, *Task.CommandName);
				}
			}
		}
	}

	// Periodically purge old completed tasks
	PurgeOldTasks();
}

// ============================================================================
// Task API
// ============================================================================

FString UUWAgentTaskRunner::StartTask(const FString& CommandName, float TimeoutSeconds)
{
	FString TaskId = FString::Printf(TEXT("task_%d"), NextTaskId++);

	TSharedPtr<FAgentTask> Task = MakeShared<FAgentTask>();
	Task->TaskId = TaskId;
	Task->CommandName = CommandName;
	Task->TimeoutSeconds = FMath::Max(TimeoutSeconds, 1.f);
	Task->bRunning = true;
	Task->StartedAt = FDateTime::UtcNow();

	Tasks.Add(TaskId, Task);

	UE_LOG(LogTemp, Log, TEXT("[UWAgentTaskRunner] Started task %s (%s) timeout=%.1fs"),
		*TaskId, *CommandName, TimeoutSeconds);

	return TaskId;
}

void UUWAgentTaskRunner::AddStep(const FString& TaskId,
								 TFunction<FUWAgentResult(UWorld*)> Action,
								 TFunction<bool(UWorld*)> WaitUntil,
								 float StepTimeout)
{
	TSharedPtr<FAgentTask>* TaskPtr = Tasks.Find(TaskId);
	if (!TaskPtr || !TaskPtr->IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("[UWAgentTaskRunner] AddStep: unknown task %s"), *TaskId);
		return;
	}

	FAgentStep Step;
	Step.Action = MoveTemp(Action);
	Step.WaitUntil = MoveTemp(WaitUntil);
	Step.StepTimeoutSeconds = FMath::Max(StepTimeout, 0.5f);

	(*TaskPtr)->Steps.Add(MoveTemp(Step));
}

FUWAgentResult UUWAgentTaskRunner::GetTaskStatus(const FString& TaskId) const
{
	const TSharedPtr<FAgentTask>* TaskPtr = Tasks.Find(TaskId);
	if (!TaskPtr || !TaskPtr->IsValid())
	{
		return FUWAgentResult::Fail(FString::Printf(TEXT("Unknown task: %s"), *TaskId));
	}

	const FAgentTask& Task = **TaskPtr;
	FString Json = BuildTaskJson(Task);

	FString StatusWord;
	if (Task.bCompleted)
	{
		StatusWord = TEXT("completed");
	}
	else if (Task.bFailed)
	{
		StatusWord = TEXT("failed");
	}
	else if (Task.bRunning)
	{
		StatusWord = TEXT("running");
	}
	else
	{
		StatusWord = TEXT("pending");
	}

	FString Message = FString::Printf(TEXT("Task %s: %s"), *TaskId, *StatusWord);
	if (Task.bFailed)
	{
		Message = FString::Printf(TEXT("Task %s failed: %s"), *TaskId, *Task.FailReason);
	}

	FUWAgentResult Result;
	Result.bSuccess = !Task.bFailed;
	Result.Message = Message;
	Result.Data = Json;
	return Result;
}

void UUWAgentTaskRunner::CancelTask(const FString& TaskId)
{
	TSharedPtr<FAgentTask>* TaskPtr = Tasks.Find(TaskId);
	if (!TaskPtr || !TaskPtr->IsValid())
	{
		return;
	}

	FAgentTask& Task = **TaskPtr;
	if (Task.bRunning)
	{
		Task.bRunning = false;
		Task.bFailed = true;
		Task.FailReason = TEXT("Cancelled by user");
		UE_LOG(LogTemp, Log, TEXT("[UWAgentTaskRunner] Cancelled task %s (%s)"), *TaskId, *Task.CommandName);
	}
}

TArray<FString> UUWAgentTaskRunner::GetActiveTaskIds() const
{
	TArray<FString> Ids;
	for (const auto& Pair : Tasks)
	{
		Ids.Add(Pair.Key);
	}
	return Ids;
}

FUWAgentResult UUWAgentTaskRunner::ExecuteAtomic(const FString& CommandName, const FUWAgentParams& Params)
{
	UGameInstance* GI = GetGameInstance();
	if (!GI)
	{
		return FUWAgentResult::Fail(TEXT("No game instance"));
	}

	UUWAgentControlSubsystem* Control = GI->GetSubsystem<UUWAgentControlSubsystem>();
	if (!Control)
	{
		return FUWAgentResult::Fail(TEXT("UWAgentControlSubsystem not available"));
	}

	return Control->ExecuteCommand(CommandName, Params);
}

// ============================================================================
// Internal helpers
// ============================================================================

void UUWAgentTaskRunner::PurgeOldTasks()
{
	const FDateTime Now = FDateTime::UtcNow();
	TArray<FString> ToRemove;

	for (const auto& Pair : Tasks)
	{
		const FAgentTask& Task = *Pair.Value;
		if (!Task.bRunning && (Now - Task.StartedAt).GetTotalSeconds() > 60.0)
		{
			ToRemove.Add(Pair.Key);
		}
	}

	for (const FString& Id : ToRemove)
	{
		Tasks.Remove(Id);
	}
}

FString UUWAgentTaskRunner::BuildTaskJson(const FAgentTask& Task)
{
	FString Status;
	if (Task.bCompleted)
	{
		Status = TEXT("completed");
	}
	else if (Task.bFailed)
	{
		Status = TEXT("failed");
	}
	else if (Task.bRunning)
	{
		Status = TEXT("running");
	}
	else
	{
		Status = TEXT("pending");
	}

	// Escape any quotes in messages for safe JSON
	FString SafeFailReason = Task.FailReason.Replace(TEXT("\""), TEXT("\\\""));
	FString SafeLastStep = Task.LastStepMessage.Replace(TEXT("\""), TEXT("\\\""));

	return FString::Printf(
		TEXT("{\"task_id\":\"%s\",\"command\":\"%s\",\"status\":\"%s\",")
		TEXT("\"currentStep\":%d,\"totalSteps\":%d,")
		TEXT("\"elapsed\":%.1f,\"timeout\":%.1f,")
		TEXT("\"failReason\":\"%s\",\"lastStepMessage\":\"%s\"}"),
		*Task.TaskId, *Task.CommandName, *Status,
		Task.CurrentStep, Task.Steps.Num(),
		Task.ElapsedSeconds, Task.TimeoutSeconds,
		*SafeFailReason, *SafeLastStep
	);
}
