// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UWFishDatabase.generated.h"

class UStaticMesh;
class UTexture2D;

/**
 * Rarity tier for fish, affecting selection weight and sell value.
 */
UENUM(BlueprintType)
enum class EUWFishRarity : uint8
{
	Common,
	Uncommon,
	Rare,
	Epic,
	Legendary
};

/**
 * Definition of a fish type that can be caught at UWFishingSpot.
 * Stored in UUWFishDatabase data assets and selected via weighted random.
 */
USTRUCT(BlueprintType)
struct UWOBJECTS_API FUWFishEntry
{
	GENERATED_BODY()

	/** Unique identifier for this fish type */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Fish")
	FName FishID;

	/** Display name shown in UI */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Fish")
	FText DisplayName;

	/** Flavor text description */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Fish")
	FText Description;

	/** Rarity tier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Fish")
	EUWFishRarity Rarity = EUWFishRarity::Common;

	/** Selection weight for weighted random (higher = more likely to be picked) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Fish", meta = (ClampMin = "0.01"))
	float Weight = 1.0f;

	/** Minimum size in cm when caught (actual size is random within min/max) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Fish", meta = (ClampMin = "1.0"))
	float MinSize = 10.0f;

	/** Maximum size in cm when caught */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Fish", meta = (ClampMin = "1.0"))
	float MaxSize = 50.0f;

	/** XP awarded on catch */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Fish", meta = (ClampMin = "0"))
	int32 BaseXP = 10;

	/** Base sell price */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Fish", meta = (ClampMin = "0"))
	int32 BaseValue = 5;

	/** Difficulty of the reel minigame (0 = trivial, 1 = brutal) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Fish", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Difficulty = 0.5f;

	/** Optional 3D mesh of the fish (for trophy display, inventory, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Visual")
	TSoftObjectPtr<UStaticMesh> FishMesh;

	/** Optional icon for UI */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Visual")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Required bait type (NAME_None = any bait works) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Requirements")
	FName RequiredBait = NAME_None;

	/** Required time of day: Dawn, Day, Dusk, Night (NAME_None = any time) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Requirements")
	FName RequiredTimeOfDay = NAME_None;

	/** Required weather: Clear, Rain, Storm (NAME_None = any weather) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Requirements")
	FName RequiredWeather = NAME_None;
};

/**
 * UWFishDatabase - Data asset containing all available fish definitions.
 * Assign to UWFishingSpot actors to define what fish are available at each location.
 *
 * Selection uses weighted random with environmental filtering:
 * only fish whose bait/time/weather requirements match are eligible,
 * then one is picked proportionally to its Weight.
 */
UCLASS(BlueprintType)
class UWOBJECTS_API UUWFishDatabase : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** All fish definitions in this database */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Fishing|Database")
	TArray<FUWFishEntry> Fish;

	/**
	 * Select a random fish weighted by Weight, filtered by current conditions.
	 * @param RNG Random stream for deterministic selection (server-authoritative).
	 * @param CurrentBait Bait currently equipped (NAME_None = no bait).
	 * @param TimeOfDay Current time of day (NAME_None = ignore time filter).
	 * @param Weather Current weather condition (NAME_None = ignore weather filter).
	 * @param OutFish The selected fish entry.
	 * @return true if a valid fish was selected, false if no fish matched the conditions.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Fishing|Database")
	bool SelectRandomFish(UPARAM(ref) FRandomStream& RNG, FName CurrentBait, FName TimeOfDay, FName Weather, FUWFishEntry& OutFish) const;

	/**
	 * Get all fish that match the given conditions (for UI display, journal, etc.).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Fishing|Database")
	TArray<FUWFishEntry> GetAvailableFish(FName Bait, FName TimeOfDay, FName Weather) const;

	/**
	 * Find a fish definition by its FishID.
	 * @param FishID The ID to search for.
	 * @param OutFish The found fish entry (only valid if return is true).
	 * @return true if the fish was found.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Fishing|Database")
	bool FindFish(FName FishID, FUWFishEntry& OutFish) const;

	/** Find a fish by ID (C++ only, returns pointer valid for asset lifetime). */
	const FUWFishEntry* FindFishByID(FName FishID) const;

	// ========== UPrimaryDataAsset ==========
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

private:
	/** Check if a fish entry matches the given environmental conditions */
	static bool MatchesConditions(const FUWFishEntry& Entry, FName Bait, FName TimeOfDay, FName Weather);
};
