// Copyright NALWorlds Team. All Rights Reserved.

#include "UWRemoteControlRoutes.h"
#include "UWRemoteControlSubsystem.h"
#include "UWRemoteObserverPawn.h"
#include "UWRemoteControlComponent.h"
#include "Creator/UWEditorHttpServer.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/Base64.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameModes/UWGameModeBase.h"
#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWPlayerState.h"
#include "Quest/UWQuestComponent.h"
#include "Quest/UWQuestTypes.h"

FUWRemoteControlRoutes::FUWRemoteControlRoutes(UUWRemoteControlSubsystem* InSubsystem)
	: Subsystem(InSubsystem)
{
}

// ============================================================================
// Route Definitions
// ============================================================================

TArray<IUWHttpRouteProvider::FRouteDefinition> FUWRemoteControlRoutes::GetRouteDefinitions() const
{
	TArray<FRouteDefinition> Routes;

	// Observer
	Routes.Add({TEXT("/api/observer/spawn"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandleObserverSpawn)});
	Routes.Add({TEXT("/api/observer/moveTo"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandleObserverMoveTo)});
	Routes.Add({TEXT("/api/observer/lookAt"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandleObserverLookAt)});
	Routes.Add({TEXT("/api/observer/orbit"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandleObserverOrbit)});
	Routes.Add({TEXT("/api/observer/screenshot"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandleObserverScreenshot)});
	Routes.Add({TEXT("/api/observer/status"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandleObserverStatus)});
	Routes.Add({TEXT("/api/observer"), EHttpServerRequestVerbs::VERB_DELETE,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandleObserverDestroy)});

	// Player
	Routes.Add({TEXT("/api/player/moveTo"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandlePlayerMoveTo)});
	Routes.Add({TEXT("/api/player/lookAt"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandlePlayerLookAt)});
	Routes.Add({TEXT("/api/player/interact"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandlePlayerInteract)});
	Routes.Add({TEXT("/api/player/useAbility"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandlePlayerUseAbility)});
	Routes.Add({TEXT("/api/player/useItem"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandlePlayerUseItem)});
	Routes.Add({TEXT("/api/player/attack"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandlePlayerAttack)});
	Routes.Add({TEXT("/api/player/status"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandlePlayerStatus)});

	// Game
	Routes.Add({TEXT("/api/game/mode"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandleGameModeGet)});
	Routes.Add({TEXT("/api/game/setMode"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandleGameModeSet)});
	Routes.Add({TEXT("/api/game/scores"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandleGameScores)});
	Routes.Add({TEXT("/api/game/quests"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandleGameQuests)});
	Routes.Add({TEXT("/api/game/state"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(const_cast<FUWRemoteControlRoutes*>(this), &FUWRemoteControlRoutes::HandleGameState)});

	return Routes;
}

// ============================================================================
// JSON Helpers
// ============================================================================

FString FUWRemoteControlRoutes::MakeSuccessJson(const TSharedRef<FJsonObject>& Data)
{
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetBoolField(TEXT("success"), true);
	Root->SetObjectField(TEXT("data"), Data);

	FString Output;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Output);
	FJsonSerializer::Serialize(Root, Writer);
	return Output;
}

bool FUWRemoteControlRoutes::GetVectorFromJson(const TSharedPtr<FJsonObject>& Json, FVector& OutVector)
{
	if (!Json.IsValid()) return false;

	OutVector.X = Json->GetNumberField(TEXT("x"));
	OutVector.Y = Json->GetNumberField(TEXT("y"));
	OutVector.Z = Json->GetNumberField(TEXT("z"));
	return true;
}

bool FUWRemoteControlRoutes::GetRotatorFromJson(const TSharedPtr<FJsonObject>& Json, FRotator& OutRotator)
{
	if (!Json.IsValid()) return false;

	OutRotator.Pitch = Json->GetNumberField(TEXT("pitch"));
	OutRotator.Yaw = Json->GetNumberField(TEXT("yaw"));
	OutRotator.Roll = Json->GetNumberField(TEXT("roll"));
	return true;
}

TSharedRef<FJsonObject> FUWRemoteControlRoutes::VectorToJson(const FVector& V)
{
	TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
	Obj->SetNumberField(TEXT("x"), V.X);
	Obj->SetNumberField(TEXT("y"), V.Y);
	Obj->SetNumberField(TEXT("z"), V.Z);
	return Obj;
}

TSharedRef<FJsonObject> FUWRemoteControlRoutes::RotatorToJson(const FRotator& R)
{
	TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
	Obj->SetNumberField(TEXT("pitch"), R.Pitch);
	Obj->SetNumberField(TEXT("yaw"), R.Yaw);
	Obj->SetNumberField(TEXT("roll"), R.Roll);
	return Obj;
}

// ============================================================================
// Observer Routes
// ============================================================================

bool FUWRemoteControlRoutes::HandleObserverSpawn(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	FVector Location(0, 0, 500);
	FRotator Rotation = FRotator::ZeroRotator;

	TSharedPtr<FJsonObject> Body = UUWEditorHttpServer::ParseRequestBody(Request);
	if (Body.IsValid())
	{
		if (Body->HasField(TEXT("location")))
		{
			GetVectorFromJson(Body->GetObjectField(TEXT("location")), Location);
		}
		if (Body->HasField(TEXT("rotation")))
		{
			GetRotatorFromJson(Body->GetObjectField(TEXT("rotation")), Rotation);
		}
	}

	AUWRemoteObserverPawn* Observer = Subsystem->SpawnObserver(Location, Rotation);
	if (!Observer)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 500, TEXT("Failed to spawn observer"));
		return true;
	}

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("observer_id"), Observer->GetName());
	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

bool FUWRemoteControlRoutes::HandleObserverMoveTo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	AUWRemoteObserverPawn* Observer = Subsystem->GetObserverPawn();
	if (!Observer)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, TEXT("Observer not spawned"));
		return true;
	}

	TSharedPtr<FJsonObject> Body = UUWEditorHttpServer::ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 400, TEXT("Invalid request body"));
		return true;
	}

	FVector Target;

	if (Body->HasField(TEXT("actorId")))
	{
		// Find actor by name
		FString ActorId = Body->GetStringField(TEXT("actorId"));
		UWorld* World = Subsystem->GetGameWorld();
		AActor* TargetActor = nullptr;
		if (World)
		{
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				if (It->GetName() == ActorId)
				{
					TargetActor = *It;
					break;
				}
			}
		}
		if (!TargetActor)
		{
			UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Actor '%s' not found"), *ActorId));
			return true;
		}
		Target = TargetActor->GetActorLocation();
	}
	else
	{
		if (!GetVectorFromJson(Body, Target))
		{
			UUWEditorHttpServer::SendErrorResponse(OnComplete, 400, TEXT("Missing x,y,z or actorId"));
			return true;
		}
	}

	Observer->MoveTo(Target);

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("status"), TEXT("moving"));
	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

bool FUWRemoteControlRoutes::HandleObserverLookAt(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	AUWRemoteObserverPawn* Observer = Subsystem->GetObserverPawn();
	if (!Observer)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, TEXT("Observer not spawned"));
		return true;
	}

	TSharedPtr<FJsonObject> Body = UUWEditorHttpServer::ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 400, TEXT("Invalid request body"));
		return true;
	}

	FVector Target;
	if (Body->HasField(TEXT("actorId")))
	{
		FString ActorId = Body->GetStringField(TEXT("actorId"));
		UWorld* World = Subsystem->GetGameWorld();
		AActor* TargetActor = nullptr;
		if (World)
		{
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				if (It->GetName() == ActorId)
				{
					TargetActor = *It;
					break;
				}
			}
		}
		if (!TargetActor)
		{
			UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Actor '%s' not found"), *ActorId));
			return true;
		}
		Target = TargetActor->GetActorLocation();
	}
	else
	{
		if (!GetVectorFromJson(Body, Target))
		{
			UUWEditorHttpServer::SendErrorResponse(OnComplete, 400, TEXT("Missing x,y,z or actorId"));
			return true;
		}
	}

	Observer->LookAt(Target);

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("status"), TEXT("ok"));
	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

bool FUWRemoteControlRoutes::HandleObserverOrbit(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	AUWRemoteObserverPawn* Observer = Subsystem->GetObserverPawn();
	if (!Observer)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, TEXT("Observer not spawned"));
		return true;
	}

	TSharedPtr<FJsonObject> Body = UUWEditorHttpServer::ParseRequestBody(Request);
	if (!Body.IsValid() || !Body->HasField(TEXT("actorId")))
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 400, TEXT("Missing actorId"));
		return true;
	}

	FString ActorId = Body->GetStringField(TEXT("actorId"));
	float Radius = 500.0f;
	float Speed = 30.0f;

	if (Body->HasField(TEXT("radius"))) Radius = Body->GetNumberField(TEXT("radius"));
	if (Body->HasField(TEXT("speed"))) Speed = Body->GetNumberField(TEXT("speed"));

	// Find actor
	UWorld* World = Subsystem->GetGameWorld();
	AActor* TargetActor = nullptr;
	if (World)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->GetName() == ActorId)
			{
				TargetActor = *It;
				break;
			}
		}
	}

	if (!TargetActor)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Actor '%s' not found"), *ActorId));
		return true;
	}

	Observer->OrbitAround(TargetActor->GetActorLocation(), Radius, Speed);

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("status"), TEXT("orbiting"));
	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

bool FUWRemoteControlRoutes::HandleObserverScreenshot(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	AUWRemoteObserverPawn* Observer = Subsystem->GetObserverPawn();
	if (!Observer)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, TEXT("Observer not spawned"));
		return true;
	}

	int32 Width = 1920;
	int32 Height = 1080;

	// Parse query parameters from UE's built-in QueryParams
	if (Request.QueryParams.Contains(TEXT("width")))
	{
		Width = FCString::Atoi(*Request.QueryParams[TEXT("width")]);
	}
	if (Request.QueryParams.Contains(TEXT("height")))
	{
		Height = FCString::Atoi(*Request.QueryParams[TEXT("height")]);
	}

	TArray<uint8> PNGData = Observer->CaptureScreenshot(Width, Height);
	if (PNGData.Num() == 0)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 500, TEXT("Failed to capture screenshot"));
		return true;
	}

	FString Base64 = FBase64::Encode(PNGData.GetData(), PNGData.Num());

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("image"), Base64);
	Data->SetNumberField(TEXT("width"), Width);
	Data->SetNumberField(TEXT("height"), Height);
	Data->SetStringField(TEXT("format"), TEXT("png"));
	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

bool FUWRemoteControlRoutes::HandleObserverStatus(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	AUWRemoteObserverPawn* Observer = Subsystem->GetObserverPawn();
	if (!Observer)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, TEXT("Observer not spawned"));
		return true;
	}

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetObjectField(TEXT("location"), VectorToJson(Observer->GetActorLocation()));
	Data->SetObjectField(TEXT("rotation"), RotatorToJson(Observer->GetActorRotation()));
	Data->SetBoolField(TEXT("isMoving"), Observer->IsMoving());
	Data->SetBoolField(TEXT("isOrbiting"), Observer->IsOrbiting());
	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

bool FUWRemoteControlRoutes::HandleObserverDestroy(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	Subsystem->DestroyObserver();

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("status"), TEXT("destroyed"));
	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

// ============================================================================
// Player Routes
// ============================================================================

bool FUWRemoteControlRoutes::HandlePlayerMoveTo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWRemoteControlComponent* Comp = Subsystem->GetPlayerComponent();
	if (!Comp)
	{
		Subsystem->AttachToLocalPlayer();
		Comp = Subsystem->GetPlayerComponent();
		if (!Comp)
		{
			UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, TEXT("No player pawn found"));
			return true;
		}
	}

	TSharedPtr<FJsonObject> Body = UUWEditorHttpServer::ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 400, TEXT("Invalid request body"));
		return true;
	}

	FVector Target;
	if (Body->HasField(TEXT("actorId")))
	{
		FString ActorId = Body->GetStringField(TEXT("actorId"));
		UWorld* World = Subsystem->GetGameWorld();
		AActor* TargetActor = nullptr;
		if (World)
		{
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				if (It->GetName() == ActorId)
				{
					TargetActor = *It;
					break;
				}
			}
		}
		if (!TargetActor)
		{
			UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Actor '%s' not found"), *ActorId));
			return true;
		}
		Target = TargetActor->GetActorLocation();
	}
	else
	{
		if (!GetVectorFromJson(Body, Target))
		{
			UUWEditorHttpServer::SendErrorResponse(OnComplete, 400, TEXT("Missing x,y,z or actorId"));
			return true;
		}
	}

	FString RequestId = Comp->MoveTo(Target);

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("requestId"), RequestId);
	Data->SetStringField(TEXT("status"), TEXT("in_progress"));
	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

bool FUWRemoteControlRoutes::HandlePlayerLookAt(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWRemoteControlComponent* Comp = Subsystem->GetPlayerComponent();
	if (!Comp)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, TEXT("No player pawn found"));
		return true;
	}

	TSharedPtr<FJsonObject> Body = UUWEditorHttpServer::ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 400, TEXT("Invalid request body"));
		return true;
	}

	FVector Target;
	if (Body->HasField(TEXT("actorId")))
	{
		FString ActorId = Body->GetStringField(TEXT("actorId"));
		UWorld* World = Subsystem->GetGameWorld();
		AActor* TargetActor = nullptr;
		if (World)
		{
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				if (It->GetName() == ActorId)
				{
					TargetActor = *It;
					break;
				}
			}
		}
		if (!TargetActor)
		{
			UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Actor '%s' not found"), *ActorId));
			return true;
		}
		Target = TargetActor->GetActorLocation();
	}
	else
	{
		if (!GetVectorFromJson(Body, Target))
		{
			UUWEditorHttpServer::SendErrorResponse(OnComplete, 400, TEXT("Missing x,y,z or actorId"));
			return true;
		}
	}

	Comp->LookAt(Target);

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("status"), TEXT("ok"));
	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

bool FUWRemoteControlRoutes::HandlePlayerInteract(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWRemoteControlComponent* Comp = Subsystem->GetPlayerComponent();
	if (!Comp)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, TEXT("No player pawn found"));
		return true;
	}

	FString ActorId;
	TSharedPtr<FJsonObject> Body = UUWEditorHttpServer::ParseRequestBody(Request);
	if (Body.IsValid() && Body->HasField(TEXT("actorId")))
	{
		ActorId = Body->GetStringField(TEXT("actorId"));
	}

	Comp->Interact(ActorId);

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("status"), TEXT("ok"));
	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

bool FUWRemoteControlRoutes::HandlePlayerUseAbility(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWRemoteControlComponent* Comp = Subsystem->GetPlayerComponent();
	if (!Comp)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, TEXT("No player pawn found"));
		return true;
	}

	TSharedPtr<FJsonObject> Body = UUWEditorHttpServer::ParseRequestBody(Request);
	if (!Body.IsValid() || !Body->HasField(TEXT("tag")))
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 400, TEXT("Missing 'tag' field"));
		return true;
	}

	FString TagString = Body->GetStringField(TEXT("tag"));
	FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*TagString), false);
	if (!Tag.IsValid())
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Invalid gameplay tag: '%s'"), *TagString));
		return true;
	}

	Comp->UseAbility(Tag);

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("status"), TEXT("ok"));
	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

bool FUWRemoteControlRoutes::HandlePlayerUseItem(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWRemoteControlComponent* Comp = Subsystem->GetPlayerComponent();
	if (!Comp)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, TEXT("No player pawn found"));
		return true;
	}

	TSharedPtr<FJsonObject> Body = UUWEditorHttpServer::ParseRequestBody(Request);
	if (!Body.IsValid() || !Body->HasField(TEXT("itemId")))
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 400, TEXT("Missing 'itemId' field"));
		return true;
	}

	FString ItemId = Body->GetStringField(TEXT("itemId"));
	Comp->UseItem(ItemId);

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("status"), TEXT("ok"));
	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

bool FUWRemoteControlRoutes::HandlePlayerAttack(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWRemoteControlComponent* Comp = Subsystem->GetPlayerComponent();
	if (!Comp)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, TEXT("No player pawn found"));
		return true;
	}

	FString TargetId;
	TSharedPtr<FJsonObject> Body = UUWEditorHttpServer::ParseRequestBody(Request);
	if (Body.IsValid() && Body->HasField(TEXT("targetId")))
	{
		TargetId = Body->GetStringField(TEXT("targetId"));
	}

	Comp->Attack(TargetId);

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("status"), TEXT("ok"));
	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

bool FUWRemoteControlRoutes::HandlePlayerStatus(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWRemoteControlComponent* Comp = Subsystem->GetPlayerComponent();
	if (!Comp)
	{
		// Try attaching first
		Subsystem->AttachToLocalPlayer();
		Comp = Subsystem->GetPlayerComponent();
		if (!Comp)
		{
			UUWEditorHttpServer::SendErrorResponse(OnComplete, 404, TEXT("No player pawn found"));
			return true;
		}
	}

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetObjectField(TEXT("location"), VectorToJson(Comp->GetCurrentLocation()));
	Data->SetObjectField(TEXT("rotation"), RotatorToJson(Comp->GetCurrentRotation()));

	// Move status
	FString MoveStatusStr;
	switch (Comp->GetMoveStatus())
	{
	case EUWMoveRequestStatus::Idle:       MoveStatusStr = TEXT("idle"); break;
	case EUWMoveRequestStatus::InProgress: MoveStatusStr = TEXT("in_progress"); break;
	case EUWMoveRequestStatus::Completed:  MoveStatusStr = TEXT("completed"); break;
	case EUWMoveRequestStatus::Failed:     MoveStatusStr = TEXT("failed"); break;
	case EUWMoveRequestStatus::NoPath:     MoveStatusStr = TEXT("no_path"); break;
	}
	Data->SetStringField(TEXT("moveStatus"), MoveStatusStr);
	Data->SetStringField(TEXT("moveRequestId"), Comp->GetCurrentRequestId());
	Data->SetBoolField(TEXT("isMoving"), Comp->GetMoveStatus() == EUWMoveRequestStatus::InProgress);

	// Health — try getting from player state or character
	float Health = -1.0f;
	AActor* Owner = Comp->GetOwner();
	APawn* Pawn = Cast<APawn>(Owner);
	if (Pawn)
	{
		APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
		if (PC && PC->PlayerState)
		{
			// Basic player info
			Data->SetStringField(TEXT("playerName"), PC->PlayerState->GetPlayerName());
		}
	}
	Data->SetNumberField(TEXT("health"), Health);

	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

// ============================================================================
// Game Routes
// ============================================================================

bool FUWRemoteControlRoutes::HandleGameModeGet(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UWorld* World = Subsystem->GetGameWorld();
	if (!World)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 500, TEXT("No game world"));
		return true;
	}

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();

	AGameModeBase* GM = World->GetAuthGameMode();
	if (GM)
	{
		Data->SetStringField(TEXT("mode"), GM->GetClass()->GetName());

		// UW game mode specifics
		AUWGameModeBase* UWGM = Cast<AUWGameModeBase>(GM);
		if (UWGM)
		{
			TSharedRef<FJsonObject> Settings = MakeShared<FJsonObject>();
			Settings->SetNumberField(TEXT("numTeams"), UWGM->NumTeams);
			Settings->SetNumberField(TEXT("respawnDelay"), UWGM->RespawnDelay);
			Settings->SetNumberField(TEXT("warmupTime"), UWGM->WarmupTime);
			Settings->SetNumberField(TEXT("minPlayersToStart"), UWGM->MinPlayersToStart);
			Settings->SetBoolField(TEXT("autoStartMatch"), UWGM->bAutoStartMatch);
			Data->SetObjectField(TEXT("settings"), Settings);
		}
	}
	else
	{
		Data->SetStringField(TEXT("mode"), TEXT("None"));
	}

	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

bool FUWRemoteControlRoutes::HandleGameModeSet(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	TSharedPtr<FJsonObject> Body = UUWEditorHttpServer::ParseRequestBody(Request);
	if (!Body.IsValid() || !Body->HasField(TEXT("mode")))
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 400, TEXT("Missing 'mode' field"));
		return true;
	}

	FString ModeName = Body->GetStringField(TEXT("mode"));
	UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Game mode change requested to '%s'"), *ModeName);

	// Changing game mode at runtime requires a ServerTravel or level reload.
	// For now, log it and return acknowledgment.
	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("status"), TEXT("ok"));
	Data->SetStringField(TEXT("message"), TEXT("Game mode change requires level reload. Logged for next map load."));
	Data->SetStringField(TEXT("requestedMode"), ModeName);
	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

bool FUWRemoteControlRoutes::HandleGameScores(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UWorld* World = Subsystem->GetGameWorld();
	if (!World)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 500, TEXT("No game world"));
		return true;
	}

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> ScoresArray;

	AGameStateBase* GS = World->GetGameState();
	AUWGameStateBase* UWGS = Cast<AUWGameStateBase>(GS);

	if (UWGS)
	{
		// Team scores
		if (UWGS->IsTeamGame())
		{
			TArray<TSharedPtr<FJsonValue>> TeamArray;
			for (int32 i = 0; i < UWGS->GetNumTeams(); ++i)
			{
				TSharedRef<FJsonObject> TeamObj = MakeShared<FJsonObject>();
				TeamObj->SetNumberField(TEXT("teamId"), i);
				TeamObj->SetNumberField(TEXT("score"), UWGS->GetTeamScore(i));
				TeamArray.Add(MakeShared<FJsonValueObject>(TeamObj));
			}
			Data->SetArrayField(TEXT("teams"), TeamArray);
		}

		// Player scores
		TArray<AUWPlayerState*> Players = UWGS->GetPlayersByScore();
		for (AUWPlayerState* PS : Players)
		{
			if (!PS) continue;

			TSharedRef<FJsonObject> PlayerObj = MakeShared<FJsonObject>();
			PlayerObj->SetStringField(TEXT("name"), PS->GetPlayerName());
			PlayerObj->SetNumberField(TEXT("score"), PS->GetTotalScore());
			PlayerObj->SetNumberField(TEXT("kills"), PS->GetKills());
			PlayerObj->SetNumberField(TEXT("deaths"), PS->GetDeaths());
			PlayerObj->SetNumberField(TEXT("assists"), PS->GetAssists());
			PlayerObj->SetNumberField(TEXT("teamId"), PS->GetTeamId());
			ScoresArray.Add(MakeShared<FJsonValueObject>(PlayerObj));
		}
	}
	else if (GS)
	{
		// Fallback: basic player states
		for (APlayerState* PS : GS->PlayerArray)
		{
			if (!PS) continue;

			TSharedRef<FJsonObject> PlayerObj = MakeShared<FJsonObject>();
			PlayerObj->SetStringField(TEXT("name"), PS->GetPlayerName());
			PlayerObj->SetNumberField(TEXT("score"), PS->GetScore());
			ScoresArray.Add(MakeShared<FJsonValueObject>(PlayerObj));
		}
	}

	Data->SetArrayField(TEXT("scores"), ScoresArray);
	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

bool FUWRemoteControlRoutes::HandleGameQuests(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UWorld* World = Subsystem->GetGameWorld();
	if (!World)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 500, TEXT("No game world"));
		return true;
	}

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> QuestsArray;

	// Find quest component on local player
	APlayerController* PC = World->GetFirstPlayerController();
	if (PC && PC->GetPawn())
	{
		UUWQuestComponent* QuestComp = PC->GetPawn()->FindComponentByClass<UUWQuestComponent>();
		if (QuestComp)
		{
			TArray<FUWQuestInstance> ActiveQuests = QuestComp->GetActiveQuests();
			for (const FUWQuestInstance& QI : ActiveQuests)
			{
				TSharedRef<FJsonObject> QuestObj = MakeShared<FJsonObject>();
				QuestObj->SetStringField(TEXT("questId"), QI.Quest ? QI.Quest->QuestID.ToString() : TEXT("unknown"));

				FString StateStr;
				switch (QI.State)
				{
				case EUWQuestState::NotStarted: StateStr = TEXT("not_started"); break;
				case EUWQuestState::Active:     StateStr = TEXT("active"); break;
				case EUWQuestState::Completed:  StateStr = TEXT("completed"); break;
				case EUWQuestState::Failed:     StateStr = TEXT("failed"); break;
				case EUWQuestState::Abandoned:   StateStr = TEXT("abandoned"); break;
				default:                         StateStr = TEXT("unknown"); break;
				}
				QuestObj->SetStringField(TEXT("state"), StateStr);

				// Objective progress
				TArray<TSharedPtr<FJsonValue>> ObjArray;
				for (const FUWObjectiveProgress& Prog : QI.Objectives)
				{
					TSharedRef<FJsonObject> ObjObj = MakeShared<FJsonObject>();
					ObjObj->SetStringField(TEXT("objectiveId"), Prog.ObjectiveID.ToString());
					ObjObj->SetNumberField(TEXT("currentCount"), Prog.CurrentCount);
					ObjObj->SetNumberField(TEXT("requiredCount"), Prog.RequiredCount);
					ObjObj->SetBoolField(TEXT("isComplete"), Prog.bIsComplete);
					ObjArray.Add(MakeShared<FJsonValueObject>(ObjObj));
				}
				QuestObj->SetArrayField(TEXT("objectives"), ObjArray);

				QuestsArray.Add(MakeShared<FJsonValueObject>(QuestObj));
			}
		}
	}

	Data->SetArrayField(TEXT("quests"), QuestsArray);
	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}

bool FUWRemoteControlRoutes::HandleGameState(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UWorld* World = Subsystem->GetGameWorld();
	if (!World)
	{
		UUWEditorHttpServer::SendErrorResponse(OnComplete, 500, TEXT("No game world"));
		return true;
	}

	TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();

	// Time
	Data->SetNumberField(TEXT("time"), World->GetTimeSeconds());

	// FPS
	extern ENGINE_API float GAverageFPS;
	Data->SetNumberField(TEXT("fps"), GAverageFPS);

	// Player count
	int32 PlayerCount = 0;
	AGameStateBase* GS = World->GetGameState();
	if (GS)
	{
		PlayerCount = GS->PlayerArray.Num();
	}
	Data->SetNumberField(TEXT("playerCount"), PlayerCount);

	// Match state
	AUWGameStateBase* UWGS = Cast<AUWGameStateBase>(GS);
	if (UWGS)
	{
		FString MatchStateStr;
		switch (UWGS->GetMatchState())
		{
		case EUWMatchState::WaitingToStart: MatchStateStr = TEXT("waiting_to_start"); break;
		case EUWMatchState::Warmup:         MatchStateStr = TEXT("warmup"); break;
		case EUWMatchState::InProgress:     MatchStateStr = TEXT("in_progress"); break;
		case EUWMatchState::PostMatch:      MatchStateStr = TEXT("post_match"); break;
		case EUWMatchState::Transitioning:  MatchStateStr = TEXT("transitioning"); break;
		}
		Data->SetStringField(TEXT("matchState"), MatchStateStr);
		Data->SetNumberField(TEXT("elapsedMatchTime"), UWGS->GetElapsedMatchTime());
		Data->SetNumberField(TEXT("remainingMatchTime"), UWGS->GetRemainingMatchTime());
	}

	// Map name
	Data->SetStringField(TEXT("mapName"), World->GetMapName());

	UUWEditorHttpServer::SendJsonResponse(OnComplete, 200, MakeSuccessJson(Data));
	return true;
}
