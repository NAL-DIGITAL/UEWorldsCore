// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Agent/UWAgentTypes.h"
#include "UWAgentControlSubsystem.generated.h"

/**
 * UWAgentControlSubsystem - Unified command registry that gives AI agents
 * full control over a running UE game. Commands are organized by category
 * (player, combat, match) and can be introspected for schema generation.
 *
 * Agents call ExecuteCommand("player.jump", Params) and receive an FUWAgentResult.
 */
UCLASS()
class UEWORLDSCORE_API UUWAgentControlSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// --- Command Registration ---

	using FCommandHandler = TFunction<FUWAgentResult(UWorld* World, const FUWAgentParams& Params)>;

	/** Register a command with its schema and handler function. */
	void RegisterCommand(const FUWAgentCommandSchema& Schema, FCommandHandler Handler);

	// --- Execution ---

	/** Execute a registered command by name. */
	UFUNCTION(BlueprintCallable, Category = "UW|Agent")
	FUWAgentResult ExecuteCommand(const FString& CommandName, const FUWAgentParams& Params);

	// --- Introspection ---

	/** Get all registered command schemas. */
	UFUNCTION(BlueprintCallable, Category = "UW|Agent")
	TArray<FUWAgentCommandSchema> GetAvailableCommands() const;

	/** Get command schemas filtered by category. */
	UFUNCTION(BlueprintCallable, Category = "UW|Agent")
	TArray<FUWAgentCommandSchema> GetCommandsByCategory(const FString& Category) const;

	// --- Lifecycle ---

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

private:
	struct FRegisteredCommand
	{
		FUWAgentCommandSchema Schema;
		FCommandHandler Handler;
	};

	TMap<FString, FRegisteredCommand> Commands;

	// Registration helpers — called from Initialize()
	void RegisterPlayerCommands();
	void RegisterCombatCommands();
	void RegisterMatchCommands();
	void RegisterCompositeCommands();
	void RegisterInventoryCommands();   // UWAgentCommands_Inventory.cpp
	void RegisterQuestCommands();       // UWAgentCommands_Quest.cpp
	void RegisterEnvironmentCommands(); // UWAgentCommands_Environment.cpp
	void RegisterContextCommands();     // UWAgentCommands_Context.cpp
	void RegisterNPCCommands();         // UWAgentCommands_NPC.cpp
	void RegisterTestingCommands();     // UWAgentCommands_Testing.cpp
};
