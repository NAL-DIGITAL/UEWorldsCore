// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWMetaverseTypes.generated.h"

UENUM(BlueprintType)
enum class EUWWorldStatus : uint8
{
	Unknown,
	Online,
	Offline,
	Maintenance,
	Full,
	Private
};

USTRUCT(BlueprintType)
struct FUWWorldInfo
{
	GENERATED_BODY()

	/** Unique world identifier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString WorldID;

	/** Display name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText WorldName;

	/** Description */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText Description;

	/** World creator/owner */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString OwnerID;

	/** Current player count */
	UPROPERTY(BlueprintReadOnly)
	int32 PlayerCount = 0;

	/** Maximum players */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 MaxPlayers = 100;

	/** World status */
	UPROPERTY(BlueprintReadOnly)
	EUWWorldStatus Status = EUWWorldStatus::Unknown;

	/** World tags (for search/filter) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FString> Tags;

	/** Preview image URL or asset */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString PreviewImageURL;

	/** World version */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Version;

	/** Is this a featured world */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bFeatured = false;

	/** Minimum required level */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 RequiredLevel = 0;
};
