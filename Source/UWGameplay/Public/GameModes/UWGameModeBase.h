// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameModes/UWScoreTypes.h"
#include "GameModes/UWGameModeConfig.h"
#include "UWGameModeBase.generated.h"

class AUWPlayerState;
class AUWGameStateBase;
class AUWCharacter;
class AUWPlayerStart;
class AUWScoreHUD;
class UUWGameplayMessageSubsystem;
class UUWMutatorSubsystem;
class UModularExperienceDefinition;
class UUWInventoryComponent;

/**
 * UWGameModeBase - Base game mode with team and scoring support.
 */
UCLASS()
class UWGAMEPLAY_API AUWGameModeBase : public AGameModeBase
{
	GENERATED_BODY()

public:
	AUWGameModeBase();

	// ========== Game Flow ==========

	/** Start the match */
	UFUNCTION(BlueprintCallable, Category = "UW|Match")
	virtual void StartMatch();

	/** End the match */
	UFUNCTION(BlueprintCallable, Category = "UW|Match")
	virtual void EndMatch();

	/** Restart the match */
	UFUNCTION(BlueprintCallable, Category = "UW|Match")
	virtual void RestartMatch();

	// ========== Teams ==========

	/** Is team game? */
	UFUNCTION(BlueprintPure, Category = "UW|Teams")
	bool IsTeamGame() const { return NumTeams > 0; }

	/** Get best team for player (auto-balance) */
	UFUNCTION(BlueprintCallable, Category = "UW|Teams")
	virtual int32 ChooseTeamForPlayer(AController* Player);

	/** Assign player to team */
	UFUNCTION(BlueprintCallable, Category = "UW|Teams")
	virtual void AssignPlayerToTeam(AController* Player, int32 TeamId);

	// ========== Spawning ==========

	/** Find spawn point for player */
	virtual AActor* FindPlayerStart_Implementation(AController* Player, const FString& IncomingName) override;

	/** Respawn player after death */
	UFUNCTION(BlueprintCallable, Category = "UW|Spawn")
	virtual void RespawnPlayer(AController* Player);

	// ========== Events ==========

	/** Tag-driven game event handler. Replaces specific event methods like OnPlayerKilled.
	 *  Override to handle custom event types via EventType tags. */
	UFUNCTION(BlueprintCallable, Category = "UW GameMode|Events")
	virtual void OnGameEvent(const FUWScoreEventData& Event);

	// ========== Kill/Death ==========

	/** Called when a kill happens
	 *  @deprecated Use OnGameEvent with UWTags::Score_Kill EventType instead. */
	UE_DEPRECATED(5.7, "Use OnGameEvent with UWTags::Score_Kill EventType instead.")
	UFUNCTION(BlueprintCallable, Category = "UW|Combat", meta = (DeprecatedFunction, DeprecationMessage = "Use OnGameEvent with a Score_Kill FUWScoreEventData instead."))
	virtual void OnPlayerKilled(AController* Killer, AController* Victim, bool bHeadshot = false);

	/** Called when player dies (any cause) */
	virtual void OnPlayerDeath(AController* Player, AActor* Killer);

	// ========== Configuration ==========

	/** Number of teams (0 = FFA) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Config")
	int32 NumTeams = 0;

	/** Respawn delay */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Config")
	float RespawnDelay = 3.0f;

	/** Warmup time before match starts */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Config")
	float WarmupTime = 10.0f;

	/** Minimum players to start */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Config")
	int32 MinPlayersToStart = 2;

	/** Auto-start when minimum players reached? */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Config")
	bool bAutoStartMatch = true;

	// ========== Extraction Shooter ==========

	/** If true, players drop all inventory items on death as a loot container.
	 *  Core mechanic for extraction shooter game modes (Tarkov-style). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Extraction")
	bool bDropInventoryOnDeath = false;

	/** Actor class to spawn as the dropped loot container.
	 *  Must have a UUWInventoryComponent to receive the dead player's items.
	 *  Defaults to a basic actor with inventory if not set — but for proper visuals,
	 *  assign a UWChest or custom Blueprint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Extraction",
		meta = (EditCondition = "bDropInventoryOnDeath"))
	TSubclassOf<AActor> DroppedLootContainerClass;

	/** Data-driven mode configuration. If assigned, overrides the properties above at BeginPlay.
	 *  Create UUWGameModeConfig assets to configure game modes without Blueprint subclassing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Config")
	TObjectPtr<UUWGameModeConfig> ModeConfig;

	// ========== Experience ==========

	/** Optional Modular Experience to load when this game mode starts.
	 *  Activates GameFeatureActions, sets pawn data, and enables feature plugins.
	 *  If empty, no experience is loaded and the mode works as before. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Experience")
	TSoftObjectPtr<UModularExperienceDefinition> DefaultExperience;

	// ========== Mutators ==========

	/** Get the mutator subsystem. */
	UFUNCTION(BlueprintPure, Category = "UW|Mutators")
	UUWMutatorSubsystem* GetMutatorSubsystem() const;

protected:
	virtual void BeginPlay() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual APlayerController* SpawnPlayerController(ENetRole InRemoteRole, const FString& Options) override;
	virtual void InitGameState() override;

	/** Get UW game state */
	AUWGameStateBase* GetUWGameState() const;

	/** Check if match can start */
	virtual bool CanStartMatch();

	/** Called during warmup */
	virtual void TickWarmup(float DeltaTime);

	/** Handle respawn timer */
	void HandleRespawn(AController* Player);

	/** Drop a player's inventory at their death location as a loot container.
	 *  Called from OnPlayerDeath when bDropInventoryOnDeath is true. */
	void DropPlayerInventory(AController* Player, const FVector& DeathLocation);

	/** Apply common config from a UUWGameModeConfig. Called in BeginPlay if ModeConfig is set. */
	virtual void ApplyModeConfig(const UUWGameModeConfig* Config);

	/** Called when the Modular Experience finishes loading. Override to react to experience data. */
	virtual void OnExperienceLoaded(const UModularExperienceDefinition* Experience);

	/** Loads DefaultExperience on GameState via UModularExperienceComponent. Called in InitGameState. */
	void LoadExperience();

	/** Get the gameplay message subsystem */
	UUWGameplayMessageSubsystem* GetMessageSubsystem() const;

	/** Helper: broadcast a gameplay message on a channel */
	void BroadcastGameplayMessage(FGameplayTag Channel, AActor* Source = nullptr, AActor* Target = nullptr,
		float Value = 0.0f, int32 IntValue = 0, const FGameplayTagContainer& ContextTags = FGameplayTagContainer());

	/** Warmup timer */
	FTimerHandle WarmupTimerHandle;

	/** Respawn timers — raw keys are safe because Logout() clears them; lambda captures use TWeakObjectPtr */
	TMap<AController*, FTimerHandle> RespawnTimers;

private:
	/** Cached message subsystem */
	mutable TWeakObjectPtr<UUWGameplayMessageSubsystem> CachedMessageSubsystem;
};
