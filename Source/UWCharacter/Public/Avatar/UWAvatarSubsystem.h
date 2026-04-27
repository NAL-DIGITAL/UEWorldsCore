// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/SaveGame.h"
#include "Save/IUWModuleSaveable.h"
#include "UWAvatarTypes.h"
#include "UWAvatarSubsystem.generated.h"

/**
 * Save game object for avatar data persistence.
 */
UCLASS()
class UWCHARACTER_API UUWAvatarSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame)
	TArray<FName> OwnedItems;

	UPROPERTY(SaveGame)
	TArray<FUWAvatarConfiguration> SavedAvatars;

	UPROPERTY(SaveGame)
	FString CurrentAvatarID;

	UPROPERTY(SaveGame)
	TArray<FUWAvatarOutfit> SavedOutfits;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAvatarSaved, const FString&, AvatarID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAvatarDeleted, const FString&, AvatarID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnOutfitSaved, const FString&, OutfitID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAvatarItemUnlocked, const FUWAvatarItem&, Item);

/**
 * Avatar subsystem - manages avatar items, configurations, and outfits
 */
UCLASS()
class UWCHARACTER_API UUWAvatarSubsystem : public UGameInstanceSubsystem, public IUWModuleSaveable
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// IUWModuleSaveable interface — enables participation in central UWSaveSubsystem pipeline
	virtual FName GetSaveKey() const override { return FName("Avatar"); }
	virtual void WriteSaveData(FMemoryWriter& Ar) override;
	virtual void ReadSaveData(FMemoryReader& Ar) override;

	// --- Item Database ---

	// Get all avatar items
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	TArray<FUWAvatarItem> GetAllAvatarItems() const;

	// Get items by slot
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	TArray<FUWAvatarItem> GetItemsBySlot(EUWAvatarSlot Slot) const;

	// Get items by rarity
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	TArray<FUWAvatarItem> GetItemsByRarity(EUWAvatarItemRarity Rarity) const;

	// Get items by tag
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	TArray<FUWAvatarItem> GetItemsByTag(FGameplayTag Tag) const;

	// Get default items
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	TArray<FUWAvatarItem> GetDefaultItems() const;

	// Get item by ID
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	bool GetAvatarItem(FName ItemID, FUWAvatarItem& OutItem) const;

	// Register avatar item (for runtime/UGC items)
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void RegisterAvatarItem(const FUWAvatarItem& Item);

	// --- Owned Items ---

	// Get player's owned items
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	TArray<FName> GetOwnedItems() const { return OwnedItems; }

	// Check if player owns item
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	bool OwnsItem(FName ItemID) const;

	// Unlock item for player
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	bool UnlockItem(FName ItemID);

	// Get owned items by slot
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	TArray<FUWAvatarItem> GetOwnedItemsBySlot(EUWAvatarSlot Slot) const;

	// --- Avatar Configurations ---

	// Get saved avatar configurations
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	TArray<FUWAvatarConfiguration> GetSavedAvatars() const { return SavedAvatars; }

	// Get avatar by ID
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	bool GetSavedAvatar(const FString& AvatarID, FUWAvatarConfiguration& OutAvatar) const;

	// Save avatar configuration
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	bool SaveAvatar(const FUWAvatarConfiguration& Avatar);

	// Delete avatar configuration
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	bool DeleteAvatar(const FString& AvatarID);

	// Get current/active avatar
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	FUWAvatarConfiguration GetCurrentAvatar() const { return CurrentAvatar; }

	// Set current/active avatar
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void SetCurrentAvatar(const FUWAvatarConfiguration& Avatar);

	// Get max allowed avatars
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	int32 GetMaxAvatars() const { return MaxAvatars; }

	// --- Outfits ---

	// Get saved outfits
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	TArray<FUWAvatarOutfit> GetSavedOutfits() const { return SavedOutfits; }

	// Get outfit by ID
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	bool GetSavedOutfit(const FString& OutfitID, FUWAvatarOutfit& OutOutfit) const;

	// Save outfit
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	bool SaveOutfit(const FUWAvatarOutfit& Outfit);

	// Delete outfit
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	bool DeleteOutfit(const FString& OutfitID);

	// Get max allowed outfits
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	int32 GetMaxOutfits() const { return MaxOutfits; }

	// --- Color Presets ---

	// Get color presets
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	TArray<FUWColorPreset> GetColorPresets() const { return ColorPresets; }

	// Get presets by category (skin, hair, etc.)
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	TArray<FLinearColor> GetColorPresetsByName(FName PresetName) const;

	// --- Randomization ---

	// Generate random avatar
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	FUWAvatarConfiguration GenerateRandomAvatar() const;

	// Randomize specific slot
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	FUWAvatarItem GetRandomItemForSlot(EUWAvatarSlot Slot) const;

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Avatar|Events")
	FOnAvatarSaved OnAvatarSaved;

	UPROPERTY(BlueprintAssignable, Category = "Avatar|Events")
	FOnAvatarDeleted OnAvatarDeleted;

	UPROPERTY(BlueprintAssignable, Category = "Avatar|Events")
	FOnOutfitSaved OnOutfitSaved;

	UPROPERTY(BlueprintAssignable, Category = "Avatar|Events")
	FOnAvatarItemUnlocked OnAvatarItemUnlocked;

protected:
	// All registered avatar items
	UPROPERTY()
	TMap<FName, FUWAvatarItem> AvatarItems;

	// Player's owned items
	UPROPERTY()
	TArray<FName> OwnedItems;

	// Saved avatar configurations
	UPROPERTY()
	TArray<FUWAvatarConfiguration> SavedAvatars;

	// Current active avatar
	UPROPERTY()
	FUWAvatarConfiguration CurrentAvatar;

	// Saved outfits
	UPROPERTY()
	TArray<FUWAvatarOutfit> SavedOutfits;

	// Color presets
	UPROPERTY()
	TArray<FUWColorPreset> ColorPresets;

	// Max allowed avatars
	UPROPERTY()
	int32 MaxAvatars = 10;

	// Max allowed outfits
	UPROPERTY()
	int32 MaxOutfits = 20;

	// Initialize default items
	void InitializeDefaultItems();

	// Initialize color presets
	void InitializeColorPresets();

	// Load saved data
	void LoadSavedData();

	// Save data
	void SaveData();
};
