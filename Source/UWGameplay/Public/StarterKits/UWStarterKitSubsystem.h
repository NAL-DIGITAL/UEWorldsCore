// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWStarterKitSubsystem.generated.h"

class UUWGenreStarterKit;

DECLARE_LOG_CATEGORY_EXTERN(LogUWStarterKit, Log, All);

/** Broadcast when a starter kit is applied to the world. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnStarterKitApplied, UUWGenreStarterKit*, Kit);

/**
 * UUWStarterKitSubsystem - Manages discovery, selection, and application of genre starter kits.
 *
 * Discovers all UUWGenreStarterKit data assets via the AssetManager,
 * allows filtering by tag, and applies a selected kit by:
 *   1. Setting CVars from GameModeSettings and SubsystemSettings
 *   2. Logging recommended primitives and subsystems
 *   3. Optionally executing the kit's Lua template script
 *   4. Storing the active kit reference for later queries
 *
 * Lifetime: one per UWorld. Create a new instance on map travel.
 */
UCLASS()
class UWGAMEPLAY_API UUWStarterKitSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// ========== Lifecycle ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ========== Kit Discovery ==========

	/**
	 * Get all available starter kits discovered from asset registry.
	 * Results are cached after first call; call RefreshAvailableKits() to re-scan.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|StarterKit")
	TArray<UUWGenreStarterKit*> GetAvailableKits();

	/**
	 * Force re-scan of the asset registry for starter kit data assets.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|StarterKit")
	void RefreshAvailableKits();

	/**
	 * Search kits that have a specific tag.
	 * @param Tag  The tag to filter by (e.g., "Horror", "Tycoon").
	 * @return All kits whose Tags array contains the given tag.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|StarterKit")
	TArray<UUWGenreStarterKit*> FindKitsByTag(FName Tag) const;

	/**
	 * Find a kit by its KitID.
	 * @return The kit, or nullptr if not found.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|StarterKit")
	UUWGenreStarterKit* FindKitByID(FName KitID) const;

	// ========== Kit Application ==========

	/**
	 * Apply a starter kit to the current world.
	 *
	 * This will:
	 *   - Apply GameModeSettings as CVars
	 *   - Apply SubsystemSettings as CVars
	 *   - Log the recommended primitives and their categories
	 *   - Execute the LuaTemplateScript if non-empty and a UWLuaState is available
	 *   - Store the kit as the active kit
	 *   - Broadcast OnStarterKitApplied
	 *
	 * @param Kit  The starter kit to apply.
	 * @return true if the kit was applied successfully.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|StarterKit")
	bool ApplyKit(UUWGenreStarterKit* Kit);

	/**
	 * Get the currently active starter kit, if any.
	 * @return The active kit, or nullptr if no kit is active.
	 */
	UFUNCTION(BlueprintPure, Category = "UW|StarterKit")
	UUWGenreStarterKit* GetActiveKit() const { return ActiveKit; }

	/**
	 * Clear the active kit (does not undo CVars).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|StarterKit")
	void ClearActiveKit();

	// ========== Events ==========

	/** Fired when a starter kit is successfully applied. */
	UPROPERTY(BlueprintAssignable, Category = "UW|StarterKit|Events")
	FUWOnStarterKitApplied OnStarterKitApplied;

private:
	/** Cached list of discovered starter kits. */
	UPROPERTY()
	TArray<TObjectPtr<UUWGenreStarterKit>> CachedKits;

	/** Whether the kit cache has been populated. */
	bool bKitsCached = false;

	/** The currently active kit. */
	UPROPERTY()
	TObjectPtr<UUWGenreStarterKit> ActiveKit;

	/** Load all GenreStarterKit data assets from the asset registry. */
	void DiscoverKits();

	/** Apply CVar settings from a key->value map. */
	void ApplyCVarSettings(const TMap<FName, FString>& Settings);

	/** Execute a Lua script through UWLuaState if available. */
	void ExecuteLuaScript(const FString& Script);
};
