// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UWCardData.generated.h"

class UGameplayAbility;
class UTexture2D;
class USoundBase;

UENUM(BlueprintType)
enum class EUWCardTargetingMode : uint8
{
	None,
	SelfTarget,
	EnemyUnit,
	FriendlyUnit,
	Tile,
	Hand,
	EnemyHand
};

UENUM(BlueprintType)
enum class EUWCardRarity : uint8
{
	Common,
	Rare,
	Epic,
	Legendary,
	Mythic
};

/**
 * UWCardData - Primary data asset describing a single card.
 * Discoverable via the AssetManager (PrimaryAssetType = "UWCard").
 *
 * The actual gameplay effect of the card is delegated to a GameplayAbility
 * (EffectAbility) so cards can compose any GAS-driven behavior.
 */
UCLASS(BlueprintType)
class UWGAMEPLAY_API UUWCardData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Stable unique identifier (must match asset name for collection lookups). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Card|Identity")
	FName CardID = NAME_None;

	/** UW.Card.Type.* and UW.Card.Element.* tags. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Card|Identity")
	FGameplayTagContainer CardTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Card|Display")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Card|Display", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Card|Cost", meta = (ClampMin = "0"))
	int32 ManaCost = 0;

	/** GAS ability activated when this card is played. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Card|Effect")
	TSubclassOf<UGameplayAbility> EffectAbility;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Card|Targeting")
	EUWCardTargetingMode TargetingMode = EUWCardTargetingMode::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Card|Identity")
	EUWCardRarity Rarity = EUWCardRarity::Common;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Card|Display")
	TSoftObjectPtr<UTexture2D> VisualAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Card|Audio")
	TSoftObjectPtr<USoundBase> SoundAsset;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("UWCard"), GetFName());
	}
};
