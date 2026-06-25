// Copyright NALWorlds Team. All Rights Reserved.

#include "Creator/UWAgentHttpRouteProvider.h"
#include "Agent/UWAgentControlSubsystem.h"
#include "Agent/UWAgentTypes.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWAgentHttp, Log, All);

// ============================================================================
// Construction
// ============================================================================

FUWAgentHttpRouteProvider::FUWAgentHttpRouteProvider()
{
}

// ============================================================================
// Route Definitions
// ============================================================================

TArray<IUWHttpRouteProvider::FRouteDefinition> FUWAgentHttpRouteProvider::GetRouteDefinitions() const
{
	TArray<FRouteDefinition> Routes;

	// const_cast needed: FHttpRequestHandler::CreateRaw requires non-const 'this'
	FUWAgentHttpRouteProvider* MutableThis = const_cast<FUWAgentHttpRouteProvider*>(this);

	Routes.Add({TEXT("/api/agent/exec"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWAgentHttpRouteProvider::HandleExecCommand)});

	Routes.Add({TEXT("/api/agent/commands"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWAgentHttpRouteProvider::HandleListCommands)});

	return Routes;
}

// ============================================================================
// Utility
// ============================================================================

static IConsoleVariable* GetAllowedOriginCVar()
{
	return IConsoleManager::Get().FindConsoleVariable(TEXT("uw.EditorHttpAllowedOrigin"));
}

void FUWAgentHttpRouteProvider::SendJsonResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Json)
{
	auto Response = FHttpServerResponse::Create(Json, TEXT("application/json"));
	Response->Code = static_cast<EHttpServerResponseCodes>(StatusCode);

	FString Origin = TEXT("http://localhost");
	if (IConsoleVariable* CVar = GetAllowedOriginCVar())
	{
		Origin = CVar->GetString();
	}
	Response->Headers.Add(TEXT("Access-Control-Allow-Origin"), {Origin});
	Response->Headers.Add(TEXT("Access-Control-Allow-Headers"), {TEXT("Authorization, Content-Type")});
	Response->Headers.Add(TEXT("Access-Control-Allow-Methods"), {TEXT("GET, POST, PUT, PATCH, DELETE, OPTIONS")});

	OnComplete(MoveTemp(Response));
}

void FUWAgentHttpRouteProvider::SendErrorResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Message)
{
	const FString ErrorJson = FString::Printf(TEXT("{\"error\":\"%s\"}"), *Message.ReplaceCharWithEscapedChar());
	SendJsonResponse(OnComplete, StatusCode, ErrorJson);
}

TSharedPtr<FJsonObject> FUWAgentHttpRouteProvider::ParseRequestBody(const FHttpServerRequest& Request)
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
// POST /api/agent/exec
// Body: {"command": "player.jump", "params": {"x": "100", "target_id": "Enemy_1"}}
// Response: {"success": true, "message": "...", "data": "..."}
// ============================================================================

bool FUWAgentHttpRouteProvider::HandleExecCommand(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	// Parse request body
	TSharedPtr<FJsonObject> Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	// Extract command name
	FString CommandName;
	if (!Body->TryGetStringField(TEXT("command"), CommandName) || CommandName.IsEmpty())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing or empty 'command' field"));
		return true;
	}

	// Get agent subsystem
	UGameInstance* GI = GameInstance.Get();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	UUWAgentControlSubsystem* AgentSub = GI->GetSubsystem<UUWAgentControlSubsystem>();
	if (!AgentSub)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Agent control subsystem not available"));
		return true;
	}

	// Extract params (optional)
	FUWAgentParams Params;
	const TSharedPtr<FJsonObject>* ParamsObj = nullptr;
	if (Body->TryGetObjectField(TEXT("params"), ParamsObj) && ParamsObj && ParamsObj->IsValid())
	{
		for (const auto& Pair : (*ParamsObj)->Values)
		{
			FString Value;
			if (Pair.Value->Type == EJson::String)
			{
				Value = Pair.Value->AsString();
			}
			else if (Pair.Value->Type == EJson::Number)
			{
				Value = FString::SanitizeFloat(Pair.Value->AsNumber());
			}
			else if (Pair.Value->Type == EJson::Boolean)
			{
				Value = Pair.Value->AsBool() ? TEXT("true") : TEXT("false");
			}
			else if (Pair.Value->Type == EJson::Null)
			{
				Value = TEXT("");
			}
			else
			{
				// For objects/arrays, serialize to JSON string
				FString Serialized;
				TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Serialized);
				FJsonSerializer::Serialize(Pair.Value, FString(*Pair.Key), Writer);
				Writer->Close();
				Value = Serialized;
			}
			Params.Values.Add(FString(*Pair.Key), Value);
		}
	}

	// Execute command
	FUWAgentResult Result = AgentSub->ExecuteCommand(CommandName, Params);

	// Build response JSON
	FString ResponseJson;
	{
		TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&ResponseJson);
		Writer->WriteObjectStart();
		Writer->WriteValue(TEXT("success"), Result.bSuccess);
		Writer->WriteValue(TEXT("message"), Result.Message);
		Writer->WriteValue(TEXT("data"), Result.Data);
		Writer->WriteObjectEnd();
		Writer->Close();
	}

	SendJsonResponse(OnComplete, Result.bSuccess ? 200 : 400, ResponseJson);
	return true;
}

// ============================================================================
// GET /api/agent/commands?category=player
// Response: {"commands": [{"name":"player.jump","category":"player","description":"...","params":[...]}]}
// ============================================================================

bool FUWAgentHttpRouteProvider::HandleListCommands(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	// Get agent subsystem
	UGameInstance* GI = GameInstance.Get();
	if (!GI)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No game instance available"));
		return true;
	}

	UUWAgentControlSubsystem* AgentSub = GI->GetSubsystem<UUWAgentControlSubsystem>();
	if (!AgentSub)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Agent control subsystem not available"));
		return true;
	}

	// Check for optional category filter via UE5 FHttpServerRequest::QueryParams
	FString CategoryFilter;
	if (const FString* CategoryParam = Request.QueryParams.Find(TEXT("category")))
	{
		CategoryFilter = *CategoryParam;
	}

	// Get commands
	TArray<FUWAgentCommandSchema> Commands;
	if (CategoryFilter.IsEmpty())
	{
		Commands = AgentSub->GetAvailableCommands();
	}
	else
	{
		Commands = AgentSub->GetCommandsByCategory(CategoryFilter);
	}

	// Build response JSON
	FString ResponseJson;
	{
		TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&ResponseJson);
		Writer->WriteObjectStart();
		Writer->WriteArrayStart(TEXT("commands"));

		for (const FUWAgentCommandSchema& Cmd : Commands)
		{
			Writer->WriteObjectStart();
			Writer->WriteValue(TEXT("name"), Cmd.Name);
			Writer->WriteValue(TEXT("category"), Cmd.Category);
			Writer->WriteValue(TEXT("description"), Cmd.Description);

			Writer->WriteArrayStart(TEXT("params"));
			for (const FUWAgentParamSchema& P : Cmd.Params)
			{
				Writer->WriteObjectStart();
				Writer->WriteValue(TEXT("name"), P.Name);
				Writer->WriteValue(TEXT("type"), P.Type);
				Writer->WriteValue(TEXT("description"), P.Description);
				Writer->WriteValue(TEXT("required"), P.bRequired);
				Writer->WriteValue(TEXT("default"), P.DefaultValue);
				Writer->WriteObjectEnd();
			}
			Writer->WriteArrayEnd();

			Writer->WriteObjectEnd();
		}

		Writer->WriteArrayEnd();
		Writer->WriteObjectEnd();
		Writer->Close();
	}

	SendJsonResponse(OnComplete, 200, ResponseJson);
	return true;
}
