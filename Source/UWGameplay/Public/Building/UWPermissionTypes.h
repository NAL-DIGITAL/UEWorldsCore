// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWPermissionTypes.generated.h"

/**
 * Permission levels for ownership and building operations.
 * Ordered from least to most privileged.
 */
UENUM(BlueprintType)
enum class EUWPermissionLevel : uint8
{
	/** No access at all */
	None = 0   UMETA(DisplayName = "None"),
	/** Can see the object/zone but cannot interact */
	View       UMETA(DisplayName = "View"),
	/** Can interact (open doors, flip switches) but not build/destroy */
	Interact   UMETA(DisplayName = "Interact"),
	/** Can place new building pieces */
	Place      UMETA(DisplayName = "Place"),
	/** Can destroy existing building pieces */
	Destroy    UMETA(DisplayName = "Destroy"),
	/** Full control: ownership transfer, permission management */
	Admin      UMETA(DisplayName = "Admin")
};

/**
 * Per-player permission override entry.
 * Stored in an array for replication (TMap does not replicate natively).
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWPlayerPermission
{
	GENERATED_BODY()

	/** Player this override applies to */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Permission")
	FUniqueNetIdRepl PlayerID;

	/** Permission level granted to this player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Permission")
	EUWPermissionLevel PermissionLevel = EUWPermissionLevel::None;

	bool operator==(const FUWPlayerPermission& Other) const
	{
		return PlayerID == Other.PlayerID;
	}
};

/**
 * Complete ownership and permission information for an actor or zone.
 * Replicated as a single struct for atomic updates.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWOwnershipInfo
{
	GENERATED_BODY()

	/** The player who owns this actor/zone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Ownership")
	FUniqueNetIdRepl OwnerPlayerID;

	/** Default permission for players who are not the owner and have no override */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Ownership")
	EUWPermissionLevel DefaultPermission = EUWPermissionLevel::View;

	/** Per-player permission overrides (array for replication support) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Ownership")
	TArray<FUWPlayerPermission> AllowedPlayers;

	/** If true, any player with at least DefaultPermission can interact */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Ownership")
	bool bIsPublic = true;

	/** Find the override entry for a given player, or nullptr if none */
	const FUWPlayerPermission* FindPlayerOverride(const FUniqueNetIdRepl& PlayerID) const
	{
		for (const FUWPlayerPermission& Entry : AllowedPlayers)
		{
			if (Entry.PlayerID == PlayerID)
			{
				return &Entry;
			}
		}
		return nullptr;
	}

	/** Get the effective permission level for a given player */
	EUWPermissionLevel GetEffectivePermission(const FUniqueNetIdRepl& PlayerID) const
	{
		// Owner always has Admin
		if (OwnerPlayerID.IsValid() && OwnerPlayerID == PlayerID)
		{
			return EUWPermissionLevel::Admin;
		}

		// Check per-player overrides
		if (const FUWPlayerPermission* Override = FindPlayerOverride(PlayerID))
		{
			return Override->PermissionLevel;
		}

		// Public zones/objects use the default permission
		if (bIsPublic)
		{
			return DefaultPermission;
		}

		// Private: non-listed players get None
		return EUWPermissionLevel::None;
	}

	/** Check if a player has at least the required permission level */
	bool HasPermission(const FUniqueNetIdRepl& PlayerID, EUWPermissionLevel Required) const
	{
		return static_cast<uint8>(GetEffectivePermission(PlayerID)) >= static_cast<uint8>(Required);
	}
};
