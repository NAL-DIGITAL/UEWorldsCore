// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/OnlineReplStructs.h"
#include "UWPortalTypes.generated.h"

/**
 * Current operational state of a world portal.
 */
UENUM(BlueprintType)
enum class EUWPortalState : uint8
{
	/** Portal is present but not usable */
	Inactive,
	/** Portal is ready for travel */
	Active,
	/** Portal is loading destination world data */
	Loading,
	/** A player is currently transitioning through the portal */
	Transitioning,
	/** Portal is cooling down after a recent use */
	Cooldown,
	/** Portal encountered an error (bad destination, network failure, etc.) */
	Error
};

/**
 * Policy governing what player data to transfer across worlds.
 */
UENUM(BlueprintType)
enum class EUWTransferPolicy : uint8
{
	/** Transfer all serializable player data (inventory, currency, quests, avatar) */
	TransferAll,
	/** Transfer only inventory data */
	TransferInventoryOnly,
	/** Transfer nothing — player starts fresh at destination */
	TransferNothing,
	/** Custom: game code decides via CustomData map */
	Custom
};

/**
 * Visual style of the portal effect.
 */
UENUM(BlueprintType)
enum class EUWPortalVisual : uint8
{
	/** Swirling vortex effect */
	Swirl,
	/** Archway / gate frame */
	Gate,
	/** Mirror / reflective surface */
	Mirror,
	/** Screen fade transition */
	Fade,
	/** Instant teleport flash */
	Teleport,
	/** Blueprint-defined custom effect */
	Custom
};

/**
 * Identifies a destination world for cross-world travel.
 * Supports both same-server level travel and remote server transfer.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWWorldReference
{
	GENERATED_BODY()

	/** Unique world identifier from worlds-service */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Destination")
	FString WorldID;

	/** Human-readable world name for UI display */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Destination")
	FText WorldName;

	/** Local map asset path for same-server seamless travel */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Destination")
	FSoftObjectPath MapPath;

	/** IP:port for remote server travel. Empty string means same server. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Destination")
	FString ServerAddress;

	/** True = use seamless level travel (MapPath). False = remote server transfer (ServerAddress). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Destination")
	bool bIsLocalMap = true;

	bool IsValid() const
	{
		if (bIsLocalMap)
		{
			return !MapPath.IsNull();
		}
		return !ServerAddress.IsEmpty();
	}

	bool operator==(const FUWWorldReference& Other) const
	{
		return WorldID == Other.WorldID;
	}

	friend FArchive& operator<<(FArchive& Ar, FUWWorldReference& Ref)
	{
		Ar << Ref.WorldID;

		FString WorldNameStr = Ref.WorldName.ToString();
		Ar << WorldNameStr;
		if (Ar.IsLoading())
		{
			Ref.WorldName = FText::FromString(WorldNameStr);
		}

		FString MapPathStr = Ref.MapPath.ToString();
		Ar << MapPathStr;
		if (Ar.IsLoading())
		{
			Ref.MapPath.SetPath(MapPathStr);
		}

		Ar << Ref.ServerAddress;
		Ar << Ref.bIsLocalMap;
		return Ar;
	}
};

/**
 * Serialized player data payload for cross-world transfer.
 * Carried through level transitions so player state can be restored at the destination.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWWorldTransferPayload
{
	GENERATED_BODY()

	/** Network identity of the traveling player */
	UPROPERTY(BlueprintReadWrite, Category = "UW Portal|Transfer")
	FUniqueNetIdRepl PlayerID;

	/** Player display name */
	UPROPERTY(BlueprintReadWrite, Category = "UW Portal|Transfer")
	FString DisplayName;

	/** World the player is traveling from */
	UPROPERTY(BlueprintReadWrite, Category = "UW Portal|Transfer")
	FString SourceWorldID;

	/** World the player is traveling to */
	UPROPERTY(BlueprintReadWrite, Category = "UW Portal|Transfer")
	FString DestinationWorldID;

	/** Policy governing which data to transfer */
	UPROPERTY(BlueprintReadWrite, Category = "UW Portal|Transfer")
	EUWTransferPolicy TransferPolicy = EUWTransferPolicy::TransferAll;

	/** Serialized inventory data (FMemoryWriter archive) */
	UPROPERTY(BlueprintReadWrite, Category = "UW Portal|Transfer")
	TArray<uint8> InventoryData;

	/** Currency balances keyed by currency name */
	UPROPERTY(BlueprintReadWrite, Category = "UW Portal|Transfer")
	TMap<FName, int64> CurrencyBalances;

	/** Serialized quest/progression state */
	UPROPERTY(BlueprintReadWrite, Category = "UW Portal|Transfer")
	TArray<uint8> QuestProgress;

	/** Serialized avatar customization data */
	UPROPERTY(BlueprintReadWrite, Category = "UW Portal|Transfer")
	TArray<uint8> AvatarData;

	/** Extensible key-value payload for game-specific data */
	UPROPERTY(BlueprintReadWrite, Category = "UW Portal|Transfer")
	TMap<FName, FString> CustomData;

	/** Timestamp when the transfer was initiated */
	UPROPERTY(BlueprintReadWrite, Category = "UW Portal|Transfer")
	FDateTime TransferTimestamp;

	/** Tag identifying which spawn point to use at the destination world */
	UPROPERTY(BlueprintReadWrite, Category = "UW Portal|Transfer")
	FName SpawnTag;

	/** Get a unique string key for this payload based on PlayerID */
	FString GetPlayerIDString() const
	{
		if (PlayerID.IsValid())
		{
			return PlayerID->ToString();
		}
		return DisplayName;
	}

	friend FArchive& operator<<(FArchive& Ar, FUWWorldTransferPayload& Payload)
	{
		// PlayerID
		FString PlayerIDStr;
		if (Ar.IsSaving())
		{
			PlayerIDStr = Payload.PlayerID.IsValid() ? Payload.PlayerID->ToString() : TEXT("");
		}
		Ar << PlayerIDStr;

		Ar << Payload.DisplayName;
		Ar << Payload.SourceWorldID;
		Ar << Payload.DestinationWorldID;

		uint8 PolicyByte = static_cast<uint8>(Payload.TransferPolicy);
		Ar << PolicyByte;
		if (Ar.IsLoading())
		{
			Payload.TransferPolicy = static_cast<EUWTransferPolicy>(PolicyByte);
		}

		Ar << Payload.InventoryData;
		Ar << Payload.CurrencyBalances;
		Ar << Payload.QuestProgress;
		Ar << Payload.AvatarData;
		Ar << Payload.CustomData;
		Ar << Payload.TransferTimestamp;
		Ar << Payload.SpawnTag;

		return Ar;
	}
};

/**
 * A record of a completed world travel event (for history tracking).
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWTravelRecord
{
	GENERATED_BODY()

	/** Player who traveled */
	UPROPERTY(BlueprintReadOnly, Category = "UW Portal|History")
	FString PlayerIDString;

	/** Display name at time of travel */
	UPROPERTY(BlueprintReadOnly, Category = "UW Portal|History")
	FString DisplayName;

	/** Source world identifier */
	UPROPERTY(BlueprintReadOnly, Category = "UW Portal|History")
	FString FromWorldID;

	/** Destination world identifier */
	UPROPERTY(BlueprintReadOnly, Category = "UW Portal|History")
	FString ToWorldID;

	/** When the travel occurred */
	UPROPERTY(BlueprintReadOnly, Category = "UW Portal|History")
	FDateTime Timestamp;

	/** Whether the travel completed successfully */
	UPROPERTY(BlueprintReadOnly, Category = "UW Portal|History")
	bool bSuccess = false;
};

/**
 * Configuration for a world portal instance.
 * Editable in the Details panel when a portal is selected.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWPortalConfig
{
	GENERATED_BODY()

	/** Target destination world */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Config")
	FUWWorldReference DestinationWorld;

	/** What player data to carry across the portal */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Config")
	EUWTransferPolicy TransferPolicy = EUWTransferPolicy::TransferAll;

	/** Maximum number of players that can travel simultaneously */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Config", meta = (ClampMin = "1", ClampMax = "64"))
	int32 MaxConcurrentTravelers = 4;

	/** Minimum seconds between consecutive uses of the portal */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Config", meta = (ClampMin = "0.0"))
	float CooldownBetweenUses = 3.0f;

	/** If true, player must interact to enter. If false, overlap triggers travel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Config")
	bool bRequireInteraction = true;

	/** If true, shows destination name/preview to approaching players */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Config")
	bool bShowPreview = true;

	/** If true, a return portal is created at the destination */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Config")
	bool bBidirectional = false;

	/** Minimum trust rank required to use this portal (0 = no restriction) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Config", meta = (ClampMin = "0", ClampMax = "10"))
	int32 MinTrustRank = 0;
};

/**
 * Static in-memory store for transfer payloads.
 * Lives in UEWorldsCore so both UWObjects (portal) and UWGameplay (travel subsystem)
 * can access it without a cross-module dependency.
 *
 * The portal stores payloads here before initiating travel.
 * The travel subsystem reads and clears them after arrival.
 * Since this is static, it persists across level loads within the same process.
 */
class UEWORLDSCORE_API FUWTransferPayloadStore
{
public:
	/** Store a transfer payload keyed by player ID string */
	static void Store(const FString& PlayerKey, const FUWWorldTransferPayload& Payload)
	{
		GetStore().Add(PlayerKey, Payload);
	}

	/** Retrieve a pending payload (returns nullptr if not found) */
	static const FUWWorldTransferPayload* Retrieve(const FString& PlayerKey)
	{
		return GetStore().Find(PlayerKey);
	}

	/** Check if a payload exists for the given player key */
	static bool Contains(const FString& PlayerKey)
	{
		return GetStore().Contains(PlayerKey);
	}

	/** Remove a payload after it has been consumed */
	static bool Remove(const FString& PlayerKey)
	{
		return GetStore().Remove(PlayerKey) > 0;
	}

	/** Clear all stored payloads */
	static void Clear()
	{
		GetStore().Empty();
	}

private:
	static TMap<FString, FUWWorldTransferPayload>& GetStore()
	{
		static TMap<FString, FUWWorldTransferPayload> Store;
		return Store;
	}
};
