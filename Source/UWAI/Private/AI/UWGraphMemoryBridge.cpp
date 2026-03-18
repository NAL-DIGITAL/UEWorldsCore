// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWGraphMemoryBridge.h"
#include "AI/UWEpisodicMemoryComponent.h"
#include "AI/UWOpinionComponent.h"
#include "AI/UWOpinionTypes.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"
#include "UWAI.h"

UUWGraphMemoryBridge::UUWGraphMemoryBridge()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 1.0f;
}

void UUWGraphMemoryBridge::Initialize(const FString& WorldId, const FString& NpcId)
{
	Namespace = FString::Printf(TEXT("npc:%s:%s"), *WorldId, *NpcId);
	UE_LOG(LogUWAI, Log, TEXT("GraphMemoryBridge [%s]: Initialized namespace=%s"),
		*GetOwner()->GetName(), *Namespace);

	// Initial health check
	CheckGraphHealth();
}

void UUWGraphMemoryBridge::BeginPlay()
{
	Super::BeginPlay();

	// Disable ticking if no URL configured
	if (GraphServiceURL.IsEmpty())
	{
		SetComponentTickEnabled(false);
	}
}

void UUWGraphMemoryBridge::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (GraphServiceURL.IsEmpty())
	{
		return;
	}

	// Periodic sync
	SyncTimer += DeltaTime;
	if (SyncTimer >= SyncInterval && bGraphAvailable)
	{
		SyncTimer = 0.0f;
		PerformSync();
	}

	// Health check every 60s if graph is down
	if (!bGraphAvailable)
	{
		HealthCheckTimer += DeltaTime;
		if (HealthCheckTimer >= 60.0f)
		{
			HealthCheckTimer = 0.0f;
			CheckGraphHealth();
		}
	}
}

void UUWGraphMemoryBridge::SendRequest(const FString& Verb, const FString& Path,
	TSharedPtr<FJsonObject> Body,
	TFunction<void(bool bSuccess, TSharedPtr<FJsonObject> Response)> OnDone)
{
	if (GraphServiceURL.IsEmpty())
	{
		if (OnDone) OnDone(false, nullptr);
		return;
	}

	const FString URL = GraphServiceURL + Path;
	TSharedRef<IHttpRequest> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(URL);
	Request->SetVerb(Verb);
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));

	if (Body.IsValid())
	{
		FString BodyString;
		TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&BodyString);
		FJsonSerializer::Serialize(Body.ToSharedRef(), Writer);
		Request->SetContentAsString(BodyString);
	}

	Request->OnProcessRequestComplete().BindLambda(
		[this, OnDone](FHttpRequestPtr Req, FHttpResponsePtr Resp, bool bConnected) {
			if (!bConnected || !Resp.IsValid())
			{
				bGraphAvailable = false;
				if (OnDone) OnDone(false, nullptr);
				return;
			}

			bGraphAvailable = true;
			const bool bSuccess = Resp->GetResponseCode() >= 200 && Resp->GetResponseCode() < 300;

			TSharedPtr<FJsonObject> JsonResp;
			if (bSuccess)
			{
				TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Resp->GetContentAsString());
				FJsonSerializer::Deserialize(Reader, JsonResp);
			}

			if (OnDone) OnDone(bSuccess, JsonResp);
		});

	Request->ProcessRequest();
}

void UUWGraphMemoryBridge::SaveEpisode(const FUWEpisode& Episode)
{
	if (!bGraphAvailable || Namespace.IsEmpty())
	{
		return;
	}

	TSharedPtr<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("type"), TEXT("NPC_EPISODE"));
	Body->SetStringField(TEXT("event"), Episode.EventTag.ToString());
	Body->SetNumberField(TEXT("emotional_impact"), Episode.EmotionalImpact);
	Body->SetNumberField(TEXT("timestamp"), Episode.Timestamp);

	TSharedPtr<FJsonObject> LocationObj = MakeShared<FJsonObject>();
	LocationObj->SetNumberField(TEXT("x"), Episode.Location.X);
	LocationObj->SetNumberField(TEXT("y"), Episode.Location.Y);
	LocationObj->SetNumberField(TEXT("z"), Episode.Location.Z);
	Body->SetObjectField(TEXT("location"), LocationObj);

	const FString Path = FString::Printf(TEXT("/api/v1/graph/%s/nodes"), *Namespace);
	SendRequest(TEXT("POST"), Path, Body);
}

void UUWGraphMemoryBridge::SaveOpinion(const FString& TargetId, const FUWOpinion& Opinion)
{
	if (!bGraphAvailable || Namespace.IsEmpty())
	{
		return;
	}

	TSharedPtr<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("type"), TEXT("NPC_OPINION"));
	Body->SetStringField(TEXT("target"), TargetId);
	Body->SetNumberField(TEXT("trust"), Opinion.Trust);
	Body->SetNumberField(TEXT("respect"), Opinion.Respect);
	Body->SetNumberField(TEXT("fear"), Opinion.Fear);
	Body->SetNumberField(TEXT("affection"), Opinion.Affection);
	Body->SetNumberField(TEXT("rivalry"), Opinion.Rivalry);

	const FString Path = FString::Printf(TEXT("/api/v1/graph/%s/nodes"), *Namespace);
	SendRequest(TEXT("POST"), Path, Body);
}

void UUWGraphMemoryBridge::QueryContext(const FString& Query,
	TFunction<void(const FString& Context)> OnComplete)
{
	if (!bGraphAvailable || Namespace.IsEmpty())
	{
		if (OnComplete) OnComplete(FString());
		return;
	}

	const FString Path = FString::Printf(TEXT("/api/v1/graph/%s/context?q=%s"), *Namespace, *Query);
	SendRequest(TEXT("GET"), Path, nullptr,
		[OnComplete](bool bSuccess, TSharedPtr<FJsonObject> Response) {
			if (bSuccess && Response.IsValid())
			{
				FString Context;
				Response->TryGetStringField(TEXT("context"), Context);
				if (OnComplete) OnComplete(Context);
			}
			else
			{
				if (OnComplete) OnComplete(FString());
			}
		});
}

void UUWGraphMemoryBridge::PerformSync()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Push recent episodes
	if (const UUWEpisodicMemoryComponent* Episodic = Owner->FindComponentByClass<UUWEpisodicMemoryComponent>())
	{
		TArray<FUWEpisode> Recent = Episodic->GetRecentEpisodes(5);
		for (const FUWEpisode& Ep : Recent)
		{
			SaveEpisode(Ep);
		}
	}

	UE_LOG(LogUWAI, Verbose, TEXT("GraphMemoryBridge [%s]: Sync completed"), *Owner->GetName());
}

void UUWGraphMemoryBridge::CheckGraphHealth()
{
	if (GraphServiceURL.IsEmpty())
	{
		return;
	}

	SendRequest(TEXT("GET"), TEXT("/health"), nullptr,
		[this](bool bSuccess, TSharedPtr<FJsonObject> /*Response*/) {
			const bool bWasAvailable = bGraphAvailable;
			bGraphAvailable = bSuccess;
			if (bSuccess && !bWasAvailable)
			{
				UE_LOG(LogUWAI, Log, TEXT("GraphMemoryBridge: Graph service is now available"));
			}
			else if (!bSuccess && bWasAvailable)
			{
				UE_LOG(LogUWAI, Warning, TEXT("GraphMemoryBridge: Graph service became unavailable — degrading gracefully"));
			}
		});
}
