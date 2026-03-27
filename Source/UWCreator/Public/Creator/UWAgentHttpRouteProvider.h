// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creator/IUWHttpRouteProvider.h"

/**
 * HTTP route provider that exposes UWAgentControlSubsystem commands to external tools.
 *
 * Registered routes:
 *   POST /api/agent/exec      - Execute a command: {"command":"player.jump","params":{"x":"100"}}
 *   GET  /api/agent/commands   - List all commands (optional ?category=player filter)
 *
 * Response formats:
 *   POST exec:     {"success":true,"message":"Jump triggered","data":""}
 *   GET commands:   {"commands":[{"name":"player.jump","category":"player","description":"...","params":[...]}]}
 *
 * This provider is intended to be instantiated and registered by a
 * GameInstanceSubsystem (similar to UWGameStateRouteSubsystem).
 */
class UWCREATOR_API FUWAgentHttpRouteProvider : public IUWHttpRouteProvider
{
public:
	FUWAgentHttpRouteProvider();

	//~ IUWHttpRouteProvider interface
	virtual TArray<FRouteDefinition> GetRouteDefinitions() const override;

	/** Must be called before registering so handlers can access the game instance. */
	void SetGameInstance(UGameInstance* InGameInstance) { GameInstance = InGameInstance; }

private:
	// Route handlers
	bool HandleExecCommand(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleListCommands(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);

	// Utility
	static void SendJsonResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Json);
	static void SendErrorResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Message);
	static TSharedPtr<FJsonObject> ParseRequestBody(const FHttpServerRequest& Request);

	TWeakObjectPtr<UGameInstance> GameInstance;
};
