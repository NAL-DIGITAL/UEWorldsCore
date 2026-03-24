// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWBuildingTypes.generated.h"

/**
 * Material tiers for building pieces, ordered weakest to strongest.
 */
UENUM(BlueprintType)
enum class EUWBuildingMaterial : uint8
{
	Twig         UMETA(DisplayName = "Twig"),
	Wood         UMETA(DisplayName = "Wood"),
	Stone        UMETA(DisplayName = "Stone"),
	Metal        UMETA(DisplayName = "Metal"),
	Reinforced   UMETA(DisplayName = "Reinforced")
};

/**
 * Defines the properties of a single material tier.
 * Configured per-tier in UWBuildingComponent::MaterialTiers.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWMaterialTier
{
	GENERATED_BODY()

	/** Which material this tier represents */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Materials")
	EUWBuildingMaterial Material = EUWBuildingMaterial::Twig;

	/** Maximum health for pieces at this tier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Materials", meta = (ClampMin = "1.0"))
	float MaxHealth = 50.0f;

	/** Resources required to upgrade TO this tier. Key = resource ID name, Value = amount required */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Materials")
	TMap<FName, int32> UpgradeCost;

	/** Time in seconds to complete the upgrade to this tier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Materials", meta = (ClampMin = "0.0"))
	float UpgradeTime = 0.0f;

	/** HP lost per hour if the piece is not maintained. 0 = no decay */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Materials", meta = (ClampMin = "0.0"))
	float DecayRate = 0.0f;

	/** Optional static mesh override for this material tier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Materials")
	TSoftObjectPtr<UStaticMesh> MeshOverride;

	/** Whether this material resists fire damage */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Materials")
	bool bFireResistant = false;

	/** Whether this material resists explosion damage */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Materials")
	bool bExplosionResistant = false;

	/** Per-damage-type multipliers. Key = damage type tag, Value = multiplier (1.0 = normal, 0.5 = half, 2.0 = double) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Materials")
	TMap<FGameplayTag, float> DamageMultipliers;
};

/**
 * Represents a node in the structural integrity graph.
 * Each building piece that participates in structural integrity creates one node.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWStructuralNode
{
	GENERATED_BODY()

	/** Unique identifier for this node */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Building|Integrity")
	FGuid NodeID;

	/** World location of the building piece */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Building|Integrity")
	FVector Location = FVector::ZeroVector;

	/** The actor this node represents */
	UPROPERTY(BlueprintReadOnly, Category = "UW Building|Integrity")
	TWeakObjectPtr<AActor> BuildingActor;

	/** Whether this node's piece is directly resting on ground (terrain/foundation on ground) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Building|Integrity")
	bool bSupportedByGround = false;

	/** Node IDs of pieces that support this one (below / adjacent structural support) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Building|Integrity")
	TArray<FGuid> SupportedBy;

	/** Node IDs of pieces that this one supports (above / dependent pieces) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Building|Integrity")
	TArray<FGuid> Supports;

	/** How many hops from the nearest grounded node (0 = directly grounded) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Building|Integrity")
	int32 DistanceFromGround = 0;

	/** Maximum allowed hops from ground before the piece collapses (default 6) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Integrity", meta = (ClampMin = "1", ClampMax = "20"))
	int32 MaxUnsupported = 6;
};
