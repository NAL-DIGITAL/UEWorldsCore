// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creator/IUWHttpRouteProvider.h"

class AUWCreatorPawn;

/**
 * HTTP route provider for game state, player, observer, and quest routes.
 * Registers with UUWEditorHttpServer via the IUWHttpRouteProvider interface.
 *
 * Routes provided:
 *   GET  /api/game/state       - Current game state (time, FPS, match state)
 *   GET  /api/game/mode        - Active game mode config
 *   POST /api/game/setMode     - Change game mode (requires map reload)
 *   GET  /api/game/scores      - Player and team scores
 *   GET  /api/game/quests      - Active quests and progress
 *
 *   GET  /api/player/status    - Player location, health, state
 *   POST /api/player/moveTo    - NavMesh movement to target
 *   POST /api/player/lookAt    - Camera direction
 *   POST /api/player/interact  - Interact with nearby actor
 *   POST /api/player/useAbility - Activate ability by tag
 *   POST /api/player/useItem   - Use inventory item by ID
 *   POST /api/player/attack    - Attack with current weapon
 *
 *   POST /api/observer/spawn     - Spawn free-flying spectator pawn
 *   POST /api/observer/moveTo    - Move observer to location
 *   POST /api/observer/lookAt    - Point observer camera at target
 *   POST /api/observer/orbit     - Orbit observer around actor
 *   GET  /api/observer/screenshot - Capture screenshot (stub)
 *   GET  /api/observer/status    - Observer location and rotation
 *   DELETE /api/observer         - Destroy observer pawn
 */
class UWGAMEPLAY_API FUWGameStateRouteProvider : public IUWHttpRouteProvider
{
public:
	FUWGameStateRouteProvider();

	//~ IUWHttpRouteProvider interface
	virtual TArray<FRouteDefinition> GetRouteDefinitions() const override;

	/** Must be called before registering so handlers can access the game instance. */
	void SetGameInstance(UGameInstance* InGameInstance) { GameInstance = InGameInstance; }

private:
	// Game state handlers
	bool HandleGetGameState(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetGameMode(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostGameSetMode(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetGameScores(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetGameQuests(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);

	// Player handlers
	bool HandleGetPlayerStatus(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostPlayerMoveTo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostPlayerLookAt(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostPlayerInteract(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostPlayerUseAbility(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostPlayerUseItem(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostPlayerAttack(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);

	// Observer handlers
	bool HandlePostObserverSpawn(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostObserverMoveTo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostObserverLookAt(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostObserverOrbit(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetObserverScreenshot(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetObserverStatus(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleDeleteObserver(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);

	// Observer helper
	AUWCreatorPawn* GetOrFindObserverPawn() const;

	// Utility
	static void SendJsonResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Json);
	static void SendErrorResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Message);
	static TSharedPtr<FJsonObject> ParseRequestBody(const FHttpServerRequest& Request);

	TWeakObjectPtr<UGameInstance> GameInstance;

	/** Manually spawned observer pawn (separate from creator mode default pawn). */
	TWeakObjectPtr<AUWCreatorPawn> ObserverPawn;

	/** Move request tracking for player moveTo polling. */
	int32 NextMoveRequestId = 1;
	int32 ActiveMoveRequestId = 0;
	FString ActiveMoveStatus = TEXT("idle");
};
