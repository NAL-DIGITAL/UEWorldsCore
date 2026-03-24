// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Housing/UWHousingTypes.h"
#include "UWHousingSubsystem.generated.h"

class APlayerController;
class AUWBuildZone;
struct FUWWorldDocument;

// ============================================================================
// Delegates
// ============================================================================

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWHouseCreatedDelegate, const FString&, PlayerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWHouseDeletedDelegate, const FString&, PlayerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWHouseLoadedDelegate, const FString&, OwnerPlayerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWHouseSavedDelegate, const FString&, OwnerPlayerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWHouseVisitorEnteredDelegate, APlayerController*, Visitor, const FString&, OwnerPlayerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWHouseVisitorLeftDelegate, APlayerController*, Visitor, const FString&, OwnerPlayerID);

/**
 * UWHousingSubsystem — Manages player personal spaces (houses).
 *
 * Each player's house is a persistent FUWWorldDocument stored as JSON in a
 * local save slot. The subsystem handles creation, loading, saving, visiting,
 * furniture limits, and build-zone integration.
 *
 * Lives on the GameInstance so it survives level travel.
 *
 * Usage:
 *   1. CreateHouse() to give a player a house with a template
 *   2. LoadHouse() to instantiate the house world document in the level
 *   3. Players edit furniture — subsystem tracks furniture count
 *   4. SaveHouse() / UnloadHouse() to persist and clean up
 *   5. VisitHouse() for other players to enter with permission checks
 */
UCLASS()
class UWGAMEPLAY_API UUWHousingSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ====================================================================
	// House Management
	// ====================================================================

	/**
	 * Create a new house for a player.
	 * Initializes metadata, generates an empty world document, and saves to slot.
	 *
	 * @param PlayerID       Unique player identifier.
	 * @param Template       Template tier determining base layout and furniture limit.
	 * @param DisplayName    Player display name (cached in metadata).
	 * @return True if the house was successfully created.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Housing|Management")
	bool CreateHouse(const FString& PlayerID, EUWHousingTemplate Template, const FString& DisplayName = TEXT(""));

	/**
	 * Delete a player's house permanently.
	 * Removes the save slot and registry entry.
	 *
	 * @param PlayerID Unique player identifier.
	 * @return True if the house was found and deleted.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Housing|Management")
	bool DeleteHouse(const FString& PlayerID);

	/** Check whether a player has a registered house. */
	UFUNCTION(BlueprintPure, Category = "UW Housing|Management")
	bool HasHouse(const FString& PlayerID) const;

	/**
	 * Get a pointer to the metadata for a player's house.
	 * Returns nullptr if no house exists for that player.
	 */
	const FUWHouseMetadata* GetHouseMetadata(const FString& PlayerID) const;

	/**
	 * Blueprint-friendly metadata getter.
	 *
	 * @param PlayerID     Unique player identifier.
	 * @param OutMetadata  Filled with metadata if found.
	 * @return True if the house exists.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Housing|Management")
	bool GetHouseMetadataBP(const FString& PlayerID, FUWHouseMetadata& OutMetadata) const;

	/** Set the visibility (Private / FriendsOnly / Public) of a player's house. */
	UFUNCTION(BlueprintCallable, Category = "UW Housing|Management")
	void SetHouseVisibility(const FString& PlayerID, EUWHouseVisibility NewVisibility);

	/** Set the user-facing name of a player's house. */
	UFUNCTION(BlueprintCallable, Category = "UW Housing|Management")
	void SetHouseName(const FString& PlayerID, const FText& NewName);

	// ====================================================================
	// Loading / Saving
	// ====================================================================

	/**
	 * Load a house from its save slot and apply it to the current world
	 * via UWWorldSerializer::DocumentToWorld().
	 *
	 * Also spawns a build zone covering the house and configures ownership
	 * so the owner has Admin and visitors have Interact permission.
	 *
	 * @param OwnerPlayerID Player whose house to load.
	 * @return True if load succeeded.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Housing|Load", meta = (WorldContext = "WorldContextObject"))
	bool LoadHouse(const UObject* WorldContextObject, const FString& OwnerPlayerID);

	/**
	 * Save the current world state as the loaded house's world document
	 * and persist to the save slot.
	 *
	 * @param PlayerID Player whose house to save.
	 * @return True if save succeeded.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Housing|Save", meta = (WorldContext = "WorldContextObject"))
	bool SaveHouse(const UObject* WorldContextObject, const FString& PlayerID);

	/**
	 * Save the currently loaded house (if any) and unload it.
	 * Removes spawned actors from the world and resets state to Unloaded.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Housing|Load", meta = (WorldContext = "WorldContextObject"))
	void UnloadHouse(const UObject* WorldContextObject);

	/** Get the current house loading state. */
	UFUNCTION(BlueprintPure, Category = "UW Housing|State")
	EUWHouseState GetHouseState() const { return HouseState; }

	/** Get the player ID of the currently loaded house (empty if none loaded). */
	UFUNCTION(BlueprintPure, Category = "UW Housing|State")
	FString GetLoadedHouseOwnerID() const;

	// ====================================================================
	// Visiting
	// ====================================================================

	/**
	 * Allow a player to visit another player's house.
	 * Checks visibility permissions, loads the house if needed,
	 * and teleports the visitor to the house spawn point.
	 *
	 * @param Visitor         The visiting player controller.
	 * @param OwnerPlayerID   The house owner's player ID.
	 * @return True if the visit was initiated successfully.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Housing|Visit")
	bool VisitHouse(APlayerController* Visitor, const FString& OwnerPlayerID);

	/**
	 * Check if a player is allowed to visit another player's house.
	 *
	 * @param VisitorID  The visitor's player ID.
	 * @param OwnerID    The house owner's player ID.
	 * @return True if the visitor can enter.
	 */
	UFUNCTION(BlueprintPure, Category = "UW Housing|Visit")
	bool CanVisit(const FString& VisitorID, const FString& OwnerID) const;

	/** Get all player controllers currently visiting the loaded house. */
	UFUNCTION(BlueprintCallable, Category = "UW Housing|Visit")
	TArray<APlayerController*> GetVisitors() const;

	/**
	 * Kick a visitor from the loaded house. Only the house owner can kick.
	 *
	 * @param Visitor         The player to kick.
	 * @param OwnerPlayerID   The house owner making the request.
	 * @return True if the visitor was found and removed.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Housing|Visit")
	bool KickVisitor(APlayerController* Visitor, const FString& OwnerPlayerID);

	// ====================================================================
	// Furniture / Decoration Limits
	// ====================================================================

	/** Get the maximum furniture count for a given template tier. */
	UFUNCTION(BlueprintPure, Category = "UW Housing|Furniture")
	static int32 GetMaxFurniture(EUWHousingTemplate Template);

	/** Get the current furniture count for a player's house. */
	UFUNCTION(BlueprintPure, Category = "UW Housing|Furniture")
	int32 GetCurrentFurnitureCount(const FString& PlayerID) const;

	/** Check if the player can place more furniture in their house. */
	UFUNCTION(BlueprintPure, Category = "UW Housing|Furniture")
	bool CanPlaceMore(const FString& PlayerID) const;

	// ====================================================================
	// Templates
	// ====================================================================

	/** Register a level asset path for a housing template tier. */
	UFUNCTION(BlueprintCallable, Category = "UW Housing|Templates")
	void RegisterTemplate(EUWHousingTemplate Template, const FSoftObjectPath& MapPath);

	/** Get the registered level asset path for a housing template tier. */
	UFUNCTION(BlueprintPure, Category = "UW Housing|Templates")
	FSoftObjectPath GetTemplatePath(EUWHousingTemplate Template) const;

	// ====================================================================
	// Save Slot Helpers
	// ====================================================================

	/** Get the save slot name for a given player ID. Format: "UWHouse_<PlayerID>" */
	UFUNCTION(BlueprintPure, Category = "UW Housing|Save")
	static FString GetSaveSlotName(const FString& PlayerID);

	/**
	 * Persist house data (metadata + world document) to a local save game slot.
	 *
	 * @param PlayerID Player whose house to save.
	 * @return True if save succeeded.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Housing|Save")
	bool SaveHouseToSlot(const FString& PlayerID);

	/**
	 * Load house data from a local save game slot.
	 *
	 * @param PlayerID     Player whose house to load.
	 * @param OutHouseData Filled with the loaded data if found.
	 * @return True if a saved house was found and loaded.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Housing|Save")
	bool LoadHouseFromSlot(const FString& PlayerID, FUWHouseData& OutHouseData);

	// ====================================================================
	// Events
	// ====================================================================

	/** Fired when a new house is created */
	UPROPERTY(BlueprintAssignable, Category = "UW Housing|Events")
	FUWHouseCreatedDelegate OnHouseCreated;

	/** Fired when a house is deleted */
	UPROPERTY(BlueprintAssignable, Category = "UW Housing|Events")
	FUWHouseDeletedDelegate OnHouseDeleted;

	/** Fired when a house finishes loading into the world */
	UPROPERTY(BlueprintAssignable, Category = "UW Housing|Events")
	FUWHouseLoadedDelegate OnHouseLoaded;

	/** Fired when a house is saved to disk */
	UPROPERTY(BlueprintAssignable, Category = "UW Housing|Events")
	FUWHouseSavedDelegate OnHouseSaved;

	/** Fired when a visitor enters the loaded house */
	UPROPERTY(BlueprintAssignable, Category = "UW Housing|Events")
	FUWHouseVisitorEnteredDelegate OnVisitorEntered;

	/** Fired when a visitor leaves the loaded house */
	UPROPERTY(BlueprintAssignable, Category = "UW Housing|Events")
	FUWHouseVisitorLeftDelegate OnVisitorLeft;

private:
	// ====================================================================
	// Internal State
	// ====================================================================

	/** Currently loaded house data (only one house active at a time). */
	FUWHouseData CurrentLoadedHouse;

	/** Registry of all known house metadata, keyed by player ID. */
	TMap<FString, FUWHouseMetadata> HouseRegistry;

	/** Template tier -> base level asset path. */
	TMap<EUWHousingTemplate, FSoftObjectPath> TemplatePaths;

	/** Current loading state. */
	EUWHouseState HouseState = EUWHouseState::Unloaded;

	/** Active visitors in the loaded house. */
	TArray<TWeakObjectPtr<APlayerController>> CurrentVisitors;

	/** Build zone actor spawned for the loaded house. */
	TWeakObjectPtr<AUWBuildZone> HouseBuildZone;

	/** Actors that were spawned as part of loading the house world document. */
	TArray<TWeakObjectPtr<AActor>> SpawnedHouseActors;

	// ====================================================================
	// Internal Helpers
	// ====================================================================

	/** Build a default empty FUWWorldDocument for a newly created house. */
	FString CreateEmptyWorldDocument(const FString& HouseName, const FString& OwnerName) const;

	/** Spawn and configure a build zone for the loaded house. */
	AUWBuildZone* SpawnHouseBuildZone(UWorld* World, const FString& OwnerPlayerID) const;

	/** Clean up stale (destroyed) entries from the visitors list. */
	void CleanupStaleVisitors();

	/** Get the player ID string from a player controller. */
	static FString GetPlayerIDFromController(const APlayerController* PC);

	/** Count actors in the world that belong to the house (between load/unload). */
	int32 CountWorldHouseActors(const UWorld* World) const;
};
