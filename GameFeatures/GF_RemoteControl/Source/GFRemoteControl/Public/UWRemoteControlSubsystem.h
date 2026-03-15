// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWRemoteControlSubsystem.generated.h"

class AUWRemoteObserverPawn;
class UUWRemoteControlComponent;
class FUWRemoteControlRoutes;

/**
 * GameInstanceSubsystem that manages remote control lifecycle:
 * - Registers HTTP routes via IUWHttpRouteProvider
 * - Manages observer pawn (spawn/destroy)
 * - Attaches UWRemoteControlComponent to local player pawn
 */
UCLASS()
class GFREMOTECONTROL_API UUWRemoteControlSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	// ========== Observer ==========

	/** Spawn the observer pawn. Returns existing one if already spawned. */
	AUWRemoteObserverPawn* SpawnObserver(const FVector& Location, const FRotator& Rotation);

	/** Get the observer pawn (may be null). */
	AUWRemoteObserverPawn* GetObserverPawn() const { return ObserverPawn; }

	/** Destroy the observer pawn. */
	void DestroyObserver();

	// ========== Player ==========

	/** Get the remote control component on the player pawn. */
	UUWRemoteControlComponent* GetPlayerComponent() const { return PlayerComponent; }

	/** Try to attach the remote control component to the local player pawn. */
	void AttachToLocalPlayer();

	/** Get the current UWorld (convenience). */
	UWorld* GetGameWorld() const;

private:
	UPROPERTY()
	TObjectPtr<AUWRemoteObserverPawn> ObserverPawn;

	UPROPERTY()
	TObjectPtr<UUWRemoteControlComponent> PlayerComponent;

	/** Route provider — plain C++ object. */
	TUniquePtr<FUWRemoteControlRoutes> Routes;

	/** Whether routes have been successfully registered. */
	bool bRoutesRegistered = false;

	/** Timer for deferred player attachment (player pawn may not exist at Initialize time). */
	FTimerHandle PlayerAttachTimerHandle;

	void TryAttachPlayerDeferred();
};
