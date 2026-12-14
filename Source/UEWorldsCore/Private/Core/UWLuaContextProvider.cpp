// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWLuaContextProvider.h"
#include "Core/IUWLuaExtension.h"
#include "Core/UWLuaExtensionRegistry.h"
#include "Core/UWScriptingSubsystem.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"
#include "Primitives/UWPrimitive.h"

FString UUWLuaContextProvider::CollectFullContext() const
{
	FString Context;
	Context.Reserve(4096);

	Context += TEXT("=== WORLD CONTEXT ===\n\n");
	const FString StyleSection = CollectStyleBible();
	if (!StyleSection.IsEmpty())
	{
		Context += StyleSection;
		Context += TEXT("\n");
	}
	Context += CollectSceneOverview();
	Context += TEXT("\n");
	Context += CollectNearbyActors(DefaultNearbyRadius, DefaultMaxNearbyActors);
	Context += TEXT("\n");
	Context += CollectConnections();
	Context += TEXT("\n");
	Context += CollectAvailableClasses();
	Context += TEXT("\n");
	Context += GetAPIReference();

	return Context;
}

FString UUWLuaContextProvider::CollectSceneOverview() const
{
	FString Result;
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World) return TEXT("-- No world loaded\n");

	Result += TEXT("## Scene Overview\n");

	// Map name
	Result += FString::Printf(TEXT("Map: %s\n"), *World->GetMapName());

	// Game mode
	if (AGameModeBase* GM = World->GetAuthGameMode())
	{
		Result += FString::Printf(TEXT("GameMode: %s\n"), *GM->GetClass()->GetName());
	}

	// Player count
	if (AGameStateBase* GS = World->GetGameState())
	{
		Result += FString::Printf(TEXT("Players: %d\n"), GS->PlayerArray.Num());
	}

	// Time
	Result += FString::Printf(TEXT("WorldTime: %.1fs\n"), World->GetTimeSeconds());

	// Actor count by class category
	TMap<FString, int32> ClassCounts;
	int32 TotalActors = 0;
	int32 PrimitiveCount = 0;

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		TotalActors++;

		FString ClassName = Actor->GetClass()->GetName();

		// Categorize
		if (ClassName.StartsWith(TEXT("UW")))
		{
			ClassCounts.FindOrAdd(ClassName)++;
			if (Actor->IsA<AUWPrimitive>())
			{
				PrimitiveCount++;
			}
		}
	}

	Result += FString::Printf(TEXT("TotalActors: %d (UW primitives: %d)\n"), TotalActors, PrimitiveCount);

	// Top classes
	if (ClassCounts.Num() > 0)
	{
		Result += TEXT("UW actors by type:\n");
		// Sort by count
		ClassCounts.ValueSort([](int32 A, int32 B) { return A > B; });
		int32 Shown = 0;
		for (const auto& Pair : ClassCounts)
		{
			Result += FString::Printf(TEXT("  %s: %d\n"), *Pair.Key, Pair.Value);
			if (++Shown >= 15) break;
		}
	}

	// Camera
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
			FRotator CamRot = PC->PlayerCameraManager->GetCameraRotation();
			Result += FString::Printf(TEXT("Camera: loc=(%.0f, %.0f, %.0f) rot=(%.0f, %.0f, %.0f)\n"),
				CamLoc.X, CamLoc.Y, CamLoc.Z, CamRot.Pitch, CamRot.Yaw, CamRot.Roll);
		}
	}

	return Result;
}

FString UUWLuaContextProvider::CollectNearbyActors(float Radius, int32 MaxActors) const
{
	FString Result;
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World) return TEXT("");

	FVector CamLoc = FVector::ZeroVector;
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			CamLoc = PC->PlayerCameraManager->GetCameraLocation();
		}
	}

	// Collect nearby UW actors
	struct FNearbyActor
	{
		FString Name;
		FString Class;
		FVector Location;
		float Distance;
	};
	TArray<FNearbyActor> NearbyActors;

	float RadiusSq = Radius * Radius;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		FString ClassName = Actor->GetClass()->GetName();
		if (!ClassName.StartsWith(TEXT("UW"))) continue;

		float DistSq = FVector::DistSquared(Actor->GetActorLocation(), CamLoc);
		if (DistSq <= RadiusSq)
		{
			FNearbyActor Entry;
			Entry.Name = Actor->GetName();
			Entry.Class = ClassName;
			Entry.Location = Actor->GetActorLocation();
			Entry.Distance = FMath::Sqrt(DistSq);
			NearbyActors.Add(Entry);
		}
	}

	// Sort by distance
	NearbyActors.Sort([](const FNearbyActor& A, const FNearbyActor& B) { return A.Distance < B.Distance; });

	Result += FString::Printf(TEXT("## Nearby Actors (within %.0f units, %d found)\n"), Radius, NearbyActors.Num());

	int32 Shown = 0;
	for (const FNearbyActor& A : NearbyActors)
	{
		Result += FString::Printf(TEXT("  %s (%s) at (%.0f, %.0f, %.0f) dist=%.0f\n"),
			*A.Name, *A.Class, A.Location.X, A.Location.Y, A.Location.Z, A.Distance);

		// For primitives, show key properties
		if (AActor* Actor = FindObject<AActor>(World->GetCurrentLevel(), *A.Name))
		{
			if (AUWPrimitive* Prim = Cast<AUWPrimitive>(Actor))
			{
				// Show connected primitives count
				if (FProperty* ConnProp = Prim->GetClass()->FindPropertyByName(TEXT("ConnectedPrimitives")))
				{
					// Just note it has connections
					Result += TEXT("    → has signal connections\n");
				}
			}
		}

		if (++Shown >= MaxActors) break;
	}

	return Result;
}

FString UUWLuaContextProvider::CollectAvailableClasses() const
{
	FString Result;
	Result += TEXT("## Spawnable Classes\n");

	// Key primitive classes with their primary properties
	struct FClassInfo { const TCHAR* Path; const TCHAR* Props; };
	static const FClassInfo PrimitiveClasses[] = {
		{TEXT("UWSwitch"), TEXT("SwitchType(Toggle/Momentary/OneShot), Cooldown")},
		{TEXT("UWDoor"), TEXT("DoorType(Swing/Slide/Double), bLocked, OpenTime, bAutoClose")},
		{TEXT("UWPressurePlate"), TEXT("RequiredWeight, ActivationDelay")},
		{TEXT("UWPlatform"), TEXT("MovementMode(Loop/PingPong/OneShot/Triggered), MoveSpeed, Waypoints[]")},
		{TEXT("UWFallingPlatform"), TEXT("FallDelay, FallSpeed, bResetAfterFall")},
		{TEXT("UWTeleporter"), TEXT("LinkedTeleporter, TeleportMode(Instant/Fade/Portal), Cooldown")},
		{TEXT("UWBouncePad"), TEXT("LaunchVelocity, bOverrideVelocity")},
		{TEXT("UWSpawner"), TEXT("SpawnMode(Once/Continuous/Wave/Triggered), MaxAlive, WaveDelay")},
		{TEXT("UWPickup"), TEXT("PickupType(Consumable/Key/Collectible/Equipment), ItemID, bRespawns")},
		{TEXT("UWLogicGate"), TEXT("GateType(AND/OR/NOT/XOR/NAND/NOR)")},
		{TEXT("UWCounter"), TEXT("TargetCount, bCountDown")},
		{TEXT("UWGameTimer"), TEXT("TimerMode(Countdown/Repeating/Stopwatch), Duration")},
		{TEXT("UWLaserEmitter"), TEXT("MaxBeamLength, DamagePerSecond, BeamColor")},
		{TEXT("UWDestructibleObject"), TEXT("Health threshold")},
		{TEXT("UWEffectVolume"), TEXT("DamagePerSecond, EffectTag")},
		{TEXT("UWZone"), TEXT("Trigger volume for KotH/areas")},
		{TEXT("UWCheckpoint"), TEXT("Race checkpoint")},
		{TEXT("UWGoalVolume"), TEXT("Win condition zone")},
		{TEXT("UWSequenceLock"), TEXT("Puzzle sequence validation")},
		{TEXT("UWConveyorBelt"), TEXT("Direction, Speed")},
		{TEXT("UWMovableBlock"), TEXT("Physics pushable block")},
		{TEXT("UWBall"), TEXT("Physics ball for sports/puzzles")},
		{TEXT("UWSeatableObject"), TEXT("Sitting interaction")},
		{TEXT("UWCinematicTrigger"), TEXT("Triggers cutscene")},
		{TEXT("UWPatrolPath"), TEXT("AI waypoint path")},
	};

	Result += TEXT("Use /Script/UWObjects.<ClassName> — auto-resolves to Blueprint with meshes.\n\n");
	for (const auto& CI : PrimitiveClasses)
	{
		Result += FString::Printf(TEXT("  uw.spawn(\"/Script/UWObjects.%s\", x, y, z) — %s\n"), CI.Path, CI.Props);
	}

	Result += TEXT("\nSignal wiring: uw.connect(source_id, target_id)\n");
	Result += TEXT("Common patterns: Switch→Door, PressurePlate→Platform, Counter←Pickup, Timer→Spawner\n");

	return Result;
}

FString UUWLuaContextProvider::CollectConnections() const
{
	FString Result;
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World) return TEXT("");

	Result += TEXT("## Signal Connections\n");

	int32 ConnectionCount = 0;
	for (TActorIterator<AUWPrimitive> It(World); It; ++It)
	{
		AUWPrimitive* Prim = *It;
		// Access ConnectedPrimitives directly — it's a TArray<TObjectPtr<AUWPrimitive>>
		for (const AUWPrimitive* Target : Prim->ConnectedPrimitives)
		{
			if (Target)
			{
				Result += FString::Printf(TEXT("  %s → %s\n"), *Prim->GetName(), *Target->GetName());
				ConnectionCount++;
			}
		}
	}

	if (ConnectionCount == 0)
	{
		Result += TEXT("  (no connections)\n");
	}

	return Result;
}

FString UUWLuaContextProvider::GetAPIReference()
{
	FString Reference = TEXT(
		"## Lua API Quick Reference (uw.*)\n"
		"-- Spawn/Modify\n"
		"  id = uw.spawn(classPath, x, y, z)\n"
		"  uw.destroy(id), uw.move(id,x,y,z), uw.rotate(id,p,y,r), uw.scale(id,sx,sy,sz)\n"
		"  uw.set_property(id, key, value), val = uw.get_property(id, key)\n"
		"-- Signals\n"
		"  uw.connect(src,tgt), uw.disconnect(src,tgt), uw.signal(tgt,name,val?)\n"
		"-- Queries\n"
		"  ids = uw.get_actors(classFilter?), ids = uw.get_actors_in_radius(x,y,z,r)\n"
		"  id = uw.find_actor(nameSubstr), cls = uw.get_actor_class(id)\n"
		"  x,y,z = uw.get_location(id), p,y,r = uw.get_rotation(id)\n"
		"-- Context\n"
		"  x,y,z = uw.get_camera_location(), p,y,r = uw.get_camera_rotation()\n"
		"  n = uw.get_player_count(), t = uw.get_time()\n"
		"-- State\n"
		"  uw.set_variable(k,v), v = uw.get_variable(k,default?)\n"
		"-- Assets\n"
		"  classes = uw.get_spawnable_classes()\n"
		"  props = uw.get_class_properties(classPath)\n"
		"  meshes = uw.find_assets(query, max?)\n"
		"-- Other\n"
		"  uw.undo(), uw.redo(), uw.progress(msg), uw.log(msg), uw.warn(msg)\n"
		"  uw.seed(intSeed), n = uw.random(min,max)\n"
	);

	// Plugin tables. Without this the model is told about 33 functions and never hears that
	// uw.life exists, which makes the whole authoring surface unreachable from the AI Editor
	// no matter how well it works.
	for (const IUWLuaExtension* Extension : FUWLuaExtensionRegistry::Get())
	{
		if (Extension == nullptr)
		{
			continue;
		}

		Reference += FString::Printf(TEXT("-- uw.%s\n"), *Extension->GetTableName());
		for (const FString& Line : Extension->GetApiReferenceLines())
		{
			Reference += Line;
			Reference += TEXT("\n");
		}
	}

	return Reference;
}
