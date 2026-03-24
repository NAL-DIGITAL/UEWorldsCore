// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Types/UWPortalTypes.h"
#include "UWWorldTravelSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTravelInitiatedDelegate, APlayerController*, Player, const FUWWorldReference&, Destination);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTravelCompletedDelegate, APlayerController*, Player, const FUWWorldReference&, Destination);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTravelFailedDelegate, APlayerController*, Player, const FString&, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPlayerArrivedDelegate, APlayerController*, Player, const FUWWorldTransferPayload&, Payload);

/**
 * UWWorldTravelSubsystem - Manages cross-world travel state and payload persistence.
 *
 * Lives on the GameInstance, so it survives level transitions. Portals store
 * transfer payloads here before initiating travel; the destination world retrieves
 * and applies the payload after the player arrives.
 *
 * Usage flow:
 *   1. Portal calls StorePendingPayload() with serialized player data
 *   2. Portal initiates ServerTravel / ClientTravel
 *   3. New level's GameMode (or login handler) calls HandlePlayerArrival()
 *   4. Subsystem finds the pending payload and calls ApplyTransferPayload()
 *   5. Payload is cleared after successful application
 */
UCLASS()
class UWGAMEPLAY_API UUWWorldTravelSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ========== Travel API ==========

	/**
	 * Initiate travel for a player to a destination world.
	 * This is a high-level entry point that stores the payload and performs the travel.
	 * Portals typically call this or handle travel themselves and just use StorePendingPayload.
	 *
	 * @param Player        The player controller to travel.
	 * @param Destination   The target world reference.
	 * @param Payload       The transfer payload with serialized player data.
	 * @return True if travel was successfully initiated.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Travel")
	bool InitiateTravel(APlayerController* Player, const FUWWorldReference& Destination, const FUWWorldTransferPayload& Payload);

	/**
	 * Cancel an in-progress travel for a player.
	 * Only effective if the travel has not yet begun (payload stored but travel not executed).
	 *
	 * @param Player The player whose travel to cancel.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Travel")
	void CancelTravel(APlayerController* Player);

	/**
	 * Check if a player is currently in the process of traveling.
	 *
	 * @param Player The player to check.
	 * @return True if the player has an active travel in progress.
	 */
	UFUNCTION(BlueprintPure, Category = "UW Portal|Travel")
	bool IsPlayerTraveling(APlayerController* Player) const;

	// ========== Payload Management ==========

	/**
	 * Store a transfer payload before travel begins.
	 * The payload is keyed by the player's unique ID string.
	 *
	 * @param Payload The transfer payload to store.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Payload")
	void StorePendingPayload(const FUWWorldTransferPayload& Payload);

	/**
	 * Retrieve a pending payload for a player after arrival at the destination.
	 * Returns null if no payload exists for the given player.
	 *
	 * @param PlayerID The unique network ID of the arriving player.
	 * @return Pointer to the payload, or nullptr if none found.
	 */
	const FUWWorldTransferPayload* RetrievePendingPayload(const FUniqueNetIdRepl& PlayerID) const;

	/**
	 * Blueprint-friendly version: retrieve payload by player controller.
	 *
	 * @param Player    The arriving player.
	 * @param OutPayload Filled with the payload data if found.
	 * @return True if a payload was found.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Payload")
	bool GetPendingPayload(APlayerController* Player, FUWWorldTransferPayload& OutPayload) const;

	/**
	 * Clear a pending payload after it has been applied.
	 *
	 * @param PlayerID The player whose payload to clear.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Payload")
	void ClearPendingPayload(const FUniqueNetIdRepl& PlayerID);

	/**
	 * Check if a pending payload exists for a player.
	 *
	 * @param PlayerID The unique network ID to check.
	 * @return True if a payload is pending.
	 */
	UFUNCTION(BlueprintPure, Category = "UW Portal|Payload")
	bool HasPendingPayload(const FUniqueNetIdRepl& PlayerID) const;

	// ========== Arrival Handling ==========

	/**
	 * Handle a player arriving at the destination world after travel.
	 * Looks up their pending payload and applies it to restore their state.
	 * Should be called by the GameMode's login/post-login handler.
	 *
	 * @param Player The player controller that just arrived.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Arrival")
	void HandlePlayerArrival(APlayerController* Player);

	/**
	 * Apply a transfer payload to a player, restoring their inventory, currency,
	 * quest progress, and avatar customization.
	 *
	 * @param Player  The player controller to restore state for.
	 * @param Payload The transfer payload containing serialized data.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Arrival")
	void ApplyTransferPayload(APlayerController* Player, const FUWWorldTransferPayload& Payload);

	// ========== Travel History ==========

	/**
	 * Get the full travel history for this game session.
	 *
	 * @return Array of travel records.
	 */
	UFUNCTION(BlueprintPure, Category = "UW Portal|History")
	const TArray<FUWTravelRecord>& GetTravelHistory() const { return TravelHistory; }

	/**
	 * Get travel history filtered to a specific player.
	 *
	 * @param PlayerIDString The player ID string to filter by.
	 * @return Array of matching travel records.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|History")
	TArray<FUWTravelRecord> GetTravelHistoryForPlayer(const FString& PlayerIDString) const;

	/**
	 * Clear all travel history.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|History")
	void ClearTravelHistory();

	// ========== Events ==========

	/** Fired when travel is initiated for a player */
	UPROPERTY(BlueprintAssignable, Category = "UW Portal|Events")
	FUWTravelInitiatedDelegate OnTravelInitiated;

	/** Fired when travel completes successfully */
	UPROPERTY(BlueprintAssignable, Category = "UW Portal|Events")
	FUWTravelCompletedDelegate OnTravelCompleted;

	/** Fired when travel fails */
	UPROPERTY(BlueprintAssignable, Category = "UW Portal|Events")
	FUWTravelFailedDelegate OnTravelFailed;

	/** Fired when a player arrives at the destination with payload data */
	UPROPERTY(BlueprintAssignable, Category = "UW Portal|Events")
	FUWPlayerArrivedDelegate OnPlayerArrived;

private:
	/** Active travel destinations keyed by player controller. Cleared on level transition. */
	TMap<TWeakObjectPtr<APlayerController>, FUWWorldReference> ActiveTravels;

	/** History of all travel events in this game session */
	TArray<FUWTravelRecord> TravelHistory;

	/** Maximum number of travel history records to keep */
	static constexpr int32 MaxTravelHistorySize = 256;

	/** Get a stable string key for a player's unique net ID */
	static FString GetPlayerIDKey(const FUniqueNetIdRepl& PlayerID);

	/** Get the player ID key from a player controller */
	static FString GetPlayerIDKeyFromController(const APlayerController* Player);

	/** Record a travel event in history */
	void RecordTravel(const FString& PlayerIDString, const FString& DisplayName,
		const FString& FromWorldID, const FString& ToWorldID, bool bSuccess);

	/** Apply inventory data from a payload to the player's pawn */
	void ApplyInventoryData(APawn* Pawn, const TArray<uint8>& InventoryData);

	/** Apply quest/progression data from a payload to the player's pawn */
	void ApplyQuestData(APawn* Pawn, const TArray<uint8>& QuestData);

	/** Apply avatar customization data from a payload to the player's pawn */
	void ApplyAvatarData(APawn* Pawn, const TArray<uint8>& AvatarData);
};
