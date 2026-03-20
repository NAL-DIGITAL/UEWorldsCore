// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWAvatarProfileTypes.generated.h"

/** Unique identity of a base VRM model. */
USTRUCT(BlueprintType)
struct UWAVATAR_API FUWAvatarSourceRef
{
	GENERATED_BODY()

	/** SHA1 hash of original VRM file bytes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FString SourceHash;

	/** Remote URL for server-synced VRMs. Empty if local-only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FString SourceURL;

	/** Original filename for display. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FString OriginalFileName;
};

/** Material slot customization (MToon color parameters). */
USTRUCT(BlueprintType)
struct UWAVATAR_API FUWAvatarMaterialOverride
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FGameplayTag SlotTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FLinearColor BaseColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FLinearColor ShadeColor = FLinearColor(0.5f, 0.5f, 0.5f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FLinearColor RimColor = FLinearColor::Black;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FLinearColor OutlineColor = FLinearColor::Black;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar", meta = (ClampMin = "0.0"))
	float OutlineWidth = 0.0f;
};

/** Morph target override. */
USTRUCT(BlueprintType)
struct UWAVATAR_API FUWAvatarMorphOverride
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FName MorphTargetName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Value = 0.0f;
};

/** Equipped accessory (VRM or UE mesh). */
USTRUCT(BlueprintType)
struct UWAVATAR_API FUWAvatarAccessory
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FGameplayTag SlotTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TSoftObjectPtr<UObject> Asset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FTransform AttachOffset = FTransform::Identity;
};

/** Complete avatar profile — single source of truth for a customized avatar. */
USTRUCT(BlueprintType)
struct UWAVATAR_API FUWAvatarProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FGuid ProfileID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FUWAvatarSourceRef Source;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TArray<FUWAvatarMaterialOverride> MaterialOverrides;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TArray<FUWAvatarMorphOverride> MorphOverrides;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TArray<FUWAvatarAccessory> Accessories;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FDateTime LastModified;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	int32 Version = 0;

	/** Generate a new ProfileID if not set. */
	void EnsureID()
	{
		if (!ProfileID.IsValid())
		{
			ProfileID = FGuid::NewGuid();
		}
	}
};

/** Catalog entry — lightweight view for browsing. */
USTRUCT(BlueprintType)
struct UWAVATAR_API FUWAvatarCatalogEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Avatar")
	FGuid ProfileID;

	UPROPERTY(BlueprintReadOnly, Category = "Avatar")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Avatar")
	FUWAvatarSourceRef Source;

	UPROPERTY(BlueprintReadOnly, Category = "Avatar")
	FGameplayTagContainer Tags;

	UPROPERTY(BlueprintReadOnly, Category = "Avatar")
	TSoftObjectPtr<UTexture2D> Thumbnail;

	UPROPERTY(BlueprintReadOnly, Category = "Avatar")
	bool bIsLocal = true;

	UPROPERTY(BlueprintReadOnly, Category = "Avatar")
	bool bIsCached = false;

	UPROPERTY(BlueprintReadOnly, Category = "Avatar")
	FDateTime LastModified;
};

/** Cached metadata extracted from VRM during import. */
USTRUCT(BlueprintType)
struct UWAVATAR_API FUWAvatarImportMetadata
{
	GENERATED_BODY()

	/** Map: SlotTag → material index in VRM materials array. */
	UPROPERTY()
	TMap<FGameplayTag, int32> SlotToMaterialIndex;

	/** Available morph target names from the VRM. */
	UPROPERTY()
	TArray<FName> MorphTargetNames;

	/** Default MToon color values per slot (before any customization). */
	UPROPERTY()
	TArray<FUWAvatarMaterialOverride> DefaultColors;

	/** Source hash this metadata belongs to. */
	UPROPERTY()
	FString SourceHash;
};
