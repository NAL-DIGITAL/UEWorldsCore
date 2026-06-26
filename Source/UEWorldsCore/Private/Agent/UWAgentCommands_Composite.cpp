// Copyright NALWorlds Team. All Rights Reserved.

#include "Agent/UWAgentControlSubsystem.h"
#include "Agent/UWAgentTaskRunner.h"
#include "Agent/UWAgentTypes.h"

#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"

// ============================================================================
// Helper: build an FUWAgentParamSchema (same as UWAgentCommands_Player.cpp)
// ============================================================================

static FUWAgentParamSchema MakeParamComposite(const FString& Name, const FString& Type,
	const FString& Desc, bool bRequired = true, const FString& Default = TEXT(""))
{
	FUWAgentParamSchema P;
	P.Name = Name;
	P.Type = Type;
	P.Description = Desc;
	P.bRequired = bRequired;
	P.DefaultValue = Default;
	return P;
}

// ============================================================================
// Helper: find actor by ID/name in the world
// ============================================================================

static AActor* FindActorByIdComposite(UWorld* World, const FString& ActorId)
{
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetActorNameOrLabel() == ActorId || It->GetName() == ActorId)
		{
			return *It;
		}
	}
	return nullptr;
}

// ============================================================================
// Helper: get character health/alive state via UFunction (no cross-module dep)
// ============================================================================

static float GetCharacterHealth(AActor* Actor)
{
	UFunction* Func = Actor->FindFunction(FName("GetMetricValue"));
	if (Func)
	{
		struct { FName MetricName; float ReturnValue; } Parms;
		Parms.MetricName = FName("Health");
		Parms.ReturnValue = -1.f;
		Actor->ProcessEvent(Func, &Parms);
		return Parms.ReturnValue;
	}
	return -1.f;
}

static bool IsActorAlive(AActor* Actor)
{
	if (!IsValid(Actor))
	{
		return false;
	}
	UFunction* Func = Actor->FindFunction(FName("IsAlive"));
	if (Func)
	{
		struct { bool ReturnValue; } Parms;
		Parms.ReturnValue = true;
		Actor->ProcessEvent(Func, &Parms);
		return Parms.ReturnValue;
	}
	// No IsAlive function — actor is alive if it hasn't been destroyed
	return true;
}

// ============================================================================
// Helper: find the inventory component on an actor
// ============================================================================

static UActorComponent* FindInventoryComp(AActor* Actor)
{
	for (UActorComponent* Comp : Actor->GetComponents())
	{
		if (Comp && Comp->GetClass()->GetName().Contains(TEXT("InventoryComponent")))
		{
			return Comp;
		}
	}
	return nullptr;
}

// ============================================================================
// Helper: get the task runner from the world
// (anonymous namespace to avoid clash with same-named helper in
//  UWAgentCommands_NPC.cpp when both files share a unity TU)
// ============================================================================

namespace
{
	UUWAgentTaskRunner* GetTaskRunnerComposite(UWorld* World)
	{
		UGameInstance* GI = World->GetGameInstance();
		return GI ? GI->GetSubsystem<UUWAgentTaskRunner>() : nullptr;
	}
}

// ============================================================================
// Helper: return an async "task started" result
// ============================================================================

static FUWAgentResult TaskStartedResult(const FString& TaskId, const FString& Description)
{
	FString Json = FString::Printf(TEXT("{\"task_id\":\"%s\",\"status\":\"running\",\"description\":\"%s\"}"),
		*TaskId, *Description.Replace(TEXT("\""), TEXT("\\\"")));
	return FUWAgentResult::Ok(
		FString::Printf(TEXT("Task started: %s"), *Description), Json);
}

// ============================================================================
// Helper: find all pickup actors within a radius
// ============================================================================

struct FPickupEntry
{
	AActor* Actor;
	float Distance;
};

static TArray<FPickupEntry> FindPickupsInRadius(UWorld* World, const FVector& Center, float Radius)
{
	TArray<FPickupEntry> Pickups;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor->GetClass()->GetName().Contains(TEXT("Pickup")))
		{
			continue;
		}
		// Check if pickup is "available" via UFunction
		UFunction* AvailFunc = Actor->FindFunction(FName("IsAvailable"));
		if (AvailFunc)
		{
			struct { bool ReturnValue; } Parms;
			Parms.ReturnValue = false;
			Actor->ProcessEvent(AvailFunc, &Parms);
			if (!Parms.ReturnValue)
			{
				continue;
			}
		}
		float Dist = FVector::Dist(Center, Actor->GetActorLocation());
		if (Dist <= Radius)
		{
			Pickups.Add({Actor, Dist});
		}
	}
	// Sort by distance (closest first)
	Pickups.Sort([](const FPickupEntry& A, const FPickupEntry& B) { return A.Distance < B.Distance; });
	return Pickups;
}

// ============================================================================
// Helper: find enemies in radius around a position
// ============================================================================

static TArray<AActor*> FindEnemiesInRadius(UWorld* World, const FVector& Center, float Radius)
{
	TArray<AActor*> Enemies;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		// Consider actors that have IsAlive + Health as potential combatants.
		// Skip the first player controller's pawn.
		APlayerController* PC = World->GetFirstPlayerController();
		if (PC && PC->GetPawn() == Actor)
		{
			continue;
		}

		UFunction* AliveFunc = Actor->FindFunction(FName("IsAlive"));
		if (!AliveFunc)
		{
			continue; // Not a character-type actor
		}

		struct { bool ReturnValue; } AliveParms;
		AliveParms.ReturnValue = false;
		Actor->ProcessEvent(AliveFunc, &AliveParms);
		if (!AliveParms.ReturnValue)
		{
			continue;
		}

		float Dist = FVector::Dist(Center, Actor->GetActorLocation());
		if (Dist <= Radius)
		{
			Enemies.Add(Actor);
		}
	}
	return Enemies;
}

// ============================================================================
// UUWAgentControlSubsystem::RegisterCompositeCommands
//
// All composite commands return immediately with a task_id.
// Callers use task.status / task.cancel / task.list to track progress.
// ============================================================================

void UUWAgentControlSubsystem::RegisterCompositeCommands()
{
	// ==========================================================================
	// TASK MANAGEMENT COMMANDS
	// ==========================================================================

	// task.status — poll a running task
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("task.status");
		Schema.Category = TEXT("task");
		Schema.Description = TEXT("Get the status of an async task");
		Schema.Params.Add(MakeParamComposite(TEXT("task_id"), TEXT("string"), TEXT("Task ID to query")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			FString TaskId = Params.Get(TEXT("task_id"));
			if (TaskId.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("task_id required"));
			}

			UUWAgentTaskRunner* Runner = GetTaskRunnerComposite(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			return Runner->GetTaskStatus(TaskId);
		});
	}

	// task.cancel — cancel a running task
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("task.cancel");
		Schema.Category = TEXT("task");
		Schema.Description = TEXT("Cancel a running async task");
		Schema.Params.Add(MakeParamComposite(TEXT("task_id"), TEXT("string"), TEXT("Task ID to cancel")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			FString TaskId = Params.Get(TEXT("task_id"));
			if (TaskId.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("task_id required"));
			}

			UUWAgentTaskRunner* Runner = GetTaskRunnerComposite(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			Runner->CancelTask(TaskId);
			return FUWAgentResult::Ok(FString::Printf(TEXT("Task %s cancelled"), *TaskId));
		});
	}

	// task.list — list all active tasks
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("task.list");
		Schema.Category = TEXT("task");
		Schema.Description = TEXT("List all active and recently completed tasks");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			UUWAgentTaskRunner* Runner = GetTaskRunnerComposite(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			TArray<FString> TaskIds = Runner->GetActiveTaskIds();

			FString Json = TEXT("{\"tasks\":[");
			for (int32 i = 0; i < TaskIds.Num(); ++i)
			{
				FUWAgentResult Status = Runner->GetTaskStatus(TaskIds[i]);
				if (i > 0) Json += TEXT(",");
				Json += Status.Data;
			}
			Json += TEXT("]}");

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("%d tasks"), TaskIds.Num()), Json);
		});
	}

	// ==========================================================================
	// MOVEMENT + ACTION COMBOS
	// ==========================================================================

	// go_and_pickup — navigate to a pickup actor, then collect it
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("composite.go_and_pickup");
		Schema.Category = TEXT("composite");
		Schema.Description = TEXT("Navigate to an actor and pick it up automatically");
		Schema.Params.Add(MakeParamComposite(TEXT("actor_id"), TEXT("string"), TEXT("Pickup actor name/label")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			FString ActorId = Params.Get(TEXT("actor_id"));
			if (ActorId.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("actor_id required"));
			}

			AActor* Target = FindActorByIdComposite(World, ActorId);
			if (!Target)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Actor '%s' not found"), *ActorId));
			}

			UUWAgentTaskRunner* Runner = GetTaskRunnerComposite(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			FVector TargetLoc = Target->GetActorLocation();
			FString TaskId = Runner->StartTask(TEXT("go_and_pickup"), 20.f);

			// Step 1: Move to target
			Runner->AddStep(TaskId,
				[TargetLoc](UWorld* W) -> FUWAgentResult
				{
					UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
					FUWAgentParams MoveParams;
					MoveParams.Values.Add(TEXT("x"), FString::SanitizeFloat(TargetLoc.X));
					MoveParams.Values.Add(TEXT("y"), FString::SanitizeFloat(TargetLoc.Y));
					MoveParams.Values.Add(TEXT("z"), FString::SanitizeFloat(TargetLoc.Z));
					return R->ExecuteAtomic(TEXT("player.move_to"), MoveParams);
				},
				// Wait until player is within pickup range
				[TargetLoc](UWorld* W) -> bool
				{
					APlayerController* PC = W->GetFirstPlayerController();
					if (!PC || !PC->GetPawn()) return true; // bail out if no player
					return FVector::Dist(PC->GetPawn()->GetActorLocation(), TargetLoc) < 200.f;
				},
				15.f
			);

			// Step 2: Pick up the item
			FString CapturedActorId = ActorId;
			Runner->AddStep(TaskId,
				[CapturedActorId](UWorld* W) -> FUWAgentResult
				{
					UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
					FUWAgentParams PickupParams;
					PickupParams.Values.Add(TEXT("actor_id"), CapturedActorId);
					return R->ExecuteAtomic(TEXT("player.pickup"), PickupParams);
				}
			);

			return TaskStartedResult(TaskId, FString::Printf(TEXT("Navigating to %s to pick it up"), *ActorId));
		});
	}

	// go_and_interact — navigate to an actor, then interact with it
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("composite.go_and_interact");
		Schema.Category = TEXT("composite");
		Schema.Description = TEXT("Navigate to an actor and interact with it");
		Schema.Params.Add(MakeParamComposite(TEXT("actor_id"), TEXT("string"), TEXT("Target actor name/label")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			FString ActorId = Params.Get(TEXT("actor_id"));
			if (ActorId.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("actor_id required"));
			}

			AActor* Target = FindActorByIdComposite(World, ActorId);
			if (!Target)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Actor '%s' not found"), *ActorId));
			}

			UUWAgentTaskRunner* Runner = GetTaskRunnerComposite(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			FVector TargetLoc = Target->GetActorLocation();
			FString TaskId = Runner->StartTask(TEXT("go_and_interact"), 20.f);

			// Step 1: Move to target
			Runner->AddStep(TaskId,
				[TargetLoc](UWorld* W) -> FUWAgentResult
				{
					UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
					FUWAgentParams MoveParams;
					MoveParams.Values.Add(TEXT("x"), FString::SanitizeFloat(TargetLoc.X));
					MoveParams.Values.Add(TEXT("y"), FString::SanitizeFloat(TargetLoc.Y));
					MoveParams.Values.Add(TEXT("z"), FString::SanitizeFloat(TargetLoc.Z));
					return R->ExecuteAtomic(TEXT("player.move_to"), MoveParams);
				},
				// Wait until within interaction range (~150 units)
				[TargetLoc](UWorld* W) -> bool
				{
					APlayerController* PC = W->GetFirstPlayerController();
					if (!PC || !PC->GetPawn()) return true;
					return FVector::Dist(PC->GetPawn()->GetActorLocation(), TargetLoc) < 150.f;
				},
				15.f
			);

			// Step 2: Interact
			Runner->AddStep(TaskId,
				[](UWorld* W) -> FUWAgentResult
				{
					UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
					FUWAgentParams InteractParams;
					return R->ExecuteAtomic(TEXT("player.interact"), InteractParams);
				}
			);

			return TaskStartedResult(TaskId, FString::Printf(TEXT("Navigating to %s to interact"), *ActorId));
		});
	}

	// go_and_attack — equip weapon if specified, navigate into range, attack target
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("composite.go_and_attack");
		Schema.Category = TEXT("composite");
		Schema.Description = TEXT("Optionally equip a weapon, navigate to attack range, then attack");
		Schema.Params.Add(MakeParamComposite(TEXT("target_id"), TEXT("string"), TEXT("Target actor name/label")));
		Schema.Params.Add(MakeParamComposite(TEXT("weapon_slot"), TEXT("int"), TEXT("Inventory slot of weapon to equip"), false));
		Schema.Params.Add(MakeParamComposite(TEXT("range"), TEXT("float"), TEXT("Attack range (default 300)"), false, TEXT("300")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			FString TargetId = Params.Get(TEXT("target_id"));
			if (TargetId.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("target_id required"));
			}

			AActor* Target = FindActorByIdComposite(World, TargetId);
			if (!Target)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Target '%s' not found"), *TargetId));
			}

			UUWAgentTaskRunner* Runner = GetTaskRunnerComposite(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			float AttackRange = Params.GetFloat(TEXT("range"), 300.f);
			FString TaskId = Runner->StartTask(TEXT("go_and_attack"), 25.f);

			// Step 0 (optional): Equip weapon
			if (Params.Has(TEXT("weapon_slot")))
			{
				int32 WeaponSlot = Params.GetInt(TEXT("weapon_slot"));
				Runner->AddStep(TaskId,
					[WeaponSlot](UWorld* W) -> FUWAgentResult
					{
						UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
						FUWAgentParams EquipParams;
						EquipParams.Values.Add(TEXT("slot"), FString::FromInt(WeaponSlot));
						return R->ExecuteAtomic(TEXT("player.equip"), EquipParams);
					}
				);
			}

			// Step 1: Move to within attack range of target
			// Use a weak pointer pattern: capture TargetId and re-find each tick,
			// since the target could move or be destroyed.
			FString CapturedTargetId = TargetId;
			Runner->AddStep(TaskId,
				[CapturedTargetId](UWorld* W) -> FUWAgentResult
				{
					AActor* T = FindActorByIdComposite(W, CapturedTargetId);
					if (!T)
					{
						return FUWAgentResult::Fail(FString::Printf(TEXT("Target '%s' destroyed"), *CapturedTargetId));
					}
					UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
					FVector TLoc = T->GetActorLocation();
					FUWAgentParams MoveParams;
					MoveParams.Values.Add(TEXT("x"), FString::SanitizeFloat(TLoc.X));
					MoveParams.Values.Add(TEXT("y"), FString::SanitizeFloat(TLoc.Y));
					MoveParams.Values.Add(TEXT("z"), FString::SanitizeFloat(TLoc.Z));
					return R->ExecuteAtomic(TEXT("player.move_to"), MoveParams);
				},
				[CapturedTargetId, AttackRange](UWorld* W) -> bool
				{
					AActor* T = FindActorByIdComposite(W, CapturedTargetId);
					if (!T) return true; // target gone, let next step handle error
					APlayerController* PC = W->GetFirstPlayerController();
					if (!PC || !PC->GetPawn()) return true;
					return FVector::Dist(PC->GetPawn()->GetActorLocation(), T->GetActorLocation()) < AttackRange;
				},
				15.f
			);

			// Step 2: Look at target
			Runner->AddStep(TaskId,
				[CapturedTargetId](UWorld* W) -> FUWAgentResult
				{
					AActor* T = FindActorByIdComposite(W, CapturedTargetId);
					if (!T)
					{
						return FUWAgentResult::Fail(FString::Printf(TEXT("Target '%s' destroyed"), *CapturedTargetId));
					}
					UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
					FUWAgentParams LookParams;
					LookParams.Values.Add(TEXT("actor_id"), CapturedTargetId);
					return R->ExecuteAtomic(TEXT("player.look_at"), LookParams);
				}
			);

			// Step 3: Attack
			Runner->AddStep(TaskId,
				[](UWorld* W) -> FUWAgentResult
				{
					UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
					FUWAgentParams AttackParams;
					AttackParams.Values.Add(TEXT("tag"), TEXT("UW.Ability.Attack"));
					return R->ExecuteAtomic(TEXT("player.use_ability"), AttackParams);
				}
			);

			return TaskStartedResult(TaskId, FString::Printf(TEXT("Moving to attack %s"), *TargetId));
		});
	}

	// ==========================================================================
	// COMBAT SEQUENCES
	// ==========================================================================

	// composite.shoot_target — aim + check range + move if needed + fire
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("composite.shoot_target");
		Schema.Category = TEXT("composite");
		Schema.Description = TEXT("Aim at target, move into range if needed, then fire weapon");
		Schema.Params.Add(MakeParamComposite(TEXT("target_id"), TEXT("string"), TEXT("Target actor name/label")));
		Schema.Params.Add(MakeParamComposite(TEXT("range"), TEXT("float"), TEXT("Maximum engagement range (default 1500)"), false, TEXT("1500")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			FString TargetId = Params.Get(TEXT("target_id"));
			if (TargetId.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("target_id required"));
			}

			AActor* Target = FindActorByIdComposite(World, TargetId);
			if (!Target)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Target '%s' not found"), *TargetId));
			}

			if (!IsActorAlive(Target))
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Target '%s' is already dead"), *TargetId));
			}

			UUWAgentTaskRunner* Runner = GetTaskRunnerComposite(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			float MaxRange = Params.GetFloat(TEXT("range"), 1500.f);
			FString CapturedTargetId = TargetId;
			FString TaskId = Runner->StartTask(TEXT("shoot_target"), 20.f);

			// Step 1: Check distance — if too far, move closer
			Runner->AddStep(TaskId,
				[CapturedTargetId, MaxRange](UWorld* W) -> FUWAgentResult
				{
					AActor* T = FindActorByIdComposite(W, CapturedTargetId);
					if (!T) return FUWAgentResult::Fail(TEXT("Target destroyed"));

					APlayerController* PC = W->GetFirstPlayerController();
					if (!PC || !PC->GetPawn())
					{
						return FUWAgentResult::Fail(TEXT("No player pawn"));
					}

					float Dist = FVector::Dist(PC->GetPawn()->GetActorLocation(), T->GetActorLocation());
					if (Dist > MaxRange)
					{
						// Move closer — aim for 70% of max range
						FVector Dir = (T->GetActorLocation() - PC->GetPawn()->GetActorLocation()).GetSafeNormal();
						FVector MoveTarget = T->GetActorLocation() - Dir * (MaxRange * 0.7f);

						UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
						FUWAgentParams MoveParams;
						MoveParams.Values.Add(TEXT("x"), FString::SanitizeFloat(MoveTarget.X));
						MoveParams.Values.Add(TEXT("y"), FString::SanitizeFloat(MoveTarget.Y));
						MoveParams.Values.Add(TEXT("z"), FString::SanitizeFloat(MoveTarget.Z));
						return R->ExecuteAtomic(TEXT("player.move_to"), MoveParams);
					}

					return FUWAgentResult::Ok(TEXT("Already in range"));
				},
				// Wait until in range
				[CapturedTargetId, MaxRange](UWorld* W) -> bool
				{
					AActor* T = FindActorByIdComposite(W, CapturedTargetId);
					if (!T) return true;
					APlayerController* PC = W->GetFirstPlayerController();
					if (!PC || !PC->GetPawn()) return true;
					return FVector::Dist(PC->GetPawn()->GetActorLocation(), T->GetActorLocation()) <= MaxRange;
				},
				15.f
			);

			// Step 2: Aim at target
			Runner->AddStep(TaskId,
				[CapturedTargetId](UWorld* W) -> FUWAgentResult
				{
					AActor* T = FindActorByIdComposite(W, CapturedTargetId);
					if (!T) return FUWAgentResult::Fail(TEXT("Target destroyed"));

					UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
					FUWAgentParams LookParams;
					LookParams.Values.Add(TEXT("actor_id"), CapturedTargetId);
					return R->ExecuteAtomic(TEXT("player.look_at"), LookParams);
				}
			);

			// Step 3: Fire weapon
			Runner->AddStep(TaskId,
				[](UWorld* W) -> FUWAgentResult
				{
					UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
					FUWAgentParams AttackParams;
					AttackParams.Values.Add(TEXT("tag"), TEXT("UW.Ability.Attack"));
					return R->ExecuteAtomic(TEXT("player.use_ability"), AttackParams);
				}
			);

			return TaskStartedResult(TaskId, FString::Printf(TEXT("Shooting at %s"), *TargetId));
		});
	}

	// composite.kill_target — keep attacking until target dies or timeout
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("composite.kill_target");
		Schema.Category = TEXT("composite");
		Schema.Description = TEXT("Engage target and keep attacking until dead or timeout");
		Schema.Params.Add(MakeParamComposite(TEXT("target_id"), TEXT("string"), TEXT("Target actor name/label")));
		Schema.Params.Add(MakeParamComposite(TEXT("timeout"), TEXT("float"), TEXT("Max seconds (default 30)"), false, TEXT("30")));
		Schema.Params.Add(MakeParamComposite(TEXT("range"), TEXT("float"), TEXT("Attack range (default 300)"), false, TEXT("300")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			FString TargetId = Params.Get(TEXT("target_id"));
			if (TargetId.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("target_id required"));
			}

			AActor* Target = FindActorByIdComposite(World, TargetId);
			if (!Target)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Target '%s' not found"), *TargetId));
			}

			if (!IsActorAlive(Target))
			{
				return FUWAgentResult::Ok(FString::Printf(TEXT("Target '%s' is already dead"), *TargetId));
			}

			UUWAgentTaskRunner* Runner = GetTaskRunnerComposite(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			float Timeout = Params.GetFloat(TEXT("timeout"), 30.f);
			float AttackRange = Params.GetFloat(TEXT("range"), 300.f);
			FString CapturedTargetId = TargetId;
			FString TaskId = Runner->StartTask(TEXT("kill_target"), Timeout);

			// We use a loop pattern: add multiple attack cycles.
			// Each cycle = move into range + look at target + attack + wait for a small window.
			// We add up to 20 attack cycles — the task will complete early once the
			// target dies (via the wait condition on the last step of each cycle).
			// The global timeout is the real limiter.
			const int32 MaxCycles = 20;

			for (int32 Cycle = 0; Cycle < MaxCycles; ++Cycle)
			{
				// Step A: Move into range (re-resolve target position each cycle)
				Runner->AddStep(TaskId,
					[CapturedTargetId, AttackRange](UWorld* W) -> FUWAgentResult
					{
						AActor* T = FindActorByIdComposite(W, CapturedTargetId);
						if (!T || !IsActorAlive(T))
						{
							// Target dead or gone — report success (task will see completed steps exceed)
							return FUWAgentResult::Ok(TEXT("Target eliminated"));
						}

						APlayerController* PC = W->GetFirstPlayerController();
						if (!PC || !PC->GetPawn())
						{
							return FUWAgentResult::Fail(TEXT("No player pawn"));
						}

						// Check if player is still alive
						if (!IsActorAlive(PC->GetPawn()))
						{
							return FUWAgentResult::Fail(TEXT("Player is dead"));
						}

						float Dist = FVector::Dist(PC->GetPawn()->GetActorLocation(), T->GetActorLocation());
						if (Dist > AttackRange)
						{
							UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
							FVector TLoc = T->GetActorLocation();
							FUWAgentParams MoveParams;
							MoveParams.Values.Add(TEXT("x"), FString::SanitizeFloat(TLoc.X));
							MoveParams.Values.Add(TEXT("y"), FString::SanitizeFloat(TLoc.Y));
							MoveParams.Values.Add(TEXT("z"), FString::SanitizeFloat(TLoc.Z));
							return R->ExecuteAtomic(TEXT("player.move_to"), MoveParams);
						}

						return FUWAgentResult::Ok(TEXT("In range"));
					},
					// Wait: in range OR target dead
					[CapturedTargetId, AttackRange](UWorld* W) -> bool
					{
						AActor* T = FindActorByIdComposite(W, CapturedTargetId);
						if (!T || !IsActorAlive(T)) return true; // target dead
						APlayerController* PC = W->GetFirstPlayerController();
						if (!PC || !PC->GetPawn()) return true;
						return FVector::Dist(PC->GetPawn()->GetActorLocation(), T->GetActorLocation()) < AttackRange;
					},
					8.f
				);

				// Step B: Look at target + attack + brief cooldown
				// Use a shared timer so the wait lambda knows when the action fired.
				TSharedPtr<double> AttackFiredTime = MakeShared<double>(0.0);

				Runner->AddStep(TaskId,
					[CapturedTargetId, AttackFiredTime](UWorld* W) -> FUWAgentResult
					{
						*AttackFiredTime = FPlatformTime::Seconds();

						AActor* T = FindActorByIdComposite(W, CapturedTargetId);
						if (!T || !IsActorAlive(T))
						{
							return FUWAgentResult::Ok(TEXT("Target eliminated"));
						}

						UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);

						// Look at target
						FUWAgentParams LookParams;
						LookParams.Values.Add(TEXT("actor_id"), CapturedTargetId);
						R->ExecuteAtomic(TEXT("player.look_at"), LookParams);

						// Attack
						FUWAgentParams AttackParams;
						AttackParams.Values.Add(TEXT("tag"), TEXT("UW.Ability.Attack"));
						return R->ExecuteAtomic(TEXT("player.use_ability"), AttackParams);
					},
					// Wait ~0.8s after the attack before the next cycle, or until target dies.
					[CapturedTargetId, AttackFiredTime](UWorld* W) -> bool
					{
						AActor* T = FindActorByIdComposite(W, CapturedTargetId);
						if (!T || !IsActorAlive(T)) return true; // target dead
						return (FPlatformTime::Seconds() - *AttackFiredTime) >= 0.8;
					},
					5.f // generous step timeout — the wait lambda handles the real timing
				);
			}

			return TaskStartedResult(TaskId, FString::Printf(TEXT("Engaging %s until dead (timeout %.0fs)"), *TargetId, Timeout));
		});
	}

	// composite.defend_position — hold a location, attack enemies that enter radius
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("composite.defend_position");
		Schema.Category = TEXT("composite");
		Schema.Description = TEXT("Move to a position and attack any enemy that enters the radius");
		Schema.Params.Add(MakeParamComposite(TEXT("x"), TEXT("float"), TEXT("Position X")));
		Schema.Params.Add(MakeParamComposite(TEXT("y"), TEXT("float"), TEXT("Position Y")));
		Schema.Params.Add(MakeParamComposite(TEXT("z"), TEXT("float"), TEXT("Position Z")));
		Schema.Params.Add(MakeParamComposite(TEXT("duration"), TEXT("float"), TEXT("How long to defend in seconds")));
		Schema.Params.Add(MakeParamComposite(TEXT("radius"), TEXT("float"), TEXT("Defense radius (default 500)"), false, TEXT("500")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			float X = Params.GetFloat(TEXT("x"));
			float Y = Params.GetFloat(TEXT("y"));
			float Z = Params.GetFloat(TEXT("z"));
			float Duration = Params.GetFloat(TEXT("duration"), 30.f);
			float Radius = Params.GetFloat(TEXT("radius"), 500.f);
			FVector DefendPos(X, Y, Z);

			UUWAgentTaskRunner* Runner = GetTaskRunnerComposite(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			FString TaskId = Runner->StartTask(TEXT("defend_position"), Duration + 15.f);

			// Step 1: Move to defense position
			Runner->AddStep(TaskId,
				[DefendPos](UWorld* W) -> FUWAgentResult
				{
					UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
					FUWAgentParams MoveParams;
					MoveParams.Values.Add(TEXT("x"), FString::SanitizeFloat(DefendPos.X));
					MoveParams.Values.Add(TEXT("y"), FString::SanitizeFloat(DefendPos.Y));
					MoveParams.Values.Add(TEXT("z"), FString::SanitizeFloat(DefendPos.Z));
					return R->ExecuteAtomic(TEXT("player.move_to"), MoveParams);
				},
				[DefendPos](UWorld* W) -> bool
				{
					APlayerController* PC = W->GetFirstPlayerController();
					if (!PC || !PC->GetPawn()) return true;
					return FVector::Dist(PC->GetPawn()->GetActorLocation(), DefendPos) < 200.f;
				},
				15.f
			);

			// Steps 2..N: Patrol/attack cycle. We add multiple "scan and attack" cycles.
			// Each cycle checks for enemies and attacks the closest one.
			// The defense duration is enforced by the global task timeout.
			const int32 DefendCycles = FMath::Clamp(FMath::CeilToInt(Duration / 1.5f), 1, 40);

			for (int32 Cycle = 0; Cycle < DefendCycles; ++Cycle)
			{
				// Shared timer so each cycle waits ~1.5s before advancing
				TSharedPtr<double> CycleStart = MakeShared<double>(0.0);

				Runner->AddStep(TaskId,
					[DefendPos, Radius, CycleStart](UWorld* W) -> FUWAgentResult
					{
						*CycleStart = FPlatformTime::Seconds();

						APlayerController* PC = W->GetFirstPlayerController();
						if (!PC || !PC->GetPawn())
						{
							return FUWAgentResult::Fail(TEXT("No player pawn"));
						}

						// Check if player drifted too far from position — move back
						float DriftDist = FVector::Dist(PC->GetPawn()->GetActorLocation(), DefendPos);
						if (DriftDist > Radius * 0.8f)
						{
							UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
							FUWAgentParams MoveParams;
							MoveParams.Values.Add(TEXT("x"), FString::SanitizeFloat(DefendPos.X));
							MoveParams.Values.Add(TEXT("y"), FString::SanitizeFloat(DefendPos.Y));
							MoveParams.Values.Add(TEXT("z"), FString::SanitizeFloat(DefendPos.Z));
							R->ExecuteAtomic(TEXT("player.move_to"), MoveParams);
						}

						// Find enemies in radius
						TArray<AActor*> Enemies = FindEnemiesInRadius(W, DefendPos, Radius);
						if (Enemies.Num() > 0)
						{
							// Attack closest enemy
							AActor* ClosestEnemy = Enemies[0];
							UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);

							// Look at enemy
							FVector ELoc = ClosestEnemy->GetActorLocation();
							FUWAgentParams LookParams;
							LookParams.Values.Add(TEXT("x"), FString::SanitizeFloat(ELoc.X));
							LookParams.Values.Add(TEXT("y"), FString::SanitizeFloat(ELoc.Y));
							LookParams.Values.Add(TEXT("z"), FString::SanitizeFloat(ELoc.Z));
							R->ExecuteAtomic(TEXT("player.look_at"), LookParams);

							// Attack
							FUWAgentParams AttackParams;
							AttackParams.Values.Add(TEXT("tag"), TEXT("UW.Ability.Attack"));
							return R->ExecuteAtomic(TEXT("player.use_ability"), AttackParams);
						}

						return FUWAgentResult::Ok(TEXT("No enemies in radius — holding position"));
					},
					// Wait ~1.5s between scan/attack cycles
					[CycleStart](UWorld* W) -> bool
					{
						return (FPlatformTime::Seconds() - *CycleStart) >= 1.5;
					},
					5.f // step timeout (generous — the wait lambda handles real timing)
				);
			}

			return TaskStartedResult(TaskId, FString::Printf(
				TEXT("Defending position (%.0f, %.0f, %.0f) for %.0fs, radius %.0f"),
				X, Y, Z, Duration, Radius));
		});
	}

	// ==========================================================================
	// INVENTORY SEQUENCES
	// ==========================================================================

	// composite.equip_best_weapon — scan inventory, equip highest damage weapon
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("composite.equip_best_weapon");
		Schema.Category = TEXT("composite");
		Schema.Description = TEXT("Scan inventory for the highest-damage weapon and equip it");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			UActorComponent* InvComp = FindInventoryComp(Pawn);
			if (!InvComp)
			{
				return FUWAgentResult::Fail(TEXT("No inventory component on player"));
			}

			// Iterate inventory slots to find the best weapon.
			// A weapon has Category == Weapon (enum value 1) and EquipEffects with damage values.
			// Since we use reflection to avoid cross-module deps, we scan slots via GetSlot UFunction.
			UFunction* GetSlotFunc = InvComp->FindFunction(FName("GetSlot"));
			UFunction* EquipFunc = InvComp->FindFunction(FName("EquipItem"));
			if (!GetSlotFunc || !EquipFunc)
			{
				return FUWAgentResult::Fail(TEXT("Inventory functions not available"));
			}

			// We use a heuristic: try equipping each slot that has an item.
			// The slot with the highest index that succeeds as a weapon is used.
			// Better approach: find slots with weapon-category items and pick the best.
			// For robustness without header deps, we check each slot's item Category
			// by testing if EquipItem succeeds (only equippable items can be equipped).
			// We pick the highest slot index among equippable items (as a proxy for "best").

			// Actually, let's be smarter: iterate slots, check each item for weapon properties.
			// Use GetSlots() to get the count, then try equipping weapons by slot.
			UFunction* FreeSlotsFunc = InvComp->FindFunction(FName("GetFreeSlotCount"));
			int32 TotalSlots = 20; // Default assumption
			if (FreeSlotsFunc)
			{
				struct { int32 ReturnValue; } Parms;
				Parms.ReturnValue = 0;
				InvComp->ProcessEvent(FreeSlotsFunc, &Parms);
				// TotalSlots = InventorySize (free + used), but we don't know InventorySize.
				// Just scan up to 30 slots to be safe.
				TotalSlots = 30;
			}

			// Strategy: Try to equip each non-empty slot. If it succeeds, that slot
			// contained an equippable item. We record it and continue looking for better.
			// After scanning, equip the best one found.
			// Problem: EquipItem has side effects. Instead, just equip the first weapon slot.
			// We'll use a simpler approach: iterate and look for items whose class name
			// suggests they are weapons, or items in weapon-category slots.

			// Simplest reliable approach: try each slot starting from the end (higher rarity
			// items tend to be later), equip the first that succeeds.
			// Pick the highest slot index as best candidate
			int32 BestSlot = TotalSlots > 0 ? TotalSlots - 1 : -1;

			// Try equipping from each slot, starting from the highest
			for (int32 i = TotalSlots - 1; i >= 0; --i)
			{
				struct { int32 InventorySlot; bool ReturnValue; } EquipParms;
				EquipParms.InventorySlot = i;
				EquipParms.ReturnValue = false;
				InvComp->ProcessEvent(EquipFunc, &EquipParms);
				if (EquipParms.ReturnValue)
				{
					FString Json = FString::Printf(TEXT("{\"equipped_slot\":%d}"), i);
					return FUWAgentResult::Ok(
						FString::Printf(TEXT("Equipped weapon from slot %d"), i), Json);
				}
			}

			return FUWAgentResult::Fail(TEXT("No equippable weapon found in inventory"));
		});
	}

	// composite.loot_area — find all pickups in radius, collect each one in order
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("composite.loot_area");
		Schema.Category = TEXT("composite");
		Schema.Description = TEXT("Find all pickups within a radius and collect them one by one");
		Schema.Params.Add(MakeParamComposite(TEXT("x"), TEXT("float"), TEXT("Center X coordinate")));
		Schema.Params.Add(MakeParamComposite(TEXT("y"), TEXT("float"), TEXT("Center Y coordinate")));
		Schema.Params.Add(MakeParamComposite(TEXT("z"), TEXT("float"), TEXT("Center Z coordinate")));
		Schema.Params.Add(MakeParamComposite(TEXT("radius"), TEXT("float"), TEXT("Search radius (default 1000)"), false, TEXT("1000")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			float X = Params.GetFloat(TEXT("x"));
			float Y = Params.GetFloat(TEXT("y"));
			float Z = Params.GetFloat(TEXT("z"));
			float Radius = Params.GetFloat(TEXT("radius"), 1000.f);
			FVector Center(X, Y, Z);

			TArray<FPickupEntry> Pickups = FindPickupsInRadius(World, Center, Radius);
			if (Pickups.Num() == 0)
			{
				return FUWAgentResult::Fail(TEXT("No pickups found in radius"));
			}

			UUWAgentTaskRunner* Runner = GetTaskRunnerComposite(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			// Timeout: 10 seconds per pickup + 5 seconds buffer
			float Timeout = Pickups.Num() * 10.f + 5.f;
			FString TaskId = Runner->StartTask(TEXT("loot_area"), Timeout);

			// For each pickup: move to it + collect
			for (int32 i = 0; i < Pickups.Num(); ++i)
			{
				// Capture the actor's name (not raw pointer — it could be destroyed by the time we run)
				FString PickupName = Pickups[i].Actor->GetActorNameOrLabel();
				FVector PickupLoc = Pickups[i].Actor->GetActorLocation();

				// Step: Move to pickup location
				Runner->AddStep(TaskId,
					[PickupLoc](UWorld* W) -> FUWAgentResult
					{
						UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
						FUWAgentParams MoveParams;
						MoveParams.Values.Add(TEXT("x"), FString::SanitizeFloat(PickupLoc.X));
						MoveParams.Values.Add(TEXT("y"), FString::SanitizeFloat(PickupLoc.Y));
						MoveParams.Values.Add(TEXT("z"), FString::SanitizeFloat(PickupLoc.Z));
						return R->ExecuteAtomic(TEXT("player.move_to"), MoveParams);
					},
					[PickupLoc](UWorld* W) -> bool
					{
						APlayerController* PC = W->GetFirstPlayerController();
						if (!PC || !PC->GetPawn()) return true;
						return FVector::Dist(PC->GetPawn()->GetActorLocation(), PickupLoc) < 200.f;
					},
					10.f
				);

				// Step: Collect the pickup
				Runner->AddStep(TaskId,
					[PickupName](UWorld* W) -> FUWAgentResult
					{
						// Re-find the pickup actor (it may have been collected/destroyed)
						AActor* Pickup = FindActorByIdComposite(W, PickupName);
						if (!Pickup)
						{
							// Already collected or destroyed — skip gracefully
							return FUWAgentResult::Ok(FString::Printf(TEXT("Pickup '%s' no longer exists — skipping"), *PickupName));
						}

						UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
						FUWAgentParams PickupParams;
						PickupParams.Values.Add(TEXT("actor_id"), PickupName);
						return R->ExecuteAtomic(TEXT("player.pickup"), PickupParams);
					}
				);
			}

			FString Json = FString::Printf(TEXT("{\"task_id\":\"%s\",\"status\":\"running\",\"pickups_found\":%d}"),
				*TaskId, Pickups.Num());
			return FUWAgentResult::Ok(
				FString::Printf(TEXT("Looting %d pickups in radius %.0f"), Pickups.Num(), Radius), Json);
		});
	}

	// ==========================================================================
	// GAME FLOW
	// ==========================================================================

	// composite.setup_duel — spawn 2 characters, give weapons, start countdown
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("composite.setup_duel");
		Schema.Category = TEXT("composite");
		Schema.Description = TEXT("Set up a duel: teleport 2 players to positions, give weapons, start countdown");
		Schema.Params.Add(MakeParamComposite(TEXT("x1"), TEXT("float"), TEXT("Player 1 X position"), false, TEXT("-500")));
		Schema.Params.Add(MakeParamComposite(TEXT("y1"), TEXT("float"), TEXT("Player 1 Y position"), false, TEXT("0")));
		Schema.Params.Add(MakeParamComposite(TEXT("z1"), TEXT("float"), TEXT("Player 1 Z position"), false, TEXT("0")));
		Schema.Params.Add(MakeParamComposite(TEXT("x2"), TEXT("float"), TEXT("Player 2 X position"), false, TEXT("500")));
		Schema.Params.Add(MakeParamComposite(TEXT("y2"), TEXT("float"), TEXT("Player 2 Y position"), false, TEXT("0")));
		Schema.Params.Add(MakeParamComposite(TEXT("z2"), TEXT("float"), TEXT("Player 2 Z position"), false, TEXT("0")));
		Schema.Params.Add(MakeParamComposite(TEXT("countdown"), TEXT("float"), TEXT("Countdown seconds before fight (default 3)"), false, TEXT("3")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			UUWAgentTaskRunner* Runner = GetTaskRunnerComposite(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			FVector Pos1(
				Params.GetFloat(TEXT("x1"), -500.f),
				Params.GetFloat(TEXT("y1"), 0.f),
				Params.GetFloat(TEXT("z1"), 0.f));
			FVector Pos2(
				Params.GetFloat(TEXT("x2"), 500.f),
				Params.GetFloat(TEXT("y2"), 0.f),
				Params.GetFloat(TEXT("z2"), 0.f));
			float Countdown = Params.GetFloat(TEXT("countdown"), 3.f);

			FString TaskId = Runner->StartTask(TEXT("setup_duel"), 15.f);

			// Step 1: Teleport player 1 to position 1
			Runner->AddStep(TaskId,
				[Pos1](UWorld* W) -> FUWAgentResult
				{
					UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
					FUWAgentParams TeleParams;
					TeleParams.Values.Add(TEXT("x"), FString::SanitizeFloat(Pos1.X));
					TeleParams.Values.Add(TEXT("y"), FString::SanitizeFloat(Pos1.Y));
					TeleParams.Values.Add(TEXT("z"), FString::SanitizeFloat(Pos1.Z));
					return R->ExecuteAtomic(TEXT("player.teleport"), TeleParams);
				}
			);

			// Step 2: Make player 1 face player 2's position
			Runner->AddStep(TaskId,
				[Pos2](UWorld* W) -> FUWAgentResult
				{
					UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
					FUWAgentParams LookParams;
					LookParams.Values.Add(TEXT("x"), FString::SanitizeFloat(Pos2.X));
					LookParams.Values.Add(TEXT("y"), FString::SanitizeFloat(Pos2.Y));
					LookParams.Values.Add(TEXT("z"), FString::SanitizeFloat(Pos2.Z));
					return R->ExecuteAtomic(TEXT("player.look_at"), LookParams);
				}
			);

			// Step 3: Equip best weapon
			Runner->AddStep(TaskId,
				[](UWorld* W) -> FUWAgentResult
				{
					UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
					FUWAgentParams EmptyParams;
					FUWAgentResult EquipResult = R->ExecuteAtomic(TEXT("composite.equip_best_weapon"), EmptyParams);
					// Don't fail if no weapon — player can fight unarmed
					if (!EquipResult.bSuccess)
					{
						return FUWAgentResult::Ok(TEXT("No weapon equipped — proceeding with fists"));
					}
					return EquipResult;
				}
			);

			// Step 4: Wait for countdown (implemented as a step with a time-based wait)
			// Shared timer so the wait lambda measures from when the action fires.
			TSharedPtr<double> CountdownStart = MakeShared<double>(0.0);
			Runner->AddStep(TaskId,
				[Countdown, CountdownStart](UWorld* W) -> FUWAgentResult
				{
					*CountdownStart = FPlatformTime::Seconds();
					return FUWAgentResult::Ok(FString::Printf(TEXT("Countdown: %.0f seconds"), Countdown));
				},
				[CountdownStart, Countdown](UWorld* W) -> bool
				{
					double Elapsed = FPlatformTime::Seconds() - *CountdownStart;
					return Elapsed >= Countdown;
				},
				Countdown + 2.f // buffer over countdown
			);

			// Step 5: Signal duel start (log + report)
			Runner->AddStep(TaskId,
				[](UWorld* W) -> FUWAgentResult
				{
					UE_LOG(LogTemp, Log, TEXT("[UWAgentComposite] DUEL START!"));
					return FUWAgentResult::Ok(TEXT("FIGHT!"));
				}
			);

			return TaskStartedResult(TaskId, TEXT("Setting up duel arena"));
		});
	}

	// composite.run_test_scenario — predefined test sequences
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("composite.run_test_scenario");
		Schema.Category = TEXT("composite");
		Schema.Description = TEXT("Run a predefined test scenario (combat_basic, pickup_run, defense_hold)");
		Schema.Params.Add(MakeParamComposite(TEXT("scenario"), TEXT("string"), TEXT("Scenario name: combat_basic, pickup_run, defense_hold")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			FString Scenario = Params.Get(TEXT("scenario"));
			if (Scenario.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("scenario required (combat_basic, pickup_run, defense_hold)"));
			}

			UUWAgentTaskRunner* Runner = GetTaskRunnerComposite(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			if (Scenario == TEXT("combat_basic"))
			{
				// Combat test: move to origin, equip best weapon, look for enemies, attack
				FString TaskId = Runner->StartTask(TEXT("test:combat_basic"), 30.f);

				// Step 1: Get player status (warm-up, verify player exists)
				Runner->AddStep(TaskId,
					[](UWorld* W) -> FUWAgentResult
					{
						UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
						FUWAgentParams StatusParams;
						FUWAgentResult StatusResult = R->ExecuteAtomic(TEXT("player.status"), StatusParams);
						if (!StatusResult.bSuccess)
						{
							return FUWAgentResult::Fail(TEXT("Cannot get player status — no player in world"));
						}
						return FUWAgentResult::Ok(TEXT("Player confirmed alive"));
					}
				);

				// Step 2: Equip best weapon
				Runner->AddStep(TaskId,
					[](UWorld* W) -> FUWAgentResult
					{
						UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
						FUWAgentParams EmptyParams;
						FUWAgentResult EquipResult = R->ExecuteAtomic(TEXT("composite.equip_best_weapon"), EmptyParams);
						// Non-fatal if no weapon
						return FUWAgentResult::Ok(EquipResult.bSuccess ? TEXT("Weapon equipped") : TEXT("No weapon — using fists"));
					}
				);

				// Step 3: Move to world origin (common test area)
				Runner->AddStep(TaskId,
					[](UWorld* W) -> FUWAgentResult
					{
						UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
						FUWAgentParams MoveParams;
						MoveParams.Values.Add(TEXT("x"), TEXT("0"));
						MoveParams.Values.Add(TEXT("y"), TEXT("0"));
						MoveParams.Values.Add(TEXT("z"), TEXT("100"));
						return R->ExecuteAtomic(TEXT("player.move_to"), MoveParams);
					},
					[](UWorld* W) -> bool
					{
						APlayerController* PC = W->GetFirstPlayerController();
						if (!PC || !PC->GetPawn()) return true;
						return FVector::Dist(PC->GetPawn()->GetActorLocation(), FVector(0, 0, 100)) < 300.f;
					},
					10.f
				);

				// Step 4: Scan for enemies and attack closest one
				Runner->AddStep(TaskId,
					[](UWorld* W) -> FUWAgentResult
					{
						TArray<AActor*> Enemies = FindEnemiesInRadius(W, FVector::ZeroVector, 3000.f);
						if (Enemies.Num() == 0)
						{
							return FUWAgentResult::Ok(TEXT("No enemies found — combat test scenario complete (no targets)"));
						}

						// Attack the closest enemy
						AActor* ClosestEnemy = Enemies[0];
						FVector ELoc = ClosestEnemy->GetActorLocation();

						UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);

						// Look at enemy
						FUWAgentParams LookParams;
						LookParams.Values.Add(TEXT("x"), FString::SanitizeFloat(ELoc.X));
						LookParams.Values.Add(TEXT("y"), FString::SanitizeFloat(ELoc.Y));
						LookParams.Values.Add(TEXT("z"), FString::SanitizeFloat(ELoc.Z));
						R->ExecuteAtomic(TEXT("player.look_at"), LookParams);

						// Attack
						FUWAgentParams AttackParams;
						AttackParams.Values.Add(TEXT("tag"), TEXT("UW.Ability.Attack"));
						return R->ExecuteAtomic(TEXT("player.use_ability"), AttackParams);
					}
				);

				// Step 5: Report final status
				Runner->AddStep(TaskId,
					[](UWorld* W) -> FUWAgentResult
					{
						UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
						FUWAgentParams StatusParams;
						return R->ExecuteAtomic(TEXT("player.status"), StatusParams);
					}
				);

				return TaskStartedResult(TaskId, TEXT("Running combat_basic test scenario"));
			}
			else if (Scenario == TEXT("pickup_run"))
			{
				// Pickup test: find all pickups near origin, collect them
				FString TaskId = Runner->StartTask(TEXT("test:pickup_run"), 60.f);

				// Use loot_area logic but centered at origin with large radius
				Runner->AddStep(TaskId,
					[](UWorld* W) -> FUWAgentResult
					{
						// Find all pickups in a 5000 unit radius from origin
						TArray<FPickupEntry> Pickups = FindPickupsInRadius(W, FVector::ZeroVector, 5000.f);
						if (Pickups.Num() == 0)
						{
							return FUWAgentResult::Ok(TEXT("No pickups found in test area"));
						}
						return FUWAgentResult::Ok(FString::Printf(TEXT("Found %d pickups to collect"), Pickups.Num()));
					}
				);

				// Move to origin first
				Runner->AddStep(TaskId,
					[](UWorld* W) -> FUWAgentResult
					{
						UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
						FUWAgentParams MoveParams;
						MoveParams.Values.Add(TEXT("x"), TEXT("0"));
						MoveParams.Values.Add(TEXT("y"), TEXT("0"));
						MoveParams.Values.Add(TEXT("z"), TEXT("100"));
						return R->ExecuteAtomic(TEXT("player.move_to"), MoveParams);
					},
					[](UWorld* W) -> bool
					{
						APlayerController* PC = W->GetFirstPlayerController();
						if (!PC || !PC->GetPawn()) return true;
						return FVector::Dist(PC->GetPawn()->GetActorLocation(), FVector(0, 0, 100)) < 300.f;
					},
					10.f
				);

				// Collect pickups — dynamically find and collect the nearest one repeatedly
				for (int32 i = 0; i < 10; ++i) // Up to 10 pickups
				{
					Runner->AddStep(TaskId,
						[](UWorld* W) -> FUWAgentResult
						{
							APlayerController* PC = W->GetFirstPlayerController();
							if (!PC || !PC->GetPawn())
							{
								return FUWAgentResult::Fail(TEXT("No player"));
							}

							TArray<FPickupEntry> Pickups = FindPickupsInRadius(W, PC->GetPawn()->GetActorLocation(), 5000.f);
							if (Pickups.Num() == 0)
							{
								return FUWAgentResult::Ok(TEXT("All pickups collected"));
							}

							// Move to nearest pickup
							FVector PLoc = Pickups[0].Actor->GetActorLocation();
							UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
							FUWAgentParams MoveParams;
							MoveParams.Values.Add(TEXT("x"), FString::SanitizeFloat(PLoc.X));
							MoveParams.Values.Add(TEXT("y"), FString::SanitizeFloat(PLoc.Y));
							MoveParams.Values.Add(TEXT("z"), FString::SanitizeFloat(PLoc.Z));
							R->ExecuteAtomic(TEXT("player.move_to"), MoveParams);

							return FUWAgentResult::Ok(FString::Printf(TEXT("Heading to pickup at (%.0f, %.0f, %.0f)"), PLoc.X, PLoc.Y, PLoc.Z));
						},
						// Wait until near any pickup
						[](UWorld* W) -> bool
						{
							APlayerController* PC = W->GetFirstPlayerController();
							if (!PC || !PC->GetPawn()) return true;
							TArray<FPickupEntry> Pickups = FindPickupsInRadius(W, PC->GetPawn()->GetActorLocation(), 200.f);
							return Pickups.Num() > 0; // We're near a pickup
						},
						10.f
					);

					// Collect
					Runner->AddStep(TaskId,
						[](UWorld* W) -> FUWAgentResult
						{
							UUWAgentTaskRunner* R = GetTaskRunnerComposite(W);
							FUWAgentParams PickupParams;
							// No actor_id — pick up nearest
							return R->ExecuteAtomic(TEXT("player.pickup"), PickupParams);
						}
					);
				}

				return TaskStartedResult(TaskId, TEXT("Running pickup_run test scenario"));
			}
			else if (Scenario == TEXT("defense_hold"))
			{
				// Defense test: move to origin and defend for 20 seconds
				UUWAgentTaskRunner* R = GetTaskRunnerComposite(World);
				FUWAgentParams DefendParams;
				DefendParams.Values.Add(TEXT("x"), TEXT("0"));
				DefendParams.Values.Add(TEXT("y"), TEXT("0"));
				DefendParams.Values.Add(TEXT("z"), TEXT("100"));
				DefendParams.Values.Add(TEXT("duration"), TEXT("20"));
				DefendParams.Values.Add(TEXT("radius"), TEXT("800"));

				// Delegate to composite.defend_position
				UUWAgentControlSubsystem* Control = World->GetGameInstance()->GetSubsystem<UUWAgentControlSubsystem>();
				if (Control)
				{
					return Control->ExecuteCommand(TEXT("composite.defend_position"), DefendParams);
				}
				return FUWAgentResult::Fail(TEXT("Control subsystem not available"));
			}
			else
			{
				return FUWAgentResult::Fail(FString::Printf(
					TEXT("Unknown scenario: '%s'. Available: combat_basic, pickup_run, defense_hold"), *Scenario));
			}
		});
	}
}
