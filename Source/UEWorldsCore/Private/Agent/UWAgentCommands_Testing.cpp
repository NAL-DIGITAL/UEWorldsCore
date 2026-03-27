// Copyright NALWorlds Team. All Rights Reserved.

#include "Agent/UWAgentControlSubsystem.h"
#include "Agent/UWAgentTaskRunner.h"
#include "Agent/UWAgentTarget.h"
#include "Agent/UWAgentTypes.h"

#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "NavigationSystem.h"
// Navigation via reflection (no hard AIModule dependency)
#include "Blueprint/UserWidget.h"
#include "Kismet/GameplayStatics.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"

// Forward-declare classes from other modules — no hard dependency
class AUWPrimitive;
class AUWSwitch;
class AUWDoor;
class AUWSpawner;
class AUWPickup;

// ============================================================================
// Helper: build an FUWAgentParamSchema
// ============================================================================

static FUWAgentParamSchema MakeTestParam(const FString& Name, const FString& Type,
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
// ============================================================================

static UUWAgentTaskRunner* GetTestTaskRunner(UWorld* World)
{
	UGameInstance* GI = World->GetGameInstance();
	return GI ? GI->GetSubsystem<UUWAgentTaskRunner>() : nullptr;
}

// ============================================================================
// Helper: spawn an actor by class path via the scripting subsystem
// ============================================================================

static AActor* SpawnActorByClassPath(UWorld* World, const FString& ClassPath, const FVector& Location)
{
	if (!World)
	{
		return nullptr;
	}

	UClass* ActorClass = FindObject<UClass>(nullptr, *ClassPath);
	if (!ActorClass)
	{
		ActorClass = LoadClass<AActor>(nullptr, *ClassPath);
	}
	if (!ActorClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[AgentTest] SpawnActorByClassPath: class not found: %s"), *ClassPath);
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AActor* Spawned = World->SpawnActor(ActorClass, &Location, nullptr, Params);
	return Spawned;
}

// ============================================================================
// Helper: connect two primitives via reflection (SendSignal routing)
// ============================================================================

static bool ConnectPrimitives(AActor* Source, AActor* Target)
{
	if (!Source || !Target)
	{
		return false;
	}

	// Use AddConnection via reflection to avoid hard dependency on UWPrimitive
	UFunction* AddConnFunc = Source->FindFunction(FName("AddConnection"));
	if (AddConnFunc)
	{
		struct { AUWPrimitive* Target; bool ReturnValue; } Parms;
		Parms.Target = reinterpret_cast<AUWPrimitive*>(Target); // Safe: same object, just typed
		Parms.ReturnValue = false;
		Source->ProcessEvent(AddConnFunc, &Parms);
		return Parms.ReturnValue;
	}

	UE_LOG(LogTemp, Warning, TEXT("[AgentTest] ConnectPrimitives: AddConnection not found on %s"), *Source->GetName());
	return false;
}

// ============================================================================
// Helper: send a signal to a primitive via reflection
// ============================================================================

static bool SendSignalToPrimitive(AActor* Actor, const FString& SignalName, float Value = 1.0f)
{
	if (!Actor)
	{
		return false;
	}

	// Use ReceiveSignal via reflection
	// ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
	// But we need to construct the payload. Use Activate() instead for simpler approach.
	UFunction* ActivateFunc = Actor->FindFunction(FName("Activate"));
	if (ActivateFunc)
	{
		Actor->ProcessEvent(ActivateFunc, nullptr);
		return true;
	}

	return false;
}

// ============================================================================
// Helper: check if a door is open via reflection
// ============================================================================

static bool IsDoorOpen(AActor* DoorActor)
{
	if (!DoorActor)
	{
		return false;
	}

	// Check DoorState property via reflection
	FProperty* Prop = DoorActor->GetClass()->FindPropertyByName(FName("DoorState"));
	if (Prop)
	{
		FString ValueStr;
		Prop->ExportText_Direct(ValueStr, Prop->ContainerPtrToValuePtr<void>(DoorActor), nullptr, nullptr, PPF_None);
		// EUWDoorState::Open = 2 (Closed=0, Opening=1, Open=2, Closing=3)
		return ValueStr == TEXT("Open") || ValueStr == TEXT("2");
	}

	// Fallback: check CurrentState (EUWPrimitiveState::Active)
	FProperty* StateProp = DoorActor->GetClass()->FindPropertyByName(FName("CurrentState"));
	if (StateProp)
	{
		FString ValueStr;
		StateProp->ExportText_Direct(ValueStr, StateProp->ContainerPtrToValuePtr<void>(DoorActor), nullptr, nullptr, PPF_None);
		return ValueStr == TEXT("Active") || ValueStr == TEXT("1");
	}

	return false;
}

// ============================================================================
// Helper: check if an actor is a pickup that has been collected
// ============================================================================

static bool IsPickupCollected(AActor* PickupActor)
{
	if (!PickupActor || !IsValid(PickupActor))
	{
		return true; // Destroyed = collected
	}

	// Check if hidden (many pickups hide themselves when collected)
	if (PickupActor->IsHidden())
	{
		return true;
	}

	// Check bCollected property if it exists
	FProperty* Prop = PickupActor->GetClass()->FindPropertyByName(FName("bCollected"));
	if (Prop)
	{
		bool bCollected = false;
		const FBoolProperty* BoolProp = CastField<FBoolProperty>(Prop);
		if (BoolProp)
		{
			bCollected = BoolProp->GetPropertyValue_InContainer(PickupActor);
		}
		return bCollected;
	}

	// Check CurrentState == Inactive
	FProperty* StateProp = PickupActor->GetClass()->FindPropertyByName(FName("CurrentState"));
	if (StateProp)
	{
		const FByteProperty* ByteProp = CastField<FByteProperty>(StateProp);
		if (ByteProp)
		{
			uint8 StateVal = ByteProp->GetPropertyValue_InContainer(PickupActor);
			return StateVal == 0; // Inactive = 0
		}
		// Try enum property
		const FEnumProperty* EnumProp = CastField<FEnumProperty>(StateProp);
		if (EnumProp)
		{
			FString ValueStr;
			StateProp->ExportText_Direct(ValueStr, StateProp->ContainerPtrToValuePtr<void>(PickupActor), nullptr, nullptr, PPF_None);
			return ValueStr == TEXT("Inactive") || ValueStr == TEXT("0");
		}
	}

	return false;
}

// ============================================================================
// Helper: build JSON result string
// ============================================================================

static FString BuildJsonReport(const TSharedRef<FJsonObject>& Json)
{
	FString Output;
	auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Output);
	FJsonSerializer::Serialize(Json, Writer);
	return Output;
}

// ============================================================================
// Helper: move player to location
// ============================================================================

static bool MovePlayerToLocation(UWorld* World, AActor* Player, const FVector& Destination)
{
	if (!Player || !World)
	{
		return false;
	}

	APawn* Pawn = Cast<APawn>(Player);
	if (Pawn)
	{
		APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
		if (PC)
		{
			UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(World);
			if (NavSys && NavSys->GetDefaultNavDataInstance())
			{
				// Use atomic command instead of direct AIModule call
			if (UGameInstance* GI = World->GetGameInstance())
			{
				if (UUWAgentControlSubsystem* AgentSys = GI->GetSubsystem<UUWAgentControlSubsystem>())
				{
					FUWAgentParams MoveParams;
					MoveParams.Values.Add(TEXT("x"), FString::SanitizeFloat(Destination.X));
					MoveParams.Values.Add(TEXT("y"), FString::SanitizeFloat(Destination.Y));
					MoveParams.Values.Add(TEXT("z"), FString::SanitizeFloat(Destination.Z));
					AgentSys->ExecuteCommand(TEXT("player.move_to"), MoveParams);
				}
			}
				return true;
			}
		}
	}

	// Fallback: teleport
	Player->SetActorLocation(Destination);
	return true;
}

// ============================================================================
// UUWAgentControlSubsystem::RegisterTestingCommands
// NOTE: The subsystem header (UWAgentControlSubsystem.h) must declare
//       void RegisterTestingCommands(); in the private section, and
//       Initialize() must call it. See UWAgentCommands_Testing.cpp.
// ============================================================================

void UUWAgentControlSubsystem::RegisterTestingCommands()
{
	// =============================================
	// test.combat_basic — spawn enemies, player kills all, report stats
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("test.combat_basic");
		Schema.Category = TEXT("test");
		Schema.Description = TEXT("Spawn 3 enemies around the player. Player kills all. Reports time, damage dealt, health remaining.");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			UUWAgentTaskRunner* Runner = GetTestTaskRunner(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			AActor* Player = UUWAgentTarget::Resolve(World, TEXT(""));
			if (!Player)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			FString TaskId = Runner->StartTask(TEXT("test.combat_basic"), 120.f);
			TWeakObjectPtr<AActor> WeakPlayer = Player;

			// Shared state for the test
			struct FCombatTestState
			{
				float InitialHealth = 100.f;
				FDateTime StartTime;
				TArray<TWeakObjectPtr<AActor>> Enemies;
				bool bEnemiesSpawned = false;
			};
			TSharedPtr<FCombatTestState> State = MakeShared<FCombatTestState>();

			// Step 1: Record initial health and spawn enemies
			Runner->AddStep(TaskId,
				[WeakPlayer, State](UWorld* W) -> FUWAgentResult
				{
					AActor* Player = WeakPlayer.Get();
					if (!Player)
					{
						return FUWAgentResult::Fail(TEXT("Player destroyed"));
					}

					// Record initial health via metric reflection
					UFunction* GetMetricFunc = Player->FindFunction(FName("GetMetricValue"));
					if (GetMetricFunc)
					{
						struct { FName MetricName; float ReturnValue; } Parms;
						Parms.MetricName = FName("Health");
						Parms.ReturnValue = 100.f;
						Player->ProcessEvent(GetMetricFunc, &Parms);
						State->InitialHealth = Parms.ReturnValue;
					}

					State->StartTime = FDateTime::UtcNow();

					// Spawn 3 enemies at radius 1000 around player
					FVector PlayerLoc = Player->GetActorLocation();
					// Try to find a suitable enemy class
					static const TCHAR* EnemyClassPaths[] = {
						TEXT("/Script/UWCharacter.UWCharacter"),
						TEXT("/Script/UWAI.UWAICharacter"),
						TEXT("/Game/Blueprints/BP_Enemy.BP_Enemy_C")
					};

					UClass* EnemyClass = nullptr;
					for (const TCHAR* Path : EnemyClassPaths)
					{
						EnemyClass = FindObject<UClass>(nullptr, Path);
						if (!EnemyClass)
						{
							EnemyClass = LoadClass<AActor>(nullptr, Path);
						}
						if (EnemyClass)
						{
							break;
						}
					}

					for (int32 i = 0; i < 3; ++i)
					{
						float Angle = (float)i * (2.f * PI / 3.f);
						FVector SpawnLoc = PlayerLoc + FVector(FMath::Cos(Angle) * 1000.f, FMath::Sin(Angle) * 1000.f, 0.f);

						AActor* Enemy = nullptr;
						if (EnemyClass)
						{
							FActorSpawnParameters SpawnParams;
							SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
							Enemy = W->SpawnActor(EnemyClass, &SpawnLoc, nullptr, SpawnParams);
						}

						if (!Enemy)
						{
							// Fallback: spawn a default character
							Enemy = SpawnActorByClassPath(W, TEXT("/Script/Engine.Character"), SpawnLoc);
						}

						if (Enemy)
						{
							State->Enemies.Add(Enemy);
						}
					}

					State->bEnemiesSpawned = true;

					if (State->Enemies.Num() == 0)
					{
						return FUWAgentResult::Fail(TEXT("Failed to spawn any enemies. No suitable enemy class found."));
					}

					return FUWAgentResult::Ok(FString::Printf(TEXT("Spawned %d enemies, initial health: %.0f"),
						State->Enemies.Num(), State->InitialHealth));
				},
				nullptr, // No wait
				5.f
			);

			// Step 2: Wait until all enemies are dead
			Runner->AddStep(TaskId,
				[](UWorld* W) -> FUWAgentResult
				{
					return FUWAgentResult::Ok(TEXT("Waiting for all enemies to be killed"));
				},
				[State](UWorld* W) -> bool
				{
					for (const TWeakObjectPtr<AActor>& WeakEnemy : State->Enemies)
					{
						AActor* Enemy = WeakEnemy.Get();
						if (Enemy && UUWAgentTarget::IsAlive(Enemy))
						{
							return false; // Still alive
						}
					}
					return true; // All dead
				},
				90.f
			);

			// Step 3: Collect and report results
			Runner->AddStep(TaskId,
				[WeakPlayer, State, TaskId](UWorld* W) -> FUWAgentResult
				{
					AActor* Player = WeakPlayer.Get();

					float FinalHealth = 0.f;
					if (Player)
					{
						UFunction* GetMetricFunc = Player->FindFunction(FName("GetMetricValue"));
						if (GetMetricFunc)
						{
							struct { FName MetricName; float ReturnValue; } Parms;
							Parms.MetricName = FName("Health");
							Parms.ReturnValue = 0.f;
							Player->ProcessEvent(GetMetricFunc, &Parms);
							FinalHealth = Parms.ReturnValue;
						}
					}

					float ElapsedSeconds = (float)(FDateTime::UtcNow() - State->StartTime).GetTotalSeconds();
					float DamageTaken = State->InitialHealth - FinalHealth;

					TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
					Report->SetStringField(TEXT("test"), TEXT("combat_basic"));
					Report->SetStringField(TEXT("result"), TEXT("pass"));
					Report->SetNumberField(TEXT("elapsed_seconds"), ElapsedSeconds);
					Report->SetNumberField(TEXT("enemies_killed"), State->Enemies.Num());
					Report->SetNumberField(TEXT("initial_health"), State->InitialHealth);
					Report->SetNumberField(TEXT("final_health"), FinalHealth);
					Report->SetNumberField(TEXT("damage_taken"), DamageTaken);

					FString JsonStr = BuildJsonReport(Report);
					return FUWAgentResult::Ok(
						FString::Printf(TEXT("Combat test complete: %.1fs, %.0f damage taken, %.0f health remaining"),
							ElapsedSeconds, DamageTaken, FinalHealth),
						JsonStr
					);
				},
				nullptr,
				5.f
			);

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("Combat test started: %s"), *TaskId),
				FString::Printf(TEXT("{\"task_id\":\"%s\"}"), *TaskId)
			);
		});
	}

	// =============================================
	// test.pickup_run — spawn pickups in a circle, player collects all
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("test.pickup_run");
		Schema.Category = TEXT("test");
		Schema.Description = TEXT("Spawn 10 pickups in a circle around the player. Player collects all. Reports time.");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			UUWAgentTaskRunner* Runner = GetTestTaskRunner(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			AActor* Player = UUWAgentTarget::Resolve(World, TEXT(""));
			if (!Player)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			FString TaskId = Runner->StartTask(TEXT("test.pickup_run"), 120.f);
			TWeakObjectPtr<AActor> WeakPlayer = Player;

			struct FPickupTestState
			{
				TArray<TWeakObjectPtr<AActor>> Pickups;
				FDateTime StartTime;
				int32 CollectedCount = 0;
			};
			TSharedPtr<FPickupTestState> State = MakeShared<FPickupTestState>();

			// Step 1: Spawn 10 pickups in a circle
			Runner->AddStep(TaskId,
				[WeakPlayer, State](UWorld* W) -> FUWAgentResult
				{
					AActor* Player = WeakPlayer.Get();
					if (!Player)
					{
						return FUWAgentResult::Fail(TEXT("Player destroyed"));
					}

					FVector PlayerLoc = Player->GetActorLocation();
					State->StartTime = FDateTime::UtcNow();

					for (int32 i = 0; i < 10; ++i)
					{
						float Angle = (float)i * (2.f * PI / 10.f);
						FVector SpawnLoc = PlayerLoc + FVector(
							FMath::Cos(Angle) * 800.f,
							FMath::Sin(Angle) * 800.f,
							50.f
						);

						AActor* Pickup = SpawnActorByClassPath(W, TEXT("/Script/UWObjects.UWPickup"), SpawnLoc);
						if (Pickup)
						{
							State->Pickups.Add(Pickup);
						}
					}

					if (State->Pickups.Num() == 0)
					{
						return FUWAgentResult::Fail(TEXT("Failed to spawn pickups. UWPickup class not found."));
					}

					return FUWAgentResult::Ok(FString::Printf(TEXT("Spawned %d pickups in circle"), State->Pickups.Num()));
				},
				nullptr,
				5.f
			);

			// Step 2: Wait until all pickups are collected
			Runner->AddStep(TaskId,
				[](UWorld* W) -> FUWAgentResult
				{
					return FUWAgentResult::Ok(TEXT("Waiting for all pickups to be collected"));
				},
				[State](UWorld* W) -> bool
				{
					int32 Collected = 0;
					for (const TWeakObjectPtr<AActor>& WeakPickup : State->Pickups)
					{
						AActor* Pickup = WeakPickup.Get();
						if (!Pickup || IsPickupCollected(Pickup))
						{
							Collected++;
						}
					}
					State->CollectedCount = Collected;
					return Collected >= State->Pickups.Num();
				},
				90.f
			);

			// Step 3: Report results
			Runner->AddStep(TaskId,
				[State](UWorld* W) -> FUWAgentResult
				{
					float ElapsedSeconds = (float)(FDateTime::UtcNow() - State->StartTime).GetTotalSeconds();

					TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
					Report->SetStringField(TEXT("test"), TEXT("pickup_run"));
					Report->SetStringField(TEXT("result"), TEXT("pass"));
					Report->SetNumberField(TEXT("elapsed_seconds"), ElapsedSeconds);
					Report->SetNumberField(TEXT("pickups_spawned"), State->Pickups.Num());
					Report->SetNumberField(TEXT("pickups_collected"), State->CollectedCount);

					FString JsonStr = BuildJsonReport(Report);
					return FUWAgentResult::Ok(
						FString::Printf(TEXT("Pickup run complete: %.1fs, %d/%d collected"),
							ElapsedSeconds, State->CollectedCount, State->Pickups.Num()),
						JsonStr
					);
				},
				nullptr,
				5.f
			);

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("Pickup run test started: %s"), *TaskId),
				FString::Printf(TEXT("{\"task_id\":\"%s\"}"), *TaskId)
			);
		});
	}

	// =============================================
	// test.signal_chain — spawn Switch->Door, test signal propagation
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("test.signal_chain");
		Schema.Category = TEXT("test");
		Schema.Description = TEXT("Spawn Switch connected to Door. Activate switch. Verify door opens. Reports pass/fail.");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			UUWAgentTaskRunner* Runner = GetTestTaskRunner(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			FString TaskId = Runner->StartTask(TEXT("test.signal_chain"), 30.f);

			struct FSignalTestState
			{
				TWeakObjectPtr<AActor> Switch;
				TWeakObjectPtr<AActor> Door;
			};
			TSharedPtr<FSignalTestState> State = MakeShared<FSignalTestState>();

			// Step 1: Spawn Switch at (0,0,50)
			Runner->AddStep(TaskId,
				[State](UWorld* W) -> FUWAgentResult
				{
					AActor* SwitchActor = SpawnActorByClassPath(W, TEXT("/Script/UWObjects.UWSwitch"), FVector(0.f, 0.f, 50.f));
					if (!SwitchActor)
					{
						return FUWAgentResult::Fail(TEXT("Failed to spawn UWSwitch"));
					}
					State->Switch = SwitchActor;
					return FUWAgentResult::Ok(FString::Printf(TEXT("Spawned Switch: %s"), *SwitchActor->GetName()));
				},
				nullptr,
				5.f
			);

			// Step 2: Spawn Door at (500,0,50)
			Runner->AddStep(TaskId,
				[State](UWorld* W) -> FUWAgentResult
				{
					AActor* DoorActor = SpawnActorByClassPath(W, TEXT("/Script/UWObjects.UWDoor"), FVector(500.f, 0.f, 50.f));
					if (!DoorActor)
					{
						return FUWAgentResult::Fail(TEXT("Failed to spawn UWDoor"));
					}
					State->Door = DoorActor;
					return FUWAgentResult::Ok(FString::Printf(TEXT("Spawned Door: %s"), *DoorActor->GetName()));
				},
				nullptr,
				5.f
			);

			// Step 3: Connect Switch -> Door
			Runner->AddStep(TaskId,
				[State](UWorld* W) -> FUWAgentResult
				{
					AActor* SwitchActor = State->Switch.Get();
					AActor* DoorActor = State->Door.Get();
					if (!SwitchActor || !DoorActor)
					{
						return FUWAgentResult::Fail(TEXT("Switch or Door was destroyed"));
					}

					bool bConnected = ConnectPrimitives(SwitchActor, DoorActor);
					if (!bConnected)
					{
						return FUWAgentResult::Fail(TEXT("Failed to connect Switch -> Door"));
					}
					return FUWAgentResult::Ok(TEXT("Connected Switch -> Door"));
				},
				nullptr,
				5.f
			);

			// Step 4: Activate the Switch
			Runner->AddStep(TaskId,
				[State](UWorld* W) -> FUWAgentResult
				{
					AActor* SwitchActor = State->Switch.Get();
					if (!SwitchActor)
					{
						return FUWAgentResult::Fail(TEXT("Switch was destroyed"));
					}

					bool bActivated = SendSignalToPrimitive(SwitchActor, TEXT("Activated"));
					if (!bActivated)
					{
						return FUWAgentResult::Fail(TEXT("Failed to activate Switch"));
					}
					return FUWAgentResult::Ok(TEXT("Switch activated"));
				},
				nullptr,
				5.f
			);

			// Step 5: Wait 1 second for signal propagation
			TSharedPtr<float> SignalWaitTimer = MakeShared<float>(0.f);
			Runner->AddStep(TaskId,
				[](UWorld* W) -> FUWAgentResult
				{
					return FUWAgentResult::Ok(TEXT("Waiting for signal propagation"));
				},
				[SignalWaitTimer](UWorld* W) -> bool
				{
					*SignalWaitTimer += W->GetDeltaSeconds();
					return *SignalWaitTimer >= 1.0f;
				},
				5.f
			);

			// Step 6: Check Door state
			Runner->AddStep(TaskId,
				[State](UWorld* W) -> FUWAgentResult
				{
					AActor* DoorActor = State->Door.Get();
					if (!DoorActor)
					{
						return FUWAgentResult::Fail(TEXT("Door was destroyed"));
					}

					bool bDoorOpen = IsDoorOpen(DoorActor);

					TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
					Report->SetStringField(TEXT("test"), TEXT("signal_chain"));
					Report->SetStringField(TEXT("result"), bDoorOpen ? TEXT("pass") : TEXT("fail"));
					Report->SetBoolField(TEXT("door_opened"), bDoorOpen);
					Report->SetStringField(TEXT("switch"), State->Switch.IsValid() ? State->Switch->GetName() : TEXT("destroyed"));
					Report->SetStringField(TEXT("door"), DoorActor->GetName());

					FString JsonStr = BuildJsonReport(Report);

					if (bDoorOpen)
					{
						return FUWAgentResult::Ok(TEXT("PASS: Door opened after Switch activation"), JsonStr);
					}
					else
					{
						return FUWAgentResult::Fail(FString::Printf(TEXT("FAIL: Door did not open after Switch activation")));
					}
				},
				nullptr,
				5.f
			);

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("Signal chain test started: %s"), *TaskId),
				FString::Printf(TEXT("{\"task_id\":\"%s\"}"), *TaskId)
			);
		});
	}

	// =============================================
	// test.survival_wave — wave-based enemy survival test
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("test.survival_wave");
		Schema.Category = TEXT("test");
		Schema.Description = TEXT("Spawn waves of enemies. Player fights to survive. Reports stats per wave.");
		Schema.Params.Add(MakeTestParam(TEXT("wave_count"), TEXT("int"), TEXT("Number of waves"), false, TEXT("3")));
		Schema.Params.Add(MakeTestParam(TEXT("enemies_per_wave"), TEXT("int"), TEXT("Enemies per wave"), false, TEXT("5")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			UUWAgentTaskRunner* Runner = GetTestTaskRunner(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			AActor* Player = UUWAgentTarget::Resolve(World, TEXT(""));
			if (!Player)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			int32 WaveCount = Params.GetInt(TEXT("wave_count"), 3);
			int32 EnemiesPerWave = Params.GetInt(TEXT("enemies_per_wave"), 5);
			float TaskTimeout = (float)(WaveCount * EnemiesPerWave * 20 + 30);

			FString TaskId = Runner->StartTask(TEXT("test.survival_wave"), TaskTimeout);
			TWeakObjectPtr<AActor> WeakPlayer = Player;

			struct FSurvivalTestState
			{
				int32 TotalWaves;
				int32 EnemiesPerWave;
				int32 CurrentWave = 0;
				float InitialHealth = 100.f;
				FDateTime StartTime;
				TArray<TWeakObjectPtr<AActor>> CurrentEnemies;
				TArray<TSharedPtr<FJsonObject>> WaveResults;
				int32 TotalKills = 0;
			};
			TSharedPtr<FSurvivalTestState> State = MakeShared<FSurvivalTestState>();
			State->TotalWaves = WaveCount;
			State->EnemiesPerWave = EnemiesPerWave;

			// Step 1: Record initial state
			Runner->AddStep(TaskId,
				[WeakPlayer, State](UWorld* W) -> FUWAgentResult
				{
					AActor* Player = WeakPlayer.Get();
					if (!Player)
					{
						return FUWAgentResult::Fail(TEXT("Player destroyed"));
					}

					UFunction* GetMetricFunc = Player->FindFunction(FName("GetMetricValue"));
					if (GetMetricFunc)
					{
						struct { FName MetricName; float ReturnValue; } Parms;
						Parms.MetricName = FName("Health");
						Parms.ReturnValue = 100.f;
						Player->ProcessEvent(GetMetricFunc, &Parms);
						State->InitialHealth = Parms.ReturnValue;
					}
					State->StartTime = FDateTime::UtcNow();

					return FUWAgentResult::Ok(TEXT("Survival test initialized"));
				},
				nullptr,
				5.f
			);

			// Step 2: Wave loop — spawn and fight
			Runner->AddStep(TaskId,
				[WeakPlayer, State](UWorld* W) -> FUWAgentResult
				{
					return FUWAgentResult::Ok(TEXT("Starting waves"));
				},
				[WeakPlayer, State](UWorld* W) -> bool
				{
					AActor* Player = WeakPlayer.Get();
					if (!Player || !UUWAgentTarget::IsAlive(Player))
					{
						return true; // Player dead, test ends
					}

					// Check if current wave enemies are all dead
					bool bAllDead = true;
					for (const TWeakObjectPtr<AActor>& WeakEnemy : State->CurrentEnemies)
					{
						AActor* Enemy = WeakEnemy.Get();
						if (Enemy && UUWAgentTarget::IsAlive(Enemy))
						{
							bAllDead = false;
							break;
						}
					}

					if (!bAllDead && State->CurrentWave > 0)
					{
						return false; // Still fighting current wave
					}

					// Record results for completed wave (if not first wave)
					if (State->CurrentWave > 0 && bAllDead)
					{
						State->TotalKills += State->CurrentEnemies.Num();

						TSharedPtr<FJsonObject> WaveResult = MakeShared<FJsonObject>();
						WaveResult->SetNumberField(TEXT("wave"), State->CurrentWave);
						WaveResult->SetNumberField(TEXT("enemies_killed"), State->CurrentEnemies.Num());
						State->WaveResults.Add(WaveResult);
					}

					// Check if all waves complete
					if (State->CurrentWave >= State->TotalWaves)
					{
						return true;
					}

					// Spawn next wave
					State->CurrentWave++;
					State->CurrentEnemies.Empty();
					FVector PlayerLoc = Player->GetActorLocation();

					static const TCHAR* EnemyClassPaths[] = {
						TEXT("/Script/UWCharacter.UWCharacter"),
						TEXT("/Script/UWAI.UWAICharacter"),
						TEXT("/Script/Engine.Character")
					};

					UClass* EnemyClass = nullptr;
					for (const TCHAR* Path : EnemyClassPaths)
					{
						EnemyClass = FindObject<UClass>(nullptr, Path);
						if (!EnemyClass)
						{
							EnemyClass = LoadClass<AActor>(nullptr, Path);
						}
						if (EnemyClass) break;
					}

					for (int32 i = 0; i < State->EnemiesPerWave; ++i)
					{
						float Angle = (float)i * (2.f * PI / (float)State->EnemiesPerWave);
						float SpawnRadius = 1200.f + (float)State->CurrentWave * 200.f;
						FVector SpawnLoc = PlayerLoc + FVector(
							FMath::Cos(Angle) * SpawnRadius,
							FMath::Sin(Angle) * SpawnRadius,
							0.f
						);

						AActor* Enemy = nullptr;
						if (EnemyClass)
						{
							FActorSpawnParameters SpawnParams;
							SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
							Enemy = W->SpawnActor(EnemyClass, &SpawnLoc, nullptr, SpawnParams);
						}

						if (Enemy)
						{
							State->CurrentEnemies.Add(Enemy);
						}
					}

					return false;
				},
				TaskTimeout
			);

			// Step 3: Final report
			Runner->AddStep(TaskId,
				[WeakPlayer, State](UWorld* W) -> FUWAgentResult
				{
					AActor* Player = WeakPlayer.Get();
					float FinalHealth = 0.f;
					bool bPlayerSurvived = false;

					if (Player && UUWAgentTarget::IsAlive(Player))
					{
						bPlayerSurvived = true;
						UFunction* GetMetricFunc = Player->FindFunction(FName("GetMetricValue"));
						if (GetMetricFunc)
						{
							struct { FName MetricName; float ReturnValue; } Parms;
							Parms.MetricName = FName("Health");
							Parms.ReturnValue = 0.f;
							Player->ProcessEvent(GetMetricFunc, &Parms);
							FinalHealth = Parms.ReturnValue;
						}
					}

					float ElapsedSeconds = (float)(FDateTime::UtcNow() - State->StartTime).GetTotalSeconds();

					TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
					Report->SetStringField(TEXT("test"), TEXT("survival_wave"));
					Report->SetStringField(TEXT("result"), bPlayerSurvived ? TEXT("pass") : TEXT("fail"));
					Report->SetNumberField(TEXT("elapsed_seconds"), ElapsedSeconds);
					Report->SetNumberField(TEXT("waves_completed"), State->CurrentWave);
					Report->SetNumberField(TEXT("total_waves"), State->TotalWaves);
					Report->SetNumberField(TEXT("total_kills"), State->TotalKills);
					Report->SetNumberField(TEXT("initial_health"), State->InitialHealth);
					Report->SetNumberField(TEXT("final_health"), FinalHealth);
					Report->SetBoolField(TEXT("player_survived"), bPlayerSurvived);

					TArray<TSharedPtr<FJsonValue>> WaveArray;
					for (const auto& WR : State->WaveResults)
					{
						WaveArray.Add(MakeShared<FJsonValueObject>(WR));
					}
					Report->SetArrayField(TEXT("waves"), WaveArray);

					FString JsonStr = BuildJsonReport(Report);
					return FUWAgentResult::Ok(
						FString::Printf(TEXT("Survival test: %s, %d/%d waves, %d kills, %.1fs"),
							bPlayerSurvived ? TEXT("SURVIVED") : TEXT("DIED"),
							State->CurrentWave, State->TotalWaves,
							State->TotalKills, ElapsedSeconds),
						JsonStr
					);
				},
				nullptr,
				5.f
			);

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("Survival wave test started: %s (%d waves, %d per wave)"), *TaskId, WaveCount, EnemiesPerWave),
				FString::Printf(TEXT("{\"task_id\":\"%s\",\"waves\":%d,\"enemies_per_wave\":%d}"), *TaskId, WaveCount, EnemiesPerWave)
			);
		});
	}

	// =============================================
	// test.navigation_path — player navigates between two points
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("test.navigation_path");
		Schema.Category = TEXT("test");
		Schema.Description = TEXT("Player navigates from start to end point. Reports distance, time, success.");
		Schema.Params.Add(MakeTestParam(TEXT("start_x"), TEXT("float"), TEXT("Start X")));
		Schema.Params.Add(MakeTestParam(TEXT("start_y"), TEXT("float"), TEXT("Start Y")));
		Schema.Params.Add(MakeTestParam(TEXT("start_z"), TEXT("float"), TEXT("Start Z")));
		Schema.Params.Add(MakeTestParam(TEXT("end_x"), TEXT("float"), TEXT("End X")));
		Schema.Params.Add(MakeTestParam(TEXT("end_y"), TEXT("float"), TEXT("End Y")));
		Schema.Params.Add(MakeTestParam(TEXT("end_z"), TEXT("float"), TEXT("End Z")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			UUWAgentTaskRunner* Runner = GetTestTaskRunner(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			AActor* Player = UUWAgentTarget::Resolve(World, TEXT(""));
			if (!Player)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			FVector Start(Params.GetFloat(TEXT("start_x")), Params.GetFloat(TEXT("start_y")), Params.GetFloat(TEXT("start_z")));
			FVector End(Params.GetFloat(TEXT("end_x")), Params.GetFloat(TEXT("end_y")), Params.GetFloat(TEXT("end_z")));

			FString TaskId = Runner->StartTask(TEXT("test.navigation_path"), 60.f);
			TWeakObjectPtr<AActor> WeakPlayer = Player;

			struct FNavTestState
			{
				FVector StartPos;
				FVector EndPos;
				FDateTime StartTime;
				float PathDistance = 0.f;
				FVector LastPosition = FVector::ZeroVector;
				float TotalDistanceTraveled = 0.f;
			};
			TSharedPtr<FNavTestState> State = MakeShared<FNavTestState>();
			State->StartPos = Start;
			State->EndPos = End;
			State->PathDistance = FVector::Dist(Start, End);

			// Step 1: Teleport to start
			Runner->AddStep(TaskId,
				[WeakPlayer, State](UWorld* W) -> FUWAgentResult
				{
					AActor* Player = WeakPlayer.Get();
					if (!Player)
					{
						return FUWAgentResult::Fail(TEXT("Player destroyed"));
					}
					Player->SetActorLocation(State->StartPos);
					State->LastPosition = State->StartPos;
					State->StartTime = FDateTime::UtcNow();
					return FUWAgentResult::Ok(TEXT("Teleported to start"));
				},
				nullptr,
				5.f
			);

			// Step 2: Navigate to end
			Runner->AddStep(TaskId,
				[WeakPlayer, State](UWorld* W) -> FUWAgentResult
				{
					AActor* Player = WeakPlayer.Get();
					if (!Player)
					{
						return FUWAgentResult::Fail(TEXT("Player destroyed"));
					}
					MovePlayerToLocation(W, Player, State->EndPos);
					return FUWAgentResult::Ok(TEXT("Moving to destination"));
				},
				[WeakPlayer, State](UWorld* W) -> bool
				{
					AActor* Player = WeakPlayer.Get();
					if (!Player)
					{
						return true;
					}

					// Track distance traveled
					FVector CurrentPos = Player->GetActorLocation();
					State->TotalDistanceTraveled += FVector::Dist(State->LastPosition, CurrentPos);
					State->LastPosition = CurrentPos;

					return FVector::Dist(CurrentPos, State->EndPos) <= 150.f;
				},
				45.f
			);

			// Step 3: Report
			Runner->AddStep(TaskId,
				[WeakPlayer, State](UWorld* W) -> FUWAgentResult
				{
					float ElapsedSeconds = (float)(FDateTime::UtcNow() - State->StartTime).GetTotalSeconds();
					bool bReached = false;

					AActor* Player = WeakPlayer.Get();
					if (Player)
					{
						bReached = FVector::Dist(Player->GetActorLocation(), State->EndPos) <= 150.f;
					}

					TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
					Report->SetStringField(TEXT("test"), TEXT("navigation_path"));
					Report->SetStringField(TEXT("result"), bReached ? TEXT("pass") : TEXT("fail"));
					Report->SetNumberField(TEXT("elapsed_seconds"), ElapsedSeconds);
					Report->SetNumberField(TEXT("straight_line_distance"), State->PathDistance);
					Report->SetNumberField(TEXT("actual_distance_traveled"), State->TotalDistanceTraveled);
					Report->SetNumberField(TEXT("efficiency"), State->PathDistance > 0.f ?
						(State->PathDistance / FMath::Max(State->TotalDistanceTraveled, 1.f)) : 0.f);
					Report->SetBoolField(TEXT("reached_destination"), bReached);

					FString JsonStr = BuildJsonReport(Report);
					return FUWAgentResult::Ok(
						FString::Printf(TEXT("Navigation test: %s, %.1fs, %.0f/%.0f distance (%.0f%% efficiency)"),
							bReached ? TEXT("PASS") : TEXT("FAIL"),
							ElapsedSeconds,
							State->TotalDistanceTraveled, State->PathDistance,
							State->PathDistance > 0.f ? (State->PathDistance / FMath::Max(State->TotalDistanceTraveled, 1.f) * 100.f) : 0.f),
						JsonStr
					);
				},
				nullptr,
				5.f
			);

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("Navigation test started: %s (%.0f units)"), *TaskId, FVector::Dist(Start, End)),
				FString::Printf(TEXT("{\"task_id\":\"%s\"}"), *TaskId)
			);
		});
	}

	// =============================================
	// test.widget_verify — open each UW widget and verify activation
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("test.widget_verify");
		Schema.Category = TEXT("test");
		Schema.Description = TEXT("Open each UW widget, verify it activates, close it. Reports pass/fail per widget.");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			UUWAgentTaskRunner* Runner = GetTestTaskRunner(World);
			if (!Runner)
			{
				return FUWAgentResult::Fail(TEXT("TaskRunner not available"));
			}

			AActor* Player = UUWAgentTarget::Resolve(World, TEXT(""));
			if (!Player)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			FString TaskId = Runner->StartTask(TEXT("test.widget_verify"), 30.f);
			TWeakObjectPtr<AActor> WeakPlayer = Player;

			struct FWidgetTestState
			{
				TArray<FString> WidgetClassNames;
				TArray<TSharedPtr<FJsonObject>> Results;
				int32 PassCount = 0;
				int32 FailCount = 0;
			};
			TSharedPtr<FWidgetTestState> State = MakeShared<FWidgetTestState>();

			// Step 1: Discover and test widgets
			Runner->AddStep(TaskId,
				[WeakPlayer, State](UWorld* W) -> FUWAgentResult
				{
					AActor* Player = WeakPlayer.Get();
					if (!Player)
					{
						return FUWAgentResult::Fail(TEXT("Player destroyed"));
					}

					// Find widget component classes via reflection
					// Look for UW HUD/widget subsystems
					APlayerController* PC = Cast<APlayerController>(Cast<APawn>(Player)->GetController());
					if (!PC)
					{
						return FUWAgentResult::Fail(TEXT("No player controller"));
					}

					// Test known widget class paths
					static const TCHAR* WidgetPaths[] = {
						TEXT("/Script/UWCommonUI.UWHUDWidget"),
						TEXT("/Script/UWCommonUI.UWScoreboardWidget"),
						TEXT("/Script/UWCommonUI.UWInventoryWidget"),
						TEXT("/Script/UWCommonUI.UWMinimapWidget"),
						TEXT("/Script/UWCommonUI.UWChatWidget"),
						TEXT("/Script/UWCommonUI.UWQuestTrackerWidget"),
						TEXT("/Script/UWCommonUI.UWSettingsWidget"),
					};

					for (const TCHAR* WidgetPath : WidgetPaths)
					{
						FString ShortName = FString(WidgetPath);
						int32 DotIdx;
						if (ShortName.FindLastChar(TEXT('.'), DotIdx))
						{
							ShortName = ShortName.Mid(DotIdx + 1);
						}

						UClass* WidgetClass = FindObject<UClass>(nullptr, WidgetPath);
						if (!WidgetClass)
						{
							WidgetClass = LoadClass<UUserWidget>(nullptr, WidgetPath);
						}

						TSharedPtr<FJsonObject> WidgetResult = MakeShared<FJsonObject>();
						WidgetResult->SetStringField(TEXT("widget"), ShortName);

						if (WidgetClass)
						{
							// Create widget, check visibility, destroy
							UUserWidget* Widget = CreateWidget<UUserWidget>(PC, WidgetClass);
							if (Widget)
							{
								Widget->AddToViewport();
								bool bVisible = Widget->IsInViewport();
								Widget->RemoveFromParent();

								WidgetResult->SetBoolField(TEXT("created"), true);
								WidgetResult->SetBoolField(TEXT("visible"), bVisible);
								WidgetResult->SetStringField(TEXT("result"), bVisible ? TEXT("pass") : TEXT("fail"));
								if (bVisible) State->PassCount++; else State->FailCount++;
							}
							else
							{
								WidgetResult->SetBoolField(TEXT("created"), false);
								WidgetResult->SetStringField(TEXT("result"), TEXT("fail"));
								State->FailCount++;
							}
						}
						else
						{
							WidgetResult->SetBoolField(TEXT("class_found"), false);
							WidgetResult->SetStringField(TEXT("result"), TEXT("skip"));
						}

						State->Results.Add(WidgetResult);
					}

					TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
					Report->SetStringField(TEXT("test"), TEXT("widget_verify"));
					Report->SetStringField(TEXT("result"), State->FailCount == 0 ? TEXT("pass") : TEXT("partial"));
					Report->SetNumberField(TEXT("pass_count"), State->PassCount);
					Report->SetNumberField(TEXT("fail_count"), State->FailCount);
					Report->SetNumberField(TEXT("total_tested"), State->Results.Num());

					TArray<TSharedPtr<FJsonValue>> WidgetArray;
					for (const auto& WR : State->Results)
					{
						WidgetArray.Add(MakeShared<FJsonValueObject>(WR));
					}
					Report->SetArrayField(TEXT("widgets"), WidgetArray);

					FString JsonStr = BuildJsonReport(Report);
					return FUWAgentResult::Ok(
						FString::Printf(TEXT("Widget test: %d pass, %d fail, %d total"),
							State->PassCount, State->FailCount, State->Results.Num()),
						JsonStr
					);
				},
				nullptr,
				15.f
			);

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("Widget verify test started: %s"), *TaskId),
				FString::Printf(TEXT("{\"task_id\":\"%s\"}"), *TaskId)
			);
		});
	}

	UE_LOG(LogTemp, Log, TEXT("[UWAgentControl] Registered 6 testing commands"));
}
