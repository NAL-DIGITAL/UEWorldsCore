// Copyright NALWorlds Team. All Rights Reserved.

#include "Agent/UWAgentControlSubsystem.h"
#include "Agent/UWAgentTaskRunner.h"
#include "Agent/UWAgentTarget.h"
#include "Agent/UWAgentTypes.h"

#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
// AIBlueprintHelperLibrary accessed via reflection to avoid hard AIModule dependency
// AIController accessed via reflection to avoid hard AIModule dependency
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/GameplayStatics.h"

// ============================================================================
// Helper: build an FUWAgentParamSchema
// ============================================================================

static FUWAgentParamSchema MakeNPCParam(const FString& Name, const FString& Type,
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
// Helper: get the TaskRunner subsystem
// (anonymous namespace to avoid clash with same-named helper in
//  UWAgentCommands_Composite.cpp when both files share a unity TU)
// ============================================================================

namespace
{
	UUWAgentTaskRunner* GetTaskRunnerNPC(UWorld* World)
	{
		UGameInstance* GI = World->GetGameInstance();
		return GI ? GI->GetSubsystem<UUWAgentTaskRunner>() : nullptr;
	}
}

// ============================================================================
// Helper: move an actor to a location via AI or direct movement
// ============================================================================

static bool MoveActorToLocation(UWorld* World, AActor* Actor, const FVector& Destination)
{
	if (!Actor || !World)
	{
		return false;
	}

	// Try AI controller movement first (for AI-controlled pawns)
	APawn* Pawn = Cast<APawn>(Actor);
	if (Pawn)
	{
		// Try AI controller MoveToLocation via reflection
		AController* Controller = Pawn->GetController();
		if (Controller)
		{
			UFunction* MoveToFunc = Controller->FindFunction(FName("MoveToLocation"));
			if (MoveToFunc)
			{
				struct { FVector Dest; float AcceptanceRadius; } MoveParams;
				MoveParams.Dest = Destination;
				MoveParams.AcceptanceRadius = 50.f;
				Controller->ProcessEvent(MoveToFunc, &MoveParams);
				return true;
			}
		}

		// Try player controller SimpleMoveToLocation
		APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
		if (PC)
		{
			UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(World);
			if (NavSys && NavSys->GetDefaultNavDataInstance())
			{
				// Use reflection to call SimpleMoveToLocation
			UClass* AIHelperClass = FindObject<UClass>(nullptr, TEXT("/Script/AIModule.AIBlueprintHelperLibrary"));
			if (AIHelperClass)
			{
				UFunction* MoveFunc = AIHelperClass->FindFunctionByName(TEXT("SimpleMoveToLocation"));
				if (MoveFunc)
				{
					struct { AController* Controller; FVector Goal; } Parms;
					Parms.Controller = PC;
					Parms.Goal = Destination;
					AIHelperClass->GetDefaultObject()->ProcessEvent(MoveFunc, &Parms);
				}
			}
			else
			{
				Pawn->SetActorLocation(Destination);
			}
				return true;
			}
			// No NavMesh, teleport
			Pawn->SetActorLocation(Destination);
			return true;
		}
	}

	// Fallback: direct teleport
	Actor->SetActorLocation(Destination);
	return true;
}

// ============================================================================
// Helper: check if actor has reached a destination (within tolerance)
// ============================================================================

static bool HasReachedLocation(AActor* Actor, const FVector& Destination, float Tolerance = 100.f)
{
	if (!Actor)
	{
		return false;
	}
	return FVector::Dist(Actor->GetActorLocation(), Destination) <= Tolerance;
}

// ============================================================================
// Helper: find nearest threatening actor within radius
// ============================================================================

static AActor* FindNearestThreat(UWorld* World, AActor* GuardActor, const FVector& Center, float Radius)
{
	if (!World || !GuardActor)
	{
		return nullptr;
	}

	AActor* NearestThreat = nullptr;
	float NearestDistSq = Radius * Radius;

	for (TActorIterator<APawn> It(World); It; ++It)
	{
		APawn* OtherPawn = *It;
		if (OtherPawn == GuardActor || !UUWAgentTarget::IsAlive(OtherPawn))
		{
			continue;
		}

		// Skip actors on the same "team" — check if it's an AI character vs player
		// For now, consider any alive pawn that is not the guard actor as a potential threat
		// (a more sophisticated version would check team tags)
		float DistSq = FVector::DistSquared(OtherPawn->GetActorLocation(), Center);
		if (DistSq <= NearestDistSq)
		{
			NearestDistSq = DistSq;
			NearestThreat = OtherPawn;
		}
	}

	return NearestThreat;
}

// ============================================================================
// Helper: try to attack a target via combat.attack or GAS
// ============================================================================

static void TryAttackTarget(AActor* Attacker, AActor* Target)
{
	if (!Attacker || !Target)
	{
		return;
	}

	// Look at the target first
	UUWAgentTarget::LookAt(Attacker, Target->GetActorLocation());

	// Try GAS-based attack via reflection
	UFunction* AttackFunc = Attacker->FindFunction(FName("StartAttack"));
	if (AttackFunc)
	{
		Attacker->ProcessEvent(AttackFunc, nullptr);
		return;
	}

	// Try weapon component StartFire via reflection (avoids GAS dependency)
	UActorComponent* WeaponComp = nullptr;
	for (UActorComponent* Comp : Attacker->GetComponents())
	{
		if (Comp && Comp->GetClass()->GetName().Contains(TEXT("WeaponComponent")))
		{
			WeaponComp = Comp;
			break;
		}
	}
	if (WeaponComp)
	{
		UFunction* FireFunc = WeaponComp->FindFunction(FName("StartFire"));
		if (FireFunc)
		{
			WeaponComp->ProcessEvent(FireFunc, nullptr);
			return;
		}
	}

	// Try GAS ability activation via atomic command
	if (UGameInstance* GI = Attacker->GetGameInstance())
	{
		if (UUWAgentControlSubsystem* AgentSys = GI->GetSubsystem<UUWAgentControlSubsystem>())
		{
			FUWAgentParams AttackParams;
			AttackParams.Values.Add(TEXT("actor_id"), Attacker->GetName());
			AgentSys->ExecuteCommand(TEXT("combat.attack"), AttackParams);
			return;
		}
	}

	// Last resort: apply damage via UGameplayStatics
	UGameplayStatics::ApplyDamage(Target, 10.f, nullptr, Attacker, nullptr);
}

// ============================================================================
// UUWAgentControlSubsystem::RegisterNPCCommands
// NOTE: The subsystem header (UWAgentControlSubsystem.h) must declare
//       void RegisterNPCCommands(); in the private section, and
//       Initialize() must call it. See UWAgentCommands_NPC.cpp.
// ============================================================================

void UUWAgentControlSubsystem::RegisterNPCCommands()
{
	// =============================================
	// npc.guard_area — station NPC at position, intercept threats
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("npc.guard_area");
		Schema.Category = TEXT("npc");
		Schema.Description = TEXT("NPC guards an area. Moves to position, scans for threats, intercepts and attacks enemies.");
		Schema.Params.Add(MakeNPCParam(TEXT("actor_id"), TEXT("string"), TEXT("NPC actor to command")));
		Schema.Params.Add(MakeNPCParam(TEXT("x"), TEXT("float"), TEXT("Guard position X")));
		Schema.Params.Add(MakeNPCParam(TEXT("y"), TEXT("float"), TEXT("Guard position Y")));
		Schema.Params.Add(MakeNPCParam(TEXT("z"), TEXT("float"), TEXT("Guard position Z")));
		Schema.Params.Add(MakeNPCParam(TEXT("radius"), TEXT("float"), TEXT("Engagement radius"), false, TEXT("500")));
		Schema.Params.Add(MakeNPCParam(TEXT("alert_radius"), TEXT("float"), TEXT("Detection/alert radius"), false, TEXT("1000")));
		Schema.Params.Add(MakeNPCParam(TEXT("duration"), TEXT("float"), TEXT("Guard duration in seconds (0=infinite)"), false, TEXT("0")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			UUWAgentTaskRunner* Runner = GetTaskRunnerNPC(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			FString ActorId = Params.Get(TEXT("actor_id"));
			AActor* NPC = UUWAgentTarget::Resolve(World, ActorId);
			if (!NPC)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("NPC '%s' not found"), *ActorId));
			}

			FVector GuardPos;
			GuardPos.X = Params.GetFloat(TEXT("x"));
			GuardPos.Y = Params.GetFloat(TEXT("y"));
			GuardPos.Z = Params.GetFloat(TEXT("z"));
			float Radius = Params.GetFloat(TEXT("radius"), 500.f);
			float AlertRadius = Params.GetFloat(TEXT("alert_radius"), 1000.f);
			float Duration = Params.GetFloat(TEXT("duration"), 0.f);
			float TaskTimeout = (Duration > 0.f) ? Duration + 5.f : 600.f; // 10 min default

			FString TaskId = Runner->StartTask(TEXT("npc.guard_area"), TaskTimeout);

			// Capture variables by value for lambda safety
			TWeakObjectPtr<AActor> WeakNPC = NPC;

			// Step 1: Move to guard position
			Runner->AddStep(TaskId,
				[WeakNPC, GuardPos](UWorld* W) -> FUWAgentResult
				{
					AActor* A = WeakNPC.Get();
					if (!A) return FUWAgentResult::Fail(TEXT("NPC destroyed"));
					MoveActorToLocation(W, A, GuardPos);
					return FUWAgentResult::Ok(TEXT("Moving to guard position"));
				},
				[WeakNPC, GuardPos](UWorld* W) -> bool
				{
					AActor* A = WeakNPC.Get();
					return !A || HasReachedLocation(A, GuardPos, 150.f);
				},
				15.f
			);

			// Step 2: Guard loop — scan, intercept, attack, return
			// Implemented as a single long-running step with internal state machine
			struct FGuardState
			{
				enum EPhase { Scanning, MovingToIntercept, Attacking, Returning };
				EPhase Phase = Scanning;
				TWeakObjectPtr<AActor> CurrentThreat;
				float ScanTimer = 0.f;
				float AttackTimer = 0.f;
				float TotalElapsed = 0.f;
			};
			TSharedPtr<FGuardState> State = MakeShared<FGuardState>();

			Runner->AddStep(TaskId,
				[WeakNPC, State](UWorld* W) -> FUWAgentResult
				{
					return FUWAgentResult::Ok(TEXT("Guarding area"));
				},
				[WeakNPC, GuardPos, Radius, AlertRadius, Duration, State](UWorld* W) -> bool
				{
					AActor* NPC = WeakNPC.Get();
					if (!NPC || !UUWAgentTarget::IsAlive(NPC))
					{
						return true; // NPC dead or destroyed, end task
					}

					float DeltaTime = W->GetDeltaSeconds();
					State->TotalElapsed += DeltaTime;

					// Check duration limit
					if (Duration > 0.f && State->TotalElapsed >= Duration)
					{
						return true;
					}

					switch (State->Phase)
					{
					case FGuardState::Scanning:
					{
						State->ScanTimer += DeltaTime;
						if (State->ScanTimer >= 0.5f) // Scan every 0.5 seconds
						{
							State->ScanTimer = 0.f;
							AActor* Threat = FindNearestThreat(W, NPC, GuardPos, AlertRadius);
							if (Threat && UUWAgentTarget::IsAlive(Threat))
							{
								State->CurrentThreat = Threat;
								float DistToThreat = UUWAgentTarget::GetDistance(NPC, Threat);
								if (DistToThreat <= Radius)
								{
									// Close enough to attack directly
									State->Phase = FGuardState::Attacking;
								}
								else
								{
									// Move to intercept
									MoveActorToLocation(W, NPC, Threat->GetActorLocation());
									State->Phase = FGuardState::MovingToIntercept;
								}
							}
						}
						break;
					}
					case FGuardState::MovingToIntercept:
					{
						AActor* Threat = State->CurrentThreat.Get();
						if (!Threat || !UUWAgentTarget::IsAlive(Threat))
						{
							// Threat gone, return to guard position
							MoveActorToLocation(W, NPC, GuardPos);
							State->Phase = FGuardState::Returning;
							State->CurrentThreat = nullptr;
							break;
						}

						// Update movement target as threat moves
						State->ScanTimer += DeltaTime;
						if (State->ScanTimer >= 0.3f)
						{
							State->ScanTimer = 0.f;
							MoveActorToLocation(W, NPC, Threat->GetActorLocation());
						}

						if (UUWAgentTarget::IsInRange(NPC, Threat, Radius))
						{
							State->Phase = FGuardState::Attacking;
							State->AttackTimer = 0.f;
						}
						break;
					}
					case FGuardState::Attacking:
					{
						AActor* Threat = State->CurrentThreat.Get();
						if (!Threat || !UUWAgentTarget::IsAlive(Threat))
						{
							// Threat eliminated, return to guard position
							MoveActorToLocation(W, NPC, GuardPos);
							State->Phase = FGuardState::Returning;
							State->CurrentThreat = nullptr;
							break;
						}

						// Attack at intervals
						State->AttackTimer += DeltaTime;
						if (State->AttackTimer >= 1.0f)
						{
							State->AttackTimer = 0.f;
							TryAttackTarget(NPC, Threat);
						}

						// If threat moved out of range, chase
						if (!UUWAgentTarget::IsInRange(NPC, Threat, Radius * 1.5f))
						{
							MoveActorToLocation(W, NPC, Threat->GetActorLocation());
							State->Phase = FGuardState::MovingToIntercept;
						}
						break;
					}
					case FGuardState::Returning:
					{
						if (HasReachedLocation(NPC, GuardPos, 150.f))
						{
							State->Phase = FGuardState::Scanning;
							State->ScanTimer = 0.f;
						}
						break;
					}
					}

					return false; // Keep running
				},
				TaskTimeout
			);

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("Guard task started: %s"), *TaskId),
				FString::Printf(TEXT("{\"task_id\":\"%s\"}"), *TaskId)
			);
		});
	}

	// =============================================
	// npc.escort_actor — follow and protect a target
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("npc.escort_actor");
		Schema.Category = TEXT("npc");
		Schema.Description = TEXT("NPC follows and protects a target. Engages threats that attack the escorted actor.");
		Schema.Params.Add(MakeNPCParam(TEXT("actor_id"), TEXT("string"), TEXT("NPC actor to command")));
		Schema.Params.Add(MakeNPCParam(TEXT("target_id"), TEXT("string"), TEXT("Actor to escort/follow")));
		Schema.Params.Add(MakeNPCParam(TEXT("follow_distance"), TEXT("float"), TEXT("Distance to maintain behind target"), false, TEXT("300")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			UUWAgentTaskRunner* Runner = GetTaskRunnerNPC(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			FString ActorId = Params.Get(TEXT("actor_id"));
			FString TargetId = Params.Get(TEXT("target_id"));
			AActor* NPC = UUWAgentTarget::Resolve(World, ActorId);
			AActor* TargetActor = UUWAgentTarget::FindActorById(World, TargetId);

			if (!NPC)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("NPC '%s' not found"), *ActorId));
			}
			if (!TargetActor)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Escort target '%s' not found"), *TargetId));
			}

			float FollowDist = Params.GetFloat(TEXT("follow_distance"), 300.f);
			FString TaskId = Runner->StartTask(TEXT("npc.escort_actor"), 600.f);

			TWeakObjectPtr<AActor> WeakNPC = NPC;
			TWeakObjectPtr<AActor> WeakTarget = TargetActor;

			// Single long-running step: follow + defend
			struct FEscortState
			{
				enum EPhase { Following, Defending };
				EPhase Phase = Following;
				TWeakObjectPtr<AActor> CurrentThreat;
				float FollowUpdateTimer = 0.f;
				float ThreatScanTimer = 0.f;
				float AttackTimer = 0.f;
			};
			TSharedPtr<FEscortState> State = MakeShared<FEscortState>();

			Runner->AddStep(TaskId,
				[](UWorld* W) -> FUWAgentResult
				{
					return FUWAgentResult::Ok(TEXT("Escorting target"));
				},
				[WeakNPC, WeakTarget, FollowDist, State](UWorld* W) -> bool
				{
					AActor* NPC = WeakNPC.Get();
					AActor* Target = WeakTarget.Get();

					if (!NPC || !UUWAgentTarget::IsAlive(NPC))
					{
						return true; // NPC dead
					}
					if (!Target || !UUWAgentTarget::IsAlive(Target))
					{
						return true; // Target dead or gone — mission over
					}

					float DeltaTime = W->GetDeltaSeconds();

					switch (State->Phase)
					{
					case FEscortState::Following:
					{
						// Update follow position periodically
						State->FollowUpdateTimer += DeltaTime;
						if (State->FollowUpdateTimer >= 0.3f)
						{
							State->FollowUpdateTimer = 0.f;

							float DistToTarget = UUWAgentTarget::GetDistance(NPC, Target);
							if (DistToTarget > FollowDist * 1.5f)
							{
								// Too far, catch up
								FVector TargetLoc = Target->GetActorLocation();
								FVector ToNPC = (NPC->GetActorLocation() - TargetLoc).GetSafeNormal();
								FVector FollowPos = TargetLoc + ToNPC * FollowDist;
								MoveActorToLocation(W, NPC, FollowPos);
							}
						}

						// Scan for threats attacking the escorted target
						State->ThreatScanTimer += DeltaTime;
						if (State->ThreatScanTimer >= 0.5f)
						{
							State->ThreatScanTimer = 0.f;
							// Look for enemies near the target
							AActor* Threat = FindNearestThreat(W, NPC, Target->GetActorLocation(), 800.f);
							if (Threat && Threat != Target && UUWAgentTarget::IsAlive(Threat))
							{
								State->CurrentThreat = Threat;
								State->Phase = FEscortState::Defending;
								MoveActorToLocation(W, NPC, Threat->GetActorLocation());
							}
						}
						break;
					}
					case FEscortState::Defending:
					{
						AActor* Threat = State->CurrentThreat.Get();
						if (!Threat || !UUWAgentTarget::IsAlive(Threat))
						{
							// Threat eliminated, return to following
							State->Phase = FEscortState::Following;
							State->CurrentThreat = nullptr;
							break;
						}

						// Move toward threat and attack
						State->FollowUpdateTimer += DeltaTime;
						if (State->FollowUpdateTimer >= 0.3f)
						{
							State->FollowUpdateTimer = 0.f;
							if (!UUWAgentTarget::IsInRange(NPC, Threat, 200.f))
							{
								MoveActorToLocation(W, NPC, Threat->GetActorLocation());
							}
						}

						State->AttackTimer += DeltaTime;
						if (State->AttackTimer >= 1.0f && UUWAgentTarget::IsInRange(NPC, Threat, 250.f))
						{
							State->AttackTimer = 0.f;
							TryAttackTarget(NPC, Threat);
						}

						// If target is getting too far, abandon fight and return
						float DistToTarget = UUWAgentTarget::GetDistance(NPC, Target);
						if (DistToTarget > 1500.f)
						{
							State->Phase = FEscortState::Following;
							State->CurrentThreat = nullptr;
						}
						break;
					}
					}

					return false; // Keep running
				},
				600.f
			);

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("Escort task started: %s"), *TaskId),
				FString::Printf(TEXT("{\"task_id\":\"%s\"}"), *TaskId)
			);
		});
	}

	// =============================================
	// npc.search_area — systematically explore an area
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("npc.search_area");
		Schema.Category = TEXT("npc");
		Schema.Description = TEXT("NPC searches area systematically. Reports actors found. Patterns: grid, spiral, random.");
		Schema.Params.Add(MakeNPCParam(TEXT("actor_id"), TEXT("string"), TEXT("NPC actor to command")));
		Schema.Params.Add(MakeNPCParam(TEXT("x"), TEXT("float"), TEXT("Search center X")));
		Schema.Params.Add(MakeNPCParam(TEXT("y"), TEXT("float"), TEXT("Search center Y")));
		Schema.Params.Add(MakeNPCParam(TEXT("z"), TEXT("float"), TEXT("Search center Z")));
		Schema.Params.Add(MakeNPCParam(TEXT("radius"), TEXT("float"), TEXT("Search radius"), false, TEXT("1000")));
		Schema.Params.Add(MakeNPCParam(TEXT("pattern"), TEXT("string"), TEXT("Search pattern: grid, spiral, random"), false, TEXT("grid")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			UUWAgentTaskRunner* Runner = GetTaskRunnerNPC(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			FString ActorId = Params.Get(TEXT("actor_id"));
			AActor* NPC = UUWAgentTarget::Resolve(World, ActorId);
			if (!NPC)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("NPC '%s' not found"), *ActorId));
			}

			FVector Center;
			Center.X = Params.GetFloat(TEXT("x"));
			Center.Y = Params.GetFloat(TEXT("y"));
			Center.Z = Params.GetFloat(TEXT("z"));
			float SearchRadius = Params.GetFloat(TEXT("radius"), 1000.f);
			FString Pattern = Params.Get(TEXT("pattern"), TEXT("grid"));

			// Generate waypoints based on pattern
			TSharedPtr<TArray<FVector>> Waypoints = MakeShared<TArray<FVector>>();

			if (Pattern == TEXT("spiral"))
			{
				// Spiral outward from center
				int32 NumPoints = 12;
				for (int32 i = 0; i < NumPoints; ++i)
				{
					float Fraction = (float)(i + 1) / (float)NumPoints;
					float Angle = Fraction * 4.f * PI; // Two full rotations
					float R = Fraction * SearchRadius;
					FVector Point = Center + FVector(FMath::Cos(Angle) * R, FMath::Sin(Angle) * R, 0.f);
					Waypoints->Add(Point);
				}
			}
			else if (Pattern == TEXT("random"))
			{
				// Random points within radius
				int32 NumPoints = 8;
				FRandomStream RandStream(FMath::Rand());
				for (int32 i = 0; i < NumPoints; ++i)
				{
					float Angle = RandStream.FRandRange(0.f, 2.f * PI);
					float R = RandStream.FRandRange(SearchRadius * 0.2f, SearchRadius);
					FVector Point = Center + FVector(FMath::Cos(Angle) * R, FMath::Sin(Angle) * R, 0.f);
					Waypoints->Add(Point);
				}
			}
			else // grid (default)
			{
				// Zigzag grid pattern
				int32 GridSize = 3;
				float Step = (SearchRadius * 2.f) / (float)GridSize;
				FVector TopLeft = Center - FVector(SearchRadius, SearchRadius, 0.f);
				for (int32 Row = 0; Row <= GridSize; ++Row)
				{
					if (Row % 2 == 0)
					{
						for (int32 Col = 0; Col <= GridSize; ++Col)
						{
							Waypoints->Add(TopLeft + FVector(Col * Step, Row * Step, 0.f));
						}
					}
					else
					{
						for (int32 Col = GridSize; Col >= 0; --Col)
						{
							Waypoints->Add(TopLeft + FVector(Col * Step, Row * Step, 0.f));
						}
					}
				}
			}

			FString TaskId = Runner->StartTask(TEXT("npc.search_area"), 120.f);
			TWeakObjectPtr<AActor> WeakNPC = NPC;

			// Track discovered actors
			TSharedPtr<TArray<FString>> FoundActors = MakeShared<TArray<FString>>();
			TSharedPtr<int32> CurrentWaypoint = MakeShared<int32>(0);

			// Single step with internal waypoint iteration
			Runner->AddStep(TaskId,
				[WeakNPC, Waypoints, CurrentWaypoint](UWorld* W) -> FUWAgentResult
				{
					AActor* A = WeakNPC.Get();
					if (!A) return FUWAgentResult::Fail(TEXT("NPC destroyed"));
					if (Waypoints->Num() > 0)
					{
						MoveActorToLocation(W, A, (*Waypoints)[0]);
					}
					return FUWAgentResult::Ok(FString::Printf(TEXT("Searching %d waypoints"), Waypoints->Num()));
				},
				[WeakNPC, Waypoints, CurrentWaypoint, FoundActors, Center, SearchRadius](UWorld* W) -> bool
				{
					AActor* NPC = WeakNPC.Get();
					if (!NPC || !UUWAgentTarget::IsAlive(NPC))
					{
						return true;
					}

					int32& WpIdx = *CurrentWaypoint;
					if (WpIdx >= Waypoints->Num())
					{
						return true; // All waypoints visited
					}

					FVector CurrentTarget = (*Waypoints)[WpIdx];
					if (HasReachedLocation(NPC, CurrentTarget, 200.f))
					{
						// Scan for actors near this waypoint
						for (TActorIterator<AActor> It(W); It; ++It)
						{
							AActor* Found = *It;
							if (Found == NPC) continue;
							if (FVector::Dist(Found->GetActorLocation(), NPC->GetActorLocation()) <= 500.f)
							{
								FString FoundName = Found->GetName();
								if (!FoundActors->Contains(FoundName))
								{
									FoundActors->Add(FoundName);
								}
							}
						}

						// Move to next waypoint
						WpIdx++;
						if (WpIdx < Waypoints->Num())
						{
							MoveActorToLocation(W, NPC, (*Waypoints)[WpIdx]);
						}
						else
						{
							return true; // Done
						}
					}

					return false;
				},
				120.f
			);

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("Search task started: %s (%s pattern, %d waypoints)"),
					*TaskId, *Pattern, Waypoints->Num()),
				FString::Printf(TEXT("{\"task_id\":\"%s\",\"pattern\":\"%s\",\"waypoints\":%d}"),
					*TaskId, *Pattern, Waypoints->Num())
			);
		});
	}

	// =============================================
	// npc.idle_behavior — wander randomly in an area
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("npc.idle_behavior");
		Schema.Category = TEXT("npc");
		Schema.Description = TEXT("NPC wanders randomly in radius. Pauses occasionally between movements.");
		Schema.Params.Add(MakeNPCParam(TEXT("actor_id"), TEXT("string"), TEXT("NPC actor to command")));
		Schema.Params.Add(MakeNPCParam(TEXT("x"), TEXT("float"), TEXT("Idle center X")));
		Schema.Params.Add(MakeNPCParam(TEXT("y"), TEXT("float"), TEXT("Idle center Y")));
		Schema.Params.Add(MakeNPCParam(TEXT("z"), TEXT("float"), TEXT("Idle center Z")));
		Schema.Params.Add(MakeNPCParam(TEXT("wander_radius"), TEXT("float"), TEXT("Wander radius"), false, TEXT("500")));
		Schema.Params.Add(MakeNPCParam(TEXT("duration"), TEXT("float"), TEXT("Idle duration in seconds (0=infinite)"), false, TEXT("0")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			UUWAgentTaskRunner* Runner = GetTaskRunnerNPC(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			FString ActorId = Params.Get(TEXT("actor_id"));
			AActor* NPC = UUWAgentTarget::Resolve(World, ActorId);
			if (!NPC)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("NPC '%s' not found"), *ActorId));
			}

			FVector IdleCenter;
			IdleCenter.X = Params.GetFloat(TEXT("x"));
			IdleCenter.Y = Params.GetFloat(TEXT("y"));
			IdleCenter.Z = Params.GetFloat(TEXT("z"));
			float WanderRadius = Params.GetFloat(TEXT("wander_radius"), 500.f);
			float Duration = Params.GetFloat(TEXT("duration"), 0.f);
			float TaskTimeout = (Duration > 0.f) ? Duration + 5.f : 600.f;

			FString TaskId = Runner->StartTask(TEXT("npc.idle_behavior"), TaskTimeout);
			TWeakObjectPtr<AActor> WeakNPC = NPC;

			struct FIdleState
			{
				enum EPhase { Wandering, Pausing };
				EPhase Phase = Pausing;
				FVector CurrentDestination = FVector::ZeroVector;
				float PauseTimer = 0.f;
				float PauseDuration = 2.f;
				float TotalElapsed = 0.f;
				FRandomStream Rand;
				FIdleState() : Rand(FMath::Rand()) {}
			};
			TSharedPtr<FIdleState> State = MakeShared<FIdleState>();

			Runner->AddStep(TaskId,
				[](UWorld* W) -> FUWAgentResult
				{
					return FUWAgentResult::Ok(TEXT("Idle behavior started"));
				},
				[WeakNPC, IdleCenter, WanderRadius, Duration, State](UWorld* W) -> bool
				{
					AActor* NPC = WeakNPC.Get();
					if (!NPC || !UUWAgentTarget::IsAlive(NPC))
					{
						return true;
					}

					float DeltaTime = W->GetDeltaSeconds();
					State->TotalElapsed += DeltaTime;

					if (Duration > 0.f && State->TotalElapsed >= Duration)
					{
						return true;
					}

					switch (State->Phase)
					{
					case FIdleState::Pausing:
					{
						State->PauseTimer += DeltaTime;
						if (State->PauseTimer >= State->PauseDuration)
						{
							// Pick a random destination within wander radius
							float Angle = State->Rand.FRandRange(0.f, 2.f * PI);
							float R = State->Rand.FRandRange(WanderRadius * 0.2f, WanderRadius);
							State->CurrentDestination = IdleCenter + FVector(
								FMath::Cos(Angle) * R,
								FMath::Sin(Angle) * R,
								0.f
							);
							MoveActorToLocation(W, NPC, State->CurrentDestination);
							State->Phase = FIdleState::Wandering;
						}
						break;
					}
					case FIdleState::Wandering:
					{
						if (HasReachedLocation(NPC, State->CurrentDestination, 100.f))
						{
							// Pause for a random duration
							State->PauseTimer = 0.f;
							State->PauseDuration = State->Rand.FRandRange(1.f, 5.f);
							State->Phase = FIdleState::Pausing;
						}
						break;
					}
					}

					return false;
				},
				TaskTimeout
			);

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("Idle task started: %s"), *TaskId),
				FString::Printf(TEXT("{\"task_id\":\"%s\"}"), *TaskId)
			);
		});
	}

	// =============================================
	// npc.flee_from — run away from a threat
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("npc.flee_from");
		Schema.Category = TEXT("npc");
		Schema.Description = TEXT("NPC flees from a threat until safe distance is reached.");
		Schema.Params.Add(MakeNPCParam(TEXT("actor_id"), TEXT("string"), TEXT("NPC actor to command")));
		Schema.Params.Add(MakeNPCParam(TEXT("threat_id"), TEXT("string"), TEXT("Actor to flee from")));
		Schema.Params.Add(MakeNPCParam(TEXT("safe_distance"), TEXT("float"), TEXT("Distance considered safe"), false, TEXT("2000")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			UUWAgentTaskRunner* Runner = GetTaskRunnerNPC(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			FString ActorId = Params.Get(TEXT("actor_id"));
			FString ThreatId = Params.Get(TEXT("threat_id"));
			AActor* NPC = UUWAgentTarget::Resolve(World, ActorId);
			AActor* Threat = UUWAgentTarget::FindActorById(World, ThreatId);

			if (!NPC)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("NPC '%s' not found"), *ActorId));
			}
			if (!Threat)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Threat '%s' not found"), *ThreatId));
			}

			float SafeDistance = Params.GetFloat(TEXT("safe_distance"), 2000.f);
			FString TaskId = Runner->StartTask(TEXT("npc.flee_from"), 60.f);

			TWeakObjectPtr<AActor> WeakNPC = NPC;
			TWeakObjectPtr<AActor> WeakThreat = Threat;
			TSharedPtr<float> FleeUpdateTimer = MakeShared<float>(0.f);

			Runner->AddStep(TaskId,
				[WeakNPC, WeakThreat, SafeDistance](UWorld* W) -> FUWAgentResult
				{
					AActor* NPC = WeakNPC.Get();
					AActor* Threat = WeakThreat.Get();
					if (!NPC) return FUWAgentResult::Fail(TEXT("NPC destroyed"));
					if (!Threat) return FUWAgentResult::Ok(TEXT("Threat no longer exists, safe"));

					// Calculate flee direction (opposite of threat)
					FVector NPCLoc = NPC->GetActorLocation();
					FVector ThreatLoc = Threat->GetActorLocation();
					FVector FleeDir = (NPCLoc - ThreatLoc).GetSafeNormal2D();
					if (FleeDir.IsNearlyZero())
					{
						FleeDir = FVector(1.f, 0.f, 0.f); // Default direction if on top of threat
					}
					FVector FleeTarget = NPCLoc + FleeDir * SafeDistance;
					MoveActorToLocation(W, NPC, FleeTarget);

					return FUWAgentResult::Ok(TEXT("Fleeing from threat"));
				},
				[WeakNPC, WeakThreat, SafeDistance, FleeUpdateTimer](UWorld* W) -> bool
				{
					AActor* NPC = WeakNPC.Get();
					if (!NPC || !UUWAgentTarget::IsAlive(NPC))
					{
						return true;
					}

					AActor* Threat = WeakThreat.Get();
					if (!Threat || !UUWAgentTarget::IsAlive(Threat))
					{
						return true; // Threat gone, safe
					}

					float CurrentDist = UUWAgentTarget::GetDistance(NPC, Threat);
					if (CurrentDist >= SafeDistance)
					{
						return true; // Safe distance reached
					}

					// Update flee direction periodically as threat may be chasing
					float DeltaTime = W->GetDeltaSeconds();
					*FleeUpdateTimer += DeltaTime;
					if (*FleeUpdateTimer >= 0.5f)
					{
						*FleeUpdateTimer = 0.f;
						FVector NPCLoc = NPC->GetActorLocation();
						FVector ThreatLoc = Threat->GetActorLocation();
						FVector FleeDir = (NPCLoc - ThreatLoc).GetSafeNormal2D();
						if (FleeDir.IsNearlyZero())
						{
							FleeDir = FVector(1.f, 0.f, 0.f);
						}
						FVector FleeTarget = NPCLoc + FleeDir * (SafeDistance - CurrentDist + 500.f);
						MoveActorToLocation(W, NPC, FleeTarget);
					}

					return false;
				},
				60.f
			);

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("Flee task started: %s"), *TaskId),
				FString::Printf(TEXT("{\"task_id\":\"%s\"}"), *TaskId)
			);
		});
	}

	UE_LOG(LogTemp, Log, TEXT("[UWAgentControl] Registered 5 NPC commands"));
}
