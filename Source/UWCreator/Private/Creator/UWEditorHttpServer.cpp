// Copyright NALWorlds Team. All Rights Reserved.

#include "Creator/UWEditorHttpServer.h"
#include "Creator/UWCreatorSubsystem.h"
#include "Creator/UWCommandHistory.h"
#include "Creator/UWWorldSerializer.h"
#include "Creator/UWWorldFormat.h"
#include "UWCreator.h"
#include "IHttpRouter.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "IPAddress.h"
#include "Misc/Guid.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformFileManager.h"

// ============================================================================
// CVar for auto-start
// ============================================================================

static TAutoConsoleVariable<int32> CVarHttpPort(
	TEXT("uw.EditorHttpPort"),
	8095,
	TEXT("Port for the UW Editor HTTP server. Set to 0 to disable auto-start."),
	ECVF_Default);

static TAutoConsoleVariable<FString> CVarHttpAllowedOrigin(
	TEXT("uw.EditorHttpAllowedOrigin"),
	TEXT("http://localhost"),
	TEXT("Allowed CORS origin for the UW Editor HTTP server. Use '*' only for development."),
	ECVF_Default);

// ============================================================================
// Lifecycle
// ============================================================================

bool UUWEditorHttpServer::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
	// HTTP editor server must not exist in shipping builds — attack surface reduction.
	return false;
#else
	return true;
#endif
}

void UUWEditorHttpServer::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	const int32 Port = CVarHttpPort.GetValueOnGameThread();
	if (Port > 0)
	{
		StartServer(Port);
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("UWEditorHttpServer: Auto-start disabled (uw.EditorHttpPort = 0)"));
	}
}

void UUWEditorHttpServer::Deinitialize()
{
	if (bIsRunning)
	{
		StopServer();
	}
	Super::Deinitialize();
}

// ============================================================================
// Server Start / Stop
// ============================================================================

void UUWEditorHttpServer::StartServer(int32 Port)
{
	if (bIsRunning)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWEditorHttpServer: Server already running on port %d"), ServerPort);
		return;
	}

	ServerPort = Port;

	// Generate authentication token and persist it to a same-machine readable file
	// so that legitimate localhost clients (AI editor, MCP bridge, curl scripts) can
	// retrieve it without it ever crossing the network. The file lives under the
	// project's Saved directory, which on Windows is owned by the running user.
	AuthToken = FGuid::NewGuid().ToString();
	{
		const FString TokenPath = FPaths::ProjectSavedDir() / TEXT("UWAuth") / TEXT("token.txt");
		const FString TokenDir = FPaths::GetPath(TokenPath);
		IPlatformFile& PF = FPlatformFileManager::Get().GetPlatformFile();
		if (!PF.DirectoryExists(*TokenDir))
		{
			PF.CreateDirectoryTree(*TokenDir);
		}
		// FFileHelper::SaveStringToFile writes the file with the current user's umask
		// — on Windows that's the user's profile ACL (no Everyone access by default).
		if (FFileHelper::SaveStringToFile(AuthToken, *TokenPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			UE_LOG(LogUWCreator, Log, TEXT("UWEditorHttpServer: Auth token written to %s"), *TokenPath);
		}
		else
		{
			UE_LOG(LogUWCreator, Warning, TEXT("UWEditorHttpServer: Failed to write auth token to %s"), *TokenPath);
		}
	}
	UE_LOG(LogUWCreator, Log, TEXT("UWEditorHttpServer: Auth token generated: ...%s"), *AuthToken.Right(4));

	// Set allowed CORS origin
	AllowedOrigin = CVarHttpAllowedOrigin.GetValueOnGameThread();
	UE_LOG(LogUWCreator, Log, TEXT("UWEditorHttpServer: Allowed CORS origin: %s"), *AllowedOrigin);

	// Reset rate limiter
	RequestCounts.Empty();
	RateLimitWindowStart = FPlatformTime::Seconds();

	FHttpServerModule& HttpServerModule = FHttpServerModule::Get();
	HttpRouter = HttpServerModule.GetHttpRouter(ServerPort);

	if (!HttpRouter.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("UWEditorHttpServer: Failed to get HTTP router for port %d"), ServerPort);
		return;
	}

	// Helper lambda: bind route and store handle
	auto BindAndStore = [this](const TCHAR* Path, EHttpServerRequestVerbs Verbs, FHttpRequestHandler Handler)
	{
		FHttpRouteHandle Handle = HttpRouter->BindRoute(FHttpPath(Path), Verbs, Handler);
		if (Handle.IsValid())
		{
			BuiltinRouteHandles.Add(Handle);
			RegisteredPaths.Add(Path);
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("UWEditorHttpServer: Failed to bind route '%s'"), Path);
		}
	};

	// --- Creator / World routes ---
	BindAndStore(TEXT("/api/schema"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetSchema));
	BindAndStore(TEXT("/api/catalog"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetCatalog));
	BindAndStore(TEXT("/api/world"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetWorld));
	BindAndStore(TEXT("/api/world"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostWorld));
	BindAndStore(TEXT("/api/actors"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostActor));
	BindAndStore(TEXT("/api/actors/*"), EHttpServerRequestVerbs::VERB_DELETE,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleDeleteActor));
	BindAndStore(TEXT("/api/actors/*"), EHttpServerRequestVerbs::VERB_PATCH,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePatchActor));
	BindAndStore(TEXT("/api/actors/*"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetActor));
	BindAndStore(TEXT("/api/connect"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostConnect));
	BindAndStore(TEXT("/api/undo"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostUndo));
	BindAndStore(TEXT("/api/redo"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostRedo));
	BindAndStore(TEXT("/api/history"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetHistory));
	BindAndStore(TEXT("/api/batch"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostBatch));

	// Taxonomy routes registered via UWTaxonomy::FUWTaxonomyRouteProvider
	// Game state, player, observer routes registered via UWGameplay::FUWGameStateRouteProvider

	HttpServerModule.StartAllListeners();

	// Bind world change callback to invalidate cache
	UUWCreatorSubsystem* Creator = GetCreator();
	if (Creator)
	{
		Creator->OnWorldChanged.AddDynamic(this, &UUWEditorHttpServer::OnWorldChangedHandler);
	}

	bIsRunning = true;
	UE_LOG(LogUWCreator, Log, TEXT("UWEditorHttpServer: Listening on port %d (auth required, CORS: %s)"), ServerPort, *AllowedOrigin);
}

void UUWEditorHttpServer::StopServer()
{
	if (!bIsRunning)
	{
		return;
	}

	// Clean up provider routes
	for (auto& Pair : ProviderRegistrations)
	{
		for (const FHttpRouteHandle& Handle : Pair.Value.Handles)
		{
			if (Handle.IsValid())
			{
				HttpRouter->UnbindRoute(Handle);
			}
		}
	}
	ProviderRegistrations.Empty();

	// Unbind built-in routes (instead of StopAllListeners which kills ALL HTTP listeners)
	for (const FHttpRouteHandle& Handle : BuiltinRouteHandles)
	{
		if (Handle.IsValid())
		{
			HttpRouter->UnbindRoute(Handle);
		}
	}
	BuiltinRouteHandles.Empty();
	RegisteredPaths.Empty();

	// Release router reference (don't call StopAllListeners — other subsystems may use it)
	HttpRouter.Reset();

	// Unbind world change callback
	UUWCreatorSubsystem* Creator = GetCreator();
	if (Creator)
	{
		Creator->OnWorldChanged.RemoveDynamic(this, &UUWEditorHttpServer::OnWorldChangedHandler);
	}

	bIsRunning = false;
	UE_LOG(LogTemp, Log, TEXT("UWEditorHttpServer: Stopped"));
}

// ============================================================================
// Creator Access
// ============================================================================

UUWCreatorSubsystem* UUWEditorHttpServer::GetCreator() const
{
	const UGameInstance* GI = GetGameInstance();
	if (!GI)
	{
		return nullptr;
	}

	UWorld* World = GI->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	return World->GetSubsystem<UUWCreatorSubsystem>();
}

// ============================================================================
// Response Caching
// ============================================================================

const FString& UUWEditorHttpServer::GetCachedWorldJson()
{
	if (bWorldCacheDirty)
	{
		UUWCreatorSubsystem* Creator = GetCreator();
		if (Creator)
		{
			CachedWorldJson = Creator->GetWorldJson();
		}
		else
		{
			CachedWorldJson = TEXT("{\"error\":\"Creator subsystem not available\"}");
		}
		bWorldCacheDirty = false;
	}
	return CachedWorldJson;
}

const FString& UUWEditorHttpServer::GetCachedSchemaJson()
{
	if (bSchemaCacheDirty)
	{
		UUWCreatorSubsystem* Creator = GetCreator();
		if (Creator)
		{
			CachedSchemaJson = Creator->GetSchema();
		}
		else
		{
			CachedSchemaJson = TEXT("{\"error\":\"Creator subsystem not available\"}");
		}
		bSchemaCacheDirty = false;
	}
	return CachedSchemaJson;
}

// ============================================================================
// Utility
// ============================================================================

FString UUWEditorHttpServer::ExtractActorIDFromPath(const FString& RelativePath)
{
	// Path is like /api/actors/Actor_0 — extract everything after the last /
	int32 LastSlash;
	if (RelativePath.FindLastChar(TEXT('/'), LastSlash))
	{
		return RelativePath.Mid(LastSlash + 1);
	}
	return RelativePath;
}

TSharedPtr<FJsonObject> UUWEditorHttpServer::ParseRequestBody(const FHttpServerRequest& Request)
{
	if (Request.Body.Num() == 0)
	{
		return nullptr;
	}

	const FUTF8ToTCHAR Converter(reinterpret_cast<const ANSICHAR*>(Request.Body.GetData()), Request.Body.Num());
	const FString BodyString(Converter.Length(), Converter.Get());

	TSharedPtr<FJsonObject> JsonObject;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(BodyString);
	if (!FJsonSerializer::Deserialize(Reader, JsonObject))
	{
		return nullptr;
	}

	return JsonObject;
}

namespace UWEditorHttpServerJson
{
	/** Safe numeric reader: returns false if the field is missing or not numeric,
	 *  so the caller can issue HTTP 400 instead of relying on GetNumberField's
	 *  internal assertion (which crashes in non-shipping and returns 0 in shipping). */
	static bool TryReadNumberField(const TSharedPtr<FJsonObject>& Obj, const FString& FieldName, double& OutValue)
	{
		if (!Obj.IsValid()) return false;
		const TSharedPtr<FJsonValue> Val = Obj->TryGetField(FieldName);
		if (!Val.IsValid() || Val->Type != EJson::Number) return false;
		OutValue = Val->AsNumber();
		return true;
	}

	/** Read three named numbers; if any is missing/non-numeric, returns false and
	 *  the caller should HTTP 400. Defaults are written when bRequireAll is false. */
	static bool TryReadXYZ(const TSharedPtr<FJsonObject>& Obj, const TCHAR* KX, const TCHAR* KY, const TCHAR* KZ,
		double& OutX, double& OutY, double& OutZ, FString& OutMissing)
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
		if (!TryReadNumberField(Obj, FString(KX), X)) { OutMissing = KX; return false; }
		if (!TryReadNumberField(Obj, FString(KY), Y)) { OutMissing = KY; return false; }
		if (!TryReadNumberField(Obj, FString(KZ), Z)) { OutMissing = KZ; return false; }
		OutX = X; OutY = Y; OutZ = Z;
		return true;
	}
}

FUWPropertyValue UUWEditorHttpServer::JsonToPropertyValue(const TSharedPtr<FJsonObject>& PropObj)
{
	if (!PropObj.IsValid())
	{
		return FUWPropertyValue::FromString(TEXT(""));
	}

	// Use TryGetStringField to avoid assertion on missing fields
	FString Type;
	if (!PropObj->TryGetStringField(TEXT("type"), Type))
	{
		return FUWPropertyValue::FromString(TEXT(""));
	}
	FString Value;
	if (!PropObj->TryGetStringField(TEXT("value"), Value))
	{
		return FUWPropertyValue::FromString(TEXT(""));
	}

	if (Type == TEXT("bool"))
	{
		return FUWPropertyValue::FromBool(Value.ToBool());
	}
	else if (Type == TEXT("int"))
	{
		return FUWPropertyValue::FromInt(FCString::Atoi(*Value));
	}
	else if (Type == TEXT("float"))
	{
		return FUWPropertyValue::FromFloat(FCString::Atof(*Value));
	}
	else if (Type == TEXT("vector"))
	{
		FVector Vec = FVector::ZeroVector;
		// Use the bool-returning overload so malformed input is rejected rather than
		// silently producing a zero / partially-initialised vector.
		if (!Vec.InitFromString(Value))
		{
			return FUWPropertyValue::FromString(TEXT(""));
		}
		return FUWPropertyValue::FromVector(Vec);
	}
	else if (Type == TEXT("rotator"))
	{
		FRotator Rot = FRotator::ZeroRotator;
		if (!Rot.InitFromString(Value))
		{
			return FUWPropertyValue::FromString(TEXT(""));
		}
		return FUWPropertyValue::FromRotator(Rot);
	}
	else if (Type == TEXT("tag"))
	{
		return FUWPropertyValue::FromTag(FGameplayTag::RequestGameplayTag(FName(*Value)));
	}
	else if (Type == TEXT("class"))
	{
		return FUWPropertyValue::FromClass(Value);
	}

	// Default: string
	return FUWPropertyValue::FromString(Value);
}

void UUWEditorHttpServer::SendJsonResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Json)
{
	auto Response = FHttpServerResponse::Create(Json, TEXT("application/json"));
	Response->Code = static_cast<EHttpServerResponseCodes>(StatusCode);

	// Use configured CORS origin (never wildcard in production)
	const FString Origin = CVarHttpAllowedOrigin.GetValueOnGameThread();
	Response->Headers.Add(TEXT("Access-Control-Allow-Origin"), { Origin });
	Response->Headers.Add(TEXT("Access-Control-Allow-Headers"), { TEXT("Authorization, Content-Type") });
	Response->Headers.Add(TEXT("Access-Control-Allow-Methods"), { TEXT("GET, POST, PUT, PATCH, DELETE, OPTIONS") });

	OnComplete(MoveTemp(Response));
}

void UUWEditorHttpServer::SendErrorResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Message)
{
	TSharedPtr<FJsonObject> ErrorObj = MakeShared<FJsonObject>();
	ErrorObj->SetStringField(TEXT("error"), Message);
	FString ErrorJson;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&ErrorJson);
	FJsonSerializer::Serialize(ErrorObj.ToSharedRef(), Writer);
	SendJsonResponse(OnComplete, StatusCode, ErrorJson);
}

// ============================================================================
// Authentication & Rate Limiting
// ============================================================================

bool UUWEditorHttpServer::ValidateRequest(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	// Network boundary: the UE HTTP server binds to 0.0.0.0 (all interfaces), so the
	// world-management API is reachable from the LAN unless we reject non-loopback
	// peers here. This guard runs BEFORE CORS/auth/rate-limit so a remote attacker
	// never reaches the (constant-time, but still) token comparison at all. Applied
	// to OPTIONS too — there is no legitimate cross-origin client off the local host.
	if (!IsLoopbackRequest(Request))
	{
		UE_LOG(LogUWCreator, Warning, TEXT("UWEditorHttpServer: Rejected non-loopback request from %s"), *GetClientIP(Request));
		SendErrorResponse(OnComplete, 403, TEXT("Forbidden: localhost only"));
		return false; // Response already sent
	}

	// CORS preflight (OPTIONS) — no auth required
	if (Request.Verb == EHttpServerRequestVerbs::VERB_OPTIONS)
	{
		SendCorsPreflightResponse(OnComplete);
		return false; // Response already sent
	}

	// Rate limiting is keyed off the presented bearer token (so a malicious client
	// cannot spoof another IP to drain another tenant's bucket), falling back to
	// peer address only when no token is presented (the anonymous bucket).
	if (!CheckRateLimit(Request))
	{
		SendErrorResponse(OnComplete, 429, TEXT("Too many requests"));
		return false;
	}

	// Authentication
	if (!ValidateAuth(Request))
	{
		SendErrorResponse(OnComplete, 401, TEXT("Unauthorized"));
		return false;
	}

	return true; // Request is valid, proceed
}

bool UUWEditorHttpServer::ValidateAuth(const FHttpServerRequest& Request) const
{
	// UE's HTTP server stores header keys as lowercase
	const TArray<FString>* AuthHeaders = Request.Headers.Find(TEXT("authorization"));
	if (!AuthHeaders || AuthHeaders->Num() == 0)
	{
		return false;
	}

	const FString& AuthHeader = (*AuthHeaders)[0];

	// Expect "Bearer <token>"
	if (!AuthHeader.StartsWith(TEXT("Bearer "), ESearchCase::CaseSensitive))
	{
		return false;
	}

	const FString ProvidedToken = AuthHeader.Mid(7).TrimStartAndEnd();

	// Constant-time compare so an attacker cannot recover the token byte-by-byte
	// from response-timing differences. AuthToken is a freshly generated GUID; the
	// remaining attack surface is already limited to the loopback interface, but we
	// keep the comparison non-leaking as defense in depth.
	return ConstantTimeEquals(ProvidedToken, AuthToken);
}

bool UUWEditorHttpServer::IsLoopbackRequest(const FHttpServerRequest& Request)
{
	// Fail-safe: no address available -> treat as NON-loopback (reject).
	if (!Request.PeerAddress.IsValid() || !Request.PeerAddress->IsValid())
	{
		return false;
	}

	// GetRawIp() returns the address in network byte order:
	//   4 bytes  -> IPv4         : loopback is 127.0.0.0/8 (first octet == 127)
	//   16 bytes -> IPv6         : loopback is ::1 (fifteen 0x00 then 0x01)
	//                              IPv4-mapped IPv6 loopback is ::ffff:127.x.x.x
	const TArray<uint8> Raw = Request.PeerAddress->GetRawIp();

	if (Raw.Num() == 4)
	{
		return Raw[0] == 127;
	}

	if (Raw.Num() == 16)
	{
		// ::1 — first 15 bytes zero, last byte one.
		bool bIsV6Loopback = (Raw[15] == 1);
		for (int32 i = 0; i < 15 && bIsV6Loopback; ++i)
		{
			if (Raw[i] != 0)
			{
				bIsV6Loopback = false;
			}
		}
		if (bIsV6Loopback)
		{
			return true;
		}

		// IPv4-mapped IPv6: ::ffff:a.b.c.d  ->  bytes [0..9]=0, [10]=[11]=0xff, [12..15]=IPv4.
		const bool bIsV4Mapped =
			Raw[0] == 0 && Raw[1] == 0 && Raw[2] == 0 && Raw[3] == 0 &&
			Raw[4] == 0 && Raw[5] == 0 && Raw[6] == 0 && Raw[7] == 0 &&
			Raw[8] == 0 && Raw[9] == 0 && Raw[10] == 0xff && Raw[11] == 0xff;
		if (bIsV4Mapped)
		{
			return Raw[12] == 127;
		}

		return false;
	}

	// Unknown address family / length -> fail-safe reject.
	return false;
}

bool UUWEditorHttpServer::ConstantTimeEquals(const FString& A, const FString& B)
{
	// Compare on the UTF-8 byte representation so multi-code-unit characters are
	// handled uniformly and length is measured in bytes.
	const FTCHARToUTF8 AUtf8(*A);
	const FTCHARToUTF8 BUtf8(*B);
	const uint8* ABytes = reinterpret_cast<const uint8*>(AUtf8.Get());
	const uint8* BBytes = reinterpret_cast<const uint8*>(BUtf8.Get());
	const int32 ALen = AUtf8.Length();
	const int32 BLen = BUtf8.Length();

	// Accumulate any length mismatch into the diff so we never early-return on it,
	// and so the equal-length path and unequal-length path execute the same loop.
	uint32 Diff = static_cast<uint32>(ALen ^ BLen);

	// Always iterate over the longer input. For indices past the end of either
	// buffer we fold in a non-zero byte from the other buffer (already counted by
	// the length-diff above), keeping the per-iteration work uniform. No break.
	const int32 MaxLen = FMath::Max(ALen, BLen);
	for (int32 i = 0; i < MaxLen; ++i)
	{
		const uint8 AByte = (i < ALen) ? ABytes[i] : 0;
		const uint8 BByte = (i < BLen) ? BBytes[i] : 0;
		Diff |= static_cast<uint32>(AByte ^ BByte);
	}

	return Diff == 0;
}

void UUWEditorHttpServer::SendCorsPreflightResponse(const FHttpResultCallback& OnComplete)
{
	auto Response = FHttpServerResponse::Ok();
	Response->Code = EHttpServerResponseCodes::NoContent;

	const FString Origin = CVarHttpAllowedOrigin.GetValueOnGameThread();
	Response->Headers.Add(TEXT("Access-Control-Allow-Origin"), { Origin });
	Response->Headers.Add(TEXT("Access-Control-Allow-Headers"), { TEXT("Authorization, Content-Type") });
	Response->Headers.Add(TEXT("Access-Control-Allow-Methods"), { TEXT("GET, POST, PUT, PATCH, DELETE, OPTIONS") });
	Response->Headers.Add(TEXT("Access-Control-Max-Age"), { TEXT("86400") });

	OnComplete(MoveTemp(Response));
}

FString UUWEditorHttpServer::GetClientIP(const FHttpServerRequest& Request)
{
	if (Request.PeerAddress.IsValid())
	{
		return Request.PeerAddress->ToString(false);
	}
	return TEXT("unknown");
}

FString UUWEditorHttpServer::ExtractBearerToken(const FHttpServerRequest& Request)
{
	const TArray<FString>* AuthHeaders = Request.Headers.Find(TEXT("authorization"));
	if (!AuthHeaders || AuthHeaders->Num() == 0)
	{
		return FString();
	}
	const FString& AuthHeader = (*AuthHeaders)[0];
	if (!AuthHeader.StartsWith(TEXT("Bearer "), ESearchCase::CaseSensitive))
	{
		return FString();
	}
	return AuthHeader.Mid(7).TrimStartAndEnd();
}

bool UUWEditorHttpServer::CheckRateLimit(const FHttpServerRequest& Request)
{
	const double Now = FPlatformTime::Seconds();

	// Reset window every second
	if (Now - RateLimitWindowStart >= 1.0)
	{
		RequestCounts.Empty();
		RateLimitWindowStart = Now;
	}

	// Token-keyed buckets prevent an attacker on a NAT shared with legitimate clients
	// from starving them out (and vice versa). Requests without a token share the
	// "anon:<peerAddr>" bucket so unauthenticated brute-force attempts are also bounded.
	const FString Token = ExtractBearerToken(Request);
	FString BucketKey;
	if (!Token.IsEmpty())
	{
		BucketKey = FString(TEXT("tok:")) + Token;
	}
	else
	{
		BucketKey = FString(TEXT("anon:")) + GetClientIP(Request);
	}

	int32& Count = RequestCounts.FindOrAdd(BucketKey, 0);
	Count++;

	return Count <= MaxRequestsPerSecond;
}

// ============================================================================
// Route Handlers — Schema & Catalog
// ============================================================================

bool UUWEditorHttpServer::HandleGetSchema(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!ValidateRequest(Request, OnComplete)) { return true; }

	SendJsonResponse(OnComplete, 200, GetCachedSchemaJson());
	return true;
}

bool UUWEditorHttpServer::HandleGetCatalog(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!ValidateRequest(Request, OnComplete)) { return true; }

	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	SendJsonResponse(OnComplete, 200, Creator->GetClassCatalog());
	return true;
}

// ============================================================================
// Route Handlers — World
// ============================================================================

bool UUWEditorHttpServer::HandleGetWorld(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!ValidateRequest(Request, OnComplete)) { return true; }

	SendJsonResponse(OnComplete, 200, GetCachedWorldJson());
	return true;
}

bool UUWEditorHttpServer::HandlePostWorld(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!ValidateRequest(Request, OnComplete)) { return true; }

	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	if (Request.Body.Num() == 0)
	{
		SendErrorResponse(OnComplete, 400, TEXT("Empty request body"));
		return true;
	}

	const FUTF8ToTCHAR WorldConverter(reinterpret_cast<const ANSICHAR*>(Request.Body.GetData()), Request.Body.Num());
	const FString BodyString(WorldConverter.Length(), WorldConverter.Get());

	if (!Creator->LoadWorldFromJson(BodyString))
	{
		SendErrorResponse(OnComplete, 400, TEXT("Failed to load world from JSON"));
		return true;
	}

	InvalidateWorldCache();
	SendJsonResponse(OnComplete, 200, TEXT("{\"success\":true}"));
	return true;
}

// ============================================================================
// Route Handlers — Actors
// ============================================================================

bool UUWEditorHttpServer::HandlePostActor(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!ValidateRequest(Request, OnComplete)) { return true; }

	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	TSharedPtr<FJsonObject> Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	// Required: classPath
	if (!Body->HasField(TEXT("classPath")))
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing required field: classPath"));
		return true;
	}
	const FString ClassPath = Body->GetStringField(TEXT("classPath"));

	// Optional: location — every component must be numeric if 'location' is present.
	FVector Location = FVector::ZeroVector;
	const TSharedPtr<FJsonObject>* LocationObj;
	if (Body->TryGetObjectField(TEXT("location"), LocationObj))
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
		FString Missing;
		if (!UWEditorHttpServerJson::TryReadXYZ(*LocationObj, TEXT("x"), TEXT("y"), TEXT("z"), X, Y, Z, Missing))
		{
			SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Invalid 'location.%s' — expected number"), *Missing));
			return true;
		}
		Location = FVector(X, Y, Z);
	}

	// Optional: rotation
	FRotator Rotation = FRotator::ZeroRotator;
	const TSharedPtr<FJsonObject>* RotationObj;
	if (Body->TryGetObjectField(TEXT("rotation"), RotationObj))
	{
		double Pitch = 0.0, Yaw = 0.0, Roll = 0.0;
		FString Missing;
		if (!UWEditorHttpServerJson::TryReadXYZ(*RotationObj, TEXT("pitch"), TEXT("yaw"), TEXT("roll"), Pitch, Yaw, Roll, Missing))
		{
			SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Invalid 'rotation.%s' — expected number"), *Missing));
			return true;
		}
		Rotation = FRotator(Pitch, Yaw, Roll);
	}

	// Optional: properties
	TMap<FString, FUWPropertyValue> Properties;
	const TSharedPtr<FJsonObject>* PropertiesObj;
	if (Body->TryGetObjectField(TEXT("properties"), PropertiesObj))
	{
		for (const auto& Pair : (*PropertiesObj)->Values)
		{
			const TSharedPtr<FJsonObject>* PropValueObj;
			if (Pair.Value->TryGetObject(PropValueObj))
			{
				Properties.Add(FString(*Pair.Key), JsonToPropertyValue(*PropValueObj));
			}
			else
			{
				// Simple string value
				FString StrVal;
				if (Pair.Value->TryGetString(StrVal))
				{
					Properties.Add(FString(*Pair.Key), FUWPropertyValue::FromString(StrVal));
				}
			}
		}
	}

	const FString ActorID = Creator->SpawnActor(ClassPath, Location, Rotation, Properties);
	if (ActorID.IsEmpty())
	{
		SendErrorResponse(OnComplete, 500, TEXT("Failed to spawn actor"));
		return true;
	}

	InvalidateWorldCache();

	const FString ResponseJson = FString::Printf(TEXT("{\"success\":true,\"actorId\":\"%s\"}"), *ActorID);
	SendJsonResponse(OnComplete, 201, ResponseJson);
	return true;
}

bool UUWEditorHttpServer::HandleDeleteActor(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!ValidateRequest(Request, OnComplete)) { return true; }

	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	const FString ActorID = ExtractActorIDFromPath(Request.RelativePath.GetPath());
	if (ActorID.IsEmpty())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing actor ID in URL"));
		return true;
	}

	if (!Creator->DeleteActor(ActorID))
	{
		SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Actor '%s' not found or could not be deleted"), *ActorID));
		return true;
	}

	InvalidateWorldCache();
	SendJsonResponse(OnComplete, 200, TEXT("{\"success\":true}"));
	return true;
}

bool UUWEditorHttpServer::HandlePatchActor(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!ValidateRequest(Request, OnComplete)) { return true; }

	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	const FString ActorID = ExtractActorIDFromPath(Request.RelativePath.GetPath());
	if (ActorID.IsEmpty())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing actor ID in URL"));
		return true;
	}

	// Verify actor exists
	AActor* Actor = Creator->FindActorByID(ActorID);
	if (!Actor)
	{
		SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Actor '%s' not found"), *ActorID));
		return true;
	}

	TSharedPtr<FJsonObject> Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	// Apply transform if any transform fields are present
	const TSharedPtr<FJsonObject>* LocationObj;
	const TSharedPtr<FJsonObject>* RotationObj;
	const TSharedPtr<FJsonObject>* ScaleObj;

	const bool bHasLocation = Body->TryGetObjectField(TEXT("location"), LocationObj);
	const bool bHasRotation = Body->TryGetObjectField(TEXT("rotation"), RotationObj);
	const bool bHasScale = Body->TryGetObjectField(TEXT("scale"), ScaleObj);

	if (bHasLocation || bHasRotation || bHasScale)
	{
		// Start from current transform
		FVector Location = Actor->GetActorLocation();
		FRotator Rotation = Actor->GetActorRotation();
		FVector Scale = Actor->GetActorScale3D();

		if (bHasLocation)
		{
			double X = 0.0, Y = 0.0, Z = 0.0;
			FString Missing;
			if (!UWEditorHttpServerJson::TryReadXYZ(*LocationObj, TEXT("x"), TEXT("y"), TEXT("z"), X, Y, Z, Missing))
			{
				SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Invalid 'location.%s' — expected number"), *Missing));
				return true;
			}
			Location = FVector(X, Y, Z);
		}

		if (bHasRotation)
		{
			double Pitch = 0.0, Yaw = 0.0, Roll = 0.0;
			FString Missing;
			if (!UWEditorHttpServerJson::TryReadXYZ(*RotationObj, TEXT("pitch"), TEXT("yaw"), TEXT("roll"), Pitch, Yaw, Roll, Missing))
			{
				SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Invalid 'rotation.%s' — expected number"), *Missing));
				return true;
			}
			Rotation = FRotator(Pitch, Yaw, Roll);
		}

		if (bHasScale)
		{
			double X = 1.0, Y = 1.0, Z = 1.0;
			FString Missing;
			if (!UWEditorHttpServerJson::TryReadXYZ(*ScaleObj, TEXT("x"), TEXT("y"), TEXT("z"), X, Y, Z, Missing))
			{
				SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Invalid 'scale.%s' — expected number"), *Missing));
				return true;
			}
			Scale = FVector(X, Y, Z);
		}

		if (!Creator->TransformActor(ActorID, Location, Rotation, Scale))
		{
			SendErrorResponse(OnComplete, 500, TEXT("Failed to apply transform"));
			return true;
		}
	}

	// Apply properties if present
	const TSharedPtr<FJsonObject>* PropertiesObj;
	if (Body->TryGetObjectField(TEXT("properties"), PropertiesObj))
	{
		for (const auto& Pair : (*PropertiesObj)->Values)
		{
			FUWPropertyValue PropValue;

			const TSharedPtr<FJsonObject>* PropValueObj;
			if (Pair.Value->TryGetObject(PropValueObj))
			{
				PropValue = JsonToPropertyValue(*PropValueObj);
			}
			else
			{
				FString StrVal;
				if (Pair.Value->TryGetString(StrVal))
				{
					PropValue = FUWPropertyValue::FromString(StrVal);
				}
			}

			if (!Creator->SetActorProperty(ActorID, FString(*Pair.Key), PropValue))
			{
				SendErrorResponse(OnComplete, 500,
					FString::Printf(TEXT("Failed to set property '%s' on actor '%s'"), *Pair.Key, *ActorID));
				return true;
			}
		}
	}

	InvalidateWorldCache();
	SendJsonResponse(OnComplete, 200, TEXT("{\"success\":true}"));
	return true;
}

bool UUWEditorHttpServer::HandleGetActor(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!ValidateRequest(Request, OnComplete)) { return true; }

	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	const FString ActorID = ExtractActorIDFromPath(Request.RelativePath.GetPath());
	if (ActorID.IsEmpty())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing actor ID in URL"));
		return true;
	}

	AActor* Actor = Creator->FindActorByID(ActorID);
	if (!Actor)
	{
		SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Actor '%s' not found"), *ActorID));
		return true;
	}

	// Serialize actor to record, then to JSON
	const FUWActorRecord Record = UUWWorldSerializer::ActorToRecord(Actor);

	// Build JSON manually for the record
	TSharedRef<FJsonObject> JsonObj = MakeShared<FJsonObject>();
	JsonObj->SetStringField(TEXT("actorId"), Record.ActorID);
	JsonObj->SetStringField(TEXT("displayName"), Record.DisplayName);
	JsonObj->SetStringField(TEXT("classPath"), Record.ClassPath);

	// Location
	TSharedRef<FJsonObject> LocObj = MakeShared<FJsonObject>();
	LocObj->SetNumberField(TEXT("x"), Record.Location.X);
	LocObj->SetNumberField(TEXT("y"), Record.Location.Y);
	LocObj->SetNumberField(TEXT("z"), Record.Location.Z);
	JsonObj->SetObjectField(TEXT("location"), LocObj);

	// Rotation
	TSharedRef<FJsonObject> RotObj = MakeShared<FJsonObject>();
	RotObj->SetNumberField(TEXT("pitch"), Record.Rotation.Pitch);
	RotObj->SetNumberField(TEXT("yaw"), Record.Rotation.Yaw);
	RotObj->SetNumberField(TEXT("roll"), Record.Rotation.Roll);
	JsonObj->SetObjectField(TEXT("rotation"), RotObj);

	// Scale
	TSharedRef<FJsonObject> ScaleObj = MakeShared<FJsonObject>();
	ScaleObj->SetNumberField(TEXT("x"), Record.Scale.X);
	ScaleObj->SetNumberField(TEXT("y"), Record.Scale.Y);
	ScaleObj->SetNumberField(TEXT("z"), Record.Scale.Z);
	JsonObj->SetObjectField(TEXT("scale"), ScaleObj);

	// Properties
	TSharedRef<FJsonObject> PropsObj = MakeShared<FJsonObject>();
	for (const auto& Pair : Record.Properties)
	{
		TSharedRef<FJsonObject> PropObj = MakeShared<FJsonObject>();
		PropObj->SetStringField(TEXT("type"), Pair.Value.Type);
		PropObj->SetStringField(TEXT("value"), Pair.Value.StringValue);
		PropsObj->SetObjectField(Pair.Key, PropObj);
	}
	JsonObj->SetObjectField(TEXT("properties"), PropsObj);

	// Folder path
	if (!Record.FolderPath.IsEmpty())
	{
		JsonObj->SetStringField(TEXT("folderPath"), Record.FolderPath);
	}

	// Parent actor
	if (!Record.ParentActorID.IsEmpty())
	{
		JsonObj->SetStringField(TEXT("parentActorId"), Record.ParentActorID);
	}

	FString OutputString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(JsonObj, Writer);

	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

// ============================================================================
// Route Handlers — Connections
// ============================================================================

bool UUWEditorHttpServer::HandlePostConnect(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!ValidateRequest(Request, OnComplete)) { return true; }

	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	TSharedPtr<FJsonObject> Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	if (!Body->HasField(TEXT("sourceId")) || !Body->HasField(TEXT("targetId")))
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing required fields: sourceId, targetId"));
		return true;
	}
	const FString SourceID = Body->GetStringField(TEXT("sourceId"));
	const FString TargetID = Body->GetStringField(TEXT("targetId"));

	if (!Creator->ConnectPrimitives(SourceID, TargetID))
	{
		SendErrorResponse(OnComplete, 500, TEXT("Failed to connect primitives"));
		return true;
	}

	InvalidateWorldCache();
	SendJsonResponse(OnComplete, 200, TEXT("{\"success\":true}"));
	return true;
}

// ============================================================================
// Route Handlers — Undo / Redo / History
// ============================================================================

bool UUWEditorHttpServer::HandlePostUndo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!ValidateRequest(Request, OnComplete)) { return true; }

	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	if (!Creator->Undo())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Nothing to undo"));
		return true;
	}

	InvalidateWorldCache();
	SendJsonResponse(OnComplete, 200, TEXT("{\"success\":true}"));
	return true;
}

bool UUWEditorHttpServer::HandlePostRedo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!ValidateRequest(Request, OnComplete)) { return true; }

	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	if (!Creator->Redo())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Nothing to redo"));
		return true;
	}

	InvalidateWorldCache();
	SendJsonResponse(OnComplete, 200, TEXT("{\"success\":true}"));
	return true;
}

bool UUWEditorHttpServer::HandleGetHistory(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!ValidateRequest(Request, OnComplete)) { return true; }

	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	UUWCommandHistory* History = Creator->GetCommandHistory();
	if (!History)
	{
		SendJsonResponse(OnComplete, 200, TEXT("{\"depth\":0,\"canUndo\":false,\"canRedo\":false,\"undoDescription\":\"\",\"redoDescription\":\"\"}"));
		return true;
	}

	TSharedRef<FJsonObject> JsonObj = MakeShared<FJsonObject>();
	JsonObj->SetNumberField(TEXT("depth"), History->GetHistoryDepth());
	JsonObj->SetBoolField(TEXT("canUndo"), History->CanUndo());
	JsonObj->SetBoolField(TEXT("canRedo"), History->CanRedo());
	JsonObj->SetStringField(TEXT("undoDescription"), History->GetUndoDescription());
	JsonObj->SetStringField(TEXT("redoDescription"), History->GetRedoDescription());

	FString OutputString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(JsonObj, Writer);

	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

// ============================================================================
// Route Handlers — Batch
// ============================================================================

bool UUWEditorHttpServer::HandlePostBatch(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!ValidateRequest(Request, OnComplete)) { return true; }

	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	TSharedPtr<FJsonObject> Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	FString Description;
	Body->TryGetStringField(TEXT("description"), Description);

	const TArray<TSharedPtr<FJsonValue>>* CommandsArray;
	if (!Body->TryGetArrayField(TEXT("commands"), CommandsArray))
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing required field: commands (array)"));
		return true;
	}

	// Enforce maximum batch size to prevent a single request from bypassing rate limits
	static constexpr int32 MaxBatchSize = 50;
	if (CommandsArray->Num() > MaxBatchSize)
	{
		SendErrorResponse(OnComplete, 400,
			FString::Printf(TEXT("Batch too large: %d commands exceeds maximum of %d"), CommandsArray->Num(), MaxBatchSize));
		return true;
	}

	// Validation pass: check all commands are well-formed before executing any
	for (int32 i = 0; i < CommandsArray->Num(); ++i)
	{
		const TSharedPtr<FJsonObject> CmdObj = (*CommandsArray)[i]->AsObject();
		if (!CmdObj.IsValid())
		{
			SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Invalid command at index %d"), i));
			return true;
		}

		FString Action;
		if (!CmdObj->TryGetStringField(TEXT("action"), Action) || Action.IsEmpty())
		{
			SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Command %d: missing or empty 'action' field"), i));
			return true;
		}

		if (Action == TEXT("spawn"))
		{
			if (!CmdObj->HasField(TEXT("classPath")))
			{
				SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Command %d: spawn requires classPath"), i));
				return true;
			}
		}
		else if (Action == TEXT("delete"))
		{
			FString ActorID;
			CmdObj->TryGetStringField(TEXT("actorId"), ActorID);
			if (ActorID.IsEmpty() || !Creator->FindActorByID(ActorID))
			{
				SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Command %d: actor '%s' not found"), i, *ActorID));
				return true;
			}
		}
		else if (Action == TEXT("transform"))
		{
			FString ActorID;
			CmdObj->TryGetStringField(TEXT("actorId"), ActorID);
			if (ActorID.IsEmpty() || !Creator->FindActorByID(ActorID))
			{
				SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Command %d: actor '%s' not found"), i, *ActorID));
				return true;
			}
		}
		else if (Action == TEXT("setProperty"))
		{
			FString ActorID;
			CmdObj->TryGetStringField(TEXT("actorId"), ActorID);
			if (ActorID.IsEmpty() || !Creator->FindActorByID(ActorID))
			{
				SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Command %d: actor '%s' not found"), i, *ActorID));
				return true;
			}
		}
		else if (Action == TEXT("connect"))
		{
			// Connect validation — both IDs must be present
			if (!CmdObj->HasField(TEXT("sourceId")) || !CmdObj->HasField(TEXT("targetId")))
			{
				SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Command %d: connect requires sourceId and targetId"), i));
				return true;
			}
		}
		else
		{
			SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Unknown action '%s' at command %d"), *Action, i));
			return true;
		}
	}

	// Execution pass: record undo stack depth so we can roll back on failure
	UUWCommandHistory* History = Creator->GetCommandHistory();
	const int32 UndoDepthBefore = History ? History->GetHistoryDepth() : 0;
	int32 SuccessCount = 0;
	bool bFailed = false;
	FString FailureReason;

	for (int32 i = 0; i < CommandsArray->Num(); ++i)
	{
		const TSharedPtr<FJsonObject> CmdObj = (*CommandsArray)[i]->AsObject();
		FString Action;
		CmdObj->TryGetStringField(TEXT("action"), Action);

		if (Action == TEXT("spawn"))
		{
			FString ClassPath;
			CmdObj->TryGetStringField(TEXT("classPath"), ClassPath);

			FVector Location = FVector::ZeroVector;
			const TSharedPtr<FJsonObject>* LocationObj;
			if (CmdObj->TryGetObjectField(TEXT("location"), LocationObj))
			{
				double X = 0.0, Y = 0.0, Z = 0.0;
				FString Missing;
				if (!UWEditorHttpServerJson::TryReadXYZ(*LocationObj, TEXT("x"), TEXT("y"), TEXT("z"), X, Y, Z, Missing))
				{
					SendErrorResponse(OnComplete, 400,
						FString::Printf(TEXT("Command %d: invalid 'location.%s' — expected number"), i, *Missing));
					return true;
				}
				Location = FVector(X, Y, Z);
			}

			FRotator Rotation = FRotator::ZeroRotator;
			const TSharedPtr<FJsonObject>* RotationObj;
			if (CmdObj->TryGetObjectField(TEXT("rotation"), RotationObj))
			{
				double Pitch = 0.0, Yaw = 0.0, Roll = 0.0;
				FString Missing;
				if (!UWEditorHttpServerJson::TryReadXYZ(*RotationObj, TEXT("pitch"), TEXT("yaw"), TEXT("roll"), Pitch, Yaw, Roll, Missing))
				{
					SendErrorResponse(OnComplete, 400,
						FString::Printf(TEXT("Command %d: invalid 'rotation.%s' — expected number"), i, *Missing));
					return true;
				}
				Rotation = FRotator(Pitch, Yaw, Roll);
			}

			TMap<FString, FUWPropertyValue> Properties;
			const TSharedPtr<FJsonObject>* PropertiesObj;
			if (CmdObj->TryGetObjectField(TEXT("properties"), PropertiesObj))
			{
				for (const auto& Pair : (*PropertiesObj)->Values)
				{
					const TSharedPtr<FJsonObject>* PropValueObj;
					if (Pair.Value->TryGetObject(PropValueObj))
					{
						Properties.Add(FString(*Pair.Key), JsonToPropertyValue(*PropValueObj));
					}
					else
					{
						FString StrVal;
						if (Pair.Value->TryGetString(StrVal))
						{
							Properties.Add(FString(*Pair.Key), FUWPropertyValue::FromString(StrVal));
						}
					}
				}
			}

			const FString ActorID = Creator->SpawnActor(ClassPath, Location, Rotation, Properties);
			if (ActorID.IsEmpty())
			{
				bFailed = true;
				FailureReason = FString::Printf(TEXT("Batch failed at command %d: spawn '%s' failed"), i, *ClassPath);
				break;
			}
		}
		else if (Action == TEXT("delete"))
		{
			FString ActorID;
			CmdObj->TryGetStringField(TEXT("actorId"), ActorID);
			if (!Creator->DeleteActor(ActorID))
			{
				bFailed = true;
				FailureReason = FString::Printf(TEXT("Batch failed at command %d: delete '%s' failed"), i, *ActorID);
				break;
			}
		}
		else if (Action == TEXT("transform"))
		{
			FString ActorID;
			CmdObj->TryGetStringField(TEXT("actorId"), ActorID);

			AActor* Actor = Creator->FindActorByID(ActorID);
			FVector Location = Actor->GetActorLocation();
			FRotator Rotation = Actor->GetActorRotation();
			FVector Scale = Actor->GetActorScale3D();

			const TSharedPtr<FJsonObject>* LocationObj;
			if (CmdObj->TryGetObjectField(TEXT("location"), LocationObj))
			{
				double X = 0.0, Y = 0.0, Z = 0.0;
				FString Missing;
				if (!UWEditorHttpServerJson::TryReadXYZ(*LocationObj, TEXT("x"), TEXT("y"), TEXT("z"), X, Y, Z, Missing))
				{
					SendErrorResponse(OnComplete, 400,
						FString::Printf(TEXT("Command %d: invalid 'location.%s' — expected number"), i, *Missing));
					return true;
				}
				Location = FVector(X, Y, Z);
			}

			const TSharedPtr<FJsonObject>* RotationObj;
			if (CmdObj->TryGetObjectField(TEXT("rotation"), RotationObj))
			{
				double Pitch = 0.0, Yaw = 0.0, Roll = 0.0;
				FString Missing;
				if (!UWEditorHttpServerJson::TryReadXYZ(*RotationObj, TEXT("pitch"), TEXT("yaw"), TEXT("roll"), Pitch, Yaw, Roll, Missing))
				{
					SendErrorResponse(OnComplete, 400,
						FString::Printf(TEXT("Command %d: invalid 'rotation.%s' — expected number"), i, *Missing));
					return true;
				}
				Rotation = FRotator(Pitch, Yaw, Roll);
			}

			const TSharedPtr<FJsonObject>* ScaleObj;
			if (CmdObj->TryGetObjectField(TEXT("scale"), ScaleObj))
			{
				double X = 1.0, Y = 1.0, Z = 1.0;
				FString Missing;
				if (!UWEditorHttpServerJson::TryReadXYZ(*ScaleObj, TEXT("x"), TEXT("y"), TEXT("z"), X, Y, Z, Missing))
				{
					SendErrorResponse(OnComplete, 400,
						FString::Printf(TEXT("Command %d: invalid 'scale.%s' — expected number"), i, *Missing));
					return true;
				}
				Scale = FVector(X, Y, Z);
			}

			if (!Creator->TransformActor(ActorID, Location, Rotation, Scale))
			{
				bFailed = true;
				FailureReason = FString::Printf(TEXT("Batch failed at command %d: transform '%s' failed"), i, *ActorID);
				break;
			}
		}
		else if (Action == TEXT("setProperty"))
		{
			FString ActorID;
			CmdObj->TryGetStringField(TEXT("actorId"), ActorID);
			FString PropertyName;
			CmdObj->TryGetStringField(TEXT("propertyName"), PropertyName);

			FUWPropertyValue PropValue;
			const TSharedPtr<FJsonObject>* PropValueObj;
			if (CmdObj->TryGetObjectField(TEXT("value"), PropValueObj))
			{
				PropValue = JsonToPropertyValue(*PropValueObj);
			}
			else
			{
				FString StrVal;
				if (CmdObj->TryGetStringField(TEXT("value"), StrVal))
				{
					PropValue = FUWPropertyValue::FromString(StrVal);
				}
			}

			if (!Creator->SetActorProperty(ActorID, PropertyName, PropValue))
			{
				bFailed = true;
				FailureReason = FString::Printf(TEXT("Batch failed at command %d: setProperty '%s.%s' failed"), i, *ActorID, *PropertyName);
				break;
			}
		}
		else if (Action == TEXT("connect"))
		{
			FString SourceID;
			CmdObj->TryGetStringField(TEXT("sourceId"), SourceID);
			FString TargetID;
			CmdObj->TryGetStringField(TEXT("targetId"), TargetID);

			if (!Creator->ConnectPrimitives(SourceID, TargetID))
			{
				bFailed = true;
				FailureReason = FString::Printf(TEXT("Batch failed at command %d: connect '%s' -> '%s' failed"), i, *SourceID, *TargetID);
				break;
			}
		}

		SuccessCount++;
	}

	// On failure, roll back all commands executed in this batch
	if (bFailed && History)
	{
		const int32 CommandsToUndo = History->GetHistoryDepth() - UndoDepthBefore;
		for (int32 j = 0; j < CommandsToUndo; ++j)
		{
			Creator->Undo();
		}

		SendErrorResponse(OnComplete, 500, FailureReason);
		return true;
	}

	InvalidateWorldCache();

	const FString ResponseJson = FString::Printf(TEXT("{\"success\":true,\"commandsExecuted\":%d}"), SuccessCount);
	SendJsonResponse(OnComplete, 200, ResponseJson);
	return true;
}

// Taxonomy route handlers moved to UWTaxonomy/Routes/UWTaxonomyRouteProvider


// ============================================================================
// Route Provider Registration
// ============================================================================

bool UUWEditorHttpServer::RegisterRouteProvider(IUWHttpRouteProvider* Provider)
{
	if (!Provider || !HttpRouter.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("UWEditorHttpServer: Cannot register provider - server not running or null provider"));
		return false;
	}

	TArray<IUWHttpRouteProvider::FRouteDefinition> Routes = Provider->GetRouteDefinitions();

	// Check for conflicts first
	for (const auto& Route : Routes)
	{
		if (RegisteredPaths.Contains(Route.Path))
		{
			UE_LOG(LogTemp, Error, TEXT("UWEditorHttpServer: Route conflict - '%s' already registered"), *Route.Path);
			return false;
		}
	}

	// Bind all routes — atomic: rollback on any failure
	FProviderRegistration Registration;
	for (const auto& Route : Routes)
	{
		FHttpRouteHandle Handle = HttpRouter->BindRoute(FHttpPath(Route.Path), Route.Verbs, Route.Handler);
		if (Handle.IsValid())
		{
			Registration.Handles.Add(Handle);
			Registration.Paths.Add(Route.Path);
			RegisteredPaths.Add(Route.Path);
			UE_LOG(LogTemp, Log, TEXT("UWEditorHttpServer: Registered route '%s'"), *Route.Path);
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("UWEditorHttpServer: Failed to bind route '%s', rolling back provider"), *Route.Path);
			// Rollback already-bound routes
			for (const FHttpRouteHandle& BoundHandle : Registration.Handles)
			{
				if (BoundHandle.IsValid())
				{
					HttpRouter->UnbindRoute(BoundHandle);
				}
			}
			for (const FString& BoundPath : Registration.Paths)
			{
				RegisteredPaths.Remove(BoundPath);
			}
			return false;
		}
	}

	ProviderRegistrations.Add(Provider, MoveTemp(Registration));
	return true;
}

void UUWEditorHttpServer::UnregisterRouteProvider(IUWHttpRouteProvider* Provider)
{
	if (!Provider || !HttpRouter.IsValid())
	{
		return;
	}

	if (FProviderRegistration* Reg = ProviderRegistrations.Find(Provider))
	{
		for (const FHttpRouteHandle& Handle : Reg->Handles)
		{
			if (Handle.IsValid())
			{
				HttpRouter->UnbindRoute(Handle);
			}
		}
		for (const FString& Path : Reg->Paths)
		{
			RegisteredPaths.Remove(Path);
		}
		ProviderRegistrations.Remove(Provider);
		UE_LOG(LogTemp, Log, TEXT("UWEditorHttpServer: Unregistered route provider"));
	}
}

// Game state, player, observer routes moved to UWGameplay/Routes/UWGameStateRouteProvider

