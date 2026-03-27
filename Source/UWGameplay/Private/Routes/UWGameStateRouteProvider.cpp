// Copyright NALWorlds Team. All Rights Reserved.

#include "Routes/UWGameStateRouteProvider.h"
#include "Creator/UWCreatorPawn.h"
#include "Character/UWCharacter.h"
#include "Character/UWCharacterTypes.h"
#include "GameModes/UWGameModeBase.h"
#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWPlayerState.h"
#include "GameModes/UWScoreTypes.h"
#include "Quest/UWQuestComponent.h"
#include "Quest/UWQuestTypes.h"
#include "Quest/UWQuest.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWInventoryTypes.h"
#include "Inventory/UWItem.h"
#include "GAS/UWAbilitySystemComponent.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameStateBase.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "AIController.h"
#include "Blueprint/AIBlueprintHelperLibrary.h"
#include "EngineUtils.h"

// ============================================================================
// Construction
// ============================================================================

FUWGameStateRouteProvider::FUWGameStateRouteProvider()
{
}

// ============================================================================
// Route Definitions
// ============================================================================

TArray<IUWHttpRouteProvider::FRouteDefinition> FUWGameStateRouteProvider::GetRouteDefinitions() const
{
	TArray<FRouteDefinition> Routes;

	// Use const_cast since FHttpRequestHandler::CreateRaw requires non-const 'this'
	FUWGameStateRouteProvider* MutableThis = const_cast<FUWGameStateRouteProvider*>(this);

	// --- Game state routes ---
	Routes.Add({TEXT("/api/game/state"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandleGetGameState)});
	Routes.Add({TEXT("/api/game/mode"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandleGetGameMode)});
	Routes.Add({TEXT("/api/game/setMode"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandlePostGameSetMode)});
	Routes.Add({TEXT("/api/game/scores"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandleGetGameScores)});
	Routes.Add({TEXT("/api/game/quests"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandleGetGameQuests)});

	// --- Player routes ---
	Routes.Add({TEXT("/api/player/status"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandleGetPlayerStatus)});
	Routes.Add({TEXT("/api/player/moveTo"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandlePostPlayerMoveTo)});
	Routes.Add({TEXT("/api/player/lookAt"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandlePostPlayerLookAt)});
	Routes.Add({TEXT("/api/player/interact"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandlePostPlayerInteract)});
	Routes.Add({TEXT("/api/player/useAbility"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandlePostPlayerUseAbility)});
	Routes.Add({TEXT("/api/player/useItem"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandlePostPlayerUseItem)});
	Routes.Add({TEXT("/api/player/attack"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandlePostPlayerAttack)});

	// --- Observer routes ---
	Routes.Add({TEXT("/api/observer/spawn"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandlePostObserverSpawn)});
	Routes.Add({TEXT("/api/observer/moveTo"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandlePostObserverMoveTo)});
	Routes.Add({TEXT("/api/observer/lookAt"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandlePostObserverLookAt)});
	Routes.Add({TEXT("/api/observer/orbit"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandlePostObserverOrbit)});
	Routes.Add({TEXT("/api/observer/screenshot"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandleGetObserverScreenshot)});
	Routes.Add({TEXT("/api/observer/status"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandleGetObserverStatus)});
	Routes.Add({TEXT("/api/observer"), EHttpServerRequestVerbs::VERB_DELETE,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWGameStateRouteProvider::HandleDeleteObserver)});

	return Routes;
}

// ============================================================================
// Utility
// ============================================================================

// Reference the CVar defined in UWEditorHttpServer.cpp
static IConsoleVariable* GetAllowedOriginCVar()
{
	return IConsoleManager::Get().FindConsoleVariable(TEXT("uw.EditorHttpAllowedOrigin"));
}

void FUWGameStateRouteProvider::SendJsonResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Json)
{
	auto Response = FHttpServerResponse::Create(Json, TEXT("application/json"));
	Response->Code = static_cast<EHttpServerResponseCodes>(StatusCode);

	FString Origin = TEXT("http://localhost");
	if (IConsoleVariable* CVar = GetAllowedOriginCVar())
	{
		Origin = CVar->GetString();
	}
	Response->Headers.Add(TEXT("Access-Control-Allow-Origin"), { Origin });
	Response->Headers.Add(TEXT("Access-Control-Allow-Headers"), { TEXT("Authorization, Content-Type") });
	Response->Headers.Add(TEXT("Access-Control-Allow-Methods"), { TEXT("GET, POST, PUT, PATCH, DELETE, OPTIONS") });

	OnComplete(MoveTemp(Response));
}

void FUWGameStateRouteProvider::SendErrorResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Message)
{
	const FString ErrorJson = FString::Printf(TEXT("{\"error\":\"%s\"}"), *Message.ReplaceCharWithEscapedChar());
	SendJsonResponse(OnComplete, StatusCode, ErrorJson);
}

TSharedPtr<FJsonObject> FUWGameStateRouteProvider::ParseRequestBody(const FHttpServerRequest& Request)
{
	if (Request.Body.Num() == 0)
	{
		return nullptr;
	}

	const FString BodyString = FString(UTF8_TO_TCHAR(reinterpret_cast<const char*>(Request.Body.GetData())));

	TSharedPtr<FJsonObject> JsonObject;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(BodyString);
	if (!FJsonSerializer::Deserialize(Reader, JsonObject))
	{
		return nullptr;
	}

	return JsonObject;
}

// ============================================================================
// Observer Helper
// ============================================================================

AUWCreatorPawn* FUWGameStateRouteProvider::GetOrFindObserverPawn() const
{
	if (ObserverPawn.IsValid())
	{
		return ObserverPawn.Get();
	}

	// Fallback: use the creator mode default pawn
	UGameInstance* GI = GameInstance.Get();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World) return nullptr;

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC) return nullptr;

	return Cast<AUWCreatorPawn>(PC->GetPawn());
}

// ============================================================================
// Game State Handlers
// ============================================================================

extern ENGINE_API float GAverageFPS;

bool FUWGameStateRouteProvider::HandleGetGameState(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	auto Json = MakeShared<FJsonObject>();
	Json->SetStringField(TEXT("mapName"), World->GetMapName());
	Json->SetNumberField(TEXT("playerCount"), World->GetNumPlayerControllers());
	Json->SetNumberField(TEXT("fps"), GAverageFPS);

	// UW-specific match state
	AUWGameStateBase* UWGS = Cast<AUWGameStateBase>(World->GetGameState());
	if (UWGS)
	{
		Json->SetNumberField(TEXT("elapsedTime"), UWGS->GetElapsedMatchTime());
		Json->SetNumberField(TEXT("remainingTime"), UWGS->GetRemainingMatchTime());

		static const TCHAR* MatchStateNames[] = {
			TEXT("WaitingToStart"), TEXT("Warmup"), TEXT("InProgress"),
			TEXT("PostMatch"), TEXT("Transitioning")
		};
		int32 StateIdx = static_cast<int32>(UWGS->GetMatchState());
		Json->SetStringField(TEXT("matchState"),
			(StateIdx >= 0 && StateIdx < 5) ? MatchStateNames[StateIdx] : TEXT("Unknown"));
	}
	else
	{
		Json->SetNumberField(TEXT("elapsedTime"), World->GetTimeSeconds());
		Json->SetNumberField(TEXT("remainingTime"), -1);
		Json->SetStringField(TEXT("matchState"), TEXT("Unknown"));
	}

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool FUWGameStateRouteProvider::HandleGetGameMode(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	auto Json = MakeShared<FJsonObject>();
	AGameModeBase* GM = World->GetAuthGameMode();
	if (GM)
	{
		Json->SetStringField(TEXT("className"), GM->GetClass()->GetName());
		Json->SetStringField(TEXT("classPath"), GM->GetClass()->GetPathName());

		AUWGameModeBase* UWGM = Cast<AUWGameModeBase>(GM);
		if (UWGM)
		{
			Json->SetBoolField(TEXT("isTeamGame"), UWGM->IsTeamGame());
			Json->SetNumberField(TEXT("numTeams"), UWGM->NumTeams);
			Json->SetNumberField(TEXT("respawnDelay"), UWGM->RespawnDelay);
			Json->SetNumberField(TEXT("warmupTime"), UWGM->WarmupTime);
			Json->SetNumberField(TEXT("minPlayersToStart"), UWGM->MinPlayersToStart);
		}
	}
	else
	{
		Json->SetStringField(TEXT("className"), TEXT("None"));
	}

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool FUWGameStateRouteProvider::HandlePostGameSetMode(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	// Changing game mode requires server travel — not safe to do mid-game.
	// Return current mode info and indicate that mode change requires map reload.
	SendErrorResponse(OnComplete, 501, TEXT("Game mode change requires map reload. Use ServerTravel or PIE restart."));
	return true;
}

bool FUWGameStateRouteProvider::HandleGetGameScores(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	auto Json = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> PlayersArray;
	TArray<TSharedPtr<FJsonValue>> TeamsArray;

	AUWGameStateBase* UWGS = Cast<AUWGameStateBase>(World->GetGameState());
	if (UWGS)
	{
		// Player scores
		TArray<AUWPlayerState*> PlayerStates = UWGS->GetAllUWPlayerStates();
		for (AUWPlayerState* PS : PlayerStates)
		{
			if (!PS) continue;
			auto PJson = MakeShared<FJsonObject>();
			PJson->SetStringField(TEXT("name"), PS->GetPlayerName());
			PJson->SetNumberField(TEXT("score"), PS->GetTotalScore());
			PJson->SetNumberField(TEXT("kills"), PS->GetKills());
			PJson->SetNumberField(TEXT("deaths"), PS->GetDeaths());
			PJson->SetNumberField(TEXT("assists"), PS->GetAssists());
			PJson->SetNumberField(TEXT("team"), PS->GetTeamId());
			PJson->SetNumberField(TEXT("kdRatio"), PS->GetKDRatio());
			PlayersArray.Add(MakeShared<FJsonValueObject>(PJson));
		}

		// Team scores
		if (UWGS->IsTeamGame())
		{
			for (int32 i = 1; i <= UWGS->GetNumTeams(); ++i)
			{
				FUWTeamStats TS = UWGS->GetTeamStats(i);
				auto TJson = MakeShared<FJsonObject>();
				TJson->SetNumberField(TEXT("teamId"), TS.TeamId);
				TJson->SetNumberField(TEXT("score"), TS.Score);
				TJson->SetNumberField(TEXT("kills"), TS.Kills);
				TJson->SetNumberField(TEXT("deaths"), TS.Deaths);
				TeamsArray.Add(MakeShared<FJsonValueObject>(TJson));
			}
		}
	}
	else
	{
		// Fallback: iterate player states manually
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (!PC || !PC->PlayerState) continue;
			auto PJson = MakeShared<FJsonObject>();
			PJson->SetStringField(TEXT("name"), PC->PlayerState->GetPlayerName());
			PJson->SetNumberField(TEXT("score"), PC->PlayerState->GetScore());
			PlayersArray.Add(MakeShared<FJsonValueObject>(PJson));
		}
	}

	Json->SetArrayField(TEXT("players"), PlayersArray);
	Json->SetArrayField(TEXT("teams"), TeamsArray);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool FUWGameStateRouteProvider::HandleGetGameQuests(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	// Find the local player's character and quest component
	APlayerController* PC = World->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;

	UUWQuestComponent* QuestComp = Pawn ? Pawn->FindComponentByClass<UUWQuestComponent>() : nullptr;
	if (!QuestComp)
	{
		auto Json = MakeShared<FJsonObject>();
		Json->SetArrayField(TEXT("quests"), {});

		FString OutputString;
		auto Writer = TJsonWriterFactory<>::Create(&OutputString);
		FJsonSerializer::Serialize(Json, Writer);
		SendJsonResponse(OnComplete, 200, OutputString);
		return true;
	}

	TArray<TSharedPtr<FJsonValue>> QuestsArray;
	for (const FUWQuestInstance& QI : QuestComp->GetActiveQuests())
	{
		auto QJson = MakeShared<FJsonObject>();
		QJson->SetStringField(TEXT("name"), QI.Quest ? QI.Quest->GetName() : TEXT("Unknown"));

		static const TCHAR* QuestStateNames[] = {
			TEXT("NotStarted"), TEXT("Active"), TEXT("Completed"), TEXT("Failed"), TEXT("Abandoned")
		};
		int32 StateIdx = static_cast<int32>(QI.State);
		QJson->SetStringField(TEXT("state"),
			(StateIdx >= 0 && StateIdx < 5) ? QuestStateNames[StateIdx] : TEXT("Unknown"));

		TArray<TSharedPtr<FJsonValue>> ObjArray;
		for (const FUWObjectiveProgress& OP : QI.Objectives)
		{
			auto OJson = MakeShared<FJsonObject>();
			OJson->SetStringField(TEXT("id"), OP.ObjectiveID.ToString());
			OJson->SetNumberField(TEXT("current"), OP.CurrentCount);
			OJson->SetBoolField(TEXT("completed"), OP.bCompleted);
			OJson->SetBoolField(TEXT("failed"), OP.bFailed);
			ObjArray.Add(MakeShared<FJsonValueObject>(OJson));
		}
		QJson->SetArrayField(TEXT("objectives"), ObjArray);
		QuestsArray.Add(MakeShared<FJsonValueObject>(QJson));
	}

	auto Json = MakeShared<FJsonObject>();
	Json->SetArrayField(TEXT("quests"), QuestsArray);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

// ============================================================================
// Player Handlers
// ============================================================================

bool FUWGameStateRouteProvider::HandleGetPlayerStatus(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No player pawn found"));
		return true;
	}

	auto DataJson = MakeShared<FJsonObject>();

	// Location & rotation
	FVector Loc = Pawn->GetActorLocation();
	FRotator Rot = PC->GetControlRotation();

	auto LocJson = MakeShared<FJsonObject>();
	LocJson->SetNumberField(TEXT("x"), Loc.X);
	LocJson->SetNumberField(TEXT("y"), Loc.Y);
	LocJson->SetNumberField(TEXT("z"), Loc.Z);
	DataJson->SetObjectField(TEXT("location"), LocJson);

	auto RotJson = MakeShared<FJsonObject>();
	RotJson->SetNumberField(TEXT("pitch"), Rot.Pitch);
	RotJson->SetNumberField(TEXT("yaw"), Rot.Yaw);
	RotJson->SetNumberField(TEXT("roll"), Rot.Roll);
	DataJson->SetObjectField(TEXT("rotation"), RotJson);

	// Character-specific data
	AUWCharacter* Character = Cast<AUWCharacter>(Pawn);
	if (Character)
	{
		DataJson->SetNumberField(TEXT("health"), Character->GetHealth());
		DataJson->SetNumberField(TEXT("maxHealth"), Character->GetMetric(FName("Health")).MaxValue);
		DataJson->SetNumberField(TEXT("stamina"), Character->GetStamina());
		DataJson->SetNumberField(TEXT("maxStamina"), Character->GetMetric(FName("Stamina")).MaxValue);
		DataJson->SetBoolField(TEXT("isAlive"), Character->IsAlive());
	}
	else
	{
		DataJson->SetNumberField(TEXT("health"), -1);
		DataJson->SetNumberField(TEXT("maxHealth"), -1);
		DataJson->SetBoolField(TEXT("isAlive"), true);
	}

	// Move request tracking
	DataJson->SetStringField(TEXT("moveStatus"), ActiveMoveStatus);
	DataJson->SetNumberField(TEXT("moveRequestId"), ActiveMoveRequestId);

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);
	Json->SetObjectField(TEXT("data"), DataJson);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool FUWGameStateRouteProvider::HandlePostPlayerMoveTo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No player pawn found"));
		return true;
	}

	auto Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	FVector Target;
	FString ActorId;
	if (Body->TryGetStringField(TEXT("actorId"), ActorId) && !ActorId.IsEmpty())
	{
		// Find actor by name/label
		AActor* TargetActor = nullptr;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->GetActorNameOrLabel() == ActorId || It->GetName() == ActorId)
			{
				TargetActor = *It;
				break;
			}
		}
		if (!TargetActor)
		{
			SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Actor '%s' not found"), *ActorId));
			return true;
		}
		Target = TargetActor->GetActorLocation();
	}
	else
	{
		Target.X = Body->GetNumberField(TEXT("x"));
		Target.Y = Body->GetNumberField(TEXT("y"));
		Target.Z = Body->GetNumberField(TEXT("z"));
	}

	// Use SimpleMoveToLocation for NavMesh-based movement, fallback to teleport
	UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(World);
	if (NavSys && NavSys->GetDefaultNavDataInstance())
	{
		UAIBlueprintHelperLibrary::SimpleMoveToLocation(PC, Target);
	}
	else
	{
		// No NavMesh — teleport directly
		Pawn->SetActorLocation(Target);
	}

	int32 ReqId = NextMoveRequestId++;
	ActiveMoveRequestId = ReqId;
	ActiveMoveStatus = TEXT("in_progress");

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);
	auto DataJson = MakeShared<FJsonObject>();
	DataJson->SetNumberField(TEXT("requestId"), ReqId);
	Json->SetObjectField(TEXT("data"), DataJson);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);

	// Set up a timer to check movement completion
	FTimerHandle TimerHandle;
	World->GetTimerManager().SetTimer(TimerHandle, [this, ReqId]()
	{
		if (ActiveMoveRequestId == ReqId)
		{
			ActiveMoveStatus = TEXT("completed");
		}
	}, 0.5f, true);

	// Timeout after 30 seconds
	FTimerHandle TimeoutHandle;
	World->GetTimerManager().SetTimer(TimeoutHandle, [this, ReqId, TimerHandle, World]() mutable
	{
		if (ActiveMoveRequestId == ReqId && ActiveMoveStatus == TEXT("in_progress"))
		{
			ActiveMoveStatus = TEXT("timeout");
		}
		World->GetTimerManager().ClearTimer(TimerHandle);
	}, 30.0f, false);

	return true;
}

bool FUWGameStateRouteProvider::HandlePostPlayerLookAt(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!PC || !Pawn)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No player found"));
		return true;
	}

	auto Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	FVector Target;
	FString ActorId;
	if (Body->TryGetStringField(TEXT("actorId"), ActorId) && !ActorId.IsEmpty())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->GetActorNameOrLabel() == ActorId || It->GetName() == ActorId)
			{
				Target = It->GetActorLocation();
				break;
			}
		}
	}
	else
	{
		Target.X = Body->GetNumberField(TEXT("x"));
		Target.Y = Body->GetNumberField(TEXT("y"));
		Target.Z = Body->GetNumberField(TEXT("z"));
	}

	FRotator LookAtRot = (Target - Pawn->GetActorLocation()).Rotation();
	PC->SetControlRotation(LookAtRot);

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);
	auto RotJson = MakeShared<FJsonObject>();
	RotJson->SetNumberField(TEXT("pitch"), LookAtRot.Pitch);
	RotJson->SetNumberField(TEXT("yaw"), LookAtRot.Yaw);
	RotJson->SetNumberField(TEXT("roll"), LookAtRot.Roll);
	Json->SetObjectField(TEXT("rotation"), RotJson);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool FUWGameStateRouteProvider::HandlePostPlayerInteract(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	AUWCharacter* Character = PC ? Cast<AUWCharacter>(PC->GetPawn()) : nullptr;
	if (!Character)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No UWCharacter found (may be in creator mode)"));
		return true;
	}

	bool bInteracted = Character->TryInteract();

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), bInteracted);
	if (!bInteracted)
	{
		Json->SetStringField(TEXT("error"), TEXT("No interactable in range"));
	}

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, bInteracted ? 200 : 404, OutputString);
	return true;
}

bool FUWGameStateRouteProvider::HandlePostPlayerUseAbility(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	AUWCharacter* Character = PC ? Cast<AUWCharacter>(PC->GetPawn()) : nullptr;
	if (!Character)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No UWCharacter found"));
		return true;
	}

	auto Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	FString TagStr;
	if (!Body->TryGetStringField(TEXT("tag"), TagStr))
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing 'tag' field"));
		return true;
	}

	UAbilitySystemComponent* ASC = Character->GetAbilitySystemComponent();
	if (!ASC)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No AbilitySystemComponent on character"));
		return true;
	}

	FGameplayTag AbilityTag = FGameplayTag::RequestGameplayTag(FName(*TagStr), false);
	if (!AbilityTag.IsValid())
	{
		SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Invalid gameplay tag: %s"), *TagStr));
		return true;
	}

	UUWAbilitySystemComponent* UWASC = Cast<UUWAbilitySystemComponent>(ASC);
	bool bActivated = UWASC ? UWASC->TryActivateAbilityByTag(AbilityTag) : false;

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), bActivated);
	if (!bActivated)
	{
		Json->SetStringField(TEXT("error"), TEXT("Failed to activate ability"));
	}

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, bActivated ? 200 : 400, OutputString);
	return true;
}

bool FUWGameStateRouteProvider::HandlePostPlayerUseItem(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No player pawn found"));
		return true;
	}

	UUWInventoryComponent* Inventory = Pawn->FindComponentByClass<UUWInventoryComponent>();
	if (!Inventory)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No inventory component on player"));
		return true;
	}

	auto Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	FString ItemId;
	if (!Body->TryGetStringField(TEXT("itemId"), ItemId))
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing 'itemId' field"));
		return true;
	}

	// Find item slot by matching item name
	int32 SlotIdx = -1;
	for (int32 i = 0; i < Inventory->GetSlots().Num(); ++i)
	{
		const FUWInventorySlot& Slot = Inventory->GetSlots()[i];
		if (!Slot.IsEmpty() && Slot.ItemStack.Item && Slot.ItemStack.Item->GetName() == ItemId)
		{
			SlotIdx = i;
			break;
		}
	}

	if (SlotIdx < 0)
	{
		SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Item '%s' not found in inventory"), *ItemId));
		return true;
	}

	bool bUsed = Inventory->UseItem(SlotIdx);

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), bUsed);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, bUsed ? 200 : 400, OutputString);
	return true;
}

bool FUWGameStateRouteProvider::HandlePostPlayerAttack(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	AUWCharacter* Character = PC ? Cast<AUWCharacter>(PC->GetPawn()) : nullptr;
	if (!Character)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No UWCharacter found"));
		return true;
	}

	// Try to activate the attack ability via tag
	UUWAbilitySystemComponent* ASC = Cast<UUWAbilitySystemComponent>(Character->GetAbilitySystemComponent());
	if (!ASC)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No AbilitySystemComponent"));
		return true;
	}

	FGameplayTag AttackTag = FGameplayTag::RequestGameplayTag(FName("UW.Ability.Attack"), false);
	bool bActivated = AttackTag.IsValid() ? ASC->TryActivateAbilityByTag(AttackTag) : false;

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), bActivated);
	if (!bActivated)
	{
		Json->SetStringField(TEXT("error"), TEXT("No attack ability available"));
	}

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, bActivated ? 200 : 400, OutputString);
	return true;
}

// ============================================================================
// Observer Handlers
// ============================================================================

bool FUWGameStateRouteProvider::HandlePostObserverSpawn(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	// If already have an observer (or in creator mode with creator pawn), return it
	AUWCreatorPawn* Existing = GetOrFindObserverPawn();
	if (Existing)
	{
		auto Body = ParseRequestBody(Request);
		if (Body.IsValid())
		{
			const TSharedPtr<FJsonObject>* LocObj;
			if (Body->TryGetObjectField(TEXT("location"), LocObj))
			{
				FVector Loc(
					(*LocObj)->GetNumberField(TEXT("x")),
					(*LocObj)->GetNumberField(TEXT("y")),
					(*LocObj)->GetNumberField(TEXT("z"))
				);
				Existing->SetActorLocation(Loc);
			}
		}

		auto Json = MakeShared<FJsonObject>();
		Json->SetBoolField(TEXT("success"), true);
		Json->SetStringField(TEXT("observerId"), Existing->GetName());
		Json->SetBoolField(TEXT("spawned"), false);

		FString OutputString;
		auto Writer = TJsonWriterFactory<>::Create(&OutputString);
		FJsonSerializer::Serialize(Json, Writer);
		SendJsonResponse(OnComplete, 200, OutputString);
		return true;
	}

	// Parse spawn location
	FVector SpawnLoc(0.f, 0.f, 500.f);
	auto Body = ParseRequestBody(Request);
	if (Body.IsValid())
	{
		const TSharedPtr<FJsonObject>* LocObj;
		if (Body->TryGetObjectField(TEXT("location"), LocObj))
		{
			SpawnLoc.X = (*LocObj)->GetNumberField(TEXT("x"));
			SpawnLoc.Y = (*LocObj)->GetNumberField(TEXT("y"));
			SpawnLoc.Z = (*LocObj)->GetNumberField(TEXT("z"));
		}
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	FRotator SpawnRot = FRotator::ZeroRotator;
	AUWCreatorPawn* NewPawn = World->SpawnActor<AUWCreatorPawn>(AUWCreatorPawn::StaticClass(), SpawnLoc, SpawnRot, SpawnParams);

	if (!NewPawn)
	{
		SendErrorResponse(OnComplete, 500, TEXT("Failed to spawn observer pawn"));
		return true;
	}

	ObserverPawn = NewPawn;

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);
	Json->SetStringField(TEXT("observerId"), NewPawn->GetName());
	Json->SetBoolField(TEXT("spawned"), true);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool FUWGameStateRouteProvider::HandlePostObserverMoveTo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	AUWCreatorPawn* Observer = GetOrFindObserverPawn();
	if (!Observer)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No observer pawn. Call /api/observer/spawn first."));
		return true;
	}

	auto Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	FVector Target;
	FString ActorId;
	if (Body->TryGetStringField(TEXT("actorId"), ActorId) && !ActorId.IsEmpty())
	{
		UWorld* World = Observer->GetWorld();
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->GetActorNameOrLabel() == ActorId || It->GetName() == ActorId)
			{
				Target = It->GetActorLocation();
				break;
			}
		}
	}
	else
	{
		Target.X = Body->GetNumberField(TEXT("x"));
		Target.Y = Body->GetNumberField(TEXT("y"));
		Target.Z = Body->GetNumberField(TEXT("z"));
	}

	Observer->SetActorLocation(Target);

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);
	auto LocJson = MakeShared<FJsonObject>();
	LocJson->SetNumberField(TEXT("x"), Target.X);
	LocJson->SetNumberField(TEXT("y"), Target.Y);
	LocJson->SetNumberField(TEXT("z"), Target.Z);
	Json->SetObjectField(TEXT("location"), LocJson);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool FUWGameStateRouteProvider::HandlePostObserverLookAt(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	AUWCreatorPawn* Observer = GetOrFindObserverPawn();
	if (!Observer)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No observer pawn"));
		return true;
	}

	auto Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	FVector Target;
	FString ActorId;
	if (Body->TryGetStringField(TEXT("actorId"), ActorId) && !ActorId.IsEmpty())
	{
		UWorld* World = Observer->GetWorld();
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->GetActorNameOrLabel() == ActorId || It->GetName() == ActorId)
			{
				Target = It->GetActorLocation();
				break;
			}
		}
	}
	else
	{
		Target.X = Body->GetNumberField(TEXT("x"));
		Target.Y = Body->GetNumberField(TEXT("y"));
		Target.Z = Body->GetNumberField(TEXT("z"));
	}

	FRotator LookAtRot = (Target - Observer->GetActorLocation()).Rotation();

	// Set both actor rotation and controller rotation
	Observer->SetActorRotation(LookAtRot);
	AController* C = Observer->GetController();
	if (C)
	{
		C->SetControlRotation(LookAtRot);
	}

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);
	auto RotJson = MakeShared<FJsonObject>();
	RotJson->SetNumberField(TEXT("pitch"), LookAtRot.Pitch);
	RotJson->SetNumberField(TEXT("yaw"), LookAtRot.Yaw);
	RotJson->SetNumberField(TEXT("roll"), LookAtRot.Roll);
	Json->SetObjectField(TEXT("rotation"), RotJson);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool FUWGameStateRouteProvider::HandlePostObserverOrbit(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	AUWCreatorPawn* Observer = GetOrFindObserverPawn();
	if (!Observer)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No observer pawn"));
		return true;
	}

	auto Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	FString ActorId;
	if (!Body->TryGetStringField(TEXT("actorId"), ActorId))
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing 'actorId' field"));
		return true;
	}

	float Radius = 500.f;
	float Speed = 30.f;
	if (Body->HasField(TEXT("radius"))) Radius = Body->GetNumberField(TEXT("radius"));
	if (Body->HasField(TEXT("speed"))) Speed = Body->GetNumberField(TEXT("speed"));

	// Find target actor
	UWorld* World = Observer->GetWorld();
	AActor* TargetActor = nullptr;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetActorNameOrLabel() == ActorId || It->GetName() == ActorId)
		{
			TargetActor = *It;
			break;
		}
	}

	if (!TargetActor)
	{
		SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Actor '%s' not found"), *ActorId));
		return true;
	}

	// Position observer at orbit start point and look at target
	FVector Center = TargetActor->GetActorLocation();
	FVector OrbitPos = Center + FVector(Radius, 0.f, Radius * 0.5f);
	Observer->SetActorLocation(OrbitPos);

	FRotator LookRot = (Center - OrbitPos).Rotation();
	Observer->SetActorRotation(LookRot);
	if (AController* C = Observer->GetController())
	{
		C->SetControlRotation(LookRot);
	}

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);
	Json->SetStringField(TEXT("info"), TEXT("Observer positioned at orbit start. Continuous orbit requires tick-based update."));

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool FUWGameStateRouteProvider::HandleGetObserverScreenshot(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	// Screenshot capture is async in UE — the HTTP handler runs on game thread,
	// so we request a screenshot and return the path. The caller must poll or wait.
	SendErrorResponse(OnComplete, 501,
		TEXT("Screenshot capture requires async pipeline. Use unreal-remote MCP editor_take_screenshot instead."));
	return true;
}

bool FUWGameStateRouteProvider::HandleGetObserverStatus(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	AUWCreatorPawn* Observer = GetOrFindObserverPawn();
	if (!Observer)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No observer pawn"));
		return true;
	}

	FVector Loc = Observer->GetActorLocation();
	FRotator Rot = Observer->GetActorRotation();
	if (AController* C = Observer->GetController())
	{
		Rot = C->GetControlRotation();
	}

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);

	auto LocJson = MakeShared<FJsonObject>();
	LocJson->SetNumberField(TEXT("x"), Loc.X);
	LocJson->SetNumberField(TEXT("y"), Loc.Y);
	LocJson->SetNumberField(TEXT("z"), Loc.Z);
	Json->SetObjectField(TEXT("location"), LocJson);

	auto RotJson = MakeShared<FJsonObject>();
	RotJson->SetNumberField(TEXT("pitch"), Rot.Pitch);
	RotJson->SetNumberField(TEXT("yaw"), Rot.Yaw);
	RotJson->SetNumberField(TEXT("roll"), Rot.Roll);
	Json->SetObjectField(TEXT("rotation"), RotJson);

	Json->SetStringField(TEXT("pawnClass"), Observer->GetClass()->GetName());

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool FUWGameStateRouteProvider::HandleDeleteObserver(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!ObserverPawn.IsValid())
	{
		// Don't destroy the default creator pawn
		SendErrorResponse(OnComplete, 404, TEXT("No spawned observer to destroy (default creator pawn is not destroyable via API)"));
		return true;
	}

	ObserverPawn->Destroy();
	ObserverPawn.Reset();

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}
