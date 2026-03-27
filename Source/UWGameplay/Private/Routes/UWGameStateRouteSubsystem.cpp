// Copyright NALWorlds Team. All Rights Reserved.

#include "Routes/UWGameStateRouteSubsystem.h"
#include "Routes/UWGameStateRouteProvider.h"
#include "Creator/UWEditorHttpServer.h"
#include "Engine/GameInstance.h"

void UUWGameStateRouteSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Depend on UUWEditorHttpServer so it initializes first
	Collection.InitializeDependency<UUWEditorHttpServer>();

	UGameInstance* GI = GetGameInstance();
	UUWEditorHttpServer* HttpServer = GI ? GI->GetSubsystem<UUWEditorHttpServer>() : nullptr;
	if (!HttpServer || !HttpServer->IsRunning())
	{
		return;
	}

	RouteProvider = MakeUnique<FUWGameStateRouteProvider>();
	RouteProvider->SetGameInstance(GI);

	if (!HttpServer->RegisterRouteProvider(RouteProvider.Get()))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWGameStateRouteSubsystem: Failed to register route provider"));
		RouteProvider.Reset();
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("UWGameStateRouteSubsystem: Registered game state, player, observer routes"));
	}
}

void UUWGameStateRouteSubsystem::Deinitialize()
{
	if (RouteProvider.IsValid())
	{
		UGameInstance* GI = GetGameInstance();
		UUWEditorHttpServer* HttpServer = GI ? GI->GetSubsystem<UUWEditorHttpServer>() : nullptr;
		if (HttpServer)
		{
			HttpServer->UnregisterRouteProvider(RouteProvider.Get());
		}
		RouteProvider.Reset();
	}

	Super::Deinitialize();
}
