// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Routes/UWGameStateRouteProvider.h"
#include "UWGameStateRouteSubsystem.generated.h"

/**
 * Lightweight subsystem that creates and registers the FUWGameStateRouteProvider
 * with UUWEditorHttpServer on initialization. This ensures game state, player,
 * observer, and quest HTTP routes are available whenever the HTTP server is running.
 */
UCLASS()
class UWGAMEPLAY_API UUWGameStateRouteSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

private:
	TUniquePtr<FUWGameStateRouteProvider> RouteProvider;
};
