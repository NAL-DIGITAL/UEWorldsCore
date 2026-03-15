// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creator/IUWHttpRouteProvider.h"

class UUWRemoteControlSubsystem;

/**
 * HTTP route provider for remote control endpoints.
 * Plain C++ class — NOT a UObject.
 *
 * Routes:
 *   /api/observer/*  — spawn, move, orbit, screenshot, status, destroy
 *   /api/player/*    — moveTo, lookAt, interact, useAbility, useItem, attack, status
 *   /api/game/*      — mode get/set, scores, quests, state
 */
class GFREMOTECONTROL_API FUWRemoteControlRoutes : public IUWHttpRouteProvider
{
public:
	explicit FUWRemoteControlRoutes(UUWRemoteControlSubsystem* InSubsystem);

	virtual TArray<FRouteDefinition> GetRouteDefinitions() const override;

private:
	UUWRemoteControlSubsystem* Subsystem;

	// ===== JSON Helpers =====

	/** Build a success response JSON string. */
	static FString MakeSuccessJson(const TSharedRef<FJsonObject>& Data);

	/** Extract FVector from JSON object (with x,y,z fields). */
	static bool GetVectorFromJson(const TSharedPtr<FJsonObject>& Json, FVector& OutVector);

	/** Extract FRotator from JSON object (with pitch,yaw,roll fields). */
	static bool GetRotatorFromJson(const TSharedPtr<FJsonObject>& Json, FRotator& OutRotator);

	/** Convert FVector to a JSON object. */
	static TSharedRef<FJsonObject> VectorToJson(const FVector& V);

	/** Convert FRotator to a JSON object. */
	static TSharedRef<FJsonObject> RotatorToJson(const FRotator& R);

	// ===== Observer Routes =====
	bool HandleObserverSpawn(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleObserverMoveTo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleObserverLookAt(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleObserverOrbit(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleObserverScreenshot(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleObserverStatus(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleObserverDestroy(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);

	// ===== Player Routes =====
	bool HandlePlayerMoveTo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePlayerLookAt(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePlayerInteract(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePlayerUseAbility(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePlayerUseItem(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePlayerAttack(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePlayerStatus(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);

	// ===== Game Routes =====
	bool HandleGameModeGet(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGameModeSet(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGameScores(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGameQuests(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGameState(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
};
