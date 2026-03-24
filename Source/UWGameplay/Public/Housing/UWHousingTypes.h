// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWHousingTypes.generated.h"

/**
 * Housing template tier — determines base layout and furniture limits.
 */
UENUM(BlueprintType)
enum class EUWHousingTemplate : uint8
{
	/** Small single-room space. Max 20 furniture. */
	Studio    UMETA(DisplayName = "Studio"),
	/** Multi-room apartment. Max 50 furniture. */
	Apartment UMETA(DisplayName = "Apartment"),
	/** Full house with yard. Max 100 furniture. */
	House     UMETA(DisplayName = "House"),
	/** Large estate. Max 200 furniture. */
	Mansion   UMETA(DisplayName = "Mansion"),
	/** User-defined layout with highest limit. Max 500 furniture. */
	Custom    UMETA(DisplayName = "Custom")
};

/**
 * Controls who can visit a player's house.
 */
UENUM(BlueprintType)
enum class EUWHouseVisibility : uint8
{
	/** Only the owner can enter */
	Private      UMETA(DisplayName = "Private"),
	/** Owner and friends only */
	FriendsOnly  UMETA(DisplayName = "Friends Only"),
	/** Anyone can visit */
	Public       UMETA(DisplayName = "Public")
};

/**
 * Runtime loading state of a house instance.
 */
UENUM(BlueprintType)
enum class EUWHouseState : uint8
{
	/** No house data loaded */
	Unloaded  UMETA(DisplayName = "Unloaded"),
	/** House is being loaded from save data */
	Loading   UMETA(DisplayName = "Loading"),
	/** House is fully loaded and active */
	Loaded    UMETA(DisplayName = "Loaded"),
	/** House is currently being saved */
	Saving    UMETA(DisplayName = "Saving")
};

/**
 * Metadata describing a player's house — lightweight, always in memory for
 * registry lookups. Does not contain the heavy world document payload.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWHouseMetadata
{
	GENERATED_BODY()

	/** Unique player identifier (same key used throughout the ownership/permission system) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Housing|Metadata")
	FString OwnerPlayerID;

	/** Cached display name of the owner */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Housing|Metadata")
	FString OwnerDisplayName;

	/** Player-editable house name shown in UI */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Housing|Metadata")
	FText HouseName;

	/** Template tier that was chosen at creation time */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Housing|Metadata")
	EUWHousingTemplate Template = EUWHousingTemplate::Studio;

	/** Who is allowed to visit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Housing|Metadata")
	EUWHouseVisibility Visibility = EUWHouseVisibility::Public;

	/** Number of furniture/decoration actors currently placed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Housing|Metadata")
	int32 FurnitureCount = 0;

	/** Last time anyone (owner or visitor) entered the house */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Housing|Metadata")
	FDateTime LastVisited;

	/** When the house was first created */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Housing|Metadata")
	FDateTime CreatedAt;

	/** Optional path to a screenshot thumbnail of the house */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Housing|Metadata")
	FString ThumbnailPath;

	/** The base level / template map to stream or load */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Housing|Metadata")
	FSoftObjectPath MapAssetPath;
};

/**
 * Complete house data — metadata plus the serialized world document payload.
 * This is what gets persisted to disk via SaveGameToSlot.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWHouseData
{
	GENERATED_BODY()

	/** Lightweight metadata (always kept in the registry) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Housing|Data")
	FUWHouseMetadata Metadata;

	/**
	 * Serialized FUWWorldDocument as a JSON string.
	 * Contains all placed actors, connections, and component overrides
	 * that define the furniture/decoration layout of this house.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Housing|Data")
	FString WorldDocument;

	/** Save slot name used for local persistence */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Housing|Data")
	FString SaveSlotName;
};
