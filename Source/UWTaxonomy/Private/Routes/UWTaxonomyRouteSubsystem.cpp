// Copyright NALWorlds Team. All Rights Reserved.

#include "Routes/UWTaxonomyRouteSubsystem.h"
#include "Routes/UWTaxonomyRouteProvider.h"
#include "Creator/UWEditorHttpServer.h"
#include "Engine/GameInstance.h"

void UUWTaxonomyRouteSubsystem::Initialize(FSubsystemCollectionBase& Collection)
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

	RouteProvider = MakeUnique<FUWTaxonomyRouteProvider>();
	RouteProvider->SetGameInstance(GI);

	if (!HttpServer->RegisterRouteProvider(RouteProvider.Get()))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWTaxonomyRouteSubsystem: Failed to register route provider"));
		RouteProvider.Reset();
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("UWTaxonomyRouteSubsystem: Registered taxonomy and vision routes"));
	}
}

void UUWTaxonomyRouteSubsystem::Deinitialize()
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
